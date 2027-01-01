#pragma once

#include "drop_upload.h"
#include "job_options.h"
#include "pch.h"
#include "encryption.h"
#include "ui_transfer_dialog.h"

class ExplainBox;

class TransferDialog : public QDialog {
  Q_OBJECT

public:
  TransferDialog(bool isDownload, bool isDrop, const QString &remote,
                 const QDir &path, bool isFolder, QWidget *parent = nullptr,
                 JobOptions *task = nullptr, bool editMode = false);
  ~TransferDialog();

  void setSource(const QString &path);
  // a file on a remote, as rclone finds it
  void setRemoteSource(const QString &spec);

  // Several items at once, instead of one source.
  // Download: they are in `folder` ("remote:path").
  void setItems(const QString &folder, const QVector<DropUpload::Item> &items);
  // Upload: files and folders on this computer.
  void setLocalItems(const QStringList &paths);

  // Before it is shown, for uploads: the vaults that are unlocked ("remote:folder"
  // and where), and the vault whose own folder this uploads to, if it is one.
  void setVaults(const QHash<QString, QString> &open, const QString &uploadsTo = QString());
  // The vault that was chosen to upload into, empty for any other upload.
  QString vault() const;
  // Whether to lock it again afterwards (it was locked before).
  bool locksVaultAfter() const;
  // Where the vault is open. runs() needs it.
  void setVaultPlace(const QString &folder) { mVaultPlace = folder; }
  bool isDownload() const { return mIsDownload; }

  // What to run: one transfer for one source, as few as possible for several
  // items.
  struct Run {
    QString title, source, dest;
    QStringList args;
  };
  QList<Run> runs();

  QString getMode() const;
  QString titleMode() const;

  JobOptions *getJobOptions();

private:
  Ui::TransferDialog ui;

  bool mIsDownload;
  bool mDryRun = false;
  bool mIsFolder;
  bool mIsEditMode;
  bool mOwnsJobOptions = false;

  JobOptions *mJobOptions;

  void putJobOptions();

  // several items (see setItems, setLocalItems)
  QString mItemsFolder;
  QVector<DropUpload::Item> mItems;
  QStringList mLocalItems;
  ExplainBox *mExplain = nullptr;
  void explain(); // what the chosen mode does

  bool severalItems() const { return !mItems.isEmpty() || !mLocalItems.isEmpty(); }
  void showItems(const QStringList &names);
  void showOneSource();
  bool putItemsInTask(JobOptions *task) const;

  // "Store as: Normal / Encrypted / a vault" for uploads to a remote
  QComboBox *mStoreAs = nullptr;
  QLabel *mStoreNote = nullptr;
  void addStoreAs();
  // The destination on the remote, or in the vault ("/Photos")
  QString mRemote;
  QString mPath; // the folder this window was opened for
  QString mPlainDest; // to go back to when no vault is chosen any more
  void putDest(const QString &name);
  QHash<QString, QString> mOpenVaults;
  QString mVaultFolder; // the vault whose folder this uploads to
  QString mVaultPlace;
  QCheckBox *mLockAfter = nullptr;
  QPushButton *mRun = nullptr;
  void showVault(); // the window for the vault that was (or was not) chosen
  bool pathInVault(QString *path) const; // false when it leads out of it
  void updateStoreAs();
  QString finalDest() const;
  bool canStoreAsChosen(); // else says why not

  void done(int r) override;

};
