# Roadmap

Ideas for future updates. They are collected here and shipped together in one
release rather than one at a time. Tick an item off (or remove it) once it is
in a release, and mention it in `CHANGELOG.md`.

## Still to do

- [ ] A real expired Google Drive or OneDrive sign-in, to confirm *Sign-in
  expired* and *Reconnect* on Windows.
- [ ] Mac: macOS sometimes stops telling other programs, such as a screen reader,
  about one item of a window (error -25202; seen for a button, for a row of the
  sidebar and for a whole tab with its files, on Intel and Apple chips). It is on
  the screen and works. `walk.sh` prints a NOTE when it happens.

## Maybe later

Ideas from users. Nothing is planned or promised.

- **Dual panel**: two folders side by side in the file browser, to drag files
  and folders between two clouds. Asked for by a user in December 2026.
  Today: *Tools → Copy to another remote…*. If it is ever built: off by
  default, and a mockup first.

- **Translations**: asked for in issue
  [#15](https://github.com/Jackpison/RcloneExplorer/issues/15) (German, French,
  Spanish). The owner decided against them on 24 December 2026.

## Waiting for rclone

- **FileLu, files at the top**: worked around in the app (`fileSpec()` and
  `cat()` in `src/rclone_commands.cpp`), reported as
  [rclone/rclone#10811](https://github.com/rclone/rclone/issues/10811). Once it is
  fixed there and every rclone the app supports has the fix, both can go. Two
  other people opened a fix there on 30 December 2026 (#10814 and #10815).

## Plan on hold

**On hold** (owner, 20 December 2026): not to be built until users
ask for these. The app is in a good place; keep this plan ready. Written with the
owner on 20 December 2026. Order of work: 5, then 4 along the
way, then 1, 2, 3, 6. Each item goes to `dev`, is tested here (build, tests,
ASan, Linux walk, `windows-tests.yml`) and then by the owner on Windows before the
next item starts. Mockups first for anything with new screens (1, 2, 3).

### 1. Two-way sync, in Mirror

Shipped in 5.7.0.

### 2. Back up and restore your setup

*What you'll see*: *Settings → Tasks & mirrors → Back up…* saves one
`.rcebackup` file (a zip) with saved tasks, mirrors and their schedules,
transfer history, pinned folders and app settings. A tick, off by default,
adds your rclone remotes; then a password is required and that part is
encrypted. *Restore…* shows what's inside and asks before replacing
anything; remotes with a name you already have are skipped, never
overwritten.

*How it works*: the same files the import already reads (`tasks.bin`,
`mirrors.json`, the settings file, `transfer_history.json`). Remotes go in
as a copy of `rclone.conf` encrypted by rclone itself (`rclone config
encryption set` on that copy, the password passed through the environment,
never the command line), so restoring needs only rclone and the password.
No home-made encryption. Every file read back is
validated as the import does today (size caps, JSON checks, no paths
outside the data folder).

*Safety*: secrets never in plain text inside the backup; restore never
deletes; the backup's version is checked so a newer backup can't half-load
into an older app.

*Tests*: round trip (back up, wipe, restore, compare), a damaged file, a
wrong password, a backup from 5.6.0 restored into 5.7.0.

### 3. Translations

Not wanted (owner, 24 December 2026).

### 4. Keyboard and screen-reader pass

*What you'll see*: every page usable with Tab, arrows, Enter, Space and Esc
alone, with a visible focus ring; screen readers (Narrator, NVDA, Orca)
read every button by name. Today only 13 widgets have accessible names, and
icon-only buttons (Refresh, Pause, Close, the ⋯ menus) read as nothing.

*How it works*: `setAccessibleName` on icon-only buttons and custom cards,
a sensible tab order on Home, Mirror, the remote page and Settings, focus
styles in `theme.cpp`, keyboard access to the hover-only buttons on Home
cards. A test walks every page's widgets and fails on a visible button
without a name or text; the Windows walk gains a UI Automation check.

### 5. Windows check for Cancel

Shipped in 5.7.0.

### 6. More Linux packages

- **AUR** (Arch): a `PKGBUILD` that installs the release AppImage or builds
  from source, kept in a separate AUR git repository the owner owns.
- [x] `.deb` and `.rpm`: `packaging/linux/make-packages.sh`
  makes them from the AppImage's files; `test-package.sh` installs, starts,
  reinstalls and removes them on six systems in CI. They are not signed and
  there is no repository, so the app points to the download page.
- Before each submission, read that place's rules on AI help (lesson from
  Flathub). AUR's rules and the Debian package page get checked first.

### Decisions needed from the owner
- Backup: include remotes as an option (password-protected), or never?
- Linux: AUR and `.deb` both, or `.deb` only?

## Shipped in 6.0.2

- [x] Windows: an app installed for everyone is updated for everyone (found by a user on
  Reddit). Inno Setup ignores `UsePreviousPrivileges` without its own "for me / for all"
  box, so `InitializeSetup` in `installer.iss` does it. Tests: `update-everyone`,
  `update-refused`.
- [x] *Rename* and *Move* never replace a file.
- [x] Two installed copies: each updates itself, they don't run at once, and removing one
  keeps the settings.

## Shipped in 6.0.1

- [x] *Upload* and *New folder* into a selected folder (issue
  [#13](https://github.com/Jackpison/RcloneExplorer/issues/13)).
- [x] *Start when I log in* with two copies of the app: the newest one starts.
- [x] FileLu: files at the top of the account (see *Waiting for rclone*).
- [x] Mac: a vault unlocked right after quitting during an upload could look empty for
  minutes (3 of 70 tries on GitHub's Mac, 1 January 2027; the encrypted file was always
  complete). rclone listed the file while it cloned it to its place and kept the wrong
  size. Only for remotes that are a folder on the same Mac, as in the test;
  `RCLONE_LOCAL_NO_CLONE` in `rclone_rc.cpp` avoids it: 90 of 90 tries passed with it.
- [x] macOS 26: the *Mac* workflow's walk passed on an Apple chip (1 January 2027).

## Shipped in 6.0.0

Released 24 December 2026.

- [x] Ideas taken from Rclone UI (own code): missed schedules are made up
  for (`src/schedule_book.cpp`), *What takes up space* (`src/space_tree.cpp`,
  `src/space_dialog.cpp`) and *Download from a link* (`src/link_download.cpp`; the
  link goes to rclone in a private file, never on a command line).
- [x] The explanation box of New mirror (`src/explain_box.cpp`) also in Upload,
  Download, Mount, Two-way sync and New encrypted folder.
- [x] The **Features** page (`src/features_page.cpp`, what each row does is in
  `src/main_window_features.cpp`): a row gets its "New" label from the version in
  its last field, so a new feature needs one line there and nothing to remove later.
- [x] Cryptomator vaults: create, unlock, use, lock. Cryptomator's own command-line tool 0.7.1 does the
  work; `src/vault_tool.cpp` downloads it (checksums pinned in `src/vault.cpp`,
  taken after checking the makers' signatures; update both together). rclone
  shows the encrypted folder in a hidden place, the tool shows the vault as a
  drive on top. Not shipped inside the app: its licence is AGPL.
  The Encryption page (`src/encryption_page.cpp`) offers both kinds of encryption and
  lists every encrypted folder.
  Tests: `tests/test_vault*.cpp` (`RB_CRYPTOMATOR` = path of the tool for the
  ones with a real vault) and `tools/windows-tests/vault.ps1`.
  `src/vault_maker.cpp` makes a new one here and copies it to the cloud.
  *Store as: In vault* in the Upload window (`MainWindow::uploadIntoVault`): an ordinary
  rclone copy into the unlocked drive, then locked again. Never *Move* (the files are in the
  drive before they are on the cloud) and never a saved task (needs the password).
  On the Mac the drive needs nothing extra (`tools/mac-tests/walk.sh` tries it).
- [x] Asked for by users: arrows that unfold folders in the list
  view (issue 8), like the list view on by default for new users, and the full transfer window for several files
  or folders (issue 9). Several items are filter rules (`src/drop_upload.cpp`);
  Sync gets `--delete-excluded=false`, or it would delete everything else at the
  destination.

- [x] Mac version: `mac.yml` builds one app for Apple and Intel
  chips (macOS 14.4 or later, as Qt 6.12 needs) and uses it on both (`tools/mac-tests/walk.sh`);
  `update.yml` calls it and puts the disk image into the release. Not signed or
  notarized (needs Apple's paid developer account), so macOS asks the user to
  allow it, and it doesn't update itself: the download page opens.
- [x] Mac: Qt before 6.12 sometimes didn't tell screen readers which files are in a
  tab. The Mac version is built with Qt 6.12.1, which fixes that. Its headers make
  clang drop a null check at -O3 (`OpenLocally::copyName` crashed), so
  `CMakeLists.txt` turns `__builtin_assume` off for clang.
- [x] Linux on ARM, Homebrew and an AUR package: see *Package managers*.

## Shipped in 5.7.1

The mirror window explains *One way* and *Both ways* in a few short lines
(`MirrorDialog::wayLines`); newer build actions from Dependabot.

## Shipped in 5.7.0

Mirrors **both ways** with rclone's `bisync` (`two_way.cpp`; asked for in issue
#6): the newer file keeps its name, the other becomes `.conflict1`; trash on both
sides; a stop when more than half the files (and more than five) are missing or a
side is empty or gone; its memory is in `two-way/` next to `mirrors.json`. An
older version of the app sees no destination in such a mirror and never runs it
one way. A new Mirror page and one-window *New mirror*; copies to the top level of
a remote; a trash folder that works on S3-type and joined storage; Lucide icons;
five styles of file and folder icons (`file_icons.cpp`, `icons/files`);
pages that fade in (`motion.cpp`); a lighter icon view and remembered folder
counts (`mirror_sizes.cpp`), found with a profiler on Windows; no `.partial`
file after Cancel on Windows (`stop_rclone.cpp`); five unneeded runtime DLLs
gone; workflows rebuilt, with ten Windows tests after every `dev` build
(`tools/windows-tests/`).

Tested by the owner on Windows with Google Drive (also a Google Sheet) and the
top level of Dropbox. Tested here as a heavy rclone user: encrypted
`rclone.conf`, 60 remotes, odd and very long file names, 6,000 files in a
folder, crypt, joined and unreachable remotes, log settings in the environment,
rclone 1.60 to 1.76.

Known limits: two spellings of one accented name (NFC and NFD) count as the same
file; a 250-letter name changed on both sides can't get its `.conflict1` name and
needs a first sync again; a cloud without file dates misses edits that keep the
size (the card says so).

## Shipped in 5.6.0

A new Settings window (sidebar, search, Transfers and Drives pages); a new Home
(storage with *Almost full* and *Sign-in expired*, hover buttons, drop to
upload, search all clouds, pinned folders, recent activity with *Retry*, next
up, *Get started*); encrypt while uploading; *Sync a folder* from this PC;
transfer history, Retry, quick preview and a shortcuts list; golden light
mode, one rounding scale and a smoother theme switch; fixes for stray windows
on Windows, the "Anyone" setup staying open, unsafe folder names, a 2 s freeze
with big selections and blank storage bars; contributed fixes from N4YuC4
(pull request #4); a section-by-section audit; Dependabot. Tested on a real PC:
Settings, Home, encryption, Mirror drag, history, Retry, preview, shortcuts,
tabs, light and dark, the "Anyone" install, import, 150 % scaling, and
downloads, uploads, big folders, Mirror and saved tasks after the merge.

## Shipped in 5.5.1

The installer's *Anyone who uses this computer* option works again (it asks
for administrator permission instead of "Access is denied"); simpler installer
text with *Space required* and *Space available*; mounting without WinFsp says
so, links to its download and shows rclone's reason when a mount fails. Tested
on a real PC: update from 5.4.4, start at login, tray notifications, Protected
View, Search on `C:\`, the rclone config window, OneDrive, Google Drive and
Dropbox sign-in, mount, remount after a restart, unmount with a file open,
and the *Anyone* option (administrator prompt, Yes and No).
Tested on GitHub's Windows machine: Scoop update, mounting, the import offer
and the installer.

## Shipped in 5.5.0

*Add a remote* inside the app; a new remote page (Back/Forward, address bar,
selection buttons, ⋯ menu, details pane, photo thumbnails, Open); drag and drop
from the file manager; start at login and remount drives; *Settings → Tasks &
mirrors* with import from another copy; a new installer (who it is for, free
space, delete settings on uninstall, light and dark look); Tools button and a
clearer Help menu; fewer questions when signing in to OneDrive; rewritten user guide and README; plus fixes from two full
code reviews (select-all freeze, Ctrl+Q, wrong exe version, silent save
failures, safer rclone config and file opening).

## Shipped in 5.4.4

Search in a remote; folder sizes in the Details view; one speed limit for every
transfer; desktop notifications on Linux; the installer installs for your user
(`/ALLUSERS` for everyone); only `-portable.zip` and `-setup.exe` for Windows;
plus fixes from a second code review (quitting stopped only every other job,
unsafe saving of tasks, folders that failed to load looked empty, crashes after
a delete, slow reloads of big folders, update and security fixes).

## Shipped in 5.4.3

"portable" in the zip's name (also published under the old name for now);
winget installs the setup; the updater uses full paths; sounds and staying
awake in the Flatpak; installer choice between "for me" and "for all users";
plus fixes from a full code review (Scoop kept no mirrors, freezes when
unmounting and checking a new rclone, unquoted Copy command, safe mirror saving).

## Shipped in 5.4.2

Rclone Explorer updates itself; Windows installer next to the portable zip;
Flatpak ready for Flathub; desktop portal on Linux (native dialogs, system
light/dark, Wayland app id); Mirror asks before writing into another mirror's
source; This PC screenshots; animated light/dark switch (inspired by Magic UI's
[Animated Theme Toggler](https://magicui.design/docs/components/animated-theme-toggler)),
which also hides the restyling pause; shadowed-name warnings tidied.

## Package managers

- [ ] **AUR** (Arch, Manjaro, EndeavourOS): every push tests the package in an
  Arch container, and each release has its files in the `aur-<version>`
  artifact. Publishing is an owner's step, see `packaging/aur/README.md`; then
  change "Coming soon" in README.md and `site/download.html`. New accounts
  were closed on 24 December 2026; https://archlinux.org/news/ says when they open.
- [ ] **Chocolatey**: the package is made and tested after each release. Publishing is
  an owner's step, see `packaging/chocolatey/README.md`; then change "Coming soon" in
  README.md and `site/download.html`.
- [x] **Homebrew**: this repository is the tap. The release job writes
  `Casks/rclone-explorer.rb`; `tools/mac-tests/homebrew.sh` tests it on both
  Macs with each build, and from GitHub after a release.
- [x] **Linux on ARM** (6.0.0): `.deb`, `.rpm` and AppImage, built and tested on
  GitHub's ARM machines, not on a real Raspberry Pi. Qt's ARM build needs glibc
  2.38, so Ubuntu 24.04 and Debian 13 are the oldest.
- [ ] **Windows on ARM**: only if people ask; the normal version runs there.

## Windows

- [ ] **winget** (`winget install Jackpison.RcloneExplorer`): the release
  workflow writes the files (manifest version 1.28.0), and the manual
  *Scoop, winget and Homebrew* workflow checks them with the latest winget and installs and
  uninstalls through winget for both scopes on a real Windows machine (passed
  for 5.5.1). Submitted 17 December 2026 as microsoft/winget-pkgs#509122,
  all checks passed. On 1 January 2027 a moderator
  asked for a `PrivacyUrl` line (policy 1.5.1); `make_manifests.py` writes it for later
  versions, the owner adds it to the pull request. Later versions can be submitted with
  `wingetcreate update`.
- [ ] **Code signing with SignPath, once the app has grown.** SignPath Foundation offers free signing for open-source projects but turned down the first request (November 2026); apply again when the project has more users. Until then releases are unsigned and users check downloads against `SHA256SUMS.txt`.

## Linux desktop

- [ ] **Submit the Flatpak to Flathub** (an owner's step, see `packaging/flatpak/README.md`): take the `flathub-manifest-x.y.z` artifact of a release and open the pull request to `flathub/flathub`. Reviewers may ask about the home folder access and the bundled rclone binary.
