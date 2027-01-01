#include "vault_session.h"
#include "rclone_commands.h"
#include "rclone_rc.h"
#include "stop_rclone.h"
#include "utils.h"
#include "vault_guard.h"
#ifdef Q_OS_MACOS
#include <libproc.h>
#include <sys/fcntl.h>
#include <sys/mount.h>
#include <unistd.h>
#endif
#ifdef Q_OS_LINUX
#include <filesystem>
#endif

namespace {
constexpr int kMountWaitMs = 90000;  // a slow cloud
constexpr int kReadWaitMs = 10000;   // for the vault's settings file
constexpr int kToolGraceMs = 15000;  // to close the vault's files
// Cryptomator writes the last block of a file a moment after the program that
// saved it has closed it. Taking the drive away before that cuts the file off.
constexpr int kSettleMs = 500;
// On a very busy computer that can take longer: Linux and macOS tell whether it
// is done.
constexpr int kLongestSettleMs = 4000;
#ifdef Q_OS_MACOS
constexpr unsigned long kFlushMs = 5000; // when quitting
#endif
constexpr qsizetype kKeepOutput = 16000;

// The folder for the hidden folders, readable by this user only.
QString hiddenBase() {
  QString base = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
  base.clear(); // it is not a folder of its own there
#endif
  if (base.isEmpty()) {
    base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
  }
  const QString dir = QDir(base).filePath("rclone-explorer-vaults");
  QDir().mkpath(dir);
#ifndef Q_OS_WIN
  QFile::setPermissions(dir, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                 QFileDevice::ExeOwner);
#endif
  return dir;
}

#ifndef Q_OS_WIN
struct Command {
  QString program;
  QStringList args;
};

// Takes a mounted folder away: `Ask` says no while a file on it is open.
enum class Unmount { Ask, Force };
Command unmount(const QString &folder, Unmount how) {
#ifdef Q_OS_MACOS
  const QString program = QStringLiteral("/sbin/umount");
  return {program, how == Unmount::Force ? QStringList{"-f", folder} : QStringList{folder}};
#else
  const QString program = QStandardPaths::findExecutable("fusermount3").isEmpty()
                              ? QStringLiteral("fusermount")
                              : QStringLiteral("fusermount3");
  return {program, {how == Unmount::Force ? "-uz" : "-u", "--", folder}};
#endif
}

void unmountNow(const QString &folder) {
  const Command c = unmount(folder, Unmount::Force);
  QProcess::execute(c.program, c.args);
}
#endif

// Whether the tool still writes to one of the vault's (scrambled) files.
bool isWriting(const QProcess *tool) {
#ifdef Q_OS_LINUX
  namespace fs = std::filesystem;
  const fs::path proc = fs::path("/proc") / std::to_string(tool->processId());
  std::error_code e;
  for (fs::directory_iterator it(proc / "fd", e), end; !e && it != end; it.increment(e)) {
    std::error_code gone; // closed in the meantime
    if (fs::read_symlink(it->path(), gone).extension() != ".c9r") {
      continue;
    }
    QFile info(QString::fromStdString((proc / "fdinfo" / it->path().filename()).string()));
    if (info.open(QIODevice::ReadOnly)) {
      static const QRegularExpression flags(QStringLiteral(R"(flags:\s*([0-7]+))"));
      const QString text = QString::fromLatin1(info.readAll());
      if (flags.match(text).captured(1).toInt(nullptr, 8) & 3) { // not only for reading
        return true;
      }
    }
  }
#elif defined(Q_OS_MACOS)
  const int pid = int(tool->processId());
  const int room = proc_pidinfo(pid, PROC_PIDLISTFDS, 0, nullptr, 0);
  std::vector<proc_fdinfo> files(size_t(qMax(room, 0)) / sizeof(proc_fdinfo) + 32);
  const int got = proc_pidinfo(pid, PROC_PIDLISTFDS, 0, files.data(),
                               int(files.size() * sizeof(proc_fdinfo)));
  for (size_t i = 0; i < size_t(qMax(got, 0)) / sizeof(proc_fdinfo); ++i) {
    vnode_fdinfowithpath info;
    if (files[i].proc_fdtype == PROX_FDTYPE_VNODE &&
        proc_pidfdinfo(pid, files[i].proc_fd, PROC_PIDFDVNODEPATHINFO, &info, sizeof info) ==
            int(sizeof info) &&
        (info.pfi.fi_openflags & FWRITE) &&
        QByteArray(info.pvip.vip_path).endsWith(".c9r")) {
      return true;
    }
  }
#else
  Q_UNUSED(tool);
#endif
  return false;
}

#ifdef Q_OS_MACOS
// macOS keeps what is written to rclone's folder for a moment. Taking the folder
// away by force, as rclone does when it ends, throws that away, and the file on
// the cloud has its full size but holes in it. In a thread, as it waits.
QThread *sendToRclone(const QString &folder) {
  const QByteArray path = QFile::encodeName(folder);
  QThread *worker =
      QThread::create([path]() { sync_volume_np(path.constData(), SYNC_VOLUME_WAIT); });
  QObject::connect(worker, &QThread::finished, worker, &QObject::deleteLater);
  return worker;
}

// From the system's own list, so a slow drive can't hold it up.
bool isMounted(const QString &folder) {
  const int count = getfsstat(nullptr, 0, MNT_NOWAIT);
  std::vector<struct statfs> all(size_t(qMax(count, 0)) + 8);
  const int got = getfsstat(all.data(), int(all.size() * sizeof(struct statfs)), MNT_NOWAIT);
  // the system may write é as one character or as two
  const QString wanted = folder.normalized(QString::NormalizationForm_C);
  for (int i = 0; i < got; ++i) {
    if (wanted == QString::fromUtf8(all[size_t(i)].f_mntonname)
                      .normalized(QString::NormalizationForm_C)) {
      return true;
    }
  }
  return got < 0; // not known
}
#endif
} // namespace

