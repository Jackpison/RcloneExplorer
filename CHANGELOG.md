# Changelog

<!-- Every version says near its top: "Rclone Explorer keeps evolving thanks to all of your feedback, so keep it coming!" -->

## [6.0.2] - 2027-01-02

Please update: this version fixes two serious bugs. One was found by a user on Reddit.

Rclone Explorer keeps evolving thanks to all of your feedback, so keep it coming!

### Changed

- **New user guide**: some of you found the old one confusing, so it's rewritten, with a quick start, one page for each task and numbered pictures. Open it with *Help → User guide*

### Fixed

- **Important, for Windows when the app is installed for everyone (found by a user on Reddit)**: *Update now* put a second copy in your own user folder, and shortcuts kept opening the old version. Now the setup finds the installed copy by itself and updates that one; Windows asks for administrator permission. If you already have two copies, *Update now* updates the one in Program Files, and the app then offers to remove the extra one with one click, or you keep both
- **Important: Rename and Move could lose a file**. If the name was already taken in that folder, one of the two files was gone without a question. Now the app says that the name is taken and changes nothing
- **Two copies on one Windows computer**: each one updates itself, removing one no longer offers to delete the settings the other still uses, and the app offers to remove the extra copy in your own user folder. Your settings, tasks, mirrors and remotes stay, and a desktop shortcut then opens the copy that is left
- Two installed copies of the app no longer run at the same time, where one could overwrite the settings of the other
- Names with "&" are shown correctly in the questions for *Rename*, *Move* and *New folder*

## [6.0.1] - 2027-01-01

Most of this version comes from your feedback and issues on GitHub and Reddit. Thank you, and keep it coming!

### Added

