#pragma once

#include "pch.h"

class Unzip;

// Cryptomator's own command-line tool: finds it, and downloads it when the
// user asks. The download must have exactly the checksum built into this app
// (see Vault::package) and is started once before it is kept, in the folder
// where the app also keeps its rclone.
class VaultTool : public QObject {
  Q_OBJECT

public:
  // Vaults need drives, which do not work inside the Flatpak sandbox, and the
  // Mac's way to show them is not built in yet.
  static bool isSupported();

  explicit VaultTool(QObject *parent = nullptr);
  ~VaultTool() override;

  // The program to use: the one chosen by the user, else the downloaded one.
  // Empty when there is none.
  static QString program();
  // Uses a program the user already has; an empty path goes back to our own.
  static void choose(const QString &program);
  // Whether there is a download for this computer, and its size.
  static bool canDownload();
  static qint64 downloadSize();

  bool isBusy() const { return mBusy; }
  void install();
  void cancel(); // `failed` is not emitted

signals:
  void status(const QString &text);
  void progress(qint64 received, qint64 total);
  void installed();
  void failed(const QString &error);

private:
  void unpack(const QString &zip);
  void tryOut(const QString &folder);
  void keep(const QString &folder, int attempt);
  void fail(const QString &error);
  void reset();

  QNetworkAccessManager *mNet = nullptr;
  QPointer<QNetworkReply> mReply;
  QPointer<QProcess> mProcess;
  QPointer<Unzip> mUnzip;
  std::unique_ptr<QTemporaryDir> mWork; // beside the final place
  std::unique_ptr<QFile> mFile;
  std::unique_ptr<QCryptographicHash> mHash;
  bool mBusy = false;
};
