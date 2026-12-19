#include "job_options.h"
#include "list_of_job_options.h"
#include "utils.h"

#include <QDataStream>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

namespace {
bool writeBytes(const QString &path, const QByteArray &data) {
  QFile f(path);
  return f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(data) == data.size();
}
} // namespace

class TestJobOptions : public QObject {
  Q_OBJECT

private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName("RcloneExplorerTestJobOptions");
    QCoreApplication::setApplicationName("RcloneExplorerTestJobOptions");
  }

  void rejectsTruncatedAndInvalidEnum() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QByteArray trunc;
    QDataStream out(&trunc, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_5_2);
    out << QStringLiteral("JobOptions");
    const QString truncPath = dir.filePath("trunc.bin");
    QVERIFY(writeBytes(truncPath, trunc));
    QList<JobOptions *> outTasks;
    QVERIFY(!ListOfJobOptions::readFile(truncPath, &outTasks));
    QVERIFY(outTasks.isEmpty());

    QByteArray badEnum;
    QDataStream out2(&badEnum, QIODevice::WriteOnly);
    out2.setVersion(QDataStream::Qt_5_2);
    out2 << QStringLiteral("JobOptions") << qint32(3) << QString("d")
         << qint32(9999) << qint32(9999) << false << qint32(9999)
         << false << false << false << qint32(9999) << false << false << false
         << QString() << QString() << QString() << QString() << QString()
         << QString() << QString() << QString() << QString() << QString()
         << QString() << false << QString() << QString() << false
         << QString("src") << QString("dst") << false << QUuid::createUuid();
    const QString badPath = dir.filePath("bad.bin");
    QVERIFY(writeBytes(badPath, badEnum));
    QVERIFY(!ListOfJobOptions::readFile(badPath, &outTasks));
    QVERIFY(outTasks.isEmpty());
  }

  void rejectsVersionZero() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_5_2);
    out << QStringLiteral("JobOptions") << qint32(0);
    const QString p = dir.filePath("v0.bin");
    QVERIFY(writeBytes(p, bytes));
    QList<JobOptions *> outTasks;
    QVERIFY(!ListOfJobOptions::readFile(p, &outTasks));
    QVERIFY(outTasks.isEmpty());
  }

  void getOptionsSkipsEmptyFieldsAndCrlf() {
    JobOptions jo(true);
    jo.operation = JobOptions::Copy;
    jo.transfers.clear();
    jo.checkers.clear();
    jo.connectTimeout.clear();
    jo.idleTimeout.clear();
    jo.retries.clear();
    jo.lowLevelRetries.clear();
    jo.excluded = "*.tmp\r\n\r\n   \n*.bak\r\n";
    jo.source = "r:a";
    jo.dest = "/tmp/b";
    const QStringList args = jo.getOptions();
    QVERIFY(!args.contains("--transfers"));
    QVERIFY(!args.contains("--contimeout"));
    QCOMPARE(args.count("--exclude"), 2);
    QVERIFY(args.contains("*.tmp"));
    QVERIFY(args.contains("*.bak"));
    QVERIFY(!args.contains("*.tmp\r"));
    QVERIFY(!args.contains(""));
  }

  void compareVersionNeverThrows() {
    QCOMPARE(compareVersion("1.50.0-beta.0.abcdef", "1.50"), 0u);
    QCOMPARE(compareVersion("v1.50", "1.50"), 2u);
    QCOMPARE(compareVersion("1.50.0.0.9999999999999", "1.50"), 1u);
    QCOMPARE(compareVersion("1.49", "1.50"), 2u);
    QCOMPARE(compareVersion("1.68", "1.50"), 1u);
  }
};

QTEST_MAIN(TestJobOptions)
#include "test_job_options.moc"
