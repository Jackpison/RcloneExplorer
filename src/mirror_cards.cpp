// The cards of the Mirror page: the two sides of a mirror next to each other,
// what state they are in, and what the last run did. The runs themselves are
// in mirror_page.cpp.
#include "mirror_page.h"
#include "home_page.h"
#include "mirror_place.h"
#include "mirror_tools.h"
#include "theme.h"

namespace {

constexpr int kFootBelow = 640;  // narrower: the buttons under "In sync"
constexpr int kStackBelow = 500; // narrower: one side above the other
constexpr int kStackBadge = 680; // the same, with a badge in the boxes (one way)
constexpr int kNamesInRow = 8;   // more: a list that scrolls

QLabel *badge(const QString &text, const char *kind) {
  auto *l = new QLabel(text);
  l->setTextFormat(Qt::PlainText);
  l->setProperty("badge", kind);
  l->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  return l;
}

QLabel *secondary(const QString &text) {
  auto *l = new QLabel(text);
  l->setTextFormat(Qt::PlainText); // file names and rclone's errors are not markup
  l->setProperty("secondary", true);
  return l;
}

QToolButton *cardButton(const QString &icon, const QString &tip) {
  auto *b = new QToolButton;
  b->setIcon(Theme::icon(icon));
  b->setIconSize(QSize(18, 18));
  b->setToolTip(tip);
  b->setAccessibleName(tip);
  b->setAutoRaise(true);
  b->setCursor(Qt::PointingHandCursor);
  return b;
}

struct Group {
  QString pill;  // "3 sent"
  QString label; // "Sent"
  const char *kind;
  QStringList names;
  int count;
};

} // namespace

QString MirrorPage::sideName(const Mirror::Plan &p, int side) const {
  const QString remote = side == 1 ? p.sourceRemote : p.targets.value(0).remote;
  return remote.isEmpty() ? tr("this PC") : remote;
}

// What a run of a mirror that works both ways ran into: a title and a hint.
QPair<QString, QString> MirrorPage::stopText(const Mirror::Plan &p, const Pair &pair) const {
  const TwoWay::Result &r = pair.result;
  const QString side = r.side ? sideName(p, r.side) : tr("both sides");
  const QString other = r.side ? sideName(p, 3 - r.side) : tr("the other side");
  switch (r.stop) {
  case TwoWay::Stop::ManyDeleted:
    return {tr("Stopped for safety: %1 of %2 files missing on %3")
                .arg(QLocale().toString(r.missing), QLocale().toString(r.total), side),
            tr("Nothing was removed on %1. Is the folder's drive connected? If you did delete "
               "them, check the list first, then sync anyway.").arg(other)};
  case TwoWay::Stop::AllChanged:
    return {tr("Stopped for safety: every file on %1 was changed").arg(side),
            tr("Nothing was replaced. If you did change them all, check the list first, then "
               "sync anyway.")};
  case TwoWay::Stop::EmptySide:
    return {tr("Stopped for safety: the folder on %1 is empty").arg(side),
            tr("Nothing was removed on %1. Is the folder's drive connected? To get the files "
               "back, start over. If you emptied it on purpose, empty the folder on %1 too, then "
               "start over.").arg(other)};
  case TwoWay::Stop::Missing:
    return {r.side ? tr("The folder on %1 was not found").arg(side)
                   : tr("One of the two folders was not found"),
            tr("Nothing was changed. Is its drive connected, and is the folder still there?")};
  case TwoWay::Stop::Busy:
    return {tr("Another sync of this mirror has not ended"), tr("Try again in two minutes.")};
  case TwoWay::Stop::FirstNeeded:
    return {tr("This mirror needs a first sync again"),
            tr("Press Sync: both sides are combined and nothing is removed. Files deleted "
               "since the last sync can come back.")};
  case TwoWay::Stop::OldRclone:
    return {tr("Your rclone is too old to sync both ways"),
            tr("Update it to 1.66 or newer: Help › Check for updates.")};
  case TwoWay::Stop::None:
    break;
  }
  return {};
}

const MirrorPage::Pair *MirrorPage::shownPair(const Mirror::Plan &p, int t) const {
  if (mDismissed && !mActive) {
    return nullptr;
  }
  for (const Pair &x : mPairs) {
    if (x.plan == p.id && x.target == t) {
      return &x;
    }
  }
  return nullptr;
}