- **Upload into a selected folder**: select a folder and *Upload* is there next to *Download*, also in the right-click menu and with Ctrl+U. Before, you had to open the folder first (asked for on GitHub, [#13](https://github.com/Jackpison/RcloneExplorer/issues/13))
- **New folder inside a selected folder**: *New folder* (F7) now does the same (asked for on GitHub, [#13](https://github.com/Jackpison/RcloneExplorer/issues/13))

### Fixed

- **Start when I log in**: with two copies of the app on one computer, the old version could come back after every restart. Now the newest one starts (reported on Reddit)
- **FileLu**: files at the top of the account can be opened, previewed, downloaded, renamed, moved and deleted. Before, they failed with "directory not found" (reported on Reddit)
- **Cryptomator vaults on the Mac**:
  - When Cryptomator's tool stopped by itself, its drive stayed behind, and programs that looked at it hung
  - Quitting right after saving a file now waits until the file has been handed on
  - A vault on a remote that is a folder on the same Mac could look empty when it was unlocked again right away
- **Small windows**: Home fits without cut-off text or buttons, and the buttons for selected files no longer squeeze each other
- A slow first start no longer says "rclone not found" while the app is still looking for it
- *New folder* at the top of a remote now says which remote it is for

## [6.0.0] - 2026-12-24

### Added
-   **Features page**, above *Settings* in the sidebar: everything the app can do in one list, with what is new, the user guide and the keyboard shortcuts on top. A click takes you there, or shows on your remote how it is done
-   **Encryption page**: both ways to keep files unreadable on a cloud, next to each other: rclone's own encryption, which works right away, and Cryptomator vaults. Every encrypted folder is listed there, to open, unlock or mount
-   **Cryptomator vaults**: create or open an encrypted vault on any of your clouds and use it as a normal drive (a folder on Linux). The app takes you through it, downloads Cryptomator's own tool with one click (and checks it first), and lists your vaults with *Unlock*, *Open* and *Lock*. The app also notices a vault while you browse. Files you change are uploaded by themselves, and *Lock* waits until everything has arrived. Your password is never saved, and a vault never stays open when the app is closed, not even after a crash. Not available in the Flatpak
-   **Upload straight into a vault**: choose the vault under *Store as* in the Upload window, or press *Upload* in the vault's folder. It asks for the password, copies the files in, and locks the vault again
-   **Arrows to unfold folders** in the list view, as in Rclone Browser (off under **⋯ → Show**). A click on an arrow shows what is in that folder without leaving the one you are in. You can select files in several folders at once, and the filter looks into the unfolded folders too
-   **What takes up space** (Tools, and in the details pane): the biggest folders and files of a cloud or folder first. It counts in the background, and you can look into folders while it does
-   **Download from a link** (Tools): paste a web link and the file goes straight into the folder on your cloud. It never replaces a file that is already there
-   **Missed schedules are made up for**: a task or mirror that was due while the app was closed runs once, about a minute after the next start. Turn it off in *Settings → General → Run missed schedules*
-   **Mac version** (new): one download for Apple and Intel chips, macOS 14.4 or later, with everything the other versions have, such as mirrors, clouds as drives and Cryptomator vaults. It is not registered with Apple, so the first time you have to allow it in *System Settings → Privacy & Security*
-   **`.deb` and `.rpm` packages for Linux**: install Rclone Explorer on Ubuntu, Debian, Mint, Fedora and openSUSE like any other program, with a menu entry and rclone included. The AppImage stays for all other systems
-   **Linux on ARM** (new), such as Raspberry Pi and ARM laptops: `.deb`, `.rpm` and AppImage, for Ubuntu 24.04, Debian 13, Fedora 40 or newer
-   **Homebrew** (new): install and update the Mac version by command
-   **A few short lines say what will happen** in the Upload and Download windows (for Copy, Move and Sync), Mount, Two-way sync and New encrypted folder, like in New mirror

### Changed
-   **Smoother scrolling** with the mouse wheel on Home, Mirror, Encryption, Settings and in the details pane. It also works beside the list and over the page's title. Home uses the whole height of the window, and its cards line up
-   **Several files or folders open the full transfer window**, like a single one: copy, move or sync, limits, excludes, a dry run, another cloud as the destination (`remote:folder`) and saving it as a task. The upload window can also take several files
-   **Saved tasks** are cards now: where each one copies from and to, its schedule, and how the last run went, with the reason when it failed. **Run** is one click; *Dry run*, *Edit*, *Schedule* and *Delete* are in its **⋯** menu
-   New users start with the list view. If you already use the app, your view stays as it is
-   The sidebar order is now Home, Mirror, Encryption, Transfers, Saved tasks
-   Hints and explanations are a little bigger, and questions and warnings have icons in the app's own style
-   On Windows a vault shows under its own name in File Explorer
-   Built with Qt 6.11.3 (on the Mac 6.12.1), and the Flatpak brings rclone 1.76.1
-   Removing an encrypted remote now says that its files can't be opened again without the password

### Fixed
-   An upload with *Store as: Encrypted* to a place that can't be encrypted was refused by *Run*, but *Save task* saved it as a normal upload
-   In a small window the list view no longer squeezes the file names away: the other columns scroll sideways instead
-   Updating on Windows now removes a library file the new version no longer needs (`icuuc.dll`; Windows has its own)
-   *Remove duplicates* starts as a dry run that only shows what would happen. Every dry run now says so on its card and in the history
-   On a small screen, the buttons of the Upload and Download windows could end up below its edge
-   Filtering in the list view no longer reads every folder on the screen from the cloud
-   The app could crash when a stream ended by itself just while it asked whether to stop it. Such questions now close by themselves

## [5.7.1] - 2026-12-23

### Changed
-   **New mirror explains *One way* and *Both ways* better**: a few short lines say what is copied, what happens to files that are only in the second folder (they follow your choice: trash folder, deleted or left there), what the first sync does, and what happens when a file changed on both sides or many files are missing


## [5.7.0] - 2026-12-23

### Added
-   **Mirror both ways**: a mirror can now keep two folders the same in both directions, so a change on either side goes to the other. The first sync combines both folders and removes nothing. After that, removed and replaced files go to a trash folder on their side, and a file changed on both sides is kept twice. If far more files are missing than usual, or a folder is empty or gone, it stops and asks instead of guessing. It can use a whole cloud (its top level), as asked for in issue #6
-   **Five styles of file and folder icons** in *Settings → Appearance*: Colour (new, the default), Labels, Flat, Line and Classic (the icons of 5.6.0)
-   **A mirror can copy to the top level of a remote** when it only adds files (*Leave the destination alone*)

### Changed
-   **New Mirror page**: both sides next to each other with their size, number of files and state, and the files of the last check or sync on the card. Making or editing a mirror takes one window instead of two steps
-   **New details pane**: what a folder holds (photos, videos, docs…) as a coloured bar, buttons for *Download*, *Mirror*, *Pin* and *Link*, and one to copy the location. Long names are shown whole
-   **New icons** (Lucide) for buttons and menus, a soft fade between pages, and a clearer *Set up in rclone config* card
-   **Lighter and smoother**: folder sizes and file counts are remembered instead of being read again, long icon lists scroll and resize with less work, and closing *Settings* takes less than half the work
-   A locked `rclone.conf` is easier to open: a wrong password is said to be wrong, and after *Cancel* Home says how to go on
-   The Windows packages no longer contain five runtime files the app doesn't use

### Fixed
-   Mirrors to the top level of S3, B2 and similar storage, or of a remote that joins others (*combine*), couldn't make their trash folder. It is now inside the bucket or folder used, and a destination where files can't be kept is refused with a clear message
-   A very long file name in an error pushed the buttons off a mirror's card
-   *What's new* in the update window showed raw HTML
-   In the Icons view, file names were cut ("file …") though there was room for a second line, and long names without spaces never used it
-   On Windows, cancelling a transfer left its half-written `.partial` file behind
-   A click on a mirror's card could get lost while the page refreshed, and a scheduled sync could start while you were editing or removing that mirror
-   Home could say *Mirrors in sync* after a check had found changes, or after the last mirror was removed
-   rclone log settings from your own scripts (`RCLONE_LOG_LEVEL`, `RCLONE_USE_JSON_LOG` and similar) made finished transfers look empty
-   Links kept their light mode colour after switching to dark mode, and sizes said "1 bytes"

### Tests
-   Three new test suites (21 in all). After every change, ten checks on GitHub's Windows machines use the real app: they make, run and break mirrors, mount drives, update from the last release, go through the installer and measure speed


## [5.6.0] - 2026-12-19

### Added
-   **A new Settings window**: a sidebar with General, Appearance, Transfers, Drives, Notifications, Updates, Network, Tasks & mirrors and Advanced, a *Find a setting* box, switches and plain explanations. The new *Transfers* page sets files at once, a speed limit (optionally only during certain hours), what to do when a file already exists, compare by checksum and attempts; the transfer window, quick download and drop upload now start from these values (a saved task's own options still win). The new *Drives* page sets the default cache, read-only, cache size and folder. The raw rclone option boxes moved to *Advanced*. Existing settings carry over
-   **A new Home page**: a greeting, your remotes with how much space is used (**Almost full** in red over 90 %, **Sign-in expired** with a *Reconnect* button), *Open*, *Mirror* and *Drive* buttons on hover, files dropped on a card upload there, **Search all clouds**, **Pinned folders** (right-click a folder → *Pin to Home*), **Recent activity** with *Retry*, **Next up** (the next scheduled run and how your mirrors are), *Get started* cards for features you haven't used yet, and a slim bar at the bottom while something runs. With no remotes yet, a welcome page shows the first steps
-   **Encrypt while uploading**: the upload window has *Store as: Normal / Encrypted*, and right-clicking a remote offers *Set up encryption…*, which makes an rclone crypt remote in a few clicks (folder, password, hide names). Files and their names are scrambled on the cloud and open normally through the new remote
-   **Sync a folder from this PC, easily**: the *Sync a folder* card on Home and the *From this PC…* button on the Mirror page open a new mirror with *This PC* already chosen, and a folder dragged from your file manager onto the Mirror page starts a new mirror of it
-   **Transfer history**: *Transfers → History* lists finished transfers across restarts (the newest 500), with *Clear history*
-   **Retry** on a failed transfer runs it again in a new card
-   **Quick preview**: the space bar (or *Preview* in the right-click menu) shows a photo or the start of a text file without downloading it
-   **Help → Keyboard shortcuts** lists every shortcut
-   A sync that would delete files at the destination asks first

### Changed
-   **Smoother theme switch**: the light/dark animation plays two ready-made pictures, so nothing redraws mid-animation
-   **Light mode is golden** rather than brownish: warmer gold text and icons, cleaner off-white backgrounds
-   **One rounding scale** across the app (cards, buttons, menus), larger remote cards on Home, and empty Transfers and Saved tasks pages with an icon and a short line
-   **Cancel lets rclone stop on its own first** (Linux), so it removes its half-written `.partial` file; Windows ends it straight away as before
-   The mount window's cache choice is no longer overridden by the old default `--vfs-cache-mode writes`
-   Transfers keeps the newest 30 finished cards, and the output of short jobs keeps its newest 20 000 lines, so an app left running for weeks doesn't keep growing
-   The version number is at the top of the sidebar, rclone's at the bottom; GitHub is first in the Help menu
-   Saved tasks and mirrors keep their own transfer options

### Fixed
-   **Three small empty windows at every start on Windows** when *Get started* was hidden
-   **Setup stayed running after "Anyone who uses this computer"**, which held its own file and blocked signing out
-   New folder and Rename accepted names such as `../x`, which made a folder outside the remote; Move could do the same. Such names are now refused, and spaces at the ends are dropped
-   Switching between Details and Icons with thousands of files selected froze the window for about 2 seconds; filtering with a big selection did the same
-   Storage bars on Home went blank after the list of remotes was read again
-   A new encrypted remote showed an error until something was uploaded; it now opens empty
-   If rclone can't read `rclone.conf`, its reason is shown once instead of a vague error, and the list is read again when you come back to the app
-   Crashes and stuck rclone processes when a window or transfer closed at the wrong moment, safer app and rclone updaters (size limits, no symbolic links, the old rclone kept if the new one fails) and the single-instance lock per user: contributed by N4YuC4 in pull request #4. Thank you!

### Tests
-   4 new test suites (18 in all), a check on GitHub's Windows machine that walks the app and fails on any extra window, and one that clicks through the whole installer for both install options
-   Dependabot offers updates to the GitHub actions the builds use

## [5.5.1] - 2026-12-16

### Fixed
-   **Installer, "Anyone who uses this computer"**: choosing it showed "Access is denied" instead of asking for administrator permission. Setup now starts itself again for all users, Windows asks for permission, and answering No brings the installer back so you can try again or choose *Only for me*
-   **Mounting a drive letter without WinFsp**: the drive silently never appeared. The mount window now says when WinFsp is missing, links to its download page and greys out *Mount*. A mount that fails shows rclone's reason (a tray notification for drives mounted again at start) and isn't remembered for next time

### Changed
-   **Simpler installer text**: the *Install for* page has the two options and one line under them, and the folder page shows *Space required* and *Space available*

### Tests
-   New Windows checks on GitHub's machine, started by hand: a Scoop update from 5.4.4 that must keep saved tasks and mirrors, mounting with and without WinFsp, mounting again at start, unmounting on quit, the import offer, and the installer's *Anyone* option

## [5.5.0] - 2026-12-16

### Added
-   **Add a remote inside the app**: *New remote* opens a window instead of `rclone config` in a terminal. Pick the service (the common ones as tiles, a search, or all 70+ that rclone knows), give it a name, then sign in with your browser or fill in a short form for servers such as SFTP, S3 or WebDAV. rclone does every step itself, and a remote is checked by listing it before it counts as done; a cancelled or failed setup is removed again. *Set up in rclone config* is still offered on every page. Right-click a remote to *Sign in again*, *Edit in rclone config* or *Remove…*
-   **A new remote page**: Back, Forward and Up (Alt + arrow keys or the mouse's side buttons), an address bar you can type a path into (Ctrl+L or Alt+D), buttons that follow your selection (Download, Rename, Move, Delete and *n selected*), and a ⋯ menu matching the right-click menu, with new items: Open, Copy path, Make a copy, Open in new tab and Mirror this folder…
-   **Details pane** (ⓘ, Alt+P): a preview of the selected photo, size, date and location, a checksum on request, the folder's size, and how full the remote is. Several items show their total and *Download all*
-   **Photo thumbnails** in the Icons view
-   **Open** a file in its usual app (Enter or double-click): it is downloaded to a private folder first. Programs, scripts, shortcuts and installers are refused, and files over 200 MB ask first. On Windows the copy is marked as downloaded from the internet
-   **Drag and drop from your file manager**: drop files and folders from Explorer or the desktop onto the list or onto a folder, in either view, to copy or move them there
-   **Start when I log in**, quietly in the system tray (*Settings → Interface*), so scheduled tasks, mirrors and drives are back after a restart. Starting the app again brings its window to the front instead of an "already running" box
-   **Mount again when Rclone Explorer starts**, a tick in the mount window (on by default). Unmounting forgets the drive; quitting keeps it
-   **Settings → Tasks & mirrors** shows where this copy keeps its saved tasks and mirrors, with *Open*, and **Import from another copy…** brings them over with their schedules. A new portable folder that starts empty offers to bring them over from the installed copy or a portable folder next to it
-   **Installer**: a page asks who it is for (*Only for me* or *Anyone who uses this computer*), the folder page shows the free space, and uninstalling asks whether to also delete your settings, saved tasks and mirrors (your rclone remotes are always kept). winget offers both: `winget install` for you, `--scope machine` for everyone

### Changed
-   **The installer looks new**: it follows Windows' light or dark mode, with the gold logo and a branded Welcome page. The license page and the *Ready to Install* page are gone
-   **Tools** is a button next to *Search*, with icons
-   **The Help menu** is in a clearer order (User guide, GitHub; Check for updates…, About; Quit), with solid icons, and Quit in red
-   **Signing in to OneDrive** no longer asks rclone's follow-up questions that nearly everyone answers the same way: the connection type, which drive (personal accounts also list hidden system drives), and "Drive OK?". Likewise, a Google Drive is set up as your own drive (not a Shared Drive), Jottacloud uses the storage its own app shows, Zoho picks your workspace when there is only one, and signing in again to PikPak or SugarSync doesn't ask whether to. SharePoint sites, Shared Drives and other special cases are still in *Set up in rclone config*. Questions that are real choices, such as Google's warning that rclone's shared sign-in ID is being retired, are still asked
-   **The sidebar footer** is just *Settings* and *Help*. Help holds *Check for updates…* (for Rclone Explorer and rclone together, with one "up to date" message), the user guide and GitHub, and a gold dot shows when an update is ready. The "check automatically" switches are in *Settings → General → Updates*; *About Qt* is in the About window
-   The Details view is a flat list of the current folder (folders no longer expand inside it)
-   The Mirror page has its own "repeat" icon
-   Settings fits small screens (1366 × 768): the tabs scroll instead of OK and Cancel going off screen
-   **The user guide (PDF) is rewritten** (it was from 5.3.1), now built by `docs/guide/build_guide.py`. **The README is rewritten** too, with download buttons, a downloads table and one table for where everything is stored
-   Unused macOS and FreeBSD code removed

### Fixed
-   **Select all in a very large folder froze the window** for about 40 seconds (20,000 items in the Icons view) and showed "1 selected"
-   **The details pane flickered** while a folder loaded: it was rebuilt for every update of the list, which also stopped a running *Work it out*. The storage bar no longer blinks away when you open another folder
-   **The Windows exe showed version 5.3.7** in *Properties → Details*; it now always matches, and the build checks it
-   **Ctrl+Q did nothing**
-   Drops in the Icons view and below the last row did nothing, and a single dropped item got a wrong `./` destination
-   A failed save of saved tasks or mirrors (a read-only folder, a full disk) was silent; it now shows a warning
-   Question and warning boxes could show a literal `<br>`; long headings and long message text were cut off
-   A long mount or stream folder pushed the card's close button out of sight
-   The Size column cut folder sizes short
-   The "Set up in rclone config" card turned solid white or black on hover and hid its title
-   A menu icon and unticked boxes were hard to see in dark mode
-   Schedule times showed seconds on some systems; counts read "1 item(s)"

### Security
-   `rclone config` on Linux gets rclone's path and options as separate arguments, never as one shell command line
-   Files you open went to the shared `/tmp` on Linux; they now go to a folder of your own, as does the photo preview cache
-   *Add a remote* sends what you type to a private rclone helper on 127.0.0.1, never on a command line; the helper answers only requests with a random password made for that window
-   Remembered drives are checked when read back, so an edited settings file cannot slip an option to rclone. Starting the app again talks to the running one over a connection only your user account can open
-   Photo previews are decoded only from images up to 25 MB, with a size check first, so a crafted picture cannot exhaust memory

### Tests
-   `test_remote_setup`: services read from the real rclone, the remote-name rule matches rclone's own, the setup steps and the requests sent to rclone, and which follow-up questions are answered by themselves (OneDrive, Google Drive, Jottacloud, Zoho, PikPak) and which are always asked
-   `test_drop_upload`: names with pattern characters, duplicates and nested items, drive roots, very long lists, and a real copy with rclone
-   `test_open_file`: refused file types, safe file names and the download folder
-   `test_start_and_mounts`: the login entry's quoting, and remembered drives saved, read back, and refused when bad or damaged

## [5.4.4] - 2026-11-23

### Added
-   **Search in a remote**: the *Search* button next to the filter (Ctrl+Shift+F) finds files and folders by name in the current folder and all its subfolders. Matches show as they are found; *Show in folder* opens the folder that holds one, with it selected
-   **Folder sizes in the Details view**: turn on ⋯ → *Show folder sizes* (or right-click the column headers) and each folder's size is worked out in the background and shown in the Size column. On a cloud remote this reads every file inside, so it can take a while
-   **Speed limit** in Preferences: one limit for every transfer, mirrors and scheduled tasks included, such as `10M`, or a timetable such as `08:00,2M 19:00,off`. A saved task with its own `--bwlimit` keeps it
-   **Desktop notifications** on Linux through the desktop's notification service, so they also show without the tray icon (on Windows the tray icon appears for as long as the message). Mirror checks and syncs now say when they finish too, once per run. The Preferences option turns them all on or off

### Changed
-   **The installer no longer asks "for me or for all users"**: it installs for your user (no administrator rights). To install for everyone, run the setup with `/ALLUSERS`. A copy installed for all users with 5.4.3 keeps updating there
-   **Windows downloads are just two files**: `-portable.zip` and `-setup.exe`. The zip under its old name (`-windows-x64.zip`) is no longer published, so **the portable 5.4.2 cannot update itself to this version**: download the portable zip once by hand
-   A folder that cannot be listed (offline, an expired login) keeps what was shown and says what went wrong in a red strip, instead of looking empty
-   Deleting a saved task asks first, like every other delete
-   After deleting a file, the next file is selected instead of the folder above
-   Big folders reload much faster: rows that disappeared were removed one at a time, freezing the window for tens of thousands of files
-   Picking a remote folder and the remote suggestions in Compare, Copy to… and Bisync no longer wait for rclone with the window frozen
-   `SECURITY.md` explains how to report a security problem privately
-   README and website: new screenshots, a FAQ, and better search results (also for "Rclone Browser"). The screenshots are made from a demo set-up in `tools/screenshots/`, so they can be taken again for each release

### Fixed
-   **Quitting with several jobs running stopped only every other one** properly; the rest were killed, which on Linux could leave a broken mount behind
-   **Closing an old mirror card on the Transfers page could disrupt a mirror run in progress** (a copy marked as failed, a second sync into the same folder)
-   **Saved tasks were not saved safely**: a crash or a full disk at the wrong moment lost all of them. They are now saved like mirrors, and a damaged file keeps the tasks before the damage (a copy is kept as `tasks.bin.damaged`)
-   **Two copies of the AppImage could run at once**, so schedules and mirrors ran twice. On Linux the "one at a time" lock is now per user
-   Crash: Rename, Mount, Download and the other file buttons crashed when the item they pointed at had just been deleted or reloaded
-   Changed sizes and dates sometimes did not show after a refresh
-   Deleting the last file of a folder in the Icons view opened the folder next to it, and after a delete the Rename, Move and Delete buttons could stay greyed out
-   **Updates**: *Keep running* was ignored when a scheduled task started during the download; Cancel did not work while unpacking (also for rclone updates); the window froze while the portable version copied its files; the checksum is now taken from the saved file and a full disk is reported; *Update now* during an update check no longer hangs on "Preparing…"; one failure shows one message; files a new version no longer has are removed; the app cannot be closed halfway through swapping files
-   Cancelling a transfer or stream, and the end of a transfer (the sleep lock), no longer make the window wait
-   The Flatpak could keep the computer awake after transfers stopped and started again quickly
-   Security: in portable mode on Linux, the working copy of the settings sat in the shared temp folder, where another user could plant settings (including which rclone runs). It is now in a folder of your own
-   File names with `<` or `&` could show as formatted text on mount and stream cards and in tooltips
-   The rclone update message and the status bar showed a folder path with `&` or `<` in it wrongly

### Tests
-   `test_safe_file`: saving in place with a complete copy beside it, an interrupted earlier save, an unwritable folder, Scoop's hard links
-   `test_app_update`: files a new version no longer has are put aside, and come back when the update fails
-   The release workflow refuses a tag that does not match `VERSION`

## [5.4.3] - 2026-11-14

### Added
-   **Installer: for you, or for everyone.** The setup now asks whether to install for your user only (the default: no administrator rights, in `%LOCALAPPDATA%\Programs`, updated silently) or for all users (in `C:\Program Files\Rclone Explorer`, with an administrator prompt). Updates keep the earlier choice
-   **Saved tasks** explains how to save one when there are none yet, instead of showing greyed-out buttons
-   **Preferences** has *Check for Rclone Explorer updates daily* next to the rclone one, in step with the Help menu
-   **Flatpak**: sounds play (audio access), and the computer stays awake during transfers through the desktop portal

### Changed
-   The portable download is now called `RcloneExplorer-<version>-windows-x64-portable.zip`, next to the `-setup.exe`. It is also published under its old name for a while, so 5.4.2 can still update itself
-   **winget** installs the setup instead of the zip, so `winget upgrade` and the app's own updates agree
-   A copy installed with **Scoop** no longer updates itself (that would bypass Scoop); it shows the `scoop update rclone-explorer` command instead, ready to copy
-   The window opens at 1320 × 738 the first time (it reopens at its last size after that)
-   Message boxes keep their first line short and put names and paths underneath, where long ones wrap or are shortened in the middle instead of being cut off at the edge (Delete, Remove mirror, and error messages)

### Fixed
-   **Scoop updates lost your mirrors**: `mirrors.json` and `mirror_history.json` are now kept like the settings and tasks. Mirrors of an earlier version are carried over on the next update
-   Unmounting froze the window for up to 13 seconds while a program still used the drive; it now happens in the background
-   Checking a newly downloaded rclone froze the window while a virus scanner held it
-   **Copy command** on a transfer card put paths with spaces in it without quotes, so the command did not work when pasted into a terminal
-   On Windows, unmounting passed the mount's remote-control password on the command line, where other programs could read it; it now goes through the environment
-   A mirror list was saved by replacing the file; it is now written in place with a complete copy kept beside it until done, so a crash or full disk cannot lose your mirrors
-   Dead code from Rclone Browser removed (an unused update setting, commented-out debug lines, unused functions)

### Tests
-   Updater: relative folders, Scoop folders (also in a custom location), the new zip name with the old one as fallback
-   `Copy command` quoting for both kinds of shells
-   CI: warnings are errors on Linux, the unit tests also run under AddressSanitizer and UndefinedBehaviorSanitizer, and Scoop's install script is run on a fake Scoop folder

## [5.4.2] - 2026-11-14

### Added
-   **Rclone Explorer updates itself.** Once a day it checks GitHub for a new version and offers it (or use **Help & Update → Check for Rclone Explorer updates…**). **Update now** downloads it, checks it against the release's published SHA-256 checksum, installs it and restarts. Your settings, saved tasks, mirrors, rclone and remotes are kept. The portable version swaps its files in place (with everything put back if anything fails); the installed version runs the new setup. On Linux the release page opens. The automatic check can be turned off in the same menu
-   **Windows installer** next to the portable zip: `RcloneExplorer-<version>-windows-x64-setup.exe` installs for your user only (no administrator rights), with a Start menu entry, an optional desktop shortcut and an uninstaller. It runs in normal mode, so settings live in your user profile and updates never touch them
-   **Animated light/dark switch**: the new theme spreads in a circle from the sun/moon button, and the icon turns as it changes. It also hides the short pause while the app restyles. Windows' *Animation effects* setting turns it off
-   **Flatpak**, ready for Flathub: a manifest in `packaging/flatpak/` built on the KDE runtime with rclone bundled. In the Flatpak, mounting is not available (the sandbox has no FUSE) and Flathub delivers updates of the app and rclone
-   **Native file dialogs and the system theme on Linux**: GNOME and KDE file dialogs through the desktop portal, and the *System* theme now follows the desktop's light or dark setting
-   **Mirror** asks before saving a mirror that writes into the folder another mirror copies from (a chain such as Google Drive → pCloud, then pCloud → Koofr). Allowed, but every sync of the first changes what the second copies

### Fixed
-   The Windows installed version (without the portable ini) now uses the rclone that comes with it

### Changed
-   README and website: screenshots of mirrors with a folder on this PC
-   Code clean-ups: no more variables hiding other variables of the same name

### Tests
-   `test_app_update`: reading GitHub's release information, refusing downloads from anywhere else, checksums, version order, which files an update keeps, an update applied to a real folder, and everything put back when it fails
-   `test_mirror`: chains of mirrors
-   The release workflow installs the Windows setup silently, runs the installed app's self-test and uninstalls it

## [5.4.1] - 2026-11-13

### Added
-   **Mirror a folder on this PC, or mirror to one.** Choose **This PC** as the source (type the folder or click **Browse…**) to keep copies of a local folder on your clouds, or switch on **This PC** as a destination to keep an offline copy of a cloud folder on your computer. A local copy is checked and synced like any other, and its trash goes to a `_SyncTrash` folder next to it
-   **New folder and drive icons**: a flat yellow folder in the file list, and a hard-drive icon for a remote's top folder and for **This PC** (also used for `local` remotes)

### Fixed
-   Logos that are almost black (such as Filen's) were invisible in dark mode. They now sit on a light rounded plate
-   **Show files** under a checked copy was only about four lines tall; it now grows with the list, up to ten lines
-   Folders with numbered files were sorted `file_1, file_10, file_100, file_2` on systems whose language settings cannot sort numbers; they are now always in natural order (`file_1, file_2 … file_10`)
-   The Mirror page flickered and could jump back to the top while sizes were being counted; it now updates in place and keeps its scroll position. It also no longer rebuilds while another page is shown
-   The folder picker and the Tools dialog froze for a moment when opened, while rclone was asked for the list of remotes; they now use the list the window already has
-   A long folder path made the New mirror dialog wider than the screen

### Security
-   A mirror never empties an important folder on this PC: your home folder, Desktop, Documents, Downloads, Pictures, Music and Videos, the folder that holds them (such as `C:\Users`), whole drives and system folders cannot be a destination; folders inside them can. The dialog says so as soon as such a folder is chosen
-   Folders reached through a link or junction are compared by where they really are, so a mirror cannot write into its own source, or into another mirror's copy, through a link
-   Every mirror is checked again just before it runs, so a hand-edited `mirrors.json` cannot start a sync that the dialog would refuse; a remote name or path that rclone would read as an option is refused
-   File and folder names from a remote are always shown as plain text in confirmations and in Mirror, so a file named like HTML cannot change what a Delete or Move dialog says

### Tests
-   `test_mirror`: folders on this PC as source and destination (paths, command lines, validation, saving), protected folders, links, option-like names, and the end-to-end rclone run with a local source and a local destination. All tests also pass under AddressSanitizer and UndefinedBehaviorSanitizer

## [5.4.0] - 2026-11-13

### Added
-   **Mirror**, a new page in the sidebar: keep a folder, or any sub-folder, of one remote identical on other remotes. Each copy goes to the folder you choose on its remote (for example `Google Drive:Gallery/Trips/Paris` → `pCloud:Backups/Paris` and `Koofr:Photos/Paris`)
    -   **New mirror** in two steps: pick the source in a folder tree (size and file count of the selected folder are shown), then switch on the destination remotes and choose the folder on each, typed or picked with **Remote…**. A destination that already holds files says so, and what will happen to the files that are not in the source
    -   Every mirror shows the size and file count of the source and of each copy, with a **Matches**, **Differs** or **New** badge. **Refresh** counts again
    -   **Check** lists exactly what a sync would add, update and remove, per copy and file by file, without changing anything; **Apply these changes** then syncs. **Sync** runs straight away. Syncs are ordinary transfers on the Transfers page, with progress, sounds and sleep blocking; one copy per destination remote runs at a time
    -   **Manual or scheduled**: every mirror runs only when you press Sync, or on a schedule (every N minutes or hours, daily, or on chosen weekdays), set from the chip on its card
    -   What happens to files that were removed or replaced in the source: keep the old version in `_SyncTrash/<date>/` on the copy (the default), delete it, or never remove anything
    -   **Skip some files** by pattern, with one-click suggestions (`Thumbs.db`, `.DS_Store`, `desktop.ini`, `*.tmp`, `~$*`); sizes and counts respect them
    -   Google Docs, Sheets and Slides are skipped by default (they are not real files); they can be copied as Office files instead
    -   **History** of the last 100 checks and syncs, with the files that changed and any errors
    -   **Clean up trash**: delete trash snapshots older than 7, 14, 30 or 90 days, or all of them, with a preview of the space freed
    -   Destinations that overlap (one inside the other, on the same remote) are refused, because one sync would delete the other's files

### Tests
-   `test_mirror`: validation, command lines, rclone's change report, trash ages, saving, and an end-to-end run through a real rclone (check, sync, skip patterns, trash) when rclone is installed

## [5.3.7] - 2026-10-30

### Added
-   **Remote folder picker.** In Compare, Copy to another remote and Two-way sync, the new **Remote…** button opens a browser of all your remotes: choose the remote, open folders to look inside (they are listed as you open them) and select one. You can also type a folder that does not exist yet. **This PC…** picks a local folder as before
-   **Sounds.** A short chime when a transfer finishes and a lower one when it fails or stops with an error (Preferences, Interface, *Sounds and sleep*; on by default). The sounds are built in and play with what the system has: the Windows sound output, or `paplay`, `pw-play`, `aplay` or `play` on Linux, falling back to the system beep
-   **Keep the computer awake while transfers run**, so a long copy is not interrupted by sleep (same preferences group, on by default). It uses the Windows power API, or `systemd-inhibit` on Linux, and lets go as soon as the last transfer ends

### Fixed
-   Transfer cards cut the title off after a few words even though the row had plenty of room (for example "Copy /tmp/claude-0/-ho"). The title now uses the free space and is shortened in the middle, so the end of the path stays visible; the full text is in the tooltip
-   The *From* and *To* boxes on a transfer card started in the middle of a long path instead of at its beginning
-   A schedule that runs every minute was described as "Every 1 minutes"
-   The notification for a transfer that failed said "Transfer finished". It now says "Transfer failed"
-   The Home page subtitle wrapped onto two lines next to the buttons in a narrow window; it is shorter now

### Changed
-   Code clean-ups found by static analysis: the folder-listing buffer is released automatically, the remote list used by several dialogs is read in one place, and the transfer title and the file-name labels share one text-shortening label

### Not included
-   macOS-only extras (notification centre, power assertions) are not part of this release because Rclone Explorer is built for Windows and Linux only

## [5.3.6] - 2026-10-30

### Fixed
-   **"Filter this folder" could make the app and rclone run wild on big Google Drive folders** (issue #1). The filter now only looks at folders that are already loaded and never starts listing a folder on its own; it waits a moment while you type instead of re-filtering on every key; it ignores changes in other folders that are loading in the background; and it only touches rows whose visibility actually changes. Filtering 8,000 items takes a few hundredths of a second
-   **Browsing a huge tree can no longer start dozens of rclone listings at once.** At most four folders are listed in parallel and the rest wait their turn, which also keeps rate-limited providers such as Google Drive happy
-   **Google Drive: folders with several files of the same name grew extra entries each time they were refreshed.** Such folders are now reloaded from scratch instead of being matched by name
-   **Linux: unmounting did nothing on systems that only have FUSE 3** (`fusermount3`), leaving the folder mounted while the app showed it as closed. Rclone Explorer now uses `fusermount3` when it is there
-   Unmounting a drive that a program still holds open no longer freezes the window for half a minute: after a few seconds rclone is asked to stop, which unmounts it too

### Changed
-   A listing that cannot be started (for example because rclone is missing) no longer holds up other listings

## [5.3.5] - 2026-10-30

### Added
-   **Scheduled tasks.** Select a saved task and click **Schedule…** to run it by itself: every N minutes or hours, every day at a set time, or on chosen weekdays. The schedule shows next to the task name. Tasks run while Rclone Explorer is open, including minimised to the tray; a task is not started again while its previous run is still going, and times missed while the app was closed are skipped
-   **Mount dialog.** Mounting now asks for the mount point (a free drive letter is suggested on Windows), the **cache mode**, read-only, and on Windows the drive name. The cache mode defaults to *Writes*, which lets programs save files to a mount (without one, many programs cannot save to a mount). Choices are remembered. A cache mode or read-only option set in Preferences still takes priority
-   **Tools menu** (More options, ⋯) on every remote:
    -   **Compare with…** checks that two folders hold the same files (`rclone check`), optionally one-way or by size only
    -   **Copy to another remote…** copies or moves between two places, server-side where the provider allows it
    -   **Two-way sync…** (`rclone bisync`) keeps two folders matching in both directions, with a dry run on by default and a *First run* option
    -   **Remove duplicates…** keeps the newest, oldest, largest or smallest copy of files that share a name (Google Drive), or renames them
    -   **Empty trash / clean up…** empties the provider's trash
    All of them run as jobs with progress and output like other transfers, and ask first when they delete anything

### Fixed
-   **Option fields now understand quotes.** The extra options for transfers and file-list exports, the default rclone options and the mount options were split at every space, so a value containing a space (for example `--exclude "My Folder/**"`) broke the command, and two spaces in a row passed an empty argument to rclone. Quotes now keep a value together
-   **Windows: a mounted drive can no longer be controlled by other programs.** The control channel rclone uses to unmount a drive now requires a random user name and password, is only reachable from this PC, and the password is passed to rclone in its environment instead of on the command line

### Changed
-   Mounted drives and unmounting no longer show a bare folder or text prompt: all choices are in one dialog
-   More unit tests: option splitting, every rclone command built by the Tools menu, mount options and schedules

## [5.3.1] - 2026-10-30

### Added
-   **Linux: the AppImage can update itself with AppImageUpdate** and similar tools. It now carries update information, and each release includes a matching `.zsync` file
-   Linux: richer AppStream metadata (description, screenshots, version), which software centres and the AppImage catalog show
-   **Install with Scoop:** `scoop bucket add rclone-explorer https://github.com/Jackpison/RcloneExplorer`, then `scoop install rclone-explorer`. Settings, saved tasks and the bundled rclone are kept across updates

### Changed
-   Release notes no longer end with an invitation to send feedback
-   Portable mode writes the settings file in place instead of replacing it, so package managers that keep it linked across updates (Scoop) do not lose changes
-   The user guide is updated for Linux, Saved tasks sorting, the new status bar and the new confirmation prompts, with fresh screenshots
-   `LICENSE` is now recognised as MIT by GitHub

## [5.3.0] - 2026-10-10

### Fixed
-   **Linux: the AppImage runs on older distributions again.** 5.2.1 and earlier were built on Ubuntu 24.04 and needed glibc 2.38, so they quit right away on Ubuntu 22.04, Debian 12 and similar systems. The AppImage is now built on Ubuntu 22.04 (glibc 2.35), and the build fails if anything inside it needs a newer glibc

### Changed
-   **Linux: the AppImage file name no longer contains "linux"**: `RcloneExplorer-<version>-x86_64.AppImage`, as the AppImage catalog expects. Settings are not affected. If you use portable mode, rename the `.config` folder next to the AppImage to match the new file name

## [5.2.1] - 2026-10-10

### Fixed
-   The Run, Dry run, Edit and Delete buttons on the Saved tasks page sat at the very bottom of the window and were cut off. They are now a bar right under the page title, above the list, with Run first
-   The Run button on the Saved tasks page now shows in the accent colour when a task is selected, like other main buttons

### Changed
-   The status bar now shows the app version on the left and the rclone version on the right

## [5.2.0] - 2026-10-10

### Added
-   **Saved tasks can be sorted.** A "Sort by" menu on the Saved tasks page offers Order saved (the default, as before), Name (A to Z), Name (Z to A) and Type (downloads first). Names are sorted ignoring case and with numbers in natural order, so "Task 2" comes before "Task 10". The choice is remembered, and the selected task stays selected when you change the sort. Sorting only changes how the list is shown; the saved tasks file is not touched
-   The status bar shows the app version on the right, opposite the rclone version on the left

### Changed
-   Redesigned About dialog: version on its own line, website and source links, and text that wraps instead of being cut off
-   Clearer confirmation prompts when cancelling a transfer, unmounting, stopping a stream or quitting with jobs running: a short question, an explanation on a second line, buttons that say what they do (for example "Cancel transfer" and "Keep running") and more space around the icon. Escape always keeps things running

### Fixed
-   A saved task that was run showed a number instead of Copy, Move or Sync in its transfer card title

## [5.1.0] - 2026-10-10

### Changed
-   **Windows: the program and its folder are now called `Rclone Explorer.exe` in `Rclone Explorer`** (with a space). The download is still `RcloneExplorer-<version>-windows-x64.zip`, so existing links keep working. The portable settings file is now `Rclone Explorer.ini`; an existing `RcloneExplorer.ini` (5.0) or `RcloneBrowser.ini` (4.x) next to the program is copied automatically (the newest one wins, and a settings file that is already in use is never overwritten)
-   The interface font is back to Segoe UI Variable / Segoe UI (Windows), with Selawik, Noto Sans and similar fonts as fallbacks elsewhere, instead of Trebuchet MS

### Fixed
-   Per-file progress bars sat at the top of their row instead of lining up with the file name. Each row is now name, bar and percentage, vertically centred; long file names are shortened in the middle

### Faster
-   Icons are rendered once and cached. Before, every repaint re-parsed an SVG: in a benchmark, painting 40,000 icons went from 1.65 s to 0.03 s (about 48 times faster), so the sidebar and long file lists repaint and scroll more smoothly
-   Colour lookups (1.8x faster) and the interface font (4.6x faster) are cached; both are used on every repaint
-   File types and extensions are worked out once per file and without building a `QFileInfo`, row lookups no longer search linearly, and rclone log lines that are not progress lines skip all pattern matching

### Improved
-   Removed the background thread that loaded file icons: less code and no cross-thread sharing
-   Log windows keep their newest 5000 lines instead of clearing completely at 10000
-   Tests: the file-extension logic is checked against Qt's own for 19 tricky names, and the settings migration has 12 tests

## [5.0.0] - 2026-10-10

### Changed
-   **New name: Rclone Explorer** (formerly Rclone Browser). The app now works like a file explorer (tabs, breadcrumbs, icon and detail views), and the old name was shared by the original project and several forks. Window titles, About box, downloads (`RcloneExplorer-<version>-windows-x64.zip`, `RcloneExplorer-<version>-linux-x86_64.AppImage`), the program (`RcloneExplorer.exe`, `rclone-explorer`), documentation and website all use the new name
-   The repository is now `Jackpison/RcloneExplorer` and the website `https://jackpison.github.io/RcloneExplorer/` (old repository links redirect; the old website address does not)
-   The PDF guide is now `Rclone-Explorer-Guide.pdf`

### Upgrading
-   **Settings carry over.** On Windows, a portable `RcloneBrowser.ini` next to the new exe is copied to `RcloneExplorer.ini` automatically (an ini that is already in use is never overwritten). Registry settings on Windows and `~/.config/rclone-browser` on Linux keep their location on purpose

### Fixed
-   `site/sitemap.xml` was empty since 4.0.0; it is regenerated for the new address
-   A few dialogs (e.g. the config password prompt) showed the internal name `rclone-browser` as their title

## [4.1.0] - 2026-10-09

### Fixed
-   **Text size, for good.** Parts of the app (the file list in cloud folders, headers, menus, popups) started with Windows' small default font and only became the right size after switching the theme. Cause: Windows keeps its own font per widget type and can reset them while the app runs, and the app only patched individual widgets, one report at a time. Now the style sheet itself sets the text size for every widget, a guard restores the fonts if the system resets them, and the 15 scattered per-widget font fixes are gone
-   Breadcrumb arrows in the address bar kept the old theme's colour after a theme switch
-   A new self-test runs on both platforms before every release: it checks 17 kinds of widget (including dialogs, menus and the file list) at startup, after a simulated Windows font reset, and after theme switches, and blocks the release on any mismatch

### Changed
-   Sidebar footer is now **Settings, GitHub, Help & Update** (was GitHub, Settings, Update & About)
-   Removed leftover code from the original dark-mode feature and the old remote icon sizes
-   Theme switching no longer re-creates the widget style each time, so it is faster and re-polishes widgets once

## [4.0.1] - 2026-10-09

### Fixed
-   Deleting a single file could take a very long time: it used rclone's bulk `delete` command, which lists the whole parent folder (recursively with `--fast-list`) to find the file. It now uses `deletefile`, a single API call
-   Text in message boxes and other popups was too small on Windows

### Changed
-   Clearer delete confirmation: "Delete “name”?", a note that it cannot be undone, a red Delete button and Cancel as the default

## [4.0.0] - 2026-10-09

### New
-   **Linux version**: a portable AppImage for x86_64 (Ubuntu, Fedora, Debian, Mint, Arch and more) with rclone included, built and self-tested alongside the Windows version
-   Details view: new Type, Extension and Path columns; right-click the column header to choose which are shown
-   Sort remotes in the sidebar by name, type or your own drag-and-drop order
-   GitHub link in the sidebar
-   Logos for 34 services included (new: Azure Blob, Backblaze B2, 1Fichier, FileLu, Files.com, Google Cloud Storage, Gofile, Google Photos, HiDrive, iCloud Drive, Internxt, Jottacloud, Mail.ru, OpenDrive, PikPak, Pixeldrain, premiumize.me, put.io, Seafile, Storj, Uloz.to, Zoho WorkDrive)

### Changed
-   Trebuchet MS as the interface font (on Linux when installed; otherwise a similar font)
-   New hard-disk icon for remote roots; larger text in the file list
-   "Help & about" is now "Update & About"; the rclone version is shown on the left of the status bar
-   Tab close button sits lower and turns red on hover
-   Brighter placeholder text in the search box
-   The build workflow is now called "Update" and builds Windows and Linux; releases include both packages and one checksum file

### Fixed
-   "Show Output" in the Folder size and Folder tree windows squeezed the log into a tiny window
-   On Linux, the settings path was wrong when XDG_CONFIG_HOME was not set
-   A saved rclone path that no longer exists is ignored instead of failing
-   Custom remote logos could not be added on Linux (the app folder of an AppImage is read-only)

## [3.7.0] - 2026-10-09

### New
-   Website: https://jackpison.github.io/RcloneExplorer/ (source in `site/`, published automatically)
-   Tabs redesigned like Windows 11 File Explorer: tab strip, selected tab merges into the page, separators, "+" right after the last tab

### Changed
-   Tidier portable folder: Qt plugins in `qt\plugins` (via `qt.conf`), documents in `docs\`, the single-instance lock file in the temp folder
-   Unused Qt plugins (styles, generic, networkinformation) are no longer shipped
-   Every build starts the packaged app in a self-test mode before publishing, so a broken folder layout cannot be released

## [3.6.2] - 2026-10-09

### Fixed
-   Tab titles (and possibly other text) started too small until the theme was switched once; the theme is now applied before any window is created
-   File icons in the Icons view sat too close to the panel edge

### Changed
-   About box links to the original project at github.com/mmozeiko/RcloneBrowser
-   Release pages now show the changelog for that version

## [3.6.0] - 2026-10-09

### New
-   Icon sizes for the Icons view: Extra large, Large, Medium, Small (arrow next to the Icons button), and Ctrl + mouse wheel to zoom
-   New folder icon, pre-rendered at every size for a crisp outline

### Changed
-   Tab close button: larger, centred on the text line, round hover highlight; tab titles are bold
-   Download is now named `RcloneBrowser-<version>-windows-x64.zip`
-   Windows build hardened with Control Flow Guard and CET shadow-stack compatibility (plus ASLR / DEP)

### Fixed
-   Possible crash while browsing: file icons were created on a background thread while the main thread used the same icon cache (data race)
-   The new icon size setting clashed with an old setting of the same name, so icons could come out small

## [3.5.0] - 2026-10-09

### New
-   Logos for Box, Drime, Dropbox, Filen, Google Drive, Koofr, Mega, OneDrive, pCloud, Proton Drive and S3 are included (in `icons\remotes`)
-   Light / dark switch is now an icon next to the app name
-   Command bar adapts to the window width: all labels, labels on the main three buttons, or icons only (names as tooltips), so buttons never overlap

### Changed
-   The app is called "Rclone Browser" everywhere (no "Portable" suffix)
-   About box: updated copyright, maintainer and links
-   Sidebar: brighter text, filled icon for the selected item, footer styled like the menu, "Saved tasks" and "Help & about" wording
-   "Shared with me" for Google Drive moved into the More menu
-   Larger default window size on first start

### Fixed
-   Command bar labels overlapped on narrower windows ("New folder" / "Upload")
-   "Shared with me" crowded the view buttons
-   Tab close button was oddly placed and sized
-   Remote logos that are not square are no longer stretched

## [3.1.0] - 2026-10-09

### Fixed
-   Sidebar, Home cards, file lists and task list could start with Windows' small default list font (correct only after switching the theme); the app now sets its own fonts everywhere
-   Transfer output ("Show Output") used the tiny system fixed font; now Cascadia Mono / Consolas at a readable size (also in the Folder size / Folder tree window)
-   Size and Modified columns in the Details view used the small fixed font
-   Finished transfers kept showing the last live reading ("100% · 3.9 MiB/s · 0s left"); they now show "Done · 47.3 MiB in 11.3s" or "Stopped after …"
-   "Time left" showed rclone's raw "-" instead of a dash placeholder

### Changed
-   New gold logo

## [3.0.0] - 2026-10-09

### Design
-   New black-and-gold look (and a warm light variant) with bright gold accents
-   Always-visible Light / Dark switch in the sidebar
-   Larger text throughout (12 pt body, 28 pt page titles)
-   Reorganised sidebar: brand title, gold selection, transfer count badge, Remotes section with count and add button, separated footer
-   Icons view with large file and folder icons (now the default); Details view one click away
-   Tabs redesigned as rounded chips; title bar reads "Rclone Browser Portable"
-   New app logo

### New
-   Remote icon reference for all 69 rclone storage types (docs/remote-icons.md, also inside the portable zip)
-   17-page PDF user guide (docs/Rclone-Browser-Guide.pdf), generated by docs/guide/build_guide.py
-   Drag and drop upload also works in the Icons view
-   Releases include a SHA-256 checksum file

### Faster
-   Opening a folder runs one `rclone lsjson` instead of two rclone calls (lsd + lsl)
-   Faster drawing of large folders (uniform row heights, batched icon layout)

### Security
-   rclone updater: HTTPS-only final URL and download size limit, in addition to SHA-256 verification
-   Build workflow: every action pinned to an exact commit, least-privilege permissions, credentials not persisted

### Fixed
-   Pages could show through each other when tabs were opened or closed
-   Google Cloud Storage, Google Photos and Oracle Object Storage remotes showed the generic tile
-   Command bar labels could be cut off
-   Removed the "Remotes icons size" setting, which no longer had any effect

### Changed
-   C++20, Qt 6.10, modern Qt CMake setup; GitHub Actions updated to current versions (Node 24)

## [2.0.0] - 2026-10-08
First release of the revived, Windows-focused Rclone Browser.

### Design
-   Windows 11 design: navigation pane with all remotes, Home page with remote cards, command bar, breadcrumb address bar, Explorer-style tabs
-   Fluent UI icons, WinUI 3 colours in light and dark, Windows accent colour, Segoe UI Variable, tinted title bar, rounded menus
-   Larger text and higher contrast; boxed sections for the command bar, address bar, file list and transfer details
-   Colour-coded file type icons (folders, images, video, audio, archives, PDFs, documents, spreadsheets, code)
-   Colour-coded tile per storage service; custom icons can be placed in `icons\remotes\<type>.png` next to the exe
-   New app icon
-   Theme setting: Same as Windows / Light / Dark, applied instantly

### New
-   Pause and resume transfers
-   Tabs: open several remotes, or the same remote several times (Ctrl+T, Ctrl+W, middle-click to close)
-   Transfer cards show progress, speed and time left at a glance; details as labelled tiles
-   Filter the current folder (Ctrl+F), Up (Alt+Up), copy path, Ctrl+U / Ctrl+D for upload and download
-   Built-in rclone updater: daily check, SHA-256 verified download, safe while transfers are running
-   First run without rclone offers a one-click download
-   Portable mode picks up `rclone\rclone.conf` so remotes travel with the folder
-   Windows portable zip built by GitHub Actions, with VC++ runtime and the latest rclone bundled

### Fixed
-   Transfer progress, checks and error counts were not shown with rclone 1.56 and newer
-   Transfer details could be cut off on the right; status text was invisible in dark mode
-   Files whose names start or end with a space could not be opened or downloaded
-   "Export list of files" could silently drop entries
-   Startup froze while checking for updates on slow or offline networks
-   Media streaming with a player path containing spaces
-   Files smaller than 10 bytes showed size 0; sizes now read "6.7 MB"
-   Enter in the transfer dialog started a dry run instead of the transfer

### Changed
-   Ported to Qt 6; Windows only (macOS, Linux and BSD packaging removed)
-   rclone output parsing moved into one module with unit tests

## Earlier versions

The entries below are from the original Rclone Browser project.

## [1.8.0][1.8.0] - 2020-02-17
-   NEW: http(s) proxy configuration for rclone
-   NEW: remotes icons size option selector
-   NEW: directories tree display for remotes
-   NEW: rclone extra default options for all operations (e.g. --fast-list)
-   NEW: added "Public Link" button to remote view
-   FIXED: option to show hidden files and folders was not always working as expected
-   FIXED: for sftp server default to home user directory (as normal sftp would do)
-   FIXED: an issue when on Windows local remote only allowed to browse drive C:
-   FIXED: problem using rclone and rclone.conf when path contained spaces
-   FIXED: bandwidth box on jobs tab is too small for fast connections
-   bunch of usual small tweaks and fixes

## [1.7.0][1.7.0] - 2019-11-27
-   NEW: built all releases with the latest Qt 5.13.2
-   NEW: changed Linux releases format to AppImage only
-   NEW: changed macOS release format to dmg image file
-   NEW: added installer for Windows releases - implemented using [Inno Setup](https://github.com/jrsoftware/issrc)
-   NEW: added Linux i386 release
-   NEW: changed macOS release compilation options to make it work on all macOS versions starting with 10.9
-   NEW: added portable mode for macOS and Linux
-   NEW: on Linux multiple terminals are tried for rclone config ($TERMINAL then gnome-terminal followed by xfce4-terminal, xterm, x-terminal-emulator and konsole)
-   NEW: enabled Qt HighDpiScaling - should help people with high DPI monitors
-   NEW: added dark mode - configurable via preferences or system setting (newer macOS) - thank you @noaione for initial PR
-   changed preferences window - added tabs to create more space for new options
-   fixed Windows portable mode
-   fixed mount/unmount on FreeBSD
-   disabled mount on OpenBSD and NetBSD (as not supported by rclone)
-   updated build and install for Linux - now all files will be installed in /usr/local root
-   fixed possible crashes when old rclone is used (with different version information output)
-   fixed an issue with long file names leading sometimes to inaccurate transfer progress bar display
-   added additional info to file progress bar tooltip - individual file stats
-   changed program icon
-   bunch of usual small tweaks and fixes

## [1.6.0][1.6.0] - 2019-10-27
-   fixed Windows mount/unmount (requires rclone v1.50+)
-   Rclone Browser checks now for used rclone version (mount is disabled in Windows if rclone <v1.50)
-   added default download/upload folders - configurable in settings
-   add default download/upload extra options - configurable in settings
-   added available updates' notifications for both Rclone Browser and rclone - can be turned on/off in settings
-   all mount options are configurable via settings - generic "rclone mount remote local" is used without any options specified
-   default mount option (in settings) is "--vfs-cache-mode writes"
-   Google Drive with "shared with me" option on is always mounted as read-only
-   Windows deployment includes now all required runtime files for users without MSVCR installed
-   added ftp, MS Azureblob and Google Photos remote icons
-   modified main application window status bar to save space
-   released binary for Windows 32 bits
-   released binary for armhf 32 bits - for Raspberry Pi running raspbian
-   bunch of usual small tweaks and fixes

## [1.5.3][1.5.3] - 2019-10-24
-   Windows only update - include all required runtime dll files

## [1.5.2][1.5.2] - 2019-09-27
-   code cleanup - clean compilation with -Werror enabled, GCC8 compilation fixed
-   add tooltips showing rclone options used to all transfer window options
-   Google "drive shared with me" caused multiple of issues - now all should work
-   as always small cosmetic UI improvements - still plenty to do but core functionality was first

## [1.5.1][1.5.1] - 2019-09-25
-   after task edit initiated by double click main window does not get proper focus back and subsequent Run click might lead to wrong task execution. For time being I disable double click edit - until proper fix is produced.

## [1.5][1.5] - 2019-09-25
-   tasks - jobs can be saved/edited/run/deleted. No need creating the same job again and again.
-   on Google drive DriveSharedWithMe can be mounted to local filesystem
-   DriveSharedWithMe checkbox is now disabled for non Google destinations - it is Google only feature and turning it on for other destinations does not make sense - could even crash the browser.
-   verbose option is now always on and has been removed from UI - which means that stats will be always displayed. No more wondering how long it is going to take for some long job to finish.
-   fixed an issue with local remote on Windows when local drive content was not properly displayed
-   replaced remote Amazon icon with generic S3 one. S3 became name on its own and almost de-facto standard in cloud access used by many rclone supported destinations
-   new application logo

## [1.4.1][1.4.1] - 2019-09-18
-   small GUI tweaks to make all progress fields always visible (they were too small for large transfers) and adjust some screen sizes to make all GUI elements visible
-   update all builds with latest Qt (5.13.1)

## [1.4][1.4] - 2019-08-23
-   Fix compliation errors and update all builds with latest Qt (5.13)
-   Fix Config button command
-   Further fix and tweak progress display. Add ETA and Total Size fields
-   Fix remotes icons display
-   Add sftp icon
-   Fix progress display for rclone > 1.37 (by DinCahill)
-   Add a Public Link option to the right-click menu (by DinCahill)
-   Add preference: Show hidden files and folders (by DinCahill)
-   Add Mega icon (by DinCahill)
-   Refresh when Shared is toggled (by DinCahill)
-   Disable Upload button for Shared (by DinCahill)
-   Support for shared Google Drive files. Enable the checkbox when you open a remote, and all rclone commands will be passed --drive-shared-with-me (by DinCahill)
-   Set cache mode for mounts (by DinCahill)
-   Fixed missing leading / in path (required for some SFTP servers) (by DinCahill)

## [1.2][1.2] - 2017-03-11
-   Calculate size of folders, issue #4
-   Copy transfer command to clipboard, issue #20
-   Support custom .rclone.conf location, #21
-   Export list of files, issue #27
-   Bugfix for folder refresh not working after rename, issue #30
-   Remember empty text fields in transfer dialog, issue #32
-   Error message when too old rclone version is selected
-   Support portable mode, issue #28
-   Create .deb packages, issue #26

## [1.1][1.1] - 2017-01-31
-   Added `--transfer` option in UI, issue #1
-   Supports encrypted `.rclone.conf` configuration file, issue #2
-   Fixed crash when canceling active stream
-   Added ETA tooltip for transfer progress bars
-   Allow to specify extra arguments for rclone, issue #7
-   Fix for browsing Hubic remotes, issue #10
-   Support high-dpi mode for macOS

## [1.0.0][1.0.0] - 2017-01-29
-   Allows to browse and modify any rclone remote, including encrypted ones
-   Uses same configuration file as rclone, no extra configuration required
-   Simultaneously navigate multiple repositories in separate tabs
-   Lists files hierarchically with file name, size and modify date
-   All rclone commands are executed asynchronously, no freezing GUI
-   File hierarchy is lazily cached in memory, for faster traversal of folders
-   Allows to upload, download, create new folders, rename or delete files and folders
-   Can process multiple upload or download jobs in background
-   Drag & drop support for dragging files from local file explorer for uploading
-   Streaming media files for playback in player like mpv or similar
-   Mount and unmount folders on macOS and GNU/Linux
-   Optionally minimizes to tray, with notifications when upload/download finishes

[1.8.0]: https://github.com/kapitainsky/RcloneBrowser/releases/tag/1.8.0
[1.7.0]: https://github.com/kapitainsky/RcloneBrowser/releases/tag/1.7.0
[1.6.0]: https://github.com/kapitainsky/RcloneBrowser/releases/tag/1.6.0
[1.5.3]: https://github.com/kapitainsky/RcloneBrowser/releases/tag/1.5.3
[1.5.2]: https://github.com/kapitainsky/RcloneBrowser/releases/tag/1.5.2
[1.5.1]: https://github.com/kapitainsky/RcloneBrowser/releases/tag/1.5.1
[1.5]: https://github.com/kapitainsky/RcloneBrowser/releases/tag/1.5
[1.4.1]: https://github.com/kapitainsky/RcloneBrowser/releases/tag/1.4.1
[1.4]: https://github.com/kapitainsky/RcloneBrowser/releases/tag/1.4
[1.2]: https://github.com/mmozeiko/RcloneBrowser/releases/tag/1.2
[1.1]: https://github.com/mmozeiko/RcloneBrowser/releases/tag/1.1
[1.0.0]: https://github.com/mmozeiko/RcloneBrowser/releases/tag/1.0.0
