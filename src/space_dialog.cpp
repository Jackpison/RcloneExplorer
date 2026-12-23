#include "space_dialog.h"

#include "elided_label.h"
#include "file_icons.h"
#include "mirror_tools.h"
#include "theme.h"
#include "utils.h"

namespace {
enum Column { Name, Share, Size, Files };
constexpr int kKindRole = Qt::UserRole;      // SpaceTree::Entry::Kind
constexpr int kNameRole = Qt::UserRole + 1;  // the name on the remote
constexpr int kShareRole = Qt::UserRole + 2; // 0 to 1
constexpr int kMaxRows = 300; // the rest is too small to matter

// How much of the folder it is, as a bar and a number.
class ShareDelegate : public QStyledItemDelegate {
public:
  using QStyledItemDelegate::QStyledItemDelegate;
  void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override {
    QStyledItemDelegate::paint(p, option, index); // the background of the row
    const double share = index.data(kShareRole).toDouble();
    QRectF r = QRectF(option.rect).adjusted(8, 0, -8, 0);
    const int text = option.fontMetrics.horizontalAdvance(QStringLiteral("100%")) + 10;
    QRectF bar(r.x(), r.center().y() - 3, qMax(0.0, r.width() - text), 6);
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(Qt::NoPen);
    p->setBrush(Theme::color("track"));
    p->drawRoundedRect(bar, 3, 3);
    if (share > 0) {
      bar.setWidth(qMax(6.0, bar.width() * share)); // one that is small still shows
      p->setBrush(Theme::color("accentBtn"));
      p->drawRoundedRect(bar, 3, 3);
    }
    const int percent = qRound(share * 100);
    p->setPen(option.palette.color(QPalette::Text));
    p->drawText(r, Qt::AlignRight | Qt::AlignVCenter,
                percent == 0 && share > 0 ? QStringLiteral("<1%")
                                          : QStringLiteral("%1%").arg(percent));
    p->restore();
  }
};
} // namespace

SpaceDialog::SpaceDialog(const QString &remote, const QString &folder, bool isLocal, QWidget *parent)
    : QDialog(parent), mRemote(remote), mFolder(folder), mIsLocal(isLocal) {
  setAttribute(Qt::WA_DeleteOnClose);
  setWindowTitle(tr("What takes up space"));
  resize(780, 540);
  auto *layout = new QVBoxLayout(this);

  auto *top = new QHBoxLayout;
  top->setSpacing(8);
  mUp = new QToolButton;
  mUp->setIcon(Theme::icon("up"));
  mUp->setToolTip(tr("Up one folder (Backspace)"));
  mUp->setAccessibleName(tr("Up one folder"));
  top->addWidget(mUp);
  auto *where = new ElidedLabel;
  where->setAutoToolTip(true);
  where->setTextFormat(Qt::PlainText);
  where->setObjectName("DetailsHeading");
  mWhere = where;
  top->addWidget(mWhere, 1);
  mTotal = new QLabel;
  mTotal->setProperty("secondary", true);
  top->addWidget(mTotal);
  layout->addLayout(top);

  mList = new QTreeWidget;
  mList->setHeaderLabels({tr("Name"), tr("Share"), tr("Size"), tr("Files")});
  mList->setRootIsDecorated(false);
  mList->setUniformRowHeights(true);
  mList->setItemDelegateForColumn(Share, new ShareDelegate(mList));
  mList->header()->setStretchLastSection(false);
  mList->header()->setSectionResizeMode(Name, QHeaderView::Stretch);
  mList->header()->setSectionResizeMode(Share, QHeaderView::Fixed);
  mList->setColumnWidth(Share, 210);
  mList->header()->setSectionResizeMode(Size, QHeaderView::Fixed);
  mList->header()->setSectionResizeMode(Files, QHeaderView::Fixed);
  mList->setColumnWidth(Size, 100);
  mList->setColumnWidth(Files, 90);
  for (int c : {Size, Files}) {
    mList->headerItem()->setTextAlignment(c, Qt::AlignRight | Qt::AlignVCenter);
  }
  layout->addWidget(mList, 1);

  auto *bottom = new QHBoxLayout;
  mStatus = new QLabel;
  Theme::showOutsideText(mStatus);
  bottom->addWidget(mStatus, 1);
  mGo = new QPushButton;
  mShow = new QPushButton(tr("Show in folder"));
  mShow->setToolTip(tr("Opens the folder that holds it, with it selected"));
  auto *close = new QPushButton(tr("Close"));
  for (QPushButton *b : {mGo, mShow, close}) {
    b->setAutoDefault(false); // Enter goes into the folder
    bottom->addWidget(b);
  }
  layout->addLayout(bottom);

  connect(close, &QPushButton::clicked, this, &QDialog::close);
  connect(mGo, &QPushButton::clicked, this, [this]() { mProcess ? stop() : start(); });
  connect(mShow, &QPushButton::clicked, this, [this]() {
    if (const QTreeWidgetItem *item = mList->currentItem()) {
      emit openRequested(pathOf(item));
    }
  });
  auto up = [this]() {
    if (!mPath.isEmpty()) {
      const QString from = mPath.section('/', -1);
      goTo(mPath.section('/', 0, -2));
      for (int i = 0; i < mList->topLevelItemCount(); ++i) { // where you came from
        QTreeWidgetItem *item = mList->topLevelItem(i);
        if (item->data(Name, kKindRole).toInt() == SpaceTree::Entry::SubFolder &&
            item->data(Name, kNameRole).toString() == from) {
          mList->setCurrentItem(item);
          break;
        }
      }
    }
  };
  connect(mUp, &QToolButton::clicked, this, up);
  connect(new QShortcut(Qt::Key_Backspace, this), &QShortcut::activated, this, up);
  connect(mList, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item) {
    if (item->data(Name, kKindRole).toInt() == SpaceTree::Entry::SubFolder) {
      goTo(pathOf(item));
    }
  });
  connect(mList, &QTreeWidget::currentItemChanged, this, [this]() { updateButtons(); });

  // while rclone lists, the numbers move a few times a second at most
  mRefresh.setInterval(700);
  connect(&mRefresh, &QTimer::timeout, this, [this]() {
    if (mChanged) {
      fill();
    }
  });
  start();
}

