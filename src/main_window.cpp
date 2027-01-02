#include "main_window.h"
#ifdef Q_OS_MACOS
#include "mac_app.h"
#endif
#include "transfer_history.h"
#include "autostart.h"
#include "remembered_mounts.h"
#include "add_remote_dialog.h"
#include "remote_setup.h"
#include "natural_sort.h"
#include <algorithm>
#include "file_icons.h"
#include "theme.h"
#ifdef Q_OS_WIN
#include <windows.h>
#endif
#include "rclone_commands.h"
#include "rclone_updater.h"
#include "app_updater.h"
#include "job_options.h"
#include "job_widget.h"
#include "list_of_job_options.h"
#include "mount_widget.h"
#include "notifier.h"
#include "remote_widget.h"
#include "schedule_dialog.h"
#include "link_dialog.h"
#include "link_download.h"
#include "sound_player.h"
#include "stream_widget.h"
#include "thumbnails.h"
#include "transfer_dialog.h"
#include "utils.h"
#include "task_runs.h"
#include "vault_widget.h"
#include "data_store.h"
#include "encryption.h"
#include "encryption_dialog.h"
#include "mirror_page.h"
#include "mirror_tools.h"

MainWindow::MainWindow() {
  ui.setupUi(this);
  // an encrypted remote made from the upload window: show it in the list
  QObject::connect(Encryption::notifier(), &Encryption::Notifier::created, this,
                   [this]() { rcloneListRemotes(); });

  if (IsPortableMode()) {
    // (portable mode is indicated in About and Settings, not the title)
  } else {
    this->setWindowTitle("Rclone Explorer");
  }

#if defined(Q_OS_WIN) && QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
  // disable "?" WindowContextHelpButton (Qt 6 never shows it)
  QApplication::setAttribute(Qt::AA_DisableWindowContextHelpButton);
#endif

  buildShell(); // theme already applied in main()

  mSystemTray.setIcon(qApp->windowIcon());
  {
    auto settings = GetSettings();
    if (settings->contains("MainWindow/geometry")) {
      restoreGeometry(settings->value("MainWindow/geometry").toByteArray());
    }
    SetRclone(settings->value("Settings/rclone").toString());
#ifdef Q_OS_WIN
    // not the rclone of the other installed copy, which may be removed: its own
    if (AppUpdater::kind() == AppUpdate::Kind::Installer && !RcloneUpdater::bundledPath().isEmpty()) {
      const AppUpdate::Installed other =
          AppUpdate::otherCopy(QCoreApplication::applicationDirPath(), AppUpdate::installs());
      if (AppUpdate::isIn(other.folder, GetRclone())) {
        settings->remove("Settings/rclone");
        SetRclone(QString());
      }
    }
#endif
    SetRcloneConf(settings->value("Settings/rcloneConf").toString());
#ifdef Q_OS_WIN
    // Portable: if no config location is set and an rclone.conf sits in the
    // bundled rclone folder, use it so remotes travel with the folder.
    if (IsPortableMode() &&
        settings->value("Settings/rcloneConf").toString().isEmpty() &&
        QFileInfo::exists(QDir(qApp->applicationDirPath())
                              .filePath("rclone/rclone.conf"))) {
      settings->setValue("Settings/rcloneConf", "rclone/rclone.conf");
      SetRcloneConf("rclone/rclone.conf");
    }
#endif

    mAlwaysShowInTray =
        settings->value("Settings/alwaysShowInTray", false).toBool();
    mCloseToTray = settings->value("Settings/closeToTray", false).toBool();
    mNotifyFinishedTransfers =
        settings->value("Settings/notifyFinishedTransfers", true).toBool();
    mPlaySounds = settings->value("Settings/playSounds", true).toBool();
    mKeepAwake = settings->value("Settings/keepAwake", true).toBool();

    mSystemTray.setVisible(mAlwaysShowInTray);
    mNotifier = new Notifier(&mSystemTray, [this]() { return mAlwaysShowInTray; }, this);

    // during first run the lastUsed keys might not exist
    if (!(settings->contains("Settings/lastUsedSourceFolder"))) {
      // if lastUsedSourceFolder does not exist create new empty key
      settings->setValue("Settings/lastUsedSourceFolder", "");
    };
    if (!(settings->contains("Settings/lastUsedDestFolder"))) {
      // if lastUsedDestFolder does not exist create new empty key
      settings->setValue("Settings/lastUsedDestFolder", "");
    };
    if (!(settings->contains("Settings/defaultDownloadOptions"))) {
      // if defaultDownloadOptions does not exist create new empty key
      settings->setValue("Settings/defaultDownloadOptions", "");
    };
    if (!(settings->contains("Settings/defaultUploadOptions"))) {
      // if defaultDownloadOptions does not exist create new empty key
      settings->setValue("Settings/defaultUploadOptions", "");
    };
    if (!(settings->contains("Settings/defaultRcloneOptions"))) {
      // if defaultRcloneOptions does not exist create new empty key
      settings->setValue("Settings/defaultRcloneOptions", "--fast-list");
    };
  }

  QObject::connect(ui.preferences, &QAction::triggered, this, [this]() { showPreferences(); });

  QObject::connect(ui.quit, &QAction::triggered, this, [=, this]() {
    mQuitRequested = true;
    close();
  });

  QObject::connect(ui.about, &QAction::triggered, this, [=, this]() {
    QDialog dlg(this);
    dlg.setObjectName("AboutDialog");
    dlg.setWindowTitle(tr("About Rclone Explorer"));
    auto *grid = new QHBoxLayout(&dlg);
    grid->setContentsMargins(24, 24, 24, 20);
    grid->setSpacing(20);

    auto *logo = new QLabel;
    logo->setPixmap(qApp->windowIcon().pixmap(64, 64));
    logo->setAlignment(Qt::AlignTop);
    grid->addWidget(logo, 0, Qt::AlignTop);

    auto *col = new QVBoxLayout;
    col->setSpacing(4);
    grid->addLayout(col, 1);

    auto *title = new QLabel(tr("Rclone Explorer"));
    title->setObjectName("AboutTitle");
    col->addWidget(title);
    auto *version = new QLabel(tr("Version %1").arg(RCLONE_BROWSER_VERSION));
    version->setProperty("secondary", true);
    col->addWidget(version);
    col->addSpacing(12);

    auto addText = [col](const QString &html) {
      auto *l = new QLabel(html);
      l->setTextFormat(Qt::RichText);
      l->setWordWrap(true);
      l->setOpenExternalLinks(true);
      l->setTextInteractionFlags(Qt::TextBrowserInteraction);
      col->addWidget(l);
      return l;
    };
    addText(tr("Browse, transfer and sync your cloud storage with rclone."));
    col->addSpacing(12);
    addText(tr("Website: <a href=\"https://jackpison.github.io/RcloneExplorer/\">"
               "jackpison.github.io/RcloneExplorer</a><br>"
               "Source: <a href=\"https://github.com/Jackpison/RcloneExplorer\">"
               "github.com/Jackpison/RcloneExplorer</a>"));
    col->addSpacing(12);
    addText(tr("Based on Rclone Browser, originally by "
               "<a href=\"https://github.com/mmozeiko/RcloneBrowser\">Martins Mozeiko</a>."));
    auto *legal = addText(tr("Copyright &copy; 2026 Jackpison. Released under the MIT License."));
    legal->setProperty("secondary", true);

    col->addSpacing(16);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok);
    buttons->button(QDialogButtonBox::Ok)->setProperty("accent", true);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    auto *aboutQt = buttons->addButton(tr("About Qt"), QDialogButtonBox::HelpRole);
    QObject::connect(aboutQt, &QPushButton::clicked, &dlg, [&dlg]() { QMessageBox::aboutQt(&dlg); });
    col->addWidget(buttons);

    dlg.setMinimumWidth(500);
    dlg.exec();
  });
  QObject::connect(ui.aboutQt, &QAction::triggered, qApp,
                   &QApplication::aboutQt);

  QObject::connect(
      ui.remotes, &QListWidget::currentItemChanged, this,
      [=, this](QListWidgetItem *current) { ui.open->setEnabled(current != NULL); });
  QObject::connect(ui.remotes, &QListWidget::itemActivated, ui.open,
                   &QPushButton::clicked);

  QObject::connect(ui.config, &QPushButton::clicked, this, &MainWindow::addRemote);
  ui.remotes->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(ui.remotes, &QWidget::customContextMenuRequested, this,
                   [this](const QPoint &pos) {
                     QListWidgetItem *item = ui.remotes->itemAt(pos);
                     if (!item) {
                       return;
                     }
                     const QString name = item->text();
                     const QString type = item->data(Qt::UserRole).toString();
                     QMenu menu;
                     menu.addAction(Theme::icon("open"), tr("Open"), this,
                                    [=, this]() { openRemote(name, type); });
                     menu.addAction(Theme::icon("new_tab"), tr("Open in new tab"), this,
                                    [=, this]() { openRemote(name, type, true); });
                     menu.addSeparator();
                     addRemoteActions(&menu, name, type);
                     menu.exec(ui.remotes->viewport()->mapToGlobal(pos));
                   });
  QObject::connect(ui.refresh, &QPushButton::clicked, this,
                   &MainWindow::rcloneListRemotes);

  QObject::connect(ui.open, &QPushButton::clicked, this, [=, this]() {
    auto items = ui.remotes->selectedItems();
    if (items.isEmpty()) {
      return;
    }
    openRemote(items.front()->text(), items.front()->data(Qt::UserRole).toString());
  });


  mSchedules.load();
  mScheduleTimer = new QTimer(this);
  mScheduleTimer->setInterval(20 * 1000);
  QObject::connect(mScheduleTimer, &QTimer::timeout, this,
                   &MainWindow::scheduleTick);
  mScheduleTimer->start();

  QObject::connect(ListOfJobOptions::getInstance(), &ListOfJobOptions::saveFailed, this,
                   [this](const QString &path) {
                     Theme::warn(this, tr("Tasks not saved"),
                                 tr("Your saved tasks could not be saved."),
                                 tr("Check that this folder can be written to and the "
                                    "disk is not full:\n%1")
                                     .arg(QDir::toNativeSeparators(path)));
                   });
  // a copy that starts empty offers another copy's tasks and mirrors
  QTimer::singleShot(2000, this, &MainWindow::offerImport);
  QTimer::singleShot(4000, this, &MainWindow::askWhichCopyToKeep);

  QObject::connect(ListOfJobOptions::getInstance(),
                   &ListOfJobOptions::tasksListUpdated, this,
                   &MainWindow::listTasks);


  showPage(0);

  listTasks();

  QObject::connect(&mSystemTray, &QSystemTrayIcon::activated, this,
                   [=, this](QSystemTrayIcon::ActivationReason reason) {
#ifdef Q_OS_MACOS
                     Q_UNUSED(reason); // a click opens the icon's menu, as everywhere on a Mac
                     return;
#endif
                     if (reason == QSystemTrayIcon::DoubleClick ||
                         reason == QSystemTrayIcon::Trigger) {
                       showNormal();
                       mSystemTray.setVisible(mAlwaysShowInTray);
                     }
                   });

  QObject::connect(&mSystemTray, &QSystemTrayIcon::messageClicked, this, [=, this]() {
    showNormal();
    mSystemTray.setVisible(mAlwaysShowInTray);

    showPage(1);
    if (mLastFinished) {
      mLastFinished->showDetails();
      ui.jobsArea->ensureWidgetVisible(mLastFinished);
    }
  });

  QMenu *trayMenu = new QMenu(this);
  QObject::connect(
      trayMenu->addAction("&Show"), &QAction::triggered, this,
      &MainWindow::bringToFront);
  QObject::connect(trayMenu->addAction("&Quit"), &QAction::triggered, ui.quit,
                   &QAction::trigger);
  mSystemTray.setContextMenu(trayMenu);

#ifdef Q_OS_MACOS
  MacApp::watch(
      this,
      [this]() {
        // a visible window asks in closeEvent(); a hidden one is not closed by
        // Qt, so running transfers are asked about here
        if (!mQuitRequested && !isVisible() && !canClose()) {
          return false;
        }
        mQuitRequested = true;
        return true;
      },
      [this]() {
        if (!isVisible() && !mQuitRequested) {
          bringToFront();
        }
      });
