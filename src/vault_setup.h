#pragma once

#include "pch.h"

class VaultTool;

// What opening a vault needs, as numbered steps: Cryptomator's own tool, which
// it downloads (or takes one the user has), WinFsp on Windows, and that the
// user knows what losing the password means. Shown in VaultSetupDialog.
class VaultSetup : public QWidget {
  Q_OBJECT

public:
  explicit VaultSetup(QWidget *parent = nullptr);

  static bool isNeeded();
  bool isReady() const; // nothing is missing and nothing is running
  void cancel();        // the download
  void chooseProgram(); // a tool that is already on this computer
  void refresh();       // looks again

signals:
  void changed();

private:
  VaultTool *mTool = nullptr;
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
