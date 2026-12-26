# War Machine (2e)

[9 items kept (2 glitches, 0 unblockables, 5 infinites, 2 quirks), 9 dropped as ordinary move properties or unsupported claims. Sources: see ../sources.md]

Dropped: crouching laser (c.HP) hit count "wonky" (the beam is a chain of parts, `shl2e_00_part_move`, that hit by timing; no code fault seen); Proton Cannon sending the opponent behind him, thin hitbox, 39 mashed hits, 120-hit delayed hyper (properties of a multi-hit hyper); air Down + Roundhouse bounce (the dive: `jump_kick`, `src/s_pl2e.c:553-565`, sets his speed to 0 and starts the dive animation); Storm's Typhoon assist overriding Proton Cannon missiles (a property of the Typhoon); "cannot chaos-graze" and the small downed presence box (hitbox notes, no bug); Ruby Heart barrel and Rogue Power Drain behaviours (those pages); flight length 383 frames, War Destroyer tracking, 3-frame OTG window (properties; flight timer is `lw->fly_timer = 480`, `s_pl2e.c:1830`); the Team Attack note (belongs to Marvel vs. Capcom: Infinite, not MvC2).

War Machine's flight, jump attacks and his Iron Man-style loop are the same code as Iron Man's (`src/s_pl2e.c` and `src/s_pl33.c` match line for line in `fly_init`, `jump_atck_ck`, `jump_punch`, `jump_kick`). Read this page with `33-iron-man.md`.

## Glitches

### 2e-G1 Foot flames glitched to two (flight display)
- What happens: War Machine's foot flames during flight can be made to show two.
- How: not stated.
- Sources: Joo `07_System` item 86 "AJ. War Machine, Iron Man, Thanos" (line 221).
- Versions in the sources: not stated.
- Cause: the flame is effect `pls2e_00` type 3 (`pls2e_00_fly`, `src/pls2e_00.c:344`), a work that follows him and hides itself when `fly_flag` is 0 (`pls2e_00_fly_move`, `pls2e_00.c:315`). It is created by `pls2e_00_set( pl_w, 3, 0 )` at the end of the take-off animation (`fly_move`, `src/s_pl2e.c:1849`) with no check for a flame he already has: `pls2e_00_set` (`pls2e_00.c:39`) only takes a free work. If the old flame is still alive when he starts flight again (fly, cancel and fly again in the frames the old flame needs to hide, or a stray `fly_flag` after a tag, see code-onyx.md "Sentinel blue flame glitch": `change_hyper` does not clear `fly_flag`), two flames run. Confidence: low.
- In our build: probably yes (same code in both builds); cosmetic.
- The mod today: nothing. Counter-tag and active tag clear `fly_flag` of the incoming fighter (code-onyx.md), a DHC does not.
- Fix idea: in `pls2e_00_set` for types 3 and 7, end any flame work of the same master first, or keep a pointer in `PL2E_LOCAL_W` and skip creating a second one.
- Recommendation: **keep**: a drawing oddity with no effect on play.