#endif

  mStatusMessage = new QLabel();
  mStatusMessage->setTextFormat(Qt::PlainText); // it can show rclone's own words
  // rclone couldn't read rclone.conf: try again when the user comes back to
  // the app, perhaps after fixing it in an editor
  QObject::connect(qApp, &QGuiApplication::applicationStateChanged, this,
                   [this](Qt::ApplicationState state) {
                     if (state == Qt::ApplicationActive && !mLastListError.isEmpty()) {
                       rcloneListRemotes();
                     }
                   });
  ui.statusBar->addWidget(mStatusMessage);
  ui.statusBar->setStyleSheet("QStatusBar::item { border: 0; }");

  QTimer::singleShot(0, ui.remotes, SLOT(setFocus()));

  RcloneUpdater::cleanup();
  setupRcloneUpdater();
  setupAppUpdater();

  QString rclone = GetRclone();
  // A saved path that no longer exists (e.g. an old AppImage mount point)
  // is treated like no setting at all.
  if (!rclone.isEmpty() && !QFileInfo::exists(rclone) &&
      QStandardPaths::findExecutable(rclone).isEmpty()) {
    rclone.clear();
  }
  if (rclone.isEmpty()) {
    // Prefer our own updated copy, then rclone bundled in the AppImage
    // (used for this session only: its path changes on every start), then
    // anything installed on the system.
    const QString bundled = RcloneUpdater::bundledPath();
    if (QFileInfo::exists(RcloneUpdater::managedPath())) {
      rclone = RcloneUpdater::managedSettingValue();
    } else if (!bundled.isEmpty()) {
      SetRclone(bundled);
      QTimer::singleShot(0, this, &MainWindow::rcloneGetVersion);
      return;
    } else {
      rclone = QStandardPaths::findExecutable("rclone");
    }
    if (rclone.isEmpty()) {
      QTimer::singleShot(0, this, [this]() { offerRcloneDownload(); });
    } else {
      auto settings = GetSettings();
      settings->setValue("Settings/rclone", rclone);
      SetRclone(rclone);
      QTimer::singleShot(0, this, &MainWindow::rcloneGetVersion);
    }
  } else {
    QTimer::singleShot(0, this, &MainWindow::rcloneGetVersion);
  }
}

// The Settings window, open at `setting`; saves everything after OK.
void MainWindow::showPreferences(PreferencesDialog::Setting setting) {
  PreferencesDialog dialog(this);
  QObject::connect(&dialog, &PreferencesDialog::importRequested, this,
                   [this, &dialog] { importFromFolder(&dialog); });
  dialog.showSetting(setting);
  if (dialog.exec() == QDialog::Accepted) {
    auto settings = GetSettings();
    settings->setValue("Settings/rclone", dialog.getRclone().trimmed());
    settings->setValue("Settings/rcloneConf",
                       dialog.getRcloneConf().trimmed());
    settings->setValue("Settings/stream", dialog.getStream());
    settings->setValue("Settings/mount", dialog.getMount());
    settings->setValue("Settings/defaultDownloadDir",
                       dialog.getDefaultDownloadDir().trimmed());
    settings->setValue("Settings/defaultUploadDir",
                       dialog.getDefaultUploadDir().trimmed());
    settings->setValue("Settings/defaultDownloadOptions",
                       dialog.getDefaultDownloadOptions().trimmed());
    settings->setValue("Settings/defaultUploadOptions",
                       dialog.getDefaultUploadOptions().trimmed());
    settings->setValue("Settings/defaultRcloneOptions",
                       dialog.getDefaultRcloneOptions().trimmed());

    settings->setValue("Settings/checkAppUpdates",
                       dialog.getCheckAppUpdates());
    settings->setValue("Settings/checkRcloneUpdates",
                       dialog.getCheckRcloneUpdates());

    settings->setValue("Settings/alwaysShowInTray",
                       dialog.getAlwaysShowInTray());
    settings->setValue("Settings/closeToTray", dialog.getCloseToTray());
    ScheduleBook::setCatchesUp(dialog.getRunMissedSchedules());
    if (dialog.getStartAtLogin() != Autostart::isOn()) {
      // the setting changes only once it worked
      Autostart::set(dialog.getStartAtLogin(), this,
                     [this](bool ok, const QString &error) {
                       if (!ok) {
                         Theme::warn(this, tr("Start when I log in"),
                                     tr("This could not be changed."), error);
                       }
                     });
    }
    settings->setValue("Settings/notifyFinishedTransfers",
                       dialog.getNotifyFinishedTransfers());
    settings->setValue("Settings/bandwidthLimit", dialog.getBandwidthLimit());
    const RcloneCommands::TransferDefaults transfer = dialog.getTransferDefaults();
    settings->setValue("Settings/transfers", transfer.transfers);
    settings->setValue("Settings/retries", transfer.retries);
    settings->setValue("Settings/checksum", transfer.checksum);
    settings->setValue("Settings/existingFiles", transfer.existing);
    settings->setValue("Mount/cacheMode", dialog.getMountCacheMode());
    settings->setValue("Mount/readOnly", dialog.getMountReadOnly());
    settings->setValue("Settings/playSounds", dialog.getPlaySounds());
    settings->setValue("Settings/keepAwake", dialog.getKeepAwake());

    settings->setValue("Settings/showFolderIcons",
                       dialog.getShowFolderIcons());
    settings->setValue("Settings/showFileIcons", dialog.getShowFileIcons());
    settings->setValue("Settings/rowColors", dialog.getRowColors());
    settings->setValue("Settings/showHidden", dialog.getShowHidden());
    settings->setValue("Settings/homeGetStarted", dialog.getHomeGetStarted());
    updateHome();
    if (dialog.getPhotoPreviews() != Thumbnails::enabled()) {
      Thumbnails::setEnabled(dialog.getPhotoPreviews());
    }
    const bool newIcons = dialog.getFileIconStyle() != FileIcons::style();
    if (newIcons) {
      FileIcons::setStyle(dialog.getFileIconStyle());
    }
    if (dialog.getTheme() != Theme::load()) {
      Theme::save(dialog.getTheme());
      Theme::apply(); // styles every widget again: only when it is needed
      updateThemeButton();
    } else if (newIcons) {
      emit Theme::notifier()->changed(); // icons in labels
      update();                          // and in the lists
    }
    settings->setValue("Settings/iconSize", dialog.getIconSize().trimmed());

    settings->setValue("Settings/useProxy", dialog.getUseProxy());
    settings->setValue("Settings/http_proxy",
                       dialog.getHttpProxy().trimmed());
    settings->setValue("Settings/https_proxy",
                       dialog.getHttpsProxy().trimmed());
    settings->setValue("Settings/no_proxy", dialog.getNoProxy().trimmed());

    SetRclone(dialog.getRclone());
    SetRcloneConf(dialog.getRcloneConf());
    mFirstTime = true;
    rcloneGetVersion();

    mAlwaysShowInTray = dialog.getAlwaysShowInTray();
    mCloseToTray = dialog.getCloseToTray();
    mNotifyFinishedTransfers = dialog.getNotifyFinishedTransfers();
    mPlaySounds = dialog.getPlaySounds();
    mKeepAwake = dialog.getKeepAwake();

    mSystemTray.setVisible(mAlwaysShowInTray);
  }
}

MainWindow::~MainWindow() {
  if (mImportThread && mImportThread->isRunning()) {
    mImportThread->wait(3000);
  }
  auto settings = GetSettings();
  settings->setValue("MainWindow/geometry", saveGeometry());
}

void MainWindow::rcloneGetVersion() {
  bool firstTime = mFirstTime;
  mFirstTime = false;

  QProcess *p = new QProcess(this);
  auto done = std::make_shared<bool>(false);

  auto handle = [=, this](int code, QProcess::ExitStatus exitStatus, bool failedToStart) {
    if (*done) {
      return;
    }
    *done = true;
    mLookingForRclone = false;
    const bool ok = !failedToStart && exitStatus == QProcess::NormalExit && code == 0;
    if (ok) {
      QString version = p->readAllStandardOutput().trimmed();

      // extract rclone version - numbers only
      QString rclone_info1 = version;
      QString rclone_version_no;
      int lineBreak = rclone_info1.indexOf('\n');
      if (lineBreak != -1) {
        rclone_info1.remove(lineBreak, rclone_info1.length() - lineBreak);
        rclone_version_no = rclone_info1;
        rclone_version_no.replace("rclone v", "");
        rclone_version_no.replace("-DEV", "");
      } else {
        // for very old rclone versions format was one line only
        rclone_version_no = rclone_info1.trimmed();
        rclone_version_no.replace("rclone v", "");
        rclone_version_no.replace("-DEV", "");
      }
      // save current version no in settings
      auto settings = GetSettings();
      settings->setValue("Settings/rcloneVersion", rclone_version_no);
      mRcloneVersion = rclone_version_no;
      // rclone works: bring back the remembered drives (once)
      QTimer::singleShot(0, this, &MainWindow::remountRemembered);

#if defined(Q_OS_WIN32)
      // check if required version
      unsigned int result =
          compareVersion(rclone_version_no.toStdString(), "1.50");

      if (result == 2) {
        QMessageBox::warning(
            this, "",
            "For mount functionality to work you need "
            "rclone version at least v1.50 "
            "and your current version is v" +
                rclone_version_no +
                ". Mount will be disabled. \n\nPlease consider upgrading.");
      };
#endif

      QStringList lines = version.split("\n", Qt::SkipEmptyParts);
      QString rclone_info2;
      QString rclone_info3;

      int counter = 0;
      foreach (QString line, lines) {
        line = line.trimmed();
        if (counter == 1)
          rclone_info2 = line.replace("- ", "");
        if (counter == 2)
          rclone_info3 = line.replace("- ", "");
        counter++;
      };

      // a portable AppImage's rclone is shown relative to it
      QString rclonePath = GetRclone();
#ifndef Q_OS_WIN
      if (IsPortableMode()) {
        const QString config = qEnvironmentVariable("XDG_CONFIG_HOME");
        rclonePath.replace(config.mid(config.lastIndexOf('/')) + "/..", "");
      }
#endif
      mStatusMessage->setText(rclone_info1 + " in " +
                              QDir::toNativeSeparators(rclonePath) + ", " +
                              rclone_info2 + ", " + rclone_info3);

      rcloneListRemotes();
      updateRcloneStatus();
      // the full version details go into the tooltip, not the status bar
      if (mRcloneStatus && !mStatusMessage->text().isEmpty()) {
        mRcloneStatus->setToolTip(mStatusMessage->text());
        mStatusMessage->clear();
      }
      maybeAutoCheckRclone();
    } else if (!failedToStart) {
      QString why;
      if (getConfigPassword(p, &why)) {
        rcloneGetVersion();
      } else {
        // a cancelled password needs no message; anything else says why
        if (!why.isEmpty()) {
          Theme::warn(this, tr("Rclone Explorer"), tr("rclone could not start."), why);
        }
        mQuitRequested = true; // really quit, also with "Close to the tray" on
        close();
      }
      p->deleteLater();
      return;
    } else if (firstTime) {
      p->deleteLater();
      offerRcloneDownload();
      return;
    } else {
      updateRcloneStatus();
      QMessageBox::information(this, "Error",
                               "Cannot check rclone version!\nPlease "
                               "verify rclone location.");
      ui.preferences->trigger();
    }
    maybeAutoCheckApp();

    p->deleteLater();
  };

  QObject::connect(p, &QProcess::errorOccurred, this,
                   [handle](QProcess::ProcessError e) {
                     if (e == QProcess::FailedToStart) {
                       handle(-1, QProcess::NormalExit, true);
                     }
                   });

  QObject::connect(
      p,
      static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(
          &QProcess::finished),
      this, [handle](int code, QProcess::ExitStatus st) {
        handle(code, st, false);
      });

  UseRclonePassword(p);
  p->start(GetRclone(),
           QStringList() << "version"
                         << "--ask-password=false",
           QIODevice::ReadOnly);
}

void MainWindow::rcloneConfig() {
  // rclone's own questions in a terminal window; the remotes are listed again
  // when it ends
  QStringList args = QStringList() << "config" << GetRcloneConf();
#ifdef Q_OS_MACOS
  if (!MacApp::runInTerminal(QStringList(GetRclone()) + args, this, [this]() { rcloneListRemotes(); })) {
    Theme::warn(this, tr("rclone config"), tr("Could not start rclone config."), QString());
  }
#else
  auto *p = new QProcess(this);
  QPointer<QProcess> proc(p);
  auto done = std::make_shared<bool>(false);
  QObject::connect(p, &QProcess::errorOccurred, this, [this, proc, done](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart && !*done) {
      *done = true;
      Theme::warn(this, tr("rclone config"), tr("Could not start rclone config."),
                  QString());
      if (proc) {
        proc->deleteLater();
      }
    }
  });
  QObject::connect(p, &QProcess::finished, this, [this, proc, done](int code, QProcess::ExitStatus st) {
    if (*done) {
      return;
    }
    *done = true;
    if (st == QProcess::NormalExit && code == 0) {
      rcloneListRemotes();
    }
    if (proc) {
      proc->deleteLater();
    }
  });

#if defined(Q_OS_WIN32)
  p->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
    a->flags |= CREATE_NEW_CONSOLE;
    a->startupInfo->dwFlags &= ~STARTF_USESTDHANDLES;
  });
  p->setProgram(GetRclone());
  p->setArguments(args);
