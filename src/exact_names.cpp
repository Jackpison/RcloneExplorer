#include "exact_names.h"

#ifdef Q_OS_UNIX
#include <QStandardPaths>
#include <csignal>
#include <memory>
#include <unistd.h>
#include <vector>

extern char **environ;

namespace {
// What execve() wants: pointers to texts that end in a zero, then a null.
class CStrings {
public:
  explicit CStrings(const QStringList &list) {
    mTexts.reserve(size_t(list.size()));
    for (const QString &s : list) {
      mTexts.push_back(s.toUtf8());
    }
    for (QByteArray &b : mTexts) {
      mPointers.push_back(b.data());
    }
    mPointers.push_back(nullptr);
  }
  Q_DISABLE_COPY(CStrings)
  char *const *data() const { return mPointers.data(); }

private:
  std::vector<QByteArray> mTexts;
  std::vector<char *> mPointers;
};

bool plain(const QStringList &list) {
  return std::all_of(list.begin(), list.end(), [](const QString &s) {
    return std::all_of(s.begin(), s.end(), [](QChar c) { return c.unicode() < 128; });
  });
}
} // namespace

void KeepExactArguments(QProcess *process) {
  QObject::connect(process, &QProcess::stateChanged, process, [process](QProcess::ProcessState now) {
    if (now != QProcess::Starting) {
      return;
    }
    process->setChildProcessModifier({});
    if (plain(process->arguments())) {
      return; // nothing that could be rewritten
    }
    QString program = process->program();
    if (!program.contains('/')) {
      program = QStandardPaths::findExecutable(program);
    }
    // everything is prepared here: the new process may only make system calls
    // before it becomes rclone
    const auto args = std::make_shared<CStrings>(QStringList(program) + process->arguments());
    const QProcessEnvironment env = process->processEnvironment();
    const auto variables =
        env.inheritsFromParent() ? nullptr : std::make_shared<CStrings>(env.toStringList());
    process->setChildProcessModifier([args, variables]() {
      ::signal(SIGPIPE, SIG_DFL); // Qt ignores it in the app, and this would be inherited
      ::execve(args->data()[0], args->data(), variables ? variables->data() : environ);
      // still here: it could not be started. Qt tries as well, and reports why.
    });
  });
}
#else
void KeepExactArguments(QProcess *) {}
#endif
