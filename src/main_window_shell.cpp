// Windows 11 style application shell for MainWindow: navigation pane on the
// left, content pages on the right. The original pages (remotes, jobs, tasks)
// and their logic are kept; this file only rearranges and restyles them.

#include "shortcuts_dialog.h"
#include "transfer_history_dialog.h"
#include "main_window.h"
#include "home_page.h"
#include "job_widget.h"
#include "list_of_job_options.h"
#include "mount_widget.h"
#include "mirror_tools.h"
#include "mount_dialog.h"
#include "mirror_page.h"
#include "nav_delegate.h"
#include "notifier.h"
#include "remote_widget.h"
#include "theme.h"
#include "theme_reveal.h"
#include "utils.h"

namespace {

enum Page { HomePage = 0, TransfersPage = 1, TasksPage = 2, BrowserPage = 3, MirrorTab = 4 };

QLabel *makeLabel(const QString &text, const char *objectName) {
  auto *l = new QLabel(text);
  l->setObjectName(objectName);
  return l;
}

// the user guide next to the program (zip and installer), else the website's
void openUserGuide() {
  const QString local = QDir(QCoreApplication::applicationDirPath())
                            .filePath("docs/Rclone-Explorer-Guide.pdf");
  QDesktopServices::openUrl(
      QFileInfo::exists(local)
          ? QUrl::fromLocalFile(local)
          : QUrl("https://jackpison.github.io/RcloneExplorer/Rclone-Explorer-Guide.pdf"));
}

// Title + subtitle on the left, optional widgets on the right.
QWidget *makePageHeader(const QString &title, const QString &subtitle,
                        QLabel **subtitleOut, const QList<QWidget *> &right) {
  auto *header = new QWidget;
  auto *h = new QHBoxLayout(header);
  h->setContentsMargins(0, 0, 0, 8);
  auto *texts = new QVBoxLayout;
  texts->setSpacing(2);
  texts->addWidget(makeLabel(title, "PageTitle"));
  auto *sub = makeLabel(subtitle, "PageSubtitle");
  sub->setWordWrap(true);
  texts->addWidget(sub);
  if (subtitleOut) {
    *subtitleOut = sub;
  }
  h->addLayout(texts, 1);
  for (QWidget *w : right) {
    h->addWidget(w, 0, Qt::AlignBottom);
  }
  return header;
}

// Home page remote card: icon tile, name, remote type.
class RemoteCardDelegate : public QStyledItemDelegate {
public:
  using QStyledItemDelegate::QStyledItemDelegate;

  QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override {
    return QSize(176, 158);
  }

  void paint(QPainter *p, const QStyleOptionViewItem &opt,
             const QModelIndex &index) const override {
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    const QRectF card = QRectF(opt.rect).adjusted(6.5, 6.5, -6.5, -6.5);
    const bool hover = opt.state & QStyle::State_MouseOver;
    const bool selected = opt.state & QStyle::State_Selected;

    p->setPen(QPen(selected ? Theme::color("accentText") : Theme::color("cardStroke"), 1));
    p->setBrush(hover || selected ? Theme::color("cardHover") : Theme::color("card"));
    p->drawRoundedRect(card, 12, 12);

    // service tile
    const QRectF tile(card.center().x() - 22, card.top() + 14, 44, 44);
    const QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
    icon.paint(p, tile.toRect());

    // name + type
    QFont f = Theme::uiFont();
    f.setWeight(QFont::DemiBold);
    p->setFont(f);
    p->setPen(Theme::color("text"));
    const QRectF nameRect(card.left() + 8, tile.bottom() + 6, card.width() - 16, 20);
    const QString name = QFontMetrics(f).elidedText(index.data(Qt::DisplayRole).toString(),
                                                    Qt::ElideRight, int(nameRect.width()));
    p->drawText(nameRect, Qt::AlignHCenter | Qt::AlignVCenter, name);

    QFont typeFont = Theme::uiFont(0.9);
    p->setFont(typeFont);
    p->setPen(Theme::color("text2"));
    p->drawText(QRectF(nameRect.left(), nameRect.bottom(), nameRect.width(), 18),
                Qt::AlignHCenter | Qt::AlignVCenter,
                index.data(Qt::UserRole).toString());

    // how full it is, once rclone has said (some remotes never do)
    const QVariant fraction = index.data(Home::UsedFractionRole);
    if (fraction.isValid() && fraction.toDouble() >= 0) {
      const QRectF bar(card.left() + 14, nameRect.bottom() + 26, card.width() - 28, 5);
      p->setPen(Qt::NoPen);
      p->setBrush(Theme::color("track"));
      p->drawRoundedRect(bar, 2.5, 2.5);
      QRectF fill = bar;
      fill.setWidth(qMax(bar.height(), bar.width() * fraction.toDouble()));
      p->setBrush(Theme::color("accentBtn"));
      p->drawRoundedRect(fill, 2.5, 2.5);
      p->setPen(Theme::color("text2"));
      const QRectF textRect(card.left() + 8, bar.bottom() + 4, card.width() - 16, 18);
      p->drawText(textRect, Qt::AlignHCenter | Qt::AlignVCenter,
                  p->fontMetrics().elidedText(index.data(Home::UsedTextRole).toString(),
                                              Qt::ElideRight, int(textRect.width())));
    }
    p->restore();
  }
};

void setPageMargins(QLayout *l) {
  l->setContentsMargins(32, 28, 32, 16);
  l->setSpacing(10);
}

// A menu row in the warning colour, for Quit. QMenu can't colour one item, so
// this small widget behaves like one: hover and keyboard highlight, click or
// Enter to run it, the arrow keys move on through the menu.
class DangerMenuRow : public QWidget {
public:
  DangerMenuRow(QAction *action, const QString &iconName, QMenu *menu)
      : QWidget(menu), mAction(action), mMenu(menu) {
    setObjectName("DangerMenuRow");
    setAttribute(Qt::WA_Hover);
    setAttribute(Qt::WA_StyledBackground);
    setFocusPolicy(Qt::StrongFocus);
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(4, 7, 12, 7);
    row->setSpacing(10);
    auto *icon = new QLabel(this);
    icon->setPixmap(Theme::icon(iconName, Theme::color("critical"))
                        .pixmap(QSize(16, 16), devicePixelRatioF()));
    auto *text = new QLabel(QString(action->text()).remove('&'), this);
    auto *keys = new QLabel(action->shortcut().toString(QKeySequence::NativeText), this);
    keys->setObjectName("Shortcut");
    row->addWidget(icon);
    row->addWidget(text, 1);
    row->addWidget(keys);
  }

protected:
  void mouseReleaseEvent(QMouseEvent *e) override {
    if (rect().contains(e->position().toPoint())) {
      run();
    }
  }
  void keyPressEvent(QKeyEvent *e) override {
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter ||
        e->key() == Qt::Key_Space) {
      run();
    } else {
      QWidget::keyPressEvent(e); // the menu moves on
    }
  }

private:
  void run() {
    mMenu->close();
    QTimer::singleShot(0, mAction, &QAction::trigger); // after the menu is gone
  }
  QAction *mAction;
  QMenu *mMenu;
};

} // namespace

