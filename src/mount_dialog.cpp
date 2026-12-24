#include "mount_dialog.h"
#include "explain_box.h"
#include "theme.h"
#include "utils.h"

#if defined(Q_OS_WIN)
namespace {
// First drive letter (from Z down) that is not in use.
QString freeDriveLetter() {
  for (char c = 'Z'; c >= 'D'; --c) {
    const QString drive = QString("%1:/").arg(QChar(c));
    if (!QDir(drive).exists()) {
      return QString("%1:").arg(QChar(c));
    }
  }
  return "Z:";
}
} // namespace
#endif

MountDialog::MountDialog(const QString &remote, QWidget *parent)
    : QDialog(parent) {
  setWindowTitle(tr("Mount %1").arg(remote));
  setMinimumWidth(560);

  auto settings = GetSettings();
  auto *form = new QFormLayout;
  form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

  mPath = new QLineEdit;
#if defined(Q_OS_WIN)
  mPath->setText(freeDriveLetter());
  mPath->setToolTip(tr("A free drive letter, for example Z:"));
  form->addRow(tr("Drive"), mPath);
#else
  mPath->setPlaceholderText(tr("An empty folder"));
  auto *browse = new QToolButton;
  browse->setText(tr("Browse…"));
  QObject::connect(browse, &QToolButton::clicked, this, [this, remote]() {
    const QString dir = QFileDialog::getExistingDirectory(
        this, tr("Mount %1").arg(remote), mPath->text());
    if (!dir.isEmpty()) {
      mPath->setText(dir);
    }
  });
  auto *row = new QHBoxLayout;
  row->addWidget(mPath, 1);
  row->addWidget(browse);
  form->addRow(tr("Mount point"), row);
#endif

  mCache = new QComboBox;
  mCache->addItem(tr("Writes (recommended)"), "writes");
  mCache->addItem(tr("Full (best for apps and media players)"), "full");
  mCache->addItem(tr("Minimal"), "minimal");
  mCache->addItem(tr("Off (read-mostly, files cannot be edited in place)"),
                  "off");
  mCache->setToolTip(
      tr("Which files rclone keeps in a local cache. Without caching, many "
         "programs cannot save to the mount.\nWrites: files you change are "
         "cached.\nFull: everything you open is cached."));
  const int ci = mCache->findData(
      settings->value("Mount/cacheMode", "writes").toString());
  mCache->setCurrentIndex(ci >= 0 ? ci : 0);
  form->addRow(tr("Cache"), mCache);

  mReadOnly = new QCheckBox(tr("Read-only"));
  mReadOnly->setChecked(settings->value("Mount/readOnly", false).toBool());
  form->addRow(QString(), mReadOnly);

#if defined(Q_OS_WIN)
  mVolume = new QLineEdit(settings->value("Mount/volumeName").toString());
  mVolume->setPlaceholderText(tr("Shown in File Explorer (optional)"));
  form->addRow(tr("Drive name"), mVolume);
#endif

  mExtra = new QLineEdit(settings->value("Mount/extra").toString());
  mExtra->setPlaceholderText(tr("Other rclone options (optional)"));
  form->addRow(tr("More options"), mExtra);

  mRemount = new QCheckBox(tr("Mount again when Rclone Explorer starts"));
  mRemount->setToolTip(
      tr("Also after a restart. Unmounting it here stops this."));
  mRemount->setChecked(settings->value("Mount/remount", true).toBool());
  form->addRow(QString(), mRemount);

  auto *buttons =
      new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(tr("Mount"));
  QObject::connect(buttons, &QDialogButtonBox::accepted, this,
                   &MountDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, this,
                   &QDialog::reject);

  auto *layout = new QVBoxLayout(this);
  auto *explain = new ExplainBox;
  auto lines = [this, explain, name = remote.section(':', 0, 0)]() {
    explain->setLines({
#if defined(Q_OS_WIN)
        {"mount", tr("%1 opens as a drive in File Explorer and in any program.").arg(name)},
#else
        {"mount", tr("%1 opens as a folder in any program.").arg(name)},
#endif
        {"download", tr("Files are downloaded when you open them.")},
        {"info", mRemount->isChecked()
                     ? tr("It is there while Rclone Explorer runs, and comes back at the next start.")
                     : tr("It is there while Rclone Explorer runs.")}});
  };
  lines();
  QObject::connect(mRemount, &QCheckBox::toggled, explain, lines);
  layout->addWidget(explain);
#if defined(Q_OS_WIN)
  // without WinFsp rclone cannot make a drive letter: say so before Mount
  if (!WinFspInstalled()) {
    auto *note = new QLabel(
        tr("WinFsp isn't installed, and Windows needs it to mount a drive. "
           "<a href=\"%1\">Download WinFsp</a>, install it, then open this "
           "window again.").arg(WinFspUrl));
    note->setProperty("status", "error");
    note->setWordWrap(true);
    note->setTextFormat(Qt::RichText);
    note->setOpenExternalLinks(true);
    layout->addWidget(note);
    buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
  }
#endif
  layout->addLayout(form);
  layout->addWidget(buttons);
}

bool MountDialog::remount() const { return mRemount->isChecked(); }

RcloneCommands::MountOptions MountDialog::options() const {
  RcloneCommands::MountOptions o;
  o.cacheMode = mCache->currentData().toString();
  o.readOnly = mReadOnly->isChecked();
  o.volumeName = mVolume ? mVolume->text() : QString();
  o.extra = mExtra->text();
  return o;
}

void MountDialog::accept() {
  QString target = mPath->text().trimmed();
#if defined(Q_OS_WIN)
  // "z", "Z:" and "Z:\" all mean the drive Z:
  static const QRegularExpression drive(R"(^([A-Za-z]):?[\\/]?$)");
  const auto m = drive.match(target);
  if (!m.hasMatch()) {
    QMessageBox::warning(this, windowTitle(),
                         tr("Enter a drive letter such as Z:"));
    return;
  }
  target = m.captured(1).toUpper() + ":";
  if (QDir(target + "/").exists()) {
    QMessageBox::warning(this, windowTitle(),
                         tr("Drive %1 is already in use. Choose another "
                            "letter.").arg(target));
    return;
  }
#else
  if (target.isEmpty()) {
    QMessageBox::warning(this, windowTitle(),
                         tr("Choose the folder to mount into."));
    return;
  }
#endif
  mTarget = target;

  auto settings = GetSettings();
  settings->setValue("Mount/cacheMode", mCache->currentData());
  settings->setValue("Mount/readOnly", mReadOnly->isChecked());
  if (mVolume) {
    settings->setValue("Mount/volumeName", mVolume->text());
  }
  settings->setValue("Mount/extra", mExtra->text());
  settings->setValue("Mount/remount", mRemount->isChecked());
  QDialog::accept();
}
