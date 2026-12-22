# 1. Without WinFsp, a drive set to "mount again" is not mounted, the app keeps
#    running, and it says why.
# 2. With WinFsp, that drive (Z:) appears when the app starts, goes away when
#    the app quits, and comes back on the next start.
# 3. A new portable copy offers to bring over the saved tasks of the installed
#    copy.
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/helpers.ps1"
function WaitFor($what, $test, $seconds) {
  for ($i = 0; $i -lt $seconds; $i++) { if (& $test) { return $true }; Start-Sleep -Seconds 1 }
  return $false
}

$app = New-App
New-Item -ItemType Directory -Force C:\mounttest | Out-Null
Set-Content C:\mounttest\hello.txt "hello from the mount test"
Set-Content "$app\rclone\rclone.conf" "[localtest]`ntype = local`n"
$remembered = '[{\"cacheMode\":\"writes\",\"driveShared\":false,\"extra\":\"\",\"folder\":\"Z:\",\"readOnly\":false,\"remote\":\"localtest:C:/mounttest\",\"volumeName\":\"\"}]'
Set-Content "$app\Rclone Explorer.ini" "$noQuestions`n[Mounts]`nremembered=`"$remembered`"`n"
Get-Content "$app\Rclone Explorer.ini" | Write-Host

# 1. no WinFsp: nothing mounted, the app keeps running
$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
Start-Sleep -Seconds 15
Shot "1-no-winfsp"
if ($script:p.HasExited) { throw "1: the app closed by itself (exit code $($script:p.ExitCode))" }
if (Test-Path Z:\) { throw "1: Z: was mounted without WinFsp?" }
Write-Host "1. without WinFsp: no Z:, the app is running"
Stop-Process -Id $script:p.Id -Force
Start-Sleep -Seconds 2

# 2. with WinFsp: Z: comes, goes on quit, comes back
choco install winfsp -y --no-progress | Out-Null
if ($LASTEXITCODE -ne 0) { throw "WinFsp could not be installed" }
$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
$ok = WaitFor "Z:" { Test-Path Z:\hello.txt } 45
Shot "2-mounted"
if (-not $ok) { throw "2: Z: did not appear" }
Write-Host "2. with WinFsp: Z: appeared; Z:\hello.txt says '$(Get-Content Z:\hello.txt)'"
# quit with Ctrl+Q and answer "Stop and quit"
Front
[System.Windows.Forms.SendKeys]::SendWait("^q")
Start-Sleep -Seconds 1
Shot "2-quit-question"
Click "Stop and quit"
$gone = WaitFor "quit" { $script:p.HasExited -and -not (Test-Path Z:\) } 30
Shot "2-after-quit"
if (-not $gone) { throw "2: after quitting, Z: is still there or the app still runs" }
Write-Host "2. after quitting: the app has ended and Z: is gone"
$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
$ok = WaitFor "Z: again" { Test-Path Z:\hello.txt } 45
Shot "2-mounted-again"
if (-not $ok) { throw "2: Z: did not come back on the next start" }
Write-Host "2. next start: Z: came back by itself"
Stop-Process -Id $script:p.Id -Force
Get-Process rclone -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 3

# 3. a new portable copy offers to import the installed copy's tasks
$installed = "$env:LOCALAPPDATA\rclone-browser\rclone-browser"
New-Item -ItemType Directory -Force $installed | Out-Null
$new = New-App "new"
Copy-Item "$app\rclone\rclone.conf" "$new\rclone\rclone.conf"
# a real mirror (a fake tasks file would rightly be ignored)
Set-Content "$installed\mirrors.json" '[{"sourceRemote":"localtest","sourcePath":"docs","targets":[{"remote":"","path":"C:/mirrortest"}],"mode":"mirror"}]'
Set-Content "$new\Rclone Explorer.ini" "[Settings]`nrclone=rclone/rclone.exe`ncheckRcloneUpdates=false`ncheckAppUpdates=false`n"
$script:p = Start-Process "$new\Rclone Explorer.exe" -PassThru
Start-Sleep -Seconds 12
Shot "3-import-offer"
$root = [System.Windows.Automation.AutomationElement]::RootElement
$cond = New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::ProcessIdProperty, $script:p.Id)
$texts = $root.FindAll([System.Windows.Automation.TreeScope]::Descendants, $cond) | ForEach-Object { $_.Current.Name } | Where-Object { $_ } | Select-Object -Unique
Write-Host "3. texts on screen: $($texts -join ' | ')"
Stop-Process -Id $script:p.Id -Force
if (-not ($texts -match 'Bring over your saved tasks')) { throw "3: no import offer" }
Write-Host "3. the new portable copy offered to bring the saved tasks over"
