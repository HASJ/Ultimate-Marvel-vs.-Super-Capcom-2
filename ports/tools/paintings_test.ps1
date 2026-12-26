<#
.SYNOPSIS
  End-to-end test of the paintings in the hyper cut-in, the tag freeze and the team hyper (ports/port/nl/nl_painting.c).

.DESCRIPTION
  Build and install the port first. Every run is hidden and keeps its own config folder (.agent/rules/headless-test.md);
  paintings_test.mjs reads their shots, so node must be on the PATH.
  Three fights. In the first Ken does a hyper, tags a partner in with a super tag, and does a team hyper with the other. In
  the second a partner comes in from his hyper with a delayed one. In the third, a mirror match, each Storm does the Hail
  Storm in her own colour, player 1's with edited palette sections.

    shows    each of those pictures is the right fighter's painting in the colours he wears, on the soft, GPU and OpenGL 1
             renderers: worked out from the colour maps and the character's palettes, with nothing of the port's
    same     MVC2_PAINTINGS=0 draws what the build before drew (with -Before only); and a run that rolls back 8 frames
             at every frame draws what one that does not draws
    log      the game's state is the same in every frame with and without paintings
    sent     no frame that shows a picture sends the GPU more than it does without paintings: they were there before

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
.PARAMETER Jobs
  How many runs go side by side.

  Exit code 0: every check passed.
#>
param([string]$Before = '', [string]$Game = '', [string]$Out = '', [string]$Disc = '', [int]$Jobs = 3, [int]$TimeoutSec = 900)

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

$later = (2900, 3050, 3200, 3350, 3500, 3650, 3800, 3950, 4100, 4250, 4400 | ForEach-Object { "${_}:b1,${_}:p2:b1" }) -join ','
$start = '300:start,500:start,700:start,900:start'
$team = '1100:right,1200:b1,1300:right,1400:b1,1600:b1,1700:start,1800:p2:start'
$rivals = "2100:p2:right,2200:p2:b1,2300:p2:right,2400:p2:b1,2600:p2:b1,2700:p2:start,$later"
# Ken's Shouryuu Reppa (236 with both punches), an assist button in it (the super tag), then both (the team hyper)
$ken = @{
    frames = 5200; shots = 4655, 4665, 4670, 4675, 4722, 4723, 4724, 4726, 5160, 5170, 5185
    press = "$start,940:up,952:left,964:left,976:left,1000:b1,$team,2000:p2:b1,$rivals," +
            '4640:down,4643:right,4646:b1,4646:b2,4720+3:b3,5150+4:b3,5150+4:b6'
}
# the partner's own hyper asked for in Ken's, by the same buttons
$delayed = @{
    frames = 4730; shots = , 4725
    press = "$start,940:up,952:left,964:left,976:left,1000:b1,$team,2000:p2:b1,$rivals," +
            '4640:down,4643:right,4646:b1,4646:b2,4688:down,4691:right,4694:b1,4694:b2,4700:down,4703:right,4706:b1,4706:b2'
}
# Storm's Hail Storm (214 with both punches), player 1's and then player 2's
$storm = @{
    frames = 5080; shots = 4660, 5060
    press = "$start,940:down,952:down,964:down,976:down,985:right,993:right,1000:b2,$team," +
            "1840:p2:down,1855:p2:down,1870:p2:down,1885:p2:down,1900:p2:right,2000:p2:b1,$rivals," +
            '4600:down,4603:left,4606:b1,4606:b2,5000:p2:down,5003:p2:right,5006:p2:b1,5006:p2:b2'
}
# her suit green and the roots of her hair red, in the colour that button 2 gives
$edits = Join-Path $Out 'edits.txt'
$stormColour = 2
"2A $stormColour suit-top 2=F9FD 3=F6EB 4=F4C9 5=F3A7 6=F285 7=F163 8=F042",
"2A $stormColour suit-legs 2=F9FD 3=F6EB 4=F4C9 5=F3A7 6=F285 7=F163 8=F042",
"2A $stormColour hair-roots 2=FF88 3=FE66 4=FC44 5=FA33 6=F822 7=F511" | Set-Content $edits

