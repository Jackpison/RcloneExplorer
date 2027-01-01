# Opens the portable build and walks through Home, Transfers, Mirror, Saved
# tasks, a remote tab, Settings, closing to the tray and starting again. After
# every step the app's visible windows are counted, so a stray window (a widget
# shown without a parent) fails the test.
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/helpers.ps1"

$app = New-App
foreach ($d in "Photos", "Docs", "Music") {
  New-Item -ItemType Directory -Force "C:\clouds\$d\Folder A" | Out-Null
  Set-Content "C:\clouds\$d\hello.txt" "hello from $d"
}
Add-Content "$app\Rclone Explorer.ini" "closeToTray=true`nalwaysShowInTray=true`nremoteView=details`nunfoldFolders=true"
Set-Content "C:\clouds\Docs\Folder A\inside.txt" "inside"
Set-Content "C:\clouds\Docs\Folder A\zz not this.txt" "no"; Set-Content "C:\clouds\Docs\a not this.txt" "no"

# a mirror both ways: a folder on this PC and one on the "cloud" Music
New-Item -ItemType Directory -Force "C:\twoway", "C:\clouds\Music\Work" | Out-Null
1..8 | ForEach-Object { Set-Content "C:\twoway\pc$_.txt" "pc $_" }
Set-Content "C:\clouds\Music\Work\cloud1.txt" "cloud 1"
Set-Content "$app\mirrors.json" '[{"id":"{6f1d2f0e-6c0b-4d55-9f6e-0a1b2c3d4e5f}","sourceRemote":"","sourcePath":"C:/twoway","targets":[],"bothWaysWith":[{"remote":"Music","path":"Work"}],"exclude":[],"mode":"trash","exportGoogleDocs":false}]'

$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
Start-Sleep -Seconds 12
Check "01-start-home" 1
Front; Click "Transfers"; Check "02-transfers" 1
Click "Mirror"; Check "03-mirror" 1
# ---- two-way sync, with real clicks and real files
function Names($dir) { (Get-ChildItem $dir -File | Sort-Object Name | ForEach-Object Name) -join ' ' }
function WaitFor($what, [scriptblock]$ok) {
  for ($i = 0; $i -lt 40; $i++) { if (& $ok) { Write-Host "$what : ok"; return }; Start-Sleep -Milliseconds 500 }
  Shot "failed-two-way"
  Write-Host "PC:    $(Names C:\twoway)"; Write-Host "Cloud: $(Names C:\clouds\Music\Work)"
  throw "$what : did not happen"
}
$pc = "C:\twoway"; $cloud = "C:\clouds\Music\Work"
Click "Sync"
WaitFor "first sync combined both sides" { (Test-Path "$pc\cloud1.txt") -and (Get-ChildItem $cloud -File).Count -eq 9 }
Find "✓ In sync" | Out-Null; Check "03a-first-sync" 1
Set-Content "$pc\pc1.txt" "edited on the pc"; Set-Content "$cloud\pc2.txt" "edited in the cloud"
Set-Content "$pc\pc3.txt" "changed on the pc"; Start-Sleep -Seconds 2; Set-Content "$cloud\pc3.txt" "changed in the cloud, later"
Remove-Item "$cloud\pc4.txt"
Click "Sync"
WaitFor "changes went both ways" {
  (Get-Content "$cloud\pc1.txt") -eq "edited on the pc" -and (Get-Content "$pc\pc2.txt") -eq "edited in the cloud" -and
  -not (Test-Path "$pc\pc4.txt") -and (Get-Content "$pc\pc3.txt") -eq "changed in the cloud, later" -and
  (Test-Path "$pc\pc3.conflict1.txt") -and (Test-Path "$cloud\pc3.conflict1.txt") }
