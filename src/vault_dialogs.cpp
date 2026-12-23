#include "vault_dialogs.h"
#include "elided_label.h"
#include "theme.h"
#include "utils.h"
#include "vault_tool.h"

namespace {
const char *kUnderstood = "Vault/understood";

// Whether the system can show a vault as a drive or folder at all.
bool drivesWork() {
#ifdef Q_OS_WIN
  return WinFspInstalled();
#else
  return !QStandardPaths::findExecutable("fusermount3").isEmpty();
#endif
}

// Grows the window when a line appeared, instead of squeezing the others.
void fitHeight(QDialog *d) {
  d->layout()->activate();
  const int need = d->layout()->hasHeightForWidth() ? d->layout()->heightForWidth(d->width())
                                                    : d->layout()->sizeHint().height();
  if (d->height() < need) {
    d->resize(d->width(), need);
  }
}

QLabel *plainLabel(const QString &text, bool secondary = false) {
  auto *l = new QLabel(text);
  l->setTextFormat(Qt::PlainText);
  l->setWordWrap(true);
  if (secondary) {
    l->setProperty("secondary", true);
  }
  return l;
}

QLabel *title(const QString &text) {
  auto *l = plainLabel(text);
  l->setObjectName("DetailsName");
  return l;
}

// One line of the setup window: an icon, what it is, and its state or button.
QFrame *row(const QString &icon, const QString &name, QLabel *text, QHBoxLayout **right) {
  auto *card = new QFrame;
  card->setObjectName("SettingsCard");
  auto *h = new QHBoxLayout(card);
  h->setContentsMargins(14, 12, 14, 12);
  h->setSpacing(12);
  h->addWidget(Theme::iconTile(icon, 38), 0, Qt::AlignTop);
  auto *v = new QVBoxLayout;
  v->setSpacing(2);
  auto *n = plainLabel(name);
  n->setObjectName("DetailsHeading");
  v->addWidget(n);
  v->addWidget(text);
  h->addLayout(v, 1);
  *right = new QHBoxLayout;
  h->addLayout(*right);
  return card;
}

QLabel *readyBadge() {
  auto *l = new QLabel(VaultSetupDialog::tr("✓ Ready"));
  l->setProperty("badge", "ok");
  return l;
}
} // namespace

// ------------------------------------------------------- Get Cryptomator ----

bool VaultSetupDialog::isNeeded() {
  return VaultTool::program().isEmpty() || !drivesWork() ||
         !GetSettings()->value(kUnderstood).toBool();
}

