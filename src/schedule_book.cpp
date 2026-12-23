#include "schedule_book.h"

#include "utils.h"

namespace {
const char *kCatchUp = "Settings/runMissedSchedules";
// after a start: the network and the rest of the computer come first
constexpr int kFirstMissedSecs = 60;
constexpr int kBetweenMissedSecs = 30;
} // namespace

QString ScheduleBook::key(const QUuid &id) const {
  return mGroup + "/" + id.toString(QUuid::WithoutBraces);
}

QString ScheduleBook::turnKey(const QUuid &id) const {
  return mGroup + "LastTurn/" + id.toString(QUuid::WithoutBraces);
}

bool ScheduleBook::catchesUp() { return GetSettings()->value(kCatchUp, true).toBool(); }

void ScheduleBook::setCatchesUp(bool on) { GetSettings()->setValue(kCatchUp, on); }

void ScheduleBook::load() {
  mSchedules.clear();
  mNext.clear();
  const bool catchUp = catchesUp();
  const QDateTime now = QDateTime::currentDateTime();
  int missed = 0;
  auto settings = GetSettings();
  settings->beginGroup(mGroup);
  const QStringList keys = settings->childKeys();
  settings->endGroup();
  for (const QString &k : keys) {
    const QUuid id(k);
    const Schedule s = Schedule::parse(settings->value(mGroup + "/" + k).toString());
    if (id.isNull() || !s.enabled()) {
      continue;
    }
    mSchedules.insert(id, s);
    const QDateTime last =
        QDateTime::fromString(settings->value(turnKey(id)).toString(), Qt::ISODate).toLocalTime();
    if (!last.isValid() || last > now) { // new to this, or the clock was wrong
      settings->setValue(turnKey(id), now.toUTC().toString(Qt::ISODate));
    }
    QDateTime at = s.nextAfterStart(last, now, catchUp);
    if (at <= now) {
      at = now.addSecs(kFirstMissedSecs + kBetweenMissedSecs * missed++);
    }
    mNext.insert(id, at);
  }
}

void ScheduleBook::set(const QUuid &id, const Schedule &s) {
  if (!s.enabled()) {
    remove(id);
    return;
  }
  GetSettings()->setValue(key(id), s.serialize());
  mSchedules.insert(id, s);
  hadItsTurn(id, QDateTime::currentDateTime()); // it starts from here
}

void ScheduleBook::remove(const QUuid &id) {
  auto settings = GetSettings();
  settings->remove(key(id));
  settings->remove(turnKey(id));
  mSchedules.remove(id);
  mNext.remove(id);
}

bool ScheduleBook::isDue(const QUuid &id, const QDateTime &now) const {
  const QDateTime at = mNext.value(id);
  return at.isValid() && now >= at;
}

void ScheduleBook::hadItsTurn(const QUuid &id, const QDateTime &now) {
  GetSettings()->setValue(turnKey(id), now.toUTC().toString(Qt::ISODate));
  mNext.insert(id, mSchedules.value(id).next(now));
}
