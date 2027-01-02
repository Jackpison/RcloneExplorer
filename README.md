<p align="center"><img src="docs/logo.png" width="96" alt="Rclone Explorer logo"></p>

<h1 align="center">Rclone Explorer</h1>

<p align="center"><b>All your clouds in one window.</b><br>A modern rclone GUI for Windows, Linux and Mac: browse, transfer, mirror, mount and schedule,<br>with the full power of <a href="https://rclone.org/">rclone</a> and no command line.</p>

<p align="center">
  <a href="https://jackpison.github.io/RcloneExplorer/download#windows"><img alt="Download for Windows" src="https://img.shields.io/badge/DOWNLOAD-WINDOWS-F5B70A?style=for-the-badge&labelColor=1C1C1C"></a>
  <a href="https://jackpison.github.io/RcloneExplorer/download#linux"><img alt="Download for Linux" src="https://img.shields.io/badge/DOWNLOAD-LINUX-F5B70A?style=for-the-badge&labelColor=1C1C1C"></a>
  <a href="https://jackpison.github.io/RcloneExplorer/download#mac"><img alt="Download for Mac" src="https://img.shields.io/badge/DOWNLOAD-MAC-F5B70A?style=for-the-badge&labelColor=1C1C1C"></a>
  <a href="https://jackpison.github.io/RcloneExplorer/"><img alt="Website" src="https://img.shields.io/badge/WEBSITE-1C1C1C?style=for-the-badge"></a>
  <a href="docs/Rclone-Explorer-Guide.pdf"><img alt="User guide (PDF)" src="https://img.shields.io/badge/USER_GUIDE-1C1C1C?style=for-the-badge"></a>
  <a href="https://github.com/sponsors/Jackpison"><img alt="Sponsor" src="https://img.shields.io/badge/SPONSOR-1C1C1C?style=for-the-badge&logo=githubsponsors&logoColor=EA4AAA"></a>
</p>

<p align="center">
  <a href="../../releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/Jackpison/RcloneExplorer?label=release&color=F5B70A&labelColor=1C1C1C"></a>
  <a href="../../releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/Jackpison/RcloneExplorer/total?label=downloads&color=F5B70A&labelColor=1C1C1C"></a>
  <a href="../../actions/workflows/update.yml"><img alt="Build and tests" src="https://img.shields.io/github/actions/workflow/status/Jackpison/RcloneExplorer/update.yml?branch=main&label=build%20%26%20tests&labelColor=1C1C1C"></a>
  <a href="LICENSE"><img alt="MIT license" src="https://img.shields.io/badge/license-MIT-F5B70A?labelColor=1C1C1C"></a>
</p>

![Rclone Explorer: all your clouds in one window. Browse, transfer, mirror, mount and encrypt, also with Cryptomator vaults, on Windows, Mac and Linux](docs/promo.png)

<p align="center">Free and open source · No account, no ads, no telemetry · rclone included<br><i>An improved fork of <b>Rclone Browser</b>.</i></p>

