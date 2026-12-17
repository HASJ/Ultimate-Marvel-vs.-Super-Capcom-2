# Amingo (15)

[11 items kept, 13 dropped as ordinary move properties or false claims. Sources: see ../sources.md]

Move names: Daichi no Kodomo (Baby Cactus, QCF+K seed that strikes; QCB+K seed that seizes), Midori no Kanki (QCB+P), Kaze no Sakebi (QCF+P, "Rushing Ball" or "Wind's Cry", ground or air), Taiyou no Megumi (hyper, QCF+KK, "Sun's Blessing"), Shokubutsu no Okite (hyper, QCB+PP, "Law of Vegetation" or "Law of Plants"). Inputs from `com_*` in `src/s_pl15.c:31-36`.

Dropped (count 13): "negative damage" in Dreamcast training mode when s.HP hits Zangief with hyper armour on during his running suplex (GameFAQs 12835, the author is unsure whether it heals him): no code path gives a negative hit, since `dm_calc` floors every hit at 1 (`src/pl_dmg.c:588`) and the armour branch of `pl_damage` returns before any damage is taken (`:317-327`), so it is probably the training damage readout; the flower arm that "cannot be destroyed" (`shl15_02_init` gives it `dm_flag = 0`, `src/shl15_02.c`: a design choice, it has no hurtbox); Law of Vegetation standing still while it reaches (`okite_reach_wait`, a 120 frame wait, `src/s_pl15.c:1411`); Law of Vegetation or Sun's Blessing cancelling into another character's super (an ordinary DHC); the Jumping Roundhouse "paralysis" (a multi-hit); "Child of the Earth is a separate object" (a program note, not a bug); Gift of the Sun "ends on a counter" (a timer); the down limiter notes (system item, no Amingo-specific cause); the "Amingo link on a mutual hit" (Joo, one loop, no recipe); the Felicia balloon with Amingo's assist (Felicia's move); Law of Plants not scrolling the screen (`scr_excep_set`, `src/s_pl15.c:1492`, on purpose); the 2HP and 3HP "second hit unblockable" (the wiki table is copy-pasted: both rows are `A_NOM`, `data/hit_dt15.c` rows 08 and 07); the Baby Cactus Grab "2 seconds without guard" (see Unblockables).

## Glitches

### 15-G1 Law of Plants underground with the "Zangief bug"
- What happens: Joo says Law of Plants "can be used with the Zangief bug to go underground"; the victim moves wildly left and right.
- How: Law of Plants combined with the Zangief bug (Joo gives no recipe; the Zangief bug is the family where a grab target is lost just before the last grab and the grabber sinks below the floor).
- Sources: Joo system sheet 2 item 43 (digest `15-amingo.md`); system digest "Amingo bug" and "Zangief bug".
- Versions in the sources: not stated.
- Cause: candidate only. `okite_catch_pull`, `okite_catch_fly` and `okite_catch_hit` (`src/s_pl15.c:1457-1530`) move and test `pl_w->catch_w` every frame without checking that the victim is still held (`em_w->catch_pair.w == ew`). The seed of the other grab does check it (`shl15_01_hold`, `src/shl15_01.c:244`). If the victim leaves the hold (KO, tag, a hit by a partner) while Amingo's routine goes on, `catch_pos_set` and the speed set in `okite_catch_pull` act on a fighter that is not his captive. Confidence: low (not found, no recipe, the link is unproven).
- In our build: not reproduced (rounds 1 to 6): Law of Plants never went below the floor (Amingo's `pos_y` is 0 in every job). The lost-victim route (`okite_catch_*` acting on a victim who is gone) is never reached by play: the CPU as P2 never leaves the hold (6 seeds), his tag cannot be forced (`pl_main.c:277` clears `change_req` every tick) and P2's assist does not interrupt the hyper. With Zangief's assist, or his Final Atomic Buster DHC'd into Law of Plants, either Amingo takes the victim as normal or Zangief's throw takes him first and Amingo's reach waits its 120 ticks in empty air and ends; a DHC out of the hold lets the victim go, ending him idle. Round 6 (about 730 natural passes) pressed the DHC out of every tick of Zangief's Final and Ultimate Atomic Buster into Law of Plants and the other way round, with a victim killed in the hold, in the corner and with Thanos as the victim: the DHC is read, the victim is let go or thrown, and nobody goes below the floor (Amingo's and Zangief's `pos_y` never below 0, the victim's lowest y is -42); the sink the route needs (Zangief's `routine_3` 8 with `pos_y` falling, 01-G2) never occurs without forcing, so no DHC was pressed from a sunk Zangief. Forced (the victim's `routine_1`, `catch_type` and `act_st` 0, or `be_flag` 0) the victim hangs in the air state (y 274, `disp_flag` flickering) while Amingo finishes: not Joo's "moves wildly left and right, underground". The Dreamcast build has this code unchanged; the mod forbids a counter-tag during a capture (system.md "Counter-tag"), which closes one way to lose the victim.
- The mod today: nothing for the grab itself.
- Fix idea: in `okite_catch_*` end the catch (go to `okite_catch_end`) when `catch_w->catch_pair.w != pl_w` or the victim has no vital. Touches only `s_pl15.c`.
- Recommendation: **decide**: Joo's claim has no recipe; it needs a test run (Law of Plants with a victim whose partner is hit by an assist during the hold) before any fix.

