#pragma once

#include "pch.h"
#include "ui_job_widget.h"

class FileProgressRow;

class JobWidget : public QWidget {
  Q_OBJECT

public:
  JobWidget(QProcess *process, const QString &info, const QStringList &args,
            const QString &source, const QString &dest,
            QWidget *parent = nullptr);
  ~JobWidget();

  void showDetails();
  bool isRunning() const { return mRunning; }
  bool wasCancelled() const { return mClosing; }
  QString summaryText() const;
  QString lastError() const; // what rclone said last, without its statistics
  // a "Retry" button on a failed card; it asks the window to run the same
  // command again in a new card
  void setRetryable(bool on);
  bool isRetryable() const;
  void triggerRetry();

  // how long rclone gets to end by itself when cancelled
  void setStopGrace(int ms) { mStopGrace = ms; }

public slots:
  void cancel();
  void emitClosedOnce();

signals:
  void finished(const QString &info, bool success);
  void closed();
  void retryRequested();
  void outputLine(const QString &line); // each line of rclone's output

private:
  Ui::JobWidget ui;

  bool mRunning = true;
  bool mClosing = false; // cancelled: close the card once rclone has ended
  bool mClosed = false;
  int mStopGrace = 4000;
  QPointer<QProcess> mProcess;

  QStringList mArgs;
  QHash<QString, FileProgressRow *> mActive;
  QSet<FileProgressRow *> mUpdated;

  QToolButton *mPause = nullptr;
  QLabel *mSummary = nullptr;
  QToolButton *mRetry = nullptr;
  bool mPaused = false;
  void buildFluentLayout();
  void setPaused(bool paused);
};
