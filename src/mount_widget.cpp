#include "mount_widget.h"
#include "theme.h"
#include "utils.h"

MountWidget::MountWidget(QProcess *process, const QString &remote,
                         const QString &folder, QWidget *parent)
    : QWidget(parent), mProcess(process) {
  ui.setupUi(this);
  ui.output->setMaximumBlockCount(5000);
  setAttribute(Qt::WA_StyledBackground);

  ui.remote->setText(remote);
  ui.folder->setText(folder);
  ui.info->setTextFormat(Qt::PlainText); // names may hold < or &
  // a long folder is shortened in the middle (full text as a tooltip),
  // so the close button stays on the card
  ui.info->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  ui.info->setAutoToolTip(true);
  ui.info->setText(QString("%1 on %2").arg(remote, folder));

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
      if (Theme::confirm(this, tr("Unmount"),
#if defined(Q_OS_WIN)
                         tr("Unmount drive %1?").arg(folder),
                         tr("Programs using it will lose access to its files."),
#else
                         // the folder can be long: it goes below the question
                         tr("Unmount this folder?"),
                         ForMessage(folder) + "\n\n" +
                             tr("Programs using it will lose access to its files."),
#endif
                         tr("Unmount"), tr("Keep mounted"))) {
        cancel();
      }
    } else {
      ui.cancel->setEnabled(false);
      emitClosedOnce();
    }
  });

  QObject::connect(mProcess, &QProcess::readyRead, this, [=, this]() {
    if (!mProcess) {
      return;
    }
    while (mProcess->canReadLine()) {
      ui.output->appendPlainText(QString::fromUtf8(mProcess->readLine()).trimmed());
    }
  });

  auto finish = [=, this](int status, QProcess::ExitStatus exitStatus, bool failedToStart) {
    if (!mRunning) {
      return;
    }
    if (mProcess) {
      const QByteArray rest = mProcess->readAll().trimmed();
      if (!rest.isEmpty()) {
        ui.output->appendPlainText(QString::fromUtf8(rest));
      }
      mProcess->deleteLater();
    }
    mRunning = false;
    Theme::withdrawQuestion(this);
    const bool ok = !failedToStart && exitStatus == QProcess::NormalExit && status == 0;
    if (ok) {
      Theme::setStatus(ui.showDetails, "done");
      ui.showDetails->setText("Finished");
    } else {
      Theme::setStatus(ui.showDetails, "error");
      ui.showDetails->setText("Error");
      if (failedToStart) {
        ui.output->appendPlainText(tr("rclone could not be started."));
      }
      if (!mClosing) {
        QStringList lines = ui.output->toPlainText().split('\n', Qt::SkipEmptyParts);
        emit failed(lines.mid(qMax(0, lines.size() - 6)).join('\n'));
      }
    }
    ui.cancel->setToolTip("Close");
    emit finished();
    if (mClosing) {
      ui.cancel->setEnabled(false);
      emitClosedOnce(); // unmounted on request: the card goes away
    }
  };

  QObject::connect(mProcess, &QProcess::errorOccurred, this,
                   [finish](QProcess::ProcessError e) {
                     if (e == QProcess::FailedToStart) {
                       finish(-1, QProcess::NormalExit, true);
                     }
                   });

  QObject::connect(mProcess,
                   static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(
                       &QProcess::finished),
                   this, [finish](int status, QProcess::ExitStatus exitStatus) {
                     finish(status, exitStatus, false);
                   });

  Theme::setStatus(ui.showDetails, "running");
  ui.showDetails->setText("Mounted");
}

MountWidget::~MountWidget() {}

void MountWidget::emitClosedOnce() {
  if (!mClosed) {
    mClosed = true;
    emit closed();
  }
}

void MountWidget::cancel(bool wait) {
  if (!mRunning || (!wait && mClosing)) {
    return;
  }
  mClosing = true;

#if defined(Q_OS_WIN32)
  QProcess *p = new QProcess(this);
  QStringList args;
  args << "rc";
  args << "--url" << QString("http://127.0.0.1:%1/").arg(mRcPort);
  // requires rclone version at least 1.50
  args << "core/quit";

  UseRclonePassword(p);
  if (!mRcUser.isEmpty()) {
    // in the environment, not on the command line, where other programs on
    // this PC could read the password (RCLONE_USER/PASS mean --user/--pass)
    QProcessEnvironment env = p->processEnvironment().isEmpty()
                                  ? QProcessEnvironment::systemEnvironment()
                                  : p->processEnvironment();
    env.insert("RCLONE_USER", mRcUser);
    env.insert("RCLONE_PASS", mRcPass);
    p->setProcessEnvironment(env);
  }
  QObject::connect(p, &QProcess::errorOccurred, p, [p](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      p->deleteLater();
    }
  });
  QObject::connect(p,
                   static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(
                       &QProcess::finished),
                   p, &QObject::deleteLater);
  p->start(GetRclone(), args, QIODevice::ReadOnly);
#elif defined(Q_OS_MACOS)
  QProcess::startDetached("/sbin/umount", {ui.folder->text()});
#else
  // FUSE 3 systems (what the mount feature needs) only ship fusermount3
  const QString fusermount =
      QStandardPaths::findExecutable("fusermount3").isEmpty()
          ? QStringLiteral("fusermount")
          : QStringLiteral("fusermount3");
  QProcess::startDetached(fusermount, QStringList()
                                          << "-u" << ui.folder->text());
#endif

  // The card closes when the mount has ended. If the unmount is held up (a
  // program still uses the drive), rclone is asked to stop after 8 s and
  // stopped after 5 s more, without the window ever waiting for it.
  if (wait) {
    if (mProcess && mProcess->state() != QProcess::NotRunning) {
      if (!mProcess->waitForFinished(8000)) {
        mProcess->terminate();
        if (!mProcess->waitForFinished(5000)) {
          mProcess->kill();
          mProcess->waitForFinished(2000);
        }
      }
    }
    ui.cancel->setEnabled(false);
    emitClosedOnce();
    return;
  }
  QPointer<QProcess> proc = mProcess;
  QTimer::singleShot(8000, this, [proc]() {
    if (proc && proc->state() != QProcess::NotRunning) {
      proc->terminate();
    }
  });
  QTimer::singleShot(13000, this, [proc]() {
    if (proc && proc->state() != QProcess::NotRunning) {
      proc->kill();
    }
  });
}
