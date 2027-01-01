#include "remote_widget.h"
#include "home_page.h"
#include "quick_look.h"
#include "search_dialog.h"
#include "space_dialog.h"
#include "link_dialog.h"
#include "mount_dialog.h"
#include "mirror_tools.h"
#include "rclone_commands.h"
#include "tool_dialog.h"
#include "theme.h"
#include "rclone_output.h"
#include "explain_box.h"
#include "export_dialog.h"
#include "item_model.h"
#include "drop_upload.h"
#include "job_options.h"
#include "list_of_job_options.h"
#include "progress_dialog.h"
#include "transfer_dialog.h"
#include "utils.h"
#include "vault_dialogs.h"
#include "vault_tool.h"
#include "vault_widget.h"
#include "batch_dialog.h"
#include "details_pane.h"
#include "open_file.h"
#include "thumbnails.h"

namespace {
// "folder/" for "folder", and nothing for the top of a remote (".")
QString pathPrefix(const QString &folder) {
  if (folder.isEmpty() || folder == QLatin1String(".")) {
    return QString();
  }
  return folder.endsWith('/') ? folder : folder + '/';
}
// Items in one folder as runs of rows, so a selection of thousands is one
// call with a few ranges: one range per item made Qt check every range and
// took seconds on a big folder.
QItemSelection rowRuns(const QAbstractItemModel *model, const QModelIndex &parent,
                       QList<int> rows) {
  std::sort(rows.begin(), rows.end());
  const int lastColumn = model->columnCount(parent) - 1;
  QItemSelection sel;
  for (qsizetype k = 0; k < rows.size();) {
    qsizetype end = k;
    while (end + 1 < rows.size() && rows[end + 1] <= rows[end] + 1) {
      ++end;
    }
    sel.append(QItemSelectionRange(model->index(rows[k], 0, parent),
                                   model->index(rows[end], lastColumn, parent)));
    k = end + 1;
  }
  return sel;
}

// Icons view: photos show a small picture of themselves (when previews are
// on). A preview is asked for only when an item is actually drawn.
class ThumbDelegate : public QStyledItemDelegate {
public:
  ThumbDelegate(ItemModel *model, std::function<QString(const QModelIndex &)> spec,
                QObject *parent)
      : QStyledItemDelegate(parent), mModel(model), mSpec(std::move(spec)) {
    mScaled.setMaxCost(400);
  }

  // The view asks for every item of the folder whenever its width changes.
  // Measuring a name is slow, and looking at the picture would ask for the
  // previews of the whole folder: names are measured once, without a picture.
  QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
    if (option.font != mFont || option.rect.size() != mCell || option.decorationSize != mIcon ||
        mSizes.size() > 50000) {
      mSizes.clear();
      mFont = option.font;
      mCell = option.rect.size();
      mIcon = option.decorationSize;
    }
    const QString name = index.data(Qt::DisplayRole).toString();
    auto it = mSizes.constFind(name);
    if (it == mSizes.cend()) {
      mMeasuring = true;
      it = mSizes.insert(name, withRoom(QStyledItemDelegate::sizeHint(option, index), option));
      mMeasuring = false;
    }
    return *it;
  }

protected:
  void initStyleOption(QStyleOptionViewItem *opt, const QModelIndex &index) const override {
    QStyledItemDelegate::initStyleOption(opt, index);
    if (auto *view = qobject_cast<const QListView *>(opt->widget)) {
      opt->text = Theme::breakable(opt->text, opt->fontMetrics, view->gridSize().width() - 16, 2);
    }
    if (mMeasuring || !Thumbnails::enabled() || index.column() != 0) {
      return;
    }
    const Item *it = mModel->item(index);
    if (!it || it->isFolder || it->state == Item::Special || !Thumbnails::canPreview(it->name)) {
      return;
    }
    const QString spec = mSpec(index);
    const QImage img = Thumbnails::instance()->get(spec, it->size, it->modified);
    if (img.isNull()) {
      return; // the usual icon until the picture is ready
    }
    const qreal dpr = opt->widget ? opt->widget->devicePixelRatioF() : 1.0;
    const QSize box = opt->decorationSize;
    const QString key = spec + '\n' + QString::number(img.cacheKey()) + '\n' +
                        QString::number(box.width()) + 'x' + QString::number(dpr);
    QPixmap *pm = mScaled.object(key);
    if (!pm) {
      QImage fit = img.scaled((QSizeF(box) * dpr).toSize(), Qt::KeepAspectRatio,
                              Qt::SmoothTransformation);
      pm = new QPixmap(QPixmap::fromImage(fit));
      pm->setDevicePixelRatio(dpr);
      mScaled.insert(key, pm);
    }
    QIcon icon;
    icon.addPixmap(*pm, QIcon::Normal);
    icon.addPixmap(*pm, QIcon::Selected); // a photo is not tinted when selected
    opt->icon = icon;
    opt->features |= QStyleOptionViewItem::HasDecoration;
  }

private:
  // A name that Qt measured on one line, a few pixels wider than the cell, has
  // to wrap; without room for a second line it was shown as "file …".
  static QSize withRoom(QSize size, const QStyleOptionViewItem &option) {
    auto *view = qobject_cast<const QListView *>(option.widget);
    const int line = option.fontMetrics.lineSpacing();
    if (view && size.width() > view->gridSize().width() &&
        size.height() < option.decorationSize.height() + 2 * line) {
      size.rheight() += line;
    }
    return size;
  }

  ItemModel *mModel;
  std::function<QString(const QModelIndex &)> mSpec;
  mutable QCache<QString, QPixmap> mScaled;
  mutable QHash<QString, QSize> mSizes; // for this font, cell and icon size:
  mutable QFont mFont;
  mutable QSize mCell, mIcon;
  mutable bool mMeasuring = false;
};
} // namespace

namespace {

// A label of a question box takes "&" for a shortcut key.
QString forLabel(QString text) { return text.replace('&', "&&"); }

// The names in a folder of a remote, asked of rclone now. False if the user
// cancelled or rclone failed (told already). A folder that is not there yet is empty.
bool namesIn(QWidget *parent, const QString &title, const QString &spec, QStringList *names) {
  QProgressDialog wait(QObject::tr("Looking at the folder…"), QObject::tr("Cancel"), 0, 0, parent);
  wait.setWindowTitle(title);
  wait.setWindowModality(Qt::WindowModal);
  QString error;
  MirrorUtil::runRclone(&wait, GetDriveSharedWithMe() + QStringList{"lsf", spec},
                        [&](int code, const QByteArray &out, const QString &err) {
                          constexpr int kNoSuchFolder = 3;
                          if (code != 0 && code != kNoSuchFolder) {
                            error = MirrorUtil::lastError(err);
                            if (error.isEmpty()) {
                              error = QObject::tr("rclone could not list it.");
                            }
                          }
                          const auto lines = QString::fromUtf8(out).split('\n', Qt::SkipEmptyParts);
                          for (QString l : lines) {
                            if (l.endsWith('/')) {
                              l.chop(1);
                            }
                            *names << l;
                          }
                          wait.done(QDialog::Accepted);
                        });
  if (wait.exec() != QDialog::Accepted) {
    return false;
  }
  if (!error.isEmpty()) {
    Theme::warn(parent, title, QObject::tr("The folder could not be read."), ForMessage(error));
    return false;
  }
  return true;
}

} // namespace

