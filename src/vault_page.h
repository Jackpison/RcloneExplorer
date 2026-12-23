#pragma once

#include "pch.h"

class VaultSetup;
class VaultWidget;

// The Vaults page: what is needed the first time, step by step, then every
// vault that was opened here, to unlock, open and lock. Only where a vault is
// gets remembered, never a password.
class VaultPage : public QWidget {
  Q_OBJECT

public:
  explicit VaultPage(QWidget *parent = nullptr);

  // Shows an unlocked vault in place of its "Unlock" row, and remembers it.
  void addCard(VaultWidget *card);
  // Only adds it to the list, locked.
  void remember(const QString &vault);
  QList<VaultWidget *> cards() const { return mCards; }
  bool isDownloading() const;

signals:
  void openAnother();                         // choose a folder
  void createOne();
  void unlock(const QString &vault);          // "remote:folder"
  void showFolder(const QString &vault);      // in a browser tab

protected:
  void showEvent(QShowEvent *e) override;
  bool event(QEvent *e) override;

private:
  VaultSetup *mSetup = nullptr;
  // at the top, once there are vaults
  QPushButton *mCreate = nullptr;
  QPushButton *mOpen = nullptr;
  // the last step, before there are any
  QWidget *mFirst = nullptr;
  QPushButton *mFirstCreate = nullptr;
  QPushButton *mFirstOpen = nullptr;
  QVBoxLayout *mList = nullptr;
  QLabel *mListNote = nullptr;
  QList<VaultWidget *> mCards;
  QList<QWidget *> mRows; // vaults that are locked

  static QStringList load();
  static void save(const QStringList &vaults);
  QWidget *lockedRow(const QString &vault);
  void rebuild();
  void refresh();
};
