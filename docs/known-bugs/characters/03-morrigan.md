# Morrigan (03)

[9 items kept, 14 dropped as ordinary move properties, system items or claims. Sources: see ../sources.md]

## Glitches

### 03-G1 Off-screen glitches (Variable Combination arc; Vernier Dash after an air block)
- What happens: Morrigan is out of the screen where she cannot be hit. Report 1 (arcade): she moves back, flies in a parabolic arc up and out, and reappears in the bottom corner after a while, with the camera following her. Report 2: she dashes off screen.
- How: report 1: a Variable Combination on Morrigan "as she lands from a jump (about waist level)" while the attacker mashes buttons (attackers named: Sakura, Jill, Tron). Report 2: air-block a special, press PP while blocking (Advancing Guard), and at the end of the block recovery do df + PP (Vernier Dash); the author did not test it.
- Sources: GameFAQs 7603 Kao Megura (PikaPuff, arcade; Eugene Johnson Jr.); wiki Tiers (Romneto's Mid Tier rules ban a "Morrigan offscreen glitch"); SRK thread 75488 (XBLA list, "Morrigan off-screen glitch, inputs unknown").
- Versions in the sources: US arcade, "I wasn't able to reproduce it on the Dreamcast"; also listed for the 2009 Xbox Live release.
- Cause: not found. Candidates from the code: the screen-edge clamp `pl_wall_ck` (`src/pl_sub.c:1101-1132`) returns at once while `wall_ng_timer` or `wall_wide_timer` is set, and `pl_move_fight` (`src/pl_main.c:374`) skips it while the opponent is in the flying screen. Many reactions and moves set `wall_ng_timer` (`src/pl_dm.c:620, 755`, `src/pl_main.c:1613-2087`). A fighter that gets outside the edge is brought back by `pl_stage_end_ck` (`src/pl_sub.c:1174-1204`, "brought back standing"), which would explain "reappears in the bottom corner". No trace links these to a Variable Combination or to the Vernier Dash. Confidence: not found.
- In our build: not reproduced (rounds 1 to 5, 6 round-5 attempts): what report 1 describes (she moves back, flies in an arc up and out of the screen, a fighter comes back from the side) is what the game's own snapback does to any fighter, with or without a Variable Combination: `com_snapback` (`src/pl_com.c:1363`) and `dm_snap_move` (`src/pl_dm.c:745`, `dm_no` 12); she goes to x -899 with `disp_flag` 0 for about 60 ticks and the one who comes back is her partner, not Morrigan. A Variable Combination pressed before the hit changes nothing. No state with Morrigan herself off the screen came from play: neither the Variable Combination nor a mash sets `wall_ng_timer` (the watch read 0 on every tick), and forced `wall_ng_timer` 200 leaves her standing 215 outside the edge (`pl_stage_end_ck` does not bring her back) but the camera keeps both fighters on screen. Report 2 (Vernier Dash after an air block) ends normally with or without the forced timer (x 1171 to 860, the wall at 1245). The sources give the US arcade ("I wasn't able to reproduce it on the Dreamcast") and the 2009 Xbox Live release, so a claim from another release is not ruled out. The mod rewrote her air dash (`pl03_air_dash`, `src/s_pl03.c:1214-1307`, six ways, three a jump) and the guard rules (`pl_guard_ok`, `src/pl_act.c:1022-1028`: no guard in an air dash).
- The mod today: no guard during an air dash (system.md, Inputs); the 8-frame auto guard on landing. Nothing about the clamp.
- Fix idea: if a run shows a fighter outside the edge, clamp in `air_dash_move` (`src/s_pl03.c:1290`) and make `pl_stage_end_ck` run for any fighter outside the stage, not only in the cases it covers today.
- Recommendation: **decide**: a real report with a tournament ban, but no trigger is known. A test run (VC on a landing Morrigan; the Advancing Guard dash route) is needed before a fix.

### 03-G2 Block during an air dash ("flyaway/block during airdash")
- What happens: Morrigan can block while she is air dashing. The same is said of Iron Man and War Machine.
- How: SRK names it only ("flyaway/ block during airdash glitch (also applies to similar glitches with IM and WM)").
- Sources: SRK thread 14340 post 3 (System_1, 2005-11-11); SRK "MVC2 Glitch List" thread (named, no details).
- Versions in the sources: not stated.
- Cause: the original guard check let a fighter start a guard in an air dash; `pl_guard_ok` now refuses it (`src/pl_act.c:1025`, `if( pl_w->act_st == N_AIR_DASH ) return 0`). Her dash is an `N_AIR_DASH` act (`src/s_pl03.c:397`, `:1889`). Confidence: medium (the glitch is not described; the mod rule is read).
- In our build: no. The rule is a mod rule ("No guard during an air dash. The guard is back on the frame the dash ends", system.md).
- The mod today: as above.
- Fix idea: none.
- Recommendation: **covered**.

## Unblockables and guard breaks

### 03-U1 Guard break: high jump fierce into Darkness Illusion
- What happens: the opponent blocks a jump attack in the air and cannot block again before landing, so Darkness Illusion hits.
- How: "high jump fierce into DI, or ... launch + Cyke into DI combo."
- Sources: SRK thread 14340 post 11 (System_1, 2002-09-19).
- Versions in the sources: not stated.
- Cause: the one-air-action rule (see `code-jasper.md`, "Unfly"). Confidence: high.
- In our build: no. `jump_guard_ck` (`src/pl_act.c:1041-1045`) always returns 1.
- The mod today: no limit of one air guard per normal jump.
- Fix idea: none.
- Recommendation: **covered**.

## Infinites and loops

### 03-I1 FAQ Infinite 1: j.LP, j.LK, j.MP, j.MK, j.HP, j.LK
- Loop: "(j.LP, j.LK, j.MP, j.MK, j.HP, j.LK)"; repeating part: the whole jump chain.
- Conditions: not stated.
- Sources: FAQ (Will Moose 2001).
- What ends it in the original: nothing stated.
- Against PDS: each air normal is a row counted per use on the victim. Three free uses, then bounce and knockdown go (not here), the refusal of air recovery goes, the hit stun is cut three times, then the opponent can tech at once; the 22nd use frees him. In practice the loop breaks at about the 7th pass. Reverse beat lets each normal be used once per string, so the loop needs a new string (a jump or air dash) each pass; the mod's three air dashes per jump are part of that.
- Recommendation: **covered**.

### 03-I2 FAQ Infinite 2: Down+LK, Down+HP (sj.LK, sj.Down+HK, sj.HK, hold back, LP, Down+HP)
- Loop: "Down+LK, Down+HP(/\, sj.LK, sj.Down+HK, sj.HK, \/ Hold Back, LP, Down+HP)"; repeating part: the bracket after the opening (Shell Pierce is the sj.Down+HK).
- Conditions: not stated.
- Sources: FAQ.
- What ends it in the original: not stated.
- Against PDS: c.HP, sj.LK, Shell Pierce, sj.HK and s.LP repeat; as 03-I1. Shell Pierce clears `sjump_flag` (`src/s_pl03.c:781`), which does not change its count.
- Recommendation: **covered**.

### 03-I3 FAQ Infinite 3: Dash, LP, LK, HK xx sj, air dash, sj.LP, sj.LK, sj.HK
- Loop: "(Dash, LP, LK, HK XX /\ XX Air Dash Down/Forward, sj.LP, sj.LK, sj.HK, \/)"; repeating part: the bracket.
- Conditions: not stated.
- Sources: FAQ.
- What ends it in the original: not stated.
- Against PDS: the ground chain and the air chain repeat, each normal counted per use; as 03-I1. The air dash does not reset the count.
- Recommendation: **covered**.

### 03-I4 Shell Pierce, Shell Kick on a large opponent
- Loop: "On large opponent. d.c.Fierce /\ sj.Short > Shell Pierce XX Shell Kick (move backward) [2 hit] \/ s.Jab > c.Fierce /\ sj.Short > Shell Pierce XX Shell Kick ..."; repeating part: s.Jab > c.Fierce, sj.Short > Shell Pierce, Shell Kick (hold back). A variant that adds `S. jump LK, LP` before the `down HK` (Shell Pierce) and is not limited to large opponents: `jump in HP, standing LP, ducking HP, S. jump LK, LP, down HK, shell kick HK .........standing LP, ducking HP` (GameFAQs 7870, credited to ONI2731).
- Conditions: large opponents only (the guide's header); the variant names no size limit. The wiki says Shell Kick has "exceptionally long hit stun, which allows for a couple of her infinites".
- Sources: GameFAQs 8167 afroshouji (*1); SuperCombo wiki (Shell Kick); GameFAQs 7870 Z-Force (lines 186-187, the variant).
- What ends it in the original: not stated.
- Against PDS: the normals and the Shell Kick special (counted per `pl_sp_type`) repeat. From the 4th pass the hit stun is cut; Shell Kick's long hit stun is the first thing lost. Mod rules also give her Soul Fist dash cancels (three a combo); they do not add a new loop of this kind.
- Recommendation: **covered**.

### 03-I5 Jumping infinite on a large jumping opponent
- Loop: "j.Jab > j.Short > j.Strong > j.Forward > j.Fierce > Shell Kick [2 hit] \/ /\ ... repeat"; repeating part: the whole air string and Shell Kick.
- Conditions: against a large jumping opponent, in the air.
- Sources: GameFAQs 8167 afroshouji (*2).
- What ends it in the original: not stated.
- Against PDS: as 03-I1 and 03-I4. After PDS step 3 the air opponent can recover.
- Recommendation: **covered**.

## Quirks

### 03-Q1 Unfly mode (air action left over by Shell Pierce)
- What happens: after she is hit into the air without being knocked on her back, Morrigan keeps a store of air attacks and her Shell Pierce (j.d+HK) recovers into a normal jump with an action available: "20 uses instead of 5 or 7", safer Shell Pierce, longer links ("lp, lk, d+HK, lp, soul fist"). Without it she recovers with the action used up. A normal jump, a back knockdown or using it up ends it.
- How: be launched, recover in the air, then use Shell Pierce (also from a super jump).
- Sources: SRK thread 6031 "Morrigans Unfly Mode" (System_1, 2004-2005, posts 2, 8, 10, 11, 13); SuperCombo wiki (Morrigan, Shell Pierce); SRK 14340 (named).
- Versions in the sources: not stated.
- Cause: the same store as Sentinel's unfly (`code-jasper.md`): `act_air_recover` (`src/pl_act.c`) sets `jump_atk_cnt = -1` (15 punches, 15 kicks) and `sjump_flag = 1`; Shell Pierce clears `sjump_flag` (`jump_kick`, `src/s_pl03.c`), so the gate `jump_atck_ck` (`src/pl_act.c`) reads the nibbles; `jump_kick` takes one per attack. Landing and a super jump do not reset it (`act_sjump`, `src/pl_act.c`). Confidence: high for the store, medium for "why the recovery is safe".
- In our build: fixed (F31): any jump gives it. Before: Ryu's crouching HP launches Morrigan, she recovers in the air, does Shell Pierce (j.2+HK) onto Ryu, bounces off the hit and still gets a j.LP and a j.LK in that jump; in a plain jump nothing followed the bounce. The air-guard half was gone already: `jump_guard_ck` (`src/pl_act.c`) always returns 1.
- The mod today: after a Shell Pierce that touches the opponent, hit or guarded, her air normals are not counted until she lands, is hit or is caught (`pierce_free`, `pl03_main`, `src/s_pl03.c`). The air recovery's store is still there (F11).
- Fix idea: done for her follow-up (F31). The store itself: clamp `act_air_recover` to `JATK_ONE` (F11).
- Recommendation: **fix** (the user, 2026-12-16): the glitch goes with F11, and its effect becomes part of her character: after a Shell Pierce she can keep attacking in the air (lp, lk, 2HK, lp, Soul Fist) in any jump, with no air recovery needed, no meter and no limit: after a Shell Pierce her air attacks are not counted (F31).

## Port-only

- Online (XBLA/PS3) tag, DHC and variable-counter hit transitions: Morrigan's Soul Eraser catches both the outgoing Iron Man and the incoming Cable if fired just before the super flash (SRK thread 75488, Xbox Live; the poster also says similar cases existed on Xbox and PS2). Not researched further.

## Dropped (for the record)

Ordinary move properties: Darkness Illusion's invincibility after it hits and its work on non-point characters; Soul Eraser's delayed hyper during the dark flash and its damage range; s.f+HK that looks high and hits low; Vector Drain that cannot be tech hit out of; the arcade and Dreamcast difference in crouching HP and the launcher. Table or system items: the quick DHC of 236+PP in Joo's table; Joo's chaos-bug "push-in" note; Joo's patterns 78 and 171 and the down-limiter list cells (the cells are not Morrigan's after alignment); the zachd.com video count. Claims: "send assist without flymode" (SRK, named only; it needs the unfly store, see 03-Q1); an unmashable DHC into Hulk's Gamma Crush (SRK 6031, one post, Hulk's page). Items of other games: Strider's Wall Cling with Morrigan's Astral Vision is a UMvC3 report, not MvC2 (the mod's Mirror Image is its own system).