void MainWindow::buildShell() {
  setWindowTitle(tr("Rclone Explorer"));
  setMinimumSize(960, 600);
  if (!GetSettings()->contains("MainWindow/geometry")) {
    // first-start size (the inside of the window, without its title bar),
    // never larger than the screen; later starts reopen at the last size
    QSize size(1320, 738);
    if (const QScreen *sc = screen()) {
      size = size.boundedTo(sc->availableGeometry().size() * 0.9);
    }
    resize(size);
  }

  // The classic menu bar is replaced by the navigation pane footer.
  ui.menuBar->hide();

  // ---------------------------------------------------- navigation pane --
  auto *nav = new QWidget;
  nav->setObjectName("NavPane");
  nav->setFixedWidth(292);
  auto *navLayout = new QVBoxLayout(nav);
  navLayout->setContentsMargins(10, 18, 10, 14);
  navLayout->setSpacing(2);

  // brand
  auto *brand = new QWidget;
  auto *bl = new QHBoxLayout(brand);
  bl->setContentsMargins(12, 0, 2, 14);
  bl->setSpacing(10);
  auto *logo = new QLabel;
  logo->setPixmap(qApp->windowIcon().pixmap(32, 32));
  bl->addWidget(logo);
  // name with the version (or an update link) right under it
  auto *names = new QVBoxLayout;
  names->setContentsMargins(0, 0, 0, 0);
  names->setSpacing(0);
  auto *appName = new QLabel(tr("Rclone Explorer"));
  appName->setObjectName("AppTitle");
  names->addWidget(appName);
  mAppVersion = new QLabel;
  mAppVersion->setObjectName("AppVersion");
  mAppVersion->setTextFormat(Qt::RichText);
  names->addWidget(mAppVersion);
  bl->addLayout(names, 1);
  mThemeButton = new QToolButton;
  mThemeButton->setObjectName("ThemeSwitch");
  mThemeButton->setIconSize(QSize(20, 20));
  mThemeButton->setCursor(Qt::PointingHandCursor);
  QObject::connect(mThemeButton, &QToolButton::clicked, this, [this]() {
    ThemeReveal::run(mThemeButton, [this]() {
      Theme::toggle();
      updateThemeButton();
    });
    ThemeReveal::spinIcon(mThemeButton);
  });
  bl->addWidget(mThemeButton);
  navLayout->addWidget(brand);

  auto setupList = [&](QListWidget *list, const char *name) {
    list->setObjectName(name);
    list->setItemDelegate(new NavDelegate(list));
    list->setIconSize(QSize(22, 22));
    list->setFrameShape(QFrame::NoFrame);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setMouseTracking(true);
    list->setCursor(Qt::PointingHandCursor);
    list->setUniformItemSizes(true);
  };

  // main pages
  mNav = new QListWidget;
  setupList(mNav, "NavList");
  auto addPage = [&](const QString &icon, const QString &text, int page) {
    auto *it = new QListWidgetItem(Theme::icon(icon), text, mNav);
    it->setData(KindRole, "page");
    it->setData(TargetRole, page);
    it->setData(FilledIconRole, Theme::icon(icon + "_filled"));
    return it;
  };
  addPage("home", tr("Home"), HomePage);
  mNavTransfers = addPage("transfers", tr("Transfers"), TransfersPage);
  addPage("mirror", tr("Mirror"), MirrorTab);
  addPage("tasks", tr("Saved tasks"), TasksPage);
  mNav->setFixedHeight(4 * 42 + 4);
  mNav->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  navLayout->addWidget(mNav);

  // remotes section header: title, count, add button
  mNavRemotesHeader = new QWidget;
  auto *rh = new QHBoxLayout(mNavRemotesHeader);
  rh->setContentsMargins(0, 18, 8, 6);
  rh->setSpacing(8);
  auto *rt = new QLabel(tr("Remotes"));
  rt->setObjectName("NavSection");
  rh->addWidget(rt);
  mNavRemoteCount = new QLabel;
  mNavRemoteCount->setObjectName("NavCount");
  rh->addWidget(mNavRemoteCount);
  rh->addStretch(1);
  auto *sortRemotes = new QToolButton;
  sortRemotes->setObjectName("NavAdd");
  sortRemotes->setIcon(Theme::icon("sort"));
  sortRemotes->setToolTip(tr("Sort remotes"));
  sortRemotes->setPopupMode(QToolButton::InstantPopup);
  {
    auto *menu = new QMenu(sortRemotes);
    auto *group = new QActionGroup(menu);
    const QList<QPair<QString, QString>> modes = {
        {"config", tr("Configuration order")}, {"az", tr("Name A–Z")},
        {"za", tr("Name Z–A")}, {"type", tr("Type")},
        {"custom", tr("Custom (drag to reorder)")}};
    const QString current = GetSettings()->value("Settings/remoteSort", "config").toString();
    for (const auto &m : modes) {
      QAction *a = menu->addAction(m.second);
      a->setCheckable(true);
      a->setChecked(m.first == current);
      group->addAction(a);
      QObject::connect(a, &QAction::triggered, this, [this, id = m.first]() {
        GetSettings()->setValue("Settings/remoteSort", id);
        rebuildNavRemotes();
      });
    }
    sortRemotes->setMenu(menu);
  }
  rh->addWidget(sortRemotes);
  auto *addRemote = new QToolButton;
  addRemote->setObjectName("NavAdd");
  addRemote->setIcon(Theme::icon("add"));
  addRemote->setToolTip(tr("New remote"));
  QObject::connect(addRemote, &QToolButton::clicked, ui.config, &QPushButton::click);
  rh->addWidget(addRemote);
  navLayout->addWidget(mNavRemotesHeader);

  mNavRemotes = new QListWidget;
  setupList(mNavRemotes, "NavRemotes");
  mNavRemotes->setContextMenuPolicy(Qt::CustomContextMenu);
  mNavRemotes->setDefaultDropAction(Qt::MoveAction);
  QObject::connect(mNavRemotes->model(), &QAbstractItemModel::rowsMoved, this, [this]() {
    QStringList order;
    for (int i = 0; i < mNavRemotes->count(); ++i) {
      order << mNavRemotes->item(i)->data(TargetRole).toString();
    }
    GetSettings()->setValue("Settings/remoteOrder", order);
  });
  navLayout->addWidget(mNavRemotes, 1);

  // footer
  auto *divider = new QFrame;
  divider->setObjectName("NavDivider");
  navLayout->addSpacing(6);
  navLayout->addWidget(divider);
  navLayout->addSpacing(6);

  // footer: same look as the menu above, but items run commands
  auto *footer = new QListWidget;
  setupList(footer, "NavFooter");
  footer->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto addAction = [&](const QString &icon, const QString &text, const char *id) {
    auto *it = new QListWidgetItem(Theme::icon(icon), text, footer);
    it->setData(KindRole, "action");
    it->setData(TargetRole, id);
    it->setData(FilledIconRole, Theme::icon(icon + "_filled"));
  };
  addAction("settings", tr("Settings"), "settings");
  addAction("help", tr("Help"), "help");
  mHelpItem = footer->item(1);
  footer->setFixedHeight(2 * 42 + 4);
  navLayout->addWidget(footer);

  auto *helpMenu = new QMenu(this);
  auto fillHelpMenu = [=, this]() {
    helpMenu->clear();
    // an update that is ready comes first
    const QString current = RCLONE_BROWSER_VERSION;
    if (!mLatestApp.version.isEmpty() &&
        AppUpdate::compareVersions(mLatestApp.version, current) > 0) {
      auto *a = helpMenu->addAction(Theme::icon("update", Theme::color("accentText")),
                                    tr("Update Rclone Explorer to %1…").arg(mLatestApp.version));
      QObject::connect(a, &QAction::triggered, this, [this]() { offerAppUpdate(true); });
    }
    if (rcloneUpdateReady()) {
      auto *a = helpMenu->addAction(Theme::icon("update", Theme::color("accentText")),
                                    tr("Update rclone to %1…").arg(mLatestRclone));
      QObject::connect(a, &QAction::triggered, this, [this]() { installRclone(mLatestRclone); });
    }
    if (!helpMenu->isEmpty()) {
      helpMenu->addSeparator();
    }
    auto *guide = helpMenu->addAction(Theme::icon("guide_filled"), tr("User guide"));
    QObject::connect(guide, &QAction::triggered, this, []() { openUserGuide(); });
    auto *keysAction = helpMenu->addAction(Theme::icon("keyboard_filled"), tr("Keyboard shortcuts"));
    QObject::connect(keysAction, &QAction::triggered, this, [this]() { ShowShortcutsDialog(this); });
    auto *github = helpMenu->addAction(Theme::icon("github"), tr("GitHub"));
    QObject::connect(github, &QAction::triggered, this, []() {
      QDesktopServices::openUrl(QUrl("https://github.com/Jackpison/RcloneExplorer"));
    });
    helpMenu->addSeparator();
    if (!IsFlatpak()) { // Flathub updates both
      auto *check = helpMenu->addAction(Theme::icon("check_updates_filled"), tr("Check for updates…"));
      QObject::connect(check, &QAction::triggered, this, [this]() { checkAllUpdates(); });
    }
    helpMenu->addAction(ui.about);
    helpMenu->addSeparator();
    auto *quit = new QWidgetAction(helpMenu); // drawn in red
    quit->setDefaultWidget(new DangerMenuRow(ui.quit, "quit_filled", helpMenu));
    helpMenu->addAction(quit);
  };
  QObject::connect(footer, &QListWidget::itemClicked, this,
                   [=, this](QListWidgetItem *item) {
                     const QString id = item->data(TargetRole).toString();
                     const QRect r = footer->visualItemRect(item);
                     footer->clearSelection();
                     footer->setCurrentItem(nullptr);
                     if (id == "settings") {
                       ui.preferences->trigger();
                     } else {
                       // opens upwards from the row: it sits at the bottom
                       fillHelpMenu();
                       const QPoint bottom = footer->viewport()->mapToGlobal(r.bottomRight());
                       helpMenu->exec(bottom - QPoint(0, helpMenu->sizeHint().height()));
                     }
                   });
  updateThemeButton();

  ui.about->setIcon(Theme::icon("info_filled"));
  ui.about->setText(tr("About Rclone Explorer"));
  ui.quit->setIcon(Theme::icon("quit"));
  // The menu bar is hidden, which also switches off its shortcuts: Ctrl+Q
  // works through the window instead.
  QWidget::addAction(ui.quit);
  ui.preferences->setIcon(Theme::icon("settings"));

  // ------------------------------------------------------ content area --
  auto *content = new QWidget;
  content->setObjectName("ContentArea");
  content->setAttribute(Qt::WA_StyledBackground);
  auto *cl = new QVBoxLayout(content);
  cl->setContentsMargins(1, 1, 0, 0);
  cl->setSpacing(0);

  // Home, Transfers and Tasks are pages of their own; the tab widget holds
  // only the open remotes (Explorer-style tabs).
  mPages = new QStackedWidget;
  mPages->setObjectName("Pages");
  QWidget *pageWidgets[3] = {ui.tabs->widget(0), ui.tabs->widget(1), ui.tabs->widget(2)};
  for (int i = 2; i >= 0; --i) {
    ui.tabs->removeTab(i);
  }
  for (QWidget *w : pageWidgets) {
    mPages->addWidget(w);
  }
  mPages->addWidget(ui.tabs);
  // Mirror: folders kept identical on other remotes (mirror_page.cpp). Syncs
  // run as ordinary transfers, so they get the usual cards, sounds and
  // sleep blocking.
  mMirror = new MirrorPage(
      [this](const QString &message, const QString &source, const QString &dest,
             const QStringList &args) { return addTransfer(message, source, dest, args); },
      [this]() { showPage(TransfersPage); });
  mPages->addWidget(mMirror);
  QObject::connect(mMirror, &MirrorPage::runFinished, this,
                   [this](const QString &title, const QString &text, bool problem) {
                     if (mNotifier && mNotifyFinishedTransfers) {
                       mNotifier->notify(title, text, problem);
                     }
                   });
  cl->addWidget(mPages);

  ui.tabs->setAttribute(Qt::WA_StyledBackground);
  ui.tabs->setDocumentMode(true);
  ui.tabs->setTabsClosable(false); // own close buttons, see openRemote()
  ui.tabs->setMovable(true);
  ui.tabs->setElideMode(Qt::ElideRight);
  ui.tabs->setUsesScrollButtons(true);
  ui.tabs->tabBar()->setExpanding(false);
  ui.tabs->tabBar()->setIconSize(QSize(18, 18));

  // "+" right after the last tab, as in File Explorer (Qt only offers a
  // corner position, so it is placed manually; see updateNewTabButton()).
  mNewTab = new QToolButton(ui.tabs);
  mNewTab->setObjectName("NewTab");
  mNewTab->setIcon(Theme::icon("add"));
  mNewTab->setIconSize(QSize(16, 16));
  mNewTab->setFixedSize(32, 32);
  mNewTab->setCursor(Qt::PointingHandCursor);
  mNewTab->setToolTip(tr("New tab (Ctrl+T)"));
  QObject::connect(mNewTab, &QToolButton::clicked, this, [this]() {
    QWidget *w = ui.tabs->currentWidget();
    if (w && w->property("remoteName").isValid()) {
      openRemote(w->property("remoteName").toString(),
                 w->property("remoteType").toString(), true);
    }
  });
  QObject::connect(ui.tabs->tabBar(), &QTabBar::tabMoved, this,
                   [this]() { updateNewTabButton(); });

  auto *central = new QWidget;
  auto *hl = new QHBoxLayout(central);
  hl->setContentsMargins(0, 0, 0, 0);
  hl->setSpacing(0);
  hl->addWidget(nav);
  hl->addWidget(content, 1);
  QWidget *old = takeCentralWidget();
  setCentralWidget(central);
  if (old) {
    old->deleteLater();
  }

  // ---------------------------------------------------------- Home page --
  {
    QWidget *page = mPages->widget(HomePage);
    auto *v = qobject_cast<QVBoxLayout *>(page->layout());
    setPageMargins(v);

    ui.config->setText(tr("New remote"));
    ui.config->setProperty("accent", true);
    ui.config->setToolTip(tr("Add a cloud drive, server or folder"));
    ui.refresh->setText(QString());
    ui.refresh->setIcon(Theme::icon("refresh"));
    ui.refresh->setToolTip(tr("Reload remotes"));
    ui.open->hide();

    QLabel *sub = nullptr;
    QWidget *header = makePageHeader(Home::greeting(QTime::currentTime()), QString(), &sub,
                                     {ui.refresh, ui.config});
    mHomeTitle = header->findChild<QLabel *>("PageTitle");
    v->insertWidget(0, header);
    mHomeSubtitle = sub;

    ui.remotes->setViewMode(QListView::IconMode);
    ui.remotes->setMovement(QListView::Static);
    ui.remotes->setResizeMode(QListView::Adjust);
    ui.remotes->setWrapping(true);
    ui.remotes->setUniformItemSizes(true);
    ui.remotes->setGridSize(QSize(182, 164));
    ui.remotes->setIconSize(QSize(40, 40));
    ui.remotes->setWordWrap(true);
    ui.remotes->setSpacing(0);
    ui.remotes->setFrameShape(QFrame::NoFrame);
    ui.remotes->setSelectionRectVisible(false);
    ui.remotes->setItemDelegate(new RemoteCardDelegate(ui.remotes));
    ui.remotes->setMouseTracking(true);
    ui.remotes->setCursor(Qt::PointingHandCursor);
    // the page scrolls as a whole: the cards take the height they need
    ui.remotes->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui.remotes->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui.remotes->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    Home::onResize(ui.remotes, [this]() { fitHomeRemotes(); });

    // remotes, Get started and the first-start welcome scroll together
    v->removeWidget(ui.remotes);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *body = new QWidget;
    auto *bv = new QVBoxLayout(body);
    bv->setContentsMargins(0, 0, 0, 0);
    bv->setSpacing(10);
    mHomeRemotesTitle = makeLabel(tr("Your remotes"), "HomeSection");
    bv->addWidget(mHomeRemotesTitle);
    bv->addWidget(ui.remotes);

    mHomeGetStarted = new QWidget;
    {
      auto *gv = new QVBoxLayout(mHomeGetStarted);
      gv->setContentsMargins(0, 10, 0, 0);
      gv->setSpacing(10);
      auto *gh = new QHBoxLayout;
      gh->addWidget(makeLabel(tr("Get started"), "HomeSection"));
      gh->addStretch();
      auto *hide = new QPushButton(tr("Hide"));
      hide->setObjectName("HomeLink");
      hide->setCursor(Qt::PointingHandCursor);
      hide->setToolTip(tr("Show it again in Settings › Appearance"));
      QObject::connect(hide, &QPushButton::clicked, this, [this]() {
        GetSettings()->setValue("Settings/homeGetStarted", false);
        updateHome();
      });
      gh->addWidget(hide);
      gv->addLayout(gh);
      auto *cardsBox = new QWidget;
      auto *cards = new QGridLayout(cardsBox);
      cards->setContentsMargins(0, 0, 0, 0);
      cards->setSpacing(14);
      cards->setAlignment(Qt::AlignTop);
      cardsBox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
      auto cardList = std::make_shared<QList<QPushButton *>>();
      auto add = [&](const QString &icon, const QString &title, const QString &text,
                     std::function<void()> f) {
        QPushButton *c = Home::actionCard(icon, title, text);
        QObject::connect(c, &QPushButton::clicked, this, [f]() { f(); });
        cardList->append(c);
      };
      add("cloud_add", tr("Add a cloud"),
          tr("Google Drive, OneDrive, Dropbox and 70+ more."),
          [this]() { this->addRemote(); });
      add("mirror", tr("Sync a folder"),
          tr("Keep a folder on this PC the same on your clouds."), [this]() {
            showPage(MirrorTab);
            mMirror->newLocalMirror();
          });
      if (!IsFlatpak()) { // FUSE mounts do not work inside the Flatpak sandbox
        add("mount", tr("Use as a drive"),
#ifdef Q_OS_WIN
            tr("Open a cloud as a drive letter."),
#else
            tr("Open a cloud as a local folder."),
#endif
            [this]() { mountFromHome(); });
      }
      add("tasks", tr("Schedule a task"), tr("Copy or sync every day, week or hour."),
          [this]() { showPage(TasksPage); });
      // one row on a wide window, two on a narrow one; all as tall as the longest text
      auto columns = std::make_shared<int>(0);
      Home::onResize(cardsBox, [cardsBox, cards, cardList, columns]() {
        const int n = int(cardList->size());
        const int want = cardsBox->width() >= 760 ? n : qMin(2, n);
        if (want != *columns) {
          *columns = want;
          for (int i = 0; i < n; ++i) {
            cards->removeWidget(cardList->at(i));
          }
          for (int c = 0; c < 4; ++c) {
            cards->setColumnStretch(c, c < want ? 1 : 0);
          }
          for (int i = 0; i < n; ++i) {
            cards->addWidget(cardList->at(i), i / want, i % want);
          }
        }
        const int w = (cardsBox->width() - (want - 1) * cards->horizontalSpacing()) / want;
        int h = 0;
        for (QPushButton *c : *cardList) {
          h = qMax(h, c->layout()->heightForWidth(w));
        }
        for (QPushButton *c : *cardList) {
          if (h > 0 && c->height() != h) {
            c->setFixedHeight(h);
          }
        }
      });
      gv->addWidget(cardsBox);
    }
    bv->addWidget(mHomeGetStarted);

    mHomeWelcome = Home::makeWelcome([this]() { this->addRemote(); }, []() { openUserGuide(); });
    mHomeWelcome->hide();
    bv->addWidget(mHomeWelcome);
    bv->addStretch();
    scroll->setWidget(body);
    v->insertWidget(1, scroll, 1);

    // what is going on, at the bottom
    mHomeActivity = new Home::Activity;
    QObject::connect(mHomeActivity, &Home::Activity::openTransfers, this,
                     [this]() { showPage(TransfersPage); });
    v->insertWidget(2, mHomeActivity);

    mHomeStorage = new Home::Storage(this);
    QObject::connect(mHomeStorage, &Home::Storage::updated, this, [this]() {
      for (int i = 0; i < ui.remotes->count(); ++i) {
        QListWidgetItem *it = ui.remotes->item(i);
        QString text;
        const double f = mHomeStorage->used(it->text(), &text);
        it->setData(Home::UsedFractionRole, f);
        it->setData(Home::UsedTextRole, text);
      }
    });
    // the greeting and "10 min ago" stay current while Home is open
    auto *clock = new QTimer(this);
    clock->setInterval(60 * 1000);
    QObject::connect(clock, &QTimer::timeout, this, [this]() {
      if (mPages->currentIndex() == HomePage && isVisible()) {
        updateHome();
      }
    });
    clock->start();
    QObject::connect(mPages, &QStackedWidget::currentChanged, this, [this](int page) {
      if (page == HomePage) {
        updateHome();
      }
    });
  }

  // ----------------------------------------------------- Transfers page --
  {
    QWidget *page = mPages->widget(TransfersPage);
    auto *v = qobject_cast<QVBoxLayout *>(page->layout());
    setPageMargins(v);
    auto *history = new QPushButton(Theme::icon("history"), tr("History"));
    history->setToolTip(tr("Finished transfers, also from earlier days"));
    QObject::connect(history, &QPushButton::clicked, this, [this]() {
      TransferHistoryDialog(this).exec();
    });
    v->insertWidget(0, makePageHeader(tr("Transfers"),
                                      tr("Running and finished copies, syncs, "
                                         "mounts and streams."),
                                      nullptr, {history}));
    ui.jobsArea->setFrameShape(QFrame::NoFrame);
    ui.jobsArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui.jobs->setSpacing(8);
    Home::emptyState(ui.noJobsAvailable, QStringLiteral("transfers"), tr("No transfers yet"),
                     tr("Uploads, downloads, mounts and tasks you run will appear here."));
    ui.noJobsAvailable->setMinimumHeight(260);
  }

  // --------------------------------------------------------- Tasks page --
  {
    QWidget *page = mPages->widget(TasksPage);
    auto *v = qobject_cast<QVBoxLayout *>(page->layout());
    setPageMargins(v);
    // Sort control (view only: tasks.bin keeps the order tasks were saved in)
    auto *sortBox = new QWidget;
    auto *sortLayout = new QHBoxLayout(sortBox);
    sortLayout->setContentsMargins(0, 0, 0, 0);
    sortLayout->setSpacing(8);
    auto *sortLabel = new QLabel(tr("Sort by"));
    sortLabel->setProperty("secondary", true);
    sortLayout->addWidget(sortLabel);
    mTasksSort = new QComboBox;
    mTasksSort->addItem(tr("Order saved"), "saved");
    mTasksSort->addItem(tr("Name (A to Z)"), "name_asc");
    mTasksSort->addItem(tr("Name (Z to A)"), "name_desc");
    mTasksSort->addItem(tr("Type (downloads first)"), "type");
    {
      const int ix = mTasksSort->findData(
          GetSettings()->value("Settings/tasksSort", "saved").toString());
      mTasksSort->setCurrentIndex(ix >= 0 ? ix : 0);
    }
    sortLayout->addWidget(mTasksSort);
    QObject::connect(mTasksSort, &QComboBox::currentIndexChanged, this,
                     [this](int) {
                       GetSettings()->setValue("Settings/tasksSort",
                                               mTasksSort->currentData());
                       listTasks();
                     });
    v->insertWidget(0, makePageHeader(tr("Saved tasks"),
                                      tr("Saved transfers you can run again "
                                         "with one click."),
                                      nullptr, {sortBox}));
    ui.tasksArea->setFrameShape(QFrame::NoFrame);
    ui.tasksListWidget->setFrameShape(QFrame::NoFrame);
    ui.tasksListWidget->setSpacing(0);
    ui.tasksListWidget->setIconSize(QSize(20, 20));

    // Action bar sits right under the title, above the list. It used to be
    // inside the scroll area with a 32 px height cap from the .ui file,
    // which cut the buttons off at the bottom of the page.
    v->insertWidget(1, ui.tasksActionBar);
    mNoTasks = new QLabel;
    Home::emptyState(mNoTasks, QStringLiteral("tasks"), tr("No saved tasks yet"),
                     tr("In an upload, download or transfer window, click Save task to keep "
                        "it here. Run it again with one click, try it as a dry run, or "
                        "schedule it."));
    mNoTasks->setMinimumHeight(260);
    mNoTasks->hide();
    v->insertWidget(2, mNoTasks, 1); // takes the list's room while the list is hidden
    ui.tasksActionBar->setMinimumSize(0, 0);
    ui.tasksActionBar->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    ui.tasksActionBar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    if (auto *bar = qobject_cast<QHBoxLayout *>(ui.tasksActionBar->layout())) {
      bar->setContentsMargins(0, 0, 0, 8);
      bar->setSpacing(8);
      // Run is the main action, so it goes first.
      bar->removeWidget(ui.buttonRunTask);
      bar->insertWidget(0, ui.buttonRunTask);
      bar->addStretch(1);
    }
    ui.buttonDryrunTask->setText(tr("Dry run"));
    mButtonSchedule = new QPushButton(tr("Schedule…"));
    mButtonSchedule->setIcon(Theme::icon("tasks"));
    mButtonSchedule->setEnabled(false);
    mButtonSchedule->setToolTip(
        tr("Run the selected task by itself on a schedule"));
    if (auto *bar = qobject_cast<QHBoxLayout *>(ui.tasksActionBar->layout())) {
      bar->insertWidget(bar->indexOf(ui.buttonEditTask) + 1, mButtonSchedule);
    }
    QObject::connect(mButtonSchedule, &QPushButton::clicked, this,
                     [this]() { editSelectedSchedule(); });

    ui.buttonRunTask->setProperty("accent", true);
    // already polished by the time we get here, so restyle it
    ui.buttonRunTask->style()->unpolish(ui.buttonRunTask);
    ui.buttonRunTask->style()->polish(ui.buttonRunTask);
    ui.buttonDryrunTask->setIcon(Theme::icon("dryrun"));
    ui.buttonEditTask->setIcon(Theme::icon("edit"));
    ui.buttonDeleteTask->setIcon(Theme::icon("delete"));
  }

  mUploadIcon = Theme::icon("upload");
  mDownloadIcon = Theme::icon("download");

  // ------------------------------------------------------- navigation ----
  auto onNav = [this](QListWidgetItem *item) {
    if (!item || mSyncingNav) {
      return;
    }
    if (item->data(KindRole).toString() == "page") {
      showPage(item->data(TargetRole).toInt());
    } else {
      openRemote(item->data(TargetRole).toString(),
                 item->data(TypeRole).toString());
    }
  };
  QObject::connect(mNav, &QListWidget::itemClicked, this, onNav);
  QObject::connect(mNavRemotes, &QListWidget::itemClicked, this, onNav);
  QObject::connect(mNav, &QListWidget::currentItemChanged, this, onNav);
  QObject::connect(mNavRemotes, &QListWidget::currentItemChanged, this, onNav);
  QObject::connect(ui.tabs, &QTabWidget::currentChanged, this, [this](int) {
    syncNavToCurrentPage();
    updateNewTabButton();
  });
  QObject::connect(mPages, &QStackedWidget::currentChanged, this,
                   [this](int) { syncNavToCurrentPage(); });
  QObject::connect(ui.tabs, &QTabWidget::tabCloseRequested, this,
                   [this](int i) { closeRemoteWidget(ui.tabs->widget(i)); });
  // middle-click closes a tab, as in File Explorer and browsers
  ui.tabs->tabBar()->installEventFilter(this);

  QObject::connect(mNavRemotes, &QWidget::customContextMenuRequested, this,
                   [this](const QPoint &pos) {
                     QListWidgetItem *item = mNavRemotes->itemAt(pos);
                     if (!item || item->data(KindRole).toString() != "remote") {
                       return;
                     }
                     const QString name = item->data(TargetRole).toString();
                     QMenu menu;
                     menu.addAction(Theme::icon("open"), tr("Open"), this, [=, this]() {
                       openRemote(name, item->data(TypeRole).toString());
                     });
                     menu.addAction(Theme::icon("new_tab"), tr("Open in new tab"), this, [=, this]() {
                       openRemote(name, item->data(TypeRole).toString(), true);
                     });
                     QAction *close = menu.addAction(Theme::icon("close"), tr("Close all tabs"), this,
                                                     [=, this]() { closeRemote(name); });
                     close->setEnabled(remoteTab(name) >= 0);
                     menu.addSeparator();
                     addRemoteActions(&menu, name, item->data(TypeRole).toString());
                     menu.addSeparator();
                     menu.addAction(Theme::icon("refresh"), tr("Reload remotes"), this,
                                    &MainWindow::rcloneListRemotes);
                     menu.exec(mNavRemotes->viewport()->mapToGlobal(pos));
                   });

  mNav->setCurrentRow(0);
}

