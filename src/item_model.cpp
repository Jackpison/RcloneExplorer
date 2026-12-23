#include "item_model.h"
#include "natural_sort.h"
#include "file_names.h"
#include "file_icons.h"
#include "theme.h"
#include "rclone_output.h"
#include "utils.h"
#include <algorithm>

namespace {
static void advanceSpinner(QString &text) {
  int spinnerPos = (int)((size_t)text.length() - 2);
  QChar current = text[spinnerPos];
  static const QChar spinner[] = {'-', '\\', '|', '/'};
  size_t spinnerCount = sizeof(spinner) / sizeof(*spinner);
  const QChar *found = std::find(spinner, spinner + spinnerCount, current);
  size_t idx = found - spinner;
  size_t next = idx == spinnerCount - 1 ? 0 : idx + 1;
  text[spinnerPos] = spinner[next];
}

QString getNiceSize(quint64 size) {
  if (size == 1) {
    return QObject::tr("1 byte");
  }
  // "6.7 MB" style, as in Windows 11 File Explorer details view
  return QLocale().formattedDataSize(qint64(size), 1,
                                     QLocale::DataSizeTraditionalFormat);
}
} // namespace

// Friendly type name, as in File Explorer's "Type" column.
QString typeName(const Item *item) {
  if (item->isFolder) {
    return QObject::tr("Folder");
  }
  if (!item->typeCache.isEmpty()) {
    return item->typeCache;
  }
  static const QHash<QString, const char *> names = [] {
    QHash<QString, const char *> m;
    auto add = [&](std::initializer_list<const char *> exts, const char *name) {
      for (auto e : exts) m.insert(e, name);
    };
    add({"jpg", "jpeg", "png", "gif", "bmp", "webp", "heic", "heif", "tif", "tiff",
         "avif", "ico", "svg", "raw", "cr2", "nef", "arw", "dng"}, "Image");
    add({"mp4", "mkv", "mov", "avi", "wmv", "webm", "m4v", "mpg", "mpeg", "flv",
         "3gp", "ts"}, "Video");
    add({"mp3", "flac", "wav", "aac", "ogg", "m4a", "wma", "opus", "aiff"}, "Audio");
    add({"zip", "7z", "rar", "tar", "gz", "bz2", "xz", "zst", "tgz", "cab"}, "Archive");
    add({"iso", "img", "vhd", "vhdx", "vmdk"}, "Disk image");
    add({"pdf"}, "PDF document");
    add({"doc", "docx", "odt", "rtf", "pages"}, "Document");
    add({"xls", "xlsx", "xlsm", "ods", "csv", "tsv"}, "Spreadsheet");
    add({"ppt", "pptx", "odp", "key"}, "Presentation");
    add({"txt", "md", "log", "nfo"}, "Text");
    add({"ini", "cfg", "conf", "json", "xml", "yml", "yaml", "toml"}, "Settings / data");
    add({"c", "cpp", "h", "hpp", "cs", "py", "js", "ts", "tsx", "jsx", "java", "go",
         "rs", "rb", "php", "html", "css", "sh", "ps1", "bat", "cmd", "sql", "kt",
         "swift", "lua"}, "Source code");
    add({"exe", "msi", "msix", "appx", "apk", "dmg", "deb", "rpm", "appimage"}, "Program / installer");
    add({"ttf", "otf", "woff", "woff2"}, "Font");
    return m;
  }();
  const QString ext = fileExtension(item->name).toLower();
  QString result;
  if (ext.isEmpty()) {
    result = QObject::tr("File");
  } else {
    auto it = names.find(ext);
    result = it != names.end() ? QObject::tr(it.value())
                               : QObject::tr("%1 file").arg(ext.toUpper());
  }
  item->typeCache = result;
  return result;
}

QString extensionOf(const Item *item) {
  return item->isFolder ? QString() : fileExtension(item->name).toLower();
}

class ItemSorter {
public:
  inline ItemSorter(int column, Qt::SortOrder order)
      : mColumn(column), mOrder(order) {
    mCompare.setNumericMode(true);
  }

  // Locale-aware where the platform can order numbers ("2" before "10"),
  // otherwise (some Linux setups) our own natural order.
  int compareNames(const QString &a, const QString &b) const {
    static const bool numeric = [] {
      QCollator c;
      c.setNumericMode(true);
      return c.compare(QStringLiteral("file2"), QStringLiteral("file10")) < 0;
    }();
    return numeric ? mCompare.compare(a, b) : naturalCompare(a, b);
  }

