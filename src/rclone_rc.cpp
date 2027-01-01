#include "rclone_rc.h"
#include "remote_setup.h"
#include "utils.h"
#include "vault_guard.h"

RcloneRc::RcloneRc(QObject *parent) : QObject(parent), mNet(new QNetworkAccessManager(this)) {
  // 127.0.0.1 must never go through a proxy set for the system
  mNet->setProxy(QNetworkProxy::NoProxy);
  mUser = QStringLiteral("rclone-explorer");
  mPass = QUuid::createUuid().toString(QUuid::WithoutBraces) +
          QUuid::createUuid().toString(QUuid::WithoutBraces);
}

RcloneRc::~RcloneRc() { stop(); }

void RcloneRc::start() {
  if (mProcess) {
    return;
  }
  mProcess = new QProcess(this);
  mProcess->setProcessChannelMode(QProcess::SeparateChannels);
  mProcess->setStandardOutputFile(QProcess::nullDevice());
  UseRclonePassword(mProcess); // an encrypted rclone.conf
  QProcessEnvironment env = mProcess->processEnvironment().isEmpty()
                                ? QProcessEnvironment::systemEnvironment()
                                : mProcess->processEnvironment();
  env.insert("RCLONE_RC_USER", mUser);
  env.insert("RCLONE_RC_PASS", mPass);
#ifdef Q_OS_MACOS
  // For a remote that is a folder on this Mac rclone clones files right to their
  // name. A vault's folder that is listed at that moment keeps the size the file
  // had then (0, or a part), and Cryptomator hangs. Without, it copies to a
  // temporary name first, as on other systems.
  env.insert("RCLONE_LOCAL_NO_CLONE", "true");
#endif
  mProcess->setProcessEnvironment(env);
  VaultGuard::endWithApp(mProcess); // it may hold an open vault

  QObject::connect(mProcess, &QProcess::readyReadStandardError, this,
                   [this]() { readLog(false); });
  QObject::connect(mProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      if (mProcess) {
        QProcess *p = mProcess;
        mProcess = nullptr;
        p->disconnect(this);
        p->deleteLater();
      }
      mPort = 0;
      emit failed(tr("rclone could not be started. Check its location in Settings."));
    }
  });
  QObject::connect(mProcess, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
    QPointer<RcloneRc> self(this);
    QPointer<QProcess> proc(mProcess);
    readLog(true);
    if (!self || self->mProcess != proc) {
      return;
    }
    const bool wasReady = mPort > 0;
    mPort = 0;
    if (mProcess) {
      mProcess->deleteLater();
      mProcess = nullptr;
    }
    QString why = mLastLines.join('\n').trimmed();
    if (why.isEmpty()) {
      why = tr("rclone stopped.");
    }
    emit failed(wasReady ? tr("rclone stopped unexpectedly.\n\n%1").arg(why) : why);
  });

  QStringList args;
  args << "rcd" << "--rc-addr" << "127.0.0.1:0" << "--ask-password=false";
  args << mExtraArgs << GetRcloneConf();
  mProcess->start(GetRclone(), args, QIODevice::ReadOnly);
}

void RcloneRc::restart() {
  stop();
  mLog.clear();
  mLastLines.clear();
  start();
}

void RcloneRc::readLog(bool flush) {
  if (!mProcess) {
    return;
  }
  QPointer<RcloneRc> self(this);
  QPointer<QProcess> proc(mProcess);
  mLog += mProcess->readAllStandardError();
  while (true) {
    const int nl = mLog.indexOf('\n');
    if (nl < 0 && !(flush && !mLog.isEmpty())) {
      break;
    }
    const QString line = QString::fromUtf8(nl >= 0 ? mLog.left(nl) : mLog).trimmed();
    if (nl >= 0) {
      mLog.remove(0, nl + 1);
    } else {
      mLog.clear();
    }
    if (line.isEmpty()) {
      continue;
    }
    // rclone's log lines start with the date and time; keep the message
    static const QRegularExpression stamp(
        QStringLiteral("^\\d{4}/\\d\\d/\\d\\d \\d\\d:\\d\\d:\\d\\d\\s+"));
    QString message = line;
    message.remove(stamp);
    mLastLines << message;
    while (mLastLines.size() > 6) {
      mLastLines.removeFirst();
    }
    if (mPort == 0) {
      static const QRegularExpression serving(
          QStringLiteral("Serving remote control on http://127\\.0\\.0\\.1:(\\d{1,5})/"));
      const QRegularExpressionMatch m = serving.match(line);
      if (m.hasMatch()) {
        const int port = m.captured(1).toInt();
        if (port > 0 && port < 65536) {
          mPort = port;
          emit ready();
          if (!self || self->mProcess != proc) {
            return;
          }
        }
      }
    }
    const QString link = RemoteSetup::signInLink(line);
    if (!link.isEmpty()) {
      emit signInLink(link, !line.contains(QLatin1String("Failed to open browser")));
      if (!self || self->mProcess != proc) {
        return;
      }
    }
  }
  if (mLog.size() > 64 * 1024) {
    mLog.clear(); // a line with no end: not something to keep
  }
}

