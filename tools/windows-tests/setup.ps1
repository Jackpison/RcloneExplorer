# The installer, on a real Windows desktop: every page up to the Install button
# is photographed in light and in dark mode; "Anyone who uses this computer"
# starts it again with administrator rights; the uninstall question keeps the
# app's settings with "No" and deletes them with "Yes" (rclone's own config
# stays either way); and after a whole install the setup ends and its file can
# be deleted.
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/helpers.ps1"
[W]::SetProcessDPIAware() | Out-Null
$setup = (Get-ChildItem dist\*-setup.exe).FullName

function Find-Wizard {
  for ($i = 0; $i -lt 60; $i++) {
    $p = Get-Process | Where-Object { $_.MainWindowTitle -like "Setup - Rclone Explorer*" } | Select-Object -First 1
    if ($p) { return $p.MainWindowHandle }
    Start-Sleep -Milliseconds 500
  }
  throw "the setup window did not appear"
}
$key = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize"
New-Item -Force $key | Out-Null
foreach ($mode in @(@{ name = "light"; value = 1 }, @{ name = "dark"; value = 0 })) {
  # Setup reads the Windows app mode once, when it starts
  Set-ItemProperty $key AppsUseLightTheme $mode.value -Type DWord
  $p = Start-Process -FilePath $setup -ArgumentList "/NOLAUNCH" -PassThru
  $h = Find-Wizard
  # the last page's button is Install: not pressed
  $pages = "1-welcome", "2-install-for", "3-folder", "4-tasks"
  for ($i = 0; $i -lt $pages.Count; $i++) {
    Shot "$($mode.name)-$($pages[$i])" $h
    if ($i -lt $pages.Count - 1) {
      [W]::SetForegroundWindow($h) | Out-Null
      [System.Windows.Forms.SendKeys]::SendWait("{ENTER}")   # Next
      Start-Sleep -Seconds 1
    }
  }
  # stop before installing anything
  Get-Process | Where-Object { $_.MainWindowTitle -like "*Rclone Explorer*" -or $_.Name -like "*setup*" -or $_.Name -like "*.tmp" } |
    Stop-Process -Force -ErrorAction SilentlyContinue
  Start-Sleep -Seconds 2
}
Set-ItemProperty $key AppsUseLightTheme 1 -Type DWord

# "Anyone who uses this computer": Next must start the setup again
# with administrator rights (here without a prompt: the runner is an
# administrator) and close this one; nothing is installed.
$p = Start-Process -FilePath $setup -ArgumentList "/NOLAUNCH","/LOG=$PWD\shots\anyone.log" -PassThru
$h = Find-Wizard
[W]::SetForegroundWindow($h) | Out-Null
[System.Windows.Forms.SendKeys]::SendWait("{ENTER}")          # Welcome → Install for
Start-Sleep -Seconds 1
[W]::SetForegroundWindow($h) | Out-Null
[System.Windows.Forms.SendKeys]::SendWait("{UP}")             # Anyone who uses this computer
Start-Sleep -Milliseconds 500
Shot "anyone-1-chosen" $h
[System.Windows.Forms.SendKeys]::SendWait("{ENTER}")          # Next
$again = $null
for ($i = 0; $i -lt 30 -and -not $again; $i++) {
  Start-Sleep -Milliseconds 500
  $again = Get-CimInstance Win32_Process | Where-Object { $_.CommandLine -like "*/SCOPECHOSEN*" } | Select-Object -First 1
}
Shot "anyone-2-after-next"
Write-Host "visible windows:"; Write-Host ([W]::All())
Get-CimInstance Win32_Process | Where-Object { $_.Name -like "*setup*" -or $_.Name -like "*.tmp" } | Format-Table ProcessId, Name, CommandLine -AutoSize | Out-String -Width 400 | Write-Host
Get-Process | Where-Object { $_.MainWindowTitle -like "*Rclone Explorer*" -or $_.Name -like "*setup*" -or $_.Name -like "*.tmp" } |
  Stop-Process -Force -ErrorAction SilentlyContinue
Start-Sleep -Seconds 2
Get-Content shots\anyone.log -ErrorAction SilentlyContinue | Select-String "for everyone" | Write-Host
if (-not $again) { throw "Anyone who uses this computer: the setup did not start again for everyone" }
Write-Host "Anyone who uses this computer: started again as $($again.CommandLine)"