### 15-G2 "Amingo bug" (named family, shown on Cyclops)
- What happens: Joo's name for a bug that is described only for Cyclops: the rising uppercut (623 attack) ends on touching the ground, but if it never touches it keeps falling forever. The same name appears for Gambit's Cajun Strike gaining a card hit attribute and for Law of Plants above. Amingo himself does nothing in it.
- How: no recipe in the notes.
- Sources: Joo system sheet 2 items 9, 43, 60; joo-skill-combo lines 24, 324, 429, 520.
- Versions in the sources: not stated.
- Cause: not found for Amingo. The Cyclops case belongs to the Cyclops page (`06-cyclops.md`). Confidence: not found.
- In our build: not reproduced (rounds 1 to 5, 6 round-5 attempts; no recipe of its own): it is Cyclops's rising kick of 06-G3 (Amingo has no part in it), whose endless fall exists only forced (round 5). With Amingo as Cyclops's partner and assist (all three types, the assist before or after the kick), as P2 or as the CPU, and with P1's assist finishing P2 at six moments around the kick (the landing at tick 194 to 221, later than the control's because the KO slow motion stretches the kick), Cyclops rises, falls and lands at y 0 in act 0 every time and leaves the rise through mark 3. Amingo's hyper only throws him as it throws anyone.
- The mod today: nothing.
- Fix idea: none from this page.
- Recommendation: **decide**: settled by the Cyclops page; nothing to do on Amingo.

### 15-G3 Barrel state: Amingo's normals and 214P do damage 0
- What happens: in Joo's barrel-induced "low-altitude bug" state, Amingo's light and heavy kicks, light punch and crouching variants do damage 0, 214P (Midori no Kanki) does 0, and 3HP does not hit.
- How: the barrel (樽) state; the notes give no entry. The state is the low-altitude bug of Joo's sheet 013 and 016.
- Sources: joo-skill-combo sheets 013 and 016 (lines 107-111, 140).
- Versions in the sources: not stated.
- Cause: not found. The damage comes from the hit row (`data/hit_dt15.c`), which is not zero for these moves, so the 0 must come from the victim's state (a state that reads damage as 0). Confidence: not found.
- In our build: not reproduced (rounds 3 to 5, 7 round-5 attempts): the state could be built in pieces (a tagged-out fighter held on the field as a support, a barrel hit on the point, Amingo raised by forced `ground_y`, `pos_y` or `float_flag`) and in none of them did 214+LP, 2+LK, 6+HK or 5+LP do damage 0: 18, 5, 14 and 5 as in the control (214+LP 18 at altitude 25 and 14 at 60, where the leap lands lower). The damage comes from the hit row (`data/hit_dt15.c`), which is not zero, and `dm_calc` floors every hit at 1 (`src/pl_dmg.c:550-611`), so the 0 would have to come from the victim's state; the one state this port can show of the barrel (the barrel victim after release, with `catch_type` 15 left set, and a support on the field) changes none of Amingo's damage. The state is a property of the barrel victim, not of Amingo.
- The mod today: nothing.
- Fix idea: none until the barrel state is understood; if it is on the victim (a state that clears damage), it is a system fix.
- Recommendation: **decide**: it is the barrel's glitch (check the page of the character whose move is the barrel); no Amingo change.

## Unblockables and guard breaks

