#include "details_pane.h"
#include "motion.h"
#include "item_model.h"
#include "file_icons.h"
#include "home_page.h"
#include "theme.h"
#include "thumbnails.h"
#include "rclone_commands.h"
#include "utils.h"

namespace {
constexpr int kPaneWidth = 290;
constexpr int kTextWidth = kPaneWidth - 32 - 12; // inside the margins, next to a scroll bar

QString niceSize(qint64 bytes) { return NiceSize(bytes); }

// "rclone about" for a remote, remembered for a few minutes so moving
// between folders does not ask again each time.
struct Storage {
  bool known = false; // false: this remote does not tell
  qint64 used = -1, total = -1, free = -1;
  QDateTime at;
};
QHash<QString, Storage> &storageCache() {
  static QHash<QString, Storage> c;
  return c;
}

QFrame *card(QVBoxLayout *into) {
  auto *c = new QFrame;
  c->setObjectName("PaneCard");
  auto *v = new QVBoxLayout(c);
  v->setContentsMargins(12, 11, 12, 12);
  v->setSpacing(8);
  into->addWidget(c);
  return c;
}

QLabel *heading(const QString &text) {
  auto *l = new QLabel(text);
  l->setObjectName("DetailsHeading");
  return l;
}
} // namespace

// How many photos, videos, documents ... a folder holds: one bar in the colours
// of the icons, and the numbers under it.
class ContentsChart : public QWidget {
public:
  struct Part {
    QString name;
    QColor color;
    int count;
  };

  ContentsChart() {
    setObjectName("PaneChart");
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  }

  void setParts(const QList<Part> &parts) {
    mParts = parts;
    QStringList words;
    for (const Part &p : parts) {
      words << p.name + ' ' + QLocale().toString(p.count);
    }
    setAccessibleName(words.join(", "));
    updateGeometry();
    update();
  }
  QSize sizeHint() const override {
    return {200, kBar + 10 + int((mParts.size() + 1) / 2) * lineHeight()};
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    qint64 total = 0;
    for (const Part &part : std::as_const(mParts)) {
      total += part.count;
    }
    if (total <= 0) {
      return;
    }
    QPainterPath bar;
    bar.addRoundedRect(QRectF(0, 0, width(), kBar), 4, 4);
    p.save();
    p.setClipPath(bar);
    const double gap = 2, least = 4; // the rarest kind can still be seen
    const double room = width() - gap * double(mParts.size() - 1) - least * double(mParts.size());
    double x = 0;
    for (const Part &part : std::as_const(mParts)) {
      const double w = least + room * double(part.count) / double(total);
      p.fillRect(QRectF(x, 0, w, kBar), part.color);
      x += w + gap;
    }
    p.restore();

    const int line = lineHeight(), column = (width() - 14) / 2;
    for (int i = 0; i < mParts.size(); ++i) {
      const QRect cell((i % 2) * (column + 14), kBar + 10 + (i / 2) * line, column, line);
      p.setPen(Qt::NoPen);
      p.setBrush(mParts[i].color);
      p.drawRoundedRect(QRectF(cell.x(), cell.center().y() - 4, 9, 9), 3, 3);
      const QString count = QLocale().toString(mParts[i].count);
      const int space = fontMetrics().horizontalAdvance(count);
      p.setPen(Theme::color("text2"));
      p.drawText(cell, Qt::AlignRight | Qt::AlignVCenter, count);
      p.setPen(Theme::color("text"));
      const QRect name = cell.adjusted(15, 0, -space - 5, 0);
      p.drawText(name, Qt::AlignLeft | Qt::AlignVCenter,
                 fontMetrics().elidedText(mParts[i].name, Qt::ElideRight, name.width()));
    }
  }

private:
  static constexpr int kBar = 10;
  int lineHeight() const { return fontMetrics().height() + 5; }
  QList<Part> mParts;
};

