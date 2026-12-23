#pragma once

#include "pch.h"
#include "vault.h"

class RcloneRc;

// One vault, from unlocking to locking.
//
//   cloud folder --rclone--> a hidden folder with the scrambled files
//                --Cryptomator's tool--> the drive (or folder) the user sees
//
// The password goes to the tool over its input and is forgotten; it is never
// on a command line, in a log or in the settings. Locking takes the drive away
// first and then waits until rclone has sent every file. Files that are still
// waiting when the app is closed stay (encrypted) in rclone's cache, and are
// sent the next time the vault is unlocked.
class VaultSession : public QObject {
  Q_OBJECT

public:
  struct Request {
    QString remote;      // "Google Drive:Private"
    QString localFolder; // set instead of using rclone when the vault is on this computer
    QString name;        // "Private"
    QString place;       // "Google Drive › Private", for the user
    QString mountPoint;  // "V:" or a folder; on a Mac known once it is open
    bool readOnly = false;
    bool driveShared = false; // Google Drive "Shared with me": read only
  };
  enum State { Idle, Connecting, Unlocking, Open, Locking, Sending, Ended };

  VaultSession(const Request &request, const QString &program, QObject *parent = nullptr);
  ~VaultSession() override;

  const Request &request() const { return mRequest; }
  State state() const { return mState; }
  // Files still to be sent, -1 when not known (yet).
  int uploadsLeft() const { return mUploads; }
  // The drive or folder to open in the file manager.
  QString openPath() const;

  // Before the first unlock(), or after `refused`.
  void setMountPoint(const QString &folder, bool readOnly);
  void unlock(const QString &password);

  // Takes the drive away and ends once everything has been sent.
  void lock();
  // Asks rclone again how many files are left to upload, then calls `done`.
  void countUploads(QObject *context, std::function<void()> done);
  // While Sending: end now, the rest is sent after the next unlock.
  void finishLater();
  // For quitting the app: locks at once and waits for it, a few seconds at most.
  void closeNow();

signals:
  void stateChanged();
  void uploadsChanged();
  void opened();
  // Not unlocked. unlock() can be called again.
  void refused(Vault::Problem problem, const QString &text);
  // lock() did nothing: a program still has a file on the drive open.
  void inUse();
  // Locked and done; `error` when that was not asked for.
  void ended(const QString &error);

private:
  void setState(State s);
  void connectCloud();
  void mountCloud();
  void readConfig();
  void findMounter();
  void startToolWhenReady();
  void startTool();
  void toolFinished();
  void settle(int waited);
  void takeDriveAway();
  void stopTool();
#ifdef Q_OS_MACOS
  void watchDrive();
#endif
  void poll();
  void disconnectCloud(int attempt = 0);
  void refuse(Vault::Problem problem, const QString &text);
  void end();
  void removeFolders();
  QString vaultFolder() const;
  static QString explain(Vault::Problem problem, const QString &output);

  Request mRequest;
  QString mProgram;
  State mState = Idle;
  RcloneRc *mRc = nullptr;
  QPointer<QProcess> mTool;
  QPointer<QProcess> mFinder; // asks the tool how it can show a drive
  QTimer *mPoll = nullptr;
  QByteArray mPassword; // only until the tool has it
  QString mHidden;      // where rclone shows the scrambled files
  bool mCloudMounted = false;
  bool mConfigRead = false;
  std::shared_ptr<std::atomic_bool> mStopReading;
  QString mMounter;
  QString mOutput; // the tool's last lines
  bool mAsked = false;       // locking was asked for
  bool mMadeFolder = false;  // the mount folder was made here
  int mUploads = -1;
  bool mPolling = false;
  QString mEndError;
};