VaultSession::VaultSession(const Request &request, const QString &program, QObject *parent)
    : QObject(parent), mRequest(request), mProgram(program), mPoll(new QTimer(this)) {
  if (mRequest.driveShared) {
    mRequest.readOnly = true;
  }
  connect(mPoll, &QTimer::timeout, this, &VaultSession::poll);
}

VaultSession::~VaultSession() {
  blockSignals(true);
  if (mStopReading) {
    *mStopReading = true;
  }
  closeNow();
}

QString VaultSession::openPath() const {
#ifdef Q_OS_WIN
  return mRequest.mountPoint + "/";
#else
  return mRequest.mountPoint;
#endif
}

void VaultSession::setState(State s) {
  if (mState != s) {
    mState = s;
    emit stateChanged();
  }
}

QString VaultSession::vaultFolder() const {
  return mRequest.localFolder.isEmpty() ? mHidden : mRequest.localFolder;
}

void VaultSession::setMountPoint(const QString &folder, bool readOnly) {
  if (mState != Idle) {
    return;
  }
  readOnly = readOnly || mRequest.driveShared;
  if (readOnly != mRequest.readOnly) {
    // the scrambled files are shown again, with or without writing
    mConfigRead = false;
    if (mRc) {
      mRc->stopGently(2000);
      mRc->deleteLater();
      mRc = nullptr;
      removeFolders();
    }
  }
  if (mMadeFolder && folder != mRequest.mountPoint) {
    QDir().rmdir(mRequest.mountPoint); // made for the try before
    mMadeFolder = false;
  }
  mRequest.mountPoint = folder;
  mRequest.readOnly = readOnly;
}

// ------------------------------------------------------------- unlocking ----

void VaultSession::unlock(const QString &password) {
  if (mState != Idle) {
    return;
  }
  // as Cryptomator's own app does: é is one character, however it was typed
  mPassword = password.normalized(QString::NormalizationForm_C).toUtf8();
  mOutput.clear();
  mAsked = false;
  setState(Connecting);
  if (mMounter.isEmpty() && !mFinder) {
    findMounter();
  }
  if (!mConfigRead) {
    // a vault on this computer is used where it is; only "read only" needs rclone
    if (mCloudMounted || (!mRequest.localFolder.isEmpty() && !mRequest.readOnly)) {
      readConfig();
    } else {
      mRequest.localFolder.clear();
      connectCloud();
    }
  }
  startToolWhenReady();
}

