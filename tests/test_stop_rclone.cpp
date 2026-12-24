// Stopping a transfer must leave no half-written "*.partial" file behind.
// Needs a real rclone: RCLONE_EXE, or "rclone" on the PATH; skipped without.
#include "stop_rclone.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <csignal>
#endif

class TestStopRclone : public QObject {
  Q_OBJECT

  // copies between two folders at 1 MB/s. On a Mac rclone would only make an
  // instant "clone" of the file: a real transfer is asked for.
  static QStringList slowly() {
    QStringList args{"--bwlimit", "1M"};
#ifdef Q_OS_MACOS
    args << "--local-no-clone";
#endif
    return args;
  }

  QString mRclone;
  QTemporaryDir mDir;

  QStringList partials() const {
    return QDir(mDir.filePath("dst")).entryList({"*.partial"}, QDir::Files);
  }
  // copies slowly, and returns once the half-written file is there
  void startCopy(QProcess &p) {
    QDir(mDir.filePath("dst")).removeRecursively();
    QVERIFY(QDir().mkpath(mDir.filePath("dst")));
    p.start(mRclone, QStringList{"copy", mDir.filePath("src"), mDir.filePath("dst"), "--config",
                                 mDir.filePath("none.conf")} + slowly());
    QVERIFY(p.waitForStarted());
    QTRY_VERIFY_WITH_TIMEOUT(!partials().isEmpty(), 15000);
    QCOMPARE(p.state(), QProcess::Running);
  }

private slots:
  void initTestCase() {
    mRclone = qEnvironmentVariable("RCLONE_EXE");
    if (mRclone.isEmpty()) {
      mRclone = QStandardPaths::findExecutable("rclone");
    }
    if (mRclone.isEmpty()) {
      QSKIP("no rclone here");
    }
    QVERIFY(QDir().mkpath(mDir.filePath("src")));
    QFile big(mDir.filePath("src/big.bin"));
    QVERIFY(big.open(QIODevice::WriteOnly));
    QCOMPARE(big.write(QByteArray(40 * 1024 * 1024, 'x')), qint64(40 * 1024 * 1024));
  }

  // what this is about: ended by force, the half-written file stays
  void killingLeavesAPartialFile() {
    QProcess p;
    startCopy(p);
    p.kill();
    QVERIFY(p.waitForFinished(5000));
    QCOMPARE(partials().size(), 1);
  }

  void stoppingLeavesNothing() {
    QProcess p;
    startCopy(p);
    QElapsedTimer t;
    t.start();
    StopRclone(&p);
    QVERIFY(t.elapsed() < 1000); // the window must not wait
    QTRY_COMPARE_WITH_TIMEOUT(p.state(), QProcess::NotRunning, 8000);
    qInfo("stopped after %lld ms", t.elapsed());
    QVERIFY2(t.elapsed() < 3500, "ended by force, not by itself");
    QVERIFY2(partials().isEmpty(), qPrintable(partials().join(' ')));
    QVERIFY(!QFile::exists(mDir.filePath("dst/big.bin")));
  }

  // Quitting the app: no event loop any more, only waitForFinished()
  void stoppingWhileQuitting() {
    QProcess p;
    startCopy(p);
    StopRclone(&p);
    QVERIFY(p.waitForFinished(4000));
    QVERIFY(partials().isEmpty());
  }

  void aPausedTransferStops() {
    QProcess p;
    startCopy(p);
#ifdef Q_OS_WIN
    using NtProcFn = LONG(NTAPI *)(HANDLE);
    const auto suspend = reinterpret_cast<NtProcFn>(reinterpret_cast<void *>(
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtSuspendProcess")));
    const HANDLE h = OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, DWORD(p.processId()));
    QVERIFY(suspend && h && suspend(h) >= 0);
    CloseHandle(h);
#else
    QCOMPARE(::kill(pid_t(p.processId()), SIGSTOP), 0);
#endif
    StopRclone(&p);
    QTRY_COMPARE_WITH_TIMEOUT(p.state(), QProcess::NotRunning, 3500);
    QVERIFY(partials().isEmpty());
  }

  // stopping one transfer must not touch another
  void otherTransfersGoOn() {
    QProcess other;
    startCopy(other);
    QTemporaryDir dst2;
    QProcess p;
    p.start(mRclone, QStringList{"copy", mDir.filePath("src"), dst2.path(), "--config",
                                 mDir.filePath("none.conf")} + slowly());
    QVERIFY(p.waitForStarted());
    QTest::qWait(1000);
    StopRclone(&p);
    QTRY_COMPARE_WITH_TIMEOUT(p.state(), QProcess::NotRunning, 3500);
    QTest::qWait(500);
    QCOMPARE(other.state(), QProcess::Running);
    StopRclone(&other);
    QVERIFY(other.waitForFinished(4000));
  }
};

int main(int argc, char **argv) {
  if (StopRcloneHelper(argc, argv)) {
    return 0;
  }
#ifdef Q_OS_WIN
  FreeConsole(); // like the app: rclone then gets a hidden console of its own
#endif
  QCoreApplication app(argc, argv);
  TestStopRclone t;
  return QTest::qExec(&t, argc, argv);
}
#include "test_stop_rclone.moc"
