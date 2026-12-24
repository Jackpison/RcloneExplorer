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

# titles of File Explorer's windows, and what is in "This PC"
function FileWindows { @((New-Object -ComObject Shell.Application).Windows() | ForEach-Object LocationName) }
function DrivesShown {
  $ui = [System.Windows.Automation.AutomationElement]
  $class = New-Object System.Windows.Automation.PropertyCondition($ui::ClassNameProperty, "CabinetWClass")
  foreach ($w in $ui::RootElement.FindAll("Children", $class)) {
    $w.FindAll("Descendants", [System.Windows.Automation.Condition]::TrueCondition) |
      ForEach-Object { $_.Current.Name } | Where-Object { $_ -match '\(.*:\)|localhost' }
  }
}

$app = New-App
$vault = "C:\clouds\Docs\Private"
Expand-Archive "$PSScriptRoot\vault.zip" -DestinationPath $vault
$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
Start-Sleep -Seconds 10
# the Encryption page; the first time, what is needed comes step by step
Front; Click "Encryption"; Find "Needs Cryptomator's tool (one click) and WinFsp" | Out-Null
Check "01-encryption-page" 1
Click "Open a vault$([char]0x2026)"; Find "Open the WinFsp page" | Out-Null; Check "01a-setup" 2
choco install winfsp -y --no-progress | Out-Null
if ($LASTEXITCODE -ne 0) { throw "WinFsp could not be installed" }
Front; Click "Download"; Start-Sleep -Milliseconds 700; Shot "02-downloading"
WaitFor "the tool was downloaded" { @(Get-ChildItem $app -Recurse -Filter cryptomator-cli.exe).Count -eq 1 } 90
Get-ChildItem $app -Recurse -Filter cryptomator-cli.exe | ForEach-Object { Write-Host "  $($_.FullName)" }
Start-Sleep -Seconds 3
Click "I understand"; Check "03-ready" 2
Click "Continue"; Find "Top level" | Out-Null
# a folder without a vault is refused, the right one asks for the password
[System.Windows.Forms.SendKeys]::SendWait("Docs"); Find "Private" | Out-Null
Click "Next"; Find "There is no vault in this folder. Choose the folder that has the file vault.cryptomator in it." | Out-Null
Click "Private"; Check "04-choose" 2
Click "Next"; Find "Password" | Out-Null; Check "05-password" 2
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
Start-Sleep -Seconds 2
if (FileWindows) { throw "File Explorer was opened without being asked for" }
AppFront; Find "Uploaded" | Out-Null; Check "07-card" 1

# write: small, large, renamed, deleted
$big = New-Object byte[] 20000000; (New-Object Random 7).NextBytes($big)
[IO.File]::WriteAllBytes("V:\$folder\big.bin", $big)
Set-Content "V:\new.txt" "made on Windows"
Rename-Item "V:\new.txt" "renamed.txt"
Remove-Item "V:\$folder\note.txt"
AppFront; Shot "08-uploading"
Click "Lock"; Start-Sleep -Seconds 2; Shot "09-still-uploading"
# unless they are all uploaded already, the app has just counted them
$asked = if ((Get-Texts) -match 'still uploading') { "Lock when done" } else { "Lock" }
Write-Host "the app offers '$asked'"
Click $asked
WaitFor "V: is gone after locking" { -not (Test-Path V:\) } 90
WaitFor "nothing is left running" { (Running) -eq 0 }
Check "10-locked" 1
$names = Get-ChildItem $vault -Recurse -File | ForEach-Object Name
if ($names -match 'renamed|big|Linux') { throw "a file name can be read in the cloud: $names" }
$size = (Get-ChildItem $vault -Recurse -File | Measure-Object Length -Sum).Sum
Write-Host "in the cloud folder: $($names.Count) files, $size bytes"
if ($size -lt $big.Length) { throw "the large file did not arrive" }

