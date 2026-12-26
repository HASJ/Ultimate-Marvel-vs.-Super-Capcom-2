# Iron Man (33)

[9 items kept (1 glitch, 2 unblockables, 5 infinites, 1 quirk), 9 dropped as ordinary move properties or unsupported claims. Sources: see ../sources.md]

Dropped: the Jab Repulsor Blast hit count changing the Proton Cannon result (a combo property of a multi-hit hyper); the mistimed Captain Sword DHC into Proton Cannon, the 120 and 205 hit delayed hypers and the 45-hit mash table (properties of a multi-hit hyper); Captain America's Hyper Charging Star beating the Proton Cannon (a hyper against a hyper); the chaos-bug, thick rear air hurtbox and small downed rear presence notes from Joo's dummy sheets (hurtbox data, no fault named; see 2d-G1 for the chaos bug); Smart Bombs nullifying Cable's beams from above; the assist, Unibeam, `2MP`, `2MK` and flight notes (move properties; the flight timer is 480 frames in the code, `lw->fly_timer = 480`, `src/s_pl33.c:1669`, the sources say 383); Rogue Power Drain behaviours (that page); the "guard break setup after Proton Cannon" (the wiki gives no detail); the victory-flight `D+HK` repeat (after the KO, no effect on play).

Iron Man's flight, jump attacks and his loops are the same code as War Machine's (`src/s_pl33.c` and `src/s_pl2e.c`). Read this page with `2e-war-machine.md`. Code: `src/s_pl33.c` (moves), `src/shl33_03.c`, `src/shl33_04.c` (the Proton Cannon's hit and beams), `data/hit_dt33.c` (hit rows). The Proton Cannon is `sp_proton` (`proton_init` to `proton_end`, `s_pl33.c:1743-1853`); its hit row is `pl33_at_proton` (`data/hit_dt33.c:104`, `A_HYPER`) and the beams use `pl33_at_proton_beam` (`hit_dt33.c:95`, `A_HYPER`).

## Glitches

### 33-G1 Support repeats `up+HP` as an assist after a `up+PP` command (Support-to-assist bug)
- What happens: under Joo's Support-to-assist cross bug, if Iron Man is a support and the last command of the delayed move was `up+PP`, he repeats `up+HP` as an assist until he leaves ("the lever direction is judged").
- How: the Support-to-assist DHC set-up; the last input is `up+PP`.
- Sources: Joo `07_System` sheet 4 item 7 (line 263).
- Versions in the sources: not stated.
- Cause: partly found. The jump heavy punch takes its move from the lever held at the attack: `if( pl_w->atck_lever & KEY_UP )` picks `pl33_at_jup_hp` (`src/s_pl33.c:456`; the kick form is at line 516). A support that keeps the old `atck_lever` repeats that choice. Why it repeats for the whole stay is the cross bug itself, which is not Iron Man's. Confidence: low.
- In our build: unknown.
- The mod today: nothing.
- Fix idea: none until the cross bug's cause is known (see 0f-G1 for the family).
- Recommendation: **keep**: a symptom of a system bug that no Iron Man code decides; fix it there.

## Unblockables and guard breaks

### 33-U1 Proton Cannon as a DHC cannot be guarded on its first hit
- What happens: Proton Cannon (`QCF+PP`) done as a Delayed Hyper Combo cannot be blocked on its first hit at any distance, unless the defender is already in guard stun. The wiki names Dhalsim's Yoga Strike (it "does not cause a guard frame, which enables unblockable DHCs for characters like Iron Man, even from full screen").
- How: any hyper, then the Proton Cannon as the DHC.
- Sources: code-jasper.md "Unblockables from missing proximity guard, and unblockable DHCs"; SuperCombo wiki Dhalsim page (lines 432, 446).
- Versions in the sources: not stated.
- Cause: the general flash rule, not Iron Man's data; see 0f-U2 for the whole path. During the flash the opposing side does not run (`player_move`, `src/pl_main.c:211-216`), `hit_work_set` and `hit_ck0` register nothing (`src/hit.c:41, 282`), and when it ends `hyper_ef_nml_move` gives every opposing fighter `hit_stop = 10` (`src/hyper_ef.c:84-87`), so for 10 frames the defender cannot start a guard. The DHC partner runs its start-up inside the flash: `proton_init` sets `stop_move_flag = 0xff` and `stop_move_timer = 16` when `team_type == 6` (`s_pl33.c:1745-1748`), and `proton_move` and `proton_shot` refresh the timer to 2 each frame. The beam parts are created at the `cg_type & 2` frame (`shl33_04_set`, `s_pl33.c:1800`), so they reach the defender inside the 10 frames at any distance. Confidence: high for the mechanism, medium for "at any distance" (not measured).
- In our build: yes, shown in round 1 (weakly, read from the trace): Dhalsim's Yoga Strike, then a DHC into Iron Man's Proton Cannon; Ken (P2, auto guard) is in act 1 (no guard stun) from tick 65 to 149 while the beam pushes him back, and goes into guard only at tick 151. With Ryu's Shinku Hadoken first he is already in guard, the page's exception.
- The mod today: nothing (system.md's guard protection starts only after a guarded hit; the 8 frames of auto guard are for landings).
- Fix idea: the system fix of 0f-U2: do not hold the defender's act for 10 frames at the flash's end, or give the defender `auto_guard_timer` frames when `game_stop` ends. Iron Man needs no change of his own.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): the Proton Cannon as a DHC stays unguardable on its first hit for a defender not already guarding; Iron Man is the best-known user of the rule. Kept here as the pointer.

### 33-U2 Guard break: jumping up+roundhouse, then jump normals ending in up+fierce
- What happens: the defender blocks `J.UP.Roundhouse` in the air, then cannot guard again before the follow-up hits.
- How: `J.UP.Roundhouse / J.Jab, J.Strong, J.Forward, J.UP.Fierce` (the Shoryuken.com list quoted in a guide).
- Sources: GameFAQs 9003 ReCharredSigh (line 2812, as relayed, not tested).
- Versions in the sources: not stated.
- Cause: the original one-air-action rule: after a block in a normal jump the air guard stayed spent until landing (`jump_atck_ck`, `src/pl_act.c:1051-1057`). Confidence: high for the rule, not tested for this string.
- In our build: no for the rule-based break. `jump_guard_ck` returns 1 always (`src/pl_act.c:1041-1045`); only a real gap between the hits (frame data) could still land.
- The mod today: system.md, Guard: no limit of one air guard per normal jump.
- Fix idea: none.
- Recommendation: **covered**: the rule is gone.

## Infinites and loops

### 33-I1 Midair re-jump infinite (`[jump] j.LP, j.MP, [pause] j.LK, [pause] j.uf+HP` xINF)
- Loop: `[ [jump] j.lp, j.mp, [pause] j.lk, [pause] j.uf+hp ] xINF` (Joseph Christopher); the low or corner variant `[jump] j.lk, [pause] j.mk, [pause] j.uf+hp`; the FAQ's Infinite 1 `HK, /\, sj.LK, sj.MK, sj.HP, sj.HK(OTG)(\/, re-jump straight up, j.LK, j.MK, j.Up+HP)`; afroshouji's `*1` (corner, sj.Roundhouse OTG starter) and `*2` ("can be done anywhere"); Gophn: `Jumping LP, MK, upward HP, repeat`; Vegita: `j.LK, j.MP, j.LK, up j.HP`; the wiki: "THE infinite combo", near universal, `j.8HK` start; the first notation of GameFAQs 8272: `J.Short, J.Forward, C.Short, C.Strong, S.Fierce, Jab-Unibeam, Jump(Jab, Strong, U.Fierce), Jump(Short, Strong, Forward, U.Fierce), Jump...` ("the Unibeam starts the infinite cycle"; after U.Fierce, jump again and repeat the three attacks starting with J.Short because J.Jab will probably miss). Repeating part: a midair re-jump chain ending in `j.u+HP`.
- Conditions: an airborne opponent; the corner for `*1`; starters and helpers named are `c.LK, c.HK, [jump] sj.df+HP`, air dash down-forward, assists from Cyclops, Psylocke, Doom, SonSon and Iron Man, Strider's Ouroboros tag-in attack, or a `j.uf+HP` guard break.
- Sources: GameFAQs 12007 Joseph Christopher (lines 504-529); GameFAQs 8167 afroshouji (lines 3011-3024); MvC2 glitches and infinites FAQ (Will Moose, lines 368-370); GameFAQs 22349 Jeff Chan (lines 2281-2282, 3285); GameFAQs 7457 Gophn (lines 55-56, 73-81); GameFAQs 21587 Vegita (lines 472-482); GameFAQs 8272 PhatDan81 (lines 970-982, not stated as tested); SuperCombo wiki Iron Man page (line 211).
- What ends it in the original: the game's "undizzy" at about 50 hits (12007 says to cancel into Proton Cannon on landing before that); the sources add that mashing does nothing and the timing differs by the opponent's size.
- Against PDS: normals only. `j.LP`, `j.MP`, `j.LK` and `j.u+HP` (`pl33_at_jup_hp`) are separate counted moves, one use each per loop (`pl_pds_on_hit`, `src/pl_pds.c`; key `pl_type`, kind 1, `atck_no`). Three free loops; from the 4th each loses its strongest property (the air recovery refusal, then the hit stun, in steps); the 7th loop frees the opponent. Damage is 80% of the loop before. The re-jump needs the `jump_atk_cnt` nibbles (see 2e-Q1), which PDS does not change, but it does not need to. Not tested.
- Recommendation: **covered**: PDS ends it by about the 7th repeat. Same as 2e-I2.

### 33-I2 Corner Repulsor Blast loop (`Iron Man17`, wiki "corner infinite")
- Loop: Joo `Iron Man17`: `(LP, crouching MP > Repulsor Blast) xN`; the wiki: a corner Repulsor Blast infinite when Iron Man has his back to the corner (Repulsor Blast is `HCB+P`); GameFAQs 8272: "Back to corner", `S.Short, C.Strong, Repulsor Blast, S.Jab, C.Strong, Repulsor Blast...`.
- Conditions: Iron Man's own back in the corner; Joo lists target `Ruby`, pattern 3.
- Sources: Joo `01_Combo` sheet 004 (line 344); SuperCombo wiki Iron Man page (lines 201, 212); GameFAQs 8272 PhatDan81 (lines 976-977, not stated as tested).
- What ends it in the original: not stated.
- Against PDS: `5LP`, `2MP` and the Repulsor Blast (a counted special) once each per loop: free to the 3rd loop, the opponent freed at the 7th.
- Recommendation: **covered**: PDS.

### 33-I3 Trapped-in-corner ground loop (FAQ Infinite 2: `LP, Down+MP, LP`)
- Loop: `You trapped in corner (LP, Down+MP, LP)`.
- Conditions: the FAQ writes "You trapped in corner", meaning Iron Man's own back in the corner (compare 33-I2).
- Sources: MvC2 glitches and infinites FAQ (Will Moose, lines 372-373).
- What ends it in the original: not stated.
- Against PDS: three normals, each counted once per loop: freed by about the 7th loop.
- Recommendation: **covered**: PDS.

### 33-I4 Corner Juggernaut Smart Bomb loop (`Iron Man01`)
- Loop: Joo `Iron Man01`: `(crouching HP > Smart Bomb) xN`.
- Conditions: Juggernaut in the corner; patterns 2, 169 and 217 ("can loop but cannot be generated").
- Sources: Joo `01_Combo` sheet 004 (lines 343, 524).
- What ends it in the original: `xN` in the sheet; no limit named.
- Against PDS: `2HP` and the Smart Bomb are counted moves, once each per loop: freed by about the 7th loop.
- Recommendation: **covered**: PDS.

### 33-I5 Air-dash loop on Colossus (`Iron Man25`)
- Loop: Joo `Iron Man25`: `(SJ, LK, forward air dash, LK MK HP, land) xN`.
- Conditions: the opponent is Colossus; pattern 95.
- Sources: Joo `01_Combo` sheet 004 (line 345).
- What ends it in the original: `xN`; no limit named.
- Against PDS: `j.LK` twice, `j.MK` and `j.HP` once per loop: `j.LK` reaches its 4th use in the 2nd loop, so the loop ends sooner than the others. Not tested.
- Recommendation: **covered**: PDS.

## Quirks

### 33-Q1 Unfly mode (shared with War Machine)
- What happens: after being hit in the air by a move that does not knock him down, he keeps full air actions through flights, landings and super jumps. The part that matters to Iron Man's loops (33-I1) is that the jump attacks stay available.
- How: see 2e-Q1.
- Sources: see 2e-Q1 (SRK thread "Fly/unfly"; code-jasper.md "Unfly").
- Versions in the sources: not stated.
- Cause: the same as War Machine's: `fly_init` (`src/s_pl33.c`) and `fly_end` do not reset `jump_atk_cnt`, which `act_air_recover` set to 0xFF (`src/pl_act.c`). His gate `jump_atck_ck` (`src/s_pl33.c`) tests one nibble per button. Confidence: high.
- In our build: fixed (F11). Before: yes for the attack half, shown in round 3 (weakly: two air punches against the control's one, because the flight cancel leaves only about 37 ticks of fall): Ryu's Shoryuken launches Iron Man, he air recovers, takes off in Flight, cancels it with a second QCB+KK and throws two air LPs in the one fall (`jump_atk_cnt` 0xED after them; a plain jump allows one); the air guard half is gone (`jump_guard_ck` returns 1, `src/pl_act.c`).
- The mod today: the store is gone, an air recovery or the recovery out of a hold gives one punch and one kick (`act_air_recover`, `src/pl_act.c`; `caught_blow_fix_fly`, `caught_slam_hard_fly`, `caught_shock_fly`, `src/pl_main.c`); unfly is a move, 22+KK (`src/pl_unfly.c`; [system.md](../../balance/system.md), Unfly). The guard half went earlier (`jump_guard_ck`, `src/pl_act.c`).
- Fix idea: done (F11).
- Recommendation: **fix** (the user, 2026-12-16): the unfly glitch is removed from every flier, and unfly becomes a move of its own: 22+KK enters it and it spends meter to stay on (F11, [SYS-Q2](../system.md)). The user, 2026-12-22: 22+KK takes off, in half the frames of the normal flight.

## Port-only

None documented.
