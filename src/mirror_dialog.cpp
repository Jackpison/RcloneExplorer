#include "mirror_dialog.h"
#include "mirror_place.h"
#include "mirror_tools.h"
#include "remote_folder_dialog.h"
#include "theme.h"

MirrorDialog::MirrorDialog(const QMap<QString, QString> &remotes, const QStringList &order,
                           const QList<Mirror::Plan> &all, const Mirror::Plan *existing,
                           QWidget *parent)
    : QDialog(parent), mRemotes(remotes), mOrder(order), mAll(all) {
  for (auto it = remotes.cbegin(); it != remotes.cend(); ++it) {
    if (!mOrder.contains(it.key())) {
      mOrder << it.key();
    }
  }
  mEditing = existing != nullptr;
  if (existing) {
    mPlan = *existing;
  } else {
    mPlan.id = QUuid::createUuid();
  }
  setWindowTitle(mEditing ? tr("Edit mirror") : tr("New mirror"));

  auto *outer = new QVBoxLayout(this);
  outer->setSpacing(10);
  // everything but the buttons scrolls, for many destinations or a low screen
  auto *body = new QWidget;
  auto *v = new QVBoxLayout(body);
  v->setContentsMargins(4, 4, 4, 4);
  v->setSpacing(12);
  auto *scroll = new QScrollArea;
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setWidgetResizable(true);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  scroll->setWidget(body);
  scroll->viewport()->setAutoFillBackground(false);
  body->setObjectName("MirrorForm"); // the window's own background
  outer->addWidget(scroll, 1);

  // ---- the two sides
  const auto caption = [](const QString &text) {
    auto *l = new QLabel(text);
    l->setProperty("secondary", true);
    return l;
  };
  auto *sides = new QGridLayout;
  sides->setHorizontalSpacing(14);
  sides->setVerticalSpacing(6);
  sides->setColumnStretch(0, 1);
  sides->setColumnStretch(2, 1);
  sides->addWidget(caption(tr("From")), 0, 0);
  sides->addWidget(caption(tr("To")), 0, 2);
  buildPlace(mSource, body);
  sides->addWidget(mSource.widget, 1, 0, Qt::AlignTop);
  mArrow = new MirrorArrow(mPlan.twoWay);
  auto *middle = new QVBoxLayout; // level with the boxes
  middle->addSpacing(14);
  middle->addWidget(mArrow);
  middle->addStretch(1);
  sides->addLayout(middle, 1, 1);
  mDestLayout = new QVBoxLayout;
  mDestLayout->setSpacing(12);
  mAddDest = new QPushButton(Theme::icon("add"), tr("Add another destination"));
  mAddDest->setAutoDefault(false);
  QObject::connect(mAddDest, &QPushButton::clicked, this, [this]() {
    addDest();
    choose(mDests.last().get());
  });
  mDestLayout->addWidget(mAddDest);
  mDestLayout->addStretch(1);
  sides->addLayout(mDestLayout, 1, 2);
  v->addLayout(sides);

  // ---- one way or both ways
  mOneWay = new QPushButton(tr("One way"));
  mBothWays = new QPushButton(tr("Both ways"));
  auto *way = new QHBoxLayout;
  way->setSpacing(0);
  way->addStretch(1);
  auto *group = new QButtonGroup(this);
  for (QPushButton *b : {mOneWay, mBothWays}) {
    b->setObjectName(b == mOneWay ? "SegmentLeft" : "SegmentRight");
    b->setCheckable(true);
    b->setAutoDefault(false);
    group->addButton(b);
    way->addWidget(b);
  }
  way->addStretch(1);
  v->addSpacing(4);
  v->addLayout(way);
  auto *wayCard = new QFrame;
  wayCard->setObjectName("PaneCard");
  auto *wayGrid = new QGridLayout(wayCard);
  wayGrid->setContentsMargins(14, 10, 14, 10);
  wayGrid->setHorizontalSpacing(10);
  wayGrid->setVerticalSpacing(6);
  wayGrid->setColumnStretch(1, 1);
  for (int i = 0; i < int(mWay.size()); ++i) {
    mWay[i].icon = new QLabel;
    mWay[i].text = new QLabel;
    mWay[i].text->setWordWrap(true);
    wayGrid->addWidget(mWay[i].icon, i, 0, Qt::AlignTop);
    wayGrid->addWidget(mWay[i].text, i, 1);
  }
  v->addWidget(wayCard);
  v->addSpacing(4);

  // ---- what happens to removed files, Google Docs, files to skip
  auto *form = new QHBoxLayout;
  form->setSpacing(12);
  auto *modeLabel = new QLabel(tr("Removed or changed files"));
  mMode = new QComboBox;
  modeLabel->setBuddy(mMode);
  form->addWidget(modeLabel);
  form->addWidget(mMode, 1);
  v->addLayout(form);
  mDocs = new QCheckBox(tr("Copy Google Docs, Sheets and Slides as Office files"));
  mDocs->setToolTip(tr("They are not real files, so copying them is slow and they can look "
                       "changed on every run. Off: they are skipped."));
  v->addWidget(mDocs);
  mDocsNote = new QLabel(
      tr("Think twice with both ways: when you change such an Office file, it replaces the "
         "online document, which can lose formatting and comments."));
  mDocsNote->setWordWrap(true);
  mDocsNote->setStyleSheet(QString("color: %1;").arg(Theme::color("accentText").name()));
  v->addWidget(mDocsNote);

  mSkipToggle = new QToolButton;
  mSkipToggle->setText(tr("Skip some files (optional)"));
  mSkipToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  mSkipToggle->setCheckable(true);
  mSkipToggle->setArrowType(Qt::RightArrow);
  mSkipToggle->setAutoRaise(true);
  v->addWidget(mSkipToggle);
  mSkipBox = buildSkipBox();
  mSkipBox->hide();
  v->addWidget(mSkipBox);
  QObject::connect(mSkipToggle, &QToolButton::toggled, this, [this, scroll](bool on) {
    mSkipBox->setVisible(on);
    mSkipToggle->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
    if (on && isVisible()) {
      QTimer::singleShot(0, this, [this, scroll]() { scroll->ensureWidgetVisible(mSkipBox); });
    }
  });
  v->addStretch(1);

  mError = new QLabel;
  Theme::showOutsideText(mError); // messages quote folder names
  mError->setStyleSheet(QString("color: %1;").arg(Theme::color("critical").name()));
  mError->hide();
  outer->addWidget(mError);

  auto *bar = new QHBoxLayout;
  bar->addStretch(1);
  auto *cancel = new QPushButton(tr("Cancel"));
  cancel->setAutoDefault(false);
  bar->addWidget(cancel);
  auto *saveButton = new QPushButton(Theme::icon("checkmark", QColor("#1A1405")), tr("Save mirror"));
  saveButton->setProperty("accent", true);
  saveButton->setDefault(true);
  bar->addWidget(saveButton);
  outer->addLayout(bar);
  QObject::connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
  QObject::connect(saveButton, &QPushButton::clicked, this, [this]() { save(); });

  // ---- the values of the mirror being edited, or those of a new one
  (mPlan.twoWay ? mBothWays : mOneWay)->setChecked(true);
  fillModes();
  mMode->setCurrentIndex(qMax(0, mMode->findData(int(mPlan.mode))));
  mDocs->setChecked(mPlan.exportGoogleDocs);
  mExclude->setPlainText(mPlan.exclude.join('\n'));
  mSkipToggle->setChecked(!mPlan.exclude.isEmpty());
  if (mEditing) {
    setPlace(&mSource, mPlan.sourceRemote, mPlan.sourcePath);
  }
  for (const Mirror::Target &t : std::as_const(mPlan.targets)) {
    addDest(&t);
  }
  if (mDests.isEmpty()) {
    addDest();
  }
  QObject::connect(mBothWays, &QPushButton::toggled, this, [this](bool on) { setBothWays(on); });
  QObject::connect(mMode, &QComboBox::currentIndexChanged, this, [this]() { updateAll(); });
  QObject::connect(mDocs, &QCheckBox::toggled, this, [this]() { updateAll(); });
  updateAll();
  const int room = screen() ? screen()->availableGeometry().height() - 80 : 600;
  resize(760, qMin(room, qBound(620, body->sizeHint().height() + 90, 700)));
}

