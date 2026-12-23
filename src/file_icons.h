#pragma once

#include "pch.h"

// The pictures of files and folders in the lists, in the style chosen in
// Settings -> Appearance. An icon handed out earlier follows a change of style
// or theme the next time it is drawn.
namespace FileIcons {

struct Style {
  QString id; // saved in the settings; also the folder in icons/files
  QString name;
};
QList<Style> styles(); // the first one is the default

QString style();
void setStyle(const QString &id); // an unknown id means the default

QIcon icon(const QString &fileName, bool isFolder);

// What a folder holds, in a few groups for people: Photos, Videos, ... The last
// group is "Other".
struct Group {
  QString name;
  QColor color; // as in the icons
};
QList<Group> groups();
int groupOf(const QString &fileName); // index in groups()

// A folder, a photo and a PDF side by side in that style: for a wide icon size.
QIcon preview(const QString &styleId);

} // namespace FileIcons
