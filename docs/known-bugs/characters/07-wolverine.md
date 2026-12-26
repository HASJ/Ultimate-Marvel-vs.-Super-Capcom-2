# Wolverine (07) and Wolverine with bone claws (39)

[12 items kept, 12 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

One page for both versions. "Wolverine" is the adamantium version (`src/s_pl07.c`, character 07). "Bonerine", "Arcade Wolverine" and "Wolverine without Adamantium" are the bone version (`src/s_pl39.c`, character 39). Each item says which one it is about. The two files are near copies: the bone version adds an air Tornado Claw and, as far as the code shows, a looser check in Weapon X. Both Dreamcast and arcade builds are the same here: no `BUILD_DATE` block in either file.

## Glitches

### 07-G1 Bone Weapon X catches an assist and carries on
- What happens: Bone Wolverine's Weapon X rush "catches" whatever its first hit lands on, an assist included. He then holds the super on the assist, stays invincible to the end, and the opposing point is not touched. Adamantium Wolverine's Weapon X does not do this.
- How: Bone Wolverine does QCF-style `F, D, DF + P` (the sources write ">,v,>+PP") while the opponent's assist is the first thing in reach. Reports: a Storm player called Psylocke, Bonerine's super caught her, "Hailstorm" missed him for the whole move.
- Sources: SRK thread 12665 (srk-2; MeLikeToSmash 2005-07-09, answered by System_1 "I don't think that's a glitch ... invincible until the end of the super", and Augmint "Bonerines weapon X will continue if he hits an assist - wolverines wont IIRC").
- Versions in the sources: Bone Wolverine only. Dreamcast-era (2005 forum).
- Cause: `weapon_x_dash`, `src/s_pl39.c`. When the rush's box hits, the bone version takes the catch branch on a hand-written test: `!em->chain_no && !( pl_w->hit_flag & HR_GUARD ) && em->routine_1 == PL_DAMAGE && ( em->pl_stance != STANCE_DOWN || pl_floor_catch_ck( pl_w, em ) )`. The adamantium version calls `pl_sp_catch_ck( pl_w )` (`weapon_x_dash`, `src/s_pl07.c`; `pl_sp_catch_ck`, `src/pl_act.c`), which also refuses `em->team_no` (an assist or partner), a last hit by anyone but himself or a partner of his (`pl_mate_hit_ck`), a dead target (`!em->vital_new`) and a fighter whose own `routine_1` is 1 or 2. The bone test has none of those, so a hit on an assist starts the catch (`em->pos = pl_w->pos` there, then the slashes of `weapon_x_catch`). Confidence: high (both functions read, same shape, one test shorter).
- In our build: yes, shown in round 1: P2 calls Strider as an assist in front of Bone Wolverine; the Weapon X rush hits the assist first, holds the super on it while Ryu (the point) stands untouched, and carries on on the assist.
- The mod today: nothing. `docs/balance/` has no Wolverine file, and PDS does not look at it.
- Fix idea: in `weapon_x_dash` (`src/s_pl39.c`) replace the hand test with `pl_sp_catch_ck( pl_w )`, as `src/s_pl07.c` does. Touches only Bone Weapon X.
- Recommendation: **decide**: it is a real divergence from the other version, but players name it as a known bone-only trait (an assist trap). Fixing it makes both versions alike; keeping it is a version quirk. Note that with the fix the assist-only hit simply ends the super as a miss.

### 07-G2 Bone Weapon X repeats itself (unreproduced report)
- What happens: the poster says that halfway through Weapon X he input the super again and Wolverine "put his arms together, whipped out the claws" and hit again. Condition guessed by a second poster: the opponent in the corner.
- How: Bone Wolverine, opponent Captain Commando, inputting `>,v,> + PP` during the move. The poster could not reproduce it.
- Sources: SRK thread 4069 "Wolverine (bone) glitch found?" (System_1 2004-01-21, The_Fireboy 2004-02-07). The same thread also has a claim of a "DHC kill" and no steps.
- Versions in the sources: Bone Wolverine.
- Cause: not found. The move reads its input only in `weapon_x_ck` and `weapon_x_delay_ck` (`s_pl39.c:208`, `271`). `weapon_x_delay_ck` arms a delayed hyper for the next partner (`pl_delay_hyper_ck`, `src/pl_act.c:2061`), and the move keeps `delay_timer = 2` set while it runs (`s_pl39.c:2088`, `2106`, `2137`). A team of three different characters cannot start a second Bone Weapon X through that path, so the report may be a wrong reading of a catch of the assist (07-G1). Confidence: low.
- In our build: the DHC route yes, shown in round 3: Bone Wolverine's Weapon X, then a DHC into Wolverine's own Weapon X (a second flash and a second pass; 12 hits, 200 to 160); Bone's own never hit. Not shown: a repeat of the same Wolverine's Weapon X (a single character cannot start a second one), so the page's own wording stays an unreproduced report.
- The mod today: nothing.
- Fix idea: none until it is seen.
- Recommendation: **decide**: run once, with a headless training run that inputs the super twice in the corner, to settle whether it exists; otherwise close it as 07-G1.

### 07-G3 Air throw freezes both fighters (after a Thanos capture assist, or on an incoming fighter)
- What happens: Wolverine's air P throw leaves both fighters "suspended in the air Matrix-style"; the pad does nothing until a manual restart. A second report: the freeze appeared "with the air throw as a guard break", and the first-hand correction was "kill someone, then jump toward and airthrow as the next guy came in" (against Sentinel).
- How: Wolverine (the report says "MvC Wolverine", read as the adamantium version) air `F or B + HP` while the opponent has just been caught by a Thanos capture assist, or while the opponent's next fighter is coming in after a KO.
- Sources: SRK thread 45903 (System_1 2008-08-13, Augmint 2008-08-14, Mike_Z 2008-08-19 and 2008-08-20). System_1 could not reproduce it in a half hour of training.
- Versions in the sources: not stated (a video is linked).
- Cause: found in part for the freeze (round 5). The air throw (`src/s_pl07.c:3403`, `jump_p_catch`) is held by `lw->hold_st`: it ends when the thrown fighter's `hold_renda_ck( em )` returns 1 or `em->renda_timer` runs down (`s_pl07.c:3418-3425`; `hold_renda_ck`, `src/pl_sub.c:1306-1315`, returns 1 at once when `vital_new == 0` or `vs_st >= VS_END_WAIT`). The release path is `pl_char_move( pl_w ) < 0 && lw->hold_st <= 0` (`s_pl07.c:3412`). It sticks in the throw's first frame, `jump_p_chase` (`src/s_pl07.c:3468-3480`): each tick it moves Wolverine halfway to the hold point (`catch_em_pos_set1`) and sets `cg_ctr` to 8 whenever the whole-number part of his position was not already the target's; when the hold point is a whole number (the victim's position plus an offset read from a per-victim table, `catch_pos_tbl[em->pl_type]`, `catch_em_pos_set`, `src/pl_dm.c:136`; a P2 hovering at an integer height) and he reaches it from the side nearer zero, his float stops one step short, the whole-number parts never match and the frame is held for ever, so the hold never reaches the leap that ends the throw. Round 5 showed the freeze with no assist at all, so the Thanos bubble is not needed; an incoming fighter is shut out by `nml_catch_ng_timer` (`catch_ck`, `src/hit.c:336-340`). The `cg_ctr` link is read from the code, not proven by a watch; that the offset is the victim's own would fit a hung Ryu freezing and a hung Zangief not, which no watch shows. Confidence: medium.
- In our build: yes, shown in round 5 without the Thanos assist: P2 hung in the air (`pos:` hover), Wolverine jumps and air-throws him (`6HP`, act 30) and both stay "suspended in the air Matrix-style" to the end of the pass (300 ticks and more): `cg_type` 8 on every tick, Wolverine halfway to the hold point and no nearer, the hold never reaching the leap (`catch_type` 1) that ends the throw in the controls. 4 of 4 connected throws froze, with or without the Thanos assist called 11 or 14 ticks after the jump, so the "after a Thanos capture assist" part is refuted. It holds on either side of the screen (Wolverine stuck at x 250, y 140 as at x -250, also with P2 hung 15 to either side) and stops at who is held: a Zangief hung in the same place is released (119 to 121 ticks of act 30, `routine_1` 0 at tick 161 to 173), and 104 natural throws (P2 jumping; a natural jump at the right side never threw) and 12 more with a placement released normally, so it is rare there. The cause is read in `jump_p_chase` (`src/s_pl07.c:3468`), not proven by a watch. The incoming-fighter route is shut by `nml_catch_ng_timer`: `catch_ck` (`src/hit.c`) refuses the entering fighter while it is set (29 from his entry, 0 at tick 256), and he is on the ground (landing at tick 238), where the air throw cannot take him (`catch_stance_ck`), when it ends.
- The mod today: the mod's 8 frames of auto guard for an incoming fighter (`pl_entry_land_ck`) and the counter-tag rules do not touch the throw. Nothing else.
- Fix idea: if it is the shared-field overwrite, the fix of `17-cable.md` (store the held fighter in the effect, release on a failed pair check) covers it; otherwise `jump_p_catch` could end the hold when `em->catch_w != pl_w`.
- Recommendation: **decide**: needs a test run (a Thanos Death Sphere assist, then the air throw; and the incoming-fighter case). Until then nothing can be fixed.

