#include "preferences_dialog.h"
#include "autostart.h"
#include "data_store.h"
#include "elided_label.h"
#include "rclone_commands.h"
#include "theme.h"
#include "utils.h"

PreferencesDialog::PreferencesDialog(QWidget *parent) : QDialog(parent) {
  ui.setupUi(this);

  {
    // Where this copy keeps saved tasks and mirrors (see data_store.h)
    auto *box = new QGroupBox(tr("Saved tasks and mirrors"));
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(12, 12, 12, 12);
    auto *where = new QLabel(IsPortableMode()
                                 ? tr("This portable copy keeps them in its own folder:")
                                 : tr("Kept in:"));
    where->setWordWrap(true);
    v->addWidget(where);
    auto *row = new QHBoxLayout();
    const QString dir = QDir::toNativeSeparators(DataStore::folder());
    auto *path = new ElidedLabel(dir);
    path->setAutoToolTip(true);
    path->setTextFormat(Qt::PlainText);
    path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    row->addWidget(path, 1);
    auto *open = new QPushButton(tr("Open"));
    QObject::connect(open, &QPushButton::clicked, this, [] {
      QDesktopServices::openUrl(QUrl::fromLocalFile(DataStore::folder()));
    });
    open->setAutoDefault(false);
    row->addWidget(open);
    auto *import = new QPushButton(tr("Import from another copy\u2026"));
    import->setToolTip(tr("Bring over the saved tasks and mirrors of another copy of "
                          "Rclone Explorer, such as an older portable folder"));
    QObject::connect(import, &QPushButton::clicked, this,
                     &PreferencesDialog::importRequested);
    import->setAutoDefault(false);
    row->addWidget(import);
    v->addLayout(row);
    auto *note = new QLabel(
        tr("A new portable folder starts empty. Import brings them over from another "
           "copy, such as an older portable folder, with their schedules. That copy "
           "keeps its own."));
    note->setWordWrap(true);
    note->setProperty("secondary", true);
    v->addSpacing(6);
    v->addWidget(note);
    auto *page = new QWidget();
    auto *pv = new QVBoxLayout(page);
    pv->addWidget(box);
    pv->addStretch(1);
    ui.tabWidget->insertTab(1, page, tr("Tasks && mirrors"));
  }

  QObject::connect(ui.rcloneBrowse, &QPushButton::clicked, this, [=, this]() {
    QString rclone = QFileDialog::getOpenFileName(
        this, "Select rclone executable", ui.rclone->text());
    if (rclone.isEmpty()) {
      return;
    }

    if (!QFileInfo(rclone).isExecutable()) {
      Theme::warn(this, tr("Preferences"), tr("This rclone cannot be run."),
                  ForMessage(QDir::toNativeSeparators(rclone)));
      return;
    }

    if (QFileInfo(rclone) == QFileInfo(qApp->applicationFilePath())) {
      QMessageBox::critical(this, "Error",
                            "You selected the Rclone Explorer executable!\nPlease "
                            "select rclone executable instead.");
      return;
    }

    ui.rclone->setText(rclone);
  });

  QObject::connect(ui.rcloneConfBrowse, &QPushButton::clicked, this, [=, this]() {
    QString rcloneConf = QFileDialog::getOpenFileName(
        this, "Select .rclone.conf location", ui.rcloneConf->text());
    if (rcloneConf.isEmpty()) {
      return;
    }

    ui.rcloneConf->setText(rcloneConf);
  });

  QObject::connect(
      ui.defaultDownloadDirBrowse, &QPushButton::clicked, this, [=, this]() {
        QString defaultDownloadDir = QFileDialog::getExistingDirectory(
            this, "Select default download directory",
            ui.defaultDownloadDir->text());

        if (defaultDownloadDir.isEmpty()) {
          return;
        }

        ui.defaultDownloadDir->setText(defaultDownloadDir);
      });

  QObject::connect(
      ui.defaultUploadDirBrowse, &QPushButton::clicked, this, [=, this]() {
        QString defaultUploadDir = QFileDialog::getExistingDirectory(
            this, "Select default upload directory",
            ui.defaultUploadDir->text());

        if (defaultUploadDir.isEmpty()) {
          return;
        }

        ui.defaultUploadDir->setText(defaultUploadDir);
      });

  auto settings = GetSettings();
  ui.rclone->setText(
      QDir::toNativeSeparators(settings->value("Settings/rclone").toString()));
  ui.rcloneConf->setText(QDir::toNativeSeparators(
      settings->value("Settings/rcloneConf").toString()));
  ui.stream->setText(settings->value("Settings/stream").toString());

#if defined(Q_OS_OPENBSD) || defined(Q_OS_NETBSD)
  ui.mount->setText(
      settings
          ->value("Settings/mount",
                  "* mount is not supported by rclone on this system *")
          .toString());
  ui.mount->setDisabled(true);
#else
  ui.mount->setText(
      settings->value("Settings/mount", "--vfs-cache-mode writes").toString());
#endif

  ui.defaultDownloadDir->setText(QDir::toNativeSeparators(
      settings->value("Settings/defaultDownloadDir").toString()));
  ui.defaultUploadDir->setText(QDir::toNativeSeparators(
      settings->value("Settings/defaultUploadDir").toString()));
  ui.defaultDownloadOptions->setText(
      settings->value("Settings/defaultDownloadOptions").toString());
  ui.defaultUploadOptions->setText(
      settings->value("Settings/defaultUploadOptions").toString());
  ui.defaultRcloneOptions->setText(
      settings->value("Settings/defaultRcloneOptions").toString());

  ui.checkAppUpdates->setChecked(
      settings->value("Settings/checkAppUpdates", true).toBool());
  ui.checkRcloneUpdates->setChecked(
      settings->value("Settings/checkRcloneUpdates", true).toBool());
  ui.checkRcloneUpdates->setText(
      tr("Check for rclone updates daily and offer to install them"));
  ui.checkAppUpdates->setText(
      tr("Check for Rclone Explorer updates daily and offer to install them"));
  ui.checkAppUpdates->setToolTip(QString());
  ui.checkRcloneUpdates->setToolTip(QString());
  if (IsFlatpak()) { // Flathub updates both
    ui.checkAppUpdates->hide();
    ui.checkRcloneUpdates->hide();
  }
  // remote icons have a fixed size in the redesigned interface
  ui.groupBox_5->hide();

  // Speed limit for every transfer (rclone's --bwlimit): a row of the form
  // above, so the dialog stays short enough for small screens
  {
    const int row = ui.gridLayout_3->rowCount();
    auto *label = new QLabel(tr("Speed limit:"));
    mBandwidth = new QLineEdit;
    mBandwidth->setPlaceholderText(tr("No limit"));
    mBandwidth->setClearButtonEnabled(true);
    mBandwidth->setText(settings->value("Settings/bandwidthLimit").toString());
    label->setBuddy(mBandwidth);
    ui.gridLayout_3->addWidget(label, row, 0);
    ui.gridLayout_3->addWidget(mBandwidth, row, 1);
    auto *hint = new QLabel(
        tr("For every transfer, e.g. 10M (10 MiB/s) or 512k. Changes during the day "
           "with a timetable: 08:00,2M 19:00,off. Saved tasks with their own limit "
           "keep it."));
    hint->setWordWrap(true);
    hint->setProperty("secondary", true);
    ui.gridLayout_3->addWidget(hint, row + 1, 1, 1, 2);
    auto *error = new QLabel(tr("rclone does not understand this limit. Use a number "
                                "with K, M or G, \"off\", or a timetable."));
    error->setWordWrap(true);
    Theme::setStatus(error, "error");
    error->hide();
    ui.gridLayout_3->addWidget(error, row + 2, 1, 1, 2);
    auto check = [this, error]() {
      const bool ok = RcloneCommands::validBandwidth(mBandwidth->text());
      error->setVisible(!ok);
      ui.buttonBox->button(QDialogButtonBox::Ok)->setEnabled(ok);
    };
    QObject::connect(mBandwidth, &QLineEdit::textChanged, this, check);
    check();
  }

  ui.playSounds->setChecked(settings->value("Settings/playSounds", true).toBool());
  ui.keepAwake->setChecked(settings->value("Settings/keepAwake", true).toBool());

  if (QSystemTrayIcon::isSystemTrayAvailable()) {
    ui.alwaysShowInTray->setChecked(
        settings->value("Settings/alwaysShowInTray", false).toBool());
    ui.closeToTray->setChecked(
        settings->value("Settings/closeToTray", false).toBool());
  } else {
    ui.alwaysShowInTray->setChecked(false);
    ui.alwaysShowInTray->setDisabled(true);
    ui.closeToTray->setChecked(false);
    ui.closeToTray->setDisabled(true);
  }
  ui.startAtLogin->setChecked(Autostart::isOn());
  ui.startAtLogin->setVisible(Autostart::available());
  // not tied to the tray: on Linux the desktop shows them without one
  ui.notifyFinishedTransfers->setChecked(
      settings->value("Settings/notifyFinishedTransfers", true).toBool());

  ui.showFolderIcons->setChecked(
      settings->value("Settings/showFolderIcons", true).toBool());
  ui.showFileIcons->setChecked(
      settings->value("Settings/showFileIcons", true).toBool());
  ui.rowColors->setChecked(
      settings->value("Settings/rowColors", true).toBool());
  ui.showHidden->setChecked(
      settings->value("Settings/showHidden", true).toBool());
  for (auto mode : {Theme::System, Theme::Light, Theme::Dark}) {
    ui.theme->addItem(Theme::displayName(mode), int(mode));
  }
  ui.theme->setCurrentIndex(ui.theme->findData(int(Theme::load())));


  if ((settings->value("Settings/iconSize").toString()) == "small") {
    ui.cb_small->setChecked(true);
  } else {
    if (settings->value("Settings/iconSize").toString() == "large") {
      ui.cb_large->setChecked(true);
    } else {
      ui.cb_medium->setChecked(true);
    }
  }

  ui.info_2->setText(
      "See rclone <a "
      "href=\"https://github.com/rclone/rclone/blob/master/docs/content/"
      "faq.md#can-i-use-rclone-with-an-http-proxy\">FAQ</a> for details.");
  ui.info_2->setTextFormat(Qt::RichText);
  ui.info_2->setTextInteractionFlags(Qt::TextBrowserInteraction);
  ui.info_2->setOpenExternalLinks(true);

  if (settings->value("Settings/useProxy").toBool()) {
    ui.useProxy->setChecked(true);
  } else {
    ui.useSystemSettings->setChecked(true);
  }
  ui.http_proxy->setText(settings->value("Settings/http_proxy").toString());
  ui.https_proxy->setText(settings->value("Settings/https_proxy").toString());
  ui.no_proxy->setText(settings->value("Settings/no_proxy").toString());
}

