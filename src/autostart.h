#pragma once

#include <QtCore>
#include <functional>

// "Start when I log in": the app starts with --tray, in the system tray (or
// minimized where there is no tray), so scheduled tasks, mirrors and
// remembered drives are back after a restart.
//   Windows:  a value under HKCU\...\CurrentVersion\Run
//   macOS:    ~/Library/LaunchAgents/io.github.jackpison.RcloneExplorer.plist
//   Linux:    ~/.config/autostart/rclone-explorer.desktop
//   Flatpak:  asked through the desktop's Background portal
namespace Autostart {

bool available();
bool isOn(); // the setting

// Turns it on or off. `done(ok, error)` follows, maybe later: in a Flatpak the
// desktop is asked and may show its own question. The setting is only changed
// when it worked.
void set(bool on, QObject *context,
         const std::function<void(bool ok, const QString &error)> &done);

// At start, when it is on: rewrites the entry, in case the app was moved (an
// AppImage file, a portable folder) or updated.
void refresh();

// The Exec= value of a desktop file that runs `program` with `args`, quoted
// as the Desktop Entry specification asks. Empty if it cannot be written
// (a line break in a path).
QString desktopExec(const QString &program, const QStringList &args);
// The macOS LaunchAgent that opens the app bundle `app` with `args` at login.
QByteArray launchAgent(const QString &app, const QStringList &args);

} // namespace Autostart
