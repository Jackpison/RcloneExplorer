#include "exact_names.h"
#include "remote_setup.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

using namespace RemoteSetup;

class TestRemoteSetup : public QObject {
  Q_OBJECT

private:
  QString rclone() const { return QStandardPaths::findExecutable("rclone"); }

private slots:
  void providersFromRealRclone() {
    if (rclone().isEmpty()) {
      QSKIP("rclone not installed");
    }
    QProcess p;
    p.start(rclone(), {"config", "providers"});
    QVERIFY(p.waitForFinished(30000));
    const QJsonDocument doc = QJsonDocument::fromJson(p.readAllStandardOutput());
    QVERIFY(doc.isArray());
    const QList<Provider> list = parseProviders(QJsonObject{{"providers", doc.array()}});
    QVERIFY(list.size() > 40);
    bool sawDrive = false;
    for (const Provider &pr : list) {
      QVERIFY(!pr.name.isEmpty());
      QVERIFY(!displayName(pr).isEmpty());
      if (pr.name == "drive") {
        sawDrive = true;
        QVERIFY(usesBrowserSignIn(pr));
        for (const Option &o : pr.options) {
          if (o.name == "token") {
            QCOMPARE(placeOf(o), Place::None);
          }
          if (o.name == "scope") {
            QCOMPARE(placeOf(o), Place::Main);
            QVERIFY(o.examples.size() >= 2);
          }
          if (o.name == "client_id") {
            QCOMPARE(placeOf(o), Place::More);
          }
        }
      }
      // the short list used for "Sign in again" matches rclone's own
      QCOMPARE(usesBrowserSignIn(pr.name), usesBrowserSignIn(pr));
    }
    QVERIFY(sawDrive);
    // every tile is a service this rclone knows
    for (const QString &t : popularTypes()) {
      bool found = false;
      for (const Provider &pr : list) {
        found = found || pr.name == t;
      }
      QVERIFY2(found, qPrintable(t));
    }
  }

  void bad_input_is_ignored() {
    QCOMPARE(parseProviders(QJsonObject()).size(), 0);
    QCOMPARE(parseProviders(QJsonObject{{"providers", "nope"}}).size(), 0);
    const QJsonArray arr{QJsonObject{{"Description", "no name"}}, 5, "x",
                         QJsonObject{{"Name", "ok"}, {"Options", 7}}};
    const QList<Provider> l = parseProviders(QJsonObject{{"providers", arr}});
    QCOMPARE(l.size(), 1);
    QCOMPARE(l[0].name, QString("ok"));
    QCOMPARE(l[0].options.size(), 0);
  }

  void displayNames() {
    Provider p;
    p.name = "s3";
    QCOMPARE(displayName(p), QString("S3 storage"));
    p.name = "zzz";
    p.description = "Amazon S3 Compliant Storage Providers including AWS, Alibaba";
    QCOMPARE(displayName(p), QString("Amazon S3 Compliant Storage Providers"));
    p.description = QString(100, 'a');
    QVERIFY(displayName(p).length() <= 60);
    p.description.clear();
    QCOMPARE(displayName(p), QString("zzz"));
  }

  void providers_match() {
    QVERIFY(matchesProvider("", "AWS"));
    QVERIFY(matchesProvider("AWS,Ceph", "AWS"));
    QVERIFY(matchesProvider("AWS,Ceph", "ceph"));
    QVERIFY(!matchesProvider("AWS,Ceph", "Minio"));
    QVERIFY(!matchesProvider("!AWS,Minio", "AWS"));
    QVERIFY(matchesProvider("!AWS,Minio", "Wasabi"));
    QVERIFY(!matchesProvider("AWS", ""));
    QVERIFY(!matchesProvider("AWSX", "AWS"));
  }

  void places() {
    Option o;
    o.name = "host";
    QCOMPARE(placeOf(o), Place::Main);
    o.name = "something";
    QCOMPARE(placeOf(o), Place::More);
    o.required = true;
    QCOMPARE(placeOf(o), Place::Main);
    o.hidden = true;
    QCOMPARE(placeOf(o), Place::None);
    o.hidden = false;
    o.advanced = true;
    QCOMPARE(placeOf(o), Place::None);
  }

