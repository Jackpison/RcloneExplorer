#include "vault_guard.h"
#include "utils.h"

#ifdef Q_OS_WIN
#include <windows.h>

#include <shlobj.h>

#include <memory>
#include <vector>
#elif defined(Q_OS_LINUX)
#include <csignal>
#include <sys/prctl.h>
#include <unistd.h>
#endif

namespace VaultGuard {

#ifdef Q_OS_WIN
namespace {
constexpr const char *kDrives = "Vault/openDrives";

// Windows ends everything in this job when its last handle is closed, which it
// does itself when this program is gone.
HANDLE job() {
  static const HANDLE handle = []() -> HANDLE {
    const HANDLE j = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (j && !SetInformationJobObject(j, JobObjectExtendedLimitInformation, &limits,
                                      sizeof limits)) {
      CloseHandle(j);
      return nullptr;
    }
    return j;
  }();
  return handle;
}

// Starts a process inside the job. Adding it afterwards would be too late:
// Cryptomator's tool starts itself a second time at once.
struct StartInJob {
  STARTUPINFOEXW info{};
  std::vector<char> list;
  HANDLE handle = job();
  bool ok = false;

  StartInJob() {
    if (!handle) {
      return;
    }
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    list.resize(size);
    info.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(list.data());
    if (!InitializeProcThreadAttributeList(info.lpAttributeList, 1, 0, &size)) {
      return;
    }
    ok = UpdateProcThreadAttribute(info.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST,
                                   &handle, sizeof handle, nullptr, nullptr);
    if (!ok) {
      DeleteProcThreadAttributeList(info.lpAttributeList);
    }
  }
  ~StartInJob() {
    if (ok) {
      DeleteProcThreadAttributeList(info.lpAttributeList);
    }
  }
  Q_DISABLE_COPY_MOVE(StartInJob)
};

bool isFree(const QString &drive) {
  wchar_t name[1024];
  return QueryDosDeviceW(drive.toStdWString().c_str(), name, 1024) == 0 &&
         GetLastError() == ERROR_FILE_NOT_FOUND;
}
} // namespace
#endif

void endWithApp(QProcess *process) {
#ifdef Q_OS_WIN
  const auto start = std::make_shared<StartInJob>();
  if (!start->ok) {
    return;
  }
  process->setCreateProcessArgumentsModifier([start](QProcess::CreateProcessArguments *a) {
    start->info.StartupInfo = *reinterpret_cast<STARTUPINFOW *>(a->startupInfo);
    start->info.StartupInfo.cb = sizeof start->info;
    a->startupInfo = reinterpret_cast<Q_STARTUPINFO *>(&start->info.StartupInfo);
    a->flags |= EXTENDED_STARTUPINFO_PRESENT;
  });
#elif defined(Q_OS_LINUX)
  process->setChildProcessModifier([app = getpid()]() {
    prctl(PR_SET_PDEATHSIG, SIGTERM);
    if (getppid() != app) { // it ended just now
      _exit(1);
    }
  });
#elif defined(Q_OS_MACOS)
  // macOS has nothing for this. A shell waits for a line that never comes: its
  // input is closed when this program ends, and then it ends the process.
  QObject::connect(process, &QProcess::started, process, [process]() {
    auto *shell = new QProcess(process);
    QObject::connect(process, &QProcess::finished, shell, [shell]() { shell->kill(); });
    shell->start("/bin/sh", {"-c", "read -r line; kill \"$1\"", "sh",
                             QString::number(process->processId())});
  });
#else
  Q_UNUSED(process);
#endif
}

void rememberDrive(const QString &drive) {
#ifdef Q_OS_WIN
  auto settings = GetSettings();
  QStringList drives = settings->value(kDrives).toStringList();
  if (!drives.contains(drive)) {
    settings->setValue(kDrives, drives << drive);
    settings->sync(); // the point is to have it after a crash
  }
#else
  Q_UNUSED(drive);
#endif
}

void forgetDrive(const QString &drive) {
#ifdef Q_OS_WIN
  auto settings = GetSettings();
  QStringList drives = settings->value(kDrives).toStringList();
  if (drives.removeAll(drive) == 0) {
    return;
  }
  drives.isEmpty() ? settings->remove(kDrives) : settings->setValue(kDrives, drives);
  static const QRegularExpression letter(QStringLiteral("^[A-Z]:$"));
  if (!letter.match(drive).hasMatch() || !isFree(drive)) {
    return;
  }
  // in the background, as Explorer can take its time to answer
  QThreadPool::globalInstance()->start([drive]() {
    const std::wstring root = drive.toStdWString() + L"\\";
    SHChangeNotify(SHCNE_DRIVEREMOVED, SHCNF_PATHW | SHCNF_FLUSHNOWAIT, root.c_str(), nullptr);
    PIDLIST_ABSOLUTE computer = nullptr; // "This PC", if it is open
    if (SUCCEEDED(SHGetKnownFolderIDList(FOLDERID_ComputerFolder, 0, nullptr, &computer))) {
      SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_IDLIST | SHCNF_FLUSHNOWAIT, computer, nullptr);
      CoTaskMemFree(computer);
    }
  });
#else
  Q_UNUSED(drive);
#endif
}

void clearDeadDrives() {
#ifdef Q_OS_WIN
  const QStringList drives = GetSettings()->value(kDrives).toStringList();
  for (const QString &drive : drives) {
    forgetDrive(drive);
  }
#endif
}

} // namespace VaultGuard
