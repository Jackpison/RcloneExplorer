#pragma once

#include "pch.h"
#include "vault_session.h"

class VaultTool;

// "Get Cryptomator": shown before the first vault is opened, and again when
// something it needs is missing. Downloads Cryptomator's own tool (or takes
// one the user has), says when WinFsp is missing, and what happens when the
// password is lost.
class VaultSetupDialog : public QDialog {
  Q_OBJECT

public:
  explicit VaultSetupDialog(QWidget *parent = nullptr);
  static bool isNeeded();

public slots:
  void reject() override;
  void accept() override;

private:
  VaultTool *mTool = nullptr;
  QLabel *mToolText = nullptr;
  QLabel *mToolReady = nullptr;
  QPushButton *mDownload = nullptr;
  QProgressBar *mBar = nullptr;
  QLabel *mDriveReady = nullptr;
  QPushButton *mGetDrive = nullptr;
  QCheckBox *mUnderstood = nullptr;
  QLabel *mProblem = nullptr;
  QPushButton *mContinue = nullptr;

  void refresh();
  void chooseProgram();
  void changeEvent(QEvent *e) override;
};

// "Unlock vault": asks for the password and where to open the vault, and
// stays open until it is unlocked.
class UnlockVaultDialog : public QDialog {
  Q_OBJECT

public:
  // `usedPlaces`: drives and folders other vaults are open at
  UnlockVaultDialog(const VaultSession::Request &request, const QStringList &usedPlaces,
                    QWidget *parent = nullptr);

  // The unlocked vault, after the dialog was accepted. The caller owns it.
  VaultSession *takeSession();

public slots:
  void reject() override;

private:
  VaultSession *mSession = nullptr;
  QStringList mUsed;
  QLineEdit *mPassword = nullptr;
  QComboBox *mDrive = nullptr;     // Windows
  QLineEdit *mFolder = nullptr;    // elsewhere
  QToolButton *mBrowse = nullptr;
  QCheckBox *mReadOnly = nullptr;
  QLabel *mProblem = nullptr;
  QLabel *mWorking = nullptr;
  QProgressBar *mBar = nullptr;
  QPushButton *mUnlock = nullptr;

  QString chosenPlace() const;
  void unlock();
  void setBusy(bool on);
  void refresh();
};