  void lists() {
    Option scope;
    scope.name = "scope";
    scope.examples = {{"drive", "Full access all files, excluding Application Data Folder.", ""},
                      {"drive.readonly", "Read-only access to file metadata and file contents.", ""}};
    int sel = -1;
    QList<Choice> c = choices(scope, "", &sel);
    QCOMPARE(c.size(), 3); // no "Default": rclone's first example is the default
    QCOMPARE(c[0].value, QString("drive"));
    QVERIFY(c[0].text.startsWith("Full access"));
    QCOMPARE(c.last().value, otherValue());
    QCOMPARE(sel, 0);

    Option region;
    region.name = "region";
    region.examples = {{"us-east-1", "US East (N. Virginia)", "AWS"},
                       {"eu-west-1", "EU (Ireland)", "AWS"},
                       {"fr-par", "Paris, France", "Scaleway"}};
    c = choices(region, "AWS", &sel);
    QCOMPARE(c.size(), 4); // Default, two AWS regions, Other
    QCOMPARE(c[0].value, QString());
    QCOMPARE(sel, 0);
    QVERIFY(c[1].text.contains("us-east-1"));
    c = choices(region, "Scaleway", &sel);
    QCOMPARE(c.size(), 3);
    QCOMPARE(c[1].value, QString("fr-par"));

    Option only;
    only.name = "service";
    only.exclusive = true;
    only.required = true;
    only.defaultStr = "photos";
    only.examples = {{"drive", "iCloud Drive", ""}, {"photos", "iCloud Photos", ""}};
    c = choices(only, "", &sel);
    QCOMPARE(c.size(), 2); // neither Default nor Other
    QCOMPARE(sel, 1);
    QCOMPARE(c[1].text, QString("iCloud Photos"));
  }

  void search() {
    const int drive = searchScore("drive", "Google Drive", "drive", "Google Drive");
    const int gcs = searchScore("drive", "Google Cloud Storage", "google cloud storage",
                                "Google Cloud Storage (this is not Google Drive)");
    QVERIFY(drive >= 0 && gcs >= 0);
    QVERIFY(drive < gcs);
    QVERIFY(searchScore("one", "OneDrive", "onedrive", "Microsoft OneDrive") <
            searchScore("one", "Proton Drive", "protondrive", "for everyone"));
    QCOMPARE(searchScore("zzz", "OneDrive", "onedrive", "Microsoft"), -1);
    QCOMPARE(searchScore("  ", "OneDrive", "onedrive", "Microsoft"), 0);
    QVERIFY(searchScore("smb", "Windows share (SMB)", "smb", "") >= 0);
  }

  void names() {
    const QStringList existing{"Work", "gd"};
    QVERIFY(checkName("Google Drive", existing).isEmpty());
    QVERIFY(checkName("my-drive_2.old+x@y", existing).isEmpty());
    QVERIFY(checkName("Diskü 日本", existing).isEmpty());
    QVERIFY(!checkName("", existing).isEmpty());
    QVERIFY(!checkName(" lead", existing).isEmpty());
    QVERIFY(!checkName("trail ", existing).isEmpty());
    QVERIFY(!checkName("-dash", existing).isEmpty());
    QVERIFY(!checkName("a:b", existing).isEmpty());
    QVERIFY(!checkName("a/b", existing).isEmpty());
    QVERIFY(!checkName("a\\b", existing).isEmpty());
    QVERIFY(!checkName("D", existing).isEmpty());
    QVERIFY(!checkName("work", existing).isEmpty()); // same name, other case
    QVERIFY(!checkName("gd", existing).isEmpty());
    QVERIFY(!checkName(QString(101, 'a'), existing).isEmpty());

    QCOMPARE(suggestName("Google Drive", existing), QString("Google Drive"));
    QCOMPARE(suggestName("Google Drive", {"Google Drive", "Google Drive 2"}),
             QString("Google Drive 3"));
    QCOMPARE(suggestName("Windows share (SMB)", {}), QString("Windows share SMB"));
    QCOMPARE(suggestName("--", {}), QString("remote"));
    QVERIFY(checkName(suggestName(QString(80, 'x'), {}), {}).isEmpty());
  }