void VaultSession::findMounter() {
  auto *p = new QProcess(this);
  mFinder = p;
  p->setProcessEnvironment(Vault::toolEnvironment(QProcessEnvironment::systemEnvironment()));
  p->setStandardErrorFile(QProcess::nullDevice());
  auto failed = [this, p](const QString &text) {
    mFinder = nullptr;
    p->deleteLater();
    refuse(Vault::Problem::NoDrive, text);
  };
  connect(p, &QProcess::errorOccurred, this, [failed](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      failed(tr("Cryptomator's tool could not be started."));
    }
  });
  connect(p, &QProcess::finished, this, [this, p, failed]() {
    mMounter = Vault::mounterFrom(QString::fromUtf8(p->readAllStandardOutput()));
    if (mMounter.isEmpty()) {
#ifdef Q_OS_WIN
      failed(tr("Windows needs WinFsp to show the vault as a drive."));
#elif defined(Q_OS_MACOS)
      failed(tr("Cryptomator's tool found no way to show the vault as a drive."));
#else
      failed(tr("Linux needs the package fuse3 to show the vault as a folder."));
#endif
      return;
    }
    mFinder = nullptr;
    p->deleteLater();
    startToolWhenReady();
  });
  QTimer::singleShot(60000, p, [p]() { p->kill(); });
  p->start(mProgram, {"list-mounters"}, QIODevice::ReadOnly);
}

void VaultSession::connectCloud() {
  if (mRc) {
    return; // still connecting
  }
  mRc = new RcloneRc(this);
  QStringList extra;
  const auto defaults = RcloneCommands::parseMountDefaults(
      GetSettings()->value("Settings/mount").toString());
  if (!defaults.cacheDir.isEmpty()) {
    extra << "--cache-dir" << defaults.cacheDir;
  }
  if (mRequest.driveShared) {
    extra << "--drive-shared-with-me";
  }
  mRc->setExtraArguments(extra);
  connect(mRc, &RcloneRc::ready, this, &VaultSession::mountCloud);
  connect(mRc, &RcloneRc::failed, this, [this](const QString &error) {
    mConfigRead = false;
    mRc->deleteLater();
    mRc = nullptr;
    mPoll->stop();
    removeFolders();
    if (mState == Connecting || mState == Unlocking) {
      refuse(Vault::Problem::Other, error);
      return;
    }
    if (mState == Idle) {
      return; // between two tries of the password: the next one connects again
    }
    // open: without rclone nothing written to the drive would be sent
    mEndError = error;
    if (mTool) {
      stopTool();
    } else {
      end();
    }
  });
  mRc->start();
}

void VaultSession::mountCloud() {
  mHidden = QDir(hiddenBase()).filePath(QUuid::createUuid().toString(QUuid::Id128).left(12));
#ifndef Q_OS_WIN // WinFsp makes the folder itself
  QDir().mkpath(mHidden);
#endif
  QJsonObject vfs{{"CacheMode", "writes"}, {"ReadOnly", mRequest.readOnly}};
  const auto defaults = RcloneCommands::parseMountDefaults(
      GetSettings()->value("Settings/mount").toString());
  if (defaults.maxCacheGb > 0) {
    vfs.insert("CacheMaxSize", QStringLiteral("%1G").arg(defaults.maxCacheGb));
  }
  QJsonObject mount{{"fs", mRequest.remote},
                    {"mountPoint", QDir::toNativeSeparators(mHidden)},
                    {"vfsOpt", vfs}};
#ifdef Q_OS_MACOS
  // built into macOS, and not shown in Finder
  mount.insert("mountType", "nfsmount");
  mount.insert("mountOpt", QJsonObject{{"ExtraOptions", QJsonArray{"nobrowse"}}});
#endif
  mRc->call("mount/mount", mount,
            [this](const QJsonObject &answer, const QString &error) {
              const QString problem =
                  error.isEmpty() ? answer.value("error").toString() : error;
              if (!problem.isEmpty()) {
                mRc->stop();
                mRc->deleteLater();
                mRc = nullptr;
                removeFolders();
                refuse(Vault::Problem::Other, problem);
                return;
              }
              mCloudMounted = true;
              readConfig();
            },
            kMountWaitMs);
}

