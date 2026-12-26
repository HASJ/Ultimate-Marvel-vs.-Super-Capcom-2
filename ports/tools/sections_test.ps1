<#
.SYNOPSIS
  End-to-end test of the palette sections (ports/port/nl/nl_section.c): scripted fights of Storm's on the soft, GPU and
  OpenGL 1 renderers, their shots compared pixel by pixel.

.DESCRIPTION
  Build and install the port first. Every run is hidden and keeps its own config folder (.agent/rules/headless-test.md);
  sections_test.mjs makes the files they use and compares their shots, so node must be on the PATH.
  Four fights: Storm against Storm in two colours (she stands, walks, jumps, does her cape attack, the Lightning Attack,
  which shocks the other, and the Hail Storm, which darkens the fight), the same two with the other's Lightning Storm,
  which makes her glow and darkens the first while she glows from a punch, Storm against Ken (he burns her, she tags
  out), and training started on her (--training-char, which restarts the game from its patch DLL), where states saved
  before and in her lightning's glow are loaded. The section file labels every pixel of every cell of her body by a
  pattern, so that every cell takes the new way.
  The measure for an edited colour is a disc whose palette has that colour itself, drawn without sections: the whole
  picture must be the same. Where a section is, is worked out from the character file: in a few shots that show one whole
  sprite of hers, that sprite is found, and with it the section of each pixel.

    unedited  with the pattern file and no colours, as without a file; on the soft renderer in all six colours
    edited    with every section coloured, as with the disc's palette changed; and not as without
    one       with one section coloured F0F0, the shots differ where that section is and nowhere else
    each      with each section in a colour of its own, every pixel has its section's
    flash     while she is lit up by a hit, a shock or a burn, none of the edited colours is on her; in the glow of her
              Lightning Storm the shots are as without them
    darkened  while the hyper darkens the fight, the edited colours are there, halved; on a Storm who glows from a punch
              then, the shots are as without them
    mirror    with the sections of one of the two colours edited, only the Storm in that colour has them
    tag       the fighter who comes in for her is the same with the edited colours
    disc      a cell whose pixels are not the ones labelled is drawn as one without labels
    own       with an exception for one sprite and part, that sprite shows its own labels and no other does
    rollback  with MVC2_NET_STRESS=8 (each frame run again eight frames deep), as without
    loaded    a state loaded in a glow or in the hyper's darkening, and one saved in a glow: the first frame drawn after
              it, and those that follow, as with the disc's palette changed
    memory    the hash of the game's state and the checksum netplay's peers compare, each frame, with every section
              coloured as without a file
    discard   frames that are run but not drawn (a measuring run of hers) take no more memory than without a file
    installed with nothing set, the section file beside the exe is read: no colours, as without a file; coloured, not

.PARAMETER Game
  A run folder that mvc2_test prepared ({dist}): the game, its sections, paintings and disc are taken from there and not from
  ports/build-dist. Exit code 2 then says that the test could not do its work, which is no verdict: an error of the script, or a
  run that did not end in time. Of each failed check only the first shot that it names is kept.
.PARAMETER Out
  Where the runs, the files and report.txt go (made anew); by default ports/build/sections_test.
.PARAMETER Disc
  The game data's folder; by default the installed build's.
.PARAMETER Sections
  A folder with a real PL2A.SEC: only `unedited` is run, with that file in place of the pattern.
.PARAMETER Only
  A pattern for the runs' names (such as '^training'): the others, and the checks that need them, are left out.
.PARAMETER Part
  One of the parts that tests/registry/sections.txt names: its runs and the checks between them. Together they have every
  check.
.PARAMETER Jobs
  How many runs go side by side.

  Exit code 0: every check passed.
#>
param(
    [string]$Game = '',
    [string]$Out = '',
    [string]$Disc = '',
    [string]$Sections = '',
    [string]$Only = '',
    [string]$Part = '',
    [int]$Jobs = 5,
    [int]$TimeoutSec = 1800
)

