#pragma once

#include "pch.h"

#include <functional>

// A private `rclone rcd` for one window: it listens on 127.0.0.1 only, on a
// port the system picks, and only answers requests that carry a random user
// and password made here. Those reach rclone in its environment, never on the
// command line. Requests never wait on the window: answers come back through
// the callbacks.
class RcloneRc : public QObject {
  Q_OBJECT

public:
  explicit RcloneRc(QObject *parent = nullptr);
  ~RcloneRc() override;

  // Options for rclone itself, given before start().
  void setExtraArguments(const QStringList &args) { mExtraArgs = args; }

  void start();
  void restart();
  bool isReady() const { return mPort > 0; }

  // `done(answer, error)`: `error` is set when rclone could not be reached or
  // its answer was not JSON. rclone's own errors come in `answer["error"]`.
  // `timeoutMs` 0 waits for as long as the request takes (a browser sign-in).
  using Done = std::function<void(const QJsonObject &answer, const QString &error)>;
  QNetworkReply *call(const QString &path, const QJsonObject &body, Done done,
                      int timeoutMs = 30000);

  // Stops rclone; requests still waiting are cancelled (their callbacks are not called).
  void stop();
  // The same, but rclone is asked first and gets a few seconds (Linux: it
  // then unmounts what it had mounted). For quitting: this waits for it.
  void stopGently(int waitMs = 5000);

signals:
  void ready();
  void failed(const QString &error);
  // rclone's sign-in page on this computer, when it shows one;
  // `opened`: false when rclone could not open the browser itself
  void signInLink(const QString &url, bool opened);

private:
  QProcess *mProcess = nullptr;
  QNetworkAccessManager *mNet = nullptr;
  QStringList mExtraArgs;
  QString mUser;
  QString mPass;
  int mPort = 0;
  int mGeneration = 0;
  QByteArray mLog;          // stderr not yet read as lines
  QStringList mLastLines;   // for the error shown when rclone stops early
  QList<QPointer<QNetworkReply>> mReplies;

  void readLog(bool flush = false);
};
