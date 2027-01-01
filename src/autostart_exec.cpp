// The parts of autostart.cpp that only think, on their own so the tests can use it
// without the rest of the app.
#include "autostart.h"

namespace Autostart {

QString startNote(const QString &version, const QString &program) {
  return version + ' ' + program;
}

bool takesOver(const QString &before, bool beforeExists, const QString &note,
               const QString &self, const QString &version) {
  if (before == self) {
    return false;
  }
  const QString noted = note.section(' ', 0, 0);
  if (!beforeExists || note != startNote(noted, before)) {
    return true;
  }
  return QVersionNumber::fromString(noted) < QVersionNumber::fromString(version);
}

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

QByteArray launchAgent(const QString &app, const QStringList &args) {
  // through `open`, so it starts just as from the Finder; -g: in the background
  QString list;
  for (const QString &arg : QStringList{"/usr/bin/open", "-g", app, "--args"} + args) {
    list += "    <string>" + arg.toHtmlEscaped() + "</string>\n";
  }
  return QStringLiteral(
             "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
             "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
             "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
             "<plist version=\"1.0\">\n"
             "<dict>\n"
             "  <key>Label</key>\n"
             "  <string>io.github.jackpison.RcloneExplorer</string>\n"
             "  <key>ProgramArguments</key>\n"
             "  <array>\n")
             .toUtf8() +
         list.toUtf8() +
         "  </array>\n"
         "  <key>RunAtLoad</key>\n"
         "  <true/>\n"
         "</dict>\n"
         "</plist>\n";
}

} // namespace Autostart