MirrorDialog::~MirrorDialog() {
  const auto running = mRunning;
  mRunning.clear();
  for (QProcess *p : running) {
    p->disconnect(this);
    if (p->state() != QProcess::NotRunning) {
      p->kill();
      p->waitForFinished(2000);
    }
    delete p;
  }
}

void MirrorDialog::presetSource(const QString &remote, const QString &path) {
  if (!mEditing && mRemotes.contains(remote)) {
    setPlace(&mSource, remote, path);
  }
}

void MirrorDialog::presetLocal(const QString &path) {
  if (!mEditing && !path.isEmpty()) {
    setPlace(&mSource, QString(), Mirror::cleanLocalPath(path));
  }
}

// ---------------------------------------------------- one or both ways --

bool MirrorDialog::bothWays() const { return mBothWays->isChecked(); }

Mirror::DeleteMode MirrorDialog::mode() const {
  return Mirror::DeleteMode(mMode->currentData().toInt());
}

void MirrorDialog::setBothWays(bool) {
  const int before = mMode->currentData().toInt();
  fillModes();
  const int i = mMode->findData(before);
  mMode->setCurrentIndex(i >= 0 ? i : 0); // "leave alone" does not exist both ways
  updateAll();
}

void MirrorDialog::fillModes() {
  const QSignalBlocker quiet(mMode);
  mMode->clear();
  mMode->addItem(tr("Keep the old copy in a trash folder (safest)"), int(Mirror::DeleteMode::Trash));
  if (bothWays()) {
    mMode->addItem(tr("Delete it on the other side too"), int(Mirror::DeleteMode::Delete));
  } else {
    mMode->addItem(tr("Delete it from the destination"), int(Mirror::DeleteMode::Delete));
    mMode->addItem(tr("Leave the destination alone (never remove)"), int(Mirror::DeleteMode::Keep));
  }
}

