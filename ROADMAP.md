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
- [x] **Mirror's folder picker offered the top level of a remote, which Mirror
  then refused** (issue #6 by S-P-4-C-3). The picker no longer lets you choose
  it there and says why; so does Mirror's own message. *Tools* still can.
- [x] **Mirror's trash folder on bucket storage** (S3, B2, Google Cloud Storage,
  Azure Blob, Storj, QingStor), found while checking issue #6. It was
  `remote:_SyncTrash`, a bucket name these refuse, so removing or replacing a
  file failed with an error (nothing was lost). It is now `_SyncTrash` inside
  the destination's bucket. Checked with `rclone serve s3`, not a real cloud.
- [x] **Fewer files in the Windows folder**: five Microsoft runtime DLLs that
  nothing loads are no longer shipped (19 files at the top become 14). The
  build works out which ones are needed; updating removes the old ones.

- [x] **Mirror to the top level of a remote**, only with *Leave the destination
  alone (never remove)* (what issue #6 was after). Typed or shown as `/`; an
  empty box still counts as "nothing chosen". The other two modes refuse it,
  also when an existing mirror is switched. Not on bucket storage, where the
  top level holds buckets.
- [x] **Cancelling a transfer on Windows left a `.partial` file**: rclone was
  killed there. It is now asked to stop (Ctrl+Break in its hidden console, sent
  by a short second start of the app, `src/stop_rclone.cpp`) and killed only
  after 4 seconds; quitting waits for that, with the window already closed.
  `tests/test_stop_rclone.cpp` checks it with a real rclone; the Windows build
  runs it with the rclone it ships.
- [x] **The app felt heavy**, found with a profiler on Windows
  (`tools/windows-tests/profile.h`, `measure.ps1`): in the icon view every file read
  the settings file again whenever the view was laid out or drawn, 800 times per
  step in a folder of 800 files, and the previews of the whole folder were asked
  for instead of only those on screen. Also: the Mirror page counted both sides
  of every mirror again after each check; it now remembers the counts
  (`mirror_sizes.cpp`) and uses bisync's own list for clouds of two-way mirrors.
- [x] **Lucide icons** for buttons and menus (owner's choice, 22 December 2026);
  file types and remotes keep their filled Fluent icons. More room between the
  icon and the text of buttons.
- [x] **Pages fade in** when changed (`motion.cpp`, 150 ms, a picture that moves,
  off when Windows is set to no animations or over Remote Desktop).
- [x] *Set up in rclone config* in *Add a remote* is a card like the others.
- [x] Two-way mirrors: a big folder that was only renamed no longer triggers the
  safety stop; clear messages for a file that is open in another program, and
  for a file here with the name of a folder there. Folder names that end in a
  space work everywhere.
- [x] Found by the Windows tests and their pictures: a click on a mirror card
  was lost when the folder counts arrived while the mouse button was down (Home
  waits now too); Home said *Mirrors in sync* after a check that had found
  changes (also in 5.6.0); links kept the light colour after a switch to dark;
  a file and a folder of one name is explained in Windows' words as well.
- [x] Found by the owner: the result of the last sync stayed on the Mirror page
  after its mirror was removed or changed, and Home's *Next up* went on about a
  removed mirror; "1 bytes" is now "1 byte" (Mirror and *Search*).
- [x] **GitHub workflows rebuilt**: nine names in the Actions list became six
  (two of them GitHub's own). *Build and release* (`update.yml`; the file kept
  its name for the README's badge), *Windows tests* (was: Windows UI walk,
  Windows checks, Installer screenshots; now after every `dev` build by itself),
  *Scoop and winget* (was: two; now after every release by itself), *Website*.
  The long scripts are files now: `packaging/` makes things,
  `tools/windows-tests/` tries them.

## Plan for 5.7.0 (on hold)

**On hold, except item 1** (owner, 20 December 2026): not to be built until users
ask for these. The app is in a good place; keep this plan ready. Written with the
owner on 20 December 2026. Order of work: 5, then 4 along the
way, then 1, 2, 3, 6. Each item goes to `dev`, is tested here (build, tests,
ASan, Linux walk, `windows-tests.yml`) and then by the owner on Windows before the
next item starts. Mockups first for anything with new screens (1, 2, 3).

### 1. Two-way sync, in Mirror: built, not released

Asked for in issue #6; the owner approved it as the only new feature after
5.6.1 (22 December 2026), with the side-by-side design. The other items here
stay on hold. On `dev` since 22 December 2026, together with the fixes of
5.6.1.

- *New mirror* is one window: From, To, **One way** or **Both ways**. Existing
  mirrors are not changed. A two-way mirror is saved so that an older version
  sees no destination and never runs it one way.
- Runs rclone's `bisync` (`two_way.cpp`): the newer file keeps its name, the
  other becomes `.conflict1`; trash on both sides; a stop when more than half the
  files (and more than five) are missing, or a side is empty or gone; its memory is in
  `two-way/` next to `mirrors.json`. The first sync only starts with a click.
- Two folders that were empty at the last sync are combined again, because
  rclone refuses to go on from nothing. A cloud without file dates (some WebDAV
  and FTP) misses edits that keep the size; the card says so.
- Tested with real rclone runs on local folders: in the app, in
  `tests/test_two_way.cpp` (Linux and Windows) and with real clicks on Windows
  (`windows-tests.yml`). The owner tried it with Google Drive, also with a Google Sheet,
  and with the top level of Dropbox (issue #6), on Windows.
- Final audit before the release (23 December 2026): all code changed since
  5.6.0 read once more, unit tests and a click-through under ASan. Fixed: a
  schedule could start while a mirror was being edited or removed; an old lock
  could block a two-way mirror when another program had the same number;
  S3-type storage used another trash path in the first look; clearing the folder
  in the picker selects "Top level"; an edited mirror counts its files again.
- For the release: new Mirror screenshots (README, guide, website).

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

*What you'll see*: *Settings → Appearance → Language* ("System default" plus
the languages that exist); the app restarts in that language. The website
and README say which languages exist and how to help.

*How it works*: the text already goes through `tr()` (about 1 300 strings).
Add `qt_add_translations` with `.ts` files in `translations/`, load
`QTranslator` for the app and Qt's own (buttons such as Cancel), keep
`EnglishPlurals` for English. A CI step fails if new text is missing from
the `.ts` files. Number, date and size formats follow the chosen language.

*Decision for the owner*: which first languages, and who checks them.
Machine-made translations need a native speaker to check before shipping;
start with one or two, marked "help wanted" for the rest. Also check that
long words (German) don't cut off buttons: the walk takes screenshots in
each language.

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

Moved to 5.6.1.

### 6. More Linux packages

- **AUR** (Arch): a `PKGBUILD` that installs the release AppImage or builds
  from source, kept in a separate AUR git repository the owner owns.
- **`.deb`** for Ubuntu/Debian: built in CI from the existing Linux build
  (`cpack` or `dpkg-deb`), attached to the release with its checksum,
  `rclone` as a recommended package. An `.rpm` (Fedora) the same way if it's
  easy.
- Before each submission, read that place's rules on AI help (lesson from
  Flathub). AUR's rules and the Debian package page get checked first.

### Decisions needed from the owner
- Two-way sync: OK that a conflict keeps both copies (renamed) rather than
  "newest wins"?
- Backup: include remotes as an option (password-protected), or never?
- Translations: which languages first, and is there someone to check them?
- Linux: AUR and `.deb` both, or `.deb` only?
- Version: 5.7.0 for this set.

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
  *Scoop and winget* workflow checks them with the latest winget and installs and
  uninstalls through winget for both scopes on a real Windows machine (passed
  for 5.5.1). Submitted 17 December 2026 as microsoft/winget-pkgs#509122,
  waiting for Microsoft's checks. Later versions can be submitted with
  `wingetcreate update`.
- [ ] **Code signing with SignPath, once the app has grown.** SignPath Foundation offers free signing for open-source projects but turned down the first request (November 2026); apply again when the project has more users. Until then releases are unsigned and users check downloads against `SHA256SUMS.txt`.

## Linux desktop

- [ ] **Submit the Flatpak to Flathub** (an owner's step, see `packaging/flatpak/README.md`): take the `flathub-manifest-x.y.z` artifact of a release and open the pull request to `flathub/flathub`. Reviewers may ask about the home folder access and the bundled rclone binary.

## Later

- [ ] **Translations**, only if users ask for them.
