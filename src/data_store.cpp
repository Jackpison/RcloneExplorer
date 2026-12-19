#include "data_store.h"
#include "safe_file.h"
#include "utils.h"

namespace DataStore {

namespace {

const QStringList kFiles = {"tasks.bin", "mirrors.json"};
const QStringList kExes = {"Rclone Explorer.exe", "RcloneExplorer.exe", "RcloneBrowser.exe",
                           "rclone-browser.exe"};

QDateTime newestData(const QString &dir) {
  QDateTime newest;
  for (const QString &f : kFiles) {
    for (const QString &p : {QDir(dir).filePath(f), PendingSaveFile(QDir(dir).filePath(f))}) {
      const QFileInfo fi(p);
      if (fi.isFile() && fi.size() > 0 && fi.lastModified() > newest) {
        newest = fi.lastModified();
      }
    }
  }
  return newest;
}

} // namespace

QString folder() {
  QDir dir;
  if (IsPortableMode()) {
#ifdef Q_OS_WIN
    dir = QDir(qApp->applicationDirPath());
#else
    dir = QDir(qEnvironmentVariable("XDG_CONFIG_HOME") + "/rclone-browser");
#endif
  } else {
    dir = QDir(installedFolder());
  }
  if (!dir.exists()) {
    dir.mkpath(".");
  }
  return dir.absolutePath();
}

QString installedFolder() {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
      .absolutePath();
}

bool hasData(const QString &dir) { return newestData(dir).isValid(); }

QString resolve(const QString &picked) {
  const QDir d(picked);
  if (hasData(d.absolutePath())) {
    return d.absolutePath();
  }
  const QString inner = d.filePath("rclone-browser");
  if (hasData(inner)) {
    return QDir(inner).absolutePath();
  }
  return d.absolutePath();
}

bool sameFolder(const QString &a, const QString &b) {
  const QString ca = QFileInfo(a).canonicalFilePath();
  const QString cb = QFileInfo(b).canonicalFilePath();
  if (!ca.isEmpty() && !cb.isEmpty()) {
    return ca == cb;
  }
  return QDir::cleanPath(QDir(a).absolutePath()) == QDir::cleanPath(QDir(b).absolutePath());
}

std::unique_ptr<QSettings> settingsOf(const QString &dir) {
  if (sameFolder(dir, installedFolder())) {
    return std::make_unique<QSettings>(); // the installed copy's usual settings
  }
  QStringList candidates;
  for (const QString &exe : kExes) {
    candidates << QDir(dir).filePath(QFileInfo(exe).completeBaseName() + ".ini");
  }
  candidates << QDir(dir).filePath("rclone-browser.ini"); // portable AppImage
  for (const QString &ini : candidates) {
    const QFileInfo fi(ini);
    if (fi.isFile() && fi.size() < 4 * 1024 * 1024) {
      return std::make_unique<QSettings>(ini, QSettings::IniFormat);
    }
  }
  return nullptr;
}

SearchContext captureSearchContext() {
  SearchContext ctx;
  ctx.mine = folder();
  ctx.portable = IsPortableMode();
  ctx.installed = installedFolder();
  ctx.appDir = qApp->applicationDirPath();
  ctx.appImage = qEnvironmentVariable("APPIMAGE");
  return ctx;
}

QStringList otherCopies(const SearchContext &ctx) {
  QList<QPair<QDateTime, QString>> found;
  auto consider = [&](const QString &dir) {
    if (sameFolder(dir, ctx.mine)) {
      return;
    }
    const QDateTime when = newestData(dir);
    if (when.isValid()) {
      found.append({when, QDir(dir).absolutePath()});
    }
  };
  if (ctx.portable) {
    consider(ctx.installed);
  }
  // portable copies unpacked next to this one (each update in its own folder)
#ifdef Q_OS_WIN
  QDir parent(ctx.appDir);
  if (ctx.portable && parent.cdUp()) {
    const QStringList dirs = parent.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &name : dirs.mid(0, 300)) {
      const QDir d(parent.filePath(name));
      bool isCopy = false;
      for (const QString &exe : kExes) {
        isCopy = isCopy || QFileInfo(d.filePath(exe)).isFile();
      }
      if (isCopy) {
        consider(d.absolutePath());
      }
    }
  }
#else
  if (ctx.portable && !ctx.appImage.isEmpty()) {
    const QDir parent = QFileInfo(ctx.appImage).dir();
    const QStringList dirs =
        parent.entryList({"*.config"}, QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &name : dirs.mid(0, 300)) {
      consider(parent.filePath(name + "/rclone-browser"));
    }
  }
#endif
  std::sort(found.begin(), found.end(),
            [](const auto &a, const auto &b) { return a.first > b.first; });
  QStringList out;
  for (const auto &f : found) {
    if (!out.contains(f.second)) {
      out << f.second;
    }
  }
  return out;
}

QStringList otherCopies() { return otherCopies(captureSearchContext()); }

QByteArray readDataFile(const QString &path) {
  for (const QString &p : {PendingSaveFile(path), path}) {
    QFile f(p);
    if (!f.open(QIODevice::ReadOnly)) {
      continue;
    }
    constexpr qint64 kLimit = 32 * 1024 * 1024;
    const QByteArray data = f.read(kLimit + 1);
    if (data.size() > kLimit) {
      continue;
    }
    if (!data.isEmpty()) {
      return data;
    }
  }
  return {};
}

} // namespace DataStore
