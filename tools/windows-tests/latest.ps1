# Downloads the setup of the latest release to old\$name and checks it ($tag: its version).
$repo = "Jackpison/RcloneExplorer"
$tag = gh api "repos/$repo/releases/latest" --jq .tag_name
if ($LASTEXITCODE -ne 0 -or $tag -notmatch '^v\d+\.\d+\.\d+$') { throw "no latest release" }
$name = "RcloneExplorer-$($tag.Substring(1))-windows-x64-setup.exe"
New-Item -ItemType Directory old | Out-Null # shots\ is kept with the run
Invoke-WebRequest "https://github.com/$repo/releases/download/$tag/$name" -OutFile "old\$name"
Invoke-WebRequest "https://github.com/$repo/releases/download/$tag/SHA256SUMS.txt" -OutFile old\SUMS
$hash = (Get-FileHash "old\$name" -Algorithm SHA256).Hash.ToLower()
if (-not (Select-String -Path old\SUMS -SimpleMatch $hash)) { throw "setup checksum mismatch" }
# the installed copies, as Windows lists them (a second one is "Rclone Explorer (Current user)")
function Copies {
  @(Get-ChildItem HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall, HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall -ErrorAction SilentlyContinue |
    Get-ItemProperty | Where-Object { $_.DisplayName -like "Rclone Explorer*" })
}