# again, from the list: everything is there; then quit with the drive open
Click "Unlock$([char]0x2026)"; Start-Sleep -Seconds 1; Paste $password
Click "Open it in File Explorer"; Shot "11a-with-the-tick"; Click "Unlock"
WaitFor "V: is back" { Test-Path "V:\renamed.txt" }
WaitFor "File Explorer shows it, as asked for" { (FileWindows).Count -ge 1 } 15
if ((Get-Content "V:\renamed.txt") -ne "made on Windows") { throw "renamed.txt is wrong" }
if (Test-Path "V:\$folder\note.txt") { throw "note.txt came back" }
$same = [Linq.Enumerable]::SequenceEqual([byte[]][IO.File]::ReadAllBytes("V:\$folder\big.bin"), [byte[]]$big)
if (-not $same) { throw "big.bin is different" }
Write-Host "every file came back as it was"
Start-Sleep -Seconds 2; AppFront; Check "11-unlocked-again" 1
[System.Windows.Forms.SendKeys]::SendWait("^q"); Start-Sleep -Seconds 1; Shot "12-quit-question"
Click "Lock and quit"
WaitFor "the app quit, V: is gone, nothing is left running" { $script:p.HasExited -and -not (Test-Path V:\) -and (Running) -eq 0 }

# the tool ends by itself: the app says so and cleans up
$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
Start-Sleep -Seconds 8
# this time from the vault's folder
Front; Click "Docs"; Start-Sleep -Seconds 3; Click "Private" -Double
Find "This folder is a Cryptomator vault" | Out-Null; Check "13-folder" 1
# an upload there goes into the vault: it is unlocked, gets the files and is locked again
New-Item -ItemType Directory C:\send | Out-Null; Set-Content C:\send\sent.txt "sent into the vault"
$before = @(Get-ChildItem $vault -Recurse -File).Count
Click "Upload"; Find "Lock the vault again afterwards" | Out-Null
Paste "C:\send"; Check "13a-upload" 2
Click "Unlock and upload"; Start-Sleep -Seconds 1; Paste $password; Click "Unlock"
WaitFor "the file went into the vault, which is locked again" {
  @(Get-ChildItem $vault -Recurse -File).Count -gt $before -and -not (Test-Path V:\) -and (Running) -eq 0 } 90
if (@(Get-ChildItem $vault -Recurse -File | ForEach-Object Name) -match 'sent') { throw "it can be read in the cloud" }
AppFront; Check "13b-uploaded" 1
Click "Unlock vault$([char]0x2026)"; Start-Sleep -Seconds 1; Paste $password; Click "Unlock"
WaitFor "V: a third time" { Test-Path "V:\renamed.txt" }
if ((Get-Content "V:\sent.txt") -ne "sent into the vault") { throw "sent.txt is wrong" }
Start-Sleep -Seconds 5 # the tool says a moment later that it is done
Get-Process cryptomator-cli | Stop-Process -Force
WaitFor "V: is gone after the tool was killed" { -not (Test-Path V:\) -and (Running) -eq 0 }
AppFront; Click "Encryption"; Find "Private is locked" | Out-Null; Check "14-tool-killed" 1
Click "Close"; Find "Unlock$([char]0x2026)" | Out-Null; Check "15-in-the-list" 1