bool MirrorDialog::isDrive(const Place &p) const {
  return p.chosen && !p.remote.isEmpty() && mRemotes.value(p.remote) == "drive";
}

// What the chosen direction does, in a few short lines.
QList<MirrorDialog::WayLine> MirrorDialog::wayLines() const {
  if (bothWays()) {
    return {{"mirror", tr("What you add, change or remove on one side happens on the other too.")},
            {"add", tr("The first sync combines both folders: nothing is removed, and the newer "
                       "version of a file wins.")},
            {"copy", tr("If a file changed on both sides, both versions are kept.")},
            {"pause", tr("If many files are suddenly missing, it stops and asks you first.")}};
  }
  QString extra;
  switch (mode()) {
  case Mirror::DeleteMode::Keep:
    extra = tr("Files that are only in the second folder stay there.");
    break;
  case Mirror::DeleteMode::Delete:
    extra = tr("Files that are only in the second folder are deleted.");
    break;
  case Mirror::DeleteMode::Trash:
    extra = tr("Files that are only in the second folder go to a trash folder.");
    break;
  }
  return {{"forward", tr("New and changed files are copied from the first folder to the second.")},
          {mode() == Mirror::DeleteMode::Keep ? "checkmark" : "delete", extra},
          {"info", tr("Changes you make in the second folder are not copied back; the next sync "
                      "replaces them.")}};
}

void MirrorDialog::showWay() {
  const QList<WayLine> lines = wayLines();
  for (int i = 0; i < int(mWay.size()); ++i) {
    const bool used = i < lines.size();
    mWay[i].icon->setVisible(used);
    mWay[i].text->setVisible(used);
    if (used) {
      mWay[i].icon->setPixmap(Theme::icon(lines[i].icon, Theme::color("accentText"))
                                  .pixmap(QSize(16, 16), devicePixelRatioF()));
      mWay[i].text->setText(lines[i].text);
    }
  }
}

// Everything that depends on another choice.
void MirrorDialog::updateAll() {
  const bool both = bothWays();
  mArrow->setBoth(both);
  showWay();
  mDocs->setVisible(isDrive(mSource) || (both && isDrive(*mDests.first())));
  mDocsNote->setVisible(both && !mDocs->isHidden() && mDocs->isChecked());
  mAddDest->setVisible(!both && mDests.first()->chosen);
  for (int i = 0; i < mDests.size(); ++i) {
    Place &d = *mDests[i];
    d.widget->setVisible(!both || i == 0);
    d.remove->setVisible(!both && mDests.size() > 1);
    showInfo(d);
  }
  showInfo(mSource);
  mError->hide(); // an old complaint
}

// ----------------------------------------------------------- the sides --

