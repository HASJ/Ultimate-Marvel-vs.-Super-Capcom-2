# Cable (17)

[13 items kept, 31 dropped as ordinary move properties, false claims, other characters' items or system items. Sources: see ../sources.md]

Move names: Hyper Viper Beam (HVB, QCF+PP, hyper), Air Hyper Viper Beam (AHVB, the same command in the air), Time Flip (QCF+KK, hyper), Viper Beam (QCF+P), Psimitar (F, D, DF + P), Psy-Charge, Crackdown, Electrap (QCB+K, the grenade). Commands: `com_*` in `src/s_pl17.c:31-40`. Cable's files: `src/s_pl17.c`, `src/shl17_00.c` to `shl17_06.c`, `data/hit_dt17.c`.

Dropped (31): ordinary properties (HVB missing a crouching opponent at point blank, the taunt loop, Time Flip's pop-up and gunshot front/back, the invisible HP bullet and its 4 shots, 5HK's super jump window, 2HP unfly, Iceman taking no chip from beams, bombs and Tron's boulder that act on Cable as a target, Tiger Knee giving "an air version of any super" and the Tiger Knee not cancelling from s.RH, super jump cancel before the hit, Joo's property tables and "probably impossible" cells); other characters' items (Roll's limiter, Mega Man's DHC, Hulk's, Strider's and Omega Red's moves, Akuma's loop on a crouching Cable, the Storm assist teleport); system items that name Cable (the one-hit flying screen and the camera break after `sj.gun`, `dm_air_combo_ck`, `src/pl_dmg.c:2152`, carried by a DHC through `nw->combo_cnt`, `src/pl_tag.c:371`; the tag-in combos (GameFAQs 10916 lists three Cable moves as "Can connect off tag-in for unblockable combo": the opponent is in hit stun from the tag and cannot block, an ordinary combo), the "delayed hyper" 120 hit report, the dead-body question, the trap with a grenade and an assist, which is a trap and not a loop); claims by one poster that the poster himself doubts (the c.LK unblockable after an AHVB cross-up, "dead Cable assist becomes unblockable"). Port-only items are in their own section.

## Glitches

### 17-G1 Timelock: a grenade and Spider-Man's (or Thanos's) capture assist freeze the opponent
- What happens: the grenade (Electrap) and the assist hit together. The opponent's main character, and sometimes the assist, stay frozen in a hit pose until another hit lands on them.
- How: Cable close; the opponent calls Spider-Man (Alpha, the Web Ball) with a tall main; about a quarter second later Cable throws the LK grenade (63214 LK as the FAQ writes it). The Thanos capture assist is a newer listing of the same thing. In the runs the grenade (`214+LK`) held only a fighter already in hit stun (a standing one made it burst with no hold, a Hulk is not put into hit stun by a heavy punch), so Cable hit him first (2HP) and threw it; the assist came in about 30 to 45 frames before the grenade caught him, so the Web Ball reached Cable inside the hold (earlier it missed, later it came too late).
- Sources: FAQ (Will Moose 2001, "Timelock Glitch", lines 838-846); web-community glitch 13 (KDX, first-hand report); web-official (official list, "Cable timelock with Spider-Man assist"); code-slate.md "Cable Timelock".
- Versions in the sources: Dreamcast and arcade.
- Cause: both shots hold with `pl_ef_catch_set` (`src/pl_act.c:863`), which writes the pointers into the owner's work, not into the shot: `ew->catch_w = em_w` with `ew = &pl_work[pl_w->work_no]`. The Web Ball holding Cable overwrites Cable's `catch_w`. The grenade's hold then reads `em = pl_w->catch_w` (`shl17_01_hold`, `src/shl17_01.c:332`) and drags and releases the wrong fighter: at the end of its 60 frames it sets `catch_type = 7` on the fighter in Cable's `catch_w`. Its pair check in `shl17_01_shock` (`src/shl17_01.c:243`) still passes after the Web Ball (it tests the grenade's own pair with the victim), so the grenade runs its whole hold and ends at the same frame as without the assist. The real victim has `catch_type 6` (`shl17_01_catch`, line 309), and `caught_hold` (`src/pl_main.c:2302`) has no timer and no exit; the grenade sets `catch_no = 0xc1` (no escape). Only a new hit frees it. Confidence: high (seen in a run: Ryu stays `routine_1` 2, `catch_type` 6 to the end of the pass and answers no input).
- In our build: yes, shown in round 3 with Spider-Man's Web Ball (the Thanos assist was not run). No `BUILD_DATE` branch in `shl17_01.c`; nothing in the mod's rules changes captures.
- The mod today: nothing. The counter-tag rule that a fighter cannot counter-tag while held does not release it.
- Fix idea: keep the held fighter in the grenade (a field set in `shl17_01_catch`) and use it in `shl17_01_hold`; when the pair check fails in `shl17_01_shock`, release the fighter (`catch_type = 0` and `pl_stand_ret`) before ending. A safety release in `caught_hold` when `catch_w->catch_w != self`. The same change would help any shot that reads `pl_w->catch_w` (the Venom, Hood and Omega Red glitches of code-garnet.md share it). Touches `shl17_01.c`, `pl_main.c`.
- Recommendation: **fix**: a frozen opponent with no exit is a real bug, and the fix is small. One test run (Cable against Spider-Man Alpha, logging `catch_w`) should confirm the order first.

### 17-G2 Time Flip freezes the game in the B.B. Hood and Venom glitch
- What happens: when Cable (the victim) uses Time Flip during the Venom Web into Beautiful Memory glitch, he freezes and the hyper background stays on, with anyone else too, on the sources' word.
- How: Venom QCF+PP, DHC into B.B. Hood's HCF+KK, and the victim (Cable) inputs QCF+KK during it. In round 3 one press lost to the pin; the Time Flip took when pressed again every 8 frames from the moment the web let Cable go.
- Sources: web-community (summary of SRK thread 4451 and Neoseeker); SRK srk-2 (Dj_Clayface 2004-03-14); code-garnet.md "B.B. Hood and Venom glitch".
- Versions in the sources: not stated.
- Cause: code-garnet.md finds the first link: the web victim is released into `PL_NORM` while Hood's sequence still pins it (`catch_pos_set`, `src/pl_dm.c:40`, which rewrites `char_no` and calls `pl_char_set( ..., Char_Caught, ...)` each time the grip changes). A Time Flip started in that state sets `hyper_bg_tm = 5` and `delay_timer = 2` every frame (`timeflip_move`, `src/s_pl17.c:1465`) and waits on `cg_type` values from its own animation, which the pinning replaces. So the hyper background never ends. Round 3 ran the last link: Cable's `act_st` stays N_SUPER (`routine_2` 1, `cg_type` 0) with `hyper_bg_tm` 5 and `delay_timer` 2 each frame after Hood's hyper ends, and the pin rewrites his pose. Only Cable is frozen, not the game (Hood and the dog move). Confidence: medium.
- In our build: yes, shown in round 3: Cable stays in the pin pose with the green hyper background to the end of the 800-frame pass; without the Time Flip presses he falls and stands.
- The mod today: nothing.
- Fix idea: the fix of the first link (release the web victim, code-garnet.md) removes this.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-G3](../system.md) and [0e-G1](0e-venom.md)): the Time Flip freeze in the Venom/Hood glitch stays; no separate Cable change.