// How a destination stands: the run in progress, or whether both sides match.
QLabel *MirrorPage::stateBadge(const Mirror::Plan &p, int t, const MirrorSizes::Size &source, const MirrorSizes::Size &dest) {
  const Pair *pair = shownPair(p, t);
  if (pair) {
    if (pair->status == "waiting") {
      return badge(tr("Waiting"), "new");
    }
    if (pair->status == "running") {
      return badge(mSync ? tr("Syncing…") : tr("Checking…"), "warn");
    }
    if (pair->status == "error" && pair->twoWay && pair->result.stop != TwoWay::Stop::None) {
      return badge(tr("Stopped"), "warn");
    }
    if (pair->status == "error") {
      return badge(tr("Problem"), "bad");
    }
    if (pair->status == "cancelled") {
      return badge(tr("Stopped"), "new");
    }
  }
  if (p.twoWay && TwoWay::neverSynced(TwoWay::stateDir(MirrorStore::dataDir(), p))) {
    return badge(tr("Not synced yet"), "new");
  }
  if (source.state != MirrorSizes::Size::Ready) {
    return nullptr;
  }
  if (dest.state == MirrorSizes::Size::Missing) {
    return badge(tr("New"), "new");
  }
  if (dest.state != MirrorSizes::Size::Ready) {
    return nullptr;
  }
  // Google Docs have no size until they are copied
  const bool same = source.files == dest.files &&
                    (source.bytes == dest.bytes || p.exportGoogleDocs);
  auto *b = same ? badge(p.twoWay ? tr("✓ In sync") : tr("✓ Matches"), "ok")
                 : badge(tr("Differs"), "warn");
  b->setToolTip(same ? tr("Same size and number of files. Check compares each file.")
                     : tr("The size or number of files is not the same. Check lists the files."));
  return b;
}

QWidget *MirrorPage::placeBox(const QString &remote, const QString &path, const QString &meta,
                              QLabel *state) {
  const bool local = remote.isEmpty();
  auto *box = new MirrorPlaceBox;
  box->setPlace(local ? QStringLiteral("local") : mRemotes.value(remote, "alias"),
                local ? tr("This PC") : remote, MirrorPlaceBox::folderText(remote, path));
  box->setInfo(meta);
  if (state) {
    box->addBadge(state);
  }
  return box;
}

