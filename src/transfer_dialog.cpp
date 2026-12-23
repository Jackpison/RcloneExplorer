#include "transfer_dialog.h"
#include "explain_box.h"
#include "command_args.h"
#include "encryption_dialog.h"
#include "list_of_job_options.h"
#include "theme.h"
#include "utils.h"

namespace {
// "remote:folder/name", with the top of the remote ("." here) as "remote:"
QString remotePath(const QString &remote, const QDir &path, const QString &name = QString()) {
  QString folder = path.path();
  if (folder == ".") {
    folder.clear();
  }
  if (!name.isEmpty()) {
    folder = folder.isEmpty() ? name : folder + "/" + name;
  }
  return remote + ":" + folder;
}

// "remote:" or "remote:folder" or "C:\\folder", and a name in it
QString inFolder(const QString &folder, const QString &name) {
  if (name.isEmpty()) {
    return folder;
  }
  const bool joined = folder.endsWith(':') || folder.endsWith('/') || folder.endsWith('\\');
  return folder + (joined ? QString() : QStringLiteral("/")) + name;
}

// where downloads go when nothing was chosen before
QString downloadFolder(QSettings *settings) {
  for (const char *key : {"Settings/lastUsedDestFolder", "Settings/defaultDownloadDir"}) {
    const QString folder = settings->value(key).toString();
    if (!folder.isEmpty()) {
      return folder;
    }
  }
  return QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
}

// A tab page that is as tall as it needs, or scrolls on a screen so small that
// the buttons under it would end up below its edge.
class TabScroll : public QScrollArea {
public:
  explicit TabScroll(QWidget *page) {
    setWidgetResizable(true);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setWidget(page);
  }
  QSize minimumSizeHint() const override { return fit(widget()->minimumSizeHint()); }
  QSize sizeHint() const override { return fit(widget()->sizeHint()); }

private:
  QSize fit(QSize need) const {
    constexpr int around = 320; // the title bar, the paths, the tabs and the buttons
    const int room = screen() ? qMax(160, screen()->availableGeometry().height() - around) : 600;
    if (need.height() > room) {
      need = QSize(need.width() + verticalScrollBar()->sizeHint().width(), room);
    }
    return need;
  }
};
} // namespace