### 17-G3 Upside-down Hyper after Omega Red's attack
- What happens: Cable performs a hyper upside down after recovering from Omega Red's attack.
- How: Omega Red's coil on a webbed or otherwise loosened Cable (the article gives no inputs).
- Sources: web-community (Justin Wong review, EventHubs 2026-11-21); code-garnet.md "Upside Down glitch".
- Versions in the sources: not stated.
- Cause: the coil's code writes the victim's `rot[2]` through `catch_pos_set` (`src/pl_dm.c`) and nothing that freed the victim in the air cleared it: `jump_ret_set` (`src/pl_act.c`), the end of every return to the jump, did not; only `pl_act_set` did. Confidence: high (traced).
- In our build: fixed (F10); shown in round 4: Venom's Web holds Cable and Omega Red's coil (assist A1) takes him; he is let go in the air at tick 218 with `rot2` 32768, falls upside down, and a Hyper Viper Beam entered at tick 244 plays with `rot2` 32768 through the whole hyper (act 29), fired from the upside-down pose. The same release without the hyper keeps `rot2` 32768 to the landing (tick 255) and 0 after it. One trap in the setup: while he is free in the air his `pl_dir` reads 1 (it is 0 before the catch and after the landing), and `pl_sw_set` (`src/pl_sub.c`) mirrors left and right by `pl_dir`, so the hyper only came out with the motion sent mirrored (214+PP). `catch_pos_set` writes `disp_dir`, not `pl_dir`, and `pl_dir` is right: `pl_stand_ret` turns him to Venom, who is on his other side then.
- The mod today: see [0e-G6](0e-venom.md).
- Fix idea: done. It was: clear `rot[2]` in `jump_ret_set` (or in `pl_jump_ret2`). Cheap; fixes any stale rotation.
- Recommendation: **fix**: one line.

