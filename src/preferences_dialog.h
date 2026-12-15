#pragma once

#include "pch.h"
#include "theme.h"
#include "ui_preferences_dialog.h"

class PreferencesDialog : public QDialog {
  Q_OBJECT

public:
  PreferencesDialog(QWidget *parent = nullptr);
  ~PreferencesDialog();

  QString getRclone() const;
  QString getRcloneConf() const;
  QString getStream() const;
  QString getMount() const;
  QString getDefaultDownloadDir() const;
  QString getDefaultUploadDir() const;
  QString getDefaultDownloadOptions() const;
  QString getDefaultUploadOptions() const;
  QString getDefaultRcloneOptions() const;
  QString getBandwidthLimit() const; // rclone --bwlimit, "" for none

  bool getCheckAppUpdates() const;

signals:
  // "Import from another copy…" in the "Saved tasks and mirrors" group
  void importRequested();

public:
  bool getCheckRcloneUpdates() const;

  bool getAlwaysShowInTray() const;
  bool getCloseToTray() const;
  bool getStartAtLogin() const;
  bool getNotifyFinishedTransfers() const;
  bool getPlaySounds() const;
  bool getKeepAwake() const;

  bool getShowFolderIcons() const;
  bool getShowFileIcons() const;
  bool getRowColors() const;
  bool getShowHidden() const;
  Theme::Mode getTheme() const;
  QString getIconSize() const;

  bool getUseProxy() const;
  QString getHttpProxy() const;
  QString getHttpsProxy() const;
  QString getNoProxy() const;

protected:
  void showEvent(QShowEvent *e) override;

private:
  bool mFitted = false;
  void fitScreen();
  Ui::PreferencesDialog ui;
  QLineEdit *mBandwidth = nullptr;
};
