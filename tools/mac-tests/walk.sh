#!/bin/bash
# Installs the finished download as a person would and uses it: every page, a
# remote, a two-way mirror with real files, a drive that is mounted at the
# start, a Cryptomator vault, closing to the menu bar, quitting. Pictures land
# in shots/.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$PWD
mkdir -p shots work
problems=0
# what a screen reader sees goes next to the picture: it says why a click failed
bad() { echo "PROBLEM: $*"; problems=$((problems + 1)); shot "problem-$problems"; ui dump > "$root/shots/problem-$problems.txt" 2>&1 || true; }
ok() { echo "ok: $*"; }
shot() { screencapture -x "$root/shots/$1.png" || true; }
swiftc -O -o work/ui "$here/ui.swift" || exit 1
ui() { "$root/work/ui" "$pid" "$@"; }
# Sometimes, on Intel Macs only, macOS stops telling other programs about one item
# that is on the screen: asking for it gives the error -25202. Only then the click
# goes to where the item was before.
lost_one() { ui dump | grep -q "inside failed (-25202)"; }
click() {
  local said place; place="$root/work/at-$(printf %s "$1" | tr -c 'A-Za-z0-9' _)"
  if said=$(ui click "$@"); then
    echo "$said"; sed -nE 's/^click .* at ([0-9]+,[0-9]+); .*/\1/p' <<< "$said" > "$place"
  elif [ -s "$place" ] && lost_one; then
    echo "NOTE: macOS did not report \"$1\"; clicked where it was"; ui at "$(cat "$place")"
  else
    echo "$said"; bad "could not click $1"
  fi
  sleep 1.2
}
sees() { if ui find "$@"; then ok "shows \"$1\""; else bad "does not show \"$1\""; return 1; fi; }
# until <seconds> <what> <command...>
until_() {
  local n=$1 what=$2; shift 2
  for _ in $(seq 1 $((n * 2))); do if "$@" >/dev/null 2>&1; then ok "$what"; return 0; fi; sleep 0.5; done
  bad "$what: did not happen"; return 1
}
running() { kill -0 "$pid" 2>/dev/null; }
gone() { ! running; }
# macOS keeps other programs from typing into a password field
paste() { printf %s "$1" | pbcopy; ui key 9 cmd; }
count() { # count <step> <expected windows>
  local w; w=$(ui windows)
  if [ "${w%% *}" = "$2" ]; then ok "$1: windows $w"; else bad "$1: expected $2 window(s), there are $w"; fi
  shot "$1"
}
start() {
  # every part starts clean: a problem in one must not make the next ones fail
  if [ -n "$pid" ] && running; then
    echo "  (the app was still running from the part before: stopped)"
    kill "$pid"; sleep 2; kill -9 "$pid"; pkill -f "cryptomator-cli unlock"; pkill -x rclone; sleep 1
    mount | sed -nE 's/^.* on (.*(rclone-explorer-vaults|\/Volumes\/Secret|\/Drive).*) \(.*/\1/p' |
      while read -r left; do umount -f "$left"; done
  fi 2>/dev/null
  open --stderr "$root/shots/app.log" --env "QT_LOGGING_RULES=${LOG:-}" -a "/Applications/Rclone Explorer.app" "$@"
  for _ in $(seq 1 40); do
    # not by its folder: macOS runs a downloaded copy from a temporary place
    pid=$(pgrep -f "/Rclone Explorer.app/Contents/MacOS/Rclone Explorer" | head -1)
    [ -n "$pid" ] && break; sleep 0.5
  done
  [ -n "$pid" ] || { bad "the app did not start"; exit 1; }
  sleep 8
}

