#pragma once

#include "pch.h"
#include <mutex>

// Small previews of photos on a remote, for the Icons view and the details
// pane. A preview is made only when it is asked for (an item being drawn, a
// photo selected), only for photos up to kMaxBytes, at most two downloads at
// a time. The picture is decoded off the window's thread with a memory limit,
// only from a few well-known formats, and kept in a cache of this user's
// (memory and disk), keyed by path, size and date, so a changed photo gets a
// new preview.
class Thumbnails : public QObject {
  Q_OBJECT

public:
  static Thumbnails *instance();

  static constexpr qint64 kMaxBytes = 25ll * 1024 * 1024;
  // jpg, jpeg, png, gif, bmp, webp
  static bool canPreview(const QString &name);

  // The preview (at most 512 px), or a null image while it is being made or
  // when there is none. `request` false only looks.
  QImage get(const QString &spec, quint64 size, const QString &modified,
             bool request = true, bool urgent = false);

  // turns them off and on (the setting in the ⋯ menu)
  static bool enabled();
  static void setEnabled(bool on);

  // Decodes a picture the safe way: allowed formats only, memory-limited,
  // scaled to fit `maxSide`. Null when it is not such a picture.
  static QImage decode(const QByteArray &data, int maxSide);

  // trims the disk cache in the background (at start)
  static void trimDiskCache();

signals:
  // a preview for this "remote:path" is ready (or it failed: get() stays null)
  void ready(const QString &spec);
  void enabledChanged(bool on);

private:
  explicit Thumbnails(QObject *parent);
  ~Thumbnails() override;
  struct Job {
    QString key;
    QString spec;
    quint64 size;
  };
  struct Lifetime {
    std::mutex mutex;
    bool alive = true;
  };
  std::shared_ptr<Lifetime> mLifetime = std::make_shared<Lifetime>();
  QCache<QString, QImage> mMemory;
  QSet<QString> mFailed;  // no preview possible: not asked again
  QSet<QString> mWaiting; // queued or running
  QList<Job> mQueue;
  int mRunning = 0;
  void startNext();
  void finished(const Job &job, const QImage &image);
  void clearQueue();
  static QString keyFor(const QString &spec, quint64 size, const QString &modified);
  static QString diskPath(const QString &key);
};
