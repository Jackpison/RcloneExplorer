#!/bin/bash
# A short look at how clicks arrive: every mouse event the app gets.
set -uo pipefail
cd "$(dirname "$0")/../.."; mkdir -p shots work
swiftc -O -o work/ui tools/mac-tests/ui.swift || exit 1
mnt=$(mktemp -d); hdiutil attach dist/*.dmg -nobrowse -readonly -mountpoint "$mnt" >/dev/null
cp -R "$mnt/Rclone Explorer.app" /Applications/; hdiutil detach "$mnt" >/dev/null
mkdir -p ~/clouds/Docs ~/.config/rclone; echo x > ~/clouds/Docs/hello.txt
printf '[Docs]\ntype = alias\nremote = %s\n' ~/clouds/Docs > ~/.config/rclone/rclone.conf
p=com.rclone-browser.rclone-browser
defaults write $p Settings.checkAppUpdates -bool false; defaults write $p Settings.checkRcloneUpdates -bool false
open --stderr "$PWD/shots/app.log" --env QT_LOGGING_RULES="qt.qpa.input.mouse=true;qt.qpa.mouse=true" -a "/Applications/Rclone Explorer.app"
sleep 12; pid=$(pgrep -f "MacOS/Rclone Explorer" | head -1)
ui() { work/ui "$pid" "$@"; }
ui trusted; ui windows; ui front; sleep 1
defaults read $p
for t in Transfers "Saved tasks" Mirror Docs Home; do
  echo "#### $t" >> shots/app.log; ui click "$t"; screencapture -x "shots/$t-a.png"; sleep 2; screencapture -x "shots/$t-b.png"
done
ui dump | head -60
echo "#### settings" >> shots/app.log; ui key 43 cmd; sleep 2; ui windows; ui click Cancel; sleep 1; ui windows
sample "$pid" 1 -mayDie 2>/dev/null | sed -n '/Call graph/,/Total number/p' | head -40
echo "==== app log"; cut -c1-260 shots/app.log | head -150
