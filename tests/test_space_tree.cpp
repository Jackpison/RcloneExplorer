#include "space_tree.h"

#include <QtTest>

class TestSpaceTree : public QObject {
  Q_OBJECT

private slots:
  void addsUpEveryFolder() {
    SpaceTree t;
    t.add("100;a.txt\n2000;Photos/b.jpg\n30;Photos/Trips/c.jpg\n5;Docs/d;e.txt\n-1;Docs/Plan\n");
    t.finish();
    QCOMPARE(t.size(), 2135);
    QCOMPARE(t.files(), 5);
    QCOMPARE(t.folder("Photos")->size, 2030);
    QCOMPARE(t.folder("Photos/Trips")->files, 1);
    QCOMPARE(t.folder("Docs")->size, 5); // a Google document has no size
    QVERIFY(!t.folder("Photos/None"));
    QCOMPARE(SpaceTree::path(t.folder("Photos/Trips")), QString("Photos/Trips"));

    const auto top = SpaceTree::entries(t.folder(""));
    QCOMPARE(top.size(), 3);
    QCOMPARE(top[0].name, QString("Photos"));
    QCOMPARE(top[1].kind, SpaceTree::Entry::OtherFiles);
    QCOMPARE(top[1].size, 100);
    QCOMPARE(top[2].name, QString("Docs"));
  }

  // the output comes in pieces, also in the middle of a letter
  void piecesOfAnySize() {
    const QByteArray all = QByteArrayLiteral("7;F\xc3\xb6ter/\xc3\xa4.txt\r\n11;F\xc3\xb6ter/x/y.bin\n13;z");
    for (int n = 1; n < all.size(); ++n) {
      SpaceTree t;
      for (int i = 0; i < all.size(); i += n) {
        t.add(all.mid(i, n));
      }
      t.finish();
      QCOMPARE(t.size(), 31);
      QCOMPARE(t.folder(QString::fromUtf8("F\xc3\xb6ter"))->size, 18);
    }
  }

  void keepsOnlyTheLargestFiles() {
    SpaceTree t;
    const qint64 big = SpaceTree::LargeSize;
    for (int i = 0; i < 25; ++i) {
      t.add(QByteArray::number(big + (i * 7) % 25) + ";f" + QByteArray::number(i) + "\n");
    }
    t.add("5;small\n");
    const auto list = SpaceTree::entries(t.folder(""));
    QCOMPARE(list.size(), SpaceTree::LargeFiles + 1);
    QCOMPARE(list[0].kind, SpaceTree::Entry::OtherFiles); // 16 files together
    QCOMPARE(list[0].files, 16);
    qint64 sum = 0;
    for (int i = 0; i < list.size(); ++i) {
      sum += list[i].size;
      if (i > 0) {
        QCOMPARE(list[i].size, big + 25 - i);
      }
    }
    QCOMPARE(sum, t.size());
  }

  void oddLinesAreLeftOut() {
    SpaceTree t;
    t.add("\nabc\n;x\n12;\nname;5\n9;dir/\n4;ok\n");
    QCOMPARE(t.files(), 1);
    QCOMPARE(t.size(), 4);
  }

  void aMillionFilesAreQuick() {
    QByteArray part;
    for (int i = 0; i < 10000; ++i) {
      part += "1000;Backup/2026/Folder " + QByteArray::number(i / 100) + "/file " +
              QByteArray::number(i) + ".dat\n";
    }
    SpaceTree t;
    QElapsedTimer timer;
    timer.start();
    for (int i = 0; i < 100; ++i) {
      t.add(part);
    }
    QCOMPARE(t.files(), 1000000);
    qInfo() << "1,000,000 files in" << timer.elapsed() << "ms";
    QVERIFY(timer.elapsed() < 10000);
  }
};

QTEST_GUILESS_MAIN(TestSpaceTree)
#include "test_space_tree.moc"
