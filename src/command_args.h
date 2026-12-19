#pragma once

#include <QProcess>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

// Splits a user-typed options field ("--vfs-cache-mode full --foo \"a b\"")
// into arguments. Quotes keep spaces together and repeated spaces never
// produce empty arguments (QString::split(' ') did both wrong).
inline QStringList splitArguments(const QString &text) {
  const QString trimmed = text.trimmed();
  if (trimmed.isEmpty()) {
    return {};
  }
  return QProcess::splitCommand(trimmed);
}

// The reverse of splitArguments: arguments joined so that splitArguments
// gives them back unchanged (QProcess::splitCommand understands double
// quotes, and triple quotes for a literal one).
inline QString joinArguments(const QStringList &args) {
  QStringList out;
  for (const QString &a : args) {
    if (!a.isEmpty() && !a.contains(QRegularExpression(R"([\s"])"))) {
      out << a;
      continue;
    }
    QString q = a;
    q.replace('"', QStringLiteral("\"\"\""));
    out << '"' + q + '"';
  }
  return out.join(' ');
}

// One argument as it must be typed in this system's terminal: quoted when it
// holds spaces or characters the shell would act on (for "Copy command").
inline QString shellQuote(const QString &arg) {
#ifdef Q_OS_WIN
  // cmd.exe and PowerShell: double quotes with CommandLineToArgvW backslash rules
  if (!arg.isEmpty() && !arg.contains(QRegularExpression(R"([\s"&|<>^%!$`';(){}])"))) {
    return arg;
  }
  QString out;
  out.reserve(arg.size() + 2);
  out.append('"');
  int backslashes = 0;
  for (const QChar ch : arg) {
    if (ch == '\\') {
      ++backslashes;
    } else if (ch == '"') {
      out.append(QString(backslashes * 2 + 1, '\\'));
      out.append('"');
      backslashes = 0;
    } else {
      if (backslashes > 0) {
        out.append(QString(backslashes, '\\'));
        backslashes = 0;
      }
      out.append(ch);
    }
  }
  if (backslashes > 0) {
    out.append(QString(backslashes * 2, '\\'));
  }
  out.append('"');
  return out;
#else
  // POSIX shells: single quotes, with inner single quotes closed and reopened
  if (!arg.isEmpty() && !arg.contains(QRegularExpression(R"([^A-Za-z0-9_@%+=:,./-])"))) {
    return arg;
  }
  QString escaped = arg;
  escaped.replace('\'', "'\\''");
  return '\'' + escaped + '\'';
#endif
}

inline QString shellCommand(const QStringList &args) {
  QStringList quoted;
  for (const QString &a : args) {
    quoted << shellQuote(a);
  }
  return quoted.join(' ');
}
