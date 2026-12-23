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
    for (const char *platform : {"windows-amd64", "linux-amd64", "linux-arm64"}) {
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
    QCOMPARE(mounterFrom("org.cryptomator.frontend.fuse.mount.WinFspNetworkMountProvider\r\n"
                         "org.cryptomator.frontend.fuse.mount.WinFspMountProvider\r\n"),
             QString("org.cryptomator.frontend.fuse.mount.WinFspNetworkMountProvider"));
    QCOMPARE(mounterFrom("org.cryptomator.frontend.webdav.mount.FallbackMounter\n"), QString());
    QCOMPARE(mounterFrom("--x org.cryptomator.frontend.fuse.mount.A --y"), QString());
  }

  void arguments() {
    const QStringList a = unlockArgs("m", "V:\\", "My Vault", "C:\\x y");
    QCOMPARE(a, QStringList({"unlock", "--password:stdin", "--mounter=m", "--mountPoint=V:\\",
                             "--volumeName=My Vault", "C:\\x y"}));
    QProcessEnvironment env;
    env.insert("JAVA_TOOL_OPTIONS", "-javaagent:evil.jar");
    env.insert("_JAVA_OPTIONS", "x");
    env.insert("PATH", "/bin");
    const QProcessEnvironment clean = toolEnvironment(env);
    QCOMPARE(clean.keys(), QStringList{"PATH"});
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
