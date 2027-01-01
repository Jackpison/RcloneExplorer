#include "home_page.h"
#include "home_rules.h"
#include "elided_label.h"
#include "theme.h"
#include "utils.h"

namespace Home {

QString greeting(const QTime &now) {
  const int h = now.hour();
  if (h >= 5 && h < 12) {
    return QObject::tr("Good morning");
  }
  if (h >= 12 && h < 18) {
    return QObject::tr("Good afternoon");
  }
  return QObject::tr("Good evening");
}

// ------------------------------------------------------------- Storage --

namespace {
constexpr int kParallel = 3;
constexpr int kFreshSeconds = 10 * 60;
constexpr int kTimeoutMs = 30 * 1000;
} // namespace

Storage::Storage(QObject *parent) : QObject(parent) {}

Storage::~Storage() {
  // never leave rclone running behind the app
  for (QProcess *p : std::as_const(mRunning)) {
    p->disconnect(this);
    p->kill();
    p->waitForFinished(1000);
  }
}

void Storage::request(const QStringList &remotes) {
  const QDateTime now = QDateTime::currentDateTimeUtc();
  bool known = false;
  for (const QString &r : remotes) {
    const auto it = mCache.constFind(r);
    known = known || (it != mCache.constEnd() && it->at.isValid());
    const bool fresh = it != mCache.constEnd() && it->at.isValid() &&
                       it->at.secsTo(now) < kFreshSeconds;
    if (!fresh && !mQueue.contains(r)) {
      mQueue << r;
    }
  }
  if (known) {
    // the remote list may have been read again: give the new list what is
    // already known at once (asking again only when it's old)
    emit updated();
  }
  pump();
}

double Storage::used(const QString &remote, QString *text) const {
  const auto it = mCache.constFind(remote);
  if (it == mCache.constEnd() || it->total <= 0 || it->used < 0) {
    return -1;
  }
  if (text) {
    *text = tr("%1 of %2 used").arg(NiceSize(it->used), NiceSize(it->total));
  }
  return qBound(0.0, double(it->used) / double(it->total), 1.0);
}

bool Storage::signedOut(const QString &remote) const {
  const auto it = mCache.constFind(remote);
  return it != mCache.constEnd() && it->signedOut;
}

void Storage::forget(const QString &remote) {
  mCache.remove(remote);
  mQueue.removeAll(remote);
  if (QProcess *p = mRunning.take(remote)) {
    p->disconnect(this);
    if (p->state() != QProcess::NotRunning) {
      connect(p, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
              p, &QObject::deleteLater);
      connect(p, &QProcess::errorOccurred, p, [p](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
          p->deleteLater();
        }
      });
      p->kill();
    } else {
      p->deleteLater();
    }
  }
}


void Storage::pump() {
  while (mRunning.size() < kParallel && !mQueue.isEmpty()) {
    const QString remote = mQueue.takeFirst();
    if (mRunning.contains(remote)) {
      continue;
    }
    // remembered at once, so a quick second request doesn't start another
    Entry &pending = mCache[remote];
    pending.at = QDateTime::currentDateTimeUtc();

    auto *p = new QProcess(this);
    UseRclonePassword(p);
    p->setProcessChannelMode(QProcess::SeparateChannels); // stderr only for the reason
    mRunning.insert(remote, p);
    auto *timer = new QTimer(p);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, p, [p]() { p->kill(); });

    auto finish = [this, p, remote](bool ok) {
      if (mRunning.value(remote) != p) {
        return; // already handled or cancelled by forget()
      }
      mRunning.remove(remote);
      p->deleteLater();
      Entry e;
      e.at = QDateTime::currentDateTimeUtc();
      if (ok) {
        const QJsonObject o = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
        auto num = [&o](const char *k) {
          const QJsonValue v = o.value(k);
          const double d = v.toDouble();
          return v.isDouble() && d >= 0.0 && d < 9223372036854775808.0 ? qint64(d)
                                                                       : qint64(-1);
        };
        e.used = num("used");
        e.total = num("total");
        e.free = num("free"); // what rclone says is left; can be less than total - used
      } else {
        // only the start: enough for the reason, never a big buffer
        e.signedOut = looksSignedOut(QString::fromUtf8(p->readAllStandardError().left(8192)));
      }
      mCache.insert(remote, e);
      emit updated();
      pump();
    };
    connect(p, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [finish](int code, QProcess::ExitStatus st) {
              finish(code == 0 && st == QProcess::NormalExit);
            });
    connect(p, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError e) {
      if (e == QProcess::FailedToStart) {
        finish(false);
      }
    });
    timer->start(kTimeoutMs);
    p->start(GetRclone(), GetRcloneConf() + QStringList{"about", "--json", remote + ":"},
             QIODevice::ReadOnly);
  }
}