  bool operator()(const Item *a, const Item *b) const {
    switch (mColumn) {
    case 0:
      if (a->isFolder != b->isFolder) {
        return a->isFolder;
      }
      return mOrder == Qt::AscendingOrder
                 ? compareNames(a->name, b->name) < 0
                 : compareNames(b->name, a->name) < 0;

    case 1:
      if (a->isFolder != b->isFolder) {
        return a->isFolder;
      }
      if (a->size == b->size) {
        return mOrder == Qt::AscendingOrder
                   ? compareNames(a->name, b->name) < 0
                   : compareNames(b->name, a->name) < 0;
      }
      return mOrder == Qt::AscendingOrder ? a->size < b->size
                                          : b->size < a->size;

    case 2:
      if (a->isFolder != b->isFolder) {
        return a->isFolder;
      }
      if (a->modified == b->modified) {
        return mOrder == Qt::AscendingOrder
                   ? compareNames(a->name, b->name) < 0
                   : compareNames(b->name, a->name) < 0;
      }
      return mOrder == Qt::AscendingOrder ? a->modified < b->modified
                                          : b->modified < a->modified;

    case 3: // type
    case 4: // extension
    case 5: { // path
      if (a->isFolder != b->isFolder) {
        return a->isFolder;
      }
      const QString ka = mColumn == 3 ? typeName(a) : mColumn == 4 ? extensionOf(a) : (a->parent ? a->parent->path.path() : QString());
      const QString kb = mColumn == 3 ? typeName(b) : mColumn == 4 ? extensionOf(b) : (b->parent ? b->parent->path.path() : QString());
      if (ka == kb) {
        return mOrder == Qt::AscendingOrder ? compareNames(a->name, b->name) < 0
                                            : compareNames(b->name, a->name) < 0;
      }
      return mOrder == Qt::AscendingOrder ? compareNames(ka, kb) < 0
                                          : compareNames(kb, ka) < 0;
    }
    }
    return false;
  }

private:
  QCollator mCompare;
  int mColumn;
  Qt::SortOrder mOrder;
};

ItemModel::ItemModel(const QString &remote, QObject *parent)
    : QAbstractItemModel(parent), mRemote(remote) {
  for (int px : {16, 20, 24, 32, 40, 48, 64, 96, 128, 256}) {
    const QString file = QString(":/drive/drive-%1.png").arg(px);
    mDriveIcon.addFile(file, QSize(px, px));
    // as drawn when the row is selected too, not tinted with the selection colour
    mDriveIcon.addFile(file, QSize(px, px), QIcon::Selected);
  }
  mFolderIcon = FileIcons::icon(QString(), true);

  auto settings = GetSettings();
  mFolderIcons = settings->value("Settings/showFolderIcons", true).toBool();
  mFileIcons = settings->value("Settings/showFileIcons", true).toBool();

  mRoot = new Item();
  mRoot->isFolder = true;
  mRoot->state = Item::Ready;
}

ItemModel::~ItemModel() {
  mPendingLoads.clear();
  mPendingSizes.clear();
  const QList<Item *> loadingItems = mLoads.keys();
  for (Item *item : loadingItems) {
    cancelLoad(item, true);
  }
  const QList<QProcess *> sizeRuns = mSizeRuns;
  mSizeRuns.clear();
  mActiveSizes = 0;
  for (QProcess *p : sizeRuns) {
    p->disconnect(this);
    if (p->state() != QProcess::NotRunning) {
      p->kill();
      p->waitForFinished(2000);
    }
    delete p;
  }
  delete mRoot;
}

const QDir &ItemModel::path(const QModelIndex &index) const {
  return get(index)->path;
}

bool ItemModel::isLoading(const QModelIndex &index) const {
  if (!index.isValid()) {
    return false;
  }
  const Item *item = get(index);
  return item->parent && item->parent->isLoading();
}

void ItemModel::refresh(const QModelIndex &index) {
  Item *item = get(index);
  Item *folderItem = item->isFolder ? item : item->parent;
  if (!folderItem || folderItem->isLoading()) {
    return;
  }
  load(item->isFolder ? index : index.parent(), folderItem);
}

