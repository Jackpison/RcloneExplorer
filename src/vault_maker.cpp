#include "vault_maker.h"
#include "mirror_tools.h"
#include "vault.h"

namespace {
constexpr int kToolMs = 60000;

QString because(const QString &what, const QString &stderrText) {
  const QString why = MirrorUtil::lastError(stderrText);
  return why.isEmpty() ? what : what + " " + why;
}
} // namespace

VaultMaker::VaultMaker(const QString &program, QObject *parent)
    : QObject(parent), mProgram(program) {}

VaultMaker::~VaultMaker() {
  blockSignals(true);
  // the folder can only go once nothing uses it any more
  for (QProcess *p : findChildren<QProcess *>()) {
    p->disconnect(this);
    p->kill();
    p->waitForFinished(3000);
  }
}

QString VaultMaker::target(const QString &parent, const QString &name) {
  return parent + (parent.endsWith(':') || parent.endsWith('/') ? QString() : QStringLiteral("/")) +
         name;
}

QString VaultMaker::localVault() const { return mFolder->filePath("vault"); }

void VaultMaker::make(const QString &parent, const QString &name, const QString &password) {
  if (mBusy) {
    return;
  }
  mBusy = true;
  const QString to = target(parent, name);
  if (mCopying && to == mTarget) {
    copy(); // the vault is made already, some of it did not get there
    return;
  }
  mCopying = false;
  mTarget = to;
  mName = name;
  // the same as when it is unlocked: é is one character, however it was typed
  mPassword = password.normalized(QString::NormalizationForm_C).toUtf8();
  lookFirst(parent);
}

void VaultMaker::fail(const QString &text) {
  mBusy = false;
  mPassword.fill('\0');
  mPassword.clear();
  emit failed(text);
}

void VaultMaker::lookFirst(const QString &parent) {
  emit progress(tr("Looking at the folder…"));
  MirrorUtil::runRclone(
      this, {"lsf", "--max-depth", "1", parent},
      [this](int code, const QByteArray &out, const QString &err) {
        if (code != 0 && code != 3) { // 3: that folder is not there yet either
          fail(because(tr("The folder could not be listed."), err));
          return;
        }
        for (QString there : QString::fromUtf8(out).split('\n', Qt::SkipEmptyParts)) {
          if (there.endsWith('/')) {
            there.chop(1);
          }
          // many clouds and Windows see "private" and "Private" as one
          if (there.compare(mName, Qt::CaseInsensitive) == 0) {
            fail(tr("There is already something called %1 there. Choose another name.")
                     .arg(there));
            return;
          }
        }
        runTool();
      });
}

void VaultMaker::runTool() {
  emit progress(tr("Making the vault…"));
  mFolder = std::make_unique<QTemporaryDir>();
  if (!mFolder->isValid()) {
    fail(tr("A temporary folder could not be made on this computer."));
    return;
  }
  auto *p = new QProcess(this);
  p->setProcessChannelMode(QProcess::MergedChannels);
  p->setProcessEnvironment(Vault::toolEnvironment(QProcessEnvironment::systemEnvironment()));
  connect(p, &QProcess::started, this, [this, p]() {
    p->write(mPassword + '\n');
    p->closeWriteChannel();
    mPassword.fill('\0');
    mPassword.clear();
  });
  connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      p->deleteLater();
      fail(tr("Cryptomator's tool could not be started."));
    }
  });
  connect(p, &QProcess::finished, this, [this, p](int code, QProcess::ExitStatus status) {
    p->deleteLater();
    const QDir made(localVault());
    if (status != QProcess::NormalExit || code != 0 || !made.exists("vault.cryptomator") ||
        !made.exists("masterkey.cryptomator")) {
      const QString why = Vault::firstError(QString::fromUtf8(p->readAll()));
      fail(why.isEmpty() ? tr("Cryptomator's tool could not make the vault.") : why);
      return;
    }
    copy();
  });
  QTimer::singleShot(kToolMs, p, [p]() { p->kill(); });
  p->start(mProgram, Vault::createArgs(QDir::toNativeSeparators(localVault())));
}

void VaultMaker::copy() {
  emit progress(tr("Copying it to your cloud…"));
  mCopying = true;
  MirrorUtil::runRclone(this, {"copy", localVault(), mTarget},
                        [this](int code, const QByteArray &, const QString &err) {
                          if (code != 0) {
                            fail(because(tr("The vault could not be copied to your cloud."), err));
                            return;
                          }
                          check();
                        });
}

void VaultMaker::check() {
  // options of the user's own (a filter, --dry-run) can leave files out
  // without an error, and a vault without its key could never be opened
  MirrorUtil::runRclone(
      this, {"lsf", "-R", "--files-only", mTarget},
      [this](int code, const QByteArray &out, const QString &err) {
        QStringList want;
        const QDir root(localVault());
        QDirIterator it(root.path(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (it.hasNext()) {
          want << root.relativeFilePath(it.next());
        }
        const QStringList have = QString::fromUtf8(out).split('\n', Qt::SkipEmptyParts);
        const bool all = std::all_of(want.cbegin(), want.cend(),
                                     [&have](const QString &f) { return have.contains(f); });
        if (code != 0 || !all) {
          const QString text = tr("Not every file of the vault arrived on your cloud.");
          fail(code == 0 || code == 3 ? text : because(text, err));
          return;
        }
        mCopying = false;
        mBusy = false;
        mFolder.reset();
        emit made();
      });
}
