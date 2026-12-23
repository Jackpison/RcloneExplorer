#pragma once

#include "pch.h"
#include "vault_session.h"

class ElidedLabel;
class VaultMaker;

// "Create a vault": a name, a place on one of the clouds and a password. Stays
// open until the vault is there and unlocked.
class CreateVaultDialog : public QDialog {
  Q_OBJECT

public:
  struct Remote {
    QString name;
    QString type;
  };
  CreateVaultDialog(const QList<Remote> &remotes, const QStringList &usedPlaces,
                    QWidget *parent = nullptr);

  // After it was accepted: "remote:folder" of the vault that was made, the
  // unlocked vault (the caller owns it), or why it could not be opened.
  QString made() const { return mMade; }
  VaultSession *takeSession();
  QString problem() const { return mOpenProblem; }

public slots:
  void reject() override;

private:
  QList<Remote> mRemotes;
  QStringList mUsed;
  QString mParent; // "remote:folder"
  QString mMade;
  QString mOpenProblem;
  VaultMaker *mMaker = nullptr;
  VaultSession *mSession = nullptr;

  QLineEdit *mName = nullptr;
  ElidedLabel *mWhere = nullptr;
  QPushButton *mChoose = nullptr;
  QLineEdit *mPassword = nullptr;
  QProgressBar *mStrength = nullptr;
  QLabel *mStrengthText = nullptr;
  QLineEdit *mAgain = nullptr;
  QCheckBox *mSaved = nullptr;
  QLabel *mProblem = nullptr;
  QLabel *mWorking = nullptr;
  QProgressBar *mBar = nullptr;
  QPushButton *mCreate = nullptr;

  void setParentFolder(const QString &spec);
  void choose();
  void create();
  void openVault();
  void setBusy(bool on);
  void showProblem(const QString &text);
  void refresh();
};
