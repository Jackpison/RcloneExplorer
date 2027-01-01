// Unlocking and locking a vault. Needs rclone in the PATH, and for the tests
// with a real vault Cryptomator's tool (RB_CRYPTOMATOR: its path) and FUSE or
// WinFsp; what is missing is skipped.
#include "utils.h"
#include "vault_session.h"

#include <QtTest>

class TestVaultSession : public QObject {
  Q_OBJECT

  QTemporaryDir mDir;
  QString mTool, mVault, mPlace;
  const QString mPassword = QString::fromUtf8("pässword 1");

  VaultSession::Request request() const {
    VaultSession::Request r;
    r.remote = "Cloud:Private";
    r.name = "Private";
    r.place = "Cloud";
    r.mountPoint = mPlace;
    return r;
  }
  static bool isOpen(const VaultSession &s) { return s.state() == VaultSession::Open; }
  bool unlock(VaultSession *s, const QString &password) {
    QSignalSpy opened(s, &VaultSession::opened), refused(s, &VaultSession::refused);
    s->unlock(password);
    for (int i = 0; i < 600 && opened.isEmpty() && refused.isEmpty(); ++i) {
      QTest::qWait(100);
    }
    if (!refused.isEmpty()) {
      qInfo() << "refused:" << refused.front().at(1).toString();
    }
    return !opened.isEmpty();
  }
  bool waitEnd(VaultSession *s) {
    return QTest::qWaitFor([s]() { return s->state() == VaultSession::Ended; }, 60000);
  }
  static QByteArray read(const QString &file) {
    QFile f(file);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(cannot open)");
  }
  static bool write(const QString &file, const QByteArray &data) {
    QFile f(file);
    return f.open(QIODevice::WriteOnly) && f.write(data) == data.size();
  }

#ifndef Q_OS_WIN
  static QByteArray shell(const QString &command) {
    QProcess sh;
    sh.setProcessChannelMode(QProcess::MergedChannels);
    sh.start("/bin/sh", {"-c", command});
    sh.waitForFinished(40000);
    return sh.readAll();
  }
#endif
  // The blocks of the scrambled files that were never written: a file can have
  // its full size and still have holes in it. "name: 23 24" for each such file.
  QStringList holes() const {
    constexpr qint64 header = 68, block = 32 * 1024 + 28;
    QStringList out;
    QDirIterator it(mVault + "/d", {"*.c9r"}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
      QFile f(it.next());
      if (f.size() <= header || !f.open(QIODevice::ReadOnly)) {
        continue;
      }
      QStringList bad;
      if (f.read(header).count('\0') == header) {
        bad << "header";
      }
      for (qint64 i = 0; header + i * block < f.size(); ++i) {
        f.seek(header + i * block);
        const QByteArray nonce = f.read(28); // random, never all zero
        if (nonce.count('\0') == nonce.size()) {
          bad << QString::number(i);
        }
      }
      if (!bad.isEmpty()) {
        out << QFileInfo(f).fileName() + ": " + bad.join(' ');
      }
    }
    return out;
  }

private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName("RcloneExplorerTestVault");
    QCoreApplication::setApplicationName("RcloneExplorerTestVault");
    qputenv("RCLONE_CONFIG", (mDir.path() + "/rclone.conf").toUtf8());
    qputenv("XDG_CACHE_HOME", (mDir.path() + "/cache").toUtf8());
    const QString rclone = QStandardPaths::findExecutable("rclone");
    if (rclone.isEmpty()) {
      QSKIP("rclone is not in the PATH");
    }
    SetRclone(rclone);
    mTool = qEnvironmentVariable("RB_CRYPTOMATOR");
    if (mTool.isEmpty()) {
      return;
    }
    const QString cloud = mDir.path() + "/cloud";
    QVERIFY(QDir().mkpath(cloud));
    mVault = cloud + "/Private";
    // the tool makes the vault too
    QProcess p;
    p.start(mTool, {"create", "--password:stdin", mVault});
    p.write(mPassword.toUtf8() + '\n');
    p.closeWriteChannel();
    QVERIFY(p.waitForFinished(60000));
    QVERIFY2(QFile::exists(mVault + "/vault.cryptomator"), p.readAllStandardError());
    qputenv("RCLONE_CONFIG_CLOUD_TYPE", "alias");
    qputenv("RCLONE_CONFIG_CLOUD_REMOTE", cloud.toUtf8());
#ifdef Q_OS_WIN
    mPlace = "V:";
#else
    mPlace = mDir.path() + "/open here";
#endif
  }

  void toolIsMissing() {
    VaultSession s(request(), mDir.path() + "/nothing");
    QSignalSpy refused(&s, &VaultSession::refused);
    s.unlock("x");
    QTRY_VERIFY_WITH_TIMEOUT(!refused.isEmpty(), 30000);
    QCOMPARE(s.state(), VaultSession::Idle);
  }