// --------------------------------------------------------------- cards --

namespace {
QLabel *text(const QString &s, const char *name, bool wrap = true) {
  auto *l = new QLabel(s);
  l->setObjectName(name);
  l->setTextFormat(Qt::PlainText);
  l->setWordWrap(wrap);
  return l;
}

QFrame *card() {
  auto *f = new QFrame;
  f->setObjectName("HomeCard");
  return f;
}

// The cards next to each other, in as many columns of `columns` (most first)
// as leave each one `chars` letters wide, so a narrow window cuts nothing off.
QWidget *cardGrid(const QList<QWidget *> &cards, const QList<int> &columns, int chars) {
  auto *box = new QWidget;
  box->setMinimumWidth(1); // not the width of the columns it has just now
  auto *grid = new QGridLayout(box);
  grid->setContentsMargins(0, 0, 0, 0);
  grid->setSpacing(14);
  for (int i = 0; i < cards.size(); ++i) {
    grid->addWidget(cards.at(i), 0, i);
    grid->setColumnStretch(i, 1);
  }
  auto now = std::make_shared<int>(int(cards.size()));
  onResize(box, [box, grid, cards, columns, chars, now]() {
    int least = chars * box->fontMetrics().averageCharWidth();
    for (QWidget *c : cards) {
      least = qMax(least, c->minimumSizeHint().width());
    }
    int want = columns.last();
    for (int n : columns) {
      if (n * least + (n - 1) * grid->horizontalSpacing() <= box->width()) {
        want = n;
        break;
      }
    }
    if (want == *now) {
      return;
    }
    *now = want;
    for (QWidget *c : cards) {
      grid->removeWidget(c);
    }
    for (int i = 0; i < cards.size(); ++i) {
      grid->addWidget(cards.at(i), i / want, i % want);
      grid->setColumnStretch(i, i < want ? 1 : 0);
    }
  });
  return box;
}
} // namespace

QPushButton *actionCard(const QString &icon, const QString &title, const QString &body) {
  auto *b = new QPushButton;
  b->setObjectName("HomeAction");
  b->setCursor(Qt::PointingHandCursor);
  b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  b->setAccessibleName(title);
  b->setToolTip(body);
  // icon and title on one line, the short text below
  auto *v = new QVBoxLayout(b);
  v->setContentsMargins(14, 12, 12, 14);
  v->setSpacing(8);
  auto *top = new QHBoxLayout;
  top->setSpacing(10);
  top->addWidget(Theme::iconTile(icon, 32));
  top->addWidget(text(title, "HomeCardTitle"), 1);
  v->addLayout(top);
  v->addWidget(text(body, "HomeCardText"));
  v->addStretch();
  for (QLabel *l : b->findChildren<QLabel *>()) {
    l->setAttribute(Qt::WA_TransparentForMouseEvents); // the whole card is the button
  }
  return b;
}