### 2e-G2 Block during air dash (Morrigan-type glitch that also applies to War Machine)
- What happens: System_1's list of named glitches names "flyaway / block during airdash glitch (also applies to similar glitches with IM and WM)". A fighter in an air dash could block.
- How: air dash and hold back.
- Sources: SRK thread (System_1, post #3, 2005-11-11, the list of named glitches; no description).
- Versions in the sources: not stated.
- Cause: in this tree `pl_guard_ok` returns 0 while `act_st == N_AIR_DASH` (`src/pl_act.c:1025`); the guard only comes back once the dash ends (`pl_act.c:151`, `old_act_st == N_AIR_DASH` asks for a guard). The mod lists it as a rule ("No guard during an air dash", system.md, Guard). Confidence: high that the guard is refused now; not shown that the original allowed it.
- In our build: no.
- The mod today: the rule above.
- Fix idea: none.
- Recommendation: **covered**: `pl_guard_ok` refuses a guard in an air dash (`src/pl_act.c:1025`).

## Unblockables and guard breaks

None documented. (srk-2 thread: System_1 asks whether his laser, which hits twice, gives "the unblockable trick like Sentinel" (c.HP); nobody answers. The c.HP beam has an attack part with `HIT_SHOT` and parts with `HIT_TOUCH` (`shl2e_00_part_init`, `shl2e_00.c:196-197`); the Sentinel c.HP unblockable is open in code-jasper.md and has no shown cause, so it is not claimed here.)

## Infinites and loops

### 2e-I1 Corner OTG infinite (FAQ Infinite 1 / IrishRagan *1)
- Loop: FAQ: `HK, /\, sj.LK, sj.MK, sj.HP, sj.HK(OTG)(\/, re-jump straight up, j.LK, j.MK, j.Up+HP)`; afroshouji: `d.s.HK /\ sj.LP > sj.LK > sj.HP, sj.HK (otg) \/ /\ j.LK > j.MK > j.u + HP \/ ...`; repeating part: `j.LK, j.MK, j.Up+HP` after a re-jump.
- Conditions: afroshouji: opponent in the corner; the FAQ does not say.
- Sources: FAQ (Will Moose 2001) War Machine Infinite 1; GameFAQs 8167 afroshouji (lines 7534-7540, "*1 IrishRagan").
- What ends it in the original: nothing stated.
- Against PDS: normals only: j.LK, j.MK and j.Up+HP (`pl2e_at_jup_hp`, atck_no in `include/pl2e_def.h`) are separate counted moves, one use each per loop (`pl_pds_on_hit`, `src/pl_pds.c:362`, key `pl_type|kind 1|atck_no`). Three free uses: from the 4th loop each loses its strongest property (the air recovery refusal and then the hit stun, 3/4, 1/2, 1/4); the 7th loop frees the opponent (step 5: tech at once); damage is 80% of the loop before. The 22nd use deals 1%. The OTG hit counts too.
- Recommendation: **covered**: PDS ends it around the 7th repeat; the opener (OTG) is a normal.

### 2e-I2 Midair re-jump infinite (IrishRagan *2, "Iron Man-style")
- Loop: afroshouji: `j.Short > j.u + Roundhouse \/ /\ j.Jab > j.Strong > j.Forward > j.u + Fierce \/ ...`; Iron Man's `[ [jump] j.lp, j.mp, [pause] j.lk, [pause] j.uf+hp ] xINF`; the corner variant `[jump] j.lk, [pause] j.mk, [pause] j.uf+hp`; repeating part: `j.LP, j.MP, j.LK, j.u+HP`, land, rejump.
- Conditions: "can be done anywhere" (afroshouji); starters named under Iron Man (Cyclops or Psylocke anti-air assist, `c.lk, c.hk` and air dash, `j.uf+hp` guard break); the wiki says he is a little slower than Iron Man, GameFAQs 22878 and 23122 say faster.
- Sources: GameFAQs 8167 (lines 7542-7547, 7644-7656), 12007 Joseph Christopher (996-999, Iron Man 504-529), 57829 b0x0rzkirb0, 22636 and 22878/23122 Heat Clarense; wiki War Machine page; SRK thread (GeekBoy, #1 2003-03-18, Naslectronical #6: the Iron Man set-ups work with War Machine, except the corner `c.lk, c.mp, c.hk, Unibeam, jump forward`).
- What ends it in the original: `j.u + Fierce` "causes enough stun to allow War Machine to land and rejump" (afroshouji); around 50+ hits the game "undizzies" the opponent (Joseph Christopher).
- Against PDS: four different normals, one use each per loop, as 2e-I1. The same count: free to the 3rd loop, hit stun cut from the 4th, opponent freed at the 7th loop (use 7), 1% on the 22nd. Reverse beat does not matter: a jump starts a new string. The stun (dizzy) limit ends a long loop earlier on its own.
- Recommendation: **covered**: PDS ends it by about the 7th loop (about 28 hits).

### 2e-I3 Trapped-in-corner ground loop (FAQ Infinite 2)
- Loop: `You trapped in corner(LP, Down+MP, LP)`; repeating part: `LP, Down+MP, LP`.
- Conditions: the opponent trapped in the corner.
- Sources: FAQ (Will Moose 2001), War Machine Infinite 2.
- What ends it in the original: nothing stated.
- Against PDS: LP is used twice a loop (a counted use each time, key per atck_no), Down+MP once. LP loses its strongest property from its 4th use (second loop) and frees the opponent at its 7th use (fourth loop). Reverse beat: the second LP in one string is not allowed (each normal once a string), so the loop only repeats after a walk or a dash, which starts a new string.
- Recommendation: **covered**: PDS ends it in about four loops.

### 2e-I4 Air-dash SJ loop on Sentinel (Warmachine07)
- Loop: Joo `01_Combo` sheet 004: `Ｊ↑大Ｋ＞(ＳＪ＞小Ｋ中Ｋ＞３Ｄ＞小Ｋ中Ｋ↑大Ｐ)＊Ｎ` (`J-up HK > (SJ, LK MK, down-dash, LK MK, air up-HP) xN`); repeating part: `(SJ, LK MK, down-dash, LK MK, air up-HP) xN`.
- Conditions: Sentinel; Joo's nearby comment says chains after the limiter release could be added.
- Sources: Joo `01_Combo` sheet 004 (lines 348, 392).
- What ends it in the original: `xN`, no limit stated.
- Against PDS: LK and MK are used twice a loop, up-HP once. LK reaches its 7th use in the fourth loop; the opponent is freed there. Air dash steps are not hits.
- Recommendation: **covered**: PDS.

### 2e-I5 Team pointer: Iron Man-B / War Machine-B / Doom-B
- Loop: no notation; the team "creatively sets up the Iron Man infinite" (wiki).
- Conditions: team set-up; see 33-iron-man.md.
- Sources: SuperCombo wiki War Machine page (lines 421, 442).
- What ends it in the original: see Iron Man.
- Against PDS: as 2e-I2; the assists (Iron Man β Repulsor Blast, Doom) each count as a use of their own move.
- Recommendation: **covered**: PDS (see 33-iron-man.md, 33-I1).

## Quirks

### 2e-Q1 Unfly mode
- What happens: after being hit in the air by a move that does not knock him down, he keeps full air actions: normals, specials and (originally) guards after flight cancels, through landings and super jumps. It ends on a normal jump or after the 15 counts.
- How: be hit in the air (a launcher without follow-up, an anti-air assist, an air light) without landing on the back; then fly and cancel flight.
- Sources: SRK thread "Fly/unfly (not char specific)" (#2 Green, #4 fjf314); SRK thread listing War Machine: Unfly mode (srk-4, line 192); SRK thread (#8 FlamingJackass, #15 System_1, #26 TGC); code-jasper.md "Unfly (Sentinel 'unfly mode')".
- Versions in the sources: not stated.
- Cause: the unfly flag was `jump_atk_cnt` (0xFF after an air recovery, `act_air_recover`, `src/pl_act.c`); `fly_init` (`src/s_pl2e.c`) sets `fly_flag`, `sjump_flag`, `jump_com_cnt`, `jump_dash_cnt` but not `jump_atk_cnt`, and `fly_end` does not either, so the 0xFF survived flights and landings. His own gate `jump_atck_ck` (`src/s_pl2e.c`) reads one nibble per button. The j.2HK dive clears the kick nibble (`jump_kick`, `src/s_pl2e.c`). Confidence: high (same as code-jasper.md for Sentinel; War Machine's code is the same shape).
- In our build: fixed (F11). Before: yes for the attack half, shown in round 2: War Machine jumps, P2 Ryu's Shoryuken hits him out of the air, he air recovers, throws a jump kick, flies (214+KK), cancels the flight and throws a second jump kick in the same air time, which the control without the hit does not get (jump_atk_cnt -1). The air guard half is gone (`jump_guard_ck` returns 1, `src/pl_act.c`).
- The mod today: the store is gone, an air recovery or the recovery out of a hold gives one punch and one kick (`act_air_recover`, `src/pl_act.c`; `caught_blow_fix_fly`, `caught_slam_hard_fly`, `caught_shock_fly`, `src/pl_main.c`); unfly is a move, 22+KK (`src/pl_unfly.c`; [system.md](../../balance/system.md), Unfly). The guard half went earlier (`jump_guard_ck`, `src/pl_act.c`).
- Fix idea: done (F11).
- Recommendation: **fix** (the user, 2026-12-16): the unfly glitch is removed from every flier, and unfly becomes a move of its own: 22+KK enters it and it spends meter to stay on (F11, [SYS-Q2](../system.md)). The user, 2026-12-22: 22+KK takes off, in half the frames of the normal flight.

### 2e-Q2 Flight cancels ending "unfly" air action: `fly` + `j.2HK` dive
- What happens: the heavy-kick dive (`j.2HK`, high enough: `pos.y > ground_y + 64`) ends flight and the kick nibble at once, so War Machine falls fast and loses his air kicks until he lands.
- How: down + HK in flight or a super jump, 64 or more dots above the ground.
- Sources: Joo and guides list "air Down + Roundhouse bounces halfway across the screen" (Sailor Bacon, GameFAQs 7435); no one calls it a bug.
- Versions in the sources: not stated.
- Cause: `jump_kick` case 2 (`src/s_pl2e.c:553-565`) sets `fly_flag = 0`, `jump_atk_cnt &= JATK_P_MASK`, `sjump_flag = 0`, speed 0. Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: a designed move; its effect on the unfly counters is the ordinary rule above.

## Port-only
None documented. (SRK XBLA thread: online, Morrigan Soul Eraser catches an outgoing Iron Man and the incoming Cable if fired before the super flash; that is the ports' and is on Iron Man's page.)
