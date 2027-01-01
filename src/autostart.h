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
// AppImage file, a portable folder) or updated, or this is a newer copy than
// the one that starts.
void refresh();

// Whether this copy takes the entry over from `before`, the program it starts
// now: when that one is gone, or older. `note` is what startNote() gave when the
// entry was made; versions up to 6.0.0 wrote none, so without one it is older.
bool takesOver(const QString &before, bool beforeExists, const QString &note,
               const QString &self, const QString &version);
// "6.0.1 C:/.../Rclone Explorer.exe": only true for that program, as an older
// version changes the program and leaves the note.
QString startNote(const QString &version, const QString &program);

// The Exec= value of a desktop file that runs `program` with `args`, quoted
// as the Desktop Entry specification asks. Empty if it cannot be written
// (a line break in a path).
QString desktopExec(const QString &program, const QStringList &args);
// The macOS LaunchAgent that opens the app bundle `app` with `args` at login.
QByteArray launchAgent(const QString &app, const QStringList &args);

} // namespace Autostart
