#pragma once

#include "elided_label.h"
#include "pch.h"

// One side of a mirror: its logo, "Google Drive", the folder, and a line about
// it. Used by the cards on the Mirror page and the New mirror window.
class MirrorPlaceBox : public QWidget {
  Q_OBJECT

public:
  // `twoLines`: the folder has the second line to itself (the window)
  explicit MirrorPlaceBox(bool twoLines = false, QWidget *parent = nullptr);
  // `type`: the remote's rclone type, "local" for this PC
  void setPlace(const QString &type, const QString &name, const QString &where);
  void setInfo(const QString &text) { mInfo->setText(text); }
  void addBadge(QLabel *badge) { layout()->addWidget(badge); }
  // "D:\Photos", "Backups/Photos", or "Everything" for a whole remote
  static QString folderText(const QString &remote, const QString &path);

private:
  QLabel *mIcon, *mName;
  ElidedLabel *mWhere, *mInfo;
};

// The round arrow between the sides: gold for both ways.
class MirrorArrow : public QLabel {
  Q_OBJECT

public:
  explicit MirrorArrow(bool both, QWidget *parent = nullptr);
  void setBoth(bool both);
  void setDown(bool down); // the sides are above each other

private:
  bool mBoth, mDown = false;
  void draw();
};