### 07-G4 623KK: a freeze makes him rise endlessly
- What happens: Joo: if the game freezes during Wolverine's 623KK, he "rises endlessly".
- How: Joo gives no way to freeze. Round 3 found the same rise with no freeze: the Fatal Claw (`623+KK`) with the work pool almost empty (2 or fewer free works).
- Sources: Joo's Unabridged MvC2 Data, system sheet, section Z item 68.
- Versions in the sources: not stated.
- Cause: `623+KK` is the Fatal Claw (`com_fatal`, `s_pl07.c:35`, and the same in `s_pl39.c`), not the Tornado Claw. In `fatal_jump` (`s_pl07.c:2582`) the jump ends and `shl07_02_set` is called for the slash's effect; `fatal_jump` goes on whether it made one or not. `shl07_02_set` makes nothing when `work_rest_cnt <= 2` (`src/shl07_02.c:17`), and only the effect sets `timer1` (`shl07_02.c:102`). `fatal_slash` (`s_pl07.c:2605`) leaves only when `timer1` is set, so with no effect he never starts to fall and keeps rising at the jump's speed divided by 16, with `delay_timer` and `hyper_bg_tm` refreshed each frame, until the pass ends. Confidence: high (seen in a run). What fills the pool in a game is not found.
- In our build: yes, when 2 or fewer works are free as the slash starts (round 3 filled the pool with the test harness, not with a game move; with 4 or more free works the Fatal Claw lands and hits). A DHC out of the slash was not run.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **decide**: it needs an almost empty work pool, and no game move is known that empties it; close it unless the user knows one.