#else
  // The command is passed as separate arguments, never as one shell string,
  // so no path can be read as shell code.
  QString terminal = qEnvironmentVariable("TERMINAL");
  QString runFlag = "-e"; // xterm, konsole, x-terminal-emulator: -e program args...
  if (terminal.isEmpty()) {
    for (const char *t : {"gnome-terminal", "xfce4-terminal", "konsole", "xterm",
                             "x-terminal-emulator"}) {
      terminal = QStandardPaths::findExecutable(t);
      if (!terminal.isEmpty()) {
        break;
      }
    }
  }
  if (terminal.isEmpty()) {
    p->deleteLater();
    Theme::warn(this, tr("No terminal found"), tr("rclone config needs a terminal window."),
                tr("Install a terminal such as xterm, or set the TERMINAL environment "
                   "variable to the one you use."));
    return;
  }
  const QString name = QFileInfo(terminal).fileName();
  if (name == "gnome-terminal") {
    runFlag = "--"; // its -e takes one shell string
  } else if (name == "xfce4-terminal") {
    runFlag = "-x"; // its -e takes one shell string
  }
  p->setProgram(terminal);
  p->setArguments(QStringList() << runFlag << GetRclone() << args);
#endif

  UseRclonePassword(p);
  p->start(QIODevice::NotOpen);
#endif
}

void MainWindow::addRemote() {
  QStringList names;
  for (int i = 0; i < ui.remotes->count(); ++i) {
    names << ui.remotes->item(i)->text();
  }
  auto *d = new AddRemoteDialog(names, this);
  d->setAttribute(Qt::WA_DeleteOnClose);
  QObject::connect(d, &QDialog::finished, this, [this, d](int result) {
    if (result == AddRemoteDialog::UseRcloneConfig) {
      rcloneConfig();
      return;
    }
    if (result == QDialog::Accepted) {
      rcloneListRemotes();
      if (d->openRequested()) {
        openRemote(d->remoteName(), d->remoteType());
      }
    }
  });
  d->open();
}

void MainWindow::signInAgain(const QString &name, const QString &type) {
  auto *d = new AddRemoteDialog(name, type, this);
  d->setAttribute(Qt::WA_DeleteOnClose);
  QObject::connect(d, &QDialog::finished, this, [this, d](int result) {
    if (result == QDialog::Accepted && d->openRequested()) {
      openRemote(d->remoteName(), d->remoteType());
    }
  });
  d->open();
}

void MainWindow::removeRemote(const QString &name) {
  const bool encrypted = remoteType(name) == QLatin1String("crypt");
  if (!Theme::confirm(this, tr("Remove remote"),
                      tr("Remove the remote \u201C%1\u201D?").arg(name),
                      encrypted
                          ? tr("The encrypted files stay on the cloud, but the app forgets their "
                               "password. Without it nobody can open them again, so make sure you "
                               "have it written down. Tasks, mirrors and drives that use this "
                               "remote stop working.")
                          : tr("This only removes it from rclone.conf. The files stored there are "
                               "not touched, and you can add it again later. Tasks, mirrors and "
                               "drives that use it stop working."),
                      tr("Remove"), tr("Cancel"))) {
    return;
  }
  closeRemote(name);
  auto *p = new QProcess(this);
  auto done = std::make_shared<bool>(false);
  auto handle = [this, p, name, done](int code, QProcess::ExitStatus st, bool failedToStart) {
    if (*done) {
      return;
    }
    *done = true;
    if (failedToStart || st != QProcess::NormalExit || code != 0) {
      Theme::warn(this, tr("Remove remote"), tr("rclone couldn't remove \u201C%1\u201D.").arg(name),
                  failedToStart ? tr("rclone could not be started.")
                                : QString::fromUtf8(p->readAllStandardError()).trimmed());
    }
    p->deleteLater();
    rcloneListRemotes();
  };
  QObject::connect(p, &QProcess::errorOccurred, this, [handle](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      handle(-1, QProcess::NormalExit, true);
    }
  });
  QObject::connect(p, &QProcess::finished, this, [handle](int code, QProcess::ExitStatus st) {
    handle(code, st, false);
  });
  UseRclonePassword(p);
  p->start(GetRclone(),
           QStringList() << "config" << "delete" << name << GetRcloneConf()
                         << "--ask-password=false",
           QIODevice::ReadOnly);
}

void MainWindow::addRemoteActions(QMenu *menu, const QString &name, const QString &type) {
  if (RemoteSetup::usesBrowserSignIn(type)) {
    menu->addAction(Theme::icon("refresh"), tr("Sign in again…"), this,
                    [=, this]() { signInAgain(name, type); });
  }
  if (type != QLatin1String("crypt")) {
    QList<Encryption::Link> on;
    for (const Encryption::Link &l : Encryption::links()) {
      if (l.remote == name) {
        on << l;
      }
    }
    for (const Encryption::Link &l : std::as_const(on)) {
      const QString crypt = l.name;
      menu->addAction(Theme::icon("t_lock"), tr("Open encrypted files (%1)").arg(crypt), this,
                      [=, this]() { openRemote(crypt, QStringLiteral("crypt")); });
    }
    menu->addAction(Theme::icon("t_lock"),
                    on.isEmpty() ? tr("Set up encryption…") : tr("Set up another encrypted folder…"),
                    this, [=, this]() { setUpEncryption({name}); });
  }
  menu->addAction(Theme::icon("edit"), tr("Edit in rclone config"), this,
                  &MainWindow::rcloneConfig);
  menu->addAction(Theme::icon("delete"), tr("Remove…"), this,
                  [=, this]() { removeRemote(name); });
}

void MainWindow::setUpEncryption(const QStringList &clouds) {
  QStringList names;
  for (int i = 0; i < ui.remotes->count(); ++i) {
    names << ui.remotes->item(i)->text();
  }
  auto *d = new EncryptionDialog(clouds, names, this);
  d->setAttribute(Qt::WA_DeleteOnClose);
  QObject::connect(d, &QDialog::accepted, this, [this, d]() {
    const QString crypt = d->cryptName();
    if (Theme::confirm(this, tr("Encryption is on"),
                       tr("Files you upload through \u201C%1\u201D are now encrypted.").arg(crypt),
                       tr("When you upload, choose \u201CEncrypted\u201D, or open \u201C%1\u201D "
                          "and work there. Its files look normal in Rclone Explorer and are "
                          "scrambled on the cloud.")
                           .arg(crypt),
                       tr("Open it"), tr("Close"), QMessageBox::Information)) {
      openRemote(crypt, QStringLiteral("crypt"));
    }
  });
  d->open();
}

// The crypt remotes and the folders they encrypt, for "Encrypted" uploads.
// rclone's config dump holds every remote's settings; only each crypt
// remote's target is kept, and nothing of it is logged.
void MainWindow::readEncryptionLinks(bool any) {
  QStringList names;
  for (int i = 0; i < ui.remotes->count(); ++i) {
    names << ui.remotes->item(i)->text();
  }
  Encryption::setRemoteNames(names);
  if (!any) {
    Encryption::setLinks({});
    return;
  }
  auto *p = new QProcess(this);
  auto done = std::make_shared<bool>(false);
  QObject::connect(p, &QProcess::errorOccurred, this, [p, done](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart && !*done) {
      *done = true;
      p->deleteLater();
    }
  });
  QObject::connect(p, &QProcess::finished, this, [p, done](int code, QProcess::ExitStatus st) {
    if (*done) {
      return;
    }
    *done = true;
    if (st == QProcess::NormalExit && code == 0) {
      Encryption::setLinks(Encryption::parseDump(p->readAllStandardOutput()));
    }
    p->deleteLater();
  });
  p->setStandardErrorFile(QProcess::nullDevice());
  UseRclonePassword(p);
  p->start(GetRclone(),
           QStringList() << "config" << "dump" << GetRcloneConf() << "--ask-password=false",
           QIODevice::ReadOnly);
}

void MainWindow::rcloneListRemotes() {
  Theme::clearRemoteIconCache(); // pick up logos added to the folder
  const int gen = ++mListRemotesGen;

  QProcess *p = new QProcess(this);
  auto done = std::make_shared<bool>(false);

  auto handle = [=, this](int code, QProcess::ExitStatus st, bool failedToStart) {
    if (*done) {
      return;
    }
    *done = true;
    if (gen == mListRemotesGen) {
      if (!failedToStart && st == QProcess::NormalExit && code == 0) {
        ui.remotes->clear();
        QString bytes = p->readAllStandardOutput().trimmed();
        QStringList items = bytes.split('\n');
        bool anyCrypt = false;

        for (const QString &line : items) {
          if (line.isEmpty()) {
            continue;
          }

          QStringList parts = line.split(':');
          if (parts.count() != 2) {
            continue;
          }

          QString name = parts[0].trimmed();
          QString type = parts[1].trimmed();
          QString tooltip = type;

          QIcon icon = Theme::remoteIcon(type);

          QListWidgetItem *item = new QListWidgetItem(icon, name);
          item->setData(Qt::UserRole, type);
          anyCrypt = anyCrypt || type == QLatin1String("crypt");
          item->setToolTip(tooltip);
          ui.remotes->addItem(item);
        }
        mPasswordTried = mConfigLocked = false;
        rebuildNavRemotes();
        readEncryptionLinks(anyCrypt);
        mLastListError.clear();
        if (mStatusMessage->property("listError").toBool()) {
          mStatusMessage->clear(); // the earlier problem is gone
          mStatusMessage->setProperty("listError", false);
        }
      } else if (!failedToStart) {
        QString why;
        if (getConfigPassword(p, &why)) {
          rcloneListRemotes();
        } else if (why.isEmpty()) {
          mPasswordTried = false;
          mConfigLocked = true; // cancelled: Home says how to go on
          updateHomeActivity();
        } else {
          // for example a mistake in rclone.conf: the list stays as it was,
          // and the reason is shown once (and in the status bar until fixed)
          static const QRegularExpression stamp(
              QStringLiteral("^\\d{4}/\\d\\d/\\d\\d \\d\\d:\\d\\d:\\d\\d\\s+(CRITICAL|ERROR|NOTICE)?:?\\s*"),
              QRegularExpression::MultilineOption);
          const QString reason = QString(why).remove(stamp).trimmed();
          mStatusMessage->setText(tr("rclone couldn't list your remotes: %1")
                                      .arg(reason.section('\n', 0, 0).left(200)));
          mStatusMessage->setProperty("listError", true);
          if (reason != mLastListError) {
            mLastListError = reason;
            rebuildNavRemotes(); // Home shows what is (not) there
            Theme::warn(this, tr("Your remotes"),
                        tr("rclone couldn't read your remotes, so the list may be out of date."),
                        reason);
          }
        }
      }
    }
    p->deleteLater();
  };

  QObject::connect(p, &QProcess::errorOccurred, this,
                   [handle](QProcess::ProcessError e) {
                     if (e == QProcess::FailedToStart) {
                       handle(-1, QProcess::NormalExit, true);
                     }
                   });

  QObject::connect(
      p,
      static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(
          &QProcess::finished),
      this, [handle](int code, QProcess::ExitStatus st) {
        handle(code, st, false);
      });

  UseRclonePassword(p);
  p->start(GetRclone(),
           QStringList() << "listremotes" << GetRcloneConf() << "--long"
                         << "--ask-password=false",
           QIODevice::ReadOnly);
}

bool MainWindow::getConfigPassword(QProcess *p, QString *why) {
  QString output = QString::fromUtf8(p->readAllStandardError()).trimmed();
  if (output.contains("RCLONE_CONFIG_PASS")) {
    bool ok;
    QString password = QInputDialog::getText(
        this, tr("Rclone Explorer"),
        mPasswordTried ? tr("That password didn't open rclone.conf. Please try again:")
                       : tr("Your rclone.conf is locked. Enter its password:"),
        QLineEdit::Password, QString(), &ok);
    if (ok) {
      SetRclonePassword(password);
      mPasswordTried = true;
      return true;
    }
  } else if (output.contains("unknown command \"listremotes\"")) {
    QMessageBox::critical(this, tr("Rclone Explorer"),
                          "It seems rclone version you are using is too "
                          "old.\nPlease upgrade to the latest version");
    return false;
  } else if (why) {
    *why = output.isEmpty() ? tr("rclone stopped without saying why.") : output.left(2000);
  }
  return false;
}