QNetworkReply *RcloneRc::call(const QString &path, const QJsonObject &body, Done done,
                              int timeoutMs) {
  const int gen = mGeneration;
  if (mPort <= 0) {
    QTimer::singleShot(0, this, [this, gen, done]() {
      if (gen == mGeneration) {
        done({}, tr("rclone is not running."));
      }
    });
    return nullptr;
  }
  QString cleanPath = path;
  while (cleanPath.startsWith('/')) {
    cleanPath.remove(0, 1);
  }
  QNetworkRequest req(QUrl(QStringLiteral("http://127.0.0.1:%1/%2").arg(mPort).arg(cleanPath)));
  req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  req.setRawHeader("Authorization",
                   "Basic " + (mUser + ":" + mPass).toUtf8().toBase64());
  req.setTransferTimeout(timeoutMs);
  req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                   QNetworkRequest::ManualRedirectPolicy);
  QNetworkReply *reply = mNet->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
  mReplies << reply;
  QObject::connect(reply, &QNetworkReply::finished, this, [this, reply, done, gen]() {
    mReplies.removeAll(reply);
    reply->deleteLater();
    if (gen != mGeneration || reply->property("cancelled").toBool()) {
      return; // stopped on purpose
    }
    const int httpStatus =
        reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray data = reply->readAll();
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &pe);
    if (pe.error == QJsonParseError::NoError && doc.isObject()) {
      const QJsonObject obj = doc.object();
      // rclone returns its own error JSON ({"error": "..."}) with HTTP 500;
      // only pass non-2xx responses as answers when they carry "error".
      if (httpStatus >= 400 && !obj.contains(QLatin1String("error"))) {
        done({}, tr("rclone returned HTTP %1.").arg(httpStatus));
        return;
      }
      done(obj, QString()); // rclone's errors are in the JSON
      return;
    }
    if (reply->error() == QNetworkReply::OperationCanceledError ||
        reply->error() == QNetworkReply::TimeoutError) {
      done({}, tr("No answer in time. The server or service did not respond."));
    } else if (reply->error() == QNetworkReply::RemoteHostClosedError ||
               reply->error() == QNetworkReply::ConnectionRefusedError) {
      done({}, tr("rclone stopped unexpectedly."));
    } else if (reply->error() != QNetworkReply::NoError) {
      done({}, tr("Could not reach rclone: %1").arg(reply->errorString()));
    } else {
      done({}, tr("rclone's answer could not be read."));
    }
  });
  return reply;
}

void RcloneRc::stop() {
  ++mGeneration;
  const auto replies = mReplies;
  mReplies.clear();
  for (const QPointer<QNetworkReply> &r : replies) {
    if (r) {
      r->setProperty("cancelled", true);
      r->abort();
    }
  }
  if (mProcess) {
    QProcess *p = mProcess;
    mProcess = nullptr;
    mPort = 0;
    p->disconnect(this);
    if (p->state() != QProcess::NotRunning) {
      p->kill();
      p->waitForFinished(2000);
    }
    p->deleteLater();
  }
}

void RcloneRc::stopGently(int waitMs) {
#ifndef Q_OS_WIN // where terminate() does nothing to a program without a window
  if (mProcess && mProcess->state() != QProcess::NotRunning) {
    QObject::disconnect(mProcess, nullptr, this, nullptr);
    mProcess->terminate();
    mProcess->waitForFinished(waitMs);
  }
#else
  Q_UNUSED(waitMs);
#endif
  stop();
}
