#include "encryption.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

using namespace Encryption;

class TestEncryption : public QObject {
  Q_OBJECT

private slots:
  void splitsRemotePaths() {
    QString r, p;
    QVERIFY(splitRemotePath("gdrive:Photos/2026", &r, &p));
    QCOMPARE(r, QString("gdrive"));
    QCOMPARE(p, QString("Photos/2026"));
    QVERIFY(splitRemotePath("My Drive:/a/b/", &r, &p));
    QCOMPARE(r, QString("My Drive"));
    QCOMPARE(p, QString("a/b"));
    QVERIFY(splitRemotePath("box:", &r, &p));
    QCOMPARE(p, QString());
    // not named remotes
    QVERIFY(!splitRemotePath("C:\\Users\\me", &r, &p));
    QVERIFY(!splitRemotePath("C:/Users/me", &r, &p));
    QVERIFY(!splitRemotePath("/home/me", &r, &p));
    QVERIFY(!splitRemotePath(":s3,provider=AWS:bucket", &r, &p));
    QVERIFY(!splitRemotePath("gdrive,shared_with_me:x", &r, &p));
    QVERIFY(!splitRemotePath(" gdrive:x", &r, &p));
    QVERIFY(!splitRemotePath("-gdrive:x", &r, &p));
    QVERIFY(!splitRemotePath("gdrive\n:x", &r, &p));
    QVERIFY(!splitRemotePath("", &r, &p));
  }

  void readsCryptRemotesFromTheDump() {
    const QByteArray dump =
        "{\"gdrive\": {\"type\": \"drive\", \"token\": \"secret\"},"
        " \"gdrive-encrypted\": {\"type\": \"crypt\", \"remote\": \"gdrive:Encrypted\", \"password\": \"x\"},"
        " \"whole\": {\"type\": \"crypt\", \"remote\": \"box:\", \"password\": \"x\"},"
        " \"local\": {\"type\": \"crypt\", \"remote\": \"/home/me/vault\", \"password\": \"x\"},"
        " \"loop\": {\"type\": \"crypt\", \"remote\": \"loop:x\", \"password\": \"x\"},"
        " \"odd\": {\"type\": \"crypt\", \"password\": \"x\"}}";
    const QList<Link> l = parseDump(dump);
    QCOMPARE(l.size(), 2);
    QCOMPARE(l[0].name, QString("gdrive-encrypted"));
    QCOMPARE(l[0].remote, QString("gdrive"));
    QCOMPARE(l[0].path, QString("Encrypted"));
    QCOMPARE(l[1].name, QString("whole"));
    QCOMPARE(l[1].remote, QString("box"));
    QCOMPARE(l[1].path, QString());
    QVERIFY(parseDump("not json").isEmpty());
    QVERIFY(parseDump("[]").isEmpty());
  }

  void mapsUploadDestinations() {
    const Link l{"g-enc", "gdrive", "Encrypted"};
    QCOMPARE(encryptedDest(l, "Photos/2026"), QString("g-enc:Photos/2026"));
    QCOMPARE(encryptedDest(l, ""), QString("g-enc:"));
    QCOMPARE(encryptedDest(l, "Encrypted"), QString("g-enc:"));
    QCOMPARE(encryptedDest(l, "Encrypted/Docs"), QString("g-enc:Docs"));
    QCOMPARE(encryptedDest(l, "/Encrypted/Docs/"), QString("g-enc:Docs"));
    QCOMPARE(encryptedDest(l, "EncryptedOther"), QString("g-enc:EncryptedOther"));
    const Link whole{"w", "box", ""};
    QCOMPARE(encryptedDest(whole, "a/b"), QString("w:a/b"));
  }

  void picksTheRightLink() {
    const QList<Link> links{{"a", "gdrive", "Vault"}, {"b", "gdrive", "Vault/Deep"}, {"c", "box", ""}};
    Link out;
    QVERIFY(pick(links, "gdrive", "Vault/Deep/x", &out));
    QCOMPARE(out.name, QString("b"));
    QVERIFY(pick(links, "gdrive", "Vault/y", &out));
    QCOMPARE(out.name, QString("a"));
    QVERIFY(pick(links, "gdrive", "Elsewhere", &out));
    QCOMPARE(out.name, QString("a"));
    QVERIFY(pick(links, "box", "anything", &out));
    QCOMPARE(out.name, QString("c"));
    QVERIFY(!pick(links, "onedrive", "x", &out));
  }

