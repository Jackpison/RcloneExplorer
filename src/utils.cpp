#include "utils.h"
#include "exact_names.h"
#include "legacy_ini.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QSaveFile>
#include <QTimer>
#include <climits>

static QString gRclone;
static QString gRcloneConf;
static QString gRclonePassword;

// Software versions comparison
// source: https://helloacm.com/how-to-compare-version-numbers-in-c/
std::vector<std::string> split(const std::string &s, char d) {
  std::vector<std::string> r;
  int j = 0;
  for (unsigned int i = 0; i < s.length(); i++) {
    if (s[i] == d) {
      r.push_back(s.substr(j, i - j));
      j = i + 1;
    }
  }
  r.push_back(s.substr(j));
  return r;
}

static unsigned long parseVersionPart(const std::string &part) {
  size_t i = 0;
  unsigned long value = 0;
  while (i < part.size() && part[i] >= '0' && part[i] <= '9') {
    const unsigned long digit = static_cast<unsigned long>(part[i] - '0');
    if (value > (ULONG_MAX - digit) / 10) {
      return ULONG_MAX;
    }
    value = value * 10 + digit;
    ++i;
  }
  return value;
}

unsigned int compareVersion(std::string version1, std::string version2) {
  auto v1 = split(version1, '.');
  auto v2 = split(version2, '.');
  unsigned int max = v1.size() > v2.size() ? v1.size() : v2.size();
  // pad the shorter version string
  if (v1.size() != max) {
    for (unsigned int i = max - v1.size(); i--;) {
      v1.push_back("0");
    }
  } else {
    for (unsigned int i = max - v2.size(); i--;) {
      v2.push_back("0");
    }
  }
  for (unsigned int i = 0; i < max; i++) {
    const unsigned long n1 = parseVersionPart(v1[i]);
    const unsigned long n2 = parseVersionPart(v2[i]);
    if (n1 > n2) {
      // version1 is higher than version2
      return 1;
    } else if (n1 < n2) {
      // version2 is higher than version1
      return 2;
    }
  }
  // the same versions
  return 0;
}

static QString GetIniFilename() {
#ifdef Q_OS_WIN
  QFileInfo applicationPath(qApp->applicationFilePath());
  return applicationPath.dir().filePath(applicationPath.baseName() + ".ini");
#elif defined(Q_OS_MACOS)
  return QString(); // an app bundle is not a folder to keep settings in
#else
  // Portable mode on Linux: the AppImage runtime sets XDG_CONFIG_HOME to
  // "<AppImage>.config" when that folder exists next to the AppImage.
  const QString xdg_config_home = qEnvironmentVariable("XDG_CONFIG_HOME");
  if (xdg_config_home.isEmpty()) {
    return QString(); // not portable (previously pointed at /rclone-browser/)
  }
  return xdg_config_home + "/rclone-browser/rclone-browser.ini";
#endif
}

bool IsPortableMode() {
  QString ini = GetIniFilename();
  QString xdg_config_home = qgetenv("XDG_CONFIG_HOME");
  QString appimage = qgetenv("APPIMAGE");

  // cut ".config" from $XDG_CONFIG_HOME
  // it should be the same as appimage if run from AppImage
  if (xdg_config_home.endsWith(QLatin1String(".config"))) {
    xdg_config_home.chop(7);
    if (!xdg_config_home.isEmpty() && !appimage.isEmpty() &&
        xdg_config_home == appimage) {
      return true;
    }
  }

  if (QFileInfo(ini).exists()) {

    return true;
  } else {
    return false;
  }

  //  return QFileInfo(ini).exists();
}

