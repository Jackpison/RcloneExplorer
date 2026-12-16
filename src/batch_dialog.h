#pragma once

#include "pch.h"

// Runs a few rclone commands one after another (moving or deleting several
// items), with "2 of 5" progress and a Cancel button. The window never waits
// for rclone. Cancel stops after the item being worked on; the dialog then
// closes with reject(). A failed item stops the run and shows rclone's
// message, also rejected. accept() means every step succeeded.
class BatchDialog : public QDialog {
  Q_OBJECT

public:
  struct Step {
    QString label;     // shown while it runs (a file name: plain text)
    QStringList args;  // rclone arguments, without the config ones
  };

  BatchDialog(const QString &title, const QString &verb,
              const QList<Step> &steps, QWidget *parent = nullptr);
  ~BatchDialog() override;

  int succeeded() const { return mDone; }

protected:
  void reject() override;

private:
  QList<Step> mSteps;
  QString mVerb;
  int mDone = 0;
  bool mCancelled = false;
  QProcess *mProcess = nullptr;
  QLabel *mText = nullptr;
  QLabel *mItem = nullptr;
  QProgressBar *mBar = nullptr;
  QPlainTextEdit *mError = nullptr;
  QPushButton *mButton = nullptr;

  void startNext();
  void fail(const QString &output);
};
