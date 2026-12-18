#include "details_pane.h"
#include "item_model.h"
#include "theme.h"
#include "thumbnails.h"
#include "utils.h"

namespace {
constexpr int kPaneWidth = 290;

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
} // namespace

DetailsPane::DetailsPane(const QString &remote, bool isLocal, ItemModel *model, QWidget *parent)
    : QFrame(parent), mModel(model), mRemote(remote), mIsLocal(isLocal) {
  setObjectName("DetailsPane");
  setFixedWidth(kPaneWidth);

  auto *scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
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

  mName = new QLabel;
  mName->setObjectName("DetailsName");
  mName->setTextFormat(Qt::PlainText); // file names are never markup
  mName->setWordWrap(true);
  mName->setTextInteractionFlags(Qt::TextSelectableByMouse);
  mName->setMinimumWidth(1); // long names wrap anywhere
  mName->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  v->addWidget(mName);

  mKind = new QLabel;
  mKind->setTextFormat(Qt::PlainText);
  mKind->setProperty("secondary", true);
  mKind->setWordWrap(true);
  v->addWidget(mKind);

  auto *buttons = new QHBoxLayout;
  buttons->setSpacing(4);
  auto make = [&](const QString &text, const char *icon) {
    auto *b = new QPushButton(Theme::icon(icon), text);
    b->setCursor(Qt::PointingHandCursor);
    buttons->addWidget(b);
    return b;
  };
  mOpen = make(tr("Open"), "open");
  mDownload = make(tr("Download"), "download");
  mNewTab = make(QString(), "new_tab");
  mNewTab->setToolTip(tr("Open in new tab"));
  mNewTab->setAccessibleName(tr("Open in new tab"));
  mLink = make(QString(), "link");
  mLink->setToolTip(tr("Copy public link"));
  mLink->setAccessibleName(tr("Copy public link"));
  buttons->addStretch(1);
  v->addLayout(buttons);
  connect(mOpen, &QPushButton::clicked, this, &DetailsPane::openRequested);
  connect(mNewTab, &QPushButton::clicked, this, &DetailsPane::newTabRequested);
  connect(mDownload, &QPushButton::clicked, this, &DetailsPane::downloadRequested);
  connect(mLink, &QPushButton::clicked, this, &DetailsPane::linkRequested);

  auto *line = new QFrame;
  line->setObjectName("DetailsDivider");
  line->setFixedHeight(1);
  v->addSpacing(4);
  v->addWidget(line);
  v->addSpacing(4);

  mRows = new QGridLayout;
  mRows->setHorizontalSpacing(12);
  mRows->setVerticalSpacing(8);
  mRows->setColumnStretch(1, 1);
  v->addLayout(mRows);

  mStorage = new QWidget;
  auto *sv = new QVBoxLayout(mStorage);
  sv->setContentsMargins(0, 12, 0, 0);
  sv->setSpacing(6);
  auto *st = new QLabel(tr("Storage"));
  st->setObjectName("DetailsHeading");
  sv->addWidget(st);
  mStorageBar = new QProgressBar;
  mStorageBar->setObjectName("StorageBar");
  mStorageBar->setTextVisible(false);
  mStorageBar->setFixedHeight(6);
  mStorageBar->setRange(0, 1000);
  sv->addWidget(mStorageBar);
  mStorageText = new QLabel;
  mStorageText->setProperty("secondary", true);
  mStorageText->setWordWrap(true);
  sv->addWidget(mStorageText);
  mStorage->hide();
  v->addWidget(mStorage);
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
  return mRemote + ":" + p;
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
  val->setTextFormat(Qt::PlainText);
  val->setWordWrap(true);
  val->setTextInteractionFlags(Qt::TextSelectableByMouse);
  // long paths without spaces must still wrap inside the pane
  val->setMinimumWidth(1);
  val->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  mRows->addWidget(k, r, 0);
  mRows->addWidget(val, r, 1);
  return val;
}

QLabel *DetailsPane::addLinkRow(const QString &key, const QString &button) {
  QLabel *l = addRow(key, QString());
  setLink(l, button);
  return l;
}

void DetailsPane::setLink(QLabel *l, const QString &text) {
  // a fixed word of ours (never a file name), shown as a link
  l->setTextFormat(Qt::RichText);
  l->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
  l->setCursor(Qt::PointingHandCursor);
  l->setText(QString("<a href=\"#\" style=\"color:%1; text-decoration:none;\">%2</a>")
                 .arg(Theme::color("accentText").name(), text.toHtmlEscaped()));
}

void DetailsPane::setNote(QLabel *l, const QString &text) {
  l->setTextFormat(Qt::PlainText);
  l->setTextInteractionFlags(Qt::TextSelectableByMouse);
  l->unsetCursor();
  l->setText(text);
}