int MainWindow::remoteTab(const QString &name) const {
  for (int i = 0; i < ui.tabs->count(); ++i) {
    if (ui.tabs->widget(i)->property("remoteName").toString() == name) {
      return i;
    }
  }
  return -1;
}

void MainWindow::openRemote(const QString &name, const QString &type,
                            bool newTab) {
  int index = newTab ? -1 : remoteTab(name);
  if (index < 0) {
    const bool isLocal = type == "local";
    const bool isGoogle = type == "drive";
    auto *remote = new RemoteWidget(name, isLocal, isGoogle, ui.tabs);
    remote->setProperty("remoteName", name);
    remote->setProperty("remoteType", type);
    remote->setRemoteType(type);
    QObject::connect(remote, &RemoteWidget::addMount, this, &MainWindow::addMount);
    QObject::connect(remote, &RemoteWidget::addStream, this, &MainWindow::addStream);
    QObject::connect(remote, &RemoteWidget::addTransfer, this, &MainWindow::addTransfer);
    QObject::connect(remote, &RemoteWidget::closeRequested, this,
                     [this, remote]() { closeRemoteWidget(remote); });
    QObject::connect(remote, &RemoteWidget::newTabRequested, this,
                     [this, name, type]() { openRemote(name, type, true); });
    QObject::connect(remote, &RemoteWidget::openInNewTab, this,
                     [this, name, type](const QString &path) {
                       openRemote(name, type, true);
                       if (auto *w = qobject_cast<RemoteWidget *>(ui.tabs->currentWidget())) {
                         w->openPath(path);
                       }
                     });
    QObject::connect(remote, &RemoteWidget::mirrorRequested, this,
                     [this, name](const QString &path) {
                       showPage(MirrorTab);
                       mMirror->newMirrorOf(name, path);
                     });
    QObject::connect(remote, &RemoteWidget::showRequested, this, [this, remote]() {
      ui.tabs->setCurrentWidget(remote);
      showPage(BrowserPage);
    });
    index = ui.tabs->addTab(remote, Theme::remoteIcon(type), name);
    ui.tabs->setTabToolTip(index, QString("%1 · %2").arg(name, type));

    // Own close button: Qt's built-in one is positioned against the tab's
    // outer margin box and ends up above the text line.
    auto *close = new QToolButton;
    close->setObjectName("TabClose");
    close->setIcon(Theme::icon("close")); // follows light / dark
    close->setIconSize(QSize(12, 12));
    close->setFixedSize(22, 22);
    close->setCursor(Qt::PointingHandCursor);
    close->setToolTip(tr("Close tab (Ctrl+W)"));
    close->setFocusPolicy(Qt::NoFocus);
    QObject::connect(close, &QToolButton::clicked, this,
                     [this, remote]() { closeRemoteWidget(remote); });
    ui.tabs->tabBar()->setTabButton(index, QTabBar::RightSide, close);
  }
  ui.tabs->setCurrentIndex(index);
  showPage(BrowserPage);
  QTimer::singleShot(0, this, [this]() { updateNewTabButton(); });
}