TransferDialog::TransferDialog(bool isDownload, bool isDrop,
                               const QString &remote, const QDir &path,
                               bool isFolder, QWidget *parent, JobOptions *task,
                               bool editMode)
    : QDialog(parent), mIsDownload(isDownload), mIsFolder(isFolder),
      mIsEditMode(editMode), mJobOptions(task) {
  ui.setupUi(this);
  for (int i = 0; i < ui.tabWidget->count(); ++i) {
    const QString name = ui.tabWidget->tabText(i);
    QWidget *page = ui.tabWidget->widget(i);
    ui.tabWidget->removeTab(i);
    ui.tabWidget->insertTab(i, new TabScroll(page), name);
  }
  mExplain = new ExplainBox;
  ui.gridLayout_2->addWidget(mExplain, 1, 0, 1, 2);
  for (QAbstractButton *b : std::initializer_list<QAbstractButton *>{
           ui.rbCopy, ui.rbMove, ui.rbSync, ui.checkSkipExisting}) {
    QObject::connect(b, &QAbstractButton::toggled, this, [this]() { explain(); });
  }
  for (QLineEdit *e : {ui.textSource, ui.textDest}) {
    QObject::connect(e, &QLineEdit::textChanged, this, [this]() { explain(); });
  }
  explain();
  mExplain->reserveLines(3); // the window keeps its size when the mode changes
  ui.groupBox->setProperty("untitled", true); // no empty line above it
  ui.groupBox->style()->unpolish(ui.groupBox);
  ui.groupBox->style()->polish(ui.groupBox);
  ui.tabWidget->setCurrentIndex(0);
  resize(0, 0);
  setWindowTitle(isDownload ? "Download" : "Upload");

  QStyle *style = qApp->style();
  ui.buttonSourceFile->setIcon(style->standardIcon(QStyle::SP_FileIcon));
  ui.buttonSourceFolder->setIcon(style->standardIcon(QStyle::SP_DirIcon));
  ui.buttonDest->setIcon(style->standardIcon(QStyle::SP_DirIcon));

  ui.buttonDefaultSource->setIcon(style->standardIcon(QStyle::SP_DirHomeIcon));
  ui.buttonDefaultDest->setIcon(style->standardIcon(QStyle::SP_DirHomeIcon));

  QPushButton *dryRun = nullptr;
  QPushButton *runButton = nullptr;
  if (!mIsEditMode) {
    dryRun = ui.buttonBox->addButton(tr("&Dry run"), QDialogButtonBox::AcceptRole);
    runButton = ui.buttonBox->addButton(tr("&Run"), QDialogButtonBox::AcceptRole);
    runButton->setDefault(true); // Enter runs the transfer, not a dry run
    QObject::connect(ui.buttonBox, &QDialogButtonBox::clicked, this,
                     [this, dryRun, runButton](QAbstractButton *button) {
                       if (button == dryRun) {
                         mDryRun = true;
                       } else if (button == runButton) {
                         mDryRun = false;
                       }
                     });
  }

  QPushButton *saveTask = ui.buttonBox->addButton(
      tr("&Save task"), QDialogButtonBox::ButtonRole::ActionRole);

  QObject::connect(
      ui.buttonBox->button(QDialogButtonBox::RestoreDefaults),
      &QPushButton::clicked, this, [=, this]() {
        ui.cbSyncDelete->setCurrentIndex(0);
        // set combobox tooltips
        ui.cbSyncDelete->setItemData(0, "--delete-during", Qt::ToolTipRole);
        ui.cbSyncDelete->setItemData(1, "--delete-after", Qt::ToolTipRole);
        ui.cbSyncDelete->setItemData(2, "--delete-before", Qt::ToolTipRole);
        ui.checkSkipNewer->setChecked(false);
        ui.checkSkipNewer->setChecked(false);
        ui.checkSkipExisting->setChecked(false);
        ui.checkCompare->setChecked(true);
        ui.cbCompare->setCurrentIndex(0);
        // set combobox tooltips
        ui.cbCompare->setItemData(0, "default", Qt::ToolTipRole);
        ui.cbCompare->setItemData(1, "--checksum", Qt::ToolTipRole);
        ui.cbCompare->setItemData(2, "--ignore-size", Qt::ToolTipRole);
        ui.cbCompare->setItemData(3, "--size-only", Qt::ToolTipRole);
        ui.cbCompare->setItemData(4, "--checksum --ignore-size",
                                  Qt::ToolTipRole);
        //      ui.checkVerbose->setChecked(false);
        ui.checkSameFilesystem->setChecked(false);
        ui.checkDontUpdateModified->setChecked(false);
        ui.spinTransfers->setValue(4);
        ui.spinCheckers->setValue(8);
        ui.textBandwidth->clear();
        ui.textMinSize->clear();
        ui.textMinAge->clear();
        ui.textMaxAge->clear();
        ui.spinMaxDepth->setValue(0);
        ui.spinConnectTimeout->setValue(60);
        ui.spinIdleTimeout->setValue(300);
        ui.spinRetries->setValue(3);
        ui.spinLowLevelRetries->setValue(10);
        ui.checkDeleteExcluded->setChecked(false);
        ui.textExclude->clear();
        // Settings › Transfers
        const RcloneCommands::TransferDefaults d = GetTransferDefaults();
        ui.spinTransfers->setValue(d.transfers);
        ui.spinRetries->setValue(d.retries);
        ui.checkSkipNewer->setChecked(d.existing == "newer");
        ui.checkSkipExisting->setChecked(d.existing == "skip");
        ui.cbCompare->setCurrentIndex(d.checksum ? 1 : 0);
        auto settings = GetSettings();
        if (isDownload) {
          // download
          ui.textExtra->setText(
              settings->value("Settings/defaultDownloadOptions").toString());
        } else {
          // upload
          ui.textExtra->setText(
              settings->value("Settings/defaultUploadOptions").toString());
        }
      });

  ui.buttonBox->button(QDialogButtonBox::RestoreDefaults)->click();

  QObject::connect(saveTask, &QPushButton::clicked, this, [=, this]() {
    // validate before saving task...
    if (ui.textDescription->text().isEmpty()) {
      Theme::warn(this, windowTitle(), tr("Give the task a name first."),
                  tr("Type it under Task description."));
      ui.textDescription->setFocus(Qt::FocusReason::OtherFocusReason);
      return;
    }
    // even though the below does not match the condition on the Run buttons
    // it SEEMS like blanking either one would be a problem, right?
    if (ui.textDest->text().isEmpty() || ui.textSource->text().isEmpty()) {
      Theme::warn(this, windowTitle(), tr("A task needs both a source and a destination."),
                  QString());
      return;
    }
    if (!canStoreAsChosen()) {
      return;
    }
    JobOptions *jobo = getJobOptions();
    if (severalItems() && !putItemsInTask(jobo)) {
      return;
    }
    ListOfJobOptions::getInstance()->Persist(jobo);
    mOwnsJobOptions = false;
    // always close on save
    // if (mIsEditMode)
    this->close();
  });

  QObject::connect(ui.buttonBox, &QDialogButtonBox::accepted, this,
                   &QDialog::accept);
  QObject::connect(ui.buttonBox, &QDialogButtonBox::rejected, this,
                   &QDialog::reject);

  QObject::connect(ui.buttonSourceFile, &QToolButton::clicked, this, [=, this]() {
    const QStringList files = QFileDialog::getOpenFileNames(this, tr("Choose files to upload"));
    if (files.isEmpty()) {
      return;
    }
    if (files.size() == 1) {
      showOneSource();
      setSource(files.front());
    } else {
      setLocalItems(files);
    }
    ui.textDest->setText(remotePath(remote, path));
  });

  QObject::connect(ui.buttonSourceFolder, &QToolButton::clicked, this, [=, this]() {
    auto settings = GetSettings();
    QString last_used_source_folder =
        (settings->value("Settings/lastUsedSourceFolder").toString());
    QString folder = QFileDialog::getExistingDirectory(
        this, "Choose folder to upload", last_used_source_folder,
        QFileDialog::ShowDirsOnly);
    if (!folder.isEmpty()) {
      // store new folder in lastUsedSourceFolder
      settings->setValue("Settings/lastUsedSourceFolder", folder);
      showOneSource();
      ui.textSource->setText(QDir::toNativeSeparators(folder));
      ui.textDest->setText(remotePath(remote, path, QFileInfo(folder).fileName()));
    }
  });

  QObject::connect(ui.buttonDefaultSource, &QToolButton::clicked, this, [=, this]() {
    auto settings = GetSettings();
    QString default_folder =
        (settings->value("Settings/defaultUploadDir").toString());
    // store default folder in lastUsedSourceFolder
    settings->setValue("Settings/lastUsedSourceFolder", default_folder);
    showOneSource();
    ui.textSource->setText(QDir::toNativeSeparators(default_folder));
    if (!default_folder.isEmpty()) {
      ui.textDest->setText(remotePath(remote, path, QFileInfo(default_folder).fileName()));
    } else {
      ui.textDest->setText(remotePath(remote, path));
    };
  });

  QObject::connect(ui.buttonDest, &QToolButton::clicked, this, [=, this]() {
    auto settings = GetSettings();
    QString last_used_dest_folder =
        (settings->value("Settings/lastUsedDestFolder").toString());
    QString folder = QFileDialog::getExistingDirectory(
        this, "Choose destination folder", last_used_dest_folder,
        QFileDialog::ShowDirsOnly);
    if (!folder.isEmpty()) {
      // store new folder in lastUsedDestFolder
      settings->setValue("Settings/lastUsedDestFolder", folder);
      if (isFolder) {
        ui.textDest->setText(
            QDir::toNativeSeparators(folder + "/" + path.dirName()));
      } else {
        ui.textDest->setText(QDir::toNativeSeparators(folder));
      }
    }
  });

  QObject::connect(ui.buttonDefaultDest, &QToolButton::clicked, this, [=, this]() {
    auto settings = GetSettings();
    QString default_folder =
        (settings->value("Settings/defaultDownloadDir").toString());
    // store default_folder in lastUsedDestFolder
    settings->setValue("Settings/lastUsedDestFolder", default_folder);
    if (!default_folder.isEmpty()) {
      if (isFolder) {
        ui.textDest->setText(
            QDir::toNativeSeparators(default_folder + "/" + path.dirName()));
      } else {
        ui.textDest->setText(QDir::toNativeSeparators(default_folder));
      }
    } else {
      ui.textDest->setText("");
    };
  });

  auto settings = GetSettings();
  settings->beginGroup("Transfer");
  ReadSettings(settings.get(), this);
  settings->endGroup();

  ui.buttonSourceFile->setVisible(!isDownload);
  ui.buttonSourceFolder->setVisible(!isDownload);
  ui.buttonDefaultSource->setVisible(!isDownload);

  ui.buttonDest->setVisible(isDownload);
  ui.buttonDefaultDest->setVisible(isDownload);

  // Info only - should not be edited
  // would be nice to display it only for Google Drive - todo
  ui.checkisDriveSharedWithMe->setDisabled(true);

  ui.checkisDriveSharedWithMe->setChecked(
      settings->value("Settings/driveShared", false).toBool());
  // always clear for new jobs
  ui.textDescription->clear();

  if (mIsEditMode && mJobOptions != nullptr) {
    // it's not really valid for only one of these things to be true.
    // when operating on an existing instance i.e. a saved task,
    // changing the dest or src seems to have problems so we
    // will not allow it.  simple enough, and better, to make a
    // new task for different pairings anyway.  that will make
    // a lot more sense when/if scheduling and history are added...
    ui.buttonSourceFile->setVisible(false);
    ui.buttonSourceFolder->setVisible(false);
    ui.buttonDefaultSource->setVisible(false);

    ui.buttonDest->setVisible(false);
    ui.buttonDefaultDest->setVisible(false);

    ui.textDest->setDisabled(true);
    ui.textSource->setDisabled(true);
    putJobOptions();
  } else {

    // set source and destination using defaults
    if (isDownload) {
      // download
      ui.textExtra->setText(
          settings->value("Settings/defaultDownloadOptions").toString());
      ui.textSource->setText(remotePath(remote, path));
      const QString folder = downloadFolder(settings.get());
      if (!folder.isEmpty()) {
        if (isFolder) {
          ui.textDest->setText(
              QDir::toNativeSeparators(folder + "/" + path.dirName()));
        } else {
          ui.textDest->setText(QDir::toNativeSeparators(folder));
        }
      }

    } else {
      // upload
      ui.textExtra->setText(
          settings->value("Settings/defaultUploadOptions").toString());
      QString folder;
      QString default_folder =
          (settings->value("Settings/defaultUploadDir").toString());
      QString last_used_source_folder =
          (settings->value("Settings/lastUsedSourceFolder").toString());

      if (last_used_source_folder.isEmpty()) {
        folder = default_folder;
      } else {
        folder = last_used_source_folder;
      };

      // if upload initiated from drag and drop we dont use default upload
      // folder
      if (!isDrop) {
        ui.textSource->setText(QDir::toNativeSeparators(folder));
        if (!folder.isEmpty()) {
          ui.textDest->setText(remotePath(remote, path, QFileInfo(folder).fileName()));
        } else {
          ui.textDest->setText(remotePath(remote, path));
        }
      } else {
        ui.textDest->setText(remotePath(remote, path));
      };
    };
  }
  if (!isDownload && !mIsEditMode) {
    addStoreAs();
  }
}

