#include "preferences_dialog.h"
#include "schedule_book.h"
#include "motion.h"
#include "autostart.h"
#include "data_store.h"
#include "elided_label.h"
#include "file_icons.h"
#include "nav_delegate.h"
#include "thumbnails.h"
#include "utils.h"

namespace {

// An on/off switch in the Windows 11 style. Space and clicks toggle it, like
// a check box; it paints itself in the theme's colours.
class ToggleSwitch : public QAbstractButton {
public:
  explicit ToggleSwitch(QWidget *parent = nullptr) : QAbstractButton(parent) {
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
  }
  QSize sizeHint() const override { return QSize(44, 22); }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF track = QRectF(rect()).adjusted(1, 1, -1, -1);
    const qreal radius = track.height() / 2;
    const bool on = isChecked();
    const bool enabled = isEnabled();
    QColor fill = on ? Theme::color(underMouse() ? "accentBtnHover" : "accentBtn")
                     : QColor(Qt::transparent);
    QColor stroke = on ? fill : Theme::color("text2");
    QColor knob = on ? Theme::color("onAccent") : Theme::color("text2");
    if (!enabled) {
      fill = on ? Theme::color("text3") : QColor(Qt::transparent);
      stroke = Theme::color("text3");
      knob = on ? Theme::color("ctrlDisabled") : Theme::color("text3");
    }
    p.setPen(QPen(stroke, 1.2));
    p.setBrush(fill);
    p.drawRoundedRect(track, radius, radius);
    const qreal d = isDown() ? 14 : 12;
    const qreal cx = on ? track.right() - radius : track.left() + radius;
    p.setPen(Qt::NoPen);
    p.setBrush(knob);
    p.drawEllipse(QPointF(cx, track.center().y()), d / 2, d / 2);
    if (hasFocus() && focusReason() != Qt::MouseFocusReason) {
      p.setPen(QPen(Theme::color("text"), 1.5));
      p.setBrush(Qt::NoBrush);
      p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), radius + 1, radius + 1);
    }
  }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  void enterEvent(QEnterEvent *e) override {
    update();
    QAbstractButton::enterEvent(e);
  }
#else
  void enterEvent(QEvent *e) override {
    update();
    QAbstractButton::enterEvent(e);
  }
#endif
  void leaveEvent(QEvent *e) override {
    update();
    QAbstractButton::leaveEvent(e);
  }
  void focusInEvent(QFocusEvent *e) override {
    mReason = e->reason();
    QAbstractButton::focusInEvent(e);
  }

private:
  Qt::FocusReason focusReason() const { return mReason; }
  Qt::FocusReason mReason = Qt::OtherFocusReason;
};

QLabel *label(const QString &text, const char *objectName = nullptr) {
  auto *l = new QLabel(text);
  l->setTextFormat(Qt::PlainText);
  if (objectName) {
    l->setObjectName(objectName);
  }
  return l;
}

QFrame *divider() {
  auto *line = new QFrame;
  line->setObjectName("SettingsDivider");
  line->setFrameShape(QFrame::NoFrame);
  return line;
}

QLineEdit *monoEdit(const QString &text, const QString &placeholder) {
  auto *e = new QLineEdit(text);
  e->setFont(Theme::monoFont());
  e->setPlaceholderText(placeholder);
  e->setClearButtonEnabled(true);
  return e;
}

void repolish(QWidget *w) {
  w->style()->unpolish(w);
  w->style()->polish(w);
}

} // namespace

// ---------------------------------------------------------------- frame

