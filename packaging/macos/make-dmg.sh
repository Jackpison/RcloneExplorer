#!/bin/bash
# Makes the Mac download from a finished build (build/): dist/*.dmg with
# "Rclone Explorer.app", which holds Qt, rclone and the cloud logos and runs on
# Apple and Intel Macs. Checked and started once. Run from the repository's top
# folder; QT_ROOT_DIR is the Qt it was built with.
set -euo pipefail
ver=$(head -1 VERSION | tr -d '[:space:]')
rm -rf mac-app && mkdir -p mac-app dist
app="mac-app/Rclone Explorer.app"
cp -R "build/build/Rclone Explorer.app" "$app"
mkdir -p "$app/Contents/Resources/icons/remotes"
cp packaging/macos/RcloneExplorer.icns "$app/Contents/Resources/"
cp icons/remotes/*.png "$app/Contents/Resources/icons/remotes/"

# latest official rclone for both kinds of Mac, checksum-verified, as one program
tag=$(curl --retry 5 --retry-all-errors -fsSL https://downloads.rclone.org/version.txt | sed 's/^rclone //' | tr -d '[:space:]')
rm -rf rclone-x && mkdir rclone-x
curl --retry 5 --retry-all-errors -fsSLo rclone-x/SHA256SUMS "https://downloads.rclone.org/$tag/SHA256SUMS"
for cpu in arm64 amd64; do
  zip="rclone-$tag-osx-$cpu.zip"
  curl --retry 5 --retry-all-errors -fsSLo "rclone-x/$zip" "https://downloads.rclone.org/$tag/$zip"
  (cd rclone-x && grep -E "^[0-9a-f]{64}  $zip\$" SHA256SUMS | shasum -a 256 -c - && unzip -q "$zip")
done
lipo -create rclone-x/rclone-*-osx-arm64/rclone rclone-x/rclone-*-osx-amd64/rclone \
     -output "$app/Contents/MacOS/rclone"
chmod 755 "$app/Contents/MacOS/rclone"

"$QT_ROOT_DIR/bin/macdeployqt" "$app" -verbose=1
# plugins the app never uses
rm -rf "$app/Contents/PlugIns/sqldrivers" "$app/Contents/PlugIns/qmltooling"

# Not signed by an Apple developer account: this signature only says that the
# files belong together, which Apple's own chips insist on.
codesign --force --deep --sign - "$app"
codesign --verify --deep --strict "$app"

# every program and library has to run on both kinds of Mac
missing=$(find "$app" -type f \( -perm -100 -o -name '*.dylib' \) | while read -r f; do
  if file -b "$f" | grep -q Mach-O && ! lipo "$f" -verify_arch arm64 x86_64; then echo "$f"; fi
done)
if [ -n "$missing" ]; then
  echo "::error::not for both kinds of Mac: $missing"
  exit 1
fi
# and find its libraries inside the app or in macOS, not on the build machine
outside=$(find "$app" -type f \( -perm -100 -o -name '*.dylib' \) -exec otool -L {} + 2>/dev/null |
  grep -E '^\s+(/Users|/opt|/usr/local)' || true)
if [ -n "$outside" ]; then
  echo "::error::libraries from the build machine are needed: $outside"
  exit 1
fi

ln -s /Applications "mac-app/Applications" # drag the app onto it to install
dmg="dist/RcloneExplorer-$ver-macos-universal.dmg"
rm -f "$dmg"
for try in 1 2 3 4 5; do # "Resource busy" now and then on build machines
  hdiutil create -volname "Rclone Explorer" -srcfolder mac-app -fs HFS+ -format UDZO "$dmg" && break
  [ "$try" = 5 ] && exit 1
  sleep 5
done
ls -la dist

# the app as it is in the finished download
mnt=$(mktemp -d)
hdiutil attach "$dmg" -nobrowse -readonly -mountpoint "$mnt"
trap 'hdiutil detach "$mnt" -force >/dev/null' EXIT
"$mnt/Rclone Explorer.app/Contents/MacOS/Rclone Explorer" --selftest
"$mnt/Rclone Explorer.app/Contents/MacOS/rclone" version | sed -n 1,3p
