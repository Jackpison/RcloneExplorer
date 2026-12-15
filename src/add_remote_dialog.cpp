#include "add_remote_dialog.h"
#include "rclone_rc.h"
#include "theme.h"
#include "utils.h"

using namespace RemoteSetup;

namespace {

QLabel *plainLabel(const QString &text = QString(), bool secondary = false) {
  auto *l = new QLabel(text);
  l->setTextFormat(Qt::PlainText); // names and rclone messages are shown as typed
  l->setWordWrap(true);
  if (secondary) {
    l->setProperty("secondary", true);
  }
  return l;
}

QLabel *title(const QString &text) {
  auto *l = plainLabel(text);
  l->setStyleSheet("font-size: 17pt; font-weight: 700;"); // the app's style sheet sets sizes
  return l;
}

QString firstLine(const QString &s) {
  const QString t = s.trimmed();
  const int nl = t.indexOf('\n');
  return nl < 0 ? t : t.left(nl).trimmed();
}

QString friendlyLabel(const QString &name) {
  static const QHash<QString, QString> labels = {
      {"user", QObject::tr("User name")},
      {"username", QObject::tr("User name")},
      {"pass", QObject::tr("Password")},
      {"password", QObject::tr("Password")},
      {"host", QObject::tr("Server")},
      {"port", QObject::tr("Port")},
      {"url", QObject::tr("Address (URL)")},
      {"key_file", QObject::tr("Key file")},
      {"2fa", QObject::tr("2FA code")},
      {"scope", QObject::tr("Access")},
      {"region", QObject::tr("Region")},
      {"provider", QObject::tr("Provider")},
      {"endpoint", QObject::tr("Endpoint")},
      {"access_key_id", QObject::tr("Access key ID")},
      {"secret_access_key", QObject::tr("Secret access key")},
      {"apple_id", QObject::tr("Apple ID")},
      {"service", QObject::tr("Service")},
      {"vendor", QObject::tr("Server type")},
      {"client_id", QObject::tr("Client ID")},
      {"client_secret", QObject::tr("Client secret")},
      {"remote", QObject::tr("Remote to use")},
      {"domain", QObject::tr("Domain")},
      {"share", QObject::tr("Share")},
  };
  const QString known = labels.value(name);
  if (!known.isEmpty()) {
    return known;
  }
  QString s = name;
  s.replace('_', ' ');
  if (!s.isEmpty()) {
    s[0] = s[0].toUpper();
  }
  return s;
}

bool isTrue(const QString &s) {
  const QString t = s.trimmed().toLower();
  return t == "true" || t == "yes" || t == "1";
}

} // namespace

AddRemoteDialog::AddRemoteDialog(const QStringList &existing, QWidget *parent)
    : QDialog(parent), mExisting(existing) {
  setWindowTitle(tr("Add a remote"));
  build();
  mPages->setCurrentIndex(ChoosePage);
  startRclone();
}

AddRemoteDialog::AddRemoteDialog(const QString &name, const QString &type, QWidget *parent)
    : QDialog(parent), mSignInAgain(true), mName(name), mType(type) {
  setWindowTitle(tr("Sign in again"));
  build();
  showWorking(tr("Starting…"), QString(), false);
  startRclone();
}

AddRemoteDialog::~AddRemoteDialog() {
  if (mRc) {
    mRc->stop();
  }
}

void AddRemoteDialog::build() {
  setMinimumSize(660, 620);
  resize(740, 660);
  auto *v = new QVBoxLayout(this);
  v->setContentsMargins(20, 18, 20, 16);
  mPages = new QStackedWidget;
  mPages->addWidget(buildChoose());
  mPages->addWidget(buildForm());
  mPages->addWidget(buildQuestion());
  mPages->addWidget(buildWorking());
  mPages->addWidget(buildProblem());
  mPages->addWidget(buildDone());
  v->addWidget(mPages);
  // only the button marked as the main one reacts to Enter
  for (QPushButton *b : findChildren<QPushButton *>()) {
    if (!b->property("accent").toBool()) {
      b->setAutoDefault(false);
    }
  }
}

QPushButton *AddRemoteDialog::rcloneConfigButton(bool large) {
  auto *b = new QPushButton;
  b->setToolTip(tr("Opens rclone's own setup in a terminal window, with every option"));
  QObject::connect(b, &QPushButton::clicked, this, [this]() {
    // nothing half made stays behind
    removeHalfMade([this]() { done(UseRcloneConfig); });
  });
  if (!large) {
    b->setText(tr(">_  Set up in rclone config"));
    return b;
  }
  b->setObjectName("RcloneConfigRow");
  b->setCursor(Qt::PointingHandCursor);
  b->setStyleSheet(
      QString("QPushButton#RcloneConfigRow { text-align: left; border: 1px dashed %1; "
              "border-radius: 10px; background: transparent; padding: 0; "
              "min-height: 60px; max-height: 60px; }"
              "QPushButton#RcloneConfigRow:hover { background: %2; }")
          .arg(Theme::color("text3").name(), Theme::color("subtleHover").name(QColor::HexArgb)));
  auto *h = new QHBoxLayout(b);
  h->setContentsMargins(14, 8, 14, 8);
  h->setSpacing(12);
  auto *term = new QLabel(">_");
  term->setAlignment(Qt::AlignCenter);
  term->setFixedSize(36, 36);
  term->setStyleSheet("background: #1E1E1E; color: #E8E6E3; border-radius: 8px; "
                      "font-family: monospace; font-weight: 700;");
  h->addWidget(term);
  auto *texts = new QVBoxLayout;
  texts->setSpacing(1);
  auto *t = plainLabel(tr("Set up in rclone config"));
  t->setStyleSheet("font-weight: 600;");
  texts->addWidget(t);
  texts->addWidget(plainLabel(tr("Answer rclone's own questions in a terminal, with every option"),
                              true));
  h->addLayout(texts, 1);
  auto *open = plainLabel(tr("Open ›"), true);
  h->addWidget(open);
  for (QLabel *l : {term, t, open}) {
    l->setAttribute(Qt::WA_TransparentForMouseEvents);
  }
  for (QLabel *l : b->findChildren<QLabel *>()) {
    l->setAttribute(Qt::WA_TransparentForMouseEvents);
  }
  return b;
}

