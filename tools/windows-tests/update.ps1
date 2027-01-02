# Installs the latest release, updates it with this build's setup the way the
# app's own "Update now" does, and checks the result: no old files left, the
# user's files untouched, and the app starts. With "everyone" the app is first
# installed for all users: that copy must be updated, with no second one.
param([ValidateSet("", "everyone", "refused")][string]$For = "")
if ($For -eq "refused") { & "$PSScriptRoot/refused.ps1"; return }
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/helpers.ps1"
$repo = "Jackpison/RcloneExplorer"
$tag = gh api "repos/$repo/releases/latest" --jq .tag_name
if ($LASTEXITCODE -ne 0 -or $tag -notmatch '^v\d+\.\d+\.\d+$') { throw "no latest release" }
$name = "RcloneExplorer-$($tag.Substring(1))-windows-x64-setup.exe"
New-Item -ItemType Directory old | Out-Null # shots\ is kept with the run
Invoke-WebRequest "https://github.com/$repo/releases/download/$tag/$name" -OutFile "old\$name"
Invoke-WebRequest "https://github.com/$repo/releases/download/$tag/SHA256SUMS.txt" -OutFile old\SUMS
$hash = (Get-FileHash "old\$name" -Algorithm SHA256).Hash.ToLower()
if (-not (Select-String -Path old\SUMS -SimpleMatch $hash)) { throw "setup checksum mismatch" }

function Setup($file, $what, $more = @()) {
  # the flags "Update now" uses
  $s = Start-Process $file -PassThru -ArgumentList (@("/SILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/CLOSEAPPLICATIONS", "/LOG=$PWD\shots\$what.log") + $more)
  if (-not $s.WaitForExit(180000)) { throw "$what setup did not finish" }
  # 1: it started itself again for everyone and waited (what came of it is checked below)
  $handedOver = $For -and $what -eq "new" -and $s.ExitCode -eq 1 -and (Test-Path "shots\$what.log.everyone.log")
  if ($handedOver) { Write-Host "the setup started again for everyone"; return }
  if ($s.ExitCode -ne 0) { Get-Content "shots\$what.log" -Tail 40; throw "$what setup failed ($($s.ExitCode))" }
}
function AppRuns($what) {
  for ($i = 0; $i -lt 20 -and -not (Get-Process "Rclone Explorer" -ErrorAction SilentlyContinue); $i++) { Start-Sleep -Seconds 1 }
  if (-not (Get-Process "Rclone Explorer" -ErrorAction SilentlyContinue)) { throw "$what : the app did not start by itself" }
  Start-Sleep -Seconds 12
  # a busy test machine can need longer until the window is there
  for ($i = 0; $i -lt 30 -and -not (Get-Process "Rclone Explorer" -ErrorAction SilentlyContinue).MainWindowTitle; $i++) { Start-Sleep -Seconds 1 }
  Write-Host "$what : window after $(12 + $i) s"
  $p = @(Get-Process "Rclone Explorer" -ErrorAction SilentlyContinue)
  $p | ForEach-Object { Write-Host "$what : running: $($_.Path)" }
  if ($p.Count -ne 1 -or $p[0].MainWindowTitle -notmatch 'Rclone Explorer') { Shot "$what-failed"; Write-Host ([W]::All()); throw "$what : the app is not running normally ($($p.Count), '$($p.MainWindowTitle)')" }
  Write-Host "$what : the app runs, window '$($p[0].MainWindowTitle)'"
  # This machine has Microsoft's runtime installed, which would hide a
  # DLL missing from our folder: all of it must come from the folder.
  $crt = @($p[0].Modules | Where-Object { $_.ModuleName -match '^(msvcp|vcruntime|concrt|vccorlib)\d+' })
  $crt | ForEach-Object { Write-Host "    runtime: $($_.FileName)" }
  $dir = Split-Path $p[0].Path
  if ($crt.Count -lt 2) { throw "$what : could not read the loaded DLLs" }
  $outside = @($crt | Where-Object { (Split-Path $_.FileName) -ne $dir })
  if ($outside) { throw "$what : loaded from outside the app folder: $($outside.FileName -join ', ')" }
}

