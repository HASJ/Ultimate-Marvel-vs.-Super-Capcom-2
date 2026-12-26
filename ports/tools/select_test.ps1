<#
.SYNOPSIS
  Scripted runs of the new select screens (ports/port/nl/select_*.c), one game at a time, with shots of their scenes.

.DESCRIPTION
  Build and install the port first. Every run is hidden and keeps its own config folder (.agent/rules/headless-test.md).
  A run is a case in a layout, a theme and an aspect, and its folder and its name in the report are
  layout-theme-aspect-case (ribbon-chrome-169-walk). The buttons that take each side's cursor to its team are found in
  include/sel_look_tbl.h, the table the game itself walks, so the cases are the same scenes in every layout.

    walk      a versus: the stage (900), browsing (1262), player 1's second member taken (1585), both choosing assists
              (1780), the teams whole and the speed (2090), and the way out (2204 to 2228)
    speed     player 1 chooses the speed while player 2 still looks for his third member (1990)
    undo      a pick is taken back with START, and another colour taken and given back
    same      both cursors on one cell
    alone     a one-player game with the characters that a new game has: the empty side, and the computer's team
    nosel     the layout's sheet is missing: plain shapes instead (the installed .SEL files are not touched)
    timing    the walk without shots, with the times of each frame (frames.txt). A scripted run waits for each painting and
              sheet that a thread makes, so that its shots are always the same (`start`, select_art.c and select_sheet.c):
              frames of 50 to 170 ms there are that wait, which no player has
    classic   the same in the classic screen: the same number of cursor moves, some of the characters are others
    gl, soft  one scene of the walk on the OpenGL 1 and the software renderer
    state     the walk into the fight twice, with this screen drawn and with the classic one over the same cursors: the
              game's state is the same in every frame (MVC2_STATE_LOG), and the pictures are not
    rollback  the same way to its end, and every frame goes back 8 frames and runs them again (MVC2_NET_STRESS): from the select on no frame
              differs
    replay    the same way is recorded, and its file plays back to the same state (--replay-verify) where
              MVC2_SELECT_LAYOUT says the classic grid: the file brings its layout. Only the select counts, to the last
              check before the fight loads (1620)

  Left out, as Classic has it too: a counter of the menu's text (str_cnt, src/sys_trans.c) differs in the frames before
  the cursors can move (746 to 1059) when they are run again, a replay's checks need the software renderer, and from the fight's load on a replay
  sometimes differs (bead mvc2-naomi-dc-0ast).

  The theme is nothing of the game's state, so state, rollback and replay run in the first of the themes only.

  report.json in the out folder has two parts: `results`, which is the same on every run of the same build, and `run`, the
  times and the paths. A run passes when the game ends with exit code 0, takes every shot and logs no error, and what its
  case asks holds.

.PARAMETER Exe
  The game, by default the installed build's. It has to exist.
.PARAMETER Disc
  The game data's folder, by default the installed build's.
.PARAMETER Out
  Where the runs and report.json go, by default ports/build/select_test. A run's folder is made anew, the others are kept.
.PARAMETER Layouts
  ribbon, globe, spread, reels: some of them, with commas.
.PARAMETER Themes
  chrome, panel, jazz.
.PARAMETER Aspects
  16:9, 4:3.
.PARAMETER Cases
  Names of the list above.
.PARAMETER Shots
  Frames to be shot in place of the cases' own.
.PARAMETER Frames
  The run's length, in place of the cases' own.

  Exit code 0: every run passed; 1: one did not; 2: one was stopped after TimeoutSec, which on a busy PC says nothing.
#>
param(
    [string]$Exe = '',
    [string]$Disc = '',
    [string]$Out = '',
    [string]$Layouts = 'ribbon,globe,spread,reels',
    [string]$Themes = 'chrome,panel,jazz',
    [string]$Aspects = '16:9',
    [string]$Cases = 'walk',
    [string]$Shots = '',
    [int]$Frames = 0,
    [int]$TimeoutSec = 1200
)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
if (-not $Exe) { $Exe = Join-Path $Root 'ports/build-dist/mvc2dc.exe' }
if (-not (Test-Path -LiteralPath $Exe -PathType Leaf)) { throw "no game at $Exe" }
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if (-not $Disc) { $Disc = Join-Path (Split-Path $Exe) 'disc' }
if (-not (Test-Path -LiteralPath $Disc)) { throw "no game data at $Disc" }
if (-not $Out) { $Out = Join-Path $Root 'ports/build/select_test' }
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path -LiteralPath $Out).Path

