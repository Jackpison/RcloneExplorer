#include "app_update.h"
#include <cstdio>
#include "main_window.h"
#include "autostart.h"
#include "plurals.h"
#include "open_file.h"
#include "thumbnails.h"
#include "theme.h"
#include "utils.h"

int main(int argc, char *argv[]) {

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

  auto settings = GetSettings();

  // initialize proxy settings
  if (!(settings->contains("Settings/useProxy"))) {
    settings->setValue("Settings/useProxy", "false");
  };
  if (!(settings->contains("Settings/http_proxy"))) {
    settings->setValue("Settings/http_proxy", "");
  };
  if (!(settings->contains("Settings/https_proxy"))) {
    settings->setValue("Settings/https_proxy", "");
  };
  if (!(settings->contains("Settings/no_proxy"))) {
    settings->setValue("Settings/no_proxy", "");
  };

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
    // if iconSize does not exist create new key
    settings->setValue("Settings/iconSize", "medium");
  };

  // enforce one instance of Rclone Explorer per user
  QString tmpDir;
  QString applicationNameBase;
  QFileInfo applicationPath;
  QFileInfo applicationUserPath;

  // QString xdg_config_home = qgetenv("XDG_CONFIG_HOME");

  // QString APPIMAGE = qgetenv("APPIMAGE");

  QFileInfo appBundlePath;

  if (IsPortableMode()) {

    //  applicationPath = qApp->applicationFilePath();
#ifdef Q_OS_MACOS
    // on macOS excecutable file is located in
    // ./rclone-browser.app/Contents/MasOS/
    // to get actual bundle folder we have
    // to traverse three levels up
    applicationPath = qApp->applicationFilePath();
    tmpDir = applicationPath.absolutePath() + "/../../..";

    // get bundle name
    QFileInfo MacOSPath = applicationPath.dir().path();
    QFileInfo ContentsPath = MacOSPath.dir().path();
    appBundlePath = ContentsPath.dir().path();

#else
    // not macOS
#ifdef Q_OS_WIN
    applicationPath = QFileInfo(qApp->applicationFilePath());
    tmpDir = applicationPath.absolutePath();
#else
    QString xdg_config_home = qgetenv("XDG_CONFIG_HOME");
    tmpDir = xdg_config_home + "/rclone-browser";
    // create ./rclone-browser folder
    if (!QDir(tmpDir).exists()) {
      QDir().mkdir(tmpDir);
    }
#endif
#endif
  } else {
    // not portable mode
    // get tmp folder from Qt  - OS dependend
    tmpDir = QDir::tempPath();
  }

  // check if tmpDir writable
  // as isWritable does weird things on Windows
  // we do this old fashioned way by creating temp file
  QTemporaryFile tempfile(tmpDir + "/rclone-browserXXXXXX.test");

  if (tempfile.open()) {
    tempfile.close();
    tempfile.remove();
  } else {
    // folder has no write access
    if (IsPortableMode()) {
      QMessageBox msgBox;
      msgBox.setIcon(QMessageBox::Warning);
      msgBox.setText("You need write "
                     "access to this folder:\n\n"
#ifdef Q_OS_MACOS
                     + appBundlePath.absolutePath() +
#else
#ifdef Q_OS_WIN
                     + tmpDir +
#else
                     + tmpDir.left(tmpDir.length() - 15) +
#endif
#endif
                     "\n\n"
#ifdef Q_OS_MACOS
                     "Or remove file:\n\n" +
                     appBundlePath.baseName() +
                     ".ini \n\nfrom the above folder "
#else
#ifdef Q_OS_WIN
                     "Or remove file:\n\n" +
                     applicationPath.baseName() +
                     ".ini \n\nfrom the above folder "
#else
                     "Or remove folder:\n\n" +
                     tmpDir.left(tmpDir.length() - 15) +
                     "\n\n"
#endif
#endif
                     "to disable portable mode.");
      msgBox.exec();
    } else {
      QMessageBox msgBox;
      msgBox.setIcon(QMessageBox::Warning);
      msgBox.setText("You need write "
                     "access to this folder: \n\n"
#ifdef Q_OS_MACOS
                     + tmpDir
#else

#ifdef Q_OS_WIN
                     + tmpDir
#else

                     + tmpDir.left(tmpDir.length() - 15)
#endif
#endif
      );
      msgBox.exec();
    }
    return static_cast<int>(
        0x80004004); // exit immediately if folder not writable
  }


  // not most elegant as fixed name but in reality not big deal
  // The single-instance lock lives in the temp folder (not next to the exe,
  // where it cluttered the portable folder). The name includes a hash of the
  // install location, so separate portable copies can still run side by side.
  Q_UNUSED(tmpDir);
  // An AppImage runs from a new temporary folder on every start, so it is
  // known by the .AppImage file instead.
  const QString location = qEnvironmentVariableIsEmpty("APPIMAGE")
                               ? QCoreApplication::applicationDirPath()
                               : QFileInfo(qEnvironmentVariable("APPIMAGE")).absoluteFilePath();
  const QByteArray installId =
      QCryptographicHash::hash(location.toUtf8(), QCryptographicHash::Sha256).toHex().left(16);
  // A folder of this user's only: /tmp is shared by everyone on Linux, where
  // another user's lock would stop this user from starting the app.
  // (On Windows the temp folder is already the user's own.)
  QString lockDir = QDir::tempPath();
