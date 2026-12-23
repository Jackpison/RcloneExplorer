#pragma once

#include "pch.h"

class VaultTool;

// What opening a vault needs, as numbered steps: Cryptomator's own tool, which
// it downloads (or takes one the user has), WinFsp on Windows, and that the
// user knows what losing the password means. On the Vaults page, and in the
// "Get Cryptomator" window.
class VaultSetup : public QWidget {
  Q_OBJECT

public:
  explicit VaultSetup(QWidget *parent = nullptr);

  static bool isNeeded();
  bool isReady() const; // nothing is missing and nothing is running
  bool isDownloading() const;
  int steps() const { return mSteps; } // numbered here; the next one is yours
  void cancel();        // the download
  void chooseProgram(); // a tool that is already on this computer
  void refresh();       // looks again

  // The round number in front of a step; a tick once it is `done`.
  static QLabel *stepNumber(int number);
  static void setStepDone(QLabel *step, bool done);

signals:
  void changed();

private:
  VaultTool *mTool = nullptr;
  int mSteps = 0;
  QLabel *mToolStep = nullptr;
  QLabel *mToolText = nullptr;
  QLabel *mToolReady = nullptr;
  QPushButton *mDownload = nullptr;
  QPushButton *mHave = nullptr;
  QProgressBar *mBar = nullptr;
  QLabel *mDriveStep = nullptr;
  QLabel *mDriveReady = nullptr;
  QPushButton *mGetDrive = nullptr;
  QCheckBox *mUnderstood = nullptr;
  QLabel *mProblem = nullptr;

  void showProblem(const QString &text);
};
