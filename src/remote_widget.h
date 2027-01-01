#pragma once

#include "pch.h"
#include "rclone_commands.h"
#include "ui_remote_widget.h"
#include "vault.h"

class ItemModel;
class DetailsPane;
class ExplainBox;
class VaultBanner;
class TransferDialog;

// A remote's page: a navigation row (Back, Forward, Up, Refresh, the address
// box and the filter), a command row that follows the selection, and the
// folder's contents in Icons or Details view, with a details pane beside it.
//
// The folder you are in (currentFolder) is separate from what is selected:
// both views show that folder's contents, and the buttons work on the
// selection, or on the folder itself when nothing is selected.
class RemoteWidget : public QWidget {
  Q_OBJECT

public:
  RemoteWidget(const QString &remote, bool isLocal,
               bool isGoogle, QWidget *parent = nullptr);
  ~RemoteWidget();

  // Shown under the remote name in the page header (e.g. "drive").
  void setRemoteType(const QString &type);

  // Opens a folder by its path on the remote ("Photos/Trips"; "" = the top).
  // something was added to this "remote:folder"
  void refreshIfShown(const QString &folder);
  void openPath(const QString &path);

  // Files and folders dropped from the file manager into `folder` (its path
  // in the model, "." for the top): the upload dialog, or for several items
  // one question and as few rclone runs as possible.
  void uploadDropped(const QStringList &localPaths, const QString &folder);

  // Cryptomator vaults that are unlocked: "remote:path" and where they are open
  void setOpenVaults(const QHash<QString, QString> &vaults);

  // For the Features page: the tools of the Tools menu for the folder shown,
  // or a line above the files that says how something is done (until closed).
  enum class Tool { Space, Link, Compare, Duplicates };
  void startTool(Tool tool);
  void showTip(const QString &icon, const QString &text);

signals:
  // the folder in front is a vault: unlock it, or open its drive
  void unlockVault(const QString &path);
  void openVault(const QString &path);
  // the vault has to be unlocked before the window knows what to run
  void uploadIntoVault(TransferDialog *dialog);
  void addTransfer(const QString &message, const QString &source,
                   const QString &remote, const QStringList &args);
  // a web link, saved straight to `folder` ("remote:path"); no `name`: the
  // website's own
  // `where` is the folder as people read it
  void downloadLink(const QUrl &url, const QString &name, const QString &folder,
                    const QString &where);
  // `remember`: mount it again when the app starts
  void addMount(const QString &remote, const QString &folder,
                const RcloneCommands::MountOptions &options, bool remember);
  void addStream(const QString &remote, const QString &stream);
  void closeRequested();
  void newTabRequested();
  // "Open in new tab" on a folder: its path on the remote
  void openInNewTab(const QString &path);
  // "Mirror this folder…": its path on the remote
  void mirrorRequested(const QString &path);
  // wants to be the tab in front (a search result is shown in it)
  void showRequested();

private:
  Ui::RemoteWidget ui;
  ItemModel *mModel = nullptr;
  QString mRemote;
  bool mIsLocal = false;
  bool mMountSupported = true;

  // where you are, and where you have been
  QPersistentModelIndex mFolder;
  QList<QPersistentModelIndex> mBack;
  QList<QPersistentModelIndex> mForward;

  QLabel *mTitle = nullptr;
  QLabel *mTypeLabel = nullptr;
  QString mLoadErrorFolder;
  QLabel *mLoadError = nullptr;
  QLineEdit *mFilter = nullptr;
  QTimer *mFilterTimer = nullptr; // coalesces typing and model updates
  bool mApplyingFilter = false;   // applyFilter must not re-enter itself
  QPersistentModelIndex mFilterFolder;

  // navigation row
  QToolButton *mBackButton = nullptr;
  QToolButton *mForwardButton = nullptr;
  QToolButton *mUp = nullptr;
  QStackedWidget *mAddress = nullptr; // breadcrumbs, or the path being typed
  QWidget *mCrumbs = nullptr;
  QLineEdit *mPathEdit = nullptr;