void DetailsPane::setPreview(const QModelIndex &index) {
  const int dpr = qMax(1, qCeil(devicePixelRatioF()));
  const Item *it = mModel->item(index);
  QImage img;
  if (it && !it->isFolder && Thumbnails::canPreview(it->name)) {
    img = Thumbnails::instance()->get(mPreviewSpec, it->size, it->modified, true, true);
  }
  if (!img.isNull()) {
    QPixmap pm = QPixmap::fromImage(img.scaled(QSize(kPaneWidth - 40, 166) * dpr,
                                               Qt::KeepAspectRatio, Qt::SmoothTransformation));
    pm.setDevicePixelRatio(dpr);
    mPreview->setPixmap(pm);
    return;
  }
  const QIcon icon = it ? Theme::fileIcon(it->name, it->isFolder) : Theme::fileIcon(QString(), true);
  mPreview->setPixmap(icon.pixmap(QSize(96, 96)));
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
  QStringList shown{shared ? "shared" : "", sel.isEmpty() ? describe(folder) : QString()};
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
  mPreviewSpec.clear();
  mPreviewIndex = QPersistentModelIndex();

  mOpen->hide();
  mNewTab->hide();
  mDownload->setText(tr("Download"));
  mDownload->hide();
  mLink->hide();

  auto addSizeButton = [this](const QModelIndex &index) {
    // already worked out for the Size column (Show folder sizes)
    if (const Item *known = mModel->item(index);
        known && known->isFolder && known->sizeState == Item::SizeKnown) {
      addRow(tr("Size"), niceSize(qint64(known->size)));
      return;
    }
    QLabel *b = addLinkRow(tr("Size"), tr("Work it out"));
    const QString spec = specOf(index);
    connect(b, &QLabel::linkActivated, this, [this, b, spec]() {
      setNote(b, tr("Counting…"));
      runRclone({"size", "--json", spec}, [b](bool ok, const QByteArray &out) {
        const QJsonObject o = QJsonDocument::fromJson(out).object();
        if (!ok || !o.value("bytes").isDouble()) {
          setNote(b, tr("Couldn't count"));
          return;
        }
        setNote(b, tr("%1 · %n file(s)", nullptr, o.value("count").toInt())
                       .arg(niceSize(qint64(o.value("bytes").toDouble()))));
      });
    });
  };

  if (sel.isEmpty()) {
    // the folder you are in
    const bool top = !folder.isValid() || mModel->isTopLevel(folder);
    const Item *it = folder.isValid() ? mModel->item(folder) : nullptr;
    if (!folder.isValid()) {
      mPreview->setPixmap(Theme::icon("f_drive").pixmap(QSize(96, 96)));
      mName->setText(tr("This PC"));
      mKind->setText(tr("Drives on this computer"));
      return;
    }
    mPreview->setPixmap((top ? Theme::icon(mIsLocal ? "f_drive" : "t_cloud",
                                           Theme::color("accentBtn"))
                             : Theme::fileIcon(QString(), true))
                            .pixmap(QSize(96, 96)));
    mName->setText(top && !mIsLocal ? mRemote : (it ? it->name : QString()));
    if (top && !mIsLocal) {
      mKind->setText(shared ? tr("Files shared with me") : tr("Remote"));
    } else {
      mKind->setText(tr("Folder"));
    }
    if (it && it->state == Item::Ready) {
      int folders = 0;
      for (const Item *c : it->childs) {
        if (c->state != Item::Special && c->isFolder) {
          ++folders;
        }
      }
      const int all = int(it->childs.size());
      addRow(tr("Contains"), tr("%n item(s)", nullptr, all) +
                                 (folders ? tr(", %n folder(s)", nullptr, folders) : QString()));
    }
    addRow(tr("Where"), specOf(folder));
    addSizeButton(folder);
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
    mName->setText(it->name);
    mKind->setText(index.siblingAtColumn(3).data().toString());
    mPreviewSpec = specOf(index);
    mPreviewIndex = index;
    setPreview(index);
    if (it->isFolder) {
      mOpen->show();
      mNewTab->show();
      mDownload->show();
    } else {
      mOpen->show();
      mDownload->show();
      mLink->setVisible(!mIsLocal && !shared);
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
      addRow(tr("Where"), specOf(index.parent()));
    }
    if (it->isFolder) {
      addSizeButton(index);
    } else if (!top) {
      QLabel *b = addLinkRow(tr("Checksum"), tr("Show"));
      const QString spec = mPreviewSpec;
      connect(b, &QLabel::linkActivated, this, [this, b, spec]() {
        setNote(b, tr("Working it out…"));
        runRclone({"lsjson", "--hash", "--stat", spec}, [this, b](bool ok, const QByteArray &out) {
          const QJsonObject h = QJsonDocument::fromJson(out).object().value("Hashes").toObject();
          // only hex or base64: never markup or anything long
          static const QRegularExpression safe("^[A-Za-z0-9+/=]{4,128}$");
          for (const char *k : {"md5", "sha1", "sha256", "quickxor", "dropbox", "whirlpool", "crc32"}) {
            const QString v = h.value(k).toString();
            if (ok && safe.match(v).hasMatch()) {
              setNote(b, QString::fromLatin1(k).toUpper());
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
          setNote(b, tr("Not available"));
        });
      });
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
  mPreview->setPixmap(Theme::icon("copy", Theme::color("accentBtn")).pixmap(QSize(96, 96)));
  mName->setText(tr("%n item(s) selected", nullptr, int(sel.size())));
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
  mDownload->setText(tr("Download all"));
  mDownload->show();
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
  mStorageText->setText(tr("%1 of %2 used").arg(niceSize(used), niceSize(s.total)) +
                        (s.free >= 0 ? "\n" + tr("%1 free").arg(niceSize(s.free)) : QString()));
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
