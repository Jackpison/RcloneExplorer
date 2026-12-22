# How light and quick the app feels on Windows: real mouse moves and clicks,
# while a second thread asks the window every few milliseconds whether it still
# answers. Prints, for every step, the processor time the app used, the longest
# time the window did not answer, and how often it took longer than one frame
# (16 ms). Run by windows-ui.yml, for the new build and for the latest release.
param([Parameter(Mandatory)][string]$Zip, [string]$Scale = "1", [string]$Name = "app")
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/helpers.ps1"
Add-Type @"
using System; using System.Diagnostics; using System.Runtime.InteropServices; using System.Threading;
public static class Meter {
  [DllImport("user32.dll")] static extern IntPtr SendMessageTimeout(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint ms, out IntPtr r);
  static volatile bool on; static Thread t; public static double Longest; public static int Slow; 
  public static void Begin(IntPtr h) {
    Longest = 0; Slow = 0; on = true;
    t = new Thread(() => { while (on) { var s = Stopwatch.StartNew(); IntPtr r;
      SendMessageTimeout(h, 0, IntPtr.Zero, IntPtr.Zero, 0, 5000, out r);
      double ms = s.Elapsed.TotalMilliseconds; if (ms > Longest) Longest = ms; if (ms > 16) Slow++; Thread.Sleep(2); } });
    t.Priority = ThreadPriority.AboveNormal; t.Start();
  }
  public static void End() { on = false; t.Join(); }
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int hh, bool paint);
}
"@
try { Set-DisplayResolution -Width 1920 -Height 1080 -Force | Out-Null } catch { }
Expand-Archive $Zip -DestinationPath $Name
$app = (Resolve-Path "$Name\Rclone Explorer").Path
New-Item -ItemType Directory -Force "$app\rclone" | Out-Null
Copy-Item "rc\*\rclone.exe" "$app\rclone\rclone.exe"
foreach ($d in "Photos", "Docs", "Music") { New-Item -ItemType Directory -Force "C:\clouds\$d\Sub" | Out-Null }
1..800 | ForEach-Object { [IO.File]::WriteAllText("C:\clouds\Photos\picture $_.txt", "p$_") }
Set-Content "$app\rclone\rclone.conf" "[Photos]`ntype = alias`nremote = C:/clouds/Photos`n`n[Docs]`ntype = alias`nremote = C:/clouds/Docs`n`n[Music]`ntype = alias`nremote = C:/clouds/Music`n"
Set-Content "$app\Rclone Explorer.ini" "[Settings]`nrclone=rclone/rclone.exe`nimportOffered=true`ncheckRcloneUpdates=false`ncheckAppUpdates=false`n"
Set-Content "$app\mirrors.json" '[{"id":"{6f1d2f0e-6c0b-4d55-9f6e-0a1b2c3d4e5f}","sourceRemote":"Photos","sourcePath":"Sub","targets":[{"remote":"Docs","path":"A"},{"remote":"Music","path":"B"}],"exclude":[],"mode":"trash","exportGoogleDocs":false},{"id":"{6f1d2f0e-6c0b-4d55-9f6e-0a1b2c3d4e50}","sourceRemote":"Docs","sourcePath":"Sub","targets":[{"remote":"Music","path":"C"}],"exclude":[],"mode":"trash","exportGoogleDocs":false}]'

