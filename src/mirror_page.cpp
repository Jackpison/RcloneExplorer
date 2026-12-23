#include "mirror_page.h"
#include "home_page.h"
#include "job_widget.h"
#include "mirror_dialog.h"
#include "mirror_tools.h"
#include "schedule_dialog.h"
#include "stop_rclone.h"
#include "theme.h"
#include "utils.h"

namespace {

// The first sync of a mirror that works both ways combines two folders: it
// starts with a click, never by itself.
bool waitsForFirstSync(const Mirror::Plan &p) {
  return p.twoWay && TwoWay::neverSynced(TwoWay::stateDir(MirrorStore::dataDir(), p));
}

// A stop that kept files from being removed, not a failure.
bool isSafetyStop(TwoWay::Stop s) {
  return s == TwoWay::Stop::ManyDeleted || s == TwoWay::Stop::AllChanged ||
         s == TwoWay::Stop::EmptySide;
}

// Both ways: rclone finishes the file it is copying (up to 30 seconds) and
// writes down where it stopped.
constexpr int kBothWaysGraceMs = 45 * 1000;

QString scheduleKey(const QUuid &id) {
  return "MirrorSchedules/" + id.toString(QUuid::WithoutBraces);
}

} // namespace

MirrorPage::MirrorPage(AddTransfer addTransfer, std::function<void()> showTransfers,
                       QWidget *parent)
    : QWidget(parent), mAddTransfer(std::move(addTransfer)),
      mShowTransfers(std::move(showTransfers)) {
  mPlans = MirrorStore::loadPlans();
  loadSchedules();
  setAcceptDrops(true);

  auto *v = new QVBoxLayout(this);
  v->setContentsMargins(32, 28, 32, 16);
  v->setSpacing(10);

  auto *title = new QLabel(tr("Mirror"));
  title->setObjectName("PageTitle");
  auto *subtitle = new QLabel(tr("Keep folders identical on this PC and your clouds. Drag a "
                                 "folder here to start."));
  subtitle->setObjectName("PageSubtitle");
  subtitle->setWordWrap(true);
  v->addWidget(title);
  v->addWidget(subtitle);

  auto *bar = new QHBoxLayout;
  bar->setSpacing(8);
  mNew = new QPushButton(Theme::icon("add", QColor("#1A1405")), tr("New mirror"));
  mNew->setProperty("accent", true);
  mCheckAll = new QPushButton(Theme::icon("dryrun"), tr("Check all"));
  mCheckAll->setToolTip(tr("List what a sync would change, without changing anything"));
  mSyncAll = new QPushButton(Theme::icon("update"), tr("Sync all"));
  mHistory = new QPushButton(Theme::icon("history"), tr("History"));
  auto *more = new QPushButton(Theme::icon("more"), QString());
  more->setToolTip(tr("More"));
  more->setAccessibleName(tr("More"));
  auto *menu = new QMenu(more);
  QAction *refresh = menu->addAction(Theme::icon("refresh"), tr("Count sizes and files again"));
  mTrash = menu->addAction(Theme::icon("delete"), tr("Clean up trash…"));
  QObject::connect(more, &QPushButton::clicked, this, [more, menu]() {
    menu->popup(more->mapToGlobal(QPoint(more->width() - menu->sizeHint().width(),
                                         more->height() + 4)));
  });
  QObject::connect(refresh, &QAction::triggered, this, [this]() {
    mCountAll = true;
    mSizes->forgetAll();
    rebuild();
  });
  bar->addWidget(mNew);
  bar->addWidget(mCheckAll);
  bar->addWidget(mSyncAll);
  bar->addStretch(1);
  bar->addWidget(mHistory);
  bar->addWidget(more);
  v->addSpacing(6);
  v->addLayout(bar);
  // on a narrow window the less used buttons show only their icon (the
  // name stays as a tooltip), the rarest first, so nothing is cut off
  const QList<QPushButton *> squeeze = {mHistory, mSyncAll, mCheckAll};
  QHash<QPushButton *, QString> full;
  for (QPushButton *b : squeeze) {
    full.insert(b, b->text());
    if (b->toolTip().isEmpty()) {
      b->setToolTip(b->text());
    }
  }
  Home::onResize(this, [this, squeeze, full, bar, more]() {
    const QMargins m = layout()->contentsMargins();
    const int room = width() - m.left() - m.right();
    auto needed = [&]() {
      int w = mNew->sizeHint().width() + more->sizeHint().width();
      for (QPushButton *b : squeeze) {
        w += b->sizeHint().width();
      }
      return w + bar->spacing() * int(squeeze.size() + 2) + 24; // + the stretch's minimum
    };
    for (QPushButton *b : squeeze) {
      b->setText(full.value(b));
    }
    for (QPushButton *b : squeeze) {
      if (needed() <= room) {
        break;
      }
      b->setText(QString());
    }
  });

  // banner: progress and results of the current / last run
  mBanner = new QWidget;
  mBanner->setObjectName("MirrorBanner");
  mBanner->setAttribute(Qt::WA_StyledBackground);
  auto *bh = new QHBoxLayout(mBanner);
  bh->setContentsMargins(16, 12, 10, 12);
  auto *bt = new QVBoxLayout;
  bt->setSpacing(2);
  mBannerTitle = new QLabel;
  mBannerTitle->setObjectName("MirrorBannerTitle");
  mBannerTitle->setWordWrap(true);
  mBannerSub = new QLabel;
  mBannerSub->setProperty("secondary", true);
  mBannerSub->setWordWrap(true);
  bt->addWidget(mBannerTitle);
  bt->addWidget(mBannerSub);
  bh->addLayout(bt, 1);
  mGoTransfers = new QPushButton(Theme::icon("transfers"), tr("Show transfers"));
  mStop = new QPushButton(Theme::icon("stop"), tr("Stop"));
  mApply = new QPushButton(Theme::icon("update", QColor("#1A1405")), tr("Apply these changes"));
  mApply->setProperty("accent", true);
  mDismiss = new QToolButton;
  mDismiss->setIcon(Theme::icon("close"));
  mDismiss->setAutoRaise(true);
  mDismiss->setToolTip(tr("Hide"));
  bh->addWidget(mGoTransfers);
  bh->addWidget(mStop);
  bh->addWidget(mApply);
  bh->addWidget(mDismiss);
  mBanner->hide();
  v->addWidget(mBanner);

  mScroll = new QScrollArea;
  mScroll->setWidgetResizable(true);
  mScroll->setFrameShape(QFrame::NoFrame);
  mScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  v->addWidget(mScroll, 1);

  QObject::connect(mNew, &QPushButton::clicked, this, [this]() { editPlan(QUuid()); });
  QObject::connect(mCheckAll, &QPushButton::clicked, this, [this]() { start(false, {}); });
  QObject::connect(mSyncAll, &QPushButton::clicked, this, [this]() { start(true, {}); });
  QObject::connect(mHistory, &QPushButton::clicked, this, [this]() {
    MirrorHistoryDialog d(this);
    d.exec();
  });
  QObject::connect(mTrash, &QAction::triggered, this, [this]() { cleanUpTrash(); });
  QObject::connect(mGoTransfers, &QPushButton::clicked, this, [this]() { mShowTransfers(); });
  QObject::connect(mStop, &QPushButton::clicked, this, [this]() { stop(); });
  QObject::connect(mApply, &QPushButton::clicked, this, [this]() {
    QList<QUuid> ids;
    for (const Pair &p : std::as_const(mPairs)) {
      if (!ids.contains(p.plan)) {
        ids << p.plan;
      }
    }
    start(true, ids);
  });
  QObject::connect(mDismiss, &QToolButton::clicked, this, [this]() {
    mDismissed = true;
    updateBanner();
    rebuild();
  });

  mSizes = new MirrorSizes(this);
  QObject::connect(mSizes, &MirrorSizes::changed, this, [this]() { scheduleRebuild(); });
  mRebuild.setSingleShot(true);
  mRebuild.setInterval(60);
  QObject::connect(&mRebuild, &QTimer::timeout, this, [this]() {
    if (QGuiApplication::mouseButtons() != Qt::NoButton) {
      mRebuild.start(); // a click on a replaced button would be lost
      return;
    }
    rebuild();
  });
  mTimer.setInterval(30 * 1000);
  QObject::connect(&mTimer, &QTimer::timeout, this, [this]() { tick(); });
  mTimer.start();
  QObject::connect(Theme::notifier(), &Theme::Notifier::changed, this, [this]() { rebuild(); });
  rebuild();
}