void VaultSession::readConfig() {
  // in the background: the file comes from the cloud. Windows can need a moment
  // more until the folder that was just mounted can be used, so it looks again.
  auto token = std::make_shared<QByteArray>();
  auto error = std::make_shared<QString>();
  auto stop = mStopReading = std::make_shared<std::atomic_bool>(false);
  const QString path = QDir(vaultFolder()).filePath("vault.cryptomator");
  QThread *worker = QThread::create([path, token, error, stop]() {
    QElapsedTimer waited;
    waited.start();
    do {
      QFile f(path);
      if (f.open(QIODevice::ReadOnly)) {
        *token = f.read(64 * 1024);
      }
      if (!token->isEmpty()) {
        return;
      }
      *error = f.errorString();
      QThread::msleep(200);
    } while (!*stop && waited.elapsed() < kReadWaitMs);
  });
  connect(worker, &QThread::finished, worker, &QObject::deleteLater);
  connect(worker, &QThread::finished, this, [this, token, error, stop]() {
    if (mState != Connecting || *stop) {
      return;
    }
    const Vault::Config c = Vault::readConfig(*token);
    if (token->isEmpty()) {
      if (mRc) { // the next try connects again
        mRc->stopGently(2000);
        mRc->deleteLater();
        mRc = nullptr;
        removeFolders();
      }
      refuse(Vault::Problem::Other, tr("The vault's settings file could not be read. %1").arg(*error));
    } else if (!c.ok) {
      refuse(Vault::Problem::Damaged, explain(Vault::Problem::Damaged, QString()));
    } else if (c.hub) {
      refuse(Vault::Problem::Unsupported,
             tr("This vault belongs to a Cryptomator Hub and has no password. Open it in the "
                "Cryptomator app."));
    } else if (c.format != 8) {
      refuse(Vault::Problem::Unsupported, explain(Vault::Problem::Unsupported, QString()));
    } else {
      mConfigRead = true;
      startToolWhenReady();
    }
  });
  worker->start();
}

void VaultSession::startToolWhenReady() {
  if (mState == Connecting && mConfigRead && !mMounter.isEmpty()) {
    startTool();
  }
}

void VaultSession::startTool() {
  QString mountPoint = mRequest.mountPoint;
#ifdef Q_OS_WIN
  mountPoint += "\\"; // "V:" alone means the current folder of that drive
#elif defined(Q_OS_MACOS)
  mountPoint.clear(); // the system chooses it
#else
  const QFileInfo folder(mountPoint);
  if (!folder.exists()) {
    if (!QDir().mkpath(mountPoint)) {
      refuse(Vault::Problem::NoDrive, tr("The folder %1 could not be made.").arg(mountPoint));
      return;
    }
    mMadeFolder = true;
  } else if (!folder.isDir() || !QDir(mountPoint).isEmpty(QDir::AllEntries | QDir::Hidden |
                                                          QDir::NoDotAndDotDot)) {
    refuse(Vault::Problem::NoDrive, tr("The folder %1 is not empty.").arg(mountPoint));
    return;
  }
#endif
  setState(Unlocking);
  auto *p = new QProcess(this);
  mTool = p;
  p->setProcessChannelMode(QProcess::MergedChannels);
  p->setProcessEnvironment(Vault::toolEnvironment(QProcessEnvironment::systemEnvironment()));
  connect(p, &QProcess::started, this, [this, p]() {
    p->write(mPassword + '\n');
    p->closeWriteChannel();
    mPassword.fill('\0');
    mPassword.clear();
  });
  connect(p, &QProcess::readyRead, this, [this, p]() {
    mOutput += QString::fromUtf8(p->readAll());
    if (mState == Unlocking && Vault::saysOpened(mOutput)) {
#ifdef Q_OS_MACOS
      const QString place = Vault::placeOnMac(mOutput);
      if (place.isEmpty()) {
        return; // the rest of the line is still to come
      }
      mRequest.mountPoint = place;
      watchDrive();
#endif
      mOutput.clear();
      VaultGuard::rememberDrive(mRequest.mountPoint);
      setState(Open);
      if (mRc) {
        mPoll->start(1000);
      }
      emit opened();
    }
    mOutput = mOutput.right(kKeepOutput);
  });
  connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      mOutput = tr("Cryptomator's tool could not be started.");
      p->deleteLater();
      mTool = nullptr;
      toolFinished();
    }
  });
  connect(p, &QProcess::finished, this, [this, p]() {
    mOutput += QString::fromUtf8(p->readAll());
    p->deleteLater();
    mTool = nullptr;
    toolFinished();
  });
  VaultGuard::endWithApp(p);
  p->setProgram(mProgram);
  p->setArguments(Vault::unlockArgs(mMounter, mountPoint, Vault::volumeName(mRequest.name),
                                    QDir::toNativeSeparators(vaultFolder())));
  p->start();
}

