#include "features_page.h"

#include "app_update.h"
#include "motion.h"
#include "theme.h"

namespace {
QLabel *label(const QString &text, const char *name) {
  auto *l = new QLabel(text);
  l->setObjectName(name);
  l->setTextFormat(Qt::PlainText);
  l->setWordWrap(true);
  return l;
}

QString appSeries() { // "6.0" for 6.0.1
  return QString(RCLONE_BROWSER_VERSION).section('.', 0, 1);
}

// "New" stays for the version that brought it and its small updates
bool isNewSince(const char *series) {
  return series && AppUpdate::compareVersions(QString(series), appSeries()) >= 0;
}

struct Row {
  FeaturesPage::Feature feature;
  const char *icon;
  QString title;
  QString text;
  QString key;
  const char *since = nullptr; // the version that brought it, while that is recent
};
} // namespace

FeaturesPage::FeaturesPage(const QList<Feature> &missing, QWidget *parent) : QWidget(parent) {
  auto *v = new QVBoxLayout(this);
  v->setContentsMargins(32, 28, 0, 0); // the scroll bar sits at the window's edge
  v->setSpacing(2);
  v->addWidget(label(tr("Features"), "PageTitle"));
  v->addWidget(label(tr("Everything Rclone Explorer can do. Click one to try it."), "PageSubtitle"));
  v->addSpacing(14);

  mScroll = new QScrollArea;
  mScroll->setWidgetResizable(true);
  mScroll->setFrameShape(QFrame::NoFrame);
  mScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  Motion::smoothWheel(mScroll, this);
  auto *body = new QWidget;
  auto *b = new QVBoxLayout(body);
  b->setContentsMargins(0, 0, 32, 8);
  b->setSpacing(14);
  mScroll->setWidget(body);
  v->addWidget(mScroll, 1);

  auto *top = new QHBoxLayout;
  top->setSpacing(14);
  top->addWidget(button(WhatsNew, "FeatureNew", "sparkles", tr("New in %1").arg(appSeries()),
                        tr("What changed in this version")), 1);
  top->addWidget(button(UserGuide, "HomeAction", "guide", tr("User guide"),
                        tr("Every step with pictures")), 1);
  top->addWidget(button(Shortcuts, "HomeAction", "keyboard", tr("Keyboard shortcuts"),
                        tr("All of them in one list")), 1);
  b->addLayout(top);

  const QString space = QKeySequence(Qt::Key_Space).toString(QKeySequence::NativeText);
  const QString upload = QKeySequence(tr("Ctrl+U")).toString(QKeySequence::NativeText);
  const struct {
    QString title;
    QList<Row> rows;
  } groups[] = {
      {tr("Find and look"),
       {{SearchClouds, "search", tr("Search all clouds"), tr("Find a file by name, wherever it is."), {}},
        {QuickLook, "eye", tr("Quick look"), tr("See a photo or text without opening it."), space},
        {PlayVideos, "stream", tr("Play videos"), tr("Watch a film without downloading it first."), {}},
        {Space, "size", tr("What takes up space"), tr("The biggest folders of a cloud, first."), {}, "6.0"},
        {Pins, "pin", tr("Pinned folders"), tr("Your favourite folders, one click away on Home."), {}}}},
      {tr("Move files"),
       {{DragDrop, "upload", tr("Drag and drop"), tr("Drop files on a cloud to upload them."), upload},
        {CloudToCloud, "tool_copyto", tr("Copy from cloud to cloud"),
         tr("Without saving anything on this computer."), {}},
        {LinkToCloud, "link", tr("Download a link to a cloud"),
         tr("Paste a link; the file goes straight there."), {}, "6.0"},
        {ShareLink, "shared", tr("Share a link"), tr("Send a file to someone with a public link."), {}}}},
      {tr("Keep files safe"),
       {{Mirror, "mirror", tr("Mirror"), tr("Keep a folder the same on other clouds."), {}},
        {Encryption, "lock", tr("Encryption"), tr("Files only you can read, with rclone or Cryptomator."),
         {}, "6.0"},
        {Compare, "tool_compare", tr("Compare folders"), tr("See what is missing or different."), {}},
        {Duplicates, "tool_dupes", tr("Remove duplicates"), tr("Find files with the same name."), {}}}},
      {tr("Let it work by itself"),
       {{Schedules, "clock", tr("Schedules"), tr("Run tasks and mirrors every day, week or hour."), {}},
        {Drive, "mount", tr("Use a cloud as a drive"), tr("Open it in any program, like a USB stick."), {}},
        {SpeedLimit, "limit", tr("Speed limit"), tr("Slower during the day, full speed at night."), {}},
        {StartAtLogin, "login", tr("Start at login"), tr("Schedules and drives come back by themselves."),
         {}}}},
  };
  mGrid = new QGridLayout;
  mGrid->setHorizontalSpacing(14);
  mGrid->setVerticalSpacing(14);
  for (const auto &group : groups) {
    auto *card = new QFrame(body);
    card->setObjectName("SettingsCard");
    auto *c = new QVBoxLayout(card);
    c->setContentsMargins(6, 10, 6, 6);
    c->setSpacing(0);
    auto *title = label(group.title, "FeatureGroup");
    title->setContentsMargins(10, 0, 10, 4);
    c->addWidget(title);
    for (const Row &r : group.rows) {
      if (!missing.contains(r.feature)) {
        c->addWidget(button(r.feature, "FeatureRow", r.icon, r.title, r.text, r.key,
                            isNewSince(r.since)));
      }
    }
    c->addStretch(1);
    mGroups << card;
  }
  b->addLayout(mGrid);
  b->addStretch(1);
}