bool MainWindow::canClose() {
  if (mAppUpdater && mAppUpdater->isInstalling()) {
    // quitting now would leave half the files of each version
    QMessageBox::information(this, tr("Rclone Explorer update"),
                             tr("The update is being installed. This takes a moment."));
    return false;
  }
  const int vaults = openVaultCount();
  // already answered with "Stop and quit": a job that is still stopping is no
  // reason to ask again (macOS asks the window and the app)
  if ((mJobCount == 0 && vaults == 0) || mQuitting) {
    return true;
  }

  bool wasVisible = isVisible();

  showPage(mJobCount == 0 ? EncryptionTab : TransfersPage);
  showNormal();

  bool remembered = false;
  {
    auto settings = GetSettings();
    remembered = !RememberedMounts::load(*settings).isEmpty();
  }
  int vaultUploads = 0;
  for (const VaultWidget *vault : vaultCards()) {
    vaultUploads += vault->uploadsLeft();
  }
  mConfirmingClose = true;
  QString question, details;
  if (mJobCount == 0) {
    question = vaults == 1 ? tr("Lock your vault and quit?")
                           : tr("Lock %1 vaults and quit?").arg(vaults);
    details = tr("Save and close the files you opened from it first.");
  } else {
    question = mJobCount == 1 ? tr("Stop the running job and quit?")
                              : tr("Stop %1 running jobs and quit?").arg(mJobCount);
    details = tr("Transfers, mounts and streams that are still running will be stopped.");
    if (vaults > 0) {
      details += " " + tr("Unlocked vaults are locked.");
    }
    if (remembered) {
      details += "\n\n" + tr("Drives set to mount again come back when Rclone Explorer starts.");
    }
  }
  if (vaultUploads > 0) {
    details += "\n\n" + tr("%n file(s) not uploaded to the vault yet. What is left stays encrypted "
                           "on this computer and is uploaded the next time you unlock it.",
                           nullptr, vaultUploads);
  }
  const bool stop = Theme::confirm(this, tr("Rclone Explorer"), question, details,
                                   mJobCount == 0 ? tr("Lock and quit") : tr("Stop and quit"),
                                   tr("Keep running"));
  mConfirmingClose = false;

  if (!wasVisible) {
    hide();
  }

  if (stop) {
    mQuitting = true; // mounts stopped now are mounted again next time
    // Collected first: stopping a job removes its card from the list, which
    // would make a loop over the list skip the card after it.
    QList<QPointer<QWidget>> cards;
    for (int i = 0; i < ui.jobs->count(); i++) {
      if (QWidget *widget = ui.jobs->itemAt(i)->widget()) {
        cards << widget;
      }
    }
    for (VaultWidget *vault : vaultCards()) {
      cards << vault;
    }
    for (const QPointer<QWidget> &widget : std::as_const(cards)) {
      if (!widget) {
        continue;
      }
      if (auto mount = qobject_cast<MountWidget *>(widget)) {
        mount->cancel(true); // quitting: unmount before the app exits
      } else if (auto vault = qobject_cast<VaultWidget *>(widget)) {
        vault->closeNow();
      } else if (auto transfer = qobject_cast<JobWidget *>(widget)) {
        transfer->cancel();
      } else if (auto stream = qobject_cast<StreamWidget *>(widget)) {
        stream->cancel();
      }
    }
    hide(); // rclone may need a moment to clean up, see ~JobWidget
    return true;
  }

  return false;
}

void MainWindow::closeEvent(QCloseEvent *ev) {
  if (!mQuitRequested && mCloseToTray && isVisible()) {
    mSystemTray.show();
    hide();
    ev->ignore();
    return;
  }

  if (canClose()) {
    QApplication::quit();
  } else {
    mQuitRequested = false;
    ev->ignore();
  }
}

// The tasks or their schedules changed.
void MainWindow::listTasks() {
  // nothing is kept of tasks that were deleted
  QSet<QUuid> known;
  const QList<JobOptions *> tasks = ListOfJobOptions::getInstance()->getTasks();
  for (const JobOptions *jo : tasks) {
    known.insert(jo->uniqueId);
  }
  const QList<QUuid> scheduled = mSchedules.ids();
  for (const QUuid &id : scheduled) {
    if (!known.contains(id)) {
      mSchedules.remove(id);
    }
  }
  mTasks->rebuild();
}

// What a button of the Saved tasks page asks for.
void MainWindow::onTask(TasksPage::Action action, const QUuid &id) {
  const QList<JobOptions *> tasks = ListOfJobOptions::getInstance()->getTasks();
  const auto found = std::find_if(tasks.cbegin(), tasks.cend(),
                                  [&id](const JobOptions *t) { return t->uniqueId == id; });
  if (found == tasks.cend()) {
    return;
  }
  JobOptions *jo = *found;
  switch (action) {
  case TasksPage::Action::Run:
    runTask(jo, false);
    break;
  case TasksPage::Action::DryRun:
    runTask(jo, true);
    break;
  case TasksPage::Action::ShowTransfer:
    showPage(TransfersPage);
    break;
  case TasksPage::Action::Edit:
    editTask(jo);
    break;
  case TasksPage::Action::Schedule: {
    ScheduleDialog dialog(TasksPage::titleOf(jo), mSchedules.value(id), this);
    if (dialog.exec() == QDialog::Accepted) {
      mSchedules.set(id, dialog.schedule());
      listTasks();
    }
    break;
  }
  case TasksPage::Action::Delete:
    if (Theme::confirm(this, tr("Delete task"),
                       tr("Delete the task \u201C%1\u201D?").arg(ForMessage(TasksPage::titleOf(jo))),
                       tr("Its schedule is removed too. Files are not touched."), tr("Delete"),
                       tr("Cancel")) &&
        ListOfJobOptions::getInstance()->Forget(jo)) {
      TaskRuns::remove(id);
      delete jo;
    }
    break;
  }
}

// Shows on the page of a saved task that it runs, and later how that ended.
void MainWindow::followTask(JobWidget *job, const QUuid &id) {
  job->setProperty("task", id); // for Retry
  auto ended = [id, job](bool success) {
    const QList<JobOptions *> tasks = ListOfJobOptions::getInstance()->getTasks();
    if (std::none_of(tasks.cbegin(), tasks.cend(),
                     [&id](const JobOptions *t) { return t->uniqueId == id; })) {
      return; // deleted while it ran
    }
    const QString summary = job->summaryText();
    TaskRuns::save(id, {QDateTime::currentDateTime(),
                        success ? "done" : job->wasCancelled() ? "stopped" : "failed",
                        success ? summary.section(QStringLiteral(" · "), 1) : job->lastError()});
  };
  if (!job->isRunning()) { // Windows says at once that rclone could not start
    ended(false);
    mTasks->rebuild();
    return;
  }
  mTasks->setRunning(id, true);
  QObject::connect(job, &JobWidget::finished, this, [this, id, ended](const QString &, bool success) {
    ended(success);
    mTasks->setRunning(id, false);
  });
}

JobWidget *MainWindow::runTask(JobOptions *jo, bool dryrun) {
  JobOptions copy = *jo;
  copy.dryRun = dryrun;
  QStringList args = copy.getOptions();
  // same wording as transfers started from the browser ("Copy /path")
  const QString mode = jo->operation == JobOptions::Move   ? QString("Move")
                       : jo->operation == JobOptions::Sync ? QString("Sync")
                                                           : QString("Copy");
  JobWidget *job =
      addTransfer((dryrun ? tr("Dry run: %1 %2") : QString("%1 %2")).arg(mode, jo->source),
                  jo->source, jo->dest, args, false);
  if (!dryrun) {
    followTask(job, jo->uniqueId);
  }
  return job;
}

void MainWindow::scheduleTick() {
  if (mSchedules.isEmpty() || mQuitting || mConfirmingClose) {
    return;
  }
  const QDateTime now = QDateTime::currentDateTime();
  const QList<JobOptions *> tasks = ListOfJobOptions::getInstance()->getTasks();
  for (JobOptions *jo : tasks) {
    const QUuid id = jo->uniqueId;
    if (!mSchedules.isDue(id, now)) {
      continue;
    }
    mSchedules.hadItsTurn(id, now);
    if (mScheduledRunning.contains(id)) {
      continue; // the previous run is not finished yet
    }
    if (JobWidget *w = runTask(jo, false)) {
      // On Windows FailedToStart can emit finished synchronously inside runTask().
      if (w->isRunning()) {
        mScheduledRunning.insert(id);
        QObject::connect(w, &JobWidget::finished, this,
                         [this, id]() { mScheduledRunning.remove(id); });
        QObject::connect(w, &QObject::destroyed, this,
                         [this, id]() { mScheduledRunning.remove(id); });
      }
      if (mNotifyFinishedTransfers) {
        mNotifier->notify(tr("Scheduled task started"),
                          jo->description.isEmpty()
                              ? jo->source + QString::fromUtf8(" \u2192 ") + jo->dest
                              : jo->description);
      }
    }
  }
}

void MainWindow::editTask(JobOptions *jo) {
  const bool isDownload = jo->jobType == JobOptions::Download;
  // saves the task itself when its Save button is clicked
  TransferDialog(isDownload, false, isDownload ? jo->source : jo->dest,
                 isDownload ? jo->dest : jo->source, jo->isFolder, this, jo, true)
      .exec();
}

void MainWindow::downloadLink(const QUrl &url, const QString &name, const QString &folder,
                              const QString &where) {
  // a private folder, as the link may hold a key to the file
  auto files = std::make_shared<QTemporaryDir>();
  QFile list(files->filePath("link.csv"));
  if (!files->isValid() || !list.open(QIODevice::WriteOnly) ||
      list.write(LinkDownload::list(url, name)) < 0 || !list.flush()) {
    Theme::warn(this, tr("Download from a link"), tr("The download could not be started."),
                list.errorString());
    return;
  }
  list.close();
  // cards and the history show the website, not the link
  const QString site = url.host();
  JobWidget *job =
      addTransfer(name.isEmpty() ? tr("Download a file from %1").arg(site)
                                 : tr("Download %1 from %2").arg(name, site),
                  site, folder,
                  LinkDownload::args(list.fileName(), folder, !name.isEmpty()) +
                      GetDefaultRcloneOptionsList(),
                  false, files);
  if (!name.isEmpty()) {
    return;
  }
  // the website may not say what the file is called: only then it is asked
  QObject::connect(job, &JobWidget::outputLine, job, [job](const QString &line) {
    if (LinkDownload::hasNoName(line)) {
      job->setProperty("noFileName", true);
    }
  });
  QObject::connect(
      job, &JobWidget::finished, this,
      [this, url, folder, where, job = QPointer<JobWidget>(job)](const QString &, bool success) {
        if (success || !job || !job->property("noFileName").toBool() || job->wasCancelled()) {
          return;
        }
        job->setRetryable(false); // it would fail the same way
        if (mQuitting || !isVisible()) {
          return;
        }
        LinkDialog dialog(where, this);
        dialog.askForName(url);
        if (dialog.exec() == QDialog::Accepted) {
          downloadLink(dialog.url(), dialog.name(), folder, where);
          if (job) {
            job->emitClosedOnce();
          }
        }
      },
      Qt::QueuedConnection);
}

