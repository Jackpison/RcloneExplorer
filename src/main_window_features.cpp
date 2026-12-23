// The Features page, and what a click on each of its rows does.
#include "autostart.h"
#include "features_page.h"
#include "main_window.h"
#include "mirror_tools.h"
#include "nav_delegate.h"
#include "remote_widget.h"
#include "shortcuts_dialog.h"
#include "theme.h"
#include "utils.h"

void MainWindow::buildFeaturesPage() {
  QList<FeaturesPage::Feature> missing;
  if (IsFlatpak()) { // FUSE mounts do not work inside the Flatpak sandbox
    missing << FeaturesPage::Drive;
  }
  if (!Autostart::available()) {
    missing << FeaturesPage::StartAtLogin;
  }
  auto *page = new FeaturesPage(missing);
  mPages->addWidget(page);
  QObject::connect(page, &FeaturesPage::chosen, this,
                   [this](FeaturesPage::Feature f, QWidget *row) { showFeature(int(f), row); });
}

void MainWindow::showFeature(int feature, QWidget *row) {
  // opens a cloud and starts one of its tools
  auto tool = [this, row](RemoteWidget::Tool t, bool cloudsOnly = false) {
    withRemote(row, cloudsOnly, [this, t](const QString &name, const QString &type) {
      openRemote(name, type);
      if (auto *w = qobject_cast<RemoteWidget *>(ui.tabs->currentWidget())) {
        w->startTool(t);
      }
    });
  };
  // opens a cloud and says there how it is done
  auto show = [this, row](const QString &icon, const QString &tip, bool cloudsOnly = false) {
    withRemote(row, cloudsOnly, [this, icon, tip](const QString &name, const QString &type) {
      openRemote(name, type);
      if (auto *w = qobject_cast<RemoteWidget *>(ui.tabs->currentWidget())) {
        w->showTip(icon, tip);
      }
    });
  };

  switch (FeaturesPage::Feature(feature)) {
  case FeaturesPage::WhatsNew:
    QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/Jackpison/RcloneExplorer/"
                                                  "releases/tag/v" RCLONE_BROWSER_VERSION)));
    break;
  case FeaturesPage::UserGuide:
    openUserGuide();
    break;
  case FeaturesPage::Shortcuts:
    ShowShortcutsDialog(this);
    break;
  case FeaturesPage::SearchClouds:
    if (!searchAllClouds(QString())) {
      addRemote(); // nothing to search yet
    }
    break;
  case FeaturesPage::QuickLook:
    show("eye", tr("Click a photo or a text file once, then press Space. Space again closes it."));
    break;
  case FeaturesPage::PlayVideos:
    show("stream", tr("Right-click a video and choose Stream. It plays in a player that you have "
                      "installed, such as mpv."));
    break;
  case FeaturesPage::Space:
    tool(RemoteWidget::Tool::Space);
    break;
  case FeaturesPage::Pins:
    show("pin", tr("Right-click a folder and choose Pin to Home."));
    break;
  case FeaturesPage::DragDrop:
    show("upload", tr("Drag files or folders from your computer into this list, or press %1 to "
                      "choose them.")
                       .arg(QKeySequence(tr("Ctrl+U")).toString(QKeySequence::NativeText)));
    break;
  case FeaturesPage::CloudToCloud:
    show("tool_copyto", tr("Open the folder that you want to copy, or click it once. Then choose "
                           "Tools, Copy to another remote."));
    break;
  case FeaturesPage::LinkToCloud:
    tool(RemoteWidget::Tool::Link, true);
    break;
  case FeaturesPage::ShareLink:
    show("shared", tr("Right-click a file and choose Copy public link. Anyone with the link can "
                      "open the file. Not every cloud has this."),
         true);
    break;
  case FeaturesPage::Mirror:
    showPage(MirrorTab);
    break;
  case FeaturesPage::Encryption:
    showPage(EncryptionTab);
    break;
  case FeaturesPage::Compare:
    tool(RemoteWidget::Tool::Compare);
    break;
  case FeaturesPage::Duplicates:
    tool(RemoteWidget::Tool::Duplicates, true);
    break;
  case FeaturesPage::Schedules:
    showPage(TasksPage);
    break;
  case FeaturesPage::Drive:
    withRemote(row, false, [this](const QString &name, const QString &) { mountRemote(name); });
    break;
  case FeaturesPage::SpeedLimit:
    showPreferences(PreferencesDialog::SpeedLimit);
    break;
  case FeaturesPage::StartAtLogin:
    showPreferences(PreferencesDialog::StartAtLogin);
    break;
  }
}

// Asks for which cloud, in a small menu below `below` (at the mouse without
// it); not when there is only one.
void MainWindow::withRemote(QWidget *below, bool cloudsOnly,
                            const std::function<void(const QString &, const QString &)> &f) {
  QMenu menu(this);
  QAction *heading = menu.addAction(tr("On which remote?"));
  heading->setEnabled(false);
  QList<QAction *> remotes;
  for (int i = 0; i < ui.remotes->count(); ++i) {
    const QListWidgetItem *it = ui.remotes->item(i);
    const QString name = it->text(), type = it->data(Qt::UserRole).toString();
    if (cloudsOnly && type == QLatin1String("local")) {
      continue;
    }
    QAction *a = menu.addAction(it->icon(), QString(name).replace('&', "&&"));
    a->setData(QStringList{name, type});
    remotes << a;
  }
  if (remotes.isEmpty()) {
    addRemote(); // nothing to try it on yet
    return;
  }
  const QAction *picked =
      remotes.size() == 1
          ? remotes.first()
          : menu.exec(below ? below->mapToGlobal(QPoint(44, below->height())) : QCursor::pos());
  if (picked) {
    const QStringList remote = picked->data().toStringList();
    f(remote.value(0), remote.value(1));
  }
}