void MainWindow::updateNewTabButton() {
  if (!mNewTab) {
    return;
  }
  QTabBar *bar = ui.tabs->tabBar();
  if (bar->count() == 0) {
    mNewTab->hide();
    return;
  }
  const QRect last = bar->tabRect(bar->count() - 1);
  QPoint pos = bar->mapTo(ui.tabs, QPoint(last.right() + 6,
                                          last.center().y() - mNewTab->height() / 2));
  // with many tabs (scroll buttons visible) keep it inside the widget
  pos.setX(qMin(pos.x(), ui.tabs->width() - mNewTab->width() - 4));
  mNewTab->move(pos);
  mNewTab->show();
  mNewTab->raise();
}

void MainWindow::showPage(int page) {
  if (!mPages) {
    return;
  }
  if (page == BrowserPage && ui.tabs->count() == 0) {
    page = HomePage;
  }
  mPages->setCurrentIndex(page);
  syncNavToCurrentPage();
}

void MainWindow::closeRemoteWidget(QWidget *w) {
  const int index = ui.tabs->indexOf(w);
  if (index < 0) {
    return;
  }
  ui.tabs->removeTab(index); // Qt selects the neighbouring tab
  w->deleteLater();
  QTimer::singleShot(0, this, [this]() { updateNewTabButton(); });
  if (ui.tabs->count() == 0 && mPages->currentIndex() == BrowserPage) {
    showPage(HomePage);
  }
  syncNavToCurrentPage();
}