$env:QT_SCALE_FACTOR = $Scale
$t = [Diagnostics.Stopwatch]::StartNew()
$script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
while ($script:p.MainWindowHandle -eq [IntPtr]::Zero -and $t.ElapsedMilliseconds -lt 20000) { Start-Sleep -Milliseconds 20; $script:p.Refresh() }
$shown = $t.ElapsedMilliseconds
Start-Sleep -Seconds 8; Front
$h = $script:p.MainWindowHandle
Write-Host ("[{0} x{1}] window after {2} ms, processor {3:n0} ms, memory {4:n0} MB" -f $Name, $Scale, $shown, $script:p.TotalProcessorTime.TotalMilliseconds, ($script:p.PrivateMemorySize64 / 1MB))
function Spot($text) { $r = (Find $text).Current.BoundingRectangle; ,@([int]($r.X + $r.Width / 2), [int]($r.Y + $r.Height / 2)) }
function Tap($at) { [W]::SetCursorPos($at[0], $at[1]) | Out-Null; Start-Sleep -Milliseconds 15; [W]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero); [W]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero) }
function Step($what, [scriptblock]$do, $settle = 500) {
  Start-Sleep -Milliseconds 400; $script:p.Refresh(); $c = $script:p.TotalProcessorTime.TotalMilliseconds
  [Meter]::Begin($h); & $do; Start-Sleep -Milliseconds $settle; [Meter]::End(); $script:p.Refresh()
  Write-Host ("[{0} x{1}] {2,-26} processor {3,6:n0} ms   longest wait {4,6:n1} ms   slow frames {5}" -f $Name, $Scale, $what, ($script:p.TotalProcessorTime.TotalMilliseconds - $c), [Meter]::Longest, [Meter]::Slow)
}
$at = @{}; foreach ($n in "Home", "Transfers", "Mirror", "Saved tasks", "Photos") { $at[$n] = Spot $n }
foreach ($n in "Transfers", "Mirror", "Saved tasks", "Home") { Step "open $n" { Tap $at[$n] } 900 }
Step "10 page changes" { 1..3 | ForEach-Object { foreach ($n in "Transfers", "Mirror", "Home") { Tap $at[$n]; Start-Sleep -Milliseconds 200 } } }
$r = New-Object W+RECT; [W]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.R - $r.L; $hh = $r.B - $r.T
foreach ($n in "Home", "Mirror") {
  Tap $at[$n]; Start-Sleep -Milliseconds 500
  Step "resize on $n (40)" { 1..40 | ForEach-Object { $k = if ($_ -le 20) { $_ } else { 40 - $_ }; [Meter]::MoveWindow($h, $r.L, $r.T, $w - 12 * $k, $hh - 6 * $k, $true) | Out-Null; Start-Sleep -Milliseconds 16 } }
  Step "mouse over $n" { 0..60 | ForEach-Object { [W]::SetCursorPos($r.L + 40 + ($w - 80) * ($_ % 20) / 20, $r.T + 100 + ($hh - 140) * [Math]::Floor($_ / 20) / 3) | Out-Null; Start-Sleep -Milliseconds 12 } }
}
Step "open a remote, 800 files" { Tap $at["Photos"]; } 3000
Shot "speed-$Name-files"
Step "scroll files (60)" { [W]::SetCursorPos($r.L + [int]($w * 0.5), $r.T + [int]($hh * 0.6)) | Out-Null; 1..60 | ForEach-Object { [W]::mouse_event(0x800, 0, 0, [uint32]([uint64]4294967296 - 120), [UIntPtr]::Zero); Start-Sleep -Milliseconds 14 } }
Step "select files (12)" { 0..11 | ForEach-Object { Tap @(($r.L + [int]($w * 0.4)), ($r.T + [int]($hh * 0.35) + $_ * 25)); Start-Sleep -Milliseconds 90 } }
Step "resize on files (40)" { 1..40 | ForEach-Object { $k = if ($_ -le 20) { $_ } else { 40 - $_ }; [Meter]::MoveWindow($h, $r.L, $r.T, $w - 12 * $k, $hh, $true) | Out-Null; Start-Sleep -Milliseconds 16 } }
$sw = $null; foreach ($n in "Switch to dark mode", "Switch to light mode", "Dark mode", "Light mode") { try { if (-not $sw) { $sw = Spot $n } } catch { } }
if (-not $sw) { $sw = @(($r.L + [int](236 * [double]$Scale)), ($r.T + [int](62 * [double]$Scale))) }
Step "light or dark" { Tap $sw } 1200
Shot "speed-$Name-dark"
Step "and back" { Tap $sw } 1200
Tap $at["Home"]; Step "nothing for 10 s, Home" { } 10000
Tap $at["Mirror"]; Start-Sleep -Seconds 2; Step "nothing for 10 s, Mirror" { } 10000
$script:p.Refresh(); Write-Host ("[{0} x{1}] at the end: memory {2:n0} MB, threads {3}, handles {4}" -f $Name, $Scale, ($script:p.PrivateMemorySize64 / 1MB), $script:p.Threads.Count, $script:p.HandleCount)
Stop-Process -Id $script:p.Id -Force; Get-Process rclone -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 1
