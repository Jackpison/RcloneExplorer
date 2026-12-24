#include "explain_box.h"

#include "theme.h"
#include "utils.h"

ExplainBox::ExplainBox(QWidget *parent) : QFrame(parent) {
  setObjectName("ExplainBox");
  mGrid = new QGridLayout(this);
  mGrid->setContentsMargins(14, 10, 14, 10);
  mGrid->setHorizontalSpacing(10);
  mGrid->setVerticalSpacing(6);
  mGrid->setColumnStretch(1, 1);
  mGrid->setRowStretch(100, 1); // spare height goes below the lines
  QObject::connect(Theme::notifier(), &Theme::Notifier::changed, this, [this]() { paintIcons(); });
}

void ExplainBox::setLines(const QList<Line> &lines) {
  mLines = lines;
  while (mRows.size() < lines.size()) {
    Row r{new QLabel, new QLabel};
    Theme::showOutsideText(r.text);
    const int at = int(mRows.size());
    mGrid->addWidget(r.icon, at, 0, Qt::AlignTop);
    mGrid->addWidget(r.text, at, 1);
    mRows << r;
  }
  for (int i = 0; i < mRows.size(); ++i) {
    const bool used = i < lines.size();
    if (used) {
      mRows[i].text->setText(lines[i].text);
    }
    mRows[i].icon->setVisible(used);
    mRows[i].text->setVisible(used);
  }
  paintIcons();
  if (isVisible()) {
    fitDialog();
  }
}

void ExplainBox::showEvent(QShowEvent *e) {
  QFrame::showEvent(e);
  fitDialog();
}

// Qt opens a window at most two thirds of the screen high, and then squeezes
// the fields below a text that wraps.
void ExplainBox::fitDialog() {
  auto *dialog = qobject_cast<QDialog *>(window());
  if (dialog && dialog->layout()) {
    FitDialogHeight(dialog);
  }
}

void ExplainBox::reserveLines(int count) {
  QLabel probe(QStringLiteral("Mg"), this);
  probe.ensurePolished(); // the font of the theme
  const QMargins m = mGrid->contentsMargins();
  setMinimumHeight(m.top() + m.bottom() + count * qMax(16, probe.sizeHint().height()) +
                   (count - 1) * mGrid->verticalSpacing());
}

void ExplainBox::paintIcons() {
  for (int i = 0; i < mLines.size(); ++i) {
    mRows[i].icon->setPixmap(Theme::icon(mLines[i].icon, Theme::color("accentText"))
                                 .pixmap(QSize(16, 16), devicePixelRatioF()));
  }
}
