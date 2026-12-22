# Runs the manifest's install script (pre_install) on a made-up Scoop layout:
# mirrors of the previous version are carried over into the new folder, missing
# files are created empty.
$ErrorActionPreference = "Stop"
$ver = (Get-Content VERSION -First 1).Trim()
python packaging/scoop/make_manifest.py $ver 0000000000000000000000000000000000000000000000000000000000000000 | Out-Null
$script = (Get-Content bucket\rclone-explorer.json -Raw | ConvertFrom-Json).pre_install
git checkout -- bucket/rclone-explorer.json
$apps = "$env:RUNNER_TEMP\scoop\apps\rclone-explorer"
New-Item -ItemType Directory -Force "$apps\5.4.2", "$apps\$ver", "$env:RUNNER_TEMP\scoop\persist\rclone-explorer" | Out-Null
Set-Content "$apps\5.4.2\mirrors.json" '[{"kept":true}]'
$dir = "$apps\$ver"; $persist_dir = "$env:RUNNER_TEMP\scoop\persist\rclone-explorer"
Invoke-Expression $script
if ((Get-Content "$dir\mirrors.json" -Raw) -notmatch 'kept') { throw "Scoop: mirrors.json was not carried over" }
if (-not (Test-Path "$dir\tasks.bin" -PathType Leaf)) { throw "Scoop: tasks.bin was not created" }
if (-not (Test-Path "$dir\mirror_history.json" -PathType Leaf)) { throw "Scoop: mirror_history.json was not created" }
Write-Host "Scoop install script: ok"
