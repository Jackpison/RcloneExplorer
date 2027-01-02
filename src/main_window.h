#pragma once

#include "preferences_dialog.h"
#include "job_options.h"
#include "power_inhibitor.h"
#include "schedule_book.h"
#include "tasks_page.h"
#include "pch.h"

class TransferDialog;
class RcloneUpdater;
class AppUpdater;
#include "app_update.h"
#include "rclone_commands.h"
#include "ui_main_window.h"

class JobWidget;
class MirrorPage;
class EncryptionPage;
class VaultSession;
class VaultWidget;

namespace Home {
class Storage;
class Activity;
class RemoteCards;
} // namespace Home

class MainWindow : public QMainWindow {
  Q_OBJECT

public:
  MainWindow();
  ~MainWindow();

private slots:
  void rcloneGetVersion();
  void rcloneConfig();
  void addRemote();
  void signInAgain(const QString &name, const QString &type);
  void removeRemote(const QString &name);
  // Sign in again / Edit in rclone config / Remove, for a remote's menu
  void addRemoteActions(QMenu *menu, const QString &name, const QString &type);
  // on one of these remotes
  void setUpEncryption(const QStringList &clouds);
  QString remoteType(const QString &name) const; // "" when there is no such remote
  void readEncryptionLinks(bool any);
  void rcloneListRemotes();
  void listTasks();

  void downloadLink(const QUrl &url, const QString &name, const QString &folder,
                    const QString &where);
  // `files` that the command reads are kept until its card is gone, for Retry
  JobWidget *addTransfer(const QString &message, const QString &source,
                         const QString &dest, const QStringList &args,
                         bool applyDefaults = true, std::shared_ptr<QTemporaryDir> files = {});
  void addMount(const QString &remote, const QString &folder,
                const RcloneCommands::MountOptions &options, bool remember);
  void addStream(const QString &remote, const QString &stream);

public:
  // Brings the window to the front (the tray's Show, a second launch).
  void bringToFront();
  void removeOtherCopy(int tries = 0); // of two installed ones (Windows)
  // Started with --tray (at login): stays in the tray, or minimized where
  // there is no tray.
  void startInTray();

private:
  Ui::MainWindow ui;

  // Starts rclone mount; `driveShared` as it was when the mount was made.
  // `atStart`: a remembered mount, so a failure is a tray notification
  // instead of a message box
  void startMount(const QString &remote, const QString &folder,
                  const RcloneCommands::MountOptions &options, bool driveShared,
                  bool atStart = false);
  // Cryptomator vaults (main_window_vaults.cpp)
  void buildEncryptionPage();
  void buildFeaturesPage();
  static void openUserGuide();
  void showFeature(int feature, QWidget *row); // FeaturesPage::Feature
  void withRemote(QWidget *below, bool cloudsOnly,
                  const std::function<void(const QString &name, const QString &type)> &f);
  void showPreferences(PreferencesDialog::Setting setting = PreferencesDialog::NoSetting);
  void unlockVault(const QString &remote, const QString &type, const QString &path);
  void openVault(const QString &spec);
  bool vaultToolReady(); // asks to set it up the first time
  void chooseVault(); // its folder, then unlock it
  void createVault();
  void showUnlocked(VaultSession *session);
  // Copies what was chosen in the Upload window into a vault, unlocked first.
  void uploadIntoVault(TransferDialog *dialog);
  // Transfers that copy into a vault, failed ones too while their card is there.
  QHash<QString, QSet<JobWidget *>> mVaultJobs;
  void followVaultJob(JobWidget *job, const QString &vault);
  void vaultJobsChanged(const QString &vault);
  QStringList usedVaultPlaces() const;
  int openVaultCount() const;
  VaultWidget *vaultCard(const QString &spec) const;
  QList<VaultWidget *> vaultCards() const;
  void showOpenVaults(); // tells the browser tabs

  // Mounts remembered with "Mount again when Rclone Explorer starts", once,
  // after rclone was found; waits a little for the network first.
  void remountRemembered();
  bool mRemountDone = false;
  bool mQuitting = false; // mounts ended by quitting stay remembered
  bool mQuitRequested = false;
  QByteArray mHiddenGeometry; // started in the tray: the window as it was before it was shown
  bool mConfirmingClose = false;
  int mListRemotesGen = 0;
  bool mPasswordTried = false; // a password for rclone.conf was entered, but not accepted yet
  bool mConfigLocked = false;  // ... and none was given: the remotes can't be read
  QString mLastListError; // rclone's last "can't list remotes" reason, shown once

  QSystemTrayIcon mSystemTray;
  class Notifier *mNotifier = nullptr; // desktop notifications
  JobWidget *mLastFinished = nullptr;

  bool mAlwaysShowInTray;
  bool mCloseToTray;
  bool mNotifyFinishedTransfers;
  bool mPlaySounds = true;
  bool mKeepAwake = true;
  PowerInhibitor mPower; // sleep is blocked while transfers run

  QLabel *mStatusMessage;


  bool mFirstTime = true;
  bool mLookingForRclone = true; // until the first answer: neither found nor missing

  // rclone download / update
  RcloneUpdater *mUpdater = nullptr;
  QLabel *mRcloneStatus = nullptr;
  QString mRcloneVersion;      // installed, without leading "v"
  QString mLatestRclone;       // e.g. "v1.75.1", empty if unknown
  void setupRcloneUpdater();
  void updateRcloneStatus();
  void maybeAutoCheckRclone();
  void checkRcloneUpdate(bool interactive);
  void offerRcloneDownload();
  void installRclone(const QString &version);

