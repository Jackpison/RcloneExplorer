#pragma once

#include <QString>

namespace Home {

// True when rclone's error says the sign-in is no longer valid (an expired or
// revoked token), not when the network is simply down.
bool looksSignedOut(const QString &rcloneError);

namespace Pins {
// "remote:a/b" -> remote "remote", path "a/b"; false for anything else
// (an odd remote name, "..", an empty part, a line break, the remote's top).
bool split(const QString &entry, QString *remote, QString *path);
} // namespace Pins

} // namespace Home