$LayoutNo = [ordered]@{ ribbon = 1; globe = 2; spread = 3; reels = 4 }
$CaseNames = 'walk', 'speed', 'undo', 'same', 'alone', 'nosel', 'timing', 'classic', 'gl', 'soft', 'state', 'rollback', 'replay'
function Get-Names([string]$Text, $Known, [string]$What) {
    $names = $Text -split ',' | ForEach-Object Trim | Where-Object { $_ }
    foreach ($n in $names) { if ($n -notin $Known) { throw "no $What $n" } }
    @($names)
}

# ---- the way over the roster
$Cells = @([regex]::Matches((Get-Content -Raw (Join-Path $Root 'include/sel_look_tbl.h')), '\{ (-?\d+), (-?\d+), (-?\d+), (-?\d+) \}'))
if ($Cells.Count -ne 4 * 59) { throw "include/sel_look_tbl.h has $($Cells.Count) rows, not 236" }
$Start = 0x13, 0x17                                             # each side's first default fighter
# member: character, colour, how often the assist's cursor goes right
$Team = @(@(0x05, 0, 0), @(0x03, 3, 1), @(0x00, 2, 0)), @(@(0x2c, 0, 1), @(0x2a, 1, 0), @(0x0c, 3, 2))
$Button = @{ 0 = 'b1'; 2 = 'b2'; 4 = 'b3'; 1 = 'b4'; 3 = 'b5'; 5 = 'b6' }
$Lever = 'up', 'down', 'left', 'right'

# one press of the lever, as sel_look_step (src/sel_look.c): over the taken ones
function Step-Cell([int]$Layout, [int]$From, [int]$Way, $Taken) {
    $n = $From
    for ($i = 0; $i -lt 59; $i++) {
        $n = [int]$Cells[($Layout - 1) * 59 + $n].Groups[$Way + 1].Value
        if ($n -lt 0) { return $From }
        if ($n -notin $Taken) { return $n }
    }
    $From
}

function Find-Way([int]$Layout, [int]$From, [int]$To, $Taken) {
    $seen = @{ $From = @() }
    $line = [System.Collections.Generic.Queue[int]]::new()
    $line.Enqueue($From)
    while ($line.Count) {
        $c = $line.Dequeue()
        if ($c -eq $To) { return , $seen[$c] }
        for ($d = 0; $d -lt 4; $d++) {
            $n = Step-Cell $Layout $c $d $Taken
            if (-not $seen.ContainsKey($n)) { $seen[$n] = $seen[$c] + $d; $line.Enqueue($n) }
        }
    }
    throw "no way from $From to $To in layout $Layout"
}

$ToVersus = '300:start,500:start,640:right,700:start,760:p2:start,1000:b1'
function Get-Walk([int]$Layout, [int]$Late) {                   # Late: player 2's third member comes that much later
    $keys = @($ToVersus)
    foreach ($side in 0, 1) {
        $p = $side ? 'p2:' : ''
        $taken = @()
        for ($i = 0; $i -lt 3; $i++) {
            $who, $colour, $right = $Team[$side][$i]
            $t = 1120 + 260 * $i + ($side -and $i -eq 2 ? $Late : 0)
            $n = 0
            foreach ($d in (Find-Way $Layout $Start[$side] $who $taken)) { $keys += "$($t + 10 * $n):$p$($Lever[$d])"; $n++ }
            $pick = $t + 150 + ($side -and $i -eq 1 ? 60 : 0)   # the second scene: only player 1 has picked
            $keys += "${pick}:$p$($Button[$colour])"
            for ($n = 0; $n -lt $right; $n++) { $keys += "$($pick + 24 + 8 * $n):${p}right" }
            $keys += "$($t + 238):${p}b1"
        }
    }
    foreach ($at in 2100, 2200) { $keys += "${at}:b1", "${at}:p2:b1" }
    $keys -join ','
}

function Get-Same([int]$Layout) {
    $n = 0
    (@($ToVersus) + @(foreach ($d in (Find-Way $Layout $Start[1] $Start[0] @())) { "$(1120 + 8 * $n):p2:$($Lever[$d])"; $n++ })) -join ','
}

$Alone = '300:start,500:start,700:start,900:start,960:up,980:right,1000:b1,1030:start,1050:down,1070:b2,1110:right,1130:b1,1200:right,1210:down,1230:start,1260:left,1280:b3,1310:b1,1400:left,1420:up,1450:b1,1480:right,1500:b1,1560:down,1600:b1,1640:b1,1720:b1'

