# Zangief (01)

[9 items kept, 22 dropped as ordinary move properties, system items, pointers or false/vague claims. Sources: see ../sources.md]

## Glitches

### 01-G1 Ice Metal glitch (snapback on a held Mecha Zangief makes him invisible)
- What happens: Mecha Zangief turns invisible and stays so until his second standing frame, or until another Zangief SPD makes him visible again. Low attacks miss him and normal throws do not work on him; command throws do.
- How: Iceman (ground punch throw) or Magneto (ground or air punch throw) throws Mecha Zangief; while he is still frozen in the throw, snapback him (assist 2 in the FAQ).
- Sources: FAQ (Will Moose 2001, "Ice Metal Glitch", the guide writes "Metal Zangeif"); GameFAQs 7603 Kao Megura ("Mega Zangief"); EventHubs 2021 video report ("Invisible Iron Zangief"); `code-flint.md` "Ice Metal glitch".
- Versions in the sources: not stated.
- Cause: `pl_damage` (`src/pl_dmg.c`): a hit on a fighter with `armor_flag` set takes the armour branch, and if the fighter is held (`routine_1 == PL_CAUGHT`) it is put back to stand or jump (`pl_stand_ret` / `pl_jump_ret`) there. But a held victim cannot be hit: Iceman's and Magneto's throws leave `catch_type` 0, and `pl_move_fight` sets `dm_flag` to 0 for a `PL_CAUGHT` fighter with `catch_type` 0 on every frame (`pl_move_fight`, `src/pl_main.c`), so no snapback reaches `pl_damage` during the hold. After the throw (`routine_1` 3) a hit does reach it, and the armour took it without ending the reaction he was in: he was hidden by the last step of `dm_snap_move` (SYS-G12). A catch that leaves `catch_type` nonzero does not get that protection: Venom's web throw sets `catch_type` 6 (`pls0e_04_grab_init`, `src/pls0e_04.c`), so any hit, not only a snapback, reaches `pl_damage` while the web holds him, and the armour branch puts him back to `routine_1` 0 there. `pls0e_04_mash` (`src/pls0e_04.c`) then kept writing `disp_flag` 0 until its timer ended, so he was free and invisible for that time. Confidence: high (traced).
- In our build: fixed (F6); it was shown in round 5 on 09-G1 (Iceman, the left wall), and Venom's web hid him for its own time. No `BUILD_DATE` block on this path. Iceman's and Magneto's holds keep `dm_flag` 0 and `catch_type` 0 on every held tick (`pl_move_fight`, `src/pl_main.c`), so a snapback cannot reach him in them. With `routine_1` forced to 2 after the hold the armour branch frees him 20 to 27 ticks early but he stays visible, and a forced `disp_flag` 0 alone does not make low attacks miss. Of the holds only Venom's web hid him: the assist's hit lands in the web's hold (`GUARDTRACE armor ... via=flag`), he goes to `routine_1` 0, act 0, armoured and free, and `disp_flag` stayed 0 for the 22 ticks to the web's end (round 4); the hit has to come after the web has set `catch_type` 6. Venom's c.LK pressed in that window hits him (round 5), so the FAQ's "low attacks miss him" does not show. The game's CPU as Iceman or Magneto never throws him. No GIF: the web already hides him in the control.
- The mod today: fixed, see [SYS-G12](../system.md); Venom's web ends when his armour takes a hit in it. The mod's rule that a held fighter cannot counter-tag does not touch it.
- Fix idea: done (F6), in another way. It was: in `pl_damage`, do not take the armour branch for a snapback hit on a `PL_CAUGHT` fighter, or end the thrower's hold in that branch (release `catch_w` and the effects); restore the colour and `disp_flag` there. Touches every armoured fighter (Juggernaut, Colossus, SonSon's armour, Mecha Zangief).
- Recommendation: **fix**: a real state bug with several independent reports. A test run (log `disp_flag`, `alpha`, palette of Zangief and the `pls09_05` effect) is needed to find the invisibility itself; round 4 found it only for the web route, and only for the web's own time.

