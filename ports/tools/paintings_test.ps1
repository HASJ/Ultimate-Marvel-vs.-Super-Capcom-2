<#
.SYNOPSIS
  End-to-end test of the fighters' shouting drawings and paintings in the game's pictures of them (ports/port/nl/nl_painting.c).

.DESCRIPTION
  Build and install the port first. Every run is hidden and keeps its own config folder (.agent/rules/headless-test.md);
  paintings_test.mjs reads their shots, so node must be on the PATH.
  A fighter is checked against his shouting drawing when his map is there (assets/portraits/shout/NAME.lut, which the build
  packs), and against his painting when it is not: both have to be right, so build and install after a map comes or goes.
  The fights: Ken does a hyper, tags Storm in with a super tag, and does a team hyper with both partners; Ruby Heart comes
  in from his hyper with a delayed one; in a mirror match each Storm does her hyper in her own colour; Ken is hit and
  counter-tags Storm in; he guards and Storm comes in with a variable counter; and a console versus match of six fighters
  in other colours goes on to its rematch, and is recorded and played back.

    shows    each picture is the right fighter's art in the colours he wears, on the soft, GPU and OpenGL 1 renderers: worked
             out from the colour maps and the character's palettes, with nothing of the port's; with the colours of a mouth
             that no palette changes, and in the life bars (all four styles) over the assist type's colour, with the edited
             palette sections of player 1's Storm
    only     the counter tag's picture alone differs from the turned screen without paintings; the variable counter's shows
             in its stop, and nothing before and after it
    alike    OpenGL 1 turns the counter tag's screen as the GPU renderer does
    still    the variable counter's picture lies in front of the partner who flies through its place, and in the Classic life
             bars a face fills its frame: what is in the box stays the same while what is behind it changes
    synced   a netplay test that runs each frame again (--synctest, on dc_game.dll, the program of every match) finds the
             same state with a variable counter's picture up
    same     MVC2_PAINTINGS=0 draws what the build before drew (with -Before only); and a run that rolls back 8 frames
             at every frame draws what one that does not draws
    log      the game's state is the same in every frame with and without paintings
    early    a replay played at the game's own pace, whose select and versus screen are run and not drawn, has all six
             faces made before the life bars go up
    sent     no frame that shows a picture sends the GPU more than it does without paintings: they were there before

  A scripted run waits for the pictures unless it has a frame rate (MVC2_FPS, the replay's), so the others do not see one that
  is late. Any run in real time says it in its log, "not made yet" and "was not ready".

  report.txt has two parts: Results, the same for the same build, and Run (the times, the frame times).
.PARAMETER Before
  An mvc2dc.exe from before the paintings, to compare MVC2_PAINTINGS=0 with; without it that is not checked.
.PARAMETER Game
  A run folder that mvc2_test prepared ({dist}): the game, its sections, paintings and disc are taken from there and not from
  ports/build-dist. Exit code 2 then says that the test could not do its work, which is no verdict: an error of the script, or a
  run that did not end in time. Only the shots of the runs of failed checks are kept.
.PARAMETER Out
  Where the runs, the files and report.txt go (made anew); by default ports/build/paintings_test.
.PARAMETER Disc
  The game data's folder; by default the installed build's.
.PARAMETER Only
  Names of runs, with * and ?, comma separated: these alone are run, and the checks that need no other; report.txt then says
  which runs were left out. For a change that reaches only some of them. All of them by default.
.PARAMETER Part
  One part of the test by its name in $parts below, as mvc2_test runs it: -Only with that part's runs.
.PARAMETER Jobs
  How many runs go side by side.

  Exit code 0: every check passed.
#>
param([string]$Before = '', [string]$Game = '', [string]$Out = '', [string]$Disc = '', [string]$Only = '', [string]$Part = '', [int]$Jobs = 3, [int]$TimeoutSec = 900)

$ErrorActionPreference = 'Stop'
trap { if ($Game) { [Console]::Error.WriteLine("not run: $_"); exit 2 }; break }      # else an error's own exit code, 1, would say failed
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$dist = $Game ? (Resolve-Path -LiteralPath $Game).Path : (Join-Path $root 'ports\build-dist')
$exe = Join-Path $dist 'mvc2dc.exe'
if ($Out -eq '') { $Out = Join-Path $root 'ports\build\paintings_test' }
if ($Disc -eq '') { $Disc = Join-Path $dist 'disc' }
$Out = [IO.Path]::GetFullPath($Out)
if (Test-Path -LiteralPath $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
$runs = Join-Path $Out 'runs'
New-Item -ItemType Directory -Force $runs | Out-Null

# ---- the fights: sections_test.ps1's route, the cursors moved to Ken or left on Storm, each side's colour by the button

# player 1's partners: Storm and Morrigan, or without these moves Ruby Heart twice
$moves = '2810:down,2822:down,2834:down,2846:down,2858:right,2870:right,3120:down,3132:down,3144:left,3156:left,'
$later = $moves + ((2900, 3050, 3200, 3350, 3500, 3650, 3800, 3950, 4100, 4250, 4400 | ForEach-Object { "${_}:b1,${_}:p2:b1" }) -join ',')
$start = '300:start,500:start,700:start,900:start'
$team = '1100:right,1200:b1,1300:right,1400:b1,1600:b1,1700:start,1800:p2:start'
$rivals = "2100:p2:right,2200:p2:b1,2300:p2:right,2400:p2:b1,2600:p2:b1,2700:p2:start,$later"
# Ken's Shouryuu Reppa (236 with both punches), an assist button in it (the super tag), then both (the team hyper)
$ken = @{
    frames = 5200; shots = 3680, 4595, 4655, 4665, 4670, 4675, 4722, 4723, 4724, 4726, 5160, 5170, 5195
    press = "$start,940:up,952:left,964:left,976:left,1000:b1,$team,2000:p2:b1,$rivals," +
            '4640:down,4643:right,4646:b1,4646:b2,4720+3:b3,5150+4:b3,5150+4:b6'
}
# the partner's own hyper asked for in Ken's, by the same buttons
$delayed = @{
    frames = 4730; shots = , 4725
    press = "$start,940:up,952:left,964:left,976:left,1000:b1,$team,2000:p2:b1,$rivals," +
            '4640:down,4643:right,4646:b1,4646:b2,4688:down,4691:right,4694:b1,4694:b2,4700:down,4703:right,4706:b1,4706:b2'
    without = $moves
}
$delayed.press = $delayed.press.Replace($delayed.without, '')
# Storm's Hail Storm (214 with both punches), player 1's and then player 2's
$storm = @{
    frames = 5080; shots = 4660, 5060
    press = "$start,940:down,952:down,964:down,976:down,985:right,993:right,1000:b2,$team," +
            "1840:p2:down,1855:p2:down,1870:p2:down,1885:p2:down,1900:p2:right,2000:p2:b1,$rivals," +
            '4600:down,4603:left,4606:b1,4606:b2,5000:p2:down,5003:p2:right,5006:p2:b1,5006:p2:b2'
}
$bars = @{ frames = 4560; shots = , 4555; press = $storm.press }
# both walk to the middle and player 2 hits: Ken takes it (back and both light buttons: the counter tag), or guards it
# (back, down-back, down and an assist button: the variable counter)
$near = "$start,940:up,952:left,964:left,976:left,1000:b1,$team,2000:p2:b1,$rivals,4500+150:right,4500+150:p2:left,4655:p2:b2"
$ctag = @{ frames = 4700; shots = 4672, 4676; press = "$near,4666+10:left,4668:b1,4668:b4" }
$vc = @{ frames = 4720; shots = 4670, 4673, 4675, 4680, 4688, 4692, 4696, 4700; press = "$near,4651+19:left,4668+10:down,4673:b3" }
# the test of netplay's state: --synctest goes to a fight of the default teams by itself, and there the same comes
$sync = @{ frames = 1830; shots = @(); arguments = ' --synctest 2'
    press = ((3..24 | ForEach-Object { "$($_ * 40):b1,$($_ * 40 + 10):p2:b1" }) -join ',') +
            ',1050+640:right,1050+640:p2:left,1700+50:left,1748+14:down,1715:p2:b2,1754:b3,1757:b3'
}
# console versus: Wolverine, Ryu and Storm against Venom, Cyclops and Morrigan, then the time runs out and both ask for a rematch
$six = @{
    frames = 1; shots = @()
    press = '300:start,500:start,620:right,740:start,1000:b1,1010:p2:b1,1150:up,1162:up,1174:up,1186:right,1250:b4,1400:right,1560:b1,' +
            '1700:up,1712:left,1800:b5,1950:right,1962:right,2150:b1,2220:down,2232:down,2244:down,2256:down,2268:right,2280:right,2400:b2,2550:b1,' +
            '1150:p2:down,1162:p2:down,1174:p2:right,1250:p2:b2,1400:p2:right,1560:p2:b1,1700:p2:up,1712:p2:up,1800:p2:b4,1950:p2:right,' +
            '1962:p2:right,2150:p2:b1,2220:p2:down,2232:p2:down,2244:p2:left,2256:p2:left,2268:p2:left,2400:p2:b5,2550:p2:b1,' +
            '2700:b1,2710:p2:b1,2760:b1,2770:p2:b1,2820:b1,2830:p2:b1,' + ((29..160 | ForEach-Object { "$($_ * 100):b1,$($_ * 100 + 50):p2:b2" }) -join ',')
}
# the first fight of the same teams: both walk to the middle, player 1 hits, player 2 guards it and Cyclops comes in
# through his picture's place
$cross = @{ frames = 3490; shots = 3478, 3484, 3485, 3486, 3487, 3488, 3489
    press = ($six.press -replace ',2900:b1.*') + ',3300+150:right,3300+150:p2:left,3460:b2,3445+24:p2:right,3468+8:p2:down,3472:p2:b3' }
$rematch = 13466
$six.shots = 2880, ($rematch + 43); $six.frames = $rematch + 50
# their match recorded, up to the fight's start, and played back at 60 frames a second
$record = @{ frames = 3300; shots = @(); press = $six.press -replace ',2900:b1.*' }
$replay = @{ frames = 100; shots = @(); press = ''; plays = 'record-gpu' }
# her suit green and the roots of her hair red, in the colour that button 2 gives
$edits = Join-Path $Out 'edits.txt'
$stormColour = 2
"2A $stormColour suit-top 2=F9FD 3=F6EB 4=F4C9 5=F3A7 6=F285 7=F163 8=F042",
"2A $stormColour suit-legs 2=F9FD 3=F6EB 4=F4C9 5=F3A7 6=F285 7=F163 8=F042",
"2A $stormColour hair-roots 2=FF88 3=FE66 4=FC44 5=FA33 6=F822 7=F511" | Set-Content $edits

$cases = [Collections.Generic.List[hashtable]]::new()
$checks = [Collections.Generic.List[hashtable]]::new()
function Add-Case([string]$Name, [hashtable]$Scene, [hashtable]$How, [string]$With = $exe, [string[]]$Cfg = @()) {
    $cases.Add(@{ name = $Name; scene = $Scene; how = $How; exe = $With; cfg = $Cfg })
}
$gpu = @{ MVC2_RENDERER = 'gpu' }
$logs = @{ MVC2_GPUSTATS = 'gpu.txt'; MVC2_STATE_LOG = 'state.log' }
Add-Case 'ken-soft' $ken @{ MVC2_RENDERER = 'soft' }
Add-Case 'ken-gpu' $ken ($gpu + $logs)
Add-Case 'ken-gl' $ken @{ MVC2_RENDERER = 'gl' }
Add-Case 'ken-gpu-none' $ken ($gpu + $logs + @{ MVC2_PAINTINGS = '0' })
Add-Case 'ken-rollback' $ken ($gpu + @{ MVC2_NET_STRESS = '8' })
Add-Case 'delayed-gpu' $delayed $gpu
Add-Case 'storm-gpu' $storm ($gpu + @{ MVC2_SECTION_COLOURS = $edits })
foreach ($r in 'soft', 'gl') { Add-Case "ctag-$r" $ctag @{ MVC2_RENDERER = $r } }
foreach ($n in 'ctag', 'vc') {
    $scene = $n -eq 'vc' ? $vc : $ctag
    Add-Case "$n-gpu" $scene ($gpu + $logs)
    Add-Case "$n-gpu-none" $scene ($gpu + $logs + @{ MVC2_PAINTINGS = '0' })
}
Add-Case 'vc-rollback' $vc ($gpu + @{ MVC2_NET_STRESS = '8' })
Add-Case 'six-gpu' $six $gpu
Add-Case 'cross-gpu' $cross $gpu
Add-Case 'sync-gpu' $sync ($gpu + @{ MVC2_SYNC_DIAG = '1' })
$checks.Add(@{ check = 'synced'; a = 'sync-gpu' })
Add-Case 'record-gpu' $record ($gpu + @{ MVC2_RECORD_LOCAL = '1' })
Add-Case 'replay-gpu' $replay ($gpu + @{ MVC2_FPS = '60' })
$checks.Add(@{ check = 'early'; a = 'replay-gpu'; b = 'record-gpu' })
# the pictures' boxes on the screen: x, y and width, near enough for paintings_test.mjs to find them
function Add-Shows([string]$What, [string]$Run, [int]$Frame, [string]$Name, [int]$Colour, [string]$Kind, [double[]]$At, [double]$Least, [hashtable]$More = @{}) {
    $c = @{ check = 'shows'; what = $What; a = $Run; frame = $Frame; name = $Name; colour = $Colour; kind = $Kind; at = $At; least = $Least; left = $true }
    foreach ($k in $More.Keys) { $c[$k] = $More[$k] }
    $checks.Add($c)
}
$hyper = -31, -56, 334
$tag = 18, 124, 88
foreach ($r in 'soft', 'gpu', 'gl') {
    Add-Shows "hyper, $r" "ken-$r" 4670 'ken' 0 'hyper' $hyper .6
    Add-Shows "tag, $r" "ken-$r" 4723 'storm' 0 'hyper' $tag .5 @{ apart = .1 }
    Add-Shows "team, $r" "ken-$r" 5195 'ken' 0 'team' (0, 80, 193) .5
    Add-Shows "team, $r" "ken-$r" 5195 'morrigan' 0 'team' (0, 235, 193) .5 @{ mouth = $true }
    Add-Shows "life bar, mirrored, assist beta, $r" "ken-$r" 4595 'ken' 0 'life' (13.4, 17.4, 33.2) .55 @{ assist = 1; apart = .1 }
    Add-Shows "counter tag over the turned screen, $r" "ctag-$r" 4676 'storm' 0 'hyper' $tag .7 @{ apart = .1 }
}
Add-Shows 'delayed hyper' 'delayed-gpu' 4725 'ruby_heart' 0 'hyper' $hyper .4      # both fighters' effects are drawn over it
Add-Shows 'mirror match, player 1' 'storm-gpu' 4660 'storm' $stormColour 'hyper' $hyper .5 @{ mouth = $true }
Add-Shows 'mirror match, player 2' 'storm-gpu' 5060 'storm' 0 'hyper' (337, -56, 334) .5 @{ left = $false; mouth = $true; apart = .15 }
Add-Shows 'variable counter' 'vc-gpu' 4688 'storm' 0 'hyper' $tag .7 @{ apart = .1 }
# the versus screen, first fight and rematch: a side's first, second and third
foreach ($n in $six.shots) {
    $w = $n -eq 2880 ? 'versus screen' : 'versus screen of the rematch'
    Add-Shows $w 'six-gpu' $n 'wolverine' 1 'team' (20, 25, 179) .6 @{ mouth = $true; apart = .15 }
    Add-Shows $w 'six-gpu' $n 'ryu' 3 'team' (20, 193, 179) .6 @{ mouth = $true }
    Add-Shows $w 'six-gpu' $n 'storm' 2 'team' (166, 275, 179) .6 @{ mouth = $true }
    # player 2's hexagons cut 4.5% off each edge of the picture, so it lies larger there
    Add-Shows $w 'six-gpu' $n 'venom' 2 'team' (287.5, 7, 197) .6 @{ left = $false }
    Add-Shows $w 'six-gpu' $n 'cyclops' 1 'team' (433.5, 87, 197) .6 @{ left = $false; apart = .1 }
    Add-Shows $w 'six-gpu' $n 'morrigan' 3 'team' (433.5, 255, 197) .6 @{ left = $false; mouth = $true }
}
# the life bars in the four styles, twice as large (the hidden window's own size): player 1's Storm with her sections, her partner Morrigan, player 2's
$styles = @{
    classic = @{ point = 6, 31.2, 27.6; second = 21, 83, 18.8; other = 606.4, 31.2, 27.6 }
    chrome = @{ point = 8.5, 13.5, 42; second = 24.7, 75.7, 19.6; other = 589.5, 13.5, 42 }
    panel = @{ point = 10.2, 11.2, 46.3; second = 18.5, 75.6, 25.6; other = 583.5, 11.2, 46.3 }
    jazz = @{ point = 9.5, 10.5, 43; second = 19.9, 70.9, 20.2; other = 587.5, 10.5, 43 }
}
foreach ($k in 'classic', 'chrome', 'panel', 'jazz') {
    Add-Case "life-$k" $bars ($gpu + @{ MVC2_SECTION_COLOURS = $edits; MVC2_SHOTVIEW = '1'; MVC2_RESOLUTION = '2' }) $exe `
        "hud_life = $k", "hud = $($k -eq 'jazz' ? 'arcade' : 'sharp')"
    $look = @{ reach = $k -eq 'panel' ? .3 : .4; apart = .1 }
    Add-Shows "life bar, $k" "life-$k" 4555 'storm' $stormColour 'life' $styles[$k].point .6 ($look + @{ assist = 1; edits = $edits })
    Add-Shows "life bar, a partner's, $k" "life-$k" 4555 'morrigan' 0 'life' $styles[$k].second .6 ($look + @{ assist = 0 })
    Add-Shows "life bar, player 2's, $k" "life-$k" 4555 'storm' 0 'life' $styles[$k].other .6 ($look + @{ assist = 0; left = $false })
}
Add-Shows "variable counter, player 2's" 'cross-gpu' 3489 'cyclops' 1 'hyper' (534, 124, 88) .7 @{ left = $false; apart = .1 }
$checks.Add(@{ check = 'still'; what = "the variable counter's picture, Cyclops behind it"; a = 'cross-gpu'; frames = $cross.shots; arrow = @(, @(534, 124, 88)) })
# faces of the Classic life bars and the inside of their frames, middle and half size; a band of the intro covers player
# 1's partners in the second shot
$faces = @(19.8, 44.3, 14.4), @(620.2, 44.3, 14.4), @(609.6, 70.8, 10), @(609.6, 92.4, 10)
foreach ($hud in 'sharp', 'arcade') {     # drawn larger, over the stage and over its white flash
    Add-Case "frames-$hud" @{ frames = 3291; shots = 3200, 3290; press = $cross.press } ($gpu + @{ MVC2_SHOTVIEW = '1'; MVC2_RESOLUTION = '3' }) $exe `
        'hud_life = classic', "hud = $hud"
    $checks.Add(@{ check = 'still'; what = "the Classic life bars, hud = $hud"; a = "frames-$hud"; frames = @(3200, 3290); frame = $faces })
}
$box = 14, 118, 112, 310
$checks.Add(@{ check = 'only'; what = 'counter tag'; a = 'ctag-gpu'; b = 'ctag-gpu-none'; box = $box; frames = $ctag.shots; without = @() })
$checks.Add(@{ check = 'alike'; what = 'the turned screen'; a = 'ctag-gl'; b = 'ctag-gpu'; frame = 4676; most = .05 })
$checks.Add(@{ check = 'only'; what = 'variable counter'; a = 'vc-gpu'; b = 'vc-gpu-none'; box = $box; frames = @(4675, 4680, 4688); without = @(4670, 4673, 4692, 4696, 4700) })
$checks.Add(@{ check = 'same'; a = 'vc-rollback'; b = 'vc-gpu'; frames = $vc.shots })
foreach ($n in 'ctag', 'vc') { $checks.Add(@{ check = 'log'; a = "$n-gpu"; b = "$n-gpu-none"; least = 4600 }) }
if ($Before -ne '') {
    $Before = (Resolve-Path $Before).Path
    Add-Case 'before-gpu' $ken $gpu $Before
    $checks.Add(@{ check = 'same'; a = 'ken-gpu-none'; b = 'before-gpu'; frames = $ken.shots })
}
$checks.Add(@{ check = 'same'; a = 'ken-rollback'; b = 'ken-gpu'; frames = $ken.shots })
$checks.Add(@{ check = 'log'; a = 'ken-gpu'; b = 'ken-gpu-none'; least = $ken.frames - 100 })
foreach ($at in @(3630, 3700), @(3765, 3800), @(4640, 4690), @(4715, 4735), @(5145, 5195)) { $checks.Add(@{ check = 'sent'; a = 'ken-gpu'; b = 'ken-gpu-none'; from = $at[0]; to = $at[1] }) }

# what mvc2_test runs by itself (tests/registry/paintings.txt names them too): each run is in one
$parts = [ordered]@{
    hyper = 'ken-*, delayed-*, storm-*, before-*'; counter = 'ctag-*, vc-*, cross-*, sync-*'; bars = 'life-*, frames-*'
    versus = 'six-*'; replay = 'record-*, replay-*'
}
$inParts = @($parts.Values -join ',' -split '\s*,\s*')
$none = @($cases | Where-Object { $name = $_.name; -not @($inParts | Where-Object { $name -like $_ }).Count } | ForEach-Object { $_.name })
if ($none) { throw "in no part: $($none -join ', ')" }
if ($Part -ne '') {
    if (-not $parts[$Part]) { throw "there is no part $Part" }
    $Only = $parts[$Part]
}
$left = @()
if ($Only -ne '') {
    $wanted = $Only -split '\s*,\s*'
    $run = @($cases | Where-Object { $name = $_.name; @($wanted | Where-Object { $name -like $_ }).Count })
    $needed = @($run | ForEach-Object { $_.scene.plays })
    $run = @($cases | Where-Object { $_ -in $run -or $_.name -in $needed })
    $left = @($cases | Where-Object { $_ -notin $run } | ForEach-Object { $_.name })
    $cases = $run
    $checks = @($checks | Where-Object { $_.a -notin $left -and $_.b -notin $left })
    if (-not $checks.Count) { throw "no check for -Only $Only" }
}

# ---- the runs carried out, $Jobs side by side

$given = 'MVC2_RENDERER', 'MVC2_PAINTINGS', 'MVC2_STATE_LOG', 'MVC2_GPUSTATS', 'MVC2_NET_STRESS', 'MVC2_SECTIONS', 'MVC2_SECTION_COLOURS',
         'MVC2_HEADLESS', 'MVC2_SHOTVIEW', 'MVC2_RESOLUTION', 'MVC2_TEX_FILTER', 'MVC2_SYNC_DIAG',
         'MVC2_RECORD_LOCAL'
$all = $given + 'MVC2_PRESS', 'MVC2_SHOT', 'MVC2_FRAMES', 'MVC2_FPS', 'MVC2_CLOCK', 'MVC2_UNLOCK', 'MVC2_KEN_DASH_GAUGE', 'MVC2_RDTHREADS',
               'MVC2_CONFIG', 'MVC2_DC_DISC', 'SDL_WINDOW_ACTIVATE_WHEN_SHOWN'
$was = @{}
foreach ($k in $all) { $was[$k] = [Environment]::GetEnvironmentVariable($k) }
$began = Get-Date
$times = [Collections.Generic.List[string]]::new()
$bad = [Collections.Generic.List[string]]::new()
$notRun = [Collections.Generic.List[string]]::new()
$live = [Collections.Generic.List[hashtable]]::new()
function Wait-Room([int]$Room, [string]$For = '') {      # and for that run to end
    while ($live.Count -gt $Room -or ($For -and $For -in $live.name)) {
        foreach ($r in @($live)) {
            $over = ((Get-Date) - $r.at).TotalSeconds
            if (-not $r.p.HasExited -and $over -lt $TimeoutSec) { continue }
            if (-not $r.p.HasExited) { & taskkill /T /F /PID $r.p.Id 2>$null | Out-Null; $bad.Add("$($r.name) timed out"); $notRun.Add($r.name) }
            elseif ($r.p.ExitCode -ne 0) { $bad.Add("$($r.name) ended with exit code $($r.p.ExitCode)") }
            $times.Add(('{0}: {1:n0} s' -f $r.name, $over))
            [void]$live.Remove($r)
        }
        if ($live.Count -gt $Room -or ($For -and $For -in $live.name)) { Start-Sleep -Milliseconds 500 }
    }
}
try {
    foreach ($c in $cases) {
        Wait-Room ($Jobs - 1) $c.scene.plays
        $arguments = $c.scene.arguments
        if ($c.scene.plays) {
            $file = Get-ChildItem -LiteralPath (Join-Path $runs $c.scene.plays) -Recurse -Filter '*.mvc2r' | Select-Object -First 1
            if (-not $file) { $bad.Add("$($c.scene.plays) recorded no replay"); continue }
            $arguments = " --replay `"$($file.FullName)`""
        }
        $dir = Join-Path $runs $c.name
        New-Item -ItemType Directory -Force (Join-Path $dir 'cfg') | Out-Null
        if ($c.cfg) { $c.cfg | Set-Content (Join-Path $dir 'cfg\mvc2.cfg') }
        foreach ($k in $given) { Remove-Item "Env:$k" -ErrorAction SilentlyContinue }
        # only the frames of MVC2_SHOT are drawn, but in the runs whose drawing is itself timed or compared; the run that only
        # records a replay drops the game's drawing
        $undrawn = ($c.how.MVC2_GPUSTATS -or $c.scene.plays) ? '' : $c.how.MVC2_RECORD_LOCAL ? '0:nodraw,' : '1:minimize,'
        $set = @{
            MVC2_FRAMES = "$($c.scene.frames)"; MVC2_FPS = '0'; MVC2_CLOCK = '1766000000'; MVC2_UNLOCK = '1'; MVC2_KEN_DASH_GAUGE = '1'
            MVC2_RDTHREADS = '2'; MVC2_PRESS = $undrawn + $c.scene.press; MVC2_SHOT = $c.scene.shots -join ','; MVC2_CONFIG = (Join-Path $dir 'cfg')
            MVC2_DC_DISC = $Disc; SDL_WINDOW_ACTIVATE_WHEN_SHOWN = '0'
        }
        foreach ($from in $set, $c.how) { foreach ($k in $from.Keys) { Set-Item "Env:$k" $from[$k] } }
        $p = Start-Process cmd.exe -WorkingDirectory $dir -WindowStyle Hidden -PassThru -ArgumentList '/v:on', '/c',
            "start `"`" /min /wait `"$($c.exe)`"$arguments & exit !errorlevel!"
        $null = $p.Handle       # so that its exit code can be read
        $live.Add(@{ name = $c.name; p = $p; at = Get-Date })
    }
    Wait-Room 0
} finally {
    foreach ($k in $all) { [Environment]::SetEnvironmentVariable($k, $was[$k]) }
}

$file = Join-Path $Out 'checks.json'
@{ root = $root; disc = $Disc; runs = $runs; checks = $checks } | ConvertTo-Json -Depth 5 | Set-Content $file
$lines = @(& node (Join-Path $PSScriptRoot 'paintings_test.mjs') $file | ForEach-Object { $_ | ConvertFrom-Json })
if ($LASTEXITCODE -ne 0 -or $lines.Count -ne $checks.Count) { $bad.Add('paintings_test.mjs did not finish'); $notRun.Add('the checks') }
$failed = @($lines | Where-Object { -not $_.ok }).Count + $bad.Count

$report = @('Results') +
    ($lines | ForEach-Object { '  {0} {1}: {2}' -f ($_.ok ? 'PASS' : 'FAIL'), $_.check, $_.text }) +
    ($bad | ForEach-Object { "  FAIL $_" }) +
    ($failed ? "  $failed failed" : "  all $($lines.Count) checks passed") +
    ($left ? "  only a part of the test: not run $($left -join ', ')" : @()) +
    @('', 'Run', "  $($began.ToString('s')), $([int]((Get-Date) - $began).TotalSeconds) s, $($cases.Count) runs, $Jobs side by side", "  $exe") +
    ($lines | Where-Object { $_.meta } | ForEach-Object { "  $($_.meta)" }) + ($times | ForEach-Object { "  $_" })
$report | Set-Content (Join-Path $Out 'report.txt')
$report
if ($Game) {
    $wrong = @(for ($i = 0; $i -lt $lines.Count; $i++) { if (-not $lines[$i].ok) { $checks[$i].a, $checks[$i].b } })
    Get-ChildItem -LiteralPath $runs -Directory | Where-Object Name -NotIn $wrong | Get-ChildItem -Filter '*.bmp' | Remove-Item -Force
}
if ($Game -and $notRun.Count) { [Console]::Error.WriteLine("not run: $($notRun -join ', ')"); exit 2 }
exit ($failed ? 1 : 0)
