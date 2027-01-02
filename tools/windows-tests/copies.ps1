# Two installed copies, as updates up to 6.0.1 left them: the latest release for
# everyone and this build for the user. The app offers to remove the other one;
# the settings stay, and the desktop shortcut opens this copy.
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
Install "other" "old\$name" @("/ALLUSERS", "/TASKS=desktopicon")
Install "this" (Get-ChildItem dist\*-setup.exe).FullName @("/CURRENTUSER", "/NOLAUNCH")
Copies | ForEach-Object { Write-Host "installed: $($_.DisplayVersion) in $($_.InstallLocation)" }
if ((Copies).Count -ne 2) { Get-Content shots\this.log | Select-Object -Last 90 | Write-Host; Get-ChildItem "$env:LOCALAPPDATA\Programs" | Write-Host; throw "there are not two copies to begin with" }
$other = "$env:ProgramFiles\Rclone Explorer"
$app = "$env:LOCALAPPDATA\Programs\Rclone Explorer"
$theirs = "$env:PUBLIC\Desktop\Rclone Explorer.lnk"
$mine = "$([Environment]::GetFolderPath('Desktop'))\Rclone Explorer.lnk"
if (-not (Test-Path $theirs)) { throw "the other copy has no desktop shortcut" }

$data = "$env:LOCALAPPDATA\rclone-browser\rclone-browser"
New-Item -ItemType Directory -Force $data, "$env:APPDATA\rclone", "C:\clouds\Photos" | Out-Null
Set-Content "$data\mirrors.json" '[{"sourceRemote":"x","sourcePath":"docs","targets":[{"remote":"","path":"C:/mirrortest"}],"mode":"keep"}]'
$before = (Get-FileHash "$data\mirrors.json").Hash
Set-Content "$env:APPDATA\rclone\rclone.conf" "[Photos]`ntype = alias`nremote = C:/clouds/Photos"
# the settings both copies share point to the rclone of the other one
$reg = "HKCU:\Software\rclone-browser\rclone-browser\Settings"
New-Item -Force $reg | Out-Null
Set-ItemProperty $reg rclone "C:/Program Files/Rclone Explorer/rclone/rclone.exe"
foreach ($n in "checkRcloneUpdates", "checkAppUpdates") { Set-ItemProperty $reg $n "false" }
Set-ItemProperty $reg importOffered "true"

# something of the other copy still runs: it must not be removed half
if (-not (Test-Path "$other\rclone\rclone.exe")) { throw "the other copy has no rclone" }
$busy = Start-Process "$other\rclone\rclone.exe" -ArgumentList "rcd", "--rc-no-auth", "--rc-addr", "localhost:5599" -PassThru -WindowStyle Hidden
$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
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
if ((Test-Path $theirs) -or -not (Test-Path $mine)) { throw "the desktop shortcut was not replaced" }
$target = (New-Object -ComObject WScript.Shell).CreateShortcut($mine).TargetPath
Write-Host "the shortcut opens $target"
if ($target -ne "$app\Rclone Explorer.exe") { throw "the shortcut opens something else" }
if ((Get-FileHash "$data\mirrors.json").Hash -ne $before) { throw "mirrors.json changed" }
if ((Get-ItemProperty $reg).importOffered -ne "true") { throw "the settings are gone" }
if (-not (Test-Path "$env:APPDATA\rclone\rclone.conf")) { throw "rclone.conf is gone" }
if ($script:p.HasExited) { throw "the app is gone" }
$from = @(Get-Process rclone -ErrorAction SilentlyContinue | ForEach-Object Path)
Write-Host "rclone runs from: $($from -join ', '); setting: '$((Get-ItemProperty $reg).rclone)'"
if ("$((Get-ItemProperty $reg).rclone)" -like "*Program Files*" -or ($from -like "$other*")) { throw "the removed copy's rclone is still used" }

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