DetailsPane::DetailsPane(const QString &remote, bool isLocal, ItemModel *model, QWidget *parent)
    : QFrame(parent), mModel(model), mRemote(remote), mIsLocal(isLocal) {
  setObjectName("DetailsPane");
  setFixedWidth(kPaneWidth);

  auto *scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  Motion::smoothWheel(scroll);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto *outer = new QVBoxLayout(this);
  outer->setContentsMargins(0, 0, 0, 0);
  outer->addWidget(scroll);

  auto *body = new QWidget;
  body->setObjectName("DetailsBody");
  scroll->setWidget(body);
  auto *v = new QVBoxLayout(body);
  v->setContentsMargins(16, 16, 16, 16);
  v->setSpacing(8);

  mPreview = new QLabel;
  mPreview->setObjectName("DetailsPreview");
  mPreview->setAlignment(Qt::AlignCenter);
  mPreview->setFixedHeight(170);
  // never wider than the pane, whatever the picture
  mPreview->setMinimumWidth(1);
  mPreview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  v->addWidget(mPreview);

  auto *head = new QHBoxLayout;
  head->setSpacing(12);
  mIcon = new QLabel;
  mIcon->setFixedSize(56, 56);
  mIcon->setAlignment(Qt::AlignCenter);
  head->addWidget(mIcon, 0, Qt::AlignTop);
  auto *names = new QVBoxLayout;
  names->setSpacing(3);
  names->addStretch(1);
  mName = new QLabel;
  mName->setObjectName("DetailsName");
  Theme::showOutsideText(mName);
  names->addWidget(mName);
  mKind = new QLabel;
  Theme::showOutsideText(mKind);
  mKind->setProperty("secondary", true);
  names->addWidget(mKind);
  names->addStretch(1);
  head->addLayout(names, 1);
  v->addLayout(head);

  auto *buttons = new QHBoxLayout;
  buttons->setSpacing(6);
  buttons->setContentsMargins(0, 4, 0, 0);
  auto make = [&](const QString &text, const char *icon, const QString &tip,
                  void (DetailsPane::*signal)()) {
    auto *b = new QToolButton;
    b->setObjectName("PaneAction");
    b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    b->setIcon(Theme::icon(icon));
    b->setIconSize(QSize(18, 18));
    b->setText(text);
    b->setToolTip(tip);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    b->setCursor(Qt::PointingHandCursor);
    b->hide();
    buttons->addWidget(b); // as wide as its word at least, then equal shares
    connect(b, &QToolButton::clicked, this, signal);
    return b;
  };
  mOpen = make(tr("Open"), "open", tr("Open"), &DetailsPane::openRequested);
  mNewTab = make(tr("New tab"), "new_tab", tr("Open in new tab"), &DetailsPane::newTabRequested);
  mDownload = make(tr("Download"), "download", tr("Download"), &DetailsPane::downloadRequested);
  mMirror = make(tr("Mirror"), "mirror", tr("Keep copies of this folder on other remotes, up to date"),
                 &DetailsPane::mirrorRequested);
  mPin = make(tr("Pin"), "pin", QString(), &DetailsPane::pinRequested);
  mLink = make(tr("Link"), "link", tr("Copy public link"), &DetailsPane::linkRequested);
  v->addLayout(buttons);
  // the four of a folder side by side: with a wide font they need more room
  int need = v->contentsMargins().left() + v->contentsMargins().right() + 3 * buttons->spacing() +
             2 * frameWidth();
  for (QToolButton *b : {mOpen, mNewTab, mDownload, mMirror}) {
    b->ensurePolished();
    need += b->sizeHint().width();
  }
  setFixedWidth(qMax(kPaneWidth, need));
  connect(static_cast<Home::PinsNotifier *>(Home::Pins::notifier()), &Home::PinsNotifier::changed,
          this, &DetailsPane::updatePin);

  mInfo = card(v);
  mRows = new QGridLayout;
  mRows->setHorizontalSpacing(10);
  mRows->setVerticalSpacing(8);
  mRows->setColumnStretch(1, 1);
  static_cast<QVBoxLayout *>(mInfo->layout())->addLayout(mRows);

  mContents = card(v);
  mContents->layout()->addWidget(heading(tr("What's inside")));
  mChart = new ContentsChart;
  mContents->layout()->addWidget(mChart);
  mContents->hide();

  mStorage = card(v);
  auto *title = new QHBoxLayout;
  title->addWidget(heading(tr("Storage")), 1);
  mStorageShare = new QLabel;
  mStorageShare->setProperty("secondary", true);
  title->addWidget(mStorageShare);
  static_cast<QVBoxLayout *>(mStorage->layout())->addLayout(title);
  mStorageBar = new QProgressBar;
  mStorageBar->setObjectName("StorageBar");
  mStorageBar->setTextVisible(false);
  mStorageBar->setFixedHeight(6);
  mStorageBar->setRange(0, 1000);
  mStorage->layout()->addWidget(mStorageBar);
  mStorageText = new QLabel;
  mStorageText->setProperty("secondary", true);
  mStorageText->setWordWrap(true);
  mStorage->layout()->addWidget(mStorageText);
  auto *space = new QPushButton(tr("What takes up space ›"));
  space->setObjectName("HomeLink");
  space->setCursor(Qt::PointingHandCursor);
  connect(space, &QPushButton::clicked, this, &DetailsPane::spaceRequested);
  static_cast<QVBoxLayout *>(mStorage->layout())->addWidget(space, 0, Qt::AlignLeft);
  mStorage->hide();
  v->addStretch(1);

  connect(Thumbnails::instance(), &Thumbnails::ready, this, [this](const QString &spec) {
    if (spec == mPreviewSpec && mPreviewIndex.isValid()) {
      setPreview(mPreviewIndex);
    }
  });
}