# ---- the cases: length, shots, buttons, and what else is set
function Get-Case([string]$Case, [int]$Layout) {
    switch ($Case) {
        'walk'    { @{ Frames = 2240; Shots = '900,1262,1585,1780,2090,2204,2208,2212,2216,2220,2224,2228'; Press = Get-Walk $Layout 0 } }
        'speed'   { @{ Frames = 2000; Shots = '1990'; Press = Get-Walk $Layout 300 } }
        'undo'    { @{ Frames = 1330; Shots = '1198,1203,1206,1212,1238,1278,1283,1290,1310'; Press = "$ToVersus,1120:b1,1160:b1,1200:start,1240:b5,1280:start" } }
        'same'    { @{ Frames = 1290; Shots = '1280'; Press = Get-Same $Layout } }
        'alone'   { @{ Frames = 2500; Shots = '990,1740,2000,2100,2300,2400,2480'; Press = $Alone; Env = @{ MVC2_UNLOCK = '0' } } }
        'nosel'   { @{ Frames = 2100; Shots = '900,1262,2090'; Press = Get-Walk $Layout 0 } }
        'timing'  { @{ Frames = 2100; Shots = ''; Press = Get-Walk $Layout 0; Env = @{ MVC2_FRAMELOG = 'frames.txt' } } }
        'classic' { @{ Frames = 2100; Shots = ''; Press = Get-Walk $Layout 0; Env = @{ MVC2_FRAMELOG = 'frames.txt'; MVC2_SELECT_LAYOUT = '0' }; Screen = 'classic' } }
        'gl'      { @{ Frames = 1600; Shots = '1585'; Press = Get-Walk $Layout 0; Env = @{ MVC2_RENDERER = 'gl' } } }
        'soft'    { @{ Frames = 1600; Shots = '1585'; Press = Get-Walk $Layout 0; Env = @{ MVC2_RENDERER = 'soft' } } }
        'state'    { @{ Frames = 2600; Shots = '1585'; Press = Get-Walk $Layout 0; Env = @{ MVC2_STATE_LOG = 'state.log' } } }
        'rollback' { @{ Frames = 2300; Shots = ''; Press = Get-Walk $Layout 0; Env = @{ MVC2_NET_STRESS = '8'; MVC2_STATE_MIN_CHECK = '1'; MVC2_NET_LOG = 'sums.txt' } } }
        'replay'   { @{ Frames = 3000; Shots = ''; Press = Get-Walk $Layout 0; Env = @{ MVC2_RECORD_LOCAL = '1'; MVC2_SOUND = '1'; MVC2_RENDERER = 'soft' } } }
    }
}

# runs the game hidden in $Dir with the settings $Set: its exit code, or 'timeout'
function Invoke-Game([string]$Run, [string]$Dir, $Set, [string]$More = '') {
    # without one of these the game is a player's: a window in front, and no end
    if (-not $Set.MVC2_FRAMES -and -not $Set.MVC2_HEADLESS) { throw 'a run with neither MVC2_FRAMES nor MVC2_HEADLESS' }
    Get-ChildItem Env:MVC2_* | Remove-Item
    foreach ($k in $Set.Keys) { Set-Item "Env:$k" $Set[$k] }
    $env:SDL_WINDOW_ACTIVATE_WHEN_SHOWN = '0'
    $p = Start-Process cmd.exe -WorkingDirectory $Dir -WindowStyle Hidden -PassThru `
        -ArgumentList '/v:on', '/c', "start `"`" /min /wait `"$Run`" $More & exit !errorlevel!"
    $null = $p.Handle
    if ($p.WaitForExit($TimeoutSec * 1000)) { return $p.ExitCode }
    & taskkill.exe /T /F /PID $p.Id | Out-Null
    'timeout'
}

# a state log's lines without their fifth number, which is of the game's stack: its leavings are the host's own
function Get-StateLines([string]$Path) {
    , @([IO.File]::ReadAllLines($Path) | ForEach-Object { $v = $_ -split ' '; if ($v.Count -gt 6) { $v[4] = '-' }; $v -join ' ' })
}

$Select = 1080                                                  # the versus select is open, before the first move over it (1120)