# Uninstall question, once with No (the default) and once with Yes
# the uninstaller's message boxes are titled "Uninstall" or
# "Rclone Explorer Uninstall" depending on the Inno version
function Find-Box($title) {
  for ($i = 0; $i -lt 60; $i++) {
    foreach ($t in @($title, "Uninstall", "Rclone Explorer Uninstall")) {
      $h = [W]::FindWindow("#32770", $t)
      if ($h -ne [IntPtr]::Zero) { return $h }
    }
    Start-Sleep -Milliseconds 500
  }
  Shot "failed-screen"
  Write-Host "visible windows:"; Write-Host ([W]::All())
  Get-Process | Where-Object { $_.Name -like "unins*" -or $_.Name -like "_iu*" -or $_.Name -like "*.tmp" -or $_.Name -like "*setup*" } | Format-Table Name, Id, MainWindowTitle | Out-String | Write-Host
  throw "no message box '$title'"
}
function Press($h, $keys) {
  [W]::SetForegroundWindow($h) | Out-Null
  Start-Sleep -Milliseconds 500
  [System.Windows.Forms.SendKeys]::SendWait($keys)
}
$app = "$env:LOCALAPPDATA\Programs\Rclone Explorer"
$data = "$env:LOCALAPPDATA\rclone-browser\rclone-browser"
$reg = "HKCU:\Software\rclone-browser\rclone-browser"
$conf = "$env:APPDATA\rclone\rclone.conf"
# "two": also installed for everyone, so the settings are still used: no question
foreach ($answer in @(@{ name = "no"; keys = "{ENTER}"; kept = $true }, @{ name = "yes"; keys = "y"; kept = $false },
                      @{ name = "two"; keys = "y"; kept = $true })) {
  if ($answer.name -eq "two") {
    Start-Process -FilePath $setup -ArgumentList "/VERYSILENT","/SUPPRESSMSGBOXES","/ALLUSERS","/NOLAUNCH" -Wait
  }
  $p = Start-Process -FilePath $setup -ArgumentList "/VERYSILENT","/SUPPRESSMSGBOXES","/CURRENTUSER","/NOLAUNCH","/LOG=$PWD\shots\install-$($answer.name).log" -PassThru -Wait
  Write-Host "install exit code $($p.ExitCode); in the folder: $((Get-ChildItem $app -Name) -join ', ')"
  if (-not (Test-Path "$app\unins000.exe")) { throw "no uninstaller after the silent install" }
  New-Item -ItemType Directory -Force $data, (Split-Path $conf) | Out-Null
  Set-Content "$data\tasks.bin" "test"
  Set-Content $conf "[test]"
  New-Item -Force $reg | Out-Null
  Set-ItemProperty $reg test 1
  Start-Process -FilePath "$app\unins000.exe" -ArgumentList "/LOG=$PWD\shots\uninstall-$($answer.name).log"
  Press (Find-Box "Rclone Explorer Uninstall") "y"   # "Are you sure ...?" Yes (No is the default)
  Start-Sleep -Seconds 4
  $h = Find-Box "Rclone Explorer Uninstall"
  Shot "uninstall-question-$($answer.name)" $h
  Press $h $answer.keys  # "two": this is already "... was removed", where y does nothing
  Start-Sleep -Seconds 2
  $done = Find-Box "Rclone Explorer Uninstall"              # "... was removed"
  Press $done "{ENTER}"
  Start-Sleep -Seconds 3
  $kept = (Test-Path "$data\tasks.bin") -and (Test-Path $reg)
  Write-Host "answer $($answer.name): settings kept = $kept, rclone.conf kept = $(Test-Path $conf), app removed = $(-not (Test-Path "$app\Rclone Explorer.exe"))"
  if ($kept -ne $answer.kept) { throw "answer $($answer.name): the settings were not handled as asked" }
  if (-not (Test-Path $conf)) { throw "rclone.conf was deleted" }
  if (Test-Path "$app\Rclone Explorer.exe") { throw "the app was not removed" }
}
Start-Process -FilePath "$env:ProgramFiles\Rclone Explorer\unins000.exe" -ArgumentList "/VERYSILENT","/SUPPRESSMSGBOXES" -Wait

