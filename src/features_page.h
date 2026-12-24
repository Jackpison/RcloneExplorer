#pragma once

#include "pch.h"

// The Features page: everything the app can do in one list, so that nobody has
// to find it in a menu first. A click on a row goes there. The page only knows
// the names; MainWindow does the rest (main_window_features.cpp).
class FeaturesPage : public QWidget {
  Q_OBJECT

public:
  enum Feature {
    WhatsNew, UserGuide, Shortcuts,
    SearchClouds, QuickLook, PlayVideos, Space, Pins,
    DragDrop, CloudToCloud, LinkToCloud, ShareLink,
    Mirror, Encryption, Compare, Duplicates,
    Schedules, Drive, SpeedLimit, StartAtLogin
  };
  Q_ENUM(Feature)

  // `missing`: what this system can't do; those rows are left out
  explicit FeaturesPage(const QList<Feature> &missing, QWidget *parent = nullptr);

signals:
  // `row` is the clicked row, for a menu to open at
  void chosen(FeaturesPage::Feature feature, QWidget *row);

protected:
  void resizeEvent(QResizeEvent *e) override;
  void showEvent(QShowEvent *e) override;

private:
  QScrollArea *mScroll = nullptr;
  QGridLayout *mGrid = nullptr;
  QList<QWidget *> mGroups;
  int mColumns = 0;

  QPushButton *button(Feature feature, const char *look, const QString &icon,
                      const QString &title, const QString &text,
                      const QString &key = QString(), bool isNew = false);
  void place();
};
