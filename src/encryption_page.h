#pragma once

#include "pch.h"
#include "encryption.h"

class VaultWidget;

// The Encryption page: the two ways to keep files unreadable on a cloud
// (rclone's own encryption and Cryptomator vaults), and every encrypted folder
// this app knows. Of a vault only its place is remembered, never a password.
class EncryptionPage : public QWidget {
  Q_OBJECT

public:
  // `typeOf` answers the type of a remote, for its logo ("" when it is gone).
  explicit EncryptionPage(std::function<QString(const QString &)> typeOf,
                          QWidget *parent = nullptr);

  // Shows an unlocked vault in place of its "Unlock" row, and remembers it.
  void addCard(VaultWidget *card);
  // Only adds a vault to the list, locked.
  void remember(const QString &vault);
  QList<VaultWidget *> cards() const { return mCards; }

  // The vaults this app knows, "remote:folder".
  static QStringList vaults();

signals:
  // rclone's own encryption
  void newFolder();
  void openRemote(const QString &name);
  void mountRemote(const QString &name);
  void removeRemote(const QString &name);
  // Cryptomator; a vault is "remote:folder"
  void createVault();
  void chooseVault();
  void unlockVault(const QString &vault);
  // the scrambled files, in a browser tab
  void showFolder(const QString &spec);

protected:
  void showEvent(QShowEvent *e) override;
  void resizeEvent(QResizeEvent *e) override;
  bool event(QEvent *e) override;

private:
  std::function<QString(const QString &)> mTypeOf;
  QScrollArea *mScroll = nullptr;
  QVBoxLayout *mBody = nullptr;   // the folders first, once there are any
  QWidget *mNew = nullptr;        // the two ways
  QLabel *mNewTitle = nullptr;
  QBoxLayout *mChoices = nullptr; // next to each other, or below in a narrow window
  QList<QWidget *> mAbout;        // what to know about each
  QWidget *mFolders = nullptr;
  QLabel *mToolTick = nullptr; // Cryptomator's last line; null where it can't be used
  QLabel *mToolText = nullptr;
  QVBoxLayout *mList = nullptr;
  QLabel *mListNote = nullptr;
  QList<VaultWidget *> mCards;
  QList<QWidget *> mRows; // all but the unlocked vaults

  static void save(const QStringList &vaults);
  void forget(const QString &vault);
  QWidget *vaultRow(const QString &vault);
  QWidget *rcloneRow(const Encryption::Link &link);
  void rebuild();
  void placeChoices();
  void refreshTool();
};
