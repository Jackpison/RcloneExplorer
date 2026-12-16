#pragma once

#include <QtCore>

// Mounts to bring back when Rclone Explorer starts. A mount is remembered when
// it is made with "Mount again when Rclone Explorer starts" ticked, and
// forgotten when the user unmounts it or closes its card (not when the app
// quits, which unmounts everything).
//
// Kept in the settings as JSON. What is read back is checked, so a damaged or
// edited settings file cannot make rclone run with a stray option.
namespace RememberedMounts {

struct Entry {
  QString remote;    // "name:path"
  QString folder;    // the drive letter (Windows) or the mount folder
  QString cacheMode; // see RcloneCommands::cacheModes()
  bool readOnly = false;
  QString volumeName;
  QString extra;     // the dialog's "More options"
  bool driveShared = false; // Google Drive "shared with me"
};

// Parsing and writing, kept apart from the settings so they can be tested.
QList<Entry> fromJson(const QByteArray &json);
QByteArray toJson(const QList<Entry> &entries);
bool isValid(const Entry &e);

QList<Entry> load(QSettings &settings);
// Adds the mount, replacing any remembered one at the same folder.
void remember(QSettings &settings, const Entry &e);
void forget(QSettings &settings, const QString &remote, const QString &folder);

} // namespace RememberedMounts
