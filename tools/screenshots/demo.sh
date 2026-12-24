#!/bin/bash
# Demo set-up for the README and website screenshots: see README.md here.
#   demo.sh setup | run <1 light, 2 dark> | mirrors <1|2> | capture | capture-activity | capture-mirrors | capture-tasks | capture-encryption
set -e
REPO=$(cd "$(dirname "$0")/../.." && pwd)
D=${SHOTS:-/tmp/rclone-explorer-shots}
REAL=${RCLONE:-$(command -v rclone || true)}
APP=${APP:-$REPO/build/build/rclone-explorer}
export DISPLAY=${DISPLAY_SHOTS:-:99}
{ export LC_CTYPE=C.UTF-8 LC_TIME=${LC_TIME:-en_GB.UTF-8}; } 2>/dev/null # how dates are written

setup() {
[ -x "$REAL" ] || { echo "rclone not found: put it on the PATH or set RCLONE" >&2; exit 1; }
rm -rf "${D:?}/home" "${D:?}/data"
mkdir -p "$D/home/.config/rclone" "$D/data" "$D/bin" "$D/dl"
mk() { mkdir -p "$(dirname "$1")"; truncate -s "$2" "$1"; touch -d "$3" "$1"; }
# Google Drive
G=$D/data/gdrive
for y in Paris Rome Lisbon; do for i in $(seq -w 1 24); do mk "$G/Photos/Trips/$y/IMG_20$i.jpg" $((3000000+RANDOM*60)) "2026-0$((RANDOM%9+1))-1$((RANDOM%9)) 10:00"; done; done
for i in $(seq -w 1 12); do mk "$G/Videos/Holiday_$i.mp4" $((400000000+RANDOM*9000)) "2026-07-0$((RANDOM%9+1)) 18:00"; done
mk "$G/Documents/Budget 2026.xlsx" 48213 "2026-11-02 09:12"; mk "$G/Documents/Lease agreement.pdf" 1843210 "2026-03-14 16:40"
mk "$G/Documents/Notes.txt" 3120 "2026-11-20 08:01"; mk "$G/Documents/Presentation.pptx" 8421337 "2026-10-28 14:22"
# one file of each kind, to show the file icons
mk "$G/Documents/Contracts/Office.pdf" 91200 "2026-05-12 09:12"; mk "$G/Documents/Invoices/October.pdf" 91200 "2026-11-03 09:12"
mk "$G/Documents/Projects/Plan.txt" 912 "2026-09-21 09:12"; mk "$G/Documents/Garden plan.png" 2812000 "2026-04-18 11:05"
mk "$G/Documents/Interview.mp3" 21812000 "2026-10-06 15:30"; mk "$G/Documents/Launch video.mp4" 212812000 "2026-10-30 17:45"
mk "$G/Documents/Letter.docx" 48120 "2026-08-14 10:20"; mk "$G/Documents/Photos 2025.zip" 912812000 "2026-01-04 20:10"
mk "$G/Documents/backup.py" 4120 "2026-06-22 22:15"; mk "$G/Documents/Kitchen.jpg" 3120000 "2026-02-11 13:00"
mkdir -p "$G/Music" "$G/Backups"; for i in $(seq -w 1 9); do mk "$G/Music/Track $i.flac" $((30000000+RANDOM*300)) "2025-12-0$i 12:00"; done
mk "$G/readme.md" 2048 "2026-11-01 12:00"; mk "$G/Taxes/2025/Return.pdf" 912000 "2026-04-10 10:00"; mk "$G/Taxes/2025/Receipts.zip" 23400000 "2026-04-10 10:00"
# copies
cp -a "$G/Photos/Trips/Paris" "$D/data/pcloud-Paris"; mkdir -p "$D/data/pcloud/Backups"; mv "$D/data/pcloud-Paris" "$D/data/pcloud/Backups/Paris"
mkdir -p "$D/data/koofr/Photos/Paris"; cp -a "$G"/Photos/Trips/Paris/IMG_200{1..9}.jpg "$D/data/koofr/Photos/Paris/" 2>/dev/null || true
cp -a "$G"/Photos/Trips/Paris/IMG_201* "$D/data/koofr/Photos/Paris/"
mkdir -p "$D/data/onedrive/Archive"; cp -a "$G/Videos" "$D/data/onedrive/Archive/Videos"; mkdir -p "$D/data/onedrive/Work" "$D/data/onedrive/Pictures"
mkdir -p "$D/data/dropbox/Shared" "$D/data/dropbox/Apps"; mk "$D/data/dropbox/Getting Started.pdf" 249000 "2025-01-01 10:00"
mkdir -p "$D/data/s3/backups-2026" "$D/data/filen" "$D/data/pc/Holidays"
cp -a "$G/Photos/Trips/Rome" "$D/data/pc/Holidays/Rome"
# folders get plausible dates too (not "today")
n=0; find "$D/data" -mindepth 1 -type d | sort -r | while read -r d; do n=$((n+1)); touch -d "2026-1$((n%2))-$(printf %02d $((n%20+1))) $(printf %02d $((n%12+8))):$(printf %02d $((n*7%60)))" "$d"; done
cat > "$D/home/.config/rclone/rclone.conf" <<CONF
[Google Drive]
type = alias
remote = $D/data/gdrive

[OneDrive]
type = alias
remote = $D/data/onedrive

[Dropbox]
type = alias
remote = $D/data/dropbox

[pCloud]
type = alias
remote = $D/data/pcloud

[Koofr]
type = alias
remote = $D/data/koofr

[Filen]
type = alias
remote = $D/data/filen

[Backups S3]
type = alias
remote = $D/data/s3
CONF
cat > "$D/bin/rclone" <<WRAP
#!/bin/bash
# real rclone, but "listremotes --long" reports the type each demo remote pretends to be
if [[ " \$* " == *" listremotes "* && " \$* " == *" --long "* ]]; then
  "$REAL" "\$@" | sed -E 's/^(Google Drive: +)alias/\1drive/; s/^(OneDrive: +)alias/\1onedrive/; s/^(Dropbox: +)alias/\1dropbox/; s/^(pCloud: +)alias/\1pcloud/; s/^(Koofr: +)alias/\1koofr/; s/^(Filen: +)alias/\1filen/; s/^(Backups S3: +)alias/\1s3/'
  exit \${PIPESTATUS[0]}
fi
# "about": made-up storage for each demo remote (they are all on one disk here)
if [[ " \$* " == *" about "* ]]; then
  G=1073741824
  case "\${@: -1}" in
    "Google Drive:") t=16; u=11.2 ;; "OneDrive:") t=1024; u=212 ;; "Dropbox:") t=2; u=1.9 ;;
    "pCloud:") t=500; u=96 ;; "Koofr:") t=10; u=2.4 ;; "Filen:") t=20; u=6.1 ;;
    *) echo "ERROR : about not supported by this remote" >&2; exit 1 ;; # like S3
  esac
  awk -v t=\$t -v u=\$u -v g=\$G 'BEGIN{printf "{\\"total\\":%d,\\"used\\":%d,\\"free\\":%d}\\n", t*g, u*g, (t-u)*g}'
  exit 0
