#pragma once

#include "pch.h"

class ItemModel;

// The pane at the right of a remote's list: what is selected (or the folder
// you are in), with a photo preview, its details and a few buttons. Anything
// that needs rclone (folder size, checksum, storage) runs in the background
// and is dropped when the selection changes.
class DetailsPane : public QFrame {
  Q_OBJECT

public:
  DetailsPane(const QString &remote, bool isLocal, ItemModel *model, QWidget *parent = nullptr);
  ~DetailsPane() override;

  // `folder` is the folder being shown, `sel` the selected rows (column 0).
  void show(const QModelIndex &folder, const QModelIndexList &sel, bool shared);

protected:
  void hideEvent(QHideEvent *e) override;

signals:
  void openRequested();
  void downloadRequested();
  void linkRequested();
  void newTabRequested();

private:
  QString specOf(const QModelIndex &index) const;
  void clearRows();
  QLabel *addRow(const QString &key, const QString &value);
  QLabel *addLinkRow(const QString &key, const QString &button);
  static void setLink(QLabel *l, const QString &text);
  static void setNote(QLabel *l, const QString &text);
  void runRclone(const QStringList &args, std::function<void(bool ok, const QByteArray &out)> done);
  void stopJobs();
  void showStorage();
  void paintStorage();
  void setPreview(const QModelIndex &index);

  ItemModel *mModel;
  QString mRemote;
  bool mIsLocal;
  QString mPreviewSpec;
  QPersistentModelIndex mPreviewIndex;
  QString mShown; // what the pane shows now: unchanged updates are skipped

  QLabel *mPreview;
  QLabel *mName;
  QLabel *mKind;
  QGridLayout *mRows;
  QWidget *mStorage;
  QProgressBar *mStorageBar;
  QLabel *mStorageText;
  QPushButton *mOpen;
  QPushButton *mDownload;
  QPushButton *mLink;
  QPushButton *mNewTab;
  QList<QProcess *> mJobs;
  quint64 mGeneration = 0;
  QProcess *mStorageJob = nullptr; // `rclone about`, kept across updates
  bool mStorageWanted = false;     // the pane shows a storage bar now
};
