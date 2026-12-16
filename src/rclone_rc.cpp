#include "rclone_rc.h"
#include "remote_setup.h"
#include "utils.h"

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
  mProcess->setProcessEnvironment(env);

  QObject::connect(mProcess, &QProcess::readyReadStandardError, this, &RcloneRc::readLog);
  QObject::connect(mProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      emit failed(tr("rclone could not be started. Check its location in Preferences."));
    }
  });
  QObject::connect(mProcess, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
    readLog();
    const bool wasReady = mPort > 0;
    mPort = 0;
    QString why = mLastLines.join('\n').trimmed();
    if (why.isEmpty()) {
      why = tr("rclone stopped.");
    }
    emit failed(wasReady ? tr("rclone stopped unexpectedly.\n\n%1").arg(why) : why);
  });

  QStringList args;
  args << "rcd" << "--rc-addr" << "127.0.0.1:0" << "--ask-password=false";
  args << GetRcloneConf();
  mProcess->start(GetRclone(), args, QIODevice::ReadOnly);
}

void RcloneRc::restart() {
  stop();
  mLog.clear();
  mLastLines.clear();
  start();
}

void RcloneRc::readLog() {
  if (!mProcess) {
    return;
  }
  mLog += mProcess->readAllStandardError();
  int nl;
  while ((nl = mLog.indexOf('\n')) >= 0) {
    const QString line = QString::fromUtf8(mLog.left(nl)).trimmed();
    mLog.remove(0, nl + 1);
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
        }
      }
    }
    const QString link = RemoteSetup::signInLink(line);
    if (!link.isEmpty()) {
      emit signInLink(link, !line.contains(QLatin1String("Failed to open browser")));
    }
  }
  if (mLog.size() > 64 * 1024) {
    mLog.clear(); // a line with no end: not something to keep
  }
}

QNetworkReply *RcloneRc::call(const QString &path, const QJsonObject &body, Done done,
                              int timeoutMs) {
  if (mPort <= 0) {
    QTimer::singleShot(0, this, [done]() { done({}, tr("rclone is not running.")); });
    return nullptr;
  }
  QNetworkRequest req(QUrl(QStringLiteral("http://127.0.0.1:%1/%2").arg(mPort).arg(path)));
  req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
  req.setRawHeader("Authorization",
                   "Basic " + (mUser + ":" + mPass).toUtf8().toBase64());
  req.setTransferTimeout(timeoutMs);
  req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                   QNetworkRequest::ManualRedirectPolicy);
  QNetworkReply *reply = mNet->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
  mReplies << reply;
  QObject::connect(reply, &QNetworkReply::finished, this, [this, reply, done]() {
    mReplies.removeAll(reply);
    reply->deleteLater();
    if (reply->error() == QNetworkReply::OperationCanceledError &&
        reply->property("cancelled").toBool()) {
      return; // stopped on purpose
    }
    const QByteArray data = reply->readAll();
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &pe);
    if (pe.error == QJsonParseError::NoError && doc.isObject()) {
      done(doc.object(), QString()); // rclone's errors are in the JSON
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