QWidget *makeWelcome(const std::function<void()> &addCloud,
                     const std::function<void()> &openGuide) {
  auto *w = new QWidget;
  auto *v = new QVBoxLayout(w);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(14);

  // three steps
  QList<QWidget *> steps;
  const struct {
    const char *title;
    const char *body;
  } items[] = {
      {QT_TRANSLATE_NOOP("Home", "Add your first cloud"),
       QT_TRANSLATE_NOOP("Home", "Pick Google Drive, OneDrive, Dropbox or any of 70+ services and "
                                 "sign in with your browser. Nothing is typed in a terminal.")},
      {QT_TRANSLATE_NOOP("Home", "Browse it like a folder"),
       QT_TRANSLATE_NOOP("Home", "Tabs, search, photo thumbnails and a details pane. Drag files in "
                                 "to upload, or drag them out to download.")},
      {QT_TRANSLATE_NOOP("Home", "Keep things in sync"),
       QT_TRANSLATE_NOOP("Home", "Mirror a folder to one or more clouds, schedule a task, or open "
                                 "a cloud as a drive letter.")},
  };
  for (int i = 0; i < 3; ++i) {
    QFrame *c = card();
    auto *cv = new QVBoxLayout(c);
    cv->setContentsMargins(16, 16, 16, 16);
    cv->setSpacing(10);
    auto *head = new QHBoxLayout;
    head->setSpacing(10);
    auto *num = new QLabel(QString::number(i + 1));
    num->setObjectName(i == 0 ? "HomeStep" : "HomeStepLater");
    num->setFixedSize(28, 28);
    num->setAlignment(Qt::AlignCenter);
    head->addWidget(num);
    head->addWidget(text(QCoreApplication::translate("Home", items[i].title), "HomeCardTitle"), 1);
    cv->addLayout(head);
    cv->addWidget(text(QCoreApplication::translate("Home", items[i].body), "HomeCardText"));
    if (i == 0) {
      auto *add = new QPushButton(Theme::icon("cloud_add"), QObject::tr("Add a cloud"));
      add->setProperty("accent", true);
      add->setCursor(Qt::PointingHandCursor);
      QObject::connect(add, &QPushButton::clicked, w, [addCloud]() { addCloud(); });
      auto *row = new QHBoxLayout;
      row->addWidget(add);
      row->addStretch();
      cv->addLayout(row);
    }
    cv->addStretch();
    steps << c;
  }
  v->addWidget(cardGrid(steps, {3, 1}, 27));

  // already use rclone?
  {
    QFrame *c = card();
    auto *h = new QHBoxLayout(c);
    h->setContentsMargins(16, 14, 16, 14);
    h->setSpacing(14);
    h->addWidget(Theme::iconTile("info", 40), 0, Qt::AlignVCenter);
    auto *tv = new QVBoxLayout;
    tv->setSpacing(2);
    tv->addWidget(text(QObject::tr("Already use rclone?"), "HomeCardTitle"));
    tv->addWidget(text(QObject::tr("Your existing remotes from rclone.conf show up here by "
                                   "themselves. Coming from Rclone Browser? Your settings and "
                                   "saved tasks carry over."),
                       "HomeCardText"));
    h->addLayout(tv, 1);
    auto *guide = new QPushButton(Theme::icon("guide_filled"), QObject::tr("Open the user guide"));
    guide->setCursor(Qt::PointingHandCursor);
    QObject::connect(guide, &QPushButton::clicked, w, [openGuide]() { openGuide(); });
    h->addWidget(guide, 0, Qt::AlignVCenter);
    v->addWidget(c);
  }

  // what it can do
  v->addSpacing(4);
  v->addWidget(text(QObject::tr("What it can do"), "HomeSection", false));
  QList<QWidget *> feats;
  const QList<QPair<QString, QString>> features = {
      {"transfers", QObject::tr("Pause, resume and limit speed")},
      {"mirror", QObject::tr("Mirrors with a check first")},
      {IsFlatpak() ? "tasks" : "mount",
       IsFlatpak() ? QObject::tr("Scheduled tasks") : QObject::tr("Clouds as drives")},
      {"search", QObject::tr("Search every file")},
      {"stream", QObject::tr("Stream video and music")},
  };
  for (const auto &f : features) {
    QFrame *c = card();
    auto *h = new QHBoxLayout(c);
    h->setContentsMargins(14, 12, 14, 12);
    h->setSpacing(10);
    h->addWidget(Theme::iconTile(f.first, 32), 0, Qt::AlignVCenter);
    h->addWidget(text(f.second, "HomeCardText"), 1);
    feats << c;
  }
  v->addWidget(cardGrid(feats, {5, 3, 2}, 23));
  return w;
}

// ------------------------------------------------------------ Activity --