VaultSetupDialog::VaultSetupDialog(QWidget *parent)
    : QDialog(parent), mTool(new VaultTool(this)) {
  setWindowTitle(tr("Get Cryptomator"));
  setMinimumWidth(600);
  auto *v = new QVBoxLayout(this);
  v->setSpacing(12);
  v->addWidget(plainLabel(tr("Rclone Explorer opens vaults with Cryptomator's own tool. "
                             "You need to set this up only once.")));

  QHBoxLayout *right = nullptr;
  mToolText = plainLabel(QString(), true);
  v->addWidget(row("lock", tr("Cryptomator command-line tool"), mToolText, &right));
  mToolReady = readyBadge();
  mDownload = new QPushButton(Theme::icon("download"), tr("Download"));
  mDownload->setAutoDefault(false);
  right->addWidget(mToolReady);
  right->addWidget(mDownload);

  mBar = new QProgressBar;
  mBar->setTextVisible(false);
  mBar->hide();
  v->addWidget(mBar);

#ifdef Q_OS_WIN
  const QString driveName = QStringLiteral("WinFsp");
  const QString driveText = tr("Shows clouds and vaults as drives. Also used by Mount.");
#else
  const QString driveName = QStringLiteral("FUSE 3");
  const QString driveText = tr("Shows clouds and vaults as folders. Install the package fuse3 "
                               "with your system's software manager.");
#endif
  QFrame *drive = row("mount", driveName, plainLabel(driveText, true), &right);
  mDriveReady = readyBadge();
  mGetDrive = new QPushButton(Theme::icon("open"), tr("Get WinFsp"));
  right->addWidget(mDriveReady);
  right->addWidget(mGetDrive);
  v->addWidget(drive);
#ifndef Q_OS_WIN
  drive->setVisible(!drivesWork()); // nearly every Linux system has it
#endif

  auto *note = new QLabel(
      tr("<b>Keep your password and recovery key safe</b><br>Cryptomator encrypts your files. "
         "Rclone Explorer never saves your password. If you lose both the password and the "
         "recovery key, nobody can get your files back, including us. Keep another copy of "
         "important files."));
  note->setObjectName("SettingsNote");
  note->setTextFormat(Qt::RichText); // our own text only
  note->setWordWrap(true);
  v->addWidget(note);
  mUnderstood = new QCheckBox(tr("I understand"));
  mUnderstood->setChecked(GetSettings()->value(kUnderstood).toBool());
  v->addWidget(mUnderstood);

  mProblem = new QLabel;
  Theme::showOutsideText(mProblem);
  Theme::setStatus(mProblem, "error");
  mProblem->hide();
  v->addWidget(mProblem);

  auto *buttons = new QHBoxLayout;
  auto *have = new QPushButton(tr("I already have it: choose the program…"));
  have->setObjectName("HomeLink");
  have->setCursor(Qt::PointingHandCursor);
  auto *cancel = new QPushButton(tr("Cancel"));
  cancel->setAutoDefault(false);
  mContinue = new QPushButton(tr("Continue"));
  mContinue->setProperty("accent", true);
  mContinue->setDefault(true);
  buttons->addWidget(have);
  buttons->addStretch(1);
  buttons->addWidget(cancel);
  buttons->addWidget(mContinue);
  v->addLayout(buttons);

  connect(mDownload, &QPushButton::clicked, this, [this]() {
    if (mTool->isBusy()) {
      mTool->cancel();
    } else {
      mProblem->hide();
      mTool->install();
    }
    refresh();
  });
  connect(mGetDrive, &QPushButton::clicked, this,
          []() { QDesktopServices::openUrl(QUrl(WinFspUrl)); });
  connect(have, &QPushButton::clicked, this, &VaultSetupDialog::chooseProgram);
  connect(cancel, &QPushButton::clicked, this, &VaultSetupDialog::reject);
  connect(mContinue, &QPushButton::clicked, this, &VaultSetupDialog::accept);
  connect(mUnderstood, &QCheckBox::toggled, this, &VaultSetupDialog::refresh);
  connect(mTool, &VaultTool::status, this, [this](const QString &text) {
    mToolText->setText(text);
    mBar->setRange(0, 0);
  });
  connect(mTool, &VaultTool::progress, this, [this](qint64 got, qint64 total) {
    mBar->setRange(0, 1000);
    mBar->setValue(total > 0 ? int(got * 1000 / total) : 0);
    mToolText->setText(tr("Downloading… %1 of %2").arg(NiceSize(got), NiceSize(total)));
  });
  connect(mTool, &VaultTool::installed, this, &VaultSetupDialog::refresh);
  connect(mTool, &VaultTool::failed, this, [this](const QString &error) {
    mProblem->setText(error);
    mProblem->show();
    fitHeight(this);
    refresh();
  });
  refresh();
}

void VaultSetupDialog::refresh() {
  const bool have = !VaultTool::program().isEmpty();
  const bool busy = mTool->isBusy();
  mToolReady->setVisible(have && !busy);
  mDownload->setVisible(busy || (!have && VaultTool::canDownload()));
  mDownload->setText(busy ? tr("Stop") : tr("Download"));
  mDownload->setIcon(Theme::icon(busy ? "stop" : "download"));
  mBar->setVisible(busy);
  if (!busy) {
    mToolText->setText(
        have ? tr("Made by the Cryptomator team.")
        : VaultTool::canDownload()
            ? tr("Official download from GitHub, %1. Checked before it is used.")
                  .arg(NiceSize(VaultTool::downloadSize()))
            : tr("There is no download for this kind of computer."));
  }
  const bool drives = drivesWork();
  mDriveReady->setVisible(drives);
#ifdef Q_OS_WIN
  mGetDrive->setVisible(!drives);
#else
  mGetDrive->hide();
#endif
  mContinue->setEnabled(have && !busy && drives && mUnderstood->isChecked());
  fitHeight(this);
}

void VaultSetupDialog::changeEvent(QEvent *e) {
  QDialog::changeEvent(e);
  if (e->type() == QEvent::ActivationChange && isActiveWindow() && mContinue) {
    refresh(); // back from installing WinFsp
  }
}

