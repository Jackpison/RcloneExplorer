// Cryptomator vaults: recognising one, the download, and reading what the tool says.
#include "vault.h"

#include <QtTest>

using namespace Vault;

namespace {
QByteArray token(const QByteArray &header, const QByteArray &body) {
  const auto b64 = QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals;
  return header.toBase64(b64) + '.' + body.toBase64(b64) + ".c2ln";
}
} // namespace

class TestVault : public QObject {
  Q_OBJECT

private slots:
  void goodNames() {
    for (const char *name : {"Private", "My files 2026", "Föter & Söhne (alt)", "a.b"}) {
      QVERIFY2(Vault::isGoodName(QString::fromUtf8(name)), name);
    }
    for (const char *name : {"", " a", "a ", ".", "..", ".hidden", "a.", "a/b", "a\\b", "C:",
                             "what?", "a*", "a\nb", "<a>", "\"a\""}) {
      QVERIFY2(!Vault::isGoodName(QString::fromUtf8(name)), name);
    }
    QVERIFY(!Vault::isGoodName(QString(101, 'a')));
  }

  void passwordStrength() {
    using Vault::Strength;
    for (const char *weak : {"", "abc", "1234567", "12345678", "1234567890123456", "aaaaaaaaaaaa",
                             "password", "Password1", "qwerty123", "abababababab", "20261223"}) {
      QCOMPARE(int(Vault::strengthOf(weak)), int(Strength::Weak));
    }
    QCOMPARE(int(Vault::strengthOf("k7hw2mpq")), int(Strength::Fair));
    QCOMPARE(int(Vault::strengthOf("test-pass-1")), int(Strength::Good));
    QCOMPARE(int(Vault::strengthOf("correct horse battery staple")), int(Strength::Strong));
    QCOMPARE(int(Vault::strengthOf("mV9$kq2!Lz7#pR")), int(Strength::Strong));
  }

  void createArguments() {
    QCOMPARE(Vault::createArgs("/tmp/x y"), (QStringList{"create", "--password:stdin", "/tmp/x y"}));
  }

  void rememberedVaults() {
    const QStringList saved{"Drive:Private",  "Drive:Private",      "OneDrive:",  "nothing", ":x",
                            "Drive:a/../../b", "Drive:line\nbreak", "Box:Föter/C: old", ""};
    QCOMPARE(Vault::rememberedVaults(saved),
             (QStringList{"Drive:Private", "OneDrive:", "Box:Föter/C: old"}));
    QStringList many;
    for (int i = 0; i < 300; ++i) {
      many << QStringLiteral("a:%1").arg(i);
    }
    QCOMPARE(Vault::rememberedVaults(many).size(), 100);
  }

  void recognised() {
    QCOMPARE(kindOf({"d", "masterkey.cryptomator", "vault.cryptomator"}), Kind::Vault);
    QCOMPARE(kindOf({"vault.cryptomator"}), Kind::Vault); // a Hub vault has no master key
    QCOMPARE(kindOf({"d", "masterkey.cryptomator"}), Kind::Old);
    QCOMPARE(kindOf({"masterkey.cryptomator.ABC123.bkup", "notes.txt"}), Kind::None);
    QCOMPARE(kindOf({}), Kind::None);
  }

  void config() {
    const Config c = readConfig(token(R"({"kid":"masterkeyfile:masterkey.cryptomator"})",
                                      R"({"format":8,"cipherCombo":"SIV_GCM"})") + "\n");
    QVERIFY(c.ok);
    QCOMPARE(c.format, 8);
    QVERIFY(!c.hub);
    const QByteArray hub = token("{\"kid\":\"hub+https://example.com/x\"}", "{\"format\":8}");
    QVERIFY(readConfig(hub).hub);
    for (const QByteArray &bad :
         {QByteArray(), QByteArray("a.b"), QByteArray("!!.!!.!!"), QByteArray("{}.{}.{}"),
          token("[]", "[]"), token("{}", R"({"format":8})"),
          token(R"({"kid":"masterkeyfile:x"})", R"({"format":"8"})"), QByteArray(100000, 'A')}) {
      QVERIFY2(!readConfig(bad).ok, bad.left(40));
    }
  }

  void download() {
    for (const char *platform : {"windows-amd64", "linux-amd64", "linux-arm64", "osx-amd64", "osx-arm64"}) {
      const Package p = package(platform);
      QVERIFY(p.isValid());
      QVERIFY(QRegularExpression("^[0-9a-f]{64}$").match(QString::fromLatin1(p.sha256)).hasMatch());
      QVERIFY(p.size > 30'000'000 && p.size < 60'000'000);
      QCOMPARE(p.url().scheme(), QString("https"));
      QCOMPARE(p.url().host(), QString("github.com"));
      QVERIFY(p.url().path().startsWith("/cryptomator/cli/releases/download/" + p.version + "/"));
    }
    QVERIFY(!package("windows-386").isValid());
    QVERIFY(!package("").isValid());
  }

