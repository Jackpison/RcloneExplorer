#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

// The parts of "Add a remote" that need no window: reading rclone's list of
// services, checking a remote name, and reading the questions rclone's own
// setup asks. rclone does the setup itself (through `rclone rcd`); these only
// read and shape its answers, so they are tested without a screen.
namespace RemoteSetup {

struct Example {
  QString value;
  QString help;
  QString provider; // limits the example to some S3 providers ("" = all)
};

struct Option {
  QString name;
  QString help;
  QString type;       // "string", "bool", "int", ...
  QString defaultStr; // rclone's default, as text
  QString provider;   // "AWS,Ceph" or "!AWS,Minio" ("" = all)
  bool required = false;
  bool password = false;
  bool advanced = false;
  bool hidden = false;    // rclone keeps it out of its own setup questions
  bool exclusive = false; // only the examples are allowed
  QList<Example> examples;
};

struct Provider {
  QString name;        // the rclone type, e.g. "drive"
  QString description; // e.g. "Google Drive"
  QList<Option> options;
};

// rclone's `config/providers` answer. Entries without a name are skipped.
QList<Provider> parseProviders(const QJsonObject &answer);

// The name shown for a type: our own short name for common services, else
// rclone's description (its first part, before " including …").
QString displayName(const Provider &p);

// How well `query` matches a service: 0 best, -1 no match. Names before
// types before descriptions, and the start of a word before the middle.
int searchScore(const QString &query, const QString &name, const QString &type,
                const QString &description);

// The services shown as tiles, in order (rclone types).
QStringList popularTypes();

// True when the service signs in through a web page (rclone keeps a token).
bool usesBrowserSignIn(const Provider &p);
bool usesBrowserSignIn(const QString &type);

// Does `spec` ("AWS,Ceph", "!AWS,Minio", "") allow `provider`?
bool matchesProvider(const QString &spec, const QString &provider);

// The entries of a list for an option with examples, for one S3 provider.
// Lists show rclone's description of each value. A list that allows other
// values ends with "Other…" (value otherValue()); one that may stay unset
// starts with "Default" (value ""). `selected` is the entry to start on.
struct Choice {
  QString text;
  QString value;
  QString tip;
};
QString otherValue();
QList<Choice> choices(const Option &o, const QString &provider, int *selected);

// An option is on the first form when it is a common setting; the rest go
// under "More options". Hidden, advanced and sign-in internals are never shown.
enum class Place { Main, More, None };
Place placeOf(const Option &o);

// "" when `name` can be used for a new remote, else the reason it cannot.
QString checkName(const QString &name, const QStringList &existing);

// Turns a description into a free name: "Google Drive" -> "Google Drive",
// then "Google Drive 2", ... Characters rclone does not allow are dropped.
QString suggestName(const QString &base, const QStringList &existing);

// One step of rclone's setup.
struct Step {
  enum Kind { Done, Question, Error } kind = Done;
  QString state;   // pass back with the answer
  Option question; // for Question
  QString error;   // for Error
};
Step parseStep(const QJsonObject &answer);

// Questions answered without asking: "use a web browser" (always yes, this
// is a desktop app) and, when signing in again, "replace the token".
// Returns true and sets `answer` when the question is one of them.
bool autoAnswer(const Option &q, bool signingInAgain, QString *answer);

// The sign-in page address in a line of rclone's log, or "".
QString signInLink(const QString &logLine);

// Plain text to safe rich text: escaped, web addresses made into links.
QString linkify(const QString &plain);

// Request bodies for rclone's config/create and config/update.
QJsonObject createRequest(const QString &name, const QString &type,
                          const QJsonObject &parameters);
QJsonObject answerRequest(const QString &name, const QString &state,
                          const QString &result);
QJsonObject signInAgainRequest(const QString &name);

} // namespace RemoteSetup
