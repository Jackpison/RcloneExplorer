# Uses the Mirror page of the Windows build like a person would: real clicks,
# real files, the shipped app and rclone. The "clouds" are folders on this
# machine. Every scenario starts with fresh folders and a fresh app; a failure
# is noted and the next one still runs.
param([Parameter(Mandatory)][ValidateSet("make", "run", "trouble", "large")][string]$Part)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot/helpers.ps1"
try { Set-DisplayResolution -Width 1920 -Height 1080 -Force | Out-Null } catch { Write-Host "screen size stays: $_" }

$app = New-App

$id = "6f1d2f0e-6c0b-4d55-9f6e-0a1b2c3d4e5f"
$pc = "C:\my\Work"; $cloud = "C:\clouds\Music\Work"
$both = '[{"id":"{' + $id + '}","sourceRemote":"","sourcePath":"C:/my/Work","targets":[],"bothWaysWith":[{"remote":"Music","path":"Work"}],"exclude":[],"mode":"trash","exportGoogleDocs":false}]'
$script:failed = @()

function Stop-App {
  if ($script:p -and -not $script:p.HasExited) { Stop-Process -Id $script:p.Id -Force }
  Get-Process rclone, "Rclone Explorer" -ErrorAction SilentlyContinue | Stop-Process -Force
  Start-Sleep -Seconds 1
}
function Start-App($settings = "", $settle = 1000) {
  Stop-App
  Set-Content "$app\Rclone Explorer.ini" "[Settings]`nrclone=rclone/rclone.exe`nimportOffered=true`ncheckRcloneUpdates=false`ncheckAppUpdates=false`nhomeGetStarted=false`n$settings"
  $script:p = Start-Process "$app\Rclone Explorer.exe" -PassThru
  Start-Sleep -Seconds 8
  Front; Click "Mirror"; Start-Sleep -Milliseconds $settle
}
function Fresh($mirrors) {
  Stop-App
  foreach ($d in "C:\my", "C:\clouds") { if (Test-Path $d) { Remove-Item -LiteralPath "\\?\$d" -Recurse -Force } }
  foreach ($d in $pc, $cloud, "C:\clouds\Photos\Trip", "C:\clouds\Docs") { New-Item -ItemType Directory -Force $d | Out-Null }
  Remove-Item "$app\two-way", "$app\mirror_history.json" -Recurse -Force -ErrorAction SilentlyContinue
  Set-Content "$app\mirrors.json" $mirrors
}
function Tree($dir) { (Get-ChildItem $dir -Recurse -File | ForEach-Object { $_.FullName.Substring($dir.Length + 1) } | Sort-Object) -join ' | ' }
function Until($what, [scriptblock]$ok, $seconds = 30) {
  for ($i = 0; $i -lt $seconds * 2; $i++) { if (& $ok) { Write-Host "  ok: $what"; return }; Start-Sleep -Milliseconds 500 }
  Write-Host "  PC:    $(Tree 'C:\my')"; Write-Host "  Cloud: $(Tree 'C:\clouds')"
  throw "did not happen: $what"
}
# waits for a text on screen that matches, and says it
function Says($pattern, $seconds = 40) {
  $root = [System.Windows.Automation.AutomationElement]::RootElement
  $mine = New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::ProcessIdProperty, $script:p.Id)
  for ($i = 0; $i -lt $seconds * 2; $i++) {
    # Windows sometimes answers with an error while the window changes: asked again
    try { $all = $root.FindAll([System.Windows.Automation.TreeScope]::Descendants, $mine) } catch { Start-Sleep -Milliseconds 500; continue }
    $names = @($all | ForEach-Object { try { $_.Current.Name } catch { } })
    $hit = @($names | Where-Object { $_ -match $pattern })
    if ($hit) { Write-Host "  says: $($hit[0])"; return $hit[0] | Out-Null }
    Start-Sleep -Milliseconds 500
  }
  throw "nothing on screen says '$pattern'. On screen: $(($names | Where-Object { $_ } | Select-Object -Unique -First 60) -join ' ; ')"
}
function Gone($pattern) {
  Start-Sleep -Seconds 1
  $said = $true; try { Says $pattern 2 } catch { if ("$_" -notmatch 'nothing on screen says') { throw }; $said = $false }
  if ($said) { throw "still on screen: '$pattern'" }
  Write-Host "  gone: $pattern"
}
function Keys($k) { [System.Windows.Forms.SendKeys]::SendWait($k); Start-Sleep -Milliseconds 500 }
function Same($file) { (Get-FileHash -LiteralPath "$pc\$file").Hash -eq (Get-FileHash -LiteralPath "$cloud\$file").Hash }
function Scenario($name, [scriptblock]$body) {
  Write-Host "=== $name"
  $script:scenario = $name -replace '[^a-z0-9]+', '-'
  try { & $body; Shot "$($script:scenario)-end"; Write-Host "PASS: $name" }
  catch { Shot "$($script:scenario)-FAILED"; Write-Host "FAIL: $name : $_"; $script:failed += "$name : $_" }
}
function Snap($what) { Start-Sleep -Milliseconds 700; Shot "$($script:scenario)-$what" }
function Files($dir, $from, $to, $text) { $from..$to | ForEach-Object { Set-Content "$dir\file$_.txt" "$text $_" } }