QWidget *MirrorPage::planCard(const Mirror::Plan &p) {
  auto *card = new QWidget;
  card->setProperty("card", true);
  card->setProperty("plan", p.id);
  card->setAttribute(Qt::WA_StyledBackground);
  auto *v = new QVBoxLayout(card);
  v->setContentsMargins(16, 16, 16, 14);
  v->setSpacing(12);

  // ---- the sides
  // a folder that was there before is not "not created yet"
  const bool synced = p.twoWay && !TwoWay::neverSynced(TwoWay::stateDir(MirrorStore::dataDir(), p));
  const auto meta = [this](const QString &remote, const MirrorSizes::Size &s, bool expected) {
    return !remote.isEmpty() && !mRemotes.contains(remote) ? tr("remote not found")
           : expected && s.state == MirrorSizes::Size::Missing          ? tr("folder not found")
                                                           : MirrorSizes::text(s);
  };
  const MirrorSizes::Size source = sizeOf(p, {p.sourceRemote, p.sourcePath});
  QString sourceMeta = meta(p.sourceRemote, source, true);
  if (!p.exclude.isEmpty()) {
    sourceMeta += " · " + MirrorUtil::plural(p.exclude.size(), tr("skipping %1 pattern"),
                                             tr("skipping %1 patterns"));
  }
  auto *sides = new QBoxLayout(QBoxLayout::LeftToRight);
  sides->setSpacing(12);
  sides->addWidget(placeBox(p.sourceRemote, p.sourcePath, sourceMeta), 1);
  auto *arrow = new MirrorArrow(p.twoWay);
  sides->addWidget(arrow, 0, Qt::AlignCenter);
  auto *right = new QVBoxLayout;
  right->setSpacing(8);
  QLabel *bothState = nullptr;
  for (int t = 0; t < p.targets.size(); ++t) {
    const Mirror::Target &target = p.targets[t];
    const MirrorSizes::Size dest = sizeOf(p, target);
    QLabel *state = stateBadge(p, t, source, dest);
    if (p.twoWay) { // it is about both sides: shown below them
      bothState = state;
      state = nullptr;
    }
    right->addWidget(placeBox(target.remote, target.path, meta(target.remote, dest, synced), state));
  }
  if (p.targets.isEmpty()) { // a damaged or older file: Edit asks for a folder
    right->addWidget(secondary(tr("No destination. Edit this mirror to choose one.")));
  }
  sides->addLayout(right, 1);
  v->addLayout(sides);
  // how it stands, and what can be done: on two lines when narrow
  auto *foot = new QBoxLayout(QBoxLayout::LeftToRight);
  foot->setSpacing(8);
  const int stackBelow = p.twoWay ? kStackBelow : kStackBadge;
  const auto arrange = [sides, arrow, foot, stackBelow](int width) {
    const auto want = [width](int below) {
      return width < below ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
    };
    if (sides->direction() != want(stackBelow)) {
      sides->setDirection(want(stackBelow));
      arrow->setDown(width < stackBelow);
    }
    if (foot->direction() != want(kFootBelow)) {
      foot->setDirection(want(kFootBelow));
    }
  };
  arrange(mScroll->viewport()->width() - 40);
  Home::onResize(card, [card, arrange]() { arrange(card->width() - 34); });

  auto *stand = new QHBoxLayout;
  stand->setSpacing(8);
  if (bothState) {
    stand->addWidget(bothState);
  }
  const QDateTime last = lastSync(p);
  auto *when = new ElidedLabel;
  when->setProperty("secondary", true);
  when->setAutoToolTip(true);
  if (last.isValid()) {
    when->setText(tr("Synced %1").arg(Home::ago(last)));
    mAgo.append({when, last});
  }
  stand->addWidget(when, 1);
  when->setVisible(bothState || last.isValid()); // else an empty line
  foot->addLayout(stand, 1);
  auto *bar = new QHBoxLayout;
  bar->setSpacing(8);
  bar->addStretch(1);
  foot->addLayout(bar);

  const auto sched = mSchedules.constFind(p.id);
  const bool scheduled = sched != mSchedules.constEnd();
  auto *chip = new QPushButton(scheduled ? sched->describe() : tr("Manual"));
  chip->setProperty("scheduled", scheduled);
  chip->setObjectName("ScheduleChip");
  QString tip = tr("Runs only when you press Sync. Click to schedule it.");
  if (scheduled) {
    const QDateTime next = mNextRun.value(p.id);
    tip = p.twoWay && !last.isValid() ? tr("Starts after the first sync. Click to change.")
          : next.isValid()
              ? tr("Next run: %1. Click to change.").arg(QLocale().toString(next, QLocale::ShortFormat))
              : tr("Click to change the schedule.");
  }
  chip->setToolTip(tip);
  chip->setMinimumWidth(80); // a long schedule may be cut off, not the card
  chip->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  QObject::connect(chip, &QPushButton::clicked, this, [this, id = p.id]() { editSchedule(id); });
  bar->addWidget(chip);
  auto *check = new QPushButton(tr("Check"));
  check->setToolTip(tr("List what a sync would change, without changing anything"));
  auto *sync = new QPushButton(tr("Sync"));
  sync->setProperty("accent", true);
  sync->setToolTip(tr("Sync this mirror now"));
  auto *edit = cardButton("edit", tr("Edit"));
  auto *remove = cardButton("delete", tr("Remove"));
  for (QPushButton *b : {check, sync}) {
    b->setEnabled(!mActive && !p.targets.isEmpty());
    bar->addWidget(b);
  }
  for (QToolButton *b : {edit, remove}) {
    b->setEnabled(!mActive);
    bar->addWidget(b);
  }
  QObject::connect(check, &QPushButton::clicked, this, [this, id = p.id]() { start(false, {id}); });
  QObject::connect(sync, &QPushButton::clicked, this, [this, id = p.id]() { start(true, {id}); });
  QObject::connect(edit, &QToolButton::clicked, this, [this, id = p.id]() { editPlan(id); });
  QObject::connect(remove, &QToolButton::clicked, this, [this, id = p.id]() { removePlan(id); });
  v->addLayout(foot);

  // ---- what the current / last run did
  for (int t = 0; t < p.targets.size(); ++t) {
    const Pair *pair = shownPair(p, t);
    if (pair && pair->status != "waiting" && pair->status != "running") {
      addResults(v, p, t, *pair);
    }
  }
  return card;
}

