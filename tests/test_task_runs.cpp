#include "task_runs.h"

#include <QtTest>

class TestTaskRuns : public QObject {
  Q_OBJECT

private slots:
  void keepsHowARunEnded() {
    const QDateTime at(QDate(2026, 12, 24), QTime(9, 30));
    const TaskRuns::Run run = TaskRuns::fromList(TaskRuns::toList({at, "done", "1.2 GiB in 4s"}));
    QVERIFY(run.isValid());
    QCOMPARE(run.at, at);
    QCOMPARE(run.result, QString("done"));
    QCOMPARE(run.detail, QString("1.2 GiB in 4s"));
  }

  void anythingElseIsNoRun() {
    QVERIFY(!TaskRuns::fromList({}).isValid());
    QVERIFY(!TaskRuns::fromList({"2026-12-24T09:30:00Z", "done"}).isValid());
    QVERIFY(!TaskRuns::fromList({"yesterday", "done", ""}).isValid());
    QVERIFY(!TaskRuns::fromList({"2026-12-24T09:30:00Z", "<b>great</b>", ""}).isValid());
  }

  void longErrorsAreCut() {
    const QStringList list =
        TaskRuns::toList({QDateTime::currentDateTime(), "failed", QString(5000, 'x')});
    QCOMPARE(list[2].size(), 400);
    QCOMPARE(TaskRuns::fromList({list[0], list[1], QString(5000, 'x')}).detail.size(), 400);
  }

  void storesPerTask() {
    QTemporaryDir dir;
    // a file of its own, never the registry; Windows stores nothing without a name
    QCoreApplication::setOrganizationName("rclone-explorer-test");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path());
    const QUuid a = QUuid::createUuid(), b = QUuid::createUuid();
    TaskRuns::save(a, {QDateTime::currentDateTime(), "failed", "directory not found, 100%"});
    QCOMPARE(TaskRuns::last(a).detail, QString("directory not found, 100%"));
    QVERIFY(!QDir(dir.path()).isEmpty());
    QVERIFY(!TaskRuns::last(b).isValid());
    TaskRuns::remove(a);
    QVERIFY(!TaskRuns::last(a).isValid());
  }
};

QTEST_GUILESS_MAIN(TestTaskRuns)
#include "test_task_runs.moc"