void ItemModel::rename(const QModelIndex &index, const QString &name) {
  if (!index.isValid()) {
    return;
  }
  Item *item = get(index);
  if (!item->parent) {
    return;
  }
  item->name = name;
  item->typeCache.clear();
  item->path.setPath(item->parent->path.filePath(item->name));
  std::function<void(Item *)> updateChildPaths = [&](Item *node) {
    for (Item *child : std::as_const(node->childs)) {
      if (child->state != Item::Special) {
        child->path.setPath(node->path.filePath(child->name));
        if (child->isFolder) {
          updateChildPaths(child);
        }
      }
    }
  };
  if (item->isFolder) {
    updateChildPaths(item);
  }
  emit dataChanged(index, index.siblingAtColumn(columnCount(QModelIndex()) - 1),
                   QVector<int>{Qt::DisplayRole});
}

bool ItemModel::isTopLevel(const QModelIndex &index) const {
  return get(index)->parent == mRoot;
}

bool ItemModel::isFolder(const QModelIndex &index) const {
  return get(index)->isFolder;
}

bool ItemModel::needsLoad(const QModelIndex &index) const {
  const Item *item = get(index);
  return item->isFolder && item->state == Item::Unknown;
}

bool ItemModel::isFolderLoading(const QModelIndex &index) const {
  return index.isValid() && get(index)->isLoading();
}

void ItemModel::startOrQueueLoad(const std::shared_ptr<bool> &active,
                                 const std::shared_ptr<bool> &started,
                                 const std::function<void()> &start) {
  if (!*active) {
    return;
  }
  if (mActiveLoads < kMaxParallelLoads) {
    *started = true;
    ++mActiveLoads;
    start();
  } else {
    mPendingLoads.append({active, started, start});
  }
}

void ItemModel::pumpPendingLoads() {
  if (mLoadPumpScheduled) {
    return;
  }
  mLoadPumpScheduled = true;
  QTimer::singleShot(0, this, [this]() {
    mLoadPumpScheduled = false;
    while (mActiveLoads < kMaxParallelLoads && !mPendingLoads.isEmpty()) {
      PendingLoad next = mPendingLoads.takeFirst();
      if (!next.active || !*next.active) {
        continue;
      }
      *next.started = true;
      ++mActiveLoads;
      next.start();
    }
  });
}

void ItemModel::scheduleSizePump() {
  if (mSizePumpScheduled) {
    return;
  }
  mSizePumpScheduled = true;
  QTimer::singleShot(0, this, [this]() {
    mSizePumpScheduled = false;
    startNextSize();
  });
}

void ItemModel::cancelLoad(Item *item, bool waitForProcess) {
  auto it = mLoads.find(item);
  if (it == mLoads.end()) {
    return;
  }
  LoadHandle h = it.value();
  mLoads.erase(it);
  if (h.active) {
    *h.active = false;
  }
  if (h.timer) {
    h.timer->stop();
    h.timer->deleteLater();
  }
  if (h.ls) {
    QProcess *p = h.ls;
    p->disconnect(this);
    if (p->state() != QProcess::NotRunning) {
      p->kill();
      if (waitForProcess) {
        p->waitForFinished(2000);
        delete p;
      } else {
        QObject::connect(
            p,
            static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(
                &QProcess::finished),
            p, &QObject::deleteLater);
      }
    } else {
      p->deleteLater();
    }
  }
  if (h.accounted && !*h.accounted) {
    *h.accounted = true;
    if (h.started && *h.started && mActiveLoads > 0) {
      --mActiveLoads;
      if (!waitForProcess) {
        pumpPendingLoads();
      }
    }
  }
}

void ItemModel::cancelSubtree(Item *root, bool waitForProcess) {
  if (!root) {
    return;
  }
  cancelLoad(root, waitForProcess);
  for (Item *child : std::as_const(root->childs)) {
    cancelSubtree(child, waitForProcess);
  }
}

void ItemModel::loadFinished() {
  if (mActiveLoads > 0) {
    --mActiveLoads;
  }
  pumpPendingLoads();
}