void MirrorPage::cleanUpTrash() {
  // every _SyncTrash a mirror may have filled: one per destination remote
  // (per bucket on S3 and the like), and one next to each folder on this PC
  QList<MirrorTrashDialog::Place> places;
  QSet<QString> seen;
  for (const auto &p : std::as_const(mPlans)) {
    QList<Mirror::Target> sides = p.targets;
    if (p.twoWay) {
      sides.prepend({p.sourceRemote, p.sourcePath});
    }
    for (const auto &t : std::as_const(sides)) {
      if (t.local() ? !Mirror::isLocalPath(t.path) || QDir(t.path).isRoot()
                    : !mRemotes.contains(t.remote)) {
        continue; // a hand-edited or removed destination: nothing to look into
      }
      const bool buckets = !t.local() && Mirror::bucketStorage(mRemotes.value(t.remote));
      if (buckets && t.path.isEmpty()) {
        continue; // never had one
      }
      const QString root = Mirror::trashRoot(t, buckets);
      if (seen.contains(root)) {
        continue;
      }
      seen.insert(root);
      places << MirrorTrashDialog::Place{
          t.local() ? tr("This PC · %1").arg(QDir::toNativeSeparators(QFileInfo(t.path).path()))
          : buckets ? t.remote + " · " + t.path.section('/', 0, 0)
                    : t.remote,
          t.local() ? QStringLiteral("local") : mRemotes.value(t.remote), root};
    }
  }
  MirrorTrashDialog d(places, this);
  d.exec();
}

MirrorPage::~MirrorPage() {
  for (Pair &p : mPairs) {
    if (p.proc) {
      p.proc->disconnect();
      p.proc->kill();
    }
  }
}

void MirrorPage::setRemotes(const QMap<QString, QString> &remotes, const QStringList &order) {
  mRemotes = remotes;
  mOrder = order;
  rebuild();
}

const Mirror::Plan *MirrorPage::find(const QUuid &id) const {
  for (const auto &p : mPlans) {
    if (p.id == id) {
      return &p;
    }
  }
  return nullptr;
}

bool MirrorPage::hasCopy(const QString &source, const QString &dest) const {
  return std::any_of(mPlans.cbegin(), mPlans.cend(), [&](const Mirror::Plan &p) {
    return Mirror::remotePath(p.sourceRemote, p.sourcePath) == source &&
           std::any_of(p.targets.cbegin(), p.targets.cend(),
                       [&](const Mirror::Target &t) { return Mirror::targetPath(t) == dest; });
  });
}

void MirrorPage::forgetResult(const QUuid &id) {
  if (mActive) {
    return; // a run needs its list as it is
  }
  mPairs.removeIf([&](const Pair &p) { return p.plan == id; });
  updateBanner();
}

