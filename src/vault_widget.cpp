#include "vault_widget.h"
#include "elided_label.h"
#include "theme.h"
#include "utils.h"

namespace {
// "drive V:" or the folder
QString placeText(const QString &mountPoint) {
#ifdef Q_OS_WIN
  return VaultWidget::tr("drive %1").arg(mountPoint);
#elif defined(Q_OS_MACOS)
  return VaultWidget::tr("drive %1").arg(QFileInfo(mountPoint).fileName());
#else
  const QString home = QDir::homePath() + "/";
  return mountPoint.startsWith(home) ? "~/" + mountPoint.mid(home.size()) : mountPoint;
#endif
}
} // namespace

VaultWidget::VaultWidget(VaultSession *session, QWidget *parent)
    : QWidget(parent), mSession(session) {
  mSession->setParent(this);
  setAttribute(Qt::WA_StyledBackground);
  const VaultSession::Request &r = mSession->request();

  auto *h = new QHBoxLayout(this);
  h->setContentsMargins(14, 12, 14, 12);
  h->setSpacing(12);
  mUnlocked = Theme::iconTile("unlock", 40);
  mLocked = Theme::iconTile("lock", 40);
  h->addWidget(mUnlocked);
  h->addWidget(mLocked);
  auto *text = new QVBoxLayout;
  text->setSpacing(2);
  auto *title = new ElidedLabel;
  title->setObjectName("DetailsHeading");
  title->setTextFormat(Qt::PlainText);
  title->setAutoToolTip(true);
  mTitle = title;
  auto *where = new ElidedLabel(r.place);
  where->setTextFormat(Qt::PlainText);
  where->setAutoToolTip(true);
  where->setProperty("secondary", true);
  text->addWidget(mTitle);
  mWhere = where;
  mError = new QLabel;
  mError->setTextFormat(Qt::PlainText);
  mError->setWordWrap(true);
  mError->hide();
  text->addWidget(mWhere);
  text->addWidget(mError);
  h->addLayout(text, 1);
  mUploads = new QLabel;
  h->addWidget(mUploads, 0, Qt::AlignVCenter);
  mOpen = new QPushButton(Theme::icon("open"), tr("Open"));
  mOpen->setToolTip(tr("Show the files in the file manager"));
  mLock = new QPushButton(Theme::icon("lock"), tr("Lock"));
  h->addWidget(mOpen);
  h->addWidget(mLock);

  connect(mOpen, &QPushButton::clicked, this, &VaultWidget::open);
  connect(mLock, &QPushButton::clicked, this, &VaultWidget::lock);
  connect(mSession, &VaultSession::stateChanged, this, &VaultWidget::refresh);
  connect(mSession, &VaultSession::uploadsChanged, this, [this]() {
    refresh();
    if (mLockWhenDone && mSession->state() == VaultSession::Open &&
        mSession->uploadsLeft() == 0) {
      mLockWhenDone = false;
      mSession->lock();
    }
  });
  connect(mSession, &VaultSession::inUse, this, [this]() {
    Theme::warn(this, tr("Lock vault"), tr("A program still uses the vault."),
                tr("Close the files and folders you opened from it, then lock it again."));
  });
  connect(mSession, &VaultSession::ended, this, [this](const QString &error) {
    Theme::withdrawQuestion(this);
    emit finished();
    if (error.isEmpty()) {
      emit closed();
      return;
    }
    // stays until it is closed, so the reason can be read
    mTitle->setText(tr("%1 is locked").arg(mSession->request().name));
    mWhere->hide();
    mError->setText(error);
    mError->show();
    mLock->setText(tr("Close"));
    mLock->setIcon(Theme::icon("close"));
    mLock->setEnabled(true);
    emit failed(error);
  });
  refresh();
}

int VaultWidget::uploadsLeft() const {
  return mSession->state() == VaultSession::Ended ? 0 : qMax(0, mSession->uploadsLeft());
}

