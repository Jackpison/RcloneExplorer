#!/usr/bin/env python3
"""Writes the three winget manifests for one release into <out-dir>.

    python3 packaging/winget/make_manifests.py <version> <sha256-of-windows-setup> <out-dir>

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

ver, sha, out = sys.argv[1], sys.argv[2].upper(), sys.argv[3]
if not re.fullmatch(r"\d+\.\d+\.\d+", ver) or not re.fullmatch(r"[0-9A-F]{64}", sha):
    sys.exit("usage: make_manifests.py <x.y.z> <sha256> <out-dir>")

PKG = "Jackpison.RcloneExplorer"
REPO = "https://github.com/Jackpison/RcloneExplorer"
SCHEMA = "1.9.0"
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
ProductCode: '{{36FF6A8B-39E2-49C1-8A42-DE716F7CB67D}}_is1'
AppsAndFeaturesEntries:
- DisplayName: Rclone Explorer
  Publisher: Jackpison
  ProductCode: '{{36FF6A8B-39E2-49C1-8A42-DE716F7CB67D}}_is1'
ReleaseDate: {datetime.date.today().isoformat()}
Installers:
# the same setup for both: "winget install" is for you only,
# "winget install --scope machine" for everyone (an administrator prompt)
- Architecture: x64
  Scope: user
  InstallerUrl: {REPO}/releases/download/v{ver}/RcloneExplorer-{ver}-windows-x64-setup.exe
  InstallerSha256: {sha}
  InstallerSwitches:
    Custom: /CURRENTUSER
- Architecture: x64
  Scope: machine
  ElevationRequirement: elevatesSelf
  InstallerUrl: {REPO}/releases/download/v{ver}/RcloneExplorer-{ver}-windows-x64-setup.exe
  InstallerSha256: {sha}
  InstallerSwitches:
    Custom: /ALLUSERS
ManifestType: installer
ManifestVersion: {SCHEMA}
""",
    f"{PKG}.locale.en-US.yaml": HEAD.format(kind="defaultLocale", v=SCHEMA) + f"""
PackageIdentifier: {PKG}
PackageVersion: {ver}
PackageLocale: en-US
Publisher: Jackpison
PublisherUrl: https://github.com/Jackpison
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
