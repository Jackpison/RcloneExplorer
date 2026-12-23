#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QUrl>

// Saving a web link straight to a remote (rclone copyurl). A link can hold a
// key that opens the file, so it goes to rclone in a private file, never on a
// command line, and only the name of the website is shown or remembered.
namespace LinkDownload {

// What was typed or pasted; invalid unless it is a web address (http, https).
QUrl parse(const QString &text);

// The file name at the end of the link, "" when it does not look like one.
QString nameFrom(const QUrl &url);

// The list for `rclone copyurl --urls`. Without a name rclone takes the one
// that the website gives.
QByteArray list(const QUrl &url, const QString &name);
// Never replaces a file that is already there.
QStringList args(const QString &listFile, const QString &destFolder, bool named);
// Whether rclone says here that the website did not name the file.
bool hasNoName(const QString &outputLine);

} // namespace LinkDownload