void VaultWidget::open() {
  if (mSession->state() == VaultSession::Open) {
    QDesktopServices::openUrl(QUrl::fromLocalFile(mSession->openPath()));
  }
}

void VaultWidget::setTransfers(int running, int left) {
  mTransfers = running;
  if (left == 0 && mLockAfterTransfers) {
    mLockAfterTransfers = false;
    if (mSession->state() == VaultSession::Open) {
      mSession->lock(); // which waits until everything has been uploaded
    }
  }
  if (!isEnded()) {
    refresh();
  }
}

void VaultWidget::refresh() {
  const VaultSession::Request &r = mSession->request();
  const VaultSession::State state = mSession->state();
  const int left = mSession->uploadsLeft();
  const bool open = state == VaultSession::Open;
  mTitle->setText(open ? tr("%1 · %2").arg(r.name, placeText(r.mountPoint))
                  : state == VaultSession::Sending && left != 0
                      ? tr("%1 is locked").arg(r.name)
                      : tr("Locking %1…").arg(r.name));
  mUnlocked->setVisible(open);
  mLocked->setVisible(!open);
  QString text, look = "new";
  if (open && mTransfers > 0) {
    text = mLockAfterTransfers ? tr("Locks after the transfer") : tr("Copying files…");
    look = "warn";
  } else if (left > 0) {
    text = mLockWhenDone ? tr("Locks after %n upload(s)", nullptr, left)
                         : tr("Uploading %n file(s)", nullptr, left);
    look = "warn";
  } else if (open && r.readOnly) {
    text = tr("Read only");
  } else if (open && left == 0) {
    text = tr("Uploaded");
    look = "ok";
  }
  mUploads->setVisible(!text.isEmpty());
  mUploads->setText(text);
  if (mUploads->property("badge").toString() != look) {
    mUploads->setProperty("badge", look);
    mUploads->style()->unpolish(mUploads);
    mUploads->style()->polish(mUploads);
  }
  mOpen->setVisible(open);
  mLock->setEnabled(open || (state == VaultSession::Sending && left != 0));
  mLock->setText(state == VaultSession::Sending ? tr("Upload later")
                 : mLockWhenDone || mLockAfterTransfers ? tr("Keep unlocked")
                                                : tr("Lock"));
  emit stateChanged();
}

void VaultWidget::lock() {
  if (isEnded()) {
    emit closed();
    return;
  }
  if (mSession->state() == VaultSession::Sending) {
    // already locked: only the upload is still running
    if (Theme::confirm(this, tr("Upload later"), tr("Stop uploading for now?"),
                       tr("The files that are left stay encrypted on this computer and are "
                          "uploaded the next time you unlock this vault here. Until then, other "
                          "devices don't see them."),
                       tr("Upload later"), tr("Keep uploading"))) {
      mSession->finishLater();
    }
    return;
  }
  if (mLockWhenDone || mLockAfterTransfers) {
    mLockWhenDone = mLockAfterTransfers = false;
    refresh();
    return;
  }
  if (mTransfers > 0) {
    if (Theme::confirm(this, tr("Lock vault"), tr("Files are still being copied into it."),
                       tr("%1 locks by itself when that is done. To lock it now, cancel the transfer "
                          "first.").arg(ForMessage(mSession->request().name)),
                       tr("Lock when done"), tr("Keep it unlocked"))) {
      if (mTransfers > 0) {
        lockAfterTransfers();
        refresh();
      } else {
        mSession->lock(); // done while the question was open
      }
    }
    return;
  }
  // files copied a moment ago may not be counted yet
  mLock->setEnabled(false);
  mSession->countUploads(this, [this]() {
    refresh();
    if (mSession->state() == VaultSession::Open) {
      askToLock();
    }
  });
}