void MainWindow::closeRemote(const QString &name) {
  int index;
  while ((index = remoteTab(name)) >= 0) {
    closeRemoteWidget(ui.tabs->widget(index));
  }
}

bool MainWindow::eventFilter(QObject *o, QEvent *e) {
  if (o == ui.tabs->tabBar() &&
      (e->type() == QEvent::Resize || e->type() == QEvent::LayoutRequest ||
       e->type() == QEvent::Move || e->type() == QEvent::Show)) {
    QTimer::singleShot(0, this, [this]() { updateNewTabButton(); });
  }
  if (o == ui.tabs->tabBar() && e->type() == QEvent::MouseButtonRelease) {
    auto *me = static_cast<QMouseEvent *>(e);
    if (me->button() == Qt::MiddleButton) {
      const int i = ui.tabs->tabBar()->tabAt(me->position().toPoint());
      if (i >= 0) {
        closeRemoteWidget(ui.tabs->widget(i));
        return true;
      }
    }
  }
  return QMainWindow::eventFilter(o, e);
}

void MainWindow::syncNavToCurrentPage() {
  if (!mNav) {
    return;
  }
  const int index = mPages->currentIndex();
  QWidget *tab = ui.tabs->currentWidget();
  const QString remote = (index == BrowserPage && tab)
                             ? tab->property("remoteName").toString()
                             : QString();
  mSyncingNav = true;
  QListWidget *active = remote.isEmpty() ? mNav : mNavRemotes;
  QListWidget *other = remote.isEmpty() ? mNavRemotes : mNav;
  other->clearSelection();
  other->setCurrentItem(nullptr);
  for (int i = 0; i < active->count(); ++i) {
    QListWidgetItem *it = active->item(i);
    const bool match = remote.isEmpty() ? it->data(TargetRole).toInt() == index
                                        : it->data(TargetRole).toString() == remote;
    if (match) {
      active->setCurrentItem(it);
      break;
    }
  }
  mSyncingNav = false;
}

