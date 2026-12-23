# Downloads the newest official rclone for Windows, checks it against rclone's
# published checksums, and puts rclone.exe into the folder given.
param([Parameter(Mandatory)][string]$To)
$ErrorActionPreference = "Stop"
$tmp = Join-Path ([IO.Path]::GetTempPath()) "get-rclone-$PID"
New-Item -ItemType Directory -Force $tmp, $To | Out-Null
$tag = (Invoke-WebRequest -Uri https://downloads.rclone.org/version.txt -UseBasicParsing).Content.Trim() -replace '^rclone\s+', ''
if ($tag -notmatch '^v\d+\.\d+\.\d+$') { throw "not a version: $tag" }
$zip = "rclone-$tag-windows-amd64.zip"
Invoke-WebRequest "https://downloads.rclone.org/$tag/$zip" -OutFile "$tmp\$zip"
Invoke-WebRequest "https://downloads.rclone.org/$tag/SHA256SUMS" -OutFile "$tmp\SHA256SUMS"
$expected = (Select-String -Path "$tmp\SHA256SUMS" -Pattern "^([0-9a-f]{64})\s+$([regex]::Escape($zip))$").Matches[0].Groups[1].Value
if ((Get-FileHash "$tmp\$zip" -Algorithm SHA256).Hash.ToLower() -ne $expected) { throw "rclone checksum mismatch" }
Expand-Archive "$tmp\$zip" -DestinationPath "$tmp\x"
Copy-Item (Get-ChildItem "$tmp\x" -Recurse -Filter rclone.exe).FullName $To
Remove-Item -Recurse -Force $tmp
Write-Host "rclone $tag"