// --------------------------------------------------------------- choose --

QWidget *AddRemoteDialog::buildChoose() {
  auto *page = new QWidget;
  auto *v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(12);
  v->addWidget(title(tr("Add a remote")));
  v->addWidget(plainLabel(tr("Choose where your files are. rclone sets it up and keeps the "
                             "settings in its own rclone.conf."),
                          true));

  mSearch = new QLineEdit;
  mSearch->setPlaceholderText(tr("Search %1 services").arg(QStringLiteral("70+")));
  mSearch->addAction(Theme::icon("search"), QLineEdit::LeadingPosition);
  mSearch->setClearButtonEnabled(true);
  v->addWidget(mSearch);

  mTiles = new QWidget;
  auto *grid = new QGridLayout(mTiles);
  grid->setContentsMargins(0, 0, 0, 0);
  grid->setSpacing(8);
  const QStringList types = popularTypes();
  for (int i = 0; i < types.size(); ++i) {
    const QString &type = types[i];
    Provider p;
    p.name = type;
    auto *tile = new QToolButton;
    tile->setText(displayName(p));
    tile->setIcon(Theme::remoteIcon(type));
    tile->setIconSize(QSize(32, 32));
    tile->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    tile->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    tile->setFixedHeight(84);
    tile->setCursor(Qt::PointingHandCursor);
    tile->setProperty("serviceTile", true);
    tile->setStyleSheet(
        QString("QToolButton { background: %1; border: 1px solid %2; border-radius: 10px; "
                "padding: 6px; }"
                "QToolButton:hover { background: %3; border-color: %4; }"
                "QToolButton:focus { border-color: %4; }")
            .arg(Theme::color("card").name(), Theme::color("cardStroke").name(),
                 Theme::color("cardHover").name(), Theme::accent().name()));
    QObject::connect(tile, &QToolButton::clicked, this, [this, type]() { choose(type); });
    grid->addWidget(tile, i / 4, i % 4);
  }
  v->addWidget(mTiles);

  mAll = new QListWidget;
  mAll->setIconSize(QSize(22, 22));
  mAll->setUniformItemSizes(true);
  mAll->hide();
  // after the key or click is handled (Enter would also press the next page's button)
  auto pick = [this](QListWidgetItem *it) {
    const QString type = it->data(Qt::UserRole).toString();
    QTimer::singleShot(0, this, [this, type]() {
      if (mPages->currentIndex() == ChoosePage) {
        choose(type);
      }
    });
  };
  QObject::connect(mAll, &QListWidget::itemActivated, this, pick);
  QObject::connect(mAll, &QListWidget::itemClicked, this, pick);
  v->addWidget(mAll, 1);

  auto *row = new QHBoxLayout;
  mLoading = plainLabel(tr("Starting rclone…"), true);
  row->addWidget(mLoading, 1);
  mShowAll = new QPushButton(tr("All services"));
  mShowAll->setEnabled(false);
  QObject::connect(mShowAll, &QPushButton::clicked, this, [this]() {
    const bool showing = mAll->isVisible() && mSearch->text().isEmpty();
    if (showing) {
      showList(false);
      mShowAll->setText(tr("All services"));
    } else {
      filterServices(QString());
      showList(true);
      mShowAll->setText(tr("Common services"));
    }
  });
  row->addWidget(mShowAll);
  v->addLayout(row);
  // the list takes the room when shown; otherwise the space stays below the tiles
  v->addStretch(1);
  mChooseLayout = v;
  mChooseStretch = v->count() - 1;

  v->addWidget(rcloneConfigButton(true));

  auto *bar = new QHBoxLayout;
  bar->addStretch(1);
  auto *cancel = new QPushButton(tr("Cancel"));
  QObject::connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
  bar->addWidget(cancel);
  v->addLayout(bar);

  QObject::connect(mSearch, &QLineEdit::textChanged, this, [this](const QString &t) {
    if (t.trimmed().isEmpty()) {
      showList(false);
      mShowAll->setText(tr("All services"));
    } else {
      filterServices(t);
      showList(true);
    }
  });
  QObject::connect(mSearch, &QLineEdit::returnPressed, this, [this]() {
    for (int i = 0; i < mAll->count(); ++i) {
      if (!mAll->item(i)->isHidden()) {
        const QString type = mAll->item(i)->data(Qt::UserRole).toString();
        // after this Enter is handled, or it would also press the next page's button
        QTimer::singleShot(0, this, [this, type]() { choose(type); });
        return;
      }
    }
  });
  return page;
}

void AddRemoteDialog::showList(bool list) {
  mAll->setVisible(list);
  mTiles->setVisible(!list);
  mChooseLayout->setStretch(mChooseStretch, list ? 0 : 1);
}

