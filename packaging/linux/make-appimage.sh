#!/bin/bash
# Makes the AppImage from a finished build (build/): dist/*.AppImage and its
# .zsync file, checked and started once. Run from the repository's top folder;
# QT_ROOT_DIR is the Qt it was built with.
set -euo pipefail
ver=$(head -1 VERSION | tr -d '[:space:]')
export APPIMAGE_EXTRACT_AND_RUN=1 # no FUSE on build machines
cpu=$(uname -m)
case $cpu in
  x86_64) # Ubuntu 22.04
    rclone_cpu=amd64 glibc=2.35
    deploy_sum=c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d
    qt_sum=15106be885c1c48a021198e7e1e9a48ce9d02a86dd0a1848f00bdbf3c1c92724 ;;
  aarch64) # Ubuntu 24.04: what Qt's own ARM build needs
    rclone_cpu=arm64 glibc=2.39
    deploy_sum=620095110d693282b8ebeb244a95b5e911cf8f65f76c88b4b47d16ae6346fcff
    qt_sum=bf1c24aff6d749b5cf423afad6f15abd4440f81dec1aab95706b25f6667cdcf1 ;;
  *) echo "::error::no AppImage for $cpu"; exit 1 ;;
esac

# AppImage tooling, pinned to releases and verified by checksum
curl --retry 5 --retry-all-errors -fsSLo linuxdeploy "https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-$cpu.AppImage"
curl --retry 5 --retry-all-errors -fsSLo linuxdeploy-plugin-qt "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/linuxdeploy-plugin-qt-$cpu.AppImage"
echo "$deploy_sum  linuxdeploy" | sha256sum -c -
echo "$qt_sum  linuxdeploy-plugin-qt" | sha256sum -c -
mv linuxdeploy "linuxdeploy-$cpu.AppImage"
mv linuxdeploy-plugin-qt "linuxdeploy-plugin-qt-$cpu.AppImage"
chmod +x linuxdeploy*.AppImage

# app files
mkdir -p AppDir/usr/bin AppDir/usr/share/applications AppDir/usr/share/metainfo \
         AppDir/usr/share/icons/hicolor/256x256/apps AppDir/usr/share/rclone-browser
cp build/build/rclone-explorer AppDir/usr/bin/
cp packaging/linux/rclone-explorer.desktop AppDir/usr/share/applications/
cp packaging/linux/rclone-explorer.png AppDir/usr/share/icons/hicolor/256x256/apps/
# this version's release entry is added to the AppStream metadata
python3 packaging/linux/metainfo.py "$ver" AppDir/usr/share/metainfo/io.github.jackpison.RcloneExplorer.metainfo.xml
appstreamcli validate --no-net AppDir/usr/share/metainfo/io.github.jackpison.RcloneExplorer.metainfo.xml
mkdir -p AppDir/usr/share/rclone-browser/icons/remotes
cp icons/remotes/*.png AppDir/usr/share/rclone-browser/icons/remotes/

# latest official rclone, checksum-verified
tag=$(curl --retry 5 --retry-all-errors -fsSL https://downloads.rclone.org/version.txt | sed 's/^rclone //' | tr -d '[:space:]')
zip="rclone-$tag-linux-$rclone_cpu.zip"
curl --retry 5 --retry-all-errors -fsSLO "https://downloads.rclone.org/$tag/$zip"
curl --retry 5 --retry-all-errors -fsSLO "https://downloads.rclone.org/$tag/SHA256SUMS"
grep -E "^[0-9a-f]{64}  $zip\$" SHA256SUMS | sha256sum -c -
python3 -m zipfile -e "$zip" rclone-x
install -m 755 "$(find rclone-x -name rclone -type f | head -1)" AppDir/usr/bin/rclone

# desktop portal theme: GNOME/KDE file dialogs and the system light/dark
# setting (main.cpp selects it). linuxdeploy bundles what it needs.
install -D -m 644 "$QT_ROOT_DIR/plugins/platformthemes/libqxdgdesktopportal.so" \
  AppDir/usr/plugins/platformthemes/libqxdgdesktopportal.so

# Final file name set here (not renamed afterwards) so the .zsync file
# refers to the right AppImage. The update information lets
# AppImageUpdate and similar tools fetch new releases.
app="RcloneExplorer-$ver-$cpu.AppImage"
QMAKE="$QT_ROOT_DIR/bin/qmake" LINUXDEPLOY_OUTPUT_VERSION="$ver" \
LDAI_OUTPUT="$app" \
LDAI_UPDATE_INFORMATION="gh-releases-zsync|Jackpison|RcloneExplorer|latest|RcloneExplorer-*-$cpu.AppImage.zsync" \
  "./linuxdeploy-$cpu.AppImage" --appdir AppDir --plugin qt --output appimage
mkdir -p dist
mv "$app" "$app.zsync" dist/
chmod +x "dist/$app"

# update information must be embedded and the .zsync must match
if ! grep -aq 'gh-releases-zsync|Jackpison|RcloneExplorer|latest|' "dist/$app"; then
  echo "::error::update information missing from the AppImage"
  exit 1
fi
if ! head -c 512 "dist/$app.zsync" | grep -aq "^URL: $app\$"; then
  echo "::error::.zsync file does not refer to $app"
  exit 1
fi

if [ ! -f AppDir/usr/plugins/platformthemes/libqxdgdesktopportal.so ]; then
  echo "::error::desktop portal theme plugin missing from the AppImage"
  exit 1
fi

# compatibility guard: nothing bundled may need a newer glibc than $glibc
max=$(find AppDir -type f -exec sh -c 'file -b "$1" | grep -q ELF && objdump -T "$1" 2>/dev/null' _ {} \; \
      | grep -o 'GLIBC_[0-9][0-9.]*' | sed 's/GLIBC_//' | sort -uV | tail -1)
echo "highest glibc symbol version used: $max"
if [ "$(printf '%s\n%s\n' "$max" "$glibc" | sort -V | tail -1)" != "$glibc" ]; then
  echo "::error::AppImage needs glibc $max, more than $glibc"
  exit 1
fi

# smoke test of the finished AppImage on an X11 display
if ! out=$(xvfb-run -a "dist/$app" --selftest 2>&1); then
  echo "::error::self-test failed: $(echo "$out" | tr '\n' ' ')"
  exit 1
fi
echo "$out"