void ItemModel::setShowFolderSizes(bool on) {
  if (mShowFolderSizes == on) {
    return;
  }
  mShowFolderSizes = on;
  if (on) {
    // the folders already listed; the ones listed later are queued as they come
    std::function<void(const QModelIndex &, Item *)> walk =
        [&](const QModelIndex &index, Item *folder) {
          if (folder->state != Item::Ready) {
            return;
          }
          queueFolderSizes(index, folder);
          for (int i = 0; i < folder->childs.count(); ++i) {
            Item *child = folder->childs[i];
            if (child->isFolder && child->state == Item::Ready) {
              walk(createIndex(i, 0, child), child);
            }
          }
        };
    for (int i = 0; i < mRoot->childs.count(); ++i) {
      walk(createIndex(i, 0, mRoot->childs[i]), mRoot->childs[i]);
    }
    return;
  }
  // Off: stop the runs, forget what is waiting, and clear the column (the
  // sizes also go out of date while they are not shown).
  mPendingSizes.clear();
  const QList<QProcess *> runs = mSizeRuns;
  mSizeRuns.clear();
  mActiveSizes = 0;
  for (QProcess *p : runs) {
    p->disconnect(this);
    if (p->state() != QProcess::NotRunning) {
      QObject::connect(
          p,
          static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(
              &QProcess::finished),
          p, &QObject::deleteLater);
      p->kill();
    } else {
      p->deleteLater();
    }
  }
  std::function<void(Item *)> clear = [&](Item *folder) {
    for (int i = 0; i < folder->childs.count(); ++i) {
      Item *child = folder->childs[i];
      if (child->isFolder && child->sizeState != Item::SizeUnknown) {
        child->sizeState = Item::SizeUnknown;
        child->size = 0;
        const QModelIndex cell = createIndex(i, 1, child);
        emit dataChanged(cell, cell, QVector<int>{Qt::DisplayRole});
      }
      if (child->isFolder) {
        clear(child);
      }
    }
  };
  clear(mRoot);
}

void ItemModel::queueFolderSizes(const QModelIndex &parent, Item *folder) {
  if (!mShowFolderSizes) {
    return;
  }
  for (int i = 0; i < folder->childs.count(); ++i) {
    Item *child = folder->childs[i];
    if (child->isFolder && child->state != Item::Special &&
        child->sizeState == Item::SizeUnknown) {
      child->sizeState = Item::SizeQueued;
      const QModelIndex cell = index(i, 1, parent);
      emit dataChanged(cell, cell, QVector<int>{Qt::DisplayRole});
      mPendingSizes.append(QPersistentModelIndex(index(i, 0, parent)));
    }
  }
  startNextSize();
}

void ItemModel::startNextSize() {
  while (mActiveSizes < kMaxParallelSizes && !mPendingSizes.isEmpty()) {
    const QPersistentModelIndex target = mPendingSizes.takeFirst();
    if (!target.isValid()) {
      continue; // the folder went away (deleted, or its parent reloaded)
    }
    Item *item = get(target);
    if (!item->isFolder || item->sizeState != Item::SizeQueued) {
      continue;
    }
    auto *p = new QProcess(this);
    mSizeRuns.append(p);
    ++mActiveSizes;
    auto done = [this, p, target]() {
      if (!mSizeRuns.removeOne(p)) {
        return; // stopped already
      }
      --mActiveSizes;
      p->deleteLater();
      if (target.isValid()) {
        Item *folder = get(target);
        if (folder->isFolder) {
          bool ok = p->exitStatus() == QProcess::NormalExit && p->exitCode() == 0;
          // {"count":12,"bytes":3456,"sizeless":0}
          const QJsonObject o = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
          const qint64 bytes = o.value(QLatin1String("bytes")).toInteger(-1);
          ok = ok && bytes >= 0;
          folder->size = ok ? quint64(bytes) : 0;
          folder->sizeState = ok ? Item::SizeKnown : Item::SizeUnknown;
          const QModelIndex cell = target.sibling(target.row(), 1);
          emit dataChanged(cell, cell, QVector<int>{Qt::DisplayRole});
        }
      }
      scheduleSizePump();
    };
    QObject::connect(p,
                     static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(
                         &QProcess::finished),
                     this, done);
    QObject::connect(p, &QProcess::errorOccurred, this,
                     [done](QProcess::ProcessError e) {
                       if (e == QProcess::FailedToStart) {
                         done();
                       }
                     });
    UseRclonePassword(p);
    p->start(GetRclone(),
             QStringList() << "size" << "--json" << GetRcloneConf()
                           << GetDriveSharedWithMe() << GetShowHidden()
                           << GetDefaultRcloneOptionsList()
                           << mRemote + ":" + item->path.path(),
             QIODevice::ReadOnly);
  }
}