void AddRemoteDialog::filterServices(const QString &text) {
  // best matches first; with no text, all of them by name
  QList<QListWidgetItem *> items;
  while (mAll->count() > 0) {
    items << mAll->takeItem(0);
  }
  QList<QPair<int, QListWidgetItem *>> ranked;
  for (QListWidgetItem *it : std::as_const(items)) {
    const int score = searchScore(text, it->text(), it->data(Qt::UserRole).toString(),
                                  it->toolTip());
    ranked << qMakePair(score < 0 ? 1000 : score, it);
    it->setHidden(score < 0);
  }
  std::stable_sort(ranked.begin(), ranked.end(), [](const auto &x, const auto &y) {
    if (x.first != y.first) {
      return x.first < y.first;
    }
    return x.second->text().compare(y.second->text(), Qt::CaseInsensitive) < 0;
  });
  for (const auto &r : std::as_const(ranked)) {
    mAll->addItem(r.second);
  }
  // takeItem/addItem forget the hidden state on some Qt versions: set it again
  for (int i = 0; i < mAll->count(); ++i) {
    mAll->item(i)->setHidden(ranked[i].first == 1000);
  }
  if (mAll->count() > 0) {
    mAll->scrollToTop();
  }
}

void AddRemoteDialog::startRclone() {
  mRc = new RcloneRc(this);
  QObject::connect(mRc, &RcloneRc::failed, this, [this](const QString &error) {
    if (mFinished || mPending) {
      return; // a request waiting on rclone reports it with its own answer
    }
    if (mProviders.isEmpty() || mPages->currentIndex() == WorkingPage) {
      problem(tr("rclone stopped"), error, false);
    }
    // otherwise it is started again when it is needed
  });
  QObject::connect(mRc, &RcloneRc::signInLink, this, [this](const QString &url, bool opened) {
    mLink = url;
    if (!opened) {
      // rclone found no way to open a browser here (a Flatpak, a missing
      // xdg-open): open it the desktop's own way
      QDesktopServices::openUrl(QUrl(url));
    }
    if (mPages->currentIndex() == WorkingPage) {
      showWorking(tr("Sign in in your browser"),
                  tr("Your browser opened the sign-in page. Allow rclone access there, "
                     "and this window carries on by itself."),
                  true);
    }
  });
  QObject::connect(mRc, &RcloneRc::ready, this, [this]() {
    if (!mProviders.isEmpty()) {
      return; // started again after it stopped: nothing to load
    }
    mRc->call("config/providers", {}, [this](const QJsonObject &a, const QString &error) {
      if (!error.isEmpty() || a.contains("error")) {
        problem(tr("rclone did not answer"),
                error.isEmpty() ? a.value("error").toString() : error, false);
        return;
      }
      mProviders = parseProviders(a);
      std::sort(mProviders.begin(), mProviders.end(),
                [](const Provider &x, const Provider &y) {
                  return displayName(x).compare(displayName(y), Qt::CaseInsensitive) < 0;
                });
      mAll->clear();
      for (const Provider &p : std::as_const(mProviders)) {
        auto *it = new QListWidgetItem(Theme::remoteIcon(p.name), displayName(p));
        it->setData(Qt::UserRole, p.name);
        it->setToolTip(p.description);
        mAll->addItem(it);
      }
      mLoading->setText(tr("%n services", "", int(mProviders.size())));
      mShowAll->setEnabled(true);
      filterServices(mSearch->text());
      if (mSignInAgain) {
        send(signInAgainRequest(mName), false);
        return;
      }
      // the names in rclone.conf now, in case it changed since the list was read
      mRc->call("config/listremotes", {}, [this](const QJsonObject &r, const QString &) {
        const QJsonArray names = r.value("remotes").toArray();
        for (const QJsonValue &n : names) {
          if (!mExisting.contains(n.toString())) {
            mExisting << n.toString();
          }
        }
      });
    });
  });
  mRc->start();
}

const Provider *AddRemoteDialog::provider(const QString &type) const {
  for (const Provider &p : mProviders) {
    if (p.name == type) {
      return &p;
    }
  }
  return nullptr;
}

void AddRemoteDialog::choose(const QString &type) {
  const Provider *p = provider(type);
  if (!p) {
    if (mProviders.isEmpty()) {
      mLoading->setText(tr("Still starting rclone, one moment…"));
    } else {
      Theme::warn(this, tr("Add a remote"),
                  tr("This version of rclone doesn't know this service."),
                  tr("Update rclone in Preferences, or choose another service."));
    }
    return;
  }
  mType = type;
  fillForm(*p);
  mPages->setCurrentIndex(FormPage);
  mNameEdit->setFocus();
  mNameEdit->selectAll();
}

// ----------------------------------------------------------------- form --

