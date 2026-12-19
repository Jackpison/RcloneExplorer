# Roadmap

Ideas for future updates. They are collected here and shipped together in one
release rather than one at a time. Tick an item off (or remove it) once it is
in a release, and mention it in `CHANGELOG.md`.

## Planned for 5.5.2

Collected until there is enough for a release. Done items are ticked; the
changelog section and the `VERSION` bump are written only when the release is
ready.

- [x] Tried by the owner on Windows with the `dev` builds: the new Settings
  and Home, encryption, the folder drag onto Mirror, history, Retry,
  preview, shortcuts, tabs, light and dark, the "Anyone" install, Import from
  another copy, 150 % scaling, and after the merge downloads, uploads, big
  folders, Mirror and saved tasks. Still untested: a real expired Google
  Drive or OneDrive sign-in (*Sign-in expired* / *Reconnect*).
- [x] **New Settings window** (asked for on Reddit): a sidebar with General,
  Appearance, Transfers, Drives, Notifications, Updates, Network, Tasks &
  mirrors and Advanced, a *Find a setting* box, switches and plain
  explanations. New *Transfers* page: files at once, a speed limit (optionally
  only during certain hours), what to do when a file already exists, compare
  by checksum and attempts. The transfer window, quick download and drop
  upload now start from these values (they used fixed ones before); a saved
  task's own options still win, mirrors are unaffected. New *Drives* page:
  default cache, read-only, cache size and folder. The raw rclone option boxes
  moved to *Advanced*. Changelog notes: the mount window's cache choice is no
  longer overridden by the old default `--vfs-cache-mode writes` (it moved
  into the mount window's own default); existing settings carry over.
- [x] **Memory and disk check**: Transfers keeps the newest 30 finished cards
  (an app left running with schedules for weeks kept every card and its log);
  the output box of short jobs such as *Show directories tree* keeps its
  newest 20 000 lines. Checked: no leaks in the app's own code (only 1.5 KB
  inside Qt's desktop plugin), memory flat at about 60 MB after opening a
  5 000-file folder 12 times, about 0.05 % CPU when idle, no leftover rclone
  processes. Already in place: thumbnails capped at 96 MB in memory and
  150 MB on disk, opened files cleaned up after a day, logs capped, mirror
  history capped at 100 runs.
- [x] **New Home page**: a greeting, your remotes with how much space is free,
  *Get started* cards (Add a cloud, Sync a folder, Use as a drive, Schedule
  a task; *Hide* removes them, *Settings → Appearance* brings them back) and a
  slim activity bar at the bottom while something runs (transfers, drives,
  last mirror, next scheduled run). With no remotes yet, a welcome page with
  three steps, an *Already use rclone?* note and what the app can do. Free
  space is asked of each cloud in the background (at most 3 at a time,
  cached 10 minutes). The cards fit two per row on a narrow window.
- [x] **Golden light mode**: gold text and icons are warmer (#8A6400, still
  easy to read), the backgrounds are cleaner off-white, highlights a little
  stronger; large shapes (the details-pane cloud, progress and storage bars,
  folder-type remote tiles) use the bright button gold.
- [x] **Smoothness check**: measured with a stall detector while opening a
  5 000-file folder, switching views, select-all, filtering, scrolling,
  changing pages and opening Settings: no pause over 0.1 s except the
  light/dark switch (about 0.16 s, Qt restyling every window once, already
  hidden by the switch animation).

- [x] **Setup stayed running after "Anyone who uses this computer"**: the
  first setup closed its hidden window, which Windows ignores, so it kept
  running unseen, held its own file and blocked signing out. It now ends
  properly. A new check on GitHub's Windows machine clicks through the
  whole setup for "Only for me", "Only for me" with the app starting, and
  "Anyone", and confirms that nothing is left running and the setup file can
  be deleted.

Ideas from Reddit, to discuss before building:

- [x] **Encrypt while uploading**: the upload window has *Store as: Normal /
  Encrypted*, and right-clicking a remote offers *Set up encryption…*, which
  makes an rclone crypt remote in a few clicks (folder, password, hide names).
  The choice is remembered per remote; a folder already used by another
  encrypted remote is refused. Checked under Linux with real rclone: the files
  on the cloud are scrambled, names too, and open normally through the new
  remote; no password in any log; no memory errors. Cryptomator vaults are not
  planned: rclone doesn't support them, and writing the encryption ourselves
  is too risky.
- [x] **Make "sync a folder from this PC" easy to find**: the Home card is
  now *Sync a folder* and opens a new mirror with *This PC* already chosen;
  the Mirror page has a *From this PC…* button, and a folder dragged from the
  file manager onto the Mirror page starts a new mirror of it. On a narrow
  window the Mirror page's less used buttons show only their icon.
- [x] **Transfer history**: *Transfers → History* lists finished transfers
  across restarts (at most 500, in `transfer_history.json` beside the saved
  tasks), with *Clear history*. Mirrors keep their own history.
- [x] **Retry a failed transfer**: a *Retry* button on a failed card runs the
  same command again in a new card. A failure now says "Failed after …"
  instead of "Stopped after …".
- [x] **Quick preview**: the space bar (or *Preview* in the right-click menu)
  shows a photo (up to 25 MB) or the first 256 KB of a text file, read by
  rclone in the background and stopped when the window closes.
- [x] **Keyboard shortcuts list**: *Help → Keyboard shortcuts*.
- [x] **Home, second round**: wide remote cards with *Open*, *Mirror* and
  *Drive* buttons on hover; **Almost full** in red over 90 %; **Sign-in
  expired** with a *Reconnect* button (only for browser sign-in services, and
  only for rclone's token errors, never a network error); files dropped on a
  card upload there; **Search all clouds** in the header (skips this PC's own
  disks and signed-out remotes, one remote after the other); **Pinned
  folders** (right-click a folder → *Pin to Home*, at most 20, checked when
  read back); **Recent activity** with *Retry* and *See all*; **Next up** (the
  next scheduled run, how the mirrors are, or a mirror not synced yet); *Get
  started* shows only unused features; the running bar stays at the bottom.
  Fixed along the way: the multi-remote search could show an empty *Where*
  column (an unset flag). Checked under Linux: every part in light and dark,
  a 1000×580 window, a real drag from another program, Reconnect, Retry,
  pins, search, mount and mirror buttons; 14 test suites; no memory errors.
- [x] **Polish**: one rounding scale across the app (cards 12 px, controls
  8 px, menu items 6 px), larger remote cards on Home so names fit, Transfers
  and Saved tasks show an icon and a short line when empty, and the tray rows
  in Settings got matching icons.
- [x] **Stray small windows on Windows**: with *Get started* hidden, its
  cards opened as three small empty windows at every start. They now belong
  to Home from the start. A new manual check, `windows-ui.yml`, walks the app
  on GitHub's Windows machine (pages, Settings, tray, a second start, hidden
  Get started, a start in the tray) and fails on any extra window.
- [x] **A new encrypted remote opens empty**: setting one up now makes its
  folder, and an encrypted remote whose folder doesn't exist yet says
  "Nothing here yet" instead of an error (also in *Search all clouds*).
- [x] **Contributed fixes (pull request #4 by N4YuC4)**: crashes and stuck
  rclone processes when a window or transfer closes at the wrong moment,
  safer updaters (size limits, no symbolic links, the old rclone kept if the
  new one fails), the single-instance lock per user, saved tasks and mirrors
  keeping their own transfer options, and 4 new test suites (18 in all).
  Reviewed for anything harmful before merging; none found.
- [x] **Check-up**: if rclone can't read `rclone.conf`, its reason is shown
  once and in the status bar, Home shows the empty page, and the list is read
  again when you come back to the app; a cancelled password no longer shows
  a vague error; unused code removed; the status bar shows plain text only.
  Checked: static analysis, all tests, the memory checker, both walkthroughs.
  Dependabot now offers updates to the pinned GitHub actions (weekly, one
  pull request against `dev`, a week after a release).
- [x] **Audit, section by section** (normal use, bad input and cancelling for
  each action):
  - New folder and Rename refuse names with `/` or `\\`, `.` and `..`, and
    drop spaces at the ends; before, `../x` made a folder outside the remote.
  - Move refuses a folder outside the remote; Delete never takes the top of
    a remote, whatever the buttons say.
  - A real Sync run asks first, since files only at the destination are
    deleted; empty source or destination is caught with a clear message.
  - Cancel (and Stop on Mirror) lets rclone stop on its own first, so it
    removes its half-written `.partial` file (Linux; Windows can't ask a
    console program, so it is ended straight away as before).
  - Switching Details/Icons with thousands selected took 2 s; now instant.
    Same fix for the filter hiding selected items.
  - Storage bars on Home came back blank after the list of remotes was read
    again (refresh, coming back to the app); fixed.
  - The theme switch now animates two ready-made pictures, so no frame
    repaints the window.
  - GitHub first in the Help menu.
- [ ] **Retake the screenshots** in `docs/`: they still show 5.4.4.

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