### 17-G4 Time Flip clone copies Cable's own motion
- What happens: rarely the Time Flip shot copies Cable's own animation (Joo's footage).
- How: not stated.
- Sources: joo-system sheet 2, Cable item 7.
- Versions in the sources: not stated.
- Cause: not found. `shl17_05` makes the shot from Cable's work (`CHAR_PART_COPY`) and runs its own animations; no read of Cable's motion in `shl17_05_fly` or `shl17_05_catch`. Confidence: not found.
- In our build: not reproduced (rounds 3 to 5, 7 round-5 attempts): the Time Flip works (effect 1700, the shot 1705) show only their own animations (1b06 to 1b09, the shot 1712) in every pass, and the ghosts in the shots stand in the clone's own crouched pose, not Cable's: the clone reads Cable's animation once, at its start (`CHAR_PART_COPY`), `ef_char_set` replaces it on the same tick, and `pls17_04_char_no_p` is written and never read. Cable cannot be hit while the shot flies at the distances where it reaches (`catch_ng_timer` 12 from the flash's end, `dm_flag` 0 from tick 158 to 169); forced (`routine_1` 3 or `team_no` 1 in the flight, the two branches of `shl17_05_fly`) the shot ends with the type-3 clone (1b09) at the shot's position, which is still the clone's own animation.
- The mod today: nothing.
- Fix idea: none without footage.
- Recommendation: **decide**: no recipe; the user can drop it.

## Unblockables and guard breaks

### 17-U1 AHVB (and HVB) after the flash hits a defender who is not already guarding
- What happens: "Cable's AHVB is harder to block: if you weren't blocking when the super flashes you get hit". The 2009 ports called it "Unblockable AHVB" and patched it (see Port-only).
- How: Cable's hyper on a defender who is standing without guard when the flash starts.
- Sources: SRK thread of the 2009 re-release (evilj #39, kingofkod #40); web-official (2009-10-28 patch notes); code-jasper.md "Unblockables from missing proximity guard, and unblockable DHCs".
- Versions in the sources: the 2009 ports for the report; the mechanism is in every build.
- Cause: during the flash the opposing fighters do not run (`player_move`, `src/pl_main.c:211`); when it ends `hyper_ef_nml_move` gives each opposing fighter `hit_stop = 10` (`src/hyper_ef.c:84-87`), and a fighter in hit stop does not run its act, so it cannot enter guard (`src/pl_main.c:337-346`). The claim is that Cable's beam is one frame of start-up, but it is not in this build: `hviper_move` calls `pl_hyper_start` on the frame cued by the animation (`cg_type` 1, `src/s_pl17.c:1376-1381`) and makes the first beam part (`shl17_03_set`, `shl17_03_init` at `src/shl17_03.c:129`) only when that animation ends (`:1361-1375`); the first hit comes 11 ticks (air) or 65 ticks (DHC) after the flash ends (round 5). A DHC'd Cable keeps running through the freeze (`stop_move_flag`, `hviper_init`, `src/s_pl17.c:1333`). Confidence: high for the freeze and hit stop (read by code-jasper.md and checked in `hyper_ef.c`), medium for the claim about Cable specifically.
- In our build: the unblockable exists once P2's `hit_stop` is forced (round 5, `set:147:p2.hit_stop:1:1` is the smallest write that does it; Cable's air Hyper Viper Beam, P2 held in the air at height 190 with back held from tick 100): the beam's first hit lands one tick after the flash-end hit stop runs out and P2 is hit (act 32, the FIRST ATTACK banner, vitality 160 to 141) instead of guarding. No natural route in 8 attempts (rounds 1 to 5): in both routes (a DHC'd Cable and the air route) a defender who presses back at any tick before the beam's first hit guards it (act 18 or 19, chip only), because the press is buffered through the 10 ticks of hit stop (`pl_guard_req_ck`, `pl_stop_now`) and the beam comes 11 ticks (air) or 65 ticks (DHC) after the flash ends, so the one-frame start-up the Cause needs is never reached; one who presses on or after that tick is hit. The sources give the 2009 ports for the report, so a claim from those releases is not ruled out. `hviper_init` has a `BUILD_DATE >= 20000303` branch (`src/s_pl17.c:1342`) that only resets the attack; it is on in the Dreamcast build.
- The mod today: nothing. `guard_prot_ck` starts only after a guarded first hit; the 8 frames of auto guard (`pl_entry_land_ck`) are only for entries that land.
- Fix idea: see code-jasper.md (do not give the defender hit stop that blocks the act at the end of the flash, or give an auto guard of N frames when the flash ends). Touches `hyper_ef.c` and affects every hyper.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): the system rule for all hypers. A defender who does nothing before a hyper is hit, which most players accept as a hyper's property; a defender who holds back when the flash starts is not affected.

