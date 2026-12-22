#include "mirror_place.h"
#include "theme.h"

MirrorPlaceBox::MirrorPlaceBox(bool twoLines, QWidget *parent) : QWidget(parent) {
  setObjectName("MirrorBox");
  setAttribute(Qt::WA_StyledBackground);
  auto *h = new QHBoxLayout(this);
  h->setContentsMargins(14, 10, 14, 10);
  h->setSpacing(12);
  mIcon = new QLabel;
  h->addWidget(mIcon);
  auto *texts = new QVBoxLayout;
  texts->setSpacing(1);
  texts->addStretch(1); // centred next to several destinations
  mName = new QLabel;
  mName->setTextFormat(Qt::PlainText); // remote names are shown as typed
  mName->setObjectName("MirrorPlace");
  mWhere = new ElidedLabel; // long paths are shortened in the middle
  mInfo = new ElidedLabel;
  for (ElidedLabel *l : {mWhere, mInfo}) {
    l->setTextFormat(Qt::PlainText);
    l->setAutoToolTip(true);
    l->setProperty("secondary", true);
  }
  if (twoLines) {
    texts->addWidget(mName);
    texts->addWidget(mWhere);
    mInfo->setParent(this);
    mInfo->hide();
  } else {
    auto *line = new QHBoxLayout;
    line->setSpacing(6);
    line->addWidget(mName);
    line->addWidget(mWhere, 1);
    texts->addLayout(line);
    texts->addWidget(mInfo);
  }
  texts->addStretch(1);
  h->addLayout(texts, 1);
}

void MirrorPlaceBox::setPlace(const QString &type, const QString &name, const QString &where) {
  mIcon->setPixmap((type.isEmpty() ? Theme::icon("folder", Theme::color("text3"))
                                   : Theme::remoteIcon(type)).pixmap(30, 30));
  mName->setText(name);
  mWhere->setText(where);
}

QString MirrorPlaceBox::folderText(const QString &remote, const QString &path) {
  return remote.isEmpty() ? QDir::toNativeSeparators(path)
         : path.isEmpty() ? tr("Everything")
                          : path;
}

MirrorArrow::MirrorArrow(bool both, QWidget *parent) : QLabel(parent), mBoth(both) {
  setObjectName("MirrorArrow");
  setFixedSize(36, 36);
  setAlignment(Qt::AlignCenter);
  setProperty("both", both);
  draw();
}

void MirrorArrow::setBoth(bool both) {
  if (both == mBoth) {
    return;
  }
  mBoth = both;
  setProperty("both", both);
  style()->unpolish(this);
  style()->polish(this);
  draw();
}

void MirrorArrow::setDown(bool down) {
  if (down != mDown) {
    mDown = down;
    draw();
  }
}

void MirrorArrow::draw() {
  setAccessibleName(mBoth ? tr("Both ways") : tr("One way"));
  setToolTip(mBoth ? tr("Both ways: a change on either side goes to the other")
                   : tr("One way: the second folder follows the first"));
  const QPixmap p = Theme::icon(mBoth ? "transfers" : "forward",
                                mBoth ? QColor("#1A1405") : Theme::color("text2"))
                        .pixmap(20, 20);
  setPixmap(mDown ? p.transformed(QTransform().rotate(90)) : p);
}
