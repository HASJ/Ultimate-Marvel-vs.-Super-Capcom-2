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

  report.json in the out folder has two parts: `results`, which is the same on every run of the same build, and `run`, the
  times and the paths. A run passes when the game ends with exit code 0, takes every shot and logs no error.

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

  Exit code 0: every run passed.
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
    [int]$TimeoutSec = 300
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
$CaseNames = 'walk', 'speed', 'undo', 'same', 'alone', 'nosel', 'timing', 'classic', 'gl', 'soft'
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
            Get-ChildItem Env:MVC2_* | Remove-Item
            foreach ($k in $set.Keys) { Set-Item "Env:$k" $set[$k] }
            $env:SDL_WINDOW_ACTIVATE_WHEN_SHOWN = '0'
            $at = Get-Date
            $p = Start-Process cmd.exe -WorkingDirectory $dir -WindowStyle Hidden -PassThru `
                -ArgumentList '/v:on', '/c', "start `"`" /min /wait `"$run`" & exit !errorlevel!"
            $null = $p.Handle
            $ended = $p.WaitForExit($TimeoutSec * 1000)
            if (-not $ended) { & taskkill.exe /T /F /PID $p.Id | Out-Null }
            $exit = $ended ? $p.ExitCode : 'timeout'
            if ($caseName -eq 'nosel') { Remove-Item "$dir/bare" -Recurse -Force }
            $missing = @($want -split ',' | Where-Object { $_ -and -not (Test-Path "$dir/shot_$_.bmp") })
            $log = "$dir/cfg/mvc2.log"
            $errors = @(if (Test-Path $log) { Select-String -Path $log -Pattern 'env: MVC2_|[Ee]rror|select art' | ForEach-Object Line | Where-Object { $_ -notmatch 'read in \d+ ms|closed: ' } })
            if ($caseName -eq 'nosel') { $errors = @() }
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
if ($results.Values.pass -contains $false) { exit 1 }