void MirrorPage::forgetSizes(const Mirror::Plan &p) {
  mSizes->forget(Mirror::remotePath(p.sourceRemote, p.sourcePath));
  for (const Mirror::Target &t : p.targets) {
    mSizes->forget(Mirror::targetPath(t));
  }
}

void MirrorPage::save() {
  if (!MirrorStore::savePlans(mPlans)) {
    Theme::warn(this, tr("Mirrors not saved"), tr("Your mirrors could not be saved."),
                tr("Check that this folder can be written to and the disk is not "
                   "full:\n%1")
                    .arg(QDir::toNativeSeparators(MirrorStore::plansPath())));
  }
}

int MirrorPage::importPlans(const QList<Mirror::Plan> &plans,
                            const QHash<QUuid, Schedule> &schedules) {
  int added = 0;
  for (const Mirror::Plan &p : plans) {
    if (p.id.isNull() || find(p.id)) {
      continue;
    }
    mPlans.append(p);
    ++added;
    const Schedule s = schedules.value(p.id);
    if (s.enabled()) {
      GetSettings()->setValue(scheduleKey(p.id), s.serialize());
      mSchedules.insert(p.id, s);
    }
  }
  if (added > 0) {
    save();
    rebuild();
  }
  return added;
}

// ------------------------------------------------------------- sizes --

MirrorSizes::Size MirrorPage::sizeOf(const Mirror::Plan &plan, const Mirror::Target &side) {
  // a missing remote, or a hand-edited path that is not a folder on this PC
  if (side.local() ? !Mirror::isLocalPath(side.path) : !mRemotes.contains(side.remote)) {
    return {MirrorSizes::Size::Failed};
  }
  if (plan.twoWay && !side.local() && !mCountAll) {
    // rclone remembers what the last sync left there: a cloud need not be read again
    const bool first = side.remote == plan.sourceRemote && side.path == plan.sourcePath;
    if (const auto t = TwoWay::totals(TwoWay::stateDir(MirrorStore::dataDir(), plan), first ? 1 : 2)) {
      return {MirrorSizes::Size::Ready, t->files, t->bytes};
    }
  }
  const bool fromBuckets =
      !plan.localSource() && Mirror::bucketStorage(mRemotes.value(plan.sourceRemote));
  return mSizes->want(Mirror::targetPath(side), Mirror::filterArgs(plan, fromBuckets));
}

// ------------------------------------------------------------ editing --

void MirrorPage::newMirrorOf(const QString &remote, const QString &path) {
  editPlan(QUuid(), remote, path);
}

void MirrorPage::newLocalMirror(const QString &path) {
  editPlan(QUuid(), QString(), path, true);
}

namespace {
// the one local folder being dragged, or "" (files, several items, remote paths)
QString draggedFolder(const QMimeData *data) {
  if (!data || !data->hasUrls() || data->urls().size() != 1) {
    return QString();
  }
  const QUrl url = data->urls().first();
  if (!url.isLocalFile()) {
    return QString();
  }
  const QFileInfo info(url.toLocalFile());
  return info.isDir() ? info.absoluteFilePath() : QString();
}
} // namespace

void MirrorPage::dragEnterEvent(QDragEnterEvent *e) {
  // remembered now: some file managers no longer give the link at the drop
  mDragFolder = draggedFolder(e->mimeData());
  if (!mDragFolder.isEmpty()) {
    e->acceptProposedAction();
  }
}

void MirrorPage::dragLeaveEvent(QDragLeaveEvent *e) {
  mDragFolder.clear();
  QWidget::dragLeaveEvent(e);
}

void MirrorPage::dropEvent(QDropEvent *e) {
  QString folder = draggedFolder(e->mimeData());
  if (folder.isEmpty()) {
    folder = mDragFolder;
  }
  mDragFolder.clear();
  if (folder.isEmpty()) {
    return;
  }
  e->acceptProposedAction();
  // after the drop has finished, so the file manager is not kept waiting
  QTimer::singleShot(0, this, [this, folder]() { newLocalMirror(folder); });
}

void MirrorPage::editPlan(const QUuid &id, const QString &presetRemote,
                          const QString &presetPath, bool presetLocal) {
  const Mirror::Plan *existing = id.isNull() ? nullptr : find(id);
  MirrorDialog dialog(mRemotes, mOrder, mPlans, existing, this);
  if (!existing && presetLocal) {
    dialog.presetLocal(presetPath);
  } else if (!existing && !presetRemote.isEmpty()) {
    dialog.presetSource(presetRemote, presetPath);
  }
  mConfirming = true; // a schedule waits until the mirror is saved
  const bool accepted = dialog.exec() == QDialog::Accepted;
  mConfirming = false;
  if (!accepted) {
    return;
  }
  const Mirror::Plan p = dialog.plan();
  bool replaced = false;
  for (auto &x : mPlans) {
    if (x.id == p.id) {
      forgetSizes(x);
      x = p;
      replaced = true;
    }
  }
  if (!replaced) {
    mPlans << p;
  }
  // other folders or other skipped files: what both sides looked like is no use
  const QString data = MirrorStore::dataDir();
  TwoWay::forget(data, p.id, p.twoWay ? TwoWay::stateDir(data, p) : QString());
  forgetResult(p.id);
  save();
  scheduleRebuild();
}

