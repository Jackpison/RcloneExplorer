#pragma once

#include <QProcess>

// For the case that the app can't lock a vault itself, because it crashed or
// was ended in the Task Manager. The vault must not stay open then.
namespace VaultGuard {

// Call before start(): the process is ended when this program ends, however
// that happens.
void endWithApp(QProcess *process);

// Windows Explorer is not told that a drive is gone when its program was
// ended, and goes on showing it with a red cross. So the drives of open vaults
// are written down, and Explorer is told when one is forgotten: when its vault
// is closed, or at the next start if the app was ended before that.
void rememberDrive(const QString &drive); // "V:"
void forgetDrive(const QString &drive);
void clearDeadDrives();

} // namespace VaultGuard