Activity::Activity(QWidget *parent) : QFrame(parent) {
  setObjectName("HomeCard");
  auto *h = new QHBoxLayout(this);
  h->setContentsMargins(16, 12, 16, 12);
  h->setSpacing(14);
  const char *icons[] = {"transfers", "mirror", "tasks"};
  for (int i = 0; i < 3; ++i) {
    mPart[i] = new QWidget;
    auto *ph = new QHBoxLayout(mPart[i]);
    ph->setContentsMargins(0, 0, 0, 0);
    ph->setSpacing(10);
    auto *ic = new QLabel;
    const QString name = icons[i];
    auto paint = [ic, name]() {
      ic->setPixmap(Theme::icon(name, Theme::color("accentText")).pixmap(18, 18));
    };
    paint();
    QObject::connect(Theme::notifier(), &Theme::Notifier::changed, ic, paint);
    ph->addWidget(ic, 0, Qt::AlignVCenter);
    auto *tv = new QVBoxLayout;
    tv->setSpacing(1);
    mTitle[i] = text(QString(), "HomeCardTitle", false);
    mText[i] = text(QString(), "HomeCardText", false);
    mTitle[i]->setMinimumWidth(1);
    mText[i]->setMinimumWidth(1);
    tv->addWidget(mTitle[i]);
    tv->addWidget(mText[i]);
    ph->addLayout(tv, 1);
    h->addWidget(mPart[i], 1);
    if (i < 2) {
      mSep[i] = new QFrame;
      mSep[i]->setObjectName("HomeSeparator");
      mSep[i]->setFixedWidth(1);
      h->addWidget(mSep[i]);
    }
  }
  auto *link = mLink = new QPushButton(tr("Transfers ›"));
  link->setObjectName("HomeLink");
  link->setCursor(Qt::PointingHandCursor);
  connect(link, &QPushButton::clicked, this, &Activity::openTransfers);
  h->addWidget(link, 0, Qt::AlignVCenter);
  relayout();
}

void Activity::set(Part part, const QString &title, const QString &body) {
  mTitle[part]->setText(title);
  mText[part]->setText(body);
  mTitle[part]->setToolTip(plainToolTip(title)); // titles hold file and folder names
  mText[part]->setToolTip(plainToolTip(body));
  relayout();
}

void Activity::setLink(const QString &page) { mLink->setText(page); }

void Activity::relayout() {
  bool any = false;
  bool before = false; // a visible part already sits on the left
  for (int i = 0; i < 3; ++i) {
    const bool on = !mTitle[i]->text().isEmpty();
    mPart[i]->setVisible(on);
    if (i > 0) {
      mSep[i - 1]->setVisible(on && before);
    }
    before = before || on;
    any = any || on;
  }
  setVisible(any);
  if (parentWidget()) {
    parentWidget()->setVisible(any); // the space around it, too
  }
}

QString ago(const QDateTime &when) {
  const qint64 s = when.secsTo(QDateTime::currentDateTime());
  if (s < 90) {
    return QObject::tr("just now");
  }
  if (s < 3600) {
    return QObject::tr("%1 min ago").arg(s / 60);
  }
  if (s < 24 * 3600 && when.date() == QDate::currentDate()) {
    return QObject::tr("%1 h ago").arg(s / 3600);
  }
  if (when.date() == QDate::currentDate().addDays(-1)) {
    return QObject::tr("yesterday");
  }
  return QLocale().toString(when.date(), QLocale::ShortFormat);
}

void onResize(QWidget *watched, std::function<void()> f) {
  class Filter : public QObject {
  public:
    Filter(QObject *parent, std::function<void()> fn) : QObject(parent), mFn(std::move(fn)) {}
    bool eventFilter(QObject *, QEvent *e) override {
      if (e->type() == QEvent::Resize || e->type() == QEvent::Show) {
        mFn();
      }
      return false;
    }

  private:
    std::function<void()> mFn;
  };
  watched->installEventFilter(new Filter(watched, std::move(f)));
}

void emptyState(QWidget *host, const QString &icon, const QString &title, const QString &text,
                QWidget *action) {
  if (auto *l = qobject_cast<QLabel *>(host)) {
    l->setText(QString());
  }
  auto *v = new QVBoxLayout(host);
  v->setContentsMargins(24, 16, 24, 16);
  v->setSpacing(10);
  v->addStretch(1);
  auto *pic = new QLabel;
  pic->setPixmap(Theme::icon(icon, Theme::accent()).pixmap(56, 56));
  pic->setAlignment(Qt::AlignCenter);
  v->addWidget(pic);
  auto *head = new QLabel(title);
  head->setTextFormat(Qt::PlainText);
  head->setAlignment(Qt::AlignCenter);
  QFont f = head->font();
  f.setWeight(QFont::DemiBold);
  head->setFont(f);
  v->addWidget(head);
  auto *body = new QLabel(text);
  body->setTextFormat(Qt::PlainText);
  body->setAlignment(Qt::AlignCenter);
  body->setWordWrap(true);
  body->setProperty("secondary", true);
  body->ensurePolished();
  // a wrapping label asks for a narrow column by itself
  body->setMinimumWidth(qMin(440, body->fontMetrics().horizontalAdvance(text) + 8));
  body->setMaximumWidth(560);
  auto *h = new QHBoxLayout;
  h->addStretch(1);
  h->addWidget(body, 0);
  h->addStretch(1);
  v->addLayout(h);
  if (action) {
    v->addSpacing(4);
    v->addWidget(action, 0, Qt::AlignHCenter);
  }
  v->addStretch(2);
}