  // our name rule says yes exactly when rclone itself does
  void namesAgreeWithRclone() {
    if (rclone().isEmpty()) {
      QSKIP("rclone not installed");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString conf = dir.filePath("rclone.conf");
    const QString aliasTarget = dir.filePath("alias");
    const QStringList names{"ok",      "two words", "a-b",  "a b-",  "x.y+z@w", "ünï",
                            "-bad",    " bad",      "bad ", "a:b",   "a/b",     "a\\b",
                            "a  b",    "a--b",      "a$b",  "a\"b",  "a'b",     "a;b",
                            "a,b",     "日本"};
    for (const QString &n : names) {
      QProcess p;
      KeepExactArguments(&p); // as the app does on a Mac
      p.start(rclone(), {"config", "create", n, "alias", "remote=" + aliasTarget,
                         "--non-interactive", "--config", conf});
      QVERIFY(p.waitForFinished(30000));
      const bool rcloneOk = p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
      const bool oursOk = checkName(n, {}).isEmpty();
      QVERIFY2(rcloneOk == oursOk, qPrintable(QString("name '%1': rclone %2, ours %3")
                                                  .arg(n)
                                                  .arg(rcloneOk)
                                                  .arg(oursOk)));
    }
  }

  void steps() {
    Step s = parseStep(QJsonObject{{"error", "bad password"}, {"status", 500}});
    QCOMPARE(s.kind, Step::Error);
    QCOMPARE(s.error, QString("bad password"));
    s = parseStep(QJsonObject{{"error", ""}});
    QCOMPARE(s.kind, Step::Error);
    QVERIFY(!s.error.isEmpty());

    s = parseStep(QJsonObject{{"State", ""}, {"Option", QJsonValue()}});
    QCOMPARE(s.kind, Step::Done);
    s = parseStep(QJsonObject());
    QCOMPARE(s.kind, Step::Done);

    const QJsonObject q{
        {"Name", "config_is_local"},
        {"Help", "Use web browser?"},
        {"Type", "bool"},
        {"DefaultStr", "true"},
        {"Exclusive", true},
        {"Examples", QJsonArray{QJsonObject{{"Value", "true"}, {"Help", "Yes"}},
                                QJsonObject{{"Value", "false"}, {"Help", "No"}}}}};
    s = parseStep(QJsonObject{{"State", "*oauth-islocal,,,"}, {"Option", q}});
    QCOMPARE(s.kind, Step::Question);
    QCOMPARE(s.state, QString("*oauth-islocal,,,"));
    QCOMPARE(s.question.name, QString("config_is_local"));
    QCOMPARE(s.question.examples.size(), 2);
    QString a;
    QVERIFY(autoAnswer(s.question, false, &a));
    QCOMPARE(a, QString("true"));

    Option refresh;
    refresh.name = "config_refresh_token";
    QVERIFY(!autoAnswer(refresh, false, &a));
    QVERIFY(autoAnswer(refresh, true, &a));
    QCOMPARE(a, QString("true"));
    Option other;
    other.name = "config_shared_client_id"; // a real choice: always asked
    QVERIFY(!autoAnswer(other, true, &a));

    // OneDrive after signing in: the type, the drive and "Drive OK?"
    Option type;
    type.name = "config_type";
    type.defaultStr = "onedrive";
    type.examples = {{"onedrive", "OneDrive Personal or Business", ""},
                     {"sharepoint", "Root Sharepoint site", ""}};
    QVERIFY(autoAnswer(type, false, &a));
    QCOMPARE(a, QString("onedrive"));
    type.defaultStr = "nonsense"; // not one of the choices: asked
    QVERIFY(!autoAnswer(type, false, &a));

    Option drive; // a personal account, as rclone lists it
    drive.name = "config_driveid";
    drive.examples = {{"2974e5ed-d5e3", "2974e5ed-d5e3 (personal)", ""},
                      {"b!bundles", "Bundles_b896 (personal)", ""},
                      {"ODCMetadataArchive", "ODCMetadataArchive (personal)", ""},
                      {"D70C5C043E9FD75F", "OneDrive (personal)", ""}};
    QVERIFY(autoAnswer(drive, false, &a));
    QCOMPARE(a, QString("D70C5C043E9FD75F"));
    drive.examples = {{"x1", "Documents (business)", ""}, {"x2", "Team (business)", ""}};
    QVERIFY(!autoAnswer(drive, false, &a)); // can't tell: asked
    drive.examples = {{"x1", "Documents (business)", ""}};
    QVERIFY(autoAnswer(drive, false, &a));
    QCOMPARE(a, QString("x1"));

    Option ok;
    ok.name = "config_drive_ok";
    QVERIFY(autoAnswer(ok, false, &a));
    QCOMPARE(a, QString("true"));

    Option team; // Google Drive: "Configure this as a Shared Drive?"
    team.name = "config_change_team_drive";
    team.defaultStr = "false";
    QVERIFY(autoAnswer(team, false, &a));
    QCOMPARE(a, QString("false"));

    Option jotta; // the same name as OneDrive's, but a real choice
    jotta.name = "config_type";
    jotta.defaultStr = "standard";
    jotta.examples = {{"standard", "Standard authentication", ""},
                      {"traditional", "Traditional authentication", ""}};
    QVERIFY(!autoAnswer(jotta, false, &a));

    Option device; // Jottacloud: "Use a non-standard device/mountpoint?"
    device.name = "config_non_standard";
    device.defaultStr = "false";
    QVERIFY(autoAnswer(device, false, &a));
    QCOMPARE(a, QString("false"));

    Option space; // Zoho: one workspace is picked, several are asked
    space.name = "config_workspace";
    space.examples = {{"ws1", "My Space", ""}};
    QVERIFY(autoAnswer(space, false, &a));
    QCOMPARE(a, QString("ws1"));
    space.examples << Example{"ws2", "Team Space", ""};
    QVERIFY(!autoAnswer(space, false, &a));

    Option reauth; // PikPak: "Re-authorize for new token?" only when signing in again
    reauth.name = "consent_to_authorize";
    reauth.defaultStr = "false";
    QVERIFY(!autoAnswer(reauth, false, &a));
    QVERIFY(autoAnswer(reauth, true, &a));
    QCOMPARE(a, QString("true"));

    Option shared; // "rclone's shared client_id is being retired": always asked
    shared.name = "config_shared_client_id";
    shared.defaultStr = "false";
    QVERIFY(!autoAnswer(shared, false, &a));
  }

  void links() {
    QCOMPARE(signInLink("2026/12/15 14:41:35 ERROR : Failed to open browser automatically "
                        "(exec: \"xdg-open\") - please go to the following link: "
                        "http://127.0.0.1:53682/auth?state=mPn-r_fAYwrKItFQEjL4Cg"),
             QString("http://127.0.0.1:53682/auth?state=mPn-r_fAYwrKItFQEjL4Cg"));
    QVERIFY(signInLink("go to http://evil.example/auth?state=x").isEmpty());
    QVERIFY(signInLink("go to http://127.0.0.1.evil.example:80/auth?state=x").isEmpty());
    QVERIFY(signInLink("nothing here").isEmpty());

    QCOMPARE(linkify("a <b>bold</b> & \"q\""),
             QString("a &lt;b&gt;bold&lt;/b&gt; &amp; &quot;q&quot;"));
    QCOMPARE(linkify("See https://rclone.org/drive/#x.\nNext"),
             QString("See <a href=\"https://rclone.org/drive/#x\">https://rclone.org/drive/#x</a>."
                     "<br>Next"));
    const QString evil = linkify("https://x.org/\"><script>alert(1)</script>");
    QCOMPARE(evil.count("<a "), 1);
    QVERIFY(evil.contains("&quot;&gt;&lt;script&gt;"));
  }

  void requests() {
    const QJsonObject c = createRequest("My Drive", "drive", QJsonObject{{"scope", "drive"}});
    QCOMPARE(c["name"].toString(), QString("My Drive"));
    QCOMPARE(c["type"].toString(), QString("drive"));
    QCOMPARE(c["parameters"].toObject()["scope"].toString(), QString("drive"));
    QVERIFY(c["opt"].toObject()["obscure"].toBool());
    QVERIFY(c["opt"].toObject()["nonInteractive"].toBool());

    const QJsonObject a = answerRequest("My Drive", "st", "false");
    QVERIFY(a["opt"].toObject()["continue"].toBool());
    QCOMPARE(a["opt"].toObject()["state"].toString(), QString("st"));
    QCOMPARE(a["opt"].toObject()["result"].toString(), QString("false"));

    const QJsonObject r = signInAgainRequest("gd");
    QCOMPARE(r["name"].toString(), QString("gd"));
    QVERIFY(!r["opt"].toObject().contains("continue"));
  }
};

QTEST_GUILESS_MAIN(TestRemoteSetup)
#include "test_remote_setup.moc"
