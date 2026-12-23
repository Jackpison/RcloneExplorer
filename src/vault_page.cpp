#include "vault_page.h"
#include "elided_label.h"
#include "theme.h"
#include "utils.h"
#include "vault.h"
#include "vault_setup.h"
#include "vault_widget.h"

namespace {
const char *kVaults = "Vault/list";

QLabel *label(const QString &text, const char *name) {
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

// A picture or number, a title with a line under it, and room for buttons.
QFrame *makeCard(QWidget *front, QWidget *title, QWidget *text, QHBoxLayout **row) {
  auto *card = new QFrame;
  card->setObjectName("SettingsCard");
  auto *h = new QHBoxLayout(card);
  h->setContentsMargins(14, 12, 14, 12);
  h->setSpacing(12);
  h->addWidget(front);
  auto *v = new QVBoxLayout;
  v->setSpacing(2);
  v->addWidget(title);
  v->addWidget(text);
  h->addLayout(v, 1);
  *row = h;
  return card;
}
} // namespace

VaultPage::VaultPage(QWidget *parent) : QWidget(parent) {
  auto *v = new QVBoxLayout(this);
  v->setContentsMargins(32, 28, 32, 16);
  v->setSpacing(10);

  auto *head = new QGridLayout;
  head->setHorizontalSpacing(8);
  head->setVerticalSpacing(2);
  auto *title = new QLabel(tr("Vaults"));
  title->setObjectName("PageTitle");
  auto *subtitle =
      new QLabel(tr("Encrypted Cryptomator folders on your clouds, opened as a normal drive."));
  subtitle->setObjectName("PageSubtitle");
  subtitle->setWordWrap(true);
  mOpen = new QPushButton(Theme::icon("unlock"), tr("Open a vault…"));
  mCreate = new QPushButton(Theme::icon("add", Theme::color("onAccent")), tr("Create a vault…"));
  mCreate->setProperty("accent", true);
  head->addWidget(title, 0, 0);
  head->addWidget(mOpen, 0, 1);
  head->addWidget(mCreate, 0, 2);
  head->addWidget(subtitle, 1, 0, 1, 3);
  head->setColumnStretch(0, 1);
  v->addLayout(head);
  v->addSpacing(6);

  auto *scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto *body = new QWidget;
  auto *b = new QVBoxLayout(body);
  b->setContentsMargins(0, 0, 0, 0);
  b->setSpacing(12);
  scroll->setWidget(body);
  v->addWidget(scroll, 1);

  mSetup = new VaultSetup;
  b->addWidget(mSetup);

  // the last step is one of two
  mFirst = new QWidget;
  auto *two = new QHBoxLayout(mFirst);
  two->setContentsMargins(0, 0, 0, 0);
  two->setSpacing(12);
  auto choice = [this, two](const QString &name, const QString &text, QPushButton *button) {
    auto *card = new QFrame;
    card->setObjectName("SettingsCard");
    auto *c = new QVBoxLayout(card);
    c->setContentsMargins(14, 12, 14, 14);
    c->setSpacing(8);
    auto *top = new QHBoxLayout;
    top->setSpacing(12);
    top->addWidget(VaultSetup::stepNumber(mSetup->steps() + 1));
    top->addWidget(label(name, "DetailsHeading"), 1);
    c->addLayout(top);
    c->addWidget(label(text, nullptr));
    c->addStretch(1);
    c->addWidget(button, 0, Qt::AlignLeft);
    two->addWidget(card, 1);
  };
  mFirstCreate = new QPushButton(mCreate->icon(), mCreate->text());
  mFirstCreate->setProperty("accent", true);
  choice(tr("I'm new to vaults"),
         tr("Make an encrypted folder on one of your clouds. Nothing else to install."),
         mFirstCreate);
  mFirstOpen = new QPushButton(mOpen->icon(), mOpen->text());
  choice(tr("I already have a vault"),
         tr("Choose its folder on any of your clouds and type its password."), mFirstOpen);
  b->addWidget(mFirst);

  mList = new QVBoxLayout;
  mList->setSpacing(8);
  b->addLayout(mList);
  mListNote = label(tr("Vaults you open stay in this list. Passwords are never saved."), nullptr);
  b->addWidget(mListNote);

  b->addStretch(1);

  for (QPushButton *open : {mOpen, mFirstOpen}) {
    connect(open, &QPushButton::clicked, this, &VaultPage::openAnother);
  }
  for (QPushButton *create : {mCreate, mFirstCreate}) {
    connect(create, &QPushButton::clicked, this, &VaultPage::createOne);
  }
  connect(mSetup, &VaultSetup::changed, this, &VaultPage::refresh);
  rebuild();
}

bool VaultPage::isDownloading() const { return mSetup->isDownloading(); }

QStringList VaultPage::load() {
  return Vault::rememberedVaults(GetSettings()->value(kVaults).toStringList());
}

void VaultPage::save(const QStringList &vaults) {
  if (vaults.isEmpty()) {
    GetSettings()->remove(kVaults);
  } else {
    GetSettings()->setValue(kVaults, vaults);
  }
}

void VaultPage::remember(const QString &vault) {
  QStringList vaults = load();
  if (!vaults.contains(vault)) {
    vaults.prepend(vault);
    save(vaults);
  }
  rebuild();
}

void VaultPage::addCard(VaultWidget *card) {
  remember(card->session()->request().remote);
  mCards << card;
  connect(card, &VaultWidget::closed, this, [this, card]() {
    mCards.removeAll(card);
    card->hide();
    card->deleteLater();
    rebuild();
  });
  rebuild();
}

QWidget *VaultPage::lockedRow(const QString &vault) {
  const QString remote = vault.section(':', 0, 0);
  const QStringList parts = vault.section(':', 1).split('/', Qt::SkipEmptyParts);
  auto *name = new ElidedLabel(parts.isEmpty() ? remote : parts.last());
  name->setObjectName("DetailsHeading");
  auto *place = new ElidedLabel((QStringList{remote} + parts).join(QStringLiteral(" › ")));
  place->setProperty("secondary", true);
  for (ElidedLabel *l : {name, place}) {
    l->setTextFormat(Qt::PlainText);
    l->setAutoToolTip(true);
  }
  QHBoxLayout *row = nullptr;
  QFrame *card = makeCard(Theme::iconTile("lock", 40), name, place, &row);
  auto *unlockIt = new QPushButton(Theme::icon("unlock", Theme::color("onAccent")), tr("Unlock…"));
  unlockIt->setProperty("accent", true);
  unlockIt->setAccessibleDescription(name->text());
  auto *more = new QPushButton(Theme::icon("more"), QString());
  more->setToolTip(tr("More"));
  more->setAccessibleName(tr("More"));
  row->addWidget(unlockIt);
  row->addWidget(more);
  connect(unlockIt, &QPushButton::clicked, this, [this, vault]() { emit unlock(vault); });
  connect(more, &QPushButton::clicked, this, [this, vault, more]() {
    QMenu menu;
    const QAction *show = menu.addAction(Theme::icon("folder"), tr("Show its encrypted folder"));
    const QAction *forget = menu.addAction(Theme::icon("close"), tr("Remove from this list"));
    const QAction *chosen =
        menu.exec(more->mapToGlobal(QPoint(more->width() - menu.sizeHint().width(),
                                           more->height() + 4)));
    if (chosen == show) {
      emit showFolder(vault);
    } else if (chosen == forget) { // the vault itself stays where it is
      QStringList vaults = load();
      vaults.removeAll(vault);
      save(vaults);
      QTimer::singleShot(0, this, &VaultPage::rebuild); // the button is one of its rows
    }
  });
  return card;
}

void VaultPage::rebuild() {
  while (QLayoutItem *item = mList->takeAt(0)) {
    delete item; // not the widget
  }
  for (QWidget *w : std::as_const(mRows)) {
    w->hide();
    w->deleteLater();
  }
  mRows.clear();
  QList<VaultWidget *> left = mCards;
  for (const QString &vault : load()) {
    QWidget *shown = nullptr;
    for (VaultWidget *card : std::as_const(left)) {
      if (card->session()->request().remote == vault) {
        shown = card;
        left.removeAll(card);
        break;
      }
    }
    if (!shown) {
      shown = lockedRow(vault);
      mRows << shown;
    }
    mList->addWidget(shown);
    shown->show();
  }
  for (VaultWidget *card : std::as_const(left)) { // taken off the list in another window
    mList->addWidget(card);
    card->show();
  }
  refresh();
}

void VaultPage::refresh() {
  const bool ready = mSetup->isReady();
  const bool any = mList->count() > 0;
  mSetup->setVisible(!any || !ready);
  mFirst->setVisible(!any);
  mListNote->setVisible(any);
  for (QPushButton *button : {mCreate, mOpen}) {
    button->setVisible(any);
    button->setEnabled(ready);
  }
  mFirstCreate->setEnabled(ready);
  mFirstOpen->setEnabled(ready);
  for (QWidget *row : std::as_const(mRows)) {
    row->setEnabled(ready);
  }
}

void VaultPage::showEvent(QShowEvent *e) {
  QWidget::showEvent(e);
  mSetup->refresh();
}

bool VaultPage::event(QEvent *e) {
  if (e->type() == QEvent::WindowActivate && isVisible()) {
    mSetup->refresh(); // back from installing WinFsp
  }
  return QWidget::event(e);
}
