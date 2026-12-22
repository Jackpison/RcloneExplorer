# Turns a finished build (build\) into the app folder people get, starts it once,
# and packs the portable zip: "dist\Rclone Explorer" and dist\*-portable.zip.
# Run from the repository's top folder, with Qt and Visual Studio installed.
$ErrorActionPreference = "Stop"
$ver = (Get-Content VERSION -First 1).Trim()
$dir = "dist\Rclone Explorer"
New-Item -ItemType Directory -Force $dir | Out-Null
Copy-Item build\build\RcloneExplorer.exe "$dir\Rclone Explorer.exe"
# Properties > Details of the exe must show this version too
$fv = (Get-Item "$dir\Rclone Explorer.exe").VersionInfo
if ($fv.ProductVersion -ne $ver -or $fv.FileVersion -ne $ver) {
  throw "exe version is $($fv.ProductVersion)/$($fv.FileVersion), expected $ver"
}

# Qt plugins go into qt\plugins (found via qt.conf) instead of seven
# folders next to the exe; plugin types the app does not use are
# skipped. Qt and VC++ DLLs must stay next to the exe: Windows loads
# them before any app code runs.
windeployqt --release --no-translations --no-system-d3d-compiler `
            --no-opengl-sw --no-compiler-runtime `
            --skip-plugin-types styles,generic,networkinformation `
            --plugindir "$dir\qt\plugins" "$dir\Rclone Explorer.exe"
@(
  "[Paths]"
  "Plugins = qt/plugins"
) | Set-Content -Encoding ascii "$dir\qt.conf"

# App-local VC++ runtime: the folder runs on a clean Windows install.
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$redist = Get-ChildItem "$vs\VC\Redist\MSVC" -Directory | Where-Object { $_.Name -match '^\d' } | Sort-Object Name -Descending | Select-Object -First 1
$crt = Get-ChildItem "$($redist.FullName)\x64" -Directory -Filter "Microsoft.VC*.CRT" | Select-Object -First 1
Copy-Item "$($crt.FullName)\*.dll" $dir
# Keep only the runtime DLLs something in the folder loads (directly
# or through another runtime DLL); the rest of Microsoft's set
# (concrt, vccorlib, ...) only cluttered the folder.
$dumpbin = Get-ChildItem "$vs\VC\Tools\MSVC" -Recurse -Filter dumpbin.exe |
  Where-Object { $_.FullName -match 'Hostx64\\x64' } | Select-Object -First 1
if (-not $dumpbin) { throw "dumpbin not found" }
$crtNames = @(Get-ChildItem "$($crt.FullName)\*.dll" | ForEach-Object { $_.Name.ToLower() })
$keep = [System.Collections.Generic.HashSet[string]]::new()
$queue = [System.Collections.Generic.Queue[string]]::new()
Get-ChildItem $dir -Recurse -File -Include *.exe, *.dll |
  Where-Object { $crtNames -notcontains $_.Name.ToLower() } |
  ForEach-Object { $queue.Enqueue($_.FullName) }
while ($queue.Count -gt 0) {
  $f = $queue.Dequeue()
  $deps = & $dumpbin.FullName /nologo /dependents $f
  if ($LASTEXITCODE -ne 0) { throw "dumpbin failed on $f" }
  foreach ($line in $deps) {
    $d = $line.Trim().ToLower()
    if ($crtNames -contains $d -and $keep.Add($d)) { $queue.Enqueue((Join-Path $dir $d)) }
  }
}
if (-not $keep.Contains('vcruntime140.dll') -or -not $keep.Contains('msvcp140.dll')) {
  throw "runtime check found too little: $($keep -join ', ')"
}
foreach ($n in $crtNames) {
  if (-not $keep.Contains($n)) { Remove-Item (Join-Path $dir $n); Write-Host "Not shipped (nothing loads it): $n" }
}
Write-Host "Runtime DLLs shipped: $(($keep | Sort-Object) -join ', ')"

& "$PSScriptRoot\get-rclone.ps1" -To "$dir\rclone"

# Presence of "Rclone Explorer.ini" switches on portable mode. Paths are
# relative to the exe, so the folder can live anywhere (USB stick...).
@(
  "[Settings]"
  "rclone=rclone/rclone.exe"
  "checkRcloneUpdates=true"
) | Set-Content -Encoding ascii "$dir\Rclone Explorer.ini"

# remote logos shipped by default (users can add or replace files)
New-Item -ItemType Directory -Force "$dir\icons\remotes" | Out-Null
Copy-Item icons\remotes\*.png "$dir\icons\remotes\"
Copy-Item docs\remote-icons.md "$dir\icons\remotes\README.md"
New-Item -ItemType Directory -Force "$dir\docs" | Out-Null
Copy-Item README.md, LICENSE, CHANGELOG.md, docs\Rclone-Explorer-Guide.pdf, docs\Icon-licenses.txt "$dir\docs\"

# Smoke test of the packaged folder: the app must start with this
# layout (platform plugin via qt.conf, image formats, TLS).
$p = Start-Process -FilePath "$dir\Rclone Explorer.exe" -ArgumentList "--selftest" `
       -PassThru -NoNewWindow -RedirectStandardOutput selftest.txt
if (-not $p.WaitForExit(90000)) { $p.Kill(); throw "self-test timed out" }
$out = (Get-Content selftest.txt -Raw)
Write-Host $out
if ($p.ExitCode -ne 0) { throw "self-test failed ($($p.ExitCode)): $($out -replace '\s+',' ')" }
# The list of the app's files: the next in-app update puts aside the
# files a newer version no longer ships (see AppUpdate::apply).
$root = (Resolve-Path $dir).Path
Get-ChildItem $dir -Recurse -File |
  ForEach-Object { $_.FullName.Substring($root.Length + 1).Replace('\', '/') } |
  Where-Object { $_ -ne 'app-files.txt' } | Sort-Object |
  Set-Content -Encoding utf8NoBOM "$dir\app-files.txt"
Compress-Archive "$dir" "dist\RcloneExplorer-$ver-windows-x64-portable.zip"
if ($env:GITHUB_ENV) { "VERSION=$ver" | Out-File -Append $env:GITHUB_ENV }
