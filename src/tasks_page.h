#pragma once

#include "pch.h"

class JobOptions;
class ScheduleBook;

// The Saved tasks page: a card for each task with where it copies from and to,
// its schedule and how the last run went. What the buttons ask for is done by
// the main window.
class TasksPage : public QWidget {
  Q_OBJECT

public:
  enum class Action { Run, DryRun, Edit, Schedule, Delete, ShowTransfer };

  // `typeOf`: the rclone type of a remote, for its logo
  TasksPage(std::function<QString(const QString &)> typeOf, const ScheduleBook &schedules,
            QWidget *parent = nullptr);

  // Shows the tasks as they are now.
  void rebuild();
  void setRunning(const QUuid &task, bool on);
  // Its description, or "from → to" while it has none.
  static QString titleOf(const JobOptions *task);

signals:
  void requested(TasksPage::Action action, const QUuid &task);

protected:
  void showEvent(QShowEvent *e) override;
  void changeEvent(QEvent *e) override;

private:
  std::function<QString(const QString &)> mTypeOf;
  const ScheduleBook &mSchedules;
  QComboBox *mSort;
  QWidget *mSortBox;
  QScrollArea *mScroll;
  QVBoxLayout *mList;
  QLabel *mNone; // instead of the list while there are no tasks
  QHash<QUuid, int> mRunning; // how many times at once
  QTimer mClock;              // "5 min ago" goes on while the page is shown

  QWidget *card(const JobOptions *task);
  void showMenu(const QUuid &task, const QPoint &at);
};
