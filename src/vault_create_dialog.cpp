#include "vault_create_dialog.h"
#include "elided_label.h"
#include "remote_folder_dialog.h"
#include "theme.h"
#include "utils.h"
#include "vault_dialogs.h"
#include "vault_maker.h"
#include "vault_tool.h"

CreateVaultDialog::CreateVaultDialog(const QList<Remote> &remotes, const QStringList &usedPlaces,
                                     QWidget *parent)
    : QDialog(parent), mRemotes(remotes), mUsed(usedPlaces),
      mMaker(new VaultMaker(VaultTool::program(), this)) {
  setWindowTitle(tr("Create a vault"));
  setMinimumWidth(560);
  auto *v = new QVBoxLayout(this);
  v->setSpacing(12);

  auto *head = new QHBoxLayout;
  head->setSpacing(12);
  head->addWidget(Theme::iconTile("lock", 40));
  auto *what = new QLabel(tr("An encrypted folder on one of your clouds. The cloud only ever "
                             "sees scrambled files."));
  what->setTextFormat(Qt::PlainText);
  what->setWordWrap(true);
  what->setProperty("secondary", true);
  head->addWidget(what, 1);
  v->addLayout(head);

  auto *form = new QFormLayout;
  form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  mName = new QLineEdit(tr("Private"));
  mName->setMaxLength(100);
  form->addRow(tr("Name"), mName);

  mWhere = new ElidedLabel(QString());
  mWhere->setTextFormat(Qt::PlainText);
  mWhere->setAutoToolTip(true);
  mChoose = new QPushButton(tr("Choose…"));
  mChoose->setAutoDefault(false);
  auto *where = new QHBoxLayout;
  where->addWidget(mWhere, 1);
  where->addWidget(mChoose);
  form->addRow(tr("Where"), where);

  mPassword = new QLineEdit;
  mPassword->setEchoMode(QLineEdit::Password);
  mPassword->setPlaceholderText(tr("At least %1 characters").arg(Vault::kShortestPassword));
  QAction *eye = mPassword->addAction(Theme::icon("eye"), QLineEdit::TrailingPosition);
  eye->setCheckable(true);
  eye->setToolTip(tr("Show the password"));
  form->addRow(tr("Password"), mPassword);
  mStrength = new QProgressBar;
  mStrength->setObjectName("StrengthBar");
  mStrength->setRange(0, 4);
  mStrength->setTextVisible(false);
  mStrengthText = new QLabel;
  mStrengthText->setObjectName("Strength");
  mStrengthText->setTextFormat(Qt::PlainText);
  mStrengthText->setMinimumWidth(fontMetrics().horizontalAdvance(tr("Too easy to guess")) + 8);
  auto *strength = new QHBoxLayout;
  strength->addWidget(mStrength, 1);
  strength->addWidget(mStrengthText);
  form->addRow(QString(), strength);
  mAgain = new QLineEdit;
  mAgain->setEchoMode(QLineEdit::Password);
  form->addRow(tr("Password again"), mAgain);
  v->addLayout(form);
  connect(eye, &QAction::toggled, this, [this](bool on) {
    for (QLineEdit *e : {mPassword, mAgain}) {
      e->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    }
  });

  auto *note = new QLabel(
      tr("<b>Write this password down</b><br>Without it nobody can open your files again, "
         "including us. There is no recovery key yet: the free "
         "<a href=\"https://cryptomator.org/downloads/\">Cryptomator app</a> can show one later."));
  note->setObjectName("SettingsNote");
  note->setTextFormat(Qt::RichText); // our own text only
  note->setWordWrap(true);
  note->setOpenExternalLinks(true);
  v->addWidget(note);
  mSaved = new QCheckBox(tr("I have saved my password somewhere safe"));
  v->addWidget(mSaved);
  v->addWidget(NewShowFilesBox());

  mProblem = new QLabel;
  Theme::showOutsideText(mProblem);
  Theme::setStatus(mProblem, "error");
  mProblem->hide();
  v->addWidget(mProblem);
  mWorking = new QLabel;
  mWorking->setProperty("secondary", true);
  mWorking->hide();
  v->addWidget(mWorking);
  mBar = new QProgressBar;
  mBar->setRange(0, 0);
  mBar->setTextVisible(false);
  mBar->hide();
  v->addWidget(mBar);

  v->addStretch(1); // where a message was; nothing above it moves

  auto *buttons = new QHBoxLayout;
  auto *cancel = new QPushButton(tr("Cancel"));
  cancel->setAutoDefault(false);
  mCreate = new QPushButton(tr("Create vault"));
  mCreate->setProperty("accent", true);
  mCreate->setDefault(true);
  buttons->addStretch(1);
  buttons->addWidget(cancel);
  buttons->addWidget(mCreate);
  v->addLayout(buttons);

  connect(cancel, &QPushButton::clicked, this, &CreateVaultDialog::reject);
  connect(mCreate, &QPushButton::clicked, this, &CreateVaultDialog::create);
  connect(mChoose, &QPushButton::clicked, this, &CreateVaultDialog::choose);
  for (QLineEdit *e : {mName, mPassword, mAgain}) {
    connect(e, &QLineEdit::textChanged, this, &CreateVaultDialog::refresh);
  }
  connect(mSaved, &QCheckBox::toggled, this, &CreateVaultDialog::refresh);
  connect(mMaker, &VaultMaker::progress, mWorking, &QLabel::setText);
  connect(mMaker, &VaultMaker::failed, this, [this](const QString &text) {
    setBusy(false);
    showProblem(text);
  });
  connect(mMaker, &VaultMaker::made, this, &CreateVaultDialog::openVault);

  setParentFolder(mRemotes.isEmpty() ? QString() : mRemotes.first().name + ":");
  mPassword->setFocus();
}