#ifdef Q_OS_LINUX
  void folderOfTheTryBefore() {
    if (mVault.isEmpty()) {
      QSKIP("needs Cryptomator's tool");
    }
    VaultSession::Request r = request();
    r.localFolder = mVault;
    r.mountPoint = mDir.path() + "/first";
    const QString own = mDir.path() + "/my own";
    QVERIFY(QDir().mkpath(own));
    VaultSession s(r, mTool);
    QVERIFY(!unlock(&s, "wrong"));
    s.setMountPoint(own, false);
    QVERIFY(!QFileInfo::exists(r.mountPoint)); // made by the app
    QVERIFY(unlock(&s, mPassword));
    s.lock();
    QVERIFY(waitEnd(&s));
    QVERIFY(QFileInfo::exists(own)); // not made by it
  }
#endif

  void settingsFileComesLate() {
    if (mVault.isEmpty()) {
      QSKIP("needs Cryptomator's tool");
    }
    const QString file = mVault + "/vault.cryptomator", away = mDir.path() + "/away";
    VaultSession::Request r = request();
    r.localFolder = mVault;
    {
      VaultSession s(r, mTool);
      QVERIFY(QFile::rename(file, away));
      QTimer::singleShot(1500, this, [file, away]() { QFile::rename(away, file); });
      QVERIFY(unlock(&s, mPassword));
      s.lock();
      QVERIFY(waitEnd(&s));
    }
    // it is not there at all: the app says so, and the next try works
    VaultSession s(request(), mTool);
    QVERIFY(QFile::rename(file, away));
    QVERIFY(!unlock(&s, mPassword));
    QCOMPARE(s.state(), VaultSession::Idle);
    QVERIFY(QFile::rename(away, file));
    QVERIFY(unlock(&s, mPassword));
    s.lock();
    QVERIFY(waitEnd(&s));
  }

  void unlockUseLock() {
    if (mTool.isEmpty()) {
      QSKIP("RB_CRYPTOMATOR is not set");
    }
    VaultSession s(request(), mTool);
    QVERIFY(!unlock(&s, "wrong"));
    QCOMPARE(s.state(), VaultSession::Idle);
    QVERIFY(unlock(&s, mPassword)); // again, without connecting again

    const QString in = s.openPath() + "/";
    const QByteArray big(3'000'000, 'x');
    QVERIFY(QDir(in).mkpath("Fotos ü"));
    QVERIFY(write(in + "Fotos ü/big.bin", big));
    QVERIFY(write(in + "hello.txt", "hello"));
    QCOMPARE(read(in + "hello.txt"), QByteArray("hello"));
    QTRY_VERIFY_WITH_TIMEOUT(s.uploadsLeft() > 0, 10000);

#ifndef Q_OS_WIN // where a file that is open keeps the drive
    {
      QFile open(in + "hello.txt");
      QVERIFY(open.open(QIODevice::ReadOnly));
      QSignalSpy inUse(&s, &VaultSession::inUse);
      s.lock();
      QTRY_COMPARE_WITH_TIMEOUT(inUse.size(), 1, 10000);
      QVERIFY(isOpen(s));
    }
#endif
    QSignalSpy ended(&s, &VaultSession::ended);
    s.lock();
    QVERIFY(waitEnd(&s));
    QCOMPARE(ended.size(), 1);
    QCOMPARE(ended.front().at(0).toString(), QString());
    QCOMPARE(s.uploadsLeft(), 0);
    QVERIFY(!QFileInfo::exists(in + "hello.txt"));
#ifndef Q_OS_WIN
    QVERIFY(!QFileInfo::exists(mPlace)); // the folder was made for it
#endif

    // everything is in the cloud folder, scrambled
    qint64 size = 0;
    QDirIterator it(mVault, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
      const QFileInfo f(it.next());
      QVERIFY2(!f.fileName().contains("hello"), qPrintable(f.filePath()));
      size += f.size();
    }
    QVERIFY(size > big.size());

    // and it opens again, read only
    VaultSession again(request(), mTool);
    again.setMountPoint(mPlace, true);
    QVERIFY(unlock(&again, mPassword));
    QCOMPARE(read(in + "Fotos ü/big.bin"), big);
    QVERIFY(!write(in + "new.txt", "no"));
    again.lock();
    QVERIFY(waitEnd(&again));
  }

  // quitting with files still to upload: they arrive after the next unlock
  void quitWhileUploading() {
    if (mTool.isEmpty()) {
      QSKIP("RB_CRYPTOMATOR is not set");
    }
    const QByteArray data(2'000'000, 'y');
    {
      VaultSession s(request(), mTool);
      QVERIFY(unlock(&s, mPassword));
      QVERIFY(write(s.openPath() + "/late.bin", data));
      QElapsedTimer t;
      t.start();
      s.closeNow();
      qInfo() << "closeNow took" << t.elapsed() << "ms";
      QVERIFY(t.elapsed() < 20000);
      QCOMPARE(s.state(), VaultSession::Ended);
    }
    VaultSession s(request(), mTool);
    QVERIFY(unlock(&s, mPassword));
    QElapsedTimer first;
    first.start();
    QByteArray back = read(s.openPath() + "/late.bin");
    if (back != data) {
      QFile late(s.openPath() + "/late.bin");
      const bool opens = late.open(QIODevice::ReadOnly);
      qInfo() << "not there at first, after" << first.elapsed() << "ms:" << back.size() << opens << late.errorString()
              << QDir(s.openPath()).entryList() << s.openPath() << "state" << s.state();
#ifndef Q_OS_WIN
      // each layer by itself: what answers, and how fast
      for (const QString &command :
           {QStringLiteral("mount | grep 'webdav\\|nfs\\|fuse'"),
            QStringLiteral("mount | grep webdav | cut -d' ' -f1 | while read -r url; do echo \"$url\"; "
                           "curl -s -m 10 -X PROPFIND -H 'Depth: 1' \"$url\" | grep -o '<D:href>[^<]*'; "
                           "curl -s -m 10 -o /dev/null -w '%{http_code}, %{size_download} bytes, "
                           "%{time_total} s, error %{errormsg}\\n' \"${url}late.bin\"; done"),
            QStringLiteral("date; mount | grep '(nfs' | sed 's/.* on \\(.*\\) (nfs.*/\\1/' | while read "
                           "-r f; do perl -e 'alarm 10; exec @ARGV' find \"$f\" -type f -exec cksum "
                           "{} +; done; date"),
            "find '" + mVault + "' -type f -exec cksum {} +",
            QStringLiteral("ps -axo pid,ppid,etime,command | grep -i "
                           "'webdav\\|cryptomator\\|rclone' | cut -c1-200")}) {
        qInfo().noquote() << "$" << command.left(60) << "\n" << shell(command);
      }
#endif
      qInfo() << "blocks that were never written:" << holes();
      for (const QString &where : {mVault + "/d", mDir.path() + "/cache"}) {
        QDirIterator it(where, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
          const QFileInfo f(it.next());
          qInfo().noquote() << f.size() << f.lastModified().toString("ss.zzz") << f.filePath().mid(mDir.path().size());
        }
      }
      for (int i = 0; i < 20 && back != data; ++i) {
        QTest::qWait(500);
        back = read(s.openPath() + "/late.bin");
        qInfo() << i << back.size() << "state" << s.state();
      }
    }
    qInfo() << "came back:" << back.size() << "of" << data.size() << "bytes";
    QCOMPARE(back, data);
    s.lock();
    QVERIFY(waitEnd(&s));
    QCOMPARE(s.uploadsLeft(), 0);
    VaultSession::Request local = request();
    local.localFolder = mVault;
    VaultSession direct(local, mTool);
    QVERIFY(unlock(&direct, mPassword));
    QCOMPARE(read(direct.openPath() + "/late.bin"), data);
    direct.lock();
    QVERIFY(waitEnd(&direct));
    QCOMPARE(holes(), QStringList());
  }

  // The end of a file saved a moment before the vault is closed was cut off.
  void savedRightBeforeClosing() {
    if (mTool.isEmpty()) {
      QSKIP("RB_CRYPTOMATOR is not set");
    }
    VaultSession::Request local = request();
    local.localFolder = mVault;
    const auto files = [this]() {
      QSet<QString> out;
      QDirIterator it(mVault + "/d", QDir::Files, QDirIterator::Subdirectories);
      while (it.hasNext()) {
        out << it.next();
      }
      return out;
    };
    constexpr qint64 size = 2'000'000, block = 32 * 1024;
    for (int round = 0; round < 4; ++round) {
      const QSet<QString> before = files();
      {
        VaultSession s(local, mTool);
        QVERIFY(unlock(&s, mPassword));
        QVERIFY(write(s.openPath() + QString("/round %1.bin").arg(round), QByteArray(size, 'z')));
        if (round % 2 == 0) {
          s.closeNow(); // the app quits
        } else {
          s.lock();
          QVERIFY(waitEnd(&s));
        }
      }
      const QSet<QString> made = files() - before;
      QCOMPARE(made.size(), 1);
      // a header, and 28 bytes more for each block
      QCOMPARE(QFileInfo(*made.cbegin()).size(), 68 + size + (size + block - 1) / block * 28);
    }
  }