SpaceDialog::~SpaceDialog() {
  if (mProcess) {
    mProcess->disconnect(this);
    mProcess->kill(); // it only reads
  }
}

void SpaceDialog::start() {
  mTree = std::make_unique<SpaceTree>();
  mErrors.clear();
  mStopped = false;
  mPath.clear();
  mGo->setText(tr("Stop"));
  mProcess = new QProcess(this);
  UseRclonePassword(mProcess);
  connect(mProcess, &QProcess::readyReadStandardOutput, this, [this]() {
    mTree->add(mProcess->readAllStandardOutput());
    mChanged = true;
  });
  connect(mProcess, &QProcess::readyReadStandardError, this, [this]() {
    mErrors = (mErrors + mProcess->readAllStandardError()).right(32 * 1024);
  });
  connect(mProcess, &QProcess::finished, this, [this]() { finished(); });
  connect(mProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      finished();
    }
  });
  Theme::setStatus(mStatus, "running");
  mRefresh.start();
  fill();
  mProcess->start(GetRclone(),
                  GetRcloneConf() + GetDriveSharedWithMe() + GetDefaultRcloneOptionsList() +
                      SpaceTree::listArgs() + QStringList{mRemote + ":" + mFolder},
                  QIODevice::ReadOnly);
}

void SpaceDialog::stop() {
  if (mProcess) {
    mStopped = true;
    mProcess->kill(); // finished() follows
  }
}

void SpaceDialog::finished() {
  if (!mProcess) {
    return;
  }
  QProcess *p = mProcess;
  mProcess = nullptr;
  mTree->add(p->readAllStandardOutput());
  if (!mStopped) {
    mTree->finish();
  }
  mErrors += p->readAllStandardError();
  const bool failed = !mStopped && (p->error() == QProcess::FailedToStart ||
                                    p->exitStatus() != QProcess::NormalExit || p->exitCode() != 0);
  p->deleteLater();
  mRefresh.stop();
  mGo->setText(tr("Count again"));
  fill();

  if (failed) {
    QString error = MirrorUtil::lastError(QString::fromUtf8(mErrors));
    if (error.isEmpty()) {
      error = tr("rclone could not list it.");
    }
    Theme::setStatus(mStatus, "error");
    mStatus->setText(mTree->files() > 0 ? tr("Not everything could be counted: %1").arg(error)
                                        : tr("It could not be counted: %1").arg(error));
  } else {
    Theme::setStatus(mStatus, "done");
    mStatus->setText(mStopped            ? tr("Stopped. Only part of it was counted.")
                     : mTree->files() == 0 ? tr("There are no files here.")
                                           : tr("Done. The trash is not counted."));
  }
}