TransferDialog::~TransferDialog() {
  if (result() == QDialog::Accepted) {
    auto settings = GetSettings();
    settings->beginGroup("Transfer");
    WriteSettings(settings.get(), this);
    settings->remove("textSource");
    settings->remove("textDest");
    settings->endGroup();
  }
  if (mOwnsJobOptions) {
    delete mJobOptions;
    mJobOptions = nullptr;
  }
}

void TransferDialog::setSource(const QString &path) {
  ui.textSource->setText(QDir::toNativeSeparators(path));
}

// -------------------------------------------------- several items at once --

void TransferDialog::setItems(const QString &folder, const QVector<DropUpload::Item> &items) {
  mItemsFolder = folder;
  mItems = items;
  QStringList names;
  for (const DropUpload::Item &i : items) {
    names << i.name;
  }
  showItems(names);
}

void TransferDialog::setLocalItems(const QStringList &paths) {
  mLocalItems = DropUpload::normalize(paths);
  QStringList names;
  for (const QString &p : std::as_const(mLocalItems)) {
    const QString name = QFileInfo(p).fileName();
    names << (name.isEmpty() ? QDir::toNativeSeparators(p) : name);
  }
  showItems(names);
}

void TransferDialog::showItems(const QStringList &names) {
  ui.label_13->setText(tr("%n item(s):", nullptr, int(names.size())));
  ui.textSource->setText(QStringList(names.mid(0, 50)).join(QStringLiteral(", ")));
  ui.textSource->setCursorPosition(0);
  ui.textSource->setReadOnly(true);
  ui.textDest->setFocus();
  constexpr int kShown = 20;
  QString list = QStringList(names.mid(0, kShown)).join('\n');
  if (names.size() > kShown) {
    list += '\n' + tr("… and %n more", nullptr, int(names.size() - kShown));
  }
  ui.textSource->setToolTip(PlainToolTip(list));
  // what was not chosen counts as excluded: this would delete all of it
  ui.checkDeleteExcluded->hide();
}