## Unblockables and guard breaks

None documented. (Berserker Claw X's OTG hits are called unblockable by one guide: an OTG hit on a downed fighter cannot be guarded by design. Dropped.)

## Infinites and loops

### 07-I1 Berserker Charge: 5HP and dash loop
- Loop: wiki: "In Berserker Charge, this can be looped with dashes for an extremely damaging combo." Hayato FAQ: "The Berserker Rage speeds him ... and grants him an infinite, but it's rare you'll actually see it." SRK thread 2003-01-27: "Speedup infinite into snapback". Repeating part: 5HP, dash, 5HP, dash. Both versions have the speed-up (`speed_up_timer = 480`, `src/s_pl07.c:2714-2716`).
- Conditions: Berserker Charge active (8 seconds); not stated otherwise.
- Sources: SuperCombo wiki (Wolverine, Claw); GameFAQs 57829 (Hayato FAQ, b0x0rzkirb0); SRK thread #26 TS 2003-01-27.
- What ends it in the original: the timer, or the dizzy (the wiki says he "accumulates double the undizzy with all of his normals").
- Against PDS: 5HP repeats as the same move, so the third repeat is the last at full property and each repeat deals 80% of the use before. The Charge is on PDS's list of installs (`PDS_INST_WOLVERINE_CHARGE`, `src/pl_pds.c:195`) but not in the exempt list (`pds_exempt_installs`, `pl_pds.c:56`; only Hayato's field is there), so the Charge gives it nothing extra. About 7 uses and the opponent is freed.
- Recommendation: **covered**: PDS ends it by about the 7th 5HP.

### 07-I2 Arcade Wolverine's MP loop (corner)
- Loop: Joo "Arcade Wolverine08": `中Ｐ＊Ｎ`, MP repeated N times. Pattern 218.
- Conditions: corner, a light character, after the limiter.
- Sources: Joo's loop table.
- What ends it in the original: nothing stated; dizzy.
- Against PDS: one move repeated (standing MP), so it follows the 7-use rule. The 2-hit MP (`pl07_at_stand_mp_2`) counts as one use of one move.
- Recommendation: **covered**: PDS ends it.

