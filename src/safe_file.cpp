#include "safe_file.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#ifdef Q_OS_WIN
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {
bool syncToDisk(const QFile &f) {
  const int fd = f.handle();
  if (fd < 0) {
    return false;
  }
#ifdef Q_OS_WIN
  const intptr_t osHandle = _get_osfhandle(fd);
  if (osHandle == -1) {
    return false;
  }
  return FlushFileBuffers(reinterpret_cast<HANDLE>(osHandle)) != 0;
#else
  return fsync(fd) == 0;
#endif
}
} // namespace

QString PendingSaveFile(const QString &path) { return path + ".saving"; }

bool WriteFileSafely(const QString &path, const QByteArray &data) {
  QFile f(path);
  if (!QFileInfo::exists(PendingSaveFile(path)) && f.open(QIODevice::ReadOnly) &&
      f.readAll() == data) {
    return true; // unchanged
  }
  f.close();
  QSaveFile pending(PendingSaveFile(path));
  if (!pending.open(QIODevice::WriteOnly) || pending.write(data) != data.size() ||
      !pending.commit()) {
    return false; // nothing changed
  }
  if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    const bool written = f.write(data) == data.size() && f.flush() && syncToDisk(f);
    f.close();
    if (written && f.error() == QFileDevice::NoError) {
      QFile::remove(PendingSaveFile(path));
    }
  }
  return true; // in the file, or at least complete beside it
}
