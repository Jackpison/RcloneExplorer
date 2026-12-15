#include "remembered_mounts.h"
#include "rclone_commands.h"

namespace RememberedMounts {

namespace {
const char *kKey = "Mounts/remembered";
constexpr int kMaxEntries = 32;
constexpr int kMaxText = 4096;

bool plainText(const QString &s) {
  if (s.size() > kMaxText) {
    return false;
  }
  for (const QChar c : s) {
    if (c.unicode() < 0x20 || c.unicode() == 0x7f) {
      return false; // no line breaks or other control characters
    }
  }
  return true;
}
} // namespace

bool isValid(const Entry &e) {
  if (e.remote.isEmpty() || e.folder.isEmpty() || !plainText(e.remote) ||
      !plainText(e.folder) || !plainText(e.volumeName) || !plainText(e.extra)) {
    return false;
  }
  // a remote is "name:path" and never starts with "-", which rclone would
  // take as an option; the same goes for the folder
  if (!e.remote.contains(':') || e.remote.startsWith('-') ||
      e.remote.startsWith(' ')) {
    return false;
  }
#ifdef Q_OS_WIN
  static const QRegularExpression drive(QStringLiteral("^[D-Z]:$"));
  if (!drive.match(e.folder).hasMatch()) {
    return false;
  }
#else
  if (!QDir::isAbsolutePath(e.folder)) {
    return false;
  }
#endif
  return RcloneCommands::cacheModes().contains(e.cacheMode);
}

QList<Entry> fromJson(const QByteArray &json) {
  QList<Entry> out;
  const QJsonDocument doc = QJsonDocument::fromJson(json);
  if (!doc.isArray()) {
    return out;
  }
  for (const QJsonValue &v : doc.array()) {
    if (out.size() >= kMaxEntries || !v.isObject()) {
      break;
    }
    const QJsonObject o = v.toObject();
    Entry e;
    e.remote = o.value("remote").toString();
    e.folder = o.value("folder").toString();
    e.cacheMode = o.value("cacheMode").toString();
    e.readOnly = o.value("readOnly").toBool();
    e.volumeName = o.value("volumeName").toString();
    e.extra = o.value("extra").toString();
    e.driveShared = o.value("driveShared").toBool();
    bool duplicate = false;
    for (const Entry &seen : std::as_const(out)) {
      duplicate = duplicate || seen.folder == e.folder;
    }
    if (isValid(e) && !duplicate) {
      out << e;
    }
  }
  return out;
}

QByteArray toJson(const QList<Entry> &entries) {
  QJsonArray a;
  for (const Entry &e : entries) {
    QJsonObject o;
    o["remote"] = e.remote;
    o["folder"] = e.folder;
    o["cacheMode"] = e.cacheMode;
    o["readOnly"] = e.readOnly;
    o["volumeName"] = e.volumeName;
    o["extra"] = e.extra;
    o["driveShared"] = e.driveShared;
    a.append(o);
  }
  return QJsonDocument(a).toJson(QJsonDocument::Compact);
}

QList<Entry> load(QSettings &settings) {
  return fromJson(settings.value(kKey).toString().toUtf8());
}

static void save(QSettings &settings, const QList<Entry> &entries) {
  if (entries.isEmpty()) {
    settings.remove(kKey);
  } else {
    settings.setValue(kKey, QString::fromUtf8(toJson(entries)));
  }
}

void remember(QSettings &settings, const Entry &e) {
  if (!isValid(e)) {
    return;
  }
  QList<Entry> list = load(settings);
  list.removeIf([&](const Entry &x) { return x.folder == e.folder; });
  if (list.size() < kMaxEntries) {
    list << e;
  }
  save(settings, list);
}

void forget(QSettings &settings, const QString &remote, const QString &folder) {
  QList<Entry> list = load(settings);
  const qsizetype removed = list.removeIf(
      [&](const Entry &x) { return x.remote == remote && x.folder == folder; });
  if (removed > 0) {
    save(settings, list);
  }
}

} // namespace RememberedMounts
