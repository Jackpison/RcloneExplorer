#pragma once

#include "pch.h"

// Where this copy keeps saved tasks (tasks.bin) and mirrors (mirrors.json,
// mirror_history.json), and how to find another copy's.
//
// A portable copy keeps them next to its exe (Windows) or in the .config
// folder beside the AppImage (Linux); an installed copy in the user's
// application data folder. So a portable zip unpacked into a new folder starts
// empty while the old folder still has everything: the app offers to bring it
// over (MainWindow::offerImport) and Settings can import from any folder.
namespace DataStore {

// This copy's folder (created if missing).
QString folder();
// The folder an installed (not portable) copy uses.
QString installedFolder();
// True if `dir` holds saved tasks or mirrors.
bool hasData(const QString &dir);
// The data folder inside a folder the user picked: itself, or the
// "rclone-browser" folder of a portable AppImage's ".config" folder.
QString resolve(const QString &picked);
// Same folder (both may not exist).
bool sameFolder(const QString &a, const QString &b);
// The settings of the copy that keeps its data in `dir` (to read its
// schedules), or null when they cannot be found.
std::unique_ptr<QSettings> settingsOf(const QString &dir);
// Other copies' data folders worth offering, newest first: the installed
// copy's, and portable copies in folders next to this one.
struct SearchContext {
  QString mine;
  bool portable = false;
  QString installed;
  QString appDir;
  QString appImage;
};
SearchContext captureSearchContext();
QStringList otherCopies(const SearchContext &ctx);
QStringList otherCopies();

// Bounded read of a small data file, the pending copy of an interrupted save
// first (see safe_file.h). Empty if missing or larger than 32 MB.
QByteArray readDataFile(const QString &path);

} // namespace DataStore