void MirrorDialog::buildPlace(Place &p, QWidget *parent) {
  p.widget = new QWidget(parent);
  auto *v = new QVBoxLayout(p.widget);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(8);
  p.box = new MirrorPlaceBox(true);
  v->addWidget(p.box);
  auto *row = new QHBoxLayout;
  row->setSpacing(6);
  p.change = new QPushButton(Theme::icon("folder"), QString());
  p.change->setAutoDefault(false);
  QObject::connect(p.change, &QPushButton::clicked, this, [this, place = &p]() { choose(place); });
  row->addWidget(p.change, 1);
  p.remove = new QToolButton;
  p.remove->setIcon(Theme::icon("close"));
  p.remove->setToolTip(tr("Remove this destination"));
  p.remove->setAccessibleName(p.remove->toolTip());
  p.remove->setAutoRaise(true);
  p.remove->hide();
  row->addWidget(p.remove);
  v->addLayout(row);
  p.info = new QLabel;
  p.info->setTextFormat(Qt::PlainText);
  p.info->setWordWrap(true);
  v->addWidget(p.info);
  showPlace(p);
}

void MirrorDialog::addDest(const Mirror::Target *t) {
  auto p = std::make_shared<Place>();
  mDests << p;
  buildPlace(*p, mAddDest->parentWidget());
  mDestLayout->insertWidget(int(mDests.size()) - 1, p->widget);
  QObject::connect(p->remove, &QToolButton::clicked, this, [this, place = p.get()]() {
    for (int i = 0; i < mDests.size(); ++i) {
      if (mDests[i].get() == place && mDests.size() > 1) {
        place->widget->hide();
        place->widget->deleteLater();
        mDests.removeAt(i);
        break;
      }
    }
    updateAll();
  });
  if (t) {
    setPlace(p.get(), t->remote, t->path);
  }
  p->widget->show();
}

// First where (this PC or a remote), then the folder there.
void MirrorDialog::choose(Place *p) {
  QMenu menu(this);
  menu.addAction(Theme::remoteIcon("local"), tr("This PC"))->setData(QString());
  for (const QString &name : std::as_const(mOrder)) {
    if (mRemotes.contains(name)) {
      menu.addAction(Theme::remoteIcon(mRemotes.value(name)), QString(name).replace('&', "&&"))
          ->setData(name);
    }
  }
  menu.setMinimumWidth(p->change->width());
  if (const QAction *a = menu.exec(p->change->mapToGlobal(QPoint(0, p->change->height() + 2)))) {
    pick(p, a->data().toString());
  } else if (!p->chosen && p != &mSource && mDests.size() > 1) {
    p->remove->click(); // "Add another destination", then changed their mind
  }
}

void MirrorDialog::pick(Place *p, const QString &remote) {
  const bool same = p->chosen && p->remote == remote;
  if (remote.isEmpty()) {
    const QString start = same && QDir(p->path).exists() ? p->path : QDir::homePath();
    const QString folder =
        QFileDialog::getExistingDirectory(this, tr("Choose a folder on this PC"), start);
    if (!folder.isEmpty()) {
      setPlace(p, QString(), Mirror::cleanLocalPath(folder));
    }
    return;
  }
  // a copy goes to a folder with the same name, unless another is chosen
  QString folder = same ? p->path : QString();
  if (!same && p != &mSource && mSource.chosen) {
    folder = mSource.remote.isEmpty() ? QFileInfo(mSource.path).fileName()
             : mSource.path.isEmpty() ? mSource.remote
                                      : mSource.path;
  }
  RemoteFolderDialog dialog(Mirror::remotePath(remote, folder), this);
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }
  const QString sel = dialog.selected();
  bool ok = false;
  const QString path = Mirror::cleanPath(sel.section(':', 1), &ok);
  if (!ok) {
    mError->setText(tr("The folder on %1 is not valid.").arg(sel.section(':', 0, 0)));
    mError->show();
    return;
  }
  setPlace(p, sel.section(':', 0, 0), path);
}

void MirrorDialog::setPlace(Place *p, const QString &remote, const QString &path) {
  p->chosen = true;
  p->remote = remote;
  p->path = path;
  showPlace(*p);
  lookInside(p);
  if (!mDests.isEmpty()) { // not while the window is being built
    updateAll();
  }
}

void MirrorDialog::showPlace(const Place &p) {
  if (!p.chosen) {
    p.box->setPlace(QString(), tr("Choose a folder"), tr("On this PC or a cloud"));
    p.change->setText(tr("Choose…"));
    return;
  }
  const bool local = p.remote.isEmpty();
  p.box->setPlace(local ? QStringLiteral("local") : mRemotes.value(p.remote, "alias"),
                  local ? tr("This PC") : p.remote, MirrorPlaceBox::folderText(p.remote, p.path));
  p.change->setText(tr("Change"));
}