# what a case asks of its run besides the shots: a line for each thing that is wrong. A second game goes to a folder in $Dir
function Test-Case([string]$Case, [string]$Dir, $Set) {
    $log = Get-Content -Raw "$Dir/cfg/mvc2.log"
    switch ($Case) {
        'state' {
            $also = "$Dir/classic"
            New-Item -ItemType Directory -Force "$also/cfg" | Out-Null
            Set-Content "$also/cfg/mvc2.cfg" 'select_screen = classic'
            $other = $Set.Clone()
            $other.MVC2_CONFIG = "$also/cfg"
            $exit = Invoke-Game $Exe $also $other
            if ($exit -ne 0) { "the classic run: exit $exit"; return }
            $a, $b = (Get-StateLines "$Dir/state.log"), (Get-StateLines "$also/state.log")
            if ($a.Count -lt $Set.MVC2_FRAMES - 10) { "the state log has $($a.Count) lines for $($Set.MVC2_FRAMES) frames" }
            for ($i = 0; $i -lt [Math]::Max($a.Count, $b.Count); $i++) {
                if ($a[$i] -cne $b[$i]) { "the state differs from line $i of the log: $($a[$i]) | $($b[$i])"; break }
            }
            if ((Get-FileHash "$Dir/shot_1585.bmp").Hash -eq (Get-FileHash "$also/shot_1585.bmp").Hash) { 'both runs drew the same screen' }
        }
        'rollback' {
            if ($log -notmatch 'netplay: the stress session, 8 frames back') { 'no stress session' }
            # each value that differs is named once, by the hash of its name; FB15FA09 is the menu's str_cnt
            $log -split "`n" | Where-Object { $_ -match 'again differs at .* id ([0-9A-F]{8})' -and $Matches[1] -ne 'FB15FA09' } | ForEach-Object Trim
            $first = @{}                                            # a line a save: the frame and its checksum
            $other = [System.Collections.Generic.SortedSet[int]]::new()
            $again = 0
            foreach ($line in [IO.File]::ReadLines("$Dir/sums.txt")) {
                if ($line -notmatch '^(\d+) ([0-9A-Fa-f]+)$' -or [int]$Matches[1] -lt $Select) { continue }
                $f = [int]$Matches[1]
                if (-not $first.ContainsKey($f)) { $first[$f] = $Matches[2] } else { $again++; if ($first[$f] -ne $Matches[2]) { $null = $other.Add($f) } }
            }
            if ($first.Count -lt $Set.MVC2_FRAMES - $Select - 20 -or $again -lt 7 * ($first.Count - 20)) { "only $($first.Count) frames have a checksum, and $again came again" }
            if ($other.Count) { "$($other.Count) frames differ when they are run again, from $($other.Min) to $($other.Max)" }
        }
        'replay' {
            $file = @(Get-ChildItem $Dir -Recurse -Filter *.mvc2r)
            if ($file.Count -ne 1) { "$($file.Count) replays were kept, not 1"; return }
            $also = "$Dir/verify"
            New-Item -ItemType Directory -Force "$also/cfg" | Out-Null
            $exit = Invoke-Game $Exe $also @{ MVC2_HEADLESS = '1'; MVC2_FPS = '0'; MVC2_CLOCK = $Set.MVC2_CLOCK; MVC2_UNLOCK = $Set.MVC2_UNLOCK; MVC2_SOUND = '1'; MVC2_RENDERER = 'soft'
                MVC2_CONFIG = "$also/cfg"; MVC2_DC_DISC = $Disc; MVC2_SELECT_LAYOUT = '0' } "--replay-verify `"$($file[0].FullName)`""
            $said = Get-Content -Raw "$also/cfg/mvc2.log"
            if ($said -notmatch 'REPLAY_VERIFY (PASS|FAIL mismatches)') { "the replay was not played to its end: exit $exit"; return }
            if ($said -notmatch 'the fight from (\d+)' -or [int]$Matches[1] -lt 1680) { 'the replay has no fight after the select' }
            if ($said -match 'REPLAY DESYNC at frame=(\d+)' -and [int]$Matches[1] -lt 1680) { "the replay differs in the select, from frame $($Matches[1])" }
        }
    }
}

$results = [ordered]@{}
$times = [ordered]@{}
$kept = @{}
Get-ChildItem Env:MVC2_* | ForEach-Object { $kept[$_.Name] = $_.Value }
$kept['SDL_WINDOW_ACTIVATE_WHEN_SHOWN'] = $env:SDL_WINDOW_ACTIVATE_WHEN_SHOWN
try {
    foreach ($layout in Get-Names $Layouts @($LayoutNo.Keys) 'layout') { foreach ($theme in Get-Names $Themes ('chrome', 'panel', 'jazz') 'theme') {
        foreach ($aspect in Get-Names $Aspects ('16:9', '4:3') 'aspect') { foreach ($caseName in Get-Names $Cases $CaseNames 'case') {
            if ($caseName -in 'state', 'rollback', 'replay' -and $theme -ne ($Themes -split ',')[0].Trim()) { continue }
            $name = "$layout-$theme-$($aspect -replace ':')-$caseName"
            $case = Get-Case $caseName $LayoutNo[$layout]
            $dir = Join-Path $Out $name
            if (Test-Path -LiteralPath $dir) { Remove-Item -LiteralPath $dir -Recurse -Force }
            New-Item -ItemType Directory -Force "$dir/cfg" | Out-Null
            Set-Content "$dir/cfg/mvc2.cfg" "select_screen = $($case.Screen ?? $layout)"
            $want = $Shots -and $case.Shots ? $Shots : $case.Shots
            $set = @{
                MVC2_FPS = '0'; MVC2_FRAMES = "$($Frames ? $Frames : $case.Frames)"; MVC2_CLOCK = '1766000000'; MVC2_UNLOCK = '1'
                MVC2_PRESS = $case.Press; MVC2_CONFIG = "$dir/cfg"; MVC2_DC_DISC = $Disc; MVC2_SELECT_LAYOUT = "$($LayoutNo[$layout])"
                MVC2_SELECT_THEME = $theme; MVC2_RENDERER = 'gpu'; MVC2_ASPECT = $aspect; MVC2_RESOLUTION = '2'
            }
            if ($want) { $set.MVC2_SHOT = $want }
            foreach ($k in $case.Env.Keys) { $set[$k] = $case.Env[$k] }
            if ($set.MVC2_RENDERER -eq 'gpu') { $set.MVC2_SHOTVIEW = '1' }
            $run = $Exe
            if ($caseName -eq 'nosel') {        # a copy of the game's program with no selects folder beside it
                New-Item -ItemType Directory -Force "$dir/bare" | Out-Null
                Get-ChildItem (Split-Path $Exe) -File | Where-Object Extension -in '.exe', '.dll' | Copy-Item -Destination "$dir/bare"
                foreach ($more in 'patches', 'paintings', 'movelists') {
                    $from = Join-Path (Split-Path $Exe) $more
                    if (Test-Path $from) { Copy-Item $from "$dir/bare" -Recurse }
                }
                $run = Join-Path "$dir/bare" (Split-Path $Exe -Leaf)
            }
            $at = Get-Date
            $exit = Invoke-Game $run $dir $set
            if ($caseName -eq 'nosel') { Remove-Item "$dir/bare" -Recurse -Force }
            $missing = @($want -split ',' | Where-Object { $_ -and -not (Test-Path "$dir/shot_$_.bmp") })
            $log = "$dir/cfg/mvc2.log"
            $errors = @(if (Test-Path $log) { Select-String -Path $log -Pattern 'env: MVC2_|[Ee]rror|select art' | ForEach-Object Line | Where-Object { $_ -notmatch 'read in \d+ ms|closed: ' } })
            if ($caseName -eq 'nosel') { $errors = @() }
            if ($exit -eq 0 -and $missing.Count -eq 0) { $errors += @(Test-Case $caseName $dir $set) }
            $ok = $exit -eq 0 -and $missing.Count -eq 0 -and $errors.Count -eq 0
            $results[$name] = [ordered]@{ pass = $ok; exit = $exit; shots = @($want -split ',' | Where-Object { $_ }).Count; missing = $missing; errors = $errors }
            $times[$name] = [ordered]@{ started = $at.ToString('s'); seconds = [math]::Round(((Get-Date) - $at).TotalSeconds, 1); folder = $dir }
            "$($ok ? 'PASS' : 'FAIL') $name, exit $exit, $($times[$name].seconds) s$($missing ? ", no shot $($missing -join ' ')" : '')"
            $errors | Select-Object -First 5 | ForEach-Object { "     $_" }
        } }
    } }
} finally {
    Get-ChildItem Env:MVC2_* | Remove-Item
    foreach ($k in $kept.Keys) { if ($null -ne $kept[$k]) { Set-Item "Env:$k" $kept[$k] } else { Remove-Item "Env:$k" -ErrorAction SilentlyContinue } }
}
[ordered]@{ results = $results; run = [ordered]@{ exe = $Exe; disc = $Disc; out = $Out; runs = $times } } | ConvertTo-Json -Depth 6 | Set-Content (Join-Path $Out 'report.json')
if ($results.Values.exit -contains 'timeout') { exit 2 }
if ($results.Values.pass -contains $false) { exit 1 }