void TransferDialog::showOneSource() {
  if (!severalItems()) {
    return;
  }
  mItems.clear();
  mLocalItems.clear();
  ui.label_13->setText(tr("Source:"));
  ui.textSource->setReadOnly(false);
  ui.textSource->setToolTip(QString());
  ui.checkDeleteExcluded->show();
}

QList<TransferDialog::Run> TransferDialog::runs() {
  JobOptions jo = *getJobOptions();
  QList<Run> out;
  if (!severalItems()) {
    const QString title = mIsDownload ? tr("%1 %2") : tr("%1 from %2");
    out.append({title.arg(titleMode(), jo.source), jo.source, jo.dest, jo.getOptions()});
    return out;
  }
  jo.deleteExcluded = false;
  const QString dest = jo.dest;
  const int depth = jo.maxDepth;
  auto add = [&](const QString &title, const QStringList &filters) {
    QStringList args = jo.getOptions();
    const auto beforePaths = [&args]() { return args.size() - 2; };
    for (const QString &f : filters) {
      args.insert(beforePaths(), f);
    }
    if (jo.sync) {
      // also when it is among the default options or in the environment: it
      // would delete everything at the destination that was not chosen
      args.insert(beforePaths(), "--delete-excluded=false");
    }
#ifdef Q_OS_MACOS
    if (!mIsDownload) {
      // names on this Mac are compared and uploaded with "ü" as one character
      args.insert(beforePaths(), "--local-unicode-normalization");
    }
#endif
    out.append({title, jo.source, jo.dest, args});
  };
  const auto count = [](const QStringList &filters) { return int(filters.size() / 2) - 1; };

  if (mIsDownload) {
    jo.source = mItemsFolder;
    jo.maxDepth = depth > 0 ? depth + 1 : 0; // counted from the folder they are in
    for (const QStringList &filters : DropUpload::filtersFor(mItems)) {
      add(tr("%1 %n item(s) from %2", nullptr, count(filters)).arg(titleMode(), mItemsFolder),
          filters);
    }
    return out;
  }
  for (const DropUpload::Run &run : DropUpload::plan(mLocalItems)) {
    jo.source = run.source;
    jo.dest = inFolder(dest, run.destSuffix);
    const QString shown = QDir::toNativeSeparators(run.source);
    add(tr("%1 from %2").arg(titleMode(), run.filters.isEmpty()
                                            ? shown
                                            : tr("%n file(s) in %1", nullptr, count(run.filters))
                                                  .arg(shown)),
        run.filters);
  }
  return out;
}

