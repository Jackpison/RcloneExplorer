#pragma once

#include "pch.h"

// "Download from a link": a web link and the name the file gets in a folder of
// a remote. Only asks; the caller runs rclone (see link_download.h).
class LinkDialog : public QDialog {
  Q_OBJECT

public:
  // `where` is the folder as people read it ("Google Drive › Photos").
  explicit LinkDialog(const QString &where, QWidget *parent = nullptr);

  QUrl url() const { return mUrl; }
  QString name() const { return mFileName; } // "" for the website's own

  // The same link again, after the website gave no name for the file.
  void askForName(const QUrl &url);

private:
  QUrl mUrl;
  QString mFileName;
  QLineEdit *mLink = nullptr;
  QLineEdit *mName = nullptr;
  QLabel *mProblem = nullptr;
  bool mNameTyped = false; // from then on it no longer follows the link
  bool mNeedsName = false;

  void showProblem(const QString &text);
  void accept() override;
};
