#!/usr/bin/env python3
"""Writes the files of the AUR package rclone-explorer-bin (Arch Linux and its
relatives) for one release: PKGBUILD, .SRCINFO and LICENSE.

    python3 packaging/aur/make_pkgbuild.py <version> <SHA256SUMS.txt> <folder>

It installs the files of the .deb. The release job puts the result into the
"aur-<version>" artifact; README.md in this folder says how to publish it.
"""
import os
import re
import sys

ver, sums_file, out = sys.argv[1:4]
if not re.fullmatch(r"\d+\.\d+\.\d+", ver):
    sys.exit("usage: make_pkgbuild.py <x.y.z> <SHA256SUMS.txt> <folder>")
with open(sums_file, encoding="utf-8") as f:
    sums = {name: sha for sha, name in re.findall(r"(?m)^([0-9a-f]{64})  (\S+)$", f.read())}

repo = "https://github.com/Jackpison/RcloneExplorer"
name = "rclone-explorer-bin"
desc = "Browse, transfer and sync files on all your cloud storage with rclone"
home = "https://jackpison.github.io/RcloneExplorer/"
archs = ["x86_64", "aarch64"]
sha = {a: sums[f"RcloneExplorer-{ver}-{a}.deb"] for a in archs}
depends = ["ca-certificates", "e2fsprogs", "fontconfig", "freetype2", "glibc", "libgcc", "libglvnd",
           "libgpg-error", "libstdc++", "libx11", "libxcb", "openssl", "zlib"]
depends_arm = ["libice", "libsm"]  # Ubuntu's ARM libraries want them too
optdepends = ["fuse3: use a cloud as a drive, open Cryptomator vaults",
              "xdg-desktop-portal: the file dialogs of your desktop",
              "xdg-utils: open files and links"]


def quoted(items):
    return " ".join(f"'{i}'" for i in items)


pkgbuild = f'''# Maintainer: Jackpison <Jackpison at users dot noreply dot github dot com>
# Written by packaging/aur/make_pkgbuild.py in {repo}

pkgname={name}
pkgver={ver}
pkgrel=1
pkgdesc='{desc}'
arch=({quoted(archs)})
url='{home}'
license=('MIT')
depends=({quoted(depends)})
depends_aarch64=({quoted(depends_arm)})
optdepends=({(chr(10) + "            ").join(f"'{o}'" for o in optdepends)})
provides=('rclone-explorer')
conflicts=('rclone-explorer')
options=('!strip' '!debug')
'''
for a in archs:
    pkgbuild += f'source_{a}=("{repo}/releases/download/v$pkgver/RcloneExplorer-$pkgver-{a}.deb")\n'
for a in archs:
    pkgbuild += f"sha256sums_{a}=('{sha[a]}')\n"
pkgbuild += '''
package() {
  bsdtar -xf data.tar.xz -C "$pkgdir"
  # Arch keeps licences in a place of its own
  install -d "$pkgdir/usr/share/licenses/$pkgname"
  mv "$pkgdir/usr/share/doc/rclone-explorer/copyright" "$pkgdir/usr/share/licenses/$pkgname/LICENSE"
  rmdir "$pkgdir/usr/share/doc/rclone-explorer" "$pkgdir/usr/share/doc"
}
'''

# the same as `makepkg --printsrcinfo` (compared in packaging/linux/test-aur.sh)
info = [f"pkgbase = {name}", f"\tpkgdesc = {desc}", f"\tpkgver = {ver}", "\tpkgrel = 1", f"\turl = {home}"]
info += [f"\tarch = {a}" for a in archs] + ["\tlicense = MIT"]
info += [f"\tdepends = {d}" for d in depends] + [f"\toptdepends = {o}" for o in optdepends]
info += ["\tprovides = rclone-explorer", "\tconflicts = rclone-explorer",
         "\toptions = !strip", "\toptions = !debug"]
for a in archs:
    info += [f"\tsource_{a} = {repo}/releases/download/v{ver}/RcloneExplorer-{ver}-{a}.deb"]
    info += [f"\tdepends_{a} = {d}" for d in depends_arm if a == "aarch64"]
    info += [f"\tsha256sums_{a} = {sha[a]}"]
info += ["", f"pkgname = {name}", ""]

# the AUR asks for these files (not the app, which is MIT) to be 0BSD
license_text = '''Copyright (C) 2026 Jackpison

Permission to use, copy, modify, and/or distribute this software for any
purpose with or without fee is hereby granted.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
'''
os.makedirs(out, exist_ok=True)
for file, text in [("PKGBUILD", pkgbuild), (".SRCINFO", "\n".join(info)), ("LICENSE", license_text)]:
    with open(os.path.join(out, file), "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
print("wrote PKGBUILD, .SRCINFO and LICENSE for", ver)