namespace {

// Portable ini, written in place.
//
// QSettings saves an ini by writing a new file and renaming it over the old
// one. That breaks a hard-linked ini, which is how Scoop keeps settings across
// updates: the app would keep working, but every change after the install
// would be lost on the next update. So QSettings works on a private copy in the
// temp folder, and whenever a settings object is done, the copy is written back
// into the real ini in place (same file, only when something changed). The ini
// format itself is still QSettings' own.

QString ShadowIniPath(const QString &ini) {
  const QByteArray id =
      QCryptographicHash::hash(QFileInfo(ini).absoluteFilePath().toUtf8(), QCryptographicHash::Sha1)
          .toHex()
          .left(16);
  // A folder only this user can open: on Linux /tmp is shared, and another
  // user could plant a copy there for the app to read (it names the rclone
  // program the app runs). On Windows the temp folder is the user's own.
  static const QString dir = [] {
#ifndef Q_OS_WIN
    for (auto location : {QStandardPaths::RuntimeLocation, QStandardPaths::GenericCacheLocation}) {
      const QString d = QStandardPaths::writableLocation(location);
      if (!d.isEmpty() && QDir().mkpath(d)) {
        return d;
      }
    }
    // neither exists: a new folder of this run, which only this user can open
    // (a fixed name in the shared temp folder could be created by anyone)
    static QTemporaryDir own(QDir(QDir::tempPath()).filePath("rclone-explorer-XXXXXX"));
    if (own.isValid()) {
      return own.path();
    }
#endif
    return QDir::tempPath();
  }();
  return QDir(dir).filePath("rclone-explorer-settings-" + QString::fromLatin1(id) + ".ini");
}

static QMutex &PortableIniMutex() {
  static QMutex mutex;
  return mutex;
}

static bool gShadowSeedOk = false;

QByteArray ReadAll(const QString &path, bool *ok = nullptr) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) {
    if (ok) {
      *ok = false;
    }
    return QByteArray();
  }
  const QByteArray data = f.readAll();
  if (ok) {
    *ok = (f.error() == QFileDevice::NoError);
  }
  return data;
}

// Overwrites `to` with the bytes of `from` without replacing the file itself.
void WriteInPlace(const QString &from, const QString &to) {
  QMutexLocker lock(&PortableIniMutex());
  bool readOk = false;
  const QByteArray data = ReadAll(from, &readOk);
  if (!readOk) {
    return;
  }
  if (QFileInfo::exists(to)) {
    bool existingOk = false;
    if (ReadAll(to, &existingOk) == data && existingOk) {
      return;
    }
  }
  QFile out(to);
  if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    if (out.write(data) != data.size() || !out.flush()) {
      qWarning("Cannot write the portable settings file");
    }
    out.close();
  }
}

class InPlaceIniSettings : public QSettings {
public:
  InPlaceIniSettings(const QString &shadow, const QString &ini, bool canWriteBack)
      : QSettings(shadow, QSettings::IniFormat), mIni(ini), mCanWriteBack(canWriteBack) {}
  ~InPlaceIniSettings() override {
    sync();
    if (mCanWriteBack && status() == QSettings::NoError) {
      WriteInPlace(fileName(), mIni);
    }
  }

private:
  QString mIni;
  bool mCanWriteBack;
};

} // namespace

std::unique_ptr<QSettings> GetSettings() {
  if (IsPortableMode()) {
    const QString ini = GetIniFilename();
    const QString shadow = ShadowIniPath(ini);
    QMutexLocker lock(&PortableIniMutex());
    static bool seeded = false; // refresh the copy from the real ini once per run
    static QString seededIni;
    if (!seeded || seededIni != ini) {
      seeded = true;
      seededIni = ini;
      gShadowSeedOk = false;
      QByteArray initial;
      bool sourceOk = true;
      if (QFileInfo::exists(ini)) {
        initial = ReadAll(ini, &sourceOk);
      }
      if (sourceOk) {
        QFile::remove(shadow);
        QFile out(shadow);
        if (out.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
          // for this user only before writing contents (may hold proxy password)
          out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
          if (out.write(initial) == initial.size() && out.flush()) {
            gShadowSeedOk = true;
          }
          out.close();
        }
        if (!gShadowSeedOk) {
          qWarning("Cannot create the settings copy");
        }
      } else {
        qWarning("Cannot read the portable settings file");
      }
    }
    return std::unique_ptr<QSettings>(
        new InPlaceIniSettings(shadow, ini, gShadowSeedOk));
  }
  return std::unique_ptr<QSettings>(new QSettings);
}

