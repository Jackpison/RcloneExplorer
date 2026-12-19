// Files dropped from the file manager: which rclone runs they become, and
// (with a real rclone, when installed) that exactly the dropped items arrive.

#include "drop_upload.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QProcess>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

using namespace DropUpload;

namespace {
QSet<QString> gDirs;
bool fakeIsDir(const QString &p) { return gDirs.contains(p); }

QStringList rules(const Run &r) {
  QStringList out;
  for (int i = 1; i < r.filters.size(); i += 2) {
    out << r.filters[i];
  }
  return out;
}
} // namespace

class TestDropUpload : public QObject {
  Q_OBJECT

private slots:
  void escapesPatternCharacters() {
    QCOMPARE(escapeGlob("plain name.txt"), QString("plain name.txt"));
    QCOMPARE(escapeGlob("a*b?.txt"), QString("a\\*b\\?.txt"));
    QCOMPARE(escapeGlob("[x]{y}.txt"), QString("\\[x\\]\\{y\\}.txt"));
    QCOMPARE(escapeGlob("back\\slash"), QString("back\\\\slash"));
    QCOMPARE(escapeGlob("ünï ✓.txt"), QString("ünï ✓.txt"));
  }

  void normalizeRemovesDuplicatesAndNestedItems() {
    const QStringList n = normalize({"/home/me/Photos/", "/home/me/Photos", "/home/me/Photos/a.jpg",
                                     "/home/me/Photos2/b.jpg", "", "/home/me/doc.txt"});
    QCOMPARE(n, (QStringList{"/home/me/Photos", "/home/me/Photos2/b.jpg", "/home/me/doc.txt"}));
    // a folder whose name starts like another is not inside it
    QVERIFY(n.contains("/home/me/Photos2/b.jpg"));
    // a whole drive (with whatever else of it was dropped)
    QCOMPARE(normalize({"C:/Users/me/a.txt", "C:"}), (QStringList{"C:/"}));
#ifdef Q_OS_WIN
    QCOMPARE(normalize({"C:\\Users\\me\\a.txt"}), (QStringList{"C:/Users/me/a.txt"}));
#endif
  }

  void foldersAndFilesBecomeRuns() {
    gDirs = {"/home/me/Photos", "/home/me/Music"};
    const QVector<Run> runs =
        plan({"/home/me/Photos", "/home/me/a.txt", "/home/me/Music", "/home/me/b*.txt",
              "/tmp/c.txt"},
             6000, fakeIsDir);
    QCOMPARE(runs.size(), 4);
    QCOMPARE(runs[0].source, QString("/home/me/Photos"));
    QCOMPARE(runs[0].destSuffix, QString("Photos"));
    QVERIFY(runs[0].filters.isEmpty());
    QCOMPARE(runs[1].source, QString("/home/me/Music"));
    QCOMPARE(runs[1].destSuffix, QString("Music"));
    // files grouped by the folder they come from
    QCOMPARE(runs[2].source, QString("/home/me"));
    QVERIFY(runs[2].destSuffix.isEmpty());
    QCOMPARE(rules(runs[2]), (QStringList{"+ /a.txt", "+ /b\\*.txt", "- **"}));
    QCOMPARE(runs[3].source, QString("/tmp"));
    QCOMPARE(rules(runs[3]), (QStringList{"+ /c.txt", "- **"}));
    // every rule comes with its flag
    for (int i = 0; i < runs[2].filters.size(); i += 2) {
      QCOMPARE(runs[2].filters[i], QString("--filter"));
    }
  }

  void rootsAreHandledSafely() {
    gDirs.clear();
    const QVector<Run> runs = plan({"/", "D:/", "/x/y.txt"}, 6000, fakeIsDir);
    QCOMPARE(runs.size(), 2); // "/" is never uploaded by a drop
    QCOMPARE(runs[0].source, QString("D:/"));
    QCOMPARE(runs[0].destSuffix, QString("D"));
    QCOMPARE(runs[1].source, QString("/x"));
  }

  void longListsAreSplit() {
    gDirs.clear();
    QStringList many;
    for (int i = 0; i < 500; ++i) {
      many << QString("/data/file-with-a-fairly-long-name-%1.bin").arg(i);
    }
    const QVector<Run> runs = plan(many, 6000, fakeIsDir);
    QVERIFY(runs.size() > 1);
    int names = 0;
    QSet<QString> seen;
    for (const Run &r : runs) {
      QCOMPARE(r.source, QString("/data"));
      QCOMPARE(rules(r).last(), QString("- **"));
      int cost = 0;
      for (const QString &rule : rules(r)) {
        if (rule != "- **") {
          cost += rule.size() + 12;
          seen.insert(rule);
        }
      }
      QVERIFY2(cost <= 6000, qPrintable(QString::number(cost)));
      names += rules(r).size() - 1;
    }
    QCOMPARE(names, 500);
    QCOMPARE(seen.size(), 500);
  }

  // A real rclone copies exactly what was dropped: odd names included, the
  // file next to them left alone, a folder with its contents.
  void endToEndWithRclone() {
    const QString rclone = QStandardPaths::findExecutable("rclone");
    if (rclone.isEmpty()) {
      QSKIP("rclone is not installed");
    }
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString src = root.filePath("src");
    auto write = [&](const QString &rel) {
      const QString f = src + "/" + rel;
      QDir().mkpath(QFileInfo(f).path());
      QFile file(f);
      QVERIFY(file.open(QIODevice::WriteOnly));
      file.write(rel.toUtf8());
    };
    QStringList dropped = {"plain.txt", "space name.txt", "ünï ✓.txt", "[x].txt", "{y}.txt",
                           "dash-+.txt", "Photos"};
#ifndef Q_OS_WIN
    dropped << "star*.txt" << "q?.txt" << "back\\slash.txt";
#endif
    for (const QString &n : dropped) {
      if (n != "Photos") {
        write(n);
      }
    }
    write("Photos/a.jpg");
    write("Photos/Paris/b.jpg");
    write("not dropped.txt");
    write("x.txt"); // what "[x].txt" would match if it were not escaped
    write("Other/c.txt");

    for (int maxChars : {6000, 40}) { // 40: one file per run
      const QString dest = root.filePath(QString("dst%1").arg(maxChars));
      QStringList paths;
      for (const QString &n : dropped) {
        paths << src + "/" + n;
      }
      paths << src + "/Photos/a.jpg"; // inside a dropped folder: copied once
      const QVector<Run> runs = plan(paths, maxChars);
      for (const Run &r : runs) {
        const QString to = r.destSuffix.isEmpty() ? dest : dest + "/" + r.destSuffix;
        QProcess proc;
        proc.start(rclone, QStringList{"--config", root.filePath("none.conf"), "copy"} + r.filters
                               + QStringList{r.source, to});
        QVERIFY(proc.waitForFinished(60000));
        QVERIFY2(proc.exitCode() == 0, proc.readAllStandardError().constData());
      }
      QSet<QString> got;
      QDirIterator it(dest, QDir::Files, QDirIterator::Subdirectories);
      while (it.hasNext()) {
        got << QDir(dest).relativeFilePath(it.next());
      }
      QSet<QString> want;
      for (const QString &n : dropped) {
        if (n != "Photos") {
          want << n;
        }
      }
      want << "Photos/a.jpg" << "Photos/Paris/b.jpg";
      QCOMPARE(got, want);
    }
  }
};

QTEST_MAIN(TestDropUpload)
#include "test_drop_upload.moc"