  void mounters() {
    const bool mac = true;
    QCOMPARE(mounterFrom("org.cryptomator.frontend.fuse.mount.WinFspNetworkMountProvider\r\n"
                         "org.cryptomator.frontend.fuse.mount.WinFspMountProvider\r\n", !mac),
             QString("org.cryptomator.frontend.fuse.mount.WinFspNetworkMountProvider"));
    QCOMPARE(mounterFrom("org.cryptomator.frontend.webdav.mount.FallbackMounter\n", !mac), QString());
    QCOMPARE(mounterFrom("--x org.cryptomator.frontend.fuse.mount.A --y", !mac), QString());
    QCOMPARE(mounterFrom("org.cryptomator.frontend.fuse.mount.FuseTMountProvider\n"
                         "org.cryptomator.frontend.webdav.mount.MacAppleScriptMounter\n"
                         "org.cryptomator.frontend.webdav.mount.FallbackMounter\n", mac),
             QString("org.cryptomator.frontend.webdav.mount.MacAppleScriptMounter"));
    QCOMPARE(mounterFrom("org.cryptomator.frontend.webdav.mount.FallbackMounter\n", mac), QString());
  }

  void arguments() {
    QStringList a = unlockArgs("m", "V:\\", "My Vault", "C:\\x y");
#ifdef Q_OS_WIN
    QCOMPARE(a.takeAt(4), QString("--volumeId=Vault-V"));
#endif
    QCOMPARE(a, QStringList({"unlock", "--password:stdin", "--mounter=m", "--mountPoint=V:\\",
                             "--volumeName=My Vault", "C:\\x y"}));
    QCOMPARE(unlockArgs("m", QString(), "My Vault", "/x y"),
             QStringList({"unlock", "--password:stdin", "--mounter=m", "--volumeName=My Vault",
                          "/x y"}));
    QProcessEnvironment env;
    env.insert("JAVA_TOOL_OPTIONS", "-javaagent:evil.jar");
    env.insert("_JAVA_OPTIONS", "x");
    env.insert("PATH", "/bin");
    const QProcessEnvironment clean = toolEnvironment(env);
    QCOMPARE(clean.keys(), QStringList{"PATH"});
  }

  void placeOnAMac() {
    const QString said = "[main] INFO  o.c.cli.Unlock - Unlocked and mounted vault successfully to ";
    QCOMPARE(placeOnMac(said + "file:///Volumes/My%20Vault-1/ \n"), QString("/Volumes/My Vault-1"));
    QCOMPARE(placeOnMac(said + "file:///Volumes/My%20Va"), QString()); // the rest is on its way
    for (const char *bad : {"http://localhost:49180/x\n", "file:///Volumes/\n",
                            "file:///Volumes/../etc/\n", "file:///etc/\n"}) {
      QCOMPARE(placeOnMac(said + bad), QString());
    }
  }

  void messages() {
    const QString wrong =
        "Enter value for --password:stdin (Passphrase, read from STDIN): \n\n"
        "org.cryptomator.cryptolib.api.InvalidPassphraseException\n"
        "\tat org.cryptomator.cryptolib@2.4.0/org.x.unlock(MasterkeyFileAccess.java:256)\n";
    QCOMPARE(problemIn(wrong), Problem::WrongPassword);
    QCOMPARE(firstError(wrong), QString());
    const QString drive = "org.cryptomator.integrations.mount.MountFailedException: "
                          "org.x.FuseMountFailedException: fuse_mount failed\n\tat a.b(C.java:1)\n";
    QCOMPARE(problemIn(drive), Problem::NoDrive);
    QCOMPARE(firstError(drive), QString("org.x.FuseMountFailedException: fuse_mount failed"));
    QCOMPARE(firstError("java.nio.file.NoSuchFileException: /x/vault.cryptomator\n"),
             QString("/x/vault.cryptomator"));
    QCOMPARE(firstError("The service cryptomator-cli has been started.\r\n"
                        "[main] INFO  o.c.cli.Unlock - x\n"), QString());
    QCOMPARE(problemIn("something else"), Problem::Other);
    QCOMPARE(problemIn(" \n"), Problem::None);
    QVERIFY(saysOpened("[main] INFO  o.c.cli.Unlock - Unlocked and mounted vault successfully to "
                       "file:///V:/"));
    QVERIFY(!saysOpened(wrong));
  }

  void uploads() {
    auto stats = [](const char *json) { return QJsonDocument::fromJson(json).object(); };
    const char *some = "{\"diskCache\":{\"uploadsInProgress\":2,\"uploadsQueued\":3}}";
    const char *none = "{\"diskCache\":{\"uploadsInProgress\":0,\"uploadsQueued\":0}}";
    QCOMPARE(uploadsLeft(stats(some)), 5);
    QCOMPARE(uploadsLeft(stats(none)), 0);
    QCOMPARE(uploadsLeft(stats("{\"error\":\"no VFS active\"}")), -1);
    QCOMPARE(uploadsLeft({}), -1);
  }

  void names() {
    QCOMPARE(volumeName("Private"), QString("Private"));
    QCOMPARE(volumeName("a/b/Müller & Söhne/"), QString("Müller _ Söhne"));
    QCOMPARE(volumeName(".."), QString("Vault"));
    QCOMPARE(volumeName(""), QString("Vault"));
    QCOMPARE(volumeName("--x"), QString("x"));
    QCOMPARE(volumeName("a,b=c\\d:e"), QString("a_b_c_d_e"));
    QVERIFY(volumeName(QString(200, 'x')).size() <= 30);
  }
};

QTEST_APPLESS_MAIN(TestVault)
#include "test_vault.moc"
