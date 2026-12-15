#include <QtTest>

#include "open_file.h"
#include "plurals.h"

class TestOpenFile : public QObject {
  Q_OBJECT

private slots:
  void risky() {
    QVERIFY(OpenFile::isRisky("setup.exe"));
    QVERIFY(OpenFile::isRisky("SETUP.EXE"));
    QVERIFY(OpenFile::isRisky("setup.exe. . "));  // Windows ignores trailing dots and spaces
    QVERIFY(OpenFile::isRisky("run.sh"));
    QVERIFY(OpenFile::isRisky("shortcut.lnk"));
    QVERIFY(OpenFile::isRisky("Tool.AppImage"));
    QVERIFY(!OpenFile::isRisky("photo.jpg"));
    QVERIFY(!OpenFile::isRisky("notes"));
    QVERIFY(!OpenFile::isRisky(".bashrc"));
    QVERIFY(!OpenFile::isRisky("report.exe.pdf"));
    // a long name that would be cut to end in ".exe"
    const QString sneaky = QString(146, 'a') + ".exe" + QString(20, 'b');
    QVERIFY(OpenFile::safeName(sneaky).endsWith(".exe"));
    QVERIFY(OpenFile::isRisky(sneaky));
  }

  void safeName() {
    QCOMPARE(OpenFile::safeName("a/b\\c:d*e?f\"g<h>i|j"), QString("a_b_c_d_e_f_g_h_i_j"));
    QCOMPARE(OpenFile::safeName("tab\there"), QString("tab_here"));
    QCOMPARE(OpenFile::safeName(".."), QString("file"));
    QCOMPARE(OpenFile::safeName("."), QString("file"));
    QCOMPARE(OpenFile::safeName(""), QString("file"));
    QCOMPARE(OpenFile::safeName("name. . "), QString("name"));
    const QString longName = QString(300, 'x') + ".jpg";
    const QString cut = OpenFile::safeName(longName);
    QCOMPARE(cut.size(), 150);
    QVERIFY(cut.endsWith(".jpg"));
  }

  void copyName() {
    QCOMPARE(OpenFile::copyName("Beach.jpg", false, {}), QString("Beach (copy).jpg"));
    QCOMPARE(OpenFile::copyName("Beach.jpg", false, {"beach (copy).jpg"}),
             QString("Beach (copy 2).jpg"));
    QCOMPARE(OpenFile::copyName("Album.v2", true, {}), QString("Album.v2 (copy)"));
    QCOMPARE(OpenFile::copyName(".bashrc", false, {}), QString(".bashrc (copy)"));
  }

  void temporaryPath() {
    const QString p = OpenFile::temporaryPathFor("../../evil.txt");
    QVERIFY(!p.isEmpty());
    QCOMPARE(QFileInfo(p).fileName(), QString(".._.._evil.txt"));
    const QFileInfo dir(QFileInfo(p).path());
    QVERIFY(dir.isDir());
    QCOMPARE(dir.permissions() & (QFile::ReadGroup | QFile::ReadOther | QFile::WriteOther),
             QFileDevice::Permissions());
    QDir(dir.absoluteFilePath()).removeRecursively();
  }

  void plurals() {
    QCOMPARE(EnglishPlurals::apply("%n file(s)", 1), QString("%n file"));
    QCOMPARE(EnglishPlurals::apply("%n file(s)", 0), QString("%n files"));
    QCOMPARE(EnglishPlurals::apply("%n item(s), %n folder(s)", 2), QString("%n items, %n folders"));
    EnglishPlurals t;
    QCoreApplication::installTranslator(&t);
    QCOMPARE(QCoreApplication::translate("x", "%n item(s)", nullptr, 1), QString("1 item"));
    QCOMPARE(QCoreApplication::translate("x", "%n item(s)", nullptr, 3), QString("3 items"));
    QCOMPARE(QCoreApplication::translate("x", "No count (s)"), QString("No count (s)"));
    QCoreApplication::removeTranslator(&t);
  }
};

QTEST_GUILESS_MAIN(TestOpenFile)
#include "test_open_file.moc"
