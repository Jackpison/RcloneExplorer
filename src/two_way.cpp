#include "two_way.h"
#include "rclone_commands.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <cerrno>
#include <signal.h>
#endif

namespace TwoWay {

// ------------------------------------------------------------- state --

namespace {

QString root(const QString &dataDir) { return QDir(dataDir).filePath("two-way"); }
QString idText(const QUuid &id) { return id.toString(QUuid::WithoutBraces); }

QFileInfoList listings(const QString &dir, const QString &ending) {
  return QDir(dir).entryInfoList({"*" + ending}, QDir::Files | QDir::Hidden);
}

bool alive(qint64 pid) {
  if (pid <= 0) {
    return false;
  }
#ifdef Q_OS_WIN
  const HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, DWORD(pid));
  if (!h) {
    return GetLastError() == ERROR_ACCESS_DENIED; // someone else's, but there
  }
  const bool running = WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
  CloseHandle(h);
  return running;
#else
  return ::kill(pid_t(pid), 0) == 0 || errno == EPERM;
#endif
}

} // namespace

QString stateDir(const QString &dataDir, const Mirror::Plan &plan) {
  QStringList what{Mirror::remotePath(plan.sourceRemote, plan.sourcePath)};
  for (const Mirror::Target &t : plan.targets) {
    what << Mirror::targetPath(t);
  }
  what << (plan.exportGoogleDocs ? "docs" : "") << plan.exclude;
  const QByteArray hash =
      QCryptographicHash::hash(what.join('\n').toUtf8(), QCryptographicHash::Sha256).toHex();
  return QDir(root(dataDir)).filePath(idText(plan.id) + "-" + QString::fromLatin1(hash.left(12)));
}

bool neverSynced(const QString &dir) {
  const auto both = [&dir](const QString &tail) {
    return !listings(dir, ".path1.lst" + tail).isEmpty() &&
           !listings(dir, ".path2.lst" + tail).isEmpty();
  };
  return !both(QString()) && !both("-old"); // rclone goes back to "-old" by itself
}

bool needsFirstSync(const QString &dir) { return neverSynced(dir) || remembered(dir) == 0; }

int remembered(const QString &dir) {
  int most = -1;
  for (int side : {1, 2}) {
    if (const auto t = totals(dir, side)) {
      most = qMax(most, int(t->files + t->folders));
    }
  }
  return most;
}

std::optional<Totals> totals(const QString &dir, int side) {
  // read once per sync: the list of a large folder is long
  struct Known {
    QDateTime at;
    qint64 size = -1;
    Totals totals;
  };
  static QHash<QString, Known> cache;
  const auto found = listings(dir, side == 1 ? ".path1.lst" : ".path2.lst");
  if (found.size() != 1) {
    return {};
  }
  const QFileInfo &info = found.first();
  Known &known = cache[info.absoluteFilePath()];
  if (known.size == info.size() && known.at == info.lastModified()) {
    return known.totals;
  }
  QFile f(info.absoluteFilePath());
  if (!f.open(QIODevice::ReadOnly)) {
    return {};
  }
  Totals t;
  while (!f.atEnd()) {
    // "-   7 - - 2026-12-22T19:06:29.48+0000 "Budget.xlsx"", and "d" for a folder
    const QByteArray l = f.readLine();
    if (l.startsWith("- ")) {
      ++t.files;
      const QByteArray rest = l.mid(1, 24).trimmed();
      t.bytes += qMax(0LL, rest.left(rest.indexOf(' ')).toLongLong()); // -1: no size (Google Docs)
    } else if (l.startsWith("d ")) {
      ++t.folders;
    }
  }
  known = {info.lastModified(), info.size(), t};
  return t;
}

QDateTime lastSync(const QString &dir) {
  QDateTime newest;
  for (const QFileInfo &f : listings(dir, ".path1.lst")) {
    if (!newest.isValid() || f.lastModified() > newest) {
      newest = f.lastModified();
    }
  }
  return newest;
}

void forget(const QString &dataDir, const QUuid &id, const QString &keep) {
  if (id.isNull()) {
    return;
  }
  const QString kept = keep.isEmpty() ? QString() : QFileInfo(keep).fileName();
  const auto dirs = QDir(root(dataDir))
                        .entryInfoList({idText(id) + "-*"},
                                       QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks);
  for (const QFileInfo &d : dirs) {
    if (d.fileName() != kept) {
      QDir(d.absoluteFilePath()).removeRecursively();
    }
  }
}