if ($Part -eq "make") {
  Scenario "new mirror by hand" {
    Fresh '[]'; Files $pc 1 6 "pc"
    Start-App; Snap "empty-page"
    Click "New mirror"; Snap "window"
    Click "Choose…"; Snap "menu"; Keys "{DOWN}{ENTER}"; Start-Sleep -Seconds 3; Snap "windows-folder-dialog"
    Keys "$pc{ENTER}"; Start-Sleep -Seconds 1
    if (@([W]::Visible([uint32]$script:p.Id) | Where-Object { $_ -match 'Choose a folder on this PC' })) { Keys "{ENTER}"; Start-Sleep -Seconds 1 }
    Says '6 files'
    Click "Choose…"; Keys "{DOWN}{DOWN}{ENTER}"; Start-Sleep -Seconds 3; Snap "picker"
    Says 'There is no folder .Work. here yet'
    Click "Select"; Start-Sleep -Seconds 2
    Click "Both ways"; Snap "both-ways"
    Click "Skip some files (optional)"; Snap "skip-open"; Click "Skip some files (optional)"
    Click "Save mirror"; Start-Sleep -Seconds 2; Snap "card"
    Click "Check"; Says 'does not exist yet|6 to send'; Snap "check-first"
    Click "Sync"; Says '6 sent'; Says 'In sync'
  }
  Scenario "edit, history and menus" {
    Fresh $both; Files $pc 1 4 "pc"; Files $cloud 5 6 "cloud"
    Start-App "theme=1"; Click "Sync"; Says '4 sent'; Says '2 received'; Says 'In sync'; Snap "light"
    Click "Show files"; Snap "light-files"
    Click "Edit"; Start-Sleep -Seconds 2; Snap "light-edit"; Keys "{ESC}"
    Click "Manual"; Start-Sleep -Seconds 1; Snap "light-schedule"; Keys "{ESC}"
    Click "History"; Start-Sleep -Seconds 1; Snap "light-history"; Keys "{ESC}"
    if (@([W]::Visible([uint32]$script:p.Id)).Count -ne 1) { throw "windows left open: $([W]::Visible([uint32]$script:p.Id) -join ' ; ')" }
    # a removed mirror takes its last result with it, also on Home
    Says 'Sync complete'; Click "Remove"; Start-Sleep -Seconds 1; Snap "remove"; Click "Remove"
    Says 'No mirrors yet'; Gone 'Sync complete'
    Click "Home"; Says 'Nothing scheduled'; Gone 'Mirrors in sync'
    if ((Tree $pc) -ne (Tree $cloud) -or -not (Tree $pc)) { throw "removing the mirror touched the files" }
  }
  Scenario "one way mirror as before" {
    Fresh '[{"id":"{22222222-2222-4222-8222-222222222222}","sourceRemote":"Photos","sourcePath":"Trip","targets":[{"remote":"Docs","path":"Trip"},{"remote":"","path":"C:/my/Trip"}],"exclude":["*.tmp"],"mode":"trash","exportGoogleDocs":false}]'
    $s = "C:\clouds\Photos\Trip"; Files $s 1 5 "photo"; Set-Content "$s\skip.tmp" "x"
    New-Item -ItemType Directory -Force "C:\clouds\Docs\Trip" | Out-Null; Set-Content "C:\clouds\Docs\Trip\only-here.txt" "extra"
    Start-App; Snap "card"; Click "Check"; Says '1 to move to trash'; Snap "check"
    if (-not (Test-Path "C:\clouds\Docs\Trip\only-here.txt")) { throw "a check removed a file" }
    Click "Sync"; Says 'Sync complete'
    Until "both copies match" { (Tree "C:\clouds\Docs\Trip") -eq (Tree "C:\my\Trip") -and (Tree "C:\my\Trip") -eq "file1.txt | file2.txt | file3.txt | file4.txt | file5.txt" }
    if (-not (Get-ChildItem "C:\clouds\Docs\_SyncTrash" -Recurse -Filter only-here.txt)) { throw "the extra file is not in the trash" }
    Remove-Item "$s\file2.txt"; Click "Sync"
    Until "a removal follows" { -not (Test-Path "C:\my\Trip\file2.txt") -and -not (Test-Path "C:\clouds\Docs\Trip\file2.txt") }
    if (@(Get-ChildItem $s).Count -ne 5) { throw "the source changed: $(Tree $s)" }
    Says 'Matches'
  }
}

