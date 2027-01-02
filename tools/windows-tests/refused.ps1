# Windows' permission question not answered with Yes: the setup runs without
# administrator rights, so Windows asks, and the question is closed (or left
# until Windows gives up, which counts as No too). The installed copy must stay as it is, and the user must not be left with nothing:
# "Update now" brings the app back, and the setup opened by hand says why.
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/helpers.ps1"
[W]::SetProcessDPIAware() | Out-Null
$setup = (Get-ChildItem dist\*-setup.exe).FullName
$uac = Get-ItemProperty HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Policies\System
Write-Host "UAC on: $($uac.EnableLUA)"
if ($uac.EnableLUA -ne 1) { throw "this Windows never asks: the test would prove nothing" }
Set-ItemProperty $uac.PSPath ConsentPromptBehaviorUser 1 -Type DWord
$failed = @()

function Unprivileged($what, $options) {
  Set-Content "shots\$what.cmd" "`"$setup`" $options /LOG=`"$PWD\shots\$what.log`""
  runas /trustlevel:0x20000 "cmd /c `"$PWD\shots\$what.cmd`"" | Write-Host
}
function Wait-For($what, $seconds, [scriptblock]$test) {
  for ($i = 0; $i -lt $seconds * 2; $i++) {
    $r = & $test
    if ($r) { return $r }
    Start-Sleep -Milliseconds 500
  }
  Shot "failed"
  Write-Host "visible windows:"; Write-Host ([W]::All())
  Get-ChildItem shots\*.log | ForEach-Object { Write-Host "== $($_.Name)"; Get-Content $_ -Tail 25 | Write-Host }
  throw $what
}
function Close-Question {
  Wait-For "Windows did not ask for permission" 30 { Get-Process consent -ErrorAction SilentlyContinue } | Out-Null
  Start-Sleep -Seconds 3
  Stop-Process -Name consent -Force
}
# what the second setup answered: 2 is what it says after a No
function Refused($what) {
  $line = Get-Content "shots\$what.log" | Select-String "exit code" | Select-Object -Last 1
  Write-Host $line
  if ("$line" -notmatch "exit code 2\)") { throw "$what : this was not a No" }
}
function Part($what, [scriptblock]$do) {
  try { & $do; Write-Host "$what : OK" } catch { Write-Host "$what : FAILED: $_"; $script:failed += "$_" }
  Get-Process | Where-Object { $_.Name -like "*-setup*" -or $_.Name -eq "consent" -or $_.Name -eq "Rclone Explorer" } |
    Stop-Process -Force -ErrorAction SilentlyContinue
  Start-Sleep -Seconds 2
}
function Setups { Get-Process | Where-Object { $_.Name -like "*-setup*" } }
function Box { $h = [W]::FindWindow("#32770", "Setup"); if ($h -ne [IntPtr]::Zero) { $h } }
function Press($h, $keys) {
  [W]::SetForegroundWindow($h) | Out-Null
  Start-Sleep -Milliseconds 500
  [System.Windows.Forms.SendKeys]::SendWait($keys)
  Start-Sleep -Seconds 1
}
function Wizard {
  Get-Process | Where-Object { $_.MainWindowTitle -like "Setup - Rclone Explorer*" } | Select-Object -First 1 -ExpandProperty MainWindowHandle
}

# nothing installed yet, "Anyone who uses this computer": the wizard comes back
Part "wizard" {
Unprivileged "wizard" "/NOLAUNCH"
$h = Wait-For "no wizard" 30 { Wizard }
Press $h "{ENTER}" # Welcome
Press $h "{UP}"    # Anyone who uses this computer
Press $h "{ENTER}"
$box = Wait-For "refused in the wizard: no message" 180 { Box }
Shot "wizard-refused"
Press $box "{ENTER}"
Wait-For "refused in the wizard: it did not come back" 10 { Wizard } | Out-Null
Refused "wizard"
}

Start-Process $setup -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/ALLUSERS", "/NOLAUNCH" -Wait
$app = "$env:ProgramFiles\Rclone Explorer"
$before = (Get-Item "$app\unins000.dat").LastWriteTime
function Untouched($what) {
  if ((Get-Item "$app\unins000.dat").LastWriteTime -ne $before) { throw "$what : something was installed" }
  if (Test-Path "$env:LOCALAPPDATA\Programs\Rclone Explorer") { throw "$what : a second copy" }
}

# the setup opened by hand
Part "by hand" {
Unprivileged "by-hand" ""
Close-Question
$box = Wait-For "refused by hand: no message" 30 { Box }
Shot "by-hand-refused"
Press $box "{ENTER}"
Wait-For "refused by hand: the setup did not end" 20 { -not (Setups) } | Out-Null
Untouched "by hand"
Refused "by-hand"
}

# "Update now", which has closed the app
Part "update" {
Unprivileged "update" "/SILENT /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS"
Close-Question
Wait-For "refused update: the app did not come back" 40 { Get-Process "Rclone Explorer" -ErrorAction SilentlyContinue } | Out-Null
Start-Sleep -Seconds 8
$p = @(Get-Process "Rclone Explorer")
Write-Host "running: $($p.Path), window '$($p.MainWindowTitle)'"
Shot "update-refused"
Refused "update"
if ($p.Count -ne 1 -or $p[0].Path -ne "$app\Rclone Explorer.exe" -or -not $p[0].MainWindowTitle) { throw "refused update: the app is not running normally" }
Untouched "update"
}
if ($failed) { throw ($failed -join "; ") }