#ifndef Q_OS_WIN
  const QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
  if (!runtime.isEmpty() && QDir().mkpath(runtime)) {
    lockDir = runtime;
  }
#endif
  QLockFile lockFile(QDir(lockDir).filePath("RcloneExplorer_" +
                                            QString::fromLatin1(installId) + ".lock"));

  // A second start (from the menu, or at login while it already runs) brings
  // the running window to the front instead. The connection is private to
  // this user: a socket in the user's own runtime folder on Linux, a pipe
  // only this user may open on Windows.
#ifdef Q_OS_WIN
  const QString userId = QString::fromLatin1(
      QCryptographicHash::hash(QDir::homePath().toUtf8(), QCryptographicHash::Sha256)
          .toHex()
          .left(12));
  const QString serverName =
      "RcloneExplorer_" + QString::fromLatin1(installId) + "_" + userId;
#else
  QString serverName =
      QDir(lockDir).filePath("RcloneExplorer_" + QString::fromLatin1(installId) + ".sock");
  if (serverName.toUtf8().size() > 100) {
    // a socket path is limited to about 100 bytes; Qt then puts a plain name
    // in the temporary folder, still only usable by this user
    serverName = "RcloneExplorer_" + QString::fromLatin1(installId) + "_" +
                 QString::fromLatin1(QCryptographicHash::hash(lockDir.toUtf8(),
                                                              QCryptographicHash::Sha256)
                                         .toHex()
                                         .left(12));
  }
#endif
  const bool trayStart = QCoreApplication::arguments().contains("--tray");

  // Started by an update: the old version is still closing, so wait for it.
  const bool afterUpdate = QCoreApplication::arguments().contains("--after-update");
  if (!lockFile.tryLock(afterUpdate ? 20000 : 100)) {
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
    msgBox.setIcon(QMessageBox::Warning);
    msgBox.setText("Rclone Explorer is already running."
                   "\r\n\nOnly one instance is allowed.");
    msgBox.exec();
    return static_cast<int>(
        0x80004004); // exit immediately if another instance is running
  }

  // files an update replaced while they were in use (see AppUpdate::apply)
  AppUpdate::removeLeftovers(QCoreApplication::applicationDirPath());

  // Apply fonts, colours and the style sheet before any widget exists, so
  // nothing is created with Windows' default font and styled from it.
  Theme::apply();

  MainWindow w;
  if (trayStart) {
    w.startInTray();
  } else {
    w.show();
  }

  QLocalServer::removeServer(serverName); // left by a crash (the lock is ours)
  QLocalServer server;
  server.setSocketOptions(QLocalServer::UserAccessOption);
  if (server.listen(serverName)) {
    QObject::connect(&server, &QLocalServer::newConnection, &w, [&server, &w]() {
      while (QLocalSocket *s = server.nextPendingConnection()) {
        QObject::connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
        QObject::connect(s, &QLocalSocket::readyRead, &w, [s, &w]() {
          // one short word is all that is ever sent; anything else is ignored
          const QByteArray msg = s->read(16);
          if (msg == "show\n") {
            w.bringToFront();
          }
          s->disconnectFromServer();
        });
        // a connection that sends nothing is dropped
        QTimer::singleShot(5000, s, [s]() { s->abort(); });
      }
    });
  } else {
    qWarning("Second starts cannot reach this one: %s",
             qPrintable(server.errorString()));
  }

  // "Start when I log in": keep the entry pointing at this copy of the app
  QTimer::singleShot(3000, qApp, []() { Autostart::refresh(); });
  // housekeeping in the background: files opened on earlier days, old previews
  QTimer::singleShot(5000, qApp, []() {
    OpenLocally::cleanUpOldFiles();
    Thumbnails::trimDiskCache();
  });

  return app.exec();
}
