#pragma once

#include <QProcess>

// Asks a running rclone to stop, so it can remove what it was half way
// through (a "<name>.<id>.partial" file), and ends it by force when it has not
// stopped after `graceMs`. Does not wait.
void StopRclone(QProcess *process, int graceMs = 4000);

// The same for a Java program, which on Windows stops for Ctrl+C and only
// prints its threads for the Ctrl+Break that rclone gets.
void StopJavaTool(QProcess *process, int graceMs);

// Call first in main(). True when this start was only the helper of these
// (Windows), which has then done its work: return from main().
bool StopRcloneHelper(int argc, char **argv);
