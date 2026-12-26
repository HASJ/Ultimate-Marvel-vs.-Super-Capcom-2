# Storm (2a)

[8 items kept, 13 dropped as ordinary move properties, doubted or netplay reports (horizontal Typhoon passing through projectiles, Gamma Variable Combination retreat, tri-jump cross-up "always hits", Lightning Attack crossup 50/50, backdash as an opener, corner OTG combo "unrollable", Victory HP repeat, Joo's 50-hit dizzy combo, Iceman's list naming her, a reader's "assist attacks always go to the target", the white palette after a rollback, the Doom-invisible-then-Storm report (Doom's page), Lightning Storm as a flying-screen exception). Sources: see ../sources.md]

Her code is `src/s_pl2a.c`; the shots are `src/shl2a_00.c` to `shl2a_04.c`. No `BUILD_DATE` block is in her files. There is no balance file for her: the mod changed none of her moves.

## Glitches

### 2a-G1 Snapback "endless bounce" on an assisting character (Storm and Magneto players)
- What happens: a snapback that hits several opponents at once can trap an assisting victim in an endless bounce. The wiki says Storm and Magneto players use it. No recipe is given.
- How: not stated; a snapback that hits the point and an assist, with the assist as the victim.
- Sources: web-community (Fandom wiki MvC2 page, wikitext); `system.md` digest "Snapback endless bounce". Related in `code-flint.md`: "What the A2 snapback leaves behind" and "Snapbacks kill frames".
- Versions in the sources: not stated.
- Cause: the double snap. The only snapback code that can hold an assist is the snap states (`dm_snap_move` to `dm_snap_change`, `src/pl_dm.c`), and the snapped fighter's `vital_red_wait` and `team_no` swap (`dm_snap_change`, `src/pl_dm.c`; `change_snap`, `src/pl_team.c`). The assist is held by none of them: it takes an ordinary launch without air recovery and stays on the field while its point is away (F30's runs: 104 ticks from the hit to its exit). Confidence: high for the double snap; the endless bounce by name was not reproduced.
- In our build: yes as the double snap (F30's run with Storm).
- The mod today: the bounce rules do not apply to snapbacks ("Not on snapbacks, dizzies, holds", `docs/balance/system.md`, Bounces and knockdowns), and PDS keeps a snapback's own reaction. Since F30 the repeats of one move make the victim fall faster.
- Fix idea: none without a recipe.
- Recommendation: **keep** (the user, 2026-12-16): the snapback juggles and the double snap stay; the falling rule of F30 applies to them (SYS-I3).

## Unblockables and guard breaks

### 2a-U1 Guard breaks off a super jump or a jump normal (Mazroth's "jumping fierce, pause, roundhouse launcher", RyanC, RisunoMeijin, BeaTs, Mixah)
- What happens: the defender blocks in the air, then is hit before he can guard again. Examples: Mazroth, "Storm jumping fierce, pause, then roundhouse launcher"; RisunoMeijin, `SjxxAD/F, lp (pause) (float) lk,lk, LAx2xxLS`; BeaTs, corner `sj.hk, addf.lk lk LA LA LS` ("fool proof"; escapes: a throw, Iron Man or Cable with jab); Mixah `sj.lp xx LA xx LS`; RyanC's incoming-character one: `j.lp+psylocke` as a new fighter lands; the Shoryuken.com list's `(corner) SJ.Jab (peak), AD.Strong --> Lightning Attack --> Lightning Storm`.
- How: as written above; the opponent air blocks the first hit.
- Sources: GameFAQs 10987 Mazroth (gf-E, lines 1432-1441); GameFAQs 9003 ReCharredSigh (line 2819, Shoryuken.com's list as relayed, not tested); SRK threads 22621 and 49698 (`srk-1.md:85-89`); wiki (System.txt, Guard Breaks).
- Versions in the sources: not stated.
- Cause: found for the rule behind them. In the original the air guard could not start again after an air guard, a jump attack or an air special in the same normal jump (`pl_guard_ok` asked `jump_atck_ck` and `air_guard_cnt`). That is the "one action per normal jump" guard break. Now `jump_guard_ck` returns 1 always (`src/pl_act.c:1041-1045`). The incoming fighter's guard break is closed too: 8 frames of auto guard on landing (`pl_entry_land_ck`, `src/pl_main.c`). What is left is a frame gap between two hits of a string, which is frame data, not a rule. Confidence: high for the rule, not tested for each string.
- In our build: no for the rule-based guard breaks; a string with a real gap between hits still hits a defender who has not re-entered the guard.
- The mod today: `docs/balance/system.md`, Guard: no limit of one air guard per jump; a jump attack or air special no longer stops the air guard; 8 frames of auto guard for an incoming fighter.
- Fix idea: none needed.
- Recommendation: **covered**: the engine rule they stand on is gone. A test of `sj.hk, addf.lk lk LA LA` against a blocking dummy would show if any gap remains.

## Infinites and loops

### 2a-I1 Tri-jump down/forward, LK, roundhouse, land, repeat
- Loop: `Tri-jump down/forward, Light kick, roundhouse, land, Tri-jump down/forward, light kick, roundhouse, repeat over and over.` Repeating part: tri-jump, j.LK, j.HK (roundhouse), land.
- Conditions: a triangle jump is needed. Side, corner and victim are not stated.
- Sources: GameFAQs 23122 Heat Clarense (gf-H, lines 637-641; headed "Storms infinites").
- What ends it in the original: nothing is stated.
- Against PDS: j.LK and j.HK are counted per use on the victim (`pl_pds_on_hit`, `src/pl_pds.c:362`) and the count clears when the combo ends (`combo_reset`), which a loop that lands on a juggled opponent does not do. Each repeat deals 80% of the use before. From the 4th use of a move it loses the strongest property its hit still has, then the hit stun is cut to 3/4, 1/2 and 1/4, then ends, and the 22nd use deals 1% and frees the opponent. So about the 7th loop ends it. Reverse beat does not help the loop: each jump starts a new string.
- Recommendation: **covered**: PDS bounds it. Not run against Storm.

### 2a-I2 Tri-jump down/forward, roundhouse, repeat
- Loop: `Tri jump down/forward, roundhouse, repeat.` Repeating part: tri-jump, j.HK.
- Conditions: a triangle jump; nothing more stated.
- Sources: GameFAQs 23122 Heat Clarense (gf-H, line 643).
- What ends it in the original: nothing is stated.
- Against PDS: one move, j.HK, repeated: after 3 free uses it loses its properties at each use; 80% damage each repeat. It ends at about the 7th use, the 22nd at the worst.
- Recommendation: **covered**: PDS bounds it.

### 2a-I3 Normal jump LK, MK, fierce, roundhouse, land, repeat (on Sentinel only)
- Loop: `(On Sentinel only.) Normal jump, light kick, middle kick, fierce, roundhouse, land, repeat.` Repeating part: the whole string.
- Conditions: Sentinel as the victim, who is tall and falls slowly.
- Sources: GameFAQs 23122 Heat Clarense (gf-H, lines 645-646).
- What ends it in the original: the victim's size or character.
- Against PDS: four normals, each counted separately. Each is freed after its 3 free uses plus the property steps, so the loop dies about its 7th round; the 22nd use of any one is the limit. The air chain LK, MK, HP, HK in one jump is a reverse-beat string (each normal once).
- Recommendation: **covered**: PDS bounds it.

### 2a-I4 c.MK, dash back, repeat in the corner against a rolling Sentinel
- Loop: Sentinel rolls out of Storm's c.MK; she dashes back into the corner and repeats ("It made it seem like it could go on forever"). Ends if Sentinel is OTG'd.
- Conditions: corner, Sentinel who rolls.
- Sources: SRK thread 49698 (BlackHeartKing 2008-11-07; `srk-1.md:49`). Not confirmed.
- What ends it in the original: Sentinel standing, blocking or being OTG'd.
- Against PDS: not a combo (the opponent gets up each time), so PDS has nothing to count; the count clears when the combo ends.
- Recommendation: **keep**: an unconfirmed reset loop of ordinary pressure.

## Quirks

### 2a-Q1 Storm above the top of the screen: out of anti-air reach, and no Typhoon
- What happens: after a super jump, air dash up and an upward Lightning Attack, Storm can leave the top of the screen. Some anti-airs cannot reach her. While she is fully off screen she cannot throw a Typhoon.
- How: super jump, air dash up, use Lightning Attack upward, repeat.
- Sources: GameFAQs 10987 and 8306 (gf-E, "Storm: off top"; the runaway section); gf-H (Storm above the top cannot be hit).
- Versions in the sources: not stated.
- Cause: found for the two limits, not for what the camera shows. The Lightning Attack's own clamp is `pos.y > scr_work.stage_top` (`src/s_pl2a.c:1097`; `stage_top` is 900 + 98.4 + 240 = 1238.4, `src/scr.c:366`); her flight is held 96 dots lower (`src/pl_sub.c:1117`). A special in the air needs `pos.y < stage_top - 32` (`sp_ok_common_ck`, `src/pl_com.c:1791`), so within 32 dots of the top she cannot throw a Typhoon; that is the "cannot throw" half. Whether a part of that range is off the visible screen depends on the camera (`scr_move`), which I did not read. Confidence: medium.
- In our build: yes.
- The mod today: the same top rule is written in `docs/balance/system.md`, Assists ("not within 32 dots of the top of the stage" for calls during a special).
- Fix idea: none needed; lowering her clamp is a balance change.
- Recommendation: **keep**: a mobility tool that costs her her specials while she stays up there.

### 2a-Q2 Unfly mode (Storm is one of the flyers)
- What happens: after a hit that knocks her off her feet but not onto her back, she can use normals, specials, supers or a block after her flight ends, again and again, until the allowance runs out or she normal jumps.
- How: SRK thread 27 "MvC2: Unfly Mode Explanation" lists Storm among Sentinel, Iron Man, War Machine, Doom, Magneto, Dhalsim, Bison and Morrigan.
- Sources: SRK 27 (#8, #15, #26); `code-jasper.md` "Unfly".
- Versions in the sources: not stated.
- Cause: found. `act_air_recover` (`src/pl_act.c`) set `jump_atk_cnt = -1`, 15 of each, and flight starts and ends do not reset it. The air gate is `jump_atck_ck` (`src/pl_act.c`). Storm's flight is `fly_ck` and the `fly_flag` branch of `pl2a_main` (`src/s_pl2a.c`). Confidence: high for the flag, medium for the exits (Jasper's notes).
- In our build: fixed (F11). Before: yes for the attack half, shown in round 2: Storm jumps, P2 Ryu's Shoryuken hits her out of the air, she air recovers, throws a jump kick, flies (214+KK), cancels the flight and throws a second jump kick in the same air time, which the control without the hit does not get (jump_atk_cnt -1); the air-guard half is gone.
- The mod today: the store is gone, an air recovery or the recovery out of a hold gives one punch and one kick (`act_air_recover`, `src/pl_act.c`; `caught_blow_fix_fly`, `caught_slam_hard_fly`, `caught_shock_fly`, `src/pl_main.c`); unfly is a move, 22+KK (`src/pl_unfly.c`; [system.md](../../balance/system.md), Unfly). The guard half went earlier (`jump_guard_ck`, `src/pl_act.c`).
- Fix idea: done (F11).
- Recommendation: **fix** (the user, 2026-12-16): the unfly glitch is removed from every flier, and unfly becomes a move of its own: 22+KK enters it and it spends meter to stay on (F11, [SYS-Q2](../system.md)). The user, 2026-12-22: 22+KK takes off, in half the frames of the normal flight.

## Port-only
- 2024 Collection: aerial infinites on a cornered opponent (Storm and Cyclops) no longer work, because the opponent is spiked more reliably at the end of the string (Justin Wong's video, EventHubs 2024-07-26). The original has them.
