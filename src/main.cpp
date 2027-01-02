#include "app_update.h"
#include <cstdio>
#include "main_window.h"
#include "autostart.h"
#include "plurals.h"
#include "open_file.h"
#include "thumbnails.h"
#include "stop_rclone.h"
#include "theme.h"
#include "utils.h"
#include "vault_guard.h"

int main(int argc, char *argv[]) {
  if (StopRcloneHelper(argc, argv)) {
    return 0;
  }

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
  // Qt 6 always enables per-monitor high-DPI scaling.
  static const char ENV_VAR_QT_DEVICE_PIXEL_RATIO[] = "QT_DEVICE_PIXEL_RATIO";
  if (!qEnvironmentVariableIsSet(ENV_VAR_QT_DEVICE_PIXEL_RATIO) &&
      !qEnvironmentVariableIsSet("QT_AUTO_SCREEN_SCALE_FACTOR") &&
      !qEnvironmentVariableIsSet("QT_SCALE_FACTOR") &&
      !qEnvironmentVariableIsSet("QT_SCREEN_SCALE_FACTORS")) {
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
  }
#endif

#if defined(Q_OS_LINUX)
  // The desktop portal gives the GNOME or KDE file dialogs (the only way to
  // reach files from inside a Flatpak) and tells Qt whether the system is
  // light or dark, which the "System" theme follows. Without a running portal
  // Qt quietly uses its own dialogs. A theme the user chose is kept.
  if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORMTHEME")) {
    qputenv("QT_QPA_PLATFORMTHEME", "xdgdesktopportal");
  }
#endif

#if defined(Q_OS_MACOS)
  // Text sizes are given in points of 1/96 inch steps, as on Windows and most
  // Linux desktops. macOS counts 72 to the inch, which would make all text a
  // quarter smaller than the layout expects.
  if (!qEnvironmentVariableIsSet("QT_FONT_DPI")) {
    qputenv("QT_FONT_DPI", "96");
  }
  // For the text only: Qt would also enlarge every window by a third, and tell
  // VoiceOver the wrong places. (Retina screens are not affected by this.)
  qputenv("QT_ENABLE_HIGHDPI_SCALING", "0");
#endif

  // The app reads rclone's log to show progress: settings from a power user's
  // own scripts that hide or reshape it would make every transfer look empty.
  for (const char *name : {"RCLONE_LOG_LEVEL", "RCLONE_QUIET", "RCLONE_LOG_FORMAT",
                           "RCLONE_USE_JSON_LOG", "RCLONE_LOG_FILE"}) {
    qunsetenv(name);
  }

  QApplication app(argc, argv);
  // English plurals: tr("%n file(s)", nullptr, n) reads "1 file" / "2 files"
  // (without a translator Qt would show "file(s)")
  static EnglishPlurals plurals;
  app.installTranslator(&plurals);

  //  app.setApplicationDisplayName("Rclone Explorer");
  app.setApplicationName("rclone-browser");
  app.setOrganizationName("rclone-browser");
  // Settings keep their old internal name ("rclone-browser") on purpose, so
  // everyone's settings carry over from Rclone Browser. Only the visible name
  // changed.
  // the window's app id under Wayland: the name of the installed desktop file
  app.setDesktopFileName(IsFlatpak() ? qEnvironmentVariable("FLATPAK_ID")
                                     : QStringLiteral("rclone-explorer"));
  MigrateLegacyPortableIni();
  app.setWindowIcon(QIcon(":/icons/icon.png"));

  // Build check used by CI: verifies that the deployed folder layout works
  // (platform plugin found via qt.conf, SVG/ICO image formats, TLS backend
  // for the updater) and exits without opening a window.
  if (app.arguments().contains(QStringLiteral("--selftest"))) {
    const auto formats = QImageReader::supportedImageFormats();
    const bool images = formats.contains("svg") && formats.contains("ico");
    const bool tls = !QSslSocket::availableBackends().isEmpty() &&
                     QSslSocket::supportsSsl();
    const bool platform = !QGuiApplication::platformName().isEmpty();
    std::fprintf(stdout, "platform=%s images=%d tls=%d plugins=%s\n",
                 qPrintable(QGuiApplication::platformName()), images, tls,
                 qPrintable(QCoreApplication::libraryPaths().join(';')));
    std::fflush(stdout);
    QString fontReport;
    const bool fonts = Theme::selfTestFonts(&fontReport);
    std::fprintf(stdout, "%s\n", qPrintable(fontReport));
    std::fflush(stdout);
    return (platform && images && tls && fonts) ? 0 : 1;
  }

