#pragma once

#include <QtCore>

// Cryptomator vaults: what a folder listing, the vault's own settings file and
// the messages of Cryptomator's command-line tool mean, and the arguments that
// tool gets. No windows and no processes here, so all of it is unit tested.
namespace Vault {

enum class Kind {
  None,  // not a vault
  Vault, // has vault.cryptomator (vault format 8, the current one)
  Old,   // only masterkey.cryptomator: made before 2021, needs an upgrade first
};
Kind kindOf(const QStringList &names);

// vault.cryptomator is a signed token. This reads what it says about itself,
// to explain what can't be opened; Cryptomator checks the signature later.
struct Config {
  bool ok = false;
  int format = 0;
  bool hub = false; // the key is on a Cryptomator Hub server, there is no password
};
Config readConfig(const QByteArray &token);

// The official download for this computer. The checksums are of the files on
// Cryptomator's release page and were compared with its signatures.
struct Package {
  QString version;
  QString file;
  QByteArray sha256; // hex
  qint64 size = 0;
  bool isValid() const { return !file.isEmpty(); }
  QUrl url() const;
};
// `platform`: "windows-amd64", "linux-arm64"... Invalid when there is none.
Package package(const QString &platform);
// Where the program is inside the unpacked download.
QString programInPackage();

// On a Mac the system shows the vault itself (WebDAV, no driver to install) and
// chooses the place, /Volumes/<name>; elsewhere the user does.
#ifdef Q_OS_MACOS
inline constexpr bool kOnMac = true;
#else
inline constexpr bool kOnMac = false;
#endif

// The way to show the vault as a drive that Cryptomator itself puts first
// (`list-mounters`); empty when there is none that works like a real drive.
QString mounterFrom(const QString &listOutput, bool mac = kOnMac);
// Where a Mac shows the vault, from the tool's output; empty until it says so.
QString placeOnMac(const QString &output);

// `mountPoint` empty: the system chooses.
QStringList unlockArgs(const QString &mounter, const QString &mountPoint,
                       const QString &volumeName, const QString &vaultFolder);

QStringList createArgs(const QString &vaultFolder);

// A name for a new vault's folder that every cloud and system can have.
bool isGoodName(const QString &name);

// How hard a password is to guess. A vault can be copied from the cloud and
// guessed at without limit, so `Weak` ones are refused.
enum class Strength { Weak, Fair, Good, Strong };
Strength strengthOf(const QString &password);
constexpr int kShortestPassword = 8; // as in Cryptomator's own app

// Java reads extra options from these, and says so in its output.
QProcessEnvironment toolEnvironment(QProcessEnvironment env);

// The line the tool prints once the vault can be used.
bool saysOpened(const QString &line);

enum class Problem { None, WrongPassword, Unsupported, Damaged, NoDrive, Other };
Problem problemIn(const QString &output);
// The first useful line of the output (no Java stack traces, no prompt).
QString firstError(const QString &output);

// Files rclone still has to send, from its `vfs/stats`; -1 when it doesn't say.
int uploadsLeft(const QJsonObject &stats);

// The vaults in the settings that can be shown: "remote:folder", each once.
QStringList rememberedVaults(const QStringList &saved);

// A drive or folder name made from the vault's folder: no characters that
// Windows, a mount option or a path would read differently.
QString volumeName(const QString &folder);

} // namespace Vault
