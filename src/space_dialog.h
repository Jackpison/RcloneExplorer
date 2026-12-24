#pragma once

#include "pch.h"
#include "space_tree.h"

// "What takes up space": the folders of a remote, largest first. rclone lists
// the files in the background and the window fills while it does; a
// double-click goes into a folder.
class SpaceDialog : public QDialog {
  Q_OBJECT

public:
  // `folder` is the path inside the remote ("" for its top).
  SpaceDialog(const QString &remote, const QString &folder, bool isLocal,
              QWidget *parent = nullptr);
  ~SpaceDialog() override;

signals:
  // Show this folder or file, relative to the folder looked at.
  void openRequested(const QString &relativePath);

private:
  QString mRemote;
  QString mFolder;
  bool mIsLocal;
  std::unique_ptr<SpaceTree> mTree;
  QString mPath; // the folder shown, relative to mFolder
  QProcess *mProcess = nullptr;
  QByteArray mErrors; // the end of what rclone complained about
  bool mStopped = false;
  bool mChanged = false; // the list is behind what was read
  QTimer mRefresh;

  QToolButton *mUp = nullptr;
  QLabel *mWhere = nullptr;
  QLabel *mTotal = nullptr;
  QTreeWidget *mList = nullptr;
  QLabel *mStatus = nullptr;
  QPushButton *mGo = nullptr;
  QPushButton *mShow = nullptr;

  void start();
  void stop();
  void finished();
  void goTo(const QString &path);
  void fill();
  void updateButtons();
  QString pathOf(const QTreeWidgetItem *item) const;
};