JobWidget *MainWindow::addTransfer(const QString &message,
                                   const QString &source, const QString &dest,
                                   const QStringList &args,
                                   bool applyDefaults, std::shared_ptr<QTemporaryDir> files) {
  QProcess *transfer = new QProcess(this);
  transfer->setProcessChannelMode(QProcess::MergedChannels);

  // the speed limit from Preferences (a task's own --bwlimit wins); the
  // card shows the command that runs
  // Settings › Transfers for commands that do not set these themselves
  // (mirrors, saved tasks, and TransferDialog already choose their own flags)
  const QStringList withDefaults =
      applyDefaults ? RcloneCommands::withTransferDefaults(args, GetTransferDefaults())
                    : args;
  const QStringList runArgs = RcloneCommands::withBandwidth(
      withDefaults,
      GetSettings()->value("Settings/bandwidthLimit").toString());
  auto widget = new JobWidget(transfer, message, runArgs, source, dest);
  widget->setProperty("homeTitle", message); // for the activity bar on Home

  auto line = new QFrame();
  line->setFrameShape(QFrame::HLine);
  line->setFrameShadow(QFrame::Sunken);

  // The computer may not sleep while this transfer runs. Released exactly
  // once, whichever of "finished" and "closed" comes first.
  auto holdsPower = std::make_shared<bool>(mKeepAwake);
  if (*holdsPower) {
    mPower.acquire();
  }
  auto releasePower = [this, holdsPower]() {
    if (*holdsPower) {
      *holdsPower = false;
      mPower.release();
    }
  };
  QObject::connect(widget, &JobWidget::closed, this, releasePower);

  QObject::connect(
      widget, &JobWidget::finished, this,
      [=, this](const QString &info, bool success) {
        releasePower();
        if (success && files) { // from a link: the file appears where it is waited for
          for (int i = 0; i < ui.tabs->count(); ++i) {
            if (auto *w = qobject_cast<RemoteWidget *>(ui.tabs->widget(i))) {
              w->refreshIfShown(dest);
            }
          }
        }
        // a mirror says it once for the whole run (MirrorPage::runFinished)
        const bool ofMirror = widget->property("partOfMirror").toBool();
        if (mPlaySounds && !ofMirror) {
          SoundPlayer::play(success ? SoundPlayer::Finished
                                    : SoundPlayer::Failed);
        }
        if (mNotifyFinishedTransfers && !ofMirror) {
          qApp->alert(this);
          mLastFinished = widget;
          mNotifier->notify(success ? tr("Transfer finished") : tr("Transfer failed"), info,
                            !success);
        }

        widget->setProperty("finishedCard", true);
        // a mirror keeps its own history (Mirror → History)
        if (!ofMirror) {
          TransferHistory::Entry e;
          e.finished = QDateTime::currentDateTime();
          e.title = info;
          e.source = source;
          e.dest = dest;
          e.result = success ? QStringLiteral("done")
                     : widget->wasCancelled() ? QStringLiteral("stopped")
                                              : QStringLiteral("failed");
          e.summary = widget->summaryText();
          TransferHistory::add(e);
          widget->setRetryable(!success && !widget->wasCancelled());
          // Home's Recent activity finds the card by this, for Retry
          widget->setProperty("historyKey",
                              QString::number(e.finished.toSecsSinceEpoch()) + '|' + e.title);
        }
        trimFinishedCards();
        updateHomeActivity();

        if (--mJobCount == 0) {
          setJobsTabText("Jobs");
        } else {
          setJobsTabText(QString("Jobs (%1)").arg(mJobCount));
        }
      });

  // the same command again, in a new card; the failed one goes away
  QObject::connect(widget, &JobWidget::retryRequested, this, [=, this]() {
    const QString vault = widget->property("vault").toString();
    if (!vault.isEmpty()) {
      // locked meanwhile: the files would end up in a plain folder
      const VaultWidget *card = vaultCard(vault);
      if (!card || card->session()->state() != VaultSession::Open ||
          !dest.startsWith(card->session()->openPath())) {
        Theme::warn(this, tr("Retry"), tr("The vault is locked."),
                    tr("Start the upload again from the Upload window: it unlocks the vault first."));
        widget->setRetryable(true);
        return;
      }
    }
    JobWidget *again = addTransfer(message, source, dest, withDefaults, false, files);
    if (!vault.isEmpty()) {
      followVaultJob(again, vault);
    }
    if (const QUuid task = widget->property("task").toUuid(); !task.isNull()) {
      followTask(again, task);
    }
    widget->emitClosedOnce();
  });

  QPointer<QFrame> linePtr(line);
  QObject::connect(widget, &JobWidget::closed, this, [=, this]() {
    if (widget == mLastFinished) {
      mLastFinished = nullptr;
    }
    ui.jobs->removeWidget(widget);
    if (linePtr) {
      ui.jobs->removeWidget(linePtr);
      delete linePtr;
    }
    widget->deleteLater();
    if (ui.jobs->count() == 2) {
      ui.noJobsAvailable->show();
    }
  });

  if (ui.jobs->count() == 2) {
    ui.noJobsAvailable->hide();
  }

  ui.jobs->insertWidget(0, widget);
  ui.jobs->insertWidget(1, line);
  setJobsTabText(QString("Jobs (%1)").arg(++mJobCount));

  UseRclonePassword(transfer);
  transfer->start(GetRclone(), GetRcloneConf() + runArgs, QIODevice::ReadOnly);
  return widget;
}