QModelIndex ItemModel::addRoot(const QString &name, const QString &path) {
  emit layoutAboutToBeChanged();

  Item *item = new Item();
  item->isFolder = true;
  item->name = name;
  item->path.setPath(path);
  item->parent = mRoot;
  mRoot->childs.append(item);

  emit layoutChanged();

  return createIndex(item->num(), 0, item);
}

QModelIndex ItemModel::index(int row, int column,
                             const QModelIndex &parent) const {
  if (!hasIndex(row, column, parent)) {
    return QModelIndex();
  }

  Item *item = get(parent);
  return createIndex(row, column, item->childs[row]);
}

QModelIndex ItemModel::parent(const QModelIndex &index) const {
  if (!index.isValid()) {
    return QModelIndex();
  }

  Item *child = get(index);
  if (child->parent == mRoot) {
    return QModelIndex();
  }

  return createIndex(child->parent->num(), 0, child->parent);
}

bool ItemModel::hasChildren(const QModelIndex &parent) const {
  Item *item = get(parent);
  if (item->isFolder) {
    if (item->state == Item::Ready) {
      return !item->childs.isEmpty();
    }
    return true;
  }
  return false;
}

int ItemModel::rowCount(const QModelIndex &parent) const {
  return get(parent)->childs.count();
}

bool ItemModel::canFetchMore(const QModelIndex &parent) const { return needsLoad(parent); }

void ItemModel::fetchMore(const QModelIndex &parent) {
  if (needsLoad(parent)) {
    load(parent, get(parent));
  }
}

int ItemModel::columnCount(const QModelIndex &parent) const {
  Q_UNUSED(parent);
  return 6; // Name, Size, Modified, Type, Extension, Path
}

void ItemModel::sort(int column, Qt::SortOrder order) {
  mSortColumn = column;
  mSortOrder = order;
  sort(QModelIndex(), mRoot);
}

QVariant ItemModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid()) {
    return QVariant();
  }

  const Item *item = get(index);

  if (role == Qt::DecorationRole && index.column() == 0) {
    if (item->state == Item::Special) {
      return QIcon();
    }

    if (item->isFolder) {
      if (mFolderIcons) {
        return item->parent == mRoot ? mDriveIcon : mFolderIcon;
      }
      return QIcon();
    }

    if (mFileIcons) {
      // Icons are drawn from bundled SVGs and cached per file type, so they
      // are available immediately: no background loading needed.
      return FileIcons::icon(item->name, false);
    }

    return QIcon();
  }

  if (role == Qt::TextAlignmentRole) {
    if (index.column() == 1) {
      return int(Qt::AlignRight | Qt::AlignVCenter);
    }
    return QVariant();
  }

  if (role == Qt::DisplayRole) {
    switch (index.column()) {
    case 0:
      return item->name;
    case 1:
      if (item->state == Item::Special) {
        return QString();
      } else if (item->isFolder) {
        switch (item->sizeState) {
        case Item::SizeKnown:
          return getNiceSize(item->size);
        case Item::SizeQueued:
          return QStringLiteral("\u2026"); // being worked out
        default:
          return QString();
        }
      } else {
        return getNiceSize(item->size);
      }
    case 2:
      return item->modified;
    case 3:
      return item->state == Item::Special ? QString() : typeName(item);
    case 4:
      return item->state == Item::Special ? QString() : extensionOf(item);
    case 5: {
      if (item->state == Item::Special) {
        return QString();
      }
      QString folder = item->parent ? item->parent->path.path() : QString();
      return folder.isEmpty() ? QStringLiteral("/") : folder;
    }
    }
  }
  return QVariant();
}

QVariant ItemModel::headerData(int section, Qt::Orientation orientation,
                               int role) const {
  if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
    switch (section) {
    case 0:
      return tr("Name");
    case 1:
      return tr("Size");
    case 2:
      return tr("Modified");
    case 3:
      return tr("Type");
    case 4:
      return tr("Extension");
    case 5:
      return tr("Path");
    }
  }

  return QVariant();
}

bool ItemModel::removeRows(int row, int count, const QModelIndex &parent) {
  if (count <= 0 || row < 0 || !hasIndex(row, 0, parent)) {
    return false;
  }

  Item *item = get(parent);
  if (row > item->childs.count() - count) {
    return false;
  }
  for (int i = row; i < row + count; ++i) {
    if (item->childs.at(i)->state == Item::Special) {
      return false;
    }
  }

  emit beginRemoveRows(parent, row, row + count - 1);

  for (int i = row; i < row + count; i++) {
    Item *node = item->childs.at(i);
    cancelSubtree(node);
    delete node;
  }
  item->childs.remove(row, count);

  emit endRemoveRows();

  return true;
}