void ReadSettings(QSettings *settings, QObject *widget) {
  QString name = widget->objectName();
  if (!name.isEmpty() && settings->contains(name)) {
    if (QRadioButton *obj = qobject_cast<QRadioButton *>(widget)) {
      obj->setChecked(settings->value(name).toBool());
      return;
    }
    if (QCheckBox *obj = qobject_cast<QCheckBox *>(widget)) {
      obj->setChecked(settings->value(name).toBool());
      return;
    }
    if (QComboBox *obj = qobject_cast<QComboBox *>(widget)) {
      obj->setCurrentIndex(settings->value(name).toInt());
      return;
    }
    if (QSpinBox *obj = qobject_cast<QSpinBox *>(widget)) {
      obj->setValue(settings->value(name).toInt());
      return;
    }
    if (QLineEdit *obj = qobject_cast<QLineEdit *>(widget)) {
      obj->setText(settings->value(name).toString());
      return;
    }
    if (QPlainTextEdit *obj = qobject_cast<QPlainTextEdit *>(widget)) {
      int count = settings->beginReadArray(name);
      QStringList lines;
      lines.reserve(count);
      for (int i = 0; i < count; i++) {
        settings->setArrayIndex(i);
        lines.append(settings->value("value").toString());
      }
      settings->endArray();

      obj->setPlainText(lines.join('\n'));
      return;
    }
  }

  for (auto child : widget->children()) {
    ReadSettings(settings, child);
  }
}

void WriteSettings(QSettings *settings, QObject *widget) {
  QString name = widget->objectName();
  if (!name.isEmpty()) {
    if (QCheckBox *obj = qobject_cast<QCheckBox *>(widget)) {
      settings->setValue(name, obj->isChecked());
      return;
    }
    if (QComboBox *obj = qobject_cast<QComboBox *>(widget)) {
      settings->setValue(name, obj->currentIndex());
      return;
    }
    if (QSpinBox *obj = qobject_cast<QSpinBox *>(widget)) {
      settings->setValue(name, obj->value());
      return;
    }
    if (QLineEdit *obj = qobject_cast<QLineEdit *>(widget)) {
      if (obj->text().isEmpty()) {
        settings->remove(name);
      } else {
        settings->setValue(name, obj->text());
      }
      return;
    }
    if (QPlainTextEdit *obj = qobject_cast<QPlainTextEdit *>(widget)) {
      QString text = obj->toPlainText().trimmed();
      if (!text.isEmpty()) {
        QStringList lines = text.split('\n');
        settings->beginWriteArray(name, lines.size());
        for (int i = 0; i < lines.count(); i++) {
          settings->setArrayIndex(i);
          settings->setValue("value", lines[i]);
        }
        settings->endArray();
      } else {
        settings->remove(name);
      }
      return;
    }
  }

  for (auto child : widget->children()) {
    WriteSettings(settings, child);
  }
}

QStringList GetRcloneConf() {
  if (gRcloneConf.isEmpty()) {
    return QStringList();
  }

  QString conf = gRcloneConf;
  if (IsPortableMode() && QFileInfo(conf).isRelative()) {
#ifdef Q_OS_WIN
    conf = QDir(qApp->applicationDirPath()).filePath(conf);
#else
    QString xdg_config_home = qgetenv("XDG_CONFIG_HOME");
    conf = QDir(xdg_config_home + "/..").filePath(conf);
#endif
  }
  return QStringList() << "--config" << conf;
}

void SetRcloneConf(const QString &rcloneConf) { gRcloneConf = rcloneConf; }