$ErrorActionPreference = 'Stop'
trap { if ($Game) { [Console]::Error.WriteLine("not run: $_"); exit 2 }; break }      # else an error's own exit code, 1, would say failed
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$dist = $Game ? (Resolve-Path -LiteralPath $Game).Path : (Join-Path $root 'ports\build-dist')
$exe = Join-Path $dist 'mvc2dc.exe'
$tool = Join-Path $PSScriptRoot 'sections_test.mjs'
if ($Out -eq '') { $Out = Join-Path $root 'ports\build\sections_test' }
if ($Disc -eq '') { $Disc = Join-Path $dist 'disc' }
$Out = [IO.Path]::GetFullPath($Out)
if (Test-Path -LiteralPath $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
$files = Join-Path $Out 'files'
New-Item -ItemType Directory -Force $files | Out-Null
$made = & node $tool files $Disc $files (Join-Path $dist 'sections\PL2A.SEC')
if ($LASTEXITCODE -ne 0) { throw 'sections_test.mjs could not make its files' }

# ---- the fights: hop_trace.ps1's route, the cursors moved to Storm (and Ken), each side's colour by the button

$later = (2900, 3050, 3200, 3350, 3500, 3650, 3800, 3950, 4100, 4250, 4400 | ForEach-Object { "${_}:b1,${_}:p2:b1" }) -join ','
$toStorm = '1840:p2:down,1855:p2:down,1870:p2:down,1885:p2:down,1900:p2:right'
$toKen = '1840:p2:up,1855:p2:left,1870:p2:left,1885:p2:left,1900:p2:left'
function Get-Route([string]$Rival, [string]$Mine, [string]$Theirs) {
    '300:start,500:start,700:start,900:start,940:down,952:down,964:down,976:down,985:right,993:right,' +
    "1000:$Mine,1100:right,1200:b1,1300:right,1400:b1,1600:b1,1700:start,1800:p2:start,$Rival,2000:p2:$Theirs," +
    "2100:p2:right,2200:p2:b1,2300:p2:right,2400:p2:b1,2600:p2:b1,2700:p2:start,$later"
}
# P1 stands, walks up, punches, does her cape attack (HK), three Lightning Attacks (236HP: the first hits), 236 with both
# punches (no hyper), a jump with HK, and the Hail Storm (214 with both punches) that darkens the fight
$mirror = @{
    rival = $toStorm; frames = 6140
    play = '4600+110:right,4730:b1,4760:b5,4830:down,4833:right,4836:b2,4950+30:right,5000:b2,5060:down,5063:right,5066:b2,' +
           '5180+30:right,5230:down,5233:right,5236:b2,5400+40:right,5450:down,5453:right,5456:b1,5456:b2,5700+20:up,5715:b5,' +
           '5900:down,5903:left,5906:b1,5906:b2'
    shots = 4500, 4520, 4540, 4560, 4580, 4620, 4680, 4740, 4765, 4775, 4800, 4845, 4860, 4880, 4920, 4980, 5010, 5020, 5040, 5075,
            5090, 5100, 5120, 5140, 5160, 5180, 5245, 5255, 5280, 5400, 5460, 5470, 5490, 5520, 5540, 5560, 5580, 5600, 5620, 5640,
            5710, 5720, 5735, 5750, 5910, 5920, 5930, 5940, 5950, 5970, 6000, 6030, 6060, 6090, 6120
}
# P2 does the Lightning Storm (41236 with both punches), and P1's HP glows as it darkens the fight; then P2 glows
$glow = @{
    rival = $toStorm; frames = 4800
    play = '4600+6:p2:right,4603+9:p2:down,4609+9:p2:left,4613:p2:b1,4613:p2:b2,4618:b2'
    shots = @(4500, 4580, 4600, 4622, 4628) + (4640..4672 | Where-Object { $_ % 4 -eq 0 }) + (4674..4710) + @(4714, 4720, 4740, 4760, 4780)
}
# Ken's Shouryuuken burns her twice; then she tags out
$burn = @{
    rival = $toKen; frames = 5580
    play = '4600+110:right,4760:p2:left,4763:p2:down,4766:p2:left,4767:p2:down,4770:p2:b2,4950+100:right,5080:p2:left,5083:p2:down,' +
           '5086:p2:left,5087:p2:down,5089:p2:b2,5300:b1,5300:b4'
    shots = 4500, 4620, 4740, 4785, 4800, 4815, 4860, 4920, 4980, 5040, 5095, 5100, 5110, 5130, 5160, 5220, 5280, 5310, 5340, 5400,
            5430, 5460, 5500, 5560
}
# Lightning Attacks that hit nobody and the Hail Storm; the first state is saved while she stands, the second in the glow
$training = @{
    arg = '--training-char=2A'; frames = 770
    play = '400:down,403:right,406:b2,600:down,603:left,606:b1,606:b2,700:down,703:right,706:b2'
    keys = '300:save,310:slotnext,425:save,460:load,520:slotprev,660:load,725:load'
    shots = @(290, 320, 410, 415, 420) + (424..432) + (456..476) + @(500, 620, 645) + (656..668) + @(690, 710, 715) + (720..732) + @(760)
}
# twenty of her moves measured, with no frame drawn
$measure = @{ arg = "--measure-movelist=`"$(Join-Path $files 'jobs.txt')`" --measure-out=results.txt"; frames = 1000000; peak = $true }
$scenes = @{ mirror = $mirror; glow = $glow; burn = $burn; training = $training; measure = $measure }
# what those fights show at some of their frames, as seen in their shots: the same presses give the same fight
$frames = @{
    burned = 4800, 5100, 5160       # she is lit up by the fire
    unburned = 4740, 4980, 5220     # and is not
    shocked = 4740, 4860            # one Storm glows with her attack, the other is shocked by it
    dark = 5940, 5950, 5970         # the hyper darkens the other Storm
    alone = 4775, 5245, 5720, 5750  # the first Storm is one sprite (her cape is often another), whole and in front
}
$tagged = 5430                      # from here on she is gone, her partner fights
$frozen = @{ from = 4640; to = 4672 }       # P2's hyper darkens P1, whose punch glows
$glowing = @{ from = 4674; to = 4710 }      # P2's Lightning Storm glows, in each of its three colours

# ---- the runs: a name, its fight, and what is not as in the plain run

$soft = @{ MVC2_RENDERER = 'soft' }
$gpu = @{ MVC2_RENDERER = 'gpu' }
$gl = @{ MVC2_RENDERER = 'gl' }
$xbr = @{ MVC2_RENDERER = 'gpu'; MVC2_TEX_FILTER = 'xbr'; MVC2_FILTER_TARGET = 'sprites'; MVC2_FILTER_SCALE = '2'; MVC2_RESOLUTION = '2'; MVC2_SHOTVIEW = '1' }
$pattern = $Sections -ne '' ? (Resolve-Path $Sections).Path : (Join-Path $files 'pattern')
$cases = [Collections.Generic.List[hashtable]]::new()
$pairs = [Collections.Generic.List[hashtable]]::new()
function Add-Case([string]$Name, [string]$Scene, [hashtable]$How, [string]$Sec = '0', [string]$Edit = '', [string]$From = $Disc, [string[]]$Pick = @('b1', 'b2'), [hashtable]$More = @{}) {
    $cases.Add(@{ name = $Name; scene = $Scene; how = $How; sec = $Sec; edit = $Edit; disc = $From; pick = $Pick; more = $More })
}
function Add-Pair([string]$Check, [string]$Kind, [string]$A, [string]$B = '', [hashtable]$More = @{}) {
    $pairs.Add(@{ check = $Check; kind = $Kind; a = $A; b = $B } + $More)
}
$edits = Join-Path $files 'edits.txt'; $edits0 = Join-Path $files 'edits-0.txt'
$discAll = Join-Path $files 'disc'; $disc0 = Join-Path $files 'disc-0'

foreach ($r in @{ n = 'soft'; e = $soft }, @{ n = 'gpu'; e = $gpu }, @{ n = 'gl'; e = $gl }, @{ n = 'xbr'; e = $xbr }) {
    $n = $r.n
    Add-Case "$n-plain" 'mirror' $r.e
    Add-Case "$n-unedited" 'mirror' $r.e $pattern
    Add-Pair "unedited $n" 'same' "$n-plain" "$n-unedited"
    if ($Sections -eq '') {
        Add-Case "$n-edited" 'mirror' $r.e $pattern $edits
        Add-Case "$n-palette" 'mirror' $r.e '0' '' $discAll
        Add-Pair "edited $n" 'same' "$n-edited" "$n-palette"
        Add-Pair "edited $n" 'differ' "$n-edited" "$n-plain" @{ least = 10 }
    }
}
foreach ($c in @('b3', 'b4'), @('b5', 'b6')) {
    $n = "colours-$($c -join '')"
    Add-Case "$n-plain" 'mirror' $soft '0' '' $Disc $c
    Add-Case "$n-unedited" 'mirror' $soft $pattern '' $Disc $c
    Add-Pair "unedited $n" 'same' "$n-plain" "$n-unedited"
}
# P1 in the second colour, P2 in the first: their normal lines are the ones most like the glows' (8 of 15 colours)
$second = 'b4', 'b1'
Add-Case 'glow-plain' 'glow' $soft '0' '' $Disc $second
Add-Case 'glow-unedited' 'glow' $soft $pattern '' $Disc $second
Add-Pair 'unedited glow' 'same' 'glow-plain' 'glow-unedited'
Add-Case 'burn-plain' 'burn' $soft
Add-Case 'burn-unedited' 'burn' $soft $pattern
Add-Pair 'unedited burn' 'same' 'burn-plain' 'burn-unedited'
# the training runs are the same but for the message of the state saved or loaded, which stays for two seconds of the clock
$message = @{ skip = 200, 26, 440, 46 }
Add-Case 'training-plain' 'training' $soft
Add-Case 'training-unedited' 'training' $soft $pattern
Add-Pair 'unedited training' 'same' 'training-plain' 'training-unedited' $message
if ($Sections -eq '') {
    Add-Case 'burn-edited' 'burn' $soft $pattern $edits
    Add-Case 'burn-palette' 'burn' $soft '0' '' $discAll
    Add-Pair 'edited burn' 'same' 'burn-edited' 'burn-palette'
    Add-Pair 'flash (hit, burned)' 'colour' 'burn-edited' '' @{ frames = 'burned'; none = $true }
    Add-Pair 'flash (before and after it)' 'colour' 'burn-edited' '' @{ frames = 'unburned' }
    Add-Pair 'tag' 'same' 'burn-edited' 'burn-plain' @{ from = $tagged }
    Add-Pair 'flash (shocked by lightning)' 'colour' 'soft-edited' '' @{ frames = 'shocked'; none = $true }
    Add-Pair 'darkened' 'colour' 'soft-edited' 'soft-plain' @{ frames = 'dark'; dark = $true }
    foreach ($r in @{ n = 'soft'; e = $soft }, @{ n = 'gpu'; e = $gpu }, @{ n = 'gl'; e = $gl }) {
        $n = "glow-$($r.n)"
        Add-Case "$n-edited" 'glow' $r.e $pattern $edits $Disc $second
        Add-Case "$n-palette" 'glow' $r.e '0' '' $discAll $second
        Add-Pair "edited glow $($r.n)" 'same' "$n-edited" "$n-palette"
    }
    Add-Case 'glow-first' 'glow' $soft $pattern $edits0 $Disc $second
    Add-Case 'glow-second' 'glow' $soft $pattern (Join-Path $files 'edits-1.txt') $Disc $second
    Add-Pair 'flash (her Lightning Storm)' 'same' 'glow-first' 'glow-plain' $glowing
    Add-Pair 'flash (before it)' 'differ' 'glow-first' 'glow-plain' @{ to = $glowing.from - 1; least = 10 }
    Add-Pair 'flash (after it)' 'differ' 'glow-first' 'glow-plain' @{ from = $glowing.to + 1; least = 5 }
    Add-Pair 'darkened (in a glow)' 'same' 'glow-second' 'glow-plain' $frozen
    Add-Pair 'darkened (before it)' 'differ' 'glow-second' 'glow-plain' @{ to = 4600; least = 3 }
    Add-Case 'mirror-edited' 'mirror' $soft $pattern $edits0
    Add-Case 'mirror-palette' 'mirror' $soft '0' '' $disc0
    Add-Pair 'mirror' 'same' 'mirror-edited' 'mirror-palette'
    Add-Pair 'mirror' 'differ' 'mirror-edited' 'soft-plain' @{ least = 10 }
    Add-Pair 'mirror' 'differ' 'mirror-edited' 'soft-edited' @{ least = 10 }
    Add-Case 'one-edited' 'mirror' $soft $pattern (Join-Path $files 'edits-one.txt')
    Add-Case 'each-edited' 'mirror' $soft $pattern (Join-Path $files 'edits-each.txt')
    Add-Pair 'one' 'where' 'one-edited' '' @{ plain = 'soft-plain'; slots = 'mirror-palette' }
    Add-Pair 'each' 'where' 'each-edited' '' @{ plain = 'soft-plain'; slots = 'mirror-palette'; each = $true }
    Add-Case 'installed-unedited' 'mirror' $gpu ''
    Add-Case 'installed-edited' 'mirror' $gpu '' (Join-Path $files 'edits-installed.txt')
    Add-Pair 'installed' 'read' 'installed-unedited'
    Add-Pair 'installed' 'same' 'installed-unedited' 'gpu-plain'
    Add-Pair 'installed' 'differ' 'installed-edited' 'gpu-plain' @{ least = 10 }
    Add-Case 'discard-plain' 'measure' $soft
    Add-Case 'discard-pattern' 'measure' $soft $pattern
    Add-Pair 'discard' 'peak' 'discard-plain' 'discard-pattern' @{ most = 60 }
    Add-Case 'disc-foreign' 'mirror' $soft (Join-Path $files 'foreign') $edits
    Add-Case 'disc-fewer' 'mirror' $soft (Join-Path $files 'fewer') $edits
    Add-Pair 'disc' 'same' 'disc-foreign' 'disc-fewer'
    Add-Pair 'disc' 'differ' 'disc-foreign' 'soft-edited' @{ least = 10 }
    Add-Case 'own-cell' 'mirror' $soft (Join-Path $files 'cell') (Join-Path $files 'edits-cell.txt')
    Add-Case 'own-sprite' 'mirror' $soft (Join-Path $files 'own') (Join-Path $files 'edits-cell.txt')
    Add-Pair 'own' 'some' 'own-sprite' '' @{ all = 'own-cell'; none = 'soft-plain' }
    Add-Case 'rollback-edited' 'mirror' $soft $pattern $edits $Disc @('b1', 'b2') @{ MVC2_NET_STRESS = '8' }
    Add-Pair 'rollback' 'same' 'rollback-edited' 'soft-edited'
    $log = @{ MVC2_STATE_LOG = 'state.log' }
    Add-Case 'memory-plain' 'mirror' $gpu -More $log
    Add-Case 'memory-edited' 'mirror' $gpu $pattern $edits -More $log
    Add-Pair 'memory' 'log' 'memory-plain' 'memory-edited' @{ file = 'state.log'; least = $mirror.frames - 100 }
    Add-Pair 'loaded' 'differ' 'training-soft-edited' 'training-plain' @{ least = 10 }
    foreach ($r in @{ n = 'soft'; e = $soft }, @{ n = 'gpu'; e = $gpu }, @{ n = 'gl'; e = $gl }) {
        $n = "training-$($r.n)"
        Add-Case "$n-edited" 'training' $r.e $pattern $edits
        Add-Case "$n-palette" 'training' $r.e '0' '' $discAll
        Add-Pair "loaded $($r.n)" 'same' "$n-edited" "$n-palette" $message
    }
}

$parts = @{
    soft = '^(soft|mirror|one|each)-'; discs = '^(soft-(plain|edited)$|disc-|own-|rollback-)'; gpu = '^(gpu|installed)-'; xbr = '^xbr-'
    gl = '^(gl|memory)-'; colours = '^colours-'; glow = '^glow-'; burn = '^burn-'; training = '^(training|discard)-'
}
function Select-Pair([string]$Pattern) {        # the checks that need no other runs than those
    $has = @('') + @($cases.name -match $Pattern)
    $pairs | Where-Object { -not (@($_.a, $_.b, $_.all, $_.none, $_.plain, $_.slots) | Where-Object { $_ -is [string] -and $_ -notin $has }) }
}
if ($Part -ne '') {
    if (-not $parts[$Part]) { throw "there is no part $Part" }
    $inParts = @($parts.Values | ForEach-Object { Select-Pair $_ })
    $none = @($pairs | Where-Object { $inParts -notcontains $_ })
    if ($none) { throw "no part has the check $($none[0].check)" }
    $Only = $parts[$Part]
}
if ($Only -ne '') {
    $pairs = @(Select-Pair $Only)
    $cases = @($cases | Where-Object { $_.name -match $Only })
}

# ---- the runs carried out, $Jobs side by side

$given = 'MVC2_PRESS', 'MVC2_SHOT', 'MVC2_RENDERER', 'MVC2_TEX_FILTER', 'MVC2_FILTER_TARGET', 'MVC2_FILTER_SCALE',
         'MVC2_RESOLUTION', 'MVC2_SHOTVIEW', 'MVC2_SECTIONS', 'MVC2_SECTION_COLOURS', 'MVC2_NET_STRESS', 'MVC2_HEADLESS',
         'MVC2_TRAINING_KEYS', 'MVC2_STATE_LOG'
$all = $given + 'MVC2_FRAMES', 'MVC2_FPS', 'MVC2_CLOCK', 'MVC2_UNLOCK', 'MVC2_RDTHREADS', 'MVC2_CONFIG', 'MVC2_DC_DISC',
               'SDL_WINDOW_ACTIVATE_WHEN_SHOWN'
$before = @{}
foreach ($k in $all) { $before[$k] = [Environment]::GetEnvironmentVariable($k) }
$runs = Join-Path $Out 'runs'
$began = Get-Date
$times = [Collections.Generic.List[string]]::new()
$bad = [Collections.Generic.List[string]]::new()
$notRun = [Collections.Generic.List[string]]::new()
$live = [Collections.Generic.List[hashtable]]::new()
function Wait-Room([int]$Room) {
    while ($live.Count -gt $Room) {
        foreach ($r in @($live)) {
            $over = ((Get-Date) - $r.at).TotalSeconds
            if ($r.peak -and -not $r.p.HasExited) {
                # the most memory the game has had so far; it only grows
                $kb = (Get-CimInstance Win32_Process -Filter "ParentProcessId=$($r.p.Id) and Name='mvc2dc.exe'").PeakPageFileUsage
                if ($kb) { $r.mb = [int]($kb / 1024) }
            }
            if (-not $r.p.HasExited -and $over -lt $TimeoutSec) { continue }
            if (-not $r.p.HasExited) { & taskkill /T /F /PID $r.p.Id 2>$null | Out-Null; $bad.Add("$($r.name) timed out"); $notRun.Add($r.name) }
            elseif ($r.p.ExitCode -ne 0) { $bad.Add("$($r.name) ended with exit code $($r.p.ExitCode)") }
            if ($r.peak) { Set-Content (Join-Path $runs "$($r.name)\peak.txt") $r.mb }
            $times.Add(('{0}: {1:n0} s{2}' -f $r.name, $over, ($r.peak ? ", $($r.mb) MB at the most" : '')))
            [void]$live.Remove($r)
        }
        if ($live.Count -gt $Room) { Start-Sleep -Milliseconds 500 }
    }
}
try {
    foreach ($c in $cases) {
        Wait-Room ($Jobs - 1)
        $scene = $scenes[$c.scene]
        $dir = Join-Path $runs $c.name
        New-Item -ItemType Directory -Force (Join-Path $dir 'cfg') | Out-Null
        foreach ($k in $given) { Remove-Item "Env:$k" -ErrorAction SilentlyContinue }
        # 1:minimize: only the frames of MVC2_SHOT are drawn; the game runs, and makes its lists, in all of them
        $set = @{
            MVC2_FRAMES = "$($scene.frames)"; MVC2_FPS = '0'; MVC2_CLOCK = '1766000000'; MVC2_UNLOCK = '1'; MVC2_RDTHREADS = '2'
            MVC2_PRESS = '1:minimize,' + ($scene.rival ? (Get-Route $scene.rival $c.pick[0] $c.pick[1]) + ',' : '') + $scene.play; MVC2_SHOT = $scene.shots -join ','
            MVC2_CONFIG = (Join-Path $dir 'cfg'); MVC2_DC_DISC = $c.disc; SDL_WINDOW_ACTIVATE_WHEN_SHOWN = '0'
        }
        if (-not $scene.shots) { $set.Remove('MVC2_PRESS'); $set.Remove('MVC2_SHOT') }
        if ($c.sec -ne '') { $set.MVC2_SECTIONS = $c.sec }      # not set: the installed files
        if ($scene.keys) { $set.MVC2_TRAINING_KEYS = $scene.keys }
        if ($c.edit -ne '') { $set.MVC2_SECTION_COLOURS = $c.edit }
        foreach ($from in $set, $c.how, $c.more) { foreach ($k in $from.Keys) { Set-Item "Env:$k" $from[$k] } }
        $p = Start-Process cmd.exe -WorkingDirectory $dir -ArgumentList '/v:on', '/c', "start `"`" /min /wait `"$exe`" $($scene.arg) & exit !errorlevel!" -WindowStyle Hidden -PassThru
        $null = $p.Handle       # so that its exit code can be read
        $live.Add(@{ name = $c.name; p = $p; at = Get-Date; peak = $scene.peak; mb = 0 })
    }
    Wait-Room 0
} finally {
    foreach ($k in $all) { [Environment]::SetEnvironmentVariable($k, $before[$k]) }
}