  void namesAndPasswords() {
    QCOMPARE(suggestedName("gdrive", {}), QString("gdrive-encrypted"));
    QCOMPARE(suggestedName("gdrive", {"GDrive-Encrypted"}), QString("gdrive-encrypted-2"));
    QVERIFY(!checkPassword("short", "short").isEmpty());
    const QList<Link> links = {{"box-enc", "box", "Encrypted"}, {"all", "pc", ""}};
    QVERIFY(folderTaken(links, "box", "Encrypted"));
    QVERIFY(folderTaken(links, "box", "encrypted"));
    QVERIFY(folderTaken(links, "box", "Encrypted/sub"));
    QVERIFY(folderTaken(links, "box", "/Encrypted/"));
    QVERIFY(folderTaken(links, "box", "Encrypted\\sub"));
    QVERIFY(folderTaken(links, "box", ""));
    QVERIFY(!folderTaken(links, "box", "Encrypted-2"));
    QVERIFY(!folderTaken(links, "box", "EncryptedMore"));
    QVERIFY(!folderTaken(links, "other", "Encrypted"));
    QVERIFY(folderTaken(links, "pc", "anything"));
    QCOMPARE(suggestedFolder(links, "box"), QString("Encrypted-2"));
    QCOMPARE(suggestedFolder(links, "other"), QString("Encrypted"));
    QVERIFY(!checkPassword("long enough", "long enougH").isEmpty());
    QVERIFY(checkPassword("long enough", "long enough").isEmpty());
  }

  // With real rclone: an upload sent to the encrypted destination is stored
  // scrambled in the folder and reads back the same through the crypt remote.
  void encryptsForReal() {
    const QString rclone = QStandardPaths::findExecutable("rclone");
    if (rclone.isEmpty()) {
      QSKIP("rclone not installed");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString conf = dir.filePath("rclone.conf");
    QDir().mkpath(dir.filePath("cloud"));
    {
      QFile f(conf);
      QVERIFY(f.open(QIODevice::WriteOnly));
      f.write(QString("[box]\ntype = alias\nremote = %1\n").arg(dir.filePath("cloud")).toUtf8());
    }
    auto run = [&](const QStringList &args, QByteArray *out = nullptr) {
      QProcess p;
      p.start(rclone, args + QStringList{"--config", conf});
      if (!p.waitForFinished(60000) || p.exitStatus() != QProcess::NormalExit ||
          p.exitCode() != 0) {
        qWarning() << p.readAllStandardError();
        return false;
      }
      if (out) {
        *out = p.readAllStandardOutput();
      }
      return true;
    };
    QVERIFY(run({"config", "create", "box-encrypted", "crypt", "remote=box:Encrypted",
                 "password=correct horse battery", "--obscure", "--non-interactive"}));
    QByteArray dump;
    QVERIFY(run({"config", "dump"}, &dump));
    Link link;
    QVERIFY(pick(parseDump(dump), "box", "Photos", &link));
    QCOMPARE(link.name, QString("box-encrypted"));

    const QString src = dir.filePath("secret.txt");
    {
      QFile f(src);
      QVERIFY(f.open(QIODevice::WriteOnly));
      f.write("the plain text");
    }
    QVERIFY(run({"copy", src, encryptedDest(link, "Photos")}));
    // on the "cloud": one file, in the folder, neither name nor text readable
    QStringList stored;
    QDirIterator it(dir.filePath("cloud"), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
      stored << it.next();
    }
    QCOMPARE(stored.size(), 1);
    QVERIFY(stored[0].startsWith(dir.filePath("cloud/Encrypted/")));
    QVERIFY(!stored[0].contains("secret") && !stored[0].contains("Photos"));
    QFile raw(stored[0]);
    QVERIFY(raw.open(QIODevice::ReadOnly));
    QVERIFY(!raw.readAll().contains("plain text"));
    QByteArray back;
    QVERIFY(run({"cat", "box-encrypted:Photos/secret.txt"}, &back));
    QCOMPARE(back, QByteArray("the plain text"));
  }
};

QTEST_GUILESS_MAIN(TestEncryption)
#include "test_encryption.moc"