void CreateVaultDialog::setParentFolder(const QString &spec) {
  mParent = spec;
  const QStringList parts = spec.section(':', 1).split('/', Qt::SkipEmptyParts);
  mWhere->setText(spec.section(':', 0, 0) + QStringLiteral(" › ") +
                  (parts.isEmpty() ? tr("Top level") : parts.join(QStringLiteral(" › "))));
  refresh();
}

void CreateVaultDialog::choose() {
  RemoteFolderDialog dialog(mParent, this);
  dialog.setPurpose(tr("Where to make the vault"),
                    tr("Choose a cloud and a folder. The vault becomes a new folder in it."),
                    tr("Choose"));
  if (dialog.exec() == QDialog::Accepted) {
    setParentFolder(dialog.selected());
  }
}

void CreateVaultDialog::showProblem(const QString &text) {
  mProblem->setText(text);
  mProblem->setVisible(!text.isEmpty());
  FitDialogHeight(this);
}

void CreateVaultDialog::refresh() {
  const QString password = mPassword->text();
  const Vault::Strength strength = Vault::strengthOf(password);
  const bool weak = strength == Vault::Strength::Weak;
  mStrength->setValue(password.isEmpty() ? 0 : int(strength) + 1);
  mStrengthText->setText(password.isEmpty() ? QString()
                         : password.size() < Vault::kShortestPassword ? tr("Too short")
                         : weak                                       ? tr("Too easy to guess")
                         : strength == Vault::Strength::Fair          ? tr("Fair")
                         : strength == Vault::Strength::Good          ? tr("Good")
                                                                      : tr("Strong"));
  for (QWidget *w : std::initializer_list<QWidget *>{mStrength, mStrengthText}) {
    if (w->property("weak").toBool() != weak) {
      w->setProperty("weak", weak);
      w->style()->unpolish(w);
      w->style()->polish(w);
    }
  }
  if (!mMaker->isBusy() && !mSession) {
    // while typing: only what is wrong already, not what is still missing
    const QString name = mName->text().trimmed();
    showProblem(!name.isEmpty() && !Vault::isGoodName(name)
                    ? tr("The name can't start or end with a dot, or have any of these: "
                         "/ \\ : * ? \" < > |")
                : !mAgain->text().isEmpty() && !password.startsWith(mAgain->text())
                    ? tr("The two passwords are different.")
                    : QString());
    mCreate->setEnabled(!mParent.isEmpty() && Vault::isGoodName(name) && !weak &&
                        password == mAgain->text() && mSaved->isChecked());
  }
}

void CreateVaultDialog::setBusy(bool on) {
  for (QWidget *w : std::initializer_list<QWidget *>{mName, mChoose, mPassword, mAgain, mSaved}) {
    // once part of it is on the cloud, only the same vault can be finished
    w->setEnabled(!on && !mMaker->isPartlyCopied());
  }
  mWorking->setVisible(on);
  mBar->setVisible(on);
  mCreate->setText(mMaker->isPartlyCopied() ? tr("Try again") : tr("Create vault"));
  mCreate->setEnabled(!on);
  FitDialogHeight(this);
}

void CreateVaultDialog::create() {
  if (!mCreate->isEnabled()) {
    return;
  }
  showProblem(QString());
  mMaker->make(mParent, mName->text().trimmed(), mPassword->text());
  if (mMaker->isBusy()) {
    setBusy(true);
  }
}

void CreateVaultDialog::openVault() {
  const QString name = mName->text().trimmed();
  mMade = VaultMaker::target(mParent, name);
  QString type;
  for (const Remote &r : std::as_const(mRemotes)) {
    if (r.name == mParent.section(':', 0, 0)) {
      type = r.type;
    }
  }
  VaultSession::Request request = VaultRequest(mMade.section(':', 0, 0), type,
                                               mMade.section(':', 1));
  request.mountPoint = DefaultVaultPlace(request.name, mUsed);
  mWorking->setText(tr("Opening it…"));
  mSession = new VaultSession(request, VaultTool::program(), this);
  connect(mSession, &VaultSession::opened, this, &CreateVaultDialog::accept);
  connect(mSession, &VaultSession::refused, this, [this](Vault::Problem, const QString &text) {
    mOpenProblem = text; // it is made; opening it can be tried again from the list
    accept();
  });
  mSession->unlock(mPassword->text());
  mPassword->clear();
  mAgain->clear();
}

VaultSession *CreateVaultDialog::takeSession() {
  if (!mSession || mSession->state() != VaultSession::Open) {
    return nullptr;
  }
  VaultSession *s = mSession;
  mSession = nullptr;
  s->disconnect(this);
  s->setParent(nullptr);
  return s;
}

void CreateVaultDialog::reject() {
  if (!mMade.isEmpty()) {
    // the vault is there, only opening it was stopped
    mOpenProblem.clear();
    hide();
    delete mSession;
    mSession = nullptr;
    accept();
    return;
  }
  const bool partly = mMaker->isPartlyCopied();
  hide(); // stopping can take a moment
  delete mMaker;
  mMaker = nullptr;
  if (partly) {
    Theme::warn(parentWidget(), tr("Create a vault"), tr("The vault was not finished."),
                tr("Part of it may be on your cloud, in the folder %1. It has no files of yours "
                   "in it, so you can delete it.")
                    .arg(ForMessage(VaultMaker::target(mParent, mName->text().trimmed()))));
  }
  QDialog::reject();
}
