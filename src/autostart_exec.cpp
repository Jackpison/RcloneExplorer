// The quoting part of autostart.cpp, on its own so the tests can use it
// without the rest of the app.
#include "autostart.h"

namespace Autostart {

QString desktopExec(const QString &program, const QStringList &args) {
  QStringList parts;
  for (const QString &arg : QStringList{program} + args) {
    // "%" would have to be written "%%", which GLib-based desktops then fail
    // to find the program by; such a folder name is too rare to matter.
    if (arg.isEmpty() || arg.contains('\n') || arg.contains('\r') ||
        arg.contains('%')) {
      return {};
    }
    // Every argument is put in double quotes; inside them ", `, $ and \ get
    // a backslash.
    QString quoted;
    for (const QChar c : arg) {
      if (c == '"' || c == '`' || c == '$' || c == '\\') {
        quoted += '\\';
      }
      quoted += c;
    }
    parts << '"' + quoted + '"';
  }
  // The value itself is a desktop-file string, where "\" is written "\\".
  QString line = parts.join(' ');
  line.replace('\\', QStringLiteral("\\\\"));
  return line;
}

} // namespace Autostart
