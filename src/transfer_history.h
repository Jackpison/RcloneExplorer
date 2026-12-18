#pragma once

#include <QDateTime>
#include <QJsonArray>
#include <QList>
#include <QString>

// Finished transfers, kept across restarts in transfer_history.json beside
// tasks.bin. Newest first, at most MaxEntries, so the file stays small.
namespace TransferHistory {

constexpr int MaxEntries = 500;

struct Entry {
  QDateTime finished;
  QString title;   // what the card said, e.g. "Upload to Photos:"
  QString source;
  QString dest;
  QString result;  // "done", "failed" or "stopped"
  QString summary; // e.g. "Done · 12 MiB in 4s"
};

// Pure helpers (tested): unknown results, bad dates and over-long text are
// dropped or cut, and at most MaxEntries are kept.
QJsonArray toJson(const QList<Entry> &entries);
QList<Entry> fromJson(const QJsonArray &array);

QList<Entry> load();
void add(const Entry &entry);
void clear();

} // namespace TransferHistory
