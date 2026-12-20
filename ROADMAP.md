# Roadmap

Ideas for future updates. They are collected here and shipped together in one
release rather than one at a time. Tick an item off (or remove it) once it is
in a release, and mention it in `CHANGELOG.md`.

## Planned for 5.6.1

Collected until there is enough for a release.

- [ ] A real expired Google Drive or OneDrive sign-in, to confirm *Sign-in
  expired* and *Reconnect* on Windows.
- [x] **The update window showed raw HTML on Windows** (`<br>` and the
  *What's new* link as text). The line under the heading now follows the
  box's format, with working links; boxes with file names stay plain text.
- [x] Dependabot's first update of the build actions (pull request #5).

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

## Windows

- [ ] **winget** (`winget install Jackpison.RcloneExplorer`): the release
  workflow writes the files (manifest version 1.28.0), and the manual
  *winget test* workflow checks them with the latest winget and installs and
  uninstalls through winget for both scopes on a real Windows machine (passed
  for 5.5.1). Submitted 17 December 2026 as microsoft/winget-pkgs#509122,
  waiting for Microsoft's checks. Later versions can be submitted with
  `wingetcreate update`.
- [ ] **Code signing with SignPath, once the app has grown.** SignPath Foundation offers free signing for open-source projects but turned down the first request (November 2026); apply again when the project has more users. Until then releases are unsigned and users check downloads against `SHA256SUMS.txt`.

## Linux desktop

- [ ] **Submit the Flatpak to Flathub** (an owner's step, see `packaging/flatpak/README.md`): take the `flathub-manifest-x.y.z` artifact of a release and open the pull request to `flathub/flathub`. Reviewers may ask about the home folder access and the bundled rclone binary.

## Later

- [ ] **Translations**, only if users ask for them.
