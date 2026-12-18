#include "transfer_history.h"

#include <QJsonObject>
#include <QTimeZone>
#include <QtTest>

using namespace TransferHistory;

class TestTransferHistory : public QObject {
  Q_OBJECT

private slots:
  void roundTrips() {
    Entry e;
    e.finished = QDateTime(QDate(2026, 12, 18), QTime(10, 30), QTimeZone::utc());
    e.title = "Upload to Photos:";
    e.source = "/home/me/pics";
    e.dest = "Photos:2026";
    e.result = "done";
    e.summary = "Done · 12 MiB in 4s";
    const auto back = fromJson(toJson({e}));
    QCOMPARE(back.size(), 1);
    QCOMPARE(back[0].finished, e.finished);
    QCOMPARE(back[0].title, e.title);
    QCOMPARE(back[0].dest, e.dest);
    QCOMPARE(back[0].result, QString("done"));
    QCOMPARE(back[0].summary, e.summary);
  }

  void dropsWhatItDidNotWrite() {
    QJsonArray a;
    a.append(QJsonObject{{"finished", "2026-12-18T10:30:00Z"}, {"result", "hacked"}});
    a.append(QJsonObject{{"finished", "not a date"}, {"result", "done"}});
    a.append(QString("just text"));
    a.append(QJsonObject{{"finished", "2026-12-18T10:30:00Z"}, {"result", "failed"},
                         {"title", QString(5000, 'x')}});
    const auto list = fromJson(a);
    QCOMPARE(list.size(), 1);
    QCOMPARE(list[0].result, QString("failed"));
    QCOMPARE(list[0].title.size(), 2000); // over-long text is cut
  }

  void keepsTheNewest() {
    QList<Entry> many;
    for (int i = 0; i < MaxEntries + 50; ++i) {
      Entry e;
      e.finished = QDateTime(QDate(2026, 1, 1), QTime(0, 0), QTimeZone::UTC).addSecs(-i);
      e.result = "stopped";
      e.title = QString::number(i);
      many << e;
    }
    const QJsonArray a = toJson(many);
    QCOMPARE(a.size(), MaxEntries);
    QCOMPARE(fromJson(a).first().title, QString("0"));
  }
};

QTEST_GUILESS_MAIN(TestTransferHistory)
#include "test_transfer_history.moc"