// Scrolls down until the results of a mirror are in view.
void MirrorPage::reveal(const QUuid &id) {
  const auto cards = mListHost ? mListHost->findChildren<QWidget *>(Qt::FindDirectChildrenOnly)
                               : QList<QWidget *>();
  for (QWidget *card : cards) {
    if (card->property("plan").toUuid() != id) {
      continue;
    }
    const auto *results = card->findChild<QFrame *>("NavDivider", Qt::FindDirectChildrenOnly);
    if (!results) {
      return;
    }
    const int bottom = card->geometry().bottom() + 6 - mScroll->viewport()->height();
    const int top = card->y() + results->y() - 6; // long results: from their first line
    QScrollBar *bar = mScroll->verticalScrollBar();
    bar->setValue(qMax(bar->value(), qMin(bottom, top)));
    return;
  }
}

void MirrorPage::updateAgo() {
  mAgo.removeIf([](const auto &l) { return l.first.isNull(); });
  for (const auto &l : std::as_const(mAgo)) {
    l.first->setText(tr("Synced %1").arg(Home::ago(l.second)));
  }
}

// "3 sent  5 received  ▸ Show files", then the names, problems and hints.
void MirrorPage::addResults(QVBoxLayout *v, const Mirror::Plan &p, int t, const Pair &pair) {
  auto *line = new QFrame;
  line->setObjectName("NavDivider"); // reveal() looks for it
  v->addWidget(line);

  const bool dry = !mSync;
  QList<Group> groups;
  const auto group = [&groups](const QString &pill, const QString &label, const char *kind,
                               const QStringList &names, int count) {
    if (count > 0) {
      groups << Group{pill.arg(QLocale().toString(count)), label, kind, names, count};
    }
  };
  if (pair.twoWay) {
    const TwoWay::Result &r = pair.result;
    const bool trash = p.mode == Mirror::DeleteMode::Trash;
    group(dry ? tr("%1 to send") : tr("%1 sent"), dry ? tr("To send") : tr("Sent"), "ok", r.sent,
          r.sentCount);
    group(dry ? tr("%1 to receive") : tr("%1 received"), dry ? tr("To receive") : tr("Received"),
          "ok", r.received, r.receivedCount);
    if (r.trashCount() > 0) { // one pill, a row for each side
      const QString label = trash ? tr("To trash, %1") : dry ? tr("To delete, %1") : tr("Deleted, %1");
      group(QString(), label.arg(sideName(p, 1)), "warn", r.trash1, r.trash1Count);
      group(QString(), label.arg(sideName(p, 2)), "warn", r.trash2, r.trash2Count);
      for (Group &g : groups) {
        if (g.pill.isEmpty()) {
          g.pill = (trash ? tr("%1 to trash") : dry ? tr("%1 to delete") : tr("%1 deleted"))
                       .arg(QLocale().toString(r.trashCount()));
          break;
        }
      }
    }
    group(dry ? tr("%1 to keep twice") : tr("%1 kept twice"), tr("Kept twice"), "warn", r.kept,
          r.keptCount);
  } else {
    const Mirror::Changes &c = pair.changes;
    if (p.targets.size() > 1) {
      auto *name = new QLabel(p.targets[t].local() ? tr("This PC") : p.targets[t].remote);
      name->setTextFormat(Qt::PlainText);
      name->setObjectName("MirrorPlace");
      v->addWidget(name);
    }
    group(dry ? tr("%1 to add") : tr("%1 added"), dry ? tr("To add") : tr("Added"), "ok", c.added,
          int(c.added.size()));
    group(dry ? tr("%1 to update") : tr("%1 updated"), dry ? tr("To update") : tr("Updated"),
          "warn", c.updated, int(c.updated.size()));
    const bool trash = p.mode == Mirror::DeleteMode::Trash;
    group(trash ? (dry ? tr("%1 to move to trash") : tr("%1 moved to trash"))
                : (dry ? tr("%1 to delete") : tr("%1 deleted")),
          trash ? tr("To trash") : dry ? tr("To delete") : tr("Deleted"), "bad", c.removed,
          int(c.removed.size()));
  }

  if (!groups.isEmpty()) {
    auto *pills = new QHBoxLayout;
    pills->setSpacing(8);
    for (const Group &g : std::as_const(groups)) {
      if (!g.pill.isEmpty()) {
        pills->addWidget(badge(g.pill, g.kind));
      }
    }
    const QString key = p.id.toString() + "/" + QString::number(t);
    const auto caption = [](bool open) { return open ? tr("Hide files") : tr("Show files"); };
    auto *toggle = new QToolButton;
    toggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toggle->setAutoRaise(true);
    toggle->setCheckable(true);
    toggle->setChecked(mOpenFiles.contains(key));
    toggle->setText(caption(toggle->isChecked()));
    toggle->setArrowType(toggle->isChecked() ? Qt::DownArrow : Qt::RightArrow);
    pills->addWidget(toggle);
    pills->addStretch(1);
    v->addLayout(pills);

    QWidget *files = nullptr;
    const bool few = std::all_of(groups.cbegin(), groups.cend(),
                                 [](const Group &g) { return g.count <= kNamesInRow; });
    if (few) {
      files = new QWidget;
      auto *grid = new QGridLayout(files);
      grid->setContentsMargins(0, 0, 0, 0);
      grid->setHorizontalSpacing(20);
      grid->setVerticalSpacing(6);
      grid->setColumnStretch(1, 1);
      int row = 0;
      for (const Group &g : std::as_const(groups)) {
        auto *label = secondary(g.label);
        grid->addWidget(label, row, 0, Qt::AlignTop);
        auto *names = new QLabel(g.names.join(g.label == tr("Kept twice") ? "\n" : " · "));
        names->setTextFormat(Qt::PlainText);
        names->setWordWrap(true);
        names->setTextInteractionFlags(Qt::TextSelectableByMouse);
        grid->addWidget(names, row++, 1, Qt::AlignTop);
      }
    } else {
      auto *list = new QPlainTextEdit;
      list->setObjectName("MirrorFiles");
      list->setReadOnly(true);
      QStringList lines;
      for (const Group &g : std::as_const(groups)) {
        lines << g.label;
        for (const QString &n : g.names.mid(0, 1000)) {
          lines << "    " + n;
        }
        if (g.count > qMin<qsizetype>(1000, g.names.size())) {
          lines << "    " + tr("… and %1 more")
                                .arg(QLocale().toString(g.count - qMin<qsizetype>(1000, g.names.size())));
        }
      }
      list->setPlainText(lines.join('\n'));
      list->setFixedHeight(12 * QFontMetrics(Theme::monoFont()).lineSpacing() + 18);
      files = list;
    }
    files->setVisible(toggle->isChecked());
    v->addWidget(files);
    QObject::connect(toggle, &QToolButton::toggled, this, [this, toggle, files, key, caption, id = p.id](bool on) {
      files->setVisible(on);
      toggle->setText(caption(on));
      toggle->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
      if (on) {
        mOpenFiles.insert(key);
        QTimer::singleShot(0, this, [this, id]() { reveal(id); }); // once it has its place
      } else {
        mOpenFiles.remove(key);
      }
    });
    if (!dry && !pair.trash.isEmpty() && (pair.changes.updated.size() || pair.changes.removed.size())) {
      auto *note = secondary(tr("Old versions kept in %1").arg(QDir::toNativeSeparators(pair.trash)));
      note->setWordWrap(true);
      v->addWidget(note);
    }
  } else if (pair.status == "done") {
    auto *note = secondary(!pair.note.isEmpty() ? pair.note : tr("Everything was already up to date."));
    note->setWordWrap(true);
    v->addWidget(note);
  }
  if (pair.status == "done" && pair.result.noDates) {
    auto *note = secondary(tr("One of the two sides does not store when files were changed. An "
                              "edit that leaves a file at exactly the same size is not noticed."));
    note->setWordWrap(true);
    v->addWidget(note);
  }
  if (pair.status == "cancelled") {
    v->addWidget(secondary(tr("Stopped. The next sync carries on from here.")));
  }
  if (pair.status == "error" && pair.twoWay && pair.result.stop != TwoWay::Stop::None) {
    v->addWidget(stopBox(p, pair));
    return;
  }
  for (const QString &err : pair.errors) {
    auto *e = new QLabel(err);
    e->setTextFormat(Qt::PlainText); // rclone errors quote file names
    e->setWordWrap(true);
    e->setProperty("badge", "bad");
    v->addWidget(e);
  }
}

