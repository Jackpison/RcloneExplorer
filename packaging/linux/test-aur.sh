#!/bin/bash
# Makes the AUR package from the .deb in the given folder, on Arch Linux (as
# root, in a throw-away container), then tests it like the other packages:
#   packaging/linux/test-aur.sh <folder with the .deb>
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
ver=$(head -1 "$here/../../VERSION" | tr -d '[:space:]')
pacman -Syu --noconfirm --needed base-devel namcap python >/tmp/pacman.log 2>&1 || { tail -20 /tmp/pacman.log; exit 1; }
useradd -m builder
work=/home/builder/pkg
mkdir -p $work
(cd "$1" && sha256sum *.deb) > /tmp/sums
# the ARM .deb is made elsewhere: any checksum will do for it here
grep -q aarch64 /tmp/sums || printf '%064d  RcloneExplorer-%s-aarch64.deb\n' 0 "$ver" >> /tmp/sums
python "$here/../aur/make_pkgbuild.py" "$ver" /tmp/sums $work
cp "$1/RcloneExplorer-$ver-x86_64.deb" $work/ # makepkg takes it instead of downloading
chown -R builder $work
cd $work
if ! runuser -u builder -- makepkg --printsrcinfo | diff - .SRCINFO; then
  echo "::error::.SRCINFO is not what makepkg makes of the PKGBUILD"; exit 1
fi
runuser -u builder -- makepkg --nodeps >/tmp/makepkg.log 2>&1 || { tail -30 /tmp/makepkg.log; exit 1; }
echo "-- namcap"; namcap PKGBUILD ./*.pkg.tar.zst | grep -v ' W: ' || true
# without what only building needs, so that a missing dependency shows
mkdir /tmp/made && cp ./*.pkg.tar.zst /tmp/made/
exec "$here/test-package.sh" /tmp/made
