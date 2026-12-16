# Roadmap

Ideas for future updates. They are collected here and shipped together in one
release rather than one at a time. Tick an item off (or remove it) once it is
in a release, and mention it in `CHANGELOG.md`.

## Planned for 5.5.1

Collected until there is enough for a release. Done items are ticked; the
changelog section and the `VERSION` bump are written only when the release is
ready.

- [x] **Installer, "Anyone who uses this computer"**: failed with "Access is
  denied" instead of asking for administrator permission (Setup may not open
  its own file since Inno Setup 6.7, so it couldn't start itself again). It now
  starts again through cmd with `/ALLUSERS`, Windows asks for permission, and a
  No brings the wizard back. The CI installer test now clicks this option.
- [x] **Installer looks**: the Install for page has two plain options and one
  line under them, as other installers do; the folder page says
  "Space required" and "Space available".
- [x] **Mounting without WinFsp**: the mount window said only "Needs WinFsp
  to be installed" and a failed mount showed just "Error" on its card in
  Transfers, so a drive letter silently never appeared. Now the mount window
  checks for WinFsp and, if it's missing, says so with a download link and
  greys out Mount; a mount that fails shows rclone's reason in a message (a
  tray notification for drives mounted again at start) and isn't remembered
  for next time; drives set to mount again aren't tried without WinFsp.
- [x] Windows tests of 5.5.0. Checked on a real PC: update from 5.4.4,
  start at login, tray notifications, Protected View, Search on `C:\`, the
  rclone config window, OneDrive, Google Drive and Dropbox sign-in. Checked
  on GitHub's Windows machine (`scoop-test.yml`, `windows-checks.yml`): Scoop
  update from 5.4.4 keeps tasks and mirrors, mount with WinFsp, remount at
  start, unmount on quit, no mount without WinFsp, the import offer.
- [ ] Still to try on a real PC: remount after installing WinFsp, the unmount
  button with a file open on the drive, the "Anyone" UAC prompt (Yes and No),
  Settings → Import from another copy, 150 % scaling (optional).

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

- [ ] **Code signing with SignPath, once the app has grown.** SignPath Foundation offers free signing for open-source projects but turned down the first request (November 2026); apply again when the project has more users. Until then releases are unsigned and users check downloads against `SHA256SUMS.txt`.

## Linux desktop

- [ ] **Submit the Flatpak to Flathub** (an owner's step, see `packaging/flatpak/README.md`): take the `flathub-manifest-x.y.z` artifact of a release and open the pull request to `flathub/flathub`. Reviewers may ask about the home folder access and the bundled rclone binary.

## Later

- [ ] **Translations**, only if users ask for them.
