#include "encryption_page.h"
#include "motion.h"
#include "elided_label.h"
#include "theme.h"
#include "utils.h"
#include "vault.h"
#include "vault_setup.h"
#include "vault_tool.h"
#include "vault_widget.h"

namespace {
const char *kVaults = "Vault/list";

QLabel *label(const QString &text, const char *name = nullptr) {
  auto *l = new QLabel(text);
  l->setTextFormat(Qt::PlainText);
  l->setWordWrap(true);
  if (name) {
    l->setObjectName(name);
  } else {
    l->setProperty("secondary", true);
  }
  return l;
}

void setTick(QLabel *tick, bool good) {
  tick->setText(good ? QStringLiteral("✓") : QStringLiteral("•"));
  tick->setProperty("tick", good);
  tick->style()->unpolish(tick);
  tick->style()->polish(tick);
}

// One way to encrypt: its name, what to know about it, and its buttons.
struct Choice {
  QFrame *card;
  QWidget *about;
  QGridLayout *lines;
  QHBoxLayout *buttons;

  Choice(const QString &icon, const QString &name) : card(new QFrame) {
    card->setObjectName("SettingsCard");
    auto *v = new QVBoxLayout(card);
    v->setContentsMargins(16, 14, 16, 16);
    v->setSpacing(10);
    auto *top = new QHBoxLayout;
    top->setSpacing(12);
    top->addWidget(Theme::iconTile(icon, 36));
    top->addWidget(label(name, "DetailsHeading"), 1);
    v->addLayout(top);
    about = new QWidget;
    lines = new QGridLayout(about);
    lines->setContentsMargins(0, 0, 0, 0);
    lines->setHorizontalSpacing(8);
    lines->setVerticalSpacing(5);
    lines->setColumnStretch(1, 1);
    v->addWidget(about);
    v->addStretch(1);
    buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    buttons->addStretch(1);
    v->addSpacing(2);
    v->addLayout(buttons);
  }
  // the tick and the text, to change them later
  std::pair<QLabel *, QLabel *> line(bool good, const QString &text) {
    auto *tick = new QLabel;
    setTick(tick, good);
    auto *words = label(text);
    const int row = lines->rowCount();
    lines->addWidget(tick, row, 0, Qt::AlignTop);
    lines->addWidget(words, row, 1);
    return {tick, words};
  }
  QPushButton *button(const QString &icon, const QString &text, bool accent) {
    auto *b = new QPushButton(
        accent ? Theme::icon(icon, Theme::color("onAccent")) : Theme::icon(icon), text);
    b->setProperty("accent", accent);
    buttons->insertWidget(buttons->count() - 1, b);
    return b;
  }
};

// A row of the list: the logo of the cloud, the name with what kind it is, and
// the place; its buttons go into *right.
QFrame *folderRow(const QString &type, const QString &name, const QString &kind,
                  const QString &remote, const QString &path, QHBoxLayout **right) {
  auto *card = new QFrame;
  card->setObjectName("SettingsCard");
  auto *h = new QHBoxLayout(card);
  h->setContentsMargins(14, 12, 14, 12);
  h->setSpacing(12);
  auto *logo = new QLabel;
  logo->setFixedSize(40, 40);
  logo->setAlignment(Qt::AlignCenter);
  logo->setPixmap(Theme::remoteIcon(type).pixmap(32, 32));
  h->addWidget(logo);
  auto *title = new ElidedLabel(name);
  title->setObjectName("DetailsHeading");
  auto *place = new ElidedLabel((QStringList{remote} + path.split('/', Qt::SkipEmptyParts))
                                    .join(QStringLiteral(" › ")));
  place->setProperty("secondary", true);
  for (ElidedLabel *l : {title, place}) {
    l->setTextFormat(Qt::PlainText);
    l->setAutoToolTip(true);
  }
  auto *badge = new QLabel(kind);
  badge->setProperty("badge", "new");
  auto *v = new QVBoxLayout;
  v->setSpacing(2);
  v->addWidget(title);
  v->addWidget(place);
  h->addLayout(v, 1);
  h->addWidget(badge, 0, Qt::AlignVCenter);
  *right = new QHBoxLayout;
  (*right)->setSpacing(8);
  h->addLayout(*right);
  return card;
}

// The ⋯ button of a row. The menu is filled when it opens, and does not mind
// when the list is made anew under it.
void addMore(QHBoxLayout *row, QWidget *page, const std::function<void(QMenu *)> &fill) {
  auto *more = new QPushButton(Theme::icon("more"), QString());
  more->setToolTip(EncryptionPage::tr("More"));
  more->setAccessibleName(EncryptionPage::tr("More"));
  row->addWidget(more);
  QObject::connect(more, &QPushButton::clicked, page, [more, page, fill]() {
    auto *menu = new QMenu(page);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    fill(menu);
    menu->popup(more->mapToGlobal(
        QPoint(more->width() - menu->sizeHint().width(), more->height() + 4)));
  });
}
} // namespace

