// Cryptomator vaults: the windows that open one, and its card on the
// Transfers page. See vault_session.h for how it works.
#include "main_window.h"
#include "mirror_tools.h"
#include "nav_delegate.h"
#include "notifier.h"
#include "remote_folder_dialog.h"
#include "remote_widget.h"
#include "theme.h"
#include "utils.h"
#include "vault_create_dialog.h"
#include "vault_dialogs.h"
#include "vault_page.h"
#include "vault_setup.h"
#include "vault_widget.h"

// The page, and what its buttons do.
void MainWindow::buildVaultsPage() {
  mVaults = new VaultPage;
  mPages->addWidget(mVaults);
  QObject::connect(mVaults, &VaultPage::openAnother, this, &MainWindow::chooseVault);
  QObject::connect(mVaults, &VaultPage::createOne, this, &MainWindow::createVault);
  // "remote:folder" with the type of the remote; false when it is gone
  auto find = [this](const QString &vault, QString *remote, QString *type) {
    *remote = vault.section(':', 0, 0);
    for (int i = 0; i < ui.remotes->count(); ++i) {
      if (ui.remotes->item(i)->text() == *remote) {
        *type = ui.remotes->item(i)->data(Qt::UserRole).toString();
        return true;
      }
    }
    Theme::warn(this, tr("Vaults"),
                tr("There is no remote named %1 any more.").arg(ForMessage(*remote)),
                tr("Add it again under the same name, or remove the vault from this list."));
    return false;
  };
  QObject::connect(mVaults, &VaultPage::unlock, this, [this, find](const QString &vault) {
    QString remote, type;
    if (find(vault, &remote, &type)) {
      unlockVault(remote, type, vault.section(':', 1));
    }
  });
  QObject::connect(mVaults, &VaultPage::showFolder, this, [this, find](const QString &vault) {
    QString remote, type;
    if (find(vault, &remote, &type)) {
      openRemote(remote, type);
      if (auto *w = qobject_cast<RemoteWidget *>(ui.tabs->currentWidget())) {
        w->openPath(vault.section(':', 1));
      }
    }
  });
}

QList<VaultWidget *> MainWindow::vaultCards() const {
  return mVaults ? mVaults->cards() : QList<VaultWidget *>();
}

int MainWindow::openVaultCount() const {
  const QList<VaultWidget *> cards = vaultCards();
  return int(std::count_if(cards.cbegin(), cards.cend(),
                           [](const VaultWidget *card) { return !card->isEnded(); }));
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
  if (mNavVaults) {
    mNavVaults->setData(BadgeRole, openVaultCount());
  }
  updateHomeActivity();
}

void MainWindow::chooseVault() {
  RemoteFolderDialog dialog(QString(), this);
  dialog.setPurpose(
      tr("Open a vault"),
      tr("Choose the folder of your Cryptomator vault. It has the file "
         "<b>vault.cryptomator</b> in it."),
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
}

void MainWindow::unlockVault(const QString &remote, const QString &type, const QString &path) {
  const VaultSession::Request r = VaultRequest(remote, type, path);
  if (vaultCard(r.remote)) {
    showPage(VaultsPage); // open, or still uploading after it was locked
    return;
  }
  if (mVaults->isDownloading()) {
    showPage(VaultsPage); // the tool is on its way
    return;
  }
  if (VaultSetup::isNeeded() && VaultSetupDialog(this).exec() != QDialog::Accepted) {
    return;
  }
  UnlockVaultDialog dialog(r, usedVaultPlaces(), this);
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }
  showUnlocked(dialog.takeSession());
}

QStringList MainWindow::usedVaultPlaces() const {
  QStringList used;
  for (const VaultWidget *card : vaultCards()) {
    if (!card->isEnded()) {
      used << card->session()->request().mountPoint;
    }
  }
  return used;
}

void MainWindow::createVault() {
  if (GetSettings()->value("Settings/driveShared").toBool()) {
    Theme::warn(this, tr("Create a vault"), tr("Turn off \"Files shared with me\" first."),
                tr("It is in the ⋯ menu of a Google Drive tab. Nothing can be uploaded there."));
    return;
  }
  QList<CreateVaultDialog::Remote> remotes;
  for (int i = 0; i < ui.remotes->count(); ++i) {
    const QListWidgetItem *item = ui.remotes->item(i);
    remotes << CreateVaultDialog::Remote{item->text(), item->data(Qt::UserRole).toString()};
  }
  if (remotes.isEmpty()) {
    Theme::warn(this, tr("Create a vault"), tr("Add a cloud first."),
                tr("A vault is a folder on one of your clouds. Click New remote on Home."));
    return;
  }
  CreateVaultDialog dialog(remotes, usedVaultPlaces(), this);
  if (dialog.exec() != QDialog::Accepted) {
    return;
  }
  if (VaultSession *session = dialog.takeSession()) {
    showUnlocked(session);
    return;
  }
  mVaults->remember(dialog.made());
  if (!dialog.problem().isEmpty()) {
    Theme::warn(this, tr("Create a vault"),
                tr("The vault was made, but it could not be opened."), dialog.problem());
  }
}

// A vault that was just unlocked gets its card.
void MainWindow::showUnlocked(VaultSession *session) {
  const VaultSession::Request r = session->request();
  for (VaultWidget *old : vaultCards()) {
    if (old->isEnded() && old->session()->request().remote == r.remote) {
      emit old->closed(); // it said why the vault was locked before
    }
  }
  auto *card = new VaultWidget(session);
  GetSettings()->setValue("Home/usedVault", true); // Home's Get started stops offering it
  mVaults->addCard(card);
  QObject::connect(card, &VaultWidget::stateChanged, this, &MainWindow::showOpenVaults);
  QObject::connect(card, &VaultWidget::finished, this, &MainWindow::showOpenVaults);
  QObject::connect(card, &VaultWidget::failed, this, [this, r](const QString &error) {
    if (!mQuitting) {
      mNotifier->notify(tr("%1 was locked").arg(r.name), error, true);
    }
  });
  showOpenVaults();
  card->open();
}
