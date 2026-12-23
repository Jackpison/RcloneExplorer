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

  // the app was closed for a while: one run is made up for, never more
  void missedWhileClosed() {
    Schedule daily;
    daily.kind = Schedule::Daily;
    daily.time = QTime(2, 0);
    const QDateTime last(QDate(2026, 6, 10), QTime(2, 0, 5));
    const QDateTime now(QDate(2026, 6, 15), QTime(8, 0));
    QVERIFY(daily.nextAfterStart(last, now, true) <= now);
    // switched off, or nothing known: only the next time
    const QDateTime tomorrow(QDate(2026, 6, 16), QTime(2, 0));
    QCOMPARE(daily.nextAfterStart(last, now, false), tomorrow);
    QCOMPARE(daily.nextAfterStart(QDateTime(), now, true), tomorrow);
    // it had its turn this morning: nothing was missed
    QCOMPARE(daily.nextAfterStart(QDateTime(QDate(2026, 6, 15), QTime(2, 0, 9)), now, true),
             tomorrow);
    // the clock was ahead when it ran
    QCOMPARE(daily.nextAfterStart(now.addDays(40), now, true), tomorrow);
  }

  // "every 24 hours" must come round on a computer that is off every night
  void intervalGoesOnAfterARestart() {
    Schedule s;
    s.kind = Schedule::Interval;
    s.intervalMinutes = 24 * 60;
    const QDateTime last(QDate(2026, 6, 14), QTime(20, 0));
    QCOMPARE(s.nextAfterStart(last, last.addSecs(3600 * 12), true), last.addDays(1));
    QVERIFY(s.nextAfterStart(last, last.addDays(3), true) <= last.addDays(3));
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
