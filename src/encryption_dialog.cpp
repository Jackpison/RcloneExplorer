#include "encryption_dialog.h"
#include "encryption.h"
#include "explain_box.h"
#include "rclone_rc.h"
#include "remote_setup.h"
#include "theme.h"

namespace {
QString cleanFolder(QString f) {
  f = f.trimmed();
  f.replace('\\', '/');
  while (f.startsWith('/')) {
    f.remove(0, 1);
  }
  while (f.endsWith('/')) {
    f.chop(1);
  }
  return f;
}
} // namespace

EncryptionDialog::EncryptionDialog(const QStringList &clouds, const QStringList &existing,
                                   QWidget *parent)
    : QDialog(parent), mExisting(existing) {
  setMinimumWidth(600);

  auto *v = new QVBoxLayout(this);
  v->setSpacing(12);

  mIntro = new ExplainBox;
  v->addWidget(mIntro);

  auto *form = new QFormLayout;
  form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  mCloud = new QComboBox;
  mCloud->addItems(clouds);
  form->addRow(tr("Cloud"), mCloud);
  form->setRowVisible(mCloud, clouds.size() > 1);
  QObject::connect(mCloud, &QComboBox::currentTextChanged, this, &EncryptionDialog::setRemote);
  mFolder = new QLineEdit;
  mFolderLabel = new QLabel;
  mFolderLabel->setTextFormat(Qt::PlainText);
  form->addRow(mFolderLabel, mFolder);
  mName = new QLineEdit;
  mName->setToolTip(tr("The new remote you open to see the files as normal."));
  form->addRow(tr("Name of the new remote"), mName);
  mPassword = new QLineEdit;
  mPassword->setEchoMode(QLineEdit::Password);
  mPassword->setPlaceholderText(tr("At least 8 characters"));
  form->addRow(tr("Password"), mPassword);
  mRepeat = new QLineEdit;
  mRepeat->setEchoMode(QLineEdit::Password);
  form->addRow(tr("Password again"), mRepeat);
  auto *show = new QCheckBox(tr("Show the password"));
  QObject::connect(show, &QCheckBox::toggled, this, [this](bool on) {
    mPassword->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    mRepeat->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
  });
  form->addRow(QString(), show);
  mHideNames = new QCheckBox(tr("Also hide file and folder names"));
  mHideNames->setChecked(true);
  form->addRow(QString(), mHideNames);
  QObject::connect(mHideNames, &QCheckBox::toggled, this, [this]() { explain(); });
  v->addLayout(form);

  auto *warn = new QLabel(
      tr("The password is also kept in rclone.conf on this computer. Anyone with a copy of that "
         "file can open the files too, unless rclone.conf has its own password."));
  warn->setObjectName("SettingsNote");
  warn->setTextFormat(Qt::PlainText);
  warn->setWordWrap(true);
  v->addWidget(warn);
  mUnderstood = new QCheckBox(tr("I have written the password down somewhere safe"));
  v->addWidget(mUnderstood);

  mProblem = new QLabel;
  Theme::showOutsideText(mProblem);
  mProblem->setProperty("secondary", true);
  v->addWidget(mProblem);

  auto *buttons = new QDialogButtonBox;
  mCreate = buttons->addButton(tr("Turn on encryption"), QDialogButtonBox::AcceptRole);
  mCreate->setProperty("accent", true);
  mCreate->setDefault(true);
  buttons->addButton(QDialogButtonBox::Cancel);
  QObject::connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  QObject::connect(mCreate, &QPushButton::clicked, this, [this]() { create(); });
  v->addWidget(buttons);

  setRemote(clouds.value(0));
  for (QLineEdit *e : {mFolder, mName, mPassword, mRepeat}) {
    QObject::connect(e, &QLineEdit::textChanged, this, [this]() { refresh(); });
  }
  QObject::connect(mUnderstood, &QCheckBox::toggled, this, [this]() { refresh(); });
  refresh();
  mPassword->setFocus();

  mRc = new RcloneRc(this);
  QObject::connect(mRc, &RcloneRc::failed, this, [this](const QString &error) {
    if (mWaiting) {
      mWaiting = false;
      showProblem(tr("rclone stopped: %1").arg(error));
      setFieldsEnabled(true);
      refresh();
    }
  });
  QObject::connect(mRc, &RcloneRc::ready, this, [this]() {
    if (mWaiting) {
      send();
    }
  });
}

void EncryptionDialog::explain() {
  mIntro->setLines(
      {{"lock", tr("Files you put in are encrypted before they leave this computer.")},
       {"cloud", mHideNames->isChecked()
                     ? tr("On %1, their names and contents are unreadable.").arg(mRemote)
                     : tr("On %1, their contents are unreadable. The names can be read.").arg(mRemote)},
       {"eye", tr("Here you see them as normal, through a new remote.")},
       {"info", tr("Without the password nobody can open them again, not even you.")}});
}

