// The Encryption page, and the windows that make and open Cryptomator vaults.
// See vault_session.h for how a vault works.
#include "main_window.h"
#include "job_widget.h"
#include "mirror_tools.h"
#include "nav_delegate.h"
#include "notifier.h"
#include "remote_folder_dialog.h"
#include "remote_widget.h"
#include "theme.h"
#include "transfer_dialog.h"
#include "utils.h"
#include "vault_create_dialog.h"
#include "vault_dialogs.h"
#include "encryption_page.h"
#include "vault_setup.h"
#include "vault_widget.h"

// The page, and what its buttons do.
void MainWindow::buildEncryptionPage() {
  mEncryption = new EncryptionPage([this](const QString &remote) { return remoteType(remote); });
  mPages->addWidget(mEncryption);
  QObject::connect(mEncryption, &EncryptionPage::chooseVault, this, &MainWindow::chooseVault);
  QObject::connect(mEncryption, &EncryptionPage::createVault, this, &MainWindow::createVault);
  QObject::connect(mEncryption, &EncryptionPage::newFolder, this, [this]() {
    QStringList clouds;
    for (int i = 0; i < ui.remotes->count(); ++i) {
      const QListWidgetItem *item = ui.remotes->item(i);
      if (item->data(Qt::UserRole).toString() != QLatin1String("crypt")) { // not twice
        clouds << item->text();
      }
    }
    if (clouds.isEmpty()) {
      Theme::warn(this, tr("New encrypted folder"), tr("Add a cloud first."),
                  tr("The encrypted folder is kept on one of your clouds. Click New remote on "
                     "Home."));
      return;
    }
    setUpEncryption(clouds);
  });
  QObject::connect(mEncryption, &EncryptionPage::openRemote, this, [this](const QString &name) {
    openRemote(name, QStringLiteral("crypt"));
  });
  QObject::connect(mEncryption, &EncryptionPage::mountRemote, this, &MainWindow::mountRemote);
  QObject::connect(mEncryption, &EncryptionPage::removeRemote, this, &MainWindow::removeRemote);
  // "remote:folder" whose remote is still there
  auto exists = [this](const QString &spec) {
    const QString remote = spec.section(':', 0, 0);
    if (!remoteType(remote).isEmpty()) {
      return true;
    }
    Theme::warn(this, tr("Encryption"),
                tr("There is no remote named %1 any more.").arg(ForMessage(remote)),
                tr("Add it again under the same name, or remove the folder from this list."));
    return false;
  };
  QObject::connect(mEncryption, &EncryptionPage::unlockVault, this,
                   [this, exists](const QString &vault) {
                     if (exists(vault)) {
                       const QString remote = vault.section(':', 0, 0);
                       unlockVault(remote, remoteType(remote), vault.section(':', 1));
                     }
                   });
  QObject::connect(mEncryption, &EncryptionPage::showFolder, this,
                   [this, exists](const QString &spec) {
                     if (!exists(spec)) {
                       return;
                     }
                     const QString remote = spec.section(':', 0, 0);
                     openRemote(remote, remoteType(remote));
                     if (auto *w = qobject_cast<RemoteWidget *>(ui.tabs->currentWidget())) {
                       w->openPath(spec.section(':', 1));
                     }
                   });
}

QList<VaultWidget *> MainWindow::vaultCards() const {
  return mEncryption ? mEncryption->cards() : QList<VaultWidget *>();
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
  mNavEncryption->setData(BadgeRole, openVaultCount());
  updateHomeActivity();
}

bool MainWindow::vaultToolReady() {
  return !VaultSetup::isNeeded() || VaultSetupDialog(this).exec() == QDialog::Accepted;
}

void MainWindow::chooseVault() {
  if (!vaultToolReady()) {
    return;
  }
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
  unlockVault(remote, remoteType(remote), spec.section(':', 1));
}