// Counts what the folder holds now.
void MirrorDialog::lookInside(Place *p) {
  p->serial = ++mSerial;
  p->files = p->bytes = 0;
  if (p->remote.isEmpty() ? !Mirror::isLocalPath(p->path) : !mRemotes.contains(p->remote)) {
    p->state = Place::Unknown;
    return;
  }
  p->state = Place::Loading;
  QProcess *proc = MirrorUtil::runRclone(
      this, {"size", "--json", "--drive-skip-gdocs", Mirror::remotePath(p->remote, p->path)},
      [this, serial = p->serial](int code, const QByteArray &out, const QString &err) {
        Place *place = mSource.serial == serial ? &mSource : nullptr;
        for (const auto &d : std::as_const(mDests)) {
          if (d->serial == serial) {
            place = d.get();
          }
        }
        if (!place) {
          return; // changed or removed meanwhile
        }
        if (code == 0) {
          const QJsonObject o = QJsonDocument::fromJson(out).object();
          place->files = o.value("count").toInteger();
          place->bytes = o.value("bytes").toInteger();
          place->state = place->files == 0 ? Place::Empty : Place::Holds;
        } else {
          place->state = err.contains("not found", Qt::CaseInsensitive) ? Place::Missing
                                                                       : Place::Failed;
        }
        showInfo(*place);
      });
  mRunning << proc;
  QObject::connect(proc, &QObject::destroyed, this, [this, proc]() { mRunning.removeAll(proc); });
}

// The line under a side: what is there, and what the mirror will do to it.
void MirrorDialog::showInfo(const Place &p) {
  const bool source = &p == &mSource;
  const bool both = bothWays();
  const QString what = MirrorUtil::niceSize(p.bytes) + " · " + MirrorUtil::countText(p.files);
  QString text, bad;
  const char *color = "text2";
  if (!p.chosen) {
    p.info->clear();
    p.info->hide();
    return;
  }
  if (!p.remote.isEmpty() && !mRemotes.contains(p.remote)) {
    bad = tr("%1 is no longer configured. Choose another folder.").arg(p.remote);
  } else if (!p.remote.isEmpty() && p.path.isEmpty() && (both || !source) &&
             Mirror::bucketStorage(mRemotes.value(p.remote))) {
    bad = tr("Files can't be kept at the top level of %1. Choose a folder in it.")
              .arg(p.remote);
  } else if (!source && !p.remote.isEmpty() && p.path.isEmpty() && !both &&
             mode() != Mirror::DeleteMode::Keep) {
    bad = tr("At the top level, one way could remove everything else there. Choose a folder, use "
             "both ways, or leave the destination alone.");
  } else if (p.remote.isEmpty() && (both || !source)) {
    const QString guarded = Mirror::protectedFolder(p.path, both);
    if (!guarded.isEmpty()) {
      bad = both ? tr("%1 cannot be kept the same both ways. Choose or create a folder inside it.")
                       .arg(guarded)
                 : tr("%1 cannot be a mirror destination: everything else in it would be removed. "
                      "Choose a folder inside it.").arg(guarded);
    }
  }
  if (bad.isEmpty()) {
    switch (p.state) {
    case Place::Unknown:
      break;
    case Place::Loading:
      text = tr("Looking inside…");
      break;
    case Place::Missing:
      if (source) {
        bad = tr("This folder was not found.");
      } else {
        text = tr("✓ New folder, created on the first sync.");
        color = "success";
      }
      break;
    case Place::Empty:
      text = tr("Empty folder.");
      break;
    case Place::Failed:
      text = source ? tr("Size unavailable.")
                    : tr("Could not look inside yet; it is created if needed.");
      break;
    case Place::Holds: {
      bool current = false; // a copy this mirror already keeps
      for (const Mirror::Target &t : std::as_const(mPlan.targets)) {
        current = current || (mEditing && mPlan.twoWay == both && t.remote == p.remote &&
                              t.path == p.path && mSource.remote == mPlan.sourceRemote &&
                              mSource.path == mPlan.sourcePath);
      }
      if (source || current) {
        text = what;
      } else if (both) {
        text = tr("Already holds %1. Both folders are combined.").arg(what);
      } else if (mode() == Mirror::DeleteMode::Keep) {
        text = tr("Already holds %1. Files that aren't in the first folder are left alone; "
                  "changed ones are replaced.").arg(what);
      } else {
        text = (mode() == Mirror::DeleteMode::Trash
                    ? tr("Already holds %1. Files that aren't in the first folder will be moved "
                         "to the trash folder.")
                    : tr("Already holds %1. Files that aren't in the first folder will be "
                         "deleted.")).arg(what);
        color = "accentText";
      }
      break;
    }
    }
  }
  if (!bad.isEmpty()) {
    text = bad;
    color = "critical";
  }
  p.info->setStyleSheet(QString("color: %1;").arg(Theme::color(color).name()));
  p.info->setText(text);
  p.info->setVisible(!text.isEmpty());
}

