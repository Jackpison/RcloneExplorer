#!/bin/bash
# Installs the app with Homebrew the way a person would, updates and removes
# it, on a Mac:
#   tools/mac-tests/homebrew.sh <folder with the .dmg>   the build, from a tap made here
#   tools/mac-tests/homebrew.sh <x.y.z>                  that release, from the tap on GitHub
set -euo pipefail
root=$PWD
export HOMEBREW_NO_AUTO_UPDATE=1 HOMEBREW_NO_INSTALL_CLEANUP=1 HOMEBREW_NO_ENV_HINTS=1
tap=jackpison/rclone-explorer
name=$tap/rclone-explorer
app="/Applications/Rclone Explorer.app"
fail() { echo "::error::Homebrew: $1"; exit 1; }
version() { defaults read "$app/Contents/Info" CFBundleShortVersionString; }
rm -rf "$app"
work=$(mktemp -d)
if [ -d "$1" ]; then
  ver=$(head -1 VERSION | tr -d '[:space:]')
  dmg=$(cd "$1" && pwd)/RcloneExplorer-$ver-macos-universal.dmg
  sha=$(shasum -a 256 "$dmg" | cut -d' ' -f1)
  git init -q -b main "$work/tap"
  # the cask as a release has it, only the address is this machine's
  cask() {
    (cd "$root" && python3 packaging/homebrew/make_cask.py "$1" "$sha" "$work/tap")
    sed -i '' "s|^  url .*|  url \"file://$dmg\"|" "$work/tap/Casks/rclone-explorer.rb"
    git -C "$work/tap" add -A
    git -C "$work/tap" -c user.name=test -c user.email=test@localhost commit -qm "$1"
  }
  cask 0.0.1 # the version before, to update from
  brew tap $tap "$work/tap"
else
  ver=$1
  brew tap $tap "https://github.com/$GITHUB_REPOSITORY"
fi
brew install --cask $name
[ "$(version)" = "$ver" ] || fail "installed $(version), not $ver"
out=$("$app/Contents/MacOS/Rclone Explorer" --selftest 2>&1) || { echo "$out"; fail "self-test"; }
echo "$out"

# a person's own files
own="$HOME/Library/Application Support/rclone-browser/rclone-browser"
mkdir -p "$own" ~/.config/rclone
echo kept > "$own/homebrew-test"
[ -f ~/.config/rclone/rclone.conf ] || printf '[Docs]\ntype = alias\nremote = /etc\n' > ~/.config/rclone/rclone.conf

if [ -d "$1" ]; then
  brew style $name || fail "brew style"
  cask "$ver"
  git -C "$(brew --repository $tap)" pull -q
  new=$(brew outdated --cask $name || true) # its exit code says that there is one
  [[ "$new" == *rclone-explorer* ]] || fail "it does not see the update: '$new'"
  brew upgrade --cask $name
  listed=$(brew list --cask --versions rclone-explorer)
  [[ "$listed" == *" $ver"* ]] || fail "after the update it lists '$listed'"
  [ "$(version)" = "$ver" ] || fail "updated to $(version)"
fi
[ -f "$own/homebrew-test" ] || fail "the update took the user's files"
brew uninstall --cask $name
[ ! -e "$app" ] || fail "the app is still there"
[ -f "$own/homebrew-test" ] || fail "removing it took the user's files"
if [ -d "$1" ]; then # --zap: its own files go to the Trash, the remotes stay
  brew install --cask $name
  brew uninstall --zap --cask $name
  [ ! -e "$own" ] || fail "--zap left its files"
fi
[ -f ~/.config/rclone/rclone.conf ] || fail "the remotes are gone"
rm -f "$own/homebrew-test"
brew untap $tap
echo "Homebrew: installed, updated and removed"