void MainWindow::rebuildNavRemotes() {
  if (!mNavRemotes) {
    return;
  }
  mSyncingNav = true;
  mNavRemotes->clear();
  mSyncingNav = false;
  const int n = ui.remotes->count();
  QList<QListWidgetItem *> sources;
  for (int i = 0; i < n; ++i) {
    sources << ui.remotes->item(i);
  }
  const QString sortMode = GetSettings()->value("Settings/remoteSort", "config").toString();
  QCollator collator;
  collator.setNumericMode(true);
  collator.setCaseSensitivity(Qt::CaseInsensitive);
  if (sortMode == "az" || sortMode == "za") {
    std::stable_sort(sources.begin(), sources.end(), [&](auto *a, auto *b) {
      const int c = collator.compare(a->text(), b->text());
      return sortMode == "az" ? c < 0 : c > 0;
    });
  } else if (sortMode == "type") {
    std::stable_sort(sources.begin(), sources.end(), [&](auto *a, auto *b) {
      const int c = collator.compare(a->data(Qt::UserRole).toString(),
                                     b->data(Qt::UserRole).toString());
      return c != 0 ? c < 0 : collator.compare(a->text(), b->text()) < 0;
    });
  } else if (sortMode == "custom") {
    const QStringList order = GetSettings()->value("Settings/remoteOrder").toStringList();
    std::stable_sort(sources.begin(), sources.end(), [&](auto *a, auto *b) {
      auto rank = [&](QListWidgetItem *x) {
        const int i = order.indexOf(x->text());
        return i < 0 ? int(order.size()) : i; // new remotes go last
      };
      return rank(a) < rank(b);
    });
  }
  mNavRemotes->setDragDropMode(sortMode == "custom" ? QAbstractItemView::InternalMove
                                                    : QAbstractItemView::NoDragDrop);
  for (QListWidgetItem *src : sources) {
    auto *it = new QListWidgetItem(src->icon(), src->text(), mNavRemotes);
    it->setData(KindRole, "remote");
    it->setData(TargetRole, src->text());
    it->setData(TypeRole, src->data(Qt::UserRole));
    it->setToolTip(src->text() + " · " + src->data(Qt::UserRole).toString());
  }
  {
    QStringList names;
    for (QListWidgetItem *src : std::as_const(sources)) {
      names << src->text();
    }
    SetKnownRemoteNames(names);
  }
  if (mMirror) {
    QMap<QString, QString> remotes;
    QStringList order;
    for (QListWidgetItem *src : std::as_const(sources)) {
      remotes.insert(src->text(), src->data(Qt::UserRole).toString());
      order << src->text();
    }
    mMirror->setRemotes(remotes, order);
  }
  mNavRemoteCount->setText(QString::number(n));
  mNavRemoteCount->setVisible(n > 0);
  updateHome();
  syncNavToCurrentPage();
}

