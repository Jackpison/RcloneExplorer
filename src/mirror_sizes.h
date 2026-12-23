#pragma once

#include "pch.h"

// How big the folders of the mirrors are, for the cards of the Mirror page.
// Counting makes rclone read a whole folder tree, which is slow and busy work
// on a large cloud. So a count is remembered, also after a restart, and done
// again only when a sync changed something, when it is over an hour old at the
// start of the app (the old one is shown meanwhile), or when asked for.
class MirrorSizes : public QObject {
  Q_OBJECT

public:
  struct Size {
    enum State { Loading, Ready, Missing, Failed } state = Loading;
    qint64 files = 0, bytes = 0;
  };

  explicit MirrorSizes(QObject *parent) : QObject(parent) {}

  // What is known of the folder; starts counting when nothing is, or it is old.
  Size want(const QString &folder, const QStringList &filters);
  // The folder has changed.
  void forget(const QString &folder);
  void forgetAll();
  // Not while a sync works on the same folders.
  void pause(bool on);

  static QString text(const Size &s);

signals:
  void changed();

private:
  static QString keyOf(const QString &folder, const QStringList &filters);
  void pump();

  struct Job {
    QString key;
    QStringList args;
  };
  QHash<QString, Size> mSizes; // key: "remote:path|<filter options>"
  QList<Job> mQueue;
  QSet<QString> mCounting;
  QSet<QString> mAgain; // changed while it was being counted
  bool mPaused = false;
};
