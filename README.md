<p align="center"><img src="docs/logo.png" width="96" alt="Rclone Explorer logo"></p>

<h1 align="center">Rclone Explorer – rclone GUI for Windows and Linux</h1>

<p align="center"><i>Formerly <b>Rclone Browser</b>. Same project, new name: a revival of the original by mmozeiko, DinCahill and kapitainsky.</i></p>

<p align="center">A modern rclone GUI: browse, transfer and sync files on all your cloud storage, powered by <a href="https://rclone.org/">rclone</a>.<br>Portable, nothing to install: unzip or run it from anywhere, even a USB stick.</p>

<p align="center"><b><a href="../../releases/latest">Download the latest release</a></b> · <a href="https://jackpison.github.io/RcloneExplorer/">Website</a> · <a href="docs/Rclone-Explorer-Guide.pdf">User guide (PDF)</a> · <a href="docs/remote-icons.md">Remote icons</a> · <a href="CHANGELOG.md">Changelog</a></p>

![Browsing a remote with tabs in dark mode](docs/browser.png)

**On this page:** [Features](#features) · [Mirror](#mirror) · [Getting started](#getting-started) · [Upgrading from Rclone Browser](#upgrading-from-rclone-browser-4x-and-older) · [Where things are stored](#where-things-are-stored) · [Keyboard shortcuts](#keyboard-shortcuts) · [Security](#security) · [FAQ](#faq) · [Privacy](#privacy) · [Building from source](#building-from-source)

## Features

Rclone Explorer (formerly Rclone Browser) gives rclone a full graphical interface, so you can manage cloud files without the command line. Everything Rclone Browser did, and much more:

- **Modern design** in black and gold or warm light, with a one-click **light / dark** switch next to the app name: the new theme spreads in a circle from the button
- **All your clouds in one place**: Google Drive, OneDrive, Dropbox, pCloud, S3, SFTP, encrypted remotes and every other rclone storage type, using your existing rclone configuration. Logos for 34 popular services are included; you can [add your own](docs/remote-icons.md).
- **File Explorer–style tabs**: open several remotes, or the same remote several times (Ctrl+T)
- **Icons and Details views**: extra large to small icons (Ctrl + mouse wheel), or a sortable list with name, size, modified date, type, extension and path. **Folder sizes** can show in the Size column too (⋯ → *Show folder sizes*)
- **Search** a remote by name, subfolders included (Ctrl+Shift+F), and jump to any file or folder found
- Upload, download, create folders, rename, move and delete; drag files and folders from your file manager onto the list or onto a folder to upload them
- **Transfers you can pause and resume**, with live progress, speed and time left, and an optional **speed limit** for all of them (`10M`, or a timetable such as `08:00,2M 19:00,off`)
- **Desktop notifications** when transfers and mirrors finish and when scheduled tasks start (can be turned off in Preferences)
- A **sound** when a transfer finishes or fails, and the computer is **kept awake** while transfers run (both can be turned off in Preferences)
- Saved **tasks**: store a transfer once, run it again with one click (or as a dry run), or **schedule** it to run by itself (every N minutes or hours, daily, or on chosen weekdays)
- **[Mirror](#mirror)**: keep a folder identical on your other clouds or on this PC. **Check** exactly what would change first, then **sync** with one click or on a **schedule**; removed files are kept in a trash folder on each copy
- **Tools** on every remote: compare folders, copy between remotes (with a remote folder browser), two-way sync (bisync), remove duplicates and empty the trash
- **File Explorer–style navigation**: Back, Forward and Up (Alt + arrow keys or the mouse's side buttons), an address bar you can also type a path into (Ctrl+L), and a filter for the current folder (Ctrl+F). The file buttons appear when something is selected, and **⋯** holds the rest; right-click offers the same
- A **details pane** (the ⓘ button) shows a preview of the selected photo, its size, date and location, a checksum on request, the folder's size and how full the remote is. In Icons view, photos show as small pictures
- **Open** a file in its usual app: it is downloaded to a private folder first; programs and scripts are never opened
- Remotes and saved tasks sortable by name, type or (remotes) your own order
- Mount remotes as drives with a choice of cache mode, **mounted again by themselves** when the app starts, and stream media to a player such as [VLC](https://www.videolan.org/)
- **Start when you log in**, quietly in the system tray, so scheduled tasks, mirrors and drives are back after a restart (*Settings → Interface*). Starting the app again brings its window to the front
- **Updates itself**: Rclone Explorer and the bundled rclone are kept up to date from inside the app, every download checksum-verified; your settings, tasks and mirrors are kept

![Remotes on the Home page](docs/home.png)

![A running transfer](docs/transfers-dark.png)

![Details view in light mode, with folder sizes](docs/details-light.png)

![Search in a remote](docs/search-light.png)

## Mirror

Keep a folder, or any sub-folder, identical on your other clouds, each copy in a folder you choose: for example `Google Drive:Photos/Trips` → `pCloud:Backups/Trips` and `Koofr:Photos/Trips`. A folder on this PC works too, as the source (back up `D:\Photos` to your clouds) or as a copy (keep an offline copy of a cloud folder on your computer).

1. Open **Mirror** in the sidebar and click **New mirror**.
2. Pick the folder to mirror, on a remote or, with **This PC**, on your computer. Its size and file count show as you select it.
3. Switch on the remotes that get a copy and choose the folder on each, typed or picked with **Remote…**. Switch on **This PC** for a copy on your computer; your home, Desktop and Documents folders themselves are refused (a mirror removes whatever is not in the source), folders inside them are fine. If that folder already holds files, the dialog says what will happen to the ones that are not in the source.
4. Click **Check** to list exactly what would be added, updated or removed, without changing anything, then **Apply these changes**. Or click **Sync** to go straight ahead; syncs run as normal transfers on the Transfers page.
5. Leave the mirror on **Manual**, or click the chip on its card to run it on a schedule.

Files the source removed or replaced are kept in `_SyncTrash/<date>/` on each copy (for a copy on this PC, in a `_SyncTrash` folder next to it) unless you choose otherwise. **Clean up trash** deletes old snapshots, and **History** lists every check and sync with the files that changed.

![The Mirror page: a check found 53 changes; each copy shows its size, file count and a Matches or Differs badge](docs/mirror.png)

![New mirror: choosing the folder on pCloud and Koofr](docs/mirror-destinations.png)

![Mirrors with a folder on this PC: Holidays photos backed up to pCloud and Google Drive, and an offline copy of the Taxes folder](docs/mirror-pc.png)

![An offline copy on this PC next to the Dropbox copy](docs/mirror-pc-destination.png)

## Getting started

### Windows 10 / 11

Two downloads on the [latest release](../../releases/latest), the same app:

- **Installer:** `RcloneExplorer-<version>-windows-x64-setup.exe`. It asks who it's for: **only you** (the default: no administrator rights, into `%LOCALAPPDATA%\Programs\Rclone Explorer`, updates run without prompts) or **anyone who uses this computer** (into `C:\Program Files\Rclone Explorer`, with an administrator prompt). `/CURRENTUSER` or `/ALLUSERS` on the command line choose without asking. It adds a Start menu entry and an uninstaller, which asks whether to also delete your settings, saved tasks and mirrors (your rclone remotes are always kept). Settings live in your user profile either way.
- **Portable:** `RcloneExplorer-<version>-windows-x64-portable.zip`. Extract it to any folder (even a USB stick) and run `Rclone Explorer.exe`. Everything stays in that folder.

Coming from 5.4.2 portable? It cannot update itself to 5.4.4 or later (the download was renamed): download the portable zip once by hand, as described below.

Windows may show "Windows protected your PC" because the app is not code-signed: click **More info**, then **Run anyway**.

**Updating:** Rclone Explorer checks for a new version once a day and offers it; a gold dot on **Help** in the sidebar shows an update is ready (or use **Help → Check for updates…**, which checks Rclone Explorer and rclone together). **Update now** downloads it, checks it against the published checksum, installs it and restarts; your settings, saved tasks, mirrors, rclone and remotes are kept. To update the portable version by hand instead, do not delete the old folder: extract the new zip elsewhere and copy `Rclone Explorer.ini`, `tasks.bin`, `mirrors.json`, `mirror_history.json` and the `rclone` folder into it. A new portable folder that starts without saved tasks and mirrors offers to bring them over from the installed copy or a portable folder next to it, and **Settings → Tasks & mirrors** shows where they are kept and imports them from any other copy, with their schedules.

Mounting remotes as drive letters needs [WinFsp](https://winfsp.dev/).

#### With Scoop

```
scoop bucket add rclone-explorer https://github.com/Jackpison/RcloneExplorer
scoop install rclone-explorer
```

Settings, saved tasks, mirrors and the bundled rclone are kept when Scoop updates the app (`scoop update rclone-explorer`); a copy installed with Scoop points you there instead of updating itself.

### Linux (x86_64)

1. Download `RcloneExplorer-<version>-x86_64.AppImage` from the [latest release](../../releases/latest).
2. Make it executable: `chmod +x RcloneExplorer-*.AppImage` (or *Properties → Allow executing as program*).
3. Run it.

Works on most distributions (Ubuntu, Fedora, Debian, Mint, Arch, openSUSE…). If it does not start, install FUSE 2 (`sudo apt install libfuse2t64` on Ubuntu 24.04+, `libfuse2` on older releases) or run it with `--appimage-extract-and-run`. Mounting needs FUSE 3 (`fuse3`).

Your existing rclone remotes appear automatically on both systems. If you have none yet, click **New remote** on the Home page (or **+** next to *Remotes* in the sidebar) to set one up: pick the service, give it a name and sign in with your browser (or fill in a short form for servers such as SFTP or WebDAV). You can also choose **Set up in rclone config** to answer rclone's own questions in a terminal. Right-click a remote to sign in again, edit it in rclone config or remove it. The **[user guide (PDF)](docs/Rclone-Explorer-Guide.pdf)** explains every feature in detail, with screenshots.

## Upgrading from Rclone Browser (4.x and older)

Rclone Explorer is the new name of Rclone Browser, so your settings and saved tasks carry over.

- **Windows, portable:** extract the new zip to a new folder, then copy your old `RcloneBrowser.ini` (4.x) or `RcloneExplorer.ini` (5.0), and `tasks.bin`, next to `Rclone Explorer.exe`. The settings are picked up automatically on the first start; the old file stays untouched as a backup.
- **Windows, not portable (no ini file):** nothing to do, settings are kept.
- **Linux:** nothing to do. Settings stay in `~/.config/rclone-browser/` on purpose.

## Where things are stored

**Windows (installed with the setup):** the program in `%LOCALAPPDATA%\Programs\Rclone Explorer` (for you only) or `C:\Program Files\Rclone Explorer` (for all users), settings in the registry and `%LOCALAPPDATA%\rclone-browser\rclone-browser` (saved tasks, mirrors, an updated rclone), your rclone configuration in `%APPDATA%\rclone\rclone.conf`.

**Windows (portable):** `Rclone Explorer.ini` next to the exe switches portable mode on, and everything stays in the app folder:

| What | Where |
|---|---|
| rclone | `rclone\rclone.exe` (updated from inside the app) |
| rclone configuration | `%APPDATA%\rclone\rclone.conf` by default; copy it to `rclone\rclone.conf` to take your remotes with you |
| Settings / saved tasks | `Rclone Explorer.ini` / `tasks.bin` |
| Mirrors / their history | `mirrors.json` / `mirror_history.json` (next to `tasks.bin`) |
| Remote logos | `icons\remotes\<type>.png` (see [remote-icons.md](docs/remote-icons.md)) |
| Photo previews | a `thumbnails` cache in your local app data, outside the app folder |
| Documentation | `docs\` |
| Qt plugins | `qt\plugins` (located via `qt.conf`) |

Photo previews are cached in `%LOCALAPPDATA%\rclone-browser\rclone-browser\cache\thumbnails` on Windows and `~/.cache/rclone-browser/rclone-browser/thumbnails` on Linux. Files you **Open** are downloaded to `%TEMP%\RcloneExplorer-open` on Windows and `~/.cache/rclone-browser/rclone-browser/RcloneExplorer-open` on Linux; both folders are private to your user account and can be deleted at any time.

*Start when I log in* adds `RcloneExplorer` under `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run` on Windows and `~/.config/autostart/rclone-explorer.desktop` on Linux; the Flatpak asks your desktop instead.

**Settings → Tasks & mirrors** shows the folder this copy uses, with an **Open** button, and **Import from another copy…** brings over another copy's saved tasks and mirrors (those already here are skipped). If saving tasks or mirrors fails, for example in a read-only folder or on a full disk, the app says so instead of losing them silently.

**Linux:** settings in `~/.config/rclone-browser/`, the rclone updated by the app in `~/.local/share/rclone-browser/rclone-browser/`, your rclone configuration in its usual place (`~/.config/rclone/rclone.conf`). To make the AppImage portable, create a folder named like the AppImage plus `.config` next to it (for example `RcloneExplorer-<version>-x86_64.AppImage.config`); settings and an updated rclone then stay beside the AppImage. Your own remote logos go in `~/.local/share/rclone-browser/rclone-browser/icons/remotes/` (or `icons/remotes/` next to the AppImage in portable mode).

## Removing Rclone Explorer

Your rclone remotes (`rclone.conf`) are never deleted by any of these; remove them first with right-click → **Remove…** on the Home page if you want.

If *Start when I log in* is on, turn it off first in *Settings → Interface* (the Windows uninstaller removes it by itself).

- **Windows, installed:** *Settings → Apps → Installed apps → Rclone Explorer → Uninstall*. It asks whether to also delete your settings, saved tasks and mirrors.
- **Windows, portable:** delete the folder. Everything the app wrote is in it.
- **Scoop:** `scoop uninstall rclone-explorer` keeps your settings, saved tasks and mirrors for a later install; `scoop uninstall --purge rclone-explorer` deletes them too.
- **Linux, AppImage:** delete the `.AppImage` file. To also delete your settings, saved tasks and mirrors, delete `~/.config/rclone-browser/` and `~/.local/share/rclone-browser/` (or the `.config` folder next to a portable AppImage).
- **Linux, Flatpak:** `flatpak uninstall io.github.jackpison.RcloneExplorer` keeps your settings; add `--delete-data` to delete them too.

## Keyboard shortcuts

| Shortcut | Action |
|---|---|
| Ctrl+T / Ctrl+W | New tab / close tab (or middle-click the tab) |
| Ctrl+F | Filter the current folder |
| Ctrl+Shift+F | Search this folder and its subfolders |
| Ctrl+Shift+1 / Ctrl+Shift+2 | Icons view / Details view |
| Ctrl + mouse wheel | Bigger / smaller icons |
| Enter, double-click | Open a folder or file |
| Alt+Left / Alt+Right | Back / Forward (or the mouse's side buttons) |
| Alt+Up, Backspace | Parent folder |
| Ctrl+L | Type a path in the address bar |
| Alt+P | Show or hide the details pane |
| F5 · F7 · F2 · Del | Refresh · New folder · Rename · Delete |
| Ctrl+U / Ctrl+D | Upload / Download |
| Ctrl+Q | Quit (asks first if transfers, mounts or streams are running) |

## Security

- Cloud credentials stay in rclone's own configuration; the app never stores them. A config password is kept only in memory and passed to rclone via an environment variable.
- *Add a remote* sends what you type to rclone in a request to its helper on this computer, never on a command line; the helper accepts only requests with a random password made for that window. Passwords are scrambled by rclone in `rclone.conf`, as `rclone config` does. A remote whose setup is cancelled or fails is removed again.
- rclone updates are HTTPS-only, verified against rclone's SHA-256 checksums, size-limited and test-run before installation.
- rclone and media players are started without a shell, so file names cannot inject commands.
- **Open** refuses programs, scripts, shortcuts and installers, and asks before downloading a file over 200 MB. On Windows the copy is marked as downloaded from the internet, so Windows and Office treat it with the usual care. Photo previews are decoded only from images up to 25 MB, with a size check before decoding, so a crafted picture cannot exhaust memory.
- Starting the app a second time only asks the running one to show its window, over a connection that only your user account can open. Drives remembered for mounting again are checked when read back, so an edited settings file cannot slip an option to rclone.
- The Windows build enables Control Flow Guard, CET shadow-stack compatibility, ASLR and DEP.
- Settings, saved tasks and mirrors are written in place with a complete copy kept beside them until done, so a crash or a full disk cannot lose them.
- To report a security problem, see [SECURITY.md](SECURITY.md).
- Releases are built by GitHub Actions from this repository with every action and build tool pinned to an exact version and checksum; each release publishes SHA-256 checksums. Both packages are launched in a self-test before publishing.

## Code signing policy

Windows releases are not code-signed yet, so Windows may warn about `Rclone Explorer.exe` the first time it runs (see [Getting started](#getting-started)). To check that a download is genuine, compare its SHA-256 checksum with `SHA256SUMS.txt` on the release page (in PowerShell: `Get-FileHash <file>`).

- Every release is built from this repository by the [Update workflow](.github/workflows/update.yml) on GitHub Actions, never on a personal computer.
- Committers, reviewers and release approvers: [Jackpison](https://github.com/Jackpison)
- The download also contains files from other projects (the Qt libraries and rclone), as published by those projects.

## FAQ

**Is Rclone Explorer the same as Rclone Browser?**
Yes. Rclone Explorer is the continuation of [Rclone Browser](https://github.com/mmozeiko/RcloneBrowser) (by mmozeiko, DinCahill and kapitainsky) under a new name, with a new design and new features such as mirrors, schedules and tabs. If you searched for an *Rclone Browser download* or an *Rclone Browser alternative*, this is it: settings and saved tasks of Rclone Browser carry over.

**Is it free?**
Yes, free and open source under the MIT license, with no account, no telemetry and no ads.

**Do I need to install rclone separately?**
No. The Windows and Linux downloads include rclone and keep it up to date. Your existing rclone remotes appear automatically.

**Which cloud services work?**
Every storage type rclone supports: Google Drive, OneDrive, Dropbox, pCloud, Koofr, Filen, Amazon S3, Backblaze B2, SFTP, WebDAV, encrypted remotes and more than 70 others.

**Is there an rclone GUI for Linux?**
Yes, this one: an AppImage for 64-bit Linux that runs on Ubuntu, Fedora, Debian, Mint, Arch, openSUSE and others.

## Privacy

Rclone Explorer has no account, no telemetry and no analytics. It only connects to other systems in these cases:

- **Your storage:** it runs rclone against the cloud services and servers you set up, when you browse, transfer, mount, stream, sync or mirror, and when it mounts remembered drives again at start. The details pane asks the remote how full it is, and checksums or folder sizes only when you click. Photo previews download photos up to 25 MB from your own remote, only for the folder you are looking at (turn them off in ⋯ → *Photo previews*).
- **Adding a remote:** rclone itself sets up the remote and, for services you sign in to in the browser, talks to that service's sign-in page. While the *Add a remote* window is open, the app talks to rclone through a private helper (`rclone rcd`) that listens only on this computer (127.0.0.1) and only answers the app. After setup, the app lists the new remote's top folder once to check that it works.
- **Rclone Explorer updates:** at most about once a day it asks `api.github.com` for the newest Rclone Explorer release, and when you install an update it downloads it from `github.com`. Nothing about you or your files is sent. Turn the automatic check off in **Settings → General → Updates**. (The Flatpak does not check: Flathub updates it.)
- **rclone updates:** at most about once a day it asks `downloads.rclone.org` for the newest rclone version number, and when you install an update it downloads rclone from `downloads.rclone.org` (or `github.com/rclone/rclone` as a fallback). Nothing about you or your files is sent. Turn the automatic check off in **Settings → General → Updates**.
- **Links:** the website, GitHub and documentation links open in your browser only when you click them.

Settings, saved tasks, mirrors and their history are stored only on your computer (see [Where things are stored](#where-things-are-stored)). Cloud credentials stay in rclone's own configuration.

## Feedback

Feedback and bug reports are welcome! Please [open an issue](../../issues) and include the output from *Show Output* on the transfer card if something fails.

## Building from source

Every push is built and tested by GitHub Actions (`.github/workflows/update.yml`) for Windows, Linux and the Flatpak. Pushing a tag that matches `VERSION`, such as `v5.4.4`, publishes a release with the Windows installer and portable zip, the AppImage and their checksums.

**Windows:** Visual Studio 2022 or newer (C++ desktop development), CMake 3.21+, Ninja and Qt 6.10+ for MSVC 64-bit (including Qt SVG). From a *x64 Native Tools Command Prompt*:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.10.3\msvc2022_64
cmake --build build
ctest --test-dir build
```

**Linux:** a C++20 compiler, CMake, Ninja and Qt 6.10+ (Qt SVG included), e.g. on Ubuntu `sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-svg-dev`:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/build/rclone-explorer
```

The user guide is generated with `python docs/guide/build_guide.py` (needs `pip install reportlab pillow` and the DejaVu fonts, `fonts-dejavu-core` and `fonts-dejavu-extra` on Ubuntu); the screenshots come from a demo set-up in `tools/screenshots/`. The website lives in `site/` and is published to GitHub Pages by `.github/workflows/pages.yml`.

## Credits

Based on Rclone Browser by [mmozeiko](https://github.com/mmozeiko/RcloneBrowser), [DinCahill](https://github.com/DinCahill/RcloneBrowser) and [kapitainsky](https://github.com/kapitainsky/RcloneBrowser). Interface icons from [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons) by Microsoft (MIT). Licensed under the MIT license.