EncryptionPage::EncryptionPage(std::function<QString(const QString &)> typeOf, QWidget *parent)
    : QWidget(parent), mTypeOf(std::move(typeOf)) {
  auto *v = new QVBoxLayout(this);
  v->setContentsMargins(32, 28, 32, 16);
  v->setSpacing(2);
  auto *title = new QLabel(tr("Encryption"));
  title->setObjectName("PageTitle");
  v->addWidget(title);
  auto *subtitle = new QLabel(tr("Folders on your clouds that only you can read. The cloud only "
                                 "ever sees scrambled files."));
  subtitle->setObjectName("PageSubtitle");
  subtitle->setWordWrap(true);
  v->addWidget(subtitle);
  v->addSpacing(14);

  mScroll = new QScrollArea;
  mScroll->setWidgetResizable(true);
  mScroll->setFrameShape(QFrame::NoFrame);
  Motion::smoothWheel(mScroll, this);
  mScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto *body = new QWidget;
  mBody = new QVBoxLayout(body);
  mBody->setContentsMargins(0, 0, 0, 0);
  mBody->setSpacing(16);
  mScroll->setWidget(body);
  v->addWidget(mScroll, 1);

  mNew = new QWidget;
  auto *n = new QVBoxLayout(mNew);
  n->setContentsMargins(0, 0, 0, 0);
  n->setSpacing(10);
  mNewTitle = label(tr("Add another"), "DetailsHeading");
  n->addWidget(mNewTitle);
  mChoices = new QBoxLayout(QBoxLayout::LeftToRight);
  mChoices->setSpacing(12);
  n->addLayout(mChoices);

  Choice rclone("lock", tr("rclone encryption"));
  rclone.line(true, tr("Works right away, nothing to download"));
  rclone.line(true, tr("Opens here like any other remote"));
  rclone.line(false, tr("Doesn't ask for its password on this computer"));
  connect(rclone.button("add", tr("New encrypted folder…"), true), &QPushButton::clicked, this,
          &EncryptionPage::newFolder);
  mChoices->addWidget(rclone.card, 1);
  mAbout << rclone.about;

  if (VaultTool::isSupported()) {
    Choice vault("mount", tr("Cryptomator"));
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    vault.line(true, tr("Opens as a drive, and asks for its password each time"));
#else
    vault.line(true, tr("Opens as a folder, and asks for its password each time"));
#endif
    vault.line(true, tr("Also opens in Cryptomator's phone and desktop apps"));
    std::tie(mToolTick, mToolText) = vault.line(false, QString());
    connect(vault.button("add", tr("Create a vault…"), true), &QPushButton::clicked, this,
            &EncryptionPage::createVault);
    connect(vault.button("unlock", tr("Open a vault…"), false), &QPushButton::clicked, this,
            &EncryptionPage::chooseVault);
    mChoices->addWidget(vault.card, 1);
    mAbout << vault.about;
  } else {
    mChoices->addStretch(1); // one card, not a wide one
  }

  mFolders = new QWidget;
  auto *f = new QVBoxLayout(mFolders);
  f->setContentsMargins(0, 0, 0, 0);
  f->setSpacing(10);
  f->addWidget(label(tr("Your encrypted folders"), "DetailsHeading"));
  mList = new QVBoxLayout;
  mList->setSpacing(8);
  f->addLayout(mList);
  mListNote = label(QString());
  f->addWidget(mListNote);
  mBody->addWidget(mFolders);
  mBody->addWidget(mNew);
  mBody->addStretch(1);

  connect(Encryption::notifier(), &Encryption::Notifier::changed, this, &EncryptionPage::rebuild);
  rebuild();
}

QStringList EncryptionPage::vaults() {
  return VaultTool::isSupported()
             ? Vault::rememberedVaults(GetSettings()->value(kVaults).toStringList())
             : QStringList();
}

void EncryptionPage::save(const QStringList &vaults) {
  if (vaults.isEmpty()) {
    GetSettings()->remove(kVaults);
  } else {
    GetSettings()->setValue(kVaults, vaults);
  }
}

void EncryptionPage::remember(const QString &vault) {
  QStringList vaults = EncryptionPage::vaults();
  if (!vaults.contains(vault)) {
    vaults.prepend(vault);
    save(vaults);
  }
  rebuild();
}

void EncryptionPage::forget(const QString &vault) {
  QStringList vaults = EncryptionPage::vaults();
  vaults.removeAll(vault);
  save(vaults);
  rebuild();
}

void EncryptionPage::addCard(VaultWidget *card) {
  mCards << card;
  connect(card, &VaultWidget::closed, this, [this, card]() {
    mCards.removeAll(card);
    card->hide();
    card->deleteLater();
    rebuild();
  });
  remember(card->session()->request().remote);
}