RemoteWidget::RemoteWidget(const QString &remote,
                           bool isLocal, bool isGoogle, QWidget *parent)
    : QWidget(parent) {
  ui.setupUi(this);

QString root = isLocal ? "/" : QString();

#ifndef Q_OS_WIN
  isLocal = false;
#endif

  auto startup = GetSettings();
  QString rcloneVersion = startup->value("Settings/rcloneVersion").toString();
  startup->setValue("Settings/driveShared", Qt::Unchecked);
  ui.tree->setAlternatingRowColors(
      startup->value("Settings/rowColors", false).toBool());
  ui.checkBoxShared->setChecked(false);
  ui.checkBoxShared->setDisabled(!isGoogle);
  // hide checkBoxShared for non Google remotes
  if (!isGoogle) {
    ui.checkBoxShared->hide();
  }

  ui.buttonRefresh->setDefaultAction(ui.refresh);
  ui.buttonMkdir->setDefaultAction(ui.mkdir);
  ui.buttonRename->setDefaultAction(ui.rename);
  ui.buttonMove->setDefaultAction(ui.move);
  ui.buttonPurge->setDefaultAction(ui.purge);
  ui.buttonMount->setDefaultAction(ui.mount);
  if (IsFlatpak()) { // FUSE mounts do not work inside the Flatpak sandbox
    ui.mount->setVisible(false);
    ui.buttonMount->hide();
  }
  ui.buttonStream->setDefaultAction(ui.stream);
  ui.buttonUpload->setDefaultAction(ui.upload);
  ui.buttonDownload->setDefaultAction(ui.download);
  ui.buttonTree->setDefaultAction(ui.getTree);
  ui.buttonLink->setDefaultAction(ui.link);
  ui.buttonSize->setDefaultAction(ui.getSize);
  ui.buttonExport->setDefaultAction(ui.export_);

  ui.tree->sortByColumn(0, Qt::AscendingOrder);
  ui.tree->header()->setSectionsMovable(false);

  ItemModel *model = new ItemModel(remote, this);
  ui.tree->setModel(model);
  QTimer::singleShot(0, ui.tree, SLOT(setFocus()));
  mModel = model;
  mRemote = remote;
  mIsLocal = isLocal;
#if defined(Q_OS_WIN32)
  // mounting needs rclone 1.50 or later on Windows
  mMountSupported = compareVersion(rcloneVersion.toStdString(), "1.50") != 2;
#elif defined(Q_OS_OPENBSD) || defined(Q_OS_NETBSD)
  mMountSupported = false; // rclone cannot mount on these systems
#else
  mMountSupported = true;
#endif
  buildFluentUi(remote, isLocal);

  QObject::connect(model, &QAbstractItemModel::layoutChanged, this, [=, this]() {
    for (int c = 1; c < model->columnCount(QModelIndex()); ++c) {
      ui.tree->resizeColumnToContents(c);
    }
    // sizes (folder sizes among them) arrive after the listing: keep room for any
    QHeaderView *hdr = ui.tree->header();
    const QFontMetrics fm = ui.tree->fontMetrics();
    const int wide = qMax(fm.horizontalAdvance(QStringLiteral("999.9 MB")),
                          fm.horizontalAdvance(QStringLiteral("1023 bytes"))) + 32;
    if (hdr->sectionSize(1) < wide) {
      hdr->resizeSection(1, wide);
    }
    fitNameColumn();
  });

  QObject::connect(ui.tree->selectionModel(), &QItemSelectionModel::selectionChanged,
                   this, [this]() { scheduleSelectionUpdate(); });

  QObject::connect(ui.refresh, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));

    refreshFolder();
  });

  QObject::connect(ui.mkdir, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));

    QModelIndex index = targetFolder(); // the selected folder, or this one
    if (!index.isValid()) {
      return; // the list of drives: nothing to do here
    }

    if (!model->isFolder(index)) {
      index = index.parent();
    }
    const QPersistentModelIndex persistentIndex(index);
    QDir path = model->path(index);
    QString pathMsg =
        isLocal ? QDir::toNativeSeparators(path.path()) : path.path();
    if (pathMsg.isEmpty() || pathMsg == QLatin1String(".")) {
      pathMsg = remote; // the top of the remote has no name of its own
    }
    bool ok = false;
    const QString typed = QInputDialog::getText(this, tr("New folder"),
                                                tr("Create folder in %1").arg(forLabel(pathMsg)),
                                                QLineEdit::Normal, QString(), &ok);
    const QString name = CleanItemName(typed);
    if (ok && name.isEmpty() && !typed.trimmed().isEmpty()) {
      Theme::warn(this, tr("New folder"), tr("That name can't be used."),
                  tr("A name can't contain / or \\, or be . or .."));
      return;
    }
    if (ok && !name.isEmpty()) {
      QString folder = path.filePath(name);
      QString folderMsg = isLocal ? QDir::toNativeSeparators(folder) : folder;

      QProcess process;
      UseRclonePassword(&process);
      process.setProgram(GetRclone());
      process.setArguments(QStringList() << "mkdir" << GetRcloneConf()
                                         << GetDriveSharedWithMe()
                                         << GetDefaultRcloneOptionsList()
                                         << remote + ":" + folder);
      process.setProcessChannelMode(QProcess::MergedChannels);

      ProgressDialog progress(tr("New folder"), tr("Creating…"), folderMsg, &process,
                              this);
      if (progress.exec() == QDialog::Accepted && persistentIndex.isValid()) {
        model->refresh(persistentIndex);
      }
    }
  });

  QObject::connect(ui.rename, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));

    const QModelIndexList picked = selectedItems();
    if (picked.size() != 1) {
      return; // works on one item (the button is off otherwise)
    }
    const QPersistentModelIndex index(picked.front());

    QString path = model->path(index).path();
    const QDir parentDir = model->path(index.parent());
    QString pathMsg = isLocal ? QDir::toNativeSeparators(path) : path;

    const QString oldName = model->data(index, Qt::DisplayRole).toString();
    bool ok = false;
    const QString typed = QInputDialog::getText(this, tr("Rename"),
                                                tr("New name for %1").arg(forLabel(pathMsg)),
                                                QLineEdit::Normal, oldName, &ok);
    const QString name = CleanItemName(typed);
    if (ok && name.isEmpty() && !typed.trimmed().isEmpty()) {
      Theme::warn(this, tr("Rename"), tr("That name can't be used."),
                  tr("A name can't contain / or \\, or be . or .."));
      return;
    }
    if (ok && !name.isEmpty() && name != oldName) {
      // rclone would replace (or merge into) what has this name
      QStringList others;
      const QModelIndex in = index.parent();
      for (int r = 0; r < model->rowCount(in); ++r) {
        if (const QModelIndex i = model->index(r, 0, in); index != i && !model->isSpecial(i)) {
          others << model->data(i, Qt::DisplayRole).toString();
        }
      }
      if (!OpenLocally::clashes({name}, others).isEmpty()) {
        Theme::warn(this, tr("Rename"), tr("That name is taken."),
                    tr("%1 is already in this folder. Nothing was changed.").arg(ForMessage(name)));
        return;
      }
      QProcess process;
      UseRclonePassword(&process);
      process.setProgram(GetRclone());
      process.setArguments(
          QStringList() << "moveto" << GetRcloneConf() << GetDriveSharedWithMe()
                        << GetDefaultRcloneOptionsList()
                        << "--ignore-existing" // the list may be out of date
                        << itemSpec(index)
                        << remote + ":" + parentDir.filePath(name));
      process.setProcessChannelMode(QProcess::MergedChannels);

      ProgressDialog progress(tr("Rename"), tr("Renaming…"), pathMsg, &process, this);
      if (progress.exec() == QDialog::Accepted && index.isValid()) {
        model->rename(index, name);
        model->refresh(index.parent()); // shows what is really there
      }
    }
  });

  QObject::connect(ui.move, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));

    const QModelIndexList picked = selectedItems();
    if (picked.isEmpty()) {
      return;
    }
    const QPersistentModelIndex folder(commonFolder(picked));
    QList<QPersistentModelIndex> persistentPicked;
    QSet<QPersistentModelIndex> parents; // unfolded: they may be in several folders
    persistentPicked.reserve(picked.size());
    for (const QModelIndex &i : picked) {
      persistentPicked.append(QPersistentModelIndex(i));
      parents.insert(QPersistentModelIndex(i.parent()));
    }
    const QString from = model->path(folder).path();
    const QString fromShown = from == "." ? remote + ":" : from + "/";
    QString what = picked.size() == 1
                       ? model->path(picked.front()).path()
                       : tr("%n item(s) from %1", nullptr, int(picked.size())).arg(fromShown);
    if (isLocal) {
      what = QDir::toNativeSeparators(what);
    }

    QString start = from == "." ? QString() : from + "/";
    bool ok = false;
    QString dest = QInputDialog::getText(this, tr("Move"),
                                         tr("Move %1 to this folder:").arg(forLabel(what)),
                                         QLineEdit::Normal, start, &ok);
    if (!ok) {
      return;
    }
    dest = QDir::cleanPath(dest.trimmed());
    if (dest.isEmpty() || dest == "." || dest == "/") {
      dest = QString(); // the top of the remote
    }
    while (dest.endsWith('/') && dest.size() > 1) {
      dest.chop(1);
    }
    while (dest.startsWith('/')) {
      dest.remove(0, 1); // paths here are from the top of this remote
    }
    if (dest == ".." || dest.startsWith("../")) {
      Theme::warn(this, tr("Move"), tr("That folder is outside this remote."),
                  ForMessage(isLocal ? QDir::toNativeSeparators(dest) : dest));
      return;
    }
    QString fromClean = from == "." ? QString() : from;
    while (fromClean.startsWith('/')) {
      fromClean.remove(0, 1);
    }
    if (dest == fromClean && parents.size() == 1) {
      return; // already there (or the box was left as it was)
    }
    // never into one of the items being moved
    for (const QPersistentModelIndex &i : std::as_const(persistentPicked)) {
      if (!i.isValid()) {
        continue;
      }
      const QString p = model->path(i).path();
      if (dest == p || dest.startsWith(p + "/")) {
        Theme::warn(this, tr("Move"), tr("A folder cannot be moved into itself."),
                    ForMessage(isLocal ? QDir::toNativeSeparators(dest) : dest));
        return;
      }
    }
    const QString destSpec = remote + ":" + dest;
    QList<BatchDialog::Step> steps;
    QStringList names;
    for (const QPersistentModelIndex &i : std::as_const(persistentPicked)) {
      if (!i.isValid()) {
        continue;
      }
      const QString name = model->data(QModelIndex(i).siblingAtColumn(0), Qt::DisplayRole).toString();
      const QString p = model->path(i).path();
      if (p == (dest.isEmpty() ? QString() : dest + "/") + name) {
        continue; // this one is there already
      }
      steps.append({ForMessage(name),
                    {"moveto", "--ignore-existing", itemSpec(i),
                     destSpec + (dest.isEmpty() ? QString() : "/") + name}});
      names << name;
    }
    if (steps.isEmpty()) {
      return;
    }
    QStringList there;
    if (!namesIn(this, tr("Move"), destSpec, &there)) {
      return;
    }
    if (const QStringList taken = OpenLocally::clashes(names, there); !taken.isEmpty()) {
      Theme::warn(this, tr("Move"), tr("Nothing was moved."),
                  tr("That folder would have two items with the same name: %1. "
                     "Rename or move one of them first.")
                      .arg(ForMessage(taken.mid(0, 5).join(", ") +
                                      (taken.size() > 5 ? QStringLiteral("…") : QString()))));
      return;
    }
    BatchDialog run(tr("Move"), tr("Moving"), steps, this);
    run.exec();
    if (run.succeeded() > 0) {
      for (const QPersistentModelIndex &f : std::as_const(parents)) {
        if (f.isValid()) {
          model->refresh(f);
        }
      }
      refreshLoaded(dest);
    }
  });

  QObject::connect(ui.purge, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));

    const QModelIndexList picked = selectedItems();
    if (picked.isEmpty()) {
      return;
    }
    bool anyFolder = false;
    QStringList names;
    QList<QPersistentModelIndex> persistentPicked;
    persistentPicked.reserve(picked.size());
    const QPersistentModelIndex folder(picked.front().parent());
    const int firstRow = picked.front().row();
    const QString inside = pathPrefix(model->path(mFolder).path());
    for (const QModelIndex &i : picked) {
      anyFolder = anyFolder || model->isFolder(i);
      // from an unfolded folder: with the folder's name, there may be another
      // one called the same
      const QString path = model->path(i).path();
      names << ForMessage(i.parent() == mFolder || inside.isEmpty()
                              ? model->data(i.siblingAtColumn(0), Qt::DisplayRole).toString()
                              : path.startsWith(inside) ? path.mid(inside.size()) : path);
      persistentPicked << QPersistentModelIndex(i);
    }
    const bool one = picked.size() == 1;
    // A short question; the names go in the details below it, which wrap.
    // The names are escaped: a remote file name is never read as HTML.
    QMessageBox confirm(QMessageBox::Warning, tr("Delete"),
                        one ? (anyFolder ? tr("Delete this folder?") : tr("Delete this file?"))
                            : tr("Delete %n items?", nullptr, int(picked.size())),
                        QMessageBox::NoButton, this);
    confirm.setObjectName("ConfirmBox");
    const QString why =
        one ? (anyFolder ? tr("The folder and everything in it will be deleted from %1. "
                              "This cannot be undone.").arg(remote)
                         : tr("The file will be deleted from %1. This cannot be undone.").arg(remote))
            : (anyFolder ? tr("They will be deleted from %1, folders with everything "
                              "in them. This cannot be undone.").arg(remote)
                         : tr("They will be deleted from %1. This cannot be undone.").arg(remote));
    const int shown = 8;
    QStringList list = names.mid(0, shown);
    for (QString &n : list) {
      n = n.toHtmlEscaped();
    }
    QString listText = "<b>" + list.join("<br>") + "</b>";
    if (names.size() > shown) {
      listText += "<br>" + tr("… and %n more", nullptr, int(names.size() - shown)).toHtmlEscaped();
    }
    confirm.setTextFormat(Qt::RichText); // names are escaped above
    confirm.setInformativeText(listText + "<br><br>" + why.toHtmlEscaped());
    QPushButton *del = confirm.addButton(tr("Delete"), QMessageBox::DestructiveRole);
    del->setProperty("destructive", true);
    del->style()->unpolish(del); // re-apply the style sheet with the new property
    del->style()->polish(del);
    QPushButton *cancel = confirm.addButton(QMessageBox::Cancel);
    confirm.setDefaultButton(cancel); // Enter must not delete by accident
    confirm.exec();
    if (confirm.clickedButton() != del) {
      return;
    }

    // deletefile removes exactly one file with one API call. "delete" is a
    // bulk filter command: it lists the parent folder (recursively with
    // --fast-list) just to find the file, which can take minutes.
    QList<BatchDialog::Step> steps;
    QList<QPersistentModelIndex> items;
    for (int k = 0; k < persistentPicked.size(); ++k) {
      const QPersistentModelIndex &i = persistentPicked[k];
      const QString p = i.isValid() ? model->path(i).path() : QString();
      if (p.isEmpty() || p == "." || p == "/" || model->isTopLevel(i)) {
        continue; // never the top of a remote, whatever the buttons said
      }
      steps.append({names[k], {model->isFolder(i) ? "purge" : "deletefile", itemSpec(i)}});
      items << i;
    }
    if (steps.isEmpty()) {
      return;
    }
    BatchDialog run(tr("Delete"), tr("Deleting"), steps, this);
    run.exec();
    const int deleted = run.succeeded();
    if (deleted == 0) {
      return;
    }
    // take the deleted rows out (from the bottom, so rows above stay put)
    QList<QPersistentModelIndex> gone = items.mid(0, deleted);
    std::sort(gone.begin(), gone.end(), [](const QPersistentModelIndex &x,
                                           const QPersistentModelIndex &y) {
      return x.row() > y.row();
    });
    ui.tree->selectionModel()->clear();
    if (mGrid) {
      mGrid->selectionModel()->clear();
    }
    for (const QPersistentModelIndex &i : gone) {
      if (i.isValid()) {
        model->removeRow(i.row(), i.parent());
      }
    }
    // the item now in the place of the first deleted one, else the one before
    if (folder.isValid() && deleted == steps.size()) {
      const int rows = model->rowCount(folder);
      if (rows > 0) {
        const QModelIndex next = model->index(qMin(firstRow, rows - 1), 0, folder);
        selectOnly(next);
      }
    }
  });

  QObject::connect(ui.mount, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));

    QModelIndex index = targetFolder();
    if (!index.isValid()) {
      return; // nothing to work on (the list of drives)
    }

    QString path = model->path(index).path();
    QString pathMsg = isLocal ? QDir::toNativeSeparators(path) : path;

    MountDialog dialog(remote + ":" + path, this);
    if (dialog.exec() == QDialog::Accepted) {
      emit addMount(remote + ":" + path, dialog.target(), dialog.options(),
                    dialog.remount());
    }
  });

  QObject::connect(ui.stream, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));

    const QModelIndexList picked = selectedItems();
    if (picked.size() != 1) {
      return; // works on one item (the button is off otherwise)
    }
    QModelIndex index = picked.front();
    QString path = model->path(index).path();

    bool streamConfirmed =
        settings->value("Settings/streamConfirmed", false).toBool();
    QString stream = settings->value("Settings/stream", "mpv -").toString();
    if (!streamConfirmed) {
      QString result = QInputDialog::getText(
          this, "Stream",
          "Enter stream command (file will be passed in STDIN):",
          QLineEdit::Normal, stream);
      if (result.isEmpty()) {
        return;
      }

      stream = result;

      settings->setValue("Settings/stream", stream);
      settings->setValue("Settings/streamConfirmed", true);
    }

    emit addStream(itemSpec(index), stream);
  });

  QObject::connect(ui.checkBoxShared, &QCheckBox::toggled, ui.shared,
                   &QAction::toggled);

  QObject::connect(ui.shared, &QAction::toggled, this, [=, this](const bool checked) {
    auto settings = GetSettings();
    settings->setValue("Settings/driveShared", checked);
    ui.checkBoxShared->setChecked(checked);

    // a different list of files: back to the top, listed again
    QModelIndex top = model->index(0, 0, QModelIndex());
    if (!top.isValid()) {
      return;
    }
    navigateTo(top);
    model->refresh(top);
  });

  QObject::connect(ui.link, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));

    QModelIndex index = targetItem();
    if (!index.isValid()) {
      return; // nothing to work on (the list of drives)
    }

    QString path = model->path(index).path();
    QString pathMsg = isLocal ? QDir::toNativeSeparators(path) : path;

    QProcess process;
    UseRclonePassword(&process);
    process.setProgram(GetRclone());
    process.setArguments(
        QStringList() << "link" << GetRcloneConf() << GetDriveSharedWithMe()
                      << GetDefaultRcloneOptionsList() << itemSpec(index));
    process.setProcessChannelMode(QProcess::MergedChannels);
    ProgressDialog progress("Fetch Public Link", "Fetching link for...",
                            pathMsg, &process, this, false, true);
    progress.expand();
    progress.allowToClose();
    progress.exec();
  });

  QObject::connect(ui.upload, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));

    QModelIndex index = targetFolder(); // the selected folder, or this one
    if (!index.isValid()) {
      return; // the list of drives: nothing to do here
    }

    if (!model->isFolder(index)) {
      index = index.parent();
    }
    const QPersistentModelIndex persistentIndex(index);
    QDir path = model->path(index);
    if (!uploadHereAnyway(path.path())) {
      return;
    }

    TransferDialog t(false, false, remote, path, true, this);
    t.setVaults(mOpenVaults, vaultAt(path.path()));
    runTransfer(&t);
  });

  QObject::connect(ui.download, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));

    // one item, the folder you are in, or several items: the same window
    const QModelIndexList picked = selectedItems();
    if (picked.size() <= 1) {
      const QModelIndex index = picked.isEmpty() ? currentFolder() : picked.front();
      if (!index.isValid()) {
        return;
      }
      TransferDialog t(true, false, remote, model->path(index), model->isFolder(index), this);
      if (!model->isFolder(index)) {
        t.setRemoteSource(itemSpec(index));
      }
      runTransfer(&t);
      return;
    }
    const QModelIndex folder = commonFolder(picked);
    const QString from = model->path(folder).path();
    const QString inside = pathPrefix(from);
    QVector<DropUpload::Item> items;
    for (const QModelIndex &i : picked) {
      items.append({model->path(i).path().mid(inside.size()), model->isFolder(i)});
    }
    TransferDialog t(true, false, remote, model->path(folder), false, this);
    t.setItems(remote + ":" + (from == "." ? QString() : from), items);
    runTransfer(&t);
  });

  QObject::connect(ui.getTree, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));
    QModelIndex index = targetFolder();
    if (!index.isValid()) {
      return; // nothing to work on (the list of drives)
    }

    QString path = model->path(index).path();
    QString pathMsg = isLocal ? QDir::toNativeSeparators(path) : path;

    QProcess process;
    UseRclonePassword(&process);
    process.setProgram(GetRclone());
    process.setArguments(
        QStringList() << "tree"
                      << "-d" << GetRcloneConf() << GetDriveSharedWithMe()
                      << GetDefaultRcloneOptionsList() << remote + ":" + path);
    process.setProcessChannelMode(QProcess::MergedChannels);
    ProgressDialog progress("Show directories tree", "Processing...", pathMsg,
                            &process, this, false);
    progress.expand();
    progress.allowToClose();
    progress.resize(1000, 600);
    progress.exec();
  });

  QObject::connect(ui.getSize, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));
    QModelIndex index = targetFolder();
    if (!index.isValid()) {
      return; // nothing to work on (the list of drives)
    }

    QString path = model->path(index).path();
    QString pathMsg = isLocal ? QDir::toNativeSeparators(path) : path;

    QProcess process;
    UseRclonePassword(&process);
    process.setProgram(GetRclone());
    process.setArguments(
        QStringList() << "size" << GetRcloneConf() << GetDriveSharedWithMe()
                      << GetDefaultRcloneOptionsList() << remote + ":" + path);
    process.setProcessChannelMode(QProcess::MergedChannels);
    ProgressDialog progress("Get Size", "Calculating...", pathMsg, &process,
                            this, false);
    progress.expand();
    progress.allowToClose();
    progress.exec();
  });

  QObject::connect(ui.export_, &QAction::triggered, this, [=, this]() {
    auto settings = GetSettings();
    bool driveShared = ui.checkBoxShared->checkState();
    (driveShared ? settings->setValue("Settings/driveShared", Qt::Checked)
                 : settings->setValue("Settings/driveShared", Qt::Unchecked));

    QModelIndex index = targetFolder();
    if (!index.isValid()) {
      return; // nothing to work on (the list of drives)
    }
    QDir path = model->path(index);
    ExportDialog e(remote, path, this);
    if (e.exec() == QDialog::Accepted) {
      QString dst = e.getDestination();
      bool txt = e.onlyFilenames();

      QFile *file = new QFile(dst);
      if (!file->open(QFile::WriteOnly)) {
        Theme::warn(this, tr("Export"), tr("The file cannot be written."),
                    ForMessage(QDir::toNativeSeparators(dst)));
        delete file;
        return;
      }

      QProcess process;
      UseRclonePassword(&process);
      process.setProgram(GetRclone());
      process.setArguments(QStringList()
                           << GetRcloneConf() << GetDriveSharedWithMe()
                           << GetDefaultRcloneOptionsList() << e.getOptions());
      process.setProcessChannelMode(QProcess::MergedChannels);

      ProgressDialog progress("Export", "Exporting...", dst, &process, this);
      file->setParent(&progress);

      // Output arrives in arbitrary chunks; buffer partial lines so an entry
      // split across two reads is not dropped from the export.
      auto buffer = std::make_shared<RcloneOutput::LineBuffer>();
      auto out = std::make_shared<QTextStream>(file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
      out->setCodec("UTF-8");
#endif

      auto writeLine = [=](const QString &line) {
        const auto entry = RcloneOutput::parseLslLine(line);
        if (!entry.valid) {
          return;
        }
        if (txt) {
          *out << entry.name << '\n';
        } else {
          QString name = entry.name;
          if (name.contains(' ') || name.contains(',') || name.contains('"')) {
            name = '"' + name.replace("\"", "\"\"") + '"';
          }
          *out << name << ',' << '"' << entry.modified << '"' << ','
               << entry.size << '\n';
        }
      };

      QObject::connect(&progress, &ProgressDialog::outputAvailable, this,
                       [=](const QString &output) {
                         for (const auto &line : buffer->append(output)) {
                           writeLine(line);
                         }
                       });

      progress.exec();
      writeLine(buffer->flush());
      out->flush();
      // QWidget deletes children (the file) before its connections release
      // the stream, so detach now to avoid a flush into a deleted device.
      out->setDevice(nullptr);
    }
  });

  // Files from the file manager. Queued: the file manager is not kept waiting
  // while our dialog is open.
  QObject::connect(model, &ItemModel::drop, this, &RemoteWidget::uploadDropped,
                   Qt::QueuedConnection);

  if (isLocal) {
    QHash<QString, QPersistentModelIndex> drives;

    // QDir::drives is fast
    for (const auto &drive : QDir::drives()) {
      QString path = drive.path();
      QModelIndex index = model->addRoot(QDir::toNativeSeparators(path), path);
      drives.insert(path, index);
    }

#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0)) && !(defined Q_OS_WIN)
    QThread *thread = new QThread(this);
    thread->start();

    QObject *worker = new QObject();
    worker->moveToThread(thread);

    QTimer::singleShot(0, worker, [=, this]() {
      QStorageInfo info;
      info.refresh();

      // QStorageInfo::mountedVolumes is slow :(
      for (const auto &volume : info.mountedVolumes()) {
        QString name = volume.name();
        if (!name.isEmpty()) {
          QString path = volume.rootPath();
          QString item =
              QString("%1 (%2)").arg(QDir::toNativeSeparators(path), name);
          QTimer::singleShot(0, this,
                             [=]() { model->rename(drives[path], item); });
        }
      }

      thread->quit();
      thread->deleteLater();
      worker->deleteLater();
    });
#endif

    navigateTo(QModelIndex(), false); // the list of drives
  } else {
    navigateTo(model->addRoot(remote, root), false);
  }

#ifndef Q_OS_MACOS // there it is in the File menu, for the tab or the window
  QShortcut *close = new QShortcut(QKeySequence::Close, this);
  QObject::connect(close, &QShortcut::activated, this,
                   &RemoteWidget::closeRequested);
#endif
}

