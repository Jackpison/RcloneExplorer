# Writes the winget files of a release with packaging/winget/make_manifests.py,
# checks them with "winget validate", then installs and uninstalls Rclone
# Explorer through winget, once for the current user and once for everyone, the
# way winget-pkgs' own checks do. The files are in shots\winget, ready for a
# pull request to microsoft/winget-pkgs.
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/helpers.ps1"

if (-not $env:VERSION) { $env:VERSION = (gh api "repos/$env:GITHUB_REPOSITORY/releases/latest" --jq .tag_name) -replace '^v', '' }
if ($env:VERSION -notmatch '^\d+\.\d+\.\d+$') { throw "not a version: $env:VERSION" }
$rel = gh api "repos/$env:GITHUB_REPOSITORY/releases/tags/v$env:VERSION" | ConvertFrom-Json
$date = ([datetime]$rel.published_at).ToUniversalTime().ToString('yyyy-MM-dd')
$sums = Invoke-RestMethod "https://github.com/$env:GITHUB_REPOSITORY/releases/download/v$env:VERSION/SHA256SUMS.txt"
$line = ($sums -split "`n") | Where-Object { $_ -match '-windows-x64-setup\.exe\s*$' }
$sha = ($line -split '\s+')[0]
if ($sha -notmatch '^[0-9a-fA-F]{64}$') { throw "no setup checksum in SHA256SUMS.txt" }
python packaging/winget/make_manifests.py $env:VERSION $sha shots\winget $date
if ($LASTEXITCODE) { throw "make_manifests.py failed" }
$manifest = "$PWD\shots\winget\manifests\j\Jackpison\RcloneExplorer\$env:VERSION"

# winget-pkgs' own checks use the newest winget. The one on the runner image can
# be too old to know the manifest version; updating it can fail on a server
# image, and then validation below accepts only the "schema header" warning an
# older winget gives for a newer version.
try {
  Install-PSResource -Name Microsoft.WinGet.Client -Repository PSGallery -TrustRepository -Scope CurrentUser -ErrorAction Stop
  Repair-WinGetPackageManager -Latest -ErrorAction Stop
} catch {
  Write-Warning "could not update winget: $_"
}
winget --version
winget settings --enable LocalManifestFiles

$out = winget validate --manifest $manifest --disable-interactivity 2>&1 | Out-String
$code = $LASTEXITCODE
Write-Host $out
if ($code) {
  $warnings = $out -split "`n" | Where-Object { $_ -match 'Manifest (Warning|Error)' }
  $other = $warnings | Where-Object { $_ -notmatch 'Manifest Warning: The schema header URL does not match the expected pattern' }
  if ($other -or -not $warnings -or $out -match 'Manifest validation failed') { throw "winget validate failed ($code)" }
  Write-Warning "only the schema-header warning of an older winget"
}

# Rclone Explorer's setup is not code-signed yet, so on this throwaway machine
# SmartScreen stops it ("Windows protected your PC") and the install waits for a
# click. Users see the same box once, as for a download in a browser. Turned off
# here so the test runs unattended.
New-Item -Force 'HKLM:\SOFTWARE\Policies\Microsoft\Windows\System' | Out-Null
Set-ItemProperty 'HKLM:\SOFTWARE\Policies\Microsoft\Windows\System' EnableSmartScreen 0 -Type DWord
Set-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Explorer' SmartScreenEnabled 'Off'
# and don't mark downloads as "from the internet" (what makes
# SmartScreen look at the file at all)
foreach ($hive in 'HKCU:', 'HKLM:') {
  $k = "$hive\Software\Microsoft\Windows\CurrentVersion\Policies\Attachments"
  New-Item -Force $k | Out-Null
  Set-ItemProperty $k SaveZoneInformation 1 -Type DWord
}

try {
  # runs winget with a time limit; when it hangs, saves what is on
  # screen and which programs are running, then fails
  function RunWinget($label, [string[]]$wargs) {
    $p = Start-Process winget -ArgumentList $wargs -PassThru -NoNewWindow `
           -RedirectStandardOutput "shots\$label.out.txt" -RedirectStandardError "shots\$label.err.txt"
    if (-not $p.WaitForExit(240000)) {
      Shot "$label-stuck"
      Get-CimInstance Win32_Process | Where-Object { $_.Name -notmatch '^(svchost|conhost|RuntimeBroker)\.exe$' } |
        Select-Object ProcessId, ParentProcessId, Name, CommandLine | Format-Table -AutoSize -Wrap | Out-String -Width 400 |
        Out-File "shots\$label-processes.txt"
      Get-Content "shots\$label.out.txt" -ErrorAction SilentlyContinue
      throw "winget $label did not finish in 4 minutes"
    }
    Get-Content "shots\$label.out.txt" -ErrorAction SilentlyContinue
    if ($p.ExitCode) { throw "winget $label failed ($($p.ExitCode))" }
  }
  $key = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{36FF6A8B-39E2-49C1-8A42-DE716F7CB67D}_is1'
  foreach ($t in @(@{ scope = 'user'; hive = 'HKCU:' }, @{ scope = 'machine'; hive = 'HKLM:' })) {
    Write-Host "== install, scope $($t.scope)"
    RunWinget "install-$($t.scope)" @('install', '--manifest', $manifest, '--silent', '--accept-package-agreements',
                                  '--disable-interactivity', '--scope', $t.scope, '--verbose-logs')
    $entry = Get-ItemProperty "$($t.hive)\$key"
    if ($entry.DisplayVersion -ne $env:VERSION) { throw "installed version is '$($entry.DisplayVersion)'" }
    $exe = Join-Path $entry.InstallLocation 'Rclone Explorer.exe'
    if (-not (Test-Path $exe)) { throw "missing $exe" }
    if ($t.scope -eq 'machine' -and $entry.InstallLocation -notlike "$env:ProgramFiles*") { throw "not in Program Files: $($entry.InstallLocation)" }
    if ($t.scope -eq 'user' -and $entry.InstallLocation -like "$env:ProgramFiles*") { throw "user install in Program Files" }
    Start-Sleep 3
    if (Get-Process 'Rclone Explorer' -ErrorAction SilentlyContinue) { throw "the app was started by a winget install" }
    Write-Host "installed $($entry.DisplayVersion) in $($entry.InstallLocation)"

    Write-Host "== uninstall, scope $($t.scope)"
    RunWinget "uninstall-$($t.scope)" @('uninstall', '--manifest', $manifest, '--silent', '--disable-interactivity', '--accept-source-agreements',
                                    '--scope', $t.scope, '--verbose-logs')
    Start-Sleep 3
    if (Test-Path "$($t.hive)\$key") { throw "still in Apps & features after uninstall" }
    if (Test-Path $exe) { throw "$exe left behind" }
  }
  Write-Host "winget install and uninstall work for both scopes"
} finally {
  Copy-Item "$env:LOCALAPPDATA\Packages\Microsoft.DesktopAppInstaller_8wekyb3d8bbwe\LocalState\DiagOutputDir\*" shots -Recurse -ErrorAction SilentlyContinue
  Copy-Item "$env:TEMP\WinGet\*" shots -Recurse -ErrorAction SilentlyContinue
}
