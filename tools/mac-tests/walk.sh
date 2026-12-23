#!/bin/bash
# Installs the finished download as a person would and uses it: every page, a
# remote, a two-way mirror with real files, a drive that is mounted at the
# start, closing to the menu bar, quitting. Pictures land in shots/.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$PWD
mkdir -p shots work
problems=0
bad() { echo "PROBLEM: $*"; problems=$((problems + 1)); shot "problem-$problems"; }
ok() { echo "ok: $*"; }
shot() { screencapture -x "$root/shots/$1.png" || true; }
swiftc -O -o work/ui "$here/ui.swift" || exit 1
ui() { "$root/work/ui" "$pid" "$@"; }
click() { ui click "$@" || bad "could not click $1"; sleep 1.2; }
sees() { if ui find "$@"; then ok "shows \"$1\""; else bad "does not show \"$1\""; return 1; fi; }
# until <seconds> <what> <command...>
until_() {
  local n=$1 what=$2; shift 2
  for _ in $(seq 1 $((n * 2))); do if "$@" >/dev/null 2>&1; then ok "$what"; return 0; fi; sleep 0.5; done
  bad "$what: did not happen"; return 1
}
running() { kill -0 "$pid" 2>/dev/null; }
gone() { ! running; }
count() { # count <step> <expected windows>
  local w; w=$(ui windows)
  if [ "${w%% *}" = "$2" ]; then ok "$1: windows $w"; else bad "$1: expected $2 window(s), there are $w"; fi
  shot "$1"
}
start() {
  open --stderr "$root/shots/app.log" --env "QT_LOGGING_RULES=${LOG:-}" -a "/Applications/Rclone Explorer.app" "$@"
  for _ in $(seq 1 40); do
    pid=$(pgrep -f "/Applications/Rclone Explorer.app/Contents/MacOS/Rclone Explorer" | head -1)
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
ls "$HOME/Library/Preferences" | grep -i rclone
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
sees "hello.txt" || ui dump | tail -60
count 04-remote 1
click "hello.txt"; count 05-file-selected 1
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

# ---- closed to the menu bar, and back from the Dock
defaults delete $prefs Mounts.remembered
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

ls ~/Library/Logs/DiagnosticReports 2>/dev/null | grep -i rclone && bad "it crashed"
if [ $problems -gt 0 ]; then echo "$problems problem(s)"; exit 1; fi
echo "Everything worked."
