# Dhalsim (25)

[9 items kept, 9 dropped as ordinary move properties, pointers or claims without a cause. Sources: see ../sources.md]

Names merged: Dhalsim, Sim (no source uses "Sim" for him as a name).

Dropped (9): Dhalsim teleporting back to the ground when knocked up (GameFAQs 7664, no recipe and no cause; the only teleport code, `teleport_init`, `src/s_pl25.c:1661`, runs from a command only); Yoga Inferno "freezing Zangief in the air" for full damage (a multi-hit flame on an airborne body; the author's observation, no fault found); Yoga Smash's 91 hits and random mash value (a throw property, `com_catch_hit`, `src/s_pl25.c:2714`); the Drill Kick forcing Normal Jump Mode (the air dives set `sjump_flag = 0` on purpose, `lever_atck0_move`, `lever_atck1_move`, `src/s_pl25.c:1001,1065,1080`; the wiki lists it as a feature); Joo's Fuyuu and flight, air-state, hurtbox, trajectory, FSD and recovery notes (property tables); "Yoga Inferno = unavoidable" (Joo's knockdown list, a hit property); the pointers for Hulk (Gamma Crush with the Dhalsim-Y assist), Rogue (Power Drain), Cyclops (the Dhalsim AAA launch) and Anakaris (the doll infinite with the Dhalsim antiair assist), which belong on their own pages; the video list and coverage tables (no recipes); and the SRK Wolverine/Thanos "frozen in the air" video (the cause is Wolverine's air throw after a capture assist, not Dhalsim).

## Glitches

### 25-G1 Yoga Teleport resets every air counter, so he can teleport and air dash forever
- What happens: "his runaway teleport (b,d,db+2p), besides being a move that can be done in mid-air indefinitely, resets his air dash counter, meaning as long as he teleports, he can also air dash forever!" Other lines of the same claim: the "infinite runaway ... teleport at the top of the screen, nigh untouchable"; "he can super-jump, airdash, teleport, airdash, repeat ad nauseum, all the while calling assists to wreck you" (only Blackheart's and Capcom's antiair assists reach him); the wiki's "resets your airdash when used in midair" and Joo's "restored" list (Yoga Teleport comes back after the usual air-action limit). Also done on the ground and in the air "repeatedly just to be annoying" against beam supers.
- How: Yoga Teleport (b,d,db+PP or KK, or f,d,df) in the air, then an air dash; repeat.
- Sources: GameFAQs 12007 Joseph Christopher (lines 316-324); 24457 Vegita SonSon Part 2 (lines 3097-3098, 3316-3317); 57829 b0x0rzkirb0 Hayato FAQ (lines 1732-1740); 7664 Sailor Bacon (lines 231-233, 320-322); SuperCombo wiki Dhalsim page; Joo 003 air-action sheet. Tournament rules ban Dhalsim in the Low Tier event (web-official), a hint that it is real.
- Versions in the sources: not stated.
- Cause: found. `teleport_init` (`src/s_pl25.c:1661-1677`), when he is in the air, clears `jump_com_cnt`, `jump_dash_cnt`, `air_jump_cnt` and sets `jump_atk_cnt = JATK_ONE`, so the air dash, the air action and the air normals are all back. The command check (`teleport_0_ck` to `teleport_3_ck`, `:193-263`) lets a normal jump teleport once per `jump_com_cnt`, but `teleport_init` clears that count, and a super jump (`sjump_flag`) has no test at all. There is no teleport counter and no height limit. Confidence: high.
- In our build: yes, shown in round 1: one super jump, Dhalsim teleports in the air, air dashes, teleports again, air dashes, teleports a third time and air dashes a third time before he lands (acts 29 and 26 alternating); the mod does not stop it. No `BUILD_DATE` block on it.
- The mod today: nothing. Guard on air dash and reverse beat do not limit it; PDS counts hits, not movement.
- Fix idea: count teleports per jump in `PL25_LOCAL_W` (cleared on landing, `pl_land_ck`), or stop `teleport_init` clearing `jump_dash_cnt`. Touches `src/s_pl25.c` only.
- Recommendation: **decide**: the wiki and the guides treat it as his identity (a runaway, not a combo); the user decides whether the mod keeps it.

### 25-G2 Yoga Flame and Yoga Blast: Dhalsim freezes when the flame disappears
- What happens: Joo's bug list: "Dhalsim yoga flame freeze": the flame "continues for a duration; ends when the counter reaches a value; if the flame disappears mid-way, the counter stops and freezes."
- How: Yoga Flame (hcb+P) or Yoga Blast (hcb+K, the flame up high) in a place or timing where the flame is removed before its animation ends.
- Sources: Joo 07_System sheet 2, AK item 92 and bug list.
- Versions in the sources: not stated.
- Cause: found in outline. Dhalsim's side waits in `sp_frei_wait` and `sp_brast_wait` (`src/s_pl25.c`), which do nothing until the flame's `ef_end_flag` is set. The flame set it only when its own animation ended (`shl25_01_move`, `src/shl25_01.c`; `shl25_03_move`, `src/shl25_03.c`). The flame's two other exits, the flame leaving the screen across (`scr_in_x_ck`, `src/o_sub1.c`) and his `char_no` changing, called `*_end` without setting the flag. There is no timer in the wait routine, so he stayed in it, unable to act, until he was hit or the round ended. A third way the flag stayed 0 is that the flame is never made: `sp_frei_shot` set `ef_end_flag` 0 and went on to `sp_frei_wait` whatever `shl25_01_set` returned, and `shl25_01_set` returns NULL when `work_get` finds the work pool empty (`src/s_pl25.c`, `src/shl25_01.c`). In play only the empty pool is left as a trigger: the screen's edge holds Dhalsim, as an assist too, so the flame never leaves the screen; a clash ends the flame through its last animation, which sets the flag. The Yoga Blast has the same code (`sp_brast_shot`, `shl25_03_set`) and froze the same way. Confidence: high for the mechanism.
- In our build: fixed (F22). Shown in round 4 for the empty pool (the harness emptied it, `fillworks:0`): Dhalsim casts the Yoga Flame, no flame is made (`WORKFAIL` at the shot), he reaches `sp_frei_wait` (`routine_2` 3, act 21) with `ef_end_flag` 0 and stays there to the end of the pass; the control's flame comes and goes and he is free at tick 217. A pool with room for the flame (`fillworks:3`, `fillworks:8`) did not freeze him. The wall placements (round 3) ended normally, so `scr_in_x_ck` and `char_no` exits were not reached.
- The mod today: with no flame he goes on to the move's ending, and every way out of the flame sets the flag.
- Fix idea (done, and `sp_frei_shot` and `sp_brast_shot` look at the NULL): set `ef_end_flag` in `shl25_01_end` and `shl25_03_end` (all exits), or give the two wait routines a time limit. Touches `src/shl25_01.c`, `src/shl25_03.c`.
- Recommendation: **fix**: the one-line flag in the shared exit path is safe and removes a lock-up. Needs a test run to find the trigger and confirm (a flame clashing with a shot, Dhalsim at the wall).

## Unblockables and guard breaks

### 25-U1 Yoga Strike gives no guard cue, which makes DHCs and assists unblockable
- What happens: the wiki: Yoga Strike "does not cause your opponent to perform any guard frames. Can be used to set up unblockables with characters who have an instant DHC", "even from full screen" (Iron Man's Proton Cannon the example). Shoryuken threads: Yoga Strike DHC into Proton Cannon (28108, DJ-B13 video; "within a 2-3 frame cancel"; "there must be nothing else on screen to block"); a fast assist timed just before the Strike's start, such as Psylocke, Cammy or Cyclops AAA, then Strike, makes the assist unblockable (System_1, 2005); fire, then Strike, then DHC into Hyper Sentinel Force makes the fire unblockable if the opponent drops onto it. Joo's DHC table lists "Dhalsim 236+KK" among the supers whose start "does not force the opponent to block". The "unblockable DHC trick" of the Shoryuken glitch list (14340) is the same.
- How: Yoga Strike (qcf+KK), cancelled within a few frames into an instant super (Proton Cannon, Hyper Sentinel Force), or an assist timed to land when the Strike starts.
- Sources: SuperCombo wiki Dhalsim page; SRK 28108 (gouki10, Murakumo, 2007), 14340 and 3 (System_1, 2005); Joo data_dhctimes (via zachd).
- Versions in the sources: not stated (the 2005 posts are arcade-era).
- Cause: found. A defender enters guard only when the other side has a work with the ATK flag out (`pl_guard_req_ck` and `em_atck_out_ck`, `src/pl_act.c`). All 11 frames of Yoga Strike's start animation, `pl25_super_01` (`data/char_25.c`, about 40 game frames), had `atck` 0. His Yoga Inferno start, `pl25_super_00` (`data/char_25.c`), has ATK. Then the flash freezes the defender and gives it 10 frames of hit stop (`hyper_ef_nml_move`, `src/hyper_ef.c`), in which it cannot start a guard. A defender not already in `N_GUARD` is never in guard when the first hit lands (`guard_ck`, `src/pl_dmg.c`). The Strike itself is an air grab (`pl_catch_ck`, `src/hit.c`), and `catch_ck` (`src/hit.c`) refuses a fighter in guard, so the leap must not carry the flag. The stance test there is why Dhalsim cannot Strike an incoming grounded character. Confidence: high (measured) for the assist trick.
- In our build: fixed (F8). Before, the Ryu assist (A1) landed a full hit (20) on a defender who held back when Yoga Strike (236+KK) started 9 to 15 ticks after the call, and was guarded (chip 2) at 8. The DHC into Proton Cannon was guarded in all 11 timings tried.
- The mod today: the first two frames of `pl25_super_01`, up to the flash, carry ATK, so a defender who holds back is in guard before it. The leap has no flag, and the grab catches a jumper who holds back in the air (6 of 6). The price: a defender who taps up-back in the last ticks before the Strike starts and then holds back is still on the floor when the flag comes up, goes into ground guard, never takes off and is missed (4 of 23 start ticks at a gap of 110; before the fix he was caught at all 23). If he keeps up-back held he is still caught, 5 or 6 ticks later. Neutral and forward jumps are caught at the same start ticks as before. Same cause as Sakura's 22-U1 and Hood's 1f-U1.
- Fix idea: done with ATK on two frames, not on all 11: with all of them the defender is in guard when the grab arrives and it never catches him (0 of 6). The first of the two does the work and has the price: with the flag on it alone both stay the same, with the flag on the second alone the back jump is caught again and the assist is unblockable again (7 of 8).
- Recommendation: **fix**: the data fix is one animation. Needs a test run: Strike DHC into Proton Cannon against a dummy holding back, with `MVC2_GUARD_TRACE=1`, before and after.

## Infinites and loops

### 25-I1 Original FAQ Infinite 1: sj.LK, air dash down, sj.LK, land
- Loop: `(/\, sj.LK, Air Dash Down, sj.LK, \/)`; the parentheses are the only mark of what repeats.
- Conditions: not stated; presumably a super jump into a hit that makes the air dash down and second LK link.
- Sources: FAQ (Will Moose 2001, Dhalsim, lines 315-324); the GameFAQs Infinite FAQ lists Infinite 1 and 2 for him (not opened).
- What ends it in the original: nothing stated.
- Against PDS: each air LK is counted per use (reverse beat gives each normal once a string, so the repeat needs a new string every cycle); hit stun is cut from the 4th use and he is free by about the 7th.
- Recommendation: **covered**.

### 25-I2 Original FAQ Infinite 2: dash + LP, c.MK
- Loop: `(Dash+LP, Down+MK)`.
- Conditions: not stated.
- Sources: FAQ (Will Moose 2001, Dhalsim, lines 315-324).
- What ends it in the original: nothing stated.
- Against PDS: two counted normals repeating: free by about the 7th cycle. Suki-cancelled c.HK, which System_1 lists for him with Cammy, Iron Man, Magneto and Jin (SRK 14348), is on Cammy's page (24-I6): covered the same way.
- Recommendation: **covered**.

### 25-I3 Flight loop: hold up-forward, tap LK
- Loop: `(flight) Hit out of air with 3 - hold UF,3,3,3,3...` (in the guide's legend `3` is LK); pause for a split second between hits to avoid the medium kick. Repeating part: the air LK in flight.
- Conditions: Dhalsim's float (flight) with the opponent in the air.
- Sources: GameFAQs 8115 Charles Grey (lines 122 and 131), credited to elff_zero@yahoo.com, Dreamcast; not stated as tested by the author.
- What ends it in the original: not stated.
- Against PDS: one move, the air LK, repeated: 3 free uses, then a property goes at each use (the air recovery refusal first), then the hit stun is cut; about the 7th use frees the opponent, and each repeat deals 80% of the use before. Reverse beat allows an air normal once per string, so each LK needs a new action, which the pause provides.
- Recommendation: **covered**: PDS ends it.

(The teleport runaways are not combos: see 25-G1.)

## Quirks

### 25-Q1 Yoga Strike locks the camera on Dhalsim
- What happens: the camera is held on the Strike by the exception modes the move sets.
- How: Yoga Strike connecting.
- Sources: not stated by any source; found in the code while reading the move.
- Versions in the sources: not stated.
- Cause: `strike_catch` sets camera mode 5/5 (`scr_excep_set( pl_w, 5, 5 )`, `src/s_pl25.c:2110`, when he lands with the victim) and `strike_slam` (`:2200`) calls `SCR_EXCEP_SET` on release; `scr_excep_ck` (`src/scr.c:1319`) clears it only on the victim's state. The same mechanism as Charlie's 21-Q1 and Cammy's 24-Q2. Confidence: medium (not run).
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**.

### 25-Q2 An air-blocked Yoga Inferno lets the defender drift behind Dhalsim
- What happens: "GLITCH: If air-blocked, they may 'drift' behind you by the time the super ends." The guide's author means Yoga Inferno (`QCF+PP`, the flame super).
- How: Yoga Inferno against a defender who blocks it in the air.
- Sources: GameFAQs 8115 Charles Grey (line 91), Dreamcast; not stated as tested.
- Versions in the sources: Dreamcast.
- Cause: not found. The super is a 96-frame flame sweep in which Dhalsim stays where he is (`inferno_move`, `inferno_flame`, `src/s_pl25.c:1801-1850`; `pl_w->type = 0x60` counts the frames) and fires `shl25_04` flames; nothing in his code moves the defender. The drift is the defender's own air-guard momentum carrying him past Dhalsim in the many frames of the super, which was not traced. Confidence: not found.
- In our build: unknown.
- The mod today: nothing.
- Fix idea: none until the drift is measured (the air-guard push of the defender per hit).
- Recommendation: **keep**: a side effect of a long multi-hit super against an air blocker; harmless. One test run (air-blocked Inferno against the dummy, log `pos.x` of both) would settle it.

### 25-Q3 A Yoga Strike cancelled by a delayed hyper throws the victim up with no damage
- What happens: if the Yoga Strike (`QCF+KK`, the air grab) is cancelled with a delayed hyper combo, the caught opponent is sent upward in a spin reel with no damage, and "Not throw escapable".
- How: Yoga Strike connects, then a Delayed Hyper Combo (a DHC) while Dhalsim holds the victim.
- Sources: GameFAQs 8115 Charles Grey (lines 94-96), Dreamcast; not stated as tested. The Dhalsim case of the system item SYS-Q6.
- Versions in the sources: Dreamcast.
- Cause: `change_hyper` calls `catch_ko_ck` (`src/pl_team.c:483`), which sends a held victim into `dm_ko_set3` (a launch with `recover_ng_flag = 1`, no air recovery) when his `catch_type` is 0 or 13 (`src/pl_dmg.c:2525-2533`). Whether the Strike's victim has such a type before the slam (`strike_slam` sets `catch_type = 1` only at the release, `src/s_pl25.c:2198`) was not read, so the path for the Strike is not shown. Confidence: low.
- In our build: yes if SYS-Q6 applies (no `BUILD_DATE` block on this path).
- The mod today: PDS leaves holds as they are; a counter-tag is refused while the fighter is held.
- Fix idea: none; see SYS-Q6 and SYS-G3.
- Recommendation: **keep**: a combo tool with no harm, as SYS-Q6 says; check the Strike case with a test run only if the user wants the catch type settled.
