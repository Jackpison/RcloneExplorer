#include "link_dialog.h"

#include "elided_label.h"
#include "link_download.h"
#include "theme.h"
#include "utils.h"

LinkDialog::LinkDialog(const QString &where, QWidget *parent) : QDialog(parent) {
  setWindowTitle(tr("Download from a link"));
  setMinimumWidth(520);
  auto *layout = new QVBoxLayout(this);
  layout->setSpacing(12);
  auto *info = new QLabel(tr("The file goes straight into this folder. You don't have to save it "
                             "on this computer first."));
  info->setWordWrap(true);
  info->setProperty("secondary", true);
  layout->addWidget(info);

  auto *form = new QFormLayout;
  form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
  mLink = new QLineEdit;
  mLink->setPlaceholderText(QStringLiteral("https://"));
  mLink->setClearButtonEnabled(true);
  form->addRow(tr("Link"), mLink);
  mName = new QLineEdit;
  mName->setPlaceholderText(tr("Leave empty to use the website's name for it"));
  form->addRow(tr("File name"), mName);
  auto *folder = new ElidedLabel(where);
  folder->setTextFormat(Qt::PlainText);
  folder->setAutoToolTip(true);
  form->addRow(tr("Save to"), folder);
  layout->addLayout(form);

  mProblem = new QLabel;
  mProblem->setWordWrap(true);
  Theme::setStatus(mProblem, "error");
  mProblem->hide();
  layout->addWidget(mProblem);

  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  QPushButton *ok = buttons->button(QDialogButtonBox::Ok);
  ok->setText(tr("Download"));
  ok->setEnabled(false);
  layout->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, this, &LinkDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  connect(mName, &QLineEdit::textEdited, this, [this](const QString &text) {
    mNameTyped = !text.isEmpty();
    showProblem(QString());
  });
  connect(mLink, &QLineEdit::textChanged, this, [this, ok](const QString &text) {
    ok->setEnabled(!text.trimmed().isEmpty());
    showProblem(QString());
    if (!mNameTyped) {
      mName->setText(LinkDownload::nameFrom(LinkDownload::parse(text)));
    }
  });
  // a link copied just before is most likely the one
  const QString copied = QGuiApplication::clipboard()->text().left(8192).trimmed();
  if (copied.startsWith(QLatin1String("http"), Qt::CaseInsensitive) &&
      LinkDownload::parse(copied).isValid()) {
    mLink->setText(copied);
    mLink->selectAll();
  }
  mLink->setFocus();
}

void LinkDialog::askForName(const QUrl &url) {
  mNeedsName = true;
  mLink->setText(QString::fromUtf8(url.toEncoded()));
  mLink->setCursorPosition(0);
  mName->setPlaceholderText(QString());
  mName->setFocus();
  showProblem(tr("The website gives no name for this file. Type one, like photo.jpg."));
}

void LinkDialog::showProblem(const QString &text) {
  mProblem->setText(text);
  mProblem->setVisible(!text.isEmpty());
  FitDialogHeight(this);
}

void LinkDialog::accept() {
  mUrl = LinkDownload::parse(mLink->text());
  if (!mUrl.isValid()) {
    showProblem(tr("This is not a web link. It starts with https:// or http://."));
    mLink->setFocus();
    return;
  }
  const QString typed = mName->text().trimmed();
  mFileName = CleanItemName(typed);
  if (mFileName.isEmpty() && !typed.isEmpty()) {
    showProblem(tr("A name can't contain / or \\, or be . or .."));
    mName->setFocus();
    return;
  }
  if (mFileName.isEmpty() && mNeedsName) {
    showProblem(tr("Type a name for the file first."));
    mName->setFocus();
    return;
  }
  QDialog::accept();
}
