#include "open_file.h"

namespace OpenLocally {

namespace {
QString baseFolder() {
  const QString temp = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
  return temp.isEmpty() ? QString() : QDir(temp).filePath("RcloneExplorer-open");
}
} // namespace

namespace {
bool riskyExtension(const QString &nameIn) {
  QString name = nameIn;
  while (!name.isEmpty() && (name.endsWith('.') || name.endsWith(' '))) {
    name.chop(1);
  }
  const int dot = name.lastIndexOf('.');
  const QString ext = dot < 0 ? QString() : name.mid(dot + 1).toLower();
  static const QSet<QString> risky = {
      // Windows programs, installers, scripts and shortcuts
      "exe", "msi", "msix", "msixbundle", "appx", "appxbundle", "com", "scr", "pif",
      "bat", "cmd", "ps1", "psm1", "psd1", "vbs", "vbe", "js", "jse", "wsf", "wsh",
      "hta", "cpl", "msc", "lnk", "url", "reg", "inf", "scf", "chm", "application",
      "gadget", "jar", "appref-ms", "settingcontent-ms", "library-ms", "diagcab",
      // Linux and macOS
      "sh", "bash", "zsh", "csh", "ksh", "run", "bin", "desktop", "appimage",
      "command", "app", "pkg", "dmg", "deb", "rpm", "apk", "flatpakref",
      // scripts an interpreter would run
      "py", "pyw", "pl", "rb", "php", "lua", "tcl"};
  return risky.contains(ext);
}
} // namespace

bool isRisky(const QString &name) {
  // also as it would be saved: shortening a long name could end it in ".exe"
  return riskyExtension(name) || riskyExtension(safeName(name));
}

QString safeName(const QString &name) {
  QString out;
  out.reserve(name.size());
  for (const QChar c : name) {
    if (c.unicode() < 32 || QStringLiteral("<>:\"/\\|?*").contains(c)) {
      out += '_';
    } else {
      out += c;
    }
  }
  while (!out.isEmpty() && (out.endsWith('.') || out.endsWith(' '))) {
    out.chop(1); // Windows drops these, which would change the name
  }
  out = out.trimmed();
  if (out.isEmpty() || out == "." || out == "..") {
    out = QStringLiteral("file");
  }
  if (out.size() > 150) {
    // keep the extension: it decides which app opens the file
    const int dot = out.lastIndexOf('.');
    const QString ext = dot > 0 && out.size() - dot <= 12 ? out.mid(dot) : QString();
    out = out.left(150 - ext.size()) + ext;
  }
  return out;
}

QString temporaryPathFor(const QString &name) {
  const QString base = baseFolder();
  if (base.isEmpty() || !QDir().mkpath(base)) {
    return QString();
  }
  QTemporaryDir dir(QDir(base).filePath("XXXXXX"));
  if (!dir.isValid()) {
    return QString();
  }
  dir.setAutoRemove(false); // the app that opens it needs it after we return
  // only this user may look inside
  QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                        QFileDevice::ExeOwner);
  return QDir(dir.path()).filePath(safeName(name));
}

void cleanUpOldFiles() {
  const QString base = baseFolder();
  if (base.isEmpty() || !QDir(base).exists()) {
    return;
  }
  QThreadPool::globalInstance()->start([base]() {
    const QDateTime limit = QDateTime::currentDateTime().addDays(-1);
    const auto entries = QDir(base).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden);
    for (const QFileInfo &fi : entries) {
      // a symbolic link here is not ours: never follow it
      if (!fi.isSymLink() && fi.lastModified() < limit) {
        QDir(fi.absoluteFilePath()).removeRecursively();
      }
    }
  });
}

QString copyName(const QString &name, bool isFolder, const QSet<QString> &takenLower) {
  QString stem = name;
  QString ext;
  if (!isFolder) {
    const int dot = name.lastIndexOf('.');
    if (dot > 0) { // ".bashrc" has no extension
      stem = name.left(dot);
      ext = name.mid(dot);
    }
  }
  for (int n = 1; n < 10000; ++n) {
    const QString candidate = stem + (n == 1 ? QStringLiteral(" (copy)")
                                             : QStringLiteral(" (copy %1)").arg(n)) + ext;
    if (!takenLower.contains(candidate.toLower())) {
      return candidate;
    }
  }
  return stem + " (copy " + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8) + ")" + ext;
}

} // namespace OpenLocally
