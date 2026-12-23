#pragma once

#include "schedule.h"

#include <QHash>
#include <QUuid>

// The schedules of the saved tasks, or those of the mirrors, and when each one
// runs next. Kept in the settings: the schedule itself, and when it last had
// its turn, so a run missed while the app was closed can be made up for.
class ScheduleBook {
public:
  // `group` in the settings: "Schedules" or "MirrorSchedules"
  explicit ScheduleBook(const QString &group) : mGroup(group) {}

  // Reads them; what was missed gets its turn soon after (one after the other).
  void load();

  bool isEmpty() const { return mSchedules.isEmpty(); }
  bool contains(const QUuid &id) const { return mSchedules.contains(id); }
  QList<QUuid> ids() const { return mSchedules.keys(); }
  Schedule value(const QUuid &id) const { return mSchedules.value(id); }
  void set(const QUuid &id, const Schedule &s); // one that is off is removed
  void remove(const QUuid &id);

  QDateTime next(const QUuid &id) const { return mNext.value(id); }
  bool isDue(const QUuid &id, const QDateTime &now) const;
  // It runs now, or this turn is skipped: on to the next one.
  void hadItsTurn(const QUuid &id, const QDateTime &now);

  // Settings > General: run what was missed while the app was closed
  static bool catchesUp();
  static void setCatchesUp(bool on);

private:
  QString mGroup;
  QHash<QUuid, Schedule> mSchedules;
  QHash<QUuid, QDateTime> mNext;

  QString key(const QUuid &id) const;
  QString turnKey(const QUuid &id) const;
};
