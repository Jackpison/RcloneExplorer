#include "vault_dialogs.h"
#include "elided_label.h"
#include "theme.h"
#include "utils.h"
#include "vault_setup.h"
#include "vault_tool.h"

namespace {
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
} // namespace

VaultSession::Request VaultRequest(const QString &remote, const QString &type,
                                   const QString &path) {
  VaultSession::Request r;
  r.remote = remote + ":" + path;
  const QStringList parts = path.split('/', Qt::SkipEmptyParts);
  r.name = parts.isEmpty() ? remote : parts.last();
  r.place = (QStringList{remote} + parts).join(QStringLiteral(" › "));
  if (type == QLatin1String("local") && QDir::isAbsolutePath(path)) {
    r.localFolder = path;
  }
  r.driveShared = GetSettings()->value("Settings/driveShared").toBool();
  return r;
}

#ifdef Q_OS_WIN
namespace {
QStringList freeDrives(const QStringList &used) {
  QStringList out;
  const DWORD taken = GetLogicalDrives(); // asks no drive, so a sleeping one can't hold this up
  for (char c = 'D'; c <= 'Z'; ++c) {
    const QString drive = QString("%1:").arg(QChar(c));
    if (!(taken & (1u << (c - 'A'))) && !used.contains(drive)) {
      out << drive;
    }
  }
  return out;
}
} // namespace

QString DefaultVaultPlace(const QString &, const QStringList &used) {
  const QStringList drives = freeDrives(used);
  const QString last = GetSettings()->value("Vault/drive", "V:").toString();
  return drives.contains(last) || drives.isEmpty() ? last : drives.last();
}
#elif defined(Q_OS_MACOS)
QString DefaultVaultPlace(const QString &, const QStringList &) {
  return {}; // macOS shows it as a drive named like the vault
}
#else
// ~/Vaults/<name>, made when needed and removed when it is locked
QString DefaultVaultPlace(const QString &name, const QStringList &used) {
  const QString base = QDir::home().filePath("Vaults/" + Vault::volumeName(name));
  QString folder = base;
  for (int n = 2; used.contains(folder); ++n) {
    folder = base + QString(" %1").arg(n);
  }
  return folder;
}
#endif

bool ConfirmUploadBesideVault(QWidget *parent) {
  return Theme::confirm(
      parent, QObject::tr("Upload"),
      QObject::tr("Upload into the vault's folder without encryption?"),
      VaultTool::isSupported()
          ? QObject::tr("Files uploaded here are not encrypted and don't appear in the vault. To add "
                        "files to the vault, choose it under Store as.")
          : QObject::tr("Files uploaded here are not encrypted and don't appear in the vault."),
      QObject::tr("Upload anyway"), QObject::tr("Cancel"), QMessageBox::Warning);
}

bool ShowsVaultFiles() { return GetSettings()->value("Vault/showFiles", false).toBool(); }

QCheckBox *NewShowFilesBox() {
#ifdef Q_OS_WIN
  auto *box = new QCheckBox(UnlockVaultDialog::tr("Open it in File Explorer"));
#elif defined(Q_OS_MACOS)
  auto *box = new QCheckBox(UnlockVaultDialog::tr("Open it in Finder"));
#else
  auto *box = new QCheckBox(UnlockVaultDialog::tr("Open it in the file manager"));
#endif
  box->setToolTip(UnlockVaultDialog::tr("You can always do that later with Open."));
  box->setChecked(ShowsVaultFiles());
  QObject::connect(box, &QCheckBox::toggled, box,
                   [](bool on) { GetSettings()->setValue("Vault/showFiles", on); });
  return box;
}

// ------------------------------------------------------- Get Cryptomator ----

VaultSetupDialog::VaultSetupDialog(QWidget *parent) : QDialog(parent) {
  setWindowTitle(tr("Get Cryptomator"));
  setMinimumWidth(600);
  auto *v = new QVBoxLayout(this);
  v->setSpacing(12);
  v->addWidget(plainLabel(tr("Rclone Explorer opens vaults with Cryptomator's own tool. "
                             "You need to set this up only once.")));
  mSetup = new VaultSetup;
  v->addWidget(mSetup);
  auto *buttons = new QHBoxLayout;
  auto *cancel = new QPushButton(tr("Cancel"));
  cancel->setAutoDefault(false);
  mContinue = new QPushButton(tr("Continue"));
  mContinue->setProperty("accent", true);
  mContinue->setDefault(true);
  buttons->addStretch(1);
  buttons->addWidget(cancel);
  buttons->addWidget(mContinue);
  v->addLayout(buttons);
  connect(cancel, &QPushButton::clicked, this, &VaultSetupDialog::reject);
  connect(mContinue, &QPushButton::clicked, this, &VaultSetupDialog::accept);
  connect(mSetup, &VaultSetup::changed, this, &VaultSetupDialog::refresh);
  refresh();
}

void VaultSetupDialog::refresh() {
  mContinue->setEnabled(mSetup->isReady());
  FitDialogHeight(this);
}

void VaultSetupDialog::changeEvent(QEvent *e) {
  QDialog::changeEvent(e);
  if (e->type() == QEvent::ActivationChange && isActiveWindow() && mSetup) {
    mSetup->refresh(); // back from installing WinFsp
  }
}

void VaultSetupDialog::reject() {
  mSetup->cancel();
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
  for (const QString &drive : freeDrives(mUsed)) {
    mDrive->addItem(Theme::icon("mount"), tr("Drive %1").arg(drive), drive);
  }
  mDrive->setCurrentIndex(mDrive->findData(DefaultVaultPlace(request.name, mUsed)));
  form->addRow(tr("Open as"), mDrive);
#elif !defined(Q_OS_MACOS)
  mFolder = new QLineEdit(DefaultVaultPlace(request.name, mUsed));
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
  form->addRow(QString(), NewShowFilesBox());
  v->addLayout(form);

  v->addWidget(plainLabel(tr("The password goes straight to Cryptomator and is not saved."),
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
            FitDialogHeight(this);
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
  if (!mFolder) {
    return {}; // the system chooses
  }
  QString folder = mFolder->text().trimmed();
  if (folder == QLatin1String("~") || folder.startsWith(QLatin1String("~/"))) {
    folder.replace(0, 1, QDir::homePath());
  }
  return QDir::isAbsolutePath(folder) ? QDir::cleanPath(folder) : QString();
}

void UnlockVaultDialog::refresh() {
  const bool busy = mSession && mSession->state() != VaultSession::Idle;
  mUnlock->setEnabled(!busy && !mPassword->text().isEmpty() &&
                      (Vault::kOnMac || !chosenPlace().isEmpty()));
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
  FitDialogHeight(this);
}

void UnlockVaultDialog::unlock() {
  if (!mUnlock->isEnabled()) {
    return;
  }
  mProblem->hide();
  if (mUsed.contains(chosenPlace())) {
    mProblem->setText(tr("Another vault is open there. Choose a different place."));
    mProblem->show();
    FitDialogHeight(this);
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