### 07-I3 FAQ infinite 1 (both versions)
- Loop: `PP, LK(OTG), MP, MP, Down+HP(LP, MP, MP, Down+HP)`. Repeating part: LP, MP, MP, Down+HP.
- Conditions: not stated ("Both" is read as both Wolverines).
- Sources: FAQ (Will Moose 2001).
- What ends it in the original: nothing stated.
- Against PDS: LP, MP, d.HP repeat, so each reaches its 4th use on the 4th pass; the MP twice a pass reaches its 4th use on the 2nd pass, so the opponent loses hit stun on that move first. Reverse beat only allows each normal once a string, so the loop needs the d.HP (a launcher or knockdown) to start a new string.
- Recommendation: **covered**.

### 07-I4 FAQ infinite 2 ("Metal")
- Loop: `PP, LK(OTG)(MP, MP, MP, MP)`. Repeating part: MP four times.
- Conditions: "(Metal)" is not defined by the FAQ (read as the adamantium version).
- Sources: FAQ (Will Moose 2001).
- What ends it in the original: nothing stated.
- Against PDS: standing MP repeated is the same as 07-I2.
- Recommendation: **covered**.

### 07-I5 Berserker Barrage and drones: block-stun trap
- Loop: "attack a few times while calling drones, and do a mashed berserker barrage. Then you repeat it. The drones cover the recovery of the barrage." (Sentinel drones with Wolverine).
- Conditions: guard, with Sentinel drones as the assist; "the only escapes are alpha counters and well timed guard cancels".
- Sources: SRK thread (srk-2, Deathfist 2012-12-24).
- What ends it in the original: an Alpha Counter or a guard cancel.
- Against PDS: PDS counts only unguarded hits (`pl_pds_on_hit` is reached from the hit branch, `src/pl_dmg.c:281`), so a block-stun loop is not limited by it. The mod's guard rules do not touch it either; the Red Pushblock (a gauge level) and the PBGC frames give the defender ways out.
- Recommendation: **keep**: a guard trap that costs the attacker his assist and has an escape in the mod; no code fault.

### 07-I6 `S.LP, S.LP, S.LP, C.HP` in a corner
- Loop: `S. LP, S. LP, S. LP, C. HP (Can be an infinite combo in a corner)`; the guide gives no repeating part and no test. Which Wolverine it means is not stated.
- Conditions: corner.
- Sources: GameFAQs 9129 TBui (line 244, combo 2).
- What ends it in the original: not stated.
- Against PDS: S.LP is three counted uses a pass (each press is a new action, `pl_pds_move_start`), so its 4th use comes in the 2nd pass; C.HP once a pass. The loop ends by about the 3rd pass. Reverse beat does not allow an S.LP into the same S.LP in one string, so the repeats need separate strings.
- Recommendation: **covered**: PDS ends it; the claim is a one-line remark with no recipe.

## Quirks

### 07-Q1 Berserker Barrage's slash outlives a cancel
- What happens: Berserker Barrage can be cancelled before the hit, and its slash still comes out and hits. Joo: "if you know it you can get an extremely long hit-stun". It is the only move with a circle in Joo's "comes out even if cancelled" cancel table.
- How: cancel the Barrage (into a hyper) before its hit; both versions.
- Sources: Joo's data, cancel table and combo pattern 23.
- Versions in the sources: not stated.
- Cause: the hit is not on Wolverine's body but on two effect works. `barrage_start` calls `shl07_00_set( pl_w, 0 )` (`src/s_pl07.c:1883`) and `barrage_move` makes the next ones (`1927`). `shl07_00_init` copies his position once (`src/shl07_00.c:60`) and never looks at `master_w` again; `shl07_00_move` only runs the animation and `hit_work_set` (`shl07_00.c:76-83`). So a cancel does not end the slash. Confidence: high for the survival of the slash; the long hit stun is not traced.
- In our build: yes.
- The mod today: nothing (the slash counts as one use of Barrage for PDS through its pool owner, `pl_pds_work_alloc`).
- Fix idea: none needed.
- Recommendation: **keep**: a technique players use; it does no harm to the other side.

### 07-Q2 Bone Tornado Claw at the screen edge returns to neutral
- What happens: at the edge Arcade Wolverine's 623PP differs from Wolverine's: with no hit, pressing the lever or a button early returns him to neutral.
- How: Joo gives no steps beyond the above.
- Sources: Joo system sheet, section I item 18.
- Versions in the sources: bone.
- Cause: not found. `tornado_*` in `s_pl39.c:1315-1495` has no wall test; the difference with `s_pl07.c` is the air entry (`pl_w->pl_stance != STANCE_AIR`, `s_pl39.c:1311`). Confidence: not found.
- In our build: unknown.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: nothing shown to be wrong; revisit only if the user can name a case.

## Port-only

None documented.
