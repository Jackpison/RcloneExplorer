#include "drop_upload.h"

#include <QDir>
#include <QFileInfo>
#include <QMap>
#include <QSet>

namespace DropUpload {

namespace {

bool fileSystemIsDir(const QString &path) { return QFileInfo(path).isDir(); }

QString clean(const QString &path) {
  QString p = QDir::cleanPath(QDir::fromNativeSeparators(path));
  // "C:" alone means the current folder on that drive, not its root
  if (p.size() == 2 && p[1] == ':') {
    p += '/';
  }
  return p;
}

bool isRoot(const QString &p) { return p == "/" || (p.size() == 3 && p.endsWith(":/")); }

// a/b is inside a (and inside "/" or "C:/")
bool isInside(const QString &child, const QString &folder) {
  const QString prefix = folder.endsWith('/') ? folder : folder + '/';
#ifdef Q_OS_WIN
  return child.startsWith(prefix, Qt::CaseInsensitive);
#else
  return child.startsWith(prefix);
#endif
}

QString parentOf(const QString &p) {
  const int slash = p.lastIndexOf('/');
  if (slash <= 0) {
    return "/";
  }
  if (slash == 2 && p[1] == ':') {
    return p.left(3); // "C:/"
  }
  return p.left(slash);
}

QString nameOf(const QString &p) { return p.mid(p.lastIndexOf('/') + 1); }

} // namespace

QString escapeGlob(const QString &name) {
  QString out;
  out.reserve(name.size() + 8);
  for (const QChar c : name) {
    if (c == '\\' || c == '*' || c == '?' || c == '[' || c == ']' || c == '{' || c == '}') {
      out += '\\';
    }
    out += c;
  }
  return out;
}

QStringList normalize(const QStringList &paths) {
  QStringList cleaned;
  QSet<QString> seen;
  for (const QString &raw : paths) {
    if (raw.trimmed().isEmpty()) {
      continue;
    }
    const QString p = clean(raw);
    if (p == "/") {
      continue; // the whole Linux file system: never by a drop
    }
#ifdef Q_OS_WIN
    const QString key = p.toLower();
#else
    const QString key = p;
#endif
    if (!seen.contains(key)) {
      seen.insert(key);
      cleaned << p;
    }
  }
  // an item inside another dropped folder is copied with that folder already
  QStringList out;
  for (int i = 0; i < cleaned.size(); ++i) {
    bool inside = false;
    for (int j = 0; j < cleaned.size() && !inside; ++j) {
      inside = i != j && isInside(cleaned[i], cleaned[j]);
    }
    if (!inside) {
      out << cleaned[i];
    }
  }
  return out;
}

QVector<Run> plan(const QStringList &paths, int maxFilterChars, bool (*isDir)(const QString &)) {
  if (!isDir) {
    isDir = fileSystemIsDir;
  }
  QVector<Run> runs;
  QMap<QString, QStringList> filesByFolder; // sorted, so the plan is stable
  for (const QString &path : normalize(paths)) {
#ifdef Q_OS_MACOS
    // the Finder may give "ü" as "u" and two dots; clouds keep it as one
    // character. macOS finds the file by either.
    const QString p = path.normalized(QString::NormalizationForm_C);
#else
    const QString &p = path;
#endif
    if (isRoot(p)) {
      runs.append({p, QString(p[0]), {}}); // "D:/" -> a folder named "D"
    } else if (isDir(p)) {
      runs.append({p, nameOf(p), {}});
    } else {
      filesByFolder[parentOf(p)] << nameOf(p);
    }
  }
  for (auto it = filesByFolder.cbegin(); it != filesByFolder.cend(); ++it) {
    QStringList filters;
    int chars = 0;
    for (const QString &name : it.value()) {
      const QString rule = "+ /" + escapeGlob(name);
      // about what each rule adds to the command line: --filter "rule"
      const int cost = rule.size() + 12;
      if (!filters.isEmpty() && chars + cost > maxFilterChars) {
        filters << "--filter" << "- **";
        runs.append({it.key(), QString(), filters});
        filters.clear();
        chars = 0;
      }
      filters << "--filter" << rule;
      chars += cost;
    }
    filters << "--filter" << "- **";
    runs.append({it.key(), QString(), filters});
  }
  return runs;
}

} // namespace DropUpload