DetailsPane::~DetailsPane() {
  stopJobs();
  if (mStorageJob) { // without waiting for it: gone once rclone has stopped
    mStorageJob->disconnect(this);
    mStorageJob->setParent(nullptr);
    QObject::connect(mStorageJob, &QProcess::finished, mStorageJob, &QObject::deleteLater);
    mStorageJob->kill();
  }
}

QString DetailsPane::specOf(const QModelIndex &index) const {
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

void DetailsPane::stopJobs() {
  ++mGeneration;
  for (QProcess *p : std::as_const(mJobs)) {
    p->disconnect(this);
    if (p->state() == QProcess::NotRunning) {
      p->deleteLater();
    } else {
      // without waiting, so the window never stalls; gone once rclone has stopped
      p->setParent(nullptr);
      QObject::connect(p, &QProcess::finished, p, &QObject::deleteLater);
      QObject::connect(p, &QProcess::errorOccurred, p, [p](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
          p->deleteLater();
        }
      });
      p->kill();
    }
  }
  mJobs.clear();
}

void DetailsPane::runRclone(const QStringList &args,
                            std::function<void(bool, const QByteArray &)> done) {
  auto *p = new QProcess(this);
  mJobs.append(p);
  UseRclonePassword(p);
  const quint64 gen = mGeneration;
  auto finish = [this, p, gen, done](bool ok) {
    mJobs.removeOne(p);
    p->deleteLater();
    if (gen == mGeneration) { // still showing the same thing
      done(ok, ok ? p->readAllStandardOutput() : QByteArray());
    }
  };
  connect(p, &QProcess::finished, this, [finish](int code, QProcess::ExitStatus st) {
    finish(code == 0 && st == QProcess::NormalExit);
  });
  connect(p, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      finish(false);
    }
  });
  p->setStandardErrorFile(QProcess::nullDevice());
  p->start(GetRclone(), GetRcloneConf() + GetDriveSharedWithMe() + args, QIODevice::ReadOnly);
}

void DetailsPane::clearRows() {
  while (QLayoutItem *it = mRows->takeAt(0)) {
    if (QWidget *w = it->widget()) {
      // hidden now: the deletion itself waits until no dialog is open
      w->hide();
      w->deleteLater();
    }
    delete it;
  }
}

QLabel *DetailsPane::addRow(const QString &key, const QString &value) {
  const int r = mRows->rowCount();
  auto *k = new QLabel(key);
  k->setProperty("secondary", true);
  k->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  auto *val = new QLabel(value);
  Theme::showOutsideText(val);
  mRows->addWidget(k, r, 0);
  mRows->addWidget(val, r, 1);
  return val;
}