function Copies {
  @(Get-ChildItem HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall, HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall -ErrorAction SilentlyContinue |
    Get-ItemProperty | Where-Object { $_.DisplayName -eq "Rclone Explorer" })
}
Setup "old\$name" "old" $(if ($For) { "/ALLUSERS" } else { "/CURRENTUSER" })
$app = (Copies)[0].InstallLocation.TrimEnd('\')
Write-Host "$tag installed in $app"
if ($For -and $app -ne "$env:ProgramFiles\Rclone Explorer") { throw "not installed for everyone" }
AppRuns "old"
$before = @(Get-ChildItem $app -File | ForEach-Object Name)
$data = "$env:LOCALAPPDATA\rclone-browser\rclone-browser"
New-Item -ItemType Directory -Force $data | Out-Null
Stop-Process -Name "Rclone Explorer" -Force; Start-Sleep -Seconds 2
Set-Content "$data\mirrors.json" '[{"sourceRemote":"x","sourcePath":"docs","targets":[{"remote":"","path":"C:/mirrortest"}],"mode":"keep"}]'
$mine = (Get-FileHash "$data\mirrors.json").Hash
Set-Content "$app\my-own-file.txt" "keep me"
Start-Process "$app\Rclone Explorer.exe"; Start-Sleep -Seconds 8 # updated while it is open

Setup (Get-ChildItem dist\*-setup.exe).FullName "new"
$copies = Copies
$copies | ForEach-Object { Write-Host "installed now: $($_.DisplayVersion) in $($_.InstallLocation)" }
if ($copies.Count -ne 1 -or $copies[0].InstallLocation.TrimEnd('\') -ne $app) { throw "the update did not replace the installed copy" }
if ($For -and (Test-Path "$env:LOCALAPPDATA\Programs\Rclone Explorer")) { throw "the update put a second copy in the user's own folder" }
$version = (Get-Content VERSION -TotalCount 1).Trim()
if ($copies[0].DisplayVersion -ne $version) { throw "still version $($copies[0].DisplayVersion), not $version" }
AppRuns "new"
if ((Get-Process "Rclone Explorer").Path -ne "$app\Rclone Explorer.exe") { throw "another copy was started" }
$after = @(Get-ChildItem $app -File | ForEach-Object Name)
Write-Host "Removed by the update: $(($before | Where-Object { $after -notcontains $_ }) -join ', ')"
Write-Host "Files at the top: $($before.Count) before, $($after.Count) after (with the test's own file and the uninstaller)"

# the installed folder is exactly the new release
Expand-Archive (Get-ChildItem dist\*-portable.zip).FullName -DestinationPath zip
$list = Get-Content "zip\Rclone Explorer\app-files.txt" | Where-Object { $_ -and $_ -ne "Rclone Explorer.ini" }
$missing = $list | Where-Object { -not (Test-Path (Join-Path $app $_)) }
if ($missing) { throw "missing after the update: $($missing -join ', ')" }
$extra = $after | Where-Object { $list -notcontains $_ -and $_ -notmatch '^unins\d+\.|^my-own-file\.txt$|^app-files\.txt$' }
if ($extra) { throw "left behind by the old version: $($extra -join ', ')" }
if ((Get-Content "$app\my-own-file.txt") -ne "keep me") { throw "the user's file is gone" }
if ((Get-FileHash "$data\mirrors.json").Hash -ne $mine) { throw "mirrors.json changed" }
Write-Host "UPGRADE OK: nothing missing, nothing left behind, the user's files are untouched."
Stop-Process -Name "Rclone Explorer" -Force -ErrorAction SilentlyContinue