void MainWindow::updateThemeButton() {
  if (mThemeButton) {
    mThemeButton->setIcon(Theme::icon(Theme::isDark() ? "sun" : "moon"));
    mThemeButton->setToolTip(Theme::isDark() ? tr("Switch to light mode")
                                             : tr("Switch to dark mode"));
  }
  if (mNav) {
    mNav->viewport()->update();
    mNavRemotes->viewport()->update();
  }
}

void MainWindow::setJobsTabText(const QString &text) {
  if (mNavTransfers) {
    static const QRegularExpression rx(R"(\((\d+)\))");
    const auto m = rx.match(text);
    mNavTransfers->setData(BadgeRole, m.hasMatch() ? m.captured(1).toInt() : 0);
  }
  // after the card's own handlers, so "running" is already up to date
  QTimer::singleShot(0, this, [this]() { updateHomeActivity(); });
}

// ---------------------------------------------------------------- Home --

namespace {
// "just now", "10 min ago", "3 h ago", "yesterday", or the date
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

// "today 02:00", "tomorrow 02:00", "Mon 02:00", or the date
QString when(const QDateTime &at) {
  const QString time = QLocale().toString(at.time(), QLocale::ShortFormat);
  const QDate today = QDate::currentDate();
  if (at.date() == today) {
    return QObject::tr("today %1").arg(time);
  }
  if (at.date() == today.addDays(1)) {
    return QObject::tr("tomorrow %1").arg(time);
  }
  if (at.date() < today.addDays(7)) {
    return QStringLiteral("%1 %2").arg(QLocale().dayName(at.date().dayOfWeek(), QLocale::ShortFormat), time);
  }
  return QLocale().toString(at, QLocale::ShortFormat);
}

QString clip(const QString &s, int n = 60) {
  return s.size() <= n ? s : s.left(n - 1) + QChar(0x2026);
}
} // namespace

