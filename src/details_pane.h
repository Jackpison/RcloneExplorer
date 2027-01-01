#pragma once

#include "pch.h"

class ItemModel;
class ContentsChart;
struct Item;

// The pane at the right of a remote's list: what is selected (or the folder
// you are in), with a photo preview, its details and a few buttons. Anything
// that needs rclone (folder size, checksum, storage) runs in the background
// and is dropped when the selection changes.
class DetailsPane : public QFrame {
  Q_OBJECT

public:
  DetailsPane(const QString &remote, bool isLocal, ItemModel *model, QWidget *parent = nullptr);
  ~DetailsPane() override;
  void setRemoteType(const QString &type) { mType = type; }

  // `folder` is the folder being shown, `sel` the selected rows (column 0).
  void show(const QModelIndex &folder, const QModelIndexList &sel, bool shared);

protected:
  void hideEvent(QHideEvent *e) override;

signals:
  void openRequested();
  void downloadRequested();
  void linkRequested();
  void newTabRequested();
  void mirrorRequested();
  void pinRequested();
  void spaceRequested(); // of the whole remote

private:
  QString specOf(const QModelIndex &index) const;
  QString mType; // of the remote, such as "drive"
  void clearRows();
  QLabel *addRow(const QString &key, const QString &value);
  void addWhere(const QString &spec);
  // a row with a button; once clicked, its label takes the button's place
  void addButtonRow(const QString &key, const QString &button,
                    std::function<void(QLabel *answer)> clicked);
  void addSize(const QModelIndex &folder);
  void addChecksum();
  void showContents(const Item *folder);
  void showActions(std::initializer_list<QToolButton *> buttons);
  void updatePin();
  void setIcon(const QIcon &icon);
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

  QLabel *mPreview; // a photo
  QLabel *mIcon;    // anything else: small, next to the name
  QLabel *mName;
  QLabel *mKind;
  QGridLayout *mRows;
  QWidget *mInfo;
  QWidget *mContents;
  ContentsChart *mChart;
  QWidget *mStorage;
  QProgressBar *mStorageBar;
  QLabel *mStorageShare;
  QLabel *mStorageText;
  QToolButton *mOpen;
  QToolButton *mDownload;
  QToolButton *mLink;
  QToolButton *mNewTab;
  QToolButton *mMirror;
  QToolButton *mPin;
  QString mPinPath; // the folder that Pin is about
  QList<QProcess *> mJobs;
  quint64 mGeneration = 0;
  QProcess *mStorageJob = nullptr; // `rclone about`, kept across updates
  bool mStorageWanted = false;     // the pane shows a storage bar now
};