Qt::ItemFlags ItemModel::flags(const QModelIndex &index) const {
  Qt::ItemFlags defaultFlags = QAbstractItemModel::flags(index);

  // also the empty area below the last row of the Details view: a drop there
  // goes to the top folder (dropMimeData)
  if (index.isValid() && get(index)->state == Item::Special) {
    // the "Loading..." line can be neither selected nor worked on
    return Qt::ItemIsDropEnabled | (defaultFlags & ~Qt::ItemIsSelectable);
  }
  return Qt::ItemIsDropEnabled | defaultFlags;
}

bool ItemModel::isSpecial(const QModelIndex &index) const {
  return index.isValid() && get(index)->state == Item::Special;
}

bool ItemModel::canDropMimeData(const QMimeData *data, Qt::DropAction action,
                                int row, int column,
                                const QModelIndex &parent) const {
  Q_UNUSED(row);
  Q_UNUSED(column);
  Q_UNUSED(parent);

  if (action != Qt::CopyAction && action != Qt::MoveAction) {
    return false;
  }

  if (!data || !data->hasUrls()) {
    return false;
  }
  // only files on this computer: not web links, phones or items inside a zip
  const auto urls = data->urls();
  for (const QUrl &url : urls) {
    if (!url.isLocalFile() || url.toLocalFile().isEmpty()) {
      return false;
    }
  }
  return !urls.isEmpty();
}

bool ItemModel::dropMimeData(const QMimeData *data, Qt::DropAction action,
                             int row, int column, const QModelIndex &parent) {
  if (!canDropMimeData(data, action, row, column, parent)) {
    return false;
  }

  QStringList paths;
  for (const QUrl &url : data->urls()) {
    paths << url.toLocalFile();
  }
  // below the last row of the Details view: the top folder
  QModelIndex target = parent.isValid() ? parent : index(0, 0, QModelIndex());
  if (!target.isValid()) {
    return false;
  }
  if (!get(target)->isFolder) {
    target = target.parent(); // on a file, or on "loading": its folder
  }
  emit drop(paths, get(target)->path.path());

  // Nothing is accepted here: the upload starts later (the file manager must
  // not wait for our dialog), and a "move" answer would let it delete the
  // originals before they are uploaded.
  return false;
}

Item *ItemModel::get(const QModelIndex &index) const {
  return index.isValid() ? static_cast<Item *>(index.internalPointer()) : mRoot;
}