void VaultWidget::askToLock() {
  if (mSession->uploadsLeft() > 0) {
    askAboutUploads();
    return;
  }
#ifdef Q_OS_WIN // elsewhere the system says when a file is still open
  if (!Theme::confirm(this, tr("Lock vault"),
                      tr("Lock %1?").arg(ForMessage(mSession->request().name)),
                      tr("Save and close the files you opened from it first."), tr("Lock"),
                      tr("Keep it unlocked"))) {
    return;
  }
#endif
  mSession->lock();
}

void VaultWidget::askAboutUploads() {
  const VaultSession::Request &r = mSession->request();
  const int left = mSession->uploadsLeft();
  if (!Theme::confirm(
          this, tr("Lock vault"),
          left == 1 ? tr("1 file is still uploading") : tr("%1 files are still uploading").arg(left),
          tr("%1 locks by itself when everything has been uploaded.").arg(ForMessage(r.name)) +
              "\n\n" + tr("Save and close the files you opened from it."),
          tr("Lock when done"), tr("Keep it unlocked"))) {
    return;
  }
  if (mSession->state() != VaultSession::Open) {
    return;
  }
  if (mSession->uploadsLeft() == 0) { // finished while the question was open
    mSession->lock();
  } else {
    mLockWhenDone = true;
    refresh();
  }
}

// ---------------------------------------------------------------- banner ----

VaultBanner::VaultBanner(QWidget *parent) : QWidget(parent) {
  setObjectName("MirrorBanner"); // the same look
  setAttribute(Qt::WA_StyledBackground);
  auto *h = new QHBoxLayout(this);
  h->setContentsMargins(14, 10, 12, 10);
  h->setSpacing(12);
  mLocked = Theme::iconTile("lock", 38);
  mUnlocked = Theme::iconTile("unlock", 38);
  h->addWidget(mLocked);
  h->addWidget(mUnlocked);
  auto *v = new QVBoxLayout;
  v->setSpacing(1);
  mTitle = new QLabel;
  mTitle->setObjectName("DetailsHeading");
  mTitle->setTextFormat(Qt::PlainText);
  mText = new QLabel;
  mText->setTextFormat(Qt::PlainText);
  mText->setProperty("secondary", true);
  mText->setWordWrap(true);
  v->addWidget(mTitle);
  v->addWidget(mText);
  h->addLayout(v, 1);
  mUnlock = new QPushButton(Theme::icon("unlock", Theme::color("onAccent")), tr("Unlock vault…"));
  mUnlock->setProperty("accent", true);
  mOpen = new QPushButton(Theme::icon("open"), tr("Open"));
  h->addWidget(mUnlock);
  h->addWidget(mOpen);
  connect(mUnlock, &QPushButton::clicked, this, &VaultBanner::unlockClicked);
  connect(mOpen, &QPushButton::clicked, this, &VaultBanner::openClicked);
  hide();
}

void VaultBanner::show(Vault::Kind kind, const QString &openAt, bool canOpen) {
  if (kind == Vault::Kind::None) {
    hide();
    return;
  }
  const bool isOpen = !openAt.isEmpty();
  if (isOpen) {
    mTitle->setText(tr("This vault is unlocked"));
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    const QString where = tr("Use its files on %1.");
#else
    const QString where = tr("Use its files in %1.");
#endif
    mText->setText(where.arg(placeText(openAt)) + " " + tr("What you see below stays scrambled."));
  } else {
    mTitle->setText(tr("This folder is a Cryptomator vault"));
    mText->setText(
        kind == Vault::Kind::Old
            ? tr("It was made with an old version. Open it once in the Cryptomator app, which "
                 "can update it.")
        : canOpen ? tr("Its files are encrypted, so the names below are scrambled. Unlock it to "
                       "use them normally.")
                  : tr("Its files are encrypted. The Flatpak version can't open vaults; the "
                       "AppImage can."));
  }
  mUnlock->setVisible(!isOpen && canOpen && kind == Vault::Kind::Vault);
  mOpen->setVisible(isOpen);
  mLocked->setVisible(!isOpen);
  mUnlocked->setVisible(isOpen);
  QWidget::show();
}
