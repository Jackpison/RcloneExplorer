#pragma once

#include "pch.h"

// Finds files and folders by name inside a folder of a remote and its
// subfolders. rclone lists the remote in the background (`rclone lsjson -R`
// with a name filter) and matches show up as they are found; the window
// never waits for it.
class SearchDialog : public QDialog {
  Q_OBJECT

public:
  // `folder` is the path inside the remote ("" for its top).
  SearchDialog(const QString &remote, const QString &folder, bool isLocal,
               QWidget *parent = nullptr);
  // Every remote in `remotes`, one after the other, from the top.
  explicit SearchDialog(const QStringList &remotes, const QString &term = QString(),
                        QWidget *parent = nullptr);
  ~SearchDialog() override;

signals:
  // The match picked, relative to the folder searched ("Photos/a.jpg").
  void openRequested(const QString &relativePath);
  // Searching several remotes: the match picked and the remote it is on.
  void openInRemote(const QString &remote, const QString &path);

private:
  QString mRemote;
  QString mFolder;
  bool mIsLocal = false;
  QLineEdit *mTerm = nullptr;
  QPushButton *mGo = nullptr;
  QPushButton *mOpen = nullptr;
  QTreeWidget *mResults = nullptr;
  QLabel *mStatus = nullptr;
  QProcess *mProcess = nullptr;
  QByteArray mPending; // the start of a line rclone has not finished yet
  QByteArray mErrorBuf; // tail of stderr drained while searching
  QString mSearching;  // the name part being looked for
  int mFound = 0;
  bool mStopped = false;
  bool mCapped = false;
  bool mMulti = false;        // several remotes
  QStringList mAll;           // ...all of them
  QStringList mQueue;         // ...the ones still to search
  QStringList mFailed;        // ...the ones rclone couldn't list
  QString mLastError;

  void build();
  void start();
  void startProcess();
  void stop();
  void readLines(bool all);
  void finished();
  void openCurrent();
};