void MirrorPage::removePlan(const QUuid &id) {
  const Mirror::Plan *p = find(id);
  if (!p) {
    return;
  }
  // a long path cannot wrap: shorten it in the middle, on a line of its own
  const QString what = p->localSource() ? p->title() : Mirror::remotePath(p->sourceRemote, p->sourcePath);
  const QString shown = fontMetrics().elidedText(what, Qt::ElideMiddle, 440);
  mConfirming = true;
  const bool yes = Theme::confirm(this, tr("Remove mirror"), tr("Remove this mirror?"),
                                  shown + "\n\n" + tr("Files already copied stay where they are."),
                                  tr("Remove"), tr("Keep"));
  mConfirming = false;
  p = find(id);
  if (!yes || !p) {
    return;
  }
  forgetSizes(*p);
  mPlans.removeIf([&](const Mirror::Plan &x) { return x.id == id; });
  TwoWay::forget(MirrorStore::dataDir(), id);
  GetSettings()->remove(scheduleKey(id));
  mSchedules.remove(id);
  mNextRun.remove(id);
  forgetResult(id);
  save();
  scheduleRebuild();
}

// ---------------------------------------------------------- schedules --

void MirrorPage::loadSchedules() {
  auto settings = GetSettings();
  settings->beginGroup("MirrorSchedules");
  for (const QString &key : settings->childKeys()) {
    const QUuid id(key);
    const Schedule s = Schedule::parse(settings->value(key).toString());
    if (!id.isNull() && s.enabled()) {
      mSchedules.insert(id, s);
    }
  }
  settings->endGroup();
}

void MirrorPage::editSchedule(const QUuid &id) {
  const Mirror::Plan *p = find(id);
  if (!p) {
    return;
  }
  ScheduleDialog dialog(tr("Mirror of %1").arg(p->title()), mSchedules.value(id), this);
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }
  const Schedule s = dialog.schedule();
  if (s.enabled()) {
    GetSettings()->setValue(scheduleKey(id), s.serialize());
    mSchedules.insert(id, s);
    mNextRun.insert(id, s.next(QDateTime::currentDateTime()));
  } else {
    GetSettings()->remove(scheduleKey(id));
    mSchedules.remove(id);
    mNextRun.remove(id);
  }
  scheduleRebuild();
}

QDateTime MirrorPage::nextScheduled(QString *title) const {
  const QDateTime now = QDateTime::currentDateTime();
  QDateTime best;
  for (const auto &p : std::as_const(mPlans)) {
    const auto s = mSchedules.constFind(p.id);
    if (s == mSchedules.constEnd() || waitsForFirstSync(p)) {
      continue;
    }
    const QDateTime at = mNextRun.value(p.id, s->next(now));
    if (at.isValid() && (!best.isValid() || at < best)) {
      best = at;
      if (title) {
        *title = tr("Mirror of %1").arg(p.title());
      }
    }
  }
  return best;
}

void MirrorPage::tick() {
  updateAgo();
  if (mConfirming) {
    return;
  }
  const QDateTime now = QDateTime::currentDateTime();
  for (const auto &p : std::as_const(mPlans)) {
    const auto s = mSchedules.constFind(p.id);
    if (s == mSchedules.constEnd()) {
      continue;
    }
    auto next = mNextRun.find(p.id);
    if (next == mNextRun.end() || !next.value().isValid()) {
      const QDateTime t = s->next(now);
      if (t.isValid()) {
        mNextRun.insert(p.id, t);
      }
      continue;
    }
    if (now < next.value() || mActive) {
      continue; // not due, or wait for the run in progress
    }
    mNextRun[p.id] = s->next(now);
    if (waitsForFirstSync(p)) {
      continue;
    }
    start(true, {p.id}, false);
    return; // one at a time; the others follow on the next ticks
  }
}

// ---------------------------------------------------------------- runs --

