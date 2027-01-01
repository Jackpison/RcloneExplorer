#!/usr/bin/env python3
"""Writes the Chocolatey package (rclone-explorer) for one release.

    python3 packaging/chocolatey/make_package.py <version> <sha256-of-windows-setup> <out-dir>

<out-dir> then holds rclone-explorer.nuspec and tools/chocolateyinstall.ps1;
"choco pack" in it, on Windows, makes the .nupkg. The package holds no program:
it downloads the release's setup and checks it. tools/windows-tests/
chocolatey.ps1 makes and tests it.

There is no uninstall script on purpose: Chocolatey runs the program's own
uninstaller by itself.
"""
import os
import re
import sys

if len(sys.argv) != 4:
    sys.exit("usage: make_package.py <x.y.z> <sha256> <out-dir>")
ver, sha, out = sys.argv[1], sys.argv[2].lower(), sys.argv[3]
if not re.fullmatch(r"\d+\.\d+\.\d+", ver) or not re.fullmatch(r"[0-9a-f]{64}", sha):
    sys.exit("usage: make_package.py <x.y.z> <sha256> <out-dir>")

REPO = "https://github.com/Jackpison/RcloneExplorer"
SITE = "https://jackpison.github.io/RcloneExplorer/"

# iconUrl: Chocolatey refuses links to raw.githubusercontent.com
nuspec = f"""<?xml version="1.0" encoding="utf-8"?>
<package xmlns="http://schemas.microsoft.com/packaging/2015/06/nuspec.xsd">
  <metadata>
    <id>rclone-explorer</id>
    <version>{ver}</version>
    <packageSourceUrl>{REPO}/tree/dev/packaging/chocolatey</packageSourceUrl>
    <owners>Jackpison</owners>
    <title>Rclone Explorer</title>
    <authors>Jackpison</authors>
    <projectUrl>{SITE}</projectUrl>
    <iconUrl>https://cdn.jsdelivr.net/gh/Jackpison/RcloneExplorer@v{ver}/src/icon.png</iconUrl>
    <copyright>2026 Jackpison, 2019-2020 kapitainsky, 2017 Martins Mozeiko</copyright>
    <licenseUrl>{REPO}/blob/main/LICENSE</licenseUrl>
    <requireLicenseAcceptance>false</requireLicenseAcceptance>
    <projectSourceUrl>{REPO}</projectSourceUrl>
    <docsUrl>{REPO}#readme</docsUrl>
    <bugTrackerUrl>{REPO}/issues</bugTrackerUrl>
    <tags>rclone rclone-gui cloud cloud-storage google-drive onedrive dropbox s3 sync mount encryption foss</tags>
    <summary>Browse, transfer, sync and mount your cloud storage with rclone.</summary>
    <description>Rclone Explorer is a free and open-source desktop app for [rclone](https://rclone.org). It is an improved fork of Rclone Browser.

## Features

- Browse Google Drive, OneDrive, Dropbox, pCloud, S3 and 70+ other services in tabs
- Upload, download and copy between clouds, with pause, retry and saved tasks
- Mirror folders one way or both ways, also on a schedule
- Open a cloud as a drive letter
- Encrypt files with rclone or in Cryptomator vaults

## Notes

- 64-bit Windows 10 (1809) or newer.
- rclone is included.
- The app is installed for everyone on the computer.
- Opening a cloud as a drive letter also needs [WinFsp](https://winfsp.dev): `choco install winfsp`
- Your remotes and settings are kept when you uninstall the package.
</description>
    <releaseNotes>{REPO}/releases/tag/v{ver}</releaseNotes>
  </metadata>
  <files>
    <file src="tools\\**" target="tools" />
  </files>
</package>
"""

# /ALLUSERS: Chocolatey runs as administrator, and "for me" would then mean the
# administrator's account. /NOLAUNCH: don't open the app at the end.
install = f"""$ErrorActionPreference = 'Stop'

$packageArgs = @{{
  packageName    = $env:ChocolateyPackageName
  fileType       = 'exe'
  url64bit       = '{REPO}/releases/download/v{ver}/RcloneExplorer-{ver}-windows-x64-setup.exe'
  checksum64     = '{sha}'
  checksumType64 = 'sha256'
  softwareName   = 'Rclone Explorer*'
  silentArgs     = '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP- /ALLUSERS /NOLAUNCH'
  validExitCodes = @(0)
}}

Install-ChocolateyPackage @packageArgs
"""

os.makedirs(os.path.join(out, "tools"), exist_ok=True)
for name, text in (("rclone-explorer.nuspec", nuspec), ("tools/chocolateyinstall.ps1", install)):
    with open(os.path.join(out, name), "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
print("wrote", out)
