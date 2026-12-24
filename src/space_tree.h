#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

#include <memory>
#include <vector>

// Adds up which folders take up the space on a remote, from what
// `rclone lsf -R` lists. It keeps the folders and only a few large files of
// each, so a cloud with millions of files fits in memory.
class SpaceTree {
public:
  struct File {
    QString name;
    qint64 size = 0;
  };
  struct Folder {
    QString name;
    Folder *parent = nullptr;
    qint64 size = 0;  // with everything inside
    qint64 files = 0; // with everything inside
    qint64 ownSize = 0; // the files right in it
    qint64 ownFiles = 0;
    QHash<QString, Folder *> folders;
    QList<File> large; // the largest files right in it, largest first
  };
  // One line of what a folder holds, largest first.
  struct Entry {
    enum Kind { SubFolder, LargeFile, OtherFiles };
    Kind kind = SubFolder;
    QString name;
    qint64 size = 0;
    qint64 files = 0;
  };

  static constexpr int LargeFiles = 10;              // kept for each folder
  static constexpr qint64 LargeSize = 8 * 1024 * 1024; // from this size on

  SpaceTree();

  // The rclone arguments whose output add() reads, without the remote.
  static QStringList listArgs();
  // The next piece of that output; a line may be cut anywhere.
  void add(const QByteArray &output);
  void finish(); // the output ended

  qint64 size() const { return mRoot->size; }
  qint64 files() const { return mRoot->files; }

  // The folder at "Photos/Trips" ("" for the top), null when there is none.
  const Folder *folder(const QString &path) const;
  static QString path(const Folder *folder);
  static QList<Entry> entries(const Folder *folder);

private:
  std::vector<std::unique_ptr<Folder>> mAll;
  Folder *mRoot;
  QByteArray mPending;
  QByteArray mLastDir; // files of one folder come together: not looked up again
  Folder *mLast;

  void addLine(QByteArrayView line);
  Folder *make(QByteArrayView dir);
};