#ifdef Q_OS_LINUX
  // while Cryptomator still writes, closing waits longer than usual
  void waitsForWriting() {
    if (mTool.isEmpty()) {
      QSKIP("RB_CRYPTOMATOR is not set");
    }
    VaultSession::Request local = request();
    local.localFolder = mVault;
    VaultSession s(local, mTool);
    QVERIFY(unlock(&s, mPassword));
    QFile open(s.openPath() + "/open.bin");
    QVERIFY(open.open(QIODevice::WriteOnly) && open.write(QByteArray(100'000, 'w')) > 0);
    open.flush();
    QElapsedTimer t;
    t.start();
    s.closeNow();
    qInfo() << "closeNow took" << t.elapsed() << "ms";
    QVERIFY(t.elapsed() >= 3900);
    QVERIFY(t.elapsed() < 12000);
  }
#endif

  void toolIsKilled() {
    if (mTool.isEmpty()) {
      QSKIP("RB_CRYPTOMATOR is not set");
    }
    VaultSession s(request(), mTool);
    QVERIFY(unlock(&s, mPassword));
    QSignalSpy ended(&s, &VaultSession::ended);
    for (QProcess *p : s.findChildren<QProcess *>()) {
      if (p->arguments().value(0) == "unlock") {
        p->kill();
      }
    }
    QVERIFY(waitEnd(&s));
    QVERIFY(!ended.front().at(0).toString().isEmpty());
#ifndef Q_OS_WIN // the drive went with it
    QTRY_VERIFY_WITH_TIMEOUT(!shell("mount").contains(s.openPath().toUtf8()), 15000);
#endif
  }
};

QTEST_GUILESS_MAIN(TestVaultSession)
#include "test_vault_session.moc"