void MainWindow::bringToFront() {
  // Started in the tray, the window has never been shown. macOS then gives it
  // a size of its own instead of the last one.
  if (!mHiddenGeometry.isEmpty()) {
    const QByteArray geometry = std::exchange(mHiddenGeometry, QByteArray());
    show();
    restoreGeometry(geometry);
  }
  setWindowState((windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);
  show();
  raise();
  activateWindow();
  mSystemTray.setVisible(mAlwaysShowInTray);
}

void MainWindow::startInTray() {
  if (QSystemTrayIcon::isSystemTrayAvailable()) {
    mSystemTray.show(); // the window stays hidden; the icon brings it back
    mHiddenGeometry = saveGeometry();
  } else {
    showMinimized();
  }
}

void MainWindow::remountRemembered() {
  if (mRemountDone) {
    return;
  }
  mRemountDone = true;
  QList<RememberedMounts::Entry> entries;
  {
    auto settings = GetSettings();
    entries = RememberedMounts::load(*settings);
  }
  if (entries.isEmpty()) {
    return;
  }

  auto mountAll = [this, entries]() {
#if defined(Q_OS_WIN)
    if (compareVersion(mRcloneVersion.toStdString(), "1.50") == 2) {
      return; // too old to mount (the app said so when it started)
    }
    if (!WinFspInstalled()) {
      mNotifier->notify(tr("Drives were not mounted"),
                        tr("WinFsp isn't installed, and Windows needs it to mount a drive. "
                           "Install it from %1.").arg(WinFspUrl),
                        true);
      return;
    }
#endif
    for (const RememberedMounts::Entry &e : entries) {
#if defined(Q_OS_WIN)
      if (QDir(e.folder + "/").exists()) {
        continue; // the drive letter is taken (already mounted, or a disk)
      }
#endif
      RcloneCommands::MountOptions o;
      o.cacheMode = e.cacheMode;
      o.readOnly = e.readOnly;
      o.volumeName = e.volumeName;
      o.extra = e.extra;
      startMount(e.remote, e.folder, o, e.driveShared, true);
    }
  };

  // At login the network often comes up a few seconds after the app, and a
  // cloud mount started without it fails. Wait for it, up to a minute, where
  // Qt can tell; otherwise mount at once.
  QNetworkInformation::loadBackendByFeatures(
      QNetworkInformation::Feature::Reachability);
  QNetworkInformation *net = QNetworkInformation::instance();
  if (!net || net->reachability() == QNetworkInformation::Reachability::Online ||
      net->reachability() == QNetworkInformation::Reachability::Unknown) {
    mountAll();
    return;
  }
  auto done = std::make_shared<bool>(false);
  auto go = [done, mountAll]() {
    if (!*done) {
      *done = true;
      mountAll();
    }
  };
  QObject::connect(net, &QNetworkInformation::reachabilityChanged, this,
                   [go](QNetworkInformation::Reachability r) {
                     if (r == QNetworkInformation::Reachability::Online) {
                       go();
                     }
                   });
  QTimer::singleShot(60000, this, go);
}

void MainWindow::addMount(const QString &remote, const QString &folder,
                          const RcloneCommands::MountOptions &options,
                          bool remember) {
  const bool driveShared = GetSettings()->value("Settings/driveShared").toBool();
  {
    auto settings = GetSettings();
    settings->setValue("Home/usedDrive", true); // Home's Get started stops offering it
    if (remember) {
      RememberedMounts::Entry e;
      e.remote = remote;
      e.folder = folder;
      e.cacheMode = options.cacheMode;
      e.readOnly = options.readOnly;
      e.volumeName = options.volumeName;
      e.extra = options.extra;
      e.driveShared = driveShared;
      RememberedMounts::remember(*settings, e);
    } else {
      // mounting it without the tick replaces an earlier remembered mount
      RememberedMounts::forget(*settings, remote, folder);
    }
  }
  startMount(remote, folder, options, driveShared);
}

void MainWindow::startMount(const QString &remote, const QString &folder,
                            const RcloneCommands::MountOptions &options,
                            bool driveShared, bool atStart) {
  QProcess *mount = new QProcess(this);
  mount->setProcessChannelMode(QProcess::MergedChannels);

  auto widget = new MountWidget(mount, remote, folder);
  widget->setProperty("homeTitle", QDir::toNativeSeparators(folder));

  auto line = new QFrame();
  line->setFrameShape(QFrame::HLine);
  line->setFrameShadow(QFrame::Sunken);

  QObject::connect(widget, &MountWidget::finished, this, [=, this]() {
    widget->setProperty("ended", true);
    if (--mJobCount == 0) {
      setJobsTabText("Jobs");
    } else {
      setJobsTabText(QString("Jobs (%1)").arg(mJobCount));
    }
  });

  QObject::connect(widget, &MountWidget::failed, this, [=, this](const QString &output) {
    if (mQuitting) {
      return;
    }
    QString detail = output.trimmed();
#if defined(Q_OS_WIN)
    if (!WinFspInstalled()) {
      detail = tr("WinFsp isn't installed, and Windows needs it to mount a drive. "
                  "Install it from %1, then mount again.").arg(WinFspUrl);
    }
#endif
    if (atStart) {
      // kept: the network or the drive may be back next time
      mNotifier->notify(tr("%1 was not mounted").arg(folder), detail, true);
    } else {
      // mounting it by hand failed: don't try it again at every start
      auto settings = GetSettings();
      RememberedMounts::forget(*settings, remote, folder);
      Theme::warn(this, tr("Mount"), tr("%1 could not be mounted.").arg(folder),
                  ForMessage(detail));
    }
  });

  QPointer<QFrame> linePtr(line);
  QObject::connect(widget, &MountWidget::closed, this, [=, this]() {
    // unmounted or its card closed by the user: not mounted again next time
    // (quitting unmounts too, but those stay remembered)
    if (!mQuitting) {
      auto settings = GetSettings();
      RememberedMounts::forget(*settings, remote, folder);
    }
    ui.jobs->removeWidget(widget);
    if (linePtr) {
      ui.jobs->removeWidget(linePtr);
      delete linePtr;
    }
    widget->deleteLater();
    if (ui.jobs->count() == 2) {
      ui.noJobsAvailable->show();
    }
  });

  if (ui.jobs->count() == 2) {
    ui.noJobsAvailable->hide();
  }

  ui.jobs->insertWidget(0, widget);
  ui.jobs->insertWidget(1, line);
  setJobsTabText(QString("Jobs (%1)").arg(++mJobCount));

  auto settings = GetSettings();

  QStringList args;
#ifdef Q_OS_MACOS
  args << "nfsmount"; // built into rclone and macOS: no macFUSE to install
#else
  args << "mount";
#endif

  UseRclonePassword(mount);

#if defined(Q_OS_WIN32)
  // The remote-control server is how a WinFsp drive is unmounted. Pick a free
  // localhost port and protect it with a random user and password, so other
  // programs on this PC cannot control the mount.
  // The credentials go to rclone in its environment, not on the command line.
  int rcPort = 19000 + (folder.isEmpty() ? 0 : folder[0].toLatin1());
  {
    QTcpServer probe;
    if (probe.listen(QHostAddress::LocalHost, 0)) {
      rcPort = probe.serverPort();
    }
  }
  const QString rcUser = QStringLiteral("rclone-explorer");
  const QString rcPass = QUuid::createUuid().toString(QUuid::WithoutBraces) +
                         QUuid::createUuid().toString(QUuid::WithoutBraces);
  widget->setRemoteControl(rcPort, rcUser, rcPass);
  QProcessEnvironment env = mount->processEnvironment().isEmpty()
                                ? QProcessEnvironment::systemEnvironment()
                                : mount->processEnvironment();
  env.insert("RCLONE_RC_USER", rcUser);
  env.insert("RCLONE_RC_PASS", rcPass);
  mount->setProcessEnvironment(env);
  args << "--rc" << "--rc-addr" << QString("127.0.0.1:%1").arg(rcPort);
#endif

  // for google drive "shared with me" without --read-only writes go created in
  // main google drive it is more logical to mount it as read only so there is
  // no confusion
  if (driveShared) {
    args << "--drive-shared-with-me";
    args << "--read-only";
  };

  args.append(GetRcloneConf());
  RcloneCommands::MountOptions used = options;
#ifdef Q_OS_MACOS
  if (used.cacheMode == "off" && !used.readOnly) {
    used.cacheMode = "writes"; // without a cache this kind of mount cannot be written to
  }
#endif
  args.append(RcloneCommands::mountArgs(
      used, settings->value("Settings/mount").toString()));
  args << remote << folder;

  mount->start(GetRclone(), args, QIODevice::ReadOnly);
}

void MainWindow::addStream(const QString &remote, const QString &stream) {
  auto player = new QProcess(this);
  auto rclone = new QProcess(this);
  rclone->setStandardOutputProcess(player);
  QPointer<QProcess> rclonePtr(rclone);
  auto playerHandled = std::make_shared<bool>(false);

  auto onPlayerDone = [=, this](bool failedToStart) {
    if (*playerHandled) {
      return;
    }
    *playerHandled = true;
    if (rclonePtr && rclonePtr->state() != QProcess::NotRunning) {
      rclonePtr->kill();
    }
    player->deleteLater();
    if (failedToStart) {
      QTimer::singleShot(0, this, [this, stream]() {
        Theme::warn(this, tr("Stream"), tr("The player could not be started."),
                    ForMessage(stream) + "\n\n" +
                        tr("Choose another one in Settings."));
      });
      auto settings = GetSettings();
      settings->remove("Settings/streamConfirmed");
    }
  };
  QObject::connect(player, &QProcess::errorOccurred, this,
                   [onPlayerDone](QProcess::ProcessError e) {
                     if (e == QProcess::FailedToStart) {
                       onPlayerDone(true);
                     }
                   });
  QObject::connect(
      player,
      static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(
          &QProcess::finished),
      this, [onPlayerDone](int, QProcess::ExitStatus) {
        onPlayerDone(false);
      });

  auto widget = new StreamWidget(rclone, player, remote, stream);

  auto line = new QFrame();
  line->setFrameShape(QFrame::HLine);
  line->setFrameShadow(QFrame::Sunken);

  QObject::connect(widget, &StreamWidget::finished, this, [=, this]() {
    if (--mJobCount == 0) {
      setJobsTabText("Jobs");
    } else {
      setJobsTabText(QString("Jobs (%1)").arg(mJobCount));
    }
  });

  QPointer<QFrame> linePtr(line);
  QObject::connect(widget, &StreamWidget::closed, this, [=, this]() {
    ui.jobs->removeWidget(widget);
    if (linePtr) {
      ui.jobs->removeWidget(linePtr);
      delete linePtr;
    }
    widget->deleteLater();
    if (ui.jobs->count() == 2) {
      ui.noJobsAvailable->show();
    }
  });

  if (ui.jobs->count() == 2) {
    ui.noJobsAvailable->hide();
  }

  ui.jobs->insertWidget(0, widget);
  ui.jobs->insertWidget(1, line);
  setJobsTabText(QString("Jobs (%1)").arg(++mJobCount));

  {
    // "stream" is a full command line, e.g. "C:\Program Files\VLC\vlc.exe" -
    QStringList cmd = QProcess::splitCommand(stream);
    const QString program = cmd.isEmpty() ? QString() : cmd.takeFirst();
    player->start(program, cmd, QProcess::ReadOnly);
  }
  if (*playerHandled) {
    // On Windows FailedToStart fires synchronously above; do not start rclone
    // piped to a player scheduled for deletion.
    ui.jobs->removeWidget(widget);
    if (linePtr) {
      ui.jobs->removeWidget(linePtr);
      delete linePtr;
    }
    widget->deleteLater();
    rclone->deleteLater();
    if (--mJobCount == 0) {
      setJobsTabText("Jobs");
    } else {
      setJobsTabText(QString("Jobs (%1)").arg(mJobCount));
    }
    if (ui.jobs->count() == 2) {
      ui.noJobsAvailable->show();
    }
    return;
  }
  UseRclonePassword(rclone);
  rclone->start(GetRclone(),
                GetRcloneConf() + RcloneCommands::cat(remote),
                QIODevice::ReadOnly);
}

// ------------------------------------------------------------------------
// rclone download / update
// ------------------------------------------------------------------------

void MainWindow::setupRcloneUpdater() {
  mUpdater = new RcloneUpdater(this);

  // Status bar, left (before messages): "rclone v1.75.1" or an update link.
  // The app's own version sits under its name at the top of the sidebar.
  mRcloneStatus = new QLabel(this);
  mRcloneStatus->setTextFormat(Qt::RichText);
  mRcloneStatus->setContentsMargins(6, 0, 6, 0);
  ui.statusBar->insertWidget(0, mRcloneStatus);
  updateAppVersionLabel();
  QObject::connect(mRcloneStatus, &QLabel::linkActivated, this,
                   [this](const QString &link) {
                     if (link == "update" && !mLatestRclone.isEmpty()) {
                       installRclone(mLatestRclone);
                     } else if (link == "download") {
                       offerRcloneDownload();
                     }
                   });

  if (IsFlatpak()) {
    updateRcloneStatus();
    return; // Flathub keeps the bundled rclone up to date
  }

  updateRcloneStatus();
}

// --------------------------------------------- Rclone Explorer updates --

void MainWindow::setupAppUpdater() {
  if (!AppUpdater::checksWanted()) {
    return; // a Flatpak is updated by Flathub
  }
  mAppUpdater = new AppUpdater(this);
  mAppUpdater->setMayRestart([this]() { return mJobCount == 0 && openVaultCount() == 0; });
  QObject::connect(mAppVersion, &QLabel::linkActivated, this, [this](const QString &link) {
    if (link == "app-update") {
      offerAppUpdate(true);
    }
  });
}

// Two installed copies, for everyone and for this user: updates up to 6.0.1 left
// them. Asks once which one to keep; whoever wants both keeps them.
void MainWindow::askWhichCopyToKeep() {
  if (AppUpdater::kind() != AppUpdate::Kind::Installer || !isVisible() ||
      QCoreApplication::arguments().contains("--remove-other-copy")) {
    return;
  }
  const QString here = QCoreApplication::applicationDirPath();
  const AppUpdate::Installs all = AppUpdate::installs();
  const AppUpdate::Installed other = AppUpdate::otherCopy(here, all);
  const QString key = QStringLiteral("Settings/keepBothCopies");
  if (other.folder.isEmpty() || all.everyone.uninstaller.isEmpty() ||
      all.mine.uninstaller.isEmpty() || GetSettings()->value(key).toBool()) {
    return;
  }
  const int keep = Theme::choose(
      this, tr("Two copies are installed"), tr("Which copy do you want to keep?"),
      tr("Anyone: version %1 in %2\n\nOnly for me: version %3 in %4\n\nYour settings, tasks, mirrors "
         "and remotes stay. Windows asks for administrator permission to remove the copy for "
         "anyone.")
          .arg(all.everyone.version, QDir::toNativeSeparators(all.everyone.folder),
               all.mine.version, QDir::toNativeSeparators(all.mine.folder)),
      {tr("Keep Anyone"), tr("Keep Only for me"), tr("Keep both")});
  if (keep < 0) {
    return; // closed: asked again at the next start
  }
  if (keep == 2) {
    GetSettings()->setValue(key, true);
    return;
  }
  if ((keep == 0) != (other.folder == all.everyone.folder)) {
    removeOtherCopy(); // this one stays
    return;
  }
  // A program can't remove itself: the copy that stays does it.
  if (AppUpdate::compareVersions(other.version, QStringLiteral("6.0.2")) < 0) {
    Theme::warn(this, tr("Two copies are installed"), tr("Update that copy first."),
                tr("It is version %1. Quit this one, open the other in %2 and choose Help → Check "
                   "for updates. It then asks again.")
                    .arg(other.version, QDir::toNativeSeparators(other.folder)));
    return;
  }
  if (!canClose()) {
    return;
  }
  // it waits until this one has let go of the single-instance lock
  QProcess::startDetached(QDir(other.folder).filePath("Rclone Explorer.exe"),
                          {"--remove-other-copy"}, other.folder);
  mCloseToTray = false;
  qApp->quit();
}

// Runs the other copy's uninstaller, once nothing of that copy is running.
void MainWindow::removeOtherCopy(int tries) {
  const AppUpdate::Installed other =
      AppUpdate::otherCopy(QCoreApplication::applicationDirPath(), AppUpdate::installs());
  if (AppUpdater::kind() != AppUpdate::Kind::Installer || other.uninstaller.isEmpty()) {
    return;
  }
  ui.statusBar->showMessage(tr("Removing the other copy…"), 15000);
  if (AppUpdate::runningFrom(other.folder)) {
    if (tries < 20) { // it, or its rclone, may still be closing
      QTimer::singleShot(500, this, [this, tries]() { removeOtherCopy(tries + 1); });
    } else if (Theme::confirm(this, tr("Two copies are installed"),
                              tr("The other copy is still running."),
                              tr("Quit it first: right-click its icon in the system tray and "
                                 "choose Quit."),
                              tr("Try again"), tr("Not now"))) {
      removeOtherCopy();
    }
    return;
  }

  // its desktop shortcut goes with it: this copy gets one instead
  const QString name = QStringLiteral("/Rclone Explorer.lnk");
  const QString mine = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation) + name;
  const QString everyones = qEnvironmentVariable("PUBLIC") + "/Desktop" + name;
  const QDir folder(other.folder);
  bool shortcut = false;
  for (const QString &link : {mine, everyones}) {
    const QString target = QFileInfo(link).symLinkTarget();
    shortcut |= !target.isEmpty() && QFileInfo(target).dir() == folder;
  }

  // its uninstaller also removes "Start when I log in" when that started it
  const bool atLogin = Autostart::isOn();

  auto *uninstall = new QProcess(this);
  auto ended = [this, uninstall, other, shortcut, mine, everyones, atLogin]() {
    uninstall->deleteLater();
    // the uninstaller's last part may still be at work
    auto *timer = new QTimer(this);
    auto tries = std::make_shared<int>(0);
    QObject::connect(timer, &QTimer::timeout, this, [this, timer, tries, other, shortcut, mine,
                                                     everyones, atLogin]() {
      const bool gone =
          !QFileInfo::exists(QDir(other.folder).filePath("Rclone Explorer.exe"));
      if (!gone && ++*tries < 20) {
        return;
      }
      timer->deleteLater();
      timer->stop();
      if (!gone) {
        Theme::warn(this, tr("Two copies are installed"), tr("The other copy was not removed."),
                    tr("You can do it in Windows Settings → Apps: uninstall Rclone Explorer %1. If it "
                       "asks about your settings, choose No.")
                        .arg(other.version));
        return;
      }
      if (shortcut && !QFileInfo::exists(mine) && !QFileInfo::exists(everyones)) {
        QFile::link(QCoreApplication::applicationFilePath(), mine);
      }
      if (atLogin) {
        Autostart::set(true, this, [](bool, const QString &) {});
      }
      ui.statusBar->showMessage(tr("The other copy was removed."), 8000);
    });
    timer->start(500);
  };
  QObject::connect(uninstall, &QProcess::finished, this, ended);
  QObject::connect(uninstall, &QProcess::errorOccurred, this, [ended](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      ended();
    }
  });
  // silent: every version then keeps the settings, which both copies share
  uninstall->start(other.uninstaller, {"/SILENT", "/SUPPRESSMSGBOXES", "/NORESTART"});
}

void MainWindow::checkAllUpdates() {
  if (mCheckAllStage != 0) {
    return;
  }
  mCheckAllShown = false;
  mCheckAllStage = 1;
  if (mAppUpdater) {
    checkAppUpdate(true);
  } else {
    nextUpdateCheck();
  }
}

void MainWindow::nextUpdateCheck() {
  if (mCheckAllStage == 1) {
    mCheckAllStage = 2;
    checkRcloneUpdate(true);
    return;
  }
  mCheckAllStage = 0;
  if (!mCheckAllShown) {
    QMessageBox::information(
        this, tr("Everything is up to date"),
        mAppUpdater ? tr("You have the latest Rclone Explorer (%1) and rclone (v%2).")
                          .arg(QStringLiteral(RCLONE_BROWSER_VERSION), mRcloneVersion)
                    : tr("You have the latest rclone (v%1).").arg(mRcloneVersion));
  }
}

void MainWindow::updateAppVersionLabel() {
  updateHelpDot();
  if (!mAppVersion) {
    return;
  }
  const QString current = QStringLiteral(RCLONE_BROWSER_VERSION);
  if (!mLatestApp.version.isEmpty() &&
      AppUpdate::compareVersions(mLatestApp.version, current) > 0) {
    mAppVersion->setText(tr("Version %1 · <a href=\"app-update\">update to %2</a>")
                             .arg(current, mLatestApp.version.toHtmlEscaped()));
  } else {
    mAppVersion->setText(tr("Version %1").arg(current));
  }
}

void MainWindow::maybeAutoCheckApp() {
  if (!mAppUpdater || !GetSettings()->value("Settings/checkAppUpdates", true).toBool()) {
    return;
  }
  static bool done = false; // once per start, at most once a day
  if (done) {
    return;
  }
  done = true;
  const QDateTime last = GetSettings()->value("Settings/lastAppUpdateCheckTime").toDateTime();
  if (last.isValid() && last.secsTo(QDateTime::currentDateTimeUtc()) < 20 * 3600) {
    return;
  }
  checkAppUpdate(false);
}

void MainWindow::checkAppUpdate(bool interactive) {
  if (!mAppUpdater || mAppUpdater->isBusy()) {
    if (interactive && mCheckAllStage == 1) {
      nextUpdateCheck();
    }
    return;
  }
  if (interactive) {
    mStatusMessage->setText(tr("Checking for Rclone Explorer updates…"));
  }
  auto *ctx = new QObject(this);
  QObject::connect(mAppUpdater, &AppUpdater::found, ctx,
                   [this, ctx, interactive](const AppUpdate::Release &release) {
                     // at once: offering the update below may start an install,
                     // whose failure must not also reach this check's handlers
                     mAppUpdater->disconnect(ctx);
                     ctx->deleteLater();
                     mStatusMessage->clear();
                     mLatestApp = release;
                     GetSettings()->setValue("Settings/lastAppUpdateCheckTime",
                                             QDateTime::currentDateTimeUtc());
                     updateAppVersionLabel();
                     offerAppUpdate(interactive);
                     if (interactive && mCheckAllStage == 1) {
                       nextUpdateCheck();
                     }
                   });
  QObject::connect(mAppUpdater, &AppUpdater::failed, ctx,
                   [this, ctx, interactive](const QString &error) {
                     mAppUpdater->disconnect(ctx);
                     ctx->deleteLater();
                     mStatusMessage->clear();
                     if (interactive) {
                       mCheckAllShown = true;
                       QMessageBox::warning(this, tr("Update check failed"), error);
                       if (mCheckAllStage == 1) {
                         nextUpdateCheck();
                       }
                     }
                   });
  mAppUpdater->check();
}