// A saved task is one run: the items become filter rules in its extra options.
bool TransferDialog::putItemsInTask(JobOptions *task) const {
  QString folder = mItemsFolder;
  QVector<DropUpload::Item> items = mItems;
  bool one = true;
  if (!mIsDownload) {
    folder = QFileInfo(mLocalItems.front()).path();
    for (const QString &p : mLocalItems) {
      const QFileInfo f(p);
      one = one && f.path() == folder && !f.fileName().isEmpty();
      items.append({f.fileName(), f.isDir()});
    }
  }
  const QVector<QStringList> filters = DropUpload::filtersFor(items);
  if (!one || filters.size() != 1) {
    Theme::warn(const_cast<TransferDialog *>(this), windowTitle(),
                tr("These items don't fit in one task."),
                one ? tr("There are too many. Save a task for their folder instead.")
                    : tr("They are in different folders. Save a task for each folder."));
    return false;
  }
  QStringList extra = filters.front();
#ifdef Q_OS_MACOS
  if (!mIsDownload) {
    extra << "--local-unicode-normalization";
  }
#endif
  if (task->sync) {
    extra << "--delete-excluded=false";
  }
  task->source = mIsDownload ? folder : QDir::toNativeSeparators(folder);
  task->isFolder = true;
  task->deleteExcluded = false;
  task->maxDepth = task->maxDepth > 0 ? task->maxDepth + 1 : 0;
  task->extra = (task->extra + ' ' + joinArguments(extra)).trimmed();
  return true;
}

void TransferDialog::explain() {
  const QString text = (mIsDownload ? ui.textSource : ui.textDest)->text();
  QString cloud;
  if (!Encryption::splitRemotePath(text, &cloud, nullptr) || cloud.isEmpty()) {
    cloud = tr("the remote");
  }
  const QString pc = tr("this computer");
  const QString from = mIsDownload ? cloud : pc, to = mIsDownload ? pc : cloud;

  QList<ExplainBox::Line> lines;
  if (ui.rbSync->isChecked()) {
    lines << ExplainBox::Line{"forward", tr("The folder on %1 becomes the same as the one on %2.")
                                             .arg(to, from)}
          << ExplainBox::Line{"delete", tr("Files that are only in the folder on %1 are deleted.").arg(to)};
    if (!mIsEditMode) {
      lines << ExplainBox::Line{"info", tr("Not sure? Press Dry run first: it only shows what would "
                                           "happen.")};
    }
  } else {
    lines << ExplainBox::Line{
        "forward", ui.checkSkipExisting->isChecked()
                       ? tr("New files are copied to %1. Files already there stay as they are.").arg(to)
                       : tr("New and changed files are copied to %1.").arg(to)};
    if (ui.rbMove->isChecked()) {
      lines << ExplainBox::Line{"delete", tr("Then they are deleted from %1.").arg(from)};
      if (!ui.checkSkipExisting->isChecked()) {
        lines << ExplainBox::Line{"info", tr("Files that %1 already has are deleted from %2 too.")
                                              .arg(to, from)};
      }
    } else {
      lines << ExplainBox::Line{"checkmark", tr("Nothing is deleted on either side.")};
    }
  }
  mExplain->setLines(lines);
}

QString TransferDialog::getMode() const {
  if (ui.rbCopy->isChecked()) {
    return "Copy";
  } else if (ui.rbMove->isChecked()) {
    return "Move";
  } else if (ui.rbSync->isChecked()) {
    return "Sync";
  }

  return QString();
}

// how the card of a run starts
QString TransferDialog::titleMode() const {
  return mDryRun ? tr("Dry run: %1").arg(getMode()) : getMode();
}

// --------------------------------------------------- encrypted uploads --

