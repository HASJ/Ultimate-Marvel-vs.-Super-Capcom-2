# Game system (rules shared by all characters)

[35 items kept (28 entries and 7 port-only lines), 42 dropped as ordinary move properties, character-level items (they are on the character pages) or false claims. Sources: see ../sources.md]

Dropped, by group: a hit landed right after an assist's hit "cancelling the move stun" so that the assist hits again (GameFAQs 9003, Ken with Ryu's expansion assist: a multi-hit assist inside an ordinary combo, no engine fault shown); the leftover shrapnel of Magnetic Tempest dealing "a bunch of damage" as the next super of a DHC starts (GameFAQs 8016, the author's guess is a damage-scaling reset: `dm_calc` reads the hyper table by `hyper_chain_cnt` at each hit, `src/pl_dmg.c:555-558`, so the shots that outlive their owner, SYS-G3, hit at the new chain step, which is lower, not higher); Joo's named bug families (Venom, Amingo, Zangief, Counter, Chaos, Servbot, the "two-character" bug, character freezes and hangs: all on the character pages); rules that are facts of play, not bugs (assist calling limits, assist types, VA/VC, support states, OTG and dizzy numbers, triangle jump, pushblock rules); the claims the sources contradict (Jin's Blodia Vulcan on a super-jumping defender, "cross-up confusion", pushblock spam breaking the guard, pursuit hits unblockable by design); and the menu, save, unlock, network and training-mode items. The digest's rules, version and tournament lists are carried into the last four sections.

Our build is the Dreamcast USA disc (`TARGET_DC`, `BUILD_DATE=20000529`, `HOST_PORT`). The arcade (`BUILD_DATE=20000225`) is not built in this fork. Abyss-only items: ignored. Code line numbers are of main at 6bf8c5a6. Where a code note could not read the original binary, the confidence line says so.

## Glitches

### SYS-G1 Dead body (a knocked-out fighter is hit and juggled again)
- What happens: a KO'd fighter lying down is relaunched by any hit and stays hittable. Each landing restarts the 60-frame wait before the partner may enter, so the attacker can keep the corpse in the air and stall. The corpse takes no damage (vital 0).
- How: KO a fighter while a partner is alive, then hit the body on the frame it lands (the window is the landing frame, so the attacker must be on top of it; a wide body and a fast dash help; Magneto is the example). In round 3 the body took a second hit only while it had not reached the screen edge: a multi-hit hyper (Ryu's `236+PP`) that kills on its second hit hit the body again with its next hit, and the body went up with it; a body knocked toward the edge (a Shoryuken kill, Magneto's jab) was never hittable again. A beginner video (Filth Gnasty) uses dead-body juggles.
- Sources: SuperCombo System summary (soft ban); Evo 2024 Community Showcase rules; Fight Kingdom 2025 rules; wiki Getting_Started; FAQ (Grave Yard glitch is a different glitch, SYS-G2); Joo sheet 31 (Omega Red coil and Psy-Blade send a corpse straight up); code-jasper.
- Versions in the sources: not stated. The 2024 Collection patched Captain Commando's K-throw "continue after death" to 32 damage (zachd data_mashing).
- Cause: the KO branch of `pl_damage` (`src/pl_dmg.c:296-318`) turns a body in `STANCE_DOWN` into `STANCE_CROUCH` and gives it the knock-out blow again (`dm_no = 2`, `recover_timer = 10`). A living fighter that is hit while down goes through `dm_air` (`pl_dmg.c:1828-1848`), which sets `down_hit_flag = 0xff` so it cannot be hit again; the corpse never reaches `dm_air`. The lying-down protection in the `act_down` setup (`src/pl_act.c:1947-1962`: `catch_ng_timer = 2`, `dm_flag = 0`) is skipped when `ko_flag` is set. `act_down` (`src/pl_main.c:1432-1486`) then sets `timer0 = 60` again on every landing (only if a partner is alive and `be_cnt == 1`) and calls `combo_reset`. In the air the body is an ordinary juggle: `recover_ng_flag = 1` from `dm_ko_set` (`pl_dmg.c:2222`). The one protection it has is `dm_buttobi_move` (`src/pl_dm.c:300`): once the blow has put it on the screen edge (`wall_hit_flag`), `catch_ng_timer` is 2 and `dm_flag` 0 for the flight, the lying animation and the 60-frame wait, so only a body hit before it reaches the edge, or one that never flies there, can be hit again. Confidence: high for the mechanism (seen in a run); medium for the exact length of the hittable window.
- In our build: yes, shown in round 3 with the multi-hit hyper above (the combo counter reaches 3 after the KO). No `BUILD_DATE` block on this path.
- The mod today: nothing. PDS clears at every landing of the body (`combo_reset`, `src/combo.c:113-126` calls `pl_pds_combo_reset`), so it never accumulates on a corpse; the corpse takes 0 damage, so there is no cost to the attacker. `docs/balance/system.md` has no entry for KO'd fighters.
- Fix idea: in the `act_down` setup (`pl_act.c:1951-1958`) drop the `!ko_flag` test while a partner is alive (`vs_st < VS_END_WAIT`), so the corpse is untouchable from its landing frame like a living knockdown; or refuse the hit in the KO branch (`pl_damage`, `pl_dmg.c:296`) when `pl_stance == STANCE_DOWN && !vital_new` and a partner lives. Also keep `timer0` between relaunches, so the partner enters at most 60 frames after the first KO. Side effects: the last character's corpse (both partners dead, `vs_st >= VS_END_WAIT`) must stay hittable for the round-end scene; Akuma's `dm_no = 2` special case (`pl_dmg.c:350-352`) and `catch_ko_ck` blows (`pl_dmg.c:2287-2310`).
- Recommendation: **fix** (the user, 2026-12-16): 2 seconds (120 frames) after the KO the body can no longer be hit, while a partner is alive to come in (F3). The 2 seconds count from the KO and a relaunch does not restart them. The last character's body stays hittable for the round's end, as the fix idea says.

### SYS-G2 A fighter left standing at vital 0 (Graveyard, Slow Death, the dead Mega Man's Buster)
- What happens: a fighter reaches vital 0 without going into its knock-down, so it is never replaced. It stands, can act and can be hit; the round does not move on. The FAQ's Grave Yard glitch ("the killed character stays on screen for the rest of the game"), the Slow Death follow-up (tag the dead one out, kill the next the same way: very slow game, graphics vanish) and Mega Man's Buster firing after his death are all this state.
- How: the character-page glitches are Venom Web into B.B. Hood's Beautiful Memory (with Bison's Beta assist in the FAQ version), with the victim at low vital: the final Memory hits kill a fighter that the web effect has already freed (see SYS-G3).
- Sources: FAQ (Grave Yard glitch, lines 652-660); EventHubs 2025 and Neoseeker summaries (Venom and B.B. Hood, M. Bison, "alive at zero health"); code-garnet ("Graveyard", "Slow Death", "Mega Man glitch"). Character pages: `0e-G2`, `0e-G3`, `0e-G4`, `1c-G1`, `1f-G1`.
- Versions in the sources: Dreamcast and arcade.
- Cause: a KO is carried out only through the fighter's own `N_DOWN`: `act_down` (`src/pl_main.c:1432-1486`) calls `pl_appear_set` and sets `change_req = 2`, which `change_next` (`src/pl_team.c:952-986`) turns into the partner's entry. The KO bookkeeping (`ko_flag = 0xff`, `dm_ko_req`, KO effect) is done by `dm_life_take` and `catch_hit_set` (`src/pl_dmg.c:2449-2455`, `2281-2297`) and does not move the fighter into `N_DOWN`; that depends on the fighter being in `PL_DAMAGE` or `PL_CAUGHT` when the blow ends. Nothing looks at a `PL_NORM` fighter with `vital_new == 0`: `pl_change_ck` (`src/pl_com.c:1181-1235`) checks the partner's vital, not the point's; `sp_ok_common_ck` (`pl_com.c:1862-1884`) has no vital test, so the dead fighter can act and release a held Buster charge (`shl1c_01_set` reads `charge_lv`). The only other `vital_new <= 0` test in `pl_main.c` is `act_dizzy` (`:834`). Confidence: medium (traced statically; the victim reaching `PL_NORM` through the web effect is SYS-G3).
- In our build: yes, shown in round 3: Venom's Web, DHC into B.B. Hood's Beautiful Memory with the web let go before the last hit; P2 (8 vitality, `noheal`) goes down to 1 on the Memory's hits and its last hit takes the last point, leaving Ryu standing and idle at vitality 0 (`ko_flag` 255, `r1` 0, act 0) to the end of the pass, with no knock-out launch and no next fighter; with the DHC 110 ticks after the web the web still holds him and he is knocked out normally. No `BUILD_DATE` block.
- The mod today: nothing.
- Fix idea: a safety net that does not depend on how the fighter got to 0: in `pl_move_fight` (`pl_main.c:336-394`), when `routine_1 == PL_NORM && !vital_new && ko_flag && vs_st < VS_END_WAIT`, call `dm_ko_set3` (`pl_dmg.c:2258`) so the fighter falls into `N_DOWN` and is replaced the normal way. It also removes the preconditions of the dead Mega Man, Slow Death and Grave Yard. Test: watch `routine_1 == PL_NORM && vital_new == 0 && ko_flag` and the absence of `change_req = 2` (headless, dummy at vital 1 to 5). Side effects: the round-end scene for the last character; Servbot and SonSon armour code in `dm_ko_req`.
- Recommendation: **fix**: closes five known glitches with one check. Slow Death's slowdown itself is not explained by the code (cause not found); the net removes its precondition.

### SYS-G3 Holds and shots outlive their owner after a DHC or a tag
- What happens: when the holder or caster leaves the field by a DHC (or a tag, or a snapback), the thing it started keeps running with nobody in charge: Venom's web releases its victim at a bad moment, a Powerball stays parked in Thanos's hand, a victim of a type-17 throw hangs in the air, SonSon's POW victim stays hidden.
- How: Venom Web, then DHC into B.B. Hood's Memory (the web effect later stands the victim up while Hood still holds and hits it), or into Strider's Ragnarok (the opponent moves during the move), or the coil of Omega Red on a webbed victim ("Upside Down"); Thanos Power Gem, DHC before the ball leaves his hand ("stuck to his pants", can be stacked); Captain America's Final Justice, DHC after the first hit ("suspended until time runs out"); SonSon's POW, DHC while she eats (freeze, Japanese arcade).
- Sources: FAQ; Joo sheet 2 items 12, 25, 69, 92; code-garnet ("B.B. Hood and Venom", "Venom and Strider", "Final Justice"); code-onyx ("Thanos Powerball", "SonSon"). Character pages: `0e-G1`, `0e-G5`, `0e-G6`, `1f-G1`, `30-G1`, `30-G3`; the Captain America, Thanos and SonSon pages are not written yet (name them by glitch).
- Versions in the sources: Dreamcast and arcade; SonSon: Japanese arcade only.
- Cause: three shared gaps. (1) `catch_ko_ck` (`src/pl_dmg.c:2525-2533`), the "a thrower knocked out lets go" function that `change_hyper` calls (`src/pl_team.c:1084`), releases only victims with `catch_type == 0 || 13`; the web (types 12 and 6), Final Justice (17, 18) and the others are skipped (SYS-SC3 below). (2) The effects that run a hold are tied to the owner's work but never check that the owner is still in the move: `pls0e_04_mash` (`src/pls0e_04.c:140-172`) calls `pl_stand_ret( em )` on the victim after 40 un-frozen frames even if Hood now holds it; the Powerball `shl36_00_head_grow` (`src/shl36_00.c:203-243`) leaves its grow state only on Thanos's animation code `cg_type < 0` or on `routine_1 != 0`, and a DHC replaces the animation before that frame; SonSon's `shl14_02_master_ck` (`src/shl14_02.c:~512-522`) ends the shot but does not make the victim visible or put it back. (3) `pl_change_out` (`src/pl_sub.c:457-489`) frees no shot and clears no `catch_w`. Confidence: medium (static traces; the timing of the web clock against Memory is not measured); the Powerball: medium-high; SonSon: low-medium (an undefined stack read, `#ifdef HOST_PORT` sets it to 0 in `shl14_02_catch`, so the freeze cannot happen in this port).
- In our build: yes, shown in round 1 for the Thanos case (the Power Gem hangs where he stood, growing, while Ken's DHC'd hyper plays; the Venom, Captain America and SonSon cases were not recorded); by the code yes for the web, Powerball and Final Justice (no `BUILD_DATE` blocks; `s_pl0b.c:2264` makes Final Justice's strike start on the landing frame in discs from 20000412, which closes the one-frame window of the arcade, so Final Justice's hang is likely arcade-only: low confidence). SonSon: the visible freeze cannot happen in the PC port.
- The mod today: nothing. system.md only forbids a counter-tag while the fighter is held; a DHC by the holder is not covered.
- Fix idea: one function, `pl_owner_release( pl_w )`, called from `change_hyper` before `catch_ko_ck` (and from `pl_change_out`): (a) release every fighter whose `catch_w == pl_w`, whatever its `catch_type`, with `dm_ko_set3` and `disp_flag = 1`; (b) end the leaver's hold effects and parked grow-state shots (the web effect, the Powerball head). Do not end ordinary shots (a Hadouken thrown before a DHC stays on screen on purpose). Side effects: a DHC out of any hold would blow the victim up as it does for types 0 and 13 today (SYS-Q6).
- Recommendation: **fix**: gaps (1) and (3) are bugs; the web and the Powerball are the only parts that are visibly wrong. A DHC out of a hold stays a combo tool (SYS-Q6).

### SYS-G4 The A2 snapback leaves `atck_level` at 2 (Gambit, Ruby ghost, Guile blade lock)
- What happens: after a snapback with assist 2, the attacker's `atck_level` stays 2. Moves that use it as an index into a two-entry table (0 or 1 for light or heavy) read one entry past the end. The visible results: Gambit's Cajun Strike to the left wall sends him off screen; Ruby Heart's ghost stays parked and she cannot call another until the super (suki state); Guile's three blades stay stuck (arcade).
- How: snapback with A2 (hit or not), then Cajun Strike toward the left wall (Gambit); Fantome snapback with A2 before the ghost leaves the box (Ruby); A2 snapback then a triple-team super with Guile's Alpha assist (Guile).
- Sources: FAQ (Gambit glitch lines 720-728, Ghost glitch 886-892, Guile's Blade Lock 664-671); warganic glitches 7, 8, 12; 2009 producer statement; code-flint ("What the A2 snapback leaves behind", "Gambit glitch", "Ruby Heart ghost glitch", "Guile blade lock glitch"). Character pages: `13-G1`, `02-G1`; Gambit's page (28) is not written yet.
- Versions in the sources: Dreamcast and arcade (Cammy's lock-on part arcade only); "cannot be done on the PS2 version"; fixed in the Xbox 360 and PS3 releases (2009 producer statement).
- Cause: `pl_snapback_ck` (`src/pl_com.c:1366-1377`) is the only place that tells A1 from A2: `pl_w->atck_level = no;` (1 or 2, line 1375). Nothing in the snapback move resets it. Normals reset it (`pl_act.c:269-270`); `com_sw_set` resets it for specials that call it (`pl_com.c:1973-1974`). The index reads: Gambit `strike_wall` (`src/s_pl28.c:1593-1594`) uses `strike_dir[atck_level + 2]` when facing right after the wall flip; at the left wall that is `[4]` of a 4-entry array (`s_pl28.c:1559`), a byte past the end, and `strike_fall` (`:1601-1608`) moves him along that direction until he lands (`dir_move`, `src/o_sub1.c:222-231`). Ruby: `ef_fantome_shot_init` (`src/shl13_00.c:216-229`) reads `shl13_00_fantome_shot_time[atck_level]` and the speed table (both two entries) at the time the shot is made; the shot never ends, `fantome_shot_flag` stays 1 and `fantome_ck` (`src/s_pl13.c:214-228`) refuses a new ghost; the parked shot keeps `em_atck_out_ck` true, so the opponent keeps guarding. Guile: `shl02_06_init` (`src/shl02_06.c:39-94`) indexes `shl02_06_spd[2]`. Confidence: high for the index arithmetic of all three; medium for the visible result (the bytes after each array depend on the data layout of the build).
- In our build: Gambit yes, shown in round 1 (P1 Gambit on the right: A2 snapback, then Cajun Strike toward the left wall; he leaves the screen and does not come back, while without the snapback the same Cajun Strike comes down on Ryu); Ruby yes. Guile's Alpha-strike path: no, `pl02_sp_unison`, `pl02_sp_gattai`, `strike_ck` and `strike_delay_ck` set `atck_level = 1` under `#if BUILD_DATE >= 20000412` (`src/s_pl02.c:187-190, 278-280, 2464-2466, 2485-2487`; the source calls it a fix "from the European disc on"). The same one-line fix exists for Sakura's and Captain Commando's hypers (`src/s_pl22.c:360-384, 3018`; `src/s_pl38.c:415, 422`). Guile's other personals keep the stale level; `shl02_01` only copies it.
- The mod today: nothing. system.md has no entry for snapbacks' side effects.
- Fix idea: give `dm_snap` its own field. `dm_snap` (`pl_dmg.c:1567-1583`) reads `at_w->atck_level` to learn which partner to bring in; let `pl_snapback_ck` write a new `snap_btn` instead, let `dm_snap` read it, and leave `atck_level` alone. Touches `include/pl_work.h`, `pl_com.c:1375`, `pl_dmg.c:1571` and the CPU's `cpu_snapback_sel`. Closes every character at once, including any table indexed by `atck_level` that nobody has found. Local clamps (`strike_wall`, `ef_fantome_shot_init`, `shl02_06_init`) would also work but fix one move each.
- Recommendation: **fix**: an array read out of range, in a build where it gives a parked shot or a fighter lost off screen. Gambit's glitch is banned in most tournaments (FAQ).

### SYS-G5 The variable counter tests only slot 1 for the red cross (Alpha Counter glitch)
- What happens: a snapback with A2, then an Alpha Counter (variable counter) with A2 by the new point while the snapped-out fighter still has the cross over its name: the new point plays the counter, hops out, and is left alone, invisible and unhittable until it returns to a standing animation.
- How: A2 snapback; within the 300 frames of `vital_red_wait`, the new point guards a hit and does the counter (back, down-back, down and the A2 button, `com_vcounter`, `src/pl_com.c:1322`). In round 3 the same counter after an A1 snapback was refused.
- Sources: FAQ (Alpha Counter glitch, lines 630-638); code-flint ("Alpha Counter glitch").
- Versions in the sources: not stated.
- Cause: `vcounter_ck( pl_w, no )` (`src/pl_com.c:1326-1353`) tests `team_w[..][no]->vital_red_wait` at line 1332, and `pl_vcounter_ck` (`:1356-1360`) always passes `no = 1`. After an A1 snapback the marked fighter is in slot 1 and every counter is refused; after an A2 snapback it is in slot 2, the slot-1 test passes, and an A2 counter is accepted although its target is marked (the second test at `:1342` runs only inside the fallback to the other partner). `change_vcounter` (`src/pl_team.c:991-1017`) then silently skips the swap (`!nw->vital_red_wait` is false), but `vcounter_ck` has already put the point into `N_CHANGE` (`change_type` 4), so he plays the counter's hop out of the screen (`act_change_out_hop`, `src/pl_main.c:1740-1760`) and `pl_change_out` clears `be_flag` and `disp_flag` for a fighter with `team_no 0`; nobody comes in, and he is back standing at the screen edge about 30 frames later. `player_move` returns at once for `!be_flag` (`pl_main.c:210`) and `hit.c:338` ignores it. `partner_ck` has the same two tests (`pl_com.c:1213, 1216`). Confidence: high (seen in a run: the point is off screen with `be_flag` and `disp_flag` 0 for those frames); the page's "unhittable" was not probed.
- In our build: yes, shown in round 3. No `BUILD_DATE` block.
- The mod today: nothing for this check. The counter-tag code (`pl_com.c`, `pl_team.c:204-215`) is separate.
- Fix idea: in `vcounter_ck`, test the slot that is chosen (`tm`, after the `^3` fallback), not slot 1, and keep a final `vital_red_wait` test on the final slot. Affects only the variable counter and the CPU's partner choice (`cpu_partner_sel`).
- Recommendation: **fix**: the move is accepted with a target it must refuse and leaves an invincible, invisible fighter. One test run to confirm the visible state (log `be_flag`, `disp_flag`, `team_no`, `act_st`).

### SYS-G6 The tag wipes `tlocal` while other state stays (Juggernaut's power-up, Sentinel's blue flame)
- What happens: the character-specific work area (`tlocal`) is zeroed when a fighter goes out, but the fields that the clean-up code would have reset live elsewhere and stay. Juggernaut: the Cyttorak power-up stays on after a tag-out, so his attacks and assists keep the bonus. Sentinel: after Hyper Sentinel Force in flight and a chain of DHCs, the flight palette (blue) stays on for the rest of the game.
- How: Juggernaut: power up, tag him out while he still flashes (FAQ: "Tag him out while he is still flashing"); the wiki adds whiffing df+HP, QCF+A1 or QCF+A2. Sentinel: in flight, Hyper Sentinel Force in the air, DHC to the next character's super, DHC back to Sentinel.
- Sources: FAQ (Power Up Glitch, lines 756-763); oocities warganic glitch 2; wiki Juggernaut page; Joo sheet 2 item 63; EventHubs 2024-09-20 and Game Rant (the Collection removed it and restored it as "Keep effects on tag"); code-flint ("Juggernaut power-up glitch"); code-onyx ("Sentinel blue flame glitch").
- Versions in the sources: arcade and Dreamcast; Xbox 360 and PS3 conflicting; Collection removed at launch, restored in v1.0.2 as an Ex Settings option; one video summary says it was patched out of the Western Dreamcast release (not in the code).
- Cause: every tag path calls `pl_change_set( incoming, outgoing )` (callers pass the incoming fighter first, as in `change_hyper`, `src/pl_team.c:1124`; the comment above the function says the opposite). Inside it, `pl_tlocal_init( nw )` (`src/pl_sub.c:443-451`) runs on the fighter going out and, if the character has no `TBL_TLOCAL_INIT` entry, `memset`s `tlocal`. Juggernaut: `powerup_init` (`src/s_pl29.c:960-971`) sets `pw_set` and `atck_pow = 48`; `atck_pow` is in `PLAYER_WORK` and is multiplied into every hit (`src/pl_dmg.c:584`, 48/32 = 1.5, not "twice"); it is put back only by the `off:` label of `pl29_main` (`s_pl29.c:242-249`), which runs only if `pw_on` is set, and the tag zeroed `pw_on`. `pl_change_out` clears `atck_plus` and `def_plus` but not `atck_pow`. Sentinel: `flight_color` (`src/s_pl34.c:2099-2103`) sets `color_flag` in `tlocal` and a palette row in `col_work`; hits, tags and round resets use `pl_color_set( pl_w, 1 )`, which copies only `col_cnt` (2) lines (`src/pl_char.c:296-315`), so only the `color_flag`-gated `PC_DEFAULT` calls (`pl34_main` `s_pl34.c:343-348`, `flight_end` `:1452-1465`) clear the palette; `pl34_tlocal_init` (`:2108-2115`) zeroes `color_flag` and `fly_timer` while `fly_flag` stays 1, because `change_hyper` (unlike `change_counter_tag`, `pl_team.c:821`, and `change_active_tag`, `:681`) does not clear it. Confidence: high for Juggernaut; medium for Sentinel's state, low for the exact step that skips the normal exit reset (the first exit already clears `fly_flag`).
- In our build: yes for both (no `BUILD_DATE` in `s_pl29.c`; `TARGET_DC` only adds `drain_timer` in `pl_change_set`).
- The mod today: nothing. system.md does not mention the power-up.
- Fix idea: Juggernaut: clear `atck_pow` whenever `!pw_on && !pw_set` in `pl29_main`, or give him a `TBL_TLOCAL_INIT` that zeroes it (check Colossus, Gambit-like characters that keep `atck_pow` across a tag: `s_pl32.c`, `s_pl2f.c`, `s_pl0a.c`). Sentinel: in `change_hyper`, clear `fly_flag` of the incoming fighter as the other tag paths do, and make `pl34_tlocal_init` run `pl_color_set( pl_w, PC_DEFAULT )` when `color_flag` is set before the `memset`. General: let `pl_tlocal_init` call a per-character leave hook first.
- Recommendation: **keep** for Juggernaut (the user, 2026-12-16): he keeps the power-up through a tag. **fix** for Sentinel (F12): a permanent palette and a 65,000-frame flight timer are not a technique.

### SYS-G7 An assist hits twice on the super flash frame
- What happens: an assist that hits on the same frame a super flash starts is said to hit twice and double its damage (Captain Commando's anti-air assist). Calling the assist again before its first hit lands lets it hit more than once in some combos.
- How: start the flash on exactly the frame the assist hits.
- Sources: video "MvC2: double assist hit glitch" (title only); wiki System.txt (Assists, link qWQIuyLxzhY); code-jasper ("Super Flash glitch").
- Versions in the sources: not stated.
- Cause: not found. The hit check is skipped on the first flash frame (`hit_ck0`, `src/hit.c:39-46`; `hit_work_set`, `hit.c:281-289`), so the hit is delayed, not duplicated; damage is applied at once in `pl_hit_ck` -> `pl_damage` (`hit.c:384-405`) and the victim's `hit_box_no` is cleared by `hit_work_set` before the next check. The best hypothesis is a re-arm timer: `Work_move( CHAIN_SHL_ST )` shots such as `shl38_01` keep advancing during the freeze while hits are not checked, so two hits of one move could land back to back after it; Captain Commando's assist `pl38_sp_assist` (`src/s_pl38.c:2520-2523`) was not read. Confidence: not found.
- In our build: not reproduced (rounds 1 to 4, about 15 runs): one hit per pass in every round, with all three Commando assist types (gamma Kick, beta Captain Corridor, alpha), against a standing or jumping P2, a DHC partner's flash, a point's jab before the flash and a P2 flash (Ryu's Shinku Hadoken): the hit lands the tick before the flash or after it, never doubled and never above 16. `hit_ck0` and `hit_work_set` do nothing while `game_stop` is set (`src/hit.c:39-46, 281-289`, as 38-G2). Not tried: a point's hit stun on the very frame of a P2 flash, and an arcade or older disc build.
- The mod today: nothing. The hit stop of the victim is assigned in `hit_data_set` under `#if BUILD_DATE >= 20000529` (`hit.c:208-213`), which our build has; earlier discs lost it.
- Fix idea: unknown until the path is found. If it is the re-arm timer: have `Work_move( CHAIN_SHL_ST )` skip works that own hit rows while `game_stop`, or tick their re-hit timers only when `hit_work_set` accepts them.
- Recommendation: **fix** (the user, 2026-12-16), ruling on 38-G2 (F29): reproduce it first (headless: Commando assist, point inputs a hyper so the flash starts on the assist's hit frame, vary by one frame; `RBEAT_TRACE=1` logs every hit's damage), then fix the path the run finds.

### SYS-G8 The super flash freeze and Hyper Gravitation into Magnetic Tempest
- What happens: during the flash, the other side's fighters do not run and no hit is checked, but shots marked "ST" keep moving. The sources say the flash "kills four frames", so Hyper Gravitation can be followed by Magnetic Tempest at once (the opponent can mash out of Grav).
- How: Magneto: execute Hyper Grav as the launcher connects and input Tempest before the Grav "materializes" (guide 7346, 10322); an assist in Grav's place gives an "unmashable" Tempest combo (wiki).
- Sources: GameFAQs 10322 (Iceman) l.657-672; 7346 (Lemur-X) l.355-362; wiki Magneto; code-jasper ("Super Flash glitch").
- Versions in the sources: not stated.
- Cause: the flash is `game_stop`: `pl_hyper_flash` and its siblings call `hyper_stop_set` (`src/pl_sub.c:1575-1585`); the flash work `hyper_ef_nml_init` sets `timer0 = 44` (`src/hyper_ef.c:68-72`), so the freeze lasts 45 calls, not four frames. `all_work_move` (`src/all_move.c:17-60`) runs only the `_ST` chains; `player_move` (`src/pl_main.c:205-219`) freezes the opposing fighters, and the flasher's own side only runs `pl_frame_jump` (`pl_sub.c:1615-1632`) unless `stop_move_flag` is set. `hit_ck0` checks nothing. At the end `hyper_ef_nml_move` gives every opposing fighter `hit_stop = 10` (`hyper_ef.c:84-87`). Magneto's Grav (`sp_grav`, `src/s_pl2c.c:728-800`) and shots are plain `CHAIN_SHL`/`CHAIN_PLS` (`shl2c_00..03`), so they freeze; "projectiles advance" cannot be Grav's magnets in this code. Confidence: high for what stops and what runs; low for the Magneto mechanism.
- In our build: the freeze rule yes; the "four frames" claim does not match the code.
- The mod today: the counter-tag freeze (system.md, Counter-tag, frames 0-12) reuses `game_stop`; the flash's own rules are unchanged.
- Fix idea: none needed for the freeze; the 10-frame hit stop is SYS-U1.
- Recommendation: **keep**: the freeze is the flash rule, not a bug; the Grav-into-Tempest claim is unproven. One test run (Grav then Tempest, log `hit_stop`, `timer0` of the held victim) would settle the Magneto half.

### SYS-G9 A hyper combo with no gauge (skipping the flash)
- What happens: gauge is said to be spent when each part of the hyper lights up (the Viper Beam grows, the Hyper Sentinel Force fingertip flashes), so skipping that light-up lets the hyper come out without paying.
- How: Joo gives no inputs.
- Sources: Joo sheet 2, item 2.
- Versions in the sources: not stated.
- Cause: the input checks read the gauge but do not spend it (`pl38_delay_ck`, `src/s_pl38.c:410-425`: `com_nml_ck( ... ) && *pl_w->gauge_level`); the spend is in `pl_hyper_flash` (`src/pl_sub.c:1449`), the delayed-hyper path of `pl_hyper_start` (`pl_sub.c:1421`), `pl_sub.c:1473`, `pl_snap_flash` (`:1563`) and the team hyper (`pl_team.c:1071`), all through `pl_gauge_sub` (`src/pl_dmg.c:891-897`). A hyper that starts and is left before its flash code runs would not pay. Confidence: medium that the spend is at the flash, not at the input; low that any move can really skip it (the ordinary hypers were not traced).
- In our build: not reproduced (rounds 2 to 4, 6 runs): every hyper observed pays at its flash frame (the spend is the first step of every flash path): a hit before the flash cancels the hyper and the gauge is not spent, one after it leaves it spent; Sentinel's 236+KK with P2's LP at t 0 to 30 (31 passes) and Cable's 236+PP with START pressed 0 to 14 ticks after the input (15 passes, the pause adds 10 ticks to the flash) all spent the gauge (144 to 0), and no pass ran a hyper with the gauge intact.
- The mod today: nothing.
- Fix idea: if it is real, spend the gauge when the move is accepted (the `*gauge_level` test site), or refund on a cancel; per hyper, not shared.
- Recommendation: **decide**: needs a test run (a hyper cancelled by a hit-stop, DHC or tag before its flash, gauge read per frame). One author, no recipe.

### SYS-G10 Snapbacks kill frames (the snapped side loses frames)
- What happens: a snapback that lands 1 to 3 frames before a shot connects changes how the shot hits: some moves lose frames, others get extra hits (Cyclops LP Optic Blast).
- How: snapback 1 to 3 frames before the shot connects.
- Sources: code-flint only ("Snapbacks kill frames").
- Versions in the sources: not stated.
- Cause: `pl_snap_flash` (`src/pl_sub.c:1559-1588`) uses the same flash (`hyper_ef_set( pl_w, 6 )`, 44-frame freeze); at its end `hyper_ef_nml_move` gives the snapped side's fighters `hit_stop = 10` (`hyper_ef.c:86-89`). `hit_stop` is read only by the fighter's own move (`pl_main.c:336-344`); its shots (`CHAIN_SHL`: Cyclops's beam `shl06_01.c:239-409`) keep their own repeat timers and hit boxes. Fighter-driven timing loses ten frames; shot-driven timing does not. Confidence: medium for the desync, low for the exact extra-hit count.
- In our build: yes.
- The mod today: nothing for this.
- Fix idea: give the shots whose master is stopped the same `hit_stop`, or skip the 10-frame stop for fighters that own live shots. Changes the timing of every snapback matchup; probably equal to the arcade's, so do not change it without a reference.
- Recommendation: **keep** (the user, 2026-12-16): the snapback's kill frames stay as the arcade has them.

### SYS-G11 Triple assist (an assist equal to the point character is not counted)
- What happens: an assist that is the same character as the point does not count as an assist, so the assist limits do not apply. Vidness's "triple assist" combo uses this.
- How: choose an assist equal to the point character (needs a team with the same character repeated).
- Sources: wiki System.txt (Assists, "Vidness says that his 'triple assist' combo exploits the glitch"); SuperCombo System summary.
- Versions in the sources: not stated.
- Cause: not found. No code compares the point's character with the assist's character: the assist slot checks are `pl_assist_slot_ok_ck` (`src/pl_team.c:277-282`), `assist_ok_ck` (`src/pl_com.c:1894`), `be_cnt` and the lockouts. A team with the same character twice is possible only through `sel_w.same_flag` (`src/select.c:530, 2498, 2557`), the select-screen setting. Confidence: not found.
- In our build: yes, shown in round 1: a Ryu, Ryu, Ryu team on P1; the point calls both assist Ryus one after the other (A1, then A2) and throws a Hadoken while they are out, so three Ryus act together. Nothing in the build stops it (the mod lets both assists be called anyway, system.md Assists), so there is no assist limit to bypass.
- The mod today: assists can both be called, also during specials, throws and super jumps (system.md, Assists), so the limit the glitch bypassed is mostly gone.
- Fix idea: none until reproduced.
- Recommendation: **decide**: needs a test run with a team that repeats the point as an assist (`same_flag` on). If the mod's lockouts already stop it, mark it covered.

### SYS-G12 A snapback on a held armoured fighter (Ice Metal glitch)
- What happens: a snapback on Metal (Mecha) Zangief while he is frozen in an Iceman or Magneto throw leaves him invisible until his second standing frame, or until another Zangief SPD brings the first back. Silver Samurai in Touki Ice is the same case.
- How: throw Mecha Zangief with Iceman or Magneto; while he is still frozen, snapback him.
- Sources: FAQ (Ice Metal Glitch, lines 744-752); EventHubs 2021-04-01 video summary "Invisible Iron Zangief"; code-flint ("Ice Metal glitch"). Character pages: `01-G1`, `09-G1`, `2f-G1`.
- Versions in the sources: not stated.
- Cause: in `pl_damage` the armour branch (`src/pl_dmg.c:317-327`) takes any hit on a fighter with `armor_flag`: if the fighter is `PL_CAUGHT` it is put back to stand or jump while the thrower still holds it (`catch_w` unchanged), and the snapback hit never reaches `dm_snap` (`pl_dmg.c:1567-1583`). Iceman's tint effect `pls09_05_tint` (`src/pls09_05.c:46-95`) deletes itself without restoring the colour when the victim has `dm_elem`; Mecha Zangief's palette line is not the normal one (`get_pl_col_adrs`, `src/pl_char.c:173-175`). What exactly makes him invisible is not found. Confidence: medium for the path, low for the cause of the invisibility.
- In our build: yes for Silver Samurai and Colossus, shown in round 4 in 2f-G1 and 32-G4 (at the left wall, thrown by Iceman's 6HP, then a real snapback after the hold: the armour takes it and `disp_flag` goes 1 to 0 and stays 0); not reproduced in this item's own jobs (rounds 1 to 4, about 18 runs): Mecha Zangief and Samurai thrown mid-screen stay visible (`disp_flag` 1, `alpha` 1.00; Samurai is tinted purple while held, never invisible; Touki Ice level 1 the same), and the invisibility needs a palette state the trace cannot read. Magneto as the thrower of Samurai was not tried (his hold ends before a snapback can be input).
- The mod today: nothing.
- Fix idea: in `pl_damage`, do not take the armour branch for snapback hits (`dm_no == 12` or `snap_partner`) on a `PL_CAUGHT` fighter; or restore `pl_color_set( dm_w, 1 )`, `disp_flag` and `alpha` in that branch; have `pls09_05_tint` restore the colour when it removes itself on `dm_elem`.
- Recommendation: **fix**: three characters share it. One test run first (log `armor_flag`, `routine_1`, `disp_flag`, `alpha`, palette `trans_flag` per frame) to see what is invisible.

## Unblockables and guard breaks

### SYS-U1 Hits that land during or just after the super flash cannot be guarded
- What happens: a hyper combo whose first hit lands on a defender who was not already guarding cannot be blocked. It is systematic for a DHC: the incoming fighter's hyper starts inside the flash and hits as the flash ends.
- How: any hyper after the flash; DHCs are the strong case (Iron Man's Proton Cannon at all distances, Thanos's 214+PP, Dhalsim's Yoga Strike, Doom's air Photon Array "post flash unblockable", Jin's Saotome Cyclone first hitbox, Ruby's Flammeile closer than about one character length, Shuma-Gorath's Mystic Stare eyes after a DHC or tag, Cable's AHVB after the flash, Psylocke's anti-air assist made unblockable by a flash, Silver Samurai's Homuraken).
- Sources: wiki Dhalsim, Doom, Jin, Shuma-Gorath, Ruby Heart; GameFAQs 14138 (credited tip); FAQ (Venom web into B.B. Hood); code-jasper ("Unblockables from missing proximity guard, and unblockable DHCs"). Character pages: `0f-U2`, `13-U1`, `17-U1`, `08-U1`, `2f-U1`, `2d-U1`.
- Versions in the sources: not stated. On the Xbox 360 and PS3 Cable's HVB was blockable during the flash, "the port had made it unblockable" (2009-10-28 patch, port-only).
- Cause: during the flash (`game_stop`) `player_move` returns for every fighter of the other side (`src/pl_main.c:211-216`), so a defender cannot enter `N_GUARD`; `hit_ck0` and `hit_work_set` register nothing (`src/hit.c:41, 282`), so the attacker's attack flags are not seen either. At the end, `hyper_ef_nml_move` gives every opposing fighter `hit_stop = 10` (`src/hyper_ef.c:84-87`), and `pl_move_fight` skips the act routine while `hit_stop` runs (`pl_main.c:337-346` against `:366`), so a guard cannot start for ten more frames. A fighter can only be hit as guarded if it is already in `N_GUARD` or `N_AIR_GUARD` when the hit is checked (`guard_ck`, `src/pl_dmg.c:577-600`). A DHC'd partner is the systematic case: `hforce_init` and friends set `stop_move_flag = 0xff; stop_move_timer = 16` when `team_type == 6` (`src/pl_team.c:1005, 1053, 1095`; `src/s_pl34.c:1524-1529`), and `player_move` lets such a fighter keep running through the freeze (`pl_main.c:213-218`), so its startup frames elapse inside the flash. Which hyper is "unblockable at every distance" depends on how fast its first hit reaches. This does not apply to a defender already in guard when the flash begins. Confidence: high for the mechanism; medium for any single move; why a normal (not delayed) hyper is usually blockable is not shown by the code (it starts before the flash, so the defender can be in guard already).
- In our build: yes, shown in round 1 for the Iron Man case only (Dhalsim's Yoga Strike into a delayed Proton Cannon: Ken, auto guard, is in a neutral stand while the first hits push him and goes into guard at tick 151; the other cases of the page were not recorded). No `BUILD_DATE` block in `pl_guard_req_ck`, `em_atck_out_ck` or `hyper_ef_nml_move`.
- The mod today: `guard_prot_ck` (`src/pl_dmg.c:633`, system.md "Guard protection") guards every hit from any side or height for the length of the hit stop, but only after a guarded first hit. The 8-frame auto guard (`auto_guard_timer`) is given only on landing, entry and get-up (`pl_entry_land_ck`, `pl_main.c:1353-1368`), not after a flash.
- Fix idea: at the end of the flash (`hyper_ef_nml_move`), give each opposing fighter that is holding back or already in a guard state `auto_guard_timer` for the hit-stop's length, as the mod already does on landing. Affects every hyper, DHC and assist hyper. Leaves the 10-frame hit stop itself alone (SYS-G10).
- Recommendation: **fix**: one rule closes at least six character-page unblockables and matches the guard rules the mod already has. The user may prefer to keep DHC unblockables as a technique; the option is to give the auto guard to normal hypers only.

### SYS-U2 Moves whose startup frames carry no attack flag cannot be pre-guarded
- What happens: a defender enters guard only when the other side has a work with the attack flag (`ATK`, 0x80) in its animation frame. A move whose early frames have `atck = 0` and whose hit box appears on the first attack-flag frame can hit a defender who was holding back.
- How: Doom's crouching HK ("c.HK", 2HK); Sentinel's crouching HP; the supers the DHC-times table lists as "do not force a block" (Akuma, Anakaris, B.B. Hood 41236+KK, Dan, Dhalsim 236+KK, Sabretooth 236+PP, SonSon 214+PP, Zangief 42684+PP/KK, Sakura 421+LK; B.B. Hood 236+PP "1/4th chance of unblockable flash").
- Sources: wiki Doom; Joo (via zachd data_dhctimes.txt); code-jasper ("Unblockables from missing proximity guard"). Character pages: `0f-U1`, `1f-U1`, `22-U1`.
- Versions in the sources: not stated.
- Cause: the human guard is not a box: `pl_guard_req_ck` (`src/pl_act.c:960-976`) needs the stick away from the opponent and `em_atck_out_ck` (`pl_act.c:1083-1095`), which tests the other side's registered works (`hit_work_old`, `chain_no <= 4`) for `( cg_atck_flag & CG_ATCK_ALL ) >= 0x80`. Doom's `pl0f_crouch_k_02` (`data/char_0f.c:755-766`): the first three frames (4+2+2 game frames) have `atck` 0 and only the fourth carries `ATK` and box 42; the sibling rows 00 and 01 (`:731-751`) have `ATK` from the first frame. Frame order (`src/s_play.c:376-378`): `all_work_move` then `hit_ck0`, so a box that becomes active in frame F can hit in frame F; `pl_list_set` (`src/pl_team.c:432-465`) alternates which side moves first by `game_timer0 & 1`, so such a move should be blockable on one frame parity and not on the other (read from code, not measured). Sentinel's standing HP `pl34_stand_p_02` (`data/char_34.c:661-692`) has `ATK` on every frame, so it is pre-guardable by this code; its unblockable claim is not explained (the eleven shot parts call `hit_work_set` only on odd frames, `shl34_03.c:196-198`). Confidence: high for the mechanism; medium for Doom's 2HK; low for Sentinel's.
- In our build: yes, shown in round 1 for Doom's crouching HK (the 0f-U1 case): against a Ryu holding down-back from the first tick the sweep hits and knocks him down on the odd start ticks (w:1, 3, 5) and is guarded on the even ones (0, 2, 4), and the crouching MK is always guarded: the frame parity of the move's attack-flag-less startup.
- The mod today: nothing. system.md has no entry for the proximity check.
- Fix idea: data. Set `ATK` on the startup frames of `pl0f_crouch_k_02`, and audit every animation whose first `ATK` frame carries a non-zero box (scriptable over `data/char_*.c`). A system alternative: when a defender holding back is not in guard on the first hit frame of a ground move, start the guard that frame (touches `guard_ck`).
- Recommendation: **fix**: a missing data flag, not a design choice. Test for Doom on both frame parities (`MVC2_GUARD_TRACE=1` logs `atkon par=`) before the audit.

### SYS-U3 The incoming fighter can be guard-broken
- What happens: the fighter that comes in after a snapback, a tag or a KO is in the normal-jump state, which in the original allows one air action; after one block in the air it cannot block again until it lands.
- How: a snapback or a DHC brings the fighter in; the wiki gives Cable and Magneto into his infinite as easy cases, and Jill's Crow Escape.
- Sources: wiki System.txt ("particularly powerful when used against an incoming character"); wiki Cable, Magneto, Jill; GameFAQs 10987 (tag-ins and snapback arrivals count as normal jumps); code-jasper ("Unfly"). Character pages: `11-U2`, `17-U2`, `0f-U3`.
- Versions in the sources: not stated.
- Cause: the air-guard gate called `jump_atck_ck` (`src/pl_act.c:1051-1057`), which needs `air_guard_cnt == 0` and both `jump_atk_cnt` nibbles. Tag-ins write `jump_atk_cnt = JATK_ONE` (`pl_team.c:717, 935`; counter-tag entries `pl_main.c:2117, 2169, 2183`).
- In our build: no for the guard half. `jump_guard_ck` (`pl_act.c:1041-1045`) returns 1 always, so the air guard gate is gone for everybody, and `pl_entry_land_ck` (`pl_main.c:1353-1368`) gives 8 frames of auto guard on landing to an incoming fighter that holds back or was guarding (`routine_1 == PL_NORM`, `team_no == 0`). A fighter that does not hold back at landing gets none, by design.
- The mod today: system.md, Guard: "No limit of one air guard per normal jump" and the 8-frame auto guard.
- Fix idea: none.
- Recommendation: **covered**: by `jump_guard_ck` and `pl_entry_land_ck`.

### SYS-U4 One action per normal jump (the guard break after a blocked air hit)
- What happens: after blocking once in the air, a normal-jumping fighter cannot block again until it lands, so the attacker hits it in the gap (Cable's gunshot then Air Hyper Viper Beam; jumping HP then an assist). Teching a throw in the air puts the teched fighter in the same state.
- How: make the jumper block in the air, wait until it leaves block stun, attack before it lands.
- Sources: GameFAQs 10322, 10987, 12007, 14578 (quoted from Shoryuken), 22102, 23122, 10193; wiki System.txt (Guard Breaks); wiki Cable, Captain Commando, Iron Man, Jill, Magneto, Psylocke; code-jasper.
- Versions in the sources: not stated.
- Cause: see SYS-U3. The air guard needed `air_guard_cnt == 0` (`air_guard_cnt++` in `pl_dmg.c:809-812`, cleared on landing in `pl_land_ck`, `pl_act.c:1296-1299`, which returns early while `fly_flag` is set, `:1295`) and both nibbles (`pl_act.c:1055`). Confidence: high.
- In our build: no (see SYS-U3). The attack half (`jump_atck_ck`, Sentinel's own gate) is unchanged: a normal-jumping fighter still gets one attack.
- The mod today: system.md, Guard, "a jump attack or an air special no longer stops the fighter from air guarding".
- Fix idea: none.
- Recommendation: **covered**: `jump_guard_ck` always returns 1. The moves that put a super-jumping fighter back in the normal-jump state (Jin's air HK, Doom's dive, Dhalsim's Drill Kick, Psylocke's Kocho-Gakure, Blackheart's Heart of Darkness, Sabretooth's jump kicks) now only give back an attack, not a guard.

## Infinites and loops

### SYS-I1 Dead-body juggles
- Loop: any launcher or OTG repeated on a corpse (SYS-G1); time-stall variant "infinite y-boost tricks" (Fight Kingdom).
- Conditions: a partner alive, the hit on the landing frame, a fast dash and a big body; the corner is not needed. Round 3 found each body flung to the screen edge in 35 to 90 frames, after which `dm_buttobi_move` (`src/pl_dm.c:300`) makes it untouchable (see SYS-G1), so no second landing was hittable; the loop needs a body that lands before it reaches the edge (not reproduced). Round 4 checked what kills the body: a crouching HP or HK kill by 12 characters and an air kill (Ryu's 2HP into 623+HP) all gave the forced blow (`dm_no != 2` at vital 0 sets `dm_dir` 30 and `dm_lv` 12, `src/pl_dmg.c:296-300`), with `wall_hit_flag` 1 before the landing. A kill by an assist on a body standing on the ground (Strider's A1) did not: the body went up 190 and 100 across, `wall_hit_flag` stayed 0 to the landing (k=196, x 648) and the partner came in at k~284. A Hadouken then hit it on the way down (a second hit) and a Ken assist a third, but each hit sent it on to the edge flag and delayed the partner by up to 100 ticks; a Hadouken that came after the landing did not hit it (`dm_flag` still read -128; not traced). So a corpse can be hit more than once on its way down, but no second landing was reached.
- Sources: see SYS-G1; Evo 2024 rules ("stalling with post-KO dead body infinites banned, repositioning ok"); Fight Kingdom 2025.
- What ends it in the original: nothing. The partner enters only after 60 frames with nothing hit.
- Against PDS: PDS does not apply: `combo_reset` runs at every landing of the body (`pl_act.c:1965`, `pl_main.c:1451`) and calls `pl_pds_combo_reset`, so the use count starts again each time.
- Recommendation: **fix**: with SYS-G1 (F3: the body cannot be hit 2 seconds after the KO, the user, 2026-12-16).

### SYS-I2 A launcher repeated on an assist until it dies ("Everyone vs. Helpers")
- Loop: after the point is removed (snapback or KO of the point), a launcher repeated on the assist kills it; Cable's Air Hyper Viper Beam repeated on an assist until the meter runs out. The FAQ lists "Vs. Helpers: Assist 1 or 2 (Launch)" for every character.
- Conditions: the assist is on screen; assists take more damage and are not scaled (wiki: "combos on assists are not subject to combo damage scaling", "incapable of flipping out of hit stun").
- Sources: FAQ (Everyone, lines 210-215); GameFAQs 22349 (l.1854-1888: "highly frowned upon", "usually allowed in tournament play"), 22102; wiki System.txt (Assists).
- What ends it in the original: the assist's death or the meter.
- Against PDS: the assist is its own victim work; PDS counts per victim work, so a non-hyper launcher repeated on it loses its properties and frees it by about the 7th use (3 free, 3 hit-stun cuts, freed; sooner if the move has a bounce or knockdown to lose first). A loop of hyper combos is not counted and is bounded only by the meter.
- Recommendation: **keep**: it kills an assist, not the round; PDS bounds the non-hyper version and the hyper version costs meter.

### SYS-I3 Snapback juggles, the double snap and the endless bounce on an assist
- Loop: a snapback hits the point and the assist ("double snap"): the assist stays on screen knocked down while the point waits to leave, and can be combo'd to death. Variants: "snap them back and launch their assist indefinitely" (GameFAQs 12007); Storm's and Magneto's trap of "an endless bounce" on an assisting victim (Fandom wiki); "launch her with c.HP until she's dead" with the last character shown invisible (GameFAQs 7603, found by Viscant; Spiral's snapback combo, 14433).
- Conditions: one bar, a snapback that hits both opposing fighters (the corner helps); with an assist as the victim.
- Sources: wiki System.txt ("Double Snap"); wiki Psylocke; GameFAQs 7603, 12007, 14433; Fandom MvC2 page.
- What ends it in the original: the assist's death, or the two-character state; nothing for a victim that cannot leave.
- Against PDS: snapbacks keep what they do, but each repeated non-hyper hit on the left-behind assist is counted, so the repeats end by about the 7th use; a bounce property is lost first. The last-character-invisible claim has no code behind it (cause not found).
- Recommendation: **keep** (the user, 2026-12-16), with a new rule: the snapback juggles and the double snap stay, but the victim falls a little faster each time the attacker repeats the same move, and its fall goes back to normal when the attacker does something else (F30).

### SYS-I4 Throw and OTG loops (a throw resets the one-OTG rule)
- Loop: knockdown, OTG, throw, OTG again; up to two throws in a combo (JChensor, quoted in GameFAQs 14578); Joo's throw-link tables.
- Conditions: any character with a throw that links after the OTG; Sakura's "uncombo" (`22-Q2`).
- Sources: wiki System.txt (OTG, Throws); GameFAQs 14578, 24457; Joo sheet 11.
- What ends it in the original: nothing but dizzy and the damage.
- Against PDS: throws are non-hyper moves and are counted per use, so a loop of the same throw ends by about the 7th use. The OTG rule itself: `dm_air` (`pl_dmg.c:1828-1848`) sets `down_hit_flag = 0xff` after an OTG hit, which makes the victim untouchable until it gets up (`dm_buttobi_down`, `src/pl_dm.c:350-364`); `pl_act_set` (`pl_act.c:1547`) clears it on any new act except 23, which is how a throw resets it.
- Recommendation: **keep**: PDS bounds it.

### SYS-I5 Block-string traps (lockdown) by Sentinel, Spiral and others
- Loop: a string of blocked hits that leaves no gap; the defender can only guard.
- Conditions: the defender cannot call an assist while in continuous block stun; a guard cancel (pushblock at the right time) breaks "otherwise completely guaranteed blockstrings, such as those used by Sentinel and Spiral" (wiki).
- Sources: wiki System.txt (Pushblock); GameFAQs 22349, 22102.
- What ends it in the original: a guard cancel, a chip kill by a special or hyper, a mistake.
- Against PDS: guarded hits are not counted. Chip damage can take the last vital only for specials and hypers (`ATR_CHIP` check, `src/pl_dmg.c:1313-1323`), so a normal-only string never kills.
- Recommendation: **keep**: a blocked string is not an infinite while the pushblock and the guard cancel exist.

## Quirks

### SYS-Q1 Switch glitch and the first attack glitch (versus screen)
- What happens: holding an assist button on the versus screen swaps the team order (A1: first and second; A2: first and third; both together: second and third). When the first character is swapped, the buttons held at the start of the fight come out on the first possible frame: directions, dashes, tags, button-only specials act as presses. The sources call this the "first attack glitch"; Magneto's 1-frame crouching LK is the example.
- How: hold A1 and/or A2 on the versus screen through the start; holding both assists does not enable it.
- Sources: wiki System.txt ("holding a button to get a perfectly timed move"); video "MvC2 switch glitch super jump option select"; GameFAQs Infinite FAQ summary; Fight Kingdom 2025 rules ("switch glitch OK"); fan wiki (official online play disables the versus-screen swap); code-jasper ("Switch glitch / First Attack glitch").
- Versions in the sources: arcade and consoles; disabled in official online play; a forum user thinks the Collection allows it (unconfirmed).
- Cause: `team_order_set` (`src/start_demo.c:203-246`, called from `st_demo_end`, `:187`, skipped under `HOME_NETWORK` on `TARGET_DC`, `:185-190`) swaps `team_order` between works from the held assist buttons of the side's first work (both assists: `KEY_ASSIST` swaps works 2 and 4 only). `vs_round_init` (`src/vs_sys.c:101-113`) builds `team_no` from it, so after A1 or A2 the point is `pl_work[2]`/`[4]` (P2: 3, 5). On the last READY frame `vs_move_ready` (`vs_sys.c:194-204`) syncs `pl_new_lvbt` and `pl_last_lvbt` of `pl_work[0]` and `pl_work[1]` only, to hide held buttons from the first frame. After a swap it syncs the wrong works, and the real point's `pl_last_lvbt` is empty (the READY phase masks buttons, `src/pl_main.c:304-312`), so on the first `CTRL_PLAY` frame `pl_now_lvbt` is everything held. Swapping only the partners leaves the point at work 0 or 1: no glitch. Confidence: high (all the code read; not run).
- In our build: yes in arcade, versus and training modes; skipped in the home network mode on `TARGET_DC`. The mod added the READY free-movement phase (`CTRL_READY`), which makes the first frame depend only on this sync.
- The mod today: nothing fixes the hard-coded works 0 and 1. `pl_team.c:1229` already syncs `team_w[i][0]` correctly after a team hyper.
- Fix idea: in `vs_move_ready`, sync the real points (`vs_w->team_w[0][0]`, `vs_w->team_w[1][0]`, as `pl_team.c:1229` does) or all six works. One line, no known side effect (the same sync runs for works 0 and 1 in every normal start). Open question: whether it repeats every round (`vs_round_init` rebuilds `team_no` each round, so presumably yes).
- Recommendation: **keep** (the user, 2026-12-16): the switch glitch and the first-attack glitch stay as they are.

### SYS-Q2 Unfly (air recovery fills the jump-attack counters)
- What happens: after a hit that makes the victim recover in the air, a flight cancel (Sentinel, War Machine and other fliers) leaves the fighter able to attack, and in the original to air guard, repeatedly until it lands. The state ("unfly mode", 飛行解除) persists through landings and super jumps and ends on a normal jump, after about 14 to 15 air attacks, and (the sources say) on a hard knockdown.
- How: Sentinel is hit by an air reset (flip recovery) or a soft knockdown; afterwards flight cancels fall with attacks and an air guard. Joo's flight-release rule: after a chain of two or more hits and a flight, the character can act once the flight is released.
- Sources: code-jasper ("Unfly"); EventHubs 2024-10-23 (JMCrofts video summary); Joo sheet 10; GameFAQs 24457, 23122, 7346. Character page: `2e-Q1`.
- Versions in the sources: not stated. No `#if` on this path.
- Cause: the flag is `jump_atk_cnt` (`include/pl_work.h:187`; two nibbles of 15, punches low, kicks high; `JATK_ONE` = 0x11, `:641-644`). A normal jump writes `JATK_ONE` (`act_jump`, `pl_act.c:1622`). `act_air_recover` (`pl_act.c:1835-1844`) writes `jump_atk_cnt = -1` (0xFF, 15 and 15) and `sjump_flag = 1`. `flight_init` (`src/s_pl34.c:1415-1437`) sets `fly_flag` and clears `sjump_flag` but not `jump_atk_cnt`; `flight_end` (`:1449-1462`) leaves an ordinary jumper, and landing and `act_sjump` do not reset it either, so the 0xFF stays. The gates read the counters: `jump_atck_ck` (`pl_act.c:1051-1057`) and Sentinel's own gate (`s_pl34.c:517-521`, per button). Each jump attack takes one from its nibble (`s_pl34.c:558, 589`): 15 attacks started (not hits landed) empty it. Chain cancels in the air refill an empty nibble to 1 (`pl_act.c:256`). The exits: a normal jump (`act_jump`, `pl_act.c:1622`), an air jump (`:528`), a wall jump (`pl_main.c:1503`), an air dash (`:1757`), `pl_air_set` (`:1443`), an escape (`:1982`), tag-ins and a throw release (`:690`). Super jump is not in the list. The hard-knockdown exit is not found: a hard knockdown skips `N_AIR_RECOVER` (`recover_ng_flag`), so it leaves the counters as they were (a test run: put 0xFF in `jump_atk_cnt`, take a hard knockdown, get up, fly, cancel). Why a normal flight cancel is helpless is only partly explained (the code never sets the counters at flight start; "flight is one air action" is the community summary). Confidence: high for the flag and the count; medium for the helpless fall; low for the hard-knockdown exit.
- In our build: yes, for the attack half, shown in round 1 on Sentinel (unfly set by the harness's toggle `cs:2:1`): he super jumps and throws three air punches in one jump, where a normal jump allows one. The air-guard half is gone for everybody (`jump_guard_ck` returns 1, `pl_act.c:1041-1045`; while flying `pl_air_guard_req_ck` still refuses, `pl_act.c:990`). The mod's air reverse beat uses `pl_air_set`, which refills `JATK_ONE` and so ends unfly. PDS adds a route into the state: the manual tech and the auto tech call `act_air_recover` (`src/pl_pds.c:687, 726`; `pl_pds_tech_auto_on`, `pl_dm.c:337-340`).
- The mod today: system.md, Guard, covers the guard half only.
- Fix idea: A) clamp `act_air_recover` to `JATK_ONE` (the original probably used -1 so that a recovered fighter can attack freely while `sjump_flag` is set, which passes the gate anyway; the nibbles matter only after `sjump_flag` drops). B) `flight_init` sets `jump_atk_cnt = 0` so the flight's allowance is explicit. A would also change every fighter whose air action after a recovery reads the nibbles with `sjump_flag` cleared (an air dash or wall jump out of a recovery).
- Recommendation: **fix** (the user, 2026-12-16): the unfly glitch is removed from every flier, and unfly becomes a move of its own: 22+KK enters it and it spends meter to stay on (F11). The glitch's store goes with fix A (`act_air_recover` clamped to `JATK_ONE`), which takes it from every character, Morrigan's Shell Pierce use included (03-Q1; her follow-up after a Shell Pierce becomes part of her character, F31). The characters with a flight mode in this code: Doctor Doom, Dhalsim (Yoga Float), M. Bison, Storm, Magneto, War Machine, Iron Man and Sentinel. Sentinel's balance doc already describes the move (22+KK, a badge while it is on, 25% more gauge for an assist call during it).

### SYS-Q3 Double snap (the assist is left on screen)
- What happens: a snapback that hits both the point and its assist leaves the assist on screen in a knocked-down state while the point is snapped out; the defender's team is not replaced if the snapback uses the button of the slot the assist occupies.
- How: one bar, a snapback that hits both (the corner helps).
- Sources: wiki System.txt ("Double Snap (Snapback)": "freely combo the opponent's assist character to death with no worry of interruption"); wiki Psylocke ("double snap combo"), Tiers (Magneto's team "double-snapped" by a cLK feint).
- Versions in the sources: not stated.
- Cause: `dm_snap_change` (`src/pl_dm.c:820-831`): a snapped assist (`team_no != 0`) sets `change_req = 9` at once, and `change_snap` (`src/pl_team.c:1187-1204`) returns at `if( pl_w->team_no )`, so the assist stays; a snapped point waits for `be_cnt == 1` (`pl_dm.c:823`) and `timer0`, and `be_cnt` is 2 while the assist is on screen, so the point never leaves. The wait ends when the assist is gone (killed or recovered). Confidence: high (read; not run).
- In our build: yes.
- The mod today: nothing.
- Fix idea: have the snapped assist leave the field too (give `change_snap` an assist case that calls `pl_change_out`), or let the point's wait ignore a knocked-down assist.
- Recommendation: **keep** (the user, 2026-12-16): the double snap stays.

### SYS-Q4 Red life is lost on every entry, a DHC included
- What happens: a fighter with red life (the part of the bar that recovers) loses it when it comes in: the wiki says a DHC does not cost red life; GameFAQs 7603 says a snapback, Variable Attack, Variable Counter or DHC does.
- How: any entry.
- Sources: wiki HUD and System.txt ("Recoverable life"); GameFAQs 7603 (4604-4621), 7608 (357-359).
- Versions in the sources: not stated.
- Cause: `pl_change_set` (`src/pl_sub.c:416-432`) sets `pl_w->vital_red = pl_w->vital_new` for the fighter coming in; every entry path calls it: tag (`pl_team.c:908`), next (`:969`), variable counter (`:1014`), DHC `change_hyper` (`:1124`), snapback (`:1202`). So GameFAQs 7603 is right and the wiki is wrong, in this code. Confidence: high.
- In our build: yes. The `TARGET_DC` home rule adds `drain_timer = 100` for the fighter coming in.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: the code is consistent; document it. (This also settles the contradiction the digest kept.)

### SYS-Q5 Time over: the larger team vital wins
- What happens: when the timer reaches zero the winner is the team with more remaining life. The sources word it as "overall remaining life total", "life percentage total" and "most remaining health".
- How: let the timer run out.
- Sources: wiki System.txt (Timer), HUD.txt, Marvel_vs_Capcom_2.txt; Fight Kingdom 2025 (99 seconds).
- Versions in the sources: not stated.
- Cause: `time_over_ck` (`src/vs_sys.c:256-283`) sums `vital_new` of the three works of each side (under `TARGET_DC` with `Sys->one_char`, only the chosen character's vital); a tie is `draw_set`; otherwise `win_set_1p` or `win_set_2p`. It is the vital total, not a percentage. In this fork every fighter has vital 200, so the total and the percentage give the same result. Confidence: high.
- In our build: yes.
- The mod today: vital 200 for everyone (system.md).
- Fix idea: none.
- Recommendation: **keep**: settled; the wiki's "life percentage" wording does not differ here.

### SYS-Q6 A DHC out of a hold throws the victim straight up (a locked hyper then a point change)
- What happens: when the holder leaves by a DHC, a held victim is blown straight up and lands at the feet of the new point. Joo lists Darkness Illusion, a Variable Attack on an opponent held by Please Help Me, the barrel and Chaos Dimension as the same effect ("easy to see with DHC").
- How: a DHC during a locked hyper's hits.
- Sources: Joo sheet 2 items 3, 33, 96; sheet 14 "swap blow-off"; SYS-G3; GameFAQs 8115 (Dhalsim's Yoga Strike cancelled by a delayed hyper). Character pages: `01-Q4`, `30-G3`, `25-Q3`.
- Versions in the sources: not stated.
- Cause: `change_hyper` calls `catch_ko_ck` (`src/pl_team.c:1084`), which runs `dm_ko_set3` (`src/pl_dmg.c:2258-2272`) on a victim with `catch_type` 0 or 13: `routine_1 = PL_DAMAGE`, `dm_no = 22`, `recover_ng_flag = 1`, `pl_stance = STANCE_AIR`. That is the DHC half; only `change_hyper` calls it, so the Variable Attack case (Joo item 3) is not explained. Confidence: medium (the rule is read; the Joo cases are not matched one by one).
- In our build: yes.
- The mod today: PDS leaves holds as they are.
- Fix idea: none; SYS-G3 extends the release to the other catch types.
- Recommendation: **keep**: the rule "a thrower knocked out lets go" applied to a DHC; the victim is launched with no air recovery.

### SYS-Q7 Input and cancel techniques (negative edge, tiger knee, wave dash, super jump cancel, suki cancel, raw tag, mashing)
- What happens: techniques that rely on engine behaviour and that players use as moves: a special comes out when the button is pressed before the stick motion is finished (negative edge); a tiger-knee motion makes a super come out in its air version; a dash cancelled by Down covers the screen faster (wave dash); normals cancel into a super jump; a raw tag is a tag input treated as a special for cancelling and launches the opponent high; mashing shortens holds, dizzy and knockdowns, and some moves (Juggernaut's Head Crush, Hyper Gravitation) take their damage from a hidden random number and the frame skip. "Suki cancel" is known only by a video title; the Ruby Heart "suki state" (the opponent stays in guard with nothing to block, SRK 14348) is `em_atck_out_ck` staying true because of a parked shot (SYS-G4).
- How: as the sources give them.
- Sources: GameFAQs 7354 (negative edge), 12007, 10987, 22349, 22102 (tiger knee), 14138 (SJC), 7603 (triangle jump, wave dash); wiki System.txt (Dashes, Raw tag); zachd data_mashing.txt (Joo); video titles.
- Versions in the sources: Dreamcast (negative edge, tiger knee); mashing measured on Dreamcast and PS2; the Collection changed some limits.
- Cause: not looked up in this pass (input handling, `com_sw_set`, `pl_com.c`). Confidence: not found.
- In our build: presumably yes (no `BUILD_DATE` blocks in the input code).
- The mod today: PDS does not touch them; the counter-tag and the active tag are the mod's own tag inputs.
- Fix idea: none.
- Recommendation: **keep**: ordinary techniques that do no harm.

## Port-only

- Assist vanishes mid-move and stays frozen, invisible, until the opponent swaps characters: a poster's report from a GameFAQs board thread of about 2009-2010, probably the HD release (web-community, board 959864). Not researched.
- Xbox 360 and PS3 (2009, Backbone): Cable's Hyper Viper Beam unblockable during the flash, Magneto's Tempest chip damage not random, Jin's LP, MP, Cyclone combo; fixed by the 2009-10-28 patch (EventHubs). Port bugs, not original glitches.
- Xbox 360 and PS3: the Dreamcast screen flash at the start is missing; secondary moves such as j.d.MK take the timing of j.MK; start-of-match lag on the 360 only; "Dash" cannot be set as a single button (Shoryuken bug thread, search summary).
- Xbox 360 and PS3: Blackheart's super sometimes does no chip damage; Chun-Li's infinite timing is changed (wiki); the 2009 releases fixed Gambit's snapback glitch (producer statement).
- 2024 Collection at launch: the Juggernaut power-up glitch removed (restored in v1.0.2 as "Keep effects on tag"); aerial infinites on a cornered opponent (Storm, Cyclops) no longer work; Anakaris's infinite works only in training mode; Captain Commando's K-throw "143 damage, continue after death" patched to 32; Sentinel's Plasma mashes many more hits; Iceman's heavy chip and no-damage-on-block "seem fixed"; quick rematch and death flashing removed (Screen Rant, EventHubs, GameSpot, zachd data_mashing).
- Collection v1.0.2 and v1.0.4 fixes: an online freeze; Thanos as a partner not doing the team hyper; Venom's special throw with a simultaneous cross-over assist hit losing control; "a bunch of bug fixes" for MvC2 in June 2025 (Abyss-only, ignored).
- Collection: the arcade version "slightly modified to have flashing reduced/removed" (a Steam poster, anecdotal).

## Shared causes

Each cause below is in shared code and explains several character glitches. IDs are character-page IDs where the page exists; the pages of Gambit (28), Captain America (0b), Thanos (36), SonSon (14), Sentinel (34), Juggernaut (29) and Strider (05) are not written yet.

### SYS-SC1 The A2 snapback's stale `atck_level`
- Code: `pl_snapback_ck`, `src/pl_com.c:1375` (`pl_w->atck_level = no;`, never reset); read by `dm_snap`, `src/pl_dmg.c:1571`.
- Explains: `13-G1` (Ruby Heart's ghost, `shl13_00.c:216-229`), `02-G1` (Guile's blade lock, arcade; `shl02_06.c:39-94`), Gambit's Cajun Strike glitch (`s_pl28.c:1593-1594`). The same class: hyper combos whose `atck_level` the older discs never set (Guile, Sakura, Captain Commando: fixed in discs from 20000412 by `atck_level = 1`, `s_pl02.c`, `s_pl22.c:360-384, 3018`, `s_pl38.c:415, 422`).
- One fix: `snap_btn`, a field of its own that `pl_snapback_ck` writes and `dm_snap` reads; `atck_level` is not touched. See SYS-G4.

### SYS-SC2 Holds and shots that outlive their owner
- Code: `change_hyper` (`pl_team.c:1078-1124`), `pl_change_out` (`pl_sub.c:457-489`), `pls0e_04_mash` (`pls0e_04.c:140-172`), `shl36_00_head_grow` (`shl36_00.c:203-243`), `shl14_02_master_ck` (`shl14_02.c:~512-522`); no one clears `catch_w`.
- Explains: `0e-G1` (web into Memory), `0e-G5` (web into Ragnarok), `0e-G6` and `30-G1` (the coil after the web), `1f-G1`, `0e-G7`, `30-G3` (DHC out of the coil's hold), Captain America's Final Justice hang, Thanos's Powerball, SonSon's POW freeze, `17-G1` (timelock, plausible, not proven).
- One fix: `pl_owner_release( pl_w )` before `catch_ko_ck` in `change_hyper` and in `pl_change_out`: release all victims whose `catch_w == pl_w` and end the leaver's hold effects and parked grow-state shots. See SYS-G3.

### SYS-SC3 `catch_ko_ck` releases only some catch types
- Code: `catch_ko_ck`, `src/pl_dmg.c:2525-2533`: `!em->catch_type || em->catch_type == 13`.
- Explains: web victims (types 12 and 6, `shl0e_01.c:131-138`, `pls0e_04.c:92-96`) are not released: `0e-G1`, `0e-G5`, `1f-G1`; Final Justice (17, 18) is not released: Captain America's DHC hang. Ragnarok's type 13 is released (that is what `01-Q4` and Strider's own DHC behave like).
- One fix: test `em->catch_w == pl_w` for every type and call `dm_ko_set3` with `disp_flag = 1`. Side effect: a DHC out of any hold launches the victim (SYS-Q6), which `01-Q4` and `30-G3` ("decide") describe.

### SYS-SC4 A fighter at vital 0 left standing
- Code: no check of `vital_new == 0` for a `PL_NORM` fighter: `act_down` is the only exit (`pl_main.c:1432-1486`); `pl_change_ck` (`pl_com.c:1181-1235`) and `sp_ok_common_ck` (`pl_com.c:1862-1884`) do not test it.
- Explains: `0e-G2` (Graveyard), `0e-G3` (Slow Death), `0e-G4` and `1c-G1` (the dead Mega Man's Buster), `1c-G3` (Leaf Shield and a body hit make a corpse, plausible).
- One fix: the KO net in `pl_move_fight`: `routine_1 == PL_NORM && !vital_new && ko_flag` calls `dm_ko_set3`. See SYS-G2.

### SYS-SC5 `tlocal` wiped while other state stays
- Code: `pl_change_set` -> `pl_tlocal_init( outgoing )` (`pl_sub.c:416-451`) zeroes `tlocal` when the character has no `TBL_TLOCAL_INIT`; fields in `PLAYER_WORK` (`atck_pow`, `fly_flag`) and in `col_work` (palette) are not reset by it.
- Explains: Juggernaut's power-up through a tag (`atck_pow`, `s_pl29.c:960-971`), Sentinel's blue flame (`color_flag`, `s_pl34.c:2099-2115`). Candidates to audit: every character whose `tlocal` flag gates a clean-up of a `PLAYER_WORK` field or the palette (Hayato's Plasma Field, Colossus, Gambit-like characters that keep `atck_pow`, `s_pl32.c`, `s_pl2f.c`, `s_pl0a.c`).
- One fix: let `pl_tlocal_init` call a per-character leave hook before the `memset`, with Juggernaut's and Sentinel's clean-ups as the first two. See SYS-G6.

### SYS-SC6 The ten-frame hit stop after the flash
- Code: `hyper_ef_nml_move`, `src/hyper_ef.c:84-87` (`hit_stop = 10` for every opposing fighter), with `pl_move_fight` skipping the act routine (`pl_main.c:337-346`).
- Explains: `0f-U2`, `13-U1`, `17-U1`, `08-U1`, `2f-U1`, `2d-U1` and the DHC unblockables of Iron Man and Thanos (SYS-U1); Cyclops's Optic Blast kill frames (SYS-G10).
- One fix: `auto_guard_timer` at the end of the flash for defenders that hold back (SYS-U1); the shot half of SYS-G10 needs the user's word.

### SYS-SC7 A snapback hit on an armoured, held fighter
- Code: the armour branch of `pl_damage`, `src/pl_dmg.c:317-327`.
- Explains: `01-G1`, `09-G1`, `2f-G1` (the Ice Metal glitch). Cause of the invisibility not found.
- One fix: skip the armour branch for snapback hits on a `PL_CAUGHT` fighter (SYS-G12).

### SYS-SC8 Startup frames without the attack flag
- Code: `em_atck_out_ck` (`pl_act.c:1083-1095`) and the animation `atck` byte (`include/char_tbl.h:20`).
- Explains: `0f-U1` (Doom's c.HK), `1f-U1`, `22-U1`, Sentinel's c.HP (not explained).
- One fix: audit `data/char_*.c` for animations whose first `ATK` frame carries a hit box (SYS-U2).

## Rules that bound endless combos

What the code does today in this build, with the functions that decide it.

- Dizzy (the stun meter). `stun_cnt` starts at 80 (`pl_dmg.c:1633, 1783`; `pl_main.c:1784, 1871, 1918, 1965`) and loses the hit's stun value plus `stun_rnd_tbl[Rnd() & 31]` (`pl_dmg.c:428-437`), so the dizzy count has a random part (Joo: about 49 to 55 hits, average 54, plus or minus 8). A hit whose stun value is under 20 that would empty the count leaves it at 1 (`pl_dmg.c:431`); the next hit empties it. At 0 the hit becomes the dizzy reaction (`dm_no = 3`, `pl_dmg.c:285-288`); `act_dizzy` (`pl_main.c:829-850`) holds `stun_ng_timer = 180` and `stun_ng_flag` (no stun for 180 frames), the dizzy lasts `dizzy_timer` 120 or 150 (`pl_dm.c:585-590`, `pl_act.c:1782`) and is shortened by mashing (`renda_cnt`). The mod refills `stun_cnt` to 80 when the combo ends (`combo_reset`, `combo.c:119`) and 60 frames after a hit (`stun_reset_timer`, `pl_main.c:436`). A hit while the dizzy lasts is allowed, so a combo into dizzy is a combo; super armor takes stun to 1 (wiki).
- Hit stun. The original has constant hit stun for heavy attacks (Joo: 19 frames in, 20 out) and 17 frames of down hit stun. The mod's PDS cuts a repeated move's hit stun to 3/4, 1/2 and 1/4 and then ends it (below).
- Flying screen. It is set in `dm_buttobi` when `dm_air_combo_ck` accepts the hit (`pl_dmg.c:1510-1522, 2154-2165`: an aerial-finish hit on an airborne victim, the attacker in a super jump, `combo_kind & 1`, `combo_cnt >= 2`) and in `dm_buttobi_ng` for hits with `FLY_SCREEN`, where a second flying-screen hit by the attacker's side clears it (`pl_dmg.c:1530-1545`). While it is set the victim cannot recover or tech (`recover_ng_flag = 1`, the `ukemi_flag` tests `!fly_screen_flag`, `pl_dm.c:360, 541, 669, 1008`), and the attacker's command checks that read `target_w->fly_screen_flag` refuse (`pl_com.c:128, 198, 266, 927, 971, 1061, 1238, 1878, 1913, 1944`); that is why a DHC or tag out of it is refused. It is cleared by `dm_fly_screen_clr` (`pl_dmg.c:2911-2919`) and by a wall splat (`pl_bounce.c:679-694`).
- Flying screen deterioration. There is no function of that name. The digest's FSD (at least three hits, two consecutive air hits, a trigger hit; it ends when the combo ends, when an assist hits or 10 frames after a knockdown) is a player's description; in this code the deterioration is PDS's "refusal of air recovery" stage and the clear by the second flying-screen hit.
- OTG limit. `dm_air` (`pl_dmg.c:1828-1848`) sets `down_hit_flag = 0xff` unless the attack has `ATR_DOWN_HIT_NG`; `dm_buttobi_down` (`pl_dm.c:350-364`) then makes the victim untouchable (`dm_flag = 0`, `catch_ng_timer = 2`) and it gets up instead of lying down again (`pl_dm.c:1107-1124`). So there is one OTG per knockdown. `pl_act_set` clears the flag on any act except 23 (`pl_act.c:1547`); a throw or a new knockdown resets it.
- Air recovery. `act_air_recover` (`pl_act.c:1835-1844`) is entered from the hit reactions (`pl_dm.c:337-340, 403, 519, 988`) when `vital_new && !recover_ng_flag`; a hard knockdown, a KO (`dm_ko_set`, `pl_dmg.c:2222`) and a flying screen set `recover_ng_flag`. It fills `jump_atk_cnt` with 0xFF and sets `sjump_flag` (SYS-Q2). PDS's manual and auto tech route into it (`pl_pds.c:687, 726`).
- Air actions. `jump_atk_cnt` (two nibbles of 15), `jump_com_cnt`, `air_guard_cnt` (`include/pl_work.h:187, 641-644`); the mod's `jump_guard_ck` always returns 1.
- Reverse beat. Each normal once per chain string; `combo_reset` clears the count (`rb_pen`).
- PDS (`src/pl_pds.c:314-460`, `include/pl_pds.h`). Every non-hyper move counted per use on the victim's work (32 slots; key `pl_type`, kind, id), cleared by `combo_reset` -> `pl_pds_combo_reset`. Each repeat deals 80% of the use before; after the free uses (3, or the move's own number) each use loses its strongest property in order: bounce, hard knockdown, refusal of air recovery, then hit stun 3/4, 1/2, 1/4, then the grounded hit stun ends at once and an airborne victim can tech at once; the 22nd use deals 1% and frees the opponent. Hyper combo hits, freezes, shocks, dizzies, curses, snapbacks, holds and KOs are not limited. Loops that land the victim or reset the combo between repeats (the dead body, SYS-G1) are not limited.
- Naming. A "use" is one counted hit of a flagged move on one victim work; "property" is one of the rungs above.

## Version differences

One line each, with its source, and the behaviour of our DC build (`TARGET_DC`, `BUILD_DATE=20000529`). `BUILD_DATE` values: 20000225 arcade, 20000303 Japanese disc, 20000412 European disc, 20000529 USA disc.

- Switch glitch: the swap code runs in the arcade and both builds; `TARGET_DC` skips it under `HOME_NETWORK` (`start_demo.c:185-190`). Source: code-jasper. Our build: has it in versus and training; official online play disables it (fan wiki).
- Juggernaut power-up through a tag: arcade and Dreamcast (FAQ, warganic); a video summary says patched out of the Western Dreamcast release. Our build: has it (no `BUILD_DATE` in `s_pl29.c`); the code wins over the summary. The Collection removed it, then restored it as an option.
- Gambit's snapback and Cajun Strike glitch: arcade and Dreamcast; fixed on the Xbox 360 and PS3; not on the PS2 (FAQ, producer statement). Our build: has it (no `#if`; the byte past `strike_dir` depends on the binary's layout).
- Guile blade lock and the team-hyper trick: arcade and Japanese Dreamcast; the American Dreamcast patched it (SuperCombo summary). Our build: closed, `atck_level = 1` under `BUILD_DATE >= 20000412` (`s_pl02.c:187-190, 278-280, 2464-2466, 2485-2487`).
- Hyper combos set the attack level in later discs: the same one-line fix for Sakura (`s_pl22.c:360-384, 3018`) and Captain Commando (`s_pl38.c:415, 422`). Our build: fixed.
- Guile Flash Kick projectiles that stay at the bottom of the screen: patched out of the Western Dreamcast and the Collection (EventHubs summary); a different glitch from the blade lock (`02-G2`). Our build: not examined here.
- Cable's Hyper Viper Beam and Crackdown and Omega Red's hyper: "from the Japanese disc on" the move starts with its own attack set, not the one before it (`s_pl17.c:1342, 1592, 1734, 1872`; `s_pl30.c:1112`, `BUILD_DATE >= 20000303`). Our build: has the fix.
- Captain America's Final Justice: from the European disc on, the strike starts on the frame the victim lands (`s_pl0b.c:2264`, `BUILD_DATE >= 20000412`). Source: code-garnet. Our build: has the later behaviour; the one-frame gap of the arcade is closed.
- Captain Commando's K-throw hold: on the USA disc the hold has a 120-frame time limit and presses count for the first 120 frames only (`s_pl38.c:2153, 2385`, `BUILD_DATE >= 20000529`). Our build: has it; the Collection patched the "143 damage" separately (port-only).
- Victim's hit stop in `hit_data_set`: assigned only from the USA disc (`hit.c:208-213`, `BUILD_DATE >= 20000529`); earlier discs lost it. Source: code-jasper. Our build: has it.
- SonSon POW freeze: Japanese arcade; the arcade board reads an undefined stack word in `shl14_02_catch` (`shl14_02.c:~216-228`); `HOST_PORT` sets it to 0. Source: code-onyx. Our build: the PC port cannot show the freeze.
- Servbot and Gambit 999-hit glitch, Servbot and SonSon glitch: Dreamcast only (FAQ). Our build: causes not found or partly found (code-onyx); unknown.
- Ruby Heart's random Start-button glitch: arcade only (Neoseeker summary). Ruby's ghost glitch (SYS-G4): arcade and Dreamcast; our build has it.
- Arcade scoring and point differences (`s_play.c:525-541, 588`; `vs_sys.c:974`, `BUILD_DATE >= 20000412`): Japan's first game gave more points, a ranking is not shown in a network game; not gameplay. Our build: the later values.
- Japanese Dreamcast only: the online Network Battle; removed from the American Dreamcast (Wikipedia, rq87). Our build: `HOME_NETWORK` code present on `TARGET_DC`.
- Xbox, PS2, Xbox 360, PS3 and Collection differences: see Port-only. Abyss-only: ignored.

## Tournament rules

One line each, with its source.

- Evo rulebook (about 2010, quoted in a 2013 Smashboards thread, search summaries): the Gambit glitch is a tournament game violation; the Juggernaut glitch is allowed; stopping a game to report a Juggernaut glitch forfeits the round for the player who stopped it. (web-official)
- Evo general rules (evo.gg/rules): accidentally pausing forfeits the round (with an "Inevitable Defeat" exemption); intentionally triggering a known bug that stops the game is a game loss; an unintentional bug has no penalty and the referee decides; MvC2 is not named. (web-official)
- Evo 2024 Community Showcase MvC2 (start.gg summary): game-breaking glitches banned; stalling with post-KO dead-body infinites banned (repositioning allowed). (web-official)
- Evo 2025 MvC2 (search summary): Arcade Classics version, double elimination, Turbo 2, One Button Specials off, "Cyttorak Power-Up effects on tag" kept on; the glitch rule text was not found. (web-official)
- Fight Kingdom 2025 (updated 2025-04-17): glitches that crash or freeze the game or remove the opponent's control for good are prohibited (the Ruby Heart glitch is the example); MvC2 (PS4, Turbo 2, 99 seconds): the winner must keep team order and assists, "switch glitch OK", no game-breaking or game-stalling glitches (dead-body infinites, infinite y-boost tricks); Low Tier side event (Turbo 1): the Juggernaut power-up glitch is banned. (web-official)
- Romneto's Mid Tier rules (wiki Tiers): banned glitches are the Juggernaut power-up, Gambit offscreen, Ruby offscreen and freeze, Morrigan offscreen, B.B. Hood plus Venom and Mega Man glitches; banned assists Commando (AA) and Tron (projectile). (wiki)
- SRK Low Tier League (wiki Tiers): God and High tier banned, Tron-Y banned; no glitch named. (wiki)
- Marvel 2 Mixtapes Vol. 1 and 2 (search summary): the Juggernaut glitch is allowed, game-freezing glitches are not; Vol. 1 allows One Button Dash, Vol. 2 bans macros that bind more than one button. (web-official)
- Neoseeker thread (search summary): the Juggernaut power-up glitch is allowed; a Captain Commando or Spiral throw glitch is tournament-legal. (web-community)
- MLG (Upcomer): Viscant said "outside of literally game-breaking glitches, nothing in these games is banned". (web-official)
- Dead body: soft-banned; carrying the opponent to the corner is allowed, repeated juggling to burn time is not (SuperCombo System summary). (web-community)
- Gambit snapback and Cajun Strike: "banned from play in most tournaments because of its game breaking ability" (FAQ); the assist 2 snapback bug is "banned in tournaments", "forced to forfeit" (GameFAQs 10322 summary). (FAQ; wiki)
- Assist kills by a repeated launcher on the assist: "usually allowed" in tournament play (GameFAQs 22349). (gf-G)
- The Juggernaut power-up is the one rule on which the sources disagree: allowed in the 2010 Evo rulebook, Mixtapes and Evo 2025 (on); banned in Fight Kingdom's Low Tier and Romneto's Mid Tier. The user's decision on SYS-G6 can follow either.
