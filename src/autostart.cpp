#include "autostart.h"
#include "pch.h"
#include "utils.h"

#if defined(RB_DBUS)
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#endif

namespace Autostart {

namespace {
const char *kSetting = "Settings/startAtLogin";
const QStringList kArgs{QStringLiteral("--tray")};

const char *kProgramSetting = "Settings/startAtLoginProgram";
const char *kNoteSetting = "Settings/startAtLoginNote";
const QString kVersion = QStringLiteral(RCLONE_BROWSER_VERSION);

// The program the entry starts is kept too, to notice when it was moved.
QString startedProgram();
void saveSetting(bool on) {
  auto settings = GetSettings();
  settings->setValue(kSetting, on);
  if (on) {
    settings->setValue(kProgramSetting, startedProgram());
    settings->setValue(kNoteSetting, startNote(kVersion, startedProgram()));
  } else {
    settings->remove(kProgramSetting);
    settings->remove(kNoteSetting);
  }
}

#if defined(RB_DBUS)
// Flatpak: the sandbox cannot write ~/.config/autostart, so the desktop is
// asked through the Background portal. Its answer comes as a Response signal
// on a request object whose path is known in advance from a token of ours.
class PortalAnswer : public QObject {
  Q_OBJECT
public:
  PortalAnswer(QObject *context, bool on,
               std::function<void(bool, const QString &)> done)
      : QObject(context), mOn(on), mDone(std::move(done)) {}

public slots:
  void response(uint code, const QVariantMap &results) {
    if (mAnswered) {
      return;
    }
    mAnswered = true;
    // code 0 = answered; "autostart" says what the desktop granted
    const bool ok = code == 0 && (!mOn || results.value("autostart").toBool());
    if (ok) {
      saveSetting(mOn);
    }
    auto done = std::move(mDone);
    deleteLater();
    done(ok, ok ? QString()
                : QObject::tr("Your desktop did not allow Rclone Explorer to "
                              "start when you log in. You can change this in "
                              "your system's settings for apps."));
  }
public:
  void failed(const QString &why) {
    if (mAnswered) {
      return;
    }
    mAnswered = true;
    auto done = std::move(mDone);
    deleteLater();
    done(false, why);
  }

private:
  bool mOn;
  bool mAnswered = false;
  std::function<void(bool, const QString &)> mDone;
};
#endif

#if defined(Q_OS_WIN)
const char *kRunKey =
    "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const char *kRunValue = "RcloneExplorer";

QString startedProgram() { return QCoreApplication::applicationFilePath(); }

QString command() {
  return '"' + QDir::toNativeSeparators(startedProgram()) + "\" " + kArgs.join(' ');
}

bool entryExists() {
  return QSettings(kRunKey, QSettings::NativeFormat).contains(kRunValue);
}

bool write(bool on, QString *error) {
  QSettings run(kRunKey, QSettings::NativeFormat);
  if (on) {
    run.setValue(kRunValue, command());
  } else {
    run.remove(kRunValue);
  }
  run.sync();
  if (run.status() != QSettings::NoError) {
    *error = QObject::tr("Windows did not accept the change.");
    return false;
  }
  return true;
}
#elif defined(Q_OS_MACOS)
QString agentFile() {
  return QDir::home().filePath(
      QStringLiteral("Library/LaunchAgents/io.github.jackpison.RcloneExplorer.plist"));
}

// ".../Rclone Explorer.app", which holds Contents/MacOS/<the program>
QString startedProgram() {
  return QDir::cleanPath(QCoreApplication::applicationDirPath() + "/../..");
}

bool entryExists() { return QFile::exists(agentFile()); }

bool write(bool on, QString *error) {
  const QString path = agentFile();
  if (!on) {
    if (QFile::exists(path) && !QFile::remove(path)) {
      *error = QObject::tr("%1 could not be removed.").arg(path);
      return false;
    }
    return true;
  }
  // Opened from the disk image, or from Downloads before it was moved (macOS
  // then runs it from a temporary place): that path is gone after a restart.
  const QString app = startedProgram();
  if (app.contains(QStringLiteral("/AppTranslocation/")) || QStorageInfo(app).isReadOnly()) {
    *error = QObject::tr("Move Rclone Explorer to your Applications folder first, then open it "
                         "from there.");
    return false;
  }
  const QByteArray text = launchAgent(app, kArgs);
  QDir().mkpath(QFileInfo(path).absolutePath());
  QSaveFile f(path);
  if (!f.open(QIODevice::WriteOnly) || f.write(text) != text.size() || !f.commit()) {
    *error = f.errorString();
    return false;
  }
  return true;
}
#else
QString desktopFile() {
  return QDir(QStandardPaths::writableLocation(
                  QStandardPaths::GenericConfigLocation))
      .filePath(QStringLiteral("autostart/rclone-explorer.desktop"));
}

// The program to start: an AppImage is started by its .AppImage file, since
// the folder it runs from is new each time.
QString startedProgram() {
  const QString appImage = qEnvironmentVariable("APPIMAGE");
  return appImage.isEmpty() ? QCoreApplication::applicationFilePath()
                            : QFileInfo(appImage).absoluteFilePath();
}

bool entryExists() { return QFile::exists(desktopFile()); }

bool write(bool on, QString *error) {
  const QString path = desktopFile();
  if (!on) {
    if (QFile::exists(path) && !QFile::remove(path)) {
      *error = QObject::tr("%1 could not be removed.").arg(path);
      return false;
    }
    return true;
  }
  const QString exec = desktopExec(startedProgram(), kArgs);
  if (exec.isEmpty()) {
    *error = QObject::tr("The app's location cannot be written in a start-up "
                         "file.");
    return false;
  }
  QDir().mkpath(QFileInfo(path).absolutePath());
  QSaveFile f(path);
  if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
    *error = f.errorString();
    return false;
  }
  const QString text = QStringLiteral(
                           "[Desktop Entry]\n"
                           "Type=Application\n"
                           "Name=Rclone Explorer\n"
                           "Comment=Starts Rclone Explorer in the system tray\n"
                           "Exec=%1\n"
                           "Icon=rclone-explorer\n"
                           "Terminal=false\n"
                           "X-GNOME-Autostart-enabled=true\n")
                           .arg(exec);
  f.write(text.toUtf8());
  if (!f.commit()) {
    *error = f.errorString();
    return false;
  }
  return true;
}

#if defined(RB_DBUS)
void askPortal(bool on, QObject *context,
               const std::function<void(bool, const QString &)> &done) {
  QDBusConnection bus = QDBusConnection::sessionBus();
  const QString token =
      QStringLiteral("rcloneexplorer%1").arg(QRandomGenerator::global()->generate());
  QString sender = bus.baseService().mid(1);
  sender.replace('.', '_');
  const QString handle =
      QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);

