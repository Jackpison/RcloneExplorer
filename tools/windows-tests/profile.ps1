# Finds out what keeps the window busy: starts a build that has profile.h in it
# (see windows-tests.yml) and prints where its time went.
$ErrorActionPreference = "Stop"
$app = "$PWD\build\build"
& "$PSScriptRoot/../../packaging/windows/get-rclone.ps1" -To "$app\rclone"
New-Item -ItemType Directory -Force "C:\clouds\Photos\Sub" | Out-Null
1..800 | ForEach-Object { [IO.File]::WriteAllText("C:\clouds\Photos\picture $_.txt", "p$_") }
Set-Content "$app\rclone\rclone.conf" "[Photos]`ntype = alias`nremote = C:/clouds/Photos`n"
Set-Content "$app\RcloneExplorer.ini" "[Settings]`nrclone=rclone/rclone.exe`nimportOffered=true`ncheckRcloneUpdates=false`ncheckAppUpdates=false`nremoteView=details`n"
windeployqt --release --no-translations "$app\RcloneExplorer.exe" | Out-Null
$env:RE_PROFILE_OUT = "$PWD\profile.txt"
$p = Start-Process "$app\RcloneExplorer.exe" -PassThru
for ($i = 0; $i -lt 120 -and -not (Test-Path "$env:RE_PROFILE_OUT.ready"); $i++) { Start-Sleep -Milliseconds 500 }
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
$mine = New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::ProcessIdProperty, $p.Id)
$n = @([System.Windows.Automation.AutomationElement]::RootElement.FindAll([System.Windows.Automation.TreeScope]::Descendants, $mine) | ForEach-Object { $_.Current.Name }).Count
Write-Host "$n things read from the window"
New-Item "$env:RE_PROFILE_OUT.go" | Out-Null
if (-not $p.WaitForExit(120000)) { Stop-Process -Id $p.Id -Force; Write-Host "did not finish" }
Get-Content profile.txt