void DetailsPane::addWhere(const QString &spec) {
  QLabel *l = addRow(tr("Where"), spec);
  const int r = mRows->rowCount() - 1;
  mRows->removeWidget(l);
  // the first line level with the button
  const int down = qMax(0, (22 - l->fontMetrics().height()) / 2);
  l->setContentsMargins(0, down, 0, 0);
  l->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  mRows->itemAtPosition(r, 0)->widget()->setContentsMargins(0, down, 0, 0);
  auto *box = new QWidget;
  auto *h = new QHBoxLayout(box);
  h->setContentsMargins(0, 0, 0, 0);
  h->setSpacing(4);
  h->addWidget(l, 1);
  auto *copy = new QToolButton;
  copy->setObjectName("PaneCopy");
  copy->setIcon(Theme::icon("copy"));
  copy->setIconSize(QSize(14, 14));
  copy->setFixedSize(22, 22);
  copy->setCursor(Qt::PointingHandCursor);
  copy->setToolTip(tr("Copy"));
  copy->setAccessibleName(tr("Copy the location"));
  h->addWidget(copy, 0, Qt::AlignTop);
  connect(copy, &QToolButton::clicked, copy, [copy, spec]() {
    QGuiApplication::clipboard()->setText(spec);
    copy->setIcon(Theme::icon("checkmark", Theme::color("success")));
    QTimer::singleShot(1200, copy, [copy]() { copy->setIcon(Theme::icon("copy")); });
  });
  mRows->addWidget(box, r, 1);
  // in its place, so with the font it is drawn in
  const int key = QFontMetrics(l->font()).horizontalAdvance(tr("Checksum"));
  Theme::showName(l, spec, kTextWidth - 66 - key, 4);
}

void DetailsPane::addButtonRow(const QString &key, const QString &button,
                               std::function<void(QLabel *)> clicked) {
  QLabel *answer = addRow(key, QString());
  const int r = mRows->rowCount() - 1;
  mRows->itemAtPosition(r, 0)->setAlignment(Qt::AlignVCenter);
  answer->hide();
  auto *b = new QPushButton(button);
  b->setObjectName("PaneAsk");
  b->setCursor(Qt::PointingHandCursor);
  mRows->addWidget(b, r, 1, Qt::AlignLeft);
  connect(b, &QPushButton::clicked, answer, [b, answer, clicked = std::move(clicked)]() {
    b->hide();
    answer->show();
    clicked(answer);
  });
}

void DetailsPane::showActions(std::initializer_list<QToolButton *> buttons) {
  for (QToolButton *b : {mOpen, mNewTab, mDownload, mMirror, mPin, mLink}) {
    b->setVisible(std::find(buttons.begin(), buttons.end(), b) != buttons.end());
  }
}

void DetailsPane::updatePin() {
  const bool pinned = !mPinPath.isEmpty() && Home::Pins::contains(mRemote, mPinPath);
  mPin->setText(pinned ? tr("Unpin") : tr("Pin"));
  mPin->setToolTip(pinned ? tr("Remove it from Pinned on Home")
                          : tr("Show it under Pinned on Home, one click away"));
}

void DetailsPane::setIcon(const QIcon &icon) {
  mPreview->hide();
  mPreview->clear();
  mIcon->setPixmap(icon.pixmap(mIcon->size(), devicePixelRatioF()));
  mIcon->show();
}

void DetailsPane::setPreview(const QModelIndex &index) {
  const Item *it = mModel->item(index);
  if (!it) {
    return;
  }
  const QIcon icon = FileIcons::icon(it->name, it->isFolder);
  if (it->isFolder || !Thumbnails::canPreview(it->name)) {
    setIcon(icon);
    return;
  }
  // a photo: large, and its icon until the picture is there
  mIcon->hide();
  mPreview->show();
  const qreal dpr = devicePixelRatioF();
  const QImage img = Thumbnails::instance()->get(mPreviewSpec, it->size, it->modified, true, true);
  if (img.isNull()) {
    mPreview->setPixmap(icon.pixmap(QSize(96, 96), dpr));
    return;
  }
  QPixmap pm = QPixmap::fromImage(img.scaled((QSizeF(kPaneWidth - 40, 166) * dpr).toSize(),
                                             Qt::KeepAspectRatio, Qt::SmoothTransformation));
  pm.setDevicePixelRatio(dpr);
  mPreview->setPixmap(pm);
}

