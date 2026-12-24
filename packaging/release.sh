#!/bin/bash
# Everything a release needs besides publishing it, from the finished downloads
# in dist/ (run from the repository's top folder):
#   dist/SHA256SUMS.txt, dist/release-notes.md
#   flathub/ and aur/: for publishing there by hand
#   bucket/ and Casks/: what Scoop and Homebrew install
# The release job runs it for a tag. Every other build runs it as a rehearsal,
# so a missing file or a slip shows long before a release.
set -euo pipefail
ver=$(head -1 VERSION | tr -d '[:space:]')
commit=$(git rev-parse HEAD)
app=RcloneExplorer-$ver

# exactly these: the app, the website and the package managers look for them
files="$app-windows-x64-setup.exe $app-windows-x64-portable.zip $app-macos-universal.dmg"
for cpu in x86_64 aarch64; do
  files+=" $app-$cpu.AppImage $app-$cpu.AppImage.zsync $app-$cpu.deb $app-$cpu.rpm"
done
rm -f dist/SHA256SUMS.txt dist/release-notes.md
if ! diff <(tr ' ' '\n' <<<"$files" | sort) <(find dist -type f -printf '%P\n' | sort); then
  echo "::error::dist/ does not hold the files of a release (< missing, > too many)"; exit 1
fi
for f in $files; do
  case $f in *.zsync) least=50000 ;; *) least=20000000 ;; esac
  size=$(stat -c %s "dist/$f")
  [ "$size" -ge $least ] || { echo "::error::$f is only $size bytes"; exit 1; }
done
# shellcheck disable=SC2086
(cd dist && sha256sum $files > SHA256SUMS.txt && cat SHA256SUMS.txt)
sum() { grep "  $1\$" dist/SHA256SUMS.txt | cut -d' ' -f1; }

python3 packaging/release_notes.py "$ver" dist/release-notes.md
for f in $files; do # the notes name every download, ARM ones by their ending
  case $f in *.zsync|*aarch64*) continue ;; esac
  grep -qF "$f" dist/release-notes.md || { echo "::error::the release notes don't mention $f"; exit 1; }
done
python3 packaging/flatpak/flathub_manifest.py "$ver" "$commit" flathub
python3 packaging/aur/make_pkgbuild.py "$ver" dist/SHA256SUMS.txt aur
python3 packaging/scoop/make_manifest.py "$ver" "$(sum "$app-windows-x64-portable.zip")"
python3 packaging/homebrew/make_cask.py "$ver" "$(sum "$app-macos-universal.dmg")"
python3 packaging/winget/make_manifests.py "$ver" "$(sum "$app-windows-x64-setup.exe")" "$(mktemp -d)"
echo "ready: $ver"