QWidget *AddRemoteDialog::buildForm() {
  auto *page = new QWidget;
  auto *v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(10);

  auto *head = new QHBoxLayout;
  mFormIcon = new QLabel;
  mFormIcon->setFixedSize(40, 40);
  head->addWidget(mFormIcon);
  mFormTitle = title(QString());
  head->addWidget(mFormTitle, 1);
  v->addLayout(head);

  mFormError = plainLabel();
  mFormError->setStyleSheet(QString("color: %1;").arg(Theme::color("critical").name()));
  mFormError->setTextInteractionFlags(Qt::TextSelectableByMouse);
  mFormError->hide();
  v->addWidget(mFormError);

  auto *scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  auto *inner = new QWidget;
  inner->setObjectName("FormInner");
  inner->setStyleSheet("QWidget#FormInner { background: transparent; }");
  scroll->viewport()->setAutoFillBackground(false);
  auto *iv = new QVBoxLayout(inner);
  iv->setContentsMargins(0, 0, 8, 0);
  iv->setSpacing(10);

  auto *nameLabel = plainLabel(tr("Name"));
  iv->addWidget(nameLabel);
  mNameEdit = new QLineEdit;
  mNameEdit->setMaxLength(100);
  iv->addWidget(mNameEdit);
  mNameError = plainLabel();
  mNameError->setStyleSheet(QString("color: %1;").arg(Theme::color("critical").name()));
  mNameError->hide();
  iv->addWidget(mNameError);
  QObject::connect(mNameEdit, &QLineEdit::textEdited, this, [this]() {
    const QString why = checkName(mNameEdit->text(), mExisting);
    mNameError->setText(why);
    mNameError->setVisible(!why.isEmpty() && !mNameEdit->text().isEmpty());
  });

  mFormBody = new QWidget;
  auto *fb = new QVBoxLayout(mFormBody);
  fb->setContentsMargins(0, 0, 0, 0);
  fb->setSpacing(10);
  iv->addWidget(mFormBody);

  mMoreToggle = new QToolButton;
  mMoreToggle->setText(tr("More options"));
  mMoreToggle->setCheckable(true);
  mMoreToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  mMoreToggle->setArrowType(Qt::RightArrow);
  mMoreToggle->setAutoRaise(true);
  iv->addWidget(mMoreToggle, 0, Qt::AlignLeft);

  mMoreBody = new QWidget;
  auto *mb = new QVBoxLayout(mMoreBody);
  mb->setContentsMargins(0, 0, 0, 0);
  mb->setSpacing(10);
  mMoreBody->hide();
  iv->addWidget(mMoreBody);
  QObject::connect(mMoreToggle, &QToolButton::toggled, this, [this](bool on) {
    mMoreToggle->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
    mMoreBody->setVisible(on);
  });

  iv->addStretch(1);
  scroll->setWidget(inner);
  v->addWidget(scroll, 1);

  mFormNote = plainLabel(QString(), true);
  v->addWidget(mFormNote);

  auto *bar = new QHBoxLayout;
  bar->addWidget(rcloneConfigButton(false));
  bar->addStretch(1);
  auto *back = new QPushButton(tr("Back"));
  QObject::connect(back, &QPushButton::clicked, this, [this]() {
    mPages->setCurrentIndex(ChoosePage);
    mSearch->setFocus();
  });
  bar->addWidget(back);
  mSubmit = new QPushButton;
  mSubmit->setProperty("accent", true);
  mSubmit->setDefault(true);
  QObject::connect(mSubmit, &QPushButton::clicked, this, &AddRemoteDialog::submit);
  bar->addWidget(mSubmit);
  v->addLayout(bar);
  return page;
}

QWidget *AddRemoteDialog::makeEditor(const Option &o, QLineEdit **other) {
  *other = nullptr;
  if (o.type == QLatin1String("bool") && o.examples.isEmpty()) {
    auto *c = new QCheckBox(firstLine(o.help));
    c->setChecked(isTrue(o.defaultStr));
    return c;
  }
  if (!o.examples.isEmpty()) {
    auto *c = new QComboBox;
    c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    c->setMinimumContentsLength(24);
    if (!o.exclusive) {
      auto *e = new QLineEdit;
      e->setPlaceholderText(tr("Type the value"));
      e->hide();
      *other = e;
      QObject::connect(c, &QComboBox::currentIndexChanged, e, [c, e]() {
        const bool on = c->currentData().toString() == otherValue();
        e->setVisible(on);
        if (on) {
          e->setFocus();
        }
      });
    }
    return c; // filled by fillChoices (the entries can depend on the S3 provider)
  }
  auto *e = new QLineEdit;
  // rclone marks S3's secret key as a plain value; it is still a secret
  if (o.password || o.name.contains(QLatin1String("secret"))) {
    e->setEchoMode(QLineEdit::Password);
    QAction *show = e->addAction(Theme::icon("eye"), QLineEdit::TrailingPosition);
    show->setCheckable(true);
    show->setToolTip(tr("Show the password"));
    QObject::connect(show, &QAction::toggled, e, [e, show](bool on) {
      e->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
      show->setToolTip(on ? tr("Hide the password") : tr("Show the password"));
    });
  }
  QString placeholder = o.defaultStr;
  if (placeholder.isEmpty()) {
    placeholder = firstLine(o.help);
  }
  if (placeholder.length() > 70) {
    placeholder = placeholder.left(67).trimmed() + QStringLiteral("…");
  }
  e->setPlaceholderText(placeholder);
  if (o.type == QLatin1String("int")) {
    e->setValidator(new QRegularExpressionValidator(QRegularExpression("\\d{0,9}"), e));
  }
  return e;
}

void AddRemoteDialog::fillChoices(QComboBox *c, QLineEdit *other, const Option &o,
                                  const QString &provider) {
  // keep what was picked when the list changes, if it is still there
  const QString keep = c->count() > 0 ? c->currentData().toString() : QString();
  const bool kept = c->count() > 0;
  int selected = 0;
  const QList<Choice> list = choices(o, provider, &selected);
  const QSignalBlocker block(c);
  c->clear();
  for (const Choice &ch : list) {
    c->addItem(ch.text, ch.value);
    c->setItemData(c->count() - 1, ch.tip, Qt::ToolTipRole);
  }
  if (kept) {
    const int i = c->findData(keep);
    if (i >= 0) {
      selected = i;
    }
  }
  c->setCurrentIndex(selected);
  if (other) {
    other->setVisible(c->currentData().toString() == otherValue());
  }
}

