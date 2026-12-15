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
- [ ] **Start at login, in the tray**: an option in Preferences so scheduled tasks and mirrors run after a restart without opening the app by hand (Windows: the Run key; Linux: an autostart entry, the Flatpak through the Background portal).
- [ ] **Remount drives on start**: an option to remember mounted remotes and mount them again when the app starts.
- [x] **Drag and drop from the file manager**: drop files and folders from Explorer or the desktop onto the file list (Details or Icons view), onto empty space or onto a folder, to copy or move them there. Fixed: drops in the Icons view and below the last row did nothing, and a single dropped item got a wrong `./` destination. Dragging files *out* to the desktop is left out: the file would have to be downloaded before the drag can start, which freezes the window on big files.
- [ ] **Image previews**: thumbnails of photos in the Icons view, and a quick preview with the space bar.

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
