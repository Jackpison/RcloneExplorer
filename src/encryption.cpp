#include "encryption.h"

#include <algorithm>
#include <utility>
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace Encryption {

namespace {
QString trimSlashes(QString p) {
  p.replace('\\', '/');
  while (p.startsWith('/')) {
    p.remove(0, 1);
  }
  while (p.endsWith('/')) {
    p.chop(1);
  }
  return p;
}

QList<Link> &store() {
  static QList<Link> l;
  return l;
}
} // namespace

bool splitRemotePath(const QString &text, QString *remote, QString *path) {
  const int colon = text.indexOf(':');
  if (colon <= 0) {
    return false; // no name: a local path, or a ":backend:" connection string
  }
  const QString name = text.left(colon);
  // rclone remote names: letters, digits, _ - . + @ and spaces (not first or
  // last); a comma would start connection-string options
  static const QRegularExpression valid(
      QRegularExpression::anchoredPattern(QStringLiteral("[\\w.+@]([\\w.+@ -]*[\\w.+@-])?")),
      QRegularExpression::UseUnicodePropertiesOption);
  if (!valid.match(name).hasMatch()) {
    return false;
  }
  const QString rest = text.mid(colon + 1);
  // "C:\folder" or "C:/folder": a Windows drive, not a remote called C
  if (name.size() == 1 && (rest.startsWith('\\') || rest.startsWith('/'))) {
    return false;
  }
  if (remote) {
    *remote = name;
  }
  if (path) {
    *path = trimSlashes(rest);
  }
  return true;
}

QList<Link> parseDump(const QByteArray &json) {
  QList<Link> out;
  const QJsonObject all = QJsonDocument::fromJson(json).object();
  for (auto it = all.constBegin(); it != all.constEnd(); ++it) {
    const QJsonObject r = it.value().toObject();
    if (r.value("type").toString() != QLatin1String("crypt")) {
      continue;
    }
    Link l;
    l.name = it.key();
    if (!splitRemotePath(r.value("remote").toString(), &l.remote, &l.path) ||
        l.remote == l.name) {
      continue;
    }
    out << l;
  }
  std::sort(out.begin(), out.end(), [](const Link &a, const Link &b) { return a.name < b.name; });
  return out;
}

QString encryptedDest(const Link &link, const QString &path) {
  const QString p = trimSlashes(path);
  const QString base = trimSlashes(link.path);
  QString inside = p;
  if (!base.isEmpty()) {
    if (p == base) {
      inside.clear();
    } else if (p.startsWith(base + '/')) {
      inside = p.mid(base.size() + 1);
    }
  }
  return link.name + ':' + inside;
}

bool pick(const QList<Link> &links, const QString &remote, const QString &path, Link *out) {
  const QString p = trimSlashes(path);
  const Link *first = nullptr;
  const Link *best = nullptr;
  for (const Link &l : links) {
    if (l.remote != remote) {
      continue;
    }
    if (!first) {
      first = &l;
    }
    const QString base = trimSlashes(l.path);
    if (base.isEmpty() || p == base || p.startsWith(base + '/')) {
      if (!best || base.size() > trimSlashes(best->path).size()) {
        best = &l;
      }
    }
  }
  const Link *chosen = best ? best : first;
  if (chosen && out) {
    *out = *chosen;
  }
  return chosen != nullptr;
}

const QList<Link> &links() { return store(); }

namespace {
QStringList &names() {
  static QStringList n;
  return n;
}
} // namespace

const QStringList &remoteNames() { return names(); }
void setRemoteNames(const QStringList &n) { names() = n; }

void setLinks(const QList<Link> &links) {
  store() = links;
  emit notifier()->changed();
}

void add(const Link &link) {
  for (const Link &l : std::as_const(store())) {
    if (l.name == link.name) {
      return;
    }
  }
  store() << link;
  emit notifier()->changed();
  emit notifier()->created(link.name);
}

Notifier *notifier() {
  static Notifier *n = new Notifier;
  return n;
}

QString suggestedName(const QString &remote, const QStringList &existing) {
  const QString base = remote + QStringLiteral("-encrypted");
  QString name = base;
  for (int i = 2; existing.contains(name, Qt::CaseInsensitive); ++i) {
    name = base + '-' + QString::number(i);
  }
  return name;
}

bool folderTaken(const QList<Link> &links, const QString &remote, const QString &folder) {
  const QString f = trimSlashes(folder).toLower();
  for (const Link &l : links) {
    if (l.remote != remote) {
      continue;
    }
    const QString p = trimSlashes(l.path).toLower();
    if (p.isEmpty() || f.isEmpty() || p == f || f.startsWith(p + '/') ||
        p.startsWith(f + '/')) {
      return true;
    }
  }
  return false;
}

QString suggestedFolder(const QList<Link> &links, const QString &remote) {
  const QString base = QStringLiteral("Encrypted");
  QString folder = base;
  for (int i = 2; folderTaken(links, remote, folder) && i < 100; ++i) {
    folder = base + '-' + QString::number(i);
  }
  return folder;
}

QString checkPassword(const QString &password, const QString &repeat) {
  if (password.size() < 8) {
    return QCoreApplication::translate("Encryption", "Use at least 8 characters.");
  }
  if (password != repeat) {
    return QCoreApplication::translate("Encryption", "The two passwords are not the same.");
  }
  return QString();
}

} // namespace Encryption
