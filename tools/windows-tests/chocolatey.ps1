# Makes the Chocolatey package of a release with
# packaging/chocolatey/make_package.py, installs the release before it the way a
# user would, upgrades to this one and uninstalls it. The package is in
# shots\chocolatey, ready for "choco push".
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/helpers.ps1"

$repo = $env:GITHUB_REPOSITORY
$releases = gh api "repos/$repo/releases?per_page=20" | ConvertFrom-Json | Where-Object { -not $_.draft -and -not $_.prerelease }
if (-not $env:VERSION) { $env:VERSION = (gh api "repos/$repo/releases/latest" --jq .tag_name) -replace '^v', '' }
if ($env:VERSION -notmatch '^\d+\.\d+\.\d+$') { throw "not a version: $env:VERSION" }
$before = $releases | ForEach-Object { $_.tag_name -replace '^v', '' } | Where-Object { [version]$_ -lt [version]$env:VERSION } |
  Sort-Object { [version]$_ } | Select-Object -Last 1
if (-not $before) { throw "no release before $env:VERSION" }

function Make($ver, $to) {
  $sums = Invoke-RestMethod "https://github.com/$repo/releases/download/v$ver/SHA256SUMS.txt"
  $sha = ((($sums -split "`n") | Where-Object { $_ -match '-windows-x64-setup\.exe\s*$' }) -split '\s+')[0]
  if ($sha -notmatch '^[0-9a-fA-F]{64}$') { throw "no setup checksum in SHA256SUMS.txt of $ver" }
  python packaging/chocolatey/make_package.py $ver $sha "work\$ver"
  if ($LASTEXITCODE) { throw "make_package.py failed" }
  New-Item -ItemType Directory -Force $to | Out-Null
  choco pack "work\$ver\rclone-explorer.nuspec" --out $to
  if ($LASTEXITCODE) { throw "choco pack failed" }
}
Make $before work\packages
Make $env:VERSION work\packages
New-Item -ItemType Directory -Force shots\chocolatey | Out-Null
Copy-Item "work\packages\rclone-explorer.$env:VERSION.nupkg" shots\chocolatey

$key = 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{36FF6A8B-39E2-49C1-8A42-DE716F7CB67D}_is1'
function Check($ver) {
  if ($LASTEXITCODE) { throw "choco failed ($LASTEXITCODE)" }
  $entry = Get-ItemProperty $key
  if ($entry.DisplayVersion -ne $ver) { throw "installed version is '$($entry.DisplayVersion)', not $ver" }
  if ($entry.InstallLocation -notlike "$env:ProgramFiles*") { throw "not in Program Files: $($entry.InstallLocation)" }
  $exe = Join-Path $entry.InstallLocation 'Rclone Explorer.exe'
  if (-not (Get-Item $exe).VersionInfo.ProductVersion.StartsWith($ver)) { throw "$exe is another version" }
  Start-Sleep 3
  if (Get-Process 'Rclone Explorer' -ErrorAction SilentlyContinue) { throw "the app was started by choco" }
  Write-Host "ok: $ver in $($entry.InstallLocation)"
  $exe
}
$source = "$PWD\work\packages"
Write-Host "== install $before"
choco install rclone-explorer --version $before --source $source --yes --no-progress | Out-Host
Check $before | Out-Null
Write-Host "== upgrade to $env:VERSION"
choco upgrade rclone-explorer --source $source --yes --no-progress | Out-Host
$exe = Check $env:VERSION

$p = Start-Process $exe -PassThru
Start-Sleep 10
Shot "chocolatey-app"
if ($p.HasExited) { throw "the app closed by itself (exit code $($p.ExitCode))" }
Write-Host "ok: the app runs"
Stop-Process -Id $p.Id -Force
Start-Sleep 2

Write-Host "== uninstall"
choco uninstall rclone-explorer --yes | Out-Host
if ($LASTEXITCODE) { throw "choco uninstall failed ($LASTEXITCODE)" }
Start-Sleep 3
if (Test-Path $key) { throw "still in Apps & features after uninstall" }
if (Test-Path $exe) { throw "$exe left behind" }
Write-Host "ok: uninstalled"