void ItemModel::load(const QPersistentModelIndex &parentIndex, Item *parent) {
  if (auto it = mLoads.find(parent); it != mLoads.end()) {
    Item *prevLoading = it.value().loading;
    cancelLoad(parent);
    const int row = prevLoading ? parent->childs.indexOf(prevLoading) : -1;
    if (row >= 0) {
      emit beginRemoveRows(parentIndex, row, row);
      delete parent->childs.takeAt(row);
      emit endRemoveRows();
    }
  }
  // One `rclone lsjson` call lists folders and files together (previously
  // two separate rclone runs, lsd + lsl, each listing the folder again).
  auto ls = new QProcess(this);

  auto cache = std::make_shared<QVector<Item *>>();
  auto active = std::make_shared<bool>(true);
  auto started = std::make_shared<bool>(false);
  auto accounted = std::make_shared<bool>(false);

  Item *loading = new Item();
  loading->state = Item::Special;
  loading->name = "... loading [-]";
  loading->parent = parent;

  QTimer *timer = new QTimer(this);
  mLoads.insert(parent, LoadHandle{ls, timer, loading, active, started, accounted});

  QObject::connect(timer, &QTimer::timeout, this, [=, this]() {
    if (!*active) {
      timer->stop();
      return;
    }
    const int row = loading->num();
    if (row < 0) {
      return;
    }
    advanceSpinner(loading->name);
    auto loadingIndex = createIndex(row, 0, loading);
    emit dataChanged(loadingIndex, loadingIndex, QVector<int>{Qt::DisplayRole});
  });

  auto release = [=, this]() {
    if (!*accounted) {
      *accounted = true;
      if (*started) {
        loadFinished();
      }
    }
  };

  auto rcloneFinished = [=, this](bool failedToStart) {
    if (!*active) {
      return;
    }
    *active = false;
    mLoads.remove(parent);
    release();
    timer->stop();
    timer->deleteLater();
    ls->deleteLater();

    bool parsed = false;
    const auto entries =
        failedToStart ? QVector<RcloneOutput::ListEntry>()
                      : RcloneOutput::parseLsJson(ls->readAllStandardOutput(), &parsed);
    const bool listed = !failedToStart && parsed &&
                        ls->exitStatus() == QProcess::NormalExit &&
                        ls->exitCode() == 0;
    if (!listed) {
      // Offline, an expired login...: keep what was shown and say why,
      // instead of making the folder look empty.
      parent->state = Item::Ready;
      const int row = parent->childs.indexOf(loading);
      if (row >= 0) {
        emit beginRemoveRows(parentIndex, row, row);
        delete parent->childs.takeAt(row);
        emit endRemoveRows();
      }
      QString error;
      if (failedToStart) {
        error = tr("rclone could not be started.");
      } else {
        const QStringList lines =
            QString::fromUtf8(ls->readAllStandardError()).split('\n', Qt::SkipEmptyParts);
        static const QRegularExpression stamp(R"(^\d{4}/\d\d/\d\d \d\d:\d\d:\d\d \w+\s*: )");
        for (auto it = lines.crbegin(); it != lines.crend() && error.isEmpty(); ++it) {
          error = it->trimmed().remove(stamp);
        }
        // "Failed to lsjson with 2 errors: last error was: error in ListJSON:
        // directory not found" says no more than "directory not found"
        static const QRegularExpression wrapper(
            R"(^(Failed to \w+( with \d+ errors?)?: )?(last error was: )?(error in \w+: )?)");
        error.remove(wrapper);
      }
      emit loadFailed(mRemote + ":" + parent->path.path(),
                      error.isEmpty() ? tr("rclone could not list it.") : error);
      return;
    }

    for (const auto &e : entries) {
      Item *child = new Item();
      child->parent = parent;
      child->isFolder = e.isDir;
      child->name = e.name;
      child->modified = e.modified;
      child->size = e.size;
      cache->append(child);
    }
    parent->state = Item::Ready;
    emit loadSucceeded(mRemote + ":" + parent->path.path());

    QHash<QString, int> existing;
    int shown = 0;
    for (int i = 0; i < parent->childs.count(); i++) {
      if (parent->childs[i] != loading) {
        existing.insert(parent->childs[i]->name, i);
        ++shown;
      }
    }

    // Some providers (Google Drive) allow several items with the same name in
    // one folder. Matching by name cannot tell them apart, and every reload
    // used to add another copy of the extra ones. When names are not unique,
    // start from scratch for this folder instead.
    bool ambiguous = existing.size() != shown;
    QSet<QString> names;
    for (const Item *item : std::as_const(*cache)) {
      if (names.contains(item->name)) {
        ambiguous = true;
        break;
      }
      names.insert(item->name);
    }
    // Removes the rows `gone` picks, a run of neighbours at a time: one by
    // one took minutes in a folder of tens of thousands of files, with the
    // window frozen meanwhile.
    auto removeRows = [this, &parentIndex, parent](const std::function<bool(Item *)> &gone) {
      for (int end = parent->childs.count(); end > 0;) {
        if (!gone(parent->childs[end - 1])) {
          --end;
          continue;
        }
        int first = end - 1;
        while (first > 0 && gone(parent->childs[first - 1])) {
          --first;
        }
        emit beginRemoveRows(parentIndex, first, end - 1);
        for (int k = first; k < end; ++k) {
          cancelSubtree(parent->childs[k]);
          delete parent->childs[k];
        }
        parent->childs.erase(parent->childs.begin() + first, parent->childs.begin() + end);
        emit endRemoveRows();
        end = first;
      }
    };

    if (ambiguous) {
      removeRows([loading](Item *item) { return item != loading; });
      existing.clear();
    }

    QVector<Item *> todo;

    bool modified = false;
    for (auto &item : *cache) {
      auto it = existing.find(item->name);
      if (it == existing.end()) {
        item->path.setPath(parent->path.filePath(item->name));
        todo.append(item);
        item = nullptr;
      } else {
        Item *old = parent->childs[it.value()];
        // A folder's size is worked out separately (lsjson has none): it is
        // worked out again, as what is inside may have changed.
        const bool staleSize = old->isFolder && old->sizeState == Item::SizeKnown;
        const bool changed = old->isFolder != item->isFolder ||
                             old->modified != item->modified ||
                             (!old->isFolder && old->size != item->size);
        if (staleSize || changed) {
          const bool turnedIntoFile = old->isFolder && !item->isFolder;
          if (turnedIntoFile && !old->childs.isEmpty()) {
            const QModelIndex oldIdx = createIndex(it.value(), 0, old);
            emit beginRemoveRows(oldIdx, 0, old->childs.count() - 1);
            for (Item *c : std::as_const(old->childs)) {
              cancelSubtree(c);
              delete c;
            }
            old->childs.clear();
            emit endRemoveRows();
          }
          if (changed) {
            if (!old->isLoading() || turnedIntoFile) {
              if (turnedIntoFile) {
                cancelLoad(old);
              }
              old->state = Item::Unknown;
            }
            modified = true;
          }
          old->isFolder = item->isFolder;
          old->modified = item->modified;
          old->size = item->size;
          if (staleSize || !old->isFolder) {
            old->sizeState = Item::SizeUnknown;
          }
          emit dataChanged(createIndex(it.value(), 0, old),
                           createIndex(it.value(), columnCount(QModelIndex()) - 1, old),
                           QVector<int>{Qt::DisplayRole});
        }
        existing.erase(it);
      }
    }

    qDeleteAll(*cache);

    removeRows([loading, &existing](Item *item) {
      return item == loading || existing.contains(item->name);
    });

    if (!todo.isEmpty()) {
      modified = true;
      emit beginInsertRows(parentIndex, parent->childs.count(),
                           parent->childs.count() + todo.count() - 1);
      parent->childs += todo;
      emit endInsertRows();
    }

    if (modified) {
      sort(parentIndex, parent);
    }
    queueFolderSizes(parentIndex, parent);
  };

  QObject::connect(ls,
                   static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(
                       &QProcess::finished),
                   this, [rcloneFinished](int, QProcess::ExitStatus) {
                     rcloneFinished(false);
                   });

  parent->state = Item::Loading2;

  emit beginInsertRows(parentIndex, 0, 0);
  parent->childs.prepend(loading);
  emit endInsertRows();

  timer->start(100);
  // a process that cannot even start never reports "finished"
  QObject::connect(ls, &QProcess::errorOccurred, this,
                   [rcloneFinished](QProcess::ProcessError e) {
                     if (e == QProcess::FailedToStart) {
                       rcloneFinished(true);
                     }
                   });
  startOrQueueLoad(active, started, [=, this]() {
    if (!*active) {
      return;
    }
    UseRclonePassword(ls);
    ls->setProcessChannelMode(QProcess::SeparateChannels);
    const QString rel = parent->path.path();
    ls->start(GetRclone(),
              QStringList() << "lsjson" << "--no-mimetype"
                            << GetRcloneConf() << GetDriveSharedWithMe()
                            << GetShowHidden() << GetDefaultRcloneOptionsList()
                            << mRemote + ":" + (rel == "." ? QString() : rel),
              QIODevice::ReadOnly);
  });
}