$cases = [Collections.Generic.List[hashtable]]::new()
$checks = [Collections.Generic.List[hashtable]]::new()
function Add-Case([string]$Name, [hashtable]$Scene, [hashtable]$How, [string]$With = $exe) {
    $cases.Add(@{ name = $Name; scene = $Scene; how = $How; exe = $With })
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
# the pictures' boxes on the screen: x, y and width, near enough for paintings_test.mjs to find them
foreach ($r in 'soft', 'gpu', 'gl') {
    # his partners are the same fighter twice: the tag's is in the first colour, the team hyper's in the second
    $all = @{ check = 'shows'; a = "ken-$r"; left = $true }
    $checks.Add($all + @{ what = "hyper, $r"; frame = 4670; name = 'ken'; colour = 0; kind = 'hyper'; at = @(-31, -56, 334); least = .6 })
    $checks.Add($all + @{ what = "tag, $r"; frame = 4723; name = 'ruby_heart'; colour = 0; kind = 'hyper'; at = @(18, 124, 88); least = .5 })
    $checks.Add($all + @{ what = "team, $r"; frame = 5185; name = 'ken'; colour = 0; kind = 'team'; at = @(5, 80, 179); least = .6 })
    $checks.Add($all + @{ what = "team, $r"; frame = 5185; name = 'ruby_heart'; colour = 1; kind = 'team'; at = @(0, 235, 193); least = .5 })
}
$checks.Add(@{ check = 'shows'; what = 'delayed hyper'; a = 'delayed-gpu'; frame = 4725; name = 'ruby_heart'; kind = 'hyper'
               colour = 0; left = $true; at = @(-31, -56, 334); least = .4 })      # both fighters' effects are drawn over it
$checks.Add(@{ check = 'shows'; what = 'mirror match, player 1 with edited sections'; a = 'storm-gpu'; frame = 4660; name = 'storm'; kind = 'hyper'
               colour = $stormColour; edits = $edits; left = $true; at = @(-31, -56, 334); least = .5 })
$checks.Add(@{ check = 'shows'; what = 'mirror match, player 2'; a = 'storm-gpu'; frame = 5060; name = 'storm'; kind = 'hyper'
               colour = 0; left = $false; at = @(337, -56, 334); least = .5 })
if ($Before -ne '') {
    $Before = (Resolve-Path $Before).Path
    Add-Case 'before-gpu' $ken $gpu $Before
    $checks.Add(@{ check = 'same'; a = 'ken-gpu-none'; b = 'before-gpu'; frames = $ken.shots })
}
$checks.Add(@{ check = 'same'; a = 'ken-rollback'; b = 'ken-gpu'; frames = $ken.shots })
$checks.Add(@{ check = 'log'; a = 'ken-gpu'; b = 'ken-gpu-none'; least = $ken.frames - 100 })
foreach ($at in @(4640, 4690), @(4715, 4735), @(5145, 5195)) { $checks.Add(@{ check = 'sent'; a = 'ken-gpu'; b = 'ken-gpu-none'; from = $at[0]; to = $at[1] }) }

# ---- the runs carried out, $Jobs side by side

$given = 'MVC2_RENDERER', 'MVC2_PAINTINGS', 'MVC2_STATE_LOG', 'MVC2_GPUSTATS', 'MVC2_NET_STRESS', 'MVC2_SECTIONS', 'MVC2_SECTION_COLOURS',
         'MVC2_HEADLESS', 'MVC2_SHOTVIEW', 'MVC2_RESOLUTION', 'MVC2_TEX_FILTER'
$all = $given + 'MVC2_PRESS', 'MVC2_SHOT', 'MVC2_FRAMES', 'MVC2_FPS', 'MVC2_CLOCK', 'MVC2_UNLOCK', 'MVC2_KEN_DASH_GAUGE', 'MVC2_RDTHREADS',
               'MVC2_CONFIG', 'MVC2_DC_DISC', 'SDL_WINDOW_ACTIVATE_WHEN_SHOWN'
$was = @{}
foreach ($k in $all) { $was[$k] = [Environment]::GetEnvironmentVariable($k) }
$began = Get-Date
$times = [Collections.Generic.List[string]]::new()
$bad = [Collections.Generic.List[string]]::new()
$notRun = [Collections.Generic.List[string]]::new()
$live = [Collections.Generic.List[hashtable]]::new()
function Wait-Room([int]$Room) {
    while ($live.Count -gt $Room) {
        foreach ($r in @($live)) {
            $over = ((Get-Date) - $r.at).TotalSeconds
            if (-not $r.p.HasExited -and $over -lt $TimeoutSec) { continue }
            if (-not $r.p.HasExited) { & taskkill /T /F /PID $r.p.Id 2>$null | Out-Null; $bad.Add("$($r.name) timed out"); $notRun.Add($r.name) }
            elseif ($r.p.ExitCode -ne 0) { $bad.Add("$($r.name) ended with exit code $($r.p.ExitCode)") }
            $times.Add(('{0}: {1:n0} s' -f $r.name, $over))
            [void]$live.Remove($r)
        }
        if ($live.Count -gt $Room) { Start-Sleep -Milliseconds 500 }
    }
}
try {
    foreach ($c in $cases) {
        Wait-Room ($Jobs - 1)
        $dir = Join-Path $runs $c.name
        New-Item -ItemType Directory -Force (Join-Path $dir 'cfg') | Out-Null
        foreach ($k in $given) { Remove-Item "Env:$k" -ErrorAction SilentlyContinue }
        # only the frames of MVC2_SHOT are drawn, but in the runs whose drawing is itself timed or compared
        $undrawn = $c.how.MVC2_GPUSTATS ? '' : '1:minimize,'
        $set = @{
            MVC2_FRAMES = "$($c.scene.frames)"; MVC2_FPS = '0'; MVC2_CLOCK = '1766000000'; MVC2_UNLOCK = '1'; MVC2_KEN_DASH_GAUGE = '1'
            MVC2_RDTHREADS = '2'; MVC2_PRESS = $undrawn + $c.scene.press; MVC2_SHOT = $c.scene.shots -join ','; MVC2_CONFIG = (Join-Path $dir 'cfg')
            MVC2_DC_DISC = $Disc; SDL_WINDOW_ACTIVATE_WHEN_SHOWN = '0'
        }
        foreach ($from in $set, $c.how) { foreach ($k in $from.Keys) { Set-Item "Env:$k" $from[$k] } }
        $p = Start-Process cmd.exe -WorkingDirectory $dir -WindowStyle Hidden -PassThru -ArgumentList '/v:on', '/c',
            "start `"`" /min /wait `"$($c.exe)`" & exit !errorlevel!"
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
