# Downloads Qt for Windows from Qt's own server: only the two parts the app
# uses, each checked against the checksum below. The installer the other
# systems use (aqtinstall 3.3) cannot read the Windows list of Qt 6.11+.
# New version: change the four values, the checksums are next to the files.
$ErrorActionPreference = "Stop"
$ver = "6.11.3"
$build = "6.11.3-0-202610220312"
$parts = @{
  qtbase = "68be61b613b963daf206834fdcc57dd3b84baff3082e50679e5846ca4a7a8b86"
  qtsvg  = "e8c789e1a059601dd82114dd9560952891e7c8e94e1cb291166eb61d74800353"
}
$id = "qt6_" + $ver.Replace(".", "")
$from = "https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/$id/${id}_msvc2022_64/" +
        "qt.qt6.$($ver.Replace('.', '')).win64_msvc2022_64"
$tmp = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { $env:TEMP }
$to = "$tmp\Qt\$ver\msvc2022_64"
New-Item -ItemType Directory -Force $to | Out-Null
foreach ($part in $parts.Keys) {
  $name = "$build$part-Windows-Windows_11_24H2-MSVC2022-Windows-Windows_11_24H2-X86_64.7z"
  curl.exe --retry 5 --retry-all-errors -fsSL -o "$tmp\$part.7z" "$from/$name"
  if ($LASTEXITCODE -ne 0) { throw "could not download $part" }
  if ((Get-FileHash "$tmp\$part.7z" -Algorithm SHA256).Hash.ToLower() -ne $parts[$part]) { throw "$part checksum mismatch" }
  7z x -y "-o$to" "$tmp\$part.7z" | Out-Null
  if ($LASTEXITCODE -ne 0) { throw "could not unpack $part" }
  Remove-Item "$tmp\$part.7z"
}
if (-not (Test-Path "$to\lib\cmake\Qt6\Qt6Config.cmake")) { throw "Qt is not where it should be" }
if ($env:GITHUB_ENV) {
  "CMAKE_PREFIX_PATH=$to" >> $env:GITHUB_ENV
  "$to\bin" >> $env:GITHUB_PATH
}
Write-Host "Qt $ver in $to"
