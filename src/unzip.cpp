#include "unzip.h"

namespace {
struct Command {
  QString program;
  QStringList args;
  QProcessEnvironment env = QProcessEnvironment(QProcessEnvironment::InheritFromParent);
};

// The programs to try, best first; an empty one when there are no more.
Command command(int number, const QString &zip, const QString &folder) {
  Command c;
#ifdef Q_OS_WIN
  // Windows 10 (1803+) and 11 come with bsdtar as tar.exe, which reads zip
  // files; PowerShell is the fallback.
  const QDir sys32(QDir(qEnvironmentVariable("SystemRoot", "C:\\Windows")).filePath("System32"));
  const QString from = QDir::toNativeSeparators(zip), to = QDir::toNativeSeparators(folder);
  if (number == 0) {
    c.program = sys32.filePath("tar.exe");
    c.args << "-xf" << from << "-C" << to;
  } else if (number == 1) {
    c.program = sys32.filePath("WindowsPowerShell/v1.0/powershell.exe");
    c.env = QProcessEnvironment::systemEnvironment();
    c.env.insert("RB_ZIP", from);
    c.env.insert("RB_OUT", to);
    c.args << "-NoProfile" << "-NonInteractive" << "-Command"
           << "Expand-Archive -LiteralPath $env:RB_ZIP -DestinationPath $env:RB_OUT -Force";
  }
#else
  // unzip is not installed everywhere; Python's zipfile nearly always is
  if (number == 0) {
    c.program = "unzip";
    c.args << "-q" << "-o" << zip << "-d" << folder;
  } else if (number == 1) {
    c.program = "bsdtar";
    c.args << "-xf" << zip << "-C" << folder;
  } else if (number == 2) {
    c.program = "python3";
    c.args << "-I" << "-m" << "zipfile" << "-e" << zip << folder;
  }
#endif
  return c;
}
} // namespace

Unzip::Unzip(const QString &zip, const QString &folder, QObject *parent)
    : QObject(parent), mZip(zip), mFolder(folder) {}

void Unzip::cancel() {
  mCancelled = true;
  if (mProcess) {
    mProcess->kill();
  }
}

void Unzip::attempt(int number) {
  const Command c = command(number, mZip, mFolder);
  if (c.program.isEmpty()) {
    emit finished(false);
    return;
  }
  QDir(mFolder).removeRecursively();
  QDir().mkpath(mFolder);
  auto *p = new QProcess(this);
  mProcess = p;
  p->setProcessEnvironment(c.env);
  p->setStandardOutputFile(QProcess::nullDevice());
  p->setStandardErrorFile(QProcess::nullDevice());
  connect(p, &QProcess::errorOccurred, this, [this, p, number](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      p->deleteLater();
      if (!mCancelled) {
        attempt(number + 1);
      }
    }
  });
  connect(p, &QProcess::finished, this,
          [this, p, number](int code, QProcess::ExitStatus status) {
            p->deleteLater();
            if (mCancelled) {
              return;
            }
            if (code == 0 && status == QProcess::NormalExit) {
              emit finished(true);
            } else {
              attempt(number + 1);
            }
          });
  p->start(c.program, c.args);
}
