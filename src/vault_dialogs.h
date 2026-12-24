#pragma once

#include "pch.h"
#include "vault_session.h"

class VaultSetup;

// The vault in `path` of a remote.
VaultSession::Request VaultRequest(const QString &remote, const QString &type,
                                   const QString &path);
// The drive (Windows) or folder a vault is opened at unless the user chooses.
QString DefaultVaultPlace(const QString &name, const QStringList &used);

// The tick "Open it in File Explorer". Off at first; the last choice is kept.
QCheckBox *NewShowFilesBox();
bool ShowsVaultFiles();

// Asks before files go to a vault's folder on the cloud, next to its scrambled
// files, instead of into the vault.
bool ConfirmUploadBesideVault(QWidget *parent);

// "Get Cryptomator": what opening vaults needs, step by step. Shown the first
// time someone makes or opens one.
class VaultSetupDialog : public QDialog {
  Q_OBJECT

public:
  explicit VaultSetupDialog(QWidget *parent = nullptr);

public slots:
  void reject() override;

private:
  VaultSetup *mSetup = nullptr;
  QPushButton *mContinue = nullptr;

  void refresh();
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
