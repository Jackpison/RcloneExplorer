#include "thumbnails.h"
#include "rclone_commands.h"
#include "utils.h"

namespace {
constexpr int kSide = 512;
constexpr int kParallel = 2;

QString cacheFolder() {
  const QString c = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
  return c.isEmpty() ? QString() : QDir(c).filePath("thumbnails");
}
} // namespace

Thumbnails *Thumbnails::instance() {
  static Thumbnails *t = new Thumbnails(qApp);
  return t;
}

Thumbnails::Thumbnails(QObject *parent) : QObject(parent) {
  mMemory.setMaxCost(96 * 1024 * 1024); // bytes of decoded pictures
  // pictures still being decoded report back to this object: let them finish
  // before it goes away with the app
  connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() {
    {
      std::lock_guard<std::mutex> lock(mLifetime->mutex);
      mLifetime->alive = false;
    }
    QThreadPool::globalInstance()->waitForDone(3000);
  });
}

Thumbnails::~Thumbnails() {
  std::lock_guard<std::mutex> lock(mLifetime->mutex);
  mLifetime->alive = false;
}

void Thumbnails::clearQueue() {
  for (const Job &j : std::as_const(mQueue)) {
    mWaiting.remove(j.key);
  }
  mQueue.clear();
}

bool Thumbnails::canPreview(const QString &name) {
  static const QSet<QString> exts = {"jpg", "jpeg", "png", "gif", "bmp", "webp"};
  return exts.contains(QFileInfo(name).suffix().toLower());
}

// Asked for every picture that is drawn, so the settings file is read once.
static bool &enabledNow() {
  static bool on = GetSettings()->value("Settings/photoPreviews", true).toBool();
  return on;
}

bool Thumbnails::enabled() { return enabledNow(); }

void Thumbnails::setEnabled(bool on) {
  enabledNow() = on;
  GetSettings()->setValue("Settings/photoPreviews", on);
  if (!on) {
    instance()->clearQueue();
  }
  emit instance()->enabledChanged(on);
}

QString Thumbnails::keyFor(const QString &spec, quint64 size, const QString &modified) {
  return spec + '\n' + QString::number(size) + '\n' + modified;
}

QString Thumbnails::diskPath(const QString &key) {
  const QString folder = cacheFolder();
  if (folder.isEmpty()) {
    return QString();
  }
  return QDir(folder).filePath(QString::fromLatin1(
             QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex()) +
                               ".jpg");
}

