#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

// Encrypted uploads. rclone's own "crypt" remotes do the encryption: a crypt
// remote sits on a folder of another remote, and everything written through
// it is encrypted there. This file only knows which crypt remote sits where
// and works out paths; it never sees a password.
namespace Encryption {

struct Link {
  QString name;   // the crypt remote
  QString remote; // the remote it writes to
  QString path;   // the folder on that remote ("" = the whole remote)
};

// The crypt remotes in `rclone config dump` output. Only their own target
// ("remote:folder") is read; everything else in the dump is ignored. Crypt
// remotes on a local folder or a connection string are left out.
QList<Link> parseDump(const QByteArray &json);

// "remote:folder/sub" → "remote", "folder/sub". False for anything that is not
// a named remote (a local path such as C:\x or /x, a connection string).
bool splitRemotePath(const QString &text, QString *remote, QString *path);

// Where an upload meant for `path` on the link's remote is written, as
// "crypt:" path: inside the encrypted folder the same path is kept, so
// "Photos/2026" on the remote becomes "crypt:Photos/2026", and a path that is
// already in the encrypted folder keeps its place in it.
QString encryptedDest(const Link &link, const QString &path);

// The link to use for an upload to `path` on `remote`: the one whose folder
// holds `path`, else the first one on that remote. False when there is none.
bool pick(const QList<Link> &links, const QString &remote, const QString &path, Link *out);

// The crypt remotes this app knows of (set after the remote list is read).
const QList<Link> &links();
void setLinks(const QList<Link> &links);
// A new crypt remote was made here: added at once, before the list is read again.
void add(const Link &link);

// The names of all remotes (set with the remote list), so a new one never
// takes a name that is already used.
const QStringList &remoteNames();
void setRemoteNames(const QStringList &names);

// Signals changed() after setLinks/add, and created() after a new one was
// made, so the window reads the remote list again.
class Notifier : public QObject {
  Q_OBJECT
signals:
  void changed();
  void created(const QString &name);
};
Notifier *notifier();

// A free name for a new crypt remote on `remote`: "remote-encrypted", then
// "remote-encrypted-2", …
QString suggestedName(const QString &remote, const QStringList &existing);

// True when `folder` on `remote` is, holds or sits inside a folder that
// another encrypted remote already uses: two passwords in one folder would
// leave files that neither remote can read.
bool folderTaken(const QList<Link> &links, const QString &remote, const QString &folder);

// "Encrypted", or "Encrypted-2" and so on when that one is taken.
QString suggestedFolder(const QList<Link> &links, const QString &remote);

// "" when the password can be used, else the reason it cannot.
QString checkPassword(const QString &password, const QString &repeat);

} // namespace Encryption