void MainWindow::unlockVault(const QString &remote, const QString &type, const QString &path) {
  const VaultSession::Request r = VaultRequest(remote, type, path);
  if (vaultCard(r.remote)) {
    showPage(EncryptionTab); // open, or still uploading after it was locked
    return;
  }
  if (!vaultToolReady()) {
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
  if (!vaultToolReady()) {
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
  mEncryption->remember(dialog.made());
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
  mEncryption->addCard(card);
  QObject::connect(card, &VaultWidget::stateChanged, this, &MainWindow::showOpenVaults);
  QObject::connect(card, &VaultWidget::finished, this, &MainWindow::showOpenVaults);
  // its drive is gone (ejected, for example): what is left must not end up in
  // the empty folder it was shown in
  QObject::connect(session, &VaultSession::stateChanged, this, [this, session, spec = r.remote]() {
    if (session->state() != VaultSession::Open) {
      const QSet<JobWidget *> jobs = mVaultJobs.value(spec);
      for (JobWidget *job : jobs) {
        if (job->isRunning()) {
          job->cancel();
        }
      }
    }
  });
  QObject::connect(card, &VaultWidget::failed, this, [this, r](const QString &error) {
    if (!mQuitting) {
      mNotifier->notify(tr("%1 was locked").arg(r.name), error, true);
    }
  });
  showOpenVaults();
  if (ShowsVaultFiles()) {
    card->open();
  }
}

// ------------------------------------------------- uploads into a vault ----

void MainWindow::uploadIntoVault(TransferDialog *dialog) {
  const QString spec = dialog->vault();
  auto openCard = [this, &spec]() {
    VaultWidget *card = vaultCard(spec);
    return card && card->session()->state() == VaultSession::Open ? card : nullptr;
  };
  const bool lockAfter = dialog->locksVaultAfter();
  if (!openCard()) {
    if (vaultCard(spec)) {
      Theme::warn(this, tr("Upload"), tr("This vault is being locked."),
                  tr("Try again when its last files have been uploaded."));
      showPage(EncryptionTab);
      return;
    }
    const QString remote = spec.section(':', 0, 0);
    unlockVault(remote, remoteType(remote), spec.section(':', 1));
  }
  VaultWidget *card = openCard();
  if (!card) {
    return; // not unlocked after all
  }
  if (card->session()->request().readOnly) {
    Theme::warn(this, tr("Upload"), tr("This vault was opened to read only."),
                tr("Lock it and unlock it again without that tick to add files."));
    return;
  }
  dialog->setVaultPlace(card->session()->openPath());
  if (lockAfter) {
    card->lockAfterTransfers();
  }
  for (const TransferDialog::Run &run : dialog->runs()) {
    QStringList args = run.args; // ends with the two paths
    args.insert(args.size() - 2, "--local-no-preallocate"); // its drive has no blocks to reserve
    followVaultJob(addTransfer(run.title, run.source, run.dest, args, false), spec);
  }
}

void MainWindow::followVaultJob(JobWidget *job, const QString &vault) {
  job->setProperty("vault", vault); // for Retry
  mVaultJobs[vault].insert(job);
  QObject::connect(job, &JobWidget::finished, this, [this, job, vault](const QString &, bool ok) {
    if (ok) {
      mVaultJobs[vault].remove(job);
    }
    vaultJobsChanged(vault);
  });
  QObject::connect(job, &JobWidget::closed, this, [this, job, vault]() {
    mVaultJobs[vault].remove(job);
    vaultJobsChanged(vault);
  });
  vaultJobsChanged(vault);
}

void MainWindow::vaultJobsChanged(const QString &vault) {
  const QSet<JobWidget *> jobs = mVaultJobs.value(vault);
  if (jobs.isEmpty()) {
    mVaultJobs.remove(vault);
  }
  if (VaultWidget *card = vaultCard(vault)) {
    card->setTransfers(int(std::count_if(jobs.cbegin(), jobs.cend(),
                                         [](const JobWidget *j) { return j->isRunning(); })),
                       int(jobs.size()));
  }
}