void PreferencesDialog::showEvent(QShowEvent *e) {
  QDialog::showEvent(e);
  if (!mFitted) { // sizes are final only now, with the app's fonts applied
    mFitted = true;
    fitScreen();
  }
}

PreferencesDialog::~PreferencesDialog() {}

// On a small screen (a 1366 x 768 laptop) the tabs scroll instead of the
// dialog growing past the screen with OK and Cancel out of reach.
void PreferencesDialog::fitScreen() {
  const QScreen *shown = screen();
  if (!shown) {
    return;
  }
  const QRect avail = shown->availableGeometry();
  const int maxWidth = avail.width() - 40;
  const int maxHeight = avail.height() - 60; // the title bar
  if (height() > maxHeight) {
    for (int i = 0; i < ui.tabWidget->count(); ++i) {
      QWidget *page = ui.tabWidget->widget(i);
      const QString title = ui.tabWidget->tabText(i);
      const bool current = ui.tabWidget->currentIndex() == i;
      ui.tabWidget->removeTab(i);
      auto *scroll = new QScrollArea();
      scroll->setWidgetResizable(true);
      scroll->setFrameShape(QFrame::NoFrame);
      scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
      scroll->setWidget(page);
      ui.tabWidget->insertTab(i, scroll, title);
      if (current) {
        ui.tabWidget->setCurrentIndex(i);
      }
    }
  }
  if (height() > maxHeight || width() > maxWidth) {
    layout()->activate(); // the new, smaller minimum size
    setMinimumSize(0, 0);
    resize(qMin(width(), maxWidth), qMin(height(), maxHeight));
    move(avail.left() + (avail.width() - width()) / 2, avail.top() + 10);
  }
}