// Why a sync both ways stopped, and the ways on.
QWidget *MirrorPage::stopBox(const Mirror::Plan &p, const Pair &pair) {
  const auto [title, hint] = stopText(p, pair);
  const TwoWay::Stop why = pair.result.stop;
  auto *box = new QWidget;
  box->setObjectName("MirrorBanner");
  box->setAttribute(Qt::WA_StyledBackground);
  auto *v = new QVBoxLayout(box);
  v->setContentsMargins(16, 12, 16, 12);
  v->setSpacing(4);
  auto *t = new QLabel(title);
  t->setTextFormat(Qt::PlainText);
  t->setObjectName("MirrorPlace");
  t->setWordWrap(true);
  v->addWidget(t);
  auto *h = secondary(hint);
  h->setWordWrap(true);
  v->addWidget(h);
  const bool confirmable = why == TwoWay::Stop::ManyDeleted || why == TwoWay::Stop::AllChanged;
  if (confirmable || why == TwoWay::Stop::EmptySide) {
    auto *row = new QHBoxLayout;
    row->setContentsMargins(0, 6, 0, 0);
    row->setSpacing(8);
    if (confirmable) {
      auto *check = new QPushButton(tr("Check"));
      QObject::connect(check, &QPushButton::clicked, this, [this, id = p.id]() { start(false, {id}); });
      row->addWidget(check);
      auto *anyway = new QPushButton(tr("Sync anyway…"));
      QObject::connect(anyway, &QPushButton::clicked, this, [this, id = p.id]() { syncAnyway(id); });
      row->addWidget(anyway);
    } else {
      auto *over = new QPushButton(tr("Start over…"));
      QObject::connect(over, &QPushButton::clicked, this, [this, id = p.id]() { startOver(id); });
      row->addWidget(over);
    }
    for (int i = 0; i < row->count(); ++i) {
      row->itemAt(i)->widget()->setEnabled(!mActive);
    }
    row->addStretch(1);
    v->addLayout(row);
  }
  return box;
}

