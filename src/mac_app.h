#pragma once

#include <QtCore>
#include <functional>

// What only a Mac app has to do. Not part of the Windows and Linux builds.
namespace MacApp {

// Calls `quit` when macOS asks the app to end (the Dock's Quit, logging out),
// which returns whether it may, and `reopen` when the user comes back to the
// app (a click on its Dock icon).
void watch(QObject *owner, std::function<bool()> quit, std::function<void()> reopen);

// Runs `command` in a new Terminal window and calls `done` once it has ended.
// false: it could not be started.
bool runInTerminal(const QStringList &command, QObject *owner, std::function<void()> done);

} // namespace MacApp
