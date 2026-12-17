# M. Bison (26)

[8 items kept, 4 dropped or moved: 3 as ordinary move properties or post-win play (Psycho Field passes through bodies, Victory Head Stomp repeat, "uppercut, snapback" with no setup) and the Psycho Crusher DHC input quirk, which is Sabretooth's code (2b-Q1). Sources: see ../sources.md]

His code is `src/s_pl26.c`, with the shots in `src/shl26_00.c` to `src/shl26_02.c`. No `BUILD_DATE` block is in the file, so the arcade and Dreamcast builds are the same for everything below. The mod's file for him (`docs/balance/capcom/m-bison.md`) holds only an unfinished redesign note, and nothing in it touches what follows. His Beta assist is the Psycho Field (`pl26_sp_assist`, `src/s_pl26.c:3158-3166`: Alpha is the Psycho Shot, Beta the Psycho Field, Gamma the Double Knee Press).

## Glitches

### 26-G1 Graveyard glitch: with Venom and B.B. Hood, the killed fighter stays on screen at zero life
- What happens: the killed fighter is not removed. It stands on screen with no life and can act. The FAQ says it stays "for the rest of the game".
- How: the FAQ: Venom, B.B. Hood and Bison with the Beta assist. The opponent must be nearly dead. Call Bison, do Venom's Web (QCF+PP), DHC into B.B. Hood's Beautiful Memory.
- Sources: FAQ (Will Moose 2001, "Graveyard Glitch"); web-community (EventHubs report 12 Aug 2025; Neoseeker summaries); `code-garnet.md` sections "B.B. Hood and Venom glitch" and "Graveyard glitch"; Romneto's Mid Tier rules ban "BB Hood+Venom glitch".
- Versions in the sources: not stated. The FAQ does not name a version.
- Cause: found for the standing body, not found for Bison's part. Garnet's trace: Venom's grab effect (`pls0e_04_*`) keeps running after Venom is DHC'd out, because `catch_ko_ck` (`src/pl_dmg.c:2525`) frees only holds of type 0 or 13, not the web's types 6 and 12. B.B. Hood's Memory then catches the victim a second time. The stale web effect later calls `pl_stand_ret` on the held fighter (`src/pls0e_04.c:163`), so it is `PL_NORM` with Hood's `catch_damage` still draining it. When the Memory hits take the last life, `dm_life_take` marks the KO, but nothing sends the fighter to `N_DOWN`, and only `act_down` (`src/pl_main.c:1434-1478`) swaps a dead fighter out. Confidence: medium for the standing body. Bison is not needed (round 6): the body stands with no Bison and with Bison's Alpha called before the web, and not with the Beta assist (the Psycho Field, `sp_field`, row `0x3c`, `data/hit_dt26.c`), whose field keeps the victim caught in the Memory to the last point.
- In our build: yes, shown in play in round 6: Bison's Alpha assist (`type1:0,0,0`) called before the web, then Venom's Web (`236+PP`) DHC'd into B.B. Hood's Beautiful Memory (`41236+KK`) with Ryu at 12 vitality and `noheal`: Ryu is held in the web and freed with the web effect still running (`routine_1` 0 at tick 320), Hood's Memory takes his last point (tick 585, `ko_flag` 255) and Ryu stands up at zero life (`act_st` 0 from tick 621) to the end of the pass, with no Strider coming in. Bison's Beta field does not do it in this build: Ryu stays caught in the Memory (`routine_1` 2) to the last point, falls (act 23) and Strider comes in with 200 at tick 762, the proper KO; the Beta route shows the standing body only with P2's free state forced (round 5: `routine_1`, `routine_3`, `act_st` 0 and `dm_flag` -128 written for one tick at tick 345). The standing body also appears with no Bison (0e-G2, round 3), so Bison is not needed and the Beta call closes the glitch here; the Cause (stale web effect, last point taken in `PL_NORM`) holds for those routes. A call made while Hood's hyper runs is never read (`p1a.be_flag` stays 0, since `pl_assist_ck` is reached from each character's command check, not from a fighter in `N_SUPER`). No `BUILD_DATE` or `#if` is on the web, the Memory or `act_down`.
- The mod today: nothing. The mod lets both assists be called, and during specials, which makes the set-up easier, not harder.
- Fix idea: make the KO path independent of how the fighter got to zero: in `pl_main` (any fighter with `routine_1 == PL_NORM`, `vital_new == 0` and `ko_flag`) force the same KO blow a throw KO gets (`dm_ko_set3`). Also fix the cause: let `catch_ko_ck` release types 6 and 12, or end `pls0e_04_*` when `em->catch_w != pl_w`. Both are in Garnet's notes. The first is a safety net that also covers other stale-release bugs.
- Recommendation: **fix**: the dead fighter that can still act ends the round's logic (no replacement is requested) and tournaments ban it. It belongs with the Venom and B.B. Hood pages. A test run (Venom, Hood, Bison Beta, dummy at 1 life) should show which part Bison plays.

### 26-G2 Knee Press Nightmare cancelled from the slide misses, then does one huge hit; Joo: 236+KK "sprite gets stuck"
- What happens: SRK (System_1, 2003): the slide (crouching HK) cancelled into the Knee Press Nightmare (D, DF, F + KK) does odd things. About 5% total miss, about 30% a normal hit, and 65% "will seem to miss, but at the last second it will connect for a single hit...and do MASSIVE damage", "near 1 hit kills on most characters". It happens more after a jump-in combo, and varies by character. Joo's move list notes M. Bison 236+KK: "sprite gets stuck". 236+KK is this hyper (`com_nightmare`, `src/s_pl26.c:62`).
- How: any combo into the slide (d.HK), cancel into D, DF, F + KK with at least one gauge level.
- Sources: SRK thread 2603 "Bison: Knee Press Nightmare Glitch?" (System_1, posts #1 and #6, 2003-09-28 to 12-27; no answer to "which character"); Joo's list (`joo-system.md`, move oddities, item 489).
- Versions in the sources: not stated.
- Cause: not found. What I read: the hyper is a chain of states (`nightmare_init`, `_flash`, `_flash_wait`, `_ready`, `_kick_init`, `_kick_wait`, `_kick1`, `_kick2`, `_crush_wait`, `_crush`, `src/s_pl26.c:2004-2240`). Three of them wait for a one-shot code in the high byte of `cg_rival` that the animation sets (`nightmare_kick_wait`, `nightmare_crush_wait`, `nightmare_crush`). If a code does not come, the state waits for good: that would be "sprite gets stuck". The "single big hit" matches the closing hit, row `0x3e` (`pl26_at_nightmare_crush`, 30 damage, launcher), which is a switch from the kick row `0x3d` (4 damage) after `hit_timer` runs down while `hit_flag` is set (`nightmare_crush`, `src/s_pl26.c:2239-2243`). So 30 damage is 15% of the 200 life, not "near one hit kill". Nothing in the file reads state of the slide, so why the slide matters is not found. Confidence: not found.
- In our build: in part, shown in rounds 2 and 3: it depends on the random seed. After a slide (c.HK) cancelled into Nightmare Hyper (236+KK), seeds 6 and 7 (of 1 to 24, 999 and 12345) make Bison jump off the top of the screen (y 650 to 756, acts 13 and 14) and come down with no hit on Ryu: the hyper does not start at all, and the same input in those seeds without the slide gives the normal 9-hit Nightmare; a second Nightmare 200 ticks later comes out normally. Every other seed gives the normal 5-hit Nightmare. The single hit of 30 damage (row 0x3e) of the page was not seen in any seed.
- The mod today: the mod has no rule on this hyper. Vital 200 makes a 30-damage hit smaller than it was in the original (144).
- Fix idea: none until a run shows which state it stops in. A test: slide into the cancel, log `routine_2`, `cg_rival`, `hit_flag` and `hit_timer` every frame against a standing and a crouching dummy.
- Recommendation: **decide**: one 2003 post and one terse Joo line; a test run is needed before anything can be named. If nothing shows up in the test, drop it.

## Unblockables and guard breaks

### 26-U1 Psycho Field as an assist can guard-break if the opponent pushblocks it
- What happens: the guide says that if the opponent pushblocks the Psycho Field assist, it can guard-break them. The author hedges ("I believe").
- How: call Bison with the Beta assist and pushblock the field.
- Sources: GameFAQs 22636 Heat Clarense (gf-G, lines 1067-1073).
- Versions in the sources: not stated.
- Cause: not found. The guard break the sources describe elsewhere comes from the one-air-guard-per-jump rule or from the pushblock's own stun window, not from an assist. The field's sparks are several hits (`pl26_at_field`, row `0x3c`, `ZU | NO_VEC`, `data/hit_dt26.c`). Confidence: not found.
- In our build: not reproduced (rounds 2 to 6): Bison's Beta field is three sparks, 7 ticks apart (the first guarded hit at tick 227, chip 1 point). Whatever the pushblock (the dummy's instant, late, random or red option, or a `p2on:guard:` chain), P2 stays in guard (act 18): the third spark is guarded inside the push and the push lasts through it, so no spark follows to break the guard, and his pushblock throws Bison's assist about 28 steps away. At the wall, where the push cannot move the assist (`dx=0.00`), it runs 45 ticks and no hit comes either. Back with both punches before the first spark comes out as P2's own throw, both punches alone are an attack (the sparks hit him), and a forced guard-open hits him with or without a pushblock. Round 6 (1838 swept passes, natural only: a second call at every delay, Bison on both assist slots so that two fields overlap, every pushblock kind, a pushblock chord on the guard event, the spacing, stand and crouch guard) found no pass in which a spark hit P2: with two fields a spark lands on the very frame the push ends (guarded) and the PBGC window is armed at the push's end (`arm=11`), but the next spark, 7 ticks later, finds him guarded or in a second push. The mod's PBGC frames (`pbgc_inv`, `src/pl_main.c`) begin only with P2's first action after the push, when no spark is left; the pushblock itself is unchanged.
- The mod today: the one-air-guard-per-jump rule is gone (`jump_guard_ck` returns 1, `src/pl_act.c:1041`). Pushblock is unchanged. The guard protection (`guard_prot_ck`, `src/pl_dmg.c:666`) only starts after a guarded overhead, low or crossup.
- Fix idea: none.
- Recommendation: **decide**: a single hedged guide line. Test once (field assist against a pushblocking dummy); if it never guard-breaks, close it.

### 26-U2 Guard break: a blocked Psycho Shot on the incoming fighter, then Psycho Explosion
- What happens: Bison throws a HP Psycho Shot that the incoming fighter blocks as he comes in, then at once the Psycho Explosion; "If he doesn't air dash after the blocked hit, you got a free super".
- How: the opponent's point is knocked out or tagged, the incoming fighter blocks the Psycho Shot, then Psycho Explosion (`pl26_sp_explosion`).
- Sources: GameFAQs 11722 Stuc2k (lines 592-596), not stated as tested.
- Versions in the sources: not stated.
- Cause: the original rules for the incoming fighter, who is in a normal jump when he enters: after one air block the air guard stayed spent until landing (`jump_atck_ck`, `src/pl_act.c:1051-1057`), and he had no guard on landing. Confidence: high for the rule, not tested for this string.
- In our build: no. `jump_guard_ck` returns 1 always (`src/pl_act.c:1041-1045`) and `pl_entry_land_ck` (`src/pl_main.c:1353`) gives 8 frames of auto guard on landing to an entry that holds back or was guarding. A hyper that lands after the flash still has the post-flash rule (SYS-U1).
- The mod today: system.md, Guard: "No limit of one air guard per normal jump"; "No unblockable incoming setups".
- Fix idea: none.
- Recommendation: **covered**: the mod's guard rules.

## Infinites and loops

### 26-I1 Psycho Crusher twice in one combo (and a theoretical third)
- Loop: `c.lk, c.hp, ^ j.lp, lp, psychocrusher, lk, pyschocrusher` (SRK 43608, 2008). In the corner, an air combo into Scissor Kick into a Crusher can allow another; the third is "explicitly unconfirmed". Works on Jill, Cable, Hulk; harder on small sprites. Repeating part: the Psycho Crusher hyper.
- Conditions: midscreen or corner; the first Crusher must leave the opponent juggleable.
- Sources: SRK thread 43608 "Psycho crusher glitch" (posts #1-5, 2008-06-27 to 30).
- What ends it in the original: the gauge (one level a Crusher) and the damage scaling.
- Against PDS: PDS never counts hyper hits (`pl_pds_on_hit`, `src/pl_pds.c:383`: hyper rows are skipped). The Crusher is limited by meter, not by PDS. The normals before it count, but are few.
- Recommendation: **keep**: it is a two-level combo, not an infinite. Nothing to do.

### 26-I2 Exploding-orb hyper juggled in the corner "infinitely"
- Loop: no notation. The guide says to "juggle his exploding orb HC in the corner infinitely". Repeating part: not stated (the Psycho Explosion, `pl26_sp_explosion`).
- Conditions: corner. Recorded in play in round 6 (`gauge:5`, no `set:`): Bison's 2HP launches Ryu in the right corner, then five Psycho Explosions (`63214+PP`) in a row, each pressed 224, 222, 210 and 210 ticks after the one before; each Explosion's own flash freezes Ryu in the air (y 145.8 from tick 369 to 417) and the next flame comes while he is still in hit stun: the combo count goes up to 74, Ryu stays in `routine_1` 3 for 1048 ticks (tick 187 to 1235) and only then lies, with Bison five levels poorer (one Explosion alone holds him 195 ticks). So the corner juggle exists as a chain bounded by the gauge, one Explosion per level, each press timed 210 to 224 ticks after the last; it is not a loop that runs on its own. Round 5 recorded the second juggle with a forced hold (`set:309:p2.pos_y:230` every tick for 90 ticks; combo count 15 to 28, vitality 145 to 124); its natural timing was missed by 8 ticks (232 against 224). A DHC loop between Bison and Ryu is not read: the DHC back into Bison is refused by `be_flag`, not by `hyper_bit`.
- Sources: GameFAQs 57829 b0x0rzkirb0 (gf-F, lines 2425-2427).
- What ends it in the original: not stated.
- Against PDS: hyper hits are not counted. If it is one hyper hit again and again, PDS cannot stop it. If it is a hyper repeated, meter does. Not known which.
- Recommendation: **decide**: one unspecified claim. A test of the Psycho Explosion on a cornered, juggled opponent (does the flame hit more than once?) should settle it. If one hyper can hit forever, that needs a cap in the hyper's own rows.

## Quirks

### 26-Q1 Captain America's shield keeps moving while Bison's Psycho Crusher flashes (and does not hit)
- What happens: call Captain America and do a Psycho Crusher as he throws the shield. The shield is "the only moving thing" and does not hit.
- How: SRK (System_1, 2005-11-11): "call captain america then do a psycho crusher right when captain america throws the shield".
- Sources: SRK thread 14340 "MvC2 Glitch List" (post #5); `code-jasper.md` "Super Flash glitch".
- Versions in the sources: not stated.
- Cause: found. During a hyper flash (`game_stop`) `all_work_move` still runs the works made with `CHAIN_SHL_ST` and `CHAIN_PLS_ST` (`src/all_move.c:41-46`), and Captain America's shield works are made that way (`src/shl0b_00.c:28`, `shl0b_01.c:18, 27`). No hit is checked during the freeze (`hit_ck0`, `src/hit.c:39-46`), so the shield moves and cannot hit until the freeze ends. Confidence: high.
- In our build: yes.
- The mod today: nothing. The counter-tag freeze reuses `game_stop` the same way.
- Fix idea: none needed.
- Recommendation: **keep**: it hurts nothing; the shield simply loses the hit it would have made. It belongs to the system-level "super flash" item.

### 26-Q2 Unfly mode (Bison is one of the flyers)
- What happens: after a hit that knocks Bison off his feet without putting him on his back, he can use normals, specials, supers or a block after cancelling his flight, again and again, until the allowance runs out or he normal jumps.
- How: SRK thread 27 "MvC2: Unfly Mode Explanation" lists Bison among Sentinel, Iron Man, War Machine, Doom, Magneto, Storm, Dhalsim, Morrigan.
- Sources: SRK thread 27 (#8 FlamingJackass, #15 System_1, #26 TGC, 2002-2003); `code-jasper.md` "Unfly".
- Versions in the sources: not stated.
- Cause: found. `act_air_recover` sets `jump_atk_cnt = -1` (`src/pl_act.c:1836-1841`), 15 punches and 15 kicks, and the flight start and end never reset it, so each flight-cancel fall finds allowance left. The air gate is `jump_atck_ck` (`src/pl_act.c:1051`). Confidence: high for the flag, medium for the exits (Jasper's notes).
- In our build: yes for the attack half, shown in round 2: Bison jumps, P2 Ryu's Shoryuken hits him out of the air, he air recovers, throws a jump kick, flies (214+KK), cancels the flight and throws a second jump kick in the same air time, which the control without the hit does not get (jump_atk_cnt -1); the air-guard half is gone (see below).
- The mod today: `jump_guard_ck` returns 1 always (`src/pl_act.c:1041`), so every fighter can air guard in unfly. The attack half is untouched. The mod's PDS manual air tech (`pl_pds_tech_fly_ck`, `src/pl_pds.c:687, 726`) enters `N_AIR_RECOVER` too, so it also leaves a recovered fighter in this state, a new route into it.
- Fix idea: set `jump_atk_cnt` to `JATK_ONE` in `act_air_recover` in place of -1, or clear it when a flight starts. It affects every flyer.
- Recommendation: **fix** (the user, 2026-12-16): the unfly glitch is removed from every flier, and unfly becomes a move of its own: 22+KK enters it and it spends meter to stay on (F11, [SYS-Q2](../system.md)).

## Port-only
- None documented for Bison. SRK 45207 (2008) reports a Psycho Crusher DHC into Sabretooth's Weapon X Rush giving Berserker Claw X; that is an input-priority quirk in Sabretooth's code, listed as 2b-Q1.