void MainWindow::offerAppUpdate(bool interactive) {
  const QString current = QStringLiteral(RCLONE_BROWSER_VERSION);
  if (mLatestApp.version.isEmpty() ||
      AppUpdate::compareVersions(mLatestApp.version, current) <= 0) {
    if (interactive && mCheckAllStage == 0) {
      QMessageBox::information(this, tr("Rclone Explorer is up to date"),
                               tr("You have the latest version (%1).").arg(current));
    }
    return;
  }
  if (interactive) {
    mCheckAllShown = true;
  }
  auto settings = GetSettings();
  if (!interactive &&
      settings->value("Settings/skippedAppVersion").toString() == mLatestApp.version) {
    return; // background checks ask once per version
  }

  QMessageBox box(this);
  box.setIcon(QMessageBox::Information);
  box.setWindowTitle(tr("Rclone Explorer update"));
  box.setTextFormat(Qt::RichText);
  box.setText(tr("<b>Rclone Explorer %1 is available.</b><br>You have %2.")
                  .arg(mLatestApp.version.toHtmlEscaped(), current));
  QString info;
  const bool install = AppUpdater::canInstall();
  const QString command = AppUpdate::updateCommand(AppUpdater::kind());
  if (AppUpdater::kind() == AppUpdate::Kind::PortableZip) {
    info = tr("It is downloaded from GitHub, checked against its published checksum and "
              "installed into this folder; Rclone Explorer then restarts. Your settings, "
              "saved tasks, mirrors, rclone and remotes are kept.");
  } else if (install) {
    info = tr("Its setup is downloaded from GitHub, checked against its published "
              "checksum and run; Rclone Explorer then restarts. Your settings are kept.");
  } else if (AppUpdater::kind() == AppUpdate::Kind::Aur) {
    info = tr("Rclone Explorer was installed from the AUR, so update it there, with yay or the "
              "helper you use. Your settings, tasks and mirrors are kept:"
              "<br><br><code>%1</code>").arg(command);
  } else if (!command.isEmpty()) {
    info = tr("Rclone Explorer was installed with %1, so update it with %1, which keeps "
              "your settings, tasks and mirrors:<br><br><code>%2</code>")
               .arg(AppUpdate::managerName(AppUpdater::kind()), command);
  } else if (AppUpdater::kind() == AppUpdate::Kind::Package) {
    info = tr("Download the .deb or .rpm from the release page and install it over this version. "
              "Your settings, tasks and mirrors are kept.");
  } else if (AppUpdater::kind() == AppUpdate::Kind::MacApp) {
    info = tr("Download the disk image from the release page, quit Rclone Explorer and drag the "
              "new one onto Applications. Your settings, tasks and mirrors are kept. macOS may ask "
              "you to allow it again in System Settings → Privacy & Security.").toHtmlEscaped();
  } else {
    info = tr("Download it from the release page.");
  }
  if (mLatestApp.page.isValid()) {
    info += tr("<br><br><a href=\"%1\">What's new in %2</a>")
                .arg(mLatestApp.page.toString(QUrl::FullyEncoded).toHtmlEscaped(),
                     mLatestApp.version.toHtmlEscaped());
  }
  box.setInformativeText(info);
  auto *go = box.addButton(install              ? tr("Update now")
                           : command.isEmpty() ? tr("Open download page")
                                               : tr("Copy command"),
                           QMessageBox::AcceptRole);
  auto *skip = box.addButton(tr("Skip this version"), QMessageBox::RejectRole);
  box.addButton(tr("Later"), QMessageBox::RejectRole);
  box.setDefaultButton(go);
  box.exec();
  if (box.clickedButton() == skip) {
    settings->setValue("Settings/skippedAppVersion", mLatestApp.version);
  } else if (box.clickedButton() == go) {
    if (install) {
      installAppUpdate();
    } else if (!command.isEmpty()) {
      QGuiApplication::clipboard()->setText(command);
    } else {
      QDesktopServices::openUrl(mLatestApp.page.isValid()
                                    ? mLatestApp.page
                                    : QUrl("https://github.com/Jackpison/RcloneExplorer/releases/latest"));
    }
  }
}

void MainWindow::installAppUpdate() {
  if (mJobCount > 0 || openVaultCount() > 0) {
    QMessageBox::information(
        this, tr("Rclone Explorer update"),
        tr("Rclone Explorer restarts to update. Wait for the running transfers, mounts and "
           "streams to finish, or stop them, and lock your vaults, then update."));
    return;
  }
  auto *dlg = new QProgressDialog(tr("Preparing…"), tr("Cancel"), 0, 0, this);
  dlg->setWindowTitle(tr("Updating Rclone Explorer"));
  dlg->setWindowModality(Qt::WindowModal);
  dlg->setMinimumDuration(0);
  dlg->setAutoClose(false);
  dlg->setAutoReset(false);
  auto *ctx = new QObject(dlg);
  QObject::connect(mAppUpdater, &AppUpdater::status, ctx,
                   [dlg](const QString &text) { dlg->setLabelText(text); });
  QObject::connect(mAppUpdater, &AppUpdater::progress, ctx, [dlg](qint64 got, qint64 total) {
    dlg->setMaximum(total > 0 ? 1000 : 0);
    if (total > 0) {
      dlg->setValue(int(got * 1000 / total));
    }
  }, Qt::QueuedConnection);
  QObject::connect(dlg, &QProgressDialog::canceled, mAppUpdater, &AppUpdater::cancel);
  QObject::connect(mAppUpdater, &AppUpdater::cancellable, ctx, [dlg](bool can) {
    if (!can) {
      dlg->setCancelButton(nullptr); // swapping files: it finishes or is put back
    }
  });
  QObject::connect(mAppUpdater, &AppUpdater::failed, ctx, [this, dlg, ctx](const QString &error) {
    mAppUpdater->disconnect(ctx);
    dlg->hide();
    dlg->deleteLater();
    QMessageBox::warning(this, tr("Update failed"), error);
  });
  QObject::connect(mAppUpdater, &AppUpdater::readyToRestart, ctx, [this, dlg, ctx]() {
    mAppUpdater->disconnect(ctx);
    dlg->hide();
    dlg->deleteLater();
    const bool portable = AppUpdater::kind() == AppUpdate::Kind::PortableZip;
    // Asks first if a job has started since (and stops it if you agree).
    // The portable files are already in place: kept running, the new
    // version simply starts next time.
    if (portable && !canClose()) {
      mStatusMessage->setText(tr("Rclone Explorer %1 is installed and starts the next time you "
                                 "open the app.")
                                  .arg(mLatestApp.version));
      return;
    }
    if (portable) {
      // the new exe waits until this one has let go of the single-instance lock
      QProcess::startDetached(QCoreApplication::applicationFilePath(), {"--after-update"},
                              QCoreApplication::applicationDirPath());
    }
    mCloseToTray = false;
    qApp->quit();
  });
  dlg->show();
  mAppUpdater->install(mLatestApp);
}

bool MainWindow::rcloneUpdateReady() const {
  return !IsFlatpak() && !mRcloneVersion.isEmpty() && !mLatestRclone.isEmpty() &&
         RcloneUpdater::compareVersions(mLatestRclone, mRcloneVersion) > 0;
}

void MainWindow::updateHelpDot() {
  if (!mHelpItem) {
    return;
  }
  const bool app = !mLatestApp.version.isEmpty() &&
                   AppUpdate::compareVersions(mLatestApp.version, RCLONE_BROWSER_VERSION) > 0;
  const bool on = app || rcloneUpdateReady();
  mHelpItem->setData(Qt::UserRole + 6, on); // DotRole
  mHelpItem->setToolTip(on ? tr("An update is ready") : QString());
}

void MainWindow::updateRcloneStatus() {
  updateHelpDot();
  if (!mRcloneStatus) {
    return;
  }
  if (mRcloneVersion.isEmpty()) {
    // a slow first start can take seconds: say nothing until it is known
    mRcloneStatus->setText(
        mLookingForRclone ? QString()
                          : tr("rclone not found — <a href=\"download\">download</a>"));
    mRcloneStatus->setToolTip(QString());
    return;
  }
  const bool newer =
      !mLatestRclone.isEmpty() &&
      RcloneUpdater::compareVersions(mLatestRclone, mRcloneVersion) > 0;
  if (newer) {
    mRcloneStatus->setText(tr("rclone v%1 — <a href=\"update\">update to %2</a>")
                               .arg(mRcloneVersion.toHtmlEscaped(),
                                    mLatestRclone.toHtmlEscaped()));
  } else {
    mRcloneStatus->setText(tr("rclone v%1").arg(mRcloneVersion.toHtmlEscaped()));
  }
  mRcloneStatus->setToolTip(QDir::toNativeSeparators(GetRclone()));
}

void MainWindow::maybeAutoCheckRclone() {
  if (IsFlatpak()) {
    return;
  }
  auto settings = GetSettings();
  if (!settings->value("Settings/checkRcloneUpdates", true).toBool()) {
    return;
  }
  const QDateTime last =
      settings->value("Settings/lastRcloneUpdateCheckTime").toDateTime();
  if (last.isValid() && last.secsTo(QDateTime::currentDateTimeUtc()) < 20 * 3600) {
    // Still show the cached result from the last check.
    mLatestRclone = settings->value("Settings/latestRcloneVersion").toString();
    updateRcloneStatus();
    return;
  }
  checkRcloneUpdate(false);
}

void MainWindow::checkRcloneUpdate(bool interactive) {
  if (mUpdater->isBusy()) {
    if (interactive && mCheckAllStage == 2) {
      nextUpdateCheck();
    }
    return;
  }
  if (interactive) {
    mStatusMessage->setText(tr("Checking for rclone updates…"));
  }

  // One-shot connections for this check only.
  auto *ctx = new QObject(this);
  QObject::connect(
      mUpdater, &RcloneUpdater::latestVersionFound, ctx,
      [this, ctx, interactive](const QString &latest) {
        mUpdater->disconnect(ctx); // at once: a dialog below must not let a later
                                   // failure reach these handlers too
        ctx->deleteLater();
        mStatusMessage->clear();
        mLatestRclone = latest;
        auto settings = GetSettings();
        settings->setValue("Settings/lastRcloneUpdateCheckTime",
                           QDateTime::currentDateTimeUtc());
        settings->setValue("Settings/latestRcloneVersion", latest);
        updateRcloneStatus();

        const bool newer =
            RcloneUpdater::compareVersions(latest, mRcloneVersion) > 0;
        if (!newer) {
          if (interactive && mCheckAllStage == 0) {
            QMessageBox::information(
                this, tr("rclone is up to date"),
                tr("You have the latest rclone (v%1).").arg(mRcloneVersion));
          }
          if (interactive && mCheckAllStage == 2) {
            nextUpdateCheck();
          }
          return;
        }
        // Background checks only nag once per version.
        if (!interactive &&
            settings->value("Settings/skippedRcloneVersion").toString() ==
                latest) {
          return;
        }

        QMessageBox box(this);
        box.setIcon(QMessageBox::Information);
        box.setWindowTitle(tr("rclone update available"));
        box.setText(tr("<b>rclone %1 is available.</b><br>You have v%2.")
                        .arg(latest.toHtmlEscaped(), mRcloneVersion.toHtmlEscaped()));
        QString info = tr("It will be downloaded from rclone.org, its "
                          "checksum verified, and installed to:<br>%1")
                           .arg(QDir::toNativeSeparators(
                               RcloneUpdater::managedPath()).toHtmlEscaped());
        if (QDir::cleanPath(GetRclone()) !=
            QDir::cleanPath(RcloneUpdater::managedPath())) {
          const bool bundled = !RcloneUpdater::bundledPath().isEmpty() &&
                               GetRclone() == RcloneUpdater::bundledPath();
          info += bundled
                      ? tr("<br><br>Rclone Explorer will use this copy instead of the "
                           "rclone included in the app. Your remotes and settings "
                           "are not affected.")
                      : tr("<br><br>Rclone Explorer will switch from your current "
                           "rclone (%1) to this copy. Your remotes and settings are "
                           "not affected.")
                            .arg(QDir::toNativeSeparators(GetRclone()).toHtmlEscaped());
        }
        info += tr("<br><br><a href=\"https://rclone.org/changelog/\">What's "
                   "new in rclone</a>");
        box.setInformativeText(info);
        box.setTextFormat(Qt::RichText);
        auto *update = box.addButton(tr("Update now"), QMessageBox::AcceptRole);
        auto *skip = box.addButton(tr("Skip this version"), QMessageBox::RejectRole);
        box.addButton(tr("Later"), QMessageBox::RejectRole);
        box.setDefaultButton(update);
        if (interactive) {
          mCheckAllShown = true;
        }
        box.exec();
        if (interactive && mCheckAllStage == 2) {
          nextUpdateCheck(); // before installing: that may take a while
        }
        if (box.clickedButton() == update) {
          installRclone(latest);
        } else if (box.clickedButton() == skip) {
          settings->setValue("Settings/skippedRcloneVersion", latest);
        }
      });
  QObject::connect(mUpdater, &RcloneUpdater::failed, ctx,
                   [this, ctx, interactive](const QString &error) {
                     mUpdater->disconnect(ctx); // at once: a dialog below must not let a later
                                                // failure reach these handlers too
                     ctx->deleteLater();
                     mStatusMessage->clear();
                     if (interactive) {
                       mCheckAllShown = true;
                       QMessageBox::warning(this, tr("Update check failed"),
                                            error);
                       if (mCheckAllStage == 2) {
                         nextUpdateCheck();
                       }
                     }
                   });
  mUpdater->checkLatest();
}

