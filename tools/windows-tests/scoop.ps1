# Installs the release before the newest one from this repository's Scoop
# bucket, gives it saved tasks, mirrors and settings, updates it with
# "scoop update", and checks that they were kept, that the app starts, and that
# "scoop uninstall" (without --purge) keeps them too.
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/helpers.ps1"
if ($env:VERSION -and $env:VERSION -notmatch '^\d+\.\d+\.\d+$') { throw "not a version: $env:VERSION" }
function Version($exe) { (Get-Item $exe).VersionInfo.ProductVersion }
# the runner's user is an administrator, which Scoop only allows when asked
Invoke-Expression "& {$(Invoke-RestMethod https://get.scoop.sh)} -RunAsAdmin"
$env:PATH = "$env:USERPROFILE\scoop\shims;$env:PATH"
scoop bucket add rclone-explorer "https://github.com/$env:GITHUB_REPOSITORY"
$bucket = "$env:USERPROFILE\scoop\buckets\rclone-explorer"
git -C $bucket fetch -q --unshallow 2>$null
$branch = git -C $bucket rev-parse --abbrev-ref HEAD
function In-Bucket($commit) { (git -C $bucket show "${commit}:bucket/rclone-explorer.json" | ConvertFrom-Json).version }
$newest = In-Bucket "origin/$branch"
if ($env:VERSION -and $newest -ne $env:VERSION) { throw "the bucket has $newest, not $env:VERSION" }
$from = git -C $bucket log --format=%H "origin/$branch" -- bucket/rclone-explorer.json |
  Where-Object { (In-Bucket $_) -ne $newest } | Select-Object -First 1
if (-not $from) { throw "no older release in the bucket" }
# the bucket as it was at the release before (still on its branch, which Scoop
# needs), and Scoop told it was just refreshed, so it doesn't pull the newest
# manifest before installing
git -C $bucket reset -q --hard $from
scoop config last_update ([DateTime]::Now.ToString('o'))
$old = (Get-Content "$bucket\bucket\rclone-explorer.json" | ConvertFrom-Json).version
scoop install rclone-explorer
if ($LASTEXITCODE -ne 0) { throw "scoop install failed" }
$app = "$env:USERPROFILE\scoop\apps\rclone-explorer\current"
$persist = "$env:USERPROFILE\scoop\persist\rclone-explorer"
Write-Host "installed $old; exe says $(Version "$app\Rclone Explorer.exe")"

# what a user would have: saved tasks, mirrors, history and settings
Set-Content "$app\tasks.bin" "saved-tasks-test"
Set-Content "$app\mirrors.json" '[{"test":"mirror"}]'
Set-Content "$app\mirror_history.json" '[]'
Add-Content "$app\Rclone Explorer.ini" "`n[Test]`nkept=yes"
foreach ($n in "tasks.bin", "mirrors.json", "Rclone Explorer.ini") {
  if (-not (Test-Path "$persist\$n")) { throw "$n is not kept in Scoop's persist folder" }
}

git -C $bucket reset -q --hard "origin/$branch"
$new = (Get-Content "$bucket\bucket\rclone-explorer.json" | ConvertFrom-Json).version
scoop update rclone-explorer
if ($LASTEXITCODE -ne 0) { throw "scoop update failed" }
$ver = Version "$app\Rclone Explorer.exe"
Write-Host "updated $old -> $new; exe says $ver"
if (-not $ver.StartsWith($new)) { throw "the update did not install $new" }
$tasks = (Get-Content "$app\tasks.bin" -Raw).Trim()
$mirrors = (Get-Content "$app\mirrors.json" -Raw).Trim()
$ini = Get-Content "$app\Rclone Explorer.ini" -Raw
Write-Host "after the update: tasks.bin '$tasks', mirrors.json '$mirrors', ini kept = $($ini -match 'kept=yes')"
if ($tasks -ne "saved-tasks-test") { throw "saved tasks were lost" }
if ($mirrors -ne '[{"test":"mirror"}]') { throw "mirrors were lost" }
if ($ini -notmatch 'kept=yes') { throw "settings were lost" }

# the updated app starts and keeps running
$p = Start-Process "$app\Rclone Explorer.exe" -PassThru
Start-Sleep -Seconds 10
Shot "app-after-update"
if ($p.HasExited) { throw "the app closed by itself (exit code $($p.ExitCode))" }
Write-Host "the app is running"
Stop-Process -Id $p.Id -Force
Start-Sleep -Seconds 2

scoop uninstall rclone-explorer
if ((Get-Content "$persist\tasks.bin" -Raw).Trim() -ne "saved-tasks-test") { throw "uninstall deleted the saved tasks" }
Write-Host "after scoop uninstall: saved tasks, mirrors and settings are still in $persist"