# ---- install from the disk image
dmg=$(ls dist/*.dmg)
mnt=$(mktemp -d)
hdiutil attach "$dmg" -nobrowse -readonly -mountpoint "$mnt" >/dev/null
rm -rf "/Applications/Rclone Explorer.app"
cp -R "$mnt/Rclone Explorer.app" /Applications/
hdiutil detach "$mnt" >/dev/null

# ---- "clouds" that are folders, a two-way mirror, a drive to mount again
c="$HOME/clouds"; rm -rf "$c" "$HOME/twoway" "$HOME/Drive"
mkdir -p "$c/Photos/Folder A" "$c/Docs/Folder A" "$c/Music/Work" "$HOME/twoway" "$HOME/Drive" "$HOME/.config/rclone"
for d in Photos Docs Music; do
  echo "hello from $d" > "$c/$d/hello.txt"
  printf '[%s]\ntype = alias\nremote = %s\n\n' "$d" "$c/$d"
done > "$HOME/.config/rclone/rclone.conf"
for i in 1 2 3 4; do echo "mac $i" > "$HOME/twoway/mac$i.txt"; done
echo "cloud 1" > "$c/Music/Work/cloud1.txt"
data="$HOME/Library/Application Support/rclone-browser/rclone-browser"
mkdir -p "$data"
echo '[{"id":"{6f1d2f0e-6c0b-4d55-9f6e-0a1b2c3d4e5f}","sourceRemote":"","sourcePath":"'"$HOME"'/twoway","targets":[],"bothWaysWith":[{"remote":"Music","path":"Work"}],"exclude":[],"mode":"trash","exportGoogleDocs":false}]' > "$data/mirrors.json"
prefs=com.rclone-browser.rclone-browser
defaults write $prefs Settings.checkAppUpdates -bool false
defaults write $prefs Settings.checkRcloneUpdates -bool false
defaults write $prefs Settings.importOffered -bool true
defaults write $prefs Settings.alwaysShowInTray -bool true

# ---- every page
pid=""; start
echo "may use the screen: $(ui trusted)"
ui front; sleep 1
count 01-home 1
ui dump > work/home.txt; head -60 work/home.txt
find "$HOME/Library/Preferences" -maxdepth 1 -iname "*rclone*"
for page in Transfers "Saved tasks" Mirror; do click "$page"; count "02-$page" 1; done
click "Sync"
until_ 30 "both sides were combined" test -f "$HOME/twoway/cloud1.txt" -a -f "$c/Music/Work/mac4.txt"
echo "changed on the mac" > "$HOME/twoway/mac1.txt"; rm "$c/Music/Work/mac2.txt"
sleep 1; click "Sync"
until_ 30 "a change went to the cloud" grep -q "changed on the mac" "$c/Music/Work/mac1.txt"
until_ 30 "a removal came to the mac" test ! -e "$HOME/twoway/mac2.txt"
shot 03-mirror-done
click "Docs"; sleep 2
# Sometimes, on Intel Macs only, macOS does not tell the helper (or a screen
# reader) what is inside the tab, though it is on the screen: shown again then.
if ! ui find "hello.txt"; then
  ui dump | tail -60
  echo "NOTE: macOS did not report the files in the tab"
  click "Home"; click "Docs"; sleep 1
fi
if ui find "hello.txt" 3; then
  ok 'shows "hello.txt"'; count 04-remote 1
  click "hello.txt"; count 05-file-selected 1
else # the app itself did list them: see the picture too
  echo "NOTE: nor the second time; choosing a file was not tried"
  sees "2 items  ·  1 folder"; count 04-remote 1
fi
ui key 13 cmd; sleep 1.5; running && ok "Command+W closes the tab, not the app" || { bad "Command+W on a tab ended the app"; start; }
count 05-tab-closed 1
click "Features"; sees "Speed limit"; count 05-features 1; click "Home"
click "Settings"; count 06-settings 2
ui key 53; sleep 1; count 07-settings-closed 1
ui key 43 cmd; sleep 1.5; count 08-settings-with-command-comma 2
ui key 53; sleep 1
osascript -e "tell application \"System Events\" to tell (first process whose unix id is $pid) to get name of every menu item of menu 1 of every menu bar item of menu bar 1" || true

# ---- dark and light
for look in Dark Light; do
  osascript -e "tell application \"System Events\" to tell appearance preferences to set dark mode to $([ $look = Dark ] && echo true || echo false)"
  sleep 2; ui front; sleep 1; count "09-$look" 1
done

# ---- quit with Command+Q
ui front; ui key 12 cmd
until_ 10 "Command+Q quits" gone

# ---- a drive that is mounted at the start
defaults write $prefs Mounts.remembered -string '[{"cacheMode":"writes","driveShared":false,"extra":"","folder":"'"$HOME/Drive"'","readOnly":false,"remote":"Docs:","volumeName":""}]'
start; ui front
until_ 40 "the drive is mounted" test -f "$HOME/Drive/hello.txt"
mount | grep Drive
echo "from the drive" > "$HOME/Drive/new.txt" && ok "a file was written to it"
until_ 30 "the file reached the cloud" test -f "$c/Docs/new.txt"
click "Transfers"; count 10-mounted 1
ui key 12 cmd; sleep 2; shot 11-quit-question
click "Stop and quit"
until_ 30 "the app quit" gone
until_ 10 "the drive is gone" bash -c '! mount | grep -q "/Drive "'
until_ 10 "no rclone is left running" bash -c '! pgrep -x rclone'

# ---- a Cryptomator vault: get the tool, unlock, use, lock
defaults delete $prefs Mounts.remembered
start; ui front; sleep 1
click "Encryption"; sees "Cryptomator"; count 11a-encryption 1
click "Create a vault…"; count 11b-get-cryptomator 2
click "Download"
tool=""
have_tool() { tool=$(ls "$data"/cryptomator/*/cryptomator-cli.app/Contents/MacOS/cryptomator-cli 2>/dev/null | head -1); [ -n "$tool" ]; }
until_ 120 "Cryptomator's tool was downloaded and runs" have_tool
sleep 2; shot 11c-ready
ui key 53; sleep 1; ui key 12 cmd; until_ 10 "it quits" gone
vault="$c/Docs/Secret ü"; pass="correct horse 42"
echo "$pass" | "$tool" create --password:stdin "$vault" >/dev/null 2>&1
[ -f "$vault/vault.cryptomator" ] || bad "no vault was made"
defaults write $prefs Vault.list -string "Docs:Secret ü"
defaults write $prefs Vault.understood -bool true
start; ui front; sleep 1
click "Encryption"; click "Unlock…"; sleep 1; count 11d-unlock 2
paste "$pass"; sleep 0.5; shot 11e-password; ui key 36
drive() { drv=$(mount | sed -nE 's/^http.* on (\/Volumes\/.*) \(webdav.*/\1/p' | head -1); [ -n "$drv" ]; }
if until_ 60 "the vault is a drive" drive; then
  echo "at $drv"; mount | grep -v '/dev\|devfs\|map '
  sleep 5; ui front; sleep 1; count 11f-unlocked 1
  head -c 3000000 /dev/urandom > work/big.bin; cp work/big.bin "$drv/big.bin"; echo "secret" > "$drv/note.txt"
  cmp work/big.bin "$drv/big.bin" && ok "a file was written and read back"
  click "Lock"
  if ui find "Lock when done" 2; then shot 11g-uploading; click "Lock when done"; fi
  until_ 40 "the drive is gone after locking" bash -c '! mount | grep -q webdav'
  until_ 40 "the hidden folder is gone too" bash -c '! mount | grep -q rclone-explorer-vaults'
  ui front; sleep 1; count 11g-locked 1
  grep -rlq "secret" "$vault" && bad "a file in the cloud can be read" || ok "the cloud only has scrambled files"
  [ "$(find "$vault/d" -type f -size +2900k | wc -l)" -ge 1 ] && ok "the big file reached the cloud" || bad "the big file is not in the cloud"
  # unlocked again, and ejected as in Finder
  click "Unlock…"; sleep 1; paste "$pass"; sleep 0.5; ui key 36
  until_ 60 "it opens again" drive
  cmp work/big.bin "$drv/big.bin" && ok "the file is still whole" || bad "the file changed"
  sleep 5
  diskutil unmount "$drv" || umount "$drv"
  until_ 40 "ejecting the drive locks the vault" bash -c '! mount | grep -q rclone-explorer-vaults && ! pgrep -f "cryptomator-cli unlock"'
  # an upload straight into the locked vault
  mkdir -p work/send; echo "sent into the vault" > work/send/sent.txt
  before=$(find "$vault/d" -type f | wc -l); sent=""
  sleep 2; ui front; click "Docs"; sleep 2
  if ui find "Upload" 3; then # (see above: an Intel Mac may not tell)
    click "Upload"; paste "$root/work/send"; sleep 0.5; click "Normal"; click "In vault: Secret ü"
    sees "Lock the vault again afterwards"; count 11i-upload 2
    click "Unlock and upload"; sleep 1; paste "$pass"; sleep 0.5; ui key 36
    more() { [ "$(find "$vault/d" -type f | wc -l)" -gt "$before" ]; }
    until_ 60 "the file reached the cloud" more && sent=yes
    until_ 40 "the vault is locked again" bash -c '! mount | grep -q "webdav\|rclone-explorer-vaults"'
    ui front; click "Transfers"; count 11j-uploaded 1
  fi
  # quitting with a vault open
  click "Encryption"; click "Unlock…"; sleep 1; paste "$pass"; sleep 0.5; ui key 36
  until_ 60 "it opens once more" drive
  [ -z "$sent" ] || { grep -q "sent into the vault" "$drv/send/sent.txt" "$drv/sent.txt" 2>/dev/null && ok "the uploaded file is in the vault" || { ls -R "$drv"; bad "the uploaded file is not in the vault"; }; }
  sleep 5; ui front; sleep 1; ui key 12 cmd; sleep 2; shot 11h-quit-with-vault
  # the default button: Return, when macOS does not report it (see click)
  if ! ui find "Lock and quit" 5 && lost_one; then
    echo "NOTE: macOS did not report \"Lock and quit\""; ui key 36
  else click "Lock and quit"; fi
  until_ 40 "it quits" gone
  until_ 10 "nothing is left mounted" bash -c '! mount | grep -q "webdav\|rclone-explorer-vaults"'
  until_ 10 "nothing is left running" bash -c '! pgrep -x rclone && ! pgrep -f "cryptomator-cli unlock"'