void SpaceDialog::goTo(const QString &path) {
  if (mTree->folder(path)) {
    mPath = path;
    mList->clear();
    fill();
    mList->setFocus();
  }
}

QString SpaceDialog::pathOf(const QTreeWidgetItem *item) const {
  // the row of all smaller files stands for the folder itself
  const QString name = item->data(Name, kNameRole).toString();
  return mPath.isEmpty() || name.isEmpty() ? mPath + name : mPath + '/' + name;
}

void SpaceDialog::fill() {
  mChanged = false;
  const SpaceTree::Folder *folder = mTree->folder(mPath);
  QList<SpaceTree::Entry> entries = SpaceTree::entries(folder);
  if (entries.size() > kMaxRows) {
    entries.resize(kMaxRows);
  }

  // the rows stay and get new values, so nothing flickers while it counts;
  // the selection follows what was selected
  const QTreeWidgetItem *current = mList->currentItem();
  const QVariant kind = current ? current->data(Name, kKindRole) : QVariant();
  const QVariant name = current ? current->data(Name, kNameRole) : QVariant();
  mList->setUpdatesEnabled(false);
  while (mList->topLevelItemCount() > entries.size()) {
    delete mList->takeTopLevelItem(mList->topLevelItemCount() - 1);
  }
  QTreeWidgetItem *select = nullptr;
  for (int i = 0; i < entries.size(); ++i) {
    const SpaceTree::Entry &e = entries[i];
    QTreeWidgetItem *item = mList->topLevelItem(i);
    if (!item) {
      item = new QTreeWidgetItem(mList);
      for (int c : {Size, Files}) {
        item->setTextAlignment(c, Qt::AlignRight | Qt::AlignVCenter);
      }
    }
    const bool isFolder = e.kind == SpaceTree::Entry::SubFolder;
    const QString shown = e.kind != SpaceTree::Entry::OtherFiles ? e.name
                          : entries.size() == 1                  ? tr("Files in this folder")
                                                                 : tr("Other files in this folder");
    if (item->text(Name) != shown || item->data(Name, kKindRole).toInt() != e.kind) {
      item->setText(Name, shown);
      item->setToolTip(Name, plainToolTip(shown));
      item->setIcon(Name, FileIcons::icon(e.name, isFolder));
    }
    item->setData(Name, kKindRole, e.kind);
    item->setData(Name, kNameRole, e.name);
    item->setData(Share, kShareRole, folder->size > 0 ? double(e.size) / double(folder->size) : 0.0);
    item->setText(Size, NiceSize(e.size));
    item->setText(Files, e.kind == SpaceTree::Entry::LargeFile ? QString() : QLocale().toString(e.files));
    if (current && kind == int(e.kind) && name == e.name) {
      select = item;
    }
  }
  if (select && select != mList->currentItem()) {
    mList->setCurrentItem(select, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
  }
  mList->setUpdatesEnabled(true);

  const QString base = mIsLocal ? QDir::toNativeSeparators(mFolder) : mRemote;
  QStringList parts{base};
  if (!mIsLocal) {
    parts += mFolder.split('/', Qt::SkipEmptyParts);
  }
  parts += mPath.split('/', Qt::SkipEmptyParts);
  mWhere->setText(parts.join(QStringLiteral(" › ")));
  mTotal->setText(NiceSize(folder->size));
  if (mProcess) {
    mStatus->setText(mTree->files() == 0
                         ? tr("Counting…")
                         : tr("Counting… %1 files so far").arg(QLocale().toString(mTree->files())));
  }
  updateButtons();
}

void SpaceDialog::updateButtons() {
  mUp->setEnabled(!mPath.isEmpty());
  const QTreeWidgetItem *item = mList->currentItem();
  mShow->setEnabled(item && !pathOf(item).isEmpty());
}