QString VaultSession::explain(Vault::Problem problem, const QString &output) {
  switch (problem) {
  case Vault::Problem::WrongPassword:
    return tr("That password is not right. Try again.");
  case Vault::Problem::Unsupported:
    return tr("This vault was made with an older or newer Cryptomator. Open it once in the "
              "Cryptomator app, which can update it.");
  case Vault::Problem::Damaged:
    return tr("The vault's settings files are damaged or don't belong together. Restore them "
              "with the recovery key in the Cryptomator app.");
  case Vault::Problem::NoDrive:
    return tr("The vault was unlocked, but could not be shown as a drive: %1")
        .arg(Vault::firstError(output));
  default: {
    const QString why = Vault::firstError(output);
    return why.isEmpty() ? tr("Cryptomator's tool stopped.") : why;
  }
  }
}

void VaultSession::refuse(Vault::Problem problem, const QString &text) {
  if (mState != Connecting && mState != Unlocking) {
    return;
  }
  mPassword.fill('\0');
  mPassword.clear();
  setState(Idle);
  emit refused(problem, text);
}

// --------------------------------------------------------------- locking ----

void VaultSession::toolFinished() {
  if (mState == Unlocking) {
    const Vault::Problem p = Vault::problemIn(mOutput);
    refuse(p, explain(p, mOutput));
    return;
  }
  if (mState != Open && mState != Locking) {
    return;
  }
  if (!mAsked && mEndError.isEmpty()) {
    mEndError = tr("The vault was locked because Cryptomator's tool stopped. %1")
                    .arg(Vault::firstError(mOutput))
                    .trimmed();
#ifndef Q_OS_WIN
    // the tool can't take its drive away any more, and everything that looks at
    // a drive without it waits for a long time
    const Command c = unmount(mRequest.mountPoint, Unmount::Force);
    QProcess::startDetached(c.program, c.args);
#endif
  }
  if (!mRc) {
    end();
    return;
  }
  // its last files are closed now: ask rclone what is left to send
  mUploads = -1;
#ifdef Q_OS_MACOS
  setState(Locking);
  QThread *worker = sendToRclone(mHidden);
  connect(worker, &QThread::finished, this, [this]() {
    if (mState == Locking && mRc) {
      setState(Sending);
      mPoll->start(500);
    }
  });
  worker->start();
#else
  setState(Sending);
  mPoll->start(500);
#endif
}

void VaultSession::lock() {
  if (mState != Open) {
    return;
  }
  setState(Locking);
  settle(kSettleMs);
}

void VaultSession::settle(int waited) {
  QTimer::singleShot(kSettleMs, this, [this, waited]() {
    if (mState != Locking || mAsked) {
      return;
    }
    if (mTool && waited < kLongestSettleMs && isWriting(mTool)) {
      settle(waited + kSettleMs);
    } else {
      takeDriveAway();
    }
  });
}

void VaultSession::takeDriveAway() {
#ifdef Q_OS_WIN
  stopTool();
#else
  // Asked first and by itself: this says no while a file on it is open,
  // where the tool would go on and take it away.
  auto *p = new QProcess(this);
  auto done = [this, p](bool ok) {
    p->deleteLater();
    if (mState != Locking) {
      return;
    }
    if (ok) {
      stopTool();
    } else {
      setState(Open);
      emit inUse();
    }
  };
  connect(p, &QProcess::errorOccurred, this, [done](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      done(false);
    }
  });
  connect(p, &QProcess::finished, this,
          [done](int code, QProcess::ExitStatus s) { done(code == 0 && s == QProcess::NormalExit); });
  const Command c = unmount(mRequest.mountPoint, Unmount::Ask);
  p->start(c.program, c.args, QIODevice::ReadOnly);
#endif
}

#ifdef Q_OS_MACOS
// Ejected in Finder: the tool does not notice, so it is stopped here.
void VaultSession::watchDrive() {
  auto *timer = new QTimer(mTool);
  connect(timer, &QTimer::timeout, this, [this]() {
    if (mState == Open && !isMounted(mRequest.mountPoint)) {
      stopTool();
    }
  });
  timer->start(2000);
}
#endif

void VaultSession::stopTool() {
  mAsked = true;
  setState(Locking);
  StopJavaTool(mTool, kToolGraceMs);
}

