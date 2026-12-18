#include "progress_dialog.h"
#include "theme.h"

ProgressDialog::ProgressDialog(const QString &title, const QString &operation,
                               const QString &message, QProcess *process,
                               QWidget *parent, bool close, bool trim)
    : QDialog(parent) {
  ui.setupUi(this);
  setMinimumWidth(460);
  resize(width(), 0);

  setWindowTitle(title);
  ui.labelOperation->setText(operation);
  ui.labelInfo->setTextFormat(Qt::PlainText); // holds remote paths
  ui.labelInfo->setText(message);

  ui.output->setVisible(false);
  ui.output->setMaximumBlockCount(20000); // a huge folder tree keeps its newest lines

  QObject::connect(ui.buttonBox, &QDialogButtonBox::rejected, this,
                   &QDialog::reject);

  QObject::connect(ui.buttonShowOutput, &QPushButton::toggled, this,
                   [=, this](bool checked) {
                     ui.output->setVisible(checked);
                     ui.buttonShowOutput->setArrowType(
                         checked ? Qt::DownArrow : Qt::RightArrow);
                     if (checked) {
                       // the dialog starts at its minimum height; give the
                       // log real room instead of squeezing it
                       ui.output->setMinimumHeight(260);
                       resize(qMax(width(), 680), qMax(height(), 440));
                     } else {
                       ui.output->setMinimumHeight(0);
                       adjustSize();
                     }
                   });

  auto decodeUtf8 = [this](const QByteArray &chunk, bool flush) {
    mPendingUtf8.append(chunk);
    int validEnd = int(mPendingUtf8.size());
    if (!flush && validEnd > 0) {
      int cont = 0;
      int idx = validEnd - 1;
      while (idx >= 0 && cont < 3 &&
             (static_cast<unsigned char>(mPendingUtf8[idx]) & 0xC0) == 0x80) {
        ++cont;
        --idx;
      }
      if (idx >= 0) {
        const unsigned char lead = static_cast<unsigned char>(mPendingUtf8[idx]);
        int expected = 1;
        if ((lead & 0xE0) == 0xC0) {
          expected = 2;
        } else if ((lead & 0xF0) == 0xE0) {
          expected = 3;
        } else if ((lead & 0xF8) == 0xF0) {
          expected = 4;
        }
        if (expected > cont + 1) {
          validEnd = idx;
        }
      }
    }
    const QByteArray ready = mPendingUtf8.left(validEnd);
    mPendingUtf8.remove(0, validEnd);
    return QString::fromUtf8(ready);
  };
  auto handled = std::make_shared<bool>(false);
  auto onDone = [=, this](int code, QProcess::ExitStatus status, bool failedToStart) {
    if (*handled) {
      return;
    }
    *handled = true;
    const QString rest = decodeUtf8(process->readAll(), true);
    if (!rest.isEmpty()) {
      const QString shown = trim ? rest.trimmed() : rest;
      ui.output->appendPlainText(shown);
      emit outputAvailable(shown);
    }
    if (!failedToStart && status == QProcess::NormalExit && code == 0) {
      if (close) {
        emit accept();
      }
    } else {
      if (failedToStart) {
        ui.output->appendPlainText(tr("rclone could not be started."));
      }
      ui.buttonShowOutput->setChecked(true);
      ui.buttonBox->setEnabled(true);
    }
  };

  QObject::connect(process, &QProcess::errorOccurred, this,
                   [onDone](QProcess::ProcessError e) {
                     if (e == QProcess::FailedToStart) {
                       onDone(-1, QProcess::NormalExit, true);
                     }
                   });
  QObject::connect(process,
                   static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(
                       &QProcess::finished),
                   this, [onDone](int code, QProcess::ExitStatus status) {
                     onDone(code, status, false);
                   });

  QObject::connect(process, &QProcess::readyRead, this, [=, this]() {
    QString output = decodeUtf8(process->readAll(), false);
    if (output.isEmpty()) {
      return;
    }
    if (trim) {
      output = output.trimmed();
    }
    ui.output->appendPlainText(output);
    emit outputAvailable(output);
  });

  process->setProcessChannelMode(QProcess::MergedChannels);
  process->start(QIODevice::ReadOnly);
}

ProgressDialog::~ProgressDialog() {}

void ProgressDialog::expand() { ui.buttonShowOutput->setChecked(true); }

void ProgressDialog::allowToClose() { ui.buttonBox->setEnabled(true); }
//
// QString ProgressDialog::getOutput() const
//{
//    return ui.output->toPlainText();
//}