void DetailsPane::showContents(const Item *folder) {
  if (!folder || folder->state != Item::Ready) {
    return;
  }
  const QList<FileIcons::Group> groups = FileIcons::groups();
  QList<int> counts(groups.size());
  int files = 0;
  for (const Item *c : folder->childs) {
    if (c->state != Item::Special && !c->isFolder) {
      ++counts[FileIcons::groupOf(c->name)];
      ++files;
    }
  }
  if (files < 2) {
    return;
  }
  // the five largest groups, and the rest as "Other"
  QList<int> order;
  for (int i = 0; i < groups.size() - 1; ++i) {
    if (counts[i]) {
      order << i;
    }
  }
  std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return counts[a] > counts[b]; });
  const int other = int(groups.size()) - 1;
  while (order.size() > (counts[other] ? 5 : 6)) {
    counts[other] += counts[order.takeLast()];
  }
  if (counts[other]) {
    order << other;
  }
  QList<ContentsChart::Part> parts;
  for (int i : std::as_const(order)) {
    parts << ContentsChart::Part{groups[i].name, groups[i].color, counts[i]};
  }
  mChart->setParts(parts);
  mContents->show();
}

void DetailsPane::addSize(const QModelIndex &index) {
  // already worked out for the Size column (Show folder sizes)
  if (const Item *known = mModel->item(index);
      known && known->isFolder && known->sizeState == Item::SizeKnown) {
    addRow(tr("Size"), niceSize(qint64(known->size)));
    return;
  }
  const QString spec = specOf(index);
  addButtonRow(tr("Size"), tr("Calculate"), [this, spec](QLabel *answer) {
    answer->setText(tr("Counting…"));
    runRclone({"size", "--json", spec}, [answer](bool ok, const QByteArray &out) {
      const QJsonObject o = QJsonDocument::fromJson(out).object();
      if (!ok || !o.value("bytes").isDouble()) {
        answer->setText(tr("Couldn't count"));
        return;
      }
      const int files = o.value("count").toInt();
      answer->setText(tr("%1 · %2 file(s)", nullptr, files)
                          .arg(niceSize(qint64(o.value("bytes").toDouble())),
                               QLocale().toString(files)));
    });
  });
}

void DetailsPane::addChecksum() {
  const QString spec = mPreviewSpec;
  addButtonRow(tr("Checksum"), tr("Show"), [this, spec](QLabel *answer) {
    answer->setText(tr("Working it out…"));
    runRclone({"lsjson", "--hash", "--stat", spec}, [this, answer](bool ok, const QByteArray &out) {
      const QJsonObject h = QJsonDocument::fromJson(out).object().value("Hashes").toObject();
      // only hex or base64: never markup or anything long
      static const QRegularExpression safe("^[A-Za-z0-9+/=]{4,128}$");
      for (const char *k : {"md5", "sha1", "sha256", "quickxor", "dropbox", "whirlpool", "crc32"}) {
        const QString v = h.value(k).toString();
        if (ok && safe.match(v).hasMatch()) {
          answer->setText(QString::fromLatin1(k).toUpper());
          // the value on its own line, the full width of the pane: it
          // wraps anywhere and copies exactly
          auto *box = new QPlainTextEdit(v);
          box->setObjectName("Checksum");
          box->setReadOnly(true);
          box->setFrameShape(QFrame::NoFrame);
          box->setWordWrapMode(QTextOption::WrapAnywhere);
          box->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
          box->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
          box->setFixedHeight(box->fontMetrics().lineSpacing() * 2 + 12);
          mRows->addWidget(box, mRows->rowCount(), 0, 1, 2);
          return;
        }
      }
      answer->setText(tr("Not available"));
    });
  });
}

void DetailsPane::hideEvent(QHideEvent *e) {
  QFrame::hideEvent(e);
  if (!e->spontaneous()) { // turned off, not a minimised window
    mShown.clear();        // filled in afresh when it shows again
  }
}