void ItemModel::sortRecursive(Item *item, const ItemSorter &sorter) {
  std::sort(item->childs.begin(), item->childs.end(), sorter);

  for (auto child : item->childs) {
    sortRecursive(child, sorter);
  }
}

void ItemModel::sort(const QModelIndex &parent, Item *item) {
  if (item->childs.isEmpty()) {
    return;
  }

  Q_UNUSED(parent);
  QList<QPersistentModelIndex> parents;
  emit layoutAboutToBeChanged(parents, QAbstractItemModel::VerticalSortHint);

  QModelIndexList oldList = persistentIndexList();
  QVector<QPair<Item *, int>> oldNodes;
  oldNodes.reserve(oldList.count());
  for (const auto &index : oldList) {
    oldNodes.append(qMakePair(get(index), index.column()));
  }

  ItemSorter sorter(mSortColumn, mSortOrder);
  sortRecursive(item, sorter);

  QModelIndexList newList;
  newList.reserve(oldNodes.size());
  for (const auto &node : oldNodes) {
    Item *child = node.first;
    int column = node.second;
    int row = child->num();
    newList.append(createIndex(row, column, child));
  }

  changePersistentIndexList(oldList, newList);

  emit layoutChanged(parents, QAbstractItemModel::VerticalSortHint);
}
