#include "remote_folder_dialog.h"
#include "natural_sort.h"
#include "rclone_output.h"
#include "theme.h"
#include "utils.h"

namespace {
enum {
  PathRole = Qt::UserRole,
  PlaceholderRole = Qt::UserRole + 1,
  LoadingRole = Qt::UserRole + 2
};

QString joinPath(const QString &parent, const QString &name) {
  return parent.isEmpty() ? name : parent + "/" + name;
}
} // namespace

RemoteFolderDialog::RemoteFolderDialog(const QString &start, QWidget *parent) : QDialog(parent) {
  setWindowTitle(tr("Choose a folder on a remote"));
  resize(480, 520);

  auto *layout = new QVBoxLayout(this);
  mPurpose = new QLabel;
  mPurpose->setWordWrap(true);
  mPurpose->setOpenExternalLinks(true);
  mPurpose->hide();
  layout->addWidget(mPurpose);

  mRemote = new QComboBox;
  auto *form = new QFormLayout;
  form->addRow(tr("Remote"), mRemote);
  layout->addLayout(form);

  mTree = new QTreeWidget;
  mTree->setHeaderHidden(true);
  mTree->setUniformRowHeights(true);
  layout->addWidget(mTree, 1);

  mHint = new QLabel;
  mHint->setTextFormat(Qt::PlainText);
  mHint->setWordWrap(true);
  mHint->setProperty("secondary", true);
  layout->addWidget(mHint);

  mPath = new QLineEdit;
  mPath->setPlaceholderText(tr("Folder (empty for the top level)"));
  mPath->setClearButtonEnabled(true);
  auto *pathForm = new QFormLayout;
  pathForm->addRow(tr("Folder"), mPath);
  layout->addLayout(pathForm);

  auto *buttons =
      new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  mOk = buttons->button(QDialogButtonBox::Ok);
  mOk->setText(tr("Select"));
  mOk->setProperty("accent", true);
  mOk->setDefault(true);
  buttons->button(QDialogButtonBox::Cancel)->setAutoDefault(false); // Enter never cancels
  QObject::connect(buttons, &QDialogButtonBox::accepted, this,
                   &RemoteFolderDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  layout->addWidget(buttons);

  QObject::connect(mRemote, &QComboBox::currentIndexChanged, this,
                   [this]() { setRemote(); });
  QObject::connect(mTree, &QTreeWidget::itemExpanded, this,
                   [this](QTreeWidgetItem *item) {
                     if (!item->data(0, LoadingRole).toBool() &&
                         item->childCount() == 1 &&
                         item->child(0)->data(0, PlaceholderRole).toBool()) {
                       load(item);
                     }
                   });
  QObject::connect(mTree, &QTreeWidget::currentItemChanged, this,
                   [this](QTreeWidgetItem *item) {
                     if (item && item->flags().testFlag(Qt::ItemIsSelectable)) {
                       mPath->setText(item->data(0, PathRole).toString());
                     }
                   });

  QObject::connect(mPath, &QLineEdit::textChanged, this, [this]() { updateHint(); });
  QObject::connect(mPath, &QLineEdit::textEdited, this, [this](const QString &typed) {
    const auto *item = mTree->currentItem();
    if (typed.isEmpty()) {
      mTree->setCurrentItem(mTree->topLevelItem(0)); // the whole remote
    } else if (item && item->data(0, PathRole).toString() != typed) {
      mTree->setCurrentItem(nullptr); // so a click on it counts again
    }
  });

  // filled once the remotes are known (at once, unless rclone must be asked)
  mRemote->setEnabled(false);
  mOk->setEnabled(false);
  mHint->setText(tr("Loading remotes…"));
  ListRemoteNames(this, [this, start](const QStringList &remotes, const QString &error) {
    showRemotes(remotes, error, start);
  });
}

void RemoteFolderDialog::setPurpose(const QString &title, const QString &text,
                                    const QString &button) {
  setWindowTitle(title);
  mPurpose->setText(text);
  mPurpose->show();
  mOk->setText(button);
}

void RemoteFolderDialog::setCheck(
    std::function<void(const QString &spec, const Answer &answer)> check) {
  mCheck = std::move(check);
}

void RemoteFolderDialog::accept() {
  if (!mCheck) {
    QDialog::accept();
    return;
  }
  const QList<QWidget *> inputs{mRemote, mTree, mPath, mOk};
  if (!mOk->isEnabled()) {
    return; // being checked
  }
  for (QWidget *w : inputs) {
    w->setEnabled(false);
  }
  mHint->setText(tr("Looking into the folder…"));
  mCheck(selected(), [this, inputs](const QString &problem) {
    for (QWidget *w : inputs) {
      w->setEnabled(true);
    }
    mHint->setText(problem);
    if (problem.isEmpty()) {
      QDialog::accept();
    } else {
      mOk->setFocus();
    }
  });
}

void RemoteFolderDialog::showRemotes(const QStringList &remotes, const QString &error,
                                     const QString &start) {
  if (remotes.isEmpty()) {
    mHint->setText(error.isEmpty() ? tr("No remotes are configured yet.")
                                   : tr("Could not read your remotes: %1").arg(error));
    mPath->setEnabled(false);
    return;
  }
  {
    const QSignalBlocker quiet(mRemote); // listed once, below
    for (const QString &name : remotes) {
      mRemote->addItem(name.chopped(1), name); // shown without the colon
    }
  }
  mRemote->setEnabled(true);
  mHint->clear();

  // "remote:folder" opens that remote with the folder filled in
  QString startPath;
  const int colon = start.indexOf(':');
  if (colon > 0) {
    const int i = mRemote->findData(start.left(colon + 1));
    if (i >= 0) {
      const QSignalBlocker quiet(mRemote);
      mRemote->setCurrentIndex(i);
      startPath = start.mid(colon + 1);
    }
  }
  setRemote();
  if (!startPath.isEmpty()) {
    mTree->setCurrentItem(nullptr); // the folder is the typed one, not the top level
    mPath->setText(startPath);
  }
  mOk->setEnabled(true);
}

void RemoteFolderDialog::updateHint() {
  const QString top = mPath->text().trimmed().section('/', 0, 0, QString::SectionSkipEmpty);
  mHint->setText(mTopListed && !top.isEmpty() && !mTopFolders.contains(top)
                     ? tr("There is no folder “%1” here yet.").arg(top)
                     : QString());
}

QString RemoteFolderDialog::selected() const {
  const QTreeWidgetItem *item = mTree->currentItem();
  const bool picked = item && item->data(0, PathRole).toString() == mPath->text();
  QString path = picked ? mPath->text() : mPath->text().trimmed(); // a real name may end in a space
  while (path.startsWith('/')) {
    path.remove(0, 1);
  }
  return mRemote->currentData().toString() + path;
}

QTreeWidgetItem *RemoteFolderDialog::makeFolderItem(const QString &name,
                                                    const QString &path) {
  auto *item = new QTreeWidgetItem;
  item->setText(0, name);
  item->setIcon(0, Theme::icon("folder"));
  item->setData(0, PathRole, path);
  // a folder shows its arrow until we know it is empty
  auto *placeholder = new QTreeWidgetItem(item);
  placeholder->setText(0, tr("Loading…"));
  placeholder->setData(0, PlaceholderRole, true);
  placeholder->setFlags(Qt::NoItemFlags);
  return item;
}

RemoteFolderDialog::~RemoteFolderDialog() { stopLoading(); }

void RemoteFolderDialog::stopLoading() {
  const auto running = mRunning;
  for (QProcess *p : running) {
    p->disconnect(this);
    p->kill();
    p->deleteLater();
  }
  mRunning.clear();
}

void RemoteFolderDialog::setRemote() {
  stopLoading();
  mTree->clear();
  mTopFolders.clear();
  mTopListed = false;
  mPath->clear();
  mHint->clear();
  auto *root = makeFolderItem(tr("Top level"), QString());
  mTree->addTopLevelItem(root);
  mTree->setCurrentItem(root);
  root->setExpanded(true); // lists it
}

void RemoteFolderDialog::load(QTreeWidgetItem *item) {
  const QString remote = mRemote->currentData().toString();
  const QString path = item->data(0, PathRole).toString();
  item->setData(0, LoadingRole, true);
  // the item can disappear (another remote chosen) while rclone is running
  const QPersistentModelIndex where(mTree->indexFromItem(item));

  auto *p = new QProcess(this);
  mRunning.append(p);
  UseRclonePassword(p);
  p->setProcessChannelMode(QProcess::SeparateChannels);
  auto stdoutBuf = std::make_shared<QByteArray>();
  auto stderrBuf = std::make_shared<QByteArray>();
  auto handled = std::make_shared<bool>(false);
  QObject::connect(p, &QProcess::readyReadStandardOutput, p,
                   [p, stdoutBuf]() { stdoutBuf->append(p->readAllStandardOutput()); });
  QObject::connect(p, &QProcess::readyReadStandardError, p,
                   [p, stderrBuf]() {
                     stderrBuf->append(p->readAllStandardError());
                     constexpr qint64 kMaxErr = 64 * 1024;
                     if (stderrBuf->size() > kMaxErr) {
                       *stderrBuf = stderrBuf->right(kMaxErr);
                     }
                   });

  auto done = [this, p, where, path, stdoutBuf, stderrBuf, handled](
                  int status, QProcess::ExitStatus exitStatus, bool failedToStart) {
    if (*handled) {
      return;
    }
    *handled = true;
    stdoutBuf->append(p->readAllStandardOutput());
    stderrBuf->append(p->readAllStandardError());
    mRunning.removeAll(p);
    p->deleteLater();
    QTreeWidgetItem *node = mTree->itemFromIndex(where);
    if (!node) {
      return;
    }
    node->setData(0, LoadingRole, false);
    bool parsed = false;
    const auto entries =
        failedToStart ? QVector<RcloneOutput::ListEntry>()
                      : RcloneOutput::parseLsJson(*stdoutBuf, &parsed);
    qDeleteAll(node->takeChildren());

    if (failedToStart || exitStatus != QProcess::NormalExit || status != 0 || !parsed) {
      const QString err = failedToStart
                              ? tr("rclone could not be started.")
                              : QString::fromUtf8(*stderrBuf).trimmed().section('\n', -1);
      mHint->setText(tr("Could not list this folder. %1").arg(err));
      node->setChildIndicatorPolicy(QTreeWidgetItem::DontShowIndicator);
      return;
    }
    QStringList names;
    for (const auto &e : entries) {
      if (e.isDir) {
        names << e.name;
      }
    }
    std::stable_sort(names.begin(), names.end(),
                     [](const QString &a, const QString &b) {
                       return naturalCompare(a, b) < 0;
                     });
    for (const QString &name : names) {
      node->addChild(makeFolderItem(name, joinPath(path, name)));
    }
    if (path.isEmpty()) {
      mTopFolders = names;
      mTopListed = true;
      const qsizetype at = names.indexOf(mPath->text());
      if (at >= 0) {
        mTree->setCurrentItem(node->child(int(at)));
      }
    }
    updateHint();
    if (names.isEmpty()) {
      node->setChildIndicatorPolicy(QTreeWidgetItem::DontShowIndicator);
    }
  };

  QObject::connect(p, &QProcess::errorOccurred, this,
                   [done](QProcess::ProcessError e) {
                     if (e == QProcess::FailedToStart) {
                       done(-1, QProcess::NormalExit, true);
                     }
                   });
  QObject::connect(p, &QProcess::finished, this,
                   [done](int status, QProcess::ExitStatus exitStatus) {
                     done(status, exitStatus, false);
                   });

  p->start(GetRclone(),
           QStringList() << "lsjson" << "--dirs-only" << "--no-mimetype"
                         << GetRcloneConf() << GetShowHidden()
                         << GetDefaultRcloneOptionsList() << remote + path,
           QIODevice::ReadOnly);
}