void AddRemoteDialog::fillForm(const Provider &p) {
  mFormError->hide();
  mNameError->hide();
  mFormIcon->setPixmap(Theme::remoteIcon(p.name).pixmap(40, 40));
  mFormTitle->setText(displayName(p));
  mNameEdit->setText(suggestName(displayName(p), mExisting));

  for (const Field &f : std::as_const(mFields)) {
    delete f.row;
  }
  mFields.clear();
  mMoreToggle->setChecked(false);

  int more = 0;
  for (const Option &o : p.options) {
    const Place place = placeOf(o);
    if (place == Place::None) {
      continue;
    }
    Field f;
    f.option = o;
    f.row = new QWidget;
    auto *rv = new QVBoxLayout(f.row);
    rv->setContentsMargins(0, 0, 0, 0);
    rv->setSpacing(4);
    f.editor = makeEditor(o, &f.other);
    if (!qobject_cast<QCheckBox *>(f.editor)) {
      // a list without "Default" always has a value
      const bool alwaysSet = o.required || o.name == QLatin1String("scope") ||
                             o.name == QLatin1String("provider");
      f.label = plainLabel(friendlyLabel(o.name) + (alwaysSet ? QString() : tr("  (optional)")));
      rv->addWidget(f.label);
    }
    rv->addWidget(f.editor);
    if (f.other) {
      rv->addWidget(f.other);
    }
    f.row->setToolTip(o.help.trimmed());
    if (place == Place::Main) {
      mFormBody->layout()->addWidget(f.row);
    } else {
      mMoreBody->layout()->addWidget(f.row);
      ++more;
    }
    if (o.name == QLatin1String("provider")) {
      if (auto *c = qobject_cast<QComboBox *>(f.editor)) {
        QObject::connect(c, &QComboBox::currentIndexChanged, this, [this]() { applyS3Provider(); });
      }
    }
    mFields << f;
  }
  mMoreToggle->setVisible(more > 0);
  for (const Field &f : std::as_const(mFields)) {
    if (f.option.name == QLatin1String("provider")) {
      if (auto *c = qobject_cast<QComboBox *>(f.editor)) {
        fillChoices(c, f.other, f.option, QString());
      }
    }
  }
  mS3Provider = QStringLiteral("\x01"); // fill every other list once
  applyS3Provider();

  const bool browser = usesBrowserSignIn(p);
  bool secrets = false;
  for (const Field &f : std::as_const(mFields)) {
    secrets = secrets || f.option.password;
  }
  mFormNote->setVisible(browser || secrets);
  mSubmit->setText(browser ? tr("Sign in with browser") : tr("Connect"));
  mFormNote->setText(browser ? tr("Your browser opens %1's sign-in page. Rclone Explorer "
                                  "never sees your password.")
                                   .arg(displayName(p))
                             : tr("Passwords are kept by rclone in rclone.conf, scrambled "
                                  "(not encrypted) unless rclone.conf has a password."));
}

void AddRemoteDialog::applyS3Provider() {
  QString provider;
  for (const Field &f : std::as_const(mFields)) {
    if (f.option.name == QLatin1String("provider")) {
      provider = editorValue(f);
    }
  }
  if (provider == mS3Provider) {
    return;
  }
  mS3Provider = provider;
  for (const Field &f : std::as_const(mFields)) {
    if (f.option.name == QLatin1String("provider")) {
      continue;
    }
    f.row->setVisible(matchesProvider(f.option.provider, provider));
    if (auto *c = qobject_cast<QComboBox *>(f.editor)) {
      fillChoices(c, f.other, f.option, provider);
    }
  }
}

QString AddRemoteDialog::editorValue(const Field &f) const {
  if (auto *c = qobject_cast<QCheckBox *>(f.editor)) {
    return c->isChecked() ? "true" : "false";
  }
  if (auto *c = qobject_cast<QComboBox *>(f.editor)) {
    const QString v = c->currentData().toString();
    if (v == otherValue()) {
      return f.other ? f.other->text().trimmed() : QString();
    }
    return v;
  }
  if (auto *e = qobject_cast<QLineEdit *>(f.editor)) {
    // passwords are used exactly as typed
    return f.option.password ? e->text() : e->text().trimmed();
  }
  return QString();
}

void AddRemoteDialog::submit() {
  mFormError->hide();
  const QString name = mNameEdit->text();
  const QString why = checkName(name, mExisting);
  if (!why.isEmpty()) {
    mNameError->setText(why);
    mNameError->show();
    mNameEdit->setFocus();
    return;
  }
  QJsonObject params;
  for (const Field &f : std::as_const(mFields)) {
    if (!f.row->isVisibleTo(f.row->parentWidget()) && f.option.name != QLatin1String("provider")) {
      continue; // not for this S3 provider
    }
    const QString value = editorValue(f);
    if (f.option.required && value.isEmpty()) {
      mFormError->setText(tr("Fill in “%1”.").arg(friendlyLabel(f.option.name)));
      mFormError->show();
      if (mMoreBody->isAncestorOf(f.editor)) {
        mMoreToggle->setChecked(true);
      }
      f.editor->setFocus();
      return;
    }
    if (value.isEmpty() || value == f.option.defaultStr) {
      continue;
    }
    if (f.option.type == QLatin1String("bool") && isTrue(value) == isTrue(f.option.defaultStr)) {
      continue;
    }
    params.insert(f.option.name, value);
  }
  if (!mRc->isReady()) {
    // rclone's helper stopped since the list was loaded: start it again first
    showWorking(tr("Starting rclone…"), QString(), false);
    auto once = std::make_shared<QMetaObject::Connection>();
    *once = QObject::connect(mRc, &RcloneRc::ready, this, [this, once]() {
      QObject::disconnect(*once);
      mPages->setCurrentIndex(FormPage);
      submit();
    });
    mRc->restart();
    return;
  }
  mName = name;
  mCreated = true;
  showWorking(tr("Setting up %1…").arg(mName), QString(), false);
  send(createRequest(mName, mType, params), true);
}

