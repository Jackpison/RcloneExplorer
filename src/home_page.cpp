#include "home_page.h"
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
  for (const QString &r : remotes) {
    const auto it = mCache.constFind(r);
    const bool fresh = it != mCache.constEnd() && it->at.isValid() &&
                       it->at.secsTo(now) < kFreshSeconds;
    if (!fresh && !mQueue.contains(r)) {
      mQueue << r;
    }
  }
  pump();
}

double Storage::used(const QString &remote, QString *text) const {
  const auto it = mCache.constFind(remote);
  if (it == mCache.constEnd() || it->total <= 0 || it->used < 0) {
    return -1;
  }
  if (text) {
    *text = tr("%1 free").arg(NiceSize(it->free >= 0 ? it->free : qMax<qint64>(0, it->total - it->used)));
  }
  return qBound(0.0, double(it->used) / double(it->total), 1.0);
}

void Storage::pump() {
  while (mRunning.size() < kParallel && !mQueue.isEmpty()) {
    const QString remote = mQueue.takeFirst();
    // remembered at once, so a quick second request doesn't start another
    Entry &pending = mCache[remote];
    pending.at = QDateTime::currentDateTimeUtc();

    auto *p = new QProcess(this);
    UseRclonePassword(p);
    p->setStandardErrorFile(QProcess::nullDevice());
    mRunning << p;
    auto *timer = new QTimer(p);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, p, [p]() { p->kill(); });

    auto finish = [this, p, remote](bool ok) {
      if (!mRunning.removeOne(p)) {
        return; // already handled (an error after finished, or the reverse)
      }
      p->deleteLater();
      Entry e;
      e.at = QDateTime::currentDateTimeUtc();
      if (ok) {
        const QJsonObject o = QJsonDocument::fromJson(p->readAllStandardOutput()).object();
        auto num = [&o](const char *k) {
          const QJsonValue v = o.value(k);
          return v.isDouble() && v.toDouble() >= 0 ? qint64(v.toDouble()) : qint64(-1);
        };
        e.used = num("used");
        e.total = num("total");
        e.free = num("free"); // what rclone says is left; can be less than total - used
      }
      mCache.insert(remote, e);
      emit updated();
      pump();
    };
    connect(p, &QProcess::finished, this, [finish](int code, QProcess::ExitStatus st) {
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
QLabel *iconTile(const QString &icon, int side) {
  auto *tile = new QLabel;
  tile->setObjectName("HomeIconTile");
  tile->setFixedSize(side, side);
  tile->setAlignment(Qt::AlignCenter);
  const int s = side * 11 / 20;
  auto paint = [tile, icon, s]() {
    tile->setPixmap(Theme::icon(icon, Theme::color("accentText")).pixmap(s, s));
  };
  paint();
  // drawn again in the new colour after a light/dark switch
  QObject::connect(Theme::notifier(), &Theme::Notifier::changed, tile, paint);
  return tile;
}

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
  top->addWidget(iconTile(icon, 32));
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
  auto *steps = new QHBoxLayout;
  steps->setSpacing(14);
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
    head->addWidget(text(QCoreApplication::translate("Home", items[i].title), "HomeCardTitle", false), 1);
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
    steps->addWidget(c, 1);
  }
  v->addLayout(steps);

  // already use rclone?
  {
    QFrame *c = card();
    auto *h = new QHBoxLayout(c);
    h->setContentsMargins(16, 14, 16, 14);
    h->setSpacing(14);
    h->addWidget(iconTile("info", 40), 0, Qt::AlignVCenter);
    auto *tv = new QVBoxLayout;
    tv->setSpacing(2);
    tv->addWidget(text(QObject::tr("Already use rclone?"), "HomeCardTitle", false));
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
  auto *feats = new QHBoxLayout;
  feats->setSpacing(14);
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
    h->addWidget(iconTile(f.first, 32), 0, Qt::AlignVCenter);
    h->addWidget(text(f.second, "HomeCardText"), 1);
    feats->addWidget(c, 1);
  }
  v->addLayout(feats);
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
  auto *link = new QPushButton(tr("Transfers ›"));
  link->setObjectName("HomeLink");
  link->setCursor(Qt::PointingHandCursor);
  connect(link, &QPushButton::clicked, this, &Activity::openTransfers);
  h->addWidget(link, 0, Qt::AlignVCenter);
  relayout();
}

void Activity::set(Part part, const QString &title, const QString &body) {
  mTitle[part]->setText(title);
  mText[part]->setText(body);
  mTitle[part]->setToolTip(title);
  mText[part]->setToolTip(body);
  relayout();
}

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

void emptyState(QWidget *host, const QString &icon, const QString &title, const QString &text) {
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
  body->setMaximumWidth(560);
  auto *h = new QHBoxLayout;
  h->addStretch(1);
  h->addWidget(body, 0);
  h->addStretch(1);
  v->addLayout(h);
  v->addStretch(2);
}

} // namespace Home
