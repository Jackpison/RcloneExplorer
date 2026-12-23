# The unit tests that need a real rclone, with the one the app ships:
# cancelling a transfer leaves no half-written file behind, and mirrors that
# work both ways, with real folders. Run after make-folder.ps1.
$ErrorActionPreference = "Stop"
$dir = "dist\Rclone Explorer"
$env:RCLONE_EXE = (Resolve-Path "$dir\rclone\rclone.exe").Path
& build\tests\test_stop_rclone.exe -o "stop.txt,txt"
$code = $LASTEXITCODE
# its helpers end within a moment; nothing may stay behind
$left = { Get-Process rclone, test_stop_rclone -ErrorAction SilentlyContinue }
Write-Host "exit code $code; right after: $((& $left | ForEach-Object { "$($_.Name) $($_.Id)" }) -join ', ')"
for ($i = 0; $i -lt 20 -and (& $left); $i++) { Start-Sleep -Milliseconds 250 }
$stuck = & $left
$stuck | Stop-Process -Force
if ($stuck) { Start-Sleep 1 }
Get-Content stop.txt | Write-Host
if ($stuck) { throw "still running after the test: $($stuck.Name -join ', ')" }
if ($code -ne 0) { throw "test_stop_rclone failed" }
if (Select-String -Path stop.txt -Pattern "^SKIP") { throw "test_stop_rclone was skipped" }
# mirrors that work both ways, with real folders
& build\tests\test_two_way.exe -o "two.txt,txt"
$code = $LASTEXITCODE
Get-Content two.txt | Write-Host
if ($code -ne 0) { throw "test_two_way failed" }
if (Select-String -Path two.txt -Pattern "^SKIP.*no rclone") { throw "test_two_way was skipped" }
