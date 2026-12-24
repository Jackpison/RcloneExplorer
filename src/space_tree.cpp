#include "space_tree.h"

#include <QStringList>

#include <algorithm>

SpaceTree::SpaceTree() {
  mAll.push_back(std::make_unique<Folder>());
  mRoot = mLast = mAll.front().get();
}

QStringList SpaceTree::listArgs() {
  return {"lsf", "-R", "--files-only", "--format", "sp", "--separator", ";"};
}

void SpaceTree::add(const QByteArray &output) {
  qsizetype start = 0;
  if (!mPending.isEmpty()) {
    const qsizetype nl = output.indexOf('\n');
    if (nl < 0) {
      mPending += output;
      return;
    }
    mPending += QByteArrayView(output).first(nl);
    addLine(mPending);
    mPending.clear();
    start = nl + 1;
  }
  qsizetype nl;
  while ((nl = output.indexOf('\n', start)) != -1) {
    addLine(QByteArrayView(output).sliced(start, nl - start));
    start = nl + 1;
  }
  mPending = output.sliced(start);
}

void SpaceTree::finish() {
  if (!mPending.isEmpty()) {
    addLine(mPending);
    mPending.clear();
  }
}

// "12345;Photos/Trips/a.jpg"; -1 for a file without a size (Google Docs)
void SpaceTree::addLine(QByteArrayView line) {
  if (line.endsWith('\r')) {
    line.chop(1);
  }
  const qsizetype sep = line.indexOf(';');
  bool ok = false;
  const qint64 size = sep > 0 ? std::max<qint64>(0, line.first(sep).toLongLong(&ok)) : 0;
  const QByteArrayView path = sep > 0 ? line.sliced(sep + 1) : QByteArrayView();
  if (!ok || path.isEmpty() || path.endsWith('/')) {
    return; // the second half of a name with a line break in it
  }
  const qsizetype slash = path.lastIndexOf('/');
  const QByteArrayView dir = slash < 0 ? QByteArrayView() : path.first(slash);
  if (dir != mLastDir) {
    mLast = make(dir);
    mLastDir = dir.toByteArray();
  }
  Folder *f = mLast;
  f->ownSize += size;
  ++f->ownFiles;
  if (size >= LargeSize && (f->large.size() < LargeFiles || size > f->large.last().size)) {
    const auto at = std::upper_bound(f->large.begin(), f->large.end(), size,
                                     [](qint64 s, const File &file) { return s > file.size; });
    f->large.insert(at, File{QString::fromUtf8(path.sliced(slash + 1)), size});
    if (f->large.size() > LargeFiles) {
      f->large.removeLast();
    }
  }
  for (; f; f = f->parent) {
    f->size += size;
    ++f->files;
  }
}

SpaceTree::Folder *SpaceTree::make(QByteArrayView dir) {
  Folder *f = mRoot;
  while (!dir.isEmpty()) {
    const qsizetype slash = dir.indexOf('/');
    const QString name = QString::fromUtf8(slash < 0 ? dir : dir.first(slash));
    dir = slash < 0 ? QByteArrayView() : dir.sliced(slash + 1);
    Folder *&child = f->folders[name];
    if (!child) {
      mAll.push_back(std::make_unique<Folder>());
      child = mAll.back().get();
      child->name = name;
      child->parent = f;
    }
    f = child;
  }
  return f;
}

const SpaceTree::Folder *SpaceTree::folder(const QString &path) const {
  const Folder *f = mRoot;
  const QStringList parts = path.split('/', Qt::SkipEmptyParts);
  for (const QString &part : parts) {
    f = f->folders.value(part);
    if (!f) {
      return nullptr;
    }
  }
  return f;
}

QString SpaceTree::path(const Folder *folder) {
  QStringList parts;
  for (; folder && folder->parent; folder = folder->parent) {
    parts.prepend(folder->name);
  }
  return parts.join('/');
}

QList<SpaceTree::Entry> SpaceTree::entries(const Folder *folder) {
  QList<Entry> out;
  out.reserve(folder->folders.size() + folder->large.size() + 1);
  for (const Folder *f : folder->folders) {
    out << Entry{Entry::SubFolder, f->name, f->size, f->files};
  }
  qint64 other = folder->ownSize;
  for (const File &f : folder->large) {
    out << Entry{Entry::LargeFile, f.name, f.size, 1};
    other -= f.size;
  }
  const qint64 rest = folder->ownFiles - folder->large.size();
  if (rest > 0) {
    out << Entry{Entry::OtherFiles, QString(), other, rest};
  }
  std::sort(out.begin(), out.end(), [](const Entry &a, const Entry &b) {
    return a.size != b.size ? a.size > b.size : a.name.localeAwareCompare(b.name) < 0;
  });
  return out;
}
