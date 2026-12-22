#pragma once

#include <QProcess>

// Asks a running rclone to stop, so it can remove what it was half way
// through (a "<name>.<id>.partial" file), and ends it by force when it has not
// stopped after a few seconds. Does not wait.
void StopRclone(QProcess *process);

// Call first in main(). True when this start was only StopRclone's helper
// (Windows), which has then done its work: return from main().
bool StopRcloneHelper(int argc, char **argv);
