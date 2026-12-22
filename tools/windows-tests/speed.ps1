# The new build next to the latest release, on the same machine, twice each.
# Only prints numbers; it never fails because something is slower.
param([Parameter(Mandatory)][ValidateSet("1", "1.5")][string]$Scale)
$ErrorActionPreference = "Stop"
gh release download -R $env:GITHUB_REPOSITORY -p "*-portable.zip" -p SHA256SUMS.txt -D old
if ($LASTEXITCODE) { throw "could not download the latest release" }
$release = Get-ChildItem old\*-portable.zip
$hash = (Get-FileHash $release -Algorithm SHA256).Hash.ToLower()
if (-not (Select-String -Path old\SHA256SUMS.txt -SimpleMatch $hash)) { throw "checksum mismatch" }
$new = Get-ChildItem dist\*-portable.zip
foreach ($i in 1, 2) {
  & "$PSScriptRoot/measure.ps1" -Zip $release.FullName -Scale $Scale -Name "release$i"
  & "$PSScriptRoot/measure.ps1" -Zip $new.FullName -Scale $Scale -Name "new$i"
}