void MirrorPage::syncAnyway(const QUuid &id) {
  const Mirror::Plan *p = find(id);
  const Pair *pair = p ? shownPair(*p, 0) : nullptr;
  if (!pair || mActive) {
    return;
  }
  const TwoWay::Result r = pair->result;
  const QString side = r.side ? sideName(*p, r.side) : tr("both sides");
  const QString other = r.side ? sideName(*p, 3 - r.side) : tr("the other side");
  const bool trash = p->mode == Mirror::DeleteMode::Trash;
  QString question, detail;
  if (r.stop == TwoWay::Stop::ManyDeleted) {
    question = tr("Remove %1 files on %2 too?").arg(QLocale().toString(r.missing), other);
    detail = trash ? tr("They are missing on %1. The copies on %2 are moved to its %3 folder.")
                         .arg(side, other, Mirror::trashDir())
                   : tr("They are missing on %1. The copies on %2 are deleted for good.")
                         .arg(side, other);
  } else {
    question = tr("Copy every file again?");
    detail = trash ? tr("Every file on %1 was changed. The versions they replace are kept in the "
                        "%2 folder.").arg(side, Mirror::trashDir())
                   : tr("Every file on %1 was changed. The versions they replace are gone for good.")
                         .arg(side);
  }
  mConfirming = true;
  const bool yes = Theme::confirm(this, tr("Sync anyway"), question, detail, tr("Sync anyway"),
                                  tr("Go back"), QMessageBox::Warning);
  mConfirming = false;
  if (yes) {
    start(true, {id}, true, true);
  }
}

void MirrorPage::startOver(const QUuid &id) {
  const Mirror::Plan *p = find(id);
  if (!p || mActive) {
    return;
  }
  mConfirming = true;
  const bool yes = Theme::confirm(
      this, tr("Start over"), tr("Combine both sides again?"),
      tr("Files that exist on one side only are copied to the other, and nothing is removed. "
         "Files you deleted since the last sync come back."),
      tr("Start over"), tr("Go back"));
  mConfirming = false;
  if (yes && !mActive && find(id)) {
    TwoWay::forget(MirrorStore::dataDir(), id);
    start(true, {id});
  }
}
