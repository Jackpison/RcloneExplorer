#pragma once

#include "pch.h"
#include "vault_session.h"

class ElidedLabel;

// An unlocked vault on the Transfers page: where it is open, whether
// everything has been uploaded, Open and Lock.
class VaultWidget : public QWidget {
  Q_OBJECT

public:
  // Takes the session over.
  explicit VaultWidget(VaultSession *session, QWidget *parent = nullptr);

  VaultSession *session() const { return mSession; }
  bool isEnded() const { return mSession->state() == VaultSession::Ended; }
  // Files that would have to wait for the next unlock if the app quit now.
  int uploadsLeft() const;
  void open();
  void lock();
  // Transfers that copy into the vault: `running` now, `left` with those that
  // failed and can be tried again.
  void setTransfers(int running, int left);
  // Locks once those transfers are through.
  void lockAfterTransfers() { mLockAfterTransfers = true; }
  void closeNow() { mSession->closeNow(); } // quitting

signals:
  void stateChanged();
  void finished();                      // locked, nothing runs any more
  void failed(const QString &error);    // the same, but it was not asked for
  void closed();                        // the card can go

private:
  VaultSession *mSession;
  QLabel *mTitle = nullptr;
  QLabel *mUnlocked = nullptr, *mLocked = nullptr; // the icon
  QLabel *mWhere = nullptr;
  QLabel *mError = nullptr; // why it was locked without being asked
  QLabel *mUploads = nullptr;
  QPushButton *mOpen = nullptr;
  QPushButton *mLock = nullptr;
  bool mLockWhenDone = false;
  bool mLockAfterTransfers = false;
  int mTransfers = 0;

  void refresh();
  void askToLock();
  void askAboutUploads();
};

// Above the files of a folder that is a vault.
class VaultBanner : public QWidget {
  Q_OBJECT

public:
  explicit VaultBanner(QWidget *parent = nullptr);
  // `openAt`: the drive or folder it is open at, empty while locked
  void show(Vault::Kind kind, const QString &openAt, bool canOpen);

signals:
  void unlockClicked();
  void openClicked();

private:
  QLabel *mLocked = nullptr, *mUnlocked = nullptr; // the icon
  QLabel *mTitle = nullptr;
  QLabel *mText = nullptr;
  QPushButton *mUnlock = nullptr;
  QPushButton *mOpen = nullptr;
};