// --------------------------------------------------------------- setup --

void AddRemoteDialog::send(const QJsonObject &body, bool create) {
  const QString path = create ? QStringLiteral("config/create") : QStringLiteral("config/update");
  // no time limit: a browser sign-in takes as long as it takes
  mPending = mRc->call(path, body,
                       [this](const QJsonObject &a, const QString &e) { handle(a, e); }, 0);
}

void AddRemoteDialog::handle(const QJsonObject &answer, const QString &error) {
  mPending = nullptr;
  if (!error.isEmpty()) {
    fail(error);
    return;
  }
  const Step step = parseStep(answer);
  switch (step.kind) {
  case Step::Error:
    fail(step.error);
    return;
  case Step::Done:
    checkConnection();
    return;
  case Step::Question: {
    QString auto_;
    if (autoAnswer(step.question, mSignInAgain, &auto_)) {
      const bool browser = step.question.name == QLatin1String("config_is_local");
      if (browser) {
        mLink.clear();
        showWorking(tr("Opening your browser…"),
                    tr("Sign in there and allow rclone access. This window carries on by "
                       "itself."),
                    false);
      }
      send(answerRequest(mName, step.state, auto_), false);
      return;
    }
    ask(step);
    return;
  }
  }
}

// ------------------------------------------------------------ question --

QWidget *AddRemoteDialog::buildQuestion() {
  auto *page = new QWidget;
  auto *v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(12);
  v->addWidget(title(tr("rclone asks")));
  mQuestionText = new QLabel;
  mQuestionText->setTextFormat(Qt::RichText); // made safe by linkify()
  mQuestionText->setWordWrap(true);
  mQuestionText->setOpenExternalLinks(true);
  mQuestionText->setTextInteractionFlags(Qt::TextBrowserInteraction);
  v->addWidget(mQuestionText);
  mQuestionHost = new QWidget;
  auto *qh = new QVBoxLayout(mQuestionHost);
  qh->setContentsMargins(0, 4, 0, 0);
  v->addWidget(mQuestionHost);
  v->addStretch(1);
  auto *bar = new QHBoxLayout;
  bar->addStretch(1);
  auto *cancel = new QPushButton(tr("Cancel"));
  QObject::connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
  bar->addWidget(cancel);
  auto *next = new QPushButton(tr("Next"));
  next->setProperty("accent", true);
  next->setDefault(true);
  QObject::connect(next, &QPushButton::clicked, this, &AddRemoteDialog::answer);
  bar->addWidget(next);
  v->addLayout(bar);
  return page;
}

void AddRemoteDialog::ask(const Step &step) {
  mQuestionState = step.state;
  mQuestion = step.question;
  mQuestionText->setText(linkify(step.question.help.trimmed()));
  QLayout *l = mQuestionHost->layout();
  while (QLayoutItem *it = l->takeAt(0)) {
    delete it->widget();
    delete it;
  }
  mAnswerEditor = nullptr;
  mAnswerOther = nullptr;
  delete mAnswerGroup;
  mAnswerGroup = nullptr;

  const Option &q = step.question;
  if (!q.examples.isEmpty() && (q.exclusive || q.type == QLatin1String("bool")) &&
      q.examples.size() <= 8) {
    mAnswerGroup = new QButtonGroup(this);
    for (int i = 0; i < q.examples.size(); ++i) {
      const Example &e = q.examples[i];
      QString text = firstLine(e.help);
      if (text.isEmpty()) {
        text = e.value;
      }
      auto *r = new QRadioButton(text);
      r->setToolTip(e.help.trimmed());
      r->setProperty("value", e.value);
      if (e.value == q.defaultStr || (i == 0 && q.defaultStr.isEmpty())) {
        r->setChecked(true);
      }
      mAnswerGroup->addButton(r, i);
      l->addWidget(r);
    }
  } else {
    mAnswerEditor = makeEditor(q, &mAnswerOther);
    if (auto *c = qobject_cast<QComboBox *>(mAnswerEditor)) {
      fillChoices(c, mAnswerOther, q, QString());
    } else if (auto *e = qobject_cast<QLineEdit *>(mAnswerEditor)) {
      e->setText(q.password ? QString() : q.defaultStr);
    }
    l->addWidget(mAnswerEditor);
    if (mAnswerOther) {
      l->addWidget(mAnswerOther);
    }
    mAnswerEditor->setFocus();
  }
  mPages->setCurrentIndex(QuestionPage);
}

void AddRemoteDialog::answer() {
  QString value;
  if (mAnswerGroup) {
    if (QAbstractButton *b = mAnswerGroup->checkedButton()) {
      value = b->property("value").toString();
    }
  } else if (auto *c = qobject_cast<QComboBox *>(mAnswerEditor)) {
    value = c->currentData().toString();
    if (value == otherValue()) {
      value = mAnswerOther ? mAnswerOther->text().trimmed() : QString();
    }
  } else if (auto *c = qobject_cast<QCheckBox *>(mAnswerEditor)) {
    value = c->isChecked() ? "true" : "false";
  } else if (auto *e = qobject_cast<QLineEdit *>(mAnswerEditor)) {
    value = mQuestion.password ? e->text() : e->text().trimmed();
  }
  if (value.isEmpty() && mQuestion.required) {
    if (mAnswerEditor) {
      mAnswerEditor->setFocus();
    }
    return;
  }
  showWorking(tr("Setting up %1…").arg(mName), QString(), false);
  send(answerRequest(mName, mQuestionState, value), false);
}