bool releaseLock(const QString &dir) {
  bool free = true;
  for (const QFileInfo &info : listings(dir, ".lck")) {
    QFile f(info.absoluteFilePath());
    QJsonObject lock;
    if (f.open(QIODevice::ReadOnly)) {
      lock = QJsonDocument::fromJson(f.read(64 * 1024)).object();
      f.close();
    }
    const qint64 pid = lock.value("PID").toString().toLongLong();
    // rclone renews its lock every minute (--max-lock 2m). One that ran out
    // long ago was left by a crash, even if another program has that number now.
    const auto expires =
        QDateTime::fromString(lock.value("TimeExpires").toString(), Qt::ISODateWithMs);
    const bool old = expires.isValid() && expires.secsTo(QDateTime::currentDateTime()) > 300;
    // an unreadable lock is half written, or left by a power cut
    const bool held = lock.isEmpty()
                          ? info.lastModified().secsTo(QDateTime::currentDateTime()) < 120
                          : !old && alive(pid);
    if (held) {
      free = false;
      continue;
    }
    // Expired, not deleted: rclone then knows that the last run broke off and
    // goes back to the "-old" listings. After only one sync there are none
    // yet; the current ones are then still those of that sync.
    for (const QString &side : {QStringLiteral(".path1.lst"), QStringLiteral(".path2.lst")}) {
      for (const QFileInfo &l : listings(dir, side)) {
        QFile::copy(l.absoluteFilePath(), l.absoluteFilePath() + "-old"); // never overwrites
      }
    }
    lock.insert("TimeExpires", "2000-01-01T00:00:00Z");
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
      f.write(QJsonDocument(lock).toJson(QJsonDocument::Compact));
    }
  }
  return free;
}

// --------------------------------------------------------------- run --

QString trash(const Mirror::Plan &plan, int side, const QString &stamp, bool buckets) {
  if (side == 1) {
    return Mirror::trashFor({plan.sourceRemote, plan.sourcePath}, stamp, buckets);
  }
  return plan.targets.isEmpty() ? QString()
                                : Mirror::trashFor(plan.targets.first(), stamp, buckets);
}

QStringList args(const Mirror::Plan &plan, const RunOptions &o) {
  if (plan.targets.size() != 1 || o.stateDir.isEmpty()) {
    return {};
  }
  QStringList l{"bisync", Mirror::remotePath(plan.sourceRemote, plan.sourcePath),
                Mirror::targetPath(plan.targets.first())};
  l << "--workdir" << o.stateDir;
  l << "--resilient" << "--recover" << "--max-lock" << "2m"; // carry on after a broken run
  // changed on both sides: the newer keeps the name, the other is kept beside it
  l << "--conflict-resolve" << "newer" << "--conflict-loser" << "num"
    << "--conflict-suffix" << "conflict" << "--suffix-keep-extension";
  l << "--max-delete" << "50"; // percent: more missing files than that stop the run
  l << "--create-empty-src-dirs";
  if (o.first) {
    l << "--resync" << "--resync-mode" << "newer";
  }
  if (o.force) {
    l << "--force";
  }
  // The first sync replaces the older of two different files: never without a copy.
  if (plan.mode != Mirror::DeleteMode::Delete || o.first) {
    l << "--backup-dir1" << trash(plan, 1, o.stamp, o.buckets1);
    l << "--backup-dir2" << trash(plan, 2, o.stamp, o.buckets2);
  }
  l << Mirror::filterArgs(plan);
  // half a file that a crash left behind must not travel to the other side
  l << "--exclude=*." + QString("[0-9a-f]").repeated(8) + ".partial";
  if (o.dryRun) {
    l << "--dry-run";
  }
  // LogReader needs the plain log, and bisync gives up when files may not be
  // replaced: whatever the user's own rclone options say
  l << "--log-file=" << "--use-json-log=false" << "--log-format" << "date,time"
    << "--ignore-existing=false" << "--immutable=false";
  l << "--color" << "NEVER" << "--verbose" << RcloneCommands::statsArgs();
  return l;
}

bool harmless(const Result &r, const Mirror::Plan &plan) {
  return plan.mode == Mirror::DeleteMode::Trash &&
         (r.stop == Stop::AllChanged || r.stop == Stop::ManyDeleted) &&
         r.changed - r.moved <= 20 && r.deleted - r.moved <= 5; // both sides together
}

// --------------------------------------------------------------- log --