void MainWindow::updateHome() {
  if (!mHomeTitle) {
    return;
  }
  const int n = ui.remotes->count();
  const bool onHome = mPages->currentIndex() == HomePage;
  mHomeTitle->setText(n == 0 ? tr("Welcome to Rclone Explorer")
                             : Home::greeting(QTime::currentTime()));
  mHomeWelcome->setVisible(n == 0);
  mHomeRemotesTitle->setVisible(n > 0);
  ui.remotes->setVisible(n > 0);
  mHomeGetStarted->setVisible(
      n > 0 && GetSettings()->value("Settings/homeGetStarted", true).toBool());
  ui.refresh->setVisible(n > 0);
  fitHomeRemotes();
  updateHomeActivity();
  if (n > 0 && onHome) {
    QStringList names;
    for (int i = 0; i < n; ++i) {
      names << ui.remotes->item(i)->text();
    }
    mHomeStorage->request(names); // nothing new while the answers are fresh
  }
}

void MainWindow::updateHomeActivity() {
  if (!mHomeActivity) {
    return;
  }
  // running transfers and mounted drives, newest first
  QStringList transfers, drives;
  for (int i = 0; i < ui.jobs->count(); ++i) {
    QWidget *w = ui.jobs->itemAt(i)->widget();
    if (qobject_cast<JobWidget *>(w) && !w->property("finishedCard").toBool()) {
      transfers << w->property("homeTitle").toString();
    } else if (qobject_cast<MountWidget *>(w) && !w->property("ended").toBool()) {
      drives << w->property("homeTitle").toString();
    }
  }
  const QString drivesText =
      drives.isEmpty() ? QString()
                       : MirrorUtil::plural(drives.size(), tr("%1 drive mounted"),
                                            tr("%1 drives mounted"));
  if (!transfers.isEmpty()) {
    mHomeActivity->set(Home::Activity::Running,
                       transfers.size() == 1
                           ? clip(transfers.front())
                           : tr("%1 transfers running").arg(transfers.size()),
                       drivesText.isEmpty() ? tr("Running now") : drivesText);
  } else if (!drives.isEmpty()) {
    mHomeActivity->set(Home::Activity::Running, drivesText, clip(drives.join(", ")));
  } else {
    mHomeActivity->set(Home::Activity::Running, QString(), QString());
  }

  // the last mirror run
  const auto history = MirrorStore::loadHistory();
  if (!history.isEmpty() && !history.front().pairs.isEmpty()) {
    const auto &e = history.front();
    bool problem = false;
    for (const auto &pair : e.pairs) {
      problem = problem || pair.status != "done";
    }
    const QString title = problem ? tr("Last mirror run had a problem")
                          : e.sync ? tr("Mirrors in sync")
                                   : tr("Mirror check finished");
    mHomeActivity->set(Home::Activity::Mirrors, title,
                       clip(tr("%1, %2").arg(e.pairs.front().source, ago(e.started))));
  } else {
    mHomeActivity->set(Home::Activity::Mirrors, QString(), QString());
  }

  // the next scheduled task or mirror
  const QDateTime now = QDateTime::currentDateTime();
  QDateTime next;
  QString nextTitle;
  const QList<JobOptions *> tasks = ListOfJobOptions::getInstance()->getTasks();
  for (JobOptions *jo : tasks) {
    const auto s = mSchedules.constFind(jo->uniqueId);
    if (s == mSchedules.constEnd()) {
      continue;
    }
    const QDateTime at = mNextRun.value(jo->uniqueId, s->next(now));
    if (at.isValid() && (!next.isValid() || at < next)) {
      next = at;
      nextTitle = jo->description;
    }
  }
  if (mMirror) {
    QString mirrorTitle;
    const QDateTime at = mMirror->nextScheduled(&mirrorTitle);
    if (at.isValid() && (!next.isValid() || at < next)) {
      next = at;
      nextTitle = mirrorTitle;
    }
  }
  mHomeActivity->set(Home::Activity::Next, next.isValid() ? tr("Next scheduled") : QString(),
                     next.isValid() ? clip(tr("%1, %2").arg(nextTitle, when(next))) : QString());

  // the subtitle says the same in a few words
  const int n = ui.remotes->count();
  QString busy = transfers.isEmpty()
                     ? tr("nothing running right now")
                     : MirrorUtil::plural(transfers.size(), tr("%1 transfer running"),
                                          tr("%1 transfers running"));
  mHomeSubtitle->setText(
      n == 0 ? tr("Browse, copy and sync all your clouds in one window. Three steps to get going:")
             : tr("%1 · %2").arg(MirrorUtil::plural(n, tr("%1 remote"), tr("%1 remotes")), busy));
}

void MainWindow::fitHomeRemotes() {
  const int n = ui.remotes->count();
  const QSize grid = ui.remotes->gridSize();
  const int cols = qMax(1, ui.remotes->width() / qMax(1, grid.width()));
  const int rows = qMax(1, (n + cols - 1) / cols);
  const int h = rows * grid.height() + 4;
  if (ui.remotes->height() != h || ui.remotes->minimumHeight() != h) {
    ui.remotes->setFixedHeight(h);
  }
}

void MainWindow::mountFromHome() {
  QMenu menu(this);
  for (int i = 0; i < ui.remotes->count(); ++i) {
    QListWidgetItem *it = ui.remotes->item(i);
    const QString name = it->text();
    menu.addAction(it->icon(), name, this, [this, name]() {
      MountDialog dialog(name + ":", this);
      if (dialog.exec() == QDialog::Accepted) {
        addMount(name + ":", dialog.target(), dialog.options(), dialog.remount());
      }
    });
  }
  if (menu.isEmpty()) {
    addRemote(); // nothing to mount yet
    return;
  }
  menu.exec(QCursor::pos());
}