void MainWindow::offerRcloneDownload() {
  mLookingForRclone = false;
  updateRcloneStatus();
  QMessageBox box(this);
  box.setIcon(QMessageBox::Question);
  box.setWindowTitle(tr("rclone not found"));
  box.setTextFormat(Qt::RichText);
  box.setText(tr("<b>Rclone Explorer needs rclone to work.</b>"));
  box.setInformativeText(
      IsPortableMode()
          ? tr("It can download the latest official rclone into the "
               "<i>rclone</i> folder next to Rclone Explorer, so the whole "
               "folder stays portable.")
          : tr("It can download the latest official rclone for you, or you "
               "can point it at an rclone.exe you already have."));
  auto *download = box.addButton(tr("Download rclone"), QMessageBox::AcceptRole);
  auto *locate = box.addButton(tr("Locate rclone…"), QMessageBox::ActionRole);
  box.addButton(QMessageBox::Cancel);
  box.setDefaultButton(download);
  box.exec();

  if (box.clickedButton() == locate) {
    emit ui.preferences->trigger();
    return;
  }
  if (box.clickedButton() != download) {
    updateRcloneStatus();
    return;
  }

  // Find the latest version, then install it.
  if (mUpdater->isBusy()) {
    return;
  }
  auto *ctx = new QObject(this);
  mStatusMessage->setText(tr("Looking up the latest rclone…"));
  QObject::connect(mUpdater, &RcloneUpdater::latestVersionFound, ctx,
                   [this, ctx](const QString &latest) {
                     mUpdater->disconnect(ctx); // at once: a dialog below must not let a later
                                                // failure reach these handlers too
                     ctx->deleteLater();
                     mStatusMessage->clear();
                     mLatestRclone = latest;
                     installRclone(latest);
                   });
  QObject::connect(mUpdater, &RcloneUpdater::failed, ctx,
                   [this, ctx](const QString &error) {
                     mUpdater->disconnect(ctx); // at once: a dialog below must not let a later
                                                // failure reach these handlers too
                     ctx->deleteLater();
                     mStatusMessage->clear();
                     QMessageBox::warning(this, tr("Download failed"), error);
                     updateRcloneStatus();
                   });
  mUpdater->checkLatest();
}

void MainWindow::installRclone(const QString &version) {
  if (mUpdater->isBusy()) {
    return;
  }

  auto *dlg = new QProgressDialog(this);
  dlg->setWindowTitle(tr("Installing rclone %1").arg(version));
  dlg->setLabelText(tr("Starting…"));
  dlg->setMinimumWidth(420);
  dlg->setMinimumDuration(0);
  dlg->setRange(0, 0);
  dlg->setAutoClose(false);
  dlg->setAutoReset(false);
  dlg->setWindowModality(Qt::WindowModal);
  dlg->show();

  auto *ctx = new QObject(dlg);
  QObject::connect(dlg, &QProgressDialog::canceled, mUpdater,
                   &RcloneUpdater::cancel);
  QObject::connect(mUpdater, &RcloneUpdater::status, ctx,
                   [dlg](const QString &msg) { dlg->setLabelText(msg); });
  QObject::connect(mUpdater, &RcloneUpdater::progress, ctx,
                   [dlg](qint64 got, qint64 total) {
                     if (total > 0) {
                       dlg->setRange(0, 1000);
                       dlg->setValue(int(got * 1000 / total));
                     }
                   }, Qt::QueuedConnection);
  QObject::connect(
      mUpdater, &RcloneUpdater::installed, ctx,
      [this, dlg, ctx](const QString &v, const QString &) {
        mUpdater->disconnect(ctx);
        dlg->hide();
        dlg->deleteLater();
        const QString setting = RcloneUpdater::managedSettingValue();
        GetSettings()->setValue("Settings/rclone", setting);
        SetRclone(setting);
        mLatestRclone = v;
        mStatusMessage->setText(
            tr("rclone %1 installed. Running jobs keep their current "
               "version until they finish.").arg(v));
        mFirstTime = true;
        rcloneGetVersion(); // refreshes version, status bar and remotes
      });
  QObject::connect(mUpdater, &RcloneUpdater::failed, ctx,
                   [this, dlg, ctx](const QString &error) {
                     mUpdater->disconnect(ctx);
                     dlg->hide();
                     dlg->deleteLater();
                     QMessageBox::warning(this, tr("rclone update failed"),
                                          error);
                     updateRcloneStatus();
                   });

  mUpdater->install(version);
}

// ------------------------------------------- another copy's tasks and mirrors

void MainWindow::importFromFolder(QWidget *parent) {
  QDir start(QCoreApplication::applicationDirPath());
  start.cdUp();
  const QString picked = QFileDialog::getExistingDirectory(
      parent, tr("Choose the folder of the other copy"), start.absolutePath());
  if (!picked.isEmpty()) {
    importData(DataStore::resolve(picked), parent, false);
  }
}

void MainWindow::importData(const QString &dir, QWidget *parent, bool offered) {
  const QString shown = QDir::toNativeSeparators(dir);
  if (DataStore::sameFolder(dir, DataStore::folder())) {
    if (!offered) {
      QMessageBox::information(parent, tr("Import"),
                               tr("This is the folder this copy already uses."));
    }
    return;
  }
  // read and check everything first; nothing is changed before the question
  QList<JobOptions *> tasks;
  ListOfJobOptions::readFile(ListOfJobOptions::fileIn(dir), &tasks); // damaged: what is readable
  const QList<Mirror::Plan> plans = MirrorStore::loadPlansFrom(dir);
  QSet<QUuid> known;
  for (const JobOptions *t : ListOfJobOptions::getInstance()->getTasks()) {
    known.insert(t->uniqueId);
  }
  QList<QUuid> newTasks, newPlans;
  for (const JobOptions *t : std::as_const(tasks)) {
    if (!t->uniqueId.isNull() && !known.contains(t->uniqueId) && !newTasks.contains(t->uniqueId)) {
      newTasks << t->uniqueId;
    }
  }
  for (const Mirror::Plan &p : plans) {
    if (!p.id.isNull() && !(mMirror && mMirror->hasPlan(p.id)) && !newPlans.contains(p.id)) {
      newPlans << p.id;
    }
  }
  if (newTasks.isEmpty() && newPlans.isEmpty()) {
    qDeleteAll(tasks);
    if (!offered) {
      if (tasks.isEmpty() && plans.isEmpty()) {
        Theme::warn(parent, tr("Nothing to import"),
                    tr("No saved tasks or mirrors were found in this folder:"), shown);
      } else {
        QMessageBox::information(parent, tr("Import"),
                                 tr("Everything in that folder is already here."));
      }
    }
    return;
  }

  // their schedules, from that copy's settings
  QHash<QUuid, Schedule> taskSchedules, mirrorSchedules;
  if (auto other = DataStore::settingsOf(dir)) {
    for (const QUuid &id : std::as_const(newTasks)) {
      const Schedule s = Schedule::parse(
          other->value("Schedules/" + id.toString(QUuid::WithoutBraces)).toString());
      if (s.enabled()) {
        taskSchedules.insert(id, s);
      }
    }
    for (const QUuid &id : std::as_const(newPlans)) {
      const Schedule s = Schedule::parse(
          other->value("MirrorSchedules/" + id.toString(QUuid::WithoutBraces)).toString());
      if (s.enabled()) {
        mirrorSchedules.insert(id, s);
      }
    }
  }

  QStringList what;
  if (!newTasks.isEmpty()) {
    what << MirrorUtil::plural(newTasks.size(), tr("%1 saved task"), tr("%1 saved tasks"));
  }
  if (!newPlans.isEmpty()) {
    what << MirrorUtil::plural(newPlans.size(), tr("%1 mirror"), tr("%1 mirrors"));
  }
  const QString found = what.join(tr(" and "));
  const int scheduled = int(taskSchedules.size() + mirrorSchedules.size());
  QString detail =
      offered ? tr("This copy has none yet. Another copy of Rclone Explorer has %1 in:\n%2")
                    .arg(found, shown)
              : tr("Found %1 in:\n%2").arg(found, shown);
  detail += "\n\n" + tr("They are copied here; the other copy keeps its own.");
  if (scheduled > 0) {
    detail += " " + MirrorUtil::plural(scheduled, tr("%1 schedule comes along and runs from this copy."),
                                       tr("%1 schedules come along and run from this copy."));
  }
  if (!Theme::confirm(parent, tr("Import"),
                      offered ? tr("Bring over your saved tasks and mirrors?")
                              : tr("Import %1?").arg(found),
                      detail, offered ? tr("Bring them over") : tr("Import"),
                      offered ? tr("Not now") : tr("Cancel"))) {
    qDeleteAll(tasks);
    return;
  }

  const int addedTasks = ListOfJobOptions::getInstance()->importTasks(tasks); // owns them now
  for (auto it = taskSchedules.cbegin(); it != taskSchedules.cend(); ++it) {
    mSchedules.set(it.key(), it.value());
  }
  const int addedPlans = mMirror ? mMirror->importPlans(plans, mirrorSchedules) : 0;
  MirrorStore::importHistory(dir);
  listTasks();

  QStringList done;
  if (addedTasks > 0) {
    done << MirrorUtil::plural(addedTasks, tr("%1 saved task"), tr("%1 saved tasks"));
  }
  if (addedPlans > 0) {
    done << MirrorUtil::plural(addedPlans, tr("%1 mirror"), tr("%1 mirrors"));
  }
  QMessageBox::information(parent, tr("Import"),
                           tr("Brought over %1.").arg(done.join(tr(" and "))));
}

void MainWindow::offerImport() {
  if (GetSettings()->value("Settings/importOffered", false).toBool() ||
      DataStore::hasData(DataStore::folder())) {
    return;
  }
  if (!isVisible()) { // started in the tray: ask once the window is shown
    QTimer::singleShot(5000, this, &MainWindow::offerImport);
    return;
  }
  // looking at the other folders can be slow (a network drive): not on this thread
  const DataStore::SearchContext ctx = DataStore::captureSearchContext();
  auto result = std::make_shared<QStringList>();
  QThread *thread = QThread::create([ctx, result] { *result = DataStore::otherCopies(ctx); });
  mImportThread = thread;
  QObject::connect(thread, &QThread::finished, thread, &QObject::deleteLater);
  QObject::connect(thread, &QThread::finished, this, [this, result] {
    if (result->isEmpty() || DataStore::hasData(DataStore::folder()) ||
        QApplication::activeModalWidget()) {
      return; // asked again next start
    }
    GetSettings()->setValue("Settings/importOffered", true); // asked once
    importData(result->first(), this, true);
  });
  thread->start();
}

void MainWindow::trimFinishedCards() {
  constexpr int kKeep = 30;
  int seen = 0;
  // cards are added at the top: the oldest are at the bottom
  for (int i = 0; i < ui.jobs->count(); ++i) {
    auto *card = qobject_cast<JobWidget *>(ui.jobs->itemAt(i)->widget());
    if (card && card->property("finishedCard").toBool() && ++seen > kKeep &&
        !card->property("trimming").toBool()) {
      card->setProperty("trimming", true);
      // after the current signal: the card may still be finishing
      QMetaObject::invokeMethod(card, &JobWidget::emitClosedOnce, Qt::QueuedConnection);
    }
  }
}