PreferencesDialog::PreferencesDialog(QWidget *parent) : QDialog(parent) {
  setObjectName("SettingsDialog");
  setWindowTitle(tr("Settings"));
  setSizeGripEnabled(true);

  auto *outer = new QVBoxLayout(this);
  outer->setContentsMargins(0, 0, 0, 0);
  outer->setSpacing(0);
  auto *body = new QHBoxLayout;
  body->setContentsMargins(0, 0, 0, 0);
  body->setSpacing(0);
  outer->addLayout(body, 1);

  // sidebar: search box and the pages
  auto *side = new QWidget;
  side->setObjectName("SettingsSidebar");
  side->setFixedWidth(256);
  auto *sideLayout = new QVBoxLayout(side);
  sideLayout->setContentsMargins(12, 14, 8, 12);
  sideLayout->setSpacing(10);
  mSearch = new QLineEdit;
  mSearch->setPlaceholderText(tr("Find a setting"));
  mSearch->setClearButtonEnabled(true);
  mSearch->addAction(Theme::icon("search"), QLineEdit::LeadingPosition);
  mSearch->setAccessibleName(tr("Find a setting"));
  sideLayout->addWidget(mSearch);
  mNav = new QListWidget;
  mNav->setObjectName("NavList");
  mNav->setItemDelegate(new NavDelegate(mNav));
  mNav->setIconSize(QSize(22, 22));
  mNav->setFrameShape(QFrame::NoFrame);
  mNav->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  mNav->setMouseTracking(true);
  mNav->setCursor(Qt::PointingHandCursor);
  mNav->setUniformItemSizes(true);
  sideLayout->addWidget(mNav, 1);
  body->addWidget(side);

  mPages = new QStackedWidget;
  mPages->setObjectName("Pages");
  body->addWidget(mPages, 1);
  Motion::animate(mPages, "layer");

  buildGeneral();
  buildAppearance();
  buildTransfers();
  buildDrives();
  buildNotifications();
  buildUpdates();
  buildNetwork();
  buildTasks();
  buildAdvanced();

  // search results: one more page, not in the sidebar
  {
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    Motion::smoothWheel(scroll);
    mResults = new QWidget;
    auto *v = new QVBoxLayout(mResults);
    v->setContentsMargins(28, 24, 28, 24);
    v->setSpacing(12);
    mResultCount = label(QString());
    mResultCount->setProperty("secondary", true);
    v->addWidget(mResultCount);
    auto *card = new QFrame;
    card->setObjectName("SettingsCard");
    mResultList = new QVBoxLayout(card);
    mResultList->setContentsMargins(0, 0, 0, 0);
    mResultList->setSpacing(0);
    v->addWidget(card);
    auto *hint = label(tr("Type any word, such as \u201cproxy\u201d, \u201ctray\u201d, "
                          "\u201ctheme\u201d or \u201cchecksum\u201d."));
    hint->setProperty("secondary", true);
    hint->setWordWrap(true);
    v->addWidget(hint);
    v->addStretch(1);
    scroll->setWidget(mResults);
    mPages->addWidget(scroll);
  }

  mButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  mButtons->setObjectName("SettingsButtons");
  QObject::connect(mButtons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  QObject::connect(mButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  auto *buttonRow = new QWidget;
  buttonRow->setObjectName("SettingsFooter");
  buttonRow->setAttribute(Qt::WA_StyledBackground);
  auto *bl = new QHBoxLayout(buttonRow);
  bl->setContentsMargins(16, 12, 16, 12);
  bl->addWidget(mButtons);
  outer->addWidget(buttonRow);

  QObject::connect(mNav, &QListWidget::currentRowChanged, this, [this](int row) {
    if (row >= 0) {
      mPages->setCurrentIndex(row);
    }
  });
  QObject::connect(mSearch, &QLineEdit::textChanged, this, &PreferencesDialog::search);
  auto *find = new QShortcut(QKeySequence::Find, this);
  QObject::connect(find, &QShortcut::activated, this, [this] {
    mSearch->setFocus();
    mSearch->selectAll();
  });
  mNav->setCurrentRow(0);
  speedFromText(); // the simple speed controls show the saved limit
}

PreferencesDialog::~PreferencesDialog() {}

QWidget *PreferencesDialog::addPage(const QString &id, const QString &icon,
                                    const QString &title, const QString &subtitle) {
  auto *item = new QListWidgetItem(Theme::icon(icon), title, mNav);
  if (QFile::exists(":/glyphs/" + icon + "_filled.svg")) {
    item->setData(FilledIconRole, Theme::icon(icon + "_filled"));
  }
  mPageIds << id;

  auto *scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  Motion::smoothWheel(scroll);
  auto *page = new QWidget;
  auto *v = new QVBoxLayout(page);
  v->setContentsMargins(28, 22, 28, 24);
  v->setSpacing(10);
  auto *t = label(title, "PageTitle");
  t->setProperty("compact", true);
  v->addWidget(t);
  if (!subtitle.isEmpty()) {
    auto *s = label(subtitle, "PageSubtitle");
    s->setWordWrap(true);
    v->addWidget(s);
  }
  v->addSpacing(6);
  v->addStretch(1);
  scroll->setWidget(page);
  mPages->addWidget(scroll);
  mScrolls << scroll;
  return page;
}

// A card of rows on `page`, under an optional heading.
QWidget *PreferencesDialog::section(QWidget *page, const QString &heading) {
  auto *v = static_cast<QVBoxLayout *>(page->layout());
  const int at = v->count() - 1; // before the stretch
  int offset = 0;
  if (!heading.isEmpty()) {
    auto *h = label(heading, "SettingsSection");
    v->insertSpacing(at, 8);
    v->insertWidget(at + 1, h);
    offset = 2;
  }
  auto *card = new QFrame;
  card->setObjectName("SettingsCard");
  auto *cl = new QVBoxLayout(card);
  cl->setContentsMargins(0, 0, 0, 0);
  cl->setSpacing(0);
  v->insertWidget(at + offset, card);
  return card;
}

QWidget *PreferencesDialog::row(QWidget *card, const QString &icon, const QString &title,
                                const QString &description, QWidget *control,
                                const QString &keywords, bool wideControl) {
  auto *cl = static_cast<QVBoxLayout *>(card->layout());
  if (cl->count() > 0) {
    cl->addWidget(divider());
  }
  auto *r = new QWidget;
  r->setObjectName("SettingsRow");
  r->setAttribute(Qt::WA_StyledBackground);
  auto *h = new QHBoxLayout(r);
  h->setContentsMargins(16, 12, 16, 12);
  h->setSpacing(14);
  auto *ic = new QLabel;
  ic->setFixedSize(20, 20);
  if (!icon.isEmpty()) {
    // drawn again after a light/dark switch from the Appearance page
    auto paint = [ic, icon]() { ic->setPixmap(Theme::icon(icon).pixmap(20, 20)); };
    paint();
    QObject::connect(Theme::notifier(), &Theme::Notifier::changed, ic, paint);
  }
  h->addWidget(ic, 0, Qt::AlignVCenter);
  auto *texts = new QVBoxLayout;
  texts->setSpacing(2);
  auto *t = label(title);
  t->setWordWrap(true);
  texts->addWidget(t);
  if (!description.isEmpty()) {
    auto *d = label(description);
    d->setProperty("secondary", true);
    d->setWordWrap(true);
    texts->addWidget(d);
  }
  h->addLayout(texts, wideControl ? 2 : 1);
  if (control) {
    h->addWidget(control, wideControl ? 3 : 0, Qt::AlignVCenter);
    if (control->accessibleName().isEmpty()) {
      control->setAccessibleName(title);
    }
  }
  cl->addWidget(r);
  mEntries << Entry{int(mPageIds.size()) - 1, title,
                    title + ' ' + description + ' ' + keywords + ' ' + mPageIds.last(), r};
  return r;
}

QAbstractButton *PreferencesDialog::toggleRow(QWidget *card, const QString &icon,
                                              const QString &title,
                                              const QString &description, bool on,
                                              const QString &keywords) {
  auto *control = new QWidget;
  auto *h = new QHBoxLayout(control);
  h->setContentsMargins(0, 0, 0, 0);
  h->setSpacing(10);
  auto *state = label(QString());
  state->setProperty("secondary", true);
  state->setMinimumWidth(QFontMetrics(state->font()).horizontalAdvance(tr("Off")) + 6);
  state->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  auto *sw = new ToggleSwitch;
  sw->setAccessibleName(title);
  QObject::connect(sw, &QAbstractButton::toggled, state,
                   [state](bool c) { state->setText(c ? tr("On") : tr("Off")); });
  sw->setChecked(on);
  state->setText(on ? tr("On") : tr("Off"));
  h->addWidget(state);
  h->addWidget(sw);
  row(card, icon, title, description, control, keywords);
  return sw;
}

QLineEdit *PreferencesDialog::pathRow(QWidget *card, const QString &icon,
                                      const QString &title, const QString &description,
                                      const QString &value, bool folder,
                                      const QString &keywords) {
  auto *control = new QWidget;
  auto *h = new QHBoxLayout(control);
  h->setContentsMargins(0, 0, 0, 0);
  h->setSpacing(8);
  auto *edit = new QLineEdit(QDir::toNativeSeparators(value));
  edit->setClearButtonEnabled(true);
  edit->setMinimumWidth(220);
  edit->setAccessibleName(title);
  auto *browse = new QPushButton(tr("Browse\u2026"));
  browse->setAutoDefault(false);
  browse->setAccessibleName(tr("Browse for %1").arg(title));
  QObject::connect(browse, &QPushButton::clicked, this, [this, edit, folder, title] {
    const QString start = QDir::fromNativeSeparators(edit->text());
    const QString picked = folder ? QFileDialog::getExistingDirectory(this, title, start)
                                  : QFileDialog::getOpenFileName(this, title, start);
    if (!picked.isEmpty()) {
      edit->setText(QDir::toNativeSeparators(picked));
    }
  });
  h->addWidget(edit, 1);
  h->addWidget(browse);
  row(card, icon, title, description, control, keywords, true);
  return edit;
}

// ---------------------------------------------------------------- pages

void PreferencesDialog::buildGeneral() {
  auto settings = GetSettings();
  QWidget *page = addPage("general", "settings", tr("General"),
                          tr("Starting, closing and folders."));
  QWidget *card = section(page);
  if (Autostart::available()) {
    mStartAtLogin = toggleRow(
        card, "login", tr("Start when I log in"),
        tr("Quietly in the system tray, so scheduled tasks, mirrors and drives run."),
        Autostart::isOn(), tr("startup login boot autostart"));
  }
  const bool tray = QSystemTrayIcon::isSystemTrayAvailable();
  mAlwaysTray = toggleRow(card, "pin", tr("Always show in the system tray"),
                          tr("The icon stays next to the clock while the window is open."),
                          settings->value("Settings/alwaysShowInTray", false).toBool(),
                          tr("tray icon notification area"));
  mCloseToTray = toggleRow(card, "minimize", tr("Close to the system tray"),
                           tr("The \u00d7 button hides the window instead of quitting."),
                           settings->value("Settings/closeToTray", false).toBool(),
                           tr("tray minimize hide quit"));
  if (!tray) {
    mAlwaysTray->setEnabled(false);
    mCloseToTray->setEnabled(false);
  }
  mKeepAwake = toggleRow(card, "awake", tr("Keep the computer awake"),
                         tr("While transfers and mirrors are running."),
                         settings->value("Settings/keepAwake", true).toBool(),
                         tr("sleep power standby"));
  mRunMissed = toggleRow(card, "history", tr("Run missed schedules"),
                         tr("A task or mirror that was due while the app was closed runs once, "
                            "a minute after the next start."),
                         ScheduleBook::catchesUp(), tr("schedule task mirror catch up late"));

  card = section(page, tr("Folders"));
  mDownloadDir = pathRow(card, "download", tr("Download to"),
                         tr("Suggested in the download window."),
                         settings->value("Settings/defaultDownloadDir").toString(), true,
                         tr("folder downloads"));
  mUploadDir = pathRow(card, "upload", tr("Upload from"),
                       tr("Where the upload window starts looking."),
                       settings->value("Settings/defaultUploadDir").toString(), true,
                       tr("folder uploads"));
  mStream = new QLineEdit(settings->value("Settings/stream").toString());
  mStream->setFont(Theme::monoFont());
  mStream->setPlaceholderText(tr("Found automatically"));
  mStream->setClearButtonEnabled(true);
  mStream->setMinimumWidth(220);
  row(card, "stream", tr("Play videos and music with"),
      tr("The player Stream sends files to, with its options, e.g. mpv -"), mStream,
      tr("stream player vlc mpv media"), true);
}

void PreferencesDialog::buildAppearance() {
  auto settings = GetSettings();
  QWidget *page = addPage("appearance", "theme", tr("Appearance"),
                          tr("How the window and the file list look."));
  QWidget *card = section(page);

  auto *segments = new QWidget;
  auto *h = new QHBoxLayout(segments);
  h->setContentsMargins(0, 0, 0, 0);
  h->setSpacing(0);
  mTheme = new QButtonGroup(this);
  const QList<std::pair<Theme::Mode, QString>> modes = {
      {Theme::Light, "sun"}, {Theme::Dark, "moon"}, {Theme::System, "settings"}};
  const Theme::Mode current = Theme::load();
  for (int i = 0; i < modes.size(); ++i) {
    auto *b = new QPushButton(Theme::icon(modes[i].second),
                              modes[i].first == Theme::System ? tr("Like the system")
                                                              : Theme::displayName(modes[i].first));
    b->setCheckable(true);
    b->setAutoDefault(false);
    b->setProperty("segment", i == 0 ? "first" : i == modes.size() - 1 ? "last" : "middle");
    b->setChecked(modes[i].first == current);
    mTheme->addButton(b, int(modes[i].first));
    h->addWidget(b);
  }
  if (!mTheme->checkedButton()) {
    mTheme->button(int(Theme::System))->setChecked(true);
  }
  segments->setAccessibleName(tr("Theme"));
  row(card, "theme", tr("Theme"), QString(), segments, tr("dark light mode colors colours"));

  card = section(page, tr("File list"));
  mFileIcons = toggleRow(card, "file", tr("Icons for each file type"),
                         tr("Shows a picture for photos, videos, documents and so on."),
                         settings->value("Settings/showFileIcons", true).toBool());
  mFolderIcons = toggleRow(card, "folder", tr("Folder icons"), QString(),
                           settings->value("Settings/showFolderIcons", true).toBool());
  auto *gallery = new QWidget;
  auto *g = new QHBoxLayout(gallery);
  g->setContentsMargins(0, 8, 0, 0);
  g->setSpacing(8);
  mIconStyle = new QButtonGroup(this);
  const QList<FileIcons::Style> styles = FileIcons::styles();
  for (int i = 0; i < styles.size(); ++i) {
    auto *b = new QToolButton;
    b->setObjectName("IconStyle");
    b->setIcon(FileIcons::preview(styles[i].id));
    b->setIconSize(QSize(74, 22));
    b->setText(styles[i].name);
    b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    b->setCheckable(true);
    b->setFocusPolicy(Qt::StrongFocus);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    b->setProperty("styleId", styles[i].id);
    b->setChecked(styles[i].id == FileIcons::style());
    mIconStyle->addButton(b, i);
    g->addWidget(b);
  }
  gallery->setAccessibleName(tr("Icon style"));
  QWidget *styleRow = row(card, "theme", tr("Icon style"),
                          tr("How files and folders look in lists."), nullptr,
                          tr("file folder icons colour color labels flat line classic"));
  static_cast<QHBoxLayout *>(styleRow->layout())->itemAt(1)->layout()->addWidget(gallery);
  mRowColors = toggleRow(card, "view_list", tr("Striped rows"),
                         tr("Every other row slightly darker, easier to follow long lists."),
                         settings->value("Settings/rowColors", true).toBool(),
                         tr("alternate row colors colours"));
  mHidden = toggleRow(card, "eye", tr("Hidden files and folders"),
                      tr("Names starting with a dot."),
                      settings->value("Settings/showHidden", true).toBool(), tr("dotfiles"));
  mPhotos = toggleRow(card, "f_image", tr("Photo thumbnails"),
                      tr("Downloads small previews of photos in the Icons view."),
                      Thumbnails::enabled(), tr("preview pictures images"));

  card = section(page, tr("Home"));
  mHomeGetStarted = toggleRow(card, "home", tr("Get started cards"),
                              tr("Shortcuts to mirror a folder, use a drive, open a vault "
                                 "and schedule a task, under your remotes."),
                              settings->value("Settings/homeGetStarted", true).toBool(),
                              tr("home page start shortcuts"));
  mIconSize = settings->value("Settings/iconSize", "medium").toString();
}

void PreferencesDialog::buildTransfers() {
  auto settings = GetSettings();
  QWidget *page = addPage(
      "transfers", "transfers", tr("Transfers"),
      tr("For uploads, downloads, copies and saved tasks. Options a saved task sets "
         "itself win. Mirrors always keep an exact copy."));
  QWidget *card = section(page, tr("Speed"));

  mTransfers = new QSpinBox;
  mTransfers->setRange(1, 64);
  mTransfers->setValue(qBound(1, settings->value("Settings/transfers", 4).toInt(), 64));
  mTransfers->setMinimumWidth(100);
  row(card, "copy", tr("Files at once"),
      tr("How many files are copied at the same time. More can be faster on a fast "
         "connection."),
      mTransfers, tr("parallel transfers simultaneous speed"));

  mLimit = toggleRow(card, "limit", tr("Limit the speed"),
                     tr("Leave bandwidth for other apps while transfers run."), false,
                     tr("speed bandwidth bwlimit throttle"));

  mSpeed = new QDoubleSpinBox;
  mSpeed->setRange(0.1, 100000);
  mSpeed->setDecimals(1);
  mSpeed->setSingleStep(1);
  mSpeed->setValue(10);
  mSpeed->setSuffix(tr(" MB/s"));
  mSpeed->setMinimumWidth(130);
  mSpeedRow = row(card, "limit", tr("Maximum speed"),
                  tr("Used while Limit the speed is on."), mSpeed,
                  tr("speed bandwidth bwlimit"));

  auto *hours = new QWidget;
  auto *hl = new QHBoxLayout(hours);
  hl->setContentsMargins(0, 0, 0, 0);
  hl->setSpacing(8);
  mFrom = new QTimeEdit(QTime(9, 0));
  mFrom->setDisplayFormat("HH:mm");
  mFrom->setAccessibleName(tr("From"));
  mTo = new QTimeEdit(QTime(18, 0));
  mTo->setDisplayFormat("HH:mm");
  mTo->setAccessibleName(tr("Until"));
  mHours = new ToggleSwitch;
  mHours->setAccessibleName(tr("Only during these hours"));
  hl->addWidget(mFrom);
  hl->addWidget(label(tr("to")));
  hl->addWidget(mTo);
  hl->addSpacing(8);
  hl->addWidget(mHours);
  mHoursRow = row(card, "clock", tr("Only during these hours"),
                  tr("Outside them, transfers run at full speed."), hours,
                  tr("speed schedule timetable night day"));

  mSpeedCustom = label(QString());
  mSpeedCustom->setWordWrap(true);
  mSpeedCustom->setProperty("secondary", true);
  mSpeedCustom->hide();
  {
    auto *v = static_cast<QVBoxLayout *>(page->layout());
    v->insertWidget(v->count() - 1, mSpeedCustom);
  }

  auto sync = [this] { speedFromControls(); };
  QObject::connect(mLimit, &QAbstractButton::toggled, this, sync);
  QObject::connect(mHours, &QAbstractButton::toggled, this, sync);
  QObject::connect(mSpeed, qOverload<double>(&QDoubleSpinBox::valueChanged), this, sync);
  QObject::connect(mFrom, &QTimeEdit::timeChanged, this, sync);
  QObject::connect(mTo, &QTimeEdit::timeChanged, this, sync);

  card = section(page, tr("Files"));
  mExisting = new QComboBox;
  mExisting->addItem(tr("Replace it if it's different"), "replace");
  mExisting->addItem(tr("Replace it only if mine is newer"), "newer");
  mExisting->addItem(tr("Skip it"), "skip");
  const int ei = mExisting->findData(settings->value("Settings/existingFiles", "replace"));
  mExisting->setCurrentIndex(ei >= 0 ? ei : 0);
  mExisting->setMinimumWidth(240);
  row(card, "copy", tr("When a file already exists"),
      tr("At the destination, with the same name."), mExisting,
      tr("overwrite replace skip newer update ignore existing"));
  mChecksum = toggleRow(card, "checkmark", tr("Compare files by checksum"),
                        tr("Slower, but finds files that changed even when their size "
                           "and date are the same."),
                        settings->value("Settings/checksum", false).toBool(),
                        tr("hash md5 sha verify"));
  mRetries = new QSpinBox;
  mRetries->setRange(1, 20);
  mRetries->setValue(qBound(1, settings->value("Settings/retries", 3).toInt(), 20));
  mRetries->setMinimumWidth(100);
  row(card, "refresh", tr("Attempts"),
      tr("How many times a transfer is tried before it reports an error."), mRetries,
      tr("retries retry errors tries"));
}

void PreferencesDialog::buildDrives() {
  auto settings = GetSettings();
#if defined(Q_OS_WIN)
  const QString sub = tr("For remotes mounted as a drive letter or folder. Windows "
                         "needs WinFsp for this.");
#else
  const QString sub = tr("For remotes mounted as a folder.");
#endif
  QWidget *page = addPage("drives", "mount", tr("Drives"), sub);
  const RcloneCommands::MountDefaults m = RcloneCommands::parseMountDefaults(
      settings->value("Settings/mount", "--vfs-cache-mode writes").toString());

  QWidget *card = section(page);
  mCache = new QComboBox;
  mCache->addItem(tr("Writes (recommended)"), "writes");
  mCache->addItem(tr("Full (best for apps and media players)"), "full");
  mCache->addItem(tr("Minimal"), "minimal");
  mCache->addItem(tr("Off (files cannot be edited in place)"), "off");
  // the old global option, if set, is what really applied so far
  const QString mode = !m.cacheMode.isEmpty()
                           ? m.cacheMode
                           : settings->value("Mount/cacheMode", "writes").toString();
  const int ci = mCache->findData(mode);
  mCache->setCurrentIndex(ci >= 0 ? ci : 0);
  mCache->setMinimumWidth(240);
  row(card, "mount", tr("Cache"),
      tr("Pre-selected in the mount window. Many programs can only save files on a "
         "drive with a cache."),
      mCache, tr("vfs cache mode writes full"));
  mReadOnly = toggleRow(card, "eye", tr("Read-only"),
                        tr("Pre-selected in the mount window. Files can be opened but "
                           "not changed or deleted."),
                        settings->value("Mount/readOnly", false).toBool());

  card = section(page, tr("Cache space"));
  mCacheSize = new QSpinBox;
  mCacheSize->setRange(0, 99999);
  mCacheSize->setSpecialValueText(tr("No limit"));
  mCacheSize->setSuffix(tr(" GB"));
  mCacheSize->setValue(m.maxCacheGb);
  mCacheSize->setMinimumWidth(120);
  row(card, "size", tr("Maximum cache size"),
      tr("Older files are removed from the cache above this size."), mCacheSize,
      tr("vfs cache max size disk space"));
  mCacheDir = pathRow(card, "folder", tr("Cache folder"),
                      tr("Empty: rclone's usual place in your user folder."), m.cacheDir, true,
                      tr("vfs cache directory location"));
  mCacheDir->setPlaceholderText(tr("rclone's usual place"));

  mMountExtraText = m.extra; // the rest of the field: shown under Advanced

  if (IsFlatpak()) { // FUSE mounts do not work inside the Flatpak sandbox
    mNav->setRowHidden(int(mPageIds.size()) - 1, true);
  }
}

void PreferencesDialog::buildNotifications() {
  auto settings = GetSettings();
  QWidget *page = addPage("notifications", "bell", tr("Notifications"), QString());
  QWidget *card = section(page);
  mNotify = toggleRow(card, "bell", tr("Tell me when transfers finish"),
                      tr("A message in the corner of the screen."),
                      settings->value("Settings/notifyFinishedTransfers", true).toBool(),
                      tr("notifications popup toast"));
  mSounds = toggleRow(card, "sound", tr("Play a sound"),
                      tr("When a transfer finishes or fails."),
                      settings->value("Settings/playSounds", true).toBool(),
                      tr("sounds audio beep"));
}

void PreferencesDialog::buildUpdates() {
  auto settings = GetSettings();
  QWidget *page = addPage(
      "updates", "update", tr("Updates"),
      IsFlatpak() ? tr("Flathub keeps Rclone Explorer and rclone up to date.")
                  : tr("Downloads are checked against their published checksums "
                       "before anything is installed."));
  QWidget *card = section(page);
  mAppUpdates = toggleRow(card, "update", tr("Check for Rclone Explorer updates"),
                          tr("Once a day. You choose when to install."),
                          settings->value("Settings/checkAppUpdates", true).toBool(),
                          tr("new version upgrade"));
  mRcloneUpdates = toggleRow(card, "update", tr("Check for rclone updates"),
                             tr("Once a day. You choose when to install."),
                             settings->value("Settings/checkRcloneUpdates", true).toBool(),
                             tr("new version upgrade"));
  if (IsFlatpak()) {
    card->hide();
  }
}

void PreferencesDialog::buildNetwork() {
  auto settings = GetSettings();
  QWidget *page = addPage("network", "proxy", tr("Network"),
                          tr("Most people don't need a proxy."));
  QWidget *card = section(page);
  mUseProxy = toggleRow(card, "proxy", tr("Use a proxy"),
                        tr("Off: rclone uses the system's settings."),
                        settings->value("Settings/useProxy").toBool(),
                        tr("proxy http https"));
  auto edit = [](const QString &value, const QString &placeholder) {
    auto *e = monoEdit(value, placeholder);
    e->setMinimumWidth(260);
    return e;
  };
  mHttp = edit(settings->value("Settings/http_proxy").toString(), "http://proxy:8080");
  row(card, QString(), tr("HTTP proxy"), QString(), mHttp, tr("proxy http_proxy"), true);
  mHttps = edit(settings->value("Settings/https_proxy").toString(), "http://proxy:8080");
  row(card, QString(), tr("HTTPS proxy"), QString(), mHttps, tr("proxy https_proxy"), true);
  mNoProxy = edit(settings->value("Settings/no_proxy").toString(), "localhost,.lan");
  row(card, QString(), tr("No proxy for"), tr("Addresses separated by commas."), mNoProxy,
      tr("proxy no_proxy exceptions"), true);
  auto enable = [this](bool on) {
    mHttp->setEnabled(on);
    mHttps->setEnabled(on);
    mNoProxy->setEnabled(on);
  };
  QObject::connect(mUseProxy, &QAbstractButton::toggled, this, enable);
  enable(mUseProxy->isChecked());

  auto *faq = new QLabel(
      tr("See rclone's <a href=\"https://rclone.org/faq/#can-i-use-rclone-with-an-http-proxy\">"
         "proxy FAQ</a> for details."));
  faq->setTextFormat(Qt::RichText);
  faq->setOpenExternalLinks(true);
  faq->setProperty("secondary", true);
  auto *v = static_cast<QVBoxLayout *>(page->layout());
  v->insertWidget(v->count() - 1, faq);
}

void PreferencesDialog::buildTasks() {
  QWidget *page = addPage("tasks", "tasks", tr("Tasks & mirrors"),
                          IsPortableMode()
                              ? tr("This portable copy keeps them in its own folder.")
                              : tr("Where saved tasks and mirrors are kept."));
  QWidget *card = section(page);

  auto *where = new QWidget;
  auto *h = new QHBoxLayout(where);
  h->setContentsMargins(0, 0, 0, 0);
  h->setSpacing(8);
  auto *path = new ElidedLabel(QDir::toNativeSeparators(DataStore::folder()));
  path->setAutoToolTip(true);
  path->setTextFormat(Qt::PlainText);
  path->setTextInteractionFlags(Qt::TextSelectableByMouse);
  path->setMinimumWidth(200);
  auto *open = new QPushButton(tr("Open"));
  open->setAutoDefault(false);
  QObject::connect(open, &QPushButton::clicked, this, [] {
    QDesktopServices::openUrl(QUrl::fromLocalFile(DataStore::folder()));
  });
  h->addWidget(path, 1);
  h->addWidget(open);
  row(card, "folder", tr("Kept in"), QString(), where, tr("folder location data"), true);

  auto *import = new QPushButton(tr("Import from another copy\u2026"));
  import->setAutoDefault(false);
  QObject::connect(import, &QPushButton::clicked, this, &PreferencesDialog::importRequested);
  row(card, "export", tr("Bring over saved tasks and mirrors"),
      tr("From another copy, such as an older portable folder, with their schedules. "
         "That copy keeps its own."),
      import, tr("import portable copy migrate"));
}

void PreferencesDialog::buildAdvanced() {
  auto settings = GetSettings();
  QWidget *page = addPage("advanced", "tools", tr("Advanced"),
                          tr("For people who know rclone's command-line options."));
  auto *note = label(tr("Options typed here are added to every rclone command of that "
                        "kind and can override the settings on the other pages. Wrong "
                        "options can make transfers fail."),
                     "SettingsNote");
  note->setWordWrap(true);
  {
    auto *v = static_cast<QVBoxLayout *>(page->layout());
    v->insertWidget(v->count() - 1, note);
  }

  QWidget *card = section(page);
  {
    auto *control = new QWidget;
    auto *h = new QHBoxLayout(control);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(8);
    mRclone = new QLineEdit(
        QDir::toNativeSeparators(settings->value("Settings/rclone").toString()));
    mRclone->setClearButtonEnabled(true);
    mRclone->setMinimumWidth(220);
    auto *browse = new QPushButton(tr("Browse\u2026"));
    browse->setAutoDefault(false);
    browse->setAccessibleName(tr("Browse for the rclone program"));
    QObject::connect(browse, &QPushButton::clicked, this, [this] {
      const QString rclone = QFileDialog::getOpenFileName(
          this, tr("Choose the rclone program"), QDir::fromNativeSeparators(mRclone->text()));
      if (rclone.isEmpty()) {
        return;
      }
      if (QFileInfo(rclone) == QFileInfo(qApp->applicationFilePath())) {
        Theme::warn(this, tr("Settings"), tr("That is Rclone Explorer itself."),
                    tr("Choose the rclone program instead."));
        return;
      }
      if (!QFileInfo(rclone).isExecutable()) {
        Theme::warn(this, tr("Settings"), tr("This rclone cannot be run."),
                    ForMessage(QDir::toNativeSeparators(rclone)));
        return;
      }
      mRclone->setText(QDir::toNativeSeparators(rclone));
    });
    h->addWidget(mRclone, 1);
    h->addWidget(browse);
    row(card, "tools", tr("rclone program"),
        tr("The rclone that Rclone Explorer runs. Kept up to date under Updates."),
        control, tr("rclone path executable binary"), true);
  }
  mRcloneConf = pathRow(card, "file", tr("rclone configuration file"),
                        tr("Where your remotes are saved. Empty: rclone's usual place."),
                        settings->value("Settings/rcloneConf").toString(), false,
                        tr("rclone.conf config remotes"));
  mRcloneConf->setPlaceholderText(tr("rclone's usual place"));

  card = section(page, tr("Extra rclone options"));
  mAllOptions = monoEdit(settings->value("Settings/defaultRcloneOptions").toString(),
                         QString());
  row(card, QString(), tr("For all commands"), "e.g. --fast-list", mAllOptions,
      tr("options flags default"), true);
  mUploadOptions = monoEdit(settings->value("Settings/defaultUploadOptions").toString(),
                            QString());
  row(card, QString(), tr("For uploads"), "e.g. --drive-chunk-size 64M", mUploadOptions,
      tr("options flags upload"), true);
  mDownloadOptions = monoEdit(
      settings->value("Settings/defaultDownloadOptions").toString(), QString());
  row(card, QString(), tr("For downloads"), "e.g. --multi-thread-streams 8",
      mDownloadOptions, tr("options flags download"), true);
  mMountExtra = monoEdit(mMountExtraText, QString());
  row(card, QString(), tr("For drives (mount)"), "e.g. --dir-cache-time 1h", mMountExtra,
      tr("options flags mount vfs"), true);
  if (IsFlatpak()) {
    mMountExtra->parentWidget()->hide();
  }

  auto *bw = new QWidget;
  auto *bv = new QVBoxLayout(bw);
  bv->setContentsMargins(0, 0, 0, 0);
  bv->setSpacing(4);
  mBandwidth = monoEdit(settings->value("Settings/bandwidthLimit").toString(),
                        tr("No limit"));
  bv->addWidget(mBandwidth);
  mBandwidthError = label(tr("rclone does not understand this limit. Use a number with "
                             "K, M or G, \"off\", or a timetable."));
  mBandwidthError->setWordWrap(true);
  Theme::setStatus(mBandwidthError, "error");
  mBandwidthError->hide();
  bv->addWidget(mBandwidthError);
  row(card, QString(), tr("Speed limit (rclone --bwlimit)"),
      "e.g. 10M:2M or Mon-08:00,1M Sat-00:00,off", bw,
      tr("speed bandwidth bwlimit timetable"), true);
  QObject::connect(mBandwidth, &QLineEdit::textChanged, this,
                   &PreferencesDialog::speedFromText);
}

// ---------------------------------------------------------------- speed

// The Transfers page's controls write the limit into the Advanced field.
void PreferencesDialog::speedFromControls() {
  if (mSyncingSpeed) {
    return;
  }
  RcloneCommands::SimpleBandwidth b;
  b.on = mLimit->isChecked();
  b.mbps = mSpeed->value();
  b.hours = mHours->isChecked();
  b.from = mFrom->time().toString("HH:mm");
  b.to = mTo->time().toString("HH:mm");
  mSpeedRow->setEnabled(b.on);
  mHoursRow->setEnabled(b.on);
  mFrom->setEnabled(b.on && b.hours);
  mTo->setEnabled(b.on && b.hours);
  mSyncingSpeed = true;
  mBandwidth->setText(RcloneCommands::composeBandwidth(b));
  mSyncingSpeed = false;
  const bool ok = RcloneCommands::validBandwidth(mBandwidth->text());
  mBandwidthError->setVisible(!ok);
  mButtons->button(QDialogButtonBox::Ok)->setEnabled(ok);
}

// The Advanced field shows on the Transfers page when the simple controls
// can hold it; otherwise they step aside and say where the limit is set.
void PreferencesDialog::speedFromText() {
  const QString text = mBandwidth->text().trimmed();
  const bool valid = RcloneCommands::validBandwidth(text);
  mBandwidthError->setVisible(!valid);
  mButtons->button(QDialogButtonBox::Ok)->setEnabled(valid);
  if (mSyncingSpeed) {
    return;
  }
  RcloneCommands::SimpleBandwidth b;
  const bool simple = valid && RcloneCommands::parseSimpleBandwidth(text, &b);
  mSyncingSpeed = true;
  if (simple) {
    mLimit->setChecked(b.on);
    if (b.on) {
      mSpeed->setValue(b.mbps);
      mHours->setChecked(b.hours);
      if (b.hours) {
        mFrom->setTime(QTime::fromString(b.from, "HH:mm"));
        mTo->setTime(QTime::fromString(b.to, "HH:mm"));
      }
    }
  }
  mSyncingSpeed = false;
  mLimit->setEnabled(simple);
  mSpeedRow->setEnabled(simple && mLimit->isChecked());
  mHoursRow->setEnabled(simple && mLimit->isChecked());
  mFrom->setEnabled(simple && mLimit->isChecked() && mHours->isChecked());
  mTo->setEnabled(mFrom->isEnabled());
  mSpeedCustom->setVisible(!simple);
  mSpeedCustom->setText(valid ? tr("Your speed limit (%1) is set under Advanced, where it "
                                   "can be changed.").arg(text)
                              : tr("The speed limit under Advanced is not valid."));
}

// ---------------------------------------------------------------- search

void PreferencesDialog::search(const QString &text) {
  while (QLayoutItem *item = mResultList->takeAt(0)) {
    if (QWidget *w = item->widget()) {
      w->hide();
      w->deleteLater();
    }
    delete item;
  }
  const QStringList words = text.simplified().split(' ', Qt::SkipEmptyParts);
  if (words.isEmpty()) {
    const int row = mNav->currentRow() >= 0 ? mNav->currentRow() : 0;
    mNav->setCurrentRow(row);
    mPages->setCurrentIndex(row);
    return;
  }
  QList<const Entry *> found;
  for (const Entry &e : mEntries) {
    // rows hidden on purpose (e.g. updates in the Flatpak); pages that are
    // simply not open are searched too
    if (mNav->isRowHidden(e.page) || e.row->isHidden() || e.row->parentWidget()->isHidden()) {
      continue;
    }
    bool all = true;
    for (const QString &w : words) {
      if (!e.text.contains(w, Qt::CaseInsensitive)) {
        all = false;
        break;
      }
    }
    if (all) {
      found << &e;
    }
  }
  mResultCount->setText(found.isEmpty()
                            ? tr("Nothing found for \u201c%1\u201d").arg(text.simplified())
                            : tr("%n setting(s) found", nullptr, int(found.size())));
  mResultList->parentWidget()->setVisible(!found.isEmpty());
  for (const Entry *e : found) {
    if (mResultList->count() > 0) {
      mResultList->addWidget(divider());
    }
    auto *b = new QPushButton(
        QString("%1   \u203a   %2").arg(e->title, mNav->item(e->page)->text()));
    b->setObjectName("SearchResult");
    b->setAutoDefault(false);
    b->setCursor(Qt::PointingHandCursor);
    const Entry copy = *e;
    QObject::connect(b, &QPushButton::clicked, this, [this, copy] { showEntry(copy); });
    mResultList->addWidget(b);
  }
  mPages->setCurrentWidget(mResults->parentWidget()->parentWidget());
}

void PreferencesDialog::showSetting(Setting setting) {
  const QWidget *control = setting == SpeedLimit     ? mLimit
                           : setting == StartAtLogin ? mStartAtLogin
                                                     : nullptr;
  for (const Entry &e : std::as_const(mEntries)) {
    if (control && e.row->isAncestorOf(control)) {
      showEntry(Entry(e));
      return;
    }
  }
}

void PreferencesDialog::showEntry(const Entry &e) {
  mSearch->blockSignals(true);
  mSearch->clear();
  mSearch->blockSignals(false);
  search(QString()); // clears the results
  mNav->setCurrentRow(e.page);
  mPages->setCurrentIndex(e.page);
  QScrollArea *scroll = mScrolls.value(e.page);
  QPointer<QWidget> row = e.row;
  QTimer::singleShot(0, this, [scroll, row] {
    if (scroll && row) {
      scroll->ensureWidgetVisible(row, 0, 40);
    }
  });
  row->setProperty("found", true);
  repolish(row);
  QTimer::singleShot(1600, this, [row] {
    if (row) {
      row->setProperty("found", false);
      repolish(row);
    }
  });
  // the row's control, for the keyboard
  for (QWidget *w : row->findChildren<QWidget *>()) {
    if (w->focusPolicy() & Qt::TabFocus && w->isEnabled()) {
      w->setFocus(Qt::OtherFocusReason);
      break;
    }
  }
}

// ---------------------------------------------------------------- size

void PreferencesDialog::showEvent(QShowEvent *e) {
  QDialog::showEvent(e);
  if (!mFitted) { // sizes are final only now, with the app's fonts applied
    mFitted = true;
    fitScreen();
  }
}

// About 1000 x 700, smaller on a small screen (the pages scroll), centred
// over the main window.
void PreferencesDialog::fitScreen() {
  const QScreen *shown = screen();
  if (!shown) {
    return;
  }
  const QRect avail = shown->availableGeometry();
  setMinimumSize(qMin(720, avail.width() - 20), qMin(460, avail.height() - 40));
  const int w = qMin(1000, avail.width() - 40);
  const int h = qMin(700, avail.height() - 60); // the title bar
  resize(w, h);
  const QWidget *p = parentWidget() ? parentWidget()->window() : nullptr;
  QPoint centre = p ? p->frameGeometry().center() : avail.center();
  QRect r(QPoint(0, 0), frameGeometry().size());
  r.moveCenter(centre);
  r.moveLeft(qBound(avail.left(), r.left(), qMax(avail.left(), avail.right() - r.width())));
  r.moveTop(qBound(avail.top(), r.top(), qMax(avail.top(), avail.bottom() - r.height())));
  move(r.topLeft());
}

// ---------------------------------------------------------------- values

QString PreferencesDialog::getBandwidthLimit() const { return mBandwidth->text().trimmed(); }

RcloneCommands::TransferDefaults PreferencesDialog::getTransferDefaults() const {
  RcloneCommands::TransferDefaults d;
  d.transfers = mTransfers->value();
  d.retries = mRetries->value();
  d.checksum = mChecksum->isChecked();
  d.existing = mExisting->currentData().toString();
  return d;
}

QString PreferencesDialog::getMount() const {
  RcloneCommands::MountDefaults m;
  m.maxCacheGb = mCacheSize->value();
  m.cacheDir = QDir::fromNativeSeparators(mCacheDir->text().trimmed());
  m.extra = mMountExtra->text();
  return RcloneCommands::composeMountDefaults(m);
}

QString PreferencesDialog::getMountCacheMode() const { return mCache->currentData().toString(); }
bool PreferencesDialog::getMountReadOnly() const { return mReadOnly->isChecked(); }

QString PreferencesDialog::getRclone() const {
  return QDir::fromNativeSeparators(mRclone->text());
}
QString PreferencesDialog::getRcloneConf() const {
  return QDir::fromNativeSeparators(mRcloneConf->text());
}
QString PreferencesDialog::getStream() const { return mStream->text(); }
QString PreferencesDialog::getDefaultDownloadDir() const {
  return QDir::fromNativeSeparators(mDownloadDir->text());
}
QString PreferencesDialog::getDefaultUploadDir() const {
  return QDir::fromNativeSeparators(mUploadDir->text());
}
QString PreferencesDialog::getDefaultDownloadOptions() const { return mDownloadOptions->text(); }
QString PreferencesDialog::getDefaultUploadOptions() const { return mUploadOptions->text(); }
QString PreferencesDialog::getDefaultRcloneOptions() const { return mAllOptions->text(); }

bool PreferencesDialog::getCheckAppUpdates() const { return mAppUpdates->isChecked(); }
bool PreferencesDialog::getCheckRcloneUpdates() const { return mRcloneUpdates->isChecked(); }

bool PreferencesDialog::getAlwaysShowInTray() const { return mAlwaysTray->isChecked(); }
bool PreferencesDialog::getCloseToTray() const { return mCloseToTray->isChecked(); }
bool PreferencesDialog::getStartAtLogin() const {
  return mStartAtLogin ? mStartAtLogin->isChecked() : Autostart::isOn();
}
bool PreferencesDialog::getRunMissedSchedules() const { return mRunMissed->isChecked(); }
bool PreferencesDialog::getNotifyFinishedTransfers() const { return mNotify->isChecked(); }
bool PreferencesDialog::getPlaySounds() const { return mSounds->isChecked(); }
bool PreferencesDialog::getKeepAwake() const { return mKeepAwake->isChecked(); }

bool PreferencesDialog::getShowFolderIcons() const { return mFolderIcons->isChecked(); }
bool PreferencesDialog::getShowFileIcons() const { return mFileIcons->isChecked(); }
QString PreferencesDialog::getFileIconStyle() const {
  const QAbstractButton *b = mIconStyle->checkedButton();
  return b ? b->property("styleId").toString() : FileIcons::style();
}
bool PreferencesDialog::getRowColors() const { return mRowColors->isChecked(); }
bool PreferencesDialog::getShowHidden() const { return mHidden->isChecked(); }
bool PreferencesDialog::getPhotoPreviews() const { return mPhotos->isChecked(); }
bool PreferencesDialog::getHomeGetStarted() const { return mHomeGetStarted->isChecked(); }
Theme::Mode PreferencesDialog::getTheme() const { return Theme::Mode(mTheme->checkedId()); }
QString PreferencesDialog::getIconSize() const { return mIconSize; }

bool PreferencesDialog::getUseProxy() const { return mUseProxy->isChecked(); }
QString PreferencesDialog::getHttpProxy() const { return mHttp->text(); }
QString PreferencesDialog::getHttpsProxy() const { return mHttps->text(); }
QString PreferencesDialog::getNoProxy() const { return mNoProxy->text(); }