namespace {
QString baseName(const QString &path) {
  return path.mid(qMax(path.lastIndexOf('/'), path.lastIndexOf('\\')) + 1);
}

// The name that is a file on one side and a folder on the other, or "".
QString clash(const QString &error) {
  static const QRegularExpression overFolder(
      "^(.*?)(?:\\.[0-9a-f]{8}\\.partial)?: .*can't move object - incompatible remotes$");
  // the last text is how Windows says that a folder on the way is a file
  static const QRegularExpression inFile(
      "^(.*)/[^/]*: Failed to copy: .*mkdir (.*): "
      "(?:not a directory|The system cannot find the path specified\\.)$");
  static const QRegularExpression rename("rename failed for (.*): is a directory not a file$");
  if (const auto m = overFolder.match(error); m.hasMatch()) {
    return m.captured(1);
  }
  if (const auto m = inFile.match(error); m.hasMatch()) {
    // "x/deep/in.txt" and "/cloud/Work/x": the file is x
    const QString at = QString(m.captured(2)).replace('\\', '/');
    QString name = m.captured(1);
    while (!at.endsWith('/' + name) && name.contains('/')) {
      name.truncate(name.lastIndexOf('/'));
    }
    return at.endsWith('/' + name) ? name : QString();
  }
  // Windows only says "denied" for a file that should replace a folder, as for
  // a file it may not touch: look what is there
  static const QRegularExpression denied(
      "^(.*?)\\.[0-9a-f]{8}\\.partial: partial file rename failed: rename .*\\.partial (.*): "
      "Access is denied\\.$");
  if (const auto m = denied.match(error); m.hasMatch()) {
    QString target = QString(m.captured(2)).replace('\\', '/');
    if (target.startsWith("//?/")) {
      target.remove(0, 4);
    }
    return QFileInfo(target).isDir() ? m.captured(1) : QString();
  }
  const auto m = rename.match(error);
  return m.hasMatch() ? baseName(m.captured(1)) : QString();
}
} // namespace

void LogReader::add(QStringList &names, int &count, const QString &name) {
  if (mRetries && names.contains(name)) {
    return;
  }
  ++count;
  if (names.size() < Result::kNames) {
    names << name;
  }
}

