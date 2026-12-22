#include "stop_rclone.h"

#include <QCoreApplication>
#include <QPointer>
#include <QTimer>
#include <cstring>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <csignal>
#endif

namespace {
constexpr const char *kHelperArg = "--stop-rclone";
constexpr int kGraceMs = 4000;
} // namespace

void StopRclone(QProcess *process) {
  if (!process || process->state() == QProcess::NotRunning) {
    return;
  }
  const qint64 pid = process->processId();
#ifdef Q_OS_WIN
  // Windows has no "please stop" for a program without a window, except
  // Ctrl+Break in its console. Sending that means joining the console, and
  // everything in it gets the key, so a short-lived second start of this
  // program does it (see StopRcloneHelper) and the app itself stays out.
  if (pid > 0) {
    // a paused transfer can't act on the request
    using NtProcFn = LONG(NTAPI *)(HANDLE);
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    const auto resume = reinterpret_cast<NtProcFn>(
        reinterpret_cast<void *>(GetProcAddress(ntdll, "NtResumeProcess")));
    if (const HANDLE h = OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, DWORD(pid))) {
      if (resume) {
        resume(h);
      }
      CloseHandle(h);
    }
  }
  if (pid <= 0 || !QProcess::startDetached(QCoreApplication::applicationFilePath(),
                                           {QString::fromLatin1(kHelperArg), QString::number(pid)})) {
    process->kill();
    return;
  }
#else
  if (pid > 0) {
    ::kill(pid_t(pid), SIGCONT); // a paused transfer can't act on the request
  }
  process->terminate();
#endif
  QPointer<QProcess> p(process);
  QTimer::singleShot(kGraceMs, process, [p]() {
    if (p && p->state() != QProcess::NotRunning) {
      p->kill();
    }
  });
}

bool StopRcloneHelper(int argc, char **argv) {
  if (argc != 3 || std::strcmp(argv[1], kHelperArg) != 0) {
    return false;
  }
#ifdef Q_OS_WIN
  const DWORD pid = DWORD(std::strtoul(argv[2], nullptr, 10));
  FreeConsole(); // its own, if it was given one
  if (pid && AttachConsole(pid)) {
    // not for this process
    SetConsoleCtrlHandler([](DWORD) -> BOOL { return TRUE; }, TRUE);
    GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, 0);
    Sleep(100); // delivered before leaving the console
    FreeConsole();
  }
#endif
  return true;
}
