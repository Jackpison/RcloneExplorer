// Mirrors that work both ways. The first half needs nothing; the second half
// syncs real folders with a real rclone (RCLONE_EXE, or "rclone" on the PATH)
// and is skipped without one.
#include "two_way.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using Mirror::DeleteMode;
using Mirror::Plan;
using TwoWay::Stop;

namespace {
Plan pcAndCloud() {
  Plan p;
  p.id = QUuid::createUuid();
#ifdef Q_OS_WIN
  p.sourcePath = "D:/Sync/Google Drive";
#else
  p.sourcePath = "/data/Sync/Google Drive";
#endif
  p.targets = {{"gd", QString()}};
  p.twoWay = true;
  return p;
}
TwoWay::Result read(const QStringList &bodies, const QString &level = "INFO  ") {
  TwoWay::LogReader r;
  for (const QString &b : bodies) {
    r.line(b.startsWith("20") ? b : "2026/12/22 16:00:35 " + level + ": " + b);
  }
  return r.result();
}
} // namespace

class TestTwoWay : public QObject {
  Q_OBJECT

  QString mRclone;
  std::unique_ptr<QTemporaryDir> mDir;
  Plan mPlan;
  int mStamp = 0;

  QString path(const QString &p) const { return mDir->filePath(p); }
  void write(const QString &file, const QByteArray &text, int minutesAgo = 0) {
    QVERIFY(QDir().mkpath(QFileInfo(path(file)).path()));
    QFile f(path(file));
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(text);
    f.flush();
    QVERIFY(f.setFileTime(QDateTime::currentDateTime().addSecs(-60 * minutesAgo),
                          QFileDevice::FileModificationTime));
  }
  QByteArray content(const QString &file) const {
    QFile f(path(file));
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(none)");
  }
  bool there(const QString &file) const { return QFileInfo::exists(path(file)); }
  QStringList names(const QString &dir) const {
    return QDir(path(dir)).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden,
                                     QDir::Name);
  }
  QString state() const { return TwoWay::stateDir(path("data"), mPlan); }
  QStringList command(bool dry = false, bool force = false) {
    TwoWay::RunOptions o;
    o.dryRun = dry;
    o.force = force;
    o.first = TwoWay::needsFirstSync(state());
    o.stamp = QString("2026-12-22_1600%1").arg(++mStamp, 2, 10, QChar('0'));
    o.stateDir = state();
    QStringList config{"--config", path("rclone.conf")};
#ifdef Q_OS_MACOS
    // a real copy, not an instant "clone" of the file. In every run: rclone
    // keeps another memory for other options.
    config << "--local-no-clone";
#endif
    return config + TwoWay::args(mPlan, o);
  }
  // one sync or check; returns what the app would show
  TwoWay::Result run(bool dry = false, bool force = false, int *code = nullptr) {
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(mRclone, command(dry, force));
    p.waitForFinished(60000);
    TwoWay::LogReader reader;
    const QList<QByteArray> lines = p.readAll().split('\n');
    for (const QByteArray &l : lines) {
      reader.line(QString::fromUtf8(l).trimmed());
    }
    if (code) {
      *code = p.exitCode();
    }
    if (p.exitCode() != 0 && reader.result().stop == Stop::None) {
      qWarning() << lines;
    }
    return reader.result();
  }
  // "2 sent, 1 received, 0 trash, 0 kept"
  static QString counts(const TwoWay::Result &r) {
    return QString("%1 sent, %2 received, %3 trash, %4 kept")
        .arg(r.sentCount).arg(r.receivedCount).arg(r.trashCount()).arg(r.keptCount);
  }

