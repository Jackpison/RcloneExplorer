#pragma once

#include <QProcess>

// Qt rewrites every argument of a program on macOS into the decomposed form of
// Unicode ("ü" becomes "u" and two dots), the way old Mac disks stored names.
// A cloud keeps "ü" as it was, so rclone would not find "Fotos für".
//
// From now on `process` starts with its arguments exactly as they are.
void KeepExactArguments(QProcess *process);
