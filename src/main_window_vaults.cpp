// Cryptomator vaults: the windows that open one, and its card on the
// Transfers page. See vault_session.h for how it works.
#include "main_window.h"
#include "mirror_tools.h"
#include "notifier.h"
#include "remote_folder_dialog.h"
#include "remote_widget.h"
#include "theme.h"
#include "utils.h"
#include "vault_dialogs.h"
#include "vault_widget.h"

QList<VaultWidget *> MainWindow::vaultCards() const {
  QList<VaultWidget *> cards;
  for (int i = 0; i < ui.jobs->count(); ++i) {
    if (auto *card = qobject_cast<VaultWidget *>(ui.jobs->itemAt(i)->widget())) {
      cards << card;
    }
  }
  return cards;
}

VaultWidget *MainWindow::vaultCard(const QString &spec) const {
  for (VaultWidget *card : vaultCards()) {
    if (!card->isEnded() && card->session()->request().remote == spec) {
      return card;
    }
  }
  return nullptr;
}

void MainWindow::openVault(const QString &spec) {
  if (VaultWidget *card = vaultCard(spec)) {
    card->open();
  }
}

void MainWindow::showOpenVaults() {
  QHash<QString, QString> open;
  for (const VaultWidget *card : vaultCards()) {
    const VaultSession *s = card->session();
    if (s->state() == VaultSession::Open) {
      open.insert(s->request().remote, s->request().mountPoint);
    }
  }
  for (int i = 0; i < ui.tabs->count(); ++i) {
    if (auto *w = qobject_cast<RemoteWidget *>(ui.tabs->widget(i))) {
      w->setOpenVaults(open);
    }
  }
}

void MainWindow::vaultFromHome() {
  RemoteFolderDialog dialog(QString(), this);
  dialog.setPurpose(
      tr("Open a vault"),
      tr("Choose the folder of your Cryptomator vault. It has the file "
         "<b>vault.cryptomator</b> in it.<br><br>No vault yet? Make one in the free "
         "<a href=\"https://cryptomator.org/downloads/\">Cryptomator app</a>, upload its folder "
         "to a cloud, then come back here."),
      tr("Next"));
  dialog.setCheck([&dialog](const QString &spec, const RemoteFolderDialog::Answer &answer) {
    MirrorUtil::runRclone(
        &dialog, GetDriveSharedWithMe() + QStringList{"lsf", "--files-only", spec},
        [answer](int code, const QByteArray &out, const QString &err) {
          if (code != 0) {
            answer(tr("Could not list this folder. %1").arg(MirrorUtil::lastError(err)));
            return;
          }
          switch (Vault::kindOf(QString::fromUtf8(out).split('\n', Qt::SkipEmptyParts))) {
          case Vault::Kind::Vault:
            answer(QString());
            break;
          case Vault::Kind::Old:
            answer(tr("This vault was made with an old version. Open it once in the Cryptomator "
                      "app, which can update it."));
            break;
          case Vault::Kind::None:
            answer(tr("There is no vault in this folder. Choose the folder that has the file "
                      "vault.cryptomator in it."));
            break;
          }
        });
  });
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }
  const QString spec = dialog.selected();
  const QString remote = spec.section(':', 0, 0);
  QString type;
  for (int i = 0; i < ui.remotes->count(); ++i) {
    const QListWidgetItem *item = ui.remotes->item(i);
    if (item->text() == remote) {
      type = item->data(Qt::UserRole).toString();
    }
  }
  unlockVault(remote, type, spec.section(':', 1));
  if (vaultCard(spec)) {
    showPage(1); // where it is locked again
  }
}

void MainWindow::unlockVault(const QString &remote, const QString &type, const QString &path) {
  VaultSession::Request r;
  r.remote = remote + ":" + path;
  if (vaultCard(r.remote)) {
    showPage(1); // open, or still uploading after it was locked
    return;
  }
  const QStringList parts = path.split('/', Qt::SkipEmptyParts);
  r.name = parts.isEmpty() ? remote : parts.last();
  r.place = (QStringList{remote} + parts).join(QStringLiteral(" › "));
  if (type == QLatin1String("local") && QDir::isAbsolutePath(path)) {
    r.localFolder = path;
  }
  r.driveShared = GetSettings()->value("Settings/driveShared").toBool();

  if (VaultSetupDialog::isNeeded() && VaultSetupDialog(this).exec() != QDialog::Accepted) {
    return;
  }
  QStringList used;
  for (const VaultWidget *card : vaultCards()) {
    if (!card->isEnded()) {
      used << card->session()->request().mountPoint;
    }
  }
  UnlockVaultDialog dialog(r, used, this);
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }

  for (VaultWidget *old : vaultCards()) {
    if (old->isEnded() && old->session()->request().remote == r.remote) {
      emit old->closed(); // it said why the vault was locked before
    }
  }
  auto *card = new VaultWidget(dialog.takeSession());
  card->setProperty("homeTitle", r.name);
  GetSettings()->setValue("Home/usedVault", true); // Home's Get started stops offering it
  auto *line = new QFrame;
  line->setFrameShape(QFrame::HLine);
  line->setFrameShadow(QFrame::Sunken);
  if (ui.jobs->count() == 2) {
    ui.noJobsAvailable->hide();
  }
  ui.jobs->insertWidget(0, card);
  ui.jobs->insertWidget(1, line);
  setJobsTabText(QString("Jobs (%1)").arg(++mJobCount));

  QObject::connect(card, &VaultWidget::stateChanged, this, &MainWindow::showOpenVaults);
  QObject::connect(card, &VaultWidget::finished, this, [this, card]() {
    card->setProperty("ended", true);
    --mJobCount;
    setJobsTabText(mJobCount == 0 ? QString("Jobs") : QString("Jobs (%1)").arg(mJobCount));
  });
  QObject::connect(card, &VaultWidget::failed, this, [this, r](const QString &error) {
    if (!mQuitting) {
      mNotifier->notify(tr("%1 was locked").arg(r.name), error, true);
    }
  });
  QObject::connect(card, &VaultWidget::closed, card, [this, card, line]() {
    ui.jobs->removeWidget(card);
    ui.jobs->removeWidget(line);
    line->deleteLater();
    card->deleteLater();
    if (ui.jobs->count() == 2) {
      ui.noJobsAvailable->show();
    }
    showOpenVaults();
  });
  showOpenVaults();
  card->open();
}
