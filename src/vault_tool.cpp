#include "vault_tool.h"
#include "app_network.h"
#include "rclone_updater.h"
#include "unzip.h"
#include "utils.h"
#include "vault.h"

namespace {
const char *kChosen = "Vault/program";

QString baseFolder() {
  // beside the app's own rclone: in portable mode it moves with the app
  QDir d = QFileInfo(RcloneUpdater::managedPath()).dir();
  d.cdUp();
  return QDir(d.absolutePath()).filePath("cryptomator");
}

Vault::Package ourPackage() { return Vault::package(RcloneUpdater::platformSuffix()); }

bool runs(const QString &path) {
  const QFileInfo f(path);
  return f.isFile() && f.isExecutable();
}
} // namespace

VaultTool::VaultTool(QObject *parent) : QObject(parent) {}

VaultTool::~VaultTool() { cancel(); }

QString VaultTool::program() {
  const QString chosen = GetSettings()->value(kChosen).toString();
  if (!chosen.isEmpty() && runs(chosen)) {
    return chosen;
  }
  const QDir base(baseFolder());
  const QString inside = Vault::programInPackage();
  const QString ours = base.filePath(ourPackage().version + "/" + inside);
  if (ourPackage().isValid() && runs(ours)) {
    return ours;
  }
  // an app update may want a newer one: until then the older one still works
  const QStringList versions =
      base.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
  for (const QString &version : versions) {
    const QString older = base.filePath(version + "/" + inside);
    if (runs(older)) {
      return older;
    }
  }
  return {};
}

void VaultTool::choose(const QString &program) {
  auto settings = GetSettings();
  if (program.isEmpty()) {
    settings->remove(kChosen);
  } else {
    settings->setValue(kChosen, program);
  }
}

bool VaultTool::isSupported() { return !IsFlatpak(); }

bool VaultTool::canDownload() { return ourPackage().isValid(); }
qint64 VaultTool::downloadSize() { return ourPackage().size; }

void VaultTool::reset() {
  mBusy = false;
  mFile.reset();
  mHash.reset();
  mWork.reset(); // removes what was downloaded and unpacked
}

void VaultTool::fail(const QString &error) {
  reset();
  emit failed(error);
}

void VaultTool::cancel() {
  if (!mBusy) {
    return;
  }
  if (mReply) {
    mReply->disconnect(this);
    mReply->abort();
    mReply->deleteLater();
  }
  if (mUnzip) {
    mUnzip->cancel();
    mUnzip->deleteLater();
  }
  if (mProcess) {
    mProcess->disconnect(this);
    mProcess->kill();
    mProcess->waitForFinished(2000); // its files are removed next
    mProcess->deleteLater();
  }
  reset();
}

void VaultTool::install() {
  const Vault::Package package = ourPackage();
  if (mBusy || !package.isValid()) {
    return;
  }
  mBusy = true;
  QDir().mkpath(baseFolder());
  mWork = std::make_unique<QTemporaryDir>(QDir(baseFolder()).filePath(".new-XXXXXX"));
  mFile = std::make_unique<QFile>(mWork->filePath("download.zip"));
  mHash = std::make_unique<QCryptographicHash>(QCryptographicHash::Sha256);
  if (!mWork->isValid() || !mFile->open(QIODevice::WriteOnly)) {
    fail(tr("Cannot write to %1.").arg(QDir::toNativeSeparators(baseFolder())));
    return;
  }
  if (!mNet) {
    mNet = NewAppNetwork(this);
  }
  emit status(tr("Downloading…"));
  QNetworkReply *reply = mNet->get(AppRequest(package.url()));
  mReply = reply;
  auto problem = std::make_shared<QString>();
  // written and checksummed as it arrives, never more than the known size
  auto take = [this, reply, package, problem]() {
    const QByteArray data = reply->readAll();
    if (!problem->isEmpty() || !mFile) {
      return;
    }
    if (mFile->pos() + data.size() > package.size) {
      *problem = tr("The download is not the file it should be. Nothing was installed.");
    } else if (mFile->write(data) != data.size()) {
      *problem = tr("Cannot write to %1.").arg(QDir::toNativeSeparators(baseFolder()));
    } else {
      mHash->addData(data);
      emit progress(mFile->pos(), package.size);
      return;
    }
    reply->abort();
  };
  connect(reply, &QNetworkReply::readyRead, this, take);
  connect(reply, &QNetworkReply::finished, this, [this, reply, take, package, problem]() {
    reply->deleteLater();
    if (reply->error() == QNetworkReply::NoError) {
      take();
    }
    if (!problem->isEmpty()) {
      fail(*problem);
      return;
    }
    if (reply->error() != QNetworkReply::NoError) {
      fail(tr("The download failed: %1").arg(reply->errorString()));
      return;
    }
    emit status(tr("Checking the download…"));
    const bool written = mFile->flush();
    mFile->close();
    if (!written || mHash->result().toHex() != package.sha256) {
      fail(tr("The download is damaged or not the file it should be. Nothing was installed."));
      return;
    }
    unpack(mWork->filePath("download.zip"));
  });
}

