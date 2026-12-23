// Every style must have a picture for every kind of file, and an icon handed
// out earlier must follow a change of style.
#include "file_icons.h"
#include "theme.h"
#include <QTest>

class TestFileIcons : public QObject {
  Q_OBJECT
private slots:
  // a long name wraps within the width it is given, and keeps every letter
  void longNamesWrap() {
    const QChar mark(0x200B), dontJoin(0x200C);
    QStringList names{"quarterly_report_final_version_3.docx", "Presentation.pptx", "a b c.txt",
                      QString(180, 'n') + ".txt", "ffffffffffffffffffffffffffffffff", "",
                      "no_dots_but_official_and_final_ffi_ffl", QString(40, QChar(0x65E5))};
    for (int i = 0; i < 40; ++i) { // every place where "fi" can meet the edge
      names << QString(i, 'a') + "fi_final_affix_office_flow.doc";
    }
    // fonts differ in the letters they join
    QList<QFont> fonts{QApplication::font()};
    for (const QString &family : QFontDatabase::families()) {
      if (fonts.size() < 12 && QFontDatabase::isSmoothlyScalable(family) &&
          !QFontDatabase::writingSystems(family).contains(QFontDatabase::Symbol) &&
          !family.contains("Symbol") && !family.contains("Dingbats")) {
        fonts << QFont(family, 11);
      }
    }
    for (const QFont &font : std::as_const(fonts)) {
      const QFontMetrics fm(font);
      const int overhang = qMax(0, -fm.minRightBearing()); // of slanted letters
      for (const QString &name : std::as_const(names)) {
        for (int width = 90; width < 190; width += 7) {
          const QString text = Theme::breakable(name, fm, width, 60);
          QCOMPARE(QString(text).remove(mark).remove(dontJoin), name);
          QTextLayout layout(text, font);
          QTextOption option;
          option.setWrapMode(QTextOption::WordWrap);
          layout.setTextOption(option);
          layout.beginLayout();
          for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine()) {
            line.setLineWidth(width + 2);
            QVERIFY2(line.naturalTextWidth() <= width + 2 + overhang, qPrintable(font.family() + ": " + name));
          }
          layout.endLayout();
        }
      }
    }
    // only as many marks as lines can be seen, however long the name is
    const QFontMetrics fm(QApplication::font());
    QVERIFY(Theme::breakable(QString(5000, 'n'), fm, 100, 2).count(mark) <= 2);
  }

  // the groups of "What's inside" in the details pane
  void groups() {
    const QList<FileIcons::Group> all = FileIcons::groups();
    auto name = [&](const char *file) { return all.value(FileIcons::groupOf(file)).name; };
    QCOMPARE(name("a.JPG"), QString("Photos"));
    QCOMPARE(name("film.mkv"), QString("Videos"));
    QCOMPARE(name("song.flac"), QString("Music"));
    QCOMPARE(name("x.pdf"), QString("PDFs"));
    for (const char *doc : {"a.docx", "a.txt", "a.xlsx", "a.pptx"}) {
      QCOMPARE(name(doc), QString("Docs"));
    }
    QCOMPARE(name("a.zip"), QString("Archives"));
    QCOMPARE(name("a.py"), QString("Code"));
    QCOMPARE(name("a.exe"), QString("Apps"));
    QCOMPARE(all.last().name, QString("Other"));
    for (const char *other : {"no extension", ".hidden", "", "a.xyz"}) {
      QCOMPARE(name(other), QString("Other"));
    }
  }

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
