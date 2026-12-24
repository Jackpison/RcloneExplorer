#include "vault.h"

namespace Vault {

Kind kindOf(const QStringList &names) {
  if (names.contains(QLatin1String("vault.cryptomator"))) {
    return Kind::Vault;
  }
  return names.contains(QLatin1String("masterkey.cryptomator")) ? Kind::Old : Kind::None;
}

Config readConfig(const QByteArray &token) {
  Config c;
  const QList<QByteArray> parts = token.trimmed().split('.');
  if (token.size() > 64 * 1024 || parts.size() != 3) {
    return c;
  }
  auto part = [&parts](int i) {
    const auto raw = QByteArray::fromBase64Encoding(
        parts[i], QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors);
    return raw ? QJsonDocument::fromJson(*raw).object() : QJsonObject();
  };
  const QJsonObject header = part(0), body = part(1);
  c.format = body.value("format").toInt();
  const QString key = header.value("kid").toString();
  c.hub = key.startsWith(QLatin1String("hub+"));
  c.ok = c.format > 0 && !key.isEmpty();
  return c;
}

QUrl Package::url() const {
  return QUrl(QStringLiteral("https://github.com/cryptomator/cli/releases/download/%1/%2")
                  .arg(version, file));
}

Package package(const QString &platform) {
  static const QString version = QStringLiteral("0.7.1");
  struct Row {
    const char *platform, *name, *sha256;
    qint64 size;
  };
  static const Row rows[] = {
      {"windows-amd64", "win-x64",
       "1ebefd92fa95000aa5ad735c5c2ae7e778806caa9f3dc223ab5bcef87ae40446", 42805094},
      {"linux-amd64", "linux-x64",
       "770338fea215c48a0e914a5d838054a55f74139867cef9e256e0f3800855480d", 45476543},
      {"linux-arm64", "linux-aarch64",
       "f55ec8b88b8d3dd3fe7487048059a7b57de0416dcf96de47e68a0ab67119192c", 44616213},
      {"osx-amd64", "mac-x64",
       "64ab9f9f4324652b55f6d34b2b879978f548a6c1fbda9b6e47e34b91719fbbcb", 41704771},
      {"osx-arm64", "mac-arm64",
       "bc70b0826f66059419ab60b79e7e3629459fae1fa39df0f8c0cf0f555a732a1e", 40674110},
  };
  for (const Row &r : rows) {
    if (platform == QLatin1String(r.platform)) {
      return {version, QStringLiteral("cryptomator-cli-%1-%2.zip").arg(version, r.name), r.sha256,
              r.size};
    }
  }
  return {};
}

QString programInPackage() {
#ifdef Q_OS_WIN
  return QStringLiteral("cryptomator-cli/cryptomator-cli.exe");
#elif defined(Q_OS_MACOS)
  return QStringLiteral("cryptomator-cli.app/Contents/MacOS/cryptomator-cli");
#else
  return QStringLiteral("cryptomator-cli/bin/cryptomator-cli");
#endif
}

QString mounterFrom(const QString &listOutput, bool mac) {
  static const QRegularExpression fuse(
      QStringLiteral(R"(^org\.cryptomator\.frontend\.fuse\.mount\.[A-Za-z0-9]+$)"));
  static const QRegularExpression webdav(
      QStringLiteral(R"(^org\.cryptomator\.frontend\.webdav\.mount\.Mac[A-Za-z0-9]+$)"));
  const QRegularExpression &name = mac ? webdav : fuse;
  for (const QString &line : listOutput.split('\n')) {
    if (name.match(line.trimmed()).hasMatch()) {
      return line.trimmed();
    }
  }
  return {};
}

QString placeOnMac(const QString &output) {
  static const QRegularExpression said(
      QStringLiteral(R"(mounted vault successfully to (file:/\S+)\s*\n)"));
  const QString place = QDir::cleanPath(QUrl(said.match(output).captured(1)).toLocalFile());
  return place.startsWith(QLatin1String("/Volumes/")) ? place : QString();
}

QStringList unlockArgs(const QString &mounter, const QString &mountPoint,
                       const QString &volumeName, const QString &vaultFolder) {
  // the vault's path is always absolute, so it is never read as an option
  QStringList args{"unlock", "--password:stdin", "--mounter=" + mounter};
  if (!mountPoint.isEmpty()) {
    args << "--mountPoint=" + mountPoint;
#ifdef Q_OS_WIN
    // File Explorer shows this next to the name; without it, a long random code
    args << "--volumeId=Vault-" + mountPoint.left(1);
#endif
  }
  return args << "--volumeName=" + volumeName << vaultFolder;
}

QProcessEnvironment toolEnvironment(QProcessEnvironment env) {
  for (const char *name : {"JAVA_TOOL_OPTIONS", "_JAVA_OPTIONS", "JDK_JAVA_OPTIONS"}) {
    env.remove(QLatin1String(name));
  }
  return env;
}

bool saysOpened(const QString &line) {
  return line.contains(QLatin1String("Unlocked and mounted vault successfully"));
}

Problem problemIn(const QString &output) {
  static const QList<std::pair<const char *, Problem>> known = {
      {"InvalidPassphraseException", Problem::WrongPassword},
      {"VaultVersionMismatchException", Problem::Unsupported},
      {"UnsupportedVaultFormatException", Problem::Unsupported},
      {"VaultKeyInvalidException", Problem::Damaged},
      {"VaultConfigLoadException", Problem::Damaged},
      {"MasterkeyLoadingFailedException", Problem::Damaged},
      {"MountFailedException", Problem::NoDrive},
      {"FuseMountFailedException", Problem::NoDrive},
  };
  for (const auto &[text, problem] : known) {
    if (output.contains(QLatin1String(text))) {
      return problem;
    }
  }
  return output.trimmed().isEmpty() ? Problem::None : Problem::Other;
}

QString firstError(const QString &output) {
  static const QRegularExpression exception(
      QStringLiteral(R"(^(?:Caused by: )?(?:[a-z][A-Za-z0-9_]*\.)+[A-Z][A-Za-z0-9_$]*(?:: )?)"));
  for (QString line : output.split('\n')) {
    line = line.trimmed();
    if (line.isEmpty() || line.startsWith(QLatin1String("at ")) ||
        line.startsWith(QLatin1String("Enter value for")) ||
        line.startsWith(QLatin1String("Picked up"))) {
      continue;
    }
    if (line.startsWith(QLatin1String("The service ")) || line.contains(QLatin1String(" INFO "))) {
      continue; // WinFsp and the tool say what they do, not what is wrong
    }
    line.remove(exception);
    if (!line.isEmpty()) {
      return line.left(300);
    }
  }
  return {};
}

int uploadsLeft(const QJsonObject &stats) {
  const QJsonObject cache = stats.value("diskCache").toObject();
  if (!cache.contains("uploadsInProgress") || !cache.contains("uploadsQueued")) {
    return -1;
  }
  return qMax(0, cache.value("uploadsInProgress").toInt()) +
         qMax(0, cache.value("uploadsQueued").toInt());
}

QStringList createArgs(const QString &vaultFolder) {
  return {QStringLiteral("create"), QStringLiteral("--password:stdin"), vaultFolder};
}

bool isGoodName(const QString &name) {
  const auto odd = [](QChar c) {
    return c.category() == QChar::Other_Control || QStringLiteral("/\\:*?\"<>|").contains(c);
  };
  return !name.isEmpty() && name.size() <= 100 && name == name.trimmed() &&
         !name.startsWith('.') && !name.endsWith('.') &&
         std::none_of(name.cbegin(), name.cend(), odd);
}

Strength strengthOf(const QString &password) {
  if (password.size() < kShortestPassword) {
    return Strength::Weak;
  }
  // a word everyone tries first counts like one letter
  QString rest = password.toLower();
  for (const char *common : {"password", "passwort", "cryptomator", "qwerty", "qwertz", "azerty",
                             "asdf", "letmein", "welcome", "iloveyou", "admin", "secret",
                             "dragon", "monkey", "football"}) {
    rest.replace(QLatin1String(common), QStringLiteral("x"));
  }
  // "aaaa", "1234" and "dcba" add nothing after their first two letters
  double letters = 0;
  int same = 0, step = 0;
  for (qsizetype i = 0; i < rest.size(); ++i) {
    const int now = i > 0 ? rest[i].unicode() - rest[i - 1].unicode() : 99;
    same = now == step && qAbs(now) <= 1 ? same + 1 : 0;
    step = now;
    letters += same > 0 ? 0.1 : 1;
  }
  int kinds = 0;
  const auto has = [&password](auto f) {
    return std::any_of(password.cbegin(), password.cend(), f);
  };
  kinds += has([](QChar c) { return c.isLower(); }) ? 26 : 0;
  kinds += has([](QChar c) { return c.isUpper(); }) ? 26 : 0;
  kinds += has([](QChar c) { return c.isDigit(); }) ? 10 : 0;
  kinds += has([](QChar c) { return !c.isLetterOrNumber(); }) ? 30 : 0;
  kinds += has([](QChar c) { return c.unicode() > 127; }) ? 60 : 0;
  // no more letters than there are different ones, twice over
  const QSet<QChar> different(rest.cbegin(), rest.cend());
  letters = std::min(letters, different.size() * 2.0);
  const double bits = letters * std::log2(std::max(kinds, 10));
  return bits < 36 ? Strength::Weak
         : bits < 55 ? Strength::Fair
         : bits < 75 ? Strength::Good
                     : Strength::Strong;
}

QStringList rememberedVaults(const QStringList &saved) {
  constexpr int kMost = 100;
  QStringList out;
  for (const QString &vault : saved) {
    const auto odd = [](QChar c) { return c.category() == QChar::Other_Control; };
    if (vault.indexOf(':') <= 0 || vault.size() > 4096 ||
        std::any_of(vault.cbegin(), vault.cend(), odd) ||
        vault.section(':', 1).split('/').contains(QLatin1String("..")) || out.contains(vault)) {
      continue;
    }
    out << vault;
    if (out.size() == kMost) {
      break;
    }
  }
  return out;
}

QString volumeName(const QString &folder) {
  QString name = folder;
  while (name.endsWith('/')) {
    name.chop(1);
  }
  name = name.section('/', -1);
  QString out;
  for (const QChar c : name) {
    out += c.isLetterOrNumber() || QStringLiteral(" -_.()").contains(c) ? c : QChar('_');
  }
  out = out.trimmed().left(30).trimmed(); // Windows shows at most 32
  while (out.startsWith('.') || out.startsWith('-')) {
    out.remove(0, 1);
  }
  while (out.endsWith('.') || out.endsWith(' ')) {
    out.chop(1);
  }
  return out.isEmpty() ? QStringLiteral("Vault") : out;
}

} // namespace Vault
