#pragma once

#include "mirror.h"

#include <QSet>

// A mirror that works both ways: a change on either side is copied to the
// other, with "rclone bisync". This file holds what can be decided without a
// GUI: the command line, reading rclone's log, and the small state folder that
// remembers what both sides looked like after the last sync. It is unit tested
// (tests/test_two_way.cpp, which also runs a real rclone).
//
// Side 1 is the mirror's source, side 2 its one destination.
namespace TwoWay {

// ---- state: <data folder>/two-way/<mirror id>-<hash of what it syncs>

// Changing the folders, the skipped files or the Google Docs choice gives
// another folder, so an old memory is never used for other folders.
QString stateDir(const QString &dataDir, const Mirror::Plan &plan);
// Never synced: nothing is remembered.
bool neverSynced(const QString &stateDir);
// The next run combines both sides and removes nothing: never synced, or both
// sides were empty the last time (rclone refuses to go on from nothing).
bool needsFirstSync(const QString &stateDir);
// Files and folders remembered of the fuller side; -1 when unknown.
int remembered(const QString &stateDir);
// What side 1 or 2 held after the last sync; nothing when unknown.
struct Totals {
  qint64 files = 0, folders = 0, bytes = 0;
};
std::optional<Totals> totals(const QString &stateDir, int side);
// When both sides were last in step; invalid when never.
QDateTime lastSync(const QString &stateDir);
// Removes the memory of a mirror, except the folder `keep` ("" = all of it).
void forget(const QString &dataDir, const QUuid &id, const QString &keep = QString());
// rclone locks the state while it works. After a crash or a forced stop the
// lock stays for two minutes: lets it expire now if its rclone is gone.
// False while that rclone still runs.
bool releaseLock(const QString &stateDir);

// ---- the run

struct RunOptions {
  bool dryRun = false;
  bool first = false; // see needsFirstSync()
  bool force = false; // the user has confirmed what the safety stop found
  QString stamp;      // trash snapshot name, see Mirror::stampFormat()
  QString stateDir;
  bool buckets1 = false, buckets2 = false; // see Mirror::bucketStorage()
};
QStringList args(const Mirror::Plan &plan, const RunOptions &o);
// The trash snapshot of side 1 or 2.
QString trash(const Mirror::Plan &plan, int side, const QString &stamp, bool buckets);

enum class Stop {
  None,
  ManyDeleted, // more than half of a side's files are missing
  AllChanged,  // every file of a side was changed
  EmptySide,   // a side that had files is empty
  Missing,     // a side was not found
  Busy,        // another run of this mirror has not ended
  FirstNeeded, // rclone can't use what it remembered
  OldRclone    // rclone is too old for this
};

struct Result {
  // names, at most kNames of each; the counts are complete
  static constexpr int kNames = 1000;
  QStringList sent, received, trash1, trash2;
  QStringList kept; // "Budget.xlsx · Budget.conflict1.xlsx"
  int sentCount = 0, receivedCount = 0, trash1Count = 0, trash2Count = 0, keptCount = 0;
  Stop stop = Stop::None;
  int side = 0;               // the side a stop is about; 0 = unknown
  int missing = 0, total = 0; // for ManyDeleted
  int changed = 0, deleted = 0; // found on both sides together
  int moved = 0; // of those deleted: a new file of that name is elsewhere on that side
  bool noDates = false; // a side does not store when files were changed
  QStringList openFiles; // could not be replaced: open in another program (at most 5)
  QStringList clashes; // a file on one side, a folder on the other (at most 5)
  QStringList errors; // rclone's own words, at most 5
  int trashCount() const { return trash1Count + trash2Count; }
  int count() const { return sentCount + receivedCount + trashCount() + keptCount; }
};

// Reads the log line by line, as rclone writes it.
class LogReader {
public:
  void line(const QString &text);
  const Result &result() const { return mResult; }

private:
  Result mResult;
  void add(QStringList &names, int &count, const QString &name);
  QHash<QString, int> mGone[2], mNew[2]; // names per side, to notice moved files
  int mTo = 0;       // the side being copied to
  bool mRetries = false; // after a problem rclone tries again and repeats names
  QString mConflict; // the file changed on both sides that is being settled
  QSet<QString> mCopies; // its renamed copies: not counted as sent or received
};

// Editing the only file of a small folder also counts as "all files changed",
// deleting or replacing it as "too many deletes", and so does a large folder
// with a new name. True when it is safe to go on without asking (few files are
// really gone or changed, and old copies go to the trash).
bool harmless(const Result &r, const Mirror::Plan &plan);

} // namespace TwoWay
