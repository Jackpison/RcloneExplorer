#include "mirror.h"
#include "rclone_commands.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

namespace Mirror {

QString trashDir() { return QStringLiteral("_SyncTrash"); }
QString stampFormat() { return QStringLiteral("yyyy-MM-dd_HHmmss"); }

QString Plan::title() const {
  if (localSource()) {
    return QDir::toNativeSeparators(sourcePath);
  }
  return sourcePath.isEmpty() ? sourceRemote : sourcePath;
}

QString remotePath(const QString &remote, const QString &path) {
  return remote.isEmpty() ? path : remote + ":" + path;
}

QString targetPath(const Target &t) { return remotePath(t.remote, t.path); }

QString cleanLocalPath(const QString &path) {
  // a full path never starts with a space, but a folder's name may end in one
  static const QRegularExpression outside("^\\s+|(?<=/)\\s+$");
  const QString p = QDir::fromNativeSeparators(path).remove(outside);
  return p.isEmpty() ? QString() : QDir::cleanPath(p);
}

bool isLocalPath(const QString &path) {
  if (path.isEmpty() || path.startsWith(':') || path.startsWith('-')) {
    return false; // ":..." is a Qt resource or an rclone backend, never a disk
  }
#ifdef Q_OS_WIN
  // C:/folder or //server/share
  const bool drive = path.size() >= 3 && path[0].isLetter() && path[1] == ':' && path[2] == '/';
  return drive || (path.startsWith("//") && path.size() > 2);
#else
  return path.startsWith('/');
#endif
}

bool bucketStorage(const QString &type) {
  // Swift and Oracle accept the name, so their trash stays at the top level.
  static const QStringList types{"s3",        "b2",    "google cloud storage",
                                 "azureblob", "storj", "tardigrade",
                                 "qingstor",  // and one that joins other remotes:
                                 "combine"};
  return types.contains(type);
}

QString trashRoot(const Target &t, bool buckets) {
  if (!t.local()) {
    return remotePath(t.remote, buckets ? t.path.section('/', 0, 0) + "/" + trashDir()
                                        : trashDir());
  }
  return QDir(QFileInfo(t.path).path()).filePath(trashDir());
}

QString trashFor(const Target &t, const QString &stamp, bool buckets) {
  if (!t.local() && buckets) {
    const QString rest = t.path.section('/', 1); // empty for a whole bucket
    return trashRoot(t, true) + "/" + stamp + (rest.isEmpty() ? QString() : "/" + rest);
  }
  if (!t.local()) {
    return remotePath(t.remote, trashDir() + "/" + stamp + (t.path.isEmpty() ? QString() : "/" + t.path));
  }
  return QDir(trashRoot(t)).filePath(stamp + "/" + QFileInfo(t.path).fileName());
}

QString cleanPath(const QString &path, bool *ok) {
  QStringList parts;
  const QStringList raw = QString(path).replace('\\', '/').split('/');
  for (const QString &segment : raw) {
    const QString s = segment.trimmed();
    if (s.isEmpty() || s == ".") {
      continue;
    }
    if (s == "..") {
      if (ok) {
        *ok = false;
      }
      return QString();
    }
    parts << segment; // clouds allow spaces at the ends: "Work " is not "Work"
  }
  if (ok) {
    *ok = true;
  }
  return parts.join('/');
}

QStringList cleanExcludes(const QStringList &in, QString *error) {
  QStringList out;
  QSet<QString> seen;
  for (const QString &raw : in) {
    const QString e = raw.trimmed();
    if (e.isEmpty() || e.startsWith('#') || seen.contains(e)) {
      continue;
    }
    if (e.size() > 200) {
      if (error) {
        *error = QObject::tr("The pattern \"%1…\" is too long.").arg(e.left(30));
      }
      return {};
    }
    if (e.count('[') != e.count(']') || e.count('{') != e.count('}')) {
      if (error) {
        *error = QObject::tr("The pattern \"%1\" has an unmatched bracket.").arg(e);
      }
      return {};
    }
    seen.insert(e);
    out << e;
  }
  if (out.size() > 50) {
    if (error) {
      *error = QObject::tr("Use at most 50 patterns.");
    }
    return {};
  }
  if (error) {
    error->clear();
  }
  return out;
}

namespace {

QString firstSegment(const QString &path) { return path.section('/', 0, 0); }
QString shown(const QString &path) { return path.isEmpty() ? QStringLiteral("/") : path; }

// Same folder, or one inside the other. Remote names and paths are compared
// without case: several cloud services treat names case-insensitively.
bool overlaps(const QString &a, const QString &b) {
  const QString x = a.toLower(), y = b.toLower();
  if (x.isEmpty() || y.isEmpty()) {
    return true; // the whole remote contains everything
  }
  return x == y || x.startsWith(y + "/") || y.startsWith(x + "/");
}

// The same folder as rclone sees it: symbolic links and junctions resolved,
// when the folder already exists.
// A folder that does not exist yet is resolved through its nearest existing
// parent, so "link/new" is seen inside the folder "link" points to.
QString resolved(const QString &localPath) {
  QString path = localPath, rest;
  while (!path.isEmpty()) {
    const QString real = QFileInfo(path).canonicalFilePath();
    if (!real.isEmpty()) {
      return rest.isEmpty() ? real : QDir::cleanPath(real + "/" + rest);
    }
    const QFileInfo fi(path);
    const QString parent = fi.path();
    if (parent == path || fi.fileName().isEmpty()) {
      break;
    }
    rest = rest.isEmpty() ? fi.fileName() : fi.fileName() + "/" + rest;
    path = parent;
  }
  return localPath;
}

bool localOverlaps(const QString &a, const QString &b) {
  return overlaps(a, b) || overlaps(resolved(a), resolved(b));
}

bool sameFolder(const QString &a, const QString &b) {
  return a.compare(b, Qt::CaseInsensitive) == 0;
}

} // namespace

QString protectedFolder(const QString &localPath, bool twoWay) {
  if (localPath.isEmpty()) {
    return QString();
  }
  QStringList guarded; // never a destination themselves; folders inside are fine
  guarded << QStandardPaths::standardLocations(QStandardPaths::HomeLocation);
  if (!twoWay) {
    for (auto l : {QStandardPaths::DesktopLocation, QStandardPaths::DocumentsLocation,
                   QStandardPaths::DownloadLocation, QStandardPaths::PicturesLocation,
                   QStandardPaths::MusicLocation, QStandardPaths::MoviesLocation}) {
      guarded << QStandardPaths::standardLocations(l);
    }
  }
#ifdef Q_OS_WIN
  for (const char *env : {"SystemRoot", "ProgramFiles", "ProgramFiles(x86)", "ProgramData",
                          "APPDATA", "LOCALAPPDATA", "OneDrive", "PUBLIC"}) {
    guarded << qEnvironmentVariable(env);
  }
#else
  for (const char *dir : {"/bin", "/boot", "/dev", "/etc", "/home", "/lib", "/lib32", "/lib64",
                          "/mnt", "/media", "/opt", "/proc", "/root", "/run", "/sbin", "/srv",
                          "/sys", "/tmp", "/usr", "/var", "/Applications", "/Library",
                          "/System", "/Users", "/Volumes", "/private"}) {
    guarded << dir;
  }
#endif
  const QString home = cleanLocalPath(QDir::homePath());
  for (const QString &path : {localPath, resolved(localPath)}) {
    if (QDir(path).isRoot()) {
      return QDir::toNativeSeparators(path); // a whole drive
    }
    for (const QString &g : std::as_const(guarded)) {
      const QString c = cleanLocalPath(g);
      if (!c.isEmpty() && (sameFolder(path, c) || sameFolder(path, resolved(c)))) {
        return QDir::toNativeSeparators(c);
      }
    }
    // a folder that holds the home folder, such as C:\Users
    if (!home.isEmpty() && home.toLower().startsWith(path.toLower() + "/")) {
      return QDir::toNativeSeparators(path);
    }
  }
  return QString();
}

namespace {

// Every folder a mirror changes: its destinations, and its source when it
// works both ways.
QList<Target> written(const Plan &plan) {
  QList<Target> l = plan.targets;
  if (plan.twoWay) {
    l.prepend({plan.sourceRemote, plan.sourcePath});
  }
  return l;
}

bool samePlace(const Target &a, const Target &b) { // or one inside the other
  if (a.remote.compare(b.remote, Qt::CaseInsensitive) != 0) {
    return false;
  }
  return a.local() ? localOverlaps(a.path, b.path) : overlaps(a.path, b.path);
}

QString placeName(const Target &t) { return t.local() ? QObject::tr("this PC") : t.remote; }

// What only a mirror that works both ways must meet.
QString validateTwoWay(const Plan &plan) {
  if (plan.targets.size() != 1) {
    return QObject::tr("Both ways links exactly two folders. Choose one other folder.");
  }
  if (plan.mode == DeleteMode::Keep) {
    return QObject::tr("Both ways needs a trash folder, or deletes files on the other side.");
  }
  if (plan.localSource()) { // it is changed too, like a destination
    if (QDir(plan.sourcePath).isRoot() || QFileInfo(plan.sourcePath).fileName().isEmpty()) {
      return QObject::tr("Choose a folder on this PC, not a whole drive.");
    }
    const QString guarded = protectedFolder(plan.sourcePath, true);
    if (!guarded.isEmpty()) {
      return QObject::tr("%1 cannot be kept the same both ways. Choose or create a folder "
                         "inside it.").arg(guarded);
    }
  }
  // rclone names its memory after both paths, and a file name has a limit
  const auto length = [](const QString &p) {
    return qMax(p.size(), p.toUtf8().size());
  };
  if (length(remotePath(plan.sourceRemote, plan.sourcePath)) +
          length(targetPath(plan.targets.first())) > 220) {
    return QObject::tr("The two folder paths are too long together. Choose folders with "
                       "shorter paths.");
  }
  return QString();
}

} // namespace

QString validate(const Plan &plan, const QList<Plan> &others) {
  if (plan.localSource()) {
    if (!isLocalPath(plan.sourcePath)) {
      return QObject::tr("Choose the folder to mirror.");
    }
    if (plan.sourcePath.split('/').contains(trashDir(), Qt::CaseInsensitive) ||
        resolved(plan.sourcePath).split('/').contains(trashDir(), Qt::CaseInsensitive)) {
      return QObject::tr("The %1 folder cannot be mirrored.").arg(trashDir());
    }
  } else if (plan.sourceRemote.startsWith('-')) {
    return QObject::tr("\"%1\" is not a valid remote name.").arg(plan.sourceRemote);
  } else if (firstSegment(plan.sourcePath).compare(trashDir(), Qt::CaseInsensitive) == 0) {
    return QObject::tr("The %1 folder cannot be mirrored.").arg(trashDir());
  }
  if (plan.targets.isEmpty()) {
    return QObject::tr("Switch on at least one destination.");
  }
  if (plan.twoWay) {
    const QString problem = validateTwoWay(plan);
    if (!problem.isEmpty()) {
      return problem;
    }
  }
  QList<Target> seen;
  for (const Target &t : plan.targets) {
    if (t.local()) {
      if (t.path.isEmpty()) {
        return QObject::tr("Choose the folder on this PC.");
      }
      if (!isLocalPath(t.path)) {
        return QObject::tr("Choose the full path of the folder on this PC, for example "
                           "C:\\Backups\\Photos.");
      }
      if (QDir(t.path).isRoot() || QFileInfo(t.path).fileName().isEmpty()) {
        return QObject::tr("Choose a folder on this PC, not a whole drive.");
      }
      if (t.path.split('/').contains(trashDir(), Qt::CaseInsensitive) ||
          resolved(t.path).split('/').contains(trashDir(), Qt::CaseInsensitive)) {
        return QObject::tr("The %1 folder cannot be a destination.").arg(trashDir());
      }
      const QString guarded = protectedFolder(t.path, plan.twoWay);
      if (!guarded.isEmpty()) {
        return QObject::tr("%1 cannot be a destination: a mirror removes everything in it that "
                           "is not in the mirrored folder. Choose or create a folder inside it, "
                           "for example %2.")
            .arg(guarded, QDir::toNativeSeparators(
                              QDir(t.path).filePath(QObject::tr("Mirror"))));
      }
    } else if (t.remote.startsWith('-')) {
      return QObject::tr("\"%1\" is not a valid remote name.").arg(t.remote);
    } else if (t.path.isEmpty() && plan.mode != DeleteMode::Keep && !plan.twoWay) {
      return QObject::tr("Choose a destination folder on %1. At the top level, this mirror could "
                         "remove everything else there.").arg(t.remote);
    } else if (firstSegment(t.path).compare(trashDir(), Qt::CaseInsensitive) == 0) {
      return QObject::tr("The %1 folder cannot be a destination.").arg(trashDir());
    }
    if (samePlace(t, {plan.sourceRemote, plan.sourcePath})) {
      return QObject::tr("On %1, the destination \"%2\" overlaps the folder being mirrored.")
          .arg(placeName(t), shown(QDir::toNativeSeparators(t.path)));
    }
    for (const Target &o : seen) {
      if (samePlace(o, t)) {
        return QObject::tr("On %1, \"%2\" and \"%3\" overlap. Use separate folders.")
            .arg(placeName(t), shown(o.path), shown(t.path));
      }
    }
    seen << t;
  }
  for (const Plan &other : others) {
    if (other.id == plan.id) {
      continue;
    }
    for (const Target &t : written(plan)) {
      for (const Target &o : written(other)) {
        if (samePlace(o, t)) {
          return QObject::tr("On %1, \"%2\" overlaps the mirror of %3, which uses \"%4\". "
                             "One would delete the other's files, so use separate folders.")
              .arg(placeName(t), shown(t.path), other.title(), shown(o.path));
        }
      }
    }
  }
  return QString();
}

QString feedsOtherMirror(const Plan &plan, const QList<Plan> &others) {
  for (const Target &t : written(plan)) {
    for (const Plan &other : others) {
      const bool hit = other.id != plan.id && samePlace({other.sourceRemote, other.sourcePath}, t);
      if (hit) {
        const QString where = t.local() ? QDir::toNativeSeparators(t.path)
                                        : remotePath(t.remote, t.path);
        return QObject::tr("%1 is also the folder that the mirror of %2 copies from. Every "
                           "sync of this mirror changes what that mirror copies, and with "
                           "\"delete\" or \"trash\" it can remove files there.")
            .arg(where, other.title());
      }
    }
  }
  return QString();
}

QStringList filterArgs(const Plan &plan, bool sourceBuckets) {
  QStringList l;
  if (!plan.exportGoogleDocs) {
    l << "--drive-skip-gdocs"; // only affects Google Drive remotes
  }
  // never copy the trash of an earlier mirror when a whole remote is mirrored
  l << "--exclude=/" + trashDir() + "/**";
  if (sourceBuckets && plan.sourcePath.isEmpty()) {
    l << "--exclude=/*/" + trashDir() + "/**"; // there, every bucket has its own
  }
  for (const QString &e : plan.exclude) {
    l << "--exclude=" + e;
  }
  return l;
}

QStringList syncArgs(const Plan &plan, const Target &target, const RunOptions &o) {
  QStringList l{plan.mode == DeleteMode::Keep ? QStringLiteral("copy")
                                              : QStringLiteral("sync")};
  l << remotePath(plan.sourceRemote, plan.sourcePath) << targetPath(target);
  l << "--create-empty-src-dirs";
  if (plan.mode == DeleteMode::Trash) {
    l << "--backup-dir" << trashFor(target, o.stamp, o.targetBuckets);
  }
  l << filterArgs(plan, o.sourceBuckets);
  if (!o.reportFile.isEmpty()) {
    l << "--combined" << o.reportFile;
  }
  if (o.dryRun) {
    l << "--dry-run";
  }
  l << "--verbose" << RcloneCommands::statsArgs();
  return l;
}

Changes parseReport(const QByteArray &report, DeleteMode mode) {
  Changes c;
  const QList<QByteArray> lines = report.split('\n');
  for (QByteArray line : lines) {
    if (line.endsWith('\r')) {
      line.chop(1);
    }
    if (line.size() < 3 || line.at(1) != ' ') {
      continue;
    }
    const QString path = QString::fromUtf8(line.mid(2));
    switch (line.at(0)) {
    case '+':
      c.added << path;
      break;
    case '*':
      c.updated << path;
      break;
    case '-':
      if (mode != DeleteMode::Keep) {
        c.removed << path;
      }
      break;
    default:
      break;
    }
  }
  return c;
}

QStringList oldSnapshots(const QStringList &names, const QDateTime &cutoff) {
  static const QRegularExpression rx(R"(^\d{4}-\d{2}-\d{2}_\d{6}$)");
  QStringList out;
  for (const QString &n : names) {
    if (!rx.match(n).hasMatch()) {
      continue;
    }
    const QDateTime t = QDateTime::fromString(n, stampFormat());
    if (t.isValid() && t < cutoff) {
      out << n;
    }
  }
  out.sort();
  return out;
}

namespace {
QString modeName(DeleteMode m) {
  return m == DeleteMode::Delete ? "delete" : m == DeleteMode::Keep ? "keep" : "trash";
}
DeleteMode modeFrom(const QString &s) {
  return s == "delete" ? DeleteMode::Delete : s == "keep" ? DeleteMode::Keep : DeleteMode::Trash;
}
} // namespace

QJsonArray toJson(const QList<Plan> &plans) {
  QJsonArray a;
  for (const Plan &p : plans) {
    QJsonArray targets;
    for (const Target &t : p.targets) {
      targets.append(QJsonObject{{"remote", t.remote}, {"path", t.path}});
    }
    QJsonObject o{{"id", p.id.toString(QUuid::WithoutBraces)},
                  {"sourceRemote", p.sourceRemote},
                  {"sourcePath", p.sourcePath},
                  {"targets", targets},
                  {"exclude", QJsonArray::fromStringList(p.exclude)},
                  {"mode", modeName(p.mode)},
                  {"exportGoogleDocs", p.exportGoogleDocs}};
    if (p.twoWay) {
      // Not under "targets": versions before 5.7 would run it one way and
      // remove what is only on the other side. They see a mirror without a
      // destination and leave it alone.
      o.insert("bothWaysWith", targets);
      o.insert("targets", QJsonArray());
    }
    a.append(o);
  }
  return a;
}

QList<Plan> fromJson(const QJsonArray &array) {
  QList<Plan> plans;
  QSet<QUuid> seenIds;
  for (const QJsonValue &v : array) {
    if (!v.isObject()) {
      continue;
    }
    const QJsonObject o = v.toObject();
    Plan p;
    p.id = QUuid(o.value("id").toString());
    if (p.id.isNull() || seenIds.contains(p.id)) {
      p.id = QUuid::createUuid();
    }
    seenIds.insert(p.id);
    p.sourceRemote = o.value("sourceRemote").toString();
    const QString sp = o.value("sourcePath").toString();
    bool sourceOk = true;
    p.sourcePath =
        p.sourceRemote.isEmpty() ? cleanLocalPath(sp) : cleanPath(sp, &sourceOk);
    if (!sourceOk) {
      continue;
    }
    p.twoWay = o.contains("bothWaysWith");
    bool targetsBad = false;
    for (const QJsonValue &tv : o.value(p.twoWay ? "bothWaysWith" : "targets").toArray()) {
      const QJsonObject t = tv.toObject();
      const QString remote = t.value("remote").toString();
      const QString path = t.value("path").toString();
      bool targetOk = true;
      const QString cleaned =
          remote.isEmpty() ? cleanLocalPath(path) : cleanPath(path, &targetOk);
      if (!targetOk) {
        targetsBad = true;
        continue;
      }
      p.targets << Target{remote, cleaned};
    }
    if (targetsBad && p.targets.isEmpty()) {
      continue;
    }
    for (const QJsonValue &e : o.value("exclude").toArray()) {
      p.exclude << e.toString();
    }
    p.mode = modeFrom(o.value("mode").toString());
    if (p.twoWay && p.mode == DeleteMode::Keep) {
      p.mode = DeleteMode::Trash;
    }
    p.exportGoogleDocs = o.value("exportGoogleDocs").toBool();
    if (!p.sourceRemote.isEmpty() || !p.sourcePath.isEmpty()) {
      plans << p;
    }
  }
  return plans;
}

} // namespace Mirror
