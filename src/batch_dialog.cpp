#include "batch_dialog.h"
#include "utils.h"

BatchDialog::BatchDialog(const QString &title, const QString &verb,
                         const QList<Step> &steps, QWidget *parent)
    : QDialog(parent), mSteps(steps), mVerb(verb) {
  setWindowTitle(title);
  setMinimumWidth(460);
  auto *v = new QVBoxLayout(this);
  v->setSpacing(10);
  mText = new QLabel;
  mText->setTextFormat(Qt::PlainText);
  v->addWidget(mText);
  mItem = new QLabel;
  mItem->setTextFormat(Qt::PlainText); // file names are never markup
  mItem->setProperty("secondary", true);
  mItem->setWordWrap(true);
  v->addWidget(mItem);
  mBar = new QProgressBar;
  mBar->setRange(0, int(mSteps.size()));
  mBar->setTextVisible(false);
  v->addWidget(mBar);
  mError = new QPlainTextEdit;
  mError->setReadOnly(true);
  mError->setMinimumHeight(120);
  mError->hide();
  v->addWidget(mError);
  auto *row = new QHBoxLayout;
  row->addStretch(1);
  mButton = new QPushButton(tr("Cancel"));
  mButton->setAutoDefault(false);
  row->addWidget(mButton);
  v->addLayout(row);
  QObject::connect(mButton, &QPushButton::clicked, this, &BatchDialog::reject);
  QTimer::singleShot(0, this, &BatchDialog::startNext);
}

BatchDialog::~BatchDialog() {
  if (mProcess) {
    // closed while an item is still being worked on (the app is quitting):
    // that one rclone run is stopped
    mProcess->disconnect(this);
    mProcess->kill();
    mProcess->waitForFinished(2000);
    delete mProcess;
  }
}

void BatchDialog::reject() {
  if (mProcess && !mCancelled) {
    // let the item being worked on finish: stopping a move half-way would
    // leave it in two places
    mCancelled = true;
    mButton->setEnabled(false);
    mText->setText(tr("Stopping after this item…"));
    return;
  }
  if (mProcess) {
    return; // still finishing the current item
  }
  QDialog::reject();
}

void BatchDialog::startNext() {
  if (mCancelled) {
    QDialog::reject();
    return;
  }
  if (mDone >= mSteps.size()) {
    accept();
    return;
  }
  const Step &step = mSteps[mDone];
  mText->setText(tr("%1 %2 of %3…").arg(mVerb).arg(mDone + 1).arg(mSteps.size()));
  mItem->setText(step.label);
  mBar->setValue(mDone);

  mProcess = new QProcess(this);
  QProcess *proc = mProcess;
  auto outputBuf = std::make_shared<QByteArray>();
  auto handled = std::make_shared<bool>(false);
  mProcess->setProcessChannelMode(QProcess::MergedChannels);
  UseRclonePassword(mProcess);
  QObject::connect(proc, &QProcess::readyRead, this, [proc, outputBuf]() {
    outputBuf->append(proc->readAll());
    constexpr qint64 kMaxOutput = 128 * 1024;
    if (outputBuf->size() > kMaxOutput) {
      *outputBuf = outputBuf->right(kMaxOutput);
    }
  });
  QObject::connect(proc, &QProcess::finished, this,
                   [this, proc, outputBuf, handled](int code, QProcess::ExitStatus st) {
                     if (*handled) {
                       return;
                     }
                     *handled = true;
                     outputBuf->append(proc->readAll());
                     const bool failedToStart = proc->error() == QProcess::FailedToStart;
                     if (mProcess == proc) {
                       mProcess = nullptr;
                     }
                     proc->deleteLater();
                     if (code != 0 || st != QProcess::NormalExit || failedToStart) {
                       fail(failedToStart ? tr("rclone could not be started.")
                                          : QString::fromUtf8(*outputBuf));
                       return;
                     }
                     ++mDone;
                     startNext();
                   });
  QObject::connect(proc, &QProcess::errorOccurred, this,
                   [this, proc, handled](QProcess::ProcessError e) {
                     if (e == QProcess::FailedToStart && !*handled) {
                       *handled = true;
                       if (mProcess == proc) {
                         mProcess = nullptr;
                       }
                       proc->deleteLater();
                       fail(tr("rclone could not be started."));
                     }
                   });
  mProcess->start(GetRclone(), GetRcloneConf() + GetDriveSharedWithMe() +
                                   GetDefaultRcloneOptionsList() + step.args,
                  QIODevice::ReadOnly);
}

void BatchDialog::fail(const QString &output) {
  mBar->setValue(mDone);
  mText->setText(mDone == 0 ? tr("This could not be done.")
                            : tr("Stopped after %n item(s).", nullptr, mDone));
  if (mDone < mSteps.size()) {
    mItem->setText(tr("Failed on: %1").arg(mSteps[mDone].label));
  }
  mError->setPlainText(output.trimmed());
  mError->show();
  mCancelled = true; // closing now is allowed
  mButton->setEnabled(true);
  mButton->setText(tr("Close"));
}
