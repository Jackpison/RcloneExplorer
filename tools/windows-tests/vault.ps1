# A Cryptomator vault in a cloud folder, used like a person would: without
# WinFsp the app says what is missing; with it, "Download" gets Cryptomator's
# own tool; a wrong password is refused; the right one shows the vault as V:,
# files go both ways, and locking or quitting takes the drive away and leaves
# no program running. vault.zip was made on Linux with the password below, so
# this also proves that a password with an ä arrives as it was typed.
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/helpers.ps1"
$password = "p$([char]0xe4)ssword 1"
$folder = "F$([char]0xf6)ter 2026"
function WaitFor($what, [scriptblock]$ok, $seconds = 40) {
  for ($i = 0; $i -lt $seconds * 2; $i++) { if (& $ok) { Write-Host "$what : ok"; return }; Start-Sleep -Milliseconds 500 }
  Shot "failed"
  Get-CimInstance Win32_Process | Where-Object { $_.Name -match 'rclone|cryptomator' } | ForEach-Object { Write-Host "  $($_.Name) $($_.CommandLine)" }
  throw "$what : did not happen"
}
function Running { @(Get-Process cryptomator-cli, rclone -ErrorAction SilentlyContinue).Count }
function Paste($text) {
  Set-Clipboard $text
  [System.Windows.Forms.SendKeys]::SendWait("^a"); [System.Windows.Forms.SendKeys]::SendWait("^v")
  Start-Sleep -Milliseconds 300
}
# the window in front has to be the app's: Explorer opens the drive
function AppFront { Front; Start-Sleep -Milliseconds 400 }

$app = New-App
$vault = "C:\clouds\Docs\Private"
Expand-Archive "$PSScriptRoot\vault.zip" -DestinationPath $vault
$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
Start-Sleep -Seconds 10
# from Home: a folder without a vault is refused, the right one asks for the tool
Front; Click "Open a vault"; Find "Top level" | Out-Null
[System.Windows.Forms.SendKeys]::SendWait("Docs"); Find "Private" | Out-Null
Click "Next"; Find "There is no vault in this folder. Choose the folder that has the file vault.cryptomator in it." | Out-Null
Click "Private"; Check "00-from-home" 2
Click "Next"; Find "Get WinFsp" | Out-Null; Click "Cancel"; Start-Sleep -Seconds 1
Front; Click "Docs"; Start-Sleep -Seconds 3
Click "Private" -Double
Find "This folder is a Cryptomator vault" | Out-Null; Check "01-vault" 1
Click "Unlock vault$([char]0x2026)"; Find "Get WinFsp" | Out-Null; Check "02-setup-without-winfsp" 2
choco install winfsp -y --no-progress | Out-Null
if ($LASTEXITCODE -ne 0) { throw "WinFsp could not be installed" }
Click "Download"; Start-Sleep -Milliseconds 700; Shot "03-downloading"
WaitFor "the tool was downloaded" { @(Get-ChildItem $app -Recurse -Filter cryptomator-cli.exe).Count -eq 1 } 90
Get-ChildItem $app -Recurse -Filter cryptomator-cli.exe | ForEach-Object { Write-Host "  $($_.FullName)" }
Start-Sleep -Seconds 3
Click "I understand"; Check "04-ready" 2
Click "Continue"; Find "Password" | Out-Null; Check "05-password" 2
Paste "wrong"; Click "Unlock"
WaitFor "the wrong password was refused" { try { $null -ne (Find "That password is not right. Try again.") } catch { $false } }
Check "06-wrong-password" 2
Paste $password; Click "Unlock"
WaitFor "V: is there" { Test-Path "V:\made on Linux.txt" }
if ((Get-Content "V:\made on Linux.txt") -ne "made on Linux") { throw "the text is wrong" }
if ((Get-Content "V:\$folder\note.txt") -ne "inside") { throw "the file in the folder is wrong" }
Get-CimInstance Win32_Process | Where-Object { $_.Name -match 'rclone|cryptomator' } | ForEach-Object {
  Write-Host "  $($_.Name) $($_.CommandLine)"
  if ($_.CommandLine -like "*$password*" -or $_.CommandLine -match 'ssword 1') { throw "the password is on a command line" }
}
Start-Sleep -Seconds 2; Shot "07-explorer"
AppFront; Click "Transfers"; Check "08-card" 1