void TransferDialog::addStoreAs() {
  QString remote;
  if (!Encryption::splitRemotePath(ui.textDest->text(), &remote, nullptr)) {
    return;
  }
  for (const Encryption::Link &l : Encryption::links()) {
    if (l.name == remote) {
      return; // already an encrypted remote: everything sent there is encrypted
    }
  }
  auto *grid = qobject_cast<QGridLayout *>(ui.pathGroup->layout());
  if (!grid) {
    return;
  }
  auto *label = new QLabel(tr("Store as:"));
  mStoreAs = new QComboBox;
  mStoreAs->addItem(Theme::icon("upload"), tr("Normal"));
  mStoreAs->addItem(Theme::icon("t_lock"), tr("Encrypted"));
  mStoreAs->setToolTip(tr("Encrypted: the files are scrambled on this computer before they "
                          "are uploaded, through rclone's crypt remote."));
  mStoreNote = new QLabel;
  mStoreNote->setTextFormat(Qt::PlainText);
  mStoreNote->setWordWrap(true);
  mStoreNote->setProperty("secondary", true);
  const int row = grid->rowCount();
  grid->addWidget(label, row, 0);
  grid->addWidget(mStoreAs, row, 1);
  grid->addWidget(mStoreNote, row, 2, 1, grid->columnCount() - 2);

  {
    auto settings = GetSettings();
    if (settings->value("Encryption/" + remote, false).toBool()) {
      Encryption::Link link;
      if (Encryption::pick(Encryption::links(), remote, QString(), &link)) {
        mStoreAs->setCurrentIndex(1); // what was used last time for this remote
      }
    }
  }
  QObject::connect(mStoreAs, &QComboBox::activated, this, [this, remote](int index) {
    QString destRemote = remote;
    QString destPath;
    if (!Encryption::splitRemotePath(ui.textDest->text(), &destRemote, &destPath)) {
      destRemote = remote;
      destPath.clear();
    }
    Encryption::Link link;
    if (index == 1 && !Encryption::pick(Encryption::links(), destRemote, destPath, &link)) {
      // none yet: set one up first
      EncryptionDialog d({destRemote}, Encryption::remoteNames(), this);
      if (d.exec() != QDialog::Accepted) {
        mStoreAs->setCurrentIndex(0);
      }
    }
    GetSettings()->setValue("Encryption/" + destRemote, mStoreAs->currentIndex() == 1);
    updateStoreAs();
  });
  QObject::connect(ui.textDest, &QLineEdit::textChanged, this, [this]() { updateStoreAs(); });
  updateStoreAs();
}

void TransferDialog::updateStoreAs() {
  if (!mStoreAs) {
    return;
  }
  QString remote, path;
  const bool named = Encryption::splitRemotePath(ui.textDest->text(), &remote, &path);
  Encryption::Link link;
  const bool has = named && Encryption::pick(Encryption::links(), remote, path, &link);
  mStoreAs->setItemText(1, has ? tr("Encrypted") : tr("Encrypted (set up…)"));
  if (mStoreAs->currentIndex() == 1 && has) {
    QString into = finalDest();
    if (into.endsWith(QLatin1Char(':'))) {
      into.chop(1); // the remote's top: just its name
    }
    mStoreNote->setText(link.path.isEmpty()
                            ? tr("Into %1, scrambled on %2").arg(into, remote)
                            : tr("Into %1, scrambled in the folder \u201C%2\u201D on %3")
                                  .arg(into, link.path, remote));
  } else if (mStoreAs->currentIndex() == 1) {
    mStoreNote->setText(tr("This destination can't be encrypted."));
  } else {
    mStoreNote->setText(has ? QString() : tr("Choose Encrypted to set up encryption on %1.").arg(remote));
  }
}

QString TransferDialog::finalDest() const {
  const QString dest = ui.textDest->text();
  if (!mStoreAs || mStoreAs->currentIndex() != 1) {
    return dest;
  }
  QString remote, path;
  Encryption::Link link;
  if (Encryption::splitRemotePath(dest, &remote, &path) &&
      Encryption::pick(Encryption::links(), remote, path, &link)) {
    return Encryption::encryptedDest(link, path);
  }
  return dest;
}

// "Encrypted" must never end as a normal upload.
bool TransferDialog::canStoreAsChosen() {
  if (!mStoreAs || mStoreAs->currentIndex() != 1 || finalDest() != ui.textDest->text()) {
    return true;
  }
  Theme::warn(this, windowTitle(), tr("This destination can't be stored encrypted."),
              tr("Choose Normal, or a folder on a remote that has encryption set up."));
  return false;
}

/*
 * Apply the displayed/edited values on the UI to the
 * JobOptions object.
 *
 * This needs to be edited whenever options are added or changed.
 */