### 01-G2 Final Atomic Buster and Ultimate Atomic Buster: last grab lost, Zangief falls below the ground (Joo's "Zangief bug")
- What happens: if the opponent is lost just before the last grab (levels 1 and 3), Zangief falls below the ground and never returns. His input is not disabled.
- How: the opponent leaves the grab height before the last catch. Joo gives no recipe. Joo also names a "Zangief bug" (Law of Plants goes underground with it; the hit victim moves wildly); it may be the same cause.
- Sources: Joo (item 57 and the "recurring named glitches" note); `digest/system.md` "Zangief bug".
- Versions in the sources: not stated.
- Cause: `fab_g_catch` and `uab_g_catch` (`src/s_pl01.c`) move Zangief by his own speed and gravity every frame (`pos.y += spd.y; spd.y += acc.y`) and left only when `em->pos.y - pl_w->pos.y - 8 < -32` holds for `em = catch_w`. There was no floor test, no timer and no test that `em` is still the held fighter. If the opponent never meets the height condition (it was moved, tagged, freed or hit away), Zangief kept falling. `fab_grab` re-arms `catch_flag`, `catch_ng_timer`, `delay_timer` each frame, so nothing else ends the state. Confidence: medium (the missing exit is read; the way the victim gets lost is not proven).
- In our build: fixed (F17); the test was forced. Before, the effect existed once the victim stayed above Zangief (round 5, `set:348:p2.pos_y:3000:0` every tick from the grab, `set:360:...` for the Ultimate Atomic Buster): `fab_g_catch`'s exit test never passes, `routine_3` stays 8 and Zangief falls without end (y -84685 at tick 900); a write of 1 to 20 ticks lets the victim drop past him and he lands; no natural route in rounds 5 and 6: the victim of both Busters is in `dm_no` 2 and `PL_CAUGHT` from the catch to the last slam, so he cannot air tech (`caught_blow_fly` runs `pl_pds_tech_fly_ck` only for `dm_no != 2`, `src/pl_main.c`; `pl_pds_tech_init_caught` leaves `air_tech` 0, `src/pl_pds.c`) and the CPU as P2 never acts in the hold; the up-throw's height is fixed by the throw's hit row, and natural victims (Storm, Cable, Hulk, Chun-Li, Sentinel, Thanos, Iron Man, Doom) are 750 to 1246 high at the step and always fall past him; a throw at the wall does not start the mod's wall splat (`pl_wall_splat_on_catch_release`, `src/pl_bounce.c`); a DHC out of the Buster puts Zangief on the floor at once; P2's assist called in the hold does nothing, and the victim's `dm_flag` is 0 from the catch to the last slam (rounds 1 to 4). A victim who jumps before the grab (a jump at tick 30 to 52 after the input) is caught in the air or on the way down and thrown as from the ground. No `BUILD_DATE` block in `s_pl01.c`.
- The mod today: on the floor both steps end the grab (`ab_g_lost`, `src/s_pl01.c`): he lands and is free 19 ticks later. The victim of the up-throw (`catch_type` 17) cannot be hit by an assist or a DHC: `caught_blow` (`src/pl_main.c`) keeps his `catch_ng_timer` up.
- Fix idea (done, with the floor test alone): in `fab_g_catch` and `uab_g_catch`, end the move (`routine_3` to the fall step, or `pl_jump_ret`) when `pl_land_ck( pl_w )` is true or `em->routine_1 != PL_CAUGHT` or a short timer runs out. Touches only these two hypers.
- Recommendation: **fix**: Zangief ends up stuck under the floor; the fix is two lines.

## Unblockables and guard breaks