void VaultSetupDialog::chooseProgram() {
#ifdef Q_OS_WIN
  const QString filter = tr("Cryptomator tool (cryptomator-cli.exe)");
#else
  const QString filter = tr("Cryptomator tool (cryptomator-cli)");
#endif
  const QString file =
      QFileDialog::getOpenFileName(this, tr("Choose cryptomator-cli"), QString(), filter);
  if (file.isEmpty()) {
    return;
  }
  // the desktop app has a similar name, and would open its own window instead
  if (QFileInfo(file).completeBaseName().compare(QLatin1String("cryptomator-cli"),
                                                 Qt::CaseInsensitive) != 0 ||
      !QFileInfo(file).isExecutable()) {
    mProblem->setText(tr("Choose the command-line tool, cryptomator-cli. The Cryptomator app "
                         "itself can't be used here."));
    mProblem->show();
    fitHeight(this);
    return;
  }
  mProblem->hide();
  mTool->cancel();
  VaultTool::choose(file);
  refresh();
}

void VaultSetupDialog::accept() {
  if (!mContinue->isEnabled()) {
    return;
  }
  GetSettings()->setValue(kUnderstood, true);
  QDialog::accept();
}

void VaultSetupDialog::reject() {
  mTool->cancel();
  QDialog::reject();
}

// ---------------------------------------------------------- Unlock vault ----

UnlockVaultDialog::UnlockVaultDialog(const VaultSession::Request &request,
                                     const QStringList &usedPlaces, QWidget *parent)
    : QDialog(parent), mUsed(usedPlaces) {
  setWindowTitle(tr("Unlock vault"));
  setMinimumWidth(520);
  auto *v = new QVBoxLayout(this);
  v->setSpacing(12);

  auto *head = new QHBoxLayout;
  head->setSpacing(12);
  head->addWidget(Theme::iconTile("lock", 40));
  auto *names = new QVBoxLayout;
  names->setSpacing(1);
  auto *name = title(QString());
  Theme::showName(name, request.name, 420, 2);
  names->addWidget(name);
  auto *place = new ElidedLabel(request.place);
  place->setTextFormat(Qt::PlainText);
  place->setAutoToolTip(true);
  place->setProperty("secondary", true);
  names->addWidget(place);
  head->addLayout(names, 1);
  v->addLayout(head);

  auto *form = new QFormLayout;
  form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  mPassword = new QLineEdit;
  mPassword->setEchoMode(QLineEdit::Password);
  QAction *eye = mPassword->addAction(Theme::icon("eye"), QLineEdit::TrailingPosition);
  eye->setCheckable(true);
  eye->setToolTip(tr("Show the password"));
  connect(eye, &QAction::toggled, this, [this](bool on) {
    mPassword->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
  });
  form->addRow(tr("Password"), mPassword);

#ifdef Q_OS_WIN
  mDrive = new QComboBox;
  const DWORD taken = GetLogicalDrives(); // asks no drive, so a sleeping one can't hold this up
  for (char c = 'D'; c <= 'Z'; ++c) {
    const QString drive = QString("%1:").arg(QChar(c));
    if (!(taken & (1u << (c - 'A'))) && !mUsed.contains(drive)) {
      mDrive->addItem(Theme::icon("mount"), tr("Drive %1").arg(drive), drive);
    }
  }
  int at = mDrive->findData(GetSettings()->value("Vault/drive", "V:"));
  if (at < 0) {
    at = mDrive->count() - 1;
  }
  mDrive->setCurrentIndex(at);
  form->addRow(tr("Open as"), mDrive);
#else
  // ~/Vaults/<name>, made when needed and removed when it is locked
  const QString base = QDir::home().filePath("Vaults/" + Vault::volumeName(request.name));
  QString folder = base;
  for (int n = 2; mUsed.contains(folder); ++n) {
    folder = base + QString(" %1").arg(n);
  }
  mFolder = new QLineEdit(folder);
  mBrowse = new QToolButton;
  mBrowse->setText(tr("Browse…"));
  connect(mBrowse, &QToolButton::clicked, this, [this]() {
    const QString dir =
        QFileDialog::getExistingDirectory(this, tr("An empty folder"), QDir::homePath());
    if (!dir.isEmpty()) {
      mFolder->setText(dir);
    }
  });
  auto *line = new QHBoxLayout;
  line->addWidget(mFolder, 1);
  line->addWidget(mBrowse);
  form->addRow(tr("Open in"), line);
#endif
  mReadOnly = new QCheckBox(tr("Read only"));
  mReadOnly->setToolTip(tr("Look at the files without being able to change them."));
  if (request.driveShared) {
    mReadOnly->setChecked(true);
    mReadOnly->setEnabled(false);
  }
  form->addRow(QString(), mReadOnly);
  v->addLayout(form);

  v->addWidget(plainLabel(tr("The password goes straight to Cryptomator and is not saved. New "
                             "vaults are made in the Cryptomator app."),
                          true));
  mProblem = new QLabel;
  Theme::showOutsideText(mProblem);
  Theme::setStatus(mProblem, "error");
  mProblem->hide();
  v->addWidget(mProblem);
  mWorking = plainLabel(QString(), true);
  mWorking->hide();
  v->addWidget(mWorking);
  mBar = new QProgressBar;
  mBar->setRange(0, 0);
  mBar->setTextVisible(false);
  mBar->hide();
  v->addWidget(mBar);

  auto *buttons = new QHBoxLayout;
  auto *cancel = new QPushButton(tr("Cancel"));
  cancel->setAutoDefault(false);
  mUnlock = new QPushButton(tr("Unlock"));
  mUnlock->setProperty("accent", true);
  mUnlock->setDefault(true);
  buttons->addStretch(1);
  buttons->addWidget(cancel);
  buttons->addWidget(mUnlock);
  v->addLayout(buttons);
  connect(cancel, &QPushButton::clicked, this, &UnlockVaultDialog::reject);
  connect(mUnlock, &QPushButton::clicked, this, &UnlockVaultDialog::unlock);
  connect(mPassword, &QLineEdit::textChanged, this, &UnlockVaultDialog::refresh);
  if (mFolder) {
    connect(mFolder, &QLineEdit::textChanged, this, &UnlockVaultDialog::refresh);
  }

  mSession = new VaultSession(request, VaultTool::program(), this);
  connect(mSession, &VaultSession::opened, this, [this]() {
    mPassword->clear();
    if (mDrive) {
      GetSettings()->setValue("Vault/drive", mDrive->currentData());
    }
    accept();
  });
  connect(mSession, &VaultSession::stateChanged, this, [this]() {
    mWorking->setText(mSession->state() == VaultSession::Connecting ? tr("Connecting…")
                                                                    : tr("Unlocking…"));
  });
  connect(mSession, &VaultSession::refused, this,
          [this](Vault::Problem problem, const QString &text) {
            setBusy(false);
            mProblem->setText(text);
            mProblem->show();
            fitHeight(this);
            if (problem == Vault::Problem::WrongPassword) {
              mPassword->selectAll();
              mPassword->setFocus();
            }
          });
  refresh();
  mPassword->setFocus();
}