RemoteWidget::~RemoteWidget() {}

// ---------------------------------------------------------------------------
// Windows 11 style page: header, command bar, breadcrumb bar, filter
// ---------------------------------------------------------------------------

void RemoteWidget::setRemoteType(const QString &type) {
  mType = type;
  if (mPane) {
    mPane->setRemoteType(type);
  }
  if (mTypeLabel) {
    mTypeLabel->setText(type);
  }
}

void RemoteWidget::buildFluentUi(const QString &remote, bool isLocal) {
  ItemModel *model = mModel;
  auto *v = qobject_cast<QVBoxLayout *>(ui.layout->layout());
  v->setContentsMargins(24, 14, 24, 8);
  v->setSpacing(8);
  layout()->setContentsMargins(0, 0, 0, 0);

  // ---- header: the remote's name (smaller than a page title: more room
  // for files) and its type
  auto *header = new QWidget;
  auto *hh = new QHBoxLayout(header);
  hh->setContentsMargins(4, 0, 0, 0);
  hh->setSpacing(10);
  mTitle = new QLabel(remote);
  mTitle->setObjectName("PageTitle");
  mTitle->setProperty("compact", true);
  mTitle->setTextFormat(Qt::PlainText);
  hh->addWidget(mTitle, 0, Qt::AlignBottom);
  mTypeLabel = new QLabel;
  mTypeLabel->setProperty("secondary", true);
  mTypeLabel->setTextFormat(Qt::PlainText);
  hh->addWidget(mTypeLabel, 0, Qt::AlignBottom);
  hh->addStretch(1);
  v->insertWidget(0, header);

  // a folder rclone could not list: said here, without a dialog per folder
  mLoadError = new QLabel;
  Theme::showOutsideText(mLoadError);
  Theme::setStatus(mLoadError, "error");
  mLoadError->hide();
  v->insertWidget(1, mLoadError);
  QObject::connect(model, &ItemModel::loadFailed, this,
                   [this](const QString &folder, const QString &error) {
                     mLoadErrorFolder = folder;
                     // "Filen:" for the top folder reads oddly before a colon
                     const QString shown = folder.endsWith(':') ? folder.chopped(1) : folder;
                     // a remote whose folder does not exist yet (a new
                     // encrypted remote, say) is empty, not broken
                     if (folder.endsWith(':') &&
                         error.contains(QLatin1String("directory not found"), Qt::CaseInsensitive)) {
                       Theme::setStatus(mLoadError, "info");
                       mLoadError->setText(tr("Nothing here yet. The folder is made on the cloud "
                                              "when you upload something or create a folder."));
                     } else {
                       Theme::setStatus(mLoadError, "error");
                       mLoadError->setText(tr("Could not open %1: %2").arg(shown, error));
                     }
                     mLoadError->show();
                   });
  // only a new listing of that same folder clears it (another folder's
  // listing says nothing about it)
  QObject::connect(model, &ItemModel::loadSucceeded, this, [this](const QString &folder) {
    if (folder == mLoadErrorFolder) {
      mLoadError->hide();
    }
  });

  // ---- actions: icons, labels, shortcuts
  struct A { QAction *a; const char *icon; QString text; };
  const QList<A> actions = {
      {ui.mkdir, "new_folder", tr("New folder")},
      {ui.upload, "upload", tr("Upload")},
      {ui.download, "download", tr("Download")},
      {ui.rename, "rename", tr("Rename")},
      {ui.move, "move", tr("Move")},
      {ui.purge, "delete", tr("Delete")},
      {ui.mount, "mount", tr("Mount")},
      {ui.stream, "stream", tr("Stream")},
      {ui.refresh, "refresh", tr("Refresh")},
      {ui.getSize, "size", tr("Folder size")},
      {ui.getTree, "tree", tr("Folder tree")},
      {ui.export_, "export", tr("Export file list")},
      {ui.link, "link", tr("Copy public link")},
  };
  for (const A &x : actions) {
    x.a->setIcon(Theme::icon(x.icon));
    x.a->setText(x.text);
    x.a->setIconText(x.text);
  }
  ui.upload->setShortcut(QKeySequence(tr("Ctrl+U")));
  ui.download->setShortcut(QKeySequence(tr("Ctrl+D")));
  // the keys work whether their buttons are shown or not
  addAction(ui.download);
  addAction(ui.upload);
  addAction(ui.mkdir);
  ui.refresh->setShortcut(QKeySequence::Refresh);
#ifdef Q_OS_MACOS
  // MacBooks have no Del key: Command+Backspace deletes, as in the Finder
  ui.purge->setShortcuts({QKeySequence(Qt::Key_Delete), QKeySequence(Qt::CTRL | Qt::Key_Backspace)});
#endif
  ui.upload->setIcon(Theme::icon("upload", Theme::color("onAccent")));
  ui.purge->setIcon(Theme::icon("delete", Theme::color("critical")));
  for (const A &x : actions) {
    if (!x.a->shortcut().isEmpty()) {
      x.a->setToolTip(QString("%1 (%2)").arg(x.text, x.a->shortcut().toString(
                                                    QKeySequence::NativeText)));
    } else {
      x.a->setToolTip(x.text);
    }
  }
  // the folder you are in, reloaded
  ui.refresh->setToolTip(tr("Refresh this folder (F5)"));
  ui.upload->setToolTip(tr("Upload files or a folder here (Ctrl+U)"));

  mOpen = new QAction(Theme::icon("open"), tr("Open"), this);
  mOpen->setToolTip(tr("Download it and open it in its usual app"));
  QObject::connect(mOpen, &QAction::triggered, this, [this]() { openItem(targetItem()); });
  mCopyPath = new QAction(Theme::icon("copy"), tr("Copy path"), this);
  QObject::connect(mCopyPath, &QAction::triggered, this, [this]() {
    QStringList paths;
    const QModelIndexList sel = selectedItems();
    for (const QModelIndex &i : sel) {
      paths << spec(i);
    }
    if (paths.isEmpty() && currentFolder().isValid()) {
      paths << spec(currentFolder());
    }
    if (!paths.isEmpty()) {
      QGuiApplication::clipboard()->setText(paths.join('\n'));
    }
  });
  mMakeCopy = new QAction(Theme::icon("add"), tr("Make a copy"), this);
  mMakeCopy->setToolTip(tr("A copy next to it, named \"… (copy)\""));
  QObject::connect(mMakeCopy, &QAction::triggered, this, [this]() {
    const QModelIndexList sel = selectedItems();
    if (sel.size() == 1) {
      makeCopy(sel.front());
    }
  });
  mNewTab = new QAction(Theme::icon("new_tab"), tr("Open in new tab"), this);
  QObject::connect(mNewTab, &QAction::triggered, this, [this]() {
    const QModelIndex f = targetFolder();
    if (f.isValid()) {
      const QString p = mModel->path(f).path();
      emit openInNewTab(p == "." ? QString() : p);
    }
  });
  mMirror = new QAction(Theme::icon("mirror"), tr("Mirror this folder…"), this);
  mMirror->setToolTip(tr("Keep copies of this folder on other remotes, up to date"));
  QObject::connect(mMirror, &QAction::triggered, this, [this]() {
    const QModelIndex f = targetFolder();
    if (f.isValid()) {
      const QString p = mModel->path(f).path();
      emit mirrorRequested(p == "." ? QString() : p);
    }
  });
  mPin = new QAction(Theme::icon("pin"), tr("Pin to Home"), this);
  QObject::connect(mPin, &QAction::triggered, this, [this]() {
    const QModelIndex f = targetFolder();
    if (f.isValid()) {
      const QString p = mModel->path(f).path();
      if (p != "." && !p.isEmpty()) {
        Home::Pins::toggle(mRemote, p);
      }
    }
  });
  mShowHidden = new QAction(tr("Hidden files"), this);
  mShowHidden->setCheckable(true);
  mShowHidden->setToolTip(tr("Files and folders whose name starts with a dot"));
  mShowHidden->setChecked(GetSettings()->value("Settings/showHidden", true).toBool());
  QObject::connect(mShowHidden, &QAction::toggled, this, [this](bool on) {
    GetSettings()->setValue("Settings/showHidden", on);
    refreshFolder();
  });

  mPreviews = new QAction(tr("Photo previews"), this);
  mPreviews->setCheckable(true);
  mPreviews->setToolTip(tr("Small pictures of photos instead of an icon (downloads them)"));
  mPreviews->setChecked(Thumbnails::enabled());
  QObject::connect(mPreviews, &QAction::toggled, this, [](bool on) { Thumbnails::setEnabled(on); });

  // ---- navigation row: Back, Forward, Up, Refresh, address box, filter
  auto *nav = new QWidget;
  auto *nh = new QHBoxLayout(nav);
  nh->setContentsMargins(0, 0, 0, 0);
  nh->setSpacing(2);
  auto navButton = [&](const char *icon, const QString &tip) {
    auto *b = new QToolButton;
    b->setIcon(Theme::icon(icon));
    b->setIconSize(QSize(18, 18));
    b->setToolTip(tip);
    b->setAutoRaise(true);
    nh->addWidget(b);
    return b;
  };
  mBackButton = navButton("back", tr("Back (Alt+Left)"));
  mForwardButton = navButton("forward", tr("Forward (Alt+Right)"));
  mUp = navButton("up", tr("Up to the parent folder (Alt+Up)"));
  ui.buttonRefresh->setToolButtonStyle(Qt::ToolButtonIconOnly);
  ui.buttonRefresh->setIconSize(QSize(18, 18));
  nh->addWidget(ui.buttonRefresh);
  nh->addSpacing(4);
  QObject::connect(mBackButton, &QToolButton::clicked, this, &RemoteWidget::goBack);
  QObject::connect(mForwardButton, &QToolButton::clicked, this, &RemoteWidget::goForward);
  QObject::connect(mUp, &QToolButton::clicked, this, &RemoteWidget::goUp);
  for (auto [key, fn] : {std::pair{QKeySequence(Qt::ALT | Qt::Key_Left), &RemoteWidget::goBack},
                         std::pair{QKeySequence(Qt::ALT | Qt::Key_Right), &RemoteWidget::goForward},
                         std::pair{QKeySequence(Qt::ALT | Qt::Key_Up), &RemoteWidget::goUp}}) {
    auto *sc = new QShortcut(key, this);
    QObject::connect(sc, &QShortcut::activated, this, fn);
  }
  // Backspace goes up, as in File Explorer (not while typing somewhere)
  for (QAbstractItemView *view : {static_cast<QAbstractItemView *>(ui.tree)}) {
    auto *sc = new QShortcut(QKeySequence(Qt::Key_Backspace), view);
    sc->setContext(Qt::WidgetShortcut);
    QObject::connect(sc, &QShortcut::activated, this, &RemoteWidget::goUp);
  }

  mAddress = new QStackedWidget;
  mAddress->setObjectName("AddressBox");
  mAddress->setAttribute(Qt::WA_StyledBackground);
  mAddress->setFixedHeight(38);
  auto *crumbPage = new QWidget;
  auto *ah = new QHBoxLayout(crumbPage);
  ah->setContentsMargins(8, 0, 4, 0);
  ah->setSpacing(2);
  auto *addrIcon = new QLabel;
  addrIcon->setPixmap(Theme::icon(isLocal ? "f_drive" : "cloud").pixmap(16, 16));
  ah->addWidget(addrIcon);
  mCrumbs = new QWidget;
  mCrumbs->setCursor(Qt::IBeamCursor); // empty space: type a path
  mCrumbs->setToolTip(tr("Click empty space to type a path (Ctrl+L)"));
  auto *ch = new QHBoxLayout(mCrumbs);
  ch->setContentsMargins(0, 0, 0, 0);
  ch->setSpacing(0);
  ah->addWidget(mCrumbs, 1);
  mCrumbs->installEventFilter(this);
  auto *copyPath = new QToolButton;
  copyPath->setIcon(Theme::icon("copy"));
  copyPath->setIconSize(QSize(16, 16));
  copyPath->setAutoRaise(true);
  copyPath->setToolTip(tr("Copy the path of this folder"));
  QObject::connect(copyPath, &QToolButton::clicked, this, [this]() {
    if (currentFolder().isValid()) {
      QGuiApplication::clipboard()->setText(spec(currentFolder()));
    }
  });
  ah->addWidget(copyPath);
  mAddress->addWidget(crumbPage);
  mPathEdit = new QLineEdit;
  mPathEdit->setObjectName("AddressEdit");
  mPathEdit->setToolTip(tr("Type or paste a path, then press Enter (Esc to cancel)"));
  mPathEdit->installEventFilter(this);
  QObject::connect(mPathEdit, &QLineEdit::returnPressed, this,
                   [this]() { finishTypingPath(true); });
  mAddress->addWidget(mPathEdit);
  nh->addWidget(mAddress, 1);
  auto *typePath = new QShortcut(QKeySequence(tr("Ctrl+L")), this);
  QObject::connect(typePath, &QShortcut::activated, this, &RemoteWidget::startTypingPath);
  // reached with Alt+D too, as in browsers and File Explorer
  auto *typePath2 = new QShortcut(QKeySequence(tr("Alt+D")), this);
  QObject::connect(typePath2, &QShortcut::activated, this, &RemoteWidget::startTypingPath);

  nh->addSpacing(6);
  mFilter = new QLineEdit;
  mFilter->setPlaceholderText(tr("Filter this folder"));
  mFilter->setClearButtonEnabled(true);
  mFilter->addAction(Theme::icon("search"), QLineEdit::LeadingPosition);
  mFilter->setFixedWidth(240);
  mFilter->setToolTip(tr("Show only items in this folder whose name "
                         "contains this text (Ctrl+F). Search looks in "
                         "subfolders too."));
  nh->addWidget(mFilter);
  v->insertWidget(2, nav);
  mVaultBanner = new VaultBanner;
  v->insertWidget(v->indexOf(ui.buttons) + 1, mVaultBanner);
  QObject::connect(mVaultBanner, &VaultBanner::unlockClicked, this,
                   [this]() { emit unlockVault(folderPath()); });
  QObject::connect(mVaultBanner, &VaultBanner::openClicked, this,
                   [this]() { emit openVault(folderPath()); });

  // ---- command row: what you can do here, or with the selection
  auto *bar = qobject_cast<QHBoxLayout *>(ui.buttons->layout());
  while (QLayoutItem *it = bar->takeAt(0)) {
    delete it;
  }
  bar->setContentsMargins(6, 3, 6, 3);
  bar->setSpacing(2);
  auto primary = [&](QToolButton *b, QHBoxLayout *into) {
    b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    // never squeeze below the natural width (that elides the labels)
    b->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    b->setIconSize(QSize(18, 18));
    mPrimaryButtons.append(b); // labels or icons only: see updateCommandBar()
    into->addWidget(b);
  };
  mHereGroup = new QWidget;
  auto *hereRow = new QHBoxLayout(mHereGroup);
  hereRow->setContentsMargins(0, 0, 0, 0);
  hereRow->setSpacing(2);
  primary(ui.buttonMkdir, hereRow);
  ui.buttonUpload->setProperty("accent", true);
  primary(ui.buttonUpload, hereRow);
  primary(ui.buttonMount, hereRow);
  bar->addWidget(mHereGroup);

  mSelectionGroup = new QWidget;
  auto *selRow = new QHBoxLayout(mSelectionGroup);
  selRow->setContentsMargins(0, 0, 0, 0);
  selRow->setSpacing(2);
  mCount = new QLabel;
  mCount->setProperty("badge", "warn");
  selRow->addWidget(mCount);
  selRow->addSpacing(4);
  primary(ui.buttonDownload, selRow);
  // Upload's own icon is drawn for the gold button, not for this one
  auto *into = new QAction(Theme::icon("upload"), ui.upload->text(), this);
  into->setToolTip(tr("Upload files or a folder into the selected folder (Ctrl+U)"));
  QObject::connect(into, &QAction::triggered, ui.upload, &QAction::trigger);
  mUploadInto = new QToolButton;
  mUploadInto->setAutoRaise(ui.buttonDownload->autoRaise());
  mUploadInto->setDefaultAction(into);
  primary(mUploadInto, selRow);
  mMkdirInto = new QToolButton;
  mMkdirInto->setAutoRaise(ui.buttonDownload->autoRaise());
  mMkdirInto->setDefaultAction(ui.mkdir);
  primary(mMkdirInto, selRow);
  primary(ui.buttonRename, selRow);
  primary(ui.buttonMove, selRow);
  ui.buttonPurge->setProperty("danger", true);
  primary(ui.buttonPurge, selRow);
  bar->addWidget(mSelectionGroup);

  mMore = new QToolButton;
  mMore->setIcon(Theme::icon("more"));
  mMore->setIconSize(QSize(18, 18));
  mMore->setToolTip(tr("More"));
  mMore->setPopupMode(QToolButton::InstantPopup);
  mMoreMenu = new QMenu(mMore);
  QObject::connect(mMoreMenu, &QMenu::aboutToShow, this,
                   [this]() { fillMoreMenu(mMoreMenu, false); });
  mMore->setMenu(mMoreMenu);
  bar->addWidget(mMore);
  auto *clear = new QToolButton;
  clear->setIcon(Theme::icon("close"));
  clear->setIconSize(QSize(16, 16));
  clear->setToolTip(tr("Clear the selection (Esc)"));
  QObject::connect(clear, &QToolButton::clicked, this, &RemoteWidget::clearSelection);
  selRow->addWidget(clear); // hidden with the selection group
  selRow->removeWidget(clear);
  bar->addWidget(clear);
  clear->setObjectName("ClearSelection");
  bar->addStretch(1);

  // Tools: compare, copy to, two-way sync and more, on the folder you are in
  // or a selected folder (the menu itself is made below)
  mToolsButton = new QToolButton;
  mToolsButton->setIcon(Theme::icon("tools"));
  mToolsButton->setIconSize(QSize(18, 18));
  mToolsButton->setText(tr("Tools"));
  mToolsButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  mToolsButton->setPopupMode(QToolButton::InstantPopup);
  mToolsButton->setToolTip(tr("Compare, copy to another remote, two-way sync and more"));
  bar->addWidget(mToolsButton);

  // Search: this folder and everything inside it (the filter only looks at
  // what is already shown)
  auto *search = new QToolButton;
  search->setIcon(Theme::icon("search"));
  search->setIconSize(QSize(18, 18));
  search->setText(tr("Search"));
  search->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  search->setToolTip(tr("Find files and folders by name in this folder and "
                        "all its subfolders (Ctrl+Shift+F)"));
  bar->addWidget(search);
  mSearchButton = search;
  auto *searchKey = new QShortcut(QKeySequence(tr("Ctrl+Shift+F")), this);
  auto openSearch = [this, model, remote, isLocal]() {
    QModelIndex folder = currentFolder();
    if (!folder.isValid()) {
      return; // the list of drives
    }
    const QPersistentModelIndex base(folder);
    auto *dialog = new SearchDialog(remote, model->path(folder).path(), isLocal, this);
    QObject::connect(dialog, &SearchDialog::openRequested, this,
                     [this, base](const QString &relativePath) {
                       if (base.isValid()) {
                         revealPath(base, relativePath.split('/', Qt::SkipEmptyParts), false);
                       }
                     });
    dialog->show();
  };
  QObject::connect(search, &QToolButton::clicked, this, openSearch);
  QObject::connect(searchKey, &QShortcut::activated, this, openSearch);

  auto *newTab = new QShortcut(QKeySequence::AddTab, this);
  QObject::connect(newTab, &QShortcut::activated, this,
                   &RemoteWidget::newTabRequested);

  // Icons | Details, as one switch
  auto *seg = new QWidget;
  seg->setObjectName("ViewSwitch");
  seg->setAttribute(Qt::WA_StyledBackground);
  auto *sh = new QHBoxLayout(seg);
  sh->setContentsMargins(2, 2, 2, 2);
  sh->setSpacing(2);
  auto viewButton = [&](const char *icon, const QString &tip) {
    auto *b = new QToolButton;
    b->setIcon(Theme::icon(icon));
    b->setIconSize(QSize(18, 18));
    b->setCheckable(true);
    b->setAutoExclusive(true);
    b->setToolTip(tip);
    sh->addWidget(b);
    return b;
  };
  mViewIcons = viewButton("view_grid", tr("Icons (Ctrl+Shift+1). Right-click for sizes; "
                                          "Ctrl+wheel to zoom"));
  mViewDetails = viewButton("view_list", tr("Details (Ctrl+Shift+2)"));
  bar->addSpacing(4);
  bar->addWidget(seg);
  {
    // icon sizes, as in File Explorer's View menu: right-click the switch
    auto *sizes = new QMenu(mViewIcons);
    mSizeGroup = new QActionGroup(sizes);
    const QList<QPair<QString, int>> options = {
        {tr("Extra large icons"), 96}, {tr("Large icons"), 64},
        {tr("Medium icons"), 48}, {tr("Small icons"), 32}};
    for (const auto &o : options) {
      QAction *a = sizes->addAction(o.first);
      a->setCheckable(true);
      a->setData(o.second);
      mSizeGroup->addAction(a);
      QObject::connect(a, &QAction::triggered, this, [this, px = o.second]() {
        applyIconSize(px);
        setIconView(true);
      });
    }
    mViewIcons->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(mViewIcons, &QWidget::customContextMenuRequested, this,
                     [this, sizes](const QPoint &p) { sizes->exec(mViewIcons->mapToGlobal(p)); });
  }
  mViewIcons->setShortcut(QKeySequence(tr("Ctrl+Shift+1")));
  mViewDetails->setShortcut(QKeySequence(tr("Ctrl+Shift+2")));
  QObject::connect(mViewIcons, &QToolButton::clicked, this, [this]() { setIconView(true); });
  QObject::connect(mViewDetails, &QToolButton::clicked, this, [this]() { setIconView(false); });

  mPaneButton = new QToolButton;
  mPaneButton->setIcon(Theme::icon("details"));
  mPaneButton->setIconSize(QSize(18, 18));
  mPaneButton->setCheckable(true);
  mPaneButton->setToolTip(tr("Details pane (Alt+P)"));
  mPaneButton->setShortcut(QKeySequence(tr("Alt+P")));
  bar->addWidget(mPaneButton);

  // "Shared with me" (Google Drive only) lives in the More menu
  if (!ui.checkBoxShared->isHidden()) {
    mSharedWithMe = new QAction(tr("Files shared with me"), this);
    mSharedWithMe->setCheckable(true);
    QObject::connect(mSharedWithMe, &QAction::toggled, ui.checkBoxShared,
                     &QCheckBox::setChecked);
  }
  ui.checkBoxShared->hide();
  for (QToolButton *b : {ui.buttonStream, ui.buttonSize, ui.buttonTree,
                         ui.buttonExport, ui.buttonLink}) {
    b->hide();
  }

  // Folder sizes in the Details view's Size column (saved, for every remote)
  mFolderSizes = new QAction(tr("Folder sizes"), this);
  mFolderSizes->setCheckable(true);
  mFolderSizes->setToolTip(
      tr("Works out each folder's size in the background. On a cloud remote "
         "this reads every file inside, which can take a while."));
  QObject::connect(mFolderSizes, &QAction::toggled, this, [this, model](bool on) {
    GetSettings()->setValue("Settings/showFolderSizes", on);
    if (on) {
      QHeaderView *hdr = ui.tree->header();
      hdr->setSectionHidden(1, false); // the sizes go there
    }
    model->setShowFolderSizes(on);
  });

  mUnfold = new QAction(tr("Arrows to unfold folders"), this);
  mUnfold->setCheckable(true);
  mUnfold->setToolTip(tr("In the list view, an arrow next to each folder shows what is in it "
                         "without leaving this folder"));
  QObject::connect(mUnfold, &QAction::toggled, this, [this](bool on) {
    GetSettings()->setValue("Settings/unfoldFolders", on);
    setUnfold(on);
    if (on) {
      setIconView(false); // only a list has arrows
    }
  });

  // ---- Tools: compare, remove duplicates, copy to, two-way sync, clean up.
  // They work on a selected folder, or the folder you are in.
  mToolsMenu = new QMenu(tr("Tools"), this);
  mToolsMenu->setIcon(Theme::icon("tools"));
  mToolsButton->setMenu(mToolsMenu);
  auto runTool = [this](ToolDialog::Tool tool) {
    const QModelIndex f = targetFolder();
    if (!f.isValid()) {
      return;
    }
    ToolDialog dialog(tool, spec(f), this);
    if (dialog.exec() == QDialog::Accepted) {
      emit addTransfer(
          dialog.message(), dialog.source(), dialog.dest(),
          RcloneCommands::withTransferDefaults(dialog.args(), GetTransferDefaults()) +
              GetDefaultRcloneOptionsList());
    }
  };
  auto *compare = mToolsMenu->addAction(Theme::icon("tool_compare"), tr("Compare with…"));
  QObject::connect(compare, &QAction::triggered, this, [=]() { runTool(ToolDialog::Compare); });
  auto *copyTo = mToolsMenu->addAction(Theme::icon("tool_copyto"), tr("Copy to another remote…"));
  QObject::connect(copyTo, &QAction::triggered, this, [=]() { runTool(ToolDialog::CopyTo); });
  auto *bisync = mToolsMenu->addAction(Theme::icon("tool_sync"), tr("Two-way sync…"));
  QObject::connect(bisync, &QAction::triggered, this, [=]() { runTool(ToolDialog::Bisync); });
  mToolsMenu->addSeparator();
  auto *space = mToolsMenu->addAction(Theme::icon("size"), tr("What takes up space…"));
  QObject::connect(space, &QAction::triggered, this, [this]() { showSpace(targetFolder()); });
  auto *link = mToolsMenu->addAction(Theme::icon("link"), tr("Download from a link…"));
  QObject::connect(link, &QAction::triggered, this, [=, this]() {
    const QModelIndex f = targetFolder();
    if (!f.isValid()) {
      return;
    }
    const QString folder = spec(f), path = model->path(f).path();
    const QString where = isLocal ? QDir::toNativeSeparators(path)
                                  : (QStringList{remote} + path.split('/', Qt::SkipEmptyParts))
                                        .join(QStringLiteral(" › "));
    LinkDialog dialog(where, this);
    if (dialog.exec() == QDialog::Accepted) {
      emit downloadLink(dialog.url(), dialog.name(), folder, where);
    }
  });
  mFolderTools = {compare, copyTo, bisync, space, link};
  mTools = {{Tool::Space, space}, {Tool::Link, link}, {Tool::Compare, compare}};
  if (!isLocal) {
    mToolsMenu->addSeparator();
    auto *dedupe = mToolsMenu->addAction(Theme::icon("tool_dupes"), tr("Remove duplicates…"));
    QObject::connect(dedupe, &QAction::triggered, this, [=]() { runTool(ToolDialog::Dedupe); });
    mTools.insert(Tool::Duplicates, dedupe);
    auto *cleanup = mToolsMenu->addAction(Theme::icon("delete"), tr("Empty trash / clean up…"));
    QObject::connect(cleanup, &QAction::triggered, this, [=, this]() {
      if (Theme::confirm(this, tr("Clean up"),
                         tr("Clean up %1?").arg(remote),
                         tr("Permanently deletes what the provider keeps in "
                            "its trash or as old versions. This cannot be "
                            "undone."),
                         tr("Clean up"), tr("Cancel"))) {
        emit addTransfer(tr("Clean up %1").arg(remote), remote + ":",
                         QString(),
                         RcloneCommands::cleanup(remote + ":") +
                             GetDefaultRcloneOptionsList());
      }
    });
  }

  ui.buttons->installEventFilter(this);
  QTimer::singleShot(0, this, [this]() { updateCommandBar(); });

  // ---- the list: Details and Icons views, footer, details pane
  ui.path->hide(); // replaced by the address box
  auto *split = new QHBoxLayout;
  split->setSpacing(8);
  auto *listCard = new QWidget;
  listCard->setProperty("card", true);
  listCard->setAttribute(Qt::WA_StyledBackground);
  auto *lc = new QVBoxLayout(listCard);
  lc->setContentsMargins(1, 1, 1, 0);
  lc->setSpacing(0);
  const int treePos = v->indexOf(ui.tree);
  v->removeWidget(ui.tree);
  lc->addWidget(ui.tree, 1);
  split->addWidget(listCard, 1);
  v->insertLayout(treePos, split, 1);

  // Details: the folder's contents as a flat list, like File Explorer
  // (mUnfold adds arrows that show a folder's contents in place)
  ui.tree->setRootIsDecorated(false);
  ui.tree->setItemsExpandable(false);
  ui.tree->setExpandsOnDoubleClick(false); // it opens the folder
  ui.tree->installEventFilter(this);
  QObject::connect(ui.tree, &QTreeView::collapsed, this, [this](const QModelIndex &folder) {
    // what can't be seen any more must not stay selected (and get deleted)
    QItemSelection hidden;
    for (const QModelIndex &i : ui.tree->selectionModel()->selectedRows(0)) {
      if (isBelow(i, folder)) {
        hidden.select(i, i);
      }
    }
    if (!hidden.isEmpty()) {
      ui.tree->selectionModel()->select(
          hidden, QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
    }
  });
  ui.tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
  ui.tree->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(ui.tree, &QWidget::customContextMenuRequested, this,
                   [this](const QPoint &pos) {
                     showContextMenu(ui.tree->viewport()->mapToGlobal(pos),
                                     ui.tree->indexAt(pos));
                   });
  QObject::connect(ui.tree, &QAbstractItemView::activated, this,
                   [this](const QModelIndex &i) { openItem(i.siblingAtColumn(0)); });

  // ---- Icons view (large icons, open folders by double-click)
  mGrid = new QListView;
  mGrid->setObjectName("IconGrid");
  mGrid->setModel(model);
  mGrid->setViewMode(QListView::IconMode);
  mGrid->setSpacing(4);
  mGrid->setResizeMode(QListView::Adjust);
  mGrid->setMovement(QListView::Static);
  mGrid->setWordWrap(true);
  mGrid->setTextElideMode(Qt::ElideRight);
  // names may wrap onto two lines, so items are not uniform in height
  mGrid->setUniformItemSizes(false);
  mGrid->setLayoutMode(QListView::Batched); // stays responsive in huge folders
  mGrid->setBatchSize(200);
  mGrid->setSelectionMode(QAbstractItemView::ExtendedSelection);
  mGrid->setFrameShape(QFrame::NoFrame);
  mGrid->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(mGrid, &QWidget::customContextMenuRequested, this,
                   [this](const QPoint &pos) {
                     showContextMenu(mGrid->viewport()->mapToGlobal(pos), mGrid->indexAt(pos));
                   });
  mGrid->setMouseTracking(true);
  mGrid->setItemDelegate(new ThumbDelegate(
      model, [this](const QModelIndex &i) { return spec(i); }, mGrid));
  {
    // repaint once for a burst of finished previews, and only when visible
    auto *repaint = new QTimer(this);
    repaint->setSingleShot(true);
    repaint->setInterval(120);
    QObject::connect(repaint, &QTimer::timeout, this, [this]() {
      if (mGrid->isVisible()) {
        mGrid->viewport()->update();
      }
    });
    QObject::connect(Thumbnails::instance(), &Thumbnails::ready, repaint,
                     [repaint]() { repaint->start(); });
    QObject::connect(Thumbnails::instance(), &Thumbnails::enabledChanged, this, [this](bool on) {
      if (mPreviews) {
        const QSignalBlocker b(mPreviews);
        mPreviews->setChecked(on); // other tabs follow
      }
      mGrid->viewport()->update();
    });
  }
  // drag files from File Explorer onto the grid to upload (as in Details)
  mGrid->setAcceptDrops(true);
  mGrid->setDragDropMode(QAbstractItemView::DropOnly);
  mGrid->setDropIndicatorShown(true);
  // drops arrive at the viewport, which does not accept them by itself
  mGrid->viewport()->setAcceptDrops(true);
  ui.tree->viewport()->setAcceptDrops(true);
  lc->addWidget(mGrid, 1);

  // mirror the grid selection into the tree: all actions read the tree's
  // selection, so they work the same in both views
  QObject::connect(mGrid->selectionModel(), &QItemSelectionModel::selectionChanged,
                   this, [this, model]() {
                     if (mSyncingFromGrid) {
                       return;
                     }
                     const QModelIndex parent = mGrid->rootIndex();
                     QList<int> rows;
                     for (const QModelIndex &i : mGrid->selectionModel()->selectedIndexes()) {
                       rows << i.row();
                     }
                     const QItemSelection sel = rowRuns(model, parent, rows);
                     mSyncingFromGrid = true;
                     const QModelIndex cur = mGrid->currentIndex();
                     if (cur.isValid()) {
                       ui.tree->selectionModel()->setCurrentIndex(
                           cur, QItemSelectionModel::NoUpdate);
                     }
                     ui.tree->selectionModel()->select(
                         sel, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
                     mSyncingFromGrid = false;
                   });
  mGrid->viewport()->installEventFilter(this); // Ctrl+wheel zoom, mouse back/forward
  ui.tree->viewport()->installEventFilter(this); // mouse back/forward
  applyIconSize(GetSettings()->value("Settings/gridIconSize", 64).toInt());
  QObject::connect(mGrid, &QListView::activated, this,
                   [this](const QModelIndex &index) { openItem(index); });
  auto *backspace = new QShortcut(QKeySequence(Qt::Key_Backspace), mGrid);
  backspace->setContext(Qt::WidgetShortcut);
  QObject::connect(backspace, &QShortcut::activated, this, &RemoteWidget::goUp);
  for (QWidget *view : {static_cast<QWidget *>(ui.tree), static_cast<QWidget *>(mGrid)}) {
    auto *esc = new QShortcut(QKeySequence(Qt::Key_Escape), view);
    esc->setContext(Qt::WidgetShortcut);
    QObject::connect(esc, &QShortcut::activated, this, &RemoteWidget::clearSelection);
    // the space bar: a quick look at the selected file
    auto *space = new QShortcut(QKeySequence(Qt::Key_Space), view);
    space->setContext(Qt::WidgetShortcut);
    QObject::connect(space, &QShortcut::activated, this, [this]() {
      const QModelIndexList sel = selectedItems();
      if (sel.size() == 1) {
        previewItem(sel.front());
      }
    });
#ifdef Q_OS_MACOS
    // Qt leaves Return to renaming here, as the Finder does; this app opens
    // with it everywhere
    for (const auto key : {Qt::Key_Return, Qt::Key_Enter}) {
      auto *open = new QShortcut(QKeySequence(key), view);
      open->setContext(Qt::WidgetShortcut);
      QObject::connect(open, &QShortcut::activated, this, [this]() {
        const QModelIndexList sel = selectedItems();
        if (sel.size() == 1) {
          openItem(sel.front());
        }
      });
    }
#endif
    // Del and F2 come with the Delete and Rename actions themselves (a
    // second shortcut for the same key would make Qt ignore both)
  }

  mFooter = new QLabel;
  mFooter->setObjectName("ListFooter");
  mFooter->setTextFormat(Qt::PlainText);
  mFooter->setProperty("secondary", true);
  lc->addWidget(mFooter);

  mPane = new DetailsPane(remote, isLocal, model);
  split->addWidget(mPane);
  QObject::connect(mPane, &DetailsPane::openRequested, this,
                   [this]() { openItem(targetItem()); });
  QObject::connect(mPane, &DetailsPane::downloadRequested, ui.download, &QAction::trigger);
  QObject::connect(mPane, &DetailsPane::linkRequested, ui.link, &QAction::trigger);
  QObject::connect(mPane, &DetailsPane::newTabRequested, mNewTab, &QAction::trigger);
  QObject::connect(mPane, &DetailsPane::mirrorRequested, mMirror, &QAction::trigger);
  QObject::connect(mPane, &DetailsPane::pinRequested, mPin, &QAction::trigger);
  QObject::connect(mPane, &DetailsPane::spaceRequested, this, [this]() {
    showSpace(mIsLocal ? targetFolder() : mModel->index(0, 0, QModelIndex()));
  });
  const bool paneOn = GetSettings()->value("Settings/detailsPane", true).toBool();
  mPaneButton->setChecked(paneOn);
  mPane->setVisible(paneOn);
  QObject::connect(mPaneButton, &QToolButton::toggled, this, [this](bool on) {
    GetSettings()->setValue("Settings/detailsPane", on);
    mPane->setVisible(on);
    if (on) {
      scheduleSelectionUpdate();
    }
  });

  ui.tree->setUniformRowHeights(true); // much faster with large folders

  // Details columns: right-click the header to choose (as in File Explorer)
  {
    QHeaderView *hdr = ui.tree->header();
    hdr->setMinimumSectionSize(72);
    // another column got wider, narrower, hidden or shown
    auto *fit = new QTimer(this);
    fit->setSingleShot(true);
    fit->setInterval(0);
    QObject::connect(fit, &QTimer::timeout, this, &RemoteWidget::fitNameColumn);
    QObject::connect(hdr, &QHeaderView::sectionResized, fit, qOverload<>(&QTimer::start));
    hdr->setContextMenuPolicy(Qt::CustomContextMenu);
    const QStringList hidden =
        GetSettings()->value("Settings/hiddenColumns", QStringList{"4", "5"}).toStringList();
    for (int c = 1; c < model->columnCount(QModelIndex()); ++c) {
      hdr->setSectionHidden(c, hidden.contains(QString::number(c)));
    }
    QObject::connect(hdr, &QWidget::customContextMenuRequested, this,
                     [this, hdr, model](const QPoint &pos) {
                       QMenu menu;
                       for (int c = 1; c < model->columnCount(QModelIndex()); ++c) {
                         QAction *a = menu.addAction(
                             model->headerData(c, Qt::Horizontal, Qt::DisplayRole).toString());
                         a->setCheckable(true);
                         a->setChecked(!hdr->isSectionHidden(c));
                         QObject::connect(a, &QAction::toggled, this, [this, hdr, c](bool on) {
                           hdr->setSectionHidden(c, !on);
                           if (on) {
                             ui.tree->resizeColumnToContents(c);
                           }
                           QStringList hiddenNow;
                           for (int i = 1; i < hdr->count(); ++i) {
                             if (hdr->isSectionHidden(i)) {
                               hiddenNow << QString::number(i);
                             }
                           }
                           GetSettings()->setValue("Settings/hiddenColumns", hiddenNow);
                         });
                       }
                       menu.addSeparator();
                       menu.addAction(mFolderSizes);
                       menu.addAction(mUnfold);
                       menu.exec(hdr->mapToGlobal(pos));
                     });
  }
  mFolderSizes->setChecked(GetSettings()->value("Settings/showFolderSizes", false).toBool());
  if (GetSettings()->value("Settings/unfoldFolders", true).toBool()) {
    const QSignalBlocker block(mUnfold); // the view chosen last stays
    mUnfold->setChecked(true);
    setUnfold(true);
  }
  ui.tree->setAnimated(false);
  ui.tree->setIconSize(QSize(22, 22));
  ui.tree->setFrameShape(QFrame::NoFrame);
  ui.tree->header()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  ui.tree->header()->setHighlightSections(false);

  // ---- filter
  // Typing and model updates (a big folder arriving, sorting) can come in
  // bursts: apply the filter once things settle instead of for each of them.
  mFilterTimer = new QTimer(this);
  mFilterTimer->setSingleShot(true);
  mFilterTimer->setInterval(150);
  QObject::connect(mFilterTimer, &QTimer::timeout, this, [this]() { applyFilter(); });
  QObject::connect(mFilter, &QLineEdit::textChanged, this,
                   [this](const QString &text) {
                     if (text.trimmed().isEmpty()) {
                       mFilterTimer->stop();
                       applyFilter(); // showing everything again is instant
                     } else {
                       mFilterTimer->start();
                     }
                   });
  QObject::connect(model, &QAbstractItemModel::rowsInserted, this,
                   [this](const QModelIndex &parent) {
                     if (!mFilter->text().isEmpty() &&
                         (parent == mFilterFolder || (unfolds() && isBelow(parent, mFolder)))) {
                       mFilterTimer->start();
                     }
                     if (parent == mFolder) {
                       scheduleSelectionUpdate(); // the footer counts
                     }
                   });
  QObject::connect(model, &QAbstractItemModel::rowsRemoved, this,
                   [this](const QModelIndex &parent) {
                     if (parent == mFolder) {
                       scheduleSelectionUpdate();
                     }
                   });
  QObject::connect(model, &QAbstractItemModel::dataChanged, this,
                   [this](const QModelIndex &a) {
                     // a folder size arriving, a rename: the pane may show it
                     if (a.parent() == mFolder || a == mFolder ||
                         ui.tree->selectionModel()->isSelected(a)) {
                       scheduleSelectionUpdate();
                     }
                   });
  // (sorting another folder, e.g. one loading in the background, is none of
  // our business)
  QObject::connect(
      model, &QAbstractItemModel::layoutChanged, this,
      [this](const QList<QPersistentModelIndex> &parents,
             QAbstractItemModel::LayoutChangeHint) {
        if (!mFilter->text().isEmpty() &&
            (parents.isEmpty() || parents.contains(mFilterFolder))) {
          mFilterTimer->start();
        }
      });

  auto *find = new QShortcut(QKeySequence::Find, this);
  QObject::connect(find, &QShortcut::activated, this, [this]() {
    mFilter->setFocus();
    mFilter->selectAll();
  });
  auto *escape = new QShortcut(QKeySequence(Qt::Key_Escape), mFilter);
  escape->setContext(Qt::WidgetShortcut);
  QObject::connect(escape, &QShortcut::activated, this, [this]() {
    mFilter->clear();
    (mGrid->isVisible() ? static_cast<QWidget *>(mGrid) : ui.tree)->setFocus();
  });

  // the breadcrumb arrows are pixmaps in the theme's colour: redraw on a switch
  QObject::connect(Theme::notifier(), &Theme::Notifier::changed, this,
                   [this, addrIcon, isLocal]() {
                     addrIcon->setPixmap(Theme::icon(isLocal ? "f_drive" : "cloud").pixmap(16, 16));
                     updateBreadcrumbs();
                     mSelectionTimer->start(); // the big icon in the details pane
                   });

  mSelectionTimer = new QTimer(this);
  mSelectionTimer->setSingleShot(true);
  mSelectionTimer->setInterval(0);
  QObject::connect(mSelectionTimer, &QTimer::timeout, this, &RemoteWidget::updateSelectionUi);

  // the list is the default; the choice is remembered
  const bool icons = GetSettings()->value("Settings/remoteView").toString() == "icons";
  QTimer::singleShot(0, this, [this, icons]() { setIconView(icons); });
}

// ---------------------------------------------------------------------------
// where you are
// ---------------------------------------------------------------------------

QString RemoteWidget::spec(const QModelIndex &index) const {
  QString p = mModel->path(index).path();
  if (mIsLocal) {
    return QDir::toNativeSeparators(p);
  }
  if (p == ".") {
    p.clear();
  }
  return mModel->isFolder(index) ? mRemote + ":" + p
                                 : RcloneCommands::fileSpec(mType, mRemote, p);
}

QString RemoteWidget::itemSpec(const QModelIndex &index) const {
  const QString p = mModel->path(index).path();
  return mModel->isFolder(index) ? mRemote + ":" + p
                                 : RcloneCommands::fileSpec(mType, mRemote, p);
}

void RemoteWidget::navigateTo(const QModelIndex &folderIn, bool remember) {
  const QModelIndex folder = folderIn.siblingAtColumn(0);
  if (!folder.isValid() && !mIsLocal) {
    return;
  }
  if (folder.isValid() && !mModel->isFolder(folder)) {
    return;
  }
  if (folder == QModelIndex(mFolder) && (folder.isValid() || mFolder.isValid() == folder.isValid())) {
    if (mAddress->currentIndex() != 0) {
      mAddress->setCurrentIndex(0);
    }
    return;
  }
  if (remember) {
    if (mFolder.isValid() || mIsLocal) {
      mBack.append(mFolder);
      while (mBack.size() > 50) {
        mBack.removeFirst();
      }
    }
    mForward.clear();
  }
  // a new folder starts unfiltered, as in File Explorer
  if (!mFilter->text().isEmpty()) {
    QSignalBlocker block(mFilter);
    mFilter->clear();
  }
  mFolder = folder;
  mModel->fetchMore(folder);
  clearSelection();
  ui.tree->setRootIndex(folder);
  ui.tree->selectionModel()->setCurrentIndex(QModelIndex(), QItemSelectionModel::NoUpdate);
  showFolderInGrid(folder); // also applies the (now empty) filter
  ui.tree->scrollToTop();
  if (mLoadError && !mLoadError->isHidden()) {
    mLoadError->hide(); // about the folder shown before (a new failure shows again)
  }
  mAddress->setCurrentIndex(0);
  updateBreadcrumbs();
  scheduleSelectionUpdate();
}

void RemoteWidget::goBack() {
  while (!mBack.isEmpty()) {
    const QPersistentModelIndex to = mBack.takeLast();
    if (!to.isValid() && !mIsLocal) {
      continue; // gone meanwhile (deleted, or listed again)
    }
    mForward.append(mFolder);
    navigateTo(to, false);
    return;
  }
}

void RemoteWidget::goForward() {
  while (!mForward.isEmpty()) {
    const QPersistentModelIndex to = mForward.takeLast();
    if (!to.isValid() && !mIsLocal) {
      continue;
    }
    mBack.append(mFolder);
    navigateTo(to, false);
    return;
  }
}

void RemoteWidget::goUp() {
  if (!mFolder.isValid()) {
    return;
  }
  const QPersistentModelIndex from = mFolder;
  const QModelIndex above = mFolder.parent();
  if (!above.isValid() && !mIsLocal) {
    return; // already at the top of the remote
  }
  navigateTo(above);
  if (from.isValid()) {
    selectOnly(from); // the folder you came from, as in File Explorer
  }
}

void RemoteWidget::startTypingPath() {
  QString shown;
  if (mFolder.isValid()) {
    shown = spec(mFolder);
  } else if (!mIsLocal) {
    shown = mRemote + ":";
  }
  mPathEdit->setText(shown);
  mAddress->setCurrentIndex(1);
  mPathEdit->setFocus();
  mPathEdit->selectAll();
}

void RemoteWidget::finishTypingPath(bool go) {
  if (mAddress->currentIndex() != 1) {
    return;
  }
  const QString text = mPathEdit->text().trimmed();
  mAddress->setCurrentIndex(0);
  (mGrid->isVisible() ? static_cast<QWidget *>(mGrid) : ui.tree)->setFocus();
  if (!go || text.isEmpty()) {
    return;
  }
  QString path = text;
  if (!mIsLocal) {
    // "Dropbox:Photos" or just "Photos"; another remote's path is refused
    static const QRegularExpression other(QStringLiteral("^([^/\\\\:]+):"));
    const auto m = other.match(path);
    if (m.hasMatch()) {
      if (m.captured(1) != mRemote) {
        Theme::warn(this, tr("Go to"), tr("That path is on another remote."),
                    tr("This tab shows %1. Open other remotes from the sidebar.").arg(mRemote));
        return;
      }
      path = path.mid(m.capturedLength());
    }
  }
  openPath(path);
}

void RemoteWidget::uploadDropped(const QStringList &localPaths, const QString &folder) {
  const QString &remote = mRemote;
  auto settings = GetSettings();
  bool driveShared = ui.checkBoxShared->checkState();
  (driveShared
       ? settings->setValue("Settings/driveShared", Qt::Checked)
       : settings->setValue("Settings/driveShared", Qt::Unchecked));

  activateWindow(); // the window the files were dropped on comes to the front
  if (driveShared) {
    QMessageBox::information(this, tr("Upload"),
                             tr("Files cannot be uploaded to \"Shared with me\"."));
    return;
  }
  const QStringList paths = DropUpload::normalize(localPaths);
  if (paths.isEmpty() || !uploadHereAnyway(folder)) {
    return;
  }
  const QDir destPath(folder);
  // the top of the remote is "." here: shown and passed as "remote:"
  const QString folderPath = destPath.path() == "." ? QString() : destPath.path();

  if (paths.size() == 1) {
    const QString path = paths.front();
    const QString name = QFileInfo(path).fileName();
    QString dest = folderPath;
    if (QFileInfo(path).isDir() && !name.isEmpty()) {
      dest = folderPath.isEmpty() ? name : folderPath + "/" + name;
    }
    TransferDialog t(false, true, remote, dest, true, this);
    t.setSource(path);
    t.setVaults(mOpenVaults, vaultAt(folder));
    runTransfer(&t);
    return;
  }
  TransferDialog t(false, true, remote, folderPath, false, this);
  t.setLocalItems(paths);
  t.setVaults(mOpenVaults, vaultAt(folder));
  runTransfer(&t);
}

void RemoteWidget::runTransfer(TransferDialog *dialog) {
  if (dialog->exec() != QDialog::Accepted) {
    return;
  }
  if (!dialog->vault().isEmpty()) {
    emit uploadIntoVault(dialog);
    return;
  }
  for (const TransferDialog::Run &run : dialog->runs()) {
    emit addTransfer(run.title, run.source, run.dest, run.args);
  }
}

void RemoteWidget::addPinAction(QMenu *menu) {
  const QModelIndex f = targetFolder();
  const QString p = f.isValid() ? mModel->path(f).path() : QString();
  if (p.isEmpty() || p == ".") {
    return; // the top of a remote has its card on Home already
  }
  const bool pinned = Home::Pins::contains(mRemote, p);
  mPin->setText(pinned ? tr("Unpin from Home") : tr("Pin to Home"));
  mPin->setToolTip(pinned ? tr("Remove it from Pinned on Home")
                          : tr("Show it under Pinned on Home, one click away"));
  menu->addAction(mPin);
}

void RemoteWidget::openPath(const QString &pathIn) {
  QString path = QDir::fromNativeSeparators(pathIn); // may end in a space, on a cloud
  QStringList parts;
  for (const QString &p : path.split('/', Qt::SkipEmptyParts)) {
    if (p == ".") {
      continue;
    }
    if (p == "..") {
      if (!parts.isEmpty()) {
        parts.removeLast();
      }
      continue;
    }
    parts << p;
  }
  if (mIsLocal) {
    // Windows: the first part is a drive ("C:")
    if (parts.isEmpty()) {
      navigateTo(QModelIndex());
      return;
    }
    const QString drive = parts.takeFirst().toUpper();
    for (int r = 0; r < mModel->rowCount(QModelIndex()); ++r) {
      const QModelIndex root = mModel->index(r, 0, QModelIndex());
      if (mModel->path(root).path().toUpper().startsWith(drive)) {
        revealPath(root, parts, true);
        return;
      }
    }
    Theme::warn(this, tr("Go to"), tr("There is no such drive."), ForMessage(pathIn));
    return;
  }
  const QModelIndex root = mModel->index(0, 0, QModelIndex());
  if (root.isValid()) {
    revealPath(root, parts, true);
  }
}

// ---------------------------------------------------------------------------
// what is selected
// ---------------------------------------------------------------------------

QModelIndexList RemoteWidget::selectedItems() const {
  QModelIndexList out;
  const QModelIndex folder = mFolder;
  const QModelIndexList rows = ui.tree->selectionModel()->selectedRows(0);
  bool deeper = false;
  for (const QModelIndex &i : rows) {
    if (mModel->isSpecial(i)) {
      continue;
    }
    if (i.parent() == folder) {
      out << i;
    } else if (unfolds() && isBelow(i, folder)) {
      out << i;
      deeper = true;
    }
  }
  if (!deeper) {
    std::sort(out.begin(), out.end(),
              [](const QModelIndex &a, const QModelIndex &b) { return a.row() < b.row(); });
    return out;
  }
  // in unfolded folders: a selected folder stands for everything in it, and
  // the order is the one on the screen
  const QSet<QModelIndex> all(out.cbegin(), out.cend());
  QList<QPair<QList<int>, QModelIndex>> sorted;
  for (const QModelIndex &i : std::as_const(out)) {
    QList<int> place;
    bool covered = false;
    for (QModelIndex up = i; up.isValid() && up != folder; up = up.parent()) {
      covered = covered || (up != i && all.contains(up));
      place.prepend(up.row());
    }
    if (!covered) {
      sorted.append({place, i});
    }
  }
  std::sort(sorted.begin(), sorted.end(),
            [](const auto &a, const auto &b) { return a.first < b.first; });
  out.clear();
  for (const auto &entry : std::as_const(sorted)) {
    out << entry.second;
  }
  return out;
}

bool RemoteWidget::isBelow(QModelIndex index, const QModelIndex &folder) const {
  while (index.isValid()) {
    index = index.parent();
    if (index == folder) {
      return true;
    }
  }
  return false;
}

QModelIndex RemoteWidget::commonFolder(const QModelIndexList &items) const {
  QModelIndex folder = items.isEmpty() ? currentFolder() : items.front().parent();
  for (const QModelIndex &i : items) {
    while (folder.isValid() && !isBelow(i, folder)) {
      folder = folder.parent();
    }
  }
  return folder;
}

void RemoteWidget::setUnfold(bool on) {
  if (!on) {
    // back to a flat list: nothing hidden or selected inside other folders
    filterRows(mFolder, QString());
    ui.tree->collapseAll();
  }
  ui.tree->setRootIsDecorated(on);
  ui.tree->setItemsExpandable(on);
  if (!mFilter->text().isEmpty()) {
    applyFilter();
  }
  scheduleSelectionUpdate();
}

void RemoteWidget::refreshFolder() {
  const QModelIndex top = currentFolder();
  if (!top.isValid()) {
    return;
  }
  QList<QPersistentModelIndex> folders{top};
  if (unfolds()) {
    for (qsizetype at = 0; at < folders.size(); ++at) {
      const QModelIndex folder = folders[at];
      if (mModel->needsLoad(folder)) {
        continue;
      }
      for (int r = 0; r < mModel->rowCount(folder); ++r) {
        const QModelIndex child = mModel->index(r, 0, folder);
        if (mModel->isFolder(child) && ui.tree->isExpanded(child)) {
          folders << child;
        }
      }
    }
  }
  for (const QPersistentModelIndex &f : std::as_const(folders)) {
    if (f.isValid()) {
      mModel->refresh(f);
    }
  }
}

// Lists a folder again if its contents are known already: something was put
// into it, and it may be unfolded.
void RemoteWidget::refreshLoaded(const QString &path) {
  QModelIndex at = mIsLocal ? QModelIndex() : mModel->index(0, 0, QModelIndex());
  for (const QString &part : path.split('/', Qt::SkipEmptyParts)) {
    if (!at.isValid() || mModel->needsLoad(at)) {
      return;
    }
    QModelIndex next;
    for (int r = 0; r < mModel->rowCount(at) && !next.isValid(); ++r) {
      const QModelIndex child = mModel->index(r, 0, at);
      if (mModel->isFolder(child) &&
          mModel->data(child, Qt::DisplayRole).toString() == part) {
        next = child;
      }
    }
    at = next;
  }
  if (at.isValid() && !mModel->needsLoad(at)) {
    mModel->refresh(at);
  }
}

QModelIndex RemoteWidget::targetItem() const {
  const QModelIndexList sel = selectedItems();
  if (sel.size() == 1) {
    return sel.front();
  }
  return sel.isEmpty() ? currentFolder() : QModelIndex();
}

void RemoteWidget::startTool(Tool tool) {
  if (mTip) {
    mTip->hide(); // about something else
  }
  if (QAction *a = mTools.value(tool)) {
    QTimer::singleShot(0, a, &QAction::trigger); // once the tab is on screen
  }
}

void RemoteWidget::showTip(const QString &icon, const QString &text) {
  if (!mTip) {
    mTip = new ExplainBox(this);
    auto *close = new QToolButton;
    close->setIcon(Theme::icon("close"));
    close->setIconSize(QSize(12, 12));
    close->setFixedSize(20, 20);
    close->setAutoRaise(true);
    close->setToolTip(tr("Close"));
    close->setAccessibleName(tr("Close"));
    QObject::connect(close, &QToolButton::clicked, mTip, &QWidget::hide);
    static_cast<QGridLayout *>(mTip->layout())->addWidget(close, 0, 2, Qt::AlignVCenter);
    auto *v = static_cast<QVBoxLayout *>(ui.verticalLayout);
    v->insertWidget(v->indexOf(ui.buttons) + 1, mTip);
  }
  mTip->setLines({{icon, text}});
  mTip->show();
}

void RemoteWidget::showSpace(const QModelIndex &folder) {
  if (!folder.isValid()) {
    return;
  }
  const QPersistentModelIndex base(folder);
  auto *dialog = new SpaceDialog(mRemote, mModel->path(base).path(), mIsLocal, this);
  QObject::connect(dialog, &SpaceDialog::openRequested, this,
                   [this, base](const QString &relativePath) {
                     if (base.isValid()) {
                       revealPath(base, relativePath.split('/', Qt::SkipEmptyParts), false);
                     }
                   });
  dialog->show();
}

void RemoteWidget::refreshIfShown(const QString &folder) {
  if (mFolder.isValid() && spec(mFolder) == folder) {
    mModel->refresh(mFolder);
  }
}

QModelIndex RemoteWidget::targetFolder() const {
  const QModelIndexList sel = selectedItems();
  if (sel.size() == 1 && mModel->isFolder(sel.front())) {
    return sel.front();
  }
  return currentFolder();
}

void RemoteWidget::selectOnly(const QModelIndex &indexIn) {
  const QModelIndex index = indexIn.siblingAtColumn(0);
  if (!index.isValid()) {
    return;
  }
  ui.tree->selectionModel()->setCurrentIndex(
      index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
  ui.tree->scrollTo(index);
  if (mGrid && mGrid->isVisible()) {
    mSyncingFromGrid = true;
    mGrid->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
    mSyncingFromGrid = false;
    mGrid->scrollTo(index);
  }
}

void RemoteWidget::clearSelection() {
  if (mGrid) {
    mSyncingFromGrid = true;
    mGrid->selectionModel()->clearSelection();
    mSyncingFromGrid = false;
  }
  ui.tree->selectionModel()->clearSelection();
}

void RemoteWidget::scheduleSelectionUpdate() {
  if (mSelectionTimer) {
    mSelectionTimer->start();
  }
}

void RemoteWidget::updateSelectionUi() {
  const QModelIndexList sel = selectedItems();
  const int n = int(sel.size());
  const QModelIndex folder = currentFolder();
  const bool shared = ui.checkBoxShared->isChecked();
  bool anyTop = false;
  bool anyFolder = false;
  for (const QModelIndex &i : sel) {
    anyTop = anyTop || mModel->isTopLevel(i);
    anyFolder = anyFolder || mModel->isFolder(i);
  }
  const bool one = n == 1;
  const bool oneFolder = one && mModel->isFolder(sel.front());
  const bool oneFile = one && !oneFolder;
  const QModelIndex tf = targetFolder();

  ui.refresh->setEnabled(folder.isValid());
  ui.mkdir->setEnabled(tf.isValid() && !shared);
  ui.mkdir->setToolTip(oneFolder ? tr("New folder inside the selected folder (F7)")
                                 : tr("New folder (F7)"));
  ui.upload->setEnabled(tf.isValid() && !shared);
  ui.download->setEnabled(n > 0 || folder.isValid());
  ui.rename->setEnabled(one && !anyTop && !shared);
  ui.move->setEnabled(n > 0 && !anyTop && !shared);
  ui.purge->setEnabled(n > 0 && !anyTop && !shared);
  ui.mount->setEnabled(mMountSupported && tf.isValid() && (n == 0 || oneFolder));
  ui.stream->setEnabled(oneFile);
  ui.getSize->setEnabled(tf.isValid() && (n == 0 || oneFolder));
  ui.getTree->setEnabled(tf.isValid() && (n == 0 || oneFolder));
  ui.export_->setEnabled(tf.isValid() && (n == 0 || oneFolder));
  ui.link->setEnabled(targetItem().isValid());
  mOpen->setEnabled(oneFile);
  mMakeCopy->setEnabled(one && !anyTop && !shared);
  mNewTab->setEnabled(tf.isValid());
  mMirror->setEnabled(tf.isValid() && !mIsLocal);
  for (QAction *a : std::as_const(mFolderTools)) {
    a->setEnabled(tf.isValid());
  }
  mToolsButton->setEnabled(tf.isValid());

  mHereGroup->setVisible(n == 0);
  mSelectionGroup->setVisible(n > 0);
  if (auto *clear = ui.buttons->findChild<QToolButton *>("ClearSelection")) {
    clear->setVisible(n > 0);
  }
  mUploadInto->setVisible(oneFolder && ui.upload->isEnabled());
  mMkdirInto->setVisible(oneFolder && ui.mkdir->isEnabled());
  ui.buttonRename->setVisible(one);
  ui.buttonMount->setVisible(!IsFlatpak());
  mCountText = tr("%n selected", nullptr, n);
  mCount->setText(mCountText);
  mCount->setAccessibleName(mCountText);
  updateCommandBar();
  updateFooter();
  if (mPane && mPane->isVisible()) {
    mPane->show(folder, sel, ui.checkBoxShared->isChecked());
  }
}

QString RemoteWidget::folderPath() const {
  const QModelIndex folder = currentFolder();
  const QString path = folder.isValid() ? mModel->path(folder).path() : QString();
  return path == QLatin1String(".") ? QString() : path;
}

void RemoteWidget::setOpenVaults(const QHash<QString, QString> &vaults) {
  mOpenVaults = vaults;
  updateVaultBanner();
}

void RemoteWidget::updateVaultBanner() {
  mVaultBanner->show(mVaultKind, mOpenVaults.value(mRemote + ":" + folderPath()),
                     mMountSupported && !IsFlatpak());
}

// The vault whose own folder on the cloud this is, if files can be put into it.
QString RemoteWidget::vaultAt(const QString &folder) const {
  const QString path = folder == QLatin1String(".") ? QString() : folder;
  return mVaultKind == Vault::Kind::Vault && path == folderPath() && VaultTool::isSupported()
             ? mRemote + ":" + path
             : QString();
}

// A vault that can't be opened here. For others the Upload window offers to
// put the files into the vault.
bool RemoteWidget::uploadHereAnyway(const QString &folder) {
  const QString path = folder == QLatin1String(".") ? QString() : folder;
  return mVaultKind == Vault::Kind::None || path != folderPath() || !vaultAt(folder).isEmpty() ||
         ConfirmUploadBesideVault(this);
}

void RemoteWidget::updateFooter() {
  if (!mFooter) {
    return;
  }
  const QModelIndex folder = currentFolder();
  mVaultKind = Vault::Kind::None;
  if (!mIsLocal && !folder.isValid()) {
    mFooter->clear();
    updateVaultBanner();
    return;
  }
  if (folder.isValid() && (mModel->needsLoad(folder) || mModel->isFolderLoading(folder))) {
    mFooter->setText(tr("Loading…"));
    updateVaultBanner();
    return;
  }
  QStringList vaultFiles;
  int files = 0, folders = 0, shown = 0, shownFolders = 0;
  const int rows = mModel->rowCount(folder);
  for (int r = 0; r < rows; ++r) {
    const QModelIndex c = mModel->index(r, 0, folder);
    if (mModel->isSpecial(c)) {
      continue;
    }
    (mModel->isFolder(c) ? folders : files)++;
    if (const Item *it = mModel->item(c);
        it && !it->isFolder && it->name.endsWith(QLatin1String(".cryptomator"))) {
      vaultFiles << it->name;
    }
    if (!ui.tree->isRowHidden(r, folder)) {
      ++shown;
      shownFolders += mModel->isFolder(c) ? 1 : 0;
    }
  }
  mVaultKind = VaultTool::isSupported() ? Vault::kindOf(vaultFiles) : Vault::Kind::None;
  updateVaultBanner();
  const int total = files + folders;
  QStringList parts;
  if (shown != total) {
    parts << tr("%1 of %n item(s) shown", nullptr, total).arg(shown);
  } else {
    parts << tr("%n item(s)", nullptr, total);
  }
  // while filtering, the folders among those shown
  if (folders > 0 && files > 0 && shown == total) {
    parts << tr("%n folder(s)", nullptr, folders);
  } else if (shown != total && shownFolders > 0 && shownFolders < shown) {
    parts << tr("%n folder(s)", nullptr, shownFolders);
  }
  const QModelIndexList sel = selectedItems();
  if (!sel.isEmpty()) {
    quint64 bytes = 0;
    bool allFiles = true;
    for (const QModelIndex &i : sel) {
      if (mModel->isFolder(i)) {
        allFiles = false;
      } else if (const Item *it = mModel->item(i)) {
        bytes += it->size;
      }
    }
    QString s = tr("%n selected", nullptr, int(sel.size()));
    if (allFiles) {
      s += " (" + NiceSize(qint64(bytes)) + ")";
    }
    parts << s;
  }
  mFooter->setText(parts.join(QStringLiteral("  ·  ")));
}

// ---------------------------------------------------------------------------
// menus
// ---------------------------------------------------------------------------

namespace {
bool isMedia(const QString &name) {
  static const QSet<QString> exts = {"mp4", "mkv", "mov", "avi", "wmv", "webm", "m4v", "mpg",
                                     "mpeg", "flv", "3gp", "ts", "mp3", "flac", "wav", "aac",
                                     "ogg", "m4a", "wma", "opus", "aiff"};
  return exts.contains(QFileInfo(name).suffix().toLower());
}
} // namespace

namespace {
// A small grey heading in a menu ("This folder", a file's name). Qt's own
// sections show no text in this style. The text is plain: names are never
// read as markup.
void addMenuHeading(QMenu *menu, const QString &text) {
  const QList<QAction *> actions = menu->actions();
  if (!actions.isEmpty() && !actions.last()->isSeparator()) {
    menu->addSeparator();
  }
  auto *label = new QLabel;
  label->setTextFormat(Qt::PlainText);
  label->setObjectName("MenuHeading");
  label->setText(label->fontMetrics().elidedText(text, Qt::ElideMiddle, 260));
  auto *action = new QWidgetAction(menu);
  action->setDefaultWidget(label);
  action->setEnabled(false);
  menu->addAction(action);
}
} // namespace

void RemoteWidget::fillMoreMenu(QMenu *menu, bool forContextMenu) {
  menu->clear();
  updateSelectionUi(); // what is enabled must match this very moment
  const QModelIndexList sel = selectedItems();
  const int n = int(sel.size());
  const bool oneFolder = n == 1 && mModel->isFolder(sel.front());
  const bool oneFile = n == 1 && !oneFolder;
  auto name = [this](const QModelIndex &i) {
    QString t = mModel->data(i, Qt::DisplayRole).toString();
    if (t == "/" || t.isEmpty() || t == ".") {
      t = mRemote;
    }
    return ForMessage(t);
  };

  auto addUpload = [this, menu]() {
    // the button's own icon is drawn for the gold button, not for a menu
    auto *upload = menu->addAction(Theme::icon("upload"), ui.upload->text(), ui.upload,
                                   &QAction::trigger);
    upload->setShortcut(ui.upload->shortcut());
    upload->setEnabled(ui.upload->isEnabled());
  };

  if (forContextMenu) {
    if (n == 0) {
      menu->addAction(ui.mkdir);
      addUpload();
      menu->addAction(ui.refresh);
    } else {
      if (oneFile) {
        menu->addAction(mOpen);
        const QPersistentModelIndex f = sel.front();
        const Item *it = mModel->item(f);
        if (it && QuickLook::kind(it->name) != QuickLook::None) {
          auto *preview = menu->addAction(Theme::icon("eye"), tr("Preview"));
          preview->setShortcut(QKeySequence(Qt::Key_Space));
          QObject::connect(preview, &QAction::triggered, this, [this, f]() { previewItem(f); });
        }
      } else if (oneFolder) {
        auto *open = menu->addAction(Theme::icon("open"), tr("Open"));
        const QPersistentModelIndex f = sel.front();
        QObject::connect(open, &QAction::triggered, this, [this, f]() { navigateTo(f); });
      }
      menu->addAction(ui.download);
      if (oneFolder) {
        addUpload();
        menu->addAction(ui.mkdir);
      }
      if (n == 1) {
        menu->addAction(ui.rename);
      }
      menu->addAction(ui.move);
      menu->addAction(ui.purge);
    }
    menu->addSeparator();
  }

  if (n == 0) {
    QModelIndex f = currentFolder();
    addMenuHeading(menu, f.isValid() ? tr("This folder") : tr("This PC"));
    if (!forContextMenu) {
      menu->addAction(ui.download);
    }
    menu->addAction(ui.getSize);
    menu->addAction(ui.getTree);
    menu->addAction(ui.export_);
    menu->addAction(ui.link);
    menu->addAction(mCopyPath);
    if (!mIsLocal) {
      menu->addAction(mMirror);
      addPinAction(menu);
    }
    addMenuHeading(menu, tr("Show"));
    menu->addAction(mUnfold);
    menu->addAction(mFolderSizes);
    menu->addAction(mShowHidden);
    if (mPreviews) {
      menu->addAction(mPreviews);
    }
    if (mSharedWithMe) {
      mSharedWithMe->setChecked(ui.checkBoxShared->isChecked());
      menu->addAction(mSharedWithMe);
    }
  } else if (oneFile) {
    addMenuHeading(menu, name(sel.front()));
    if (!forContextMenu) {
      menu->addAction(mOpen);
    }
    if (isMedia(mModel->data(sel.front(), Qt::DisplayRole).toString())) {
      menu->addAction(ui.stream);
    }
    menu->addSeparator();
    menu->addAction(ui.link);
    menu->addAction(mCopyPath);
    menu->addAction(mMakeCopy);
  } else if (oneFolder) {
    addMenuHeading(menu, name(sel.front()));
    menu->addAction(mNewTab);
    if (!IsFlatpak()) {
      menu->addAction(ui.mount);
    }
    if (!mIsLocal) {
      menu->addAction(mMirror);
      addPinAction(menu);
    }
    menu->addSeparator();
    menu->addAction(ui.getSize);
    menu->addAction(ui.getTree);
    menu->addAction(ui.export_);
    menu->addSeparator();
    menu->addAction(ui.link);
    menu->addAction(mCopyPath);
    menu->addAction(mMakeCopy);
  } else {
    addMenuHeading(menu, tr("%n items", nullptr, n));
    menu->addAction(mCopyPath);
  }
  if (forContextMenu && currentFolder().isValid()) {
    menu->addSeparator();
    menu->addMenu(mToolsMenu);
  }
}

void RemoteWidget::showContextMenu(const QPoint &globalPos, const QModelIndex &atIn) {
  const QModelIndex at = atIn.siblingAtColumn(0);
  if (!at.isValid() || mModel->isSpecial(at)) {
    clearSelection(); // empty space: about the folder you are in
  } else if (!ui.tree->selectionModel()->isRowSelected(at.row(), at.parent())) {
    selectOnly(at);
  }
  QMenu menu;
  fillMoreMenu(&menu, true);
  menu.exec(globalPos);
}

// ---------------------------------------------------------------------------
// opening files, making copies
// ---------------------------------------------------------------------------

void RemoteWidget::previewItem(const QModelIndex &indexIn) {
  const QPersistentModelIndex index = indexIn.siblingAtColumn(0);
  if (!index.isValid() || mModel->isSpecial(index) || mModel->isFolder(index)) {
    return;
  }
  const Item *it = mModel->item(index);
  if (!it) {
    return;
  }
  auto *look = new QuickLook(spec(index), it->name, it->size, this);
  QObject::connect(look, &QuickLook::openRequested, this, [this, index]() {
    if (index.isValid()) {
      openItem(index);
    }
  });
  look->show();
}

void RemoteWidget::openItem(const QModelIndex &indexIn) {
  const QModelIndex index = indexIn.siblingAtColumn(0);
  if (!index.isValid() || mModel->isSpecial(index)) {
    return;
  }
  if (mModel->isFolder(index)) {
    navigateTo(index);
    return;
  }
  const Item *it = mModel->item(index);
  const QString name = mModel->data(index, Qt::DisplayRole).toString();
  // Programs and scripts are not started straight from the cloud: a file
  // someone shared could do anything with this computer.
  if (OpenLocally::isRisky(name)) {
    Theme::warn(this, tr("Open"),
                tr("Programs and scripts are not opened from here."),
                tr("For safety, download %1 first and check it before running it.")
                    .arg(ForMessage(name)));
    return;
  }
  const QString remoteSpec = spec(index);
  if (it && it->size > OpenLocally::kAskAbove &&
      !Theme::confirm(this, tr("Open"), tr("Download %1 to open it?").arg(ForMessage(name)),
                      tr("It is %1. It goes to a temporary folder.")
                          .arg(NiceSize(qint64(it->size))),
                      tr("Download and open"), tr("Cancel"))) {
    return;
  }
  const QString local = OpenLocally::temporaryPathFor(name);
  if (local.isEmpty()) {
    Theme::warn(this, tr("Open"), tr("No temporary folder could be made."), QString());
    return;
  }
  QProcess process;
  UseRclonePassword(&process);
  process.setProgram(GetRclone());
  process.setArguments(QStringList() << "copyto" << GetRcloneConf() << GetDriveSharedWithMe()
                                     << GetDefaultRcloneOptionsList() << remoteSpec
                                     << local);
  process.setProcessChannelMode(QProcess::MergedChannels);
  ProgressDialog progress(tr("Open"), tr("Downloading…"), ForMessage(name), &process, this);
  if (progress.exec() == QDialog::Accepted && QFileInfo::exists(local)) {
    OpenLocally::markAsDownloaded(local);
    QDesktopServices::openUrl(QUrl::fromLocalFile(local));
  }
}

void RemoteWidget::makeCopy(const QModelIndex &indexIn) {
  const QModelIndex index = indexIn.siblingAtColumn(0);
  if (!index.isValid()) {
    return;
  }
  const QPersistentModelIndex folder(index.parent());
  QSet<QString> taken;
  for (int r = 0; r < mModel->rowCount(folder); ++r) {
    taken.insert(mModel->data(mModel->index(r, 0, folder), Qt::DisplayRole).toString().toLower());
  }
  const QString name = mModel->data(index, Qt::DisplayRole).toString();
  const QString copyName = OpenLocally::copyName(name, mModel->isFolder(index), taken);
  const QString parent = mModel->path(folder).path();
  const QString to = (parent == "." ? QString() : parent + "/") + copyName;
  QProcess process;
  UseRclonePassword(&process);
  process.setProgram(GetRclone());
  process.setArguments(QStringList() << (mModel->isFolder(index) ? "copy" : "copyto")
                                     << GetRcloneConf() << GetDriveSharedWithMe()
                                     << GetDefaultRcloneOptionsList()
                                     << "--ignore-existing" // the list may be out of date
                                     << itemSpec(index) << mRemote + ":" + to);
  process.setProcessChannelMode(QProcess::MergedChannels);
  ProgressDialog progress(tr("Make a copy"), tr("Copying…"), ForMessage(copyName), &process, this);
  if (progress.exec() == QDialog::Accepted && folder.isValid()) {
    mModel->refresh(folder);
  }
}

// ---------------------------------------------------------------------------
// events, views
// ---------------------------------------------------------------------------

// The name gets the room the other columns leave. In a narrow window that can
// be nothing: then it keeps enough to be read, and the others scroll sideways.
void RemoteWidget::fitNameColumn() {
  constexpr int kReadable = 220;
  QHeaderView *hdr = ui.tree->header();
  if (hdr->count() == 0) {
    return;
  }
  const int left = ui.tree->viewport()->width() - (hdr->length() - hdr->sectionSize(0));
  const auto mode = left < kReadable ? QHeaderView::Fixed : QHeaderView::Stretch;
  if (hdr->sectionResizeMode(0) != mode) {
    hdr->setSectionResizeMode(0, mode);
  }
  if (mode == QHeaderView::Fixed && hdr->sectionSize(0) != kReadable) {
    hdr->resizeSection(0, kReadable);
  }
}

bool RemoteWidget::eventFilter(QObject *o, QEvent *e) {
  if (o == ui.tree && e->type() == QEvent::KeyPress &&
      static_cast<QKeyEvent *>(e)->key() == Qt::Key_Asterisk) {
    return true; // Qt would unfold, and so list, every folder of the cloud
  }
  if (o == ui.buttons && (e->type() == QEvent::Resize || e->type() == QEvent::Show)) {
    updateCommandBar();
  }
  if (o == mCrumbs && e->type() == QEvent::MouseButtonPress) {
    auto *me = static_cast<QMouseEvent *>(e);
    if (me->button() == Qt::LeftButton) {
      startTypingPath(); // empty space next to the folder names
      return true;
    }
  }
  if (o == mPathEdit) {
    if (e->type() == QEvent::KeyPress &&
        static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape) {
      finishTypingPath(false);
      return true;
    }
    if (e->type() == QEvent::FocusOut) {
      // clicked elsewhere: back to the folder names, nothing opened
      QTimer::singleShot(0, this, [this]() {
        if (!mPathEdit->hasFocus()) {
          finishTypingPath(false);
        }
      });
    }
  }
  if (o == ui.tree->viewport() && e->type() == QEvent::Resize) {
    fitNameColumn();
  }
  if ((mGrid && o == mGrid->viewport()) || o == ui.tree->viewport()) {
    if (e->type() == QEvent::MouseButtonPress) {
      auto *me = static_cast<QMouseEvent *>(e);
      // the mouse's own back and forward buttons
      if (me->button() == Qt::BackButton) {
        goBack();
        return true;
      }
      if (me->button() == Qt::ForwardButton) {
        goForward();
        return true;
      }
    }
  }
  if (mGrid && o == mGrid->viewport() && e->type() == QEvent::Wheel) {
    auto *we = static_cast<QWheelEvent *>(e);
    if (we->modifiers() & Qt::ControlModifier) {
      static const int steps[] = {32, 48, 64, 96};
      int i = 0;
      while (i < 3 && steps[i] < mIconPx) {
        ++i;
      }
      i += we->angleDelta().y() > 0 ? 1 : -1;
      applyIconSize(steps[qBound(0, i, 3)]);
      return true;
    }
  }
  return QWidget::eventFilter(o, e);
}

void RemoteWidget::updateCommandBar() {
  // Step down gracefully as the window gets narrower so buttons never
  // overlap: labels go one by one from the end, then icons only. Labels that are
  // hidden stay available as tooltips.
  QList<QToolButton *> shown;
  for (QToolButton *b : std::as_const(mPrimaryButtons)) {
    if (!b->isHidden() && b->parentWidget() && !b->parentWidget()->isHidden()) {
      shown << b;
    }
  }
  // a button with its label is exactly as wide as it needs, so the gaps are even
  auto label = [](QToolButton *b, bool text) {
    b->setToolButtonStyle(text ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
    Theme::iconGap(b, text);
    b->ensurePolished(); // the font of its style
    const int width = b->fontMetrics().horizontalAdvance(b->text()) + b->iconSize().width() + 36;
    b->setMinimumWidth(text ? width : 0);
    b->setMaximumWidth(text ? width : QWIDGETSIZE_MAX);
  };
  auto fits = [this]() {
    QLayout *bar = ui.buttons->layout();
    for (QWidget *group : {mHereGroup, mSelectionGroup}) {
      group->layout()->invalidate();
      group->updateGeometry();
    }
    bar->invalidate();
    return bar->totalSizeHint().width() <= ui.buttons->width();
  };
  if (mCount) {
    mCount->setText(mCountText);
  }
  int labelled = int(shown.size());
  for (int i = 0; i < labelled; ++i) {
    label(shown[i], true);
  }
  label(mToolsButton, true);
  label(mSearchButton, true);
  while (labelled > 0 && !fits()) {
    label(shown[--labelled], false);
    if (labelled == 1 && shown.size() > 1) {
      label(shown[--labelled], false); // a single label looks odd
    }
  }
  if (labelled > 0 || shown.isEmpty()) {
    return;
  }
  // In the smallest windows even the icons don't fit: Tools and Search give up
  // their labels, then the badge keeps only its number (the line below the list
  // has the rest).
  label(mToolsButton, false);
  if (!fits()) {
    label(mSearchButton, false);
    if (mCount && !fits()) {
      mCount->setText(mCountText.section(' ', 0, 0));
    }
  }
}

void RemoteWidget::applyIconSize(int px) {
  px = qBound(32, px, 96);
  mIconPx = px;
  mGrid->setIconSize(QSize(px, px));
  // cell: room for two lines of name under the icon
  const int w = qMax(96, px + 56);
  const int h = px + (px >= 64 ? 52 : 46);
  mGrid->setGridSize(QSize(w, h));
  if (mSizeGroup) {
    for (QAction *a : mSizeGroup->actions()) {
      a->setChecked(a->data().toInt() == px);
    }
  }
  GetSettings()->setValue("Settings/gridIconSize", px);
}

void RemoteWidget::showFolderInGrid(const QModelIndex &folder) {
  mGrid->setRootIndex(folder);
  for (int r = 0, rows = mModel->needsLoad(folder) ? 0 : mModel->rowCount(folder); r < rows; ++r) {
    if (mGrid->isRowHidden(r)) {
      mGrid->setRowHidden(r, false);
    }
  }
  mGrid->scrollToTop();
  mFilterFolder = QPersistentModelIndex();
  applyFilter();
}

void RemoteWidget::setIconView(bool icons) {
  mViewIcons->setChecked(icons);
  mViewDetails->setChecked(!icons);
  const QModelIndexList sel = selectedItems();
  ui.tree->setVisible(!icons);
  mGrid->setVisible(icons);
  GetSettings()->setValue("Settings/remoteView", icons ? "icons" : "details");
  if (icons) {
    if (mGrid->rootIndex() != QModelIndex(mFolder)) {
      showFolderInGrid(mFolder);
    }
    // the selection carries over
    mSyncingFromGrid = true;
    QList<int> rows;
    for (const QModelIndex &i : sel) {
      if (i.parent() == QModelIndex(mFolder)) {
        rows << i.row();
      }
    }
    const QItemSelection shown = rowRuns(mModel, mFolder, rows);
    mGrid->selectionModel()->select(shown, QItemSelectionModel::ClearAndSelect);
    if (rows.size() != sel.size()) { // the others are inside unfolded folders
      ui.tree->selectionModel()->select(
          shown, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }
    if (!rows.isEmpty()) {
      const QModelIndex first = mModel->index(rows.front(), 0, mFolder);
      mGrid->selectionModel()->setCurrentIndex(first, QItemSelectionModel::NoUpdate);
      mGrid->scrollTo(first);
    }
    mSyncingFromGrid = false;
    mGrid->setFocus();
  } else {
    if (!sel.isEmpty()) {
      ui.tree->scrollTo(sel.front());
    }
    ui.tree->setFocus();
  }
}

void RemoteWidget::updateBreadcrumbs() {
  QLayout *l = mCrumbs->layout();
  while (QLayoutItem *it = l->takeAt(0)) {
    if (QWidget *w = it->widget()) {
      w->hide();
      w->deleteLater();
    }
    delete it;
  }

  QList<QPersistentModelIndex> chain;
  for (QModelIndex i = mFolder; i.isValid(); i = i.parent()) {
    chain.prepend(i);
  }
  mUp->setEnabled(mFolder.isValid() && (mFolder.parent().isValid() || mIsLocal));
  bool canBack = false, canForward = false;
  for (const auto &b : std::as_const(mBack)) {
    canBack = canBack || b.isValid() || mIsLocal;
  }
  for (const auto &f : std::as_const(mForward)) {
    canForward = canForward || f.isValid() || mIsLocal;
  }
  mBackButton->setEnabled(canBack);
  mForwardButton->setEnabled(canForward);

  auto *h = qobject_cast<QHBoxLayout *>(l);
  auto crumb = [&](const QString &text, bool last, const QPersistentModelIndex &idx) {
    auto *b = new QToolButton;
    b->setText(text);
    b->setCursor(Qt::PointingHandCursor);
    b->setAutoRaise(true);
    if (last) {
      QFont f = b->font();
      f.setWeight(QFont::DemiBold);
      b->setFont(f);
    }
    QObject::connect(b, &QToolButton::clicked, this, [this, idx]() { navigateTo(idx); });
    h->addWidget(b);
  };
  if (mIsLocal) {
    crumb(tr("This PC"), chain.isEmpty(), QPersistentModelIndex());
  }
  // a long path: the first part, "…", and the last few folders
  const int keep = 4;
  for (int i = 0; i < chain.size(); ++i) {
    if (chain.size() > keep + 1 && i > 0 && i < chain.size() - keep) {
      if (i == 1) {
        auto *more = new QLabel(QStringLiteral("…"));
        more->setProperty("secondary", true);
        h->addWidget(more);
      }
      continue;
    }
    const QPersistentModelIndex idx = chain[i];
    QString text = mModel->data(idx, Qt::DisplayRole).toString();
    if (i == 0 && !mIsLocal && (text == "/" || text.isEmpty())) {
      text = mRemote;
    }
    if (i > 0 || mIsLocal) {
      auto *sep = new QLabel;
      sep->setPixmap(Theme::icon("chevron").pixmap(12, 12));
      h->addWidget(sep);
    }
    crumb(text, i == chain.size() - 1, idx);
  }
  h->addStretch(1);
}

// Hides what does not match, and says whether anything is left. Unfolded, it
// also goes into the folders that are listed already: a folder stays when
// something in it matches.
bool RemoteWidget::filterRows(const QModelIndex &parentIn, const QString &text) {
  const QPersistentModelIndex parent = parentIn;
  bool any = false;
  for (int r = 0; r < mModel->rowCount(parent); ++r) {
    const QModelIndex child = mModel->index(r, 0, parent);
    bool show = text.isEmpty() || mModel->isSpecial(child) ||
                mModel->data(child, Qt::DisplayRole).toString().contains(text, Qt::CaseInsensitive);
    if (unfolds() && mModel->isFolder(child) && !mModel->needsLoad(child)) {
      show = filterRows(child, show ? QString() : text) || show;
    }
    any = any || show;
    // only touch rows that change: every call makes the view re-layout
    if (ui.tree->isRowHidden(r, parent) == show) {
      ui.tree->setRowHidden(r, parent, !show);
    }
    if (mGrid && mGrid->rootIndex() == parent && mGrid->isRowHidden(r) == show) {
      mGrid->setRowHidden(r, !show);
    }
  }
  return any;
}

void RemoteWidget::applyFilter() {
  // Changing which rows are hidden makes the views (and, through the model,
  // sorting) emit signals that lead back here: never run inside ourselves.
  if (mApplyingFilter) {
    return;
  }
  mApplyingFilter = true;
  struct Done {
    bool &flag;
    ~Done() { flag = false; }
  } done{mApplyingFilter};

  const QModelIndex folder = mFolder;

  // un-hide everything in the previously filtered folder
  if (mFilterFolder.isValid() && mFilterFolder != folder &&
      !mModel->needsLoad(mFilterFolder)) {
    filterRows(mFilterFolder, QString());
  }
  mFilterFolder = folder;
  // not there yet: the model's rowsInserted brings us back
  if (folder.isValid() && mModel->needsLoad(folder)) {
    return;
  }

  const QString text = mFilter->text().trimmed();
  ui.tree->setUpdatesEnabled(false);
  filterRows(folder, text);
  ui.tree->setUpdatesEnabled(true);
  if (!text.isEmpty()) {
    // a hidden item stays out of the selection
    QItemSelection hidden;
    for (const QModelIndex &i : selectedItems()) {
      for (QModelIndex up = i; up.isValid() && up != folder; up = up.parent()) {
        if (ui.tree->isRowHidden(up.row(), up.parent())) {
          hidden.select(i, i);
          break;
        }
      }
    }
    if (!hidden.isEmpty()) {
      ui.tree->selectionModel()->select(
          hidden, QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
    }
  }
  updateFooter();
}

// Opens the folders on the way to a path, one at a time (each may need
// listing first, which happens in the background), then shows it: a folder
// is opened when `open` is set, anything else is selected in its folder.
void RemoteWidget::revealPath(const QPersistentModelIndex &at, QStringList rest, bool open) {
  if (!at.isValid()) {
    return; // the folder went away meanwhile
  }
  if (rest.isEmpty()) {
    emit showRequested(); // this tab, if another one is in front
    const QModelIndex target = at;
    if (open && mModel->isFolder(target)) {
      navigateTo(target);
    } else if (target.parent().isValid() || mIsLocal) {
      navigateTo(target.parent());
      selectOnly(target);
    } else {
      navigateTo(target);
    }
    window()->activateWindow();
    return;
  }
  if (mModel->needsLoad(at) || mModel->isFolderLoading(at)) {
    // listed in the background: carry on once the listing has arrived
    mModel->fetchMore(at); // starts the listing if it has not started yet
    auto connections = std::make_shared<QList<QMetaObject::Connection>>();
    auto check = [this, at, rest, open, connections]() {
      if (connections->isEmpty()) {
        return; // done already
      }
      if (at.isValid() && mModel->isFolderLoading(at)) {
        return; // another folder was listed; this one is still on its way
      }
      for (const auto &c : std::as_const(*connections)) {
        QObject::disconnect(c);
      }
      connections->clear();
      revealPath(at, rest, open); // listed, or failed: then its folder shows
    };
    // the signals come just before the listing is put in place
    auto later = [this, check]() { QTimer::singleShot(0, this, check); };
    *connections << QObject::connect(mModel, &ItemModel::loadSucceeded, this, later);
    *connections << QObject::connect(mModel, &ItemModel::loadFailed, this, later);
    return;
  }
  const QString name = rest.takeFirst();
  for (int r = 0; r < mModel->rowCount(at); ++r) {
    const QModelIndex child = mModel->index(r, 0, at);
    if (mModel->data(child, Qt::DisplayRole).toString() == name) {
      revealPath(child, rest, open);
      return;
    }
  }
  // not there (moved or deleted, or mistyped): show the folder it would be in
  revealPath(at, {}, true);
  if (open) {
    Theme::warn(this, tr("Go to"), tr("This folder has no item called that."),
                ForMessage(name));
  }
}
