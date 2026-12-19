#pragma once

#include "pch.h"

class RcloneRc;

// "Set up encryption…": makes an rclone crypt remote on a folder of a remote,
// so files sent through it are stored encrypted. The password goes to rclone
// through its private local helper (never a command line or a log) and is
// kept only in rclone.conf, obscured the way rclone keeps every password.
class EncryptionDialog : public QDialog {
  Q_OBJECT

public:
  EncryptionDialog(const QString &remote, const QStringList &existing, QWidget *parent = nullptr);

  QString cryptName() const { return mMade; }

public slots:
  void reject() override;

private:
  QString mRemote;
  QStringList mExisting;
  QString mMade;
  RcloneRc *mRc = nullptr;
  bool mWaiting = false;

  QLineEdit *mFolder = nullptr;
  QLineEdit *mName = nullptr;
  QLineEdit *mPassword = nullptr;
  QLineEdit *mRepeat = nullptr;
  QCheckBox *mHideNames = nullptr;
  QCheckBox *mUnderstood = nullptr;
  QLabel *mProblem = nullptr;
  QPushButton *mCreate = nullptr;

  QString check() const;
  void refresh();
  void create();
  void send();
  void make();
  void setFieldsEnabled(bool on);
  void showProblem(const QString &text);
};
