#pragma once

#include "pch.h"
#include "rclone_commands.h"
#include "theme.h"

// The Settings window: a sidebar of pages (General, Appearance, Transfers,
// Drives, Notifications, Updates, Network, Tasks & mirrors, Advanced) with a
// search box. Nothing is saved until OK; MainWindow reads the getters below
// and stores them.
class PreferencesDialog : public QDialog {
  Q_OBJECT

public:
  PreferencesDialog(QWidget *parent = nullptr);
  ~PreferencesDialog();

  QString getRclone() const;
  QString getRcloneConf() const;
  QString getStream() const;
  QString getMount() const; // the Settings/mount field: Drives page + Advanced
  QString getDefaultDownloadDir() const;
  QString getDefaultUploadDir() const;
  QString getDefaultDownloadOptions() const;
  QString getDefaultUploadOptions() const;
  QString getDefaultRcloneOptions() const;
  QString getBandwidthLimit() const; // rclone --bwlimit, "" for none
  RcloneCommands::TransferDefaults getTransferDefaults() const;
  QString getMountCacheMode() const; // pre-selected in the mount window
  bool getMountReadOnly() const;     // pre-selected in the mount window

  bool getCheckAppUpdates() const;
  bool getCheckRcloneUpdates() const;

  bool getAlwaysShowInTray() const;
  bool getCloseToTray() const;
  bool getStartAtLogin() const;
  bool getRunMissedSchedules() const;
  bool getNotifyFinishedTransfers() const;
  bool getPlaySounds() const;
  bool getKeepAwake() const;

  bool getShowFolderIcons() const;
  bool getShowFileIcons() const;
  bool getRowColors() const;
  QString getFileIconStyle() const;
  bool getShowHidden() const;
  bool getHomeGetStarted() const;
  bool getPhotoPreviews() const;
  Theme::Mode getTheme() const;
  QString getIconSize() const;

  bool getUseProxy() const;
  QString getHttpProxy() const;
  QString getHttpsProxy() const;
  QString getNoProxy() const;

  // Opens the window at one setting, for a link elsewhere in the app.
  enum Setting { NoSetting, SpeedLimit, StartAtLogin };
  void showSetting(Setting setting);

signals:
  // "Import from another copy…" on the Tasks & mirrors page
  void importRequested();

protected:
  void showEvent(QShowEvent *e) override;

private:
  struct Entry { // one setting, for the search box
    int page;
    QString title;
    QString text; // what search looks in: title, description, keywords
    QWidget *row;
  };

  QWidget *addPage(const QString &id, const QString &icon, const QString &title,
                   const QString &subtitle);
  QWidget *section(QWidget *page, const QString &heading = QString());
  QWidget *row(QWidget *card, const QString &icon, const QString &title,
               const QString &description, QWidget *control,
               const QString &keywords = QString(), bool wideControl = false);
  QAbstractButton *toggleRow(QWidget *card, const QString &icon, const QString &title,
                             const QString &description, bool on,
                             const QString &keywords = QString());
  QLineEdit *pathRow(QWidget *card, const QString &icon, const QString &title,
                     const QString &description, const QString &value,
                     bool folder, const QString &keywords = QString());

  void buildGeneral();
  void buildAppearance();
  void buildTransfers();
  void buildDrives();
  void buildNotifications();
  void buildUpdates();
  void buildNetwork();
  void buildTasks();
  void buildAdvanced();

  void search(const QString &text);
  void showEntry(const Entry &e);
  void speedFromControls();
  void speedFromText();
  void fitScreen();

  QListWidget *mNav = nullptr;
  QStackedWidget *mPages = nullptr;
  QWidget *mResults = nullptr;     // search results page
  QVBoxLayout *mResultList = nullptr;
  QLabel *mResultCount = nullptr;
  QLineEdit *mSearch = nullptr;
  QDialogButtonBox *mButtons = nullptr;
  QStringList mPageIds;
  QList<QScrollArea *> mScrolls;
  QList<Entry> mEntries;
  bool mFitted = false;
  bool mSyncingSpeed = false;

  // General
  QAbstractButton *mStartAtLogin = nullptr, *mAlwaysTray = nullptr,
                  *mCloseToTray = nullptr, *mKeepAwake = nullptr, *mRunMissed = nullptr;
  QLineEdit *mDownloadDir = nullptr, *mUploadDir = nullptr, *mStream = nullptr;
  // Appearance
  QButtonGroup *mTheme = nullptr, *mIconStyle = nullptr;
  QAbstractButton *mFileIcons = nullptr, *mFolderIcons = nullptr,
                  *mRowColors = nullptr, *mHidden = nullptr, *mPhotos = nullptr,
                  *mHomeGetStarted = nullptr;
  QString mIconSize;
  // Transfers
  QSpinBox *mTransfers = nullptr, *mRetries = nullptr;
  QAbstractButton *mLimit = nullptr, *mHours = nullptr, *mChecksum = nullptr;
  QDoubleSpinBox *mSpeed = nullptr;
  QTimeEdit *mFrom = nullptr, *mTo = nullptr;
  QWidget *mSpeedRow = nullptr, *mHoursRow = nullptr;
  QLabel *mSpeedCustom = nullptr;
  QComboBox *mExisting = nullptr;
  // Drives
  QComboBox *mCache = nullptr;
  QAbstractButton *mReadOnly = nullptr;
  QSpinBox *mCacheSize = nullptr;
  QLineEdit *mCacheDir = nullptr;
  QString mMountExtraText;
  // Notifications
  QAbstractButton *mNotify = nullptr, *mSounds = nullptr;
  // Updates
  QAbstractButton *mAppUpdates = nullptr, *mRcloneUpdates = nullptr;
  // Network
  QAbstractButton *mUseProxy = nullptr;
  QLineEdit *mHttp = nullptr, *mHttps = nullptr, *mNoProxy = nullptr;
  // Advanced
  QLineEdit *mRclone = nullptr, *mRcloneConf = nullptr, *mAllOptions = nullptr,
            *mUploadOptions = nullptr, *mDownloadOptions = nullptr,
            *mMountExtra = nullptr, *mBandwidth = nullptr;
  QLabel *mBandwidthError = nullptr;
};
