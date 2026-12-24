#!/usr/bin/env python3
"""Writes the text of a GitHub release: its section of CHANGELOG.md, then what
to download.

    python3 packaging/release_notes.py <version> <output file>
"""
import re
import sys

ver, out = sys.argv[1:3]
log = open("CHANGELOG.md", encoding="utf-8").read()
m = re.search(r"(?ms)^## \[" + re.escape(ver) + r"\][^\n]*\n(.*?)(?=^## |\Z)", log)
notes = m.group(1).strip() if m else "See CHANGELOG.md for details."
notes += (
    "\n\n---\n**Downloads**\n\n"
    f"- **Windows 10/11, installer:** `RcloneExplorer-{ver}-windows-x64-setup.exe`, installs for you only or for everyone on the PC, with a Start menu entry; updates keep your settings.\n"
    f"- **Windows 10/11, portable:** `RcloneExplorer-{ver}-windows-x64-portable.zip`, extract anywhere and run `Rclone Explorer.exe`.\n"
    f"- **Ubuntu 22.04+, Debian 12+, Mint 21+:** `RcloneExplorer-{ver}-x86_64.deb`, open it, or `sudo apt install ./RcloneExplorer-{ver}-x86_64.deb`.\n"
    f"- **Fedora, openSUSE:** `RcloneExplorer-{ver}-x86_64.rpm`, open it, or `sudo dnf install ./RcloneExplorer-{ver}-x86_64.rpm`.\n"
    f"- **Any Linux (x86_64):** `RcloneExplorer-{ver}-x86_64.AppImage`, make it executable (`chmod +x`) and run it.\n"
    f"- **Linux on ARM (new), such as Raspberry Pi:** the same three files ending in `aarch64`, for Ubuntu 24.04+, Debian 13+ and Fedora.\n"
    f"- **Mac (new), macOS 14.4 or later, Apple and Intel chips:** `RcloneExplorer-{ver}-macos-universal.dmg`, drag the app onto *Applications*. Apple has not checked it, so the first start is blocked: open *System Settings → Privacy & Security* and click *Open Anyway*. Or with Homebrew: `brew tap jackpison/rclone-explorer https://github.com/Jackpison/RcloneExplorer`, then `brew install --cask jackpison/rclone-explorer/rclone-explorer`.\n\n"
    "The Mac version, Linux on ARM and Homebrew are new. If something does not work, please [open an issue](https://github.com/Jackpison/RcloneExplorer/issues/new).\n\n"
    "SHA-256 checksums are in `SHA256SUMS.txt`."
)
open(out, "w", encoding="utf-8").write(notes)
