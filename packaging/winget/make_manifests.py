#!/usr/bin/env python3
"""Writes the three winget manifests for one release into <out-dir>.

    python3 packaging/winget/make_manifests.py <version> <sha256-of-windows-setup> <out-dir> [<release-date>]

<release-date> is YYYY-MM-DD and defaults to today (the day the release
workflow runs); pass it when writing the files again for an older release.

winget installs the Windows setup (Inno Setup, per user, no administrator
rights): it shows up in Apps & features, so `winget upgrade` and the app's own
updater agree on the installed version.

The result is the folder layout microsoft/winget-pkgs expects:
<out-dir>/manifests/j/Jackpison/RcloneExplorer/<version>/*.yaml
Test locally on Windows before submitting:
    winget settings --enable LocalManifestFiles
    winget install --manifest <that folder>
"""
import datetime
import os
import re
import sys

if len(sys.argv) not in (4, 5):
    sys.exit("usage: make_manifests.py <x.y.z> <sha256> <out-dir> [<YYYY-MM-DD>]")
ver, sha, out = sys.argv[1], sys.argv[2].upper(), sys.argv[3]
date = sys.argv[4] if len(sys.argv) == 5 else datetime.date.today().isoformat()
if (not re.fullmatch(r"\d+\.\d+\.\d+", ver) or not re.fullmatch(r"[0-9A-F]{64}", sha)
        or not re.fullmatch(r"\d{4}-\d{2}-\d{2}", date)):
    sys.exit("usage: make_manifests.py <x.y.z> <sha256> <out-dir> [<YYYY-MM-DD>]")
try:
    datetime.date.fromisoformat(date)  # rejects 2026-13-40
except ValueError:
    sys.exit(f"not a real date: {date}")

PKG = "Jackpison.RcloneExplorer"
REPO = "https://github.com/Jackpison/RcloneExplorer"
SCHEMA = "1.28.0"  # the version winget-pkgs recommends
HEAD = "# yaml-language-server: $schema=https://aka.ms/winget-manifest.{kind}.{v}.schema.json\n"

files = {
    f"{PKG}.yaml": HEAD.format(kind="version", v=SCHEMA) + f"""
PackageIdentifier: {PKG}
PackageVersion: {ver}
DefaultLocale: en-US
ManifestType: version
ManifestVersion: {SCHEMA}
""",
    f"{PKG}.installer.yaml": HEAD.format(kind="installer", v=SCHEMA) + f"""
PackageIdentifier: {PKG}
PackageVersion: {ver}
InstallerType: inno
InstallModes:
- interactive
- silent
- silentWithProgress
UpgradeBehavior: install
Platform:
- Windows.Desktop
MinimumOSVersion: 10.0.17763.0
ProductCode: '{{36FF6A8B-39E2-49C1-8A42-DE716F7CB67D}}_is1'
AppsAndFeaturesEntries:
- DisplayName: Rclone Explorer
  Publisher: Jackpison
  ProductCode: '{{36FF6A8B-39E2-49C1-8A42-DE716F7CB67D}}_is1'
ReleaseDate: {date}
Installers:
# the same setup for both, without starting the app afterwards: "winget
# install" is for you only,
# "winget install --scope machine" for everyone (an administrator prompt)
- Architecture: x64
  Scope: user
  InstallerUrl: {REPO}/releases/download/v{ver}/RcloneExplorer-{ver}-windows-x64-setup.exe
  InstallerSha256: {sha}
  InstallerSwitches:
    Custom: /CURRENTUSER /NOLAUNCH
- Architecture: x64
  Scope: machine
  ElevationRequirement: elevatesSelf
  InstallerUrl: {REPO}/releases/download/v{ver}/RcloneExplorer-{ver}-windows-x64-setup.exe
  InstallerSha256: {sha}
  InstallerSwitches:
    Custom: /ALLUSERS /NOLAUNCH
ManifestType: installer
ManifestVersion: {SCHEMA}
""",
    f"{PKG}.locale.en-US.yaml": HEAD.format(kind="defaultLocale", v=SCHEMA) + f"""
PackageIdentifier: {PKG}
PackageVersion: {ver}
PackageLocale: en-US
Publisher: Jackpison
PublisherUrl: https://github.com/Jackpison
PrivacyUrl: {REPO}/blob/main/README.md#privacy
PackageName: Rclone Explorer
PackageUrl: https://jackpison.github.io/RcloneExplorer/
License: MIT
LicenseUrl: {REPO}/blob/main/LICENSE
ShortDescription: rclone GUI for browsing, transferring and syncing cloud storage.
Description: |-
  Rclone Explorer, an improved fork of Rclone Browser, is a modern GUI for rclone. Browse, upload, download and sync
  files on Google Drive, OneDrive, Dropbox, pCloud, S3 and 70+ other services, with tabs, icon and details
  views, pausable transfers and saved tasks. rclone is bundled and kept up to date.
Moniker: rclone-explorer
Tags:
- rclone
- cloud-storage
- google-drive
- onedrive
- dropbox
- s3
- sync
- backup
ReleaseNotesUrl: {REPO}/releases/tag/v{ver}
ManifestType: defaultLocale
ManifestVersion: {SCHEMA}
""",
}

target = os.path.join(out, "manifests", "j", "Jackpison", "RcloneExplorer", ver)
os.makedirs(target, exist_ok=True)
for name, text in files.items():
    with open(os.path.join(target, name), "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
print("wrote", target)
