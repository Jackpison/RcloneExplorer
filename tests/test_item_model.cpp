#include "item_model.h"
#include "utils.h"

#include <climits>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

class TestItemModel : public QObject {
  Q_OBJECT

private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName("RcloneExplorerTestItemModel");
    QCoreApplication::setApplicationName("RcloneExplorerTestItemModel");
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
    m.rowCount(root);
    QTRY_VERIFY_WITH_TIMEOUT(!failedErr.isEmpty(), 2000);
    QVERIFY(!m.isFolderLoading(root));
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
    m.rowCount(root);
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