// --------------------------------------------------------- remote cards --

namespace {
constexpr qreal kInset = CardGap + 0.5; // half the gap between cards
constexpr qreal kPad = 16;
constexpr qreal kSquare = 28; // the small buttons
} // namespace

RemoteCards::RemoteCards(QAbstractItemView *view, bool drives)
    : QStyledItemDelegate(view), mView(view), mDrives(drives) {}

QSize RemoteCards::sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const {
  return mSize;
}

QVector<QPair<RemoteCards::Button, QRectF>>
RemoteCards::buttons(const QRectF &card, const QModelIndex &index, bool hover) const {
  QVector<QPair<Button, QRectF>> out;
  if (index.data(DropRole).toInt() > 0) {
    return out;
  }
  if (index.data(SignedOutRole).toBool()) {
    QFont f = Theme::uiFont(0.9);
    f.setWeight(QFont::DemiBold);
    // icon + gap + text + padding, so no translation is cut off
    const qreal w = qMin(card.width() - 2 * kPad,
                         qreal(12 + 16 + 6 + QFontMetrics(f).horizontalAdvance(tr("Reconnect")) + 14));
    out.append({Reconnect, QRectF(card.right() - kPad - w, card.top() + 64, w, 30)});
    return out;
  }
  if (!hover) {
    return out;
  }
  QList<Button> list{Open, Mirror};
  if (mDrives) {
    list << Drive;
  }
  qreal x = card.right() - 12 - list.size() * kSquare - (list.size() - 1) * 4;
  for (Button b : list) {
    out.append({b, QRectF(x, card.top() + 14, kSquare, kSquare)});
    x += kSquare + 4;
  }
  return out;
}

RemoteCards::Button RemoteCards::buttonAt(const QStyleOptionViewItem &opt,
                                          const QModelIndex &index, const QPoint &pos) const {
  const QRectF card = QRectF(opt.rect).adjusted(kInset, kInset, -kInset, -kInset);
  for (const auto &b : buttons(card, index, card.contains(pos))) {
    if (b.second.contains(pos)) {
      return b.first;
    }
  }
  return NoButton;
}

