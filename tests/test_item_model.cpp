#include "item_model.h"
#include "theme.h"
#include "utils.h"

#include <climits>
#include <QFile>
#include <QLabel>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTreeView>
#include <QtTest>

class TestItemModel : public QObject {
  Q_OBJECT

private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName("RcloneExplorerTestItemModel");
    QCoreApplication::setApplicationName("RcloneExplorerTestItemModel");
  }

  // Links in a label follow a switch between light and dark.
  void linkColours() {
    Theme::save(Theme::Light);
    Theme::apply();
    QLabel link("<a href=\"#\">Work it out</a>");
    link.resize(200, 30);
    const auto strongest = [&link]() {
      const QImage i = link.grab().toImage();
      const QColor back = i.pixelColor(199, 29);
      QColor best = back;
      int most = 0;
      for (int y = 0; y < i.height(); ++y) {
        for (int x = 0; x < i.width(); ++x) {
          const QColor c = i.pixelColor(x, y);
          const int d = qAbs(c.lightness() - back.lightness());
          if (d > most) {
            most = d;
            best = c;
          }
        }
      }
      return best;
    };
    const QColor light = strongest();
    Theme::save(Theme::Dark);
    Theme::apply();
    const QColor dark = strongest();
    QVERIFY2(dark.lightness() > light.lightness() + 40,
             qPrintable(light.name() + " -> " + dark.name()));
    QCOMPARE(link.text(), QString("<a href=\"#\">Work it out</a>"));
  }

  void invalidIndexGuards() {
    ItemModel m("remote", nullptr);
    QVERIFY(!m.isLoading(QModelIndex()));
    QVERIFY(!m.canDropMimeData(nullptr, Qt::CopyAction, 0, 0, QModelIndex()));
    m.rename(QModelIndex(), "x");
    QVERIFY(!m.removeRows(0, 0, QModelIndex()));
    QVERIFY(!m.removeRows(0, -1, QModelIndex()));
    QVERIFY(!m.removeRows(0, INT_MAX, QModelIndex()));
  }

  void failedToStartStopsSpinnerAndEmitsError() {
    SetRclone("/nonexistent/rclone_for_item_model_test");
    ItemModel m("remote", nullptr);
    QString failedErr;
    QObject::connect(&m, &ItemModel::loadFailed, &m,
                     [&](const QString &, const QString &err) { failedErr = err; });
    const QModelIndex root = m.addRoot("remote", "");
    m.fetchMore(root);
    QTRY_VERIFY_WITH_TIMEOUT(!failedErr.isEmpty(), 2000);
    QVERIFY(!m.isFolderLoading(root));
  }

  // Folders unfolded in a tree: only the one that is opened is listed, also
  // while a filter hides rows.
  void treeListsOnlyWhatIsOpened() {
    const QString rclone = QStandardPaths::findExecutable("rclone");
    if (rclone.isEmpty()) {
      QSKIP("rclone is not in the PATH");
    }
    SetRclone(rclone);
    QTemporaryDir dir;
    qputenv("RCLONE_CONFIG", dir.filePath("rclone.conf").toUtf8());
    for (const char *f : {"one/deep/x", "two/deep/x", "three/deep/x"}) {
      QVERIFY(QDir(dir.path()).mkpath("files/" + QString(f)));
    }
    qputenv("RCLONE_CONFIG_REMOTE_TYPE", "alias");
    qputenv("RCLONE_CONFIG_REMOTE_REMOTE", dir.filePath("files").toUtf8());
    ItemModel m("remote", nullptr);
    const QPersistentModelIndex root = m.addRoot("remote", "");
    QTreeView tree;
    tree.setModel(&m);
    tree.setRootIndex(root);
    tree.resize(400, 300);
    tree.show();
    m.fetchMore(root);
    QTRY_VERIFY_WITH_TIMEOUT(!m.needsLoad(root) && !m.isFolderLoading(root), 20000);
    QCOMPARE(m.rowCount(root), 3);
    QCOMPARE(m.rowCount(m.index(0, 0, root)), 0); // asking lists nothing
    tree.setRowHidden(1, root, true);
    tree.grab();
    QTest::qWait(100);
    int unlisted = 0;
    for (int r = 0; r < 3; ++r) {
      unlisted += m.needsLoad(m.index(r, 0, root)) ? 1 : 0;
    }
    QCOMPARE(unlisted, 3);
    const QPersistentModelIndex first = m.index(0, 0, root);
    tree.expand(first);
    QTRY_VERIFY_WITH_TIMEOUT(!m.needsLoad(first) && !m.isFolderLoading(first), 20000);
    tree.grab();
    QCOMPARE(m.rowCount(first), 1);
    QVERIFY(m.needsLoad(m.index(0, 0, first)));
    QVERIFY(m.needsLoad(m.index(2, 0, root)));
    qunsetenv("RCLONE_CONFIG");
  }

#ifndef Q_OS_WIN
  void removingLoadingFolderIsSafe() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString fake = dir.filePath("slow.sh");
    QFile f(fake);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("#!/bin/sh\nsleep 2\n");
    f.close();
    QVERIFY(QFile::setPermissions(fake, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                            QFileDevice::ExeOwner));
    SetRclone(fake);

    ItemModel m("remote", nullptr);
    const QModelIndex root = m.addRoot("remote", "");
    m.fetchMore(root);
    QVERIFY(m.isFolderLoading(root));
    QVERIFY(m.removeRows(0, 1, QModelIndex()));
    QEventLoop loop;
    QTimer::singleShot(250, &loop, &QEventLoop::quit);
    loop.exec();
  }
#endif
};

QTEST_MAIN(TestItemModel)
#include "test_item_model.moc"