JobOptions *TransferDialog::getJobOptions() {
  if (mJobOptions == nullptr) {
    mJobOptions = new JobOptions(mIsDownload);
    mOwnsJobOptions = true;
  }

  if (ui.rbCopy->isChecked()) {
    mJobOptions->operation = JobOptions::Copy;
    mJobOptions->sync = false;
  } else if (ui.rbMove->isChecked()) {
    mJobOptions->operation = JobOptions::Move;
    mJobOptions->sync = false;
  } else if (ui.rbSync->isChecked()) {
    mJobOptions->operation = JobOptions::Sync;
  }

  mJobOptions->dryRun = mDryRun;
  ;

  if (ui.rbSync->isChecked()) {
    mJobOptions->sync = true;
    switch (ui.cbSyncDelete->currentIndex()) {
    case 0:
      mJobOptions->syncTiming = JobOptions::During;
      break;
    case 1:
      mJobOptions->syncTiming = JobOptions::After;
      break;
    case 2:
      mJobOptions->syncTiming = JobOptions::Before;
      break;
    }
  }

  mJobOptions->skipNewer = ui.checkSkipNewer->isChecked();
  mJobOptions->skipExisting = ui.checkSkipExisting->isChecked();

  if (ui.checkCompare->isChecked()) {
    mJobOptions->compare = true;
    switch (ui.cbCompare->currentIndex()) {
    case 0:
      mJobOptions->compareOption = JobOptions::SizeAndModTime;
      break;
    case 1:
      mJobOptions->compareOption = JobOptions::Checksum;
      break;
    case 2:
      mJobOptions->compareOption = JobOptions::IgnoreSize;
      break;
    case 3:
      mJobOptions->compareOption = JobOptions::SizeOnly;
      break;
    case 4:
      mJobOptions->compareOption = JobOptions::ChecksumIgnoreSize;
      break;
    }
  } else {
    mJobOptions->compare = false;
  };

  //    mJobOptions->verbose = ui.checkVerbose->isChecked();
  mJobOptions->sameFilesystem = ui.checkSameFilesystem->isChecked();
  mJobOptions->dontUpdateModified = ui.checkDontUpdateModified->isChecked();

  mJobOptions->transfers = ui.spinTransfers->text();
  mJobOptions->checkers = ui.spinCheckers->text();
  mJobOptions->bandwidth = ui.textBandwidth->text();
  mJobOptions->minSize = ui.textMinSize->text();
  mJobOptions->minAge = ui.textMinAge->text();
  mJobOptions->maxAge = ui.textMaxAge->text();
  mJobOptions->maxDepth = ui.spinMaxDepth->value();

  mJobOptions->connectTimeout = ui.spinConnectTimeout->text();
  mJobOptions->idleTimeout = ui.spinIdleTimeout->text();
  mJobOptions->retries = ui.spinRetries->text();
  mJobOptions->lowLevelRetries = ui.spinLowLevelRetries->text();
  mJobOptions->deleteExcluded = ui.checkDeleteExcluded->isChecked();

  mJobOptions->excluded = ui.textExclude->toPlainText().trimmed();
  mJobOptions->extra = ui.textExtra->text().trimmed();

  mJobOptions->source = ui.textSource->text();
  mJobOptions->dest = finalDest();
  mJobOptions->isFolder = mIsFolder;

  mJobOptions->description = ui.textDescription->text();
  //   auto settings = GetSettings();
  //   mJobOptions->DriveSharedWithMe = settings->value("Settings/driveShared",
  //   false).toBool();

  if (mIsEditMode)
    mJobOptions->DriveSharedWithMe = ui.checkisDriveSharedWithMe->isChecked();
  else {
    auto settings = GetSettings();
    mJobOptions->DriveSharedWithMe =
        settings->value("Settings/driveShared", false).toBool();
  };

  return mJobOptions;
}

/*
 * Apply the JobOptions object to the displayed widget values.
 *
 * It could be "better" to use a two-way binding mechanism, but
 * if used that should be global to the app; and anyway doing
 * it this old primitive way makes it easier when the user wants
 * to not save changes...
 */