// initialize SSL libraries
// see: https://github.com/linuxdeploy/linuxdeploy-plugin-qt/issues/57
#if defined(Q_OS_LINUX)
  QString currentDir = QDir::currentPath();
  QDir::setCurrent(QCoreApplication::applicationDirPath());
  QSslSocket::supportsSsl();
  QDir::setCurrent(currentDir);
#endif

  // enforce one instance of Rclone Explorer per user
  // The folder the app must be able to write to: a portable copy's own
  // folder, otherwise the temp folder.
  QString tmpDir;
  QString portableFolder; // shown to the user
  QString portableSwitch; // what turns portable mode on
  if (IsPortableMode()) {
#ifdef Q_OS_WIN
    const QFileInfo exe(qApp->applicationFilePath());
    tmpDir = exe.absolutePath();
    portableFolder = tmpDir;
    portableSwitch = QObject::tr("Or remove the file %1.ini from that folder").arg(exe.baseName());
#else
    const QString config = qEnvironmentVariable("XDG_CONFIG_HOME"); // "<AppImage>.config"
    tmpDir = config + "/rclone-browser";
    QDir().mkpath(tmpDir);
    portableFolder = config;
    portableSwitch = QObject::tr("Or remove that folder");
#endif
  } else {
    tmpDir = QDir::tempPath();
  }

  // isWritable() is unreliable on Windows: try to create a file instead
  QTemporaryFile tempfile(tmpDir + "/rclone-browserXXXXXX.test");
  if (tempfile.open()) {
    tempfile.close();
    tempfile.remove();
  } else {
    QMessageBox msgBox;
    msgBox.setWindowTitle("Rclone Explorer");
    msgBox.setIcon(QMessageBox::Warning);
    msgBox.setTextFormat(Qt::PlainText);
    if (IsPortableMode()) {
      msgBox.setText(QObject::tr("You need write access to this folder:\n\n%1\n\n%2 "
                                 "to turn portable mode off.")
                         .arg(QDir::toNativeSeparators(portableFolder), portableSwitch));
    } else {
      msgBox.setText(QObject::tr("You need write access to this folder:\n\n%1")
                         .arg(QDir::toNativeSeparators(tmpDir)));
    }
    msgBox.exec();
#ifdef Q_OS_WIN
    return static_cast<int>(0x80004004); // exit immediately if folder not writable
#else
    return 1;
#endif
  }


  // not most elegant as fixed name but in reality not big deal
  // The single-instance lock lives in the temp folder (not next to the exe,
  // where it cluttered the portable folder). Its name includes a hash of where
  // the settings are: portable copies, which have their own, can run side by
  // side, but two installed copies would run the same schedules twice.
  Q_UNUSED(tmpDir);
  // An AppImage runs from a new temporary folder on every start, so it is
  // known by the .AppImage file instead.
  const QString location = qEnvironmentVariableIsEmpty("APPIMAGE")
                               ? QCoreApplication::applicationDirPath()
                               : QFileInfo(qEnvironmentVariable("APPIMAGE")).absoluteFilePath();
  const QByteArray installId =
      QCryptographicHash::hash((IsPortableMode() ? location : QSettings().fileName()).toUtf8(),
                               QCryptographicHash::Sha256)
          .toHex()
          .left(16);
  // A folder of this user's only: /tmp is shared by everyone on Linux, where
  // another user's lock would stop this user from starting the app.
  // (On Windows the temp folder is already the user's own.)
  QString lockDir = QDir::tempPath();
  bool usingSharedTemp = true;