### 17-U2 Incoming-fighter and guard-break set-ups (j.HP gunshot, jumping HP then AHVB)
- What happens: a fighter that enters after a KO cannot guard because the original gave one air action per normal jump. The attacker's j.HP bullet, a jump-in attack or the AHVB hits the guard-broken defender. Also a guard break "on the load slowdown" after a KO, and after a tech of an air throw.
- How: jumping HP (or fierce) blocked, then AHVB when the defender leaves guard stun; kill a character, then j.HP the incoming; call an assist and guard-break the incoming (10322, 14578, 22102, 22349, 10987, SRK 202 and 49698, srk-4). The Shoryuken.com list quoted in GameFAQs 9003 gives three more: `J.Fierce, Air Hyper Viper Beam`; `J.Backward Jab` at the peak, then Air HVB; Electrap, then Air HVB.
- Sources: gf-C, gf-G and gf-E guides listed in the digest; GameFAQs 9003 ReCharredSigh (lines 2806-2808, as relayed, not tested); SRK threads 202 "MVC2: Guard Breaks" (System_1, Naslectronical, 2002) and srk-4 line 9 (tech_master, 2006).
- Versions in the sources: not stated.
- Cause: the original refused an air guard after an air guard, an air special or a spent jump attack in a normal jump (`jump_guard_ck` before the mod; its comment is at `src/pl_act.c:1030-1040`). The incoming fighter was in a normal jump when it entered.
- In our build: no, because of the mod. `jump_guard_ck` always returns 1 (`src/pl_act.c:1041`), and `pl_entry_land_ck` (`src/pl_main.c:1187`) gives 8 frames of auto guard on landing to an entry that holds left or right or was guarding.
- The mod today: covered by both rules.
- Fix idea: none.
- Recommendation: **covered**: system.md "Guard" (no limit of one air guard per normal jump; no unblockable incoming set-ups).

## Infinites and loops

