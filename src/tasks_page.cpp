#include "tasks_page.h"

#include "elided_label.h"
#include "encryption.h"
#include "home_page.h"
#include "list_of_job_options.h"
#include "motion.h"
#include "natural_sort.h"
#include "schedule_book.h"
#include "task_runs.h"
#include "theme.h"
#include "utils.h"

namespace {
ElidedLabel *line(const QString &text, const char *property = nullptr) {
  auto *l = new ElidedLabel(text);
  l->setTextFormat(Qt::PlainText);
  l->setAutoToolTip(true);
  if (property) {
    l->setProperty(property, true);
  }
  return l;
}

QLabel *picture(const QIcon &icon, int size) {
  auto *l = new QLabel;
  l->setPixmap(icon.pixmap(size, size));
  l->setFixedSize(size, size);
  return l;
}

// "logo from → logo to" on one line. A long folder on one side leaves the
// other side readable.
class WayRow : public QWidget {
public:
  struct Place {
    QIcon icon;
    QString text;
  };
  WayRow(const Place &from, const Place &to)
      : mFromIcon(add(picture(from.icon, kIcon))), mFrom(add(line(from.text))),
        mArrow(add(picture(Theme::icon("forward", Theme::color("accentText")), kIcon - 2))),
        mToIcon(add(picture(to.icon, kIcon))), mTo(add(line(to.text))) {
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  }
  QSize sizeHint() const override {
    return {0, qMax(kIcon, mFrom->sizeHint().height())};
  }

protected:
  void resizeEvent(QResizeEvent *) override {
    const int room = qMax(0, width() - 3 * kIcon - 4 * kGap);
    int from = mFrom->sizeHint().width(), to = mTo->sizeHint().width();
    if (from + to > room) {
      from = qMin(from, qMax(room / 2, room - to));
      to = room - from;
    }
    int x = 0;
    auto put = [&](QWidget *w, int width) {
      w->setGeometry(x, (height() - (width ? height() : w->height())) / 2, width ? width : w->width(),
                     width ? height() : w->height());
      x += w->width() + kGap;
    };
    put(mFromIcon, 0);
    put(mFrom, qMax(1, from));
    put(mArrow, 0);
    put(mToIcon, 0);
    put(mTo, qMax(1, to));
  }

private:
  static constexpr int kIcon = 18, kGap = 8;
  QLabel *mFromIcon;
  ElidedLabel *mFrom;
  QLabel *mArrow, *mToIcon;
  ElidedLabel *mTo;
  template <class T> T *add(T *w) {
    w->setParent(this);
    return w;
  }
};

QString operationText(const JobOptions *task) {
  switch (task->operation) {
  case JobOptions::Move:
    return TasksPage::tr("Move");
  case JobOptions::Sync:
    return TasksPage::tr("Sync");
  default:
    return TasksPage::tr("Copy");
  }
}

QList<const JobOptions *> sorted(const QString &mode) {
  const QList<JobOptions *> &all = ListOfJobOptions::getInstance()->getTasks();
  QList<const JobOptions *> tasks(all.cbegin(), all.cend());
  auto byName = [](const JobOptions *a, const JobOptions *b) {
    return naturalCompare(TasksPage::titleOf(a), TasksPage::titleOf(b)) < 0;
  };
  if (mode == "name_asc") {
    std::stable_sort(tasks.begin(), tasks.end(), byName);
  } else if (mode == "name_desc") {
    std::stable_sort(tasks.begin(), tasks.end(),
                     [&](const JobOptions *a, const JobOptions *b) { return byName(b, a); });
  } else if (mode == "type") {
    std::stable_sort(tasks.begin(), tasks.end(), [&](const JobOptions *a, const JobOptions *b) {
      return a->jobType != b->jobType ? a->jobType == JobOptions::Download : byName(a, b);
    });
  }
  return tasks;
}
} // namespace