  // updates of Rclone Explorer itself
  AppUpdater *mAppUpdater = nullptr;
  QListWidgetItem *mHelpItem = nullptr; // sidebar "Help": dotted when an update is ready
  bool rcloneUpdateReady() const;
  void updateHelpDot();
  QLabel *mAppVersion = nullptr; // status bar, left: the version, or an update link
  AppUpdate::Release mLatestApp; // empty version: unknown
  void setupAppUpdater();
  void askWhichCopyToKeep();
  void updateAppVersionLabel();
  void maybeAutoCheckApp();
  void checkAppUpdate(bool interactive);
  // Help -> Check for updates: Rclone Explorer, then rclone, with one
  // "up to date" message when neither has anything new
  void checkAllUpdates();
  void nextUpdateCheck();
  int mCheckAllStage = 0; // 0 none, 1 Rclone Explorer, 2 rclone
  bool mCheckAllShown = false; // a dialog was shown along the way
  void offerAppUpdate(bool interactive);
  void installAppUpdate();
  int mJobCount = 0;

  bool canClose();
  void closeEvent(QCloseEvent *ev) override;
  // Asks for the rclone.conf password when rclone needs it. Returns true when
  // one was given; otherwise `why` gets rclone's own error, unless the user
  // cancelled or was already told.
  bool getConfigPassword(QProcess *p, QString *why = nullptr);

  void onTask(TasksPage::Action action, const QUuid &id);
  void followTask(JobWidget *job, const QUuid &id);
  void editTask(JobOptions *jo);
  JobWidget *runTask(JobOptions *jo, bool dryrun);

  // Scheduled tasks: a timer checks once in a while whether a task is due.
  QTimer *mScheduleTimer = nullptr;
  ScheduleBook mSchedules{"Schedules"};
  QSet<QUuid> mScheduledRunning; // still running: do not start it again
  void scheduleTick();
  // Saved tasks and mirrors of another copy (see data_store.h)
  void importFromFolder(QWidget *parent);
  void importData(const QString &dir, QWidget *parent, bool offered);
  void offerImport();
  QPointer<QThread> mImportThread;

  // Windows 11 shell (main_window_shell.cpp)
  QListWidget *mNav = nullptr;
  QListWidget *mNavFooter = nullptr;
  QListWidgetItem *mNavTransfers = nullptr;
  QListWidgetItem *mNavEncryption = nullptr; // its number: unlocked vaults
  QWidget *mNavRemotesHeader = nullptr;
  QListWidget *mNavRemotes = nullptr;
  QLabel *mNavRemoteCount = nullptr;
  QToolButton *mThemeButton = nullptr;
  // in the order of mPages
  enum Page { HomePage, TransfersPage, TasksTab, BrowserPage, MirrorTab, EncryptionTab, FeaturesTab };
  QStackedWidget *mPages = nullptr;
  MirrorPage *mMirror = nullptr;
  EncryptionPage *mEncryption = nullptr;
  void showPage(int page);
  QToolButton *mNewTab = nullptr;
  void updateNewTabButton();
  void updateThemeButton();
  TasksPage *mTasks = nullptr;
  QLabel *mHomeTitle = nullptr;
  QLabel *mHomeSubtitle = nullptr;
  QWidget *mHomeWelcome = nullptr;     // shown while there are no remotes
  QWidget *mHomeRemotesTitle = nullptr;
  QWidget *mHomeGetStarted = nullptr;
  Home::Storage *mHomeStorage = nullptr;
  Home::Activity *mHomeActivity = nullptr;
  Home::RemoteCards *mHomeCards = nullptr;
  QLineEdit *mHomeSearch = nullptr;     // "Search all clouds…"
  QHash<QString, QPushButton *> mHomeStart; // Get started cards, by what they start
  std::function<void()> mHomeStartRelayout;
  QWidget *mHomePins = nullptr;         // the Pinned section
  QWidget *mHomePinsBox = nullptr;      // ...its chips
  QLabel *mHomePinsEmpty = nullptr;     // ...or how to pin one
  QWidget *mHomeRecent = nullptr;       // Recent activity rows
  QWidget *mHomeNext = nullptr;         // Next up rows
  void homeCardClicked(const QModelIndex &index, int button);
  void updateHomePins();
  void updateHomeLower(const QStringList &runningTitles);
  bool searchAllClouds(const QString &term); // false: there is nothing to search
  void uploadToRemote(const QString &name, const QStringList &paths);
  // greeting, subtitle, storage bars and the activity bar; cheap, and only
  // asks rclone anything while Home is showing
  void updateHome();
  void fitHomeTitle();
  bool homeWaitsForClick();
  bool mHomeWaits = false;
  int homeActivityPage() const;
  void updateHomeActivity();
  void fitHomeRemotes();
  void mountFromHome();
  void mountRemote(const QString &name);
  bool mSyncingNav = false;
  void buildShell();
  int remoteTab(const QString &name) const;
  void openRemote(const QString &name, const QString &type, bool newTab = false);
  void closeRemote(const QString &name);
  void closeRemoteWidget(QWidget *w);
  bool eventFilter(QObject *o, QEvent *e) override;
  void syncNavToCurrentPage();
  void rebuildNavRemotes();
  void setJobsTabText(const QString &text);
  // keeps only the newest finished transfer cards, so an app left running
  // with schedules for weeks doesn't keep every card and its log in memory
  void trimFinishedCards();
};