void LogReader::line(const QString &text) {
  // "2026/12/22 16:00:35 INFO  : gd1.txt: Copied (new)"
  static const QRegularExpression head(
      R"(^\d{4}/\d\d/\d\d \d\d:\d\d:\d\d (INFO|NOTICE|ERROR|CRITICAL)\s*:? ?(.*)$)");
  Result &r = mResult;
  if (text.contains("unknown flag:") || text.contains("unknown command \"bisync\"")) {
    r.stop = Stop::OldRclone;
    return;
  }
  const auto h = head.match(text);
  if (!h.hasMatch()) {
    return; // progress
  }
  const QString level = h.captured(1);
  QString body = h.captured(2);
  // rclone's last words, as a notice
  static const QRegularExpression end(
      R"(^Failed to bisync(?: with \d+ errors)?: (?:last error was: )?)");
  const auto last = level == "NOTICE" ? end.match(body) : QRegularExpressionMatch();
  if (last.hasMatch()) {
    body = body.mid(last.capturedLength());
  }

  if (level == "NOTICE" && body.startsWith("WARNING: ") &&
      body.endsWith("at least one remote does not support modtimes.")) {
    r.noDates = true;
    return;
  }

  if (level == "ERROR" || level == "CRITICAL" || last.hasMatch()) {
    static const QRegularExpression many(
        R"(^Safety abort: too many deletes \(>\d+%, (\d+) of (\d+)\b.*\) on Path([12]) )");
    static const QRegularExpression all(R"(^Safety abort: all files were changed on Path([12]) )");
    static const QRegularExpression empty(
        R"(^(?:Empty current|Bisync critical error: empty current) Path([12]) listing)");
    QRegularExpressionMatch m;
    mRetries = true;
    if ((m = many.match(body)).hasMatch()) {
      if (r.stop != Stop::ManyDeleted) { // both sides: the first is shown
        r.stop = Stop::ManyDeleted;
        r.missing = m.captured(1).toInt();
        r.total = m.captured(2).toInt();
        r.side = m.captured(3).toInt();
      }
    } else if ((m = all.match(body)).hasMatch()) {
      r.side = r.stop == Stop::AllChanged ? 0 : m.captured(1).toInt(); // 0: both sides
      r.stop = Stop::AllChanged;
    } else if ((m = empty.match(body)).hasMatch()) {
      r.stop = Stop::EmptySide;
      r.side = m.captured(1).toInt();
    } else if (body.contains("prior lock file found")) {
      r.stop = Stop::Busy;
    } else if (body.contains("cannot find prior Path1 or Path2 listings")) {
      r.stop = Stop::FirstNeeded;
    } else if (r.stop == Stop::None && body.contains("error reading source root directory") &&
               body.contains("directory not found")) {
      r.stop = Stop::Missing;
    } else if (static const QRegularExpression open(
                   "^(.*?): .*(being used by another process|has locked a portion of the file)");
               (m = open.match(body)).hasMatch()) {
      if (r.openFiles.size() < 5 && !r.openFiles.contains(m.captured(1))) {
        r.openFiles << m.captured(1);
      }
    } else if (const QString name = clash(body); !name.isEmpty()) {
      if (r.clashes.size() < 5 && !r.clashes.contains(name)) {
        r.clashes << name;
      }
    } else {
      static const QRegularExpression saidAlready(
          "^(Bisync (critical error|aborted)|bisync aborted|too many deletes|all files were "
          "changed|There were errors while building listings)|"
          ": not deleting (files|directories) as there were IO errors$|"
          ": file not in ");
      if (r.errors.size() < 5 && !r.errors.contains(body) && !saidAlready.match(body).hasMatch()) {
        r.errors << body;
      }
    }
    return;
  }

  // "- Path1             File is new                    - new.txt"
  if (body.startsWith("- ")) {
    static const QRegularExpression copying(
        R"(^- Path[12]\s+(?:Do queued copies to|Resync is copying files to)\s+- Path([12])$)");
    static const QRegularExpression both(R"(^- WARNING\s+New or changed in both paths\s+- (.*)$)");
    static const QRegularExpression renamed(R"(^- Path[12]\s+Renaming Path[12] copy\s+- (.*)$)");
    static const QRegularExpression found(
        R"(^- Path([12])\s+File (is new|was deleted)\s+- (.*)$)");
    QRegularExpressionMatch m;
    if ((m = found.match(body)).hasMatch()) {
      const int side = m.captured(1).toInt() - 1;
      const bool isNew = m.captured(2) == "is new";
      const QString name = baseName(m.captured(3));
      if (int &match = (isNew ? mGone : mNew)[side][name]; match > 0) {
        --match;
        ++r.moved;
      } else {
        ++(isNew ? mNew : mGone)[side][name];
      }
    } else if ((m = copying.match(body)).hasMatch()) {
      mTo = m.captured(1).toInt();
    } else if ((m = both.match(body)).hasMatch()) {
      mConflict = m.captured(1);
    } else if ((m = renamed.match(body)).hasMatch() && !mConflict.isEmpty()) {
      const QString copy = baseName(m.captured(1));
      mCopies.insert(mConflict.left(mConflict.lastIndexOf('/') + 1) + copy);
      const QString start = mConflict + " · ";
      if (!r.kept.isEmpty() && r.kept.last().startsWith(start)) {
        r.kept.last() += " · " + copy; // neither was newer: both have a new name
      } else {
        add(r.kept, r.keptCount, start + copy);
      }
    }
    return;
  }

  static const QRegularExpression counts(
      R"(^Path[12]:\s+\d+ changes:\s+(\d+) new,\s+(\d+) modified,\s+(\d+) deleted$)");
  if (const auto m = counts.match(body); m.hasMatch()) {
    r.changed += m.captured(1).toInt() + m.captured(2).toInt();
    r.deleted += m.captured(3).toInt();
    return;
  }

  // "name: what happened"; the name may hold ": " itself, so the last one counts
  static const QRegularExpression file(
      R"(^(.*): (?:((?:Multi-thread )?Copied \(.*\)|Skipped copy as --dry-run is set.*)|)"
      R"((Moved into backup dir|Deleted|Skipped (?:move into backup dir|delete) as --dry-run is set.*)|)"
      R"((Skipped rename as --dry-run is set.*))$)");
  const auto m = file.match(body);
  if (!m.hasMatch()) {
    return;
  }
  const QString name = m.captured(1);
  if (!m.captured(4).isEmpty()) {
    if (name == mConflict) {
      add(r.kept, r.keptCount, name);
    }
  } else if (mTo == 0) {
    // a check of possible conflicts: nothing is copied yet
  } else if (!m.captured(2).isEmpty()) {
    if (mCopies.contains(name)) {
      return;
    }
    mTo == 2 ? add(r.sent, r.sentCount, name) : add(r.received, r.receivedCount, name);
  } else {
    mTo == 2 ? add(r.trash2, r.trash2Count, name) : add(r.trash1, r.trash1Count, name);
  }
}

} // namespace TwoWay
