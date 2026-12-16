#include "remote_setup.h"

#include <QHash>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>

namespace RemoteSetup {

namespace {

Option readOption(const QJsonObject &o) {
  Option r;
  r.name = o.value("Name").toString();
  r.help = o.value("Help").toString();
  r.type = o.value("Type").toString();
  r.defaultStr = o.value("DefaultStr").toString();
  r.provider = o.value("Provider").toString();
  r.required = o.value("Required").toBool();
  r.password = o.value("IsPassword").toBool();
  r.advanced = o.value("Advanced").toBool();
  // rclone's OptionHideConfigurator is bit 1: not asked during setup
  r.hidden = (o.value("Hide").toInt() & 1) != 0;
  r.exclusive = o.value("Exclusive").toBool();
  const QJsonArray examples = o.value("Examples").toArray();
  for (const QJsonValue &v : examples) {
    const QJsonObject e = v.toObject();
    Example ex;
    ex.value = e.value("Value").toString();
    ex.help = e.value("Help").toString();
    ex.provider = e.value("Provider").toString();
    r.examples << ex;
  }
  return r;
}

const QHash<QString, QString> &names() {
  static const QHash<QString, QString> n = {
      {"drive", "Google Drive"},
      {"onedrive", "OneDrive"},
      {"dropbox", "Dropbox"},
      {"pcloud", "pCloud"},
      {"box", "Box"},
      {"mega", "MEGA"},
      {"protondrive", "Proton Drive"},
      {"koofr", "Koofr"},
      {"google photos", "Google Photos"},
      {"s3", "S3 storage"},
      {"jottacloud", "Jottacloud"},
      {"sftp", "SFTP"},
      {"ftp", "FTP"},
      {"webdav", "WebDAV"},
      {"smb", "Windows share (SMB)"},
      {"iclouddrive", "iCloud Drive"},
      {"b2", "Backblaze B2"},
      {"azureblob", "Azure Blob Storage"},
      {"azurefiles", "Azure Files"},
      {"google cloud storage", "Google Cloud Storage"},
      {"local", "Folder on this computer"},
      {"crypt", "Encrypt another remote (crypt)"},
  };
  return n;
}

// rclone's own rule for remote names (fspath.configNameRe)
const QRegularExpression &nameRule() {
  static const QRegularExpression re(
      QStringLiteral("^[\\w\\p{L}\\p{N}.+@]+(?:[ -]+[\\w\\p{L}\\p{N}.+@-]+)*$"),
      QRegularExpression::UseUnicodePropertiesOption);
  return re;
}

} // namespace

QList<Provider> parseProviders(const QJsonObject &answer) {
  QList<Provider> out;
  const QJsonArray list = answer.value("providers").toArray();
  for (const QJsonValue &v : list) {
    const QJsonObject p = v.toObject();
    Provider r;
    r.name = p.value("Name").toString();
    if (r.name.isEmpty()) {
      continue;
    }
    r.description = p.value("Description").toString();
    const QJsonArray options = p.value("Options").toArray();
    for (const QJsonValue &o : options) {
      Option opt = readOption(o.toObject());
      if (!opt.name.isEmpty()) {
        r.options << opt;
      }
    }
    out << r;
  }
  return out;
}

QString displayName(const Provider &p) {
  const QString known = names().value(p.name);
  if (!known.isEmpty()) {
    return known;
  }
  QString d = p.description.simplified();
  const int including = d.indexOf(QLatin1String(" including "));
  if (including > 0) {
    d = d.left(including);
  }
  if (d.length() > 60) {
    d = d.left(57).trimmed() + QStringLiteral("…");
  }
  return d.isEmpty() ? p.name : d;
}

int searchScore(const QString &query, const QString &name, const QString &type,
                const QString &description) {
  const QString q = query.trimmed();
  if (q.isEmpty()) {
    return 0;
  }
  auto wordStart = [&q](const QString &s) {
    const QStringList words = s.split(QRegularExpression("[\\s()/,-]+"), Qt::SkipEmptyParts);
    for (const QString &w : words) {
      if (w.startsWith(q, Qt::CaseInsensitive)) {
        return true;
      }
    }
    return false;
  };
  if (name.startsWith(q, Qt::CaseInsensitive)) return 1;
  if (wordStart(name)) return 2;
  if (type.startsWith(q, Qt::CaseInsensitive)) return 3;
  if (name.contains(q, Qt::CaseInsensitive)) return 4;
  if (type.contains(q, Qt::CaseInsensitive)) return 5;
  if (wordStart(description)) return 6;
  if (description.contains(q, Qt::CaseInsensitive)) return 7;
  return -1;
}

QStringList popularTypes() {
  return {"drive",       "onedrive", "dropbox",       "pcloud", "box",        "mega",
          "protondrive", "koofr",    "google photos", "s3",     "jottacloud", "sftp"};
}

bool usesBrowserSignIn(const Provider &p) {
  for (const Option &o : p.options) {
    if (o.name == QLatin1String("token")) {
      return true;
    }
  }
  return false;
}

bool usesBrowserSignIn(const QString &type) {
  // the services whose setup keeps a token (rclone 1.76); used where the full
  // list is not at hand, e.g. to offer "Sign in again"
  static const QSet<QString> types = {
      "box",       "drive",      "dropbox",  "filefabric",   "google cloud storage",
      "google photos", "hidrive", "huaweidrive", "internxt", "jottacloud",
      "kdrive",    "linkbox",    "mailru",   "onedrive",     "pcloud",
      "pikpak",    "premiumizeme", "putio",  "shade",        "sharefile",
      "yandex",    "zoho"};
  return types.contains(type);
}

bool matchesProvider(const QString &spec, const QString &provider) {
  QString s = spec.trimmed();
  if (s.isEmpty()) {
    return true;
  }
  bool negate = false;
  if (s.startsWith('!')) {
    negate = true;
    s = s.mid(1);
  }
  bool listed = false;
  const QStringList parts = s.split(',', Qt::SkipEmptyParts);
  for (const QString &part : parts) {
    if (part.trimmed().compare(provider, Qt::CaseInsensitive) == 0) {
      listed = true;
      break;
    }
  }
  return negate ? !listed : listed;
}

QString otherValue() { return QStringLiteral("\x01other"); }

QList<Choice> choices(const Option &o, const QString &provider, int *selected) {
  QList<Choice> out;
  // Drive's access and the S3 provider: rclone's first example is what an
  // empty value means, and the other settings depend on the S3 provider
  const bool defaultIsFirst = o.name == QLatin1String("scope") ||
                              o.name == QLatin1String("provider");
  if (!o.required && !o.exclusive && o.defaultStr.isEmpty() && !defaultIsFirst) {
    out << Choice{QObject::tr("Default"), QString(), QObject::tr("Leave it to rclone")};
  }
  for (const Example &e : o.examples) {
    if (!matchesProvider(e.provider, provider)) {
      continue;
    }
    QString help = e.help.trimmed();
    const int nl = help.indexOf('\n');
    if (nl >= 0) {
      help = help.left(nl).trimmed();
    }
    QString text = help.isEmpty() ? e.value : help;
    if (!o.exclusive && !help.isEmpty() && !e.value.isEmpty() && e.value.length() <= 40 &&
        help.compare(e.value, Qt::CaseInsensitive) != 0) {
      text += QStringLiteral("  ·  ") + e.value; // a value people may need to recognise
    }
    if (e.value.isEmpty() && help.isEmpty()) {
      text = QObject::tr("Default");
    }
    out << Choice{text, e.value, e.help.trimmed()};
  }
  if (!o.exclusive) {
    out << Choice{QObject::tr("Other…"), otherValue(), QObject::tr("Type a value of your own")};
  }
  *selected = 0;
  for (int i = 0; i < out.size(); ++i) {
    if (out[i].value == o.defaultStr && out[i].value != otherValue()) {
      *selected = i;
      break;
    }
  }
  return out;
}

Place placeOf(const Option &o) {
  static const QSet<QString> internals = {"token", "auth_url", "token_url",
                                          "client_credentials"};
  static const QSet<QString> common = {
      "user",     "pass",   "password", "username", "port",           "host",
      "url",      "vendor", "scope",    "region",   "provider",       "access_key_id",
      "secret_access_key",  "endpoint", "2fa",      "apple_id",       "service",
      "key_file", "remote", "domain",   "share"};
  if (o.hidden || o.advanced || internals.contains(o.name)) {
    return Place::None;
  }
  if (o.required || common.contains(o.name)) {
    return Place::Main;
  }
  return Place::More;
}

QString checkName(const QString &name, const QStringList &existing) {
  if (name.isEmpty()) {
    return QObject::tr("Give the remote a name.");
  }
  if (name.trimmed() != name) {
    return QObject::tr("The name can't start or end with a space.");
  }
  if (name.length() > 100) {
    return QObject::tr("The name is too long.");
  }
  if (!nameRule().match(name).hasMatch()) {
    return QObject::tr("Use letters, numbers, spaces and . _ - + @ only, "
                       "and don't start with - .");
  }
  if (name.length() == 1 && name.at(0).isLetter()) {
    // on Windows rclone reads "D:" as the drive D
    return QObject::tr("Use at least two characters, so the name isn't read as a drive letter.");
  }
  for (const QString &e : existing) {
    if (e.compare(name, Qt::CaseInsensitive) == 0) {
      return QObject::tr("You already have a remote with this name.");
    }
  }
  return QString();
}

QString suggestName(const QString &base, const QStringList &existing) {
  QString clean;
  for (const QChar c : base) {
    if (c.isLetterOrNumber() || c == ' ' || c == '_' || c == '-' || c == '.' ||
        c == '+' || c == '@') {
      clean += c;
    }
  }
  clean = clean.simplified();
  while (clean.startsWith('-')) {
    clean = clean.mid(1).trimmed();
  }
  if (clean.length() > 40) {
    clean = clean.left(40).trimmed();
  }
  if (checkName(clean, {}).isEmpty() == false) {
    clean = QStringLiteral("remote");
  }
  if (checkName(clean, existing).isEmpty()) {
    return clean;
  }
  for (int i = 2; i < 1000; ++i) {
    const QString candidate = QStringLiteral("%1 %2").arg(clean).arg(i);
    if (checkName(candidate, existing).isEmpty()) {
      return candidate;
    }
  }
  return clean;
}

Step parseStep(const QJsonObject &answer) {
  Step s;
  if (answer.contains("error")) {
    s.kind = Step::Error;
    s.error = answer.value("error").toString().trimmed();
    if (s.error.isEmpty()) {
      s.error = QObject::tr("rclone could not finish the setup.");
    }
    return s;
  }
  s.state = answer.value("State").toString();
  const QJsonValue option = answer.value("Option");
  if (option.isObject()) {
    s.question = readOption(option.toObject());
    if (!s.question.name.isEmpty()) {
      s.kind = Step::Question;
      return s;
    }
  }
  s.kind = Step::Done;
  return s;
}

bool autoAnswer(const Option &q, bool signingInAgain, QString *answer) {
  if (q.name == QLatin1String("config_is_local")) {
    *answer = QStringLiteral("true");
    return true;
  }
  // signing in again means a new sign-in: PikPak and SugarSync ask first
  if (signingInAgain && (q.name == QLatin1String("config_refresh_token") ||
                         q.name == QLatin1String("consent_to_authorize") ||
                         q.name == QLatin1String("config_refresh"))) {
    *answer = QStringLiteral("true");
    return true;
  }
  // Questions rclone asks after signing in, with an answer that fits nearly
  // everyone. Anything else (a SharePoint site, a Shared Drive) is still
  // there in "Set up in rclone config".
  auto isChoice = [&q](const QString &v) {
    for (const Example &e : q.examples) {
      if (e.value == v) {
        return true;
      }
    }
    return false;
  };
  // OneDrive: "OneDrive Personal or Business". (Jottacloud's question has
  // the same name but is a real choice: always asked.)
  if (q.name == QLatin1String("config_type") && q.defaultStr == QLatin1String("onedrive") &&
      isChoice(q.defaultStr)) {
    *answer = q.defaultStr;
    return true;
  }
  if (q.name == QLatin1String("config_driveid")) {
    // A personal account also lists hidden system drives (long codes,
    // "Bundles_…", "ODCMetadataArchive"); the files are in the one named
    // "OneDrive". Asked only when that can't be told.
    if (!q.defaultStr.isEmpty() && isChoice(q.defaultStr)) {
      *answer = q.defaultStr;
      return true;
    }
    QStringList main;
    for (const Example &e : q.examples) {
      if (e.help.startsWith(QLatin1String("OneDrive ("))) {
        main << e.value;
      }
    }
    if (main.size() == 1) {
      *answer = main.first();
      return true;
    }
    if (q.examples.size() == 1) {
      *answer = q.examples.first().value; // the only drive this account has
      return true;
    }
    return false;
  }
  if (q.name == QLatin1String("config_drive_ok")) { // "Is that the right drive?"
    *answer = QStringLiteral("true");
    return true;
  }
  // Yes/no questions whose default nearly everyone wants: Google Drive "set
  // up as a Shared Drive?" (no; on signing in again: keep the one it has),
  // Zoho "change the root folder?" (signing in again: no), Jottacloud "use a
  // non-standard device?" (no: the storage the Jottacloud app shows).
  if ((q.name == QLatin1String("config_change_team_drive") ||
       q.name == QLatin1String("config_change_root") ||
       q.name == QLatin1String("config_non_standard")) &&
      (q.defaultStr == QLatin1String("true") || q.defaultStr == QLatin1String("false"))) {
    *answer = q.defaultStr;
    return true;
  }
  // Zoho: the workspace or team, when the account has only one
  if ((q.name == QLatin1String("config_workspace") ||
       q.name == QLatin1String("config_team_drive_id")) &&
      q.examples.size() == 1) {
    *answer = q.examples.first().value;
    return true;
  }
  return false;
}

QString signInLink(const QString &logLine) {
  // only rclone's own sign-in helper on this computer
  static const QRegularExpression re(
      QStringLiteral("(http://127\\.0\\.0\\.1:\\d{1,5}/auth\\?state=[A-Za-z0-9_\\-]+)"));
  const QRegularExpressionMatch m = re.match(logLine);
  return m.hasMatch() ? m.captured(1) : QString();
}

QString linkify(const QString &plain) {
  static const QRegularExpression url(QStringLiteral("https?://[^\\s<>\"']+"));
  QString out;
  int last = 0;
  auto it = url.globalMatch(plain);
  while (it.hasNext()) {
    const QRegularExpressionMatch m = it.next();
    QString link = m.captured(0);
    // a full stop or bracket after an address belongs to the sentence
    while (!link.isEmpty() && QStringLiteral(".,;:)]").contains(link.back())) {
      link.chop(1);
    }
    out += plain.mid(last, m.capturedStart(0) - last).toHtmlEscaped();
    const QString safe = link.toHtmlEscaped();
    out += QStringLiteral("<a href=\"%1\">%1</a>").arg(safe);
    last = m.capturedStart(0) + link.length();
  }
  out += plain.mid(last).toHtmlEscaped();
  out.replace('\n', QStringLiteral("<br>"));
  return out;
}

QJsonObject createRequest(const QString &name, const QString &type,
                          const QJsonObject &parameters) {
  return QJsonObject{{"name", name},
                     {"type", type},
                     {"parameters", parameters},
                     {"opt", QJsonObject{{"obscure", true}, {"nonInteractive", true}}}};
}

QJsonObject answerRequest(const QString &name, const QString &state, const QString &result) {
  return QJsonObject{{"name", name},
                     {"parameters", QJsonObject()},
                     {"opt", QJsonObject{{"obscure", true},
                                         {"nonInteractive", true},
                                         {"continue", true},
                                         {"state", state},
                                         {"result", result}}}};
}

QJsonObject signInAgainRequest(const QString &name) {
  return QJsonObject{{"name", name},
                     {"parameters", QJsonObject()},
                     {"opt", QJsonObject{{"obscure", true}, {"nonInteractive", true}}}};
}

} // namespace RemoteSetup
