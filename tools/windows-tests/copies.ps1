# Two installed copies, as updates up to 6.0.1 left them: one for everyone and one
# in the user's own folder. An update takes the one for everyone, which then offers
# to remove the other; the settings stay, and a desktop shortcut opens what is left.
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/helpers.ps1"
. "$PSScriptRoot/latest.ps1"
function Install($what, $file, $more) {
  # not -Wait: that also waits for the app, which the setup opens
  $s = Start-Process $file -PassThru -ArgumentList (@("/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/LOG=$PWD\shots\$what.log") + $more)
  if (-not $s.WaitForExit(180000)) { throw "$file $more did not finish" }
  Write-Host "$what setup ended after $([int]((Get-Date) - $s.StartTime).TotalSeconds) s, exit code $($s.ExitCode)"
  if ($s.ExitCode -ne 0) { throw "$file $more failed ($($s.ExitCode))" }
  Start-Sleep -Seconds 3
  Stop-Process -Name "Rclone Explorer" -Force -ErrorAction SilentlyContinue
}
Install "everyone" "old\$name" @("/ALLUSERS")
Install "mine" "old\$name" @("/CURRENTUSER", "/TASKS=desktopicon")
Copies | ForEach-Object { Write-Host "installed: $($_.DisplayVersion) in $($_.InstallLocation)" }
if ((Copies).Count -ne 2) { Get-Content shots\mine.log | Select-Object -Last 90 | Write-Host; Get-ChildItem "$env:LOCALAPPDATA\Programs" | Write-Host; throw "there are not two copies to begin with" }
$app = "$env:ProgramFiles\Rclone Explorer"
$other = "$env:LOCALAPPDATA\Programs\Rclone Explorer"
$mine = "$([Environment]::GetFolderPath('Desktop'))\Rclone Explorer.lnk"
function Opens { if (Test-Path $mine) { (New-Object -ComObject WScript.Shell).CreateShortcut($mine).TargetPath } }
if ((Opens) -ne "$other\Rclone Explorer.exe") { throw "the other copy has no desktop shortcut" }

$data = "$env:LOCALAPPDATA\rclone-browser\rclone-browser"
New-Item -ItemType Directory -Force $data, "$env:APPDATA\rclone", "C:\clouds\Photos" | Out-Null
Set-Content "$data\mirrors.json" '[{"sourceRemote":"x","sourcePath":"docs","targets":[{"remote":"","path":"C:/mirrortest"}],"mode":"keep"}]'
$before = (Get-FileHash "$data\mirrors.json").Hash
Set-Content "$env:APPDATA\rclone\rclone.conf" "[Photos]`ntype = alias`nremote = C:/clouds/Photos"
# the settings both copies share point to the rclone of the other one
$reg = "HKCU:\Software\rclone-browser\rclone-browser\Settings"
New-Item -Force $reg | Out-Null
Set-ItemProperty $reg rclone ("$other\rclone\rclone.exe".Replace("\", "/"))
foreach ($n in "checkRcloneUpdates", "checkAppUpdates") { Set-ItemProperty $reg $n "false" }
Set-ItemProperty $reg importOffered "true"
# and the other copy is the one that starts at login
$run = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Run"
if (-not (Test-Path $run)) { New-Item $run | Out-Null }
Set-ItemProperty $run RcloneExplorer "`"$other\Rclone Explorer.exe`" --tray"
Set-ItemProperty $reg startAtLogin "true"
Set-ItemProperty $reg startAtLoginProgram ("$other\Rclone Explorer.exe".Replace("\", "/"))

# "Update now" in an older version, which does not say which copy it is
Start-Process (Get-ChildItem dist\*-setup.exe).FullName -ArgumentList "/SILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/CLOSEAPPLICATIONS", "/LOG=$PWD\shots\update.log"
for ($i = 0; $i -lt 90 -and -not (Get-Process "Rclone Explorer" -ErrorAction SilentlyContinue); $i++) { Start-Sleep -Seconds 1 }
$script:p = Get-Process "Rclone Explorer"
Copies | ForEach-Object { Write-Host "after the update: $($_.DisplayVersion) in $($_.InstallLocation)" }
if ($script:p.Path -ne "$app\Rclone Explorer.exe") { throw "the update opened $($script:p.Path)" }

# something of the other copy still runs: it must not be removed half
if (-not (Test-Path "$other\rclone\rclone.exe")) { throw "the other copy has no rclone" }
$busy = Start-Process "$other\rclone\rclone.exe" -ArgumentList "rcd", "--rc-no-auth", "--rc-addr", "localhost:5599" -PassThru -WindowStyle Hidden
for ($i = 0; $i -lt 60 -and -not ((Get-Texts) -contains "Remove it"); $i++) { Start-Sleep -Seconds 1 }
Shot "question"
Click "Remove it"
Start-Sleep -Seconds 2
Shot "still-running"
if (-not ((Get-Texts) -match "still running")) { throw "it did not notice that the other copy is in use" }
if (-not (Test-Path "$other\Rclone Explorer.exe")) { throw "removed although it was in use" }
Stop-Process -Id $busy.Id -Force; Start-Sleep -Seconds 1
Click "OK"
Start-Sleep -Seconds 1
Click "Remove it"
for ($i = 0; $i -lt 60 -and ((Copies).Count -ne 1 -or -not (Test-Path $mine)); $i++) { Start-Sleep -Seconds 1 }
Start-Sleep -Seconds 2
Shot "after"
Copies | ForEach-Object { Write-Host "installed now: $($_.DisplayVersion) in $($_.InstallLocation)" }
if ((Copies).Count -ne 1 -or (Copies)[0].InstallLocation.TrimEnd('\') -ne $app) { throw "not exactly this copy is left" }
if (Test-Path "$other\Rclone Explorer.exe") { throw "the other copy's program is still there" }
$target = Opens
Write-Host "the shortcut opens $target"
if ($target -ne "$app\Rclone Explorer.exe") { throw "the shortcut opens something else" }
if ((Get-FileHash "$data\mirrors.json").Hash -ne $before) { throw "mirrors.json changed" }
if ((Get-ItemProperty $reg).importOffered -ne "true") { throw "the settings are gone" }
if (-not (Test-Path "$env:APPDATA\rclone\rclone.conf")) { throw "rclone.conf is gone" }
if ($script:p.HasExited) { throw "the app is gone" }
$from = @(Get-Process rclone -ErrorAction SilentlyContinue | ForEach-Object Path)
Write-Host "rclone runs from: $($from -join ', '); setting: '$((Get-ItemProperty $reg).rclone)'"
if ("$((Get-ItemProperty $reg).rclone)" -like "*AppData*Programs*" -or ($from -like "$other*")) { throw "the removed copy's rclone is still used" }

$login = (Get-ItemProperty $run -ErrorAction SilentlyContinue).RcloneExplorer
Write-Host "starts at login: $login"
if ($login -notlike "*$app*") { throw "it no longer starts at login" }

# and it still lists the remote, with its own rclone
Stop-Process -Name "Rclone Explorer", rclone -Force -ErrorAction SilentlyContinue; Start-Sleep -Seconds 2
$script:p = Start-Process $mine -PassThru
Start-Sleep -Seconds 10
$script:p = Get-Process "Rclone Explorer"
Find "Photos" | Out-Null
Shot "started-again"
if ((Get-Texts) -contains "Remove it") { throw "it asks again" }
Stop-Process -Name "Rclone Explorer" -Force
Write-Host "COPIES OK: one copy left, the settings kept, the shortcut works."
