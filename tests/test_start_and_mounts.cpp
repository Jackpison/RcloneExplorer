// "Start when I log in" (the desktop-file quoting) and remembered mounts
// (what is read back from the settings).
#include <QtTest>

#include "autostart.h"
#include "remembered_mounts.h"

using RememberedMounts::Entry;

class TestStartAndMounts : public QObject {
  Q_OBJECT

private:
  static Entry good() {
    Entry e;
    e.remote = "gdrive:Photos";
#ifdef Q_OS_WIN
    e.folder = "Z:";
#else
    e.folder = "/home/me/Drive";
#endif
    e.cacheMode = "writes";
    return e;
  }

private slots:
  void execQuoting() {
    using Autostart::desktopExec;
    QCOMPARE(desktopExec("/usr/bin/rclone-explorer", {"--tray"}),
             QString(R"("/usr/bin/rclone-explorer" "--tray")"));
    // a space, a quote, $, a backtick and a backslash in the path
    // (checked against GLib's own launcher)
    QCOMPARE(desktopExec(R"(/home/a b/"x"$y`z\w.AppImage)", {"--tray"}),
             QString(R"("/home/a b/\\"x\\"\\$y\\`z\\\\w.AppImage" "--tray")"));
    // a line break or % cannot be written
    QVERIFY(desktopExec("/home/a\nb/app", {"--tray"}).isEmpty());
    QVERIFY(desktopExec("/home/100%/app", {"--tray"}).isEmpty());
    QVERIFY(desktopExec("", {}).isEmpty());
  }

  void newerCopyStarts() {
    using Autostart::startNote;
    using Autostart::takesOver;
    const QString a = "/home/me/old app/Rclone Explorer", b = "/home/me/new/Rclone Explorer";
    // the same program: nothing to change
    QVERIFY(!takesOver(a, true, startNote("6.0.0", a), a, "6.0.1"));
    // gone: whatever its version was
    QVERIFY(takesOver(a, false, startNote("6.2.0", a), b, "6.0.1"));
    // still there: only from an older one
    QVERIFY(takesOver(a, true, startNote("6.0.1", a), b, "6.0.2"));
    QVERIFY(takesOver(a, true, startNote("6.9.0", a), b, "6.10.0"));
    QVERIFY(!takesOver(a, true, startNote("6.0.1", a), b, "6.0.1"));
    QVERIFY(!takesOver(a, true, startNote("6.10.0", a), b, "6.9.0"));
    // no note: turned on by a version up to 6.0.0
    QVERIFY(takesOver(a, true, QString(), b, "6.0.1"));
    // an older version was chosen later and left the note of the newer one
    QVERIFY(takesOver(a, true, startNote("6.0.1", b), b, "6.0.1"));
  }

  void launchAgent() {
    const QByteArray text = Autostart::launchAgent("/Applications/A & B <x>.app", {"--tray"});
    QVERIFY(text.contains("<string>/Applications/A &amp; B &lt;x&gt;.app</string>"));
    QVERIFY(text.contains("<string>--args</string>\n    <string>--tray</string>"));
#ifdef Q_OS_MACOS
    QTemporaryDir dir;
    const QString path = dir.filePath("agent.plist");
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly) && f.write(text) == text.size());
    f.close();
    QCOMPARE(QProcess::execute("/usr/bin/plutil", {"-lint", path}), 0);
#endif
  }

  void roundTrip() {
    Entry e = good();
    e.readOnly = true;
    e.volumeName = "My Drive";
    e.extra = "--vfs-cache-max-size 10G";
    e.driveShared = true;
    const QList<Entry> back = RememberedMounts::fromJson(RememberedMounts::toJson({e}));
    QCOMPARE(back.size(), 1);
    QCOMPARE(back[0].remote, e.remote);
    QCOMPARE(back[0].folder, e.folder);
    QCOMPARE(back[0].cacheMode, e.cacheMode);
    QCOMPARE(back[0].readOnly, true);
    QCOMPARE(back[0].volumeName, e.volumeName);
    QCOMPARE(back[0].extra, e.extra);
    QCOMPARE(back[0].driveShared, true);
  }

  void rejectsBadEntries() {
    QVERIFY(RememberedMounts::isValid(good()));
    Entry e = good();
    e.remote = "--config=/tmp/evil:";
    QVERIFY(!RememberedMounts::isValid(e)); // would be taken as an option
    e = good();
    e.remote = "nocolon";
    QVERIFY(!RememberedMounts::isValid(e));
    e = good();
    e.folder = "-o";
    QVERIFY(!RememberedMounts::isValid(e));
    e = good();
    e.folder = "relative/path";
    QVERIFY(!RememberedMounts::isValid(e));
    e = good();
    e.cacheMode = "everything";
    QVERIFY(!RememberedMounts::isValid(e));
    e = good();
    e.extra = "--a\n--b";
    QVERIFY(!RememberedMounts::isValid(e));
    e = good();
    e.remote = QString(5000, 'a') + ":";
    QVERIFY(!RememberedMounts::isValid(e));
  }

  void damagedSettings() {
    QVERIFY(RememberedMounts::fromJson("").isEmpty());
    QVERIFY(RememberedMounts::fromJson("not json").isEmpty());
    QVERIFY(RememberedMounts::fromJson(R"({"remote":"a:"})").isEmpty());
    QVERIFY(RememberedMounts::fromJson(R"([1, "x", null])").isEmpty());
    // wrong types read as empty, so the entry is dropped
    QVERIFY(RememberedMounts::fromJson(R"([{"remote":5,"folder":true}])").isEmpty());

    // bad ones are skipped, good ones kept; one mount per folder
    Entry bad = good();
    bad.cacheMode = "x";
    Entry same = good();
    same.remote = "other:";
    QCOMPARE(RememberedMounts::fromJson(RememberedMounts::toJson({bad, good(), same})).size(), 1);

    // at most 32
    QList<Entry> many;
    for (int i = 0; i < 50; ++i) {
      Entry e = good();
#ifdef Q_OS_WIN
      if (i > 22) break;
      e.folder = QString(QChar('D' + i)) + ":";
#else
      e.folder = QString("/mnt/m%1").arg(i);
#endif
      many << e;
    }
#ifdef Q_OS_WIN
    QVERIFY(RememberedMounts::fromJson(RememberedMounts::toJson(many)).size() == many.size());
#else
    QCOMPARE(RememberedMounts::fromJson(RememberedMounts::toJson(many)).size(), 32);
#endif
  }

  void rememberAndForget() {
    QTemporaryDir dir;
    QSettings settings(dir.filePath("s.ini"), QSettings::IniFormat);
    RememberedMounts::remember(settings, good());
    QCOMPARE(RememberedMounts::load(settings).size(), 1);
    // the same folder again replaces it
    Entry other = good();
    other.remote = "onedrive:";
    RememberedMounts::remember(settings, other);
    QCOMPARE(RememberedMounts::load(settings).size(), 1);
    QCOMPARE(RememberedMounts::load(settings)[0].remote, QString("onedrive:"));
    // forgetting needs both to match
    RememberedMounts::forget(settings, "gdrive:Photos", other.folder);
    QCOMPARE(RememberedMounts::load(settings).size(), 1);
    RememberedMounts::forget(settings, "onedrive:", other.folder);
    QVERIFY(RememberedMounts::load(settings).isEmpty());
    QVERIFY(!settings.contains("Mounts/remembered"));
    // an invalid one is never stored
    Entry bad = good();
    bad.folder = "-x";
    RememberedMounts::remember(settings, bad);
    QVERIFY(RememberedMounts::load(settings).isEmpty());
  }
};

QTEST_GUILESS_MAIN(TestStartAndMounts)
#include "test_start_and_mounts.moc"
