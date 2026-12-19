#include "transfer_history.h"

#include <QJsonObject>

namespace TransferHistory {

namespace {
QString cut(const QString &s, int max = 2000) { return s.left(max); }

bool knownResult(const QString &r) {
  return r == QLatin1String("done") || r == QLatin1String("failed") ||
         r == QLatin1String("stopped");
}
} // namespace

QJsonArray toJson(const QList<Entry> &entries) {
  QJsonArray array;
  for (const Entry &e : entries) {
    if (array.size() >= MaxEntries) {
      break;
    }
    if (!e.finished.isValid() || !knownResult(e.result)) {
      continue;
    }
    array.append(QJsonObject{{"finished", e.finished.toUTC().toString(Qt::ISODate)},
                             {"title", cut(e.title)},
                             {"source", cut(e.source)},
                             {"dest", cut(e.dest)},
                             {"result", e.result},
                             {"summary", cut(e.summary, 200)}});
  }
  return array;
}

QList<Entry> fromJson(const QJsonArray &array) {
  QList<Entry> list;
  for (const QJsonValue &v : array) {
    if (list.size() >= MaxEntries) {
      break;
    }
    const QJsonObject o = v.toObject();
    Entry e;
    e.finished = QDateTime::fromString(o.value("finished").toString(), Qt::ISODate);
    e.result = o.value("result").toString();
    if (!e.finished.isValid() || !knownResult(e.result)) {
      continue; // not something this app wrote
    }
    e.title = cut(o.value("title").toString());
    e.source = cut(o.value("source").toString());
    e.dest = cut(o.value("dest").toString());
    e.summary = cut(o.value("summary").toString(), 200);
    list << e;
  }
  return list;
}

} // namespace TransferHistory
