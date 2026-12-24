#pragma once

#include "pch.h"

struct Item {
  Item() {}

  ~Item() { qDeleteAll(childs); }

  bool isLoading() const { return state == Loading1 || state == Loading2; }

  // Row of this item in its parent. The last known row is remembered and
  // verified, so repeated lookups are O(1) instead of a linear search (which
  // made big folders quadratic).
  int num() const {
    Q_ASSERT(parent);
    const auto &siblings = parent->childs;
    if (rowHint >= 0 && rowHint < siblings.size() && siblings[rowHint] == this) {
      return rowHint;
    }
    rowHint = int(siblings.indexOf(const_cast<Item *>(this)));
    return rowHint;
  }

  Item *parent = nullptr;

  enum State { Unknown, Loading1, Loading2, Ready, Special };

  State state = Unknown;
  bool isFolder = false;
  bool isDeleted = false;
  QString name;
  QDir path;
  QString modified;
  quint64 size = 0;
  // Folders: rclone lsjson gives no size, so it is worked out on request
  // (`rclone size`) and shown in the Size column once known.
  enum SizeState { SizeUnknown, SizeQueued, SizeKnown };
  SizeState sizeState = SizeUnknown;

  QVector<Item *> childs;

  mutable int rowHint = -1;
  mutable QString typeCache; // "Image", "PDF document", ... filled on first use
};

class ItemSorter;

class ItemModel : public QAbstractItemModel {
  Q_OBJECT
public:
  ItemModel(const QString &remote, QObject *parent);
  ~ItemModel();

  const QDir &path(const QModelIndex &index) const;
  bool isLoading(const QModelIndex &index) const;
  void refresh(const QModelIndex &index);
  void rename(const QModelIndex &index, const QString &name);
  bool isTopLevel(const QModelIndex &index) const;
  bool isFolder(const QModelIndex &index) const;
  // True for a folder whose contents have not been requested yet: rowCount()
  // says 0. fetchMore() starts listing it; the views call that for a folder
  // that is opened. (rowCount() must not: a tree with hidden rows asks for it
  // for every folder it shows.)
  bool needsLoad(const QModelIndex &index) const;
  // True while the folder at `index` is being listed.
  bool isFolderLoading(const QModelIndex &index) const;
  // The "Loading..." line shown while a folder is listed: not a real item.
  bool isSpecial(const QModelIndex &index) const;
  // The item behind an index (size, date, name), for the details pane.
  const Item *item(const QModelIndex &index) const { return get(index); }

  QModelIndex addRoot(const QString &name, const QString &path);

  // Folder sizes in the Size column. With it on, the folders of every folder
  // that is listed get their size worked out in the background, a couple at
  // a time; turning it off stops what has not started yet.
  void setShowFolderSizes(bool on);
  bool showFolderSizes() const { return mShowFolderSizes; }

  QModelIndex index(int row, int column,
                    const QModelIndex &parent) const override;
  QModelIndex parent(const QModelIndex &index) const override;
  bool hasChildren(const QModelIndex &parent) const override;
  int rowCount(const QModelIndex &parent) const override;
  bool canFetchMore(const QModelIndex &parent) const override;
  void fetchMore(const QModelIndex &parent) override;
  int columnCount(const QModelIndex &parent) const override;
  void sort(int column, Qt::SortOrder order) override;
  QVariant data(const QModelIndex &index, int role) const override;
  QVariant headerData(int section, Qt::Orientation orientation,
                      int role) const override;

  bool removeRows(int row, int count, const QModelIndex &parent) override;

  Qt::ItemFlags flags(const QModelIndex &index) const override;

  bool canDropMimeData(const QMimeData *data, Qt::DropAction action, int row,
                       int column, const QModelIndex &parent) const override;
  bool dropMimeData(const QMimeData *data, Qt::DropAction action, int row,
                    int column, const QModelIndex &parent) override;

signals:
  // files or folders from the file manager, dropped on `folder` (the folder's
  // path on the remote, taken at the time of the drop)
  void drop(const QStringList &localPaths, const QString &folder);
  // rclone could not list a folder; what was shown of it is kept
  void loadFailed(const QString &folder, const QString &error);
  void loadSucceeded(const QString &folder); // "remote:path", as above

private:
  Item *mRoot;

  // At most a few `rclone lsjson` runs at once; the rest wait their turn.
  // A big tree (or a provider with rate limits, such as Google Drive) must
  // not be hit by dozens of listings in parallel.
  struct LoadHandle {
    QPointer<QProcess> ls;
    QPointer<QTimer> timer;
    Item *loading = nullptr;
    std::shared_ptr<bool> active;
    std::shared_ptr<bool> started;
    std::shared_ptr<bool> accounted;
  };
  struct PendingLoad {
    std::shared_ptr<bool> active;
    std::shared_ptr<bool> started;
    std::function<void()> start;
  };
  static constexpr int kMaxParallelLoads = 4;
  int mActiveLoads = 0;
  bool mLoadPumpScheduled = false;
  bool mSizePumpScheduled = false;
  QList<PendingLoad> mPendingLoads;
  QHash<Item *, LoadHandle> mLoads;
  void startOrQueueLoad(const std::shared_ptr<bool> &active,
                        const std::shared_ptr<bool> &started,
                        const std::function<void()> &start);
  void loadFinished();
  void pumpPendingLoads();
  void scheduleSizePump();
  void cancelLoad(Item *item, bool waitForProcess = false);
  void cancelSubtree(Item *root, bool waitForProcess = false);

  bool mShowFolderSizes = false;
  static constexpr int kMaxParallelSizes = 2;
  int mActiveSizes = 0;
  QList<QPersistentModelIndex> mPendingSizes;
  QList<QProcess *> mSizeRuns;
  void queueFolderSizes(const QModelIndex &parent, Item *folder);
  void startNextSize();

  QString mRemote;


  bool mFolderIcons;
  bool mFileIcons;

  QIcon mDriveIcon;
  QIcon mFolderIcon;


  int mSortColumn = 0;
  Qt::SortOrder mSortOrder = Qt::AscendingOrder;


  Item *get(const QModelIndex &index) const;
  void load(const QPersistentModelIndex &parentIndex, Item *parent);

  void sortRecursive(Item *item, const ItemSorter &sorter);
  void sort(const QModelIndex &parent, Item *item);
};
