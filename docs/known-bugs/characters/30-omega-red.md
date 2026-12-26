# Omega Red (30)

[11 items kept (4 glitches, 0 unblockables, 6 infinites, 1 quirk), 10 dropped as ordinary move properties or unsupported claims. Sources: see ../sources.md]

Dropped: the Double Coil Throw's damage by the directions used (slam on the left then throw right 26 points with the coil hit, slam left twice 30; GameFAQs 7778, a table of damage by throw, not a fault); Carbonadium Coil properties (coil distance; red-life drain; mashable coils; no grab on a clash; corpse blown straight up); Storm's Typhoon overriding Omega Destroyer; `c.HP`, `HP` OTG, `c.HK` burrowing coils, Omega Strike and Omega Destroyer notes, Carbonadium Crusher naming (move properties and wiki naming); crouching Omega Red missed by assists, the P and K throw stun, `J.HP` not limiting (properties); Hulk's Gamma Crush hit count with the Omega Red assist (Hulk's page); Rogue Power Drain behaviours (Rogue's page); the victory D+HK repeat (win pose); the "air dash cancel with back" and the "pseudo air dash" claims (movement features: the air Omega Destroyer takes a gauge level and counts one air special, `jdestroyer_ck`, `s_pl30.c:249-262`).

## Glitches

### 30-G1 Upside Down glitch (coil assist after Venom Web)
- What happens: call Omega Red's alpha assist (Carbonadium Coil) and use Venom's Web (`QCF+PP`) from full screen: the coil throws the webbed fighter loose in the air; if player 2 holds up and does any move, he stays upside down until the standing frame or flight. A 2026 article on a Justin Wong video also says the coil assist makes Cable do his hyper upside down.
- How: Venom and Omega Red alpha; call the coil, then Web (QCF+PP) about 4 frames later. In round 3 P2 pressed nothing: the flip lasted from the Web's release until he landed (about 40 frames), and neither the coil alone nor the Web alone left him upside down.
- Sources: FAQ (Will Moose 2001), "Upside Down Glitch" (credited to MikeZ); SRK thread (#1 System_1, 2004-11-30, Dreamcast); SRK thread (Dreamcast, Venom + Anakaris, 2009); Joo pattern 1097; EventHubs 2026 summary.
- Versions in the sources: Dreamcast (System_1).
- Cause: this is on Venom's page (`0e-venom.md`); the code research is code-garnet.md "Upside Down glitch". Short form: the coil's chase and throw phase writes the caught fighter's position and `rot[2]` through `shl30_01_catch_pos` every frame (`src/shl30_01.c` calling `catch_pos_set`, `src/pl_dm.c`) and had no check that the fighter is still `PL_CAUGHT` by the coil (the check existed only in `shl30_01_head_hold`, `src/shl30_01.c`); Venom's stale web effect releases the fighter while the coil still writes. `rot[2]` was cleared only by `pl_act_set`, `pl_damage` and the caught-init functions, not by `pl_jump_ret2`. Confidence: high (seen in a run: the Web lets go while the coil's chase still writes the rotation).
- In our build: fixed (F10); shown in round 3: Ryu is released in the air with his rotation still at 180 degrees and flies across the screen flipped until he lands. No `BUILD_DATE` block on this path.
- The mod today: see [0e-G6](0e-venom.md).
- Fix idea (done): from code-garnet.md: in the coil's chase and throw code stop calling `shl30_01_catch_pos` on a fighter that is not `PL_CAUGHT` by this coil, and clear `rot[2]` and `rot_ofs_y` in `pl_jump_ret2`.
- Recommendation: **fix**: a fighter left upside down is a visible bug and the fix is two lines (see 0e-venom.md).

### 30-G2 Air hyper and `236K` freeze when the coil does not hit
- What happens: Joo reports (1) the air hyper combo freezes if the last coil does not hit, "there is no branch for the coil not connecting"; (2) `236K` freezes with the Servbot corpse bug and the coil vanishes "so it ends by coil length or by lever input".
- How: the air Omega Destroyer (`QCB+PP` in the air) with the last coil whiffing; `236K` with the Servbot corpse bug.
- Sources: Joo item 69 "AA. Omega Red" (line 183, summary line 507).
- Versions in the sources: not stated.
- Cause: not found, with one shape to test. In the air hyper (`sp_jdestroyer`, `src/s_pl30.c:1728`) the states `jdestroyer_wait` (routine_2 = 2, `s_pl30.c:1767`) and `jdestroyer_hit_move` (6, `:1818`) have no way out of their own: they only call `pl_char_move` and hold `delay_timer = 2` and `hyper_bg_tm = 5` every frame. Only the coil (`shl30_01`) moves the master on, by writing `pl_w->routine_2` (`shl30_01.c:472, 615, 718, 738, 775, 780`). If the coil head ends without writing it, he stays in that state with the flash background and the delay held. The head ends through `shl30_01_end` (`shl30_01.c:1521`) when the master's `routine_1` or sp_type changes, which does not write `routine_2` either. Round 5: after a dash that does not hit, `jdestroyer_dash_end` ends in `pl_jump_ret` (`src/s_pl30.c:1937-1946`), so he is in the normal jump when the coil writes `routine_2` and his landing ends the move; the stall was shown only with `act_st` 29 forced. Confidence: low.
- In our build: the freeze exists once the wait is entered with no coil left to write `routine_2` (round 5, `set:212:p1.routine_2:2:0` and `set:212:p1.act_st:29:0` every tick from tick 212, the tick the air Omega Destroyer's coil has been thrown): `delay_timer` 2 and `hyper_bg_tm` 5 are held, he stays in his landing crouch to the end of the pass (tick 599) and his own presses never come out. No natural route in 6 attempts (rounds 2 to 5): every variant of the air Omega Destroyer ends by itself (missing P2 at tick 226 at both walls and with P2 held 250 up, `routine_2` 10, 11, 13, then 1 and 2; catching him it holds 253 ticks and lets him go at tick 342): after the dash `jdestroyer_dash_end` ends in `pl_jump_ret` (`src/s_pl30.c:1937-1946`), so he is in the normal jump (`act_st` 3 and 4) when the coil writes `routine_2`, and his landing ends the move; the CPU as P2 never stalled it, and as a DHC partner the air hyper is not read. A hit on Omega Red in `jdestroyer_wait` (coil head thrown, reached in round 4) does not freeze: he is struck (`routine_1` 3, `hit_stop` 9) or knocked out (`vit1:3,noheal`) with `delay_flag` 0 and the move ends by itself; the hit-move state sets `hit_ng_timer` every tick, so it cannot be struck. The variant with the Servbot corpse bug has no recipe.
- The mod today: nothing.
- Fix idea: give `jdestroyer_wait` and `jdestroyer_hit_move` a timer (about the coil's longest life) that ends the move as a miss (`routine_2 = 3`); or have `shl30_01_end` set `routine_2 = 3` when `routine_2` is 2.
- Recommendation: **decide**: a freeze would be a real bug, but one author, no reproduction; needs a test run (air Omega Destroyer with the last coil whiffing, and with a Servbot corpse for `236K`).

### 30-G3 DHC out of the Carbonadium Smasher hold: Omega Red vanishes, the opponent spins up
- What happens: DHC to Zangief after the coil grab and before the throw: "OR disappears, and your opponent is sent spinning straight up, while the frame animation for Geif finishes", then the opponent lands at the DHC'd fighter's feet and can be OTG'd. The Pile Driver hyper "uses a super bar, and the DHC itself does not connect".
- How: coil grab, DHC to Zangief while the coil holds (c.lk, c.mp, sj, lp, mk pause, Pile Driver).
- Sources: SRK thread 99167 "Exploiting the Bottom: The Carbonadium smasher!" (#12 Shoestring057, 2010-07-16).
- Versions in the sources: not stated (2010, console era).
- Cause: when the master leaves (`act_st` becomes `N_CHANGE`), the coil head ends at once: `shl30_01_head_move` calls `shl30_01_end` for `act_st != N_SPECIAL && != N_SUPER` (`src/shl30_01.c:497-502`), which frees the coil and the hold effect (`cw->routine_0 = 2`, `shl30_01.c:1521-1533`) but does not release the caught fighter (`catch_w`, `routine_1 == PL_CAUGHT`); his release is left to whatever drives a caught fighter with no catcher. Nothing in the code shows where he ends. The throw's own hit (`pl30_at_coil_throw`, `include/pl30_def.h:30`) never lands, which matches "the DHC itself does not connect". Confidence: medium for the cut-off, low for the spin.
- In our build: yes (same code), shown in round 1: Omega Red's Omega Destroyer holds the dummy in the coils and Ryu is DHC'd in (236+PP) after the flash; Omega Red disappears at once and the dummy is flung up and away into Ryu's hyper (11 hits). Whether it is the exact spin the source describes (straight up, landing at the DHC'd fighter's feet) was not measured, and Zangief's Pile Driver was not tried. The mod's counter-tag and Hyper Grav rules do not cover a DHC out of a hold.
- The mod today: nothing: system.md only forbids a counter-tag while the fighter is held; a DHC by the holder is not covered.
- Fix idea: in `shl30_01_end`, release the held fighter explicitly (as the throw does: `catch_type`, `routine_1`), or refuse the DHC while `catch_flag` is set. The second is a system-wide rule for every hold.
- Recommendation: **decide**: it is a known combo, the holder loses the damage of the throw, and it is the same situation as any hold being DHC'd; the user chooses between refusing the DHC out of every hold and releasing the victim cleanly.

### 30-G4 Alpha assist: screen lock release and reversed facing or blow direction
- What happens: Joo uses the alpha assist (`オメガα`) to release view and screen locks (patterns 1056-1062, including fixing both players) and notes reversed facing and reversed hit stun (patterns 1076-1077, "projectiles knock back toward the way the target faces; mainly for team combos, or the turn-around bug?").
- How: team and assist set-ups with the alpha assist.
- Sources: Joo `01_Combo` sheet 011 (patterns 1056-1062, 1076, 1077, line 429).
- Versions in the sources: not stated.
- Cause: the screen-lock release is found. The coil assist holds the caught fighter with `scr_excep_set( pl_w, 13, 5 )` (`src/shl30_01.c:741`), and when its wind-back ends `shl30_01_head_wind_set` calls `scr_excep_clr()` (`shl30_01.c:637`), which clears the lock whoever holds it: Shuma's Chaos Dimension grab, 100 frames into the hold, lost its camera lock (`g.scr_excep` 5/5 to 0/0), and Shuma wrote it back later. The facing writes come from `catch_pos_set` (`src/pl_dm.c:40-70`), which also writes `disp_dir`. Confidence: high for the lock release (seen in a run); low for the facing.
- In our build: the lock release yes, shown in round 3: the Alpha assist called just before Shuma's grab releases the grab's screen lock at the same frame whenever the grab starts, and without the assist it is never released. The reversed facing and blow direction were not reproduced: P2's facing flips for a few frames at the coil's throw and back at the landing.
- The mod today: nothing.
- Fix idea: none until a test shows it.
- Recommendation: **decide**: setup tricks from one author with no recipe; low value.

## Unblockables and guard breaks

None documented. (srk-1: a poster claims the repeated coil drain and throw "cannot be blocked"; that is the loop 30-I3, not an unblockable.)

## Infinites and loops

### 30-I1 Air-combo infinite (FAQ Infinite 1)
- Loop: `LP, MP(/\, sj.LP, sj.LK, sj.MP, sj.Forward+HP, \/ Down/Forward+HP)`; repeating part: `/\, sj.LP, sj.LK, sj.MP, sj.Forward+HP, \/ Down/Forward+HP`.
- Conditions: `LP, MP` into a super jump loop; no opponent limit stated.
- Sources: FAQ (Will Moose 2001), Omega Red Infinite 1.
- What ends it in the original: nothing stated.
- Against PDS: normals: sj.LP, sj.LK, sj.MP, sj.f+HP and the down-forward HP are five counted moves, one use each per loop (`pl_pds_on_hit`, `src/pl_pds.c:362`, key per `atck_no`). The 4th loop loses the strongest property (air recovery refusal, then hit stun in three steps); the 7th frees the opponent; the 22nd use deals 1%.
- Recommendation: **covered**: PDS.

### 30-I2 Corner j.HK / LP re-jump infinite (FAQ Infinite 2; BshidoHEAT thread 776)
- Loop: FAQ: `j.HK, LP(\/, re-jump towards corner, j.LP, j.MP, j.HP)`; SRK: corner, `j.hk xx coil`, throw them into the corner, jump, `j.lp, j.mp, j.fp` and repeat; repeating part: `re-jump, j.LP, j.MP, j.HP`.
- Conditions: corner; a normal-jump-height opponent (Psylocke or Magneto capture set-ups, or the coil throw).
- Sources: FAQ (Will Moose 2001), Omega Red Infinite 2; SRK thread 776 "Omega Red Infinite" (#2 BshidoHEAT, 2003-02-20, "looks simple, but hard to time").
- What ends it in the original: nothing stated.
- Against PDS: j.LP, j.MP, j.HP once each per loop: freed at the 7th loop. The coil throw that sets it up is a hold and is not counted (see 30-I3).
- Recommendation: **covered**: PDS.

### 30-I3 Coil drain and throw loop (vertical coil, upward throw, repeat)
- Loop: bahmat: `launch, A, C, A, C, cancel with WP Carbonadium Coil, drain a little with Life Drain, Coil Slam in the u+P direction, catch with Vertical Carbonadium Coil, drain then throw up again, repeat`; Magnetro: `lp mp lp mp QCF PP`, one coil drain, throw straight up, `coil drain straight up (tap PP)`, re-throw, "no one can block it" (tested on the CPU, ALL BLOCK); repeating part: Vertical Carbonadium Coil (`qcf+PP`), Life Drain (`P` rapidly), Coil Slam (`u+P`).
- Conditions: after a launch; with a CPU the maximum is 2 to 4 times ("I've heard of some who have done five or six"); humans mash out of the coil (life 46, meter 14 per Joo).
- Sources: GameFAQs 14001 bahmat (lines 1081-1089, 1105-1107, "a trick a friend taught me"); SRK thread 776 (#3, #6 Magnetro, 2003-02-23 and 26); SRK thread 99167 (#1 Cee_Dizzy, 2010-05-02: air dash into the upward coil, the coil hits, the opponent is thrown up, the air dash is reset, "you can keep doing this forever"); SRK thread (System_1, 2002-10-23: Orange Omega Red / Doom trap with fury coils, horizontal Omega Strike and air dash, repeat).
- What ends it in the original: the opponent mashing out of the coil; the CPU not mashing; the air dash and coil costing nothing.
- Against PDS: not limited. The coil's catch and throw are a hold: `catch_hit_set` (`src/pl_dmg.c:2277`) sets the damage without `pl_pds_on_hit` (which `pl_damage` calls, `pl_dmg.c:281`), so the throw's damage is not scaled by PDS; and the strip steps work only on reactions 0, 1, 2 and 21 and bounces ("a hold ... keeps what it does", `pds_strip_set`, `src/pl_bounce.c:981-1008`). The coil head's own hit may count one use per coil, but its reaction is a hold, which a strip does not touch. Air coil resets his air dash (`jcoil_init`, `s_pl30.c:1391`), so the air-dash and upward-coil version has no cost. What would still stop it: the opponent's mash, the vital falling, dizzy. Round 3 ran the loop: five catches in a row (about 110 frames and 16 vitality of P2 per cycle), the combo counter back at 0 between catches, so PDS has nothing to count; a P2 that mashes breaks out of the first hold and the later coils do not catch him again.
- Recommendation: **decide**: the one loop here that PDS does not end; needs a test run (human-like mash against the vertical coil loop, then count the uses before the opponent is out) and the user's choice: let holds count toward PDS (damage falling and a forced free at use 22) or leave the loop to the mash.

### 30-I4 Theoretical infinite on big characters
- Loop: not given ("works well on the really big guys").
- Conditions: big characters. Round 5 recorded the nearest loop, 30-I3's coil loop (the source gives none): an LP coil, the hold fed with the lever up and HP on the same tick, the throw, then 236+HP on the downed body each time, caught Hulk 13 times in 1,509 ticks (110 apart, vitality 200 down to 35 with `noheal`, no tick where he acts between the cycles); the loop stops only because the script does, and the control without the taps catches him once. Sentinel was caught 5 times (200 to 140) and Juggernaut twice with no damage; the FAQ's air loop (Infinite 1) as a script did not link (combo count 1).
- Sources: GameFAQs 7532 Evil Matt-MUN (lines 660-663).
- What ends it in the original: not stated; "theoretical".
- Against PDS: unknown moves; if normals and specials, covered as 30-I1.
- Recommendation: **decide**: nothing to check until the loop is known; drop it unless someone shows it.

### 30-I5 `3+HK` super jump cancel loop on Cable (`Omega Red01`)
- Loop: Joo `01_Combo` sheet 004 (line 349): `(３大Ｋ＞ＳＪＧＣ)＊Ｎ` (`(3 + HK, SJGC) xN`).
- Conditions: Cable; pattern 187.
- Sources: Joo `01_Combo` sheet 004.
- What ends it in the original: `xN`, none stated.
- Against PDS: `3+HK` once per loop (the super jump is not a hit): free to 3 loops, freed at the 7th. In the mod `3HK` is a command normal and cancels only as `cancel_rules[]` and the chain allow.
- Recommendation: **covered**: PDS.

### 30-I6 "Orange Omega Red / Doom" corner trap
- Loop: `Jump in with OR using fury coils (FP), lk+Doom, qcf+lk (horizontal Omega Strike), cancel with d+lk, ... air dash xx fury coils (FP), then repeat`.
- Conditions: Doom assist; a trap of repeated coil starts.
- Sources: SRK thread (System_1, 2002-10-23).
- What ends it in the original: not stated; he calls it a trap.
- Against PDS: the coil is the repeating move, as 30-I3; the Omega Strike, jump-in and d+lk are normals and specials that PDS counts. Round 3 ran three loops of the string against a defender who holds back: he was in guard or hit stun for all but 8 of 574 frames (the Doom assist hits three times); the same string without Doom left him free for 356 of them.
- Recommendation: **decide**: same as 30-I3.

## Quirks

### 30-Q1 Air coil and Omega Strike give back his air dash and air actions
- What happens: starting an air coil resets the air dash (`jump_dash_cnt = 0`), and Omega Strike resets the air dash, the air special count (`jump_com_cnt`) and `sjump_flag`, so he keeps acting in the air after each one. Posters build "forever" loops on the coil (30-I3).
- How: air coil (kick); Omega Strike in the air.
- Sources: Joo (lines 66, 493); wiki Omega Red page (line 68); SRK thread 99167 (#1, #5).
- Versions in the sources: not stated.
- Cause: `jcoil_init` (`src/s_pl30.c:1386-1392`, `jump_com_cnt ++` and `jump_dash_cnt = 0`) and `strike_init` (`s_pl30.c:1591-1604`, `sjump_flag = 0`, `jump_com_cnt = 0`, `jump_dash_cnt = 0`). Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: it is his air-mobility tool; the loop that abuses it is 30-I3.

## Port-only
None documented.
