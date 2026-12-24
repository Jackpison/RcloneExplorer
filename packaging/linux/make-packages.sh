#!/bin/bash
# Makes the .deb and .rpm from the finished AppImage in dist/, so all three
# hold the same Qt, libraries and rclone. Run from the repository's top folder.
#   needs: dpkg-deb, rpmbuild, objdump
#
# Everything is in /usr/lib/rclone-explorer; /usr/bin/rclone-explorer points
# there. The system's own rclone is neither used nor touched.
set -euo pipefail
umask 022
ver=$(head -1 VERSION | tr -d '[:space:]')
top=$PWD
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
url="https://jackpison.github.io/RcloneExplorer/"
summary="Browse, transfer and sync files on all your cloud storage with rclone"
home=usr/lib/rclone-explorer
cpu=$(uname -m)
case $cpu in # the oldest system it runs on, see make-appimage.sh
  x86_64) deb_cpu=amd64 glibc=2.35 ;;
  aarch64) deb_cpu=arm64 glibc=2.39 ;;
  *) echo "::error::no packages for $cpu"; exit 1 ;;
esac

# ---- the files
(cd "$work" && "$top/dist/RcloneExplorer-$ver-$cpu.AppImage" --appimage-extract >/dev/null)
app="$work/squashfs-root/usr"
root="$work/root"
mkdir -p "$root/$home/share" "$root/usr/bin"
cp -r "$app"/{bin,lib,plugins,translations} "$root/$home/"
cp -r "$app/share/rclone-browser" "$app/share/doc" "$root/$home/share/" # doc: the libraries' licences
ln -s ../lib/rclone-explorer/bin/rclone-explorer "$root/usr/bin/rclone-explorer"
install -D -m 644 -t "$root/usr/share/applications" packaging/linux/rclone-explorer.desktop
install -D -m 644 -t "$root/usr/share/icons/hicolor/256x256/apps" packaging/linux/rclone-explorer.png
install -D -m 644 -t "$root/usr/share/metainfo" "$app"/share/metainfo/*.xml
install -D -m 644 LICENSE "$root/usr/share/doc/rclone-explorer/copyright"
chmod -R u=rwX,go=rX "$root"

# ---- what the system has to provide: every library that is not in the package
unknown=
needed=$(find "$root/$home" -type f -exec sh -c 'objdump -p "$1" 2>/dev/null' _ {} \; |
         awk '/NEEDED/ {print $2}' | sort -u)
deb="libc6 (>= $glibc), libssl3 | libssl3t64, ca-certificates"
rpm="libc.so.6(GLIBC_$glibc)(64bit)"$'\nlibssl.so.3()(64bit)\nca-certificates'
for lib in $needed; do
  [ -e "$root/$home/lib/$lib" ] && continue
  case $lib in
    ld-linux-x86-64.so.2|ld-linux-aarch64.so.1|libc.so.6|libm.so.6|libdl.so.2|libpthread.so.0|libresolv.so.2|librt.so.1) continue ;;
    libEGL.so.1) p=libegl1 ;;
    libGL.so.1) p=libgl1 ;;
    libGLX.so.0) p=libglx0 ;;
    libOpenGL.so.0) p=libopengl0 ;;
    libICE.so.6) p=libice6 ;;
    libSM.so.6) p=libsm6 ;;
    libX11.so.6) p=libx11-6 ;;
    libX11-xcb.so.1) p=libx11-xcb1 ;;
    libxcb.so.1) p=libxcb1 ;;
    libcom_err.so.2) p=libcom-err2 ;;
    libfontconfig.so.1) p=libfontconfig1 ;;
    libfreetype.so.6) p=libfreetype6 ;;
    libgcc_s.so.1) p=libgcc-s1 ;;
    libgpg-error.so.0) p=libgpg-error0 ;;
    libstdc++.so.6) p=libstdc++6 ;;
    libz.so.1) p=zlib1g ;;
    *) unknown+=" $lib"; continue ;;
  esac
  deb+=", $p"
  rpm+=$'\n'"$lib()(64bit)"
done
if [ -n "$unknown" ]; then
  echo "::error::needed, and make-packages.sh does not know the package:$unknown"; exit 1
fi
about="Rclone Explorer is a modern app for rclone. Browse, upload, download, sync and
mirror files on Google Drive, OneDrive, Dropbox, pCloud, S3 and 70+ other
services, or use them as drives. The rclone program is included."

mkdir -p dist
# ---- .deb (xz: older Debian versions can't read zstd)
cp -r "$root" "$work/deb"
mkdir "$work/deb/DEBIAN"
cat > "$work/deb/DEBIAN/control" <<END
Package: rclone-explorer
Version: $ver
Architecture: $deb_cpu
Maintainer: Jackpison <Jackpison@users.noreply.github.com>
Installed-Size: $(du -sk "$root" | cut -f1)
Depends: $deb
Recommends: fuse3 | fuse, xdg-utils, xdg-desktop-portal
Section: net
Priority: optional
Homepage: $url
Description: $summary
$(sed 's/^/ /' <<<"$about")
END
dpkg-deb --root-owner-group -Zxz --build "$work/deb" "dist/RcloneExplorer-$ver-$cpu.deb" &
making_deb=$! # both take a minute

# ---- .rpm (libraries are named by their files: Fedora and openSUSE call the packages differently)
cat > "$work/app.spec" <<END
%global debug_package %{nil}
%global _build_id_links none
%global __os_install_post %{nil}
%global _binary_payload w19.zstdio
Name: rclone-explorer
Version: $ver
Release: 1
Summary: $summary
License: MIT
URL: $url
AutoReqProv: no
$(sed 's/^/Requires: /' <<<"$rpm")
Recommends: fuse3
Recommends: xdg-utils
Recommends: xdg-desktop-portal
%description
$about
%install
cp -a "$root/." "%{buildroot}/"
%files
%defattr(-,root,root,-)
/$home
/usr/bin/rclone-explorer
/usr/share/applications/rclone-explorer.desktop
/usr/share/icons/hicolor/256x256/apps/rclone-explorer.png
/usr/share/metainfo/io.github.jackpison.RcloneExplorer.metainfo.xml
/usr/share/doc/rclone-explorer
END
rpmbuild -bb --quiet --target "$cpu" --define "_topdir $work/rpm" "$work/app.spec"
mv "$work/rpm/RPMS/$cpu/"*.rpm "dist/RcloneExplorer-$ver-$cpu.rpm"
wait $making_deb
ls -l dist/*.deb dist/*.rpm
