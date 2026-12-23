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

private:
  QUrl mUrl;
  QString mFileName;
  QLineEdit *mLink = nullptr;
  QLineEdit *mName = nullptr;
  QLabel *mProblem = nullptr;
  bool mNameTyped = false; // from then on it no longer follows the link

  void showProblem(const QString &text);
  void accept() override;
};