QWidget *MirrorDialog::buildSkipBox() {
  auto *box = new QWidget;
  auto *sv = new QVBoxLayout(box);
  sv->setContentsMargins(0, 0, 0, 0);
  auto *skipHint = new QLabel(tr("One pattern per line. <b>*</b> matches any characters: "
                                 "<b>*.tmp</b> skips every .tmp file, <b>node_modules/**</b> a "
                                 "folder. Skipped files are never copied, changed or removed."));
  skipHint->setWordWrap(true);
  skipHint->setProperty("secondary", true);
  sv->addWidget(skipHint);
  auto *chips = new QHBoxLayout;
  for (const QString &c : {QString("Thumbs.db"), QString(".DS_Store"), QString("desktop.ini"),
                           QString("*.tmp"), QString("~$*")}) {
    auto *b = new QPushButton("+ " + c);
    QObject::connect(b, &QPushButton::clicked, this, [this, c]() {
      QStringList lines = mExclude->toPlainText().split('\n');
      for (QString &l : lines) {
        l = l.trimmed();
      }
      if (!lines.contains(c)) {
        QString t = mExclude->toPlainText().trimmed();
        mExclude->setPlainText(t.isEmpty() ? c : t + "\n" + c);
      }
    });
    chips->addWidget(b);
  }
  chips->addStretch(1);
  sv->addLayout(chips);
  mExclude = new QPlainTextEdit;
  mExclude->setPlaceholderText(tr("for example: *.tmp"));
  mExclude->setFixedHeight(90);
  sv->addWidget(mExclude);
  return box;
}

void MirrorDialog::save() {
  auto fail = [this](const QString &msg) {
    mError->setText(msg);
    mError->show();
  };
  if (!mSource.chosen) {
    return fail(tr("Choose the folder to mirror, under From."));
  }
  Mirror::Plan p = mPlan;
  p.sourceRemote = mSource.remote;
  p.sourcePath = mSource.path;
  p.twoWay = bothWays();
  if (mSource.state == Place::Missing &&
      !(mEditing && p.sourceRemote == mPlan.sourceRemote && p.sourcePath == mPlan.sourcePath)) {
    return fail(tr("The folder under From was not found. Choose another one."));
  }
  p.targets.clear();
  for (int i = 0; i < mDests.size() && !(p.twoWay && i > 0); ++i) {
    if (mDests[i]->chosen) {
      p.targets << Mirror::Target{mDests[i]->remote, mDests[i]->path};
    }
  }
  if (p.targets.isEmpty()) {
    return fail(tr("Choose where the copy goes, under To."));
  }
  QList<Mirror::Target> sides = p.targets;
  sides.prepend({p.sourceRemote, p.sourcePath});
  for (int i = 0; i < sides.size(); ++i) {
    const Mirror::Target &t = sides[i];
    if (t.local()) {
      continue;
    }
    if (!mRemotes.contains(t.remote)) {
      return fail(tr("%1 is no longer configured. Choose another folder.").arg(t.remote));
    }
    if (t.path.isEmpty() && (i > 0 || p.twoWay) && Mirror::bucketStorage(mRemotes.value(t.remote))) {
      return fail(tr("Files can't be kept at the top level of %1. Choose a folder in it.").arg(t.remote));
    }
  }
  QString err;
  p.exclude = Mirror::cleanExcludes(mExclude->toPlainText().split('\n'), &err);
  if (!err.isEmpty()) {
    return fail(err);
  }
  p.mode = mode();
  p.exportGoogleDocs = !mDocs->isHidden() && mDocs->isChecked();
  err = Mirror::validate(p, mAll);
  if (!err.isEmpty()) {
    return fail(err);
  }
  const QString chain = Mirror::feedsOtherMirror(p, mAll);
  if (!chain.isEmpty() &&
      !Theme::confirm(this, tr("Mirror"), tr("Write into another mirror's source?"), chain,
                      tr("Save anyway"), tr("Go back"))) {
    return;
  }
  mPlan = p;
  accept();
}