@{ pairs = $pairs; frames = $frames; disc = $Disc } | ConvertTo-Json -Depth 5 | Set-Content (Join-Path $runs 'checks.json')
$lines = @(& node $tool check $runs | ForEach-Object { $_ | ConvertFrom-Json })
if ($LASTEXITCODE -ne 0 -or $lines.Count -ne $pairs.Count) { $bad.Add('sections_test.mjs check did not finish'); $notRun.Add('the checks') }
$failed = @($lines | Where-Object { -not $_.ok }).Count + $bad.Count

$report = @('Results', "  $made") +
    ($lines | ForEach-Object { '  {0} {1}: {2}' -f ($_.ok ? 'PASS' : 'FAIL'), $_.check, $_.text }) +
    ($bad | ForEach-Object { "  FAIL $_" }) +
    ($failed ? "  $failed failed" : "  all $($lines.Count) checks passed") +
    @('', 'Run', "  $($began.ToString('s')), $([int]((Get-Date) - $began).TotalSeconds) s, $($cases.Count) runs, $Jobs side by side", "  $exe") +
    ($times | ForEach-Object { "  $_" })
$report | Set-Content (Join-Path $Out 'report.txt')
$report
if ($Game) {        # the shots and the changed discs take gigabytes
    $keep = @(for ($i = 0; $i -lt $lines.Count; $i++) {
        if (-not $lines[$i].ok -and $lines[$i].text -match '\b(\d+) \(') { $p = $pairs[$i]; $p.a, $p.b, $p.plain | ForEach-Object { "$_\shot_$($Matches[1]).bmp" } }
    })
    Get-ChildItem -LiteralPath $runs -Filter '*.bmp' -Recurse | Where-Object { "$($_.Directory.Name)\$($_.Name)" -notin $keep } | Remove-Item -Force
    Remove-Item -LiteralPath $files -Recurse -Force
}
if ($Game -and $notRun.Count) { [Console]::Error.WriteLine("not run: $($notRun -join ', ')"); exit 2 }
exit ($failed ? 1 : 0)