void VaultTool::unpack(const QString &zip) {
  const QString folder = mWork->filePath("tool");
  mUnzip = new Unzip(zip, folder, this);
  connect(mUnzip, &Unzip::finished, this, [this, folder](bool ok) {
    mUnzip->deleteLater();
    if (ok) {
      tryOut(folder);
    } else {
      fail(tr("The download could not be unpacked."));
    }
  });
  emit status(tr("Unpacking…"));
  mUnzip->start();
}

void VaultTool::tryOut(const QString &folder) {
  const QString program = QDir(folder).filePath(Vault::programInPackage());
#ifndef Q_OS_WIN
  // some extractors drop the permission to run
#ifdef Q_OS_MACOS
  const QString helper = "/cryptomator-cli.app/Contents/runtime/Contents/Home/lib/jspawnhelper";
#else
  const QString helper = "/cryptomator-cli/lib/runtime/lib/jspawnhelper";
#endif
  for (const QString &file : {program, folder + helper}) {
    QFile::setPermissions(file, QFile::permissions(file) | QFileDevice::ExeOwner |
                                    QFileDevice::ExeGroup | QFileDevice::ExeOther);
  }
#endif
  emit status(tr("Trying it out…"));
  auto *p = new QProcess(this);
  mProcess = p;
  p->setProcessEnvironment(Vault::toolEnvironment(QProcessEnvironment::systemEnvironment()));
  p->setStandardErrorFile(QProcess::nullDevice());
  auto done = [this, p, folder](bool ok) {
    if (mProcess != p) {
      return;
    }
    mProcess = nullptr;
    p->deleteLater();
    if (ok) {
      keep(folder, 0);
    } else {
      fail(tr("The downloaded program does not run on this computer."));
    }
  };
  connect(p, &QProcess::errorOccurred, this, [done](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      done(false);
    }
  });
  connect(p, &QProcess::finished, this, [done, p](int code, QProcess::ExitStatus status) {
    const QString out = QString::fromUtf8(p->readAllStandardOutput()).trimmed();
    done(code == 0 && status == QProcess::NormalExit && out.endsWith(ourPackage().version));
  });
  QTimer::singleShot(60000, p, [p]() { p->kill(); }); // a virus scanner may hold it for a while
  p->start(program, {"--version"}, QIODevice::ReadOnly);
}

void VaultTool::keep(const QString &folder, int attempt) {
  const QString target = QDir(baseFolder()).filePath(ourPackage().version);
  QDir(target).removeRecursively(); // an unfinished or broken earlier one
  if (QDir().rename(folder, target)) {
    choose(QString());
    reset();
    emit installed();
    return;
  }
  if (attempt >= 10) {
    fail(tr("Cannot write to %1.").arg(QDir::toNativeSeparators(baseFolder())));
    return;
  }
  // Windows: a virus scanner still has one of the files open
  QTimer::singleShot(500, this, [this, folder, attempt]() {
    if (mBusy) {
      keep(folder, attempt + 1);
    }
  });
}
