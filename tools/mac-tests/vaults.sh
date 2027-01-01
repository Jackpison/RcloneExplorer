#!/bin/bash
# The unit test of a vault's life with Cryptomator's own tool, as the app
# downloads it: vaults.sh [how often].
# dist/ holds the disk image (for its rclone) and test_vault_session.
set -euo pipefail
repeat=${1:-1}
[[ $repeat =~ ^[0-9]+$ ]] || { echo "how often? '$repeat'"; exit 1; }
work=$(mktemp -d)
# what a failed test left running would keep this job waiting until its time is up
trap 'pkill -f "$work" || true' EXIT

mkdir "$work/image" "$work/bin"
hdiutil attach dist/*.dmg -nobrowse -readonly -mountpoint "$work/image" >/dev/null
cp "$work/image/Rclone Explorer.app/Contents/MacOS/rclone" "$work/bin/"
hdiutil detach "$work/image" >/dev/null
export PATH="$work/bin:$PATH"

# the version and checksum the app uses
arch=$([ "$(uname -m)" = arm64 ] && echo arm64 || echo x64)
version=$(sed -nE 's/.*version = QStringLiteral\("([0-9.]+)"\).*/\1/p' src/vault.cpp)
sum=$(grep -A1 "\"mac-$arch\"" src/vault.cpp | grep -oE '[0-9a-f]{64}')
curl -sSfL --retry 5 --retry-all-errors -o "$work/tool.zip" \
  "https://github.com/cryptomator/cli/releases/download/$version/cryptomator-cli-$version-mac-$arch.zip"
echo "$sum  $work/tool.zip" | shasum -a 256 -c
unzip -q "$work/tool.zip" -d "$work/tool"
export RB_CRYPTOMATOR="$work/tool/cryptomator-cli.app/Contents/MacOS/cryptomator-cli"

test=$PWD/dist/test_vault_session
chmod +x "$test" # an artifact does not keep that
bad=0
"$test" || bad=1
for ((i = 2; i <= repeat; i++)); do
  echo "== again: $i"
  busy=()
  if ((i % 2)); then # every other time on a busy Mac, where files take longer to arrive
    for ((c = 0; c < $(sysctl -n hw.ncpu); c++)); do
      yes > /dev/null &
      busy+=($!)
    done
  fi
  "$test" unlockUseLock quitWhileUploading > "$work/again.txt" 2>&1 || { bad=$((bad + 1)); cat "$work/again.txt"; }
  ((${#busy[@]} == 0)) || kill "${busy[@]}"
done
echo "$bad of $repeat failed"
[ "$bad" = 0 ]
