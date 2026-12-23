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
constexpr const char *kBreakArg = "--stop-rclone";  // Ctrl+Break
constexpr const char *kCtrlCArg = "--interrupt-tool"; // Ctrl+C

void stop(QProcess *process, int graceMs, const char *helperArg) {
  if (!process || process->state() == QProcess::NotRunning) {
    return;
  }
  const qint64 pid = process->processId();
#ifdef Q_OS_WIN
  // Windows has no "please stop" for a program without a window, except
  // Ctrl+Break (or Ctrl+C) in its console. Sending that means joining the console, and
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
                                           {QString::fromLatin1(helperArg), QString::number(pid)})) {
    process->kill();
    return;
  }
#else
  if (pid > 0) {
    ::kill(pid_t(pid), SIGCONT); // a paused transfer can't act on the request
  }
  Q_UNUSED(helperArg);
  process->terminate();
#endif
  QPointer<QProcess> p(process);
  QTimer::singleShot(graceMs, process, [p]() {
    if (p && p->state() != QProcess::NotRunning) {
      p->kill();
    }
  });
}

} // namespace

void StopRclone(QProcess *process, int graceMs) { stop(process, graceMs, kBreakArg); }

void StopJavaTool(QProcess *process, int graceMs) { stop(process, graceMs, kCtrlCArg); }

bool StopRcloneHelper(int argc, char **argv) {
  const bool ctrlC = argc == 3 && std::strcmp(argv[1], kCtrlCArg) == 0;
  if (!ctrlC && (argc != 3 || std::strcmp(argv[1], kBreakArg) != 0)) {
    return false;
  }
#ifdef Q_OS_WIN
  const DWORD pid = DWORD(std::strtoul(argv[2], nullptr, 10));
  FreeConsole(); // its own, if it was given one
  if (pid && AttachConsole(pid)) {
    // not for this process
    SetConsoleCtrlHandler([](DWORD) -> BOOL { return TRUE; }, TRUE);
    GenerateConsoleCtrlEvent(ctrlC ? CTRL_C_EVENT : CTRL_BREAK_EVENT, 0);
    Sleep(100); // delivered before leaving the console
    FreeConsole();
  }
#endif
  return true;
}