fi
exec "$REAL" "\$@"
WRAP
chmod +x "$D/bin/rclone"
}

# Demo mirrors for the Mirror shots: a work folder kept the same both ways
# with OneDrive, a folder on this PC, Taxes, and Videos (OneDrive matches,
# Filen new).
# The PC folders are under /home/alex, as on a real machine.
mirrors() {
  local A=/home/alex G=$D/data/gdrive
  rm -rf "$A/Pictures/Holidays" "$A/Backups/Taxes-2025" "$A/Documents/Work" "$D/data/onedrive/Work"
  mkdir -p "$A/Pictures" "$A/Backups" "$A/Documents/Work/Invoices" "$D/data/pcloud/Backups" "$D/data/dropbox/Archive"
  cp -a "$G/Photos/Trips/Lisbon" "$A/Pictures/Holidays"
  rm -rf "$D/data/pcloud/Backups/Holidays"; cp -a "$A/Pictures/Holidays" "$D/data/pcloud/Backups/Holidays"
  rm -rf "$D/data/dropbox/Archive/Taxes-2025"; cp -a "$G/Taxes/2025" "$D/data/dropbox/Archive/Taxes-2025"
  cp -a "$G/Taxes/2025" "$A/Backups/Taxes-2025"
  local w="$A/Documents/Work" i
  for i in $(seq -w 1 18); do truncate -s $((90000 + 10#$i * 4100)) "$w/Invoices/Invoice 2026-$i.pdf"; done
  truncate -s 48213 "$w/Budget 2026.xlsx"; truncate -s 21500 "$w/Offer Miller.docx"; truncate -s 2140000 "$w/Logo.ai"
  find "$w" -type f -exec touch -d "2026-11-02 09:12" {} +
  cp -a "$w" "$D/data/onedrive/Work"
  local data="$D/home/.local/share/rclone-browser/rclone-browser"
  mkdir -p "$data"
  cat > "$data/mirrors.json" <<JSON
[
 {"id":"33333333-3333-4333-8333-333333333333","sourceRemote":"","sourcePath":"$A/Documents/Work",
  "twoWay":true,"bothWaysWith":[{"remote":"OneDrive","path":"Work"}],"targets":[],
  "exclude":[],"mode":"trash","exportGoogleDocs":false},
 {"id":"11111111-1111-4111-8111-111111111111","sourceRemote":"","sourcePath":"$A/Pictures/Holidays",
  "targets":[{"remote":"pCloud","path":"Backups/Holidays"},{"remote":"Google Drive","path":"Photos/Holidays"}],
  "exclude":[],"mode":"trash","exportGoogleDocs":false},
 {"id":"22222222-2222-4222-8222-222222222222","sourceRemote":"Google Drive","sourcePath":"Taxes/2025",
  "targets":[{"remote":"Dropbox","path":"Archive/Taxes-2025"},{"remote":"","path":"$A/Backups/Taxes-2025"}],
  "exclude":[],"mode":"trash","exportGoogleDocs":false},
 {"id":"44444444-4444-4444-8444-444444444444","sourceRemote":"Google Drive","sourcePath":"Videos",
  "targets":[{"remote":"OneDrive","path":"Archive/Videos"},{"remote":"Filen","path":"Videos"}],
  "exclude":[],"mode":"trash","exportGoogleDocs":false}
]
JSON
  printf '\n[MirrorSchedules]\n44444444-4444-4444-8444-444444444444=daily|0|02:00|0\n' \
    >> "$D/home/.config/rclone-browser/rclone-browser.conf"
}

# Pinned folders and finished transfers, so Home looks like one in use.
activity() {
  local data="$D/home/.local/share/rclone-browser/rclone-browser"
  mkdir -p "$data"
  sed -i 's/^\[Settings\]$/[Settings]\nhomeGetStarted=false/; s|^defaultDownloadDir=.*|defaultDownloadDir=/home/alex/Downloads|' "$D/home/.config/rclone-browser/rclone-browser.conf"
  printf '\n[Home]\npinned=Google Drive:Photos/Trips, OneDrive:Work, pCloud:Backups\n' \
    >> "$D/home/.config/rclone-browser/rclone-browser.conf"
  ago() { date -u -d "$1 ago" +%Y-%m-%dT%H:%M:%SZ; }
  cat > "$data/transfer_history.json" <<JSON
[
 {"finished":"$(ago '4 minutes')","title":"Upload to Google Drive:Documents","source":"/home/alex/Documents/Work","dest":"Google Drive:Documents","result":"done","summary":"Done · 24.3 MiB in 6s"},
 {"finished":"$(ago '38 minutes')","title":"Copy Google Drive:Photos/Trips/Rome to pCloud","source":"Google Drive:Photos/Trips/Rome","dest":"pCloud:Backups/Rome","result":"done","summary":"Done · 94.7 MiB in 21s"},
 {"finished":"$(ago '2 hours')","title":"Download OneDrive:Work","source":"OneDrive:Work","dest":"/home/alex/Documents/Work","result":"done","summary":"Done · 4.3 MiB in 2s"}
]
JSON
  cat > "$data/mirror_history.json" <<JSON
[
 {"kind":"sync","started":"$(ago '1 hour')","pairs":[{"source":"/home/alex/Pictures/Holidays","dest":"pCloud:Backups/Holidays","status":"done","added":2,"updated":0,"removed":0}]}
]
JSON
}

# Demo encrypted folders: two Cryptomator vaults and one of rclone's own.
encryption() {
  cat >> "$D/home/.config/rclone/rclone.conf" <<CONF

[Dropbox-encrypted]
type = crypt
remote = Dropbox:Encrypted
password = $("$REAL" obscure "only for the picture")
CONF
  printf '#!/bin/sh\n' > "$D/bin/cryptomator-cli"; chmod +x "$D/bin/cryptomator-cli"
  cat >> "$D/home/.config/rclone-browser/rclone-browser.conf" <<CONF

[Vault]
program=$D/bin/cryptomator-cli
understood=true
list=Google Drive:Private, OneDrive:Family/Papers
CONF
}

# Demo tasks for the Saved tasks shot, in the app's own file format
# (src/list_of_job_options.cpp).
tasks() {
  local data="$D/home/.local/share/rclone-browser/rclone-browser"
  mkdir -p "$data"
  python3 - "$data/tasks.bin" "$D/home/.config/rclone-browser/rclone-browser.conf" <<'PY'
import datetime, struct, sys, uuid
text = lambda s: struct.pack(">I", 2 * len(s)) + s.encode("utf-16-be")
num, yes = (lambda n: struct.pack(">i", n)), (lambda b: bytes([b]))
COPY, MOVE, SYNC, UPLOAD, DOWNLOAD = 1, 2, 3, 1, 2
ago = lambda **t: (datetime.datetime.now(datetime.timezone.utc) - datetime.timedelta(**t)).strftime("%Y-%m-%dT%H:%M:%SZ")
tasks = [
    ("Work to OneDrive", UPLOAD, SYNC, "/home/alex/Documents/Work", "OneDrive:Work",
     "daily|0|20:00|0", (ago(hours=3), "done", "4.3 MiB in 2s")),
    ("Phone photos", UPLOAD, COPY, "/home/alex/Pictures/Phone", "pCloud:Backups/Phone",
     None, (ago(days=1, hours=2), "done", "812.6 MiB in 3m 12s")),
    ("Trip videos for the TV", DOWNLOAD, COPY, "Google Drive:Videos", "/home/alex/Videos/Trips",
     "weekly|0|02:00|64", None),
    ("Taxes to S3", UPLOAD, COPY, "/home/alex/Documents/Taxes", "Backups S3:backups-2026/Taxes",
     None, (ago(days=2), "failed", "directory not found")),
]
out, runs, times = b"", "", ""
for i, (name, kind, op, source, dest, when, run) in enumerate(tasks, 1):
    key = uuid.UUID(int=0x55555555555545558555555555555550 + i)
    out += (text("JobOptions") + num(3) + text(name) + num(kind) + num(op) + yes(op == SYNC) + num(0)
            + yes(0) + yes(0) + yes(0) + num(0) + yes(1) + yes(0) + yes(0) + text("4") + text("8")
            + text("") * 4 + num(0) + text("60") + text("300") + text("3") + text("10") + yes(0)
            + text("") + text("") + yes(0) + text(source) + text(dest) + yes(1) + key.bytes)
    if when:
        times += f"{key}={when}\n"
    if run:
        runs += f'{key}={", ".join(run)}\n'
open(sys.argv[1], "wb").write(out)
open(sys.argv[2], "a").write(f"\n[Schedules]\n{times}\n[TaskRuns]\n{runs}")
PY
}

window() { xdotool search --name "^Rclone Explorer" | head -1; }
shot() { import -window "$(window)" "$1"; }

run() {
  pkill -f "$APP" || true; sleep 0.5
  pgrep -f "Xvfb $DISPLAY" >/dev/null || { Xvfb "$DISPLAY" -screen 0 1600x1000x24 >/dev/null 2>&1 & sleep 1; }
  mkdir -p "$D/home/.config/rclone-browser" "$D/runtime"; chmod 700 "$D/runtime"
  # the remote logos, where the app looks for them next to the program
  mkdir -p "$(dirname "$APP")/icons/remotes"; cp "$REPO"/icons/remotes/*.png "$(dirname "$APP")/icons/remotes/"
  cat > "$D/home/.config/rclone-browser/rclone-browser.conf" <<CONF
[Settings]
rclone=$D/bin/rclone
rcloneConf=
checkAppUpdates=false
checkRcloneUpdates=false
theme=${1:-2}
iconSize=medium
defaultDownloadDir=$D/dl
bandwidthLimit=4M
showFolderSizes=true
remoteView=icons
CONF
  if [ -n "${WITH_MIRRORS:-}" ]; then mirrors; fi
  if [ -n "${WITH_ACTIVITY:-}" ]; then activity; fi
  if [ -n "${WITH_ENCRYPTION:-}" ]; then encryption; fi
  if [ -n "${WITH_TASKS:-}" ]; then tasks; fi
  (cd "$D/home" && HOME="$D/home" XDG_CONFIG_HOME="$D/home/.config" XDG_RUNTIME_DIR="$D/runtime" \
    QT_QPA_PLATFORMTHEME='' nohup "$APP" > "$D/app.log" 2>&1 &) </dev/null >/dev/null 2>&1
  sleep 4
  xdotool windowmove "$(window)" 0 0 windowsize "$(window)" 1400 820; sleep 1.5
}

capture() {
  mkdir -p "$D/out"
  park() { xdotool mousemove 1390 810; sleep 1; }
  run 2
  xdotool mousemove 120 403 click 1; sleep 2; xdotool mousemove 120 361 click 1; sleep 3
  xdotool mousemove 508 240 click --repeat 2 --delay 90 1; sleep 2.5; park # Documents
  shot "$D/out/browser.png"
  xdotool mousemove 261 36 click 1; sleep 2; park
  shot "$D/out/browser-light.png"
  xdotool mousemove 427 116 click 1; sleep 1.5 # Up
  xdotool key ctrl+shift+2; sleep 1.5
  xdotool mousemove 430 358 click 1; park # select Photos
  sleep 3 # folder sizes are worked out in the background
  shot "$D/out/details-light.png"
  # Search, from the top of the remote: the Search window on its own
  xdotool key ctrl+shift+f; sleep 1.5
  local search; search=$(xdotool search --name "^Search Google Drive" | head -1)
  xdotool windowfocus --sync "$search"; sleep 0.3
  xdotool type --delay 40 "img_202"; xdotool key Return; sleep 3
  import -window "$search" "$D/out/search-light.png"
  # Details view in dark
  run 2
  xdotool mousemove 120 361 click 1; sleep 3; xdotool key ctrl+shift+2; sleep 1.5
  xdotool mousemove 430 358 click 1; park; sleep 3
  shot "$D/out/details.png"
  echo "Screenshots in $D/out"
}

# Run, in the Download window: its default button
run_it() {
  xdotool windowfocus --sync "$(xdotool search --onlyvisible --name "^Download$" | head -1)"
  sleep 0.3; xdotool key Return; sleep 2
}

# Home as in daily use, and two running transfers, in dark and in light.
capture_activity() {
  mkdir -p "$D/out"
  local t suffix
  click() { xdotool mousemove "$1" "$2" click 1; sleep "${3:-1.5}"; }
  park() { xdotool mousemove 1390 810; sleep 1; }
  for t in ${THEMES:-2 1}; do
    suffix=; [ "$t" = 1 ] && suffix=-light
    WITH_MIRRORS=1 WITH_ACTIVITY=1 run "$t"; park
    shot "$D/out/home$suffix.png"
    rm -rf /home/alex/Downloads/Music /home/alex/Downloads/Videos; mkdir -p /home/alex/Downloads
    click 120 361 2.5; xdotool mousemove 390 397 click --repeat 2 --delay 90 1; sleep 2 # Videos
    click 1140 303 2; run_it # Download
    click 427 116 2 # Up
    xdotool mousemove 629 245 click --repeat 2 --delay 90 1; sleep 2 # Music
    click 1140 303 2; run_it
    click 100 218 6; click 400 206 1; click 400 137 2; park # show both cards' details
    shot "$D/out/transfers${suffix:--dark}.png"
  done
  echo "Screenshots in $D/out"
}

# The Mirror page after a check, its window and the folder picker.
capture_mirrors() {
  mkdir -p "$D/out"
  local pc=/home/alex/Documents/Work cloud=$D/data/onedrive/Work
  click() { xdotool mousemove "$1" "$2" click 1; sleep "${3:-1.5}"; }
  park() { xdotool mousemove 1390 810; sleep 1; }
  part() { import -window "$(xdotool search --onlyvisible --name "$1" | head -1)" "$D/out/$2"; }
  WITH_MIRRORS=1 run 2
  click 93 134 2.5
  click 1195 276 5 # the first sync of the work folder
  # then changes on both sides
  truncate -s 49000 "$pc/Budget 2026.xlsx"; truncate -s 171000 "$pc/Invoices/Invoice 2026-19.pdf"
  truncate -s 23800 "$cloud/Offer Miller.docx"; truncate -s 640000 "$cloud/Meeting photos.zip"
  rm -f "$cloud/Invoices/Invoice 2026-01.pdf"
  click 1108 348 5; click 768 414; park # Check, Show files
  shot "$D/out/mirror.png"
  click 1261 351 2; part "^Edit mirror" mirror-new.png; xdotool key Escape; sleep 1
  click 261 36 2; park
  shot "$D/out/mirror-light.png"
  click 1261 351 2; part "^Edit mirror" mirror-new-light.png
  click 888 186 1; click 810 265 3 # Change, Google Drive
  click 481 277 2; click 550 277 1; part "^Choose a folder" mirror-pick.png
  echo "Screenshots in $D/out"
}

# The Saved tasks page, in dark and in light.
capture_tasks() {
  mkdir -p "$D/out"
  local t suffix
  for t in ${THEMES:-2 1}; do
    suffix=; [ "$t" = 1 ] && suffix=-light
    WITH_TASKS=1 run "$t"
    xdotool mousemove 100 260 click 1; sleep 1.5; xdotool mousemove 1390 810; sleep 1
    shot "$D/out/tasks$suffix.png"
  done
  echo "Screenshots in $D/out"
}

# The Encryption page, in dark and in light.
capture_encryption() {
  mkdir -p "$D/out"
  local t suffix
  for t in ${THEMES:-2 1}; do
    suffix=; [ "$t" = 1 ] && suffix=-light
    setup; WITH_ENCRYPTION=1 run "$t"
    xdotool mousemove 100 176 click 1; sleep 1.5; xdotool mousemove 1390 810; sleep 1
    shot "$D/out/encryption$suffix.png"
  done
  echo "Screenshots in $D/out"
}

case "$1" in
  setup) setup ;;
  run) run "$2" ;;
  mirrors) WITH_MIRRORS=1 run "${2:-2}" ;; # run, with the demo mirrors
  capture) setup; capture ;;
  capture-activity) setup; capture_activity ;;
  capture-encryption) capture_encryption ;;
  capture-mirrors) setup; capture_mirrors ;;
  capture-tasks) setup; capture_tasks ;;
  *) echo "usage: $0 setup | run <1 light, 2 dark> | mirrors <1|2> | capture | capture-activity | capture-mirrors | capture-tasks | capture-encryption" >&2; exit 1 ;;
esac
