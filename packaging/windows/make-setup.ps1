# Makes the installer from the folder of make-folder.ps1 (dist\*-setup.exe),
# then installs it silently, starts the installed app and uninstalls it.
$ErrorActionPreference = "Stop"
$ver = (Get-Content VERSION -First 1).Trim()
$dir = "dist\Rclone Explorer"
$tmp = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { $env:TEMP }

# Setup (.exe) built from the same folder with Inno Setup, pinned and
# checksum-verified like everything else.
$inno = "innosetup-6.7.4.exe"
Invoke-WebRequest "https://github.com/jrsoftware/issrc/releases/download/is-6_7_4/$inno" -OutFile $inno
if ((Get-FileHash $inno -Algorithm SHA256).Hash.ToLower() -ne "a549929319f9120716677c685535ca4671e4b937b5fdc87e2585f32d8eb30e8c") { throw "Inno Setup checksum mismatch" }
$isdir = "$tmp\inno"
$p = Start-Process -FilePath ".\$inno" -ArgumentList "/VERYSILENT","/SUPPRESSMSGBOXES","/NORESTART","/CURRENTUSER","/DIR=$isdir" -PassThru -Wait
if ($p.ExitCode -ne 0) { throw "Inno Setup could not be installed ($($p.ExitCode))" }
& "$isdir\ISCC.exe" "/DMyVersion=$ver" "/DSource=$((Resolve-Path $dir).Path)" "/O$((Resolve-Path dist).Path)" packaging\windows\installer.iss
if ($LASTEXITCODE -ne 0) { throw "building the setup failed" }
$setup = "dist\RcloneExplorer-$ver-windows-x64-setup.exe"

# Smoke test of the setup: install silently, the installed app must
# start (in normal mode, finding its rclone), then uninstall cleanly.
$target = "$tmp\re-installed"
$p = Start-Process -FilePath $setup -ArgumentList "/VERYSILENT","/SUPPRESSMSGBOXES","/NORESTART","/DIR=$target","/MERGETASKS=!desktopicon","/NOLAUNCH" -PassThru -Wait
if ($p.ExitCode -ne 0) { throw "setup failed ($($p.ExitCode))" }
Get-Process -Name "Rclone Explorer" -ErrorAction SilentlyContinue | Stop-Process -Force
if (Test-Path "$target\Rclone Explorer.ini") { throw "the setup installed the portable ini" }
if (-not (Test-Path "$target\rclone\rclone.exe")) { throw "the setup did not install rclone" }
$p = Start-Process -FilePath "$target\Rclone Explorer.exe" -ArgumentList "--selftest" `
       -PassThru -NoNewWindow -RedirectStandardOutput selftest-setup.txt
if (-not $p.WaitForExit(90000)) { $p.Kill(); throw "installed self-test timed out" }
if ($p.ExitCode -ne 0) { throw "installed self-test failed: $(Get-Content selftest-setup.txt -Raw)" }
$p = Start-Process -FilePath "$target\unins000.exe" -ArgumentList "/VERYSILENT","/SUPPRESSMSGBOXES","/NORESTART" -PassThru -Wait
Start-Sleep -Seconds 3
if (Test-Path "$target\Rclone Explorer.exe") { throw "uninstall left the app behind" }