else
  ui dump | tail -40; ui key 53; ui key 12 cmd; until_ 20 "it quits" gone
fi

# ---- closed to the menu bar, and back from the Dock
defaults write $prefs Settings.closeToTray -bool true
start; ui front; ui key 13 cmd; sleep 1.5
running && ok "still running after closing the window" || bad "closing the window ended the app"
count 12-closed-to-menu-bar 0
open -a "/Applications/Rclone Explorer.app"; sleep 2; count 13-opened-again 1
ui key 12 cmd; until_ 10 "it quits" gone
LOG="qt.qpa.window=true" start --args --tray; count 14-started-in-the-menu-bar 0
open -a "/Applications/Rclone Explorer.app"; sleep 2; count 15-opened-from-the-menu-bar 1
size=$(ui windows | sed -E 's/.*, ([0-9]+)\.0, ([0-9]+)\.0\)"\]$/\1/')
[ "${size:-0}" -ge 900 ] && ok "at its usual size" || bad "the window is only $size wide"
osascript -e 'tell application "Rclone Explorer" to quit' || true
until_ 10 "it quits when macOS asks" gone

# ---- a copy that macOS knows was downloaded from the web, and that the user
# allowed ("Open Anyway"): the app and the rclone inside must both be let through
xattr -r -w com.apple.quarantine "00c1;$(printf %x "$(date +%s)");Safari;$(uuidgen)" "/Applications/Rclone Explorer.app"
defaults write $prefs Settings.closeToTray -bool false
start; ui front
sees "Docs" || { ui dump | tail -40; ps ax | grep -i '[r]clone'; }
count 16-downloaded 1
ui key 12 cmd; until_ 10 "it quits" gone

[ -z "$(find ~/Library/Logs/DiagnosticReports -iname "*rclone*" 2>/dev/null)" ] || bad "it crashed"
if [ $problems -gt 0 ]; then echo "$problems problem(s)"; exit 1; fi
echo "Everything worked."
