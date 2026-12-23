#include "mac_app.h"
#include "command_args.h"
#include "pch.h"

namespace MacApp {

namespace {
class QuitFilter : public QObject {
public:
  QuitFilter(QObject *owner, std::function<bool()> quit) : QObject(owner), mQuit(std::move(quit)) {}

protected:
  bool eventFilter(QObject *, QEvent *e) override {
    if (e->type() == QEvent::Quit && !mQuit()) {
      e->ignore(); // the user chose to keep it running
      return true;
    }
    return false;
  }

private:
  std::function<bool()> mQuit;
};
} // namespace

void watch(QObject *owner, std::function<bool()> quit, std::function<void()> reopen) {
  qApp->installEventFilter(new QuitFilter(owner, std::move(quit)));
  // the app also becomes active while it starts, which is no request to show
  // the window: started at login, it stays in the menu bar
  auto started = std::make_shared<QElapsedTimer>();
  started->start();
  QObject::connect(qApp, &QGuiApplication::applicationStateChanged, owner,
                   [started, reopen = std::move(reopen)](Qt::ApplicationState state) {
                     if (state == Qt::ApplicationActive && started->elapsed() > 3000) {
                       reopen();
                     }
                   });
}

bool runInTerminal(const QStringList &command, QObject *owner, std::function<void()> done) {
  // A small script in a new folder that only this user can open. Terminal runs
  // it because of its name; when the command ends, the script removes the
  // folder, which is how the app notices.
  QTemporaryDir dir(QDir(QDir::tempPath()).filePath("rclone-explorer-XXXXXX"));
  if (!dir.isValid()) {
    return false;
  }
  const QString folder = dir.path();
  const QString path = QDir(folder).filePath("rclone config.command");
  QFile f(path);
  if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
    return false;
  }
  const QString text = "#!/bin/sh\n"
                       "trap " + shellQuote("rm -rf " + shellQuote(folder)) + " EXIT\n"
                       "trap 'exit 1' HUP INT TERM\n"
                       "clear\n" +
                       shellCommand(command) + "\n"
                       "echo\n"
                       "echo 'Done. You can close this window.'\n";
  const QByteArray bytes = text.toUtf8();
  if (f.write(bytes) != bytes.size() || !f.flush() ||
      !f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner)) {
    return false;
  }
  f.close();
  auto *watcher = new QFileSystemWatcher({folder}, owner);
  QObject::connect(watcher, &QFileSystemWatcher::directoryChanged, owner,
                   [watcher, folder, done = std::move(done)]() {
                     if (!QFileInfo::exists(folder)) {
                       watcher->disconnect();
                       watcher->deleteLater();
                       done();
                     }
                   });
  if (!QProcess::startDetached("/usr/bin/open", {path})) {
    delete watcher;
    return false;
  }
  dir.setAutoRemove(false); // the script does it
  return true;
}

} // namespace MacApp