void DetailsPane::show(const QModelIndex &folder, const QModelIndexList &selIn, bool shared) {
  QModelIndexList sel;
  for (const QModelIndex &i : selIn) {
    if (i.isValid() && !mModel->isSpecial(i)) {
      sel << i.siblingAtColumn(0);
    }
  }

  // The list calls this for every update while a folder loads. Rebuilding
  // the same rows each time made the pane flicker and stopped a running
  // "Work it out", so only a real change rebuilds it.
  auto describe = [this](const QModelIndex &index) {
    const Item *it = index.isValid() ? mModel->item(index) : nullptr;
    if (!it) {
      return QStringLiteral("-");
    }
    int folders = 0;
    if (it->state == Item::Ready) {
      for (const Item *c : it->childs) {
        folders += (c->state != Item::Special && c->isFolder) ? 1 : 0;
      }
    }
    return QStringList{specOf(index), QString::number(it->state),
                       QString::number(it->childs.size()), QString::number(folders),
                       QString::number(it->sizeState), QString::number(it->size),
                       index.siblingAtColumn(2).data().toString(),
                       index.siblingAtColumn(3).data().toString()}
        .join('\x1f');
  };
  QStringList shown{FileIcons::style() + (Theme::isDark() ? "d" : "l"),
                    shared ? "shared" : "", sel.isEmpty() ? describe(folder) : QString()};
  for (const QModelIndex &i : std::as_const(sel)) {
    shown << describe(i);
  }
  const QString now = shown.join('\x1e');
  if (now == mShown) {
    return;
  }
  mShown = now;

  // drawn once, when every row is in place
  setUpdatesEnabled(false);
  const auto drawn = qScopeGuard([this]() { setUpdatesEnabled(true); });

  stopJobs();
  clearRows();
  mStorageWanted = false;
  mStorage->hide();
  mContents->hide();
  mInfo->show();
  mPreviewSpec.clear();
  mPreviewIndex = QPersistentModelIndex();
  mPinPath.clear();
  mDownload->setText(tr("Download"));

  if (sel.isEmpty()) {
    // the folder you are in
    if (!folder.isValid()) {
      setIcon(Theme::icon("f_drive"));
      mName->setText(tr("This PC"));
      mName->setToolTip(QString());
      mKind->setText(tr("Drives on this computer"));
      showActions({});
      mInfo->hide();
      return;
    }
    const bool top = mModel->isTopLevel(folder);
    const Item *it = mModel->item(folder);
    setIcon(top ? Theme::icon(mIsLocal ? "f_drive" : "t_cloud", Theme::color("accentBtn"))
                : FileIcons::icon(QString(), true));
    Theme::showName(mName, top && !mIsLocal ? mRemote : (it ? it->name : QString()),
                    kTextWidth - 72, 4);
    if (mIsLocal) {
      mKind->setText(tr("Folder"));
      showActions({mDownload});
    } else {
      mKind->setText(!top     ? tr("Folder on %1").arg(mRemote)
                     : shared ? tr("Files shared with me")
                              : tr("Remote"));
      mPinPath = top ? QString() : mModel->path(folder).path();
      updatePin();
      showActions({mDownload, mMirror, top ? nullptr : mPin, shared ? nullptr : mLink});
    }
    if (it && it->state == Item::Ready) {
      int folders = 0;
      for (const Item *c : it->childs) {
        if (c->state != Item::Special && c->isFolder) {
          ++folders;
        }
      }
      const int files = int(it->childs.size()) - folders;
      QStringList parts;
      if (files || !folders) {
        parts << tr("%1 file(s)", nullptr, files).arg(QLocale().toString(files));
      }
      if (folders) {
        parts << tr("%1 folder(s)", nullptr, folders).arg(QLocale().toString(folders));
      }
      addRow(tr("Contains"), parts.join(", "));
    }
    addWhere(specOf(folder));
    addSize(folder);
    showContents(it);
    if (!mIsLocal && !shared) {
      showStorage();
    }
    return;
  }

  if (sel.size() == 1) {
    const QModelIndex index = sel.first();
    const Item *it = mModel->item(index);
    if (!it) {
      return;
    }
    const bool top = mModel->isTopLevel(index);
    Theme::showName(mName, it->name, kTextWidth - (Thumbnails::canPreview(it->name) ? 4 : 72), 4);
    mKind->setText(index.siblingAtColumn(3).data().toString());
    mPreviewSpec = specOf(index);
    mPreviewIndex = index;
    setPreview(index);
    if (it->isFolder) {
      showActions({mOpen, mNewTab, mDownload, mIsLocal ? nullptr : mMirror});
    } else {
      showActions({mOpen, mDownload, mIsLocal || shared ? nullptr : mLink});
      addRow(tr("Size"), niceSize(qint64(it->size)));
    }
    QString modified = index.siblingAtColumn(2).data().toString();
    const QDateTime when = QDateTime::fromString(modified, "yyyy-MM-dd HH:mm:ss");
    if (when.isValid()) {
      // short date and time without seconds: fits the pane on one line
      QString time = QLocale().timeFormat(QLocale::ShortFormat);
      time.remove(QRegularExpression("[:.]ss"));
      modified = QLocale().toString(when.date(), QLocale::ShortFormat) + "  " +
                 QLocale().toString(when.time(), time);
    }
    if (!modified.isEmpty()) {
      addRow(tr("Modified"), modified);
    }
    if (!top) {
      addWhere(specOf(index.parent()));
    }
    if (it->isFolder) {
      addSize(index);
      showContents(it);
    } else if (!top) {
      addChecksum();
    }
    return;
  }

  // several
  int folders = 0;
  qint64 bytes = 0;
  for (const QModelIndex &i : std::as_const(sel)) {
    const Item *it = mModel->item(i);
    if (!it) {
      continue;
    }
    if (it->isFolder) {
      ++folders;
    } else {
      bytes += qint64(it->size);
    }
  }
  const int files = int(sel.size()) - folders;
  setIcon(Theme::icon("copy", Theme::color("accentBtn")));
  mName->setText(tr("%n item(s) selected", nullptr, int(sel.size())));
  mName->setToolTip(QString());
  QStringList parts;
  if (files) {
    parts << tr("%n file(s)", nullptr, files);
  }
  if (folders) {
    parts << tr("%n folder(s)", nullptr, folders);
  }
  mKind->setText(parts.join(", "));
  if (files) {
    addRow(folders ? tr("Files") : tr("Total"), niceSize(bytes));
  }
  mInfo->setVisible(files > 0);
  mDownload->setText(tr("Download all"));
  showActions({mDownload});
}

