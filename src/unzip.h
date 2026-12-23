#pragma once

#include "pch.h"

// Unpacks a zip file with a program that comes with the system (Qt has no
// unzip of its own), without the window waiting for it. The folder is emptied
// first. `finished` comes once, not after cancel().
class Unzip : public QObject {
  Q_OBJECT

public:
  Unzip(const QString &zip, const QString &folder, QObject *parent = nullptr);
  void start() { attempt(0); }
  void cancel();

signals:
  void finished(bool ok);

private:
  void attempt(int number);

  QString mZip;
  QString mFolder;
  QPointer<QProcess> mProcess;
  bool mCancelled = false;
};