  auto *answer = new PortalAnswer(context, on, done);
  bus.connect(QStringLiteral("org.freedesktop.portal.Desktop"), handle,
              QStringLiteral("org.freedesktop.portal.Request"),
              QStringLiteral("Response"), answer,
              SLOT(response(uint, QVariantMap)));

  QVariantMap options;
  options["handle_token"] = token;
  options["reason"] = QObject::tr("Start Rclone Explorer in the system tray "
                                  "when you log in.");
  options["autostart"] = on;
  options["commandline"] = QStringList{QStringLiteral("rclone-explorer")} + kArgs;
  options["dbus-activatable"] = false;
  QDBusMessage call = QDBusMessage::createMethodCall(
      QStringLiteral("org.freedesktop.portal.Desktop"),
      QStringLiteral("/org/freedesktop/portal/desktop"),
      QStringLiteral("org.freedesktop.portal.Background"),
      QStringLiteral("RequestBackground"));
  call << QString() << options;
  // asked without waiting: the portal may first have to be started
  auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call), answer);
  QObject::connect(watcher, &QDBusPendingCallWatcher::finished, answer,
                   [answer](QDBusPendingCallWatcher *w) {
                     w->deleteLater();
                     if (QDBusPendingReply<QDBusObjectPath>(*w).isError()) {
                       answer->failed(QObject::tr(
                           "Your desktop has no way to let apps start when "
                           "you log in."));
                     }
                   });
  // no answer at all (the question left open): give up after 5 minutes
  QTimer::singleShot(5 * 60 * 1000, answer, [answer]() {
    answer->failed(QObject::tr("Your desktop did not answer."));
  });
}
#endif
#endif
} // namespace

bool available() {
  return true;
}

bool isOn() { return GetSettings()->value(kSetting, false).toBool(); }

void set(bool on, QObject *context,
         const std::function<void(bool, const QString &)> &done) {
#if defined(RB_DBUS)
  if (IsFlatpak()) {
    askPortal(on, context, done);
    return;
  }
#endif
  Q_UNUSED(context);
  QString error;
  const bool ok = write(on, &error);
  if (ok) {
    saveSetting(on);
  }
  done(ok, error);
}

void refresh() {
#if defined(RB_DBUS)
  if (IsFlatpak()) {
    return; // the desktop keeps it; asking again could show its question
  }
#endif
  if (!isOn()) {
    return;
  }
  if (!entryExists()) {
    saveSetting(false); // removed outside the app: it is off now
    return;
  }
  // Moved (an AppImage file, a portable folder), or an older copy is still there
  // and would come back at every login: start this copy instead. A copy that is
  // as new or newer keeps its entry.
  const QString before = GetSettings()->value(kProgramSetting).toString();
  const QString note = GetSettings()->value(kNoteSetting).toString();
  if (before == startedProgram()) {
    if (note != startNote(kVersion, before)) {
      saveSetting(true); // updated in place: remember the new version
    }
  } else if (takesOver(before, QFile::exists(before), note, startedProgram(), kVersion)) {
    QString error;
    if (write(true, &error)) {
      saveSetting(true);
    }
  }
}

} // namespace Autostart

#if defined(RB_DBUS)
#include "autostart.moc"
#endif
