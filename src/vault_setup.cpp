#include "vault_setup.h"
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

QLabel *plainLabel(const QString &text, const char *name = nullptr) {
  auto *l = new QLabel(text);
  l->setTextFormat(Qt::PlainText);
  l->setWordWrap(true);
  if (name) {
    l->setObjectName(name);
  } else {
    l->setProperty("secondary", true);
  }
  return l;
}

// One step: its number, what it is, and its state or button.
QFrame *stepCard(QLabel *number, const QString &name, QLabel *text, QHBoxLayout **right) {
  auto *card = new QFrame;
  card->setObjectName("SettingsCard");
  auto *h = new QHBoxLayout(card);
  h->setContentsMargins(14, 12, 14, 12);
  h->setSpacing(12);
  h->addWidget(number);
  auto *v = new QVBoxLayout;
  v->setSpacing(2);
  v->addWidget(plainLabel(name, "DetailsHeading"));
  v->addWidget(text);
  h->addLayout(v, 1);
  *right = new QHBoxLayout;
  (*right)->setSpacing(8);
  h->addLayout(*right);
  return card;
}

QLabel *readyBadge() {
  auto *l = new QLabel(VaultSetup::tr("Ready"));
  l->setProperty("badge", "ok");
  return l;
}
} // namespace

QLabel *VaultSetup::stepNumber(int number) {
  auto *l = new QLabel(QString::number(number));
  l->setObjectName("VaultStep");
  l->setProperty("number", number);
  l->setAlignment(Qt::AlignCenter);
  l->setFixedSize(28, 28);
  return l;
}

void VaultSetup::setStepDone(QLabel *step, bool done) {
  step->setText(done ? QStringLiteral("✓") : step->property("number").toString());
  if (step->property("done").toBool() != done) {
    step->setProperty("done", done);
    step->style()->unpolish(step);
    step->style()->polish(step);
  }
}

bool VaultSetup::isNeeded() {
  return VaultTool::program().isEmpty() || !drivesWork() ||
         !GetSettings()->value(kUnderstood).toBool();
}

bool VaultSetup::isReady() const { return !mTool->isBusy() && !isNeeded(); }

bool VaultSetup::isDownloading() const { return mTool->isBusy(); }

void VaultSetup::cancel() { mTool->cancel(); }

VaultSetup::VaultSetup(QWidget *parent) : QWidget(parent), mTool(new VaultTool(this)) {
  auto *v = new QVBoxLayout(this);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(12);

  QHBoxLayout *right = nullptr;
  mToolStep = stepNumber(++mSteps);
  mToolText = plainLabel(QString());
  v->addWidget(stepCard(mToolStep, tr("Get Cryptomator's tool"), mToolText, &right));
  mHave = new QPushButton(tr("I already have it…"));
  mHave->setToolTip(tr("Choose the program cryptomator-cli on this computer"));
  mHave->setAutoDefault(false);
  mToolReady = readyBadge();
  mDownload = new QPushButton;
  mDownload->setAutoDefault(false);
  mDownload->setProperty("accent", true);
  right->addWidget(mHave);
  right->addWidget(mToolReady);
  right->addWidget(mDownload);

  mBar = new QProgressBar;
  mBar->setTextVisible(false);
  mBar->hide();
  v->addWidget(mBar);

  // nearly every Linux system has FUSE, so that step is only there without it
  const bool showDrive =
#ifdef Q_OS_WIN
      true;
#else
      !drivesWork();
#endif
  if (showDrive) {
    mDriveStep = stepNumber(++mSteps);
#ifdef Q_OS_WIN
    const QString name = tr("Get WinFsp");
    const QString text = tr("Shows clouds and vaults as drives. Also used by Mount.");
#else
    const QString name = tr("Install FUSE 3");
    const QString text = tr("Shows clouds and vaults as folders. Install the package fuse3 with "
                            "your system's software manager.");
#endif
    v->addWidget(stepCard(mDriveStep, name, plainLabel(text), &right));
    mDriveReady = readyBadge();
    mGetDrive = new QPushButton(Theme::icon("open"), tr("Open the WinFsp page"));
    mGetDrive->setAutoDefault(false);
    right->addWidget(mDriveReady);
    right->addWidget(mGetDrive);
    connect(mGetDrive, &QPushButton::clicked, this,
            []() { QDesktopServices::openUrl(QUrl(WinFspUrl)); });
  }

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

  connect(mDownload, &QPushButton::clicked, this, [this]() {
    mProblem->hide();
    if (mTool->isBusy()) {
      mTool->cancel();
    } else {
      mTool->install();
    }
    refresh();
  });
  connect(mHave, &QPushButton::clicked, this, &VaultSetup::chooseProgram);
  connect(mUnderstood, &QCheckBox::toggled, this, [this](bool on) {
    GetSettings()->setValue(kUnderstood, on);
    refresh();
  });
  connect(mTool, &VaultTool::status, this, [this](const QString &text) {
    mToolText->setText(text);
    mBar->setRange(0, 0);
  });
  connect(mTool, &VaultTool::progress, this, [this](qint64 got, qint64 total) {
    mBar->setRange(0, 1000);
    mBar->setValue(total > 0 ? int(got * 1000 / total) : 0);
    mToolText->setText(tr("Downloading… %1 of %2").arg(NiceSize(got), NiceSize(total)));
  });
  connect(mTool, &VaultTool::installed, this, &VaultSetup::refresh);
  connect(mTool, &VaultTool::failed, this, &VaultSetup::showProblem);
  refresh();
}

void VaultSetup::showProblem(const QString &text) {
  mProblem->setText(text);
  mProblem->show();
  refresh();
}

void VaultSetup::refresh() {
  const bool have = !VaultTool::program().isEmpty();
  const bool busy = mTool->isBusy();
  setStepDone(mToolStep, have && !busy);
  mToolReady->setVisible(have && !busy);
  mHave->setVisible(!have && !busy);
  mDownload->setVisible(busy || (!have && VaultTool::canDownload()));
  mDownload->setText(busy ? tr("Stop") : tr("Download"));
  mDownload->setIcon(Theme::icon(busy ? "stop" : "download", Theme::color("onAccent")));
  mBar->setVisible(busy);
  if (!busy) {
    mToolText->setText(
        have ? tr("Made by the Cryptomator team.")
        : VaultTool::canDownload()
            ? tr("Official download from GitHub, %1. Checked before it is used.")
                  .arg(NiceSize(VaultTool::downloadSize()))
            : tr("There is no download for this kind of computer."));
  }
  if (mDriveStep) {
    const bool drives = drivesWork();
    setStepDone(mDriveStep, drives);
    mDriveReady->setVisible(drives);
#ifdef Q_OS_WIN
    mGetDrive->setVisible(!drives);
#else
    mGetDrive->hide();
#endif
  }
  {
    // the page and the window show the same answer
    const QSignalBlocker quiet(mUnderstood);
    mUnderstood->setChecked(GetSettings()->value(kUnderstood).toBool());
  }
  emit changed();
}

void VaultSetup::chooseProgram() {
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
    showProblem(tr("Choose the command-line tool, cryptomator-cli. The Cryptomator app itself "
                   "can't be used here."));
    return;
  }
  mProblem->hide();
  mTool->cancel();
  VaultTool::choose(file);
  refresh();
}
