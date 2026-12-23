# Shared by the Windows tests: sets up a copy of the app with three "clouds",
# finds and clicks things in the running app ($script:p), and takes screenshots
# into shots\.
Add-Type -AssemblyName System.Windows.Forms, System.Drawing, UIAutomationClient, UIAutomationTypes, WindowsBase
Add-Type @"
using System; using System.Text; using System.Collections.Generic; using System.Runtime.InteropServices;
public static class W {
  public delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr p);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c, string t);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int x, int y, uint d, UIntPtr e);
  [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageTimeout(IntPtr h, uint m, IntPtr w, IntPtr l, uint f, uint ms, out IntPtr r);
  // how long the window takes to answer, in milliseconds (at most 5000)
  public static double Answers(IntPtr h) {
    var t = System.Diagnostics.Stopwatch.StartNew(); IntPtr r;
    SendMessageTimeout(h, 0, IntPtr.Zero, IntPtr.Zero, 0, 5000, out r);
    return t.Elapsed.TotalMilliseconds;
  }
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  // the visible windows of every program: class and title
  public static string All() {
    var all = new StringBuilder();
    EnumWindows((h, p) => {
      if (IsWindowVisible(h)) {
        var t = new StringBuilder(256); var c = new StringBuilder(256);
        GetWindowText(h, t, 256); GetClassName(h, c, 256);
        all.AppendLine(c + " | " + t);
      }
      return true;
    }, IntPtr.Zero);
    return all.ToString();
  }
  public static List<string> Visible(uint pid) {
    var list = new List<string>();
    EnumWindows((h, p) => {
      uint wp; GetWindowThreadProcessId(h, out wp);
      if (wp == pid && IsWindowVisible(h)) {
        var sb = new StringBuilder(256); GetWindowText(h, sb, 256);
        RECT r; GetWindowRect(h, out r);
        // tooltips and menus are tiny or untitled popups; count real windows
        list.Add(sb.ToString() + " [" + (r.R - r.L) + "x" + (r.B - r.T) + " at " + r.L + "," + r.T + "]");
      }
      return true;
    }, IntPtr.Zero);
    return list;
  }
}
"@
New-Item -ItemType Directory -Force shots | Out-Null
$script:problems = @()
# the portable build with its own rclone, no question about importing, and three
# remotes that are folders in C:\clouds; returns the app's folder
$noQuestions = "[Settings]`nrclone=rclone/rclone.exe`nimportOffered=true`ncheckRcloneUpdates=false`ncheckAppUpdates=false`n"
function New-App($folder = "app", $zip = (Get-ChildItem dist\*-portable.zip).FullName) {
  Expand-Archive $zip -DestinationPath $folder
  $dir = (Resolve-Path "$folder\Rclone Explorer").Path
  if (-not (Test-Path "$dir\rclone\rclone.exe")) { throw "no rclone in $zip" }
  $conf = foreach ($d in "Photos", "Docs", "Music") { "[$d]`ntype = alias`nremote = C:/clouds/$d`n" }
  Set-Content "$dir\rclone\rclone.conf" ($conf -join "`n")
  Set-Content "$dir\Rclone Explorer.ini" $noQuestions
  return $dir
}
# a picture of the whole screen, or of one window
function Shot($name, $window = [IntPtr]::Zero) {
  $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
  $x = 0; $y = 0; $w = $b.Width; $hh = $b.Height
  if ($window -ne [IntPtr]::Zero) {
    [W]::SetForegroundWindow($window) | Out-Null
    Start-Sleep -Milliseconds 900
    $r = New-Object W+RECT
    [W]::GetWindowRect($window, [ref]$r) | Out-Null
    $x = $r.L; $y = $r.T; $w = $r.R - $r.L; $hh = $r.B - $r.T
  }
  $bmp = New-Object System.Drawing.Bitmap $w, $hh
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.CopyFromScreen($x, $y, 0, 0, $bmp.Size)
  $bmp.Save("shots\$name.png", [System.Drawing.Imaging.ImageFormat]::Png)
  $g.Dispose(); $bmp.Dispose()
}
# after each step: exactly the windows expected, nothing more
function Check($step, $expected) {
  Start-Sleep -Seconds 2
  Shot $step
  $wins = [W]::Visible([uint32]$script:p.Id)
  Write-Host "$step : $($wins.Count) window(s)"
  $wins | ForEach-Object { Write-Host "    $_" }
  if ($wins.Count -ne $expected) { $script:problems += "$step : $($wins.Count) windows, expected $expected : $($wins -join ' ; ')" }
}
function Wheel($by) { # over the content of the window in front
  $r = [System.Windows.Automation.AutomationElement]::FromHandle([W]::GetForegroundWindow()).Current.BoundingRectangle
  [W]::SetCursorPos([int]($r.X + $r.Width * 0.97), [int]($r.Y + $r.Height * 0.6)) | Out-Null
  [W]::mouse_event(0x800, 0, 0, [BitConverter]::ToUInt32([BitConverter]::GetBytes([int]$by), 0), [UIntPtr]::Zero)
}
function Find($text) {
  for ($i = 0; $i -lt 20; $i++) {
    # not in sight: perhaps further down the page, or up
    if ($i -eq 8) { Wheel -1200 } elseif ($i -eq 14) { Wheel 2400 }
    $cond = New-Object System.Windows.Automation.AndCondition(
      (New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::ProcessIdProperty, $script:p.Id)),
      (New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::NameProperty, $text)))
    # What can be seen and used now, as a page in the background may hold the
    # same name: first in the window in front (a question may have a button
    # named like one behind it), and a button before a text. Windows sometimes
    # answers with an error while the window changes: asked again.
    try {
      $any = $null
      $front = [System.Windows.Automation.AutomationElement]::FromHandle([W]::GetForegroundWindow())
      foreach ($root in $front, [System.Windows.Automation.AutomationElement]::RootElement) {
        foreach ($el in $root.FindAll([System.Windows.Automation.TreeScope]::Descendants, $cond)) {
          $c = $el.Current
          if (-not $c.IsEnabled -or $c.IsOffscreen -or $c.BoundingRectangle.Width -le 0) { continue }
          if ($c.ControlType -eq [System.Windows.Automation.ControlType]::Button) { return $el }
          if (-not $any) { $any = $el }
        }
        if ($any) { return $any }
      }
    } catch { Write-Host "  (asking Windows again: $($_.Exception.Message))" }
    Start-Sleep -Milliseconds 500
  }
  Write-Host "nothing called '$text' on screen, only: $((Get-Texts) -join ' | ')"
  Shot "missing"
  throw "nothing called '$text' on screen"
}
# every text the app shows now
function Get-Texts() {
  $cond = New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::ProcessIdProperty, $script:p.Id)
  [System.Windows.Automation.AutomationElement]::RootElement.FindAll([System.Windows.Automation.TreeScope]::Descendants, $cond) |
    ForEach-Object { $_.Current.Name } | Where-Object { $_ }
}
# a real mouse click in the middle of the element
function Click($text, [switch]$Double, $hold = 0) { # hold: ms until the button is let go
  $r = (Find $text).Current.BoundingRectangle
  # further down the page, or only half in sight: scrolled first, as a person would
  for ($i = 0; ; $i++) {
    $at = $null
    try { $at = [System.Windows.Automation.AutomationElement]::FromPoint((New-Object System.Windows.Point(($r.X + $r.Width / 2), ($r.Y + $r.Height / 2)))) } catch {}
    $c = (Find $text).Current
    if ($c.ControlType -ne [System.Windows.Automation.ControlType]::Button -or ($at -and $at.Current.Name -eq $c.Name)) { break }
    if ($i -eq 15) { Shot "missing"; throw "'$text' cannot be scrolled into sight" }
    Write-Host "  ('$text' is not all in sight: scrolling)"
    $w = [System.Windows.Automation.AutomationElement]::FromHandle([W]::GetForegroundWindow()).Current.BoundingRectangle
    if ($r.Y -lt $w.Y + $w.Height / 3) { Wheel 360 } else { Wheel -360 }
    Start-Sleep -Milliseconds 900
    $r = (Find $text).Current.BoundingRectangle
  }
  [W]::SetCursorPos([int]($r.X + $r.Width / 2), [int]($r.Y + $r.Height / 2)) | Out-Null
  Start-Sleep -Milliseconds 200
  $n = 1; if ($Double) { $n = 2 }
  for ($i = 0; $i -lt $n; $i++) {
    [W]::mouse_event(0x2, 0, 0, 0, [UIntPtr]::Zero)
    if ($hold) { Start-Sleep -Milliseconds $hold }
    [W]::mouse_event(0x4, 0, 0, 0, [UIntPtr]::Zero)
    Start-Sleep -Milliseconds 80
  }
}
function Front() {
  $script:p.Refresh()
  [W]::SetForegroundWindow($script:p.MainWindowHandle) | Out-Null
  Start-Sleep -Milliseconds 400
}
