#pragma once

#include "pch.h"
#include "home_rules.h"

// Pieces of the Home page: the greeting, storage use of each remote, the
// "Get started" cards, the first-start welcome and the activity bar.
namespace Home {

// "Good morning" / "Good afternoon" / "Good evening"
QString greeting(const QTime &now);

// Item data roles on the Home page's remote cards
constexpr int CardGap = 6; // around each remote card

enum Role {
  UsedFractionRole = Qt::UserRole + 40, // 0..1, or -1 / unset while unknown
  UsedTextRole,                         // "10.6 GB of 15 GB used"
  SignedOutRole,                        // true: its sign-in has expired
  DropRole,                             // files are being dragged over it: how many
};

// True when rclone's error says the sign-in has expired or was withdrawn
// (an OAuth token that can't be refreshed), not just a network problem.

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
  // 0..1, or -1 while unknown; `text` gets "9.3 GB of 15 GB used"
  double used(const QString &remote, QString *text = nullptr) const;
  // its last answer said the sign-in has expired
  bool signedOut(const QString &remote) const;
  // asks again next time, e.g. after signing in again
  void forget(const QString &remote);

signals:
  void updated();

private:
  struct Entry {
    qint64 used = -1, total = -1, free = -1;
    bool signedOut = false;
    QDateTime at;
  };
  QHash<QString, Entry> mCache;
  QStringList mQueue;
  QHash<QString, QProcess *> mRunning;
  void pump();
};

// Paints the remote cards: logo, name, type, how full it is ("Almost full"
// in red from 90%), "Sign-in expired" with a Reconnect button, and while
// the pointer is over a card, small Open / Mirror / drive buttons. Clicks on
// those buttons come out as `clicked`; the rest of the card behaves as before.
class RemoteCards : public QStyledItemDelegate {
  Q_OBJECT
public:
  enum Button { NoButton, Open, Mirror, Drive, Reconnect };
  RemoteCards(QAbstractItemView *view, bool drives);
  QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override;
  void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const override;
  bool editorEvent(QEvent *e, QAbstractItemModel *model, const QStyleOptionViewItem &opt,
                   const QModelIndex &index) override;
  bool helpEvent(QHelpEvent *e, QAbstractItemView *view, const QStyleOptionViewItem &opt,
                 const QModelIndex &index) override;
  void setCardSize(const QSize &s) { mSize = s; }

signals:
  void clicked(const QModelIndex &index, Home::RemoteCards::Button button);

private:
  QAbstractItemView *mView;
  bool mDrives;
  QSize mSize{260, 112};
  QVector<QPair<Button, QRectF>> buttons(const QRectF &card, const QModelIndex &index,
                                         bool hover) const;
  Button buttonAt(const QStyleOptionViewItem &opt, const QModelIndex &index,
                  const QPoint &pos) const;
};

// Folders pinned to Home ("remote:path"), kept in the settings file.
namespace Pins {
constexpr int kMax = 20;
QStringList load();                 // checked, at most kMax, in pinned order
bool contains(const QString &remote, const QString &path);
void toggle(const QString &remote, const QString &path); // pin, or unpin
void remove(const QString &entry);
QObject *notifier(); // emits changed()
} // namespace Pins

class PinsNotifier : public QObject {
  Q_OBJECT
signals:
  void changed();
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

  void setLink(const QString &page); // "Transfers ›"

signals:
  void openTransfers();

private:
  QPushButton *mLink = nullptr;
  QWidget *mPart[3];
  QLabel *mTitle[3];
  QLabel *mText[3];
  QFrame *mSep[2];
  void relayout();
};

// "just now", "10 min ago", "3 h ago", "yesterday", or the date
QString ago(const QDateTime &when);

// Calls `f` whenever `watched` is resized.
void onResize(QWidget *watched, std::function<void()> f);

// Fills `host` with the app's empty-page look: a large gold icon, a bold
// title and a line of help, a little above the middle. The host keeps its
// own show/hide; a QLabel host has its text cleared.
void emptyState(QWidget *host, const QString &icon, const QString &title, const QString &text,
                QWidget *action = nullptr);

} // namespace Home