QString GetRclone() {
  QString rclone = gRclone;
  if (IsPortableMode() && QFileInfo(rclone).isRelative()) {
#ifdef Q_OS_WIN
    rclone = QDir(qApp->applicationDirPath()).filePath(rclone);
#else
    QString xdg_config_home = qgetenv("XDG_CONFIG_HOME");
    rclone = QDir(xdg_config_home + "/..").filePath(rclone);
#endif
  }

  return rclone;
}

void SetRclone(const QString &rclone) { gRclone = rclone.trimmed(); }

bool IsFlatpak() { return !qEnvironmentVariableIsEmpty("FLATPAK_ID"); }

bool WinFspInstalled() {
#if defined(Q_OS_WIN)
  // WinFsp's installer writes its folder to the 32-bit registry view, where
  // rclone looks for it too
  QSettings reg("HKEY_LOCAL_MACHINE\\SOFTWARE\\WinFsp", QSettings::Registry32Format);
  QStringList dirs;
  const QString dir = reg.value("InstallDir").toString();
  if (!dir.isEmpty()) {
    dirs << dir;
  }
  const QString pf86 = qEnvironmentVariable("ProgramFiles(x86)");
  if (!pf86.isEmpty()) {
    dirs << pf86 + "/WinFsp";
  }
  for (const QString &d : dirs) {
    if (QFileInfo::exists(d + "/bin/winfsp-x64.dll")) {
      return true;
    }
  }
  return false;
#else
  return true;
#endif
}

QString ForMessage(const QString &text) {
  // Message boxes only wrap at spaces: a longer stretch without one would be
  // cut off at the edge, so it is shortened in the middle, keeping its start
  // and its end (the extension, the last folder).
  constexpr int kKeep = 24;
  QString out;
  for (const QString &word : text.split(' ')) {
    if (!out.isEmpty()) {
      out += ' ';
    }
    out += word.size() > 2 * kKeep + 1 ? word.left(kKeep) + QChar(0x2026) + word.right(kKeep)
                                       : word;
  }
  return out;
}

void UseRclonePassword(QProcess *process) {
#ifdef Q_OS_MACOS
  KeepExactArguments(process);
#endif
  if (!gRclonePassword.isEmpty()) {
    QProcessEnvironment env = process->processEnvironment().isEmpty()
                                  ? QProcessEnvironment::systemEnvironment()
                                  : process->processEnvironment();
    env.insert("RCLONE_CONFIG_PASS", gRclonePassword);
    process->setProcessEnvironment(env);
  }
}

void SetRclonePassword(const QString &rclonePassword) {
  gRclonePassword = rclonePassword;
}

QStringList GetDriveSharedWithMe() {
  auto settings = GetSettings();
  bool driveShared = settings->value("Settings/driveShared", false).toBool();
  QStringList driveSharedOption;
  if (driveShared) {
    driveSharedOption << "--drive-shared-with-me";
  }
  return driveSharedOption;
}

RcloneCommands::TransferDefaults GetTransferDefaults() {
  auto settings = GetSettings();
  RcloneCommands::TransferDefaults d;
  d.transfers = qBound(1, settings->value("Settings/transfers", 4).toInt(), 64);
  d.retries = qBound(1, settings->value("Settings/retries", 3).toInt(), 20);
  d.checksum = settings->value("Settings/checksum", false).toBool();
  const QString existing = settings->value("Settings/existingFiles", "replace").toString();
  d.existing = QStringList({"replace", "newer", "skip"}).contains(existing) ? existing : "replace";
  return d;
}

QStringList GetDefaultRcloneOptionsList() {
  auto settings = GetSettings();
  QString defaultRcloneOptions =
      settings->value("Settings/defaultRcloneOptions").toString();
  return splitArguments(defaultRcloneOptions);
}

QStringList GetShowHidden() {
  auto settings = GetSettings();
  bool showHidden = settings->value("Settings/showHidden", true).toBool();
  QStringList showHiddenOption;
  if (!showHidden) {
    showHiddenOption << "--exclude"
                     << ".*/**"
                     << "--exclude"
                     << ".*";
  }
  return showHiddenOption;
}