void DetailsPane::paintStorage() {
  const auto found = storageCache().constFind(mRemote);
  if (!mStorageWanted || found == storageCache().constEnd()) {
    return;
  }
  const Storage &s = *found;
  if (!s.known || s.total <= 0) {
    mStorage->hide();
    return;
  }
  const qint64 used = s.used >= 0 ? s.used : (s.free >= 0 ? s.total - s.free : -1);
  if (used < 0) {
    mStorage->hide();
    return;
  }
  const double ratio =
      qBound(0.0, double(used) / double(s.total), 1.0);
  mStorageBar->setValue(int(ratio * 1000.0));
  mStorageBar->setProperty("full", ratio >= 0.9);
  mStorageBar->style()->unpolish(mStorageBar);
  mStorageBar->style()->polish(mStorageBar);
  mStorageShare->setText(tr("%1% used").arg(qRound(ratio * 100)));
  mStorageText->setText(s.free >= 0 ? tr("%1 free of %2").arg(niceSize(s.free), niceSize(s.total))
                                    : tr("%1 of %2 used").arg(niceSize(used), niceSize(s.total)));
  mStorage->show();
}

void DetailsPane::showStorage() {
  // The last known figures show at once, so the bar never blinks away while
  // a newer one is asked for. The request is not tied to the selection: it
  // keeps running when the pane changes, and fills the cache for next time.
  mStorageWanted = true;
  paintStorage();
  const auto found = storageCache().constFind(mRemote);
  if ((found != storageCache().constEnd() &&
       found->at.secsTo(QDateTime::currentDateTimeUtc()) < 300) ||
      mStorageJob) {
    return;
  }
  auto *p = new QProcess(this);
  mStorageJob = p;
  UseRclonePassword(p);
  const QString remote = mRemote;
  auto finish = [this, p, remote](bool ok) {
    mStorageJob = nullptr;
    p->deleteLater();
    Storage s;
    s.at = QDateTime::currentDateTimeUtc();
    const QJsonObject o = QJsonDocument::fromJson(ok ? p->readAllStandardOutput() : QByteArray()).object();
    auto num = [&o](const char *k) {
      const QJsonValue v = o.value(k);
      return v.isDouble() && v.toDouble() >= 0 ? qint64(v.toDouble()) : qint64(-1);
    };
    if (ok) {
      s.total = num("total");
      s.used = num("used");
      s.free = num("free");
      s.known = s.total > 0;
    }
    storageCache().insert(remote, s);
    paintStorage();
  };
  connect(p, &QProcess::finished, this, [finish](int code, QProcess::ExitStatus st) {
    finish(code == 0 && st == QProcess::NormalExit);
  });
  connect(p, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      finish(false);
    }
  });
  p->setStandardErrorFile(QProcess::nullDevice());
  p->start(GetRclone(), GetRcloneConf() + GetDriveSharedWithMe() + QStringList{"about", "--json", remote + ":"},
           QIODevice::ReadOnly);
}