  // command row: what you can do here, or with the selection
  QWidget *mHereGroup = nullptr;
  QWidget *mSelectionGroup = nullptr;
  QLabel *mCount = nullptr;
  QString mCountText; // "1 selected", shown shorter when there is no room
  QToolButton *mMore = nullptr;
  QMenu *mMoreMenu = nullptr;
  QMenu *mToolsMenu = nullptr;
  QToolButton *mToolsButton = nullptr;
  QToolButton *mSearchButton = nullptr;
  QToolButton *mPaneButton = nullptr;
  QList<QAction *> mFolderTools; // compare, copy to, two-way sync
  QAction *mOpen = nullptr;
  QAction *mCopyPath = nullptr;
  QAction *mMakeCopy = nullptr;
  QAction *mNewTab = nullptr;
  // next to Download, for one selected folder
  QToolButton *mUploadInto = nullptr;
  QToolButton *mMkdirInto = nullptr;
  QAction *mMirror = nullptr;
  QAction *mPin = nullptr; // "Pin to Home" / "Unpin from Home"
  void addPinAction(QMenu *menu);
  QAction *mShowHidden = nullptr;
  QAction *mPreviews = nullptr;
  QAction *mSharedWithMe = nullptr;

  class QListView *mGrid = nullptr;
  QToolButton *mViewIcons = nullptr;
  QToolButton *mViewDetails = nullptr;
  QAction *mFolderSizes = nullptr; // "Show folder sizes" (Details view)
  // "Unfold folders": an arrow next to each folder of the Details view shows
  // what is in it, right there. Off: a flat list, like File Explorer.
  QAction *mUnfold = nullptr;
  void setUnfold(bool on);
  void fitNameColumn();
  bool unfolds() const { return mUnfold && mUnfold->isChecked(); }
  bool isBelow(QModelIndex index, const QModelIndex &folder) const;
  void refreshFolder(); // with the folders unfolded in it
  void refreshLoaded(const QString &path);
  bool filterRows(const QModelIndex &parent, const QString &text);
  // the folder that holds all of these (unfolded: not always the same one)
  QModelIndex commonFolder(const QModelIndexList &items) const;
  void runTransfer(TransferDialog *dialog);
  bool mSyncingFromGrid = false;
  QList<QToolButton *> mPrimaryButtons;
  int mIconPx = 64;
  QActionGroup *mSizeGroup = nullptr;
  QLabel *mFooter = nullptr;
  DetailsPane *mPane = nullptr;
  VaultBanner *mVaultBanner = nullptr;
  ExplainBox *mTip = nullptr;
  QHash<Tool, QAction *> mTools;
  Vault::Kind mVaultKind = Vault::Kind::None; // of the folder in front
  QHash<QString, QString> mOpenVaults;
  void updateVaultBanner();
  QString folderPath() const; // of the folder in front, "" for the top
  // Files put into a vault's own folder are not encrypted: asks first.
  bool uploadHereAnyway(const QString &folder);
  QString vaultAt(const QString &folder) const;
  QTimer *mSelectionTimer = nullptr;

  void applyIconSize(int px);
  void updateCommandBar();
  bool eventFilter(QObject *o, QEvent *e) override;
  void setIconView(bool icons);
  void showFolderInGrid(const QModelIndex &folder);

  void buildFluentUi(const QString &remote, bool isLocal);
  void updateBreadcrumbs();
  void applyFilter();
  void showSpace(const QModelIndex &folder); // "What takes up space"
  void revealPath(const QPersistentModelIndex &at, QStringList rest, bool open);

  // the folder you are in (invalid: the list of drives on Windows)
  QModelIndex currentFolder() const { return mFolder; }
  void navigateTo(const QModelIndex &folder, bool remember = true);
  void goBack();
  void goForward();
  void goUp();
  void startTypingPath();
  void finishTypingPath(bool go);

  // what is selected in the folder, in column 0, in display order
  QModelIndexList selectedItems() const;
  // the one selected item, or the folder you are in when nothing is selected
  QModelIndex targetItem() const;
  // a selected folder, or the folder you are in
  QModelIndex targetFolder() const;
  void selectOnly(const QModelIndex &index);
  void clearSelection();
  void scheduleSelectionUpdate();
  void updateSelectionUi();
  void updateFooter();
  void fillMoreMenu(QMenu *menu, bool forContextMenu);
  void showContextMenu(const QPoint &globalPos, const QModelIndex &at);
  void previewItem(const QModelIndex &index);
  void openItem(const QModelIndex &index);
  void makeCopy(const QModelIndex &index);
  QString spec(const QModelIndex &index) const; // "remote:path"
  // the same for a file or folder rclone is asked to change, also of this PC
  QString itemSpec(const QModelIndex &index) const;
  QString mType; // of the remote, such as "drive"
};