TasksPage::TasksPage(std::function<QString(const QString &)> typeOf, const ScheduleBook &schedules,
                     QWidget *parent)
    : QWidget(parent), mTypeOf(std::move(typeOf)), mSchedules(schedules) {
  auto *v = new QVBoxLayout(this);
  v->setContentsMargins(32, 28, 32, 16);
  v->setSpacing(2);

  auto *top = new QHBoxLayout;
  auto *titles = new QVBoxLayout;
  titles->setSpacing(2);
  auto *title = new QLabel(tr("Saved tasks"));
  title->setObjectName("PageTitle");
  titles->addWidget(title);
  auto *subtitle = new QLabel(tr("Transfers you run again with one click, or on a schedule."));
  subtitle->setObjectName("PageSubtitle");
  subtitle->setWordWrap(true);
  titles->addWidget(subtitle);
  top->addLayout(titles, 1);

  // only how they are shown: tasks.bin keeps the order they were saved in
  mSortBox = new QWidget;
  auto *sort = new QHBoxLayout(mSortBox);
  sort->setContentsMargins(0, 0, 0, 0);
  sort->setSpacing(8);
  auto *sortLabel = new QLabel(tr("Sort by"));
  sortLabel->setProperty("secondary", true);
  mSort = new QComboBox;
  mSort->setAccessibleName(tr("Sort by"));
  mSort->addItem(tr("Order saved"), "saved");
  mSort->addItem(tr("Name (A to Z)"), "name_asc");
  mSort->addItem(tr("Name (Z to A)"), "name_desc");
  mSort->addItem(tr("Type (downloads first)"), "type");
  mSort->setCurrentIndex(
      qMax(0, mSort->findData(GetSettings()->value("Settings/tasksSort", "saved").toString())));
  connect(mSort, &QComboBox::currentIndexChanged, this, [this]() {
    GetSettings()->setValue("Settings/tasksSort", mSort->currentData());
    rebuild();
  });
  sort->addWidget(sortLabel);
  sort->addWidget(mSort);
  top->addWidget(mSortBox, 0, Qt::AlignVCenter);
  v->addLayout(top);
  v->addSpacing(14);

  mScroll = new QScrollArea;
  mScroll->setWidgetResizable(true);
  mScroll->setFrameShape(QFrame::NoFrame);
  mScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  Motion::smoothWheel(mScroll, this);
  auto *body = new QWidget;
  auto *b = new QVBoxLayout(body);
  b->setContentsMargins(0, 0, 0, 0);
  mList = new QVBoxLayout;
  mList->setSpacing(10);
  b->addLayout(mList);
  b->addStretch(1);
  mScroll->setWidget(body);
  v->addWidget(mScroll, 1);

  mNone = new QLabel;
  Home::emptyState(mNone, QStringLiteral("tasks"), tr("No saved tasks yet"),
                   tr("In an upload, download or transfer window, click Save task to keep it here. "
                      "Run it again with one click, try it as a dry run, or schedule it."));
  mNone->setMinimumHeight(260);
  v->addWidget(mNone, 1);

  mClock.setInterval(60 * 1000);
  connect(&mClock, &QTimer::timeout, this, [this]() {
    if (isVisible()) {
      rebuild();
    } else {
      mClock.stop();
    }
  });
  rebuild();
}

QString TasksPage::titleOf(const JobOptions *task) {
  const QString name = task->description.trimmed();
  return name.isEmpty() ? task->source + QStringLiteral(" \u2192 ") + task->dest : name;
}

void TasksPage::setRunning(const QUuid &task, bool on) {
  int &runs = mRunning[task];
  runs = qMax(0, runs + (on ? 1 : -1));
  if (runs == 0) {
    mRunning.remove(task);
  }
  rebuild();
}

void TasksPage::showEvent(QShowEvent *e) {
  QWidget::showEvent(e);
  mClock.start();
  rebuild();
}

void TasksPage::changeEvent(QEvent *e) {
  QWidget::changeEvent(e);
  if (e->type() == QEvent::StyleChange && isVisible()) { // light or dark: other arrows and logos
    QMetaObject::invokeMethod(this, &TasksPage::rebuild, Qt::QueuedConnection);
  }
}

void TasksPage::rebuild() {
  // the button in use stays in use: its card is made anew
  const QWidget *focus = focusWidget();
  const bool hadFocus = focus && focus->hasFocus();
  const QVariant focusTask = focus ? focus->property("task") : QVariant();
  const QString focusName = focus ? focus->objectName() : QString();

  mScroll->widget()->setUpdatesEnabled(false);
  while (QLayoutItem *item = mList->takeAt(0)) {
    item->widget()->hide();
    item->widget()->deleteLater(); // a menu or a click may still be using it
    delete item;
  }
  const QList<const JobOptions *> tasks = sorted(mSort->currentData().toString());
  for (const JobOptions *task : tasks) {
    QWidget *c = card(task);
    mList->addWidget(c);
    c->show();
    if (hadFocus && focusTask.isValid() && focusTask.toUuid() == task->uniqueId) {
      if (auto *again = c->findChild<QPushButton *>(focusName)) {
        again->setFocus();
      }
    }
  }
  mScroll->widget()->setUpdatesEnabled(true);
  mScroll->setVisible(!tasks.isEmpty());
  mSortBox->setVisible(tasks.size() > 1);
  mNone->setVisible(tasks.isEmpty());
}