QString PreferencesDialog::getBandwidthLimit() const {
  return mBandwidth->text().trimmed();
}

QString PreferencesDialog::getRclone() const {
  return QDir::fromNativeSeparators(ui.rclone->text());
}

QString PreferencesDialog::getRcloneConf() const {
  return QDir::fromNativeSeparators(ui.rcloneConf->text());
}

QString PreferencesDialog::getStream() const { return ui.stream->text(); }

QString PreferencesDialog::getMount() const { return ui.mount->text(); }

QString PreferencesDialog::getDefaultDownloadDir() const {
  return QDir::fromNativeSeparators(ui.defaultDownloadDir->text());
}

QString PreferencesDialog::getDefaultUploadDir() const {
  return QDir::fromNativeSeparators(ui.defaultUploadDir->text());
}

QString PreferencesDialog::getDefaultDownloadOptions() const {
  return ui.defaultDownloadOptions->text();
}

QString PreferencesDialog::getDefaultUploadOptions() const {
  return ui.defaultUploadOptions->text();
}

QString PreferencesDialog::getDefaultRcloneOptions() const {
  return ui.defaultRcloneOptions->text();
}

bool PreferencesDialog::getCheckAppUpdates() const {
  return ui.checkAppUpdates->isChecked();
}

bool PreferencesDialog::getCheckRcloneUpdates() const {
  return ui.checkRcloneUpdates->isChecked();
}

