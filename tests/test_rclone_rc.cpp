#include "rclone_rc.h"
#include "utils.h"

#include <QEventLoop>
#include <QFile>
#include <QJsonObject>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

class TestRcloneRc : public QObject {
  Q_OBJECT

private slots:
  void initTestCase() {
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setOrganizationName("RcloneExplorerTestRcloneRc");
    QCoreApplication::setApplicationName("RcloneExplorerTestRcloneRc");
  }

  void failedToStartAllowsRestartAndStopCancelsQueuedCall() {
    SetRclone("/nonexistent/rclone_for_rc_test");
    const auto reset = qScopeGuard([] { SetRclone(QString()); });
    RcloneRc rc;
    int failures = 0;
    QObject::connect(&rc, &RcloneRc::failed, &rc, [&](const QString &) { ++failures; });
    rc.start();
    QTRY_COMPARE_WITH_TIMEOUT(failures, 1, 2000);
    // Starting again after FailedToStart must not silently return.
    rc.start();
    QTRY_COMPARE_WITH_TIMEOUT(failures, 2, 2000);

    bool called = false;
    rc.call("core/noop", {}, [&](const QJsonObject &, const QString &) { called = true; });
    rc.stop();
    QEventLoop loop;
    QTimer::singleShot(50, &loop, &QEventLoop::quit);
    loop.exec();
    QVERIFY(!called);
  }

#ifndef Q_OS_WIN
  void httpErrorWithoutJsonErrorFieldFails() {
    QTcpServer srv;
    QVERIFY(srv.listen(QHostAddress::LocalHost, 0));
    QObject::connect(&srv, &QTcpServer::newConnection, &srv, [&] {
      QTcpSocket *sock = srv.nextPendingConnection();
      auto buf = std::make_shared<QByteArray>();
      auto replied = std::make_shared<bool>(false);
      QObject::connect(sock, &QTcpSocket::readyRead, sock, [sock, buf, replied] {
        buf->append(sock->readAll());
        if (*replied || !buf->contains("\r\n\r\n")) {
          return;
        }
        *replied = true;
        sock->write("HTTP/1.1 500 Internal Server Error\r\n"
                    "Content-Type: application/json\r\n"
                    "Content-Length: 2\r\n"
                    "Connection: close\r\n\r\n{}");
        sock->flush();
        sock->disconnectFromHost();
      });
    });

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString fake = dir.filePath("fake.sh");
    QFile f(fake);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QString("#!/bin/sh\necho '2026/01/01 00:00:00 NOTICE: Serving remote control on "
                    "http://127.0.0.1:%1/' >&2\nsleep 5\n")
                .arg(srv.serverPort())
                .toUtf8());
    f.close();
    QVERIFY(QFile::setPermissions(fake, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                            QFileDevice::ExeOwner));
    const QString conf = dir.filePath("empty.conf");
    QFile cf(conf);
    QVERIFY(cf.open(QIODevice::WriteOnly));
    cf.close();
    SetRclone(fake);
    SetRcloneConf(conf);
    const auto reset = qScopeGuard([] {
      SetRclone(QString());
      SetRcloneConf(QString());
    });

    RcloneRc rc;
    QString err;
    bool gotAnswer = false;
    QObject::connect(&rc, &RcloneRc::ready, &rc, [&] {
      rc.call("core/noop", {}, [&](const QJsonObject &, const QString &e) {
        err = e;
        gotAnswer = true;
      });
    });
    rc.start();
    QTRY_VERIFY_WITH_TIMEOUT(gotAnswer, 3000);
    QVERIFY(!err.isEmpty());
    rc.stop();
  }
#endif
};

QTEST_MAIN(TestRcloneRc)
#include "test_rclone_rc.moc"