### 01-U1 Guard break into Zangief's A-type assist
- What happens: jump in with a light, let the opponent fall into the Zangief alpha assist, and they are "broke".
- How: "jumping light, let them fall into Zangief A-Type assist, then whatever you want."
- Sources: SuperCombo wiki (Zangief, section 3).
- Versions in the sources: not stated.
- Cause: the one-air-action rule: after an air block the defender could not block again in that normal jump (`code-jasper.md`, "Unfly"). Confidence: high.
- In our build: no. `jump_guard_ck` (`src/pl_act.c:1041-1045`) always returns 1.
- The mod today: "No limit of one air guard per normal jump" (system.md, Guard).
- Fix idea: none.
- Recommendation: **covered**.

## Infinites and loops

### 01-I1 FAQ Infinite 1: HK, PP, (LP, HK, PP)
- Loop: "HK, PP, (LP, HK, PP)" (FAQ, Zangief, Infinite 1); repeating part: s.LP, s.HK, then the Lariat (PP).
- Conditions: not stated; the same loop is known against a cornered opponent (see 01-I2).
- Sources: FAQ (Will Moose 2001).
- What ends it in the original: nothing stated; only dizzy.
- Against PDS: three moves repeat: s.LP and s.HK (counted per hit row) and the Lariat (counted per `pl_sp_type`, `pl_pds_on_hit`). Each has 3 free uses; the 4th loop cuts the hit stun to 3/4, the 5th to 1/2, the 6th to 1/4, the 7th ends grounded hit stun at once, so the next s.LP no longer links; the 22nd use deals 1% and frees the opponent. The chain also has to pass reverse beat (each normal once per string; the Lariat opens a new string).
- Recommendation: **covered**: PDS stops it by about the 7th loop. Mecha Zangief is not exempt (`pds_exempt_installs` lists only Hayato's field).

### 01-I2 Double Lariat infinite (corner, also Mecha Zangief)
- Loop: "Opponent in corner. Stand close. s.Roundhouse [2 hit] XX Double Lariat (move forward) [4 hit], s.Jab > s.Roundhouse [1 hit] XX Double Lariat (move forward) [4 hit], ..." Repeating part: s.Jab > s.Roundhouse, Double Lariat.
- Conditions: opponent in the corner, stand close; Mecha Zangief has the same entry.
- Sources: GameFAQs 8167 afroshouji (Zangief and Mecha Zangief); same loop as 01-I1.
- What ends it in the original: not stated.
- Against PDS: as 01-I1. The Lariat's four hits count as one use; its push and the corner keep the opponent in range, but the hit stun cuts and the end of grounded hit stun come at the 4th to 7th loop.
- Recommendation: **covered**.

## Quirks

### 01-Q1 Mecha Zangief stays Mecha through a tag and as an assist
- What happens: once Zangief is in Mecha form he stays in it when he is tagged out and called back, in assist form too: "both extra vulnerable and extra unstoppable". Mecha cannot block.
- How: Iron Body (b, d, db + LK), then tag or call him as an assist.
- Sources: SuperCombo wiki (Zangief, Mech Gief, Assists).
- Versions in the sources: not stated.
- Cause: `pl_change_out` (`src/pl_sub.c:457-489`) does not clear `armor_flag`; only the round start does (`src/pl_sub.c:390`). Confidence: high.
- In our build: yes.
- The mod today: PDS lists `PDS_INST_ZANGIEF_MECHA` as an install but does not exempt it.
- Fix idea: none.
- Recommendation: **keep**: a deliberate-looking rule that players use and that costs Zangief his block.

### 01-Q2 Lariat, Quick Lariat and Screw Pile Driver repeat in a super jump ("ghetto fly", TK Lariat x N)
- What happens: in a super jump Zangief may use the air Lariat, the air Quick Lariat and the air Screw Pile Driver again and again, hovering and building meter; a whiffed air SPD keeps the super jump state.
- How: super jump, sjHK xx SPD (whiffed), repeat; or TK Lariat x N.
- Sources: SuperCombo wiki (Zangief, Beginner Overview, Build Meter).
- Versions in the sources: not stated.
- Cause: `lariat_ck`, `qlariat_ck` and `screw_ck` (`src/s_pl01.c:177-181, 202-206, 273-276`) count `jump_com_cnt` only when `sjump_flag` is clear. Whether a whiff keeps the hover is read only from `pl_jump_ret2` (`src/pl_act.c:114-124`, which keeps `sjump_flag`). Confidence: high for the missing limit, low for the hover.
- In our build: yes.
- The mod today: nothing. Super Hop and PDS aside, the Lariat repeats lose damage and properties after three free uses in one combo.
- Fix idea: none.
- Recommendation: **keep**: the same rule as Ryu's air Hadouken; meter building only.

### 01-Q3 Missed Aerial Russian Slam gives him a fresh normal jump
- What happens: after a miss Zangief falls in a normal jump with new attacks: he can attack, SPD or Lariat on the way down. Also true for Mecha Zangief.
- How: f, d, df + K, miss.
- Sources: GameFAQs 7603 Kao Megura (a "glitch", twice).
- Versions in the sources: not stated.
- Cause: the move starts on the ground and its jump is a new one: `russian_jump` (`src/s_pl01.c:3079-3087`) writes `jump_atk_cnt = JATK_ONE` and `pl_air_set` (`src/pl_act.c:1435-1445`) clears `jump_com_cnt`; a miss ends in `pl_jump_ret` (`:3098`). Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: it is the move's own jump, not a state left over.

### 01-Q4 A DHC out of a hold throws the opponent off
- What happens: Zangief's throw assist or SPD, delayed into a DHC while the opponent is held, "throws off" the opponent. Probably the same if the character is changed by other means while holding.
- How: Zangief throw assist, hold, DHC by delay.
- Sources: Joo (item 56, "the same family as Guile's air HC").
- Versions in the sources: not stated.
- Cause: `change_hyper` (`src/pl_team.c:477-483`) calls `catch_ko_ck` (`src/pl_dmg.c:2525-2534`), which runs `dm_ko_set3` (`:2258-2272`) on a victim whose `catch_type` is 0 or 13: a launch (`dm_no` 22, `recover_ng_flag` 1). Confidence: high.
- In our build: yes.
- The mod today: PDS leaves holds as they are.
- Fix idea: none.
- Recommendation: **keep**: the rule "a thrower knocked out lets go" applied to a DHC; the victim is launched with no air recovery.

## Port-only

None documented.

## Dropped (for the record)

Ordinary move properties: Super Armor that some chains beat (the author says he is not sure it is a glitch; the armour is `armor_set`, `src/pl_dmg.c:2729`); no Mecha form if hit during the Iron Body start (a hit interrupts the move); the dash (PP is the Lariat, a full dash ends in a whiffed throw); the Dash Tsukami Nage replacing a combo; the zero-damage Final Atomic Buster in Joo's five-level combo; "sneaky FAB DHC" from an instant air super; the abnormal hurtbox and the mashable list (Joo, numbers only); the non-techable Piledriver; the cross-up on his gamma assist and 5MK; Screw Pile Driver as a designed unblockable. Super starts that "do not force a block" (Joo's DHC table lists Zangief 42684+PP/KK) and "randomly unblockable THC" (SRK 14340, named only): FAB is a running command throw (`fab_run`, `src/s_pl01.c:2571-2624`), a throw is not blocked, and no code for a "forced block" was found. Repeat of the Final Atomic Buster if the opponent does not roll (costs a gauge level each time, not a loop). Unclear: "grappled, then cannot be hit" (GameFAQs 22636), Joo's Zangief re-pickup tab. Items of other characters with Zangief as the victim: Anakaris, Cyclops, Spiral and Rogue loops that use Zangief's assists; Gambit's Kinetic Card; Dhalsim's Yoga Inferno; SonSon's Kingin no Hisago; Omega Red's DHC out of the Smasher into Zangief (SRK, one post); the Thanos/Wolverine suspended-in-air report (SRK, Tokyo Breakfast team).