None kept. Two claims were checked and dropped:
- Baby Cactus Grab "unblockable, cannot block for 2 seconds" (GameFAQs 14001 bahmat): the seed that seizes is blockable. `shl15_01_t0_jump` turns a guarded hit into a bounce-off (`HR_GUARD`, `src/shl15_01.c:192`) and seizes only a grounded opponent that is in hit stun (`pl_sp_catch_ck`, `src/pl_act.c:942`). The two seconds are the hold (`timer0 = 30`, line 211) and the throw-off (row 30, `A_GUARD_NG`, `data/hit_dt15.c`): an ordinary capture.
- 2HP and 3HP second hit: both rows are `A_NOM` (`data/hit_dt15.c`), so guardable.

## Infinites and loops

### 15-I1 Corner trip and Rushing Ball (LP) loop
- Loop: gf-I (Gophn 7457): "in the corner do trip, then Rushing Ball (LP) followed by standing light kick, then Rushing Ball (LP), repeat"; repeating part: Rushing Ball (LP), standing LK.
- Conditions: opponent in the corner. The trip is a ducking Roundhouse (same guide). The move is an air or ground Kaze no Sakebi. Assist, flight, air dash: not stated.
- Sources: gf-I-infinites 7457 Gophn, Amingo FAQ v3.00.
- What ends it in the original: nothing stated.
- Against PDS: both repeating moves count. `pl_pds_on_hit` keys Kaze no Sakebi by its special type, all strengths together, and st.LK by its hit row; each is one use per loop, so the 4th use loses properties, the 7th is freed. The combo does not end between repeats, so the count is not cleared.
- Recommendation: **covered**: PDS ends it by the 7th loop.

### 15-I2 Corner hop and Rushing Ball (LP) loop
- Loop: gf-I (Gophn 7457): "in the corner, hop and do Rushing Ball (LP) before landing, then before landing LK, LP, (landed) hold up to hop then press LK, Rushing Ball (LP), then repeat"; repeating part: hop, Rushing Ball (LP), LK, LP, hop, LK, Rushing Ball (LP).
- Conditions: opponent in the corner; hops. The air Kaze is limited to once a jump (`jump_com_cnt`, `kaze_ck`, `src/s_pl15.c:179-181`).
- Sources: gf-I-infinites 7457 Gophn.
- What ends it in the original: nothing stated.
- Against PDS: Kaze no Sakebi is used twice a loop, LK twice, LP once, so the 7th use comes in the 4th loop. Reverse beat lets each normal be used once a string, and landing starts a new string, which does not clear PDS.
- Recommendation: **covered**: PDS ends it within about 4 loops.

### 15-I3 Corner loop against Colossus, Sentinel, Mega Man, Roll and Servbot
- Loop: wiki: `5HK, (j.LP, qcf+LP, pause, j.LK, j.LP, land) X n`; repeating part in the parentheses. Also the zachd.com videos (four Amingo entries, one by Mapster007, content unseen) and a Thanos bubble set-up that pushes the opponent into the corner.
- Conditions: corner, and only those five opponents (the wiki gives no reason; the size or weight of their hurtbox is the likely one: not checked).
- Sources: SuperCombo wiki "Amingo" Infinite; web-community zachd.com.
- What ends it in the original: the opponent dying or the player dropping it.
- Against PDS: j.LP is used twice a loop, so its 7th use comes in the 4th loop (it loses its hit stun from the 4th use); Kaze no Sakebi and j.LK are freed at the 7th loop. The air Kaze is once a jump.
- Recommendation: **covered**: PDS ends it.

### 15-I4 Two FAQ infinites (Will Moose, 2001)
- Loop: "Infinite 1: (Down+LK(OTG), LP)"; "Infinite 2: j.LP(\/,/\, sj.LK, sj.LP, sj.LK, sj.MP)". The FAQ does not say which part repeats or on whom. The ARC combo FAQ (GameFAQs 8167 afroshouji) marks Amingo "no" for infinite or loop, so the sources disagree.
- Conditions: infinite 1 hits a downed opponent (OTG); infinite 2 is a super-jump chain.
- Sources: MvC2 glitches and infinites.txt lines 20-22, 235-239; gf-D-infinites 8167.
- What ends it in the original: not stated.
- Against PDS: infinite 1 repeats crouching LK and st.LP: 4th use cuts hit stun, 7th frees; the OTG hit on a downed opponent also loses its knockdown property first. Infinite 2 is a chain of different normals; reverse beat allows each once a string and a super jump chain does not reset PDS.
- Recommendation: **covered**: PDS ends both; no test needed unless the user wants the OTG loop timed.

