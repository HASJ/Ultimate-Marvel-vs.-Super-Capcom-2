<#
.SYNOPSIS
  Headless check of Ken's dash cancels out of specials and hypers (src/s_pl27.c, include/pl27_dash.h): runs the PC
  port with MVC2_KEN_DASH_TRACE=1 and prints the KENDASH lines of mvc2.log.

.DESCRIPTION
  The run is hop_trace.ps1's (minimized, unfocused, its own config folder; .agent/rules/headless-test.md): its -Menu
  route with -Point 27 puts Ken against Cable, the fight under way by frame 4500. Build and install first
  (cmake --build ports/build; cmake --install ports/build --prefix ports/build-dist).

  -Press   the MVC2_PRESS string for the fight: [n][+dur]:[p1:|p2:]key,...  (b1 LP, b2 HP, b4 LK, b5 HK, dash).
           n is the host frame the key goes down at and dur how many host frames it stays down: 't+2:right' is
           "from frame t, held 2 frames" (frames t and t+1), not "at t+2". A press from frame P is first read by
           the game at frame P+1 (the KENDASH f of the line it causes)
  -Frames  MVC2_FRAMES, the run's length in frames
  -Gauge   MVC2_KEN_DASH_GAUGE=1: Ken's side starts with a full gauge (5 levels, 720 points) to pay from
  -Disc    the game data's folder (MVC2_DC_DISC), for a build-dist with no disc folder of its own (a worktree's)
  -Shots   optional MVC2_SHOT frames (shot_n.bmp in build-dist)

  A KENDASH line: f the frame; ev what happened (below); kind 0 neither, 1 combo, 2 guard string; cost in gauge
  points (144 a level); gauge the side's points, after the payment on a paid line; combo and guard the dash cancels
  counted before this line's own (after the move, on a free-* line); act and sp Ken's act_st and pl_sp_type; contact
  the SP_CONTACT_ bits; hits his combo count; em_guard the opponent's guard_cnt; em_dm whether the opponent is being
  hit; free the dash cancels counted under neither (a Hadouken's, before its shot touches) that still wait to see
  what their shot starts; row the Hadoukens dash-cancelled on whiff in a row, before this line's own (a
  free-off line shows it after the cancel that line follows); hchain and hchain_g (last) the Hadouken-into-Hadouken
  cancels in the combo and in the guard string, a chain line's own counted (the lines' leading fields are unchanged).
    paid         a dash cancel went through and took cost
    dash         a paid ground dash's first frame ran: the dash came out
    no-button    refused: both punches or a double tap asked for the dash, not the dash button; nothing is paid
    no-touch     refused: the special or hyper has not touched yet (contact=0), so a whiff can't be cancelled; the
                 Hadouken is exempt once its shot is out
    no-window    refused: it has touched, but a Shouryuuken is outside its window (623LP once he has left the
                 ground, j623LP past half of the rise, 623HP and j623HP from the frame whose routine sets up the second hit)
    no-count     refused: the combo has had its three, or the guard string its one
    no-row       refused: a Hadouken on whiff (kind=0) with three Hadoukens already dash-cancelled on whiff in a row
                 (row=3); it is checked after no-touch and no-window and before no-count and no-gauge, and nothing is paid
    no-gauge     refused: the gauge is short of cost
    chain        a Hadouken was cancelled into a Hadouken (cost 0: no dash); kind 1 or 2 counts it in hchain or hchain_g,
                 kind 0 (nothing of his under way) is not counted
    no-chain     refused: a Hadouken into a Hadouken with two such cancels already in the combo (kind=1) or the guard
                 string (kind=2), hchain=2 or hchain_g=2: at most three Hadoukens chained; nothing else changes
    combo-end    the game ended the combo (combo_reset): the combo's count is cleared
    combo-off    cleared by the once-a-frame check, no combo under way
    guard-start  the opponent guarded a hit out of guard stun, a new guard string: the string's count is cleared
    guard-off    cleared by the once-a-frame check, the opponent out of guard stun
    free-guard   the once-a-frame check moved the free count into the guard count: the opponent is in guard stun
                 (the guard string comes before the combo)
    free-combo   moved into the combo count: a combo of Ken's is under way
    free-off     dropped: neither under way and no shot of his is out (the ground shot's shot_flag and the air
                 shot's air_shot_cnt are both clear)

.NOTES
  Recipes and results (v0.6.25.30.0), all with -Gauge unless said. MVC2_PRESS counts host frames, about 1.2 game
  frames each. P1 walks up with '4500+110:right'; P2 guards crouching with '4600+500:p2:down,4600+500:p2:right'.
  A "loop" repeats its keys every period, t being each start. In 'n+d:key', n is the frame the key goes down at
  and d the frames it is held ('t+2:right' is right held from frame t for 2 frames; '(t+4)+2:b1' is LP down from
  frame t+4 for 2 frames).
  - Shouryuuken loop, period 12 from 4640: 't+2:right,(t+2)+3:down,(t+3)+3:right,(t+4)+2:b1,(t+7)+2:dash,(t+10)+1:dash'
      on hit       paid kind=1 cost=48 (720 to 672); combo-end clears the count when Cable recovers (he is sent
                   across the screen, so the loop doesn't combo)
      guarded      paid kind=2 cost=144 (720 to 576); the next Shouryuuken guarded in the same guard stun: no-count;
                   guard-off when the guard stun ends, and the cancel is paid again
      guarded, without -Gauge (the round's own level, 160 points): paid 144, then no-gauge at 35 points
  - Hadouken loop, period 14: 't+2:down,(t+1)+3:right,(t+2)+2:b1,(t+11)+1:dash,(t+13)+1:dash'
      mid-screen from 4640: paid kind=1 at combo=0, 1 and 2, the combo drops (pushback), then every cancel is
                   paid kind=0 cost=48: the shot is out and nothing is under way (it waits in the free count: see
                   the free-count runs below; this loop's results were taken before that count existed)
      in the corner ('4500+340:right,4500+320:p2:right', loop from 4860): paid kind=1 cost=48 three times
                   (combo=0, 1, 2), then no-count from the fourth on while the hits go on (each Hadouken follows
                   the last with no dash); combo-end clears the count
  - Shouryuu Reppa 't+2:down,(t+1)+3:right,(t+2)+2:b1,(t+2)+2:b2' with 'dash' every 2 frames from t+8:
      guarded at 4640   paid kind=2 cost=144 (720, less the hyper's level, to 432)
      on hit at 4820    paid kind=1 cost=144 (to 144), P2's guard keys ending at 4770

  Touch and window rules (run once each; Ken walks up with '4500+110:left' or ':right', P2 idle unless said). The
  dash is pressed every second host frame ('n+1:dash'); "press P" is the dash press from host frame P, read at
  f=P+1. A KENDASH line's f is that read frame. The game runs 5 ticks (game frames) to 4 host frames: the host
  frames that are a multiple of 4 (4648, 4652, ...) run two ticks, both logged as that f. A press is a new key
  only on the first tick of its host frame, so a dash can never be read on the second tick of such a frame.
  a) 623LP on the ground against Cable, '4640+2:right,4642+3:down,4643+3:right,4644+2:b1':
       one dash press, 4647+1:dash: f=4648 no-touch kind=0 cost=48 contact=0 (the LP has not touched yet)
       dash every second frame from 4647: f=4648 no-touch, f=4650 paid kind=1 cost=48 (720 to 672) contact=1
         hits=1: the window is open from the touch until he leaves the ground
       dash every second frame from 4661 (the 623LP has left the ground): every press no-window kind=1 contact=1
  b) 623HP ('4500+110:right,4640+2:right,4642+3:down,4643+3:right,4644+2:b2'; a per-tick log of the run with no
       dash, one tick a line: g0 f=4645 command and init; g1 f=4646 atck_no 52, no attack box; g2 f=4647 the routine
       takes mark 55; g3 f=4648 55 touched (hit stop 10, contact set), g3..g12 the routine is skipped (hit stop
       10..1); g13 f=4656 hit stop 0, the animation frame has 1 tick left; g14 f=4656 (second tick) the routine takes mark 56,
       and 56 touches the same tick (g15 f=4657: hit stop 10 again); the third hit's mark 57 comes at f=4668):
       4655+1:dash, read at g13 (the first tick of f=4656, the frame before the one that sets up 56): paid kind=1
       cost=48. A dash cannot be read at g14 (second tick of f=4656). The same run with the whole move one host
       frame later ('4641+2:right,4643+3:down,4644+3:right,4645+2:b2', 4656+1:dash): the mark-56 tick falls on
       f=4657, a single tick, and the dash read there is no-window kind=1 (hend=0 at the check, sp_mark_next 56)
  c) j623LP (up 4640+2, right 4643+2, down 4645+3, right 4646+3, b1 4647+2): touched at f=4652 (spd.y 18.21, 17
       gravity steps of 20). dash press 4661: f=4662 paid (14 steps left); press 4662: f=4663 no-window (13 steps)
  d) j623HP ('4500+110:right,4640+2:up,4641+2:right,4643+3:down,4644+3:right,4645+2:b2'; its animation has three
       marks, 56, 57, 57; the init's atck_no 80 (0x50) has no attack box on any frame before the first mark). Per
       tick with no dash: f=4647..4649 atck_no 80, no attack box (routine_2 1 then 2); f=4649 the routine takes mark
       56 (first hit); f=4650 56 touched (hit stop 10 to f=4658, contact set from f=4651); f=4660 (second tick)
       the routine takes mark 57 (second hit, touched at once); f=4670 mark 57 again (third hit). The first hit is
       56 and the second 57, as on the ground the second is 56 (55 first). The window runs from f=4650 to the
       frame before the mark-57 tick:
       4659+1:dash, read at the first tick of f=4660 (the frame before): paid kind=1 cost=48 (720 to 672)
       The same run one host frame later ('4641+2:up,4642+2:right,4644+3:down,4645+3:right,4646+2:b2',
       4660+1:dash): the mark-57 tick is f=4661, a single tick, and the dash read there is no-window kind=1
  e) whiffs, one run each, with Ken walking away from Cable ('4500+110:left'), dash every second frame from 4647
       (4650 for the air ones): 623LP, 623HP, j623LP, j623HP and Shinryuuken (down 4640+2, right 4641+3, b4+b5 at
       4642+2): every KENDASH line is no-touch contact=0, kind=0 (cost 48, 144 for the hyper); nothing is paid
     guarded (P2 holds '4600+500:p2:down,4600+500:p2:right'; 623LP at 4640 with 4647+2:dash, a second at 4652,
       dash every second frame from 4659): f=4648 no-touch kind=0; f=4656 paid kind=2 cost=144 (720 to 576)
       contact=2; f=4660 no-touch kind=2; f=4662..4672 no-count kind=2 guard=1; f=4680.. no-window kind=2;
       f=4684 guard-off, then no-window kind=2 guard=0 on every press: a refused Shouryuuken stays refused after
       the guard stun ends, it is never paid by the gap
  f) the old bug, Ken next to Cable ('4500+110:right,4640+2:b1,4642+2:right,4644+3:down,4645+3:right,4646+2:b1',
       dash from 4649, every second frame): a jab that hit, cancelled into 623LP, dashed before the Shouryuuken
       touched: f=4650, 4652, 4654 no-touch kind=1 cost=48 contact=0 hits=1 (it was paid at f=4650 before). The
       same with 4646+2:b2 (623HP): f=4650, 4652, 4654 no-touch, f=4656 paid contact=1 hits=2 once the HP's first
       hit touched; with Shouryuu Reppa ('4642+2:down,4643+3:right,4644+2:b1,4644+2:b2') and Shinryuuken ('...,
       b4,b5'), dash from 4647: f=4648..4656 no-touch kind=1 cost=144 contact=0 hits=1 every time
     the same in the air (v0.6.50.9.0): an air jab that hit, cancelled into j623LP ('4500+110:right,4638+2:up,
       4641+2:b1,4643+2:right,4645+3:down,4646+3:right,4647+2:b1', b2 for j623HP), dash every second frame from
       4646 to 4700, -Frames 4800: f=4657 no-touch kind=1 cost=48 sp=11 contact=0 hits=1 (the jab's hit not taken
       for the Shouryuuken's), f=4659 paid kind=1 cost=48 contact=1 hits=2 once its own hit touched; the same lines
       for both strengths. In the air the Shouryuuken comes out about when the jab's hit stop ends, so only a press
       read at f=4657 falls before its touch: the presses from 4647 (read at even frames) gave no line before it
  Free count (a Hadouken cancelled before its shot touches is kind=0, paid 48, and waits in dash_free_cnt; run once
  each with -Gauge; the frames are those of the recipe, Ken walks up with '4500+20:right', Cable idle unless said).
  Hadouken 't+2:down,(t+1)+3:right,(t+2)+2:b1' from t=4640, dash '4653+1:dash,4655+1:dash,4657+1:dash,4659+1:dash':
  a) the shot hits: f=4654 paid kind=0 cost=48 free=0 (720 to 672); f=4660 free-combo combo=1 hits=1 free=0; f=4683
       combo-end combo=1. No free-off before the free-combo. Walking '+60', '+95' or '+110' puts Ken so close that
       the shot has hit by f=4654: paid kind=1 at once, the free count never used. Without walking the shot whiffs (c)
  b) the shot is blocked ('4600+500:p2:down,4600+500:p2:right' too): f=4654 paid kind=0; f=4662 free-guard guard=1
       em_guard=1; f=4680 guard-off. A second special in the same guard string, refused with no-count, was not
       reached: with 623LP at '4660+2:right,4662+3:down,4663+3:right,4664+2:b1' Ken had dashed away and the
       Shouryuuken touched nothing (f=4669..4679 no-touch kind=2); it is checked in test_ken_dash_cancel
  c) the shot touches nothing (no walking): f=4654 paid kind=0 cost=48; f=4678 free-off, when the shot's 32 ticks run out
  d) the air Hadouken, jump '4640+2:up' then '4644+2:down,4645+3:right,4646+2:b1', air dash '4650+1:dash' every
       second frame to 4660 (the shot is out at f=4659), Ken walking up '4500+20:right': f=4659 paid kind=0 cost=48;
       f=4668 free-combo combo=1 hits=1 (the shot hit). With '+40' the shot has hit by f=4659: paid kind=1 at
       once. Ken not walking: f=4659 paid kind=0; f=4673 free-off, after the shot landed: the count waited the 14
       frames the shot flew (air_shot_cnt 1); the air shot sets no shot_flag, so without air_shot_cnt it would have
       been dropped at f=4660.
  Hadouken row (a Hadouken dash-cancelled on whiff, kind=0, counts in hadou_row_cnt; three in a row are allowed and
  the fourth is no-row; the row goes back to 0 only when Ken recovers from a Hadouken without cancelling it; run
  once each with -Gauge, Cable idle, Ken not walking). Hadouken 't+2:down,(t+1)+3:right,(t+2)+2:b1', the dash
  'dash' with 'left' pressed together at t+13 (the back dash: without the 'left' Ken dashes forward and the next
  shot hits, paid kind=1), t = 4640, 4680, 4720, 4760: a new Hadouken is refused while the last shot is out, so
  they are 40 frames apart.
  a) four whiff cancels, then a fifth after an uncancelled one (-Frames 5100; the fifth at t=4840, the fourth
       left to recover, its dash is refused):
       f=4654 paid kind=0 cost=48 row=0 (720 to 672); f=4678 free-off row=1
       f=4694 paid kind=0 row=1; f=4718 free-off row=2
       f=4734 paid kind=0 row=2; f=4758 free-off row=3
       f=4774 no-row kind=0 cost=48 gauge=591 row=3 (the gauge is not taken; the fourth Hadouken goes on to its end)
       f=4854 paid kind=0 gauge=548 row=0 (the fifth: the row went back to 0 when the fourth recovered)
  b) a Hadouken cancelled into a special is not counted and not limited once the row is full: three whiff cancels
       as above, then 't+2:down,(t+1)+3:right,(t+2)+2:b1' at t=4760 and the Shouryuuken '4776+2:right,
       4778+3:down,4779+3:right,4780+2:b1' (not overlapping its first steps: right then down then right), then
       'dash' every second frame from 4787 (-Frames 5000): f=4780 no-row kind=0 row=3 (the double tap of forward
       asked for a dash, refused); the Shouryuuken comes out; f=4788 no-touch kind=0 sp=1 contact=0 row=3 (the
       Shouryuuken whiffs, so the dash is no-touch; the row is still 3: the cancel into it did not count)
  Hadouken chain (a Hadouken cancelled into a Hadouken, at most three chained in a combo or in a guard string;
  src/s_pl27.c hadou_ck; run once each with -Gauge, Ken in the corner). Positioning '4500+340:right,
  4500+320:p2:right' (P2 is pushed into the corner), then a Hadouken every period frames from t = 4860,
  't+2:down,(t+1)+3:right,(t+2)+2:b1' (written out as 4860+2:down,4861+3:right,4862+2:b1, then t + period, ...);
  the loop repeats the keys, so more than three Hadoukens ask for the fourth cancel.
  a) hit loop, period 14, eight Hadoukens (-Frames 5300): the first (4860) is from neutral and has no line;
       f=4877 chain kind=1 hits=1 hchain=1
       f=4891 chain kind=1 hits=2 hchain=2
       f=4905 no-chain kind=1 hits=3 hchain=2 (the fourth Hadouken is refused; the combo goes on, so the next
                   cancel, f=4919, is refused again with the same counts)
       f=4947 chain kind=1 hits=1 hchain=1 (the next combo counts afresh)
  b) blocked, the same with P2 guarding ('4600+500:p2:down,4600+500:p2:right'), period 16, six Hadoukens: at 14
       only the first cancel chains and at 18 or 20 the guard stun mostly ends between the Hadoukens (a new string)
       f=4879 chain kind=2 em_guard=1 hchain_g=1
       f=4895 chain kind=2 em_guard=2 hchain_g=2
       f=4911 no-chain kind=2 em_guard=3 hchain_g=2
       f=4927 chain kind=0 em_guard=0 hchain_g=0 (the guard stun ended: the Hadouken is not counted)
  Frame order: the game runs the commands (pl27_com_ck, where the dash is asked for) before the move's routine in
  the same tick, and skips the routine on a hit stop tick (the hit stop is counted down after it). The routine
  takes the HP's second-hit mark (56 on the ground, 57 in the air) after the check, so the check looks one
  animation frame ahead (sp_mark_next): the tick before the one whose routine takes the mark is the window's last.
  The hit that takes the mark touches in the same tick, so no tick is left between the mark and its touch.