void RemoteCards::paint(QPainter *p, const QStyleOptionViewItem &opt,
                        const QModelIndex &index) const {
  p->save();
  p->setRenderHint(QPainter::Antialiasing);
  const QRectF card = QRectF(opt.rect).adjusted(kInset, kInset, -kInset, -kInset);
  const bool hover = opt.state & QStyle::State_MouseOver;
  const bool selected = opt.state & QStyle::State_Selected;
  const bool signedOut = index.data(SignedOutRole).toBool();
  const int dropping = index.data(DropRole).toInt();
  const QPoint mouse = mView->viewport()->mapFromGlobal(QCursor::pos());

  // the card
  if (dropping > 0) {
    QPen pen(Theme::color("accentBtn"), 2, Qt::DashLine);
    p->setPen(pen);
    p->setBrush(Theme::color("accentTint"));
  } else {
    QColor edge = selected ? Theme::color("accentText") : Theme::color("cardStroke");
    if (signedOut) {
      edge = Theme::color("critical");
      edge.setAlphaF(0.55);
    }
    p->setPen(QPen(edge, 1));
    p->setBrush(hover || selected ? Theme::color("cardHover") : Theme::color("card"));
  }
  p->drawRoundedRect(card, 12, 12);

  const auto btns = buttons(card, index, hover);
  qreal nameRight = card.right() - kPad;
  for (const auto &b : btns) {
    if (b.first != Reconnect) {
      nameRight = qMin(nameRight, b.second.left() - 8);
    }
  }

  // logo, name, and the type (or what is wrong)
  const QRectF logo(card.left() + kPad, card.top() + 16, 38, 38);
  index.data(Qt::DecorationRole).value<QIcon>().paint(p, logo.toRect());
  QFont bold = Theme::uiFont(1.05);
  bold.setWeight(QFont::DemiBold);
  p->setFont(bold);
  p->setPen(Theme::color("text"));
  const QRectF nameRect(logo.right() + 12, card.top() + 15, nameRight - logo.right() - 12, 21);
  p->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter,
              QFontMetrics(bold).elidedText(index.data(Qt::DisplayRole).toString(),
                                            Qt::ElideRight, int(nameRect.width())));
  const QFont small = Theme::uiFont(0.9);
  QFont smallBold = small;
  smallBold.setWeight(QFont::DemiBold);
  const QRectF line2(nameRect.left(), nameRect.bottom(), nameRect.width(), 18);
  if (signedOut) {
    p->setFont(smallBold);
    p->setPen(Theme::color("critical"));
    p->drawText(line2, Qt::AlignLeft | Qt::AlignVCenter, tr("Sign-in expired"));
  } else {
    p->setFont(small);
    p->setPen(Theme::color("text2"));
    p->drawText(line2, Qt::AlignLeft | Qt::AlignVCenter,
                QFontMetrics(small).elidedText(index.data(Qt::UserRole).toString(),
                                               Qt::ElideRight, int(line2.width())));
  }

  // the lower part: files being dragged over, a sign-in, or how full it is
  const QRectF lower(card.left() + kPad, card.top() + 64, card.width() - 2 * kPad, 34);
  if (dropping > 0) {
    p->setFont(smallBold);
    p->setPen(Theme::color("accentText"));
    const QRectF ic(lower.left(), lower.top() + 1, 16, 16);
    Theme::icon("upload", Theme::color("accentText")).paint(p, ic.toRect());
    p->drawText(QRectF(ic.right() + 6, lower.top(), lower.width() - 22, 18),
                Qt::AlignLeft | Qt::AlignVCenter, tr("Drop to upload here"));
    p->setFont(small);
    p->setPen(Theme::color("text2"));
    p->drawText(QRectF(lower.left(), lower.top() + 18, lower.width(), 18),
                Qt::AlignLeft | Qt::AlignVCenter,
                dropping == 1 ? tr("1 item") : tr("%1 items").arg(dropping));
  } else if (signedOut) {
    p->setFont(small);
    p->setPen(Theme::color("text2"));
    // the hint only where it fits whole: "Sign-in expired" above says it already
    const auto list = buttons(card, index, false);
    const qreal room = list.isEmpty() ? lower.width() : list.first().second.left() - lower.left() - 8;
    const QString hint = tr("Sign in to use it again.");
    if (QFontMetrics(small).horizontalAdvance(hint) <= room) {
      p->drawText(QRectF(lower.left(), lower.top(), room, 30), Qt::AlignLeft | Qt::AlignVCenter, hint);
    }
  } else {
    const QVariant fraction = index.data(UsedFractionRole);
    if (fraction.isValid() && fraction.toDouble() >= 0) {
      const double f = fraction.toDouble();
      const bool full = f >= 0.9;
      const QRectF bar(lower.left(), lower.top() + 2, lower.width(), 6);
      p->setPen(Qt::NoPen);
      p->setBrush(Theme::color("track"));
      p->drawRoundedRect(bar, 3, 3);
      QRectF fill = bar;
      fill.setWidth(qMax(bar.height(), bar.width() * f));
      p->setBrush(full ? Theme::color("critical") : Theme::color("accentBtn"));
      p->drawRoundedRect(fill, 3, 3);
      QRectF t(lower.left(), bar.bottom() + 5, lower.width(), 18);
      if (full) {
        const QString warn = tr("Almost full") + QStringLiteral(" · ");
        p->setFont(smallBold);
        p->setPen(Theme::color("critical"));
        p->drawText(t, Qt::AlignLeft | Qt::AlignVCenter, warn);
        t.setLeft(t.left() + QFontMetrics(smallBold).horizontalAdvance(warn));
      }
      p->setFont(small);
      p->setPen(Theme::color("text2"));
      p->drawText(t, Qt::AlignLeft | Qt::AlignVCenter,
                  QFontMetrics(small).elidedText(index.data(UsedTextRole).toString(),
                                                 Qt::ElideRight, int(t.width())));
    }
  }

  // the buttons
  for (const auto &b : btns) {
    const bool over = b.second.contains(mouse);
    const bool accent = b.first == Open || b.first == Reconnect;
    p->setPen(accent ? Qt::NoPen : QPen(Theme::color("ctrlStroke"), 1));
    p->setBrush(accent ? (over ? Theme::color("accentBtnHover") : Theme::color("accentBtn"))
                       : (over ? Theme::color("ctrlHover") : Theme::color("ctrl")));
    p->drawRoundedRect(b.second.adjusted(0.5, 0.5, -0.5, -0.5), 7, 7);
    const QColor ink = accent ? Theme::color("onAccent") : Theme::color("text");
    const char *name = b.first == Open     ? "open"
                       : b.first == Mirror ? "mirror"
                       : b.first == Drive  ? "mount"
                                           : "refresh";
    if (b.first == Reconnect) {
      const QRectF ic(b.second.left() + 12, b.second.center().y() - 8, 16, 16);
      Theme::icon(name, ink).paint(p, ic.toRect());
      p->setFont(smallBold);
      p->setPen(ink);
      p->drawText(QRectF(ic.right() + 6, b.second.top(), b.second.right() - ic.right() - 10,
                         b.second.height()),
                  Qt::AlignLeft | Qt::AlignVCenter, tr("Reconnect"));
    } else {
      const QRectF ic(b.second.center().x() - 8, b.second.center().y() - 8, 16, 16);
      Theme::icon(name, ink).paint(p, ic.toRect());
    }
  }
  p->restore();
}