# a new vault, made in the app; a second one of that name is refused
$new = "k7hw2-mpq-Zu9"; $made = "C:\clouds\Photos\Private"
function NewVault {
  Click "Create a vault$([char]0x2026)"; Find "Password again" | Out-Null
  Paste $new; [System.Windows.Forms.SendKeys]::SendWait("{TAB}"); Paste $new
  Click "I have saved my password somewhere safe"
}
NewVault; Check "16-create" 2
Click "Create vault"
WaitFor "V: is the new vault" { (Test-Path V:\) -and (Test-Path "$made\vault.cryptomator") -and (Test-Path "$made\masterkey.cryptomator") }
Set-Content "V:\first.txt" "in a new vault"
Start-Sleep -Seconds 3; AppFront; Check "17-created" 1
Click "Lock"; Start-Sleep -Seconds 1
if ((Get-Texts) -match 'still uploading') { Click "Lock when done" } else { Click "Lock" }
WaitFor "the new vault is locked" { -not (Test-Path V:\) -and (Running) -eq 0 } 90
NewVault; Click "Create vault"
Find "There is already something called Private there. Choose another name." | Out-Null; Check "18-name-taken" 2
Click "Cancel"
Click "Unlock$([char]0x2026)"; Start-Sleep -Seconds 1; Paste $new; Click "Unlock"
WaitFor "the new vault opens again" { Test-Path "V:\first.txt" }
if ((Get-Content "V:\first.txt") -ne "in a new vault") { throw "first.txt is wrong" }
Start-Sleep -Seconds 5 # Explorer opens the drive in front of the app
AppFront; Click "Lock"; Start-Sleep -Seconds 1
if ((Get-Texts) -match 'still uploading') { Click "Lock when done" } else { Click "Lock" }
WaitFor "it is locked again" { -not (Test-Path V:\) -and (Running) -eq 0 } 90

# rclone's own encryption: a new folder on the second cloud, opened from the list
AppFront; Click "New encrypted folder$([char]0x2026)"; Find "Password again" | Out-Null
[System.Windows.Forms.SendKeys]::SendWait($new); [System.Windows.Forms.SendKeys]::SendWait("{TAB}$new")
Click "I have written the password down somewhere safe"; Check "19-rclone-encryption" 2
Click "Turn on encryption"; Click "Close"; Start-Sleep -Seconds 2
Find "Photos-encrypted" | Out-Null; Check "20-both-kinds" 1
WaitFor "its folder was made" { Test-Path "C:\clouds\Photos\Encrypted" }
Click "Open"; Start-Sleep -Seconds 3; Check "21-opened" 1
if ((Get-Content "$app\rclone\rclone.conf" -Raw) -match [regex]::Escape($new)) { throw "the password can be read in rclone.conf" }

# the app is killed while a vault is open: the vault must not stay open
Click "Encryption"; Click "Unlock$([char]0x2026)"; Start-Sleep -Seconds 1; Paste $new; Click "Unlock"
WaitFor "the vault is open" { Test-Path "V:\first.txt" }
Start-Process explorer.exe "shell:MyComputerFolder"; Start-Sleep -Seconds 5; Shot "22-this-pc"
if (-not ((DrivesShown) -match 'localhost\\Vault-V\)')) { throw "the drive has a different name" }
Write-Host "File Explorer shows: $((DrivesShown | Sort-Object -Unique) -join ' | ')"
Stop-Process -Id $script:p.Id -Force
WaitFor "it is closed when the app is killed" { -not (Test-Path V:\) -and (Running) -eq 0 } 15
Start-Sleep -Seconds 3; Shot "23-this-pc-after-that"
Write-Host "File Explorer shows: $((DrivesShown | Sort-Object -Unique) -join ' | ')"
$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
WaitFor "the dead drive is gone from File Explorer" { -not ((DrivesShown) -match 'V:|localhost') } 30
Shot "24-this-pc-after-the-start"
Start-Sleep -Seconds 5; Front; Click "Encryption"; Click "Unlock$([char]0x2026)"; Start-Sleep -Seconds 1; Paste $new; Click "Unlock"
WaitFor "it opens again" { Test-Path "V:\first.txt" }
Stop-Process -Id $script:p.Id -Force
WaitFor "and closes again" { -not (Test-Path V:\) -and (Running) -eq 0 } 15
if ($script:problems) { $script:problems | ForEach-Object { Write-Host "PROBLEM $_" }; throw "stray or missing windows" }
Write-Host "VAULT OK"
