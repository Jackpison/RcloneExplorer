#include <QtTest>

#include "open_file.h"
#include "plurals.h"

class TestOpenFile : public QObject {
  Q_OBJECT

private slots:
  void risky() {
    QVERIFY(OpenLocally::isRisky("setup.exe"));
    QVERIFY(OpenLocally::isRisky("SETUP.EXE"));
    QVERIFY(OpenLocally::isRisky("setup.exe. . "));  // Windows ignores trailing dots and spaces
    QVERIFY(OpenLocally::isRisky("run.sh"));
    QVERIFY(OpenLocally::isRisky("shortcut.lnk"));
    QVERIFY(OpenLocally::isRisky("Tool.AppImage"));
    QVERIFY(!OpenLocally::isRisky("photo.jpg"));
    QVERIFY(!OpenLocally::isRisky("notes"));
    QVERIFY(!OpenLocally::isRisky(".bashrc"));
    QVERIFY(!OpenLocally::isRisky("report.exe.pdf"));
    // a long name that would be cut to end in ".exe"
    const QString sneaky = QString(146, 'a') + ".exe" + QString(20, 'b');
    QVERIFY(OpenLocally::safeName(sneaky).endsWith(".exe"));
    QVERIFY(OpenLocally::isRisky(sneaky));
  }

  void safeName() {
    QCOMPARE(OpenLocally::safeName("a/b\\c:d*e?f\"g<h>i|j"), QString("a_b_c_d_e_f_g_h_i_j"));
    QCOMPARE(OpenLocally::safeName("tab\there"), QString("tab_here"));
    QCOMPARE(OpenLocally::safeName(".."), QString("file"));
    QCOMPARE(OpenLocally::safeName("."), QString("file"));
    QCOMPARE(OpenLocally::safeName(""), QString("file"));
    QCOMPARE(OpenLocally::safeName("name. . "), QString("name"));
    const QString longName = QString(300, 'x') + ".jpg";
    const QString cut = OpenLocally::safeName(longName);
    QCOMPARE(cut.size(), 150);
    QVERIFY(cut.endsWith(".jpg"));
  }

  void copyName() {
    QCOMPARE(OpenLocally::copyName("Beach.jpg", false, {}), QString("Beach (copy).jpg"));
    QCOMPARE(OpenLocally::copyName("Beach.jpg", false, {"beach (copy).jpg"}),
             QString("Beach (copy 2).jpg"));
    QCOMPARE(OpenLocally::copyName("Album.v2", true, {}), QString("Album.v2 (copy)"));
    QCOMPARE(OpenLocally::copyName(".bashrc", false, {}), QString(".bashrc (copy)"));
  }

  void clashes() {
    QCOMPARE(OpenLocally::clashes({"a.txt", "b.txt"}, {"c.txt"}), QStringList());
    QCOMPARE(OpenLocally::clashes({"a.txt", "b.txt"}, {"B.TXT"}), QStringList{"b.txt"});
    // two picked items from different folders, both with this name
    QCOMPARE(OpenLocally::clashes({"a.txt", "a.txt"}, {}), QStringList{"a.txt"});
  }

  void temporaryPath() {
    QStandardPaths::setTestModeEnabled(true);
    const QString p = OpenLocally::temporaryPathFor("../../evil.txt");
    QVERIFY(!p.isEmpty());
    QCOMPARE(QFileInfo(p).fileName(), QString(".._.._evil.txt"));
    const QFileInfo dir(QFileInfo(p).path());
    auto guard = qScopeGuard([&] {
      QDir(dir.absoluteFilePath()).removeRecursively();
      QStandardPaths::setTestModeEnabled(false);
    });
    QVERIFY(dir.isDir());
#ifndef Q_OS_WIN
    // Windows keeps access in ACLs, which QFileInfo does not report by default;
    // the user's own temporary folder is private there already
    const QFileDevice::Permissions forbidden =
        QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup |
        QFile::ReadOther | QFile::WriteOther | QFile::ExeOther;
    QCOMPARE(dir.permissions() & forbidden, QFileDevice::Permissions());
#endif
  }

  void plurals() {
    QCOMPARE(EnglishPlurals::apply("%n file(s)", 1), QString("%n file"));
    QCOMPARE(EnglishPlurals::apply("%n file(s)", 0), QString("%n files"));
    QCOMPARE(EnglishPlurals::apply("%n item(s), %n folder(s)", 2), QString("%n items, %n folders"));
    EnglishPlurals t;
    QCoreApplication::installTranslator(&t);
    auto guard = qScopeGuard([&] { QCoreApplication::removeTranslator(&t); });
    QCOMPARE(QCoreApplication::translate("x", "%n item(s)", nullptr, 1), QString("1 item"));
    QCOMPARE(QCoreApplication::translate("x", "%n item(s)", nullptr, 3), QString("3 items"));
    QCOMPARE(QCoreApplication::translate("x", "No count (s)"), QString("No count (s)"));
  }

  void macWording() {
    QCOMPARE(EnglishPlurals::forMac("Choose a folder on this PC"), QString("Choose a folder on this Mac"));
    QCOMPARE(EnglishPlurals::forMac("Shown in File Explorer"), QString("Shown in Finder"));
    QCOMPARE(EnglishPlurals::forMac("Close to the system tray"), QString("Close to the menu bar"));
    QCOMPARE(EnglishPlurals::forMac("open a cloud as a drive letter."), QString("open a cloud as a folder."));
    // keys inside a text, but not a shortcut that QKeySequence reads
    QCOMPARE(EnglishPlurals::forMac("Search (Ctrl+Shift+F)"), QString::fromUtf8("Search (⇧⌘F)"));
    QCOMPARE(EnglishPlurals::forMac("Back (Alt+Left)"), QString::fromUtf8("Back (⌥←)"));
    QCOMPARE(EnglishPlurals::forMac("Ctrl+Shift+F"), QString("Ctrl+Shift+F"));
    QCOMPARE(EnglishPlurals::forMac("Alt+P"), QString("Alt+P"));
    QCOMPARE(EnglishPlurals::forMac("Rclone Explorer"), QString("Rclone Explorer"));
  }

  void marksDownloads() {
#ifdef Q_OS_MACOS
    QTemporaryDir dir;
    const QString path = dir.filePath("a file.txt");
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly) && f.write("x") == 1);
    f.close();
    OpenLocally::markAsDownloaded(path);
    QProcess p;
    p.start("/usr/bin/xattr", {"-p", "com.apple.quarantine", path});
    QVERIFY(p.waitForFinished());
    QVERIFY(p.readAllStandardOutput().startsWith("0081;"));
#endif
  }
};

QTEST_GUILESS_MAIN(TestOpenFile)
#include "test_open_file.moc"
