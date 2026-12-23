#pragma once

#include "pch.h"

class QTemporaryDir;

// Makes a new Cryptomator vault on a cloud: checks that its folder is not there
// yet, lets Cryptomator's tool make the (empty, encrypted) vault in a private
// folder on this computer, copies it to the cloud and looks that it arrived.
// Nothing that is already on the cloud is ever changed. The password goes to
// the tool over its input only.
class VaultMaker : public QObject {
  Q_OBJECT

public:
  explicit VaultMaker(const QString &program, QObject *parent = nullptr);
  ~VaultMaker() override;

  // `parent`: "remote:" or "remote:folder"; `name`: one that Vault::isGoodName.
  // After a failed copy the same call again goes on with that vault.
  void make(const QString &parent, const QString &name, const QString &password);
  static QString target(const QString &parent, const QString &name);

  bool isBusy() const { return mBusy; }
  // Part of the vault may be on the cloud, but not all of it.
  bool isPartlyCopied() const { return mCopying; }

signals:
  void progress(const QString &text);
  void made();
  void failed(const QString &text);

private:
  QString mProgram;
  QString mTarget;
  QString mName;
  QByteArray mPassword; // only until the tool has it
  std::unique_ptr<QTemporaryDir> mFolder;
  bool mBusy = false;
  bool mCopying = false;

  QString localVault() const;
  void lookFirst(const QString &parent);
  void runTool();
  void copy();
  void check();
  void fail(const QString &text);
};
