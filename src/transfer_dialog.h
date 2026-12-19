#pragma once

#include "job_options.h"
#include "pch.h"
#include "encryption.h"
#include "ui_transfer_dialog.h"

class TransferDialog : public QDialog {
  Q_OBJECT

public:
  TransferDialog(bool isDownload, bool isDrop, const QString &remote,
                 const QDir &path, bool isFolder, QWidget *parent = nullptr,
                 JobOptions *task = nullptr, bool editMode = false);
  ~TransferDialog();

  void setSource(const QString &path);

  QString getMode() const;
  QString getSource() const;
  QString getDest() const;
  QStringList getOptions();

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

  // "Store as: Normal / Encrypted" for uploads to a remote
  QComboBox *mStoreAs = nullptr;
  QLabel *mStoreNote = nullptr;
  void addStoreAs();
  void updateStoreAs();
  QString finalDest() const;

  void done(int r) override;

};
