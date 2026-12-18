#pragma once

#include "pch.h"

// Pieces of the Home page: the greeting, storage use of each remote, the
// "Get started" cards, the first-start welcome and the activity bar.
namespace Home {

// "Good morning" / "Good afternoon" / "Good evening"
QString greeting(const QTime &now);

// Item data roles on the Home page's remote cards
enum Role { UsedFractionRole = Qt::UserRole + 40, UsedTextRole };

// How full each remote is, from `rclone about`, asked in the background:
// at most three at a time, each remembered for ten minutes and stopped after
// thirty seconds, so the window never waits. Remotes that don't tell (SFTP,
// most servers) simply have no bar.
class Storage : public QObject {
  Q_OBJECT
public:
  explicit Storage(QObject *parent = nullptr);
  ~Storage() override;

  // asks again for the remotes whose answer is missing or old
  void request(const QStringList &remotes);
  // 0..1, or -1 while unknown; `text` gets "9.3 GB of 15 GB"
  double used(const QString &remote, QString *text = nullptr) const;

signals:
  void updated();

private:
  struct Entry {
    qint64 used = -1, total = -1, free = -1;
    QDateTime at;
  };
  QHash<QString, Entry> mCache;
  QStringList mQueue;
  QList<QProcess *> mRunning;
  void pump();
};

// A clickable card: an icon in a tinted tile, a bold title and a short text.
QPushButton *actionCard(const QString &icon, const QString &title, const QString &text);

// Shown on Home while there are no remotes: three steps to get going.
QWidget *makeWelcome(const std::function<void()> &addCloud,
                     const std::function<void()> &openGuide);

// The bar at the bottom of Home: what is running, the last mirror and the
// next scheduled run. Parts without a title are hidden, and so is the bar
// when all of them are.
class Activity : public QFrame {
  Q_OBJECT
public:
  enum Part { Running, Mirrors, Next };
  explicit Activity(QWidget *parent = nullptr);
  void set(Part part, const QString &title, const QString &text);

signals:
  void openTransfers();

private:
  QWidget *mPart[3];
  QLabel *mTitle[3];
  QLabel *mText[3];
  QFrame *mSep[2];
  void relayout();
};

// Calls `f` whenever `watched` is resized.
void onResize(QWidget *watched, std::function<void()> f);

// Fills `host` with the app's empty-page look: a large gold icon, a bold
// title and a line of help, a little above the middle. The host keeps its
// own show/hide; a QLabel host has its text cleared.
void emptyState(QWidget *host, const QString &icon, const QString &title, const QString &text);

} // namespace Home
