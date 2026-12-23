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

  // Several items at once, instead of one source.
  // Download: they are in `folder` ("remote:path").
  void setItems(const QString &folder, const QVector<DropUpload::Item> &items);
  // Upload: files and folders on this computer.
  void setLocalItems(const QStringList &paths);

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

  // "Store as: Normal / Encrypted" for uploads to a remote
  QComboBox *mStoreAs = nullptr;
  QLabel *mStoreNote = nullptr;
  void addStoreAs();
  void updateStoreAs();
  QString finalDest() const;
  bool canStoreAsChosen(); // else says why not

  void done(int r) override;

};