#ifndef Q_OS_WIN
#ifdef Q_OS_MACOS // its "runtime" folder is Application Support itself: use ours in there
  const QString runtime = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
#else
  const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
#endif
  if (!runtime.isEmpty() && QDir().mkpath(runtime)) {
    lockDir = runtime;
    usingSharedTemp = false;
  }
#else
  usingSharedTemp = false;
#endif
  const QString userId = QString::fromLatin1(
      QCryptographicHash::hash(QDir::homePath().toUtf8(), QCryptographicHash::Sha256)
          .toHex()
          .left(12));
  const QString lockSuffix = usingSharedTemp ? ("_" + userId) : QString();
  QLockFile lockFile(QDir(lockDir).filePath("RcloneExplorer_" +
                                            QString::fromLatin1(installId) + lockSuffix + ".lock"));

  // A second start (from the menu, or at login while it already runs) brings
  // the running window to the front instead. The connection is private to
  // this user: a socket in the user's own runtime folder on Linux, a pipe
  // only this user may open on Windows.
#ifdef Q_OS_WIN
  const QString serverName =
      "RcloneExplorer_" + QString::fromLatin1(installId) + "_" + userId;
#else
  QString serverName =
      QDir(lockDir).filePath("RcloneExplorer_" + QString::fromLatin1(installId) + lockSuffix + ".sock");
  if (serverName.toUtf8().size() > 100) {
    // a socket path is limited to about 100 bytes; Qt then puts a plain name
    // in the temporary folder, still only usable by this user
    serverName = "RcloneExplorer_" + QString::fromLatin1(installId) + "_" +
                 userId + "_" +
                 QString::fromLatin1(QCryptographicHash::hash(lockDir.toUtf8(),
                                                              QCryptographicHash::Sha256)
                                         .toHex()
                                         .left(12));
  }
