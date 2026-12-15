#pragma once

// Files and folders dropped from the file manager onto a remote folder.
//
// One item keeps the full upload dialog. Several items become as few rclone
// runs as possible, without the dialog:
//  - each folder: one run, copied into a folder of the same name,
//  - the files: one run per folder they come from, with filter rules that let
//    exactly those files through ("+ /name" each, then "- **"), split into
//    more runs when the rules would make the command line too long.
// rclone treats filter rules as patterns, so names are escaped.

#include <QString>
#include <QStringList>
#include <QVector>

namespace DropUpload {

struct Run {
  QString source;      // local folder or file
  QString destSuffix;  // folder name to add to the target folder, or empty
  QStringList filters; // "--filter", "+ /name", ..., "--filter", "- **", or empty
};

// Local paths as dropped (any separators, a trailing slash allowed).
// Duplicates, and items inside a dropped folder, are left out.
QStringList normalize(const QStringList &paths);

// The runs for several dropped items (normalized first). isDir tells folders
// from files; the default asks the file system.
QVector<Run> plan(const QStringList &paths, int maxFilterChars = 6000,
                  bool (*isDir)(const QString &) = nullptr);

// "a*b.txt" -> "a\*b.txt": the name taken literally in an rclone filter rule.
QString escapeGlob(const QString &name);

} // namespace DropUpload