#>
param(
    [Parameter(Mandatory = $true)][string]$Press,
    [int]$Frames = 5200,
    [switch]$Gauge,
    [string]$Disc = '',
    [string]$Shots = ''
)

$ErrorActionPreference = 'Stop'
$log = Join-Path ([System.IO.Path]::GetTempPath()) ('ken_dash_' + [System.Guid]::NewGuid().ToString('N') + '.log')
$prevDisc = $env:MVC2_DC_DISC
$env:MVC2_KEN_DASH_TRACE = '1'
if ($Gauge) { $env:MVC2_KEN_DASH_GAUGE = '1' } else { Remove-Item Env:\MVC2_KEN_DASH_GAUGE -ErrorAction SilentlyContinue }
if ($Disc -ne '') { $env:MVC2_DC_DISC = (Resolve-Path $Disc).Path }
$lines = @()
try {
    # hop_trace.ps1 prints its jump rows, or says there were none: neither matters here
    & (Join-Path $PSScriptRoot 'hop_trace.ps1') -Menu -Point 27 -Press $Press -Frames $Frames -Shots $Shots -LogOut $log | Out-Null
    if (-not (Test-Path $log)) { Write-Error 'the run left no mvc2.log'; exit 1 }
    $lines = @(Select-String -Path $log -Pattern 'KENDASH .*$' | ForEach-Object { $_.Matches[0].Value })
} finally {
    Remove-Item Env:\MVC2_KEN_DASH_TRACE, Env:\MVC2_KEN_DASH_GAUGE -ErrorAction SilentlyContinue
    if ($null -eq $prevDisc) { Remove-Item Env:\MVC2_DC_DISC -ErrorAction SilentlyContinue } else { $env:MVC2_DC_DISC = $prevDisc }
    Remove-Item $log -Force -ErrorAction SilentlyContinue
}

if (-not $lines.Count) { Write-Output 'no KENDASH lines (is the build installed, did the run reach a fight, did Ken cancel anything?)'; exit 2 }
$lines
