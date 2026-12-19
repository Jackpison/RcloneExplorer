#include "home_rules.h"

#include <QtTest>

class TestHomeRules : public QObject {
  Q_OBJECT

private slots:
  void signedOut() {
    // what rclone prints when a token can't be refreshed
    QVERIFY(Home::looksSignedOut(
        "Failed to create file system: couldn't fetch token: invalid_grant: maybe token "
        "expired? - try refreshing with \"rclone config reconnect Drive:\""));
    QVERIFY(Home::looksSignedOut("oauth2: cannot fetch token: 401 Unauthorized"));
    QVERIFY(Home::looksSignedOut("InvalidAuthenticationToken: Access token has expired"));
  }

  void notSignedOut() {
    // a network problem must not ask anyone to sign in again
    QVERIFY(!Home::looksSignedOut(""));
    QVERIFY(!Home::looksSignedOut("dial tcp: lookup www.googleapis.com: no such host"));
    QVERIFY(!Home::looksSignedOut("context deadline exceeded (Client.Timeout exceeded)"));
    QVERIFY(!Home::looksSignedOut("connection reset by peer; reconnecting"));
    QVERIFY(!Home::looksSignedOut("directory not found"));
  }

  void pins() {
    QString r, p;
    QVERIFY(Home::Pins::split("Photos:Big", &r, &p));
    QCOMPARE(r, QString("Photos"));
    QCOMPARE(p, QString("Big"));
    QVERIFY(Home::Pins::split("My drive:Work/2026/", &r, &p));
    QCOMPARE(r, QString("My drive"));
    QCOMPARE(p, QString("Work/2026"));
    QVERIFY(Home::Pins::split("Dysk_ą:Zdjęcia", &r, &p)); // other alphabets
  }

  void badPins() {
    QVERIFY(!Home::Pins::split("", nullptr, nullptr));
    QVERIFY(!Home::Pins::split("Photos", nullptr, nullptr));       // no colon
    QVERIFY(!Home::Pins::split(":Big", nullptr, nullptr));         // no remote
    QVERIFY(!Home::Pins::split("Photos:", nullptr, nullptr));      // the top: it has a card
    QVERIFY(!Home::Pins::split("Photos:a/../b", nullptr, nullptr)); // no climbing out
    QVERIFY(!Home::Pins::split("Photos:a//b", nullptr, nullptr));
    QVERIFY(!Home::Pins::split("Photos:a\nb", nullptr, nullptr));
    QVERIFY(!Home::Pins::split("Photos\n:Big", nullptr, nullptr));
    QVERIFY(!Home::Pins::split("-x:Big", nullptr, nullptr)); // never looks like an option
    QVERIFY(!Home::Pins::split("a/b:c", nullptr, nullptr));
    QVERIFY(!Home::Pins::split("Photos:" + QString(1200, 'a'), nullptr, nullptr));
  }
};

QTEST_GUILESS_MAIN(TestHomeRules)
#include "test_home_rules.moc"