#endif
  const bool trayStart = QCoreApplication::arguments().contains("--tray");

  // Started by an update, or by the other of two installed copies, which is to be
  // removed: that one is still closing, so wait for it.
  const bool removeOther = QCoreApplication::arguments().contains("--remove-other-copy");
  const bool afterUpdate =
      removeOther || QCoreApplication::arguments().contains("--after-update");
  const QString whereFile = lockFile.fileName() + ".where"; // which copy is running
  if (!lockFile.tryLock(afterUpdate ? 20000 : 100)) {
    QFile where(whereFile);
    const QString running =
        where.open(QIODevice::ReadOnly) ? QString::fromUtf8(where.read(4096)) : QString();
    if (!trayStart && !running.isEmpty() && running != location) {
      QMessageBox msgBox;
      msgBox.setWindowTitle("Rclone Explorer");
      msgBox.setIcon(QMessageBox::Information);
      msgBox.setTextFormat(Qt::PlainText);
      msgBox.setText(QObject::tr("Another copy of Rclone Explorer is already running:\n\n%1\n\n"
                                 "It uses the same settings. Quit it first (Help → Quit) to open "
                                 "this one.")
                         .arg(QDir::toNativeSeparators(running)));
      msgBox.exec();
    }
    QLocalSocket other;
    other.connectToServer(serverName);
    if (other.waitForConnected(2000)) {
      // started at login while it already runs: nothing to show
      if (!trayStart) {
        other.write("show\n");
        other.waitForBytesWritten(2000);
      }
      other.disconnectFromServer();
      return 0;
    }
    // an older version that cannot be asked: say so, as before
    QMessageBox msgBox;
    msgBox.setWindowTitle("Rclone Explorer");
    msgBox.setIcon(QMessageBox::Warning);
    msgBox.setText("Rclone Explorer is already running."
                   "\r\n\nOnly one instance is allowed.");
    msgBox.exec();
#ifdef Q_OS_WIN
    return static_cast<int>(
        0x80004004); // exit immediately if another instance is running
#else
    return 1;
#endif
  }

  if (QFile where(whereFile); where.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    where.write(location.toUtf8());
  }

  // Only the instance holding the lock reads/seeds portable settings.
  {
    auto settings = GetSettings();

    // initialize proxy settings
    if (!(settings->contains("Settings/useProxy"))) {
      settings->setValue("Settings/useProxy", "false");
    }
    if (!(settings->contains("Settings/http_proxy"))) {
      settings->setValue("Settings/http_proxy", "");
    }
    if (!(settings->contains("Settings/https_proxy"))) {
      settings->setValue("Settings/https_proxy", "");
    }
    if (!(settings->contains("Settings/no_proxy"))) {
      settings->setValue("Settings/no_proxy", "");
    }

    if (settings->value("Settings/useProxy").toBool()) {
      qputenv("HTTP_PROXY", settings->value("Settings/http_proxy").toByteArray());
      qputenv("http_proxy", settings->value("Settings/http_proxy").toByteArray());
      qputenv("HTTPS_PROXY",
              settings->value("Settings/https_proxy").toByteArray());
      qputenv("https_proxy",
              settings->value("Settings/https_proxy").toByteArray());
      qputenv("NO_PROXY", settings->value("Settings/no_proxy").toByteArray());
      qputenv("no_proxy", settings->value("Settings/no_proxy").toByteArray());
    }

    // during first run the iconSize key might not exist
    if (!(settings->contains("Settings/iconSize"))) {
      settings->setValue("Settings/iconSize", "medium");
    }
  }

  // files an update replaced while they were in use (see AppUpdate::apply)
  AppUpdate::removeLeftovers(QCoreApplication::applicationDirPath());

  // Listen before building MainWindow so a quick second launch does not time out.
  MainWindow *readyWindow = nullptr;
  bool pendingShow = false;
  QLocalServer::removeServer(serverName); // left by a crash (the lock is ours)
  QLocalServer server;
  server.setSocketOptions(QLocalServer::UserAccessOption);
  if (server.listen(serverName)) {
    QObject::connect(&server, &QLocalServer::newConnection, &app,
                     [&server, &readyWindow, &pendingShow]() {
      while (QLocalSocket *s = server.nextPendingConnection()) {
        auto buf = std::make_shared<QByteArray>();
        QObject::connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
        QObject::connect(s, &QLocalSocket::readyRead, s,
                         [s, buf, &readyWindow, &pendingShow]() {
          // one short word is all that is ever sent; anything else is ignored
          buf->append(s->read(16 - buf->size()));
          if (buf->contains('\n') || buf->size() >= 16) {
            if (*buf == "show\n") {
              if (readyWindow) {
                readyWindow->bringToFront();
              } else {
                pendingShow = true;
              }
            }
            s->disconnectFromServer();
          }
        });
        // a connection that sends nothing is dropped
        QTimer::singleShot(5000, s, [s]() { s->abort(); });
      }
    });
  } else {
    qWarning("Second starts cannot reach this one: %s",
             qPrintable(server.errorString()));
  }

  // Apply fonts, colours and the style sheet before any widget exists, so
  // nothing is created with Windows' default font and styled from it.
  Theme::apply();

  MainWindow w;
  readyWindow = &w;
  if (trayStart && !pendingShow) {
    w.startInTray();
  } else {
    w.show();
    if (pendingShow) {
      w.bringToFront();
    }
  }

  if (removeOther) {
    QTimer::singleShot(1000, &w, [&w]() { w.removeOtherCopy(); });
  }

  // "Start when I log in": keep the entry pointing at this copy of the app
  QTimer::singleShot(3000, qApp, []() { Autostart::refresh(); });
  VaultGuard::clearDeadDrives(); // from a vault that was open when the app was killed
  // housekeeping in the background: files opened on earlier days, old previews
  QTimer::singleShot(5000, qApp, []() {
    OpenLocally::cleanUpOldFiles();
    Thumbnails::trimDiskCache();
  });

  const int rc = app.exec();
  readyWindow = nullptr;
  return rc;
}