QString UnlockVaultDialog::chosenPlace() const {
  if (mDrive) {
    return mDrive->currentData().toString();
  }
  QString folder = mFolder->text().trimmed();
  if (folder == QLatin1String("~") || folder.startsWith(QLatin1String("~/"))) {
    folder.replace(0, 1, QDir::homePath());
  }
  return QDir::isAbsolutePath(folder) ? QDir::cleanPath(folder) : QString();
}

void UnlockVaultDialog::refresh() {
  const bool busy = mSession && mSession->state() != VaultSession::Idle;
  mUnlock->setEnabled(!busy && !mPassword->text().isEmpty() && !chosenPlace().isEmpty());
}

void UnlockVaultDialog::setBusy(bool on) {
  for (QWidget *w : std::initializer_list<QWidget *>{mPassword, mDrive, mFolder, mBrowse}) {
    if (w) {
      w->setEnabled(!on);
    }
  }
  mReadOnly->setEnabled(!on && !mSession->request().driveShared);
  mWorking->setVisible(on);
  mBar->setVisible(on);
  refresh();
  fitHeight(this);
}

void UnlockVaultDialog::unlock() {
  if (!mUnlock->isEnabled()) {
    return;
  }
  mProblem->hide();
  if (mUsed.contains(chosenPlace())) {
    mProblem->setText(tr("Another vault is open there. Choose a different place."));
    mProblem->show();
    fitHeight(this);
    return;
  }
  mSession->setMountPoint(chosenPlace(), mReadOnly->isChecked());
  mSession->unlock(mPassword->text());
  if (mSession->state() != VaultSession::Idle) {
    setBusy(true);
  }
}

VaultSession *UnlockVaultDialog::takeSession() {
  VaultSession *s = mSession;
  mSession = nullptr;
  if (s) {
    s->disconnect(this);
    s->setParent(nullptr);
  }
  return s;
}

void UnlockVaultDialog::reject() {
  hide(); // stopping can take a moment
  delete mSession;
  mSession = nullptr;
  QDialog::reject();
}