void MigrateLegacyPortableIni() {
#ifdef Q_OS_WIN
  MigrateLegacyIni(qApp->applicationFilePath());
#endif
}

static QStringList gKnownRemotes;
static bool gKnownRemotesSet = false;

QString PlainToolTip(const QString &text) {
  if (text.isEmpty()) {
    return text;
  }
  return "<p style='white-space:pre'>" +
         text.toHtmlEscaped().replace('\n', "<br>") + "</p>";
}

void SetKnownRemoteNames(const QStringList &names) {
  gKnownRemotes.clear();
  for (const QString &n : names) {
    gKnownRemotes << n + ":";
  }
  gKnownRemotesSet = true;
}

void ListRemoteNames(
    QObject *context,
    const std::function<void(const QStringList &names, const QString &error)> &done) {
  if (gKnownRemotesSet) {
    done(gKnownRemotes, QString()); // no rclone start, so dialogs open instantly
    return;
  }
  // Ask rclone without waiting: the window keeps working meanwhile.
  auto *p = new QProcess(context);
  UseRclonePassword(p);
  p->setProgram(GetRclone());
  p->setArguments(QStringList() << "listremotes" << GetRcloneConf()
                                << "--ask-password=false");
  p->setProcessChannelMode(QProcess::SeparateChannels);
  auto answered = std::make_shared<bool>(false);
  if (context) {
    // Disconnect before QObject::deleteChildren() destroys a running QProcess
    // (whose destructor can emit FailedToStart after subclass widgets are gone).
    QObject::connect(context, &QObject::destroyed, p, [p, context, answered]() {
      *answered = true;
      p->disconnect(context);
    });
  }
  auto answer = [done, answered](const QStringList &names, const QString &error) {
    if (!*answered) {
      *answered = true;
      done(names, error);
    }
  };
  QObject::connect(p, &QProcess::finished, context,
                   [p, answer](int code, QProcess::ExitStatus status) {
                     QStringList names;
                     QString error;
                     if (status != QProcess::NormalExit || code != 0) {
                       // rclone's own last message, else it was stopped (no answer in time)
                       const QStringList lines = QString::fromUtf8(p->readAllStandardError())
                                                     .split('\n', Qt::SkipEmptyParts);
                       error = lines.isEmpty() ? QObject::tr("rclone did not answer in time.")
                                               : lines.last().trimmed();
                     } else {
                       for (const QString &line : QString::fromUtf8(
                                p->readAllStandardOutput()).split('\n')) {
                         if (!line.trimmed().isEmpty()) {
                           names << line.trimmed();
                         }
                       }
                     }
                     p->deleteLater();
                     answer(names, error);
                   });
  QObject::connect(p, &QProcess::errorOccurred, context,
                   [p, answer](QProcess::ProcessError e) {
                     if (e == QProcess::FailedToStart) {
                       p->deleteLater();
                       answer({}, QObject::tr("rclone could not be started."));
                     }
                   });
  QTimer::singleShot(10000, p, [p]() { p->kill(); });
  p->start(QIODevice::ReadOnly);
}

QString CleanItemName(const QString &typed) {
  const QString name = typed.trimmed();
  if (name.isEmpty() || name == "." || name == ".." || name.contains('/') ||
      name.contains('\\')) {
    return {};
  }
  return name;
}

QString NiceSize(qint64 bytes) {
  if (bytes == 1) {
    return QObject::tr("1 byte");
  }
  return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

void FitDialogHeight(QDialog *d) {
  d->layout()->activate();
  const int titleBar = 40;
  const int room = d->screen()->availableGeometry().height() - titleBar;
  const int need = qMin(room, d->layout()->hasHeightForWidth()
                                  ? d->layout()->heightForWidth(d->width())
                                  : d->layout()->sizeHint().height());
  if (d->height() < need) {
    d->resize(d->width(), need);
  }
}
