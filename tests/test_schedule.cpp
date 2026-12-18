#include "schedule.h"

#include <QtTest>

class TestSchedule : public QObject {
  Q_OBJECT

private slots:
  void invalidTimeDisablesSchedule() {
    const Schedule s = Schedule::parse("daily|60|99:99|0");
    QVERIFY(!s.enabled());
    QCOMPARE(s.kind, Schedule::Off);
  }

  void intervalBoundsAtSevenDays() {
    const Schedule hi = Schedule::parse("interval|59940|02:00|0");
    QVERIFY(hi.enabled());
    QCOMPARE(hi.intervalMinutes, 7 * 24 * 60);

    const Schedule lo = Schedule::parse("interval|0|02:00|0");
    QCOMPARE(lo.intervalMinutes, 1);
  }

  void nextDailyAdvancesPastCurrentTime() {
    Schedule s;
    s.kind = Schedule::Daily;
    s.time = QTime(9, 30);
    const QDateTime before(QDate(2026, 6, 15), QTime(8, 0));
    QCOMPARE(s.next(before), QDateTime(QDate(2026, 6, 15), QTime(9, 30)));
    const QDateTime after(QDate(2026, 6, 15), QTime(10, 0));
    QCOMPARE(s.next(after), QDateTime(QDate(2026, 6, 16), QTime(9, 30)));
  }

  void roundTripWeekly() {
    Schedule s;
    s.kind = Schedule::Weekly;
    s.time = QTime(21, 15);
    s.weekdays = (1 << 0) | (1 << 4);
    const Schedule back = Schedule::parse(s.serialize());
    QCOMPARE(back.kind, Schedule::Weekly);
    QCOMPARE(back.time, QTime(21, 15));
    QCOMPARE(back.weekdays, s.weekdays);
  }
};

QTEST_GUILESS_MAIN(TestSchedule)
#include "test_schedule.moc"