bool RemoteCards::editorEvent(QEvent *e, QAbstractItemModel *model,
                              const QStyleOptionViewItem &opt, const QModelIndex &index) {
  if (e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonRelease ||
      e->type() == QEvent::MouseButtonDblClick) {
    auto *me = static_cast<QMouseEvent *>(e);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const Button b = buttonAt(opt, index, me->position().toPoint());
#else
    const Button b = buttonAt(opt, index, me->pos());
#endif
    if (b != NoButton) {
      if (e->type() == QEvent::MouseButtonRelease && me->button() == Qt::LeftButton) {
        emit clicked(index, b);
      }
      return true; // a button: no selecting or opening the card as well
    }
  }
  return QStyledItemDelegate::editorEvent(e, model, opt, index);
}

bool RemoteCards::helpEvent(QHelpEvent *e, QAbstractItemView *view,
                            const QStyleOptionViewItem &opt, const QModelIndex &index) {
  if (e->type() == QEvent::ToolTip) {
    QString tip;
    switch (buttonAt(opt, index, e->pos())) {
    case Open:
      tip = tr("Open");
      break;
    case Mirror:
      tip = tr("Mirror a folder");
      break;
    case Drive:
#ifdef Q_OS_WIN
      tip = tr("Use as a drive letter");
#else
      tip = tr("Use as a local folder");
#endif
      break;
    case Reconnect:
      tip = tr("Sign in again in your browser");
      break;
    case NoButton:
      break;
    }
    if (!tip.isEmpty()) {
      QToolTip::showText(e->globalPos(), tip, view->viewport());
    } else {
      QToolTip::hideText();
    }
    return true;
  }
  return QStyledItemDelegate::helpEvent(e, view, opt, index);
}

// --------------------------------------------------------------- pins --

namespace Pins {
namespace {
const char *kKey = "Home/pinned";
} // namespace

QObject *notifier() {
  static auto *n = new PinsNotifier;
  return n;
}


QStringList load() {
  QStringList out;
  for (const QString &e : GetSettings()->value(kKey).toStringList()) {
    QString r, pth;
    if (split(e, &r, &pth) && !out.contains(r + ":" + pth)) {
      out << r + ":" + pth;
      if (out.size() >= kMax) {
        break;
      }
    }
  }
  return out;
}

bool contains(const QString &remote, const QString &path) {
  return load().contains(remote + ":" + path);
}

void toggle(const QString &remote, const QString &path) {
  QStringList list = load();
  const QString entry = remote + ":" + path;
  if (!list.removeOne(entry)) {
    if (!split(entry, nullptr, nullptr)) {
      return;
    }
    if (list.size() >= kMax) {
      list.removeFirst(); // the oldest goes
    }
    list << entry;
  }
  GetSettings()->setValue(kKey, list);
  emit static_cast<PinsNotifier *>(notifier())->changed();
}

void remove(const QString &entry) {
  QStringList list = load();
  if (list.removeOne(entry)) {
    GetSettings()->setValue(kKey, list);
    emit static_cast<PinsNotifier *>(notifier())->changed();
  }
}
} // namespace Pins

} // namespace Home
