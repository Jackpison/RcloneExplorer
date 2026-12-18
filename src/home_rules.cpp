#include "home_rules.h"

#include <QRegularExpression>

// Small checks used by Home, kept apart from its widgets so they can be tested.

namespace Home {

bool looksSignedOut(const QString &rcloneError) {
  // What rclone and the services say when a token can't be refreshed. A
  // timeout or a DNS error is not among them: the card should not ask
  // someone to sign in again because their Wi-Fi dropped.
  static const char *const kSigns[] = {
      "invalid_grant",          "token expired",        "token has been expired",
      "couldn't fetch token",   "failed to refresh",    "empty token",
      "unauthorized_client",    "invalid_client",       "token is expired",
      "expired_token",          "refresh token",        "re-authenticate",
      "config reconnect",       "401 unauthorized",     "error 401",
      "invalidauthenticationtoken"};
  const QString e = rcloneError.toLower();
  for (const char *s : kSigns) {
    if (e.contains(QLatin1String(s))) {
      return true;
    }
  }
  return false;
}

namespace Pins {
namespace {
// rclone remote names: letters, digits, "_", "-", ".", "+", "@" and spaces
bool validRemote(const QString &r) {
  static const QRegularExpression re(
      QRegularExpression::anchoredPattern(QStringLiteral(R"([\w.+@\- ]{1,100})")),
      QRegularExpression::UseUnicodePropertiesOption);
  return re.match(r).hasMatch() && !r.startsWith(QLatin1Char('-')) &&
         !r.startsWith(QLatin1Char(' '));
}
} // namespace

bool split(const QString &entry, QString *remote, QString *path) {
  const qsizetype colon = entry.indexOf(QLatin1Char(':'));
  if (colon <= 0 || entry.size() > 1100) {
    return false;
  }
  const QString r = entry.left(colon);
  QString pth = entry.mid(colon + 1);
  if (!validRemote(r) || pth.contains(QChar('\n')) || pth.contains(QChar('\0'))) {
    return false;
  }
  while (pth.endsWith(QLatin1Char('/'))) {
    pth.chop(1);
  }
  if (pth.isEmpty()) {
    return false; // the top of a remote is its card already
  }
  for (const QString &part : pth.split(QLatin1Char('/'))) {
    if (part.isEmpty() || part == QLatin1String("..")) {
      return false;
    }
  }
  if (remote) {
    *remote = r;
  }
  if (path) {
    *path = pth;
  }
  return true;
}
} // namespace Pins
} // namespace Home
