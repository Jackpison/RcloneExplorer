#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QUuid>

// How the last run of each saved task ended, for the Saved tasks page. In the
// settings, so clearing the history of transfers does not touch it.
namespace TaskRuns {

struct Run {
  QDateTime at;   // when it ended
  QString result; // "done", "failed" or "stopped"
  QString detail; // done: "1.2 GiB in 4s"; failed: what rclone said last
  bool isValid() const { return at.isValid(); }
};

// Pure helpers (tested): anything unknown gives an invalid run, long text is cut.
QStringList toList(const Run &run);
Run fromList(const QStringList &list);

Run last(const QUuid &task);
void save(const QUuid &task, const Run &run);
void remove(const QUuid &task);

} // namespace TaskRuns