# write: small, large, renamed, deleted
$big = New-Object byte[] 20000000; (New-Object Random 7).NextBytes($big)
[IO.File]::WriteAllBytes("V:\$folder\big.bin", $big)
Set-Content "V:\new.txt" "made on Windows"
Rename-Item "V:\new.txt" "renamed.txt"
Remove-Item "V:\$folder\note.txt"
AppFront; Shot "09-uploading"
Click "Lock"; Start-Sleep -Seconds 2; Shot "10-still-uploading"
# unless they are all uploaded already, the app has just counted them
$asked = if ((Get-Texts) -match 'still uploading') { "Lock when done" } else { "Lock" }
Write-Host "the app offers '$asked'"
Click $asked
WaitFor "V: is gone after locking" { -not (Test-Path V:\) } 90
WaitFor "nothing is left running" { (Running) -eq 0 }
Check "11-locked" 1
$names = Get-ChildItem $vault -Recurse -File | ForEach-Object Name
if ($names -match 'renamed|big|Linux') { throw "a file name can be read in the cloud: $names" }
$size = (Get-ChildItem $vault -Recurse -File | Measure-Object Length -Sum).Sum
Write-Host "in the cloud folder: $($names.Count) files, $size bytes"
if ($size -lt $big.Length) { throw "the large file did not arrive" }

# again: everything is there; then quit with the drive open
Click "Docs"; Start-Sleep -Seconds 2
Click "Unlock vault$([char]0x2026)"; Start-Sleep -Seconds 1; Paste $password; Click "Unlock"
WaitFor "V: is back" { Test-Path "V:\renamed.txt" }
if ((Get-Content "V:\renamed.txt") -ne "made on Windows") { throw "renamed.txt is wrong" }
if (Test-Path "V:\$folder\note.txt") { throw "note.txt came back" }
$same = [Linq.Enumerable]::SequenceEqual([byte[]][IO.File]::ReadAllBytes("V:\$folder\big.bin"), [byte[]]$big)
if (-not $same) { throw "big.bin is different" }
Write-Host "every file came back as it was"
Start-Sleep -Seconds 2; AppFront; Check "12-unlocked-again" 1
[System.Windows.Forms.SendKeys]::SendWait("^q"); Start-Sleep -Seconds 1; Shot "13-quit-question"
Click "Stop and quit"
WaitFor "the app quit, V: is gone, nothing is left running" { $script:p.HasExited -and -not (Test-Path V:\) -and (Running) -eq 0 }

# the tool ends by itself: the app says so and cleans up
$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
Start-Sleep -Seconds 8
Front; Click "Docs"; Start-Sleep -Seconds 3; Click "Private" -Double; Start-Sleep -Seconds 1
Click "Unlock vault$([char]0x2026)"; Start-Sleep -Seconds 1; Paste $password; Click "Unlock"
WaitFor "V: a third time" { Test-Path "V:\renamed.txt" }
Get-Process cryptomator-cli | Stop-Process -Force
WaitFor "V: is gone after the tool was killed" { -not (Test-Path V:\) -and (Running) -eq 0 }
AppFront; Click "Transfers"; Find "Private is locked" | Out-Null; Check "14-tool-killed" 1
Click "Close"; Find "No transfers yet" | Out-Null; Check "15-card-closed" 1
Stop-Process -Id $script:p.Id -Force
if ($script:problems) { $script:problems | ForEach-Object { Write-Host "PROBLEM $_" }; throw "stray or missing windows" }
Write-Host "VAULT OK"
