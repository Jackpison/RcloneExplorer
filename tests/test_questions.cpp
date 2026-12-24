// The app's own question and warning windows (theme.cpp).
#include "theme.h"

#include <QtTest>

class TestQuestions : public QObject {
  Q_OBJECT

  static QMessageBox *shown() { return qobject_cast<QMessageBox *>(QApplication::activeModalWidget()); }

private slots:
  void answers() {
    QWidget window;
    auto *card = new QWidget(&window);
    for (const bool yes : {true, false}) {
      QTimer::singleShot(100, &window, [yes]() {
        QVERIFY(shown());
        for (QAbstractButton *b : shown()->buttons()) {
          if (b->text() == (yes ? "Lock" : "Keep")) {
            b->click();
            return;
          }
        }
      });
      QCOMPARE(Theme::confirm(card, "Vault", "Lock it?", "Details", "Lock", "Keep"), yes);
    }
  }

  // A transfer, a stream or a vault can end by itself while its card asks
  // something, and then the card is gone.
  void askedByACardThatGoesAway() {
    QWidget window;
    window.show();
    auto *card = new QWidget(&window);
    QTimer::singleShot(100, card, [card]() {
      QVERIFY(shown());
      card->deleteLater();
    });
    QTimer::singleShot(3000, &window, []() { // it should not come to this
      if (shown()) {
        shown()->reject();
      }
    });
    QElapsedTimer t;
    t.start();
    QVERIFY(!Theme::confirm(card, "Vault", "Upload later?", QString(), "Later", "Keep"));
    QVERIFY(t.elapsed() < 2500);

    card = new QWidget(&window);
    QTimer::singleShot(100, card, [card]() { card->deleteLater(); });
    Theme::warn(card, "Vault", "A program still uses the vault.", QString());
  }

  // the transfer finished: "Cancel it?" makes no sense any more
  void withdrawn() {
    QWidget window;
    window.show();
    auto *card = new QWidget(&window), *other = new QWidget(&window);
    bool stayed = false;
    QTimer::singleShot(100, card, [&, card, other]() {
      Theme::withdrawQuestion(other);
      stayed = shown() && shown()->isVisible();
      Theme::withdrawQuestion(card);
    });
    QVERIFY(!Theme::confirm(card, "Transfer", "Cancel it?", QString(), "Cancel", "Keep"));
    QVERIFY(stayed);
  }

  void askedByAWindowThatGoesAway() {
    auto *window = new QWidget;
    window->show();
    QTimer::singleShot(100, window, [window]() { window->deleteLater(); });
    QVERIFY(!Theme::confirm(window, "Vault", "Upload later?", QString(), "Later", "Keep"));
  }

  // yes only to what was asked: a click counts, closing the window does not
  void closedWithoutAnAnswer() {
    QWidget window;
    QTimer::singleShot(100, &window, []() { shown()->close(); });
    QVERIFY(!Theme::confirm(&window, "Vault", "Lock it?", QString(), "Lock", "Keep"));
  }
};

QTEST_MAIN(TestQuestions)
#include "test_questions.moc"