Find "1 kept twice" | Out-Null
if (-not (Get-ChildItem C:\_SyncTrash -Recurse -File -Filter pc4.txt)) { throw "pc4.txt is not in the trash folder" }
Click "Show files"; Check "03b-both-ways" 1
1..3 + 5..8 | ForEach-Object { Remove-Item "$pc\pc$_.txt" }
Click "Sync"
Find "Stopped for safety: 7 of 9 files missing on this PC" | Out-Null
if ((Get-ChildItem $cloud -File).Count -ne 9) { throw "files were removed after all" }
Check "03c-stopped-for-safety" 1
Write-Host "TWO-WAY OK"
Click "Saved tasks"; Check "04-saved-tasks" 1
Click "Home"; Check "05-home-again" 1
Click "Docs"; Start-Sleep -Seconds 3; Check "06-remote-tab" 1
# ---- a folder unfolded in the list; files of two folders in one download
$send = [System.Windows.Forms.SendKeys]
Click "Folder A"; $send::SendWait("{RIGHT}"); Start-Sleep -Seconds 2
Click "inside.txt"; $send::SendWait("^{DOWN}^{DOWN}^{DOWN}^ "); Start-Sleep -Seconds 1
Check "06a-unfolded" 1
Find "2 selected" | Out-Null
$send::SendWait("^d"); Find "2 items:" | Out-Null
$send::SendWait("^a"); $send::SendWait("C:\picked"); Check "06b-download-two" 2
$send::SendWait("%s"); Find "Give the task a name first." | Out-Null; $send::SendWait("{ENTER}"); Start-Sleep -Milliseconds 500
$send::SendWait("Fetch two files"); Click "Save task"; Start-Sleep -Seconds 1
Click "Saved tasks"; Find "Fetch two files" | Out-Null; Check "06b2-saved-task" 1
Click "Run"
Find "Done" | Out-Null; Check "06b3-task-done" 1
Click "Docs"; Start-Sleep -Seconds 1
WaitFor "both files arrived" { (Test-Path "C:\picked\Folder A\inside.txt") -and (Test-Path "C:\picked\hello.txt") }
if ((Get-ChildItem C:\picked -Recurse -File).Count -ne 2) { throw "more than the two chosen files arrived" }
# ---- Upload: choosing a file with Windows' own window must not move the focus to
# Cancel (Enter would close the window)
function NotOnCancel($when) {
  $on = [System.Windows.Automation.AutomationElement]::FocusedElement.Current
  Write-Host "focus $when : '$($on.Name)' $($on.ControlType.ProgrammaticName)"
  if ($on.Name -eq "Cancel") { Shot "focus-on-cancel"; $script:problems += "$when : the focus is on Cancel" }
}
Front; Click "Photos"; Start-Sleep -Seconds 2; Click "Upload"; Start-Sleep -Seconds 2; NotOnCancel "in the new Upload window"
$send::SendWait("{TAB} "); Start-Sleep -Seconds 3; Shot "06b4-choose-file" # the button next to Source
$send::SendWait("C:\twoway\cloud1.txt{ENTER}"); Start-Sleep -Seconds 2
Check "06b5-file-chosen" 2; NotOnCancel "after choosing a file"
$send::SendWait("{ESC}"); Start-Sleep -Seconds 1
# ---- Upload with a folder selected goes into that folder
Click "Folder A"; Find "1 selected" | Out-Null; Click "Upload"; Start-Sleep -Seconds 2
$send::SendWait("C:\twoway\cloud1.txt"); Check "06b6-upload-into-folder" 2; $send::SendWait("{ENTER}")
WaitFor "the file is in the selected folder" { Test-Path "C:\clouds\Photos\Folder A\cloud1.txt" }
if (Test-Path "C:\clouds\Photos\cloud1.txt") { throw "the file went into the folder around it" }
# ---- so does New folder
Click "Folder A"; Find "1 selected" | Out-Null; Click "New folder"; Start-Sleep -Seconds 2
$send::SendWait("made inside"); Check "06b7-new-folder-inside" 2; $send::SendWait("{ENTER}")
WaitFor "the new folder is in the selected folder" { Test-Path "C:\clouds\Photos\Folder A\made inside" }
if (Test-Path "C:\clouds\Photos\made inside") { throw "the new folder went into the folder around it" }
Click "Docs"; Start-Sleep -Seconds 1
# ---- what takes up space, and a web link straight into the folder
Front; Click "Tools"; Click "What takes up space…"; Find "Done. The trash is not counted." | Out-Null
Check "06c-space" 2
$send::SendWait("{ESC}"); Start-Sleep -Seconds 1
New-Item -ItemType Directory -Force "C:\web" | Out-Null; Set-Content "C:\web\from the web.txt" "from the web"
$web = Start-Process python -ArgumentList "-m", "http.server", "8791", "--bind", "127.0.0.1", "--directory", "C:\web" -PassThru -WindowStyle Hidden
Start-Sleep -Seconds 2
Set-Clipboard "http://127.0.0.1:8791/from%20the%20web.txt?key=not-for-logs"
Front; Click "Tools"; Click "Download from a link…"; Start-Sleep -Seconds 1; Check "06d-link" 2
$send::SendWait("{ENTER}")
WaitFor "the linked file arrived" { (Get-ChildItem C:\clouds\Docs -Recurse -Filter "from the web.txt").Count -eq 1 }
Stop-Process -Id $web.Id
if (Select-String -Path "$app\*.json", "$app\*.ini" -Pattern "not-for-logs" -SimpleMatch) { throw "the link was written down" }
Click "Home"; Check "07-home-after-tab" 1
# ---- the Features page: a row that opens Settings, one that opens a window
Click "Features"; Find "Everything Rclone Explorer can do. Click one to try it." | Out-Null; Check "07a-features" 1
Click "Speed limit"; Find "Limit the speed" | Out-Null; Check "07b-speed-limit" 2
$send::SendWait("{ESC}"); Start-Sleep -Seconds 1
Click "Search all clouds"; Start-Sleep -Seconds 1; Check "07c-search" 2
$send::SendWait("{ESC}"); Start-Sleep -Seconds 1
Click "Home"; Check "07d-home" 1
Click "Settings"; Start-Sleep -Seconds 2; Check "08-settings-open" 2
[System.Windows.Forms.SendKeys]::SendWait("{ESC}"); Check "09-settings-closed" 1
# close the window: it goes to the tray
Front; [W]::SendMessage($script:p.MainWindowHandle, 0x10, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
Check "10-closed-to-tray" 0
# starting it again brings the running window back
Start-Process "$app\Rclone Explorer.exe" | Out-Null
Start-Sleep -Seconds 4
Check "11-reopened" 1
Front; Click "Mirror"; Click "Home"; Check "12-home-after-reopen" 1
# quit and start fresh
Front; [System.Windows.Forms.SendKeys]::SendWait("^q"); Start-Sleep -Seconds 4
if (-not $script:p.HasExited) { Shot "13-quit-question"; Stop-Process -Id $script:p.Id -Force }
Start-Sleep -Seconds 2
$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
Start-Sleep -Seconds 12
Check "14-second-start" 1

# Get started hidden, and a start in the tray (as at login): nothing
# may show up then either
Stop-Process -Id $script:p.Id -Force; Start-Sleep -Seconds 2
(Get-Content "$app\Rclone Explorer.ini") -replace '^\[Settings\]$', "[Settings]`nhomeGetStarted=false" | Set-Content "$app\Rclone Explorer.ini"
Get-Content "$app\Rclone Explorer.ini" | Select-Object -First 6 | Write-Host
$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
Start-Sleep -Seconds 12
Check "15-get-started-hidden" 1
Stop-Process -Id $script:p.Id -Force; Start-Sleep -Seconds 2
(Get-Content "$app\Rclone Explorer.ini") -replace 'homeGetStarted=false', '' | Set-Content "$app\Rclone Explorer.ini"
$script:p = Start-Process "$app\Rclone Explorer.exe" -ArgumentList "--tray" -PassThru
Start-Sleep -Seconds 12
Check "16-started-in-tray" 0
Start-Process "$app\Rclone Explorer.exe" | Out-Null
Start-Sleep -Seconds 4
Check "17-opened-from-tray" 1

Stop-Process -Id $script:p.Id -Force -ErrorAction SilentlyContinue
Get-Process rclone -ErrorAction SilentlyContinue | Stop-Process -Force
if ($script:problems.Count -gt 0) {
  Write-Host "PROBLEMS:"; $script:problems | ForEach-Object { Write-Host "  $_" }
  throw "$($script:problems.Count) step(s) had unexpected windows"
}
Write-Host "Every step showed only the expected windows."