QWidget *TasksPage::card(const JobOptions *task) {
  const QUuid id = task->uniqueId;
  const QString title = titleOf(task);
  const bool running = mRunning.contains(id);
  const TaskRuns::Run last = TaskRuns::last(id);

  auto *card = new QFrame;
  card->setObjectName("SettingsCard");
  auto *h = new QHBoxLayout(card);
  h->setContentsMargins(14, 12, 14, 12);
  h->setSpacing(12);
  h->addWidget(Theme::iconTile(task->operation == JobOptions::Sync ? "mirror"
                               : task->jobType == JobOptions::Download ? "download"
                                                                      : "upload", 40));

  auto place = [this](const QString &side) -> WayRow::Place {
    QString remote, path;
    if (!Encryption::splitRemotePath(side, &remote, &path)) {
      return {Theme::remoteIcon("local"), QDir::toNativeSeparators(side)};
    }
    return {Theme::remoteIcon(mTypeOf(remote)),
            (QStringList{remote} + path.split('/', Qt::SkipEmptyParts)).join(QStringLiteral(" › "))};
  };

  auto *text = new QVBoxLayout;
  text->setSpacing(5);
  auto *first = new QHBoxLayout;
  first->setSpacing(10);
  auto *name = line(title);
  name->setObjectName("DetailsHeading");
  first->addWidget(name);
  auto *badge = new QLabel;
  badge->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  const auto state = [&]() -> std::pair<QString, const char *> {
    if (running) {
      return {tr("Running"), "warn"};
    }
    if (last.result == "done") {
      return {tr("Done"), "ok"};
    }
    if (last.result == "failed") {
      return {tr("Failed"), "bad"};
    }
    return {last.isValid() ? tr("Stopped") : tr("New"), "new"};
  }();
  badge->setText(state.first);
  badge->setProperty("badge", state.second);
  first->addWidget(badge);
  first->addStretch(1);
  text->addLayout(first);

  text->addWidget(new WayRow(place(task->source), place(task->dest)));

  QStringList when{operationText(task)};
  when << (mSchedules.contains(id) ? mSchedules.value(id).describe() : tr("No schedule"));
  if (!last.isValid()) {
    when << tr("never run");
  } else {
    when << (last.result == "done" && !last.detail.isEmpty()
                 ? tr("last run %1, %2").arg(Home::ago(last.at), last.detail)
                 : tr("last run %1").arg(Home::ago(last.at)));
  }
  auto *info = new QLabel(when.join(QStringLiteral(" · ")));
  info->setTextFormat(Qt::PlainText);
  info->setProperty("secondary", true);
  info->setWordWrap(true);
  text->addWidget(info);
  if (last.result == "failed" && !running && !last.detail.isEmpty()) {
    auto *why = line(last.detail);
    Theme::setStatus(why, "error");
    text->addWidget(why);
  }
  h->addLayout(text, 1);

  auto button = [&](const char *key, const QString &label) {
    auto *b = new QPushButton(label);
    b->setObjectName(key);
    b->setProperty("task", id);
    b->setAccessibleDescription(title);
    h->addWidget(b);
    return b;
  };
  auto *run = button("TaskRun", running ? tr("Show") : tr("Run"));
  run->setProperty("accent", !running);
  run->setToolTip(running ? tr("Show its progress in Transfers") : tr("Run it now"));
  connect(run, &QPushButton::clicked, this, [this, id, running]() {
    emit requested(running ? Action::ShowTransfer : Action::Run, id);
  });
  auto *more = button("TaskMore", QString());
  more->setIcon(Theme::icon("more"));
  more->setToolTip(tr("Dry run, Edit, Schedule, Delete"));
  more->setAccessibleName(tr("More"));
  connect(more, &QPushButton::clicked, this, [this, id, more]() {
    showMenu(id, more->mapToGlobal(QPoint(0, more->height() + 4)));
  });
  card->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(card, &QWidget::customContextMenuRequested, this,
          [this, id, card](const QPoint &at) { showMenu(id, card->mapToGlobal(at)); });
  return card;
}

void TasksPage::showMenu(const QUuid &task, const QPoint &at) {
  auto *menu = new QMenu(this);
  menu->setAttribute(Qt::WA_DeleteOnClose);
  auto add = [&](const char *icon, const QString &text, Action action) {
    menu->addAction(Theme::icon(icon), text, this,
                    [this, task, action]() { emit requested(action, task); });
  };
  add("dryrun", tr("Dry run"), Action::DryRun);
  add("edit", tr("Edit…"), Action::Edit);
  add("clock", tr("Schedule…"), Action::Schedule);
  menu->addSeparator();
  add("delete", tr("Delete…"), Action::Delete);
  menu->popup(at);
}