private slots:
  void initTestCase() {
    mRclone = qEnvironmentVariable("RCLONE_EXE");
    if (mRclone.isEmpty()) {
      mRclone = QStandardPaths::findExecutable("rclone");
    }
  }

  // ---------------------------------------------------------- the plan

  void savedAndLoaded() {
    Plan p = pcAndCloud();
    p.targets = {{"gd", "Work"}};
    p.exclude = QStringList{"*.tmp"};
    const auto back = Mirror::fromJson(Mirror::toJson({p}));
    QCOMPARE(back.size(), 1);
    QVERIFY(back[0].twoWay);
    QCOMPARE(back[0].id, p.id);
    QCOMPARE(back[0].targets.size(), 1);
    QCOMPARE(back[0].targets[0].path, QString("Work"));
    QCOMPARE(back[0].exclude, p.exclude);
    QCOMPARE(Mirror::validate(back[0], back), QString());
  }

  // An older version knows nothing of "both ways". It must not find a
  // destination, or it would remove what is only on the other side.
  void olderVersionsLeaveItAlone() {
    const QJsonObject o = Mirror::toJson({pcAndCloud()}).first().toObject();
    QVERIFY(o.value("targets").toArray().isEmpty());
    QCOMPARE(o.value("bothWaysWith").toArray().size(), 1);
    // and what it saves again asks for a folder here, instead of running
    QJsonObject old = o;
    old.remove("bothWaysWith");
    const auto back = Mirror::fromJson({old});
    QCOMPARE(back.size(), 1);
    QVERIFY(!back[0].twoWay);
    QVERIFY(!Mirror::validate(back[0], back).isEmpty());
  }

  void oneWayMirrorsAreUnchanged() {
    Plan p = pcAndCloud();
    p.twoWay = false;
    p.targets = {{"gd", "Work"}, {"box", "Work"}};
    const QJsonObject o = Mirror::toJson({p}).first().toObject();
    QVERIFY(!o.contains("bothWaysWith"));
    QCOMPARE(o.value("targets").toArray().size(), 2);
    QVERIFY(!Mirror::fromJson({o})[0].twoWay);
  }

  void brokenFilesAreSafe() {
    QJsonObject o = Mirror::toJson({pcAndCloud()}).first().toObject();
    for (const QJsonValue &bad : {QJsonValue(), QJsonValue("yes"), QJsonValue(QJsonArray()),
                                  QJsonValue(QJsonArray{QJsonObject{{"remote", "a"}, {"path", "x"}},
                                                        QJsonObject{{"remote", "b"}, {"path", "x"}}})}) {
      o.insert("bothWaysWith", bad);
      for (const Plan &p : Mirror::fromJson({o})) {
        QVERIFY(!Mirror::validate(p, {}).isEmpty());
        TwoWay::RunOptions r;
        r.stateDir = "/x";
        QVERIFY(TwoWay::args(p, r).isEmpty());
      }
    }
    o = Mirror::toJson({pcAndCloud()}).first().toObject();
    o.insert("mode", "keep"); // does not exist both ways
    QCOMPARE(Mirror::fromJson({o})[0].mode, DeleteMode::Trash);
  }

  void validation() {
    Plan p = pcAndCloud();
    QCOMPARE(Mirror::validate(p, {}), QString()); // the whole cloud is fine
    p.targets << Mirror::Target{"box", "x"};
    QVERIFY(!Mirror::validate(p, {}).isEmpty());
    p = pcAndCloud();
    p.mode = DeleteMode::Keep;
    QVERIFY(!Mirror::validate(p, {}).isEmpty());
    p = pcAndCloud();
    p.sourcePath = QDir::rootPath();
    QVERIFY(!Mirror::validate(p, {}).isEmpty());
    p.sourcePath = QDir::homePath();
    QVERIFY(!Mirror::validate(p, {}).isEmpty());
    p = pcAndCloud();
    p.targets = {{"gd", QString(230, 'x')}};
    QVERIFY(Mirror::validate(p, {}).contains("too long"));
    p.targets = {{"gd", "_SyncTrash/x"}};
    QVERIFY(!Mirror::validate(p, {}).isEmpty());
  }

  void documentsAreAllowedOnlyBothWays() {
    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (docs.isEmpty() || Mirror::cleanLocalPath(docs) == Mirror::cleanLocalPath(QDir::homePath())) {
      QSKIP("no Documents folder of its own here");
    }
    QVERIFY(!Mirror::protectedFolder(docs).isEmpty());
    QCOMPARE(Mirror::protectedFolder(docs, true), QString());
    QVERIFY(!Mirror::protectedFolder(QDir::homePath(), true).isEmpty());
  }

  // both sides are written to, so neither may be another mirror's destination
  void overlapsOnBothSides() {
    const Plan both = pcAndCloud();
    Plan other;
    other.id = QUuid::createUuid();
    other.sourceRemote = "box";
    other.sourcePath = "Photos";
    other.targets = {{QString(), both.sourcePath + "/Photos"}};
    QVERIFY(!Mirror::validate(both, {other}).isEmpty());
    QVERIFY(!Mirror::validate(other, {both}).isEmpty());
    other.targets = {{"gd", "Backup"}};
    QVERIFY(!Mirror::validate(both, {other}).isEmpty());
    QVERIFY(!Mirror::validate(other, {both}).isEmpty());
    other.targets = {{"box2", "Photos"}};
    QCOMPARE(Mirror::validate(both, {other}), QString());
    // another mirror copies from a side: worth a question
    other.sourceRemote = "gd";
    QCOMPARE(Mirror::validate(both, {other}), QString());
    QVERIFY(!Mirror::feedsOtherMirror(both, {other}).isEmpty());
  }

  // ------------------------------------------------------- the command

  void commandLine() {
    Plan p = pcAndCloud();
    TwoWay::RunOptions o;
    o.stamp = "2026-12-22_160000";
    o.stateDir = "/state";
    QStringList a = TwoWay::args(p, o);
    QCOMPARE(a.mid(0, 3), QStringList({"bisync", p.sourcePath, "gd:"}));
    QCOMPARE(a[a.indexOf("--max-delete") + 1], QString("50"));
    QCOMPARE(a[a.indexOf("--backup-dir2") + 1], QString("gd:_SyncTrash/2026-12-22_160000"));
    QVERIFY(a[a.indexOf("--backup-dir1") + 1].endsWith("/Sync/_SyncTrash/2026-12-22_160000/Google Drive"));
    QVERIFY(a.contains("--exclude=/_SyncTrash/**"));
    QVERIFY(a.contains("--drive-skip-gdocs"));
    QVERIFY(a.contains("--log-file=")); // the log is read, whatever the user's options
    for (const char *no : {"--force", "--resync", "--resync-mode", "--dry-run"}) {
      QVERIFY2(!a.contains(no), no);
    }
    p.exportGoogleDocs = true;
    QVERIFY(!TwoWay::args(p, o).contains("--drive-skip-gdocs"));
    p.mode = DeleteMode::Delete;
    QVERIFY(!TwoWay::args(p, o).contains("--backup-dir1"));
    o.first = true; // the older of two different files is replaced: always kept
    QVERIFY(TwoWay::args(p, o).contains("--backup-dir1"));
    QVERIFY(TwoWay::args(p, o).contains("--resync"));
    o.stateDir.clear();
    QVERIFY(TwoWay::args(p, o).isEmpty());
  }

  // ----------------------------------------------------------- the log

  void readsNames() {
    const auto r = read({"- Path1             File is new                                 - a.txt",
                         "- Path2             Do queued copies to                         - Path1",
                         "gd1.txt: Moved (server-side)", "gd1.txt: Copied (new)",
                         "gd2.txt: Moved into backup dir",
                         "- Path1             Do queued copies to                         - Path2",
                         "sub/odd - name: Copied (new).txt: Copied (new)",
                         "big.bin: Multi-thread Copied (new)", "x: y: Deleted",
                         "Bisync successful"});
    QCOMPARE(r.received, QStringList{"gd1.txt"});
    QCOMPARE(r.trash1, QStringList{"gd2.txt"});
    QCOMPARE(r.sent, QStringList({"sub/odd - name: Copied (new).txt", "big.bin"}));
    QCOMPARE(r.trash2, QStringList{"x: y"});
    QVERIFY(r.stop == Stop::None);
  }

  void readsStops() {
    auto r = read({"Safety abort: too many deletes (>50%, 640 of 1204) on Path1 \"D:\\Sync\\\". Run with --force if desired."}, "ERROR ");
    QVERIFY(r.stop == Stop::ManyDeleted);
    QCOMPARE(r.missing, 640);
    QCOMPARE(r.total, 1204);
    QCOMPARE(r.side, 1);
    r = read({"Empty current Path2 listing. Cannot sync to an empty directory: x"}, "ERROR ");
    QVERIFY(r.stop == Stop::EmptySide);
    QCOMPARE(r.side, 2);
    r = read({"Safety abort: all files were changed on Path1 \"a\". Run with --force if desired.",
              "Safety abort: all files were changed on Path2 \"b\". Run with --force if desired."}, "ERROR ");
    QVERIFY(r.stop == Stop::AllChanged);
    QCOMPARE(r.side, 0);
    r = read({"WARNING: ignoring --conflict-resolve newer as at least one remote does not support modtimes."}, "NOTICE");
    QVERIFY(r.noDates && r.stop == Stop::None && r.errors.isEmpty());
    r = read({"2026/12/22 16:00:35 CRITICAL: Error: unknown flag: --resilient"});
    QVERIFY(r.stop == Stop::OldRclone);
    // a file name can't fake a stop: these come as errors only
    r = read({"Safety abort: too many deletes (>50%, 6 of 8) on Path1 x: Copied (new)"});
    QVERIFY(r.stop == Stop::None);
  }

  // Word or Excel has the file open: said once, in words anyone knows
  void readsOpenFiles() {
    TwoWay::LogReader reader;
    const auto feed = [&reader](const char *level, const QString &l) {
      reader.line(QString("2026/12/22 16:00:35 %1: %2").arg(QString(level).leftJustified(6), l));
    };
    feed("INFO", "- Path2             Do queued copies to                         - Path1");
    for (int i = 0; i < 3; ++i) {
      feed("INFO", "other.txt: Copied (replaced existing)");
      feed("ERROR", "a: b.docx: Couldn't delete: remove \\\\?\\C:\\x\\a.docx: The process cannot access "
                    "the file because it is being used by another process.");
      feed("ERROR", "Local file system at //?/C:/x: not deleting files as there were IO errors");
      feed("ERROR", "Local file system at //?/C:/x: not deleting directories as there were IO errors");
    }
    QCOMPARE(reader.result().openFiles, QStringList{"a"});
    QVERIFY(reader.result().errors.isEmpty());
    QCOMPARE(reader.result().receivedCount, 1);
  }

  void longListsAreCut() {
    TwoWay::LogReader reader;
    reader.line("2026/12/22 16:00:35 INFO  : - Path1             Do queued copies to                         - Path2");
    for (int i = 0; i < 5000; ++i) {
      reader.line(QString("2026/12/22 16:00:35 INFO  : f%1: Copied (new)").arg(i));
    }
    QCOMPARE(reader.result().sentCount, 5000);
    QCOMPARE(reader.result().sent.size(), TwoWay::Result::kNames);
  }

  // --------------------------------------------------------- the state

  void stateFollowsWhatIsSynced() {
    Plan p = pcAndCloud();
    const QString a = TwoWay::stateDir("/data", p);
    QCOMPARE(TwoWay::stateDir("/data", p), a);
    p.exclude << "*.tmp";
    const QString b = TwoWay::stateDir("/data", p);
    QVERIFY(b != a);
    p.targets[0].path = "Work";
    QVERIFY(TwoWay::stateDir("/data", p) != b);
  }

  void forgetsOnlyItsOwn() {
    QTemporaryDir d;
    Plan p = pcAndCloud(), q = pcAndCloud();
    const QString mine = TwoWay::stateDir(d.path(), p), theirs = TwoWay::stateDir(d.path(), q);
    p.exclude << "x";
    const QString changed = TwoWay::stateDir(d.path(), p);
    for (const QString &s : {mine, theirs, changed}) {
      QVERIFY(QDir().mkpath(s));
    }
    TwoWay::forget(d.path(), p.id, changed);
    QVERIFY(!QDir(mine).exists());
    QVERIFY(QDir(changed).exists() && QDir(theirs).exists());
    TwoWay::forget(d.path(), QUuid());
    QVERIFY(QDir(changed).exists() && QDir(theirs).exists());
    TwoWay::forget(d.path(), p.id);
    QVERIFY(!QDir(changed).exists() && QDir(theirs).exists());
  }

  // ----------------------------------------- with real folders and rclone

  void init() {
    mDir = std::make_unique<QTemporaryDir>();
    mStamp = 0;
    QVERIFY(QDir().mkpath(path("pc/docs")) && QDir().mkpath(path("cloud")));
    QFile conf(path("rclone.conf"));
    QVERIFY(conf.open(QIODevice::WriteOnly));
    conf.write("[gd]\ntype = alias\nremote = " + path("cloud").toUtf8() + "\n");
    mPlan = Plan();
    mPlan.id = QUuid::createUuid();
    mPlan.sourcePath = path("pc/docs");
    mPlan.targets = {{"gd", QString()}};
    mPlan.twoWay = true;
    // six files the same on both sides after the first sync
    for (int i = 1; i <= 6; ++i) {
      write(QString("pc/docs/pc%1.txt").arg(i), "pc", 60);
    }
  }

  void firstSyncOnlyAdds() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    write("cloud/gd1.txt", "gd", 60);
    write("pc/docs/both.txt", "old", 90);
    write("cloud/both.txt", "newer", 30);
    QVERIFY(TwoWay::needsFirstSync(state()));
    const auto check = run(true);
    QVERIFY(!there("pc/docs/gd1.txt") && !there("cloud/pc1.txt"));
    QVERIFY(TwoWay::needsFirstSync(state())); // a check remembers nothing
    int code = -1;
    const auto r = run(false, false, &code);
    QCOMPARE(code, 0);
    QCOMPARE(counts(r), QString("6 sent, 2 received, 0 trash, 0 kept"));
    QCOMPARE(counts(check), counts(r)); // the check said so
    QCOMPARE(content("pc/docs/both.txt"), QByteArray("newer"));
    QCOMPARE(content("pc/_SyncTrash/2026-12-22_160002/docs/both.txt"), QByteArray("old"));
    QVERIFY(!TwoWay::needsFirstSync(state()));
    QVERIFY(TwoWay::lastSync(state()).isValid());
    QCOMPARE(run().count(), 0);
  }

  // rclone alone never gets past two folders that were empty at the first sync
  void bothEmptyAtFirst() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    for (int i = 1; i <= 6; ++i) {
      QVERIFY(QFile::remove(path(QString("pc/docs/pc%1.txt").arg(i))));
    }
    QVERIFY(QDir().mkpath(path("cloud")));
    int code = -1;
    for (int i = 0; i < 2; ++i) {
      QCOMPARE(run(false, false, &code).count(), 0);
      QCOMPARE(code, 0);
      QVERIFY(!TwoWay::neverSynced(state())); // schedules may go on
      QVERIFY(TwoWay::needsFirstSync(state()));
    }
    write("cloud/new.txt", "new");
    QCOMPARE(run(false, false, &code).receivedCount, 1);
    QCOMPARE(code, 0);
    QVERIFY(!TwoWay::needsFirstSync(state()));
    write("pc/docs/two.txt", "two");
    QCOMPARE(run(false, false, &code).sentCount, 1);
    QCOMPARE(code, 0);
  }

  void changesTravelBothWays() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    run();
    write("pc/docs/pc1.txt", "edited on the pc");
    write("cloud/pc2.txt", "edited in the cloud");
    write("cloud/sub/new: file.txt", "new");
    QVERIFY(QFile::remove(path("pc/docs/pc3.txt")) && QFile::remove(path("cloud/pc4.txt")));
    const auto check = run(true);
    QVERIFY(there("cloud/pc3.txt"));
    int code = -1;
    const auto r = run(false, false, &code);
    QCOMPARE(code, 0);
    QCOMPARE(counts(r), QString("1 sent, 2 received, 2 trash, 0 kept"));
    QCOMPARE(counts(check), counts(r));
    QCOMPARE(content("cloud/pc1.txt"), QByteArray("edited on the pc"));
    QCOMPARE(content("pc/docs/pc2.txt"), QByteArray("edited in the cloud"));
    QVERIFY(!there("cloud/pc3.txt") && !there("pc/docs/pc4.txt"));
    // every old version is still there
    QCOMPARE(content("cloud/_SyncTrash/2026-12-22_160003/pc3.txt"), QByteArray("pc"));
    QCOMPARE(content("cloud/_SyncTrash/2026-12-22_160003/pc1.txt"), QByteArray("pc"));
    QCOMPARE(content("pc/_SyncTrash/2026-12-22_160003/docs/pc4.txt"), QByteArray("pc"));
    QCOMPARE(content("pc/_SyncTrash/2026-12-22_160003/docs/pc2.txt"), QByteArray("pc"));
    QCOMPARE(run().count(), 0);              // and the trash does not travel
    QVERIFY(!there("pc/docs/_SyncTrash"));
  }

  void bothVersionsOfAConflictStay() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    write("pc/docs/sub/Budget.xlsx", "first", 60);
    run();
    write("pc/docs/sub/Budget.xlsx", "from the pc", 10);
    write("cloud/sub/Budget.xlsx", "from the cloud", 5);
    QCOMPARE(counts(run(true)), QString("0 sent, 1 received, 0 trash, 1 kept"));
    const auto r = run();
    QCOMPARE(counts(r), QString("0 sent, 1 received, 0 trash, 1 kept"));
    QCOMPARE(r.kept, QStringList{"sub/Budget.xlsx · Budget.conflict1.xlsx"});
    for (const char *side : {"pc/docs", "cloud"}) {
      QCOMPARE(content(QString(side) + "/sub/Budget.xlsx"), QByteArray("from the cloud"));
      QCOMPARE(content(QString(side) + "/sub/Budget.conflict1.xlsx"), QByteArray("from the pc"));
    }
  }

  void manyMissingFilesStopIt() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    for (int i = 7; i <= 9; ++i) {
      write(QString("pc/docs/pc%1.txt").arg(i), "more");
    }
    run();
    for (int i = 1; i <= 6; ++i) {
      QVERIFY(QFile::remove(path(QString("pc/docs/pc%1.txt").arg(i))));
    }
    int code = 0;
    auto r = run(false, false, &code);
    QVERIFY(code != 0);
    QVERIFY(r.stop == Stop::ManyDeleted);
    QCOMPARE(r.missing, 6);
    QCOMPARE(r.total, 9);
    QCOMPARE(r.side, 1);
    QVERIFY(!TwoWay::harmless(r, mPlan));
    QCOMPARE(names("cloud").size(), 9); // nothing was removed
    QCOMPARE(run(true, true).trash2Count, 6); // a check lists them
    QCOMPARE(names("cloud").size(), 9);
    r = run(false, true, &code); // the user has confirmed
    QCOMPARE(code, 0);
    QCOMPARE(r.trash2Count, 6);
    QCOMPARE(names("cloud/_SyncTrash/2026-12-22_160004").size(), 6);
  }

  void unpluggedDriveChangesNothing() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    run();
    QVERIFY(QDir().rename(path("pc/docs"), path("pc/away")));
    int code = 0;
    auto r = run(false, false, &code);
    QVERIFY(code != 0);
    QVERIFY(r.stop == Stop::Missing);
    QVERIFY(!there("pc/docs"));
    QVERIFY(QDir().mkpath(path("pc/docs"))); // or an empty folder in its place
    r = run(false, false, &code);
    QVERIFY(code != 0);
    QVERIFY(r.stop == Stop::EmptySide);
    QCOMPARE(r.side, 1);
    r = run(false, true, &code); // not even when forced
    QVERIFY(r.stop == Stop::EmptySide);
    QCOMPARE(names("cloud").size(), 6);
    QVERIFY(QDir().rmdir(path("pc/docs")) && QDir().rename(path("pc/away"), path("pc/docs")));
    write("pc/docs/pc1.txt", "back again");
    QVERIFY(!TwoWay::needsFirstSync(state()));
    r = run(false, false, &code);
    QCOMPARE(code, 0);
    QCOMPARE(content("cloud/pc1.txt"), QByteArray("back again"));
  }

  void knowsTheSizesOfTheLastSync() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    write("pc/docs/sub/big.bin", QByteArray(12345, 'x'));
    run();
    qint64 files = 0, bytes = 0;
    QDirIterator it(path("cloud"), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
      it.next();
      ++files;
      bytes += it.fileInfo().size();
    }
    for (int side : {1, 2}) {
      const auto t = TwoWay::totals(state(), side);
      QVERIFY(t.has_value());
      QCOMPARE(t->files, files);
      QCOMPARE(t->bytes, bytes);
    }
    write("pc/docs/another.txt", "1234"); // the new list is read
    run();
    QCOMPARE(TwoWay::totals(state(), 2)->files, files + 1);
    QVERIFY(!TwoWay::totals(path("nowhere"), 1));
  }

  void renamedFolderIsNotALoss() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    for (int i = 0; i < 40; ++i) {
      write(QString("pc/docs/Photos/%1/p%2.jpg").arg(i % 3).arg(i), QByteArray::number(i));
    }
    run();
    QVERIFY(QDir().rename(path("pc/docs/Photos"), path("pc/docs/Holiday")));
    const auto r = run();
    QVERIFY(r.stop == Stop::ManyDeleted);
    QVERIFY(r.moved >= 40);
    QVERIFY(TwoWay::harmless(r, mPlan));
    int code = 1;
    QCOMPARE(run(false, true, &code).sentCount, 40);
    QCOMPARE(code, 0);
    QCOMPARE(content("cloud/Holiday/1/p1.jpg"), QByteArray("1"));
    QVERIFY(!QFile::exists(path("cloud/Photos/1/p1.jpg")));
    // ... but files with other names are not the ones that are gone
    for (int i = 0; i < 40; ++i) {
      const QString name = path(QString("pc/docs/Holiday/%1/p%2.jpg").arg(i % 3).arg(i));
      QVERIFY(QFile::rename(name, name + ".locked"));
    }
    const auto locked = run();
    QVERIFY(locked.stop == Stop::ManyDeleted);
    QCOMPARE(locked.moved, 0);
    QVERIFY(!TwoWay::harmless(locked, mPlan));
  }

  // a file here, a folder of that name there: rclone can't settle it
  void clashOnWindows() {
    TwoWay::LogReader reader;
    reader.line("2026/12/22 19:56:41 ERROR : sub/x/deep/in.txt: Failed to copy: mkdir "
               "\\\\?\\C:\\cloud\\sub\\x: The system cannot find the path specified.");
    reader.line("2026/12/22 19:56:41 ERROR : other/in.txt: Failed to copy: mkdir "
               "\\\\?\\Z:\\: The system cannot find the path specified.");
    QCOMPARE(reader.result().clashes, QStringList{"sub/x"});
    // a file over a folder is only "denied", like a file that may not be touched
    const QString line = "2026/12/22 20:04:46 ERROR : docs/%1.b4a1437b.partial: partial file rename "
                         "failed: rename C:\\docs\\%1.b4a1437b.partial %2: Access is denied.";
    TwoWay::LogReader denied;
    write("folder/in.txt", "");
    write("file", "");
    denied.line(line.arg("a", path("folder")));
    denied.line(line.arg("b", path("file")));
    QCOMPARE(denied.result().clashes, QStringList{"docs/a"});
    QCOMPARE(denied.result().errors.size(), 1);
  }

  void fileAndFolderOfOneName() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    write("pc/docs/sub/x", "a file");
    run();
    QVERIFY(QFile::remove(path("pc/docs/sub/x")));
    write("pc/docs/sub/x/deep/in.txt", "a folder");
    int code = 0;
    auto r = run(false, false, &code);
    QVERIFY(code != 0);
    QCOMPARE(r.clashes, QStringList{"sub/x"});
    r = run(false, false, &code);
    QVERIFY(code != 0);
    QVERIFY(!r.clashes.isEmpty());
    QVERIFY(QFile::rename(path("cloud/sub/x"), path("cloud/sub/x old")));
    r = run(false, false, &code);
    QCOMPARE(code, 0);
    QCOMPARE(content("cloud/sub/x/deep/in.txt"), QByteArray("a folder"));
    QCOMPARE(content("pc/docs/sub/x old"), QByteArray("a file"));
  }

  void newFileAndFolderOfOneName() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    const auto age = [this](const QString &file) {
      QFile f(path(file));
      QVERIFY(f.open(QIODevice::ReadWrite));
      QVERIFY(f.setFileTime(QDateTime::currentDateTime().addSecs(-3600),
                            QFileDevice::FileModificationTime));
    };
    write("pc/docs/other.txt", "x");
    run();
    // the folder is newer: both are kept
    write("pc/docs/Plans", "a file");
    age("pc/docs/Plans");
    write("cloud/Plans/in.txt", "a folder");
    int code = 0;
    run(false, false, &code);
    QCOMPARE(code, 0);
    for (const QString side : {"pc/docs", "cloud"}) {
      QCOMPARE(content(side + "/Plans.conflict1"), QByteArray("a file"));
      QCOMPARE(content(side + "/Plans/in.txt"), QByteArray("a folder"));
    }
    // the file is newer: rclone gives up, the reader says which name it is
    write("cloud/Trip/in.txt", "a folder");
    QTest::qWait(50);
    write("pc/docs/Trip", "a file");
    const auto r = run(false, false, &code);
    QVERIFY(code != 0);
    QCOMPARE(r.clashes, QStringList{"Trip"});
    QCOMPARE(content("pc/docs/Trip"), QByteArray("a file"));
    QCOMPARE(content("cloud/Trip/in.txt"), QByteArray("a folder"));
  }

  void onlyFileOfASmallFolder() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    for (int i = 2; i <= 6; ++i) {
      QVERIFY(QFile::remove(path(QString("pc/docs/pc%1.txt").arg(i))));
    }
    run();
    write("pc/docs/pc1.txt", "edited");
    const auto r = run();
    QVERIFY(r.stop == Stop::AllChanged);
    QVERIFY(TwoWay::harmless(r, mPlan));
    Plan deletes = mPlan;
    deletes.mode = DeleteMode::Delete;
    QVERIFY(!TwoWay::harmless(r, deletes));
    QCOMPARE(run(false, true).sentCount, 1);
    QCOMPARE(content("cloud/pc1.txt"), QByteArray("edited"));
    // replaced by another file: "1 of 1 deleted"
    QVERIFY(QFile::remove(path("cloud/pc1.txt")));
    write("cloud/other.txt", "other");
    const auto replaced = run();
    QVERIFY(replaced.stop == Stop::ManyDeleted);
    QVERIFY(TwoWay::harmless(replaced, mPlan));
    QVERIFY(!TwoWay::harmless(replaced, deletes)); // gone for good: ask
    const auto done = run(false, true);
    QCOMPARE(done.trash1Count, 1);
    QCOMPARE(done.receivedCount, 1);
    QCOMPARE(names("pc/docs"), QStringList{"other.txt"});
  }

  // left by a crash, and another program has rclone's number since
  void oldLock() {
    QVERIFY(QDir().mkpath(state()));
    const QString file = state() + "/a..b.lck";
    const auto lock = [&file](const char *expires) {
      QFile f(file);
      QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
      f.write(QString(R"({"Session":"x","PID":"%1","TimeRenewed":"2026-12-23T05:04:52.606095529Z",)"
                      R"("TimeExpires":"%2"})")
                  .arg(QCoreApplication::applicationPid()).arg(expires).toUtf8());
    };
    lock("2099-12-23T05:06:52.606095616Z");
    QVERIFY(!TwoWay::releaseLock(state())); // in use
    lock("2026-12-22T05:06:52.606095616Z"); // as rclone writes it: nanoseconds
    QVERIFY(TwoWay::releaseLock(state()));
  }

  // the computer crashed, or the app was closed by force
  void killedHalfWay() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    run();
    write("pc/docs/big.bin", QByteArray(30 * 1024 * 1024, 'x'));
    write("cloud/pc2.txt", "edited in the cloud");
    QProcess p;
    p.start(mRclone, command() + QStringList{"--bwlimit", "2M"});
    QVERIFY(p.waitForStarted());
    const auto halves = [this]() {
      return QDir(path("cloud")).entryList({"*.partial"}, QDir::Files).size();
    };
    QTRY_VERIFY_WITH_TIMEOUT(halves() == 1, 15000);
    QVERIFY(!TwoWay::releaseLock(state())); // it is still running
    QVERIFY(run().stop == Stop::Busy);
    p.kill();
    QVERIFY(p.waitForFinished(5000));
    QCOMPARE(halves(), 1);
    QVERIFY(TwoWay::releaseLock(state())); // gone: no need to wait two minutes
    QVERIFY(!TwoWay::needsFirstSync(state()));
    int code = -1;
    run(false, false, &code);
    QCOMPARE(code, 0);
    QCOMPARE(QFileInfo(path("cloud/big.bin")).size(), qint64(30 * 1024 * 1024));
    QCOMPARE(content("pc/docs/pc2.txt"), QByteArray("edited in the cloud"));
    // the half file stays where it was, and does not travel
    QVERIFY(QDir(path("pc/docs")).entryList({"*.partial"}, QDir::Files).isEmpty());
    QCOMPARE(run().count(), 0);
  }

  // leaving files out, and letting them in again, removes nothing
  void skippedFilesStay() {
    if (mRclone.isEmpty()) QSKIP("no rclone here");
    write("pc/docs/a.tmp", "tmp", 60);
    run();
    QVERIFY(there("cloud/a.tmp"));
    mPlan.exclude = QStringList{"*.tmp"};
    QVERIFY(TwoWay::needsFirstSync(state())); // another memory
    run();
    write("pc/docs/a.tmp", "changed", 10);
    QVERIFY(QFile::remove(path("pc/docs/pc1.txt")));
    QCOMPARE(run().trash2Count, 1);
    QCOMPARE(content("cloud/a.tmp"), QByteArray("tmp"));
    mPlan.exclude.clear();
    TwoWay::forget(path("data"), mPlan.id, state());
    run();
    QCOMPARE(content("cloud/a.tmp"), QByteArray("changed"));
    QVERIFY(!there("pc/docs/pc1.txt"));
  }
};

QTEST_GUILESS_MAIN(TestTwoWay)
#include "test_two_way.moc"