QImage Thumbnails::decode(const QByteArray &data, int maxSide) {
  QBuffer buffer;
  buffer.setData(data);
  if (!buffer.open(QIODevice::ReadOnly)) {
    return QImage();
  }
  QImageReader reader(&buffer);
  reader.setDecideFormatFromContent(true);
  static const QSet<QByteArray> allowed = {"jpeg", "jpg", "png", "gif", "bmp", "webp"};
  if (!allowed.contains(reader.format().toLower())) {
    return QImage(); // not a picture of a kind we preview (or disguised)
  }
  reader.setAutoTransform(true); // turned the way the camera says
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  reader.setAllocationLimit(256); // MB: a tiny file claiming a huge picture
#endif
  const QSize full = reader.size();
  if (!full.isValid() || full.width() <= 0 || full.height() <= 0 ||
      qint64(full.width()) * full.height() > 150ll * 1000 * 1000) {
    return QImage();
  }
  if (full.width() > maxSide || full.height() > maxSide) {
    reader.setScaledSize(full.scaled(maxSide, maxSide, Qt::KeepAspectRatio));
  }
  QImage img = reader.read();
  if (img.isNull()) {
    return QImage();
  }
  if (img.width() > maxSide || img.height() > maxSide) { // formats that ignore scaledSize
    img = img.scaled(maxSide, maxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
  }
  return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QImage Thumbnails::get(const QString &spec, quint64 size, const QString &modified,
                       bool request, bool urgent) {
  if (!enabled() || size == 0 || size > quint64(kMaxBytes)) {
    return QImage();
  }
  const QString key = keyFor(spec, size, modified);
  if (QImage *img = mMemory.object(key)) {
    return *img;
  }
  if (!request || mFailed.contains(key)) {
    return QImage();
  }
  if (mWaiting.contains(key)) {
    if (urgent) { // the details pane wants it now: to the front of the queue
      for (int i = 0; i < mQueue.size(); ++i) {
        if (mQueue[i].key == key) {
          mQueue.move(i, 0);
          break;
        }
      }
    }
    return QImage();
  }
  mWaiting.insert(key);
  const Job job{key, spec, size};
  if (urgent) {
    mQueue.prepend(job);
  } else {
    mQueue.append(job);
  }
  // only the most recent wishes matter (scrolled past items wait forever)
  while (mQueue.size() > 200) {
    mWaiting.remove(mQueue.takeLast().key);
  }
  QTimer::singleShot(0, this, &Thumbnails::startNext);
  return QImage();
}

void Thumbnails::startNext() {
  if (!enabled()) {
    clearQueue();
    return;
  }
  while (mRunning < kParallel && !mQueue.isEmpty()) {
    const Job job = mQueue.takeFirst();
    ++mRunning;
    const QString disk = diskPath(job.key);
    const auto lifetime = mLifetime;
    // first the disk cache, read and decoded off the window's thread
    QThreadPool::globalInstance()->start([this, lifetime, job, disk]() {
      QImage img;
      if (!disk.isEmpty()) {
        QFile f(disk);
        if (f.open(QIODevice::ReadOnly) && f.size() < 4 * 1024 * 1024) {
          img = decode(f.readAll(), kSide);
        }
      }
      std::lock_guard<std::mutex> lock(lifetime->mutex);
      if (!lifetime->alive) {
        return;
      }
      QMetaObject::invokeMethod(this, [this, lifetime, job, img]() {
        if (!lifetime->alive) {
          return;
        }
        if (!img.isNull()) {
          finished(job, img);
          return;
        }
        // not cached: download it (rclone cat), never more than kMaxBytes
        auto *p = new QProcess(this);
        UseRclonePassword(p);
        auto data = std::make_shared<QByteArray>();
        QObject::connect(p, &QProcess::readyReadStandardOutput, p, [p, data]() {
          data->append(p->readAllStandardOutput());
          if (data->size() > kMaxBytes) {
            p->kill(); // bigger than it said
          }
        });
        QObject::connect(p, &QProcess::finished, this, [this, lifetime, p, job, data](int code, QProcess::ExitStatus st) {
          p->deleteLater();
          if (code != 0 || st != QProcess::NormalExit || data->size() > kMaxBytes) {
            finished(job, QImage());
            return;
          }
          const QByteArray bytes = *data;
          const QString disk = diskPath(job.key);
          QThreadPool::globalInstance()->start([this, lifetime, job, bytes, disk]() {
            const QImage img = decode(bytes, kSide);
            const QString folder = QFileInfo(disk).path();
            if (!img.isNull() && !disk.isEmpty() && QDir().mkpath(folder)) {
              // previews of private photos: only this user may look inside
              QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                                QFileDevice::ExeOwner);
              QSaveFile out(disk);
              if (out.open(QIODevice::WriteOnly) && img.save(&out, "JPG", 85)) {
                out.commit();
              }
            }
            std::lock_guard<std::mutex> lock(lifetime->mutex);
            if (!lifetime->alive) {
              return;
            }
            QMetaObject::invokeMethod(this, [this, lifetime, job, img]() {
              if (lifetime->alive) {
                finished(job, img);
              }
            }, Qt::QueuedConnection);
          });
        });
        QObject::connect(p, &QProcess::errorOccurred, this, [this, p, job](QProcess::ProcessError e) {
          if (e == QProcess::FailedToStart) {
            p->deleteLater();
            finished(job, QImage());
          }
        });
        p->setProcessChannelMode(QProcess::SeparateChannels);
        p->setStandardErrorFile(QProcess::nullDevice());
        p->start(GetRclone(), GetRcloneConf() + GetDriveSharedWithMe() +
                                  RcloneCommands::cat(job.spec, {"--ask-password=false"}),
                 QIODevice::ReadOnly);
      }, Qt::QueuedConnection);
    });
  }
}

void Thumbnails::finished(const Job &job, const QImage &image) {
  --mRunning;
  mWaiting.remove(job.key);
  if (image.isNull()) {
    mFailed.insert(job.key);
  } else {
    mMemory.insert(job.key, new QImage(image), int(image.sizeInBytes()));
  }
  emit ready(job.spec);
  startNext();
}

void Thumbnails::trimDiskCache() {
  const QString folder = cacheFolder();
  if (folder.isEmpty() || !QDir(folder).exists()) {
    return;
  }
  QThreadPool::globalInstance()->start([folder]() {
    QFileInfoList files = QDir(folder).entryInfoList({"*.jpg"}, QDir::Files, QDir::Time | QDir::Reversed);
    qint64 total = 0;
    for (const QFileInfo &f : files) {
      total += f.size();
    }
    // oldest first, until it is well under the limit
    for (const QFileInfo &f : files) {
      if (total <= 150ll * 1024 * 1024) {
        break;
      }
      total -= f.size();
      QFile::remove(f.absoluteFilePath());
    }
  });
}
