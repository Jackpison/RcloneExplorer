#pragma once

#include "pch.h"
#include "vault_session.h"

class VaultSetup;

// Grows the window when a line appeared, instead of squeezing the others.
void FitDialogHeight(QDialog *d);
// The vault in `path` of a remote.
VaultSession::Request VaultRequest(const QString &remote, const QString &type,
                                   const QString &path);
// The drive (Windows) or folder a vault is opened at unless the user chooses.
QString DefaultVaultPlace(const QString &name, const QStringList &used);

// "Get Cryptomator": the steps of the Vaults page in a window, for someone who
// found a vault while browsing before setting this up.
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