// ------------------------------------------------------------- working --

QWidget *AddRemoteDialog::buildWorking() {
  auto *page = new QWidget;
  auto *v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->addStretch(2);
  mWorkIcon = new QLabel;
  mWorkIcon->setAlignment(Qt::AlignCenter);
  v->addWidget(mWorkIcon);
  v->addSpacing(8);
  mWorkTitle = title(QString());
  mWorkTitle->setAlignment(Qt::AlignCenter);
  v->addWidget(mWorkTitle);
  v->addSpacing(8);
  mWorkText = plainLabel(QString(), true);
  mWorkText->setAlignment(Qt::AlignCenter);
  v->addWidget(mWorkText);
  v->addSpacing(14);
  auto *busy = new QProgressBar;
  busy->setRange(0, 0);
  busy->setTextVisible(false);
  busy->setFixedWidth(220);
  busy->setMaximumHeight(6);
  v->addWidget(busy, 0, Qt::AlignHCenter);
  v->addSpacing(18);

  mLinkRow = new QWidget;
  auto *lr = new QHBoxLayout(mLinkRow);
  lr->setContentsMargins(0, 0, 0, 0);
  lr->addStretch(1);
  auto *again = new QPushButton(tr("Open the sign-in page again"));
  QObject::connect(again, &QPushButton::clicked, this, [this]() {
    if (!mLink.isEmpty()) {
      QDesktopServices::openUrl(QUrl(mLink));
    }
  });
  lr->addWidget(again);
  auto *copy = new QPushButton(Theme::icon("copy"), tr("Copy the sign-in link"));
  QObject::connect(copy, &QPushButton::clicked, this, [this, copy]() {
    if (!mLink.isEmpty()) {
      QGuiApplication::clipboard()->setText(mLink);
      copy->setText(tr("Copied"));
      QTimer::singleShot(1800, copy, [copy]() { copy->setText(tr("Copy the sign-in link")); });
    }
  });
  lr->addWidget(copy);
  lr->addStretch(1);
  v->addWidget(mLinkRow);
  v->addStretch(3);

  auto *bar = new QHBoxLayout;
  bar->addStretch(1);
  auto *cancel = new QPushButton(tr("Cancel"));
  QObject::connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
  bar->addWidget(cancel);
  v->addLayout(bar);
  return page;
}

void AddRemoteDialog::showWorking(const QString &t, const QString &text, bool signIn) {
  mWorkTitle->setText(t);
  mWorkIcon->setPixmap(mType.isEmpty() ? QPixmap() : Theme::remoteIcon(mType).pixmap(48, 48));
  mWorkText->setText(text);
  mWorkText->setVisible(!text.isEmpty());
  mLinkRow->setVisible(signIn && !mLink.isEmpty());
  mPages->setCurrentIndex(WorkingPage);
}

// ------------------------------------------------------- check and end --

void AddRemoteDialog::checkConnection() {
  showWorking(tr("Checking the connection…"),
              tr("Listing the top folder of %1 to make sure it works.").arg(mName), false);
  const QJsonObject body{{"fs", mName + ":"}, {"remote", ""}};
  mPending = mRc->call(
      "operations/list", body,
      [this](const QJsonObject &a, const QString &error) {
        mPending = nullptr;
        QString why = error;
        if (why.isEmpty() && a.contains("error")) {
          why = a.value("error").toString();
        }
        if (why.isEmpty()) {
          finish();
          return;
        }
        problem(tr("%1 was set up, but it doesn't connect").arg(mName), why, true);
      },
      30000);
}

void AddRemoteDialog::finish() {
  mFinished = true;
  const Provider *p = provider(mType);
  Provider fallback;
  fallback.name = mType;
  mDoneIcon->setPixmap(Theme::remoteIcon(mType).pixmap(56, 56));
  mDoneTitle->setText(mSignInAgain ? tr("Signed in again") : tr("%1 is ready").arg(mName));
  mDoneText->setText(mSignInAgain
                         ? tr("%1 works again.").arg(mName)
                         : tr("You'll find it in your remotes list (%1). rclone keeps its "
                              "settings in rclone.conf.")
                               .arg(displayName(p ? *p : fallback)));
  mDoneOpen->setText(tr("Open %1").arg(mName));
  mPages->setCurrentIndex(DonePage);
  mDoneOpen->setFocus();
  if (mRc) {
    mRc->stop(); // nothing more to ask rclone
  }
}

QWidget *AddRemoteDialog::buildDone() {
  auto *page = new QWidget;
  auto *v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->addStretch(2);
  mDoneIcon = new QLabel;
  mDoneIcon->setAlignment(Qt::AlignCenter);
  v->addWidget(mDoneIcon);
  v->addSpacing(10);
  mDoneTitle = title(QString());
  mDoneTitle->setAlignment(Qt::AlignCenter);
  v->addWidget(mDoneTitle);
  mDoneText = plainLabel(QString(), true);
  mDoneText->setAlignment(Qt::AlignCenter);
  v->addWidget(mDoneText);
  v->addStretch(3);
  auto *bar = new QHBoxLayout;
  bar->addStretch(1);
  auto *close = new QPushButton(tr("Close"));
  QObject::connect(close, &QPushButton::clicked, this, &QDialog::accept);
  bar->addWidget(close);
  mDoneOpen = new QPushButton;
  mDoneOpen->setProperty("accent", true);
  mDoneOpen->setDefault(true);
  QObject::connect(mDoneOpen, &QPushButton::clicked, this, [this]() {
    mOpen = true;
    accept();
  });
  bar->addWidget(mDoneOpen);
  v->addLayout(bar);
  return page;
}