void MirrorPage::start(bool sync, QList<QUuid> ids, bool interactive, bool force) {
  if (mActive) {
    return;
  }
  if (ids.isEmpty()) {
    for (const auto &p : std::as_const(mPlans)) {
      ids << p.id;
    }
  }
  QList<Pair> pairs;
  bool deletes = false;
  for (const QUuid &id : ids) {
    const Mirror::Plan *p = find(id);
    if (!p) {
      continue;
    }
    deletes = deletes || p->mode == Mirror::DeleteMode::Delete;
    for (int t = 0; t < p->targets.size(); ++t) {
      Pair pair;
      pair.plan = p->id;
      pair.target = t;
      pair.source = Mirror::remotePath(p->sourceRemote, p->sourcePath);
      pair.dest = Mirror::targetPath(p->targets[t]);
      pair.sourceRemote = p->sourceRemote;
      pair.destRemote = p->targets[t].remote;
      pair.status = "waiting";
      pair.twoWay = p->twoWay;
      pair.force = force && p->twoWay;
      pairs << pair;
    }
  }
  if (pairs.isEmpty()) {
    return;
  }
  if (sync && deletes && interactive && !force) {
    mConfirming = true;
    const auto answer = QMessageBox::warning(
        this, tr("Sync"),
        tr("With at least one of these mirrors, a file removed on one side is permanently "
           "deleted on the other. Continue?"),
        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    mConfirming = false;
    if (answer != QMessageBox::Yes || mActive) {
      return;
    }
  }
  auto tmp = std::make_unique<QTemporaryDir>();
  if (!tmp->isValid()) {
    QMessageBox::warning(this, tr("Mirror"),
                         tr("Could not create a temporary folder for the mirror report."));
    return;
  }
  mPairs = pairs;
  ++mRun;
  mSync = sync;
  mByHand = interactive;
  mActive = true;
  mSizes->pause(true);
  mStopping = false;
  mDismissed = false;
  mOpenFiles.clear();
  mBusy.clear();
  mStarted = QDateTime::currentDateTime();
  mStamp = mStarted.toString(Mirror::stampFormat());
  mTmp = std::move(tmp);
  pump();
  updateBanner();
  scheduleRebuild();
}

void MirrorPage::pump() {
  if (mPumping) {
    return;
  }
  mPumping = true;
  auto conflicts = [this](const Pair &cand) {
    if (mBusy.contains(cand.destRemote)) {
      return true;
    }
    // both ways writes to its source too
    if ((cand.twoWay || !cand.sourceRemote.isEmpty()) && mBusy.contains(cand.sourceRemote)) {
      return true;
    }
    for (const Pair &r : std::as_const(mPairs)) {
      if (r.status == "running" && !r.sourceRemote.isEmpty() &&
          (r.sourceRemote == cand.destRemote ||
           (cand.twoWay && r.sourceRemote == cand.sourceRemote))) {
        return true;
      }
    }
    return false;
  };
  bool started;
  do {
    started = false;
    for (int i = 0; i < mPairs.size(); ++i) {
      if (mPairs[i].status == "waiting" && !conflicts(mPairs[i])) {
        startPair(i);
        started = true;
      }
    }
  } while (started && !mStopping && mActive);
  mPumping = false;
}

void MirrorPage::startPair(int i) {
  Pair &pair = mPairs[i];
  const Mirror::Plan *plan = find(pair.plan);
  if (!plan || pair.target >= plan->targets.size()) {
    pair.status = "running";
    pairDone(i, -1, tr("This mirror was changed or removed."));
    return;
  }
  const Mirror::Target target = plan->targets[pair.target];
  pair.status = "running";
  mBusy.insert(pair.destRemote);
  if (pair.twoWay) {
    mBusy.insert(pair.sourceRemote);
  }
  // Checked again on every run: the mirrors file may have been edited by hand,
  // or a folder turned into a link since the mirror was saved.
  const QString problem = Mirror::validate(*plan, mPlans);
  if (!problem.isEmpty()) {
    pairDone(i, -1, problem);
    return;
  }
  if (plan->twoWay != pair.twoWay) {
    pairDone(i, -1, tr("This mirror was changed or removed."));
    return;
  }
  if (pair.twoWay) {
    startBoth(i, Mirror::Plan(*plan));
    return;
  }
  Mirror::RunOptions o;
  o.dryRun = !mSync;
  o.stamp = mStamp;
  o.sourceBuckets = !plan->localSource() && Mirror::bucketStorage(mRemotes.value(plan->sourceRemote));
  o.targetBuckets = !target.local() && Mirror::bucketStorage(mRemotes.value(target.remote));
  o.reportFile = mTmp->filePath(QString("report-%1.txt").arg(i));
  pair.report = o.reportFile;
  if (mSync && plan->mode == Mirror::DeleteMode::Trash) {
    pair.trash = Mirror::trashFor(target, mStamp, o.targetBuckets);
  }
  const QStringList args = Mirror::syncArgs(*plan, target, o);

  if (mSync) {
    startJob(i, tr("Mirror %1 → %2").arg(pair.source, pair.dest), args);
  } else {
    const int run = mRun;
    pair.proc = MirrorUtil::runRclone(this, args, [this, i, run](int code, const QByteArray &, const QString &err) {
      if (run == mRun) {
        pairDone(i, code, code == 0 ? QString() : MirrorUtil::lastError(err));
      }
    });
  }
}

// Runs the sync as a normal transfer, on the Transfers page.
bool MirrorPage::startJob(int i, const QString &title, const QStringList &args) {
  Pair &pair = mPairs[i];
  JobWidget *job = mAddTransfer(title, pair.source, pair.dest, GetDefaultRcloneOptionsList() + args);
  pair.job = job;
  if (!job) {
    pairDone(i, -1, tr("The transfer could not be started."));
    return false;
  }
  job->setProperty("partOfMirror", true); // one notification for the run
  if (pair.log) {
    job->setStopGrace(kBothWaysGraceMs);
    QObject::connect(job, &JobWidget::outputLine, this,
                     [log = pair.log](const QString &line) { log->line(line); });
  }
  // The card stays on the Transfers page after this run: a later run must
  // not hear about it (closing an old card would end a copy of a new run).
  const int run = mRun;
  QObject::connect(job, &JobWidget::finished, this, [this, i, run](const QString &, bool ok) {
    if (run == mRun) {
      pairDone(i, ok ? 0 : 1, ok ? QString() : tr("See the transfer card on the Transfers page for details."));
    }
  });
  QObject::connect(job, &QObject::destroyed, this, [this, i, run]() {
    if (run == mRun) {
      pairDone(i, -2, tr("The transfer was closed."));
    }
  });
  // On Windows FailedToStart emits finished synchronously inside addTransfer().
  if (!job->isRunning()) {
    pairDone(i, 1, tr("The transfer could not be started."));
    return false;
  }
  return true;
}

// ---------------------------------------------------------- both ways --

void MirrorPage::startBoth(int i, const Mirror::Plan &plan) {
  Pair &pair = mPairs[i];
  const Mirror::Target source{plan.sourceRemote, plan.sourcePath};
  const Mirror::Target target = plan.targets.first();
  for (const Mirror::Target &t : {source, target}) {
    if (!t.local() && t.path.isEmpty() && Mirror::bucketStorage(mRemotes.value(t.remote))) {
      pairDone(i, -1, tr("The top level of %1 holds buckets, not files. Choose a bucket, or a "
                         "folder in one.").arg(t.remote));
      return;
    }
  }
  const auto stopped = [this, i](TwoWay::Stop why, int side) {
    mPairs[i].result.stop = why;
    mPairs[i].result.side = side;
    pairDone(i, -1, QString());
  };
  pair.state = TwoWay::stateDir(MirrorStore::dataDir(), plan);
  if (!TwoWay::releaseLock(pair.state)) {
    return stopped(TwoWay::Stop::Busy, 0);
  }
  pair.first = TwoWay::needsFirstSync(pair.state);
  // A folder on this PC that is gone (a drive that is not connected?) is never
  // created again: that would look as if every file in it had been deleted.
  if (source.local() && !QDir(source.path).exists()) {
    return stopped(TwoWay::Stop::Missing, 1);
  }
  if (target.local() && !QDir(target.path).exists() && !(mSync && TwoWay::neverSynced(pair.state))) {
    return stopped(TwoWay::Stop::Missing, 2);
  }

  const int run = mRun;
  if (pair.first && mSync) { // rclone wants both folders to exist
    pair.proc = MirrorUtil::runRclone(
        this, {"mkdir", pair.dest}, [this, i, run](int code, const QByteArray &, const QString &err) {
          if (run != mRun) {
            return;
          }
          if (code != 0 || mStopping) {
            pairDone(i, code ? code : -1, MirrorUtil::lastError(err));
            return;
          }
          runBoth(i, false);
        });
    return;
  }
  // rclone stops when every file of a side was changed, or most are gone. In a
  // folder with a few files that is normal, so look first (nothing is changed by
  // looking).
  const int files = TwoWay::remembered(pair.state);
  if (mSync && !pair.force && files >= 0 && files <= 20) {
    TwoWay::RunOptions o = bothWaysOptions(pair, plan);
    o.dryRun = true;
    pair.proc = MirrorUtil::runRclone(
        this, TwoWay::args(plan, o), [this, i, run, plan](int, const QByteArray &, const QString &err) {
          if (run != mRun) {
            return;
          }
          if (mStopping) {
            pairDone(i, -1, QString());
            return;
          }
          TwoWay::LogReader log;
          for (const QString &line : err.split('\n')) {
            log.line(line.trimmed());
          }
          runBoth(i, TwoWay::harmless(log.result(), plan));
        });
    return;
  }
  runBoth(i, pair.force);
}

TwoWay::RunOptions MirrorPage::bothWaysOptions(const Pair &pair, const Mirror::Plan &plan) const {
  const Mirror::Target &target = plan.targets.first();
  TwoWay::RunOptions o;
  o.dryRun = !mSync;
  o.first = pair.first;
  o.stamp = mStamp;
  o.stateDir = pair.state;
  o.buckets1 = !plan.localSource() && Mirror::bucketStorage(mRemotes.value(plan.sourceRemote));
  o.buckets2 = !target.local() && Mirror::bucketStorage(mRemotes.value(target.remote));
  return o;
}

void MirrorPage::runBoth(int i, bool force) {
  Pair &pair = mPairs[i];
  const Mirror::Plan *plan = find(pair.plan);
  if (!plan || !plan->twoWay || TwoWay::stateDir(MirrorStore::dataDir(), *plan) != pair.state) {
    pairDone(i, -1, tr("This mirror was changed or removed."));
    return;
  }
  TwoWay::RunOptions o = bothWaysOptions(pair, *plan);
  o.force = force || (!mSync && !pair.first); // a check lists what a safety stop is about
  const QStringList args = TwoWay::args(*plan, o);
  pair.log = std::make_shared<TwoWay::LogReader>();
  if (mSync) {
    startJob(i, tr("Mirror %1 ⇄ %2").arg(pair.source, pair.dest), args);
    return;
  }
  const int run = mRun;
  // read while it runs: the list of a large folder is long
  auto rest = std::make_shared<QByteArray>();
  const auto feed = [log = pair.log, rest](const QByteArray &more) {
    rest->append(more);
    qsizetype from = 0;
    for (qsizetype nl; (nl = rest->indexOf('\n', from)) >= 0; from = nl + 1) {
      log->line(QString::fromUtf8(QByteArrayView(*rest).sliced(from, nl - from)).trimmed());
    }
    rest->remove(0, from);
  };
  QProcess *proc = MirrorUtil::runRclone(
      this, args, [this, i, run, feed](int code, const QByteArray &, const QString &err) {
        feed(err.toUtf8() + '\n');
        if (run == mRun) {
          pairDone(i, code, code == 0 ? QString() : MirrorUtil::lastError(err));
        }
      });
  pair.proc = proc;
  QObject::connect(proc, &QProcess::readyReadStandardError, this,
                   [proc, feed]() { feed(proc->readAllStandardError()); });
}

void MirrorPage::pairDone(int i, int code, const QString &error) {
  if (i >= mPairs.size() || mPairs[i].status != "running") {
    return;
  }
  Pair &pair = mPairs[i];
  const Mirror::Plan *plan = find(pair.plan);
  if (plan && !pair.twoWay) {
    QFile report(pair.report);
    if (report.open(QIODevice::ReadOnly)) {
      pair.changes = Mirror::parseReport(report.readAll(), plan->mode);
    }
  }
  const bool cancelled = mStopping || (pair.job && pair.job->wasCancelled());
  if (pair.log) {
    pair.result = pair.log->result();
    pair.log.reset();
  }
  if (code != 0 && mSync && plan && pair.twoWay && !cancelled && !pair.first && !pair.force &&
      TwoWay::harmless(pair.result, *plan)) {
    // e.g. a large folder has a new name: go on, in a new card
    pair.force = true;
    const QPointer<JobWidget> old = std::exchange(pair.job, nullptr);
    if (old) {
      QObject::disconnect(old, nullptr, this, nullptr);
    }
    QTimer::singleShot(0, this, [this, i, old, run = mRun]() {
      if (old) {
        old->emitClosedOnce();
      }
      if (run == mRun) {
        mStopping ? pairDone(i, -1, QString()) : runBoth(i, true);
      }
    });
    return;
  }
  const bool newFolder = pair.twoWay && !mSync && pair.first &&
                         pair.result.stop == TwoWay::Stop::Missing && pair.result.side != 1;
  if (newFolder && plan) { // a check before the first sync
    pair.result = {};
    pair.note = tr("The folder on %1 does not exist yet. The first sync creates it and copies "
                   "everything to it.").arg(sideName(*plan, 2));
    code = 0;
  }
  pair.status = code == 0 ? "done" : cancelled ? "cancelled" : "error";
  if (pair.status == "error") {
    if (pair.twoWay && pair.result.stop != TwoWay::Stop::None && plan) {
      pair.errors << stopText(*plan, pair).first;
    } else if (pair.twoWay && !(pair.result.errors + pair.result.openFiles + pair.result.clashes).isEmpty()) {
      for (const QString &name : std::as_const(pair.result.clashes)) {
        pair.errors << tr("%1 is a file on one side and a folder on the other. Rename one of "
                          "them, then sync again.").arg(name);
      }
      for (const QString &name : std::as_const(pair.result.openFiles)) {
        pair.errors << tr("%1 is open in another program. Close it, then sync again.").arg(name);
      }
      if (pair.result.clashes.isEmpty()) { // else they come from that
        pair.errors << pair.result.errors;
      }
    } else if (!error.isEmpty()) {
      pair.errors << error;
    }
  }
  mBusy.remove(pair.destRemote);
  if (pair.twoWay) {
    mBusy.remove(pair.sourceRemote);
  }
  // counted again only when something was changed, or may have been
  if (pair.status != "done" || pair.total() > 0) {
    mSizes->forget(pair.dest);
    mSizes->forget(pair.source);
  }
  if (!mStopping) {
    pump();
  }
  bool open = false;
  for (const Pair &p : std::as_const(mPairs)) {
    open = open || p.status == "waiting" || p.status == "running";
  }
  if (!open) {
    finishRun();
  } else {
    updateBanner();
    scheduleRebuild();
  }
}

void MirrorPage::stop() {
  mStopping = true;
  for (Pair &p : mPairs) {
    if (p.status == "waiting") {
      p.status = "cancelled";
    } else if (p.status == "running") {
      if (p.job) {
        p.job->cancel();
      }
      if (p.proc) {
        StopRclone(p.proc);
      }
    }
  }
  bool open = false;
  for (const Pair &p : std::as_const(mPairs)) {
    open = open || p.status == "running";
  }
  if (!open) {
    finishRun();
  } else {
    updateBanner();
  }
}

// When this mirror last finished; for several destinations the oldest.
QDateTime MirrorPage::lastSync(const Mirror::Plan &p) {
  if (!mHistoryRead) {
    mHistoryRead = true;
    const auto all = MirrorStore::loadHistory(); // newest first
    for (const auto &e : all) {
      for (const auto &h : e.pairs) {
        const QString key = h.source + "|" + h.dest;
        if (e.sync && h.status == "done" && !mLastSync.contains(key)) {
          mLastSync.insert(key, e.started);
        }
      }
    }
  }
  QDateTime oldest;
  for (const Mirror::Target &t : p.targets) {
    const QDateTime at = mLastSync.value(Mirror::remotePath(p.sourceRemote, p.sourcePath) + "|" +
                                         Mirror::targetPath(t));
    if (!at.isValid()) {
      return QDateTime();
    }
    if (!oldest.isValid() || at < oldest) {
      oldest = at;
    }
  }
  return oldest;
}

void MirrorPage::finishRun() {
  if (!mActive) {
    return;
  }
  mActive = false;
  mCountAll = false;
  mSizes->pause(false);
  MirrorStore::HistEntry e;
  e.sync = mSync;
  e.started = mStarted;
  for (const Pair &p : std::as_const(mPairs)) {
    MirrorStore::HistPair h;
    h.source = p.source;
    h.dest = p.dest;
    h.status = p.status;
    h.errors = p.errors;
    h.twoWay = p.twoWay;
    if (p.twoWay) {
      h.changes = {p.result.sent, p.result.received, p.result.trash1 + p.result.trash2};
      h.added = p.result.sentCount;
      h.updated = p.result.receivedCount;
      h.removed = p.result.trashCount();
      h.kept = p.result.keptCount;
      h.keptFiles = p.result.kept;
    } else {
      h.changes = p.changes;
      h.added = int(p.changes.added.size());
      h.updated = int(p.changes.updated.size());
      h.removed = int(p.changes.removed.size());
      h.trash = p.trash;
    }
    if (mSync && p.status == "done") {
      mLastSync.insert(p.source + "|" + p.dest, mStarted);
    }
    e.pairs << h;
  }
  MirrorStore::addHistory(e);
  if (mByHand) { // the only mirror, or the first one with a problem
    const bool one = std::all_of(mPairs.cbegin(), mPairs.cend(), [this](const Pair &p) {
      return p.plan == mPairs.first().plan;
    });
    for (const Pair &p : std::as_const(mPairs)) {
      if (one || p.status == "error") {
        mReveal = p.plan;
        break;
      }
    }
  }
  updateBanner();
  if (!mStopping) {
    bool problem = false, changes = false;
    for (const Pair &p : std::as_const(mPairs)) {
      problem = problem || p.status == "error";
      changes = changes || p.total() > 0;
    }
    if (mByHand || problem || changes) { // a schedule that finds nothing to do says nothing
      emit runFinished(mSync ? tr("Mirror sync finished") : tr("Mirror check finished"),
                       mBannerTitle->text(), problem, mSync);
    }
  }
  scheduleRebuild();
  QTimer::singleShot(0, this, [this]() { tick(); }); // a schedule may have waited for us
}

void MirrorPage::updateBanner() {
  const bool show = mActive || (!mPairs.isEmpty() && !mDismissed);
  mBanner->setVisible(show);
  if (!show) {
    return;
  }
  int total = 0, problems = 0, stopped = 0, safety = 0;
  for (const Pair &p : std::as_const(mPairs)) {
    total += p.total();
    safety += p.status == "error" && isSafetyStop(p.result.stop);
    problems += p.status == "error";
    stopped += p.status == "cancelled";
  }
  QString title, sub;
  if (mActive) {
    title = mStopping ? tr("Stopping…") : mSync ? tr("Syncing…") : tr("Checking for changes…");
    sub = mStopping ? tr("The file being copied may be finished first.") : mSync ? tr("Progress is shown on the Transfers page.") : tr("Nothing is changed by a check.");
  } else if (safety && safety == problems) {
    title = tr("Stopped for safety");
    sub = tr("Nothing was removed. See below.");
  } else if (problems) {
    title = MirrorUtil::plural(problems, tr("Finished with problems in %1 copy"), tr("Finished with problems in %1 copies"));
  } else if (stopped) {
    title = tr("Stopped");
  } else if (!mSync) {
    const bool newFolder = std::any_of(mPairs.cbegin(), mPairs.cend(),
                                       [](const Pair &p) { return !p.note.isEmpty(); });
    title = total ? MirrorUtil::plural(total, tr("%1 change waiting"), tr("%1 changes waiting"))
            : newFolder ? tr("Ready for the first sync")
                        : tr("Everything is already up to date");
    sub = total ? tr("Nothing has been changed yet.") : QString();
  } else {
    title = total ? MirrorUtil::plural(total, tr("Sync complete: %1 change applied"), tr("Sync complete: %1 changes applied"))
                  : tr("Sync complete: everything was already up to date");
  }
  mBannerTitle->setText(title);
  mBannerSub->setText(sub);
  mBannerSub->setVisible(!sub.isEmpty());
  mGoTransfers->setVisible(mSync);
  mStop->setVisible(mActive && !mStopping);
  mApply->setVisible(!mActive && !mSync && total > 0 && !problems && !stopped);
  mDismiss->setVisible(!mActive);
}

// ---------------------------------------------------------- interface --

QWidget *MirrorPage::emptyState() {
  auto *w = new QWidget;
  auto *v = new QVBoxLayout(w);
  v->addStretch(1);
  auto *icon = new QLabel;
  icon->setPixmap(Theme::icon("mirror", Theme::accent()).pixmap(56, 56));
  icon->setAlignment(Qt::AlignCenter);
  v->addWidget(icon);
  const bool enough = !mRemotes.isEmpty(); // one remote and this PC are enough
  auto *text = new QLabel(
      enough ? tr("<b>No mirrors yet</b><br><br>Pick a folder, or any sub-folder, of a remote or "
                  "of this PC, and choose where its copies should live. You can also drag a "
                  "folder from your file manager onto this page.")
             : tr("<b>Add a remote first</b><br><br>A mirror keeps copies of a folder on your "
                  "remotes and this PC. Click <b>New remote</b> on the Home page."));
  text->setAlignment(Qt::AlignCenter);
  text->setProperty("secondary", true);
  text->setWordWrap(true);
  v->addWidget(text);
  if (enough) {
    auto *b = new QPushButton(Theme::icon("add", QColor("#1A1405")), tr("New mirror"));
    b->setProperty("accent", true);
    QObject::connect(b, &QPushButton::clicked, this, [this]() { editPlan(QUuid()); });
    auto *h = new QHBoxLayout;
    h->addStretch(1);
    h->addWidget(b);
    h->addStretch(1);
    v->addLayout(h);
  }
  v->addStretch(2);
  return w;
}

void MirrorPage::showEvent(QShowEvent *e) {
  QWidget::showEvent(e);
  updateAgo();
  if (mStale) {
    rebuild();
  }
}

void MirrorPage::rebuild() {
  const bool idle = !mActive;
  mNew->setEnabled(idle && !mRemotes.isEmpty());
  mCheckAll->setEnabled(idle && !mPlans.isEmpty());
  mSyncAll->setEnabled(idle && !mPlans.isEmpty());
  mTrash->setEnabled(idle && !mPlans.isEmpty());
  // Nobody sees a hidden page: build it once it is shown again.
  mStale = !isVisible();
  if (mStale) {
    return;
  }
  mRebuild.stop();

  mAgo.clear();
  // Swap the list without a flash: no painting until the new cards are laid
  // out and scrolled to where the old ones were.
  QScrollBar *bar = mScroll->verticalScrollBar();
  const int scroll = bar->value();
  mScroll->setUpdatesEnabled(false);
  auto *host = new QWidget;
  auto *v = new QVBoxLayout(host);
  v->setContentsMargins(0, 4, 6, 4);
  v->setSpacing(14);
  if (mPlans.isEmpty()) {
    v->addWidget(emptyState(), 1);
  } else {
    for (const auto &p : std::as_const(mPlans)) {
      v->addWidget(planCard(p));
    }
    v->addStretch(1);
  }
  if (QWidget *old = mScroll->takeWidget()) {
    old->hide();
    old->deleteLater();
  }
  mScroll->setWidget(host);
  mListHost = host;
  const int width = mScroll->viewport()->width();
  QLayout *layout = host->layout();
  const int height = layout->hasHeightForWidth() ? layout->totalHeightForWidth(width)
                                                 : host->sizeHint().height();
  host->resize(width, qMax(height, mScroll->viewport()->height()));
  layout->activate();
  bar->setRange(0, qMax(0, host->height() - mScroll->viewport()->height()));
  bar->setValue(scroll);
  if (!mReveal.isNull()) {
    reveal(mReveal);
    mReveal = QUuid();
  }
  mScroll->setUpdatesEnabled(true);
}
