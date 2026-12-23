// Every style must have a picture for every kind of file, and an icon handed
// out earlier must follow a change of style.
#include "file_icons.h"
#include <QTest>

class TestFileIcons : public QObject {
  Q_OBJECT
private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName("rclone-explorer-test");
    QCoreApplication::setApplicationName("test_file_icons");
  }

  void everyStyleIsComplete() {
    const QStringList names{"a.jpg", "a.mp4", "a.mp3", "a.zip", "a.pdf", "a.xlsx", "a.pptx",
                            "a.docx", "a.txt", "a.py", "a.exe", "a.unknown", "noextension"};
    const QList<FileIcons::Style> styles = FileIcons::styles();
    QCOMPARE(styles.size(), 5);
    for (const FileIcons::Style &s : styles) {
      FileIcons::setStyle(s.id);
      QCOMPARE(FileIcons::style(), s.id);
      QVERIFY2(drawnPixels(FileIcons::icon("folder", true)) > 40, qPrintable(s.id));
      for (const QString &name : names) {
        QVERIFY2(drawnPixels(FileIcons::icon(name, false)) > 40, qPrintable(s.id + ' ' + name));
      }
      QVERIFY(!FileIcons::preview(s.id).pixmap(QSize(74, 22)).isNull());
    }
  }

  void oldIconFollowsTheStyle() {
    FileIcons::setStyle("colour");
    const QIcon icon = FileIcons::icon("a.pdf", false);
    const QImage before = icon.pixmap(32, 32).toImage();
    FileIcons::setStyle("line");
    QVERIFY(icon.pixmap(32, 32).toImage() != before);
  }

  void capitalsDontMatter() {
    QCOMPARE(FileIcons::icon("A.PDF", false).cacheKey(), FileIcons::icon("b.pdf", false).cacheKey());
  }

  void unknownStyleIsTheDefault() {
    FileIcons::setStyle("../../nonsense");
    QCOMPARE(FileIcons::style(), QString("colour"));
  }

private:
  static int drawnPixels(const QIcon &icon) {
    const QImage image = icon.pixmap(QSize(24, 24)).toImage();
    int n = 0;
    for (int y = 0; y < image.height(); ++y) {
      for (int x = 0; x < image.width(); ++x) {
        n += image.pixelColor(x, y).alpha() > 60 ? 1 : 0;
      }
    }
    return n;
  }
};

QTEST_MAIN(TestFileIcons)
#include "test_file_icons.moc"
