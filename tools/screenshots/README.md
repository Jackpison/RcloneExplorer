# Screenshots

The screenshots in `docs/` (used by the README and the website) are taken
from a demo set-up: remotes named Google Drive, OneDrive, Dropbox, pCloud,
Koofr, Filen and Backups S3, which are really folders on this computer, with
made-up files. No cloud account is needed. The remotes show the real logos
from `icons/remotes/`.

Needs Linux with `Xvfb`, `xdotool` and ImageMagick (`import`), a built
`build/build/rclone-explorer` and rclone on the `PATH` (or in `$RCLONE`).

```bash
tools/screenshots/demo.sh setup     # demo files and rclone.conf
tools/screenshots/demo.sh capture   # browser, browser-light, details, details-light, search-light
tools/screenshots/demo.sh capture-activity # home, home-light, transfers-dark, transfers-light
tools/screenshots/demo.sh capture-mirrors # mirror, mirror-light, mirror-new, mirror-new-light, mirror-pick
tools/screenshots/demo.sh capture-tasks # tasks, tasks-light
tools/screenshots/demo.sh capture-encryption # encryption, encryption-light
tools/screenshots/demo.sh run 2     # start the app (1 = light, 2 = dark) for other shots
tools/screenshots/demo.sh mirrors 2 # the same, with four demo mirrors (Mirror page shots)
```

Shots land in `$SHOTS/out` (default `/tmp/rclone-explorer-shots/out`); look
at them, then copy the good ones to `docs/`. Everything is kept outside the
repository and your own settings: the app runs with a separate home folder.

`capture-activity` shows the app in use: mirrors, pinned folders, finished
transfers and two running downloads (the demo's speed limit is 4 MB/s, so
they stay on screen). It writes to `/home/alex`.

## The promo picture (`docs/promo.png`)

`promo/promo.html` holds the text and layout. It needs two pictures of the app
next to it, taken at double size (`QT_SCALE_FACTOR=2`, window 2800 x 1640):
`browser.png` and `light.png` (the Icons view of a folder in dark and in light
mode). Then `node promo/promo.js` writes `docs/promo.png` (Playwright and
the Inter font are needed). It covers the version numbers, so a
new version needs no new picture.
