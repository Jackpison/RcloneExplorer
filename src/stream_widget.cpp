#include "stream_widget.h"
#include "theme.h"

StreamWidget::StreamWidget(QProcess *rclone, QProcess *player,
                           const QString &remote, const QString &stream,
                           QWidget *parent)
    : QWidget(parent), mRclone(rclone), mPlayer(player) {
  ui.setupUi(this);
  ui.output->setMaximumBlockCount(5000);
  setAttribute(Qt::WA_StyledBackground);

  ui.remote->setText(remote);
  ui.stream->setText(stream);
  ui.info->setTextFormat(Qt::PlainText); // names may hold < or &
  // a long folder is shortened in the middle (full text as a tooltip),
  // so the close button stays on the card
  ui.info->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  ui.info->setAutoToolTip(true);
  ui.info->setText(remote);

  ui.details->setVisible(false);

  ui.output->setVisible(false);

  QObject::connect(
      ui.showDetails, &QToolButton::toggled, this, [=, this](bool checked) {
        ui.details->setVisible(checked);
        ui.showDetails->setArrowType(checked ? Qt::DownArrow : Qt::RightArrow);
      });

  QObject::connect(
      ui.showOutput, &QToolButton::toggled, this, [=, this](bool checked) {
        ui.output->setVisible(checked);
        ui.showOutput->setArrowType(checked ? Qt::DownArrow : Qt::RightArrow);
      });

  ui.cancel->setIcon(
      Theme::icon("close"));

  QObject::connect(ui.cancel, &QToolButton::clicked, this, [=, this]() {
    if (mRunning) {
      if (Theme::confirm(this, tr("Stream"), tr("Stop this stream?"),
                         tr("%1 is still streaming.").arg(remote),
                         tr("Stop stream"), tr("Keep streaming"))) {
        cancel();
      }
    } else {
      ui.cancel->setEnabled(false);
      emitClosedOnce();
    }
  });

  QObject::connect(mRclone, &QProcess::readyReadStandardError, this, [=, this]() {
    if (!mRclone) {
      return;
    }
    mRclone->setReadChannel(QProcess::StandardError);
    while (mRclone->canReadLine()) {
      ui.output->appendPlainText(QString::fromUtf8(mRclone->readLine()).trimmed());
    }
  });

  auto finish = [=, this]() {
    if (!mRunning) {
      return;
    }
    mRunning = false;
    Theme::withdrawQuestion(this);
    if (mRclone) {
      const QByteArray rest = mRclone->readAllStandardError().trimmed();
      if (!rest.isEmpty()) {
        ui.output->appendPlainText(QString::fromUtf8(rest));
      }
      mRclone->deleteLater();
    }
    ui.cancel->setEnabled(false);
    emit finished();
    emitClosedOnce();
  };

  QObject::connect(mRclone, &QProcess::errorOccurred, this,
                   [finish](QProcess::ProcessError e) {
                     if (e == QProcess::FailedToStart) {
                       finish();
                     }
                   });

  QObject::connect(mRclone,
                   static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(
                       &QProcess::finished),
                   this, [finish](int, QProcess::ExitStatus) { finish(); });

  Theme::setStatus(ui.showDetails, "running");
  ui.showDetails->setText("Streaming");
}

StreamWidget::~StreamWidget() {}

void StreamWidget::emitClosedOnce() {
  if (!mClosed) {
    mClosed = true;
    emit closed();
  }
}

void StreamWidget::cancel() {
  if (!mRunning) {
    return;
  }

  // the card closes once rclone has ended (see "finished")
  if (mPlayer && mPlayer->state() != QProcess::NotRunning) {
    mPlayer->terminate();
  }
  if (mRclone && mRclone->state() != QProcess::NotRunning) {
    mRclone->kill();
  }
}