# A whole install through the wizard, the way a person does it: does
# Setup end afterwards, and can its file be deleted? Each case runs
# its own copy of the setup file.
function Setup-Left($file) {
  @(Get-CimInstance Win32_Process | Where-Object {
    $_.ExecutablePath -eq $file -or $_.Name -like "*.tmp" -or $_.CommandLine -like "*$file*" })
}
function Can-Delete($file) {
  try { $s = [System.IO.File]::Open($file, 'Open', 'ReadWrite', 'None'); $s.Close(); return $true }
  catch { return $false }
}
$problems = @()
foreach ($case in @(@{ name = "me"; up = $false; args = @("/NOLAUNCH") },
                    @{ name = "me-launch"; up = $false; args = @() },
                    @{ name = "anyone"; up = $true; args = @("/NOLAUNCH") })) {
  $dir = "$env:TEMP\setup-$($case.name)"
  New-Item -ItemType Directory -Force $dir | Out-Null
  $copy = "$dir\setup.exe"
  Copy-Item $setup $copy
  Remove-Item -Recurse -Force "$env:LOCALAPPDATA\Programs\Rclone Explorer", "$env:ProgramFiles\Rclone Explorer" -ErrorAction SilentlyContinue
  $p = Start-Process -FilePath $copy -ArgumentList ($case.args + "/LOG=$PWD\shots\full-$($case.name).log") -PassThru
  $h = Find-Wizard
  Press $h "{ENTER}"                     # Welcome → Install for
  Start-Sleep -Seconds 1
  if ($case.up) { Press $h "{UP}"; Start-Sleep -Milliseconds 400 }
  Press $h "{ENTER}"                     # Next
  # then Enter through the remaining pages (the "anyone" case goes on
  # in the new setup's own wizard) until the install folder appears,
  # which means the files are being copied: no key then, as Enter
  # would hit Cancel. When the uninstaller's data is written, the
  # copy is done and the Finish page is up.
  $app = if ($case.up) { "$env:ProgramFiles\Rclone Explorer" } else { "$env:LOCALAPPDATA\Programs\Rclone Explorer" }
  $done = $false
  for ($t = 0; $t -lt 15 -and -not (Test-Path $app); $t++) {
    $w = Get-Process | Where-Object { $_.MainWindowTitle -like "Setup - Rclone Explorer*" } | Sort-Object StartTime -Descending | Select-Object -First 1
    if ($w) { Press $w.MainWindowHandle "{ENTER}" }
    for ($k = 0; $k -lt 6 -and -not (Test-Path $app); $k++) { Start-Sleep -Milliseconds 500 }
  }
  for ($t = 0; $t -lt 120 -and -not (Test-Path "$app\unins000.dat"); $t++) { Start-Sleep -Seconds 1 }
  if (Test-Path "$app\unins000.dat") {
    Start-Sleep -Seconds 5
    $w = Get-Process | Where-Object { $_.MainWindowTitle -like "Setup - Rclone Explorer*" } | Sort-Object StartTime -Descending | Select-Object -First 1
    if ($w) { Shot "full-$($case.name)-finish" $w.MainWindowHandle; Press $w.MainWindowHandle "{ENTER}"; $done = $true }
  }
  if (-not $done) { Write-Host "case $($case.name): never reached the Finish page" }
  Start-Sleep -Seconds 10
  $left = Setup-Left $copy
  $del = Can-Delete $copy
  Write-Host "case $($case.name): setup processes left = $($left.Count), setup file can be deleted = $del"
  $left | Format-Table ProcessId, Name, CommandLine -AutoSize | Out-String -Width 400 | Write-Host
  Write-Host "visible windows:"; Write-Host ([W]::All())
  if ($left.Count -gt 0 -or -not $del) { $problems += $case.name }
  # tidy up for the next case
  Get-Process | Where-Object { $_.Name -like "Rclone Explorer*" -or $_.Name -like "rclone*" } | Stop-Process -Force -ErrorAction SilentlyContinue
  $left | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
  foreach ($u in @("$env:LOCALAPPDATA\Programs\Rclone Explorer\unins000.exe", "$env:ProgramFiles\Rclone Explorer\unins000.exe")) {
    if (Test-Path $u) { Start-Process -FilePath $u -ArgumentList "/VERYSILENT","/SUPPRESSMSGBOXES" -Wait }
  }
  Start-Sleep -Seconds 3
  Remove-Item -Recurse -Force "$env:LOCALAPPDATA\Programs\Rclone Explorer", "$env:ProgramFiles\Rclone Explorer" -ErrorAction SilentlyContinue
}
Get-ChildItem shots | Format-Table Name, Length
if ($problems.Count -gt 0) { throw "Setup did not end after installing: $($problems -join ', ')" }
