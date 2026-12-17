# Ruby Heart (13)

[9 items kept (3 glitches, 2 unblockables and guard breaks, 3 infinites and loops, 1 quirk), 20 dropped as ordinary move properties, Joo table cells with no mechanism, "pursuit" hits on a downed opponent, wiki move notes, or pointers to other characters' pages; 3 port-only. Sources: see ../sources.md]

## Glitches

### 13-G1 Ghost glitch: A2 snapback while the ghost is in its box ("no more ghosts"; suki state; the opponent cannot jump back)
- What happens: call a ghost (Fantôme), then snapback with assist 2 before the ghost leaves its box. She cannot call another ghost until she does a ghost super (Mille Fantômes). The ghost "flies off screen" and parks, which gives "about 10 minutes of suki state": the opponent keeps blocking with nothing to block, and cannot walk back or jump back (SRK 80157, snapback glitch, 2009). Players use it as a set-up: with Magneto, the c.HK or s.HK / super jump cancel loop in suki state ("Magneto will stay on the ground doing an s.HK infinite never leaving the ground"; SRK 19957); "the snapback goblin glitch, then tag in Magneto, and now your opponent can't walk backwards".
- How: Fantôme (214 LK, or QCB+K); snapback with A2 (it must hit) before the ghost leaves the box (the first about 30 frames).
- Sources: web-community.md glitch 12 (KDX, oocities warganic page); web-official.md list (DC/Arcade); code-flint.md ("Ruby Heart ghost glitch"); SRK 14348 "Suki cancel" (System_1 2005: "QCB + LK, QCF + A2 causes her ghost to fly off screen"; "only work on DC/arcade as far as I know"); SRK 19957 (tech_master, System_1 2006: Magneto after the Ruby Heart glitch); SRK 80157 "Ruby heart glitches?" (2009).
- Versions in the sources: DC and Arcade.
- Cause: `pl_snapback_ck` (`src/pl_com.c:1366-1377`) writes the snapback's assist number into Ruby's `atck_level` (A1 gives 1, A2 gives 2) and nothing resets it. The ghost box reads the level when it starts, but the shot reads the master's level when it is made, later: `ef_fantome_shot_init` (`src/shl13_00.c:216-229`) does `tm = shl13_00_fantome_shot_time; tm += ew->master_w->atck_level` and the same for `shl13_00_fantome_shot_spd`. Both tables have two entries (`:25-29`), so level 2 reads one entry past the end. The shot's lifetime `timer0` (`ef_fantome_shot_fly`, `:873-921`, `if( !ew->timer0 -- )`) and speeds come from bytes after the arrays (code-flint's reading: possibly about 21845 frames, 6 minutes), so the shot never reaches its exit with its hit box registered by `hit_work_set` (`:918`). `lw->fantome_shot_flag` (set `:188`) stays 1 and `fantome_ck` (`src/s_pl13.c:214-228`) refuses a new ghost until Mille Fantômes clears it. Suki state is `em_atck_out_ck` (`src/pl_act.c:1083-1095`) staying true because of the parked shot with ATK frames, so the opponent holding back guards forever (SRK 14348: "something to block on the screen, but your character must not be in block stun"). That half is consistent, not traced. In our build (rounds 1 and 2) the ghost parked about 430 ticks, about 250 more than the control, and then left, and a second 214+LK at tick 720 called a new ghost, so the shot does reach its exit here: the lifetime comes from the bytes after the arrays, which depend on the port's layout. Confidence: high for the read out of range; medium for the visible behaviour (depends on the data layout after the arrays).
- In our build: yes in part, shown in round 2: Ruby calls the Fantome (214+LK) and snaps Ryu back 6 ticks later; the ghost parks at the right edge next to Ryu for about 430 ticks (round 1 measured about 250 more than the control) and hits no one, but it leaves, and a second 214+LK at tick 720 calls a new ghost, so the "no more ghosts" half did not show. The sources' "suki" state was not measured (no `BUILD_DATE` block in `s_pl13.c` or `shl13_00.c`; the bytes after the arrays depend on the port build's layout, so the lifetime may differ from the original).
- The mod today: nothing. `docs/balance/capcom/ruby-heart.md` lists only planned Gamma and Beta assist items.
- Fix idea: in `ef_fantome_shot_init` index with `lvl = master->atck_level ? 1 : 0` (or copy the level into the effect at move start, as `shl13_00_init` does at `:164`). A1 then gives the same ghost it gives today; A2 gives the strong one. Affects only Ruby's ghost after a snapback.
- Recommendation: **fix**: an array read out of range that gives a permanent suki state. Needs one test run to see what the port does (log `timer0`, `spd.x` in `ef_fantome_shot_init`).

### 13-G2 Start-button glitch ("Ruby Heart glitch": off screen, freeze, mobility)
- What happens: with Start held, Ruby's Schwarzaile (236+P, the flight) goes wrong when the button is pressed again, and the result depends on the stick direction: Joo's sheet 20 lists by numpad direction: 1 dive; 2 off the top of the screen for a long time; 3 freeze; 4 off-screen briefly; 5 off-screen for a long time; 6 off-screen briefly; 7 nothing; 8 and 9 stay in place. Players use it to teleport next to or away from the opponent, drop at once, stall above the screen, and to change hit stun with her super (SRK 106881, 2010); on Dreamcast "it can freeze the game" and the barrel gets "a wacky active hitbox going down". The tournament rules ban "Ruby offscreen and freeze glitch".
- How: hold Start with Ruby Heart; 236+LP (Schwarzaile); press LP again; hold a direction. SRK 80157/106881: harder on DC and arcade because of Start's place.
- Sources: SRK 106881 "New ruby glitch relevent to all players" (2010-07, Digitalbooty, _KFC_rob, shoultzula, Realpolitix); SRK 106634 "Ruby Heart Ps3 glitch"; SRK 19789 "Can anyone list mvc2 glitches?" ("game-freezing or permanently offscreen glitch", Preppy, 2006-11-28); SRK 75488 (Xbox 360/PS3 patch notes: "Ruby crash glitch ... FIXED IN PATCH", 2009); Joo (joo-system.md section P item 32, sheet 20 line 447); Magnetro interview (combovid.com 2011-02-09); web-official.md (the "prohibited" list); code-slate.md ("Ruby Heart Start+LP glitch").
- Versions in the sources: arcade, DC, PS3, Xbox 360; fixed in the 2009 Xbox 360 patch.
- Cause: Start (`KEY_START = 0x8000`) is part of the stick word (`src/pl_sub.c:784`, `pl_new_lvbt`). `schwarz_next` (`src/s_pl13.c:1434-1441`) does `pl_w->id = no = pl_w->pl_new_lvbt >> 10` into `schwarz_spd[16 * 7]` (`:62`) without a mask. With Start the index is 32 to 47, so the read starts at float 224 of a 112-float table. The seven floats read are used as speeds, a flag (`spd[4]`), a facing and an animation number (`routine_3`). `flammeile_next` (`:2026-2036`, `no = pl_new_lvbt >> 10`, table `flammeile_spd`, `:80`) has the same read. Storm's equivalent masks the index (`src/s_pl2a.c:1018-1021`). In the source, the next statics are `flammeile_spd`, then `flammeile_auto_tbl[48]` (`:98`: 8,8,9,9,9,9,9, ...), then whatever the build places next. Confidence: high for the cause; low for each direction's result (depends on the memory after the table, and the port's layout differs from the console's).
- In our build: yes, shown in round 2: Ruby's Schwarzaile (236+LP) hits Ryu and she presses LP again with Start and LK held and the stick down-forward (`3LP+Start`): she rockets off the top of the screen (y 99000 and rising) and does not come back in the 600-tick pass; the same press at the eight other stick directions changed nothing. The port lets Start be held with her buttons (the taunt is Start + LK, `src/pl_com.c:1385-1390`).
- The mod today: nothing.
- Fix idea: `no = ( pl_w->pl_new_lvbt >> 10 ) & 0x0f` in `schwarz_next` and `flammeile_next`.
- Recommendation: **fix**: two masks. Needs one test run (hold taunt/Start, 236LP, LP, each direction) to confirm the port reproduces it and that the mask removes it.

### 13-G3 Joo's barrel bug and low-altitude bug (hitting the partner with Ruby's barrel or chain)
- What happens: Joo's "barrel bug" [樽バグ]: "when the barrel hits, the opponent disappears: hit box stays, graphics vanish, the victim is probably held in ground hit stun until the end; a delayed hyper (DHC) blows the victim straight up." Joo's list says the state comes from hitting the support (the partner on screen) with the barrel, and the main character warps. The "low-altitude bug" [低空バグ]: hit the support with Ruby's chain, then hit it again while the main character does a move: the ground move floats a little.
- How: Tour de Magie (the hyper, `pl13_sp_magie`) on the opponent's partner; or Ruby's chain on the support.
- Sources: Joo (joo-system.md section P item 33, bug family line 11; joo-skill-combo.md lines 19-21, 504-505).
- Versions in the sources: not stated.
- Cause: not found. Tour de Magie's catch needs a point opponent (`pl_sp_catch_ck` in `src/pl_act.c:942` refuses `em->team_no`); a hit on an assist does not catch. The hidden victim in a normal Tour de Magie is by design (the barrel holds him, `ef_magie_catch_hold`, `pl13_at_magie_catch`, `src/pl13_def.h`). Confidence: not found.
- In our build: not reproduced (rounds 2 to 6): the barrel hits a forced support (vitality 200 to 179, act 32) and does not catch it (`pl_sp_catch_ck` refuses `team_no`, `src/pl_act.c:938`); the point is caught later as in the control. With the gate forced open (`p2a.team_no` 0) nobody is caught: the point and the support stay in hit stun (`routine_1` 3, act 32, visible) for about 220 ticks, so no hidden victim appears. Ruby's chain (Rafale Cannon, 63214+HP) hits nothing on the ground, never hit a support at five airborne positions and catches an airborne point; a support on Ruby's own side is not touched. Round 6 (about 590 natural passes) could not make a support: Shuma's Chaos Dimension on Ruby at the wall and a DHC into Ryu's or Strider's hyper puts Shuma into slot b (`be_flag` 1) for 116 ticks, but in a leaving act (28) and off screen, never in a neutral act on the field (`team_end_ck` sends it out); a tag in the hold is refused; the barrel on Shuma as he leaves, or on P2's own assist, hits it (vitality 200 to 194, act 32) and catches nobody (`team_no` 1); the CPU as Shuma never produced one (the game crashes on CPU seeds 6 and 10). Joo's vanished victim (hit box without graphics, DHC blow-up) and the low-air move were not reached; the support itself cannot be made (2d-G1).
- The mod today: nothing known.
- Fix idea: none until a recipe is shown.
- Recommendation: **decide**: one author's claim with no recipe (the "hit the support" state is Joo's general engine warp, not Ruby's alone). A test run (barrel on an assist) would show whether anything remains.

## Unblockables and guard breaks

### 13-U1 Flammeile and Hyper Schwarzaile are unblockable after the flash within about one character length
- What happens: Flammeile has a "2 frame startup" and is "post-flash unblockable anywhere closer than about one character length away"; Hyper Schwarzaile (the THC of Schwarzaile, enhance-assist type) is post-flash unblockable "from about the same distance too".
- How: the hyper at close range with the opponent not already guarding.
- Sources: wiki Ruby Heart (Hyper Combos, Assists / Enhance Type).
- Versions in the sources: not stated.
- Cause: the general post-flash rule, not Ruby's data: the opposing side does not run during the flash (`src/pl_main.c:211-216`) and `hyper_ef_nml_move` (`src/hyper_ef.c:84-87`) gives every opposing fighter `hit_stop = 10`, during which `pl_move_fight` (`src/pl_main.c:337-346`) skips its act, so a defender who is not already in guard cannot start one before a close, fast first hit lands (code-jasper.md, "Unblockables from missing proximity guard, and unblockable DHCs"). Confidence: high for the mechanism; medium for the distances (not measured).
- In our build: yes, shown in round 1 for Flammeile (236+PP) from a gap of about 60: Ryu does nothing in the flash and holds back from the tick it ends, the first flame hits 4 ticks later and the whole hyper connects (200 to 185, knock-down). Hyper Schwarzaile was not recorded.
- The mod today: nothing (the auto guard is only for landings and entries).
- Fix idea: see 0f-U2 (the flash's end).
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): the post-flash rule shared by all hypers; Flammeile and Hyper Schwarzaile stay as they are.

### 13-U2 Guard break: jumping jab, then Flammeile
- What happens: the defender blocks `J.Jab` in the air, then cannot guard again before the Flammeile ("Flan Mer") hits.
- How: `J.Jab, Flan Mer` (the Shoryuken.com list quoted in a guide).
- Sources: GameFAQs 9003 ReCharredSigh (line 2821, as relayed, not tested).
- Versions in the sources: not stated.
- Cause: the original one-air-action rule: a block in a normal jump spent the air guard until landing (`jump_atck_ck`, `src/pl_act.c:1051-1057`). Confidence: high for the rule, not tested for this string. A Flammeile after the blocked jab is also helped by the post-flash rule of 13-U1.
- In our build: no for the rule-based break. `jump_guard_ck` returns 1 always (`src/pl_act.c:1041-1045`). The post-flash half stays (13-U1).
- The mod today: system.md, Guard: no limit of one air guard per normal jump.
- Fix idea: none for the air-guard half; the flash half is the system choice of 13-U1.
- Recommendation: **covered**: the rule is gone; see 13-U1 for what remains.

## Infinites and loops

### 13-I1 Sublimation trap held forever in the corner
- Loop: "if she gets you in the corner, she can poke, whip you, then cancel into Sublimation, trapping you in blockstun. Executed perfectly, you'll remain trapped forever."
- Conditions: corner, a guarded string.
- Sources: GameFAQs 57829 (b0x0rzkirb0, lines 2838-2841); SRK 295 "MVC2 Lockdown Thread" (Ruby/Doom as a trap pair).
- What ends it in the original: nothing stated; the defender's push block or a reversal.
- Against PDS: PDS counts hits that land, not guarded ones, so a block-stun trap is not limited. The mod's pushblock and PBGC are unchanged.
- Recommendation: **keep**: a block-string trap with defence options (the pushblock, the red pushblock); not an engine fault.

### 13-I2 Joo's Ruby Heart01 (Sentinel)
- Loop: `(air dash > NJ > LP MP HP HK) x N` (no combo number); repeating part: the whole string.
- Conditions: Sentinel only.
- Sources: Joo (joo-skill-combo.md sheet 004, line 383).
- What ends it in the original: nothing stated.
- Against PDS: four air normals counted per use; ends by about the 7th pass; reverse beat limits each normal once per string.
- Recommendation: **covered**: PDS.

### 13-I3 Tour de Magie follow-ups, "Hold F, press LP or LK, Repeat" (guide wording)
- Loop: `HK -> LP -> D -> LK -> HP`, then "Follow-Ups: Hold F, Press LP or LK, Repeat".
- Conditions: not stated.
- Sources: GameFAQs 7271 (Jeff "CJayC" Veasey, lines 1392-1394).
- What ends it in the original: not stated; not labelled an infinite.
- Against PDS: the repeat is of normals after the DHC unscaled the combo (wiki: "the DHC will unscale the combo"); counted per use as usual.
- Recommendation: **covered**: PDS; not called an infinite by its own source.

## Quirks

### 13-Q1 The ghost stays on the screen and keeps draining gauge when Ruby switches out
- What happens: "The ghost clings to the opponent and drains HC power. It leaves after a while, when she is hit, or when the Mille Fantômes is used. It stays on the screen when she switches out."
- How: Fantôme (QCB + K) so that the ghost hits the opponent; switch Ruby out.
- Sources: GameFAQs 7603 (Kao Megura, lines 2839-2842).
- Versions in the sources: not stated.
- Cause: `ef_fantome_shot_hold` (`src/shl13_00.c:989-1030`) ends only when Ruby's `hit_box_no` is set (she is hit), `timer0` (300) runs out, the target's `team_no` or `vital_new` shows it is gone, or Ruby's `vital_new` is 0; a tag-out of Ruby changes none of these. It drains 2 gauge every 10 frames (`pl_gauge_add( em, -2 )`). Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: a property that survives the tag by what the code tests; it is the assist-style use of the ghost. Decide only if the user wants the ghost to leave with her.

## Port-only

- Ruby Heart "mobility glitch" on the PS3 (2010 re-release): the Start glitch of 13-G2 used there without pausing (SRK 106634, 106881).
- Ruby Heart crash glitch on Xbox 360/PS3 (2009): "FIXED IN PATCH" (SRK 75488).
- None of the other Ruby items is marked port-only.