void EncryptionDialog::setRemote(const QString &remote) {
  // what the user typed stays, what was suggested follows the cloud
  const bool ownFolder = mFolder->isModified(), ownName = mName->isModified();
  mRemote = remote;
  setWindowTitle(tr("Encrypt files on %1").arg(remote));
  explain();
  mFolderLabel->setText(tr("Folder on %1").arg(remote));
  mFolder->setToolTip(tr("The folder on %1 that holds the encrypted files. It is made when "
                         "the first file is uploaded.")
                          .arg(remote));
  mHideNames->setToolTip(
      tr("Off: the contents are encrypted, the names stay readable on %1.").arg(remote));
  if (!ownFolder) {
    mFolder->setText(Encryption::suggestedFolder(Encryption::links(), remote));
  }
  if (!ownName) {
    mName->setText(Encryption::suggestedName(remote, mExisting));
  }
  refresh();
}

QString EncryptionDialog::check() const {
  const QString folder = cleanFolder(mFolder->text());
  if (folder.isEmpty()) {
    return tr("Choose a folder for the encrypted files.");
  }
  if (folder.contains(':')) {
    return tr("The folder name can't contain a colon.");
  }
  for (const QString &part : folder.split('/')) {
    if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String("..")) {
      return tr("Choose a simple folder path without empty parts, '.' or '..'.");
    }
  }
  if (Encryption::folderTaken(Encryption::links(), mRemote, folder)) {
    return tr("Another encrypted remote already uses this folder. Choose a different one.");
  }
  const QString name = mName->text().trimmed();
  const QString nameProblem = RemoteSetup::checkName(name, mExisting);
  if (!nameProblem.isEmpty()) {
    return nameProblem;
  }
  if (name == mRemote) {
    return tr("Choose a different name from %1.").arg(mRemote);
  }
  return Encryption::checkPassword(mPassword->text(), mRepeat->text());
}

void EncryptionDialog::refresh() {
  if (mWaiting) {
    mCreate->setEnabled(false);
    return;
  }
  const QString problem = check();
  // the password rule only once something was typed in the second box;
  // a folder or name problem straight away
  const bool aboutPassword =
      problem == Encryption::checkPassword(mPassword->text(), mRepeat->text());
  const bool quiet = problem.isEmpty() || (aboutPassword && mRepeat->text().isEmpty());
  mProblem->setText(quiet ? QString() : problem);
  mCreate->setEnabled(problem.isEmpty() && mUnderstood->isChecked());
}

void EncryptionDialog::create() {
  if (!check().isEmpty() || !mUnderstood->isChecked() || mWaiting) {
    return;
  }
  mWaiting = true;
  mProblem->setText(tr("Turning on encryption…"));
  setFieldsEnabled(false);
  refresh();
  if (mRc->isReady()) {
    send();
  } else {
    mRc->start();
  }
}

void EncryptionDialog::send() {
  // rclone's own list first: config/create would replace a remote that
  // already has this name
  const QString wanted = mName->text().trimmed();
  mRc->call("config/listremotes", {}, [this, wanted](const QJsonObject &a, const QString &error) {
    if (!error.isEmpty() || a.contains("error")) {
      mWaiting = false;
      showProblem(error.isEmpty() ? a.value("error").toString() : error);
      setFieldsEnabled(true);
      refresh();
      return;
    }
    for (const QJsonValue &v : a.value("remotes").toArray()) {
      if (v.toString().compare(wanted, Qt::CaseInsensitive) == 0) {
        mWaiting = false;
        mExisting << v.toString();
        setFieldsEnabled(true);
        refresh();
        mProblem->setText(tr("You already have a remote with this name."));
        return;
      }
    }
    make();
  });
}

void EncryptionDialog::make() {
  const QString name = mName->text().trimmed();
  const QString folder = cleanFolder(mFolder->text());
  const bool hide = mHideNames->isChecked();
  const QJsonObject params{{"remote", mRemote + ':' + folder},
                           {"password", mPassword->text()},
                           {"filename_encryption", hide ? "standard" : "off"},
                           {"directory_name_encryption", hide ? "true" : "false"}};
  mRc->call("config/create", RemoteSetup::createRequest(name, "crypt", params),
            [this, name, folder](const QJsonObject &answer, const QString &error) {
              mWaiting = false;
              const QString problem =
                  !error.isEmpty() ? error : answer.value("error").toString().trimmed();
              if (!problem.isEmpty()) {
                showProblem(problem);
                setFieldsEnabled(true);
                refresh();
                return;
              }
              mMade = name;
              Encryption::add(Encryption::Link{name, mRemote, folder});
              mPassword->clear();
              mRepeat->clear();
              // make the folder on the cloud now, so the new remote opens
              // empty instead of "directory not found"; if this fails, the
              // first upload makes it anyway
              QPointer<EncryptionDialog> self(this);
              mRc->call("operations/mkdir", QJsonObject{{"fs", name + ':'}, {"remote", ""}},
                        [self](const QJsonObject &, const QString &) {
                          if (self) {
                            self->accept();
                          }
                        },
                        15000);
            });
}

void EncryptionDialog::reject() {
  if (mWaiting) {
    mWaiting = false;
    setFieldsEnabled(true);
    refresh();
  }
  if (mRc) {
    mRc->stop();
  }
  QDialog::reject();
}

void EncryptionDialog::setFieldsEnabled(bool on) {
  for (QWidget *w : std::initializer_list<QWidget *>{mCloud, mFolder, mName, mPassword,
                                                     mRepeat, mHideNames, mUnderstood}) {
    w->setEnabled(on);
  }
}

void EncryptionDialog::showProblem(const QString &text) {
  mProblem->setText(tr("Encryption could not be turned on: %1").arg(text));
}