QWidget *EncryptionPage::vaultRow(const QString &vault) {
  const QString remote = vault.section(':', 0, 0), path = vault.section(':', 1);
  const QString name = path.isEmpty() ? remote : path.section('/', -1);
  QHBoxLayout *right = nullptr;
  QFrame *row = folderRow(mTypeOf(remote), name, tr("Cryptomator"), remote, path, &right);
  auto *unlockIt = new QPushButton(Theme::icon("unlock", Theme::color("onAccent")), tr("Unlock…"));
  unlockIt->setProperty("accent", true);
  unlockIt->setAccessibleDescription(name);
  connect(unlockIt, &QPushButton::clicked, this, [this, vault]() { emit unlockVault(vault); });
  right->addWidget(unlockIt);
  addMore(right, this, [this, vault](QMenu *menu) {
    menu->addAction(Theme::icon("folder"), tr("Show its scrambled files"), this,
                    [this, vault]() { emit showFolder(vault); });
    // the vault itself stays where it is
    menu->addAction(Theme::icon("close"), tr("Remove from this list"), this,
                    [this, vault]() { forget(vault); });
  });
  return row;
}

QWidget *EncryptionPage::rcloneRow(const Encryption::Link &link) {
  const QString name = link.name;
  QHBoxLayout *right = nullptr;
  QFrame *row = folderRow(mTypeOf(link.remote), name, tr("rclone"), link.remote, link.path, &right);
  auto *open = new QPushButton(Theme::icon("open"), tr("Open"));
  open->setAccessibleDescription(name);
  connect(open, &QPushButton::clicked, this, [this, name]() { emit openRemote(name); });
  right->addWidget(open);
  const QString place = link.remote + ':' + link.path;
  addMore(right, this, [this, name, place](QMenu *menu) {
    if (!IsFlatpak()) { // no drives in its sandbox
      menu->addAction(Theme::icon("mount"), tr("Mount…"), this,
                      [this, name]() { emit mountRemote(name); });
    }
    menu->addAction(Theme::icon("folder"), tr("Show its scrambled files"), this,
                    [this, place]() { emit showFolder(place); });
    menu->addAction(Theme::icon("delete"), tr("Remove…"), this,
                    [this, name]() { emit removeRemote(name); });
  });
  return row;
}

void EncryptionPage::rebuild() {
  while (QLayoutItem *item = mList->takeAt(0)) {
    delete item; // not the widget
  }
  for (QWidget *w : std::as_const(mRows)) {
    w->hide();
    w->deleteLater();
  }
  mRows.clear();
  auto add = [this](QWidget *row) {
    mList->addWidget(row);
    row->show();
  };
  QList<VaultWidget *> left = mCards;
  const QStringList vaults = EncryptionPage::vaults();
  for (const QString &vault : vaults) {
    const auto card = std::find_if(left.cbegin(), left.cend(), [&vault](const VaultWidget *c) {
      return c->session()->request().remote == vault;
    });
    if (card != left.cend()) {
      add(*card);
      left.erase(card);
    } else {
      mRows << vaultRow(vault);
      add(mRows.last());
    }
  }
  for (VaultWidget *card : std::as_const(left)) { // taken off the list in another window
    add(card);
  }
  const bool anyVault = mList->count() > 0;
  for (const Encryption::Link &link : Encryption::links()) {
    mRows << rcloneRow(link);
    add(mRows.last());
  }
  const bool anyRclone = !Encryption::links().isEmpty();
  mFolders->setVisible(anyVault || anyRclone);
  mNewTitle->setVisible(anyVault || anyRclone);
  placeChoices();
  QStringList notes;
  if (anyVault) {
    notes << tr("The password of a vault is never saved.");
  }
  if (anyRclone) {
    notes << tr("rclone keeps the passwords of its own encryption in rclone.conf on this "
                "computer.");
  }
  mListNote->setText(notes.join(' '));
  mListNote->setVisible(!notes.isEmpty());
}

void EncryptionPage::refreshTool() {
  if (!mToolText) {
    return;
  }
  const bool ready = !VaultSetup::isNeeded();
  setTick(mToolTick, ready);
#ifdef Q_OS_WIN
  const QString needs = tr("Needs Cryptomator's tool (one click) and WinFsp");
#else
  const QString needs = tr("Needs Cryptomator's tool (one click)");
#endif
  mToolText->setText(ready ? tr("Set up and ready") : needs);
}

void EncryptionPage::placeChoices() {
  int need = -mChoices->spacing();
  for (int i = 0; i < mChoices->count(); ++i) {
    need += mChoices->itemAt(i)->minimumSize().width() + mChoices->spacing();
  }
  const bool narrow = need > mScroll->viewport()->width();
  mChoices->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
  // whoever has encrypted folders knows them: short cards, to see all at once
  for (QWidget *about : std::as_const(mAbout)) {
    about->setVisible(!narrow || mFolders->isHidden());
  }
}

void EncryptionPage::resizeEvent(QResizeEvent *e) {
  QWidget::resizeEvent(e);
  layout()->activate(); // the list has its new width
  placeChoices();
}

void EncryptionPage::showEvent(QShowEvent *e) {
  QWidget::showEvent(e);
  placeChoices();
  refreshTool();
}

bool EncryptionPage::event(QEvent *e) {
  if (e->type() == QEvent::WindowActivate && isVisible()) {
    refreshTool(); // after the setup window
  }
  return QWidget::event(e);
}
