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
#include "encryption.h"
#include "encryption_page.h"
#include "vault_widget.h"
#include "transfer_history.h"
#include "add_remote_dialog.h"
#include "elided_label.h"
#include "search_dialog.h"
#include "remote_setup.h"
#include "sound_player.h"
#include "motion.h"

namespace {
constexpr int RemotesSpare = 12; // see fitHomeRemotes()


// Runs `f` for each event of `watched`; true from `f` eats the event.
class EventHook : public QObject {
public:
  EventHook(QObject *watched, std::function<bool(QEvent *)> f)
      : QObject(watched), mF(std::move(f)) {
    watched->installEventFilter(this);
  }
  bool eventFilter(QObject *, QEvent *e) override { return mF(e); }

private:
  std::function<bool(QEvent *)> mF;
};

QLabel *makeLabel(const QString &text, const char *objectName) {
  auto *l = new QLabel(text);
  l->setObjectName(objectName);
  return l;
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

// the user guide next to the program (zip and installer), else the website's
void MainWindow::openUserGuide() {
  const QString local = QDir(QCoreApplication::applicationDirPath())
                            .filePath("docs/Rclone-Explorer-Guide.pdf");
  QDesktopServices::openUrl(
      QFileInfo::exists(local)
          ? QUrl::fromLocalFile(local)
          : QUrl("https://jackpison.github.io/RcloneExplorer/Rclone-Explorer-Guide.pdf"));
}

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
#ifdef Q_OS_MACOS
  // The bar at the top of the screen stays: every Mac app has one. macOS moves
  // About, Settings and Quit into the app's own menu.
  ui.preferences->setShortcut(QKeySequence::Preferences);
  QObject::connect(ui.menuFile->addAction(tr("New remote…")), &QAction::triggered, ui.config,
                   &QPushButton::click);
  // Command+W closes the tab in front, else the window; Command+M minimizes
  QAction *close = ui.menuFile->addAction(tr("Close"));
  close->setShortcut(QKeySequence::Close);
  QObject::connect(close, &QAction::triggered, this, [this]() {
    if (mPages->currentIndex() == BrowserPage && ui.tabs->currentWidget()) {
      closeRemoteWidget(ui.tabs->currentWidget());
    } else {
      this->close();
    }
  });
  QAction *minimize = ui.menuFile->addAction(tr("Minimize"));
  minimize->setShortcut(QKeySequence("Ctrl+M"));
  QObject::connect(minimize, &QAction::triggered, this, &QWidget::showMinimized);
  QObject::connect(ui.menuHelp->addAction(tr("User guide")), &QAction::triggered, this,
                   []() { openUserGuide(); });
  QObject::connect(ui.menuHelp->addAction(tr("Keyboard shortcuts")), &QAction::triggered, this,
                   [this]() { ShowShortcutsDialog(this); });
  QObject::connect(ui.menuHelp->addAction(tr("Check for updates…")), &QAction::triggered, this,
                   [this]() { checkAllUpdates(); });
#endif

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
  // what people set up, then what comes of it
  addPage("mirror", tr("Mirror"), MirrorTab);
  mNavEncryption = addPage("lock", tr("Encryption"), EncryptionTab);
  mNavTransfers = addPage("transfers", tr("Transfers"), TransfersPage);
  addPage("tasks", tr("Saved tasks"), TasksPage);
  mNav->setFixedHeight(mNav->count() * 42 + 4);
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

  // footer: same look as the menu above, but most items run commands
  auto *footer = new QListWidget;
  setupList(footer, "NavFooter");
  footer->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto addAction = [&](const QString &icon, const QString &text, const char *id) {
    auto *it = new QListWidgetItem(Theme::icon(icon), text, footer);
    it->setData(KindRole, "action");
    it->setData(TargetRole, id);
    it->setData(FilledIconRole, Theme::icon(icon + "_filled"));
  };
  auto *features = new QListWidgetItem(Theme::icon("sparkles"), tr("Features"), footer);
  features->setData(KindRole, "page");
  features->setData(TargetRole, FeaturesTab);
  features->setData(FilledIconRole, Theme::icon("sparkles_filled"));
  addAction("settings", tr("Settings"), "settings");
  addAction("help", tr("Help"), "help");
  mHelpItem = footer->item(2);
  mNavFooter = footer;
  footer->setFixedHeight(footer->count() * 42 + 4);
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
    auto *github = helpMenu->addAction(Theme::icon("github"), tr("GitHub"));
    QObject::connect(github, &QAction::triggered, this, []() {
      QDesktopServices::openUrl(QUrl("https://github.com/Jackpison/RcloneExplorer"));
    });
    auto *guide = helpMenu->addAction(Theme::icon("guide_filled"), tr("User guide"));
    QObject::connect(guide, &QAction::triggered, this, []() { openUserGuide(); });
    auto *keysAction = helpMenu->addAction(Theme::icon("keyboard_filled"), tr("Keyboard shortcuts"));
    QObject::connect(keysAction, &QAction::triggered, this, [this]() { ShowShortcutsDialog(this); });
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
                     if (item->data(KindRole).toString() == "page") {
                       showPage(item->data(TargetRole).toInt());
                       return;
                     }
                     const QString id = item->data(TargetRole).toString();
                     const QRect r = footer->visualItemRect(item);
                     syncNavToCurrentPage(); // a command is never the selected one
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
  // also when the app follows the system's light and dark
  QObject::connect(Theme::notifier(), &Theme::Notifier::changed, this,
                   &MainWindow::updateThemeButton);

  ui.about->setIcon(Theme::icon("info_filled"));
  ui.about->setText(tr("About Rclone Explorer"));
  ui.quit->setIcon(Theme::icon("quit"));
  // The menu bar is hidden, which also switches off its shortcuts: Ctrl+Q
  // works through the window instead.
#ifndef Q_OS_MACOS
  QWidget::addAction(ui.quit);
#endif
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
             const QStringList &args) { return addTransfer(message, source, dest, args, false); },
      [this]() { showPage(TransfersPage); });
  mPages->addWidget(mMirror);
  buildEncryptionPage();
  buildFeaturesPage();
  QObject::connect(mMirror, &MirrorPage::runFinished, this,
                   [this](const QString &title, const QString &text, bool problem, bool sync) {
                     if (mNotifier && mNotifyFinishedTransfers) {
                       mNotifier->notify(title, text, problem);
                     }
                     if (mPlaySounds && sync) {
                       SoundPlayer::play(problem ? SoundPlayer::Failed : SoundPlayer::Finished);
                     }
                   });
  cl->addWidget(mPages);
  Motion::animate(mPages, "layer");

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
    // "Search all clouds…": Enter opens the search, already going
    mHomeSearch = new QLineEdit;
    mHomeSearch->setPlaceholderText(tr("Search all clouds…"));
    mHomeSearch->addAction(Theme::icon("search"), QLineEdit::LeadingPosition);
    mHomeSearch->setClearButtonEnabled(true);
    mHomeSearch->setMinimumWidth(120); // gives way first on a narrow window
    mHomeSearch->setMaximumWidth(320);
    mHomeSearch->setToolTip(tr("Finds files and folders by name on every remote"));
    QObject::connect(mHomeSearch, &QLineEdit::returnPressed, this, [this]() {
      searchAllClouds(mHomeSearch->text().trimmed());
    });
    QWidget *header = makePageHeader(Home::greeting(QTime::currentTime()), QString(), &sub,
                                     {mHomeSearch, ui.refresh, ui.config});
    mHomeTitle = header->findChild<QLabel *>("PageTitle");
    if (mHomeTitle) {
      // the greeting is never cut off: the search box gets narrower instead
      mHomeTitle->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Preferred);
    }
    v->insertWidget(0, header);
    mHomeSubtitle = sub;

    ui.remotes->setViewMode(QListView::IconMode);
    ui.remotes->setMovement(QListView::Static);
    ui.remotes->setResizeMode(QListView::Adjust);
    ui.remotes->setWrapping(true);
    ui.remotes->setUniformItemSizes(true);
    ui.remotes->setGridSize(QSize(260, 124));
    ui.remotes->setIconSize(QSize(38, 38));
    ui.remotes->setWordWrap(true);
    ui.remotes->setSpacing(0);
    ui.remotes->setFrameShape(QFrame::NoFrame);
    ui.remotes->setSelectionRectVisible(false);
    mHomeCards = new Home::RemoteCards(ui.remotes, !IsFlatpak());
    ui.remotes->setItemDelegate(mHomeCards);
    QObject::connect(mHomeCards, &Home::RemoteCards::clicked, this,
                     [this](const QModelIndex &index, Home::RemoteCards::Button b) {
                       homeCardClicked(index, int(b));
                     });
    ui.remotes->setMouseTracking(true);
    ui.remotes->setCursor(Qt::PointingHandCursor);
    // the page scrolls as a whole: the cards take the height they need
    ui.remotes->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui.remotes->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui.remotes->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    Home::onResize(ui.remotes, [this]() { fitHomeRemotes(); });

    // the card buttons light up under the pointer; files dragged from the
    // file manager onto a card upload to the top of that remote
    ui.remotes->setAcceptDrops(true);
    ui.remotes->viewport()->setAcceptDrops(true);
    auto clearDrop = [this]() {
      for (int i = 0; i < ui.remotes->count(); ++i) {
        if (ui.remotes->item(i)->data(Home::DropRole).toInt() != 0) {
          ui.remotes->item(i)->setData(Home::DropRole, 0);
        }
      }
    };
    auto localPaths = [](const QMimeData *mime) {
      QStringList paths;
      if (!mime || !mime->hasUrls()) {
        return paths;
      }
      for (const QUrl &u : mime->urls()) {
        if (!u.isLocalFile() || u.toLocalFile().isEmpty()) {
          return QStringList(); // only files from this computer
        }
        paths << u.toLocalFile();
      }
      return paths;
    };
    // some file managers empty the file list by the time of the drop, so it
    // is kept from when the drag came in
    auto dragged = std::make_shared<QStringList>();
    new EventHook(ui.remotes->viewport(), [this, clearDrop, localPaths, dragged](QEvent *e) {
      switch (e->type()) {
      case QEvent::MouseMove:
      case QEvent::Leave:
        ui.remotes->viewport()->update(); // the buttons under the pointer
        return false;
      case QEvent::DragEnter: {
        auto *d = static_cast<QDragEnterEvent *>(e);
        *dragged = localPaths(d->mimeData());
        if (!dragged->isEmpty()) {
          d->acceptProposedAction();
        } else {
          d->ignore();
        }
        return true;
      }
      case QEvent::DragMove: {
        auto *d = static_cast<QDragMoveEvent *>(e);
        const QStringList now = localPaths(d->mimeData());
        if (!now.isEmpty()) {
          *dragged = now;
        }
        const int n = int(dragged->size());
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        QListWidgetItem *it = ui.remotes->itemAt(d->position().toPoint());
#else
        QListWidgetItem *it = ui.remotes->itemAt(d->pos());
#endif
        const bool ok = n > 0 && it && !it->data(Home::SignedOutRole).toBool();
        for (int i = 0; i < ui.remotes->count(); ++i) {
          QListWidgetItem *x = ui.remotes->item(i);
          const int want = ok && x == it ? n : 0;
          if (x->data(Home::DropRole).toInt() != want) {
            x->setData(Home::DropRole, want);
          }
        }
        if (ok) {
          d->acceptProposedAction();
        } else {
          d->ignore();
        }
        return true;
      }
      case QEvent::DragLeave:
        clearDrop();
        dragged->clear();
        return true;
      case QEvent::Drop: {
        auto *d = static_cast<QDropEvent *>(e);
        QStringList paths = localPaths(d->mimeData());
        if (paths.isEmpty()) {
          paths = *dragged;
        }
        dragged->clear();
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        QListWidgetItem *it = ui.remotes->itemAt(d->position().toPoint());
#else
        QListWidgetItem *it = ui.remotes->itemAt(d->pos());
#endif
        clearDrop();
        if (paths.isEmpty() || !it || it->data(Home::SignedOutRole).toBool()) {
          d->ignore();
          return true;
        }
        d->acceptProposedAction();
        const QString name = it->text();
        // after the drop has ended: the upload asks a question first
        QTimer::singleShot(0, this, [this, name, paths]() { uploadToRemote(name, paths); });
        return true;
      }
      default:
        return false;
      }
    });

    // remotes, Get started and the first-start welcome scroll together
    v->removeWidget(ui.remotes);
    delete ui.horizontalLayout; // empty now: its buttons are in the header
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    Motion::smoothWheel(scroll, v->parentWidget());
    auto *body = new QWidget;
    auto *bv = new QVBoxLayout(body);
    bv->setContentsMargins(0, 0, 0, 0);
    bv->setSpacing(10);
    mHomeRemotesTitle = makeLabel(tr("Your remotes"), "HomeSection");
    bv->addWidget(mHomeRemotesTitle);
    // the gap around the cards lies outside, so they line up with the rest
    auto *remotesBox = new QWidget;
    remotesBox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    ui.remotes->setParent(remotesBox);
    Home::onResize(remotesBox, [this, remotesBox]() {
      ui.remotes->setGeometry(-Home::CardGap, 0,
                              remotesBox->width() + 2 * Home::CardGap + RemotesSpare,
                              ui.remotes->height());
    });
    bv->addWidget(remotesBox);

    // a section title, with a link or a hint at the right
    auto sectionHead = [](const QString &title, const QString &icon, QWidget *right) {
      auto *row = new QWidget;
      auto *h = new QHBoxLayout(row);
      h->setContentsMargins(0, 0, 0, 0);
      h->setSpacing(8);
      if (!icon.isEmpty()) {
        auto *ic = new QLabel;
        auto paint = [ic, icon]() {
          ic->setPixmap(Theme::icon(icon, Theme::color("text")).pixmap(18, 18));
        };
        paint();
        QObject::connect(Theme::notifier(), &Theme::Notifier::changed, ic, paint);
        h->addWidget(ic);
      }
      h->addWidget(makeLabel(title, "HomeSection"));
      h->addStretch();
      if (right) {
        h->addWidget(right);
      }
      return row;
    };

    mHomeGetStarted = new QWidget;
    {
      auto *gv = new QVBoxLayout(mHomeGetStarted);
      gv->setContentsMargins(0, 8, 0, 0);
      gv->setSpacing(10);
      auto *hide = new QPushButton(tr("Hide"));
      hide->setObjectName("HomeLink");
      hide->setCursor(Qt::PointingHandCursor);
      hide->setToolTip(tr("Show it again in Settings › Appearance"));
      QObject::connect(hide, &QPushButton::clicked, this, [this]() {
        GetSettings()->setValue("Settings/homeGetStarted", false);
        updateHome();
      });
      gv->addWidget(sectionHead(tr("Get started"), QString(), hide));
      auto *cardsBox = new QWidget;
      auto *cards = new QGridLayout(cardsBox);
      cards->setContentsMargins(0, 0, 0, 0);
      cards->setSpacing(14);
      cards->setAlignment(Qt::AlignTop);
      cardsBox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
      QList<QPushButton *> all;
      auto add = [&](const QString &key, const QString &icon, const QString &title,
                     const QString &text, std::function<void()> f) {
        QPushButton *c = Home::actionCard(icon, title, text);
        // owned by the box from the start: a card shown before it is in the
        // grid would otherwise open as a window of its own
        c->setParent(cardsBox);
        QObject::connect(c, &QPushButton::clicked, this, [f]() { f(); });
        mHomeStart.insert(key, c);
        all << c;
      };
      add("mirror", "mirror", tr("Sync a folder"),
          tr("Keep a folder on this PC the same on your clouds."), [this]() {
            showPage(MirrorTab);
            mMirror->newLocalMirror();
          });
      if (!IsFlatpak()) { // FUSE mounts do not work inside the Flatpak sandbox
        add("drive", "mount", tr("Use as a drive"),
#ifdef Q_OS_WIN
            tr("Open a cloud in File Explorer as a drive letter."),
#else
            tr("Open a cloud as a local folder."),
#endif
            [this]() { mountFromHome(); });
      }
      add("encrypt", "lock", tr("Encrypt files"), tr("Keep private files unreadable on your cloud."),
          [this]() { showPage(EncryptionTab); });
      add("schedule", "tasks", tr("Schedule a task"), tr("Copy or sync every day, week or hour."),
          [this]() { showPage(TasksPage); });
      // the cards not used yet, in one row on a wide window and two on a
      // narrow one; all as tall as the longest text
      auto columns = std::make_shared<int>(-1);
      auto shown = std::make_shared<QList<QPushButton *>>();
      mHomeStartRelayout = [cardsBox, cards, all, columns, shown]() {
        QList<QPushButton *> now;
        for (QPushButton *c : all) {
          if (!c->isHidden()) {
            now << c;
          }
        }
        const int n = int(now.size());
        if (n == 0) {
          return;
        }
        const int want = cardsBox->width() >= 760 ? n : qMin(2, n);
        if (want != *columns || now != *shown) {
          *columns = want;
          *shown = now;
          for (QPushButton *c : all) {
            cards->removeWidget(c);
          }
          for (int c = 0; c < 4; ++c) {
            cards->setColumnStretch(c, c < want ? 1 : 0);
          }
          for (int i = 0; i < n; ++i) {
            cards->addWidget(now.at(i), i / want, i % want);
          }
        }
        const int w = (cardsBox->width() - (want - 1) * cards->horizontalSpacing()) / want;
        int h = 0;
        for (QPushButton *c : now) {
          h = qMax(h, c->layout()->heightForWidth(w));
        }
        for (QPushButton *c : now) {
          if (h > 0 && c->height() != h) {
            c->setFixedHeight(h);
          }
        }
      };
      Home::onResize(cardsBox, [this]() { mHomeStartRelayout(); });
      gv->addWidget(cardsBox);
    }
    bv->addWidget(mHomeGetStarted);

    // folders pinned from a remote's right-click menu
    mHomePins = new QWidget;
    {
      auto *pv = new QVBoxLayout(mHomePins);
      pv->setContentsMargins(0, 8, 0, 0);
      pv->setSpacing(10);
      auto *hint = makeLabel(tr("Right-click a folder to pin it"), "HomeHint");
      pv->addWidget(sectionHead(tr("Pinned"), "pin", hint));
      mHomePinsBox = new QWidget;
      mHomePinsBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
      pv->addWidget(mHomePinsBox);
      mHomePinsEmpty = makeLabel(tr("Nothing pinned yet. In a remote, right-click a folder "
                                    "and choose Pin to Home."),
                                 "HomeHint");
      mHomePinsEmpty->setWordWrap(true);
      pv->addWidget(mHomePinsEmpty);
      // the chips flow onto as many lines as they need
      Home::onResize(mHomePinsBox, [this]() {
        const QList<QPushButton *> chips =
            mHomePinsBox->findChildren<QPushButton *>(QString(), Qt::FindDirectChildrenOnly);
        int x = 0, y = 0, line = 0;
        const int w = mHomePinsBox->width();
        for (QPushButton *c : chips) {
          if (c->isHidden()) {
            continue; // an old chip waiting to be deleted
          }
          const QSize s = c->sizeHint();
          const int cw = qMin(s.width(), w);
          if (x > 0 && x + cw > w) {
            x = 0;
            y += line + 8;
            line = 0;
          }
          c->setGeometry(x, y, cw, s.height());
          x += cw + 8;
          line = qMax(line, s.height());
        }
        const int h = line == 0 ? 0 : y + line;
        if (mHomePinsBox->height() != h) {
          mHomePinsBox->setFixedHeight(h);
        }
      });
    }
    bv->addWidget(mHomePins);
    QObject::connect(static_cast<Home::PinsNotifier *>(Home::Pins::notifier()),
                     &Home::PinsNotifier::changed, this, [this]() { updateHomePins(); });

    // what happened lately, and what comes next: side by side, or one
    // above the other on a narrow window
    auto *lower = new QWidget;
    {
      auto *box = new QBoxLayout(QBoxLayout::LeftToRight, lower);
      box->setContentsMargins(0, 8, 0, 0);
      box->setSpacing(14);
      auto makeCard = [&](const QString &title, const QString &icon, QWidget *link,
                          QWidget **list) {
        auto *card = new QFrame;
        card->setObjectName("HomeCard");
        auto *cv = new QVBoxLayout(card);
        cv->setContentsMargins(16, 14, 16, 10);
        cv->setSpacing(4);
        cv->addWidget(sectionHead(title, icon, link));
        *list = new QWidget;
        auto *lv = new QVBoxLayout(*list);
        lv->setContentsMargins(0, 4, 0, 0);
        lv->setSpacing(0);
        cv->addWidget(*list);
        cv->addStretch();
        return card;
      };
      auto *seeAll = new QPushButton(tr("See all ›"));
      seeAll->setObjectName("HomeLink");
      seeAll->setCursor(Qt::PointingHandCursor);
      QObject::connect(seeAll, &QPushButton::clicked, this, [this]() {
        TransferHistoryDialog(this).exec();
      });
      box->addWidget(makeCard(tr("Recent activity"), "history", seeAll, &mHomeRecent), 3);
      box->addWidget(makeCard(tr("Next up"), "tasks", nullptr, &mHomeNext), 2);
      Home::onResize(lower, [lower, box]() {
        const auto dir = lower->width() >= 760 ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom;
        if (box->direction() != dir) {
          box->setDirection(dir);
        }
      });
    }
    bv->addWidget(lower);

    mHomeWelcome = Home::makeWelcome([this]() { this->addRemote(); }, []() { openUserGuide(); });
    mHomeWelcome->hide();
    bv->addWidget(mHomeWelcome);
    bv->addStretch();
    scroll->setWidget(body);
    // the bar runs along the edge of the window, where it covers nothing and
    // the page is as wide with it as without
    const QMargins margins = v->contentsMargins();
    const int edge = margins.right();
    v->setContentsMargins(margins.left(), margins.top(), 0, 0);
    header->layout()->setContentsMargins(0, 0, edge, 8);
    v->insertWidget(1, scroll, 1);
    QScrollBar *bar = scroll->verticalScrollBar();
    auto fitEdge = [bv, bar, edge]() {
      const int right = bar->maximum() > bar->minimum() ? edge - bar->sizeHint().width() : edge;
      bv->setContentsMargins(0, 0, right, 16);
    };
    fitEdge();
    QObject::connect(bar, &QScrollBar::rangeChanged, bv, fitEdge);

    // what is running, at the bottom
    mHomeActivity = new Home::Activity;
    QObject::connect(mHomeActivity, &Home::Activity::openTransfers, this,
                     [this]() { showPage(homeActivityPage()); });
    auto *activityBox = new QWidget;
    auto *activityRow = new QHBoxLayout(activityBox);
    activityRow->setContentsMargins(0, 0, edge, margins.bottom());
    activityRow->addWidget(mHomeActivity);
    v->insertWidget(2, activityBox);

    mHomeStorage = new Home::Storage(this);
    QObject::connect(mHomeStorage, &Home::Storage::updated, this, [this]() {
      for (int i = 0; i < ui.remotes->count(); ++i) {
        QListWidgetItem *it = ui.remotes->item(i);
        QString text;
        const double f = mHomeStorage->used(it->text(), &text);
        it->setData(Home::UsedFractionRole, f);
        it->setData(Home::UsedTextRole, text);
        // only where signing in again can fix it
        const bool out = mHomeStorage->signedOut(it->text()) &&
                         RemoteSetup::usesBrowserSignIn(it->data(Qt::UserRole).toString());
        if (it->data(Home::SignedOutRole).toBool() != out) {
          it->setData(Home::SignedOutRole, out);
        }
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
    for (QPushButton *b : {ui.buttonDryrunTask, ui.buttonEditTask, ui.buttonDeleteTask}) {
      Theme::iconGap(b, true); // polished before it had an icon
    }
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
                     const QString type = item->data(TypeRole).toString();
                     QMenu menu;
                     menu.addAction(Theme::icon("open"), tr("Open"), this, [this, name, type]() {
                       openRemote(name, type);
                     });
                     menu.addAction(Theme::icon("new_tab"), tr("Open in new tab"), this, [this, name, type]() {
                       openRemote(name, type, true);
                     });
                     QAction *close = menu.addAction(Theme::icon("close"), tr("Close all tabs"), this,
                                                     [this, name]() { closeRemote(name); });
                     close->setEnabled(remoteTab(name) >= 0);
                     menu.addSeparator();
                     addRemoteActions(&menu, name, type);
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
    QObject::connect(remote, &RemoteWidget::unlockVault, this,
                     [this, name, type](const QString &path) { unlockVault(name, type, path); });
    QObject::connect(remote, &RemoteWidget::openVault, this,
                     [this, name](const QString &path) { openVault(name + ":" + path); });
    QObject::connect(remote, &RemoteWidget::addTransfer, this,
                     [this](const QString &message, const QString &source,
                            const QString &dest, const QStringList &args) {
                       addTransfer(message, source, dest, args, false);
                     });
    QObject::connect(remote, &RemoteWidget::downloadLink, this, &MainWindow::downloadLink);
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
  showOpenVaults();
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
  QListWidget *active = !remote.isEmpty()       ? mNavRemotes
                        : index == FeaturesTab ? mNavFooter
                                               : mNav;
  for (QListWidget *list : {mNav, mNavRemotes, mNavFooter}) {
    if (list != active) {
      list->clearSelection();
      list->setCurrentItem(nullptr);
    }
  }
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

// A click on a row that is replaced before the mouse button is up would be lost.
bool MainWindow::homeWaitsForClick() {
  if (QGuiApplication::mouseButtons() == Qt::NoButton) {
    return false;
  }
  if (!mHomeWaits) {
    mHomeWaits = true;
    QTimer::singleShot(80, this, [this]() {
      mHomeWaits = false;
      updateHome();
    });
  }
  return true;
}

void MainWindow::updateHome() {
  if (homeWaitsForClick()) {
    return;
  }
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
  ui.remotes->parentWidget()->setVisible(n > 0);
  mHomeSearch->setVisible(n > 0);
  ui.refresh->setVisible(n > 0);

  // Get started: only what hasn't been used yet
  bool anyScheduled = !mSchedules.isEmpty();
  if (mMirror && !anyScheduled) {
    QString ignored;
    anyScheduled = mMirror->nextScheduled(&ignored).isValid();
  }
  const QHash<QString, bool> used{
      {"mirror", mMirror && mMirror->planCount() > 0},
      {"drive", GetSettings()->value("Home/usedDrive", false).toBool()},
      {"encrypt", !Encryption::links().isEmpty() ||
                      GetSettings()->value("Home/usedVault", false).toBool()},
      {"schedule", anyScheduled},
  };
  bool anyLeft = false;
  for (auto it = mHomeStart.cbegin(); it != mHomeStart.cend(); ++it) {
    const bool show = !used.value(it.key(), false);
    it.value()->setVisible(show);
    anyLeft = anyLeft || show;
  }
  mHomeGetStarted->setVisible(n > 0 && anyLeft &&
                              GetSettings()->value("Settings/homeGetStarted", true).toBool());
  if (mHomeStartRelayout && mHomeGetStarted->isVisibleTo(mHomeGetStarted->parentWidget())) {
    mHomeStartRelayout();
  }

  mHomePins->setVisible(n > 0);
  updateHomePins();
  mHomeRecent->parentWidget()->parentWidget()->setVisible(n > 0);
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

// Where the bar at the bottom of Home leads.
int MainWindow::homeActivityPage() const {
  return mJobCount == 0 && openVaultCount() > 0 ? EncryptionTab : TransfersPage;
}

void MainWindow::updateHomeActivity() {
  if (homeWaitsForClick()) {
    return;
  }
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
  QStringList open;
  if (!drives.isEmpty()) {
    open << MirrorUtil::plural(drives.size(), tr("%1 drive mounted"), tr("%1 drives mounted"));
  }
  if (const int vaults = openVaultCount()) {
    open << MirrorUtil::plural(vaults, tr("%1 vault unlocked"), tr("%1 vaults unlocked"));
  }
  for (const VaultWidget *vault : vaultCards()) {
    if (!vault->isEnded()) {
      drives << vault->session()->request().name;
    }
  }
  const QString drivesText = open.join(QStringLiteral(" · "));
  mHomeActivity->setLink(homeActivityPage() == EncryptionTab ? tr("Encryption ›") : tr("Transfers ›"));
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
  // the last mirror and the next run have their own card now
  mHomeActivity->set(Home::Activity::Mirrors, QString(), QString());
  mHomeActivity->set(Home::Activity::Next, QString(), QString());

  updateHomeLower(transfers);

  // the subtitle says the same in a few words
  const int n = ui.remotes->count();
  QString busy = transfers.isEmpty()
                     ? tr("nothing running right now")
                     : MirrorUtil::plural(transfers.size(), tr("%1 transfer running"),
                                          tr("%1 transfers running"));
  mHomeSubtitle->setText(
      mConfigLocked
          ? tr("Your rclone.conf is locked. Click Refresh to enter its password.")
      : n == 0 ? tr("Browse, copy and sync all your clouds in one window. Three steps to get going:")
             : tr("%1 · %2").arg(MirrorUtil::plural(n, tr("%1 remote"), tr("%1 remotes")), busy));
}

namespace {
// Empties a list made by the Home cards (rows are plain widgets).
void clearRows(QWidget *list) {
  QLayout *l = list->layout();
  while (QLayoutItem *it = l->takeAt(0)) {
    if (QWidget *w = it->widget()) {
      w->deleteLater();
    }
    delete it;
  }
}

// One row of Recent activity or Next up: an optional status mark, a title,
// a line under it, and at the right an optional button and a time.
QWidget *homeRow(const QString &mark, const QString &title, const QString &text,
                 const QString &time, QPushButton *button, bool first) {
  auto *row = new QWidget;
  auto *v = new QVBoxLayout(row);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(0);
  if (!first) {
    auto *line = new QFrame;
    line->setObjectName("HomeSeparator");
    line->setFixedHeight(1);
    v->addWidget(line);
  }
  auto *h = new QHBoxLayout;
  h->setContentsMargins(0, 8, 0, 8);
  h->setSpacing(12);
  if (!mark.isEmpty()) {
    auto *m = new QLabel;
    m->setFixedSize(24, 24);
    m->setAlignment(Qt::AlignCenter);
    m->setObjectName(mark == "done" ? "HomeMarkOk" : mark == "failed" ? "HomeMarkBad" : "HomeMarkIdle");
    const QString icon = mark == "done" ? "checkmark" : mark == "failed" ? "close" : "pause";
    const char *color = mark == "done" ? "success" : mark == "failed" ? "critical" : "text2";
    auto paint = [m, icon, color]() {
      m->setPixmap(Theme::icon(icon, Theme::color(color)).pixmap(12, 12));
    };
    paint();
    QObject::connect(Theme::notifier(), &Theme::Notifier::changed, m, paint);
    h->addWidget(m, 0, Qt::AlignVCenter);
  }
  auto *texts = new QVBoxLayout;
  texts->setSpacing(1);
  // long paths shortened in the middle, drawn as plain text (never markup)
  auto *t = new ElidedLabel(title);
  t->setAutoToolTip(true);
  t->setObjectName("HomeRowTitle");
  t->setMinimumWidth(40);
  t->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  texts->addWidget(t);
  if (!text.isEmpty()) {
    auto *s = new ElidedLabel(text);
    s->setObjectName("HomeHint");
    s->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    texts->addWidget(s);
  }
  h->addLayout(texts, 1);
  if (button) {
    h->addWidget(button, 0, Qt::AlignVCenter);
  }
  if (!time.isEmpty()) {
    auto *tm = new QLabel(time);
    tm->setObjectName("HomeHint");
    h->addWidget(tm, 0, Qt::AlignVCenter);
  }
  v->addLayout(h);
  // long names: cut with "…", the whole text in the tooltip (plain text escaped)
  t->setToolTip(title.size() > 40 ? plainToolTip(title) : QString());
  return row;
}
} // namespace

void MainWindow::updateHomeLower(const QStringList &runningTitles) {
  Q_UNUSED(runningTitles);
  if (!mHomeRecent || mPages->currentIndex() != HomePage) {
    return; // read again when Home shows
  }

  // Recent activity: the newest finished transfers and mirror runs
  struct Item {
    QDateTime at;
    QString mark, title, text, key;
  };
  QList<Item> items;
  const auto transfers = TransferHistory::load();
  for (int i = 0; i < transfers.size() && i < 3; ++i) {
    const auto &e = transfers.at(i);
    Item it;
    it.at = e.finished.toLocalTime();
    it.mark = e.result;
    it.title = clip(e.title, 70);
    it.text = clip(e.summary.isEmpty() ? e.dest : e.summary, 80);
    it.key = QString::number(e.finished.toSecsSinceEpoch()) + '|' + e.title;
    items << it;
  }
  const auto mirrors = MirrorStore::loadHistory();
  // what a check found is still to be done
  const auto waiting = [](int changes) {
    return MirrorUtil::plural(changes, tr("%1 change waiting"), tr("%1 changes waiting"));
  };
  for (int i = 0; i < mirrors.size() && i < 3; ++i) {
    const auto &e = mirrors.at(i);
    if (e.pairs.isEmpty()) {
      continue;
    }
    bool problem = false;
    int changes = 0;
    for (const auto &pair : e.pairs) {
      problem = problem || pair.status != "done";
      changes += pair.added + pair.updated + pair.removed;
    }
    Item it;
    it.at = e.started.toLocalTime();
    it.mark = problem ? "failed" : "done";
    it.title = clip(tr("Mirror · %1").arg(e.pairs.front().source), 70);
    it.text = problem ? tr("Had a problem, see Mirror › History")
              : e.sync ? MirrorUtil::plural(changes, tr("%1 change"), tr("%1 changes"))
              : changes ? tr("Checked, %1").arg(waiting(changes))
                        : tr("Checked, nothing changed yet");
    items << it;
  }
  std::sort(items.begin(), items.end(),
            [](const Item &a, const Item &b) { return a.at > b.at; });
  if (items.size() > 3) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    items.resize(3);
#else
    items = items.mid(0, 3);
#endif
  }

  // failed transfers still in Transfers can be tried again from here
  QHash<QString, JobWidget *> retryable;
  for (int i = 0; i < ui.jobs->count(); ++i) {
    auto *w = qobject_cast<JobWidget *>(ui.jobs->itemAt(i)->widget());
    if (w && !w->property("historyKey").toString().isEmpty()) {
      retryable.insert(w->property("historyKey").toString(), w);
    }
  }

  clearRows(mHomeRecent);
  if (items.isEmpty()) {
    mHomeRecent->layout()->addWidget(
        homeRow(QString(), tr("Nothing yet"), tr("Finished transfers and mirrors show up here."),
                QString(), nullptr, true));
  }
  for (int i = 0; i < items.size(); ++i) {
    const Item &it = items.at(i);
    QPushButton *retry = nullptr;
    JobWidget *w = retryable.value(it.key);
    if (it.mark == "failed" && w && w->isRetryable()) {
      retry = new QPushButton(Theme::icon("refresh"), tr("Retry"));
      retry->setCursor(Qt::PointingHandCursor);
      QPointer<JobWidget> card(w);
      QObject::connect(retry, &QPushButton::clicked, this, [card]() {
        if (card) {
          card->triggerRetry();
        }
      });
    }
    mHomeRecent->layout()->addWidget(homeRow(it.mark, it.title, it.text, Home::ago(it.at), retry, i == 0));
  }

  // Next up: the next scheduled run, and how the mirrors are
  clearRows(mHomeNext);
  const QDateTime now = QDateTime::currentDateTime();
  QDateTime next;
  QString nextTitle;
  const QList<JobOptions *> tasks = ListOfJobOptions::getInstance()->getTasks();
  for (JobOptions *jo : tasks) {
    const QDateTime at = mSchedules.next(jo->uniqueId);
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
  bool first = true;
  if (next.isValid()) {
    mHomeNext->layout()->addWidget(
        homeRow(QString(), clip(nextTitle, 70), when(next), QString(), nullptr, first));
    first = false;
  }
  // the newest run of a mirror that is still there
  const auto current = [this](const MirrorStore::HistPair &p) {
    return mMirror && mMirror->hasCopy(p.source, p.dest);
  };
  const auto last = std::find_if(mirrors.cbegin(), mirrors.cend(), [&](const MirrorStore::HistEntry &e) {
    return std::any_of(e.pairs.cbegin(), e.pairs.cend(), current);
  });
  if (last != mirrors.cend()) {
    const auto &e = *last;
    bool problem = false;
    int changes = 0;
    QString source;
    for (const auto &pair : e.pairs) {
      if (!current(pair)) {
        continue;
      }
      source = source.isEmpty() ? pair.source : source;
      problem = problem || pair.status != "done";
      changes += e.sync ? 0 : pair.added + pair.updated + pair.removed;
    }
    mHomeNext->layout()->addWidget(homeRow(
        problem   ? "failed"
        : changes ? "idle"
                  : "done",
        problem   ? tr("A mirror needs a look")
        : changes ? tr("Mirror: %1").arg(waiting(changes))
                  : tr("Mirrors in sync"),
        clip(tr("%1, %2").arg(source, Home::ago(e.started)), 80), QString(), nullptr,
        first));
    first = false;
  } else if (mMirror && mMirror->planCount() > 0) {
    // mirrors set up but never run yet
    mHomeNext->layout()->addWidget(homeRow(
        "idle",
        MirrorUtil::plural(mMirror->planCount(), tr("%1 mirror not synced yet"),
                           tr("%1 mirrors not synced yet")),
        tr("Open Mirror to make the first copy."), QString(), nullptr, first));
    first = false;
  }
  if (first) {
    mHomeNext->layout()->addWidget(homeRow(QString(), tr("Nothing scheduled"),
                                           tr("Saved tasks and mirrors can run on a schedule."),
                                           QString(), nullptr, true));
  }
}

void MainWindow::updateHomePins() {
  if (!mHomePinsBox) {
    return;
  }
  const QList<QPushButton *> old =
      mHomePinsBox->findChildren<QPushButton *>(QString(), Qt::FindDirectChildrenOnly);
  for (QPushButton *b : old) {
    b->hide();
    b->deleteLater();
  }
  // remotes that still exist, with their type for the logo
  QHash<QString, QString> types;
  for (int i = 0; i < ui.remotes->count(); ++i) {
    types.insert(ui.remotes->item(i)->text(), ui.remotes->item(i)->data(Qt::UserRole).toString());
  }
  int shown = 0;
  for (const QString &entry : Home::Pins::load()) {
    QString remote, path;
    if (!Home::Pins::split(entry, &remote, &path) || !types.contains(remote)) {
      continue;
    }
    const QString type = types.value(remote);
    const QString folder = path.section('/', -1);
    const QString parent = path.contains('/') ? path.section('/', 0, -2) : QString();
    auto *chip = new QPushButton(mHomePinsBox);
    chip->setObjectName("HomePin");
    chip->setCursor(Qt::PointingHandCursor);
    chip->setIcon(Theme::remoteIcon(type));
    chip->setIconSize(QSize(18, 18));
    // plain text in a button: names are never markup
    // "&&": a button would read a single "&" in a folder name as a shortcut key
    chip->setText(clip(parent.isEmpty() ? QStringLiteral("%1 › %2").arg(remote, folder)
                                        : QStringLiteral("%1 › … › %2").arg(remote, folder),
                       48)
                      .replace(QLatin1Char('&'), QLatin1String("&&")));
    chip->setToolTip(plainToolTip(remote + ":" + path));
    chip->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(chip, &QPushButton::clicked, this, [this, remote, type, path]() {
      openRemote(remote, type);
      if (auto *w = qobject_cast<RemoteWidget *>(ui.tabs->currentWidget())) {
        w->openPath(path);
      }
    });
    QObject::connect(chip, &QWidget::customContextMenuRequested, this, [this, entry]() {
      QMenu menu;
      menu.addAction(Theme::icon("pin"), tr("Unpin from Home"), this,
                     [entry]() { Home::Pins::remove(entry); });
      menu.exec(QCursor::pos());
    });
    chip->show();
    ++shown;
  }
  mHomePinsBox->setVisible(shown > 0);
  mHomePinsEmpty->setVisible(shown == 0);
  // lay the chips out now, not on the next resize
  QResizeEvent re(mHomePinsBox->size(), mHomePinsBox->size());
  QCoreApplication::sendEvent(mHomePinsBox, &re);
}

void MainWindow::homeCardClicked(const QModelIndex &index, int button) {
  const QString name = index.data(Qt::DisplayRole).toString();
  const QString type = index.data(Qt::UserRole).toString();
  switch (Home::RemoteCards::Button(button)) {
  case Home::RemoteCards::Open:
    openRemote(name, type);
    break;
  case Home::RemoteCards::Mirror:
    showPage(MirrorTab);
    mMirror->newMirrorOf(name, QString());
    break;
  case Home::RemoteCards::Drive:
    mountRemote(name);
    break;
  case Home::RemoteCards::Reconnect: {
    auto *d = new AddRemoteDialog(name, type, this);
    d->setAttribute(Qt::WA_DeleteOnClose);
    QObject::connect(d, &QDialog::finished, this, [this, name](int result) {
      if (result == QDialog::Accepted) {
        mHomeStorage->forget(name); // ask again, with the new sign-in
        updateHome();
      }
    });
    d->open();
    break;
  }
  case Home::RemoteCards::NoButton:
    break;
  }
}

QString MainWindow::remoteType(const QString &name) const {
  for (int i = 0; i < ui.remotes->count(); ++i) {
    if (ui.remotes->item(i)->text() == name) {
      return ui.remotes->item(i)->data(Qt::UserRole).toString();
    }
  }
  return QString();
}

void MainWindow::uploadToRemote(const QString &name, const QStringList &paths) {
  const QString type = remoteType(name);
  if (type.isEmpty()) {
    return; // removed meanwhile
  }
  openRemote(name, type);
  if (auto *w = qobject_cast<RemoteWidget *>(ui.tabs->currentWidget())) {
    w->uploadDropped(paths, QStringLiteral("."));
  }
}

bool MainWindow::searchAllClouds(const QString &term) {
  QStringList remotes;
  for (int i = 0; i < ui.remotes->count(); ++i) {
    QListWidgetItem *it = ui.remotes->item(i);
    // not this computer's own disks, nor a cloud that needs signing in
    if (it->data(Qt::UserRole).toString() != QLatin1String("local") &&
        !it->data(Home::SignedOutRole).toBool()) {
      remotes << it->text();
    }
  }
  if (remotes.isEmpty()) {
    return false;
  }
  auto *dialog = new SearchDialog(remotes, term, this);
  QObject::connect(dialog, &SearchDialog::openInRemote, this,
                   [this](const QString &remote, const QString &path) {
                     QString type;
                     for (int i = 0; i < ui.remotes->count(); ++i) {
                       if (ui.remotes->item(i)->text() == remote) {
                         type = ui.remotes->item(i)->data(Qt::UserRole).toString();
                       }
                     }
                     if (type.isEmpty()) {
                       return;
                     }
                     openRemote(remote, type);
                     if (auto *w = qobject_cast<RemoteWidget *>(ui.tabs->currentWidget())) {
                       // the folder that holds it
                       w->openPath(path.contains('/') ? path.section('/', 0, -2) : QString());
                     }
                   });
  dialog->show();
  return true;
}

void MainWindow::fitHomeRemotes() {
  const int n = ui.remotes->count();
  // the list's own width: its viewport catches up only after this resize
  const int w = ui.remotes->width();
  // as many columns as fit at 250 px or more, no more than there are
  // remotes, and cards no wider than 420 px
  const int cols = qBound(1, qMin(n, w / 250), 8);
  // the view wraps a card that would touch the edge
  const int cardW = qMin(420, qMax(200, (w - RemotesSpare) / cols));
  const QSize grid(cardW, 124);
  if (ui.remotes->gridSize() != grid) {
    ui.remotes->setGridSize(grid);
    if (mHomeCards) {
      mHomeCards->setCardSize(grid);
    }
  }
  const int rows = qMax(1, (n + cols - 1) / cols);
  const int h = rows * grid.height() + 4;
  if (ui.remotes->height() != h || ui.remotes->minimumHeight() != h) {
    ui.remotes->setFixedHeight(h);
    ui.remotes->parentWidget()->setFixedHeight(h);
  }
}

void MainWindow::mountRemote(const QString &name) {
  MountDialog dialog(name + ":", this);
  if (dialog.exec() == QDialog::Accepted) {
    addMount(name + ":", dialog.target(), dialog.options(), dialog.remount());
  }
}

void MainWindow::mountFromHome() {
  withRemote(nullptr, false, [this](const QString &name, const QString &) { mountRemote(name); });
}