void TransferDialog::putJobOptions() {
  ui.rbCopy->setChecked(mJobOptions->operation == JobOptions::Copy);
  ui.rbMove->setChecked(mJobOptions->operation == JobOptions::Move);
  ui.rbSync->setChecked(mJobOptions->operation == JobOptions::Sync);

  mDryRun = mJobOptions->dryRun;

  const int timing = int(mJobOptions->syncTiming);
  ui.cbSyncDelete->setCurrentIndex(
      timing >= 0 && timing < ui.cbSyncDelete->count() ? timing : 0);
  // set combobox tooltips
  ui.cbSyncDelete->setItemData(0, "--delete-during", Qt::ToolTipRole);
  ui.cbSyncDelete->setItemData(1, "--delete-after", Qt::ToolTipRole);
  ui.cbSyncDelete->setItemData(2, "--delete-before", Qt::ToolTipRole);

  ui.checkSkipNewer->setChecked(mJobOptions->skipNewer);
  ui.checkSkipExisting->setChecked(mJobOptions->skipExisting);

  ui.checkCompare->setChecked(mJobOptions->compare);

  const int compareIdx = int(mJobOptions->compareOption);
  ui.cbCompare->setCurrentIndex(
      compareIdx >= 0 && compareIdx < ui.cbCompare->count() ? compareIdx : 0);
  // set combobox tooltips
  ui.cbCompare->setItemData(0, "default", Qt::ToolTipRole);
  ui.cbCompare->setItemData(1, "--checksum", Qt::ToolTipRole);
  ui.cbCompare->setItemData(2, "--ignore-size", Qt::ToolTipRole);
  ui.cbCompare->setItemData(3, "--size-only", Qt::ToolTipRole);
  ui.cbCompare->setItemData(4, "--checksum --ignore-size", Qt::ToolTipRole);
  // ui.checkVerbose->setChecked(mJobOptions->verbose);
  ui.checkSameFilesystem->setChecked(mJobOptions->sameFilesystem);
  ui.checkDontUpdateModified->setChecked(mJobOptions->dontUpdateModified);

  ui.spinTransfers->setValue(mJobOptions->transfers.toInt());
  ui.spinCheckers->setValue(mJobOptions->checkers.toInt());
  ui.textBandwidth->setText(mJobOptions->bandwidth);
  ui.textMinSize->setText(mJobOptions->minSize);
  ui.textMinAge->setText(mJobOptions->minAge);
  ui.textMaxAge->setText(mJobOptions->maxAge);
  ui.spinMaxDepth->setValue(mJobOptions->maxDepth);

  ui.spinConnectTimeout->setValue(mJobOptions->connectTimeout.toInt());
  ui.spinIdleTimeout->setValue(mJobOptions->idleTimeout.toInt());
  ui.spinRetries->setValue(mJobOptions->retries.toInt());
  ui.spinLowLevelRetries->setValue(mJobOptions->lowLevelRetries.toInt());
  ui.checkDeleteExcluded->setChecked(mJobOptions->deleteExcluded);

  ui.textExclude->setPlainText(mJobOptions->excluded);
  ui.textExtra->setText(mJobOptions->extra);

  ui.textSource->setText(mJobOptions->source);
  ui.textDest->setText(mJobOptions->dest);
  ui.textDescription->setText(mJobOptions->description);
  // DDBB
  ui.checkisDriveSharedWithMe->setChecked(mJobOptions->DriveSharedWithMe);
}

void TransferDialog::done(int r) {
  if (r == QDialog::Accepted) {
    const bool noSource = ui.textSource->text().trimmed().isEmpty();
    const bool noDest = ui.textDest->text().trimmed().isEmpty();
    if (noSource || noDest) {
      mDryRun = false;
      Theme::warn(this, windowTitle(),
                  noSource ? tr("Choose what to copy first.") : tr("Choose where it goes first."),
                  QString());
      (noSource ? ui.textSource : ui.textDest)->setFocus();
      return;
    }
    if (!canStoreAsChosen()) {
      mDryRun = false;
      return;
    }
    if (severalItems()) {
      const QString option = DropUpload::optionBeyondItems(
          splitArguments(ui.textExtra->text()) + GetDefaultRcloneOptionsList());
      if (!option.isEmpty()) {
        mDryRun = false;
        Theme::warn(this, windowTitle(), tr("%1 can't be used with several items.").arg(option),
                    tr("It would also copy files you did not choose. Remove it from the extra "
                       "options, or from the default rclone options in Settings."));
        return;
      }
    }
    // Sync makes the destination match the source: files that are only at
    // the destination get deleted. Say so once before a real run.
    if (ui.rbSync->isChecked() && !mDryRun) {
      QMessageBox confirm(QMessageBox::Warning, tr("Sync"),
                          tr("Make the destination match the source?"), QMessageBox::NoButton,
                          this);
      confirm.setObjectName("ConfirmBox");
      confirm.setTextFormat(Qt::PlainText);
      confirm.setInformativeText(
          severalItems()
              ? tr("In the chosen folders, files at %1 that aren't in the source will be "
                   "deleted. Use Dry run to see what would change first.")
                    .arg(ForMessage(ui.textDest->text()))
              : tr("Files in %1 that aren't in %2 will be deleted. Use Dry run to see what "
             "would change first.")
              .arg(ForMessage(ui.textDest->text()), ForMessage(ui.textSource->text())));
      QPushButton *go = confirm.addButton(tr("Sync"), QMessageBox::DestructiveRole);
      go->setProperty("destructive", true);
      go->style()->unpolish(go);
      go->style()->polish(go);
      QPushButton *cancel = confirm.addButton(QMessageBox::Cancel);
      confirm.setDefaultButton(cancel);
      confirm.exec();
      if (confirm.clickedButton() != go) {
        return;
      }
    }
  }
  QDialog::done(r);
}
