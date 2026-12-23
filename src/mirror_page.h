#pragma once

#include "mirror_sizes.h"
#include "mirror.h"
#include "pch.h"
#include "schedule.h"
#include "two_way.h"

class JobWidget;

// The Mirror page: every mirror as a card with its two sides next to each
// other (size, file count and a Matches / Differs badge), Check (a dry run whose
// changes are listed right here) and Sync (normal transfers on the Transfers
// page), plus History, Clean up trash and per-mirror schedules. The runs are in
// mirror_page.cpp, the cards in mirror_cards.cpp.
class MirrorPage : public QWidget {
  Q_OBJECT

public:
  using AddTransfer = std::function<JobWidget *(const QString &message, const QString &source,
                                                const QString &dest, const QStringList &args)>;
  MirrorPage(AddTransfer addTransfer, std::function<void()> showTransfers,
             QWidget *parent = nullptr);
  ~MirrorPage();

  // name -> type of every configured remote; `order` as in the sidebar
  void setRemotes(const QMap<QString, QString> &remotes, const QStringList &order);

  // Adds the mirrors not already here (by id), with their schedules, and
  // saves. Returns how many were added.
  int importPlans(const QList<Mirror::Plan> &plans, const QHash<QUuid, Schedule> &schedules);
  bool hasPlan(const QUuid &id) const { return find(id) != nullptr; }
  int planCount() const { return int(mPlans.size()); }
  // whether a copy named in the history still belongs to a mirror
  bool hasCopy(const QString &source, const QString &dest) const;

signals:
  // a check or sync has ended (not when it was stopped): for a notification
  void runFinished(const QString &title, const QString &text, bool problem, bool sync);

protected:
  void showEvent(QShowEvent *e) override;
  // a folder dragged here from the file manager: a new mirror of it
  void dragEnterEvent(QDragEnterEvent *e) override;
  void dragLeaveEvent(QDragLeaveEvent *e) override;
  void dropEvent(QDropEvent *e) override;

private:
  bool mStale = false; // a rebuild was skipped while the page was hidden
  QString mDragFolder; // the folder being dragged over the page
  AddTransfer mAddTransfer;
  std::function<void()> mShowTransfers;
  QMap<QString, QString> mRemotes;
  QStringList mOrder;
  QList<Mirror::Plan> mPlans;

  MirrorSizes *mSizes = nullptr;
  bool mCountAll = false; // asked for: also what is known from the last sync
  MirrorSizes::Size sizeOf(const Mirror::Plan &plan, const Mirror::Target &side);

  // ---- runs
  struct Pair {
    QUuid plan;
    int target = 0;
    QString source, dest, sourceRemote, destRemote;
    QString status; // waiting, running, done, error, cancelled
    Mirror::Changes changes;
    QStringList errors;
    QString trash, report;
    QPointer<JobWidget> job;
    QPointer<QProcess> proc;
    // both ways (two_way.h)
    bool twoWay = false;
    bool first = false; // combines both sides, removes nothing
    bool force = false; // "Sync anyway"
    QString state;      // its memory
    std::shared_ptr<TwoWay::LogReader> log;
    TwoWay::Result result;
    QString note;       // instead of a list of changes
    int total() const { return twoWay ? result.count() : changes.total(); }
  };
  QList<Pair> mPairs;
  int mRun = 0; // counts runs, so that news from an earlier run is ignored
  bool mSync = false;
  bool mActive = false;
  bool mConfirming = false;
  bool mPumping = false;
  bool mStopping = false;
  bool mDismissed = false;
  QDateTime mStarted;
  bool mByHand = false; // not started by a schedule
  QUuid mReveal;        // scroll to the results of this mirror once they are shown
  QString mStamp;
  std::unique_ptr<QTemporaryDir> mTmp;
  QSet<QString> mBusy;      // remotes with a copy/check writing to them
  QSet<QString> mOpenFiles; // "plan/target" whose file list is shown
  void start(bool sync, QList<QUuid> ids, bool interactive = true, bool force = false);
  void pump();
  void startPair(int i);
  bool startJob(int i, const QString &title, const QStringList &args);
  void startBoth(int i, const Mirror::Plan &plan);
  void runBoth(int i, bool force);
  void pairDone(int i, int code, const QString &error);
  void finishRun();
  void stop();
  QHash<QString, QDateTime> mLastSync; // "source|dest", from the history
  bool mHistoryRead = false;
  QDateTime lastSync(const Mirror::Plan &p);

  // ---- schedules (kept in the settings, like those of saved tasks)
  QHash<QUuid, Schedule> mSchedules;
  QHash<QUuid, QDateTime> mNextRun;
  QTimer mTimer;
  void loadSchedules();
  void editSchedule(const QUuid &id);
  void tick();

  // ---- interface
  QPushButton *mNew = nullptr, *mCheckAll = nullptr, *mSyncAll = nullptr;
  QPushButton *mHistory = nullptr;
  QAction *mTrash = nullptr;
  void cleanUpTrash();
  QWidget *mBanner = nullptr;
  QLabel *mBannerTitle = nullptr, *mBannerSub = nullptr;
  QPushButton *mApply = nullptr, *mGoTransfers = nullptr, *mStop = nullptr;
  QToolButton *mDismiss = nullptr;
  QScrollArea *mScroll = nullptr;
  QWidget *mListHost = nullptr;
  QTimer mRebuild;
  void rebuild();
  void scheduleRebuild() { mRebuild.start(); }
  void updateBanner();
  void forgetResult(const QUuid &id); // of a mirror that was removed or changed
  void forgetSizes(const Mirror::Plan &p);
  TwoWay::RunOptions bothWaysOptions(const Pair &pair, const Mirror::Plan &plan) const;
  QWidget *planCard(const Mirror::Plan &p);
  QWidget *placeBox(const QString &remote, const QString &path, const QString &meta,
                    QLabel *badge = nullptr);
  QLabel *stateBadge(const Mirror::Plan &p, int t, const MirrorSizes::Size &source, const MirrorSizes::Size &dest);
  const Pair *shownPair(const Mirror::Plan &p, int t) const;
  void addResults(QVBoxLayout *v, const Mirror::Plan &p, int t, const Pair &pair);
  QWidget *stopBox(const Mirror::Plan &p, const Pair &pair);
  void syncAnyway(const QUuid &id);
  void startOver(const QUuid &id);
  QString sideName(const Mirror::Plan &p, int side) const;
  QPair<QString, QString> stopText(const Mirror::Plan &p, const Pair &pair) const;
  QList<QPair<QPointer<QLabel>, QDateTime>> mAgo; // "5 min ago" labels to keep current
  void updateAgo();
  void reveal(const QUuid &id);
  QWidget *emptyState();
  const Mirror::Plan *find(const QUuid &id) const;
  void editPlan(const QUuid &id, const QString &presetRemote = QString(),
                const QString &presetPath = QString(),
                bool presetLocal = false); // null id: new mirror
public:
  // "Mirror this folder…" from a remote's page: a new mirror, source picked
  void newMirrorOf(const QString &remote, const QString &path);
  // a new mirror of a folder on this PC ("" = picked in the window)
  void newLocalMirror(const QString &path = QString());
  // the next scheduled check or sync of any mirror; invalid when none
  QDateTime nextScheduled(QString *title) const;
private:
  void removePlan(const QUuid &id);
  void save();
};
