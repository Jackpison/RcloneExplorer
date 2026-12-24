// The programs of an open vault end when the app is killed. This test starts
// itself as "the app", which starts itself again as "the program"; that one
// writes to a file for as long as it lives.
#include "utils.h"
#include "vault_guard.h"

#include <QtTest>

class TestVaultGuard : public QObject {
  Q_OBJECT

  static bool stillWriting(const QString &file) {
    const qint64 before = QFileInfo(file).size();
    QTest::qWait(1000);
    return QFileInfo(file).size() > before;
  }

private slots:
  void endsWithTheApp() {
    QTemporaryDir dir;
    const QString file = dir.filePath("alive");
    QProcess app;
    app.start(QCoreApplication::applicationFilePath(), {"--app", file});
    QVERIFY(app.waitForStarted());
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(file).size() > 3, 20000);
    QVERIFY(stillWriting(file));
    app.kill(); // no chance to clean up
    QVERIFY(app.waitForFinished());
    QTRY_VERIFY_WITH_TIMEOUT(!stillWriting(file), 10000);
  }

  // started and stopped like any other process otherwise
  void worksAsUsual() {
    QProcess p;
    VaultGuard::endWithApp(&p);
    p.start(QCoreApplication::applicationFilePath(), {"--echo"});
    p.write("hello\n");
    p.closeWriteChannel();
    QVERIFY(p.waitForFinished(20000));
    QCOMPARE(p.exitCode(), 7);
    QCOMPARE(p.readAllStandardOutput().trimmed(), QByteArray("hello"));
  }
};

int main(int argc, char **argv) {
  QCoreApplication app(argc, argv);
  const QStringList args = app.arguments();
  if (args.value(1) == "--echo") {
    char line[100] = {};
    if (std::fgets(line, sizeof line, stdin)) {
      std::fputs(line, stdout);
    }
    return 7;
  }
  if (args.value(1) == "--app") {
    QProcess program;
    VaultGuard::endWithApp(&program);
    program.start(app.applicationFilePath(), {"--program", args.value(2)});
    QTimer::singleShot(60000, &app, &QCoreApplication::quit);
    return app.exec();
  }
  if (args.value(1) == "--program") {
    QFile f(args.value(2));
    for (int i = 0; i < 300 && f.open(QIODevice::Append); ++i) {
      f.write("x");
      f.close();
      QThread::msleep(100);
    }
    return 0;
  }
  TestVaultGuard test;
  return QTest::qExec(&test, argc, argv);
}
#include "test_vault_guard.moc"