void VaultSession::poll() {
  if (mPolling || !mRc || !mCloudMounted) {
    return;
  }
  mPolling = true;
  const State asked = mState;
  mRc->call("vfs/stats", {}, [this, asked](const QJsonObject &answer, const QString &error) {
    mPolling = false;
    const int left = error.isEmpty() ? Vault::uploadsLeft(answer) : -1;
    if (mState != Open && mState != Sending) {
      return;
    }
    if (left != mUploads) {
      mUploads = left;
      emit uploadsChanged();
    }
    if (mState == Open) {
      mPoll->start(left > 0 ? 1000 : 3000);
    } else if (left == 0 && asked == Sending) { // not an answer from before the drive was gone
      disconnectCloud();
    }
  }, 10000);
}

void VaultSession::countUploads(QObject *context, std::function<void()> done) {
  if (!mRc || !mCloudMounted || mState != Open) {
    done(); // a vault on this computer: nothing to upload
    return;
  }
  mRc->call("vfs/stats", {},
            [this, context = QPointer<QObject>(context), done](const QJsonObject &answer,
                                                               const QString &error) {
              if (error.isEmpty() && mState == Open) {
                mUploads = Vault::uploadsLeft(answer);
                emit uploadsChanged();
              }
              if (context) {
                done();
              }
            }, 3000);
}

void VaultSession::finishLater() {
  if (mState == Sending) {
    disconnectCloud();
  }
}

void VaultSession::disconnectCloud(int attempt) {
  mPoll->stop();
  if (!mRc) {
    end();
    return;
  }
  mState = Locking;
  mRc->call("mount/unmount", {{"mountPoint", QDir::toNativeSeparators(mHidden)}},
            [this, attempt](const QJsonObject &answer, const QString &error) {
              if ((!error.isEmpty() || answer.contains("error")) && attempt < 10) {
                // something still looks at it (a virus scanner, an indexer)
                QTimer::singleShot(500, this, [this, attempt]() {
                  if (mState == Locking) {
                    disconnectCloud(attempt + 1);
                  }
                });
                return;
              }
              end();
            });
}

void VaultSession::end() {
  if (mState == Ended) {
    return;
  }
  mPoll->stop();
  if (mRc) {
    mRc->stopGently(3000);
    mRc->deleteLater();
    mRc = nullptr;
  }
  removeFolders();
  VaultGuard::forgetDrive(mRequest.mountPoint);
  setState(Ended);
  emit ended(mEndError);
}

void VaultSession::removeFolders() {
  mCloudMounted = false;
  // rmdir only: it can never remove a file, and does nothing while mounted
  if (!mHidden.isEmpty()) {
#ifndef Q_OS_WIN
    if (!QDir().rmdir(mHidden) && QFileInfo::exists(mHidden)) {
      unmountNow(mHidden);
      QDir().rmdir(mHidden);
    }
#else
    QDir().rmdir(mHidden);
#endif
    mHidden.clear();
  }
  if (mMadeFolder && mState != Open) {
    QDir().rmdir(mRequest.mountPoint);
    mMadeFolder = false;
  }
}

void VaultSession::closeNow() {
  if (mState == Ended) {
    return;
  }
  mPoll->stop();
  mPassword.fill('\0');
  if (mFinder) {
    mFinder->disconnect(this);
    mFinder->kill();
    mFinder->waitForFinished(2000);
  }
  if (mTool) {
    QProcess *p = mTool;
    p->disconnect(this);
    mTool = nullptr;
    if (p->state() != QProcess::NotRunning) {
      if (!mAsked && (mState == Open || mState == Locking)) {
        int waited = 0;
        do {
          QThread::msleep(kSettleMs);
          waited += kSettleMs;
        } while (waited < kLongestSettleMs && isWriting(p));
      }
#ifndef Q_OS_WIN
      if (!mRequest.mountPoint.isEmpty()) {
        unmountNow(mRequest.mountPoint);
      }
#endif
      StopJavaTool(p, kToolGraceMs);
      if (!p->waitForFinished(8000)) {
        p->kill();
        p->waitForFinished(2000);
      }
    }
    p->deleteLater();
#ifdef Q_OS_MACOS
    if (mRc && mCloudMounted) {
      QThread *worker = sendToRclone(mHidden);
      worker->start();
      worker->wait(kFlushMs);
    }
#endif
  }
  mState = Locking;
  end();
}