### 15-I5 Corner c.HK, Onion Dash, s.LK loop
- Loop: `c.hk, inf.{lp Onion Dash, s.lk}`; repeating part: LP Onion Dash (Kaze no Sakebi, the Rushing Ball), s.LK.
- Conditions: corner; "must start within 1/3 screen away from the corner"; the timing is very tricky.
- Sources: GameFAQs 12835 Surreal (lines 1540-1545), not stated as tested.
- What ends it in the original: the player's timing.
- Against PDS: Kaze no Sakebi (one count for all strengths) and s.LK are one counted use each a pass: 3 free passes, then the hit stun is cut, and by about the 7th pass the opponent is free; the count is not cleared while the combo goes on. Not run.
- Recommendation: **covered**: PDS ends it.

### 15-I6 Air throw semi-infinite
- Loop: `c.lk, c.mk, inf.{sj.[lp, lk, mk, lk, mk, hp air throw], dash, df.hp}`; repeating part: the braces. "It's only a semi infinite since you can tech hit out of the throw." The guide adds that the air throw resets the combo counter.
- Conditions: the opponent must not tech hit out of the throw.
- Sources: GameFAQs 12835 Surreal (lines 1554-1559), not stated as tested.
- What ends it in the original: the opponent's tech hit out of the throw.
- Against PDS: LP, LK (twice), MK (twice) and HP air throw: LK and MK reach their 4th use in the 2nd pass; the throw is not counted. The guide's "resets the combo counter" is about the on-screen count; PDS clears only at `combo_reset` (`src/combo.c:113`), which `catch_hit_set` (`src/pl_dmg.c:2277`) does not call. If a test shows the count cleared at the throw, PDS would not bound this loop. Not run.
- Recommendation: **covered**: PDS ends it by the 3rd or 4th pass; one test run (the loop against the dummy, with `RBEAT_TRACE`) would confirm that the throw does not clear the count.

## Quirks

### 15-Q1 Baby Cactus (Child of the Earth) crosses up without turning
- What happens: a seed that passes the opponent does not turn, so the opponent faces the hit from behind: a cross-up. The wiki also says two can be out, that any move destroys them, and that the seed runs one screen before it goes dizzy.
- How: send a seed past an opponent.
- Sources: SuperCombo wiki "Cactus kids".
- Versions in the sources: not stated.
- Cause: `disp_dir` of the seed is set once in `shl15_01_init` and no routine of `src/shl15_01.c` ever sets it again; the seed moves by `spd.x` with its start sign (`shl15_01_open`, line 114-117). The number of seeds is held by `shot_cnt` (cap 2, `shl15_01_set` line 16, `daichi_catch_ck` line 134). Confidence: high.
- In our build: yes (no `BUILD_DATE` guard in these files).
- The mod today: the guard rules do not touch a cross-up from a shot; guard protection (`guard_prot_ck`) protects a defender whose first guarded hit was a cross-up, which a seed can start.
- Fix idea: none needed.
- Recommendation: **keep**: a deliberate mix-up the sources call a technique.

### 15-Q2 d.HK as a swap blow-off attacker
- What happens: changing the point character right after d.HK hits blows the victim up (Joo lists Amingo's d.HK with Magneto, Tron, Colossus, Psylocke and Hayato).
- How: tag out right after the hit.
- Sources: Joo system sheet 14 (line 463) and sheet 2 items 3 and 4; system digest "Locked hyper, then point-character change".
- Versions in the sources: not stated.
- Cause: not found for Amingo; it is the engine's point-change during a locked hit, a system item for the system page. Confidence: not found.
- In our build: not reproduced (rounds 2 to 5, 6 round-5 attempts): after Amingo's `2+HK` (hit at tick 80, the victim's `dm_no` 4 and a rise to y 38.6) no point change, forced early or natural, by either side, blows the victim up: TAG1, TAG2, either assist, a DHC and Amingo's `team_no` forced to 1 or 2 leave the 2+HK's ordinary knockdown (highest point 39), and the launches seen are the assists' own hits (y 392 to 1337). The blow-off of Joo's table needs the hits of a locked hyper after the change, and a normal like the 2+HK has none; with Amingo's own hyper out of the d.HK and a DHC into Strider the point change shortens the launch (highest point 100 against 606) instead of adding one.
- The mod today: counter-tag keeps the hit fighter in the combo (system.md "Counter-tag"); the attacker's own tag is unchanged.
- Fix idea: system page.
- Recommendation: **decide**: it belongs to the system-level item; no Amingo-specific change.

## Port-only

None documented.