### 17-I1 AHVB into AHVB (the hyper into itself)
- Loop: 14578, 22349, 10987, 22636 and the wiki: "AHVB x3", "Tiger knee AHVB, Tiger knee AHVB, AHVB" (10987), "five supers by hopping back up" (7457), up to five on large characters (22102: Sentinel five, Juggernaut four) and "until the assist dies" on a called assist (22102, 22636). Repeating part: the AHVB after each landing. Joo's note on an uppercut assist: "jump, HVB, hop back up, HVB" (7457). A guide gives the inputs: the first beam is a Tiger Knee motion (Down, Down-Forward, Forward, Up-Forward + PP) with the beam aimed down; on each repeat "aim the stick UP" while the buttons are mashed; "Repeat steps one and two until opponent is dead (I have never needed more than three bars)": three bars for a full-power Juggernaut, two for Spider-Man, Wolverine, Akuma and similar (10916 Wes "Matrix7" Smith, lines 1071-1087).
- Conditions: meter only. On assists "can't leave the screen until they touch the ground" so more beams fit; large characters fall faster. The wiki says "meter-limited", and no source calls it an infinite.
- Sources: gf-G-infinites (14578, 22349, 22636, 22102), gf-E-infinites (10987, 12007), gf-I-infinites 7457, gf-J-infinites 7757, gf-D-infinites 8167 (combo o3, up to three), GameFAQs 10916 Matrix7 (the author's own play, not stated as tested), wiki-chars-1 Cable "loop (meter-limited)", SRK srk-2 (Magnus02: "unless it is Cable HVB X 4").
- What ends it in the original: the meter, or the opponent dying.
- Against PDS: a hyper combo's hits are never counted (`pl_pds_on_hit`, `hd->atck_kind & A_HYPER`, `src/pl_pds.c:383`; the AHVB rows 39 and 3a of `data/hit_dt17.c` are `A_HYPER`), so PDS does not limit it. The meter does (each beam costs a level).
- Recommendation: **keep**: a meter-limited hyper chain is not an infinite, and the damage scaling already limits it.

### 17-I2 Jump-in HK, ground chain, Tiger Knee AHVB x3 ("80 to ?? hits")
- Loop: 22102: "Jump in round-house, c.LK, c.MK, s.FK xx SJ, cancel Tiger Knee AHVB, Tiger Knee AHVB, AHVB = 80-?? hits"; 8167 combo o3: "j.RH, d.s.Short > s.Forward > c.RH xx Time Flip (OTG) xx Hyper Viper (aim down) \/ /\ Hyper Viper ... up to three". Repeating part: the beam.
- Conditions: meter; the opponent's size (three on most, more on large).
- Sources: gf-G-infinites (22102 lines 49-55), gf-D-infinites (8167 coverage row and lines 61-67).
- What ends it in the original: meter and size.
- Against PDS: only the opening normals are counted, once each. The beams are hyper hits, so PDS does not apply. The Time Flip OTG start is a hyper.
- Recommendation: **keep**: meter-limited.

### 17-I3 LP into Psy-Charge loop (Joo)
- Loop: Joo: "LP > Psy-Charge" repeated; the loop "adds no stun" so no dizzy comes.
- Conditions: not stated.
- Sources: joo-system lines 293 and 513.
- What ends it in the original: nothing stated; Joo says dizzy cannot end it because the loop adds none.
- Against PDS: LP (`ATCK_STAND_LP`) and Psy-Charge (`pl17_sp_psycharge`, one count for all strengths) are one use each per pass. The 4th use loses its properties and the 7th frees the opponent (`PDS_FREE_USES`). The count is not cleared between passes unless the combo ends.
- Recommendation: **covered**: PDS ends it by the 7th pass.

### 17-I4 Electrap loop on Sentinel (unverified)
- Loop: 22102: "Electrap, standing roundhouse, cancel into Electrap", only on Sentinel and starting from the corner; the author has not seen it. Repeating part: Electrap, s.HK.
- Conditions: Sentinel, corner. One grenade at a time (`grenade_flag`).
- Sources: gf-G-infinites (22102 lines 57-63, 799-805).
- What ends it in the original: not stated.
- Against PDS: each pass uses Electrap (`pl17_sp_electrap`) once and s.HK once. 7th use frees. The grenade's hold counts as one use.
- Recommendation: **covered**: PDS ends it; the claim is also unverified.

### 17-I5 Time Flip into HP, repeated until the time runs out
- Loop: 8306: "Time Flip -> HP [repeatedly til time runs out]". Repeating part: HP (the standing HP fires up to four shots per press, `hp_loop`, `src/s_pl17.c:634`).
- Conditions: the Time Flip clone holds the opponent; the clone lasts a few seconds.
- Sources: gf-E-infinites 8306 lines 281, 892-893.
- What ends it in the original: the Time Flip's duration.
- Against PDS: the clone's gunshots are hyper hits (`pl17_at_timeflip_shot`, rows 42 and 43 are `A_HYPER`), not counted. Cable's own HP shots are counted per press (a "use" is a new action, `pl_pds_move_start`); four presses in the time are within the free uses.
- Recommendation: **keep**: time-limited by the move itself.

### 17-I6 Air combo loop on Sentinel after a flying screen (unconfirmed)
- Loop: SRK thread 11932 (tech_master 2005): "launch, sj.lk, sj.mp, sj.mk, gunshot, and while you are falling either lp or lk, you can jump back up and hit them again and pistol again". Repeating part: the falling normal, the jump, the gunshot.
- Conditions: Sentinel, corner, normal-sized characters (per the poster); not confirmed.
- Sources: srk-1 line 280.
- What ends it in the original: not stated.
- Against PDS: j.LK, j.LP and the gunshot are each counted per use; 7th use frees. Reverse beat allows each air normal once per string.
- Recommendation: **covered**.

## Quirks

### 17-Q1 Tiger Knee: the AHVB from the ground
- What happens: the motion d, df, f, uf + PP makes Cable hop and fire the AHVB just above the ground. It recovers sooner than the ground HVB and starts in one frame.
- How: d, df, f, uf + PP (the sources add that it still counts as a quarter circle forward).
- Sources: gf-E-glitches 10987 (Mazroth), 12007 (Joseph Christopher); gf-G-glitches 22349 (Jeff Chan) and 22102 (Heat Clarense); wiki.
- Versions in the sources: Dreamcast (22349 tested there).
- Cause: `com_hviper` has no `COM_GROUND` (`src/s_pl17.c:31`), so the command is read in any stance, and `hviper_init` uses the air branch when `pl_stance == STANCE_AIR` (`src/s_pl17.c:1318`). `jump_com_ck` allows the air hyper (`src/s_pl17.c:248`). Confidence: high.
- In our build: yes.
- The mod today: the mod lets a normal cancel into a super jump or air dash early (kara cancel), which gives other ways to start it.
- Fix idea: none.
- Recommendation: **keep**: a technique with no harm besides 17-I1's meter-limited chain.

### 17-Q2 One grenade at a time, and the next waits while the old one fades
- What happens: after a grenade bursts, the shock and fade stay on screen, and the next bomb cannot be thrown until they are gone.
- How: throw Electrap, let it burst.
- Sources: joo-system sheet 2, Cable item 5; joo-skill-combo footnote 7.
- Versions in the sources: not stated.
- Cause: `electrap_ck` refuses while `grenade_flag` is set (`src/s_pl17.c:210`); the flag is cleared only in `shl17_01_free` (`src/shl17_01.c:360`), after the burst, the shock and the 20-frame fade. Confidence: high.
- In our build: yes.
- The mod today: nothing.
- Fix idea: none.
- Recommendation: **keep**: it is the design of the one-grenade limit.

### 17-Q3 Facing-flip (振り向き) in combos
- What happens: Joo's "facing-flip bug": a main's facing changes at fixed intervals after a chain hit and a Spider-Man underground swing; Cable combos (06 and 20) use it. Joo adds it is limited to Cyclops, Ruby and Dhalsim as targets.
- How: the combos as written (joo-skill-combo line 399).
- Sources: joo-skill-combo lines 399 and 512.
- Versions in the sources: not stated.
- Cause: not found for Cable; it is the engine's turn at the end of an attack (`pl_dir_set`, `src/pl_act.c`), which the system page should handle. Confidence: not found.
- In our build: not reproduced (rounds 3 to 6): in no pass did Cable's or Spider-Man's facing change more than once, at the ordinary landing turn after crossing the opponent (`disp_dir` 1 to 0 at the landing of a forward jump over P2); the repeated, fixed-interval turn of Joo's sheet 4 was not made by inputs. Round 6 played Joo's Cable6, Cable8 and Cable20 as written (`A1`, `LP`, `MP`, `2HP`, Time Flip, a neutral jump, `HP`; the Electrap string; Time Flip, dashes and a string) against Cyclops, Ruby and Dhalsim at three placements near the right wall and at mid-screen (645 passes, `pl_dir` watched): `pl_dir` never turns, while the control (a jump over P2 and the landing) turns at ticks 111, 121 and 131, so the condition sees a turn. At the wall P2 is carried to x 1245 and the later normals whiff; at `pos:900:1000` the whole string hits (12 hits) and Cable's x never changes (897.5) with P2 in front of him. Time Flip leaves both fighters where they were, and a forward jump after it that crosses P2 gives no flip either. Joo's own combos 06 and 20 (`2+HP`, a neutral jump, `5+HK` in the landing) start with a neutral jump that does not cross the opponent at the page's distances, so their "turn" is that ordinary landing turn. A facing forced to flip every 10 ticks shows on `disp_dir` but breaks the combo (`cc` 1 against 3). Spider-Man's flips (0c-G3) are the designed repeats of `swing_again`.
- The mod today: nothing.
- Fix idea: none from this page.
- Recommendation: **decide**: system-level; the user can drop it.

## Port-only

- The 2009 PS3/Xbox 360 "Unblockable AHVB": Cable's Hyper Viper Beam was unblockable during the flash on the ports; fixed by the 2009-10-28 patch ("both platforms"). Source: web-official, official patch notes; srk-3 line 10 (Preppy, "FIXED IN PATCH"). The flash rule in 17-U1 is the original game's, not this.
- XBLA rollback: the shading stays in the "shot" shade after Cable shoots a late blocker (srk-3 line 6); a beam still hits the incoming Cable when Mega Man VCs to him before dying (srk-3 line 8).
