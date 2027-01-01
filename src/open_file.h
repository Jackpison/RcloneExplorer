#pragma once

#include <QtCore>

// "Open" for a file on a remote: it is downloaded to a temporary folder of
// this user and handed to its usual app. Kept free of widgets so it can be
// tested.
namespace OpenLocally {

// Files above this size need a "Download and open?" first.
constexpr quint64 kAskAbove = 200ull * 1024 * 1024;

// Programs, scripts and shortcuts: never started straight from a remote. The
// name is checked the way Windows reads it (trailing dots and spaces are
// ignored there, so "setup.exe. " is a program).
bool isRisky(const QString &name);

// A file name that is safe on this computer: no folder separators, nothing
// Windows forbids, never empty, never "." or "..".
QString safeName(const QString &name);

// A new, private folder for one opened file, and the file's path in it.
// Empty when no folder could be made.
QString temporaryPathFor(const QString &name);

// Removes folders of opened files from earlier days (in the background).
void cleanUpOldFiles();
// Marks a downloaded file as coming from the internet (Windows; elsewhere
// nothing), so the apps that open it are as careful as with a browser download.
void markAsDownloaded(const QString &path);

// "Beach (copy).jpg", "Beach (copy 2).jpg"... not yet in `takenLower`
// (lower-case names already in the folder).
QString copyName(const QString &name, bool isFolder, const QSet<QString> &takenLower);

// The names that are in `there` already, or twice in `names`: moving them
// would replace a file. Upper and lower case count as the same, as on many clouds.
QStringList clashes(const QStringList &names, const QStringList &there);

} // namespace OpenLocally