QWidget *AddRemoteDialog::buildProblem() {
  auto *page = new QWidget;
  auto *v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(12);
  mProblemTitle = title(QString());
  v->addWidget(mProblemTitle);
  mProblemHint = plainLabel(QString(), true);
  v->addWidget(mProblemHint);
  mProblemText = plainLabel();
  mProblemText->setTextInteractionFlags(Qt::TextSelectableByMouse);
  mProblemText->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  mProblemText->setObjectName("ProblemText");
  mProblemText->setStyleSheet(
      QString("QLabel#ProblemText { background: %1; border: 1px solid %2; border-radius: 8px; "
              "padding: 10px; }")
          .arg(Theme::color("card").name(), Theme::color("cardStroke").name()));
  mProblemText->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
  v->addWidget(mProblemText);
  v->addStretch(1);
  auto *bar = new QHBoxLayout;
  mProblemKeep = new QPushButton(tr("Keep it anyway"));
  mProblemKeep->setToolTip(tr("Keep the remote as it is, for example when the service is "
                              "only down for a moment"));
  QObject::connect(mProblemKeep, &QPushButton::clicked, this, [this]() { finish(); });
  bar->addWidget(mProblemKeep);
  bar->addStretch(1);
  mProblemClose = new QPushButton(tr("Close"));
  QObject::connect(mProblemClose, &QPushButton::clicked, this, &QDialog::reject);
  bar->addWidget(mProblemClose);
  mProblemBack = new QPushButton(tr("Back to the settings"));
  mProblemBack->setProperty("accent", true);
  mProblemBack->setDefault(true);
  QObject::connect(mProblemBack, &QPushButton::clicked, this, [this]() {
    removeHalfMade([this]() {
      mPages->setCurrentIndex(FormPage);
      mNameEdit->setFocus();
    });
  });
  bar->addWidget(mProblemBack);
  v->addLayout(bar);
  return page;
}

void AddRemoteDialog::problem(const QString &t, const QString &text, bool connection) {
  mProblemTitle->setText(t);
  QString shown = text.trimmed();
  if (shown.length() > 1200) {
    shown = shown.left(1200) + QStringLiteral("…"); // the page has no room for more
  }
  mProblemText->setText(shown);
  mProblemHint->setText(
      connection
          ? (mSignInAgain ? tr("rclone's message:")
                          : tr("Check the settings and try again: Back to the settings removes "
                               "this unfinished remote first. Or keep it, for example when the "
                               "service is only down for a moment. rclone's message:"))
          : tr("rclone's message:"));
  const bool rcAlive = mRc && mRc->isReady();
  mProblemBack->setVisible(connection && !mSignInAgain && rcAlive);
  mProblemKeep->setVisible(connection && !mSignInAgain);
  // closing removes a remote that was not kept: say so
  mProblemClose->setText(mCreated && !mSignInAgain ? tr("Cancel") : tr("Close"));
  mPages->setCurrentIndex(ProblemPage);
}

void AddRemoteDialog::fail(const QString &error) {
  if (mSignInAgain) {
    problem(tr("Signing in again didn't work"), error, false);
    return;
  }
  // nothing half made stays in rclone.conf; the form keeps what was typed
  removeHalfMade([this, error]() {
    mFormError->setText(tr("rclone couldn't set it up:\n%1").arg(error));
    mFormError->show();
    mPages->setCurrentIndex(FormPage);
  });
}

void AddRemoteDialog::removeHalfMade(std::function<void()> then) {
  if (!mCreated || mSignInAgain || mFinished || mName.isEmpty()) {
    then();
    return;
  }
  if (mPending) {
    mPending->setProperty("cancelled", true);
    mPending->abort(); // also stops rclone waiting for a browser sign-in
    mPending = nullptr;
  }
  mCreated = false;
  const QString name = mName;
  // with rclone itself, in the background, when its helper can't do it
  auto removeWithRclone = [name]() {
    auto *p = new QProcess(qApp);
    UseRclonePassword(p);
    QObject::connect(p, &QProcess::finished, p, &QObject::deleteLater);
    QObject::connect(p, &QProcess::errorOccurred, p, &QObject::deleteLater);
    p->start(GetRclone(),
             QStringList() << "config" << "delete" << name << GetRcloneConf()
                           << "--ask-password=false",
             QIODevice::NotOpen);
  };
  if (mRc && mRc->isReady()) {
    showWorking(tr("Removing the unfinished %1…").arg(name), QString(), false);
    mRc->call("config/delete", QJsonObject{{"name", name}},
              [then, removeWithRclone](const QJsonObject &a, const QString &error) {
                if (!error.isEmpty() || a.contains("error")) {
                  removeWithRclone();
                }
                then();
              },
              10000);
    return;
  }
  removeWithRclone();
  then();
}

void AddRemoteDialog::reject() {
  if (mFinished) {
    // the remote is there; Close and Esc after "done" still count as done
    QDialog::accept();
    return;
  }
  if (mCreated && !mSignInAgain) {
    // stop rclone first, so a sign-in it is waiting for can't finish afterwards
    if (mPending) {
      mPending->setProperty("cancelled", true);
      mPending->abort();
      mPending = nullptr;
    }
    if (mRc) {
      mRc->stop();
    }
    removeHalfMade([]() {});
  }
  QDialog::reject();
}