if ($Part -eq "run") {
  Scenario "odd names, long paths, read-only files" {
    Fresh $both; Files $pc 1 8 "pc"
    $odd = "ünï – 文件 🙂.txt", "[a] {b} #1 %20 & 'q' `$x.txt", "a, b; c=d!.txt", "UPPER lower.TXT"
    foreach ($n in $odd) { [IO.File]::WriteAllText("$pc\$n", "odd $n") }
    $deep = "$pc\" + ((1..6 | ForEach-Object { "a long folder name to go past the old limit $_" }) -join '\')
    New-Item -ItemType Directory -Force "\\?\$deep" | Out-Null; [IO.File]::WriteAllText("\\?\$deep\deep.txt", "deep"); Write-Host "  path of $("$deep\deep.txt".Length) letters"
    New-Item -ItemType Directory "$cloud\empty folder" | Out-Null
    Start-App; Click "Sync"; Says 'Sync complete'; Says 'In sync'
    foreach ($n in $odd) { if ([IO.File]::ReadAllText("$cloud\$n") -ne "odd $n") { throw "not copied well: $n" } }
    if (-not (Test-Path -LiteralPath ("\\?\" + $deep.Replace($pc, $cloud) + "\deep.txt"))) { throw "the long path was not copied" }
    if (-not (Test-Path "$pc\empty folder")) { throw "the empty folder was not copied" }
    Set-ItemProperty "$pc\file1.txt" IsReadOnly $true
    [IO.File]::WriteAllText("$cloud\file1.txt", "edited in the cloud"); [IO.File]::WriteAllText("$cloud\$($odd[0])", "new text"); Remove-Item -LiteralPath "$cloud\$($odd[1])"
    Rename-Item "$pc\UPPER lower.TXT" "upper LOWER.txt"
    Click "Sync"; Says 'Sync complete|Finished with problems'; Click "Show files"; Snap "names"
    Until "edits and removals arrive" { [IO.File]::ReadAllText("$pc\$($odd[0])") -eq "new text" -and -not (Test-Path -LiteralPath "$pc\$($odd[1])") -and (Get-Content "$pc\file1.txt") -eq "edited in the cloud" } 10
    Click "Sync"; Says 'already up to date'
    if (@(Get-ChildItem $pc -File).Count -ne @(Get-ChildItem $cloud -File).Count) { throw "not the same: $(Tree $pc) // $(Tree $cloud)" }
  }
  Scenario "a whole cloud, from its top level" { # issue #6
    Fresh $both.Replace('"path":"Work"', '"path":""')
    $top = "C:\clouds\Music"; Remove-Item $top -Recurse -Force; New-Item -ItemType Directory "$top\Taxes" | Out-Null
    Files $pc 1 3 "pc"; Set-Content "$top\budget.txt" "cloud"; Set-Content "$top\Taxes\2025.txt" "cloud"
    Start-App; Says 'Everything'; Click "Sync"; Says 'In sync'
    Until "both sides hold all five" { (Tree $pc) -eq (Tree $top) -and (Tree $pc) -eq "budget.txt | file1.txt | file2.txt | file3.txt | Taxes\2025.txt" }
    Remove-Item "$pc\file2.txt"; Set-Content "$top\Taxes\new.txt" "from the web"; Click "Sync"
    Until "changes went both ways" { (Test-Path "$pc\Taxes\new.txt") -and -not (Test-Path "$top\file2.txt") }
    if (-not (Get-ChildItem "$top\_SyncTrash" -Recurse -Filter file2.txt)) { throw "the removed file is not in the trash" }
    Click "Sync"; Says 'up to date'
    if (Test-Path "$pc\_SyncTrash") { throw "the trash was copied to the PC" }
  }
  Scenario "schedule runs by itself" {
    Fresh $both; Files $pc 1 6 "pc"
    Start-App "`n[MirrorSchedules]`n$id=interval|1|00:00|127"; Says 'Every minute'; Snap "chip"
    Start-Sleep -Seconds 75
    if (Get-ChildItem $cloud) { throw "the first sync started by itself" }
    Click "Sync"; Says 'In sync'
    Set-Content "$pc\file1.txt" "edited on the pc, longer"; Set-Content "$cloud\new.txt" "new in the cloud"
    Until "the schedule synced both ways" { (Get-Content "$cloud\file1.txt") -eq "edited on the pc, longer" -and (Test-Path "$pc\new.txt") } 90
  }
  Scenario "many files stopped and forced" {
    Fresh $both; Files $pc 1 30 "pc"
    Start-App; Click "Sync"; Says 'In sync'
    1..20 | ForEach-Object { Remove-Item "$pc\file$_.txt" }
    Click "Sync"; Says 'Stopped for safety: 20 of 30 files missing on this PC'
    if (@(Get-ChildItem $cloud -File).Count -ne 30) { throw "files were removed" }
    Click "Sync anyway…"; Start-Sleep -Seconds 1; Snap "question"; Click "Sync anyway"
    Says '20 to trash'
    if (@(Get-ChildItem $cloud -File).Count -ne 10) { throw "not removed: $(Tree $cloud)" }
    if (@(Get-ChildItem "C:\clouds\Music\_SyncTrash" -Recurse -File).Count -ne 20) { throw "not in the trash" }
  }
}

if ($Part -eq "trouble") {
  Scenario "a file open in another program" {
    Fresh $both; Files $pc 1 8 "pc"
    Start-App; Click "Sync"; Says 'In sync'
    Set-Content "$cloud\file1.txt" "edited in the cloud"; Set-Content "$cloud\file2.txt" "edited too"; Set-Content "$pc\file3.txt" "edited on the pc"
    $open = [IO.File]::Open("$pc\file1.txt", "Open", "ReadWrite", "Read") # as Office opens a document
    try { Click "Sync"; Start-Sleep -Seconds 3; Says 'file1.txt is open in another program'; Snap "while-open"; Write-Host "  PC file1: $([IO.File]::ReadAllText("$cloud\file1.txt").Trim())" }
    finally { $open.Close() }
    Click "Sync"; Start-Sleep -Seconds 3; Says 'Sync complete|Finished with problems|Stopped'; Snap "after-closing"
    Until "all edits arrive once it is closed" { (Get-Content "$pc\file1.txt") -eq "edited in the cloud" -and (Get-Content "$pc\file2.txt") -eq "edited too" -and (Get-Content "$cloud\file3.txt") -eq "edited on the pc" } 10
  }
  Scenario "folder gone and back" {
    Fresh $both; Files $pc 1 8 "pc"
    Start-App; Click "Sync"; Says 'In sync'
    Rename-Item $pc "Away"; Click "Sync"; Says 'The folder on this PC was not found'; Snap "gone"
    if (Test-Path $pc) { throw "the folder was created again" }
    if (@(Get-ChildItem $cloud -File).Count -ne 8) { throw "files were removed" }
    New-Item -ItemType Directory $pc | Out-Null; Click "Sync"; Says 'the folder on this PC is empty'; Snap "empty"
    if (@(Get-ChildItem $cloud -File).Count -ne 8) { throw "files were removed" }
    Remove-Item $pc; Rename-Item "C:\my\Away" "Work"; Set-Content "$pc\file1.txt" "back, and edited"
    Click "Sync"; Until "it carries on" { (Get-Content "$cloud\file1.txt") -eq "back, and edited" }
  }
  Scenario "a big folder renamed" {
    Fresh $both; New-Item -ItemType Directory "$pc\Old name" | Out-Null; Files "$pc\Old name" 1 30 "pc"
    Start-App; Click "Sync"; Says 'In sync'
    Rename-Item "$pc\Old name" "New name"; Click "Sync"
    Until "the new name in the cloud" { (Test-Path "$cloud\New name\file30.txt") -and -not (Test-Path "$cloud\Old name\file30.txt") }
    Says 'Sync complete'; Says 'In sync'
    if (@(Get-ChildItem "$cloud\New name" -File).Count -ne 30) { throw "files are missing: $(Tree $cloud)" }
  }
  Scenario "a file here, a folder of that name there" {
    Fresh $both; Files $pc 1 4 "pc"
    Start-App; Click "Sync"; Says 'In sync'
    Set-Content "$pc\Plans" "a file"; New-Item -ItemType Directory "$cloud\Plans" | Out-Null; Set-Content "$cloud\Plans\in.txt" "in a folder"
    # the file is the newer one: rclone can't settle that, the app says what to do
    (Get-Item "$cloud\Plans").LastWriteTime = (Get-Date).AddHours(-1)
    Click "Sync"; Says 'Plans is a file on one side and a folder on the other'; Snap "clash"
    Rename-Item "$pc\Plans" "Plans.txt"; Click "Sync"
    Until "both are on both sides" { (Test-Path "$pc\Plans\in.txt") -and (Test-Path "$cloud\Plans.txt") }
  }
  Scenario "a file here, a newer folder of that name there" {
    Fresh $both; Files $pc 1 4 "pc"
    Start-App; Click "Sync"; Says 'In sync'
    Set-Content "$pc\Plans" "a file"; (Get-Item "$pc\Plans").LastWriteTime = (Get-Date).AddHours(-1)
    New-Item -ItemType Directory "$cloud\Plans" | Out-Null; Set-Content "$cloud\Plans\in.txt" "in a folder"
    Click "Sync"; Says 'Sync complete'
    foreach ($side in $pc, $cloud) {
      if ((Get-Content "$side\Plans.conflict1") -ne "a file") { throw "the file was lost in $side" }
      if ((Get-Content "$side\Plans\in.txt") -ne "in a folder") { throw "the folder was lost in $side" }
    }
  }
  Scenario "a click while the counts of the folders arrive" {
    Fresh $both; Files $pc 1 4 "pc"
    Start-App -settle 0; Click "Sync" -hold 4000; Says 'In sync'
  }
  Scenario "stop halfway, then go on" {
    Fresh $both; Files $pc 1 6 "pc"
    Start-App "bandwidthLimit=4M"; Click "Sync"; Says 'In sync'
    1..6 | ForEach-Object { $b = New-Object byte[] 24MB; [Random]::new($_).NextBytes($b); [IO.File]::WriteAllBytes("$pc\big$_.bin", $b) }
    Click "Sync"; Start-Sleep -Seconds 5; Snap "running"
    $t = [Diagnostics.Stopwatch]::StartNew(); Click "Stop"; Snap "stopping"; Says 'The next sync carries on' 70
    Write-Host "  stopped after $([int]$t.Elapsed.TotalSeconds) s"
    # the app counts the folders again after a stop: that rclone ("size") may run
    # and Windows may need a moment to clear away the one that was stopped
    for ($i = 0; $i -lt 20; $i++) {
      $left = Get-CimInstance Win32_Process -Filter "Name='rclone.exe'" | Where-Object { $_.CommandLine -notmatch ' size ' }
      if (-not $left) { break }
      Start-Sleep -Milliseconds 500
    }
    if ($left) { throw "rclone still runs: $($left.CommandLine -join ' ; ')" }
    if (Get-ChildItem $cloud -Filter *.partial) { throw "half a file was left: $(Tree $cloud)" }
    Start-App; Click "Sync"; Says 'Sync complete'
    1..6 | ForEach-Object { if (-not (Same "big$_.bin")) { throw "big$_.bin is not the same" } }
  }
  Scenario "app and rclone killed halfway" {
    Fresh $both; Files $pc 1 6 "pc"; Files $cloud 7 8 "cloud"
    Start-App "bandwidthLimit=4M"; Click "Sync"; Says 'In sync'
    1..3 | ForEach-Object { $b = New-Object byte[] 40MB; [Random]::new($_).NextBytes($b); [IO.File]::WriteAllBytes("$pc\big$_.bin", $b) }
    Set-Content "$cloud\file7.txt" "edited in the cloud"; Remove-Item "$cloud\file2.txt"
    Click "Sync"; Start-Sleep -Seconds 5; Stop-App
    Start-App; Snap "after"; Click "Sync"; Says 'Sync complete'; Snap "done"
    1..3 | ForEach-Object { if (-not (Same "big$_.bin")) { throw "big$_.bin is not the same" } }
    if ((Get-Content "$pc\file7.txt") -ne "edited in the cloud") { throw "an edit was lost" }
    Write-Host "  PC: $(Tree $pc)"; Write-Host "  Cloud: $(Tree $cloud)"
  }
}

if ($Part -eq "large") {
  Scenario "five thousand files, and the window keeps answering" {
    Fresh $both
    1..50 | ForEach-Object { $d = "$pc\folder $_"; New-Item -ItemType Directory $d | Out-Null; for ($f = 1; $f -le 100; $f++) { [IO.File]::WriteAllText("$d\file number $f.txt", "text $_ $f") } }
    Start-App
    $h = $script:p.MainWindowHandle
    function Measure-Answers($what, [scriptblock]$done) {
      $all = New-Object Collections.Generic.List[double]; $t = [Diagnostics.Stopwatch]::StartNew()
      do { 1..40 | ForEach-Object { $all.Add([W]::Answers($h)); Start-Sleep -Milliseconds 15 } } while (-not (& $done) -and $t.Elapsed.TotalSeconds -lt 240)
      $s = $all | Sort-Object
      Write-Host ("  {0}: {1:n0} s, window answers in {2:n1} ms (median), {3:n0} ms (99 of 100), {4:n0} ms (slowest); memory {5:n0} MB" -f $what, $t.Elapsed.TotalSeconds, $s[[int]($s.Count / 2)], $s[[int]($s.Count * 0.99)], $s[-1], ((Get-Process -Id $script:p.Id).PrivateMemorySize64 / 1MB))
      if ($s[-1] -gt 1000) { $script:failed += "$what : the window froze for $([int]$s[-1]) ms" }
    }
    $idle = { -not (Get-Process rclone -ErrorAction SilentlyContinue) }
    Click "Check"; Measure-Answers "check, 5000 new files" $idle; Says '5.?000 to send'; Snap "check"
    Click "Sync"; Measure-Answers "first sync, 5000 files" $idle; Says '5.?000 sent' 60; Says 'In sync' 60
    Click "Show files"; Measure-Answers "file list opened" { $true }; Snap "files"
    Click "Sync"; Measure-Answers "nothing changed" $idle; Says 'already up to date' 60
    Click "Transfers"; Snap "transfers"; Click "Mirror"
  }
}

Stop-App
if ($script:failed.Count -gt 0) {
  Write-Host "PROBLEMS:"; $script:failed | ForEach-Object { Write-Host "  $_" }
  throw "$($script:failed.Count) problem(s)"
}
Write-Host "MIRROR ($Part) OK"
