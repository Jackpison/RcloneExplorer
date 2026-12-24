#include "task_runs.h"

#include "utils.h"

namespace TaskRuns {

namespace {
constexpr int kMaxDetail = 400;
QString key(const QUuid &task) { return "TaskRuns/" + task.toString(QUuid::WithoutBraces); }
} // namespace

QStringList toList(const Run &run) {
  return {run.at.toUTC().toString(Qt::ISODate), run.result, run.detail.left(kMaxDetail)};
}

Run fromList(const QStringList &list) {
  static const QStringList known = {"done", "failed", "stopped"};
  if (list.size() != 3 || !known.contains(list[1])) {
    return {};
  }
  const QDateTime at = QDateTime::fromString(list[0], Qt::ISODate);
  if (!at.isValid()) {
    return {};
  }
  return {at.toLocalTime(), list[1], list[2].left(kMaxDetail)};
}

Run last(const QUuid &task) { return fromList(GetSettings()->value(key(task)).toStringList()); }

void save(const QUuid &task, const Run &run) { GetSettings()->setValue(key(task), toList(run)); }

void remove(const QUuid &task) { GetSettings()->remove(key(task)); }

} // namespace TaskRuns
