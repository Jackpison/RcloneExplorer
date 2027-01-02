#include "open_file.h"

#ifdef Q_OS_WIN
#include <windows.h>
#elif defined(Q_OS_MACOS)
#include <sys/xattr.h>
#endif

namespace OpenLocally {

namespace {
QString baseFolder() {
#ifdef Q_OS_WIN
  // the user's own temporary folder
  const QString temp = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
#else
  // /tmp is shared by every user of the computer: the user's cache instead
  const QString temp = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
#endif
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
      "command", "app", "pkg", "mpkg", "dmg", "scpt", "applescript", "scptd", "workflow",
      "terminal", "tool", "mobileconfig", "prefpane", "inetloc", "fileloc", "webloc",
      "deb", "rpm", "apk", "flatpakref",
      // scripts an interpreter would run
      "py", "pyw", "pl", "rb", "php", "lua", "tcl",
      // more that Windows runs or hands to a program that runs them
      "jnlp", "msp", "mst", "sct", "wsc", "ws", "shb", "shs", "xll", "iqy", "slk",
      "ppkg", "search-ms", "searchconnector-ms", "xbap", "vb", "mde", "ade", "adp",
      "ins", "isp", "mof", "msh", "msh1", "msh2", "mshxml", "msh1xml", "msh2xml",
      "ps1xml", "ps2", "ps2xml", "psc1", "psc2", "vsmacros", "vsw", "website"};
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
  QFile::setPermissions(base, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                  QFileDevice::ExeOwner);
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

void markAsDownloaded(const QString &path) {
#ifdef Q_OS_WIN
  // The "Mark of the Web": Windows, Office and other apps then treat the
  // file as one from the internet (Protected View, no macros without asking),
  // as they would after a browser download.
  const QString stream = QDir::toNativeSeparators(path) + ":Zone.Identifier";
  HANDLE h = CreateFileW(reinterpret_cast<LPCWSTR>(stream.utf16()), GENERIC_WRITE, 0,
                         nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h != INVALID_HANDLE_VALUE) {
    const char text[] = "[ZoneTransfer]\r\nZoneId=3\r\n";
    DWORD written = 0;
    WriteFile(h, text, DWORD(sizeof(text) - 1), &written, nullptr);
    CloseHandle(h);
  }
#elif defined(Q_OS_MACOS)
  // the same for macOS: Gatekeeper then checks a program or document as it
  // would after a browser download
  const QByteArray value =
      "0081;" + QByteArray::number(QDateTime::currentSecsSinceEpoch(), 16) + ";Rclone Explorer;";
  setxattr(QFile::encodeName(path).constData(), "com.apple.quarantine", value.constData(),
           size_t(value.size()), 0, 0);
#else
  Q_UNUSED(path);
#endif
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

QStringList clashes(const QStringList &names, const QStringList &there) {
  QSet<QString> taken;
  for (const QString &n : there) {
    taken.insert(n.toLower());
  }
  QStringList found;
  for (const QString &n : names) {
    const QString lower = n.toLower();
    if (taken.contains(lower)) {
      found << n;
    }
    taken.insert(lower);
  }
  return found;
}

} // namespace OpenLocally
