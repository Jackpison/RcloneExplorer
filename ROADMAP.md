# Roadmap

Ideas for future updates. They are collected here and shipped together in one
release rather than one at a time. Tick an item off (or remove it) once it is
in a release, and mention it in `CHANGELOG.md`.

## Planned for 5.5.0

Collected here until there is enough for a release (5.4.4 had about 30
changes). Done items are ticked; the changelog section and the `VERSION`
bump are written only when the release is ready.

- [x] **The Windows exe showed version 5.3.7** in Properties → Details (the number was typed into `src/resources.rc` and forgotten). It now comes from `VERSION`, and CI checks it.
- [x] **The user guide (PDF) was from 5.3.1**: old download names, no installer, no in-app updates, no Mirror, Search, folder sizes, speed limit or notifications. Rewritten for 5.4.4 (22 pages, 19 chapters) by a new `docs/guide/build_guide.py`, which takes the version, screenshots and remote icon tables from the repository.
- [x] **A better-looking Windows installer**: it follows Windows' light or dark mode, shows the gold logo instead of the generic box, and has a branded Welcome and Finish page (pictures from `packaging/windows/wizard/make_images.py`). The license page is gone: it defaulted to "I do not accept", and the MIT license asks nothing of users. *Check on Windows: light and dark mode, and at 100 % and 150 % display scaling.*
- [x] **Installer, part 2**: a page asks who it is for again (*Only for me* or *Anyone who uses this computer*), now inside the wizard instead of a plain box before it; the folder page shows the free space on the drive; the *Ready to Install* page is gone (it only repeated the folder); uninstalling by hand asks whether to also delete settings, saved tasks and mirrors (rclone's remotes are always kept). *Check on Windows: choosing "Anyone" asks for administrator permission and installs in Program Files.*
- [x] **The other builds to match**: the winget manifests offer both choices (`winget install` for you, `--scope machine` for everyone); the README and the guide say how to remove each version (installer, portable, Scoop, AppImage, Flatpak), with or without your settings.
- [x] **README**: a contents line, a shorter Mirror bullet, Ctrl+Q, and up-to-date release and guide-building notes.
- [x] **Add a remote inside the app**: *New remote* opens a window instead of rclone config in a terminal: pick a service (12 common ones as tiles, search, or all 70+ that the installed rclone knows), give it a name, then sign in with the browser or fill in a short form (SFTP, S3, WebDAV, …). rclone does every step itself through a private `rclone rcd` on 127.0.0.1, and the questions it asks (such as Google's client-ID warning) are shown in the window. A remote is checked by listing it before it counts as done; a cancelled or failed setup is removed again. *Set up in rclone config* is still offered on every page. Right-click a remote: *Sign in again*, *Edit in rclone config*, *Remove…*. *Not tested here: a real sign-in to Google, Microsoft or Dropbox (the sign-in itself was tested against a stand-in sign-in server).*
- [x] **Start at login, in the tray**: *Settings → Interface → Start when I log in, in the system tray*, so scheduled tasks, mirrors and remembered drives are back after a restart (Windows: the Run key, removed by the uninstaller; Linux: `~/.config/autostart/rclone-explorer.desktop`, quoted for any folder name and pointed at the `.AppImage` file; the Flatpak asks the desktop's Background portal). The entry follows a moved AppImage or portable folder, and an entry removed outside the app turns the option off. Starting the app while it runs now brings its window to the front (before: an "already running" box), over a connection only the same user can open. *Not tested here: Windows, and the Flatpak's portal question.*
- [x] **Remount drives on start**: *Mount again when Rclone Explorer starts* in the mount window (on by default). Unmounting or closing the card forgets the drive; quitting keeps it, and the quit question says so. At start the app waits up to a minute for the network, and on Windows skips a drive letter already in use. What is read back from the settings is checked (no option-like names, absolute folders, known cache modes, at most 32). *Not tested here: Windows drive letters.*
- [x] **Drag and drop from the file manager**: drop files and folders from Explorer or the desktop onto the file list (Details or Icons view), onto empty space or onto a folder, to copy or move them there. Fixed: drops in the Icons view and below the last row did nothing, and a single dropped item got a wrong `./` destination. Dragging files *out* to the desktop is left out: the file would have to be downloaded before the drag can start, which freezes the window on big files.
- [x] **Image previews**: thumbnails of photos in the Icons view, and a large preview in the new details pane (instead of a space-bar preview). Only small images are fetched, decoded safely off the window's thread, and cached.

- [x] **New remote page**: Back, Forward, Up and Refresh beside an address box you can type a path into (Ctrl+L); a command row that changes with the selection (Download, Rename, Move, Delete, and *n selected*); a ⋯ menu matching the right-click menu, with Open, Copy path, Make a copy, Open in new tab and Mirror this folder…; a details pane with the preview, size, date, checksum on request, folder size and how full the remote is; a footer with counts. The Details view is now a flat list of the current folder.
- [x] **Sidebar footer**: Settings and Help only; Help has the update entries, the user guide and GitHub (with GitHub's own logo), and a gold dot when an update is ready.
- [x] **Fixes found along the way**: Ctrl+Q did nothing (also in 5.4.4); the second part of question and warning boxes could show a literal `<br>`; a long mount or stream folder pushed the card's close button out of sight; long headings in message boxes were cut off; counts read "1 item(s)".
- [x] **Tools button and a shorter Help menu**: *Tools* sits next to *Search* (it was at the bottom of ⋯) and its items have icons. Help now has one *Check for updates…* for Rclone Explorer and rclone together, with a single "up to date" message; the "check automatically" switches live only in *Settings → General*; *About Qt* moved into the About window. Fixed: the "Set up in rclone config" card turned white (dark mode) or black (light mode) on hover and hid its title; long message-box text was cut off instead of wrapping.
- [x] **Full app check before release**: code review for bugs and security, every page clicked through in light and dark mode, tests and the memory checker, all three builds on CI. Fixed: opened files went to the shared `/tmp` on Linux (now the user's private cache) and are marked as downloaded from the internet on Windows; more risky file types are refused; the preview cache is private; the Size column cut folder sizes short; the details pane now shows a folder size already worked out; a menu icon and unticked boxes were hard to see in dark mode. README, guide and screenshots updated.
- [x] **Saved tasks and mirrors can't go missing silently**: Settings has a new **Tasks & mirrors** tab showing where this copy keeps them (with Open) and **Import from another copy…**, which brings over another copy's tasks and mirrors with their schedules. A new portable folder that starts empty offers to bring them over from the installed copy or a portable folder next to it. A failed save now shows a warning. Schedule times no longer show seconds on some systems.
- [x] **Code review: speed, safety and clean-up**: *Select all* in the Icons view of a very large folder (20,000+ items) froze the window for about 40 seconds and showed "1 selected"; it is now instant. *Settings* fits a small (1366 × 768) screen: the tabs scroll instead of OK and Cancel going off screen. *rclone config* on Linux now gets rclone's path and options as separate arguments, never as one shell command line, and says so plainly when no terminal is installed. Unused macOS and FreeBSD code removed (never built for Windows or Linux), including a script that was written to `/tmp`. The Mirror page has its own "repeat" icon.
- [x] **README rewritten**: release, build, license, platform and download badges, big two-tone buttons for Download, Website, User guide and Changelog; features grouped by what you do; a downloads table; separate First steps and Updating sections; one table for where things are stored on each system; checked against the app (shortcuts, menu names, folders).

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