**Contents:** [Features](#features) · [Download and install](#download-and-install) · [First steps](#first-steps) · [Mirror](#mirror) · [Updating](#updating) · [FAQ](#faq) · [Privacy](#privacy) · [Security](#security) · [Upgrading from Rclone Browser](#upgrading-from-rclone-browser) · [Keyboard shortcuts](#keyboard-shortcuts) · [Where things are stored](#where-things-are-stored) · [Removing](#removing-rclone-explorer) · [Building](#building-from-source)

## Features

Rclone Explorer is a desktop client for rclone (an rclone frontend). It works with Google Drive, OneDrive, Dropbox, pCloud, S3, SFTP, WebDAV, encrypted remotes and [more than 70 others](https://rclone.org/overview/). Remotes you already set up in rclone appear by themselves.

| Feature | What you get |
|---|---|
| **Browse** | Tabs, an address bar, icons or a detailed list, photo previews and folder sizes. Drag files in to upload them. |
| **Search** | One cloud, or all of them at once. |
| **Transfer** | Live progress, pause and resume, a speed limit, and **Retry** when something fails. |
| **[Mirror](#mirror)** | Keep folders the same on this PC and your clouds, one way or both ways. See what would change first. |
| **Schedule** | Run saved tasks and mirrors every few minutes, daily or on chosen weekdays. |
| **Mount and stream** | Use a cloud as a drive, or play media straight from it. |
| **Add a cloud** | Pick the service and sign in with your browser. No terminal. |
| **Encrypt** | Scramble files before they leave your computer, or open your [Cryptomator](https://cryptomator.org/) vaults as a drive. |
| **Dark and light** | Black and gold, with five styles of file icons. |
| **Updates itself** | The app and rclone, every download checked first. |

### Works with Cryptomator

<table>
  <tr>
    <td align="center" width="150"><a href="https://cryptomator.org/"><img src="docs/cryptomator-logo.svg" width="84" alt="Cryptomator logo"></a><br><b>Cryptomator</b></td>
    <td>Keep private files in an encrypted <a href="https://cryptomator.org/">Cryptomator</a> vault on any of your clouds.<br>
    • <b>Create or open</b> a vault in the app, step by step<br>
    • Use it as <b>a normal drive</b> (a folder on Linux)<br>
    • The same vault opens in Cryptomator's <b>phone and desktop apps</b><br>
    • Your password is <b>never saved</b></td>
  </tr>
</table>

![The Encryption page: two Cryptomator vaults and a folder encrypted by rclone](docs/encryption.png)

<sub>Cryptomator is made by Skymatic GmbH and not connected with this project. Its [logo](https://cryptomator.org/presskit/) is by Katharina Hagemann, [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).</sub>

### Screenshots

<table>
  <tr>
    <td><img src="docs/home.png" alt="The Home page: storage of every remote, pinned folders and recent activity"></td>
    <td><img src="docs/browser.png" alt="Browsing a Google Drive folder, with coloured file icons and the details pane"></td>
  </tr>
  <tr>
    <td><img src="docs/transfers-light.png" alt="Two running transfers in light mode, with progress, speed and time left"></td>
    <td><img src="docs/details-light.png" alt="Details view in light mode, with folder sizes"></td>
  </tr>
</table>

<details>
<summary><b>All features in detail</b></summary>

**Home**
- **Your remotes** as cards with how full each one is. A remote over 90% full says **Almost full**, and one whose sign-in has run out says **Sign-in expired**, with a **Reconnect** button.
- Point at a card for **Open**, **Mirror** and **Drive**, or **drop files onto a card** to upload them there.
- **Search all clouds** from the top of Home: finds files and folders by name on every remote.
- **Pinned folders**: right-click a folder → *Pin to Home* to open it in one click.
- **Recent activity** (with **Retry** on a failed transfer), **Next up** (the next scheduled run, and how your mirrors are), and a bar at the bottom while something runs.
- **Get started** shows the features you haven't used yet, and **Hide** removes it. The **Features** page lists everything the app can do; a click takes you there.

**Browse**

- File Explorer–style **tabs** (Ctrl+T): several remotes, or the same one twice.
- **Back, Forward and Up** (Alt + arrow keys or the mouse's side buttons), an **address bar** you can type or paste a path into (Ctrl+L), and a **filter** for the current folder (Ctrl+F).
- A sortable **list** with name, size, date, type, extension and path, and **arrows** that unfold folders in place, or **icons** (extra large to small, Ctrl + mouse wheel) with **photo thumbnails**. **Folder sizes** can show in the Size column (**⋯ → Show**).
- A **details pane** (ⓘ): photo preview, size, date and location; for a folder what is inside (photos, videos, docs…), its size and how full the remote is; a checksum on request, and buttons for Download, Mirror, Pin and Link.
- **Search** a remote by name, subfolders included (Ctrl+Shift+F), and jump to any result.
- **Open** a file in its usual app; it is downloaded to a private folder first, and programs and scripts are never opened.
- **Preview** photos and text files with the space bar, without saving them anywhere: photos up to 25 MB, and the first 256 KB of a text file.
- Buttons that follow your selection (Download, Rename, Move, Delete), a **⋯** menu for the rest, and the same items on right-click.

**Transfer**
- Upload, download, create folders, rename, move and delete, one item or many. Every transfer opens the same window: copy, move or sync, a folder on this computer or another cloud, limits, excludes and a dry run. **Drag files and folders** from your file manager onto the list or onto a folder.
- **Pause and resume** transfers, with live progress, speed and time left, and an optional **speed limit** (`10M`, or a timetable such as `08:00,2M 19:00,off`).
- **Transfer history**: **Transfers → History** lists finished transfers, also from earlier days, with **Clear history**. A failed transfer has a **Retry** button that runs it again.
- **Encrypted uploads**: choose *Store as: Encrypted* when uploading, and the files (names too, if you like) are scrambled before they leave your computer, using rclone's own crypt. Turn it on in a few clicks on the **Encryption** page. It works right away, and the files open in the app like any other remote.
- **Saved tasks**: store a transfer once, run it again with one click or as a dry run, see how its last run went, or **schedule** it (every N minutes or hours, daily, or on chosen weekdays). A run missed while the app was closed is made up for after the next start.
- **What takes up space**: the biggest folders and files of a cloud first, counted in the background.
- **Download from a link**: paste a web link and the file goes straight into a folder on your cloud.
- **Tools** on every remote: compare folders, copy to another remote, two-way sync (bisync), remove duplicates, empty the trash.

**Mirror**
- Keep a folder from this PC or a cloud identical on your other clouds or on this PC: click **New mirror**, or just drag a folder onto the Mirror page. **Check** what would change first, then **sync** with one click or on a **schedule**. Removed files are kept in a trash folder. [More below](#mirror).
- **One way or both ways:** one folder follows the other, or a change on either side goes to the other.

**Remotes**
- **Add a remote** without the command line: pick the service, give it a name and sign in with your browser, or fill in a short form for servers such as SFTP, S3 or WebDAV. rclone's own `rclone config` is still one click away.
- Right-click a remote to sign in again, edit it in rclone config or remove it. Sort remotes by name, type or your own order. Logos for 30+ popular services are included, and you can [add your own](docs/remote-icons.md).

**Drives and media**
- **Mount** a remote as a drive (a drive letter on Windows, a folder on Linux and Mac) with a choice of cache mode. Drives can **mount again by themselves** when the app starts.
- **Cryptomator vaults**: an encrypted folder on any of your clouds, opened as a normal drive (a folder on Linux). The **Encryption** page takes you through it: download Cryptomator's own tool with one click, then **create** a vault or **open** one you have. Your vaults are listed there, ready to unlock (the app remembers where they are, never the password). **Lock** waits until every file is uploaded. Or upload straight into a vault: choose it under **Store as** in the Upload window.
- **Stream** media to a player such as [VLC](https://www.videolan.org/).

**On your desktop**
- **Light and dark** themes in black and gold, switched with one click next to the app name, and five styles of file and folder icons.
- **Start when you log in**, quietly in the system tray, so scheduled tasks, mirrors and drives are back after a restart.
- **Notifications** when transfers and mirrors finish, an optional sound, and the computer is kept awake while transfers run.
- **Updates itself**: Rclone Explorer and the included rclone, every download checksum-verified, with your settings, tasks and mirrors kept.

</details>

## Download and install

**[Open the download page](https://jackpison.github.io/RcloneExplorer/download)**: it picks out your system and has a button for every file. Everything is also on the [latest release](../../releases/latest) here on GitHub. rclone is included.

| System | Choose this | Good to know |
|---|---|---|
| **Windows 10 / 11** | Setup `…-windows-x64-setup.exe` | Start menu entry, updates itself |
| | Portable `…-windows-x64-portable.zip` | Unzip anywhere, even on a USB stick |
| | [winget](#with-winget) (new) or [Scoop](#with-scoop) | Install and update by command |
| **Ubuntu 22.04+, Debian 12+, Mint 21+** | `…-x86_64.deb` | Installs like any other program |
| **Fedora, openSUSE Tumbleweed** | `…-x86_64.rpm` | The same for these systems |
| **Any other Linux** | `…-x86_64.AppImage` | One file, nothing to install |
| **Linux on ARM** (new), such as Raspberry Pi | `…-aarch64.deb`, `.rpm` or `.AppImage` | Ubuntu 24.04+, Debian 13+, Raspberry Pi OS based on it, Fedora |
| **Mac, macOS 14.4 or later** (new) | `…-macos-universal.dmg` | For Apple and Intel chips |
| | [Homebrew](#with-homebrew) (new) | Install and update by command |

The Windows downloads are for 64-bit Intel and AMD computers. Each release has `SHA256SUMS.txt` to [check your download](#check-your-download).

**More ways to install, not ready yet**

| | For | Where it stands |
|---|---|---|
| AUR | Arch, Manjaro, EndeavourOS | Coming soon |
| Chocolatey | Windows | Coming soon |
| Windows on ARM | Snapdragon laptops | Being looked at; the normal version runs there too, only slower |

Missing yours? [Ask for it](../../issues).

**The Mac version, Linux on ARM and Homebrew are new.** If something doesn't work, please [tell us](../../issues/new).

### Windows

**Installer.** It asks who it's for:

- **Only for me** (the default): no administrator rights, installs into `%LOCALAPPDATA%\Programs\Rclone Explorer`, and updates install without prompts.
- **Anyone who uses this computer**: installs into `C:\Program Files\Rclone Explorer` and asks for administrator permission, also for updates.

`/CURRENTUSER` or `/ALLUSERS` on the command line choose without asking. The uninstaller asks whether to also delete your settings, saved tasks and mirrors; your rclone remotes are always kept.

**Portable zip.** Extract it to any folder and run `Rclone Explorer.exe`. Everything stays in that folder.

To mount remotes as drive letters, install [WinFsp](https://winfsp.dev/).

#### With winget

winget is part of Windows 11 and of up-to-date Windows 10. Open a terminal and type:

```
winget install Jackpison.RcloneExplorer
```

This installs the app only for you. For everyone who uses the computer, add `--scope machine`; Windows then asks for administrator permission.

The app updates itself, or use `winget upgrade Jackpison.RcloneExplorer`. Microsoft checks each new version first, so winget can be a few days behind.

#### With Scoop

```
scoop bucket add rclone-explorer https://github.com/Jackpison/RcloneExplorer
scoop install rclone-explorer
```

`scoop update rclone-explorer` updates it and keeps your settings, saved tasks, mirrors and rclone. A copy installed with Scoop points you to Scoop instead of updating itself.

Added the bucket before 25 December 2026 and `scoop update` shows a git error for it? Add it again, once. Your app and settings stay:

```
scoop bucket rm rclone-explorer
scoop bucket add rclone-explorer https://github.com/Jackpison/RcloneExplorer
```

### Linux

On an ARM computer the files end in `aarch64` instead of `x86_64`.

**Ubuntu, Debian, Mint.** Open the downloaded `.deb` and choose *Install*, or in a terminal:

```
sudo apt install ./RcloneExplorer-*-x86_64.deb
```

**Fedora.** Open the downloaded `.rpm`, or:

```
sudo dnf install ./RcloneExplorer-*-x86_64.rpm
```

**openSUSE.** Zypper only installs a downloaded package when told so:

```
sudo zypper install --allow-unsigned-rpm ./RcloneExplorer-*-x86_64.rpm
```

The app tells you when there is a new version: download it and install it the same way, over the old one. Your settings, saved tasks and mirrors are kept, and rclone comes with it.

**AppImage, on any distribution:**

1. Download the `.AppImage` file.
2. Make it executable: `chmod +x RcloneExplorer-*.AppImage`, or *Properties → Allow executing as program*.
3. Run it.

If the AppImage doesn't start, install FUSE 2 (`sudo apt install libfuse2t64` on Ubuntu 24.04 and newer, `libfuse2` on older releases) or run it with `--appimage-extract-and-run`. Mounting remotes needs FUSE 3 (`fuse3`).

### Mac

1. Open the downloaded `.dmg` and drag **Rclone Explorer** onto **Applications**.
2. Open it from *Applications*. macOS says that it can't check the app, because it isn't registered with Apple (that needs a paid account). Click **Done**.
3. Open *System Settings → Privacy & Security*, scroll down to *Rclone Explorer* and click **Open Anyway**. On macOS 14 you can also right-click the app and choose **Open**.

This is needed once for each version. Mounting a cloud and Cryptomator vaults need nothing extra. To update, download the new version, quit the app and drag the new one onto *Applications*; your settings, saved tasks and mirrors are kept.

#### With Homebrew

```
brew tap jackpison/rclone-explorer https://github.com/Jackpison/RcloneExplorer
brew install --cask jackpison/rclone-explorer/rclone-explorer
```

`brew upgrade --cask rclone-explorer` updates it and keeps your settings, saved tasks and mirrors. The first start of each version has to be allowed in the same way (step 3 above).

## First steps

1. Start Rclone Explorer. Remotes you already set up in rclone appear on the **Home** page by themselves.
2. No remotes yet? Click **New remote** (or **+** next to *Remotes* in the sidebar), pick the service, give it a name and sign in with your browser. For servers such as SFTP or WebDAV, fill in the short form; **Set up in rclone config** asks rclone's own questions in a terminal instead.
3. Click a remote to browse it. Drag files onto the list to upload, or select files and click **Download**.

The **[user guide (PDF)](docs/Rclone-Explorer-Guide.pdf)** explains every feature, with screenshots.

## Mirror

Keep a folder the same in two or more places: for example `D:\Photos` backed up to your clouds, `Google Drive:Photos/Trips` copied to `pCloud:Backups/Trips`, or a work folder shared between this PC and OneDrive.

| | One way | Both ways |
|---|---|---|
| Good for | Backups and extra copies | A folder you work on in two places |
| Folders | One original, one or more copies | Exactly two |
| New or changed in the first | Copied to the second | Copied to the second |
| New in the second | Removed from it | Copied to the first |
| Deleted in the first | Removed from the second | Removed from the second |
| Deleted in the second | Copied there again | Removed from the first |
| Changed in both | The first wins | Both versions are kept |

Whatever a mirror removes or replaces goes to a trash folder first, unless you choose otherwise.

1. Open **Mirror** in the sidebar and click **New mirror**.
2. Choose the folder under **From** and the folder under **To**, each on this PC or on a cloud. Their sizes and file counts are shown.
3. Choose **One way** or **Both ways** (see the table above).
4. Save it, then click **Check** to list exactly what would be added, updated or removed, without changing anything, then **Apply these changes**. Or click **Sync** to go straight ahead; syncs run as normal transfers.
5. Leave the mirror on **Manual**, or click the chip on its card to run it on a schedule.

<table>
  <tr>
    <td colspan="2"><img src="docs/mirror.png" alt="The Mirror page: a check of a work folder kept the same both ways with OneDrive lists what it would send, receive and move to the trash"></td>
  </tr>
  <tr>
    <td><img src="docs/mirror-new-light.png" alt="The mirror window: a folder on this PC and one on OneDrive, set to Both ways"></td>
    <td><img src="docs/mirror-pick.png" alt="Choosing a folder on Google Drive, or its top level"></td>
  </tr>
</table>

<details>
<summary><b>More about one way and the trash folder</b></summary>

With one way, your home, Desktop and Documents folders themselves are refused as a destination, because a mirror removes whatever is not in the first folder; folders inside them are fine.

Removed and replaced files are kept in `_SyncTrash/<date>/` on the side they were on (for a folder on this PC, in a `_SyncTrash` folder next to it; on S3, B2 and similar storage, inside the same bucket; on a remote that joins others, inside the same one of them) unless you choose otherwise. With *Leave the destination alone (never remove)*, a mirror only adds and replaces files; only then can one way use the top level of a remote as its destination. **⋯ → Clean up trash** deletes old snapshots, and **History** lists every check and sync with the files that changed.

</details>

### Both ways

Can use a whole cloud too (choose *Top level*). **The first sync only adds and updates**, and a schedule starts after it.

<details>
<summary><b>More about both ways</b></summary>

- **The first sync** combines both folders and removes nothing. If a file differs, the newer one wins and the older one goes to the trash folder. A schedule starts after it.
- **Changed on both sides:** both versions are kept. The newer keeps its name, the other becomes for example `Budget.conflict1.xlsx`.
- **It stops instead of guessing** when more than half the files (and more than five) are missing on one side, or a folder is empty or gone (a drive that isn't connected?). It says why, and you decide.
- **Google Docs, Sheets and Slides** are skipped unless you choose to copy them as Office files. Then a change to the Office file replaces the online document, which can lose formatting and comments.
- **Clouds that don't store file dates** (some WebDAV and FTP servers): an edit that leaves a file at exactly the same size isn't noticed. The card tells you when this applies. Google Drive, OneDrive, Dropbox and pCloud do store them.
- Don't let a second program, such as Syncthing or Google Drive for desktop, sync the same folder.
- It uses rclone's `bisync` and needs rclone 1.66 or newer; the included rclone is.

</details>

## Updating

Rclone Explorer checks for a new version of itself and of rclone about once a day. A gold dot on **Help** in the sidebar means an update is ready; **Help → Check for updates…** checks both at once. **Update now** downloads the update, checks it against the published checksum, installs it and restarts. Your settings, saved tasks, mirrors, rclone and remotes are kept. Turn the automatic checks off in **Settings → Updates**.

**Portable copies keep their data in their own folder.** To update one by hand, don't delete the old folder: extract the new zip elsewhere and copy `Rclone Explorer.ini`, `tasks.bin`, `mirrors.json`, `mirror_history.json`, `transfer_history.json` and the `rclone` folder into it. A new portable folder that starts empty offers to bring saved tasks and mirrors over from the installed copy or a portable folder next to it, and **Settings → Tasks & mirrors** shows where this copy keeps them and imports them from any other copy, with their schedules.

Coming from 5.4.2 portable? It can't update itself to 5.4.4 or later because the download was renamed: download the portable zip once by hand, as above.

## FAQ

**How is it related to Rclone Browser?**
It's an improved fork of [Rclone Browser](https://github.com/mmozeiko/RcloneBrowser) (by mmozeiko, DinCahill and kapitainsky), with a new design, current rclone, regular releases and new features such as mirrors, schedules, tabs and *Add a remote*. If you were looking for a *Rclone Browser download* or an *Rclone Browser alternative*, this is it, and your settings and saved tasks carry over.

**Is it free?**
Yes. Free and open source under the [MIT license](LICENSE), with no account, telemetry or ads.

**Do I need to install rclone?**
No. Every download includes rclone and keeps it up to date. Remotes you already set up appear by themselves.

**Which cloud services work?**
Every storage type rclone supports: Google Drive, OneDrive, Dropbox, pCloud, Koofr, Filen, Proton Drive, MEGA, Amazon S3, Backblaze B2, SFTP, WebDAV, encrypted remotes and more than 70 others.

**Can it open Cryptomator vaults?**
Yes, on Windows, Linux (not the Flatpak) and Mac, on any cloud rclone supports. It can make new vaults too. Recovery keys, forgotten passwords and vaults of Cryptomator Hub need the Cryptomator app. Keep your password and recovery key safe: without them nobody can open the files. Rclone Explorer is not made or endorsed by the Cryptomator team.

**How do I open the same vault in the Cryptomator app?**
First press **Lock** in Rclone Explorer, so the vault is not open in two places. The Cryptomator app needs the *encrypted* folder, the one with `vault.cryptomator` in it, not the unlocked drive.

- **On a phone:** choose *Add existing vault*, sign in to your cloud and pick the vault's folder.
- **On a computer:** the folder has to be reachable as files, through your cloud's own sync app or by mounting the cloud in Rclone Explorer (**Mount**). Then choose *Add existing vault* and select `vault.cryptomator` in that folder.

**How is it different from rclone's built-in web GUI?**
`rclone gui` runs in your web browser. Rclone Explorer is a desktop app with tabs, saved tasks and schedules, mirrors across clouds, drive mounting, a tray icon, start at login and self-updates, and it comes with rclone included.

**Is there a Mac version?**
Yes, since version 6.0.0, for macOS 14.4 or later on Apple and Intel chips. See [Mac](#mac) for the first start.

**Where are my saved tasks and mirrors?**
Each copy keeps its own, and a portable copy keeps them in its own folder. **Settings → Tasks & mirrors** shows where, and imports them from another copy. See [Where things are stored](#where-things-are-stored).

## Privacy

Rclone Explorer has no account, no telemetry, no analytics and no ads. It connects to other systems only in these cases:

- **Your storage:** it runs rclone against the cloud services and servers you set up, when you browse, transfer, mount, stream, sync or mirror, and when it mounts remembered drives again at start. Home and the details pane ask each remote how full it is (at most every ten minutes, in the background), and the details pane asks for checksums or folder sizes only when you click. **Search all clouds** lists the folders of each remote one after the other, only when you start a search, and **What takes up space** lists the files of a folder only when you open it. Photo previews download photos up to 25 MB from your own remote, only for the folder you're looking at (turn them off in **⋯ → Photo previews**).
- **Adding a remote:** rclone itself sets up the remote and, for services you sign in to in the browser, talks to that service's sign-in page. While the *Add a remote* or *Set up encryption* window is open, the app talks to rclone through a private helper (`rclone rcd`) that listens only on this computer (127.0.0.1) and only answers the app. After setup, the app lists the new remote's top folder once to check that it works.
- **Download from a link:** rclone connects to the website of the link you paste, only when you click **Download**. Only the name of the website is kept in the transfer history, not the link.
- **Rclone Explorer updates:** about once a day it asks `api.github.com` for the newest release, and when you install an update it downloads it from `github.com`. Nothing about you or your files is sent. (The Flatpak doesn't check: Flathub updates it.)
- **rclone updates:** about once a day it asks `downloads.rclone.org` for the newest rclone version number, and when you install an update it downloads rclone from `downloads.rclone.org`, or `github.com/rclone/rclone` as a fallback. Nothing about you or your files is sent.
- **Cryptomator vaults:** when you click **Download** in the vault setup, the app downloads Cryptomator's own command-line tool once from `github.com/cryptomator/cli`. Nothing about you or your files is sent. While a vault is unlocked, rclone reads and writes its encrypted files on your storage, through a helper that listens only on this computer.
- **Links:** the website, GitHub and user-guide links open in your browser only when you click them.

Both update checks can be turned off in **Settings → Updates**. Settings, saved tasks, mirrors and their history are stored only on your computer.

## Security

- **Your cloud credentials stay in rclone's own configuration**; the app never stores them. A config password is kept only in memory and passed to rclone in an environment variable, never on a command line.
- **Add a remote** and **Set up encryption** send what you type to rclone's helper on this computer, never on a command line. The helper accepts only requests with a random password made for that window. Passwords are scrambled by rclone in `rclone.conf`, as `rclone config` does, and a remote whose setup is cancelled or fails is removed again.
- **Cryptomator vaults** are opened by Cryptomator's own tool, not by code of this app. Your vault password goes to it through a private pipe, never on a command line, and is never saved or logged. The tool's download is HTTPS-only and must match a checksum built into the app, taken from the release its makers signed. Files that still have to be uploaded wait on this computer in encrypted form.
- **Downloads are verified:** Rclone Explorer and rclone updates are HTTPS-only, checked against the published SHA-256 checksums, size-limited, and test-run before installing.
- **No shell:** rclone, terminals and media players are started with each argument passed separately, so a file or folder name can't run commands.
- **Open** refuses programs, scripts, shortcuts and installers, and asks before downloading a file over 200 MB. On Windows the copy is marked as downloaded from the internet, so Windows and Office open it with the usual care.
- **Photo previews** are decoded only from images up to 25 MB, with a size check before decoding, so a crafted picture can't exhaust memory.
- **Settings are checked when read back**, so an edited settings file can't slip an option to rclone. Starting the app a second time only asks the running one to show its window, over a connection only your user account can open.
- **Hardened Windows build:** Control Flow Guard, CET shadow-stack compatibility, ASLR and DEP.
- **Reproducible releases:** built by GitHub Actions from this repository, never on a personal computer, with every action and build tool pinned to an exact version and checksum. Every download is started in a self-test before publishing.

To report a security problem, see [SECURITY.md](SECURITY.md).

### Check your download

To check that a download is genuine, compare its SHA-256 checksum with `SHA256SUMS.txt` on the release page (in PowerShell: `Get-FileHash <file>`; on a Mac: `shasum -a 256 <file>`).

- Every release is built from this repository by the [Build and release workflow](.github/workflows/update.yml) on GitHub Actions.
- Committers, reviewers and release approvers: [Jackpison](https://github.com/Jackpison)
- The download also contains files from other projects (the Qt libraries and rclone), as published by those projects.

## Upgrading from Rclone Browser

Rclone Explorer is an improved fork of Rclone Browser (4.x and older), so your settings and saved tasks carry over. See [Rclone Explorer, an improved Rclone Browser](https://jackpison.github.io/RcloneExplorer/rclone-browser) for what's new.

- **Windows, portable:** extract the new zip to a new folder, then copy your old `RcloneBrowser.ini` (4.x) or `RcloneExplorer.ini` (5.0), and `tasks.bin`, next to `Rclone Explorer.exe`. The settings are picked up on the first start; the old file stays untouched as a backup.
- **Windows, not portable:** nothing to do, your settings are kept.
- **Linux:** nothing to do. Settings stay in `~/.config/rclone-browser/` on purpose.

## Keyboard shortcuts

**Features → Keyboard shortcuts** (or **Help**) shows this list in the app too.

<details>
<summary><b>Show the list</b></summary>

| Shortcut | Action |
|---|---|
| Ctrl+T / Ctrl+W | New tab / close tab (or middle-click the tab) |
| Alt+Left / Alt+Right | Back / Forward (or the mouse's side buttons) |
| Alt+Up, Backspace | Parent folder |
| Ctrl+L, Alt+D | Type a path in the address bar |
| Ctrl+F | Filter the current folder |
| Ctrl+Shift+F | Search this folder and its subfolders |
| Ctrl+Shift+1 / Ctrl+Shift+2 | Icons view / Details view |
| Ctrl + mouse wheel | Bigger / smaller icons |
| Alt+P | Show or hide the details pane |
| Enter, double-click | Open a folder or file |
| Space | Preview a photo or text file (Space again closes it) |
| Esc | Clear the selection |
| F5 · F7 · F2 · Del | Refresh · New folder · Rename · Delete |
| Ctrl+U / Ctrl+D | Upload / Download |
| Ctrl+Q | Quit (asks first if transfers, mounts or streams are running) |

</details>

## Where things are stored

**Settings → Tasks & mirrors** shows the folder this copy uses, with an **Open** button.

<details>
<summary><b>Folders on Windows, Linux and Mac</b></summary>

| | Windows, installed | Windows, portable | Linux |
|---|---|---|---|
| Program | `%LOCALAPPDATA%\Programs\Rclone Explorer` (only for me) or `C:\Program Files\Rclone Explorer` (everyone) | the folder you unzipped | the `.AppImage` file, or `/usr/lib/rclone-explorer` (.deb and .rpm) |
| Settings | the registry | `Rclone Explorer.ini` in the app folder | `~/.config/rclone-browser/` |
| Saved tasks, mirrors, history | `%LOCALAPPDATA%\rclone-browser\rclone-browser` | the app folder | `~/.local/share/rclone-browser/rclone-browser/` |
| rclone | included, updates in `%LOCALAPPDATA%\rclone-browser\rclone-browser` | `rclone\rclone.exe` in the app folder | included, updates in `~/.local/share/rclone-browser/rclone-browser/` |
| Cryptomator's tool, if you downloaded it | `%LOCALAPPDATA%\rclone-browser\rclone-browser\cryptomator` | `cryptomator\` in the app folder | `~/.local/share/rclone-browser/rclone-browser/cryptomator/` |
| Your remotes (`rclone.conf`) | `%APPDATA%\rclone\rclone.conf` | the same, or `rclone\rclone.conf` in the app folder to take your remotes with you | `~/.config/rclone/rclone.conf` |
| Your own remote logos | `icons\remotes\` in the program folder | `icons\remotes\` in the app folder | `~/.local/share/rclone-browser/rclone-browser/icons/remotes/` |

On a Mac:

| | |
|---|---|
| Program | `/Applications/Rclone Explorer.app`, with rclone inside |
| Settings | `~/Library/Preferences/com.rclone-browser.rclone-browser.plist` |
| Saved tasks, mirrors, history, an updated rclone, Cryptomator's tool, your own logos | `~/Library/Application Support/rclone-browser/rclone-browser/` |
| Photo previews and files you open | `~/Library/Caches/rclone-browser/rclone-browser/` |
| Your remotes (`rclone.conf`) | `~/.config/rclone/rclone.conf` |

- **Portable mode** is switched on by `Rclone Explorer.ini` next to the exe on Windows. On Linux, create a folder named like the AppImage plus `.config` next to it (for example `RcloneExplorer-<version>-x86_64.AppImage.config`); settings, tasks, mirrors and an updated rclone then stay in it.
- **Photo previews** are cached in `%LOCALAPPDATA%\rclone-browser\rclone-browser\cache\thumbnails` on Windows and `~/.cache/rclone-browser/rclone-browser/thumbnails` on Linux.
- **Files you open** are downloaded to `%TEMP%\RcloneExplorer-open` on Windows and `~/.cache/rclone-browser/rclone-browser/RcloneExplorer-open` on Linux. Both cache folders are private to your user account and can be deleted at any time.
- **Start when I log in** adds `RcloneExplorer` under `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run` on Windows and `~/.config/autostart/rclone-explorer.desktop` on Linux, and `~/Library/LaunchAgents/io.github.jackpison.RcloneExplorer.plist` on a Mac. The Flatpak asks your desktop instead.
- Settings, saved tasks and mirrors are saved with a complete copy kept beside them until done, so a crash or a full disk can't lose them. If saving fails, for example in a read-only folder, the app tells you.

</details>

## Removing Rclone Explorer

None of these delete your rclone remotes (`rclone.conf`). To remove a remote too, right-click it on the Home page → **Remove…** first. If *Start when I log in* is on, turn it off in *Settings → General* first (the Windows uninstaller does this by itself).

- **Windows, installed:** *Settings → Apps → Installed apps → Rclone Explorer → Uninstall*. It asks whether to also delete your settings, saved tasks and mirrors.
- **Windows, portable:** delete the folder. Everything the app wrote is in it.
- **winget:** `winget uninstall Jackpison.RcloneExplorer` keeps your settings.
- **Scoop:** `scoop uninstall rclone-explorer` keeps your settings for a later install; `scoop uninstall --purge rclone-explorer` deletes them too.
- **Linux, .deb or .rpm:** `sudo apt remove rclone-explorer`, `sudo dnf remove rclone-explorer` or `sudo zypper remove rclone-explorer`. Your settings stay; delete the two folders named below to remove them too.
- **Linux, AppImage:** delete the `.AppImage` file. To also delete your settings, saved tasks and mirrors, delete `~/.config/rclone-browser/` and `~/.local/share/rclone-browser/`, or the `.config` folder next to a portable AppImage.
- **Mac:** quit the app and move it from *Applications* to the Trash. To also delete your settings, saved tasks and mirrors, delete the *Settings* file and the *Application Support* folder named above.
- **Linux, Flatpak:** `flatpak uninstall io.github.jackpison.RcloneExplorer` keeps your settings; add `--delete-data` to delete them too.

## Building from source

Pull requests are welcome, please against the `dev` branch. Every push is built and tested by GitHub Actions ([`update.yml`](.github/workflows/update.yml)) for Windows, Linux (also on ARM), Mac and the Flatpak. Builds of `dev` are then opened and used like a person would on real Windows machines and Macs ([`windows-tests.yml`](.github/workflows/windows-tests.yml), [`mac.yml`](.github/workflows/mac.yml)), and the Linux packages are installed on ten systems, the Mac version also with Homebrew. Pushing a tag that matches `VERSION`, such as `v5.5.0`, publishes a release with the Windows installer and portable zip, the Linux packages, the Mac disk image and their checksums, which is then installed and updated through Scoop and winget ([`packages.yml`](.github/workflows/packages.yml)).

<details>
<summary><b>Build it on Windows or Linux</b></summary>

**Windows:** Visual Studio 2022 or newer (C++ desktop development), CMake 3.21+, Ninja and Qt 6.10+ for MSVC 64-bit, including Qt SVG. From an *x64 Native Tools Command Prompt*:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.11.3\msvc2022_64
cmake --build build
ctest --test-dir build
```

**Linux:** a C++20 compiler, CMake 3.21+, Ninja and Qt 6.10+ with Qt SVG. On Ubuntu: `sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-svg-dev`, then:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
./build/build/rclone-explorer
```

**User guide:** `node docs/guide/build_guide.js` (needs [Playwright](https://playwright.dev) with Chromium and the Inter and DejaVu fonts: `fonts-inter` and `fonts-dejavu-core` on Ubuntu). The text is in `docs/guide/guide.txt`. The screenshots come from a demo set-up in `tools/screenshots/`. The website lives in `site/` and is published to GitHub Pages by [`pages.yml`](.github/workflows/pages.yml).

</details>

## Feedback

Bug reports and ideas are welcome: [open an issue](../../issues). If a transfer fails, include the output from *Show Output* on its card.

## Support the project

Rclone Explorer is free and open source, with no ads, accounts or paid features. If it saves you time, you can support its development through [GitHub Sponsors](https://github.com/sponsors/Jackpison), also linked from the ♥ **Sponsor** button at the top of this repository. Starring the repository, reporting bugs and telling others about it help too.

## Credits

Based on Rclone Browser by [mmozeiko](https://github.com/mmozeiko/RcloneBrowser), [DinCahill](https://github.com/DinCahill/RcloneBrowser) and [kapitainsky](https://github.com/kapitainsky/RcloneBrowser). Interface icons from [Lucide](https://lucide.dev) (ISC) and [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons) by Microsoft (MIT); the *Flat* file icons from [Material Icon Theme](https://github.com/material-extensions/vscode-material-icon-theme) (MIT); the GitHub logo from GitHub's [Octicons](https://github.com/primer/octicons) (MIT). Licensed under the [MIT license](LICENSE).