// A card or row that is one button: icon, title over text, and what is on the
// right (its key, an arrow).
QPushButton *FeaturesPage::button(Feature feature, const char *look, const QString &icon,
                                  const QString &title, const QString &text, const QString &key,
                                  bool isNew) {
  auto *b = new QPushButton;
  b->setObjectName(look);
  b->setCursor(Qt::PointingHandCursor);
  b->setAutoDefault(false);
  b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  b->setAccessibleName(title);
  b->setAccessibleDescription(text);
  auto *h = new QHBoxLayout(b);
  h->setContentsMargins(10, 7, 12, 7);
  h->setSpacing(12);
  h->addWidget(Theme::iconTile(icon, 32));
  auto *texts = new QVBoxLayout;
  texts->setSpacing(0);
  auto *first = new QHBoxLayout;
  first->setSpacing(8);
  auto *name = label(title, "FeatureName");
  if (isNew) {
    name->setWordWrap(false); // the badge stays right behind it
    first->addWidget(name);
    first->addWidget(label(tr("New"), "FeatureBadge"), 0, Qt::AlignVCenter);
    first->addStretch(1);
  } else {
    first->addWidget(name, 1);
  }
  texts->addLayout(first);
  texts->addWidget(label(text, "FeatureText"));
  h->addLayout(texts, 1);
  if (!key.isEmpty()) {
    auto *chip = label(key, "KeyChip");
    chip->setWordWrap(false);
    h->addWidget(chip, 0, Qt::AlignVCenter);
  }
  h->addWidget(label(QStringLiteral("›"), "FeatureArrow"), 0, Qt::AlignVCenter);
  for (QLabel *l : b->findChildren<QLabel *>()) {
    l->setAttribute(Qt::WA_TransparentForMouseEvents); // the whole row is the button
  }
  connect(b, &QPushButton::clicked, this, [this, feature, b]() { emit chosen(feature, b); });
  return b;
}

// Two columns, or one in a narrow window.
void FeaturesPage::place() {
  const int columns = mScroll->viewport()->width() >= 700 ? 2 : 1;
  if (columns == mColumns) {
    return;
  }
  mColumns = columns;
  for (QWidget *g : std::as_const(mGroups)) {
    mGrid->removeWidget(g);
  }
  for (int i = 0; i < mGroups.size(); ++i) {
    mGrid->addWidget(mGroups[i], i / columns, i % columns);
  }
  mGrid->setColumnStretch(0, 1);
  mGrid->setColumnStretch(1, columns == 2 ? 1 : 0);
}

void FeaturesPage::resizeEvent(QResizeEvent *e) {
  QWidget::resizeEvent(e);
  layout()->activate(); // the list has its new width
  place();
}

void FeaturesPage::showEvent(QShowEvent *e) {
  QWidget::showEvent(e);
  place();
}