bool PreferencesDialog::getAlwaysShowInTray() const {
  return ui.alwaysShowInTray->isChecked();
}

bool PreferencesDialog::getStartAtLogin() const {
  return ui.startAtLogin->isChecked();
}

bool PreferencesDialog::getCloseToTray() const {
  return ui.closeToTray->isChecked();
}

bool PreferencesDialog::getPlaySounds() const {
  return ui.playSounds->isChecked();
}

bool PreferencesDialog::getKeepAwake() const { return ui.keepAwake->isChecked(); }

bool PreferencesDialog::getNotifyFinishedTransfers() const {
  return ui.notifyFinishedTransfers->isChecked();
}

bool PreferencesDialog::getShowFolderIcons() const {
  return ui.showFolderIcons->isChecked();
}

bool PreferencesDialog::getShowFileIcons() const {
  return ui.showFileIcons->isChecked();
}

bool PreferencesDialog::getRowColors() const {
  return ui.rowColors->isChecked();
}

bool PreferencesDialog::getShowHidden() const {
  return ui.showHidden->isChecked();
}

Theme::Mode PreferencesDialog::getTheme() const {
  return Theme::Mode(ui.theme->currentData().toInt());
}

QString PreferencesDialog::getIconSize() const {
  if (ui.cb_small->isChecked()) {
    return "small";
  } else {
    if (ui.cb_large->isChecked()) {
      return "large";
    } else {
      return "medium";
    }
  }
}

QString PreferencesDialog::getHttpProxy() const {
  return ui.http_proxy->text();
}

QString PreferencesDialog::getHttpsProxy() const {
  return ui.https_proxy->text();
}

QString PreferencesDialog::getNoProxy() const { return ui.no_proxy->text(); }

bool PreferencesDialog::getUseProxy() const {
  if (ui.useSystemSettings->isChecked()) {
    return false;
  } else {
    return true;
  }
}
