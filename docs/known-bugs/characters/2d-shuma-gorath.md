# Shuma-Gorath (2d)

[11 items kept (5 glitches, 2 unblockables, 3 infinites, 1 quirk), 8 dropped as ordinary move properties or unsupported claims. Sources: see ../sources.md]

Dropped: Chaos Dimension and Devitalization being unblockable (designed command grabs); OTG after Chaos Dimension, hit while the assist is out, low damage on Sentinel, no grab on hyper armor (properties); Devitalization restoring red life by mashing (rule); Mystic Smash assist range and knockback (property, "for whatever reasons"); Hyper Mystic Smash launching too high for automated supers (property); HP not chaining from lights (property); Ruby Heart barrel and Rogue Power Drain behaviours (they belong to those characters' pages); the Jill infinite on Shuma (Jill's page).

Code in this page: `src/shl2d_00.c` (the six eyes), `src/s_pl2d.c` (his moves), `data/hit_dt2d.c` (hit rows). The eye explosion is hit row `pl2d_at_stare_2` (row 0x31, `data/hit_dt2d.c:92`), whose `atck_kind` has `A_GUARD_NG`.

## Glitches

### 2d-G1 Chaos bug: cross and support states after a Chaos Dimension and a tag
- What happens: a character stays on the field as a "support" after the tag. Joo lists: a support with no assist limiter that can be called without end; a support with no hurtbox (wall) next to one with a hurtbox; assists left behind (Doom firing lasers); the limiter freeing for good after one hit; an automatic Variable Combo at 65535 frames; a support that repeats the delayed move's last command; odd throw damage; warp and low-air moves through Ruby Heart's chain; a turn-around bug; corpses with no hurtbox; limits on switching between two supports. In combos it also gives two projectiles at once (Marrow Boomerang, Hiryu Ouroboros, Cable Electrap, Morrigan push-in).
- How: Chaos Dimension is two steps: the power-up (`d, df, f + pp`, `com_chaos`; Shuma glows for 500 frames) and then a powered punch (a heavy punch in the runs) that grabs (`power_catch`, `src/s_pl2d.c:1901`). Then a well-timed character change; it depends on the character-select order and the switch timing.
- Sources: Joo `07_System` sheet 4 "cross knowledge" (lines 253-277); Joo `01_Combo` sheet 004 (lines 397, 430).
- Versions in the sources: not stated.
- Cause: not found. Candidate: the power-up is the only move that sets `lw->power_timer` (500 frames) through `Timer_Gauge_Set` (`src/s_pl2d.c:1635`), and the grab it leads to hides Shuma (`disp_flag = 0`, `chaos_catch_burst`, `s_pl2d.c:1758`) with `delay_timer`, `hyper_bg_tm` and `scr_excep_set` held every frame in `chaos_catch_*` (`s_pl2d.c:1669-1790`). A tag during these states would leave those fields set on a work that the tag code then reuses as an assist. A DHC out of the grab does not: in round 3 (DHC into Ryu at several points of the hold) `change_hyper` (`src/pl_team.c:1078`) clears `scr_excep`, and `delay_flag`, `delay_timer` and `hyper_bg_tm` are 0 at the DHC tick, Shuma goes to the last slot and the victim is released; later assist calls and tags came out as after a plain DHC. Round 4 added two states and saw the same fields as a plain DHC and a plain assist call: a dead or nearly dead partner (`ko:1:1`, both partners KO'd, both at vitality 1; the dead one is never on screen and tags to him are refused), and an assist pressed inside the grab (it comes out only after Shuma's hyper ends). A tag inside the grab cannot be made (Shuma is in his hyper, act 29, the whole hold; the A1, TAG1 and TAG2 pressed in it are not read until the hyper ends), so that route is untried. The "support" states belong to the team code (`src/pl_team.c`, `N_CHANGE` at lines 818-1162), not to Shuma. Confidence: low.
- In our build: not reproduced (rounds 3 to 5, 7 round-5 attempts): no support stuck, no assist without its limiter and no corpse after the DHC route or a tag; a real Chaos DHC leaves Shuma on the field only when his stance, act and position are forced. A support forced into a partner slot (a work with `be_flag` on a waiting partner, in an air stance that never ends) stands and has a hurtbox, blocks the tag (`pl_change_ck` needs `be_cnt` 1: TAG1 and TAG2 do nothing for 300 ticks), lets assists be called as normal and is shifted into slot 1 by a DHC out of the grab; the forced acts leave within 150 ticks (`team_end_ck`), and a work with `be_flag` on a partner slot is sent out unless `partner_neutral_ck` stays false. Joo's states (no limiter, a support repeating the delayed move's last command, a wall with no hurtbox, a corpse) did not appear. The page's "a tag inside the hold" stays untried: Shuma is in act 29 for the whole hold. The tag code is the same in both builds, and the mod added counter-tag, active tag and two assists at once on top of it, so the states may differ from the original.
- The mod today: nothing. The mod's assist and tag changes (system.md, "Assists", "Active tag", "Counter-tag") change which works can be a support, so every one of Joo's states needs to be tried again, not read from the notes.
- Fix idea: first reproduce it: Shuma point, Chaos Dimension, tag at each frame of the grab (`chaos_catch_start` to `chaos_catch_drop`), then log `delay_flag`, `catch_flag`, `scr_excep` and the work's `act_st` of the incoming fighter. A fix is probably clearing those fields on `act_st_set( N_CHANGE )`.
- Recommendation: **decide**: Joo's list has no test run behind it for this build. Run the tag-during-Chaos-Dimension test first, then decide which states are bugs; needs a test run.

### 2d-G2 Chaos Dimension: forced motion, a repeated hyper, blow-up on a point change
- What happens: the victim's up and down motion moves the opponent whatever the hit stun; a character who escapes the hit and then uses a hyper may do it several times; a locked hyper (Chaos Dimension included) with a point change blows a non-point victim straight up.
- How: Chaos Dimension (the power-up `d, df, f + pp`, then a powered punch that grabs), then the victim escapes and uses a hyper; or a point change during the locked hyper. In round 3 a victim held in the grab could do nothing: stick, a tag chord, `PP+LK` and both assist buttons (with three hyper levels) changed nothing.
- Sources: Joo item 65 (line 176) and the summary (lines 505, 507).
- Versions in the sources: not stated.
- Cause: not found. The grab holds the victim with `pl_sp_catch_set` (`s_pl2d.c:1910`) and releases it with `em->catch_type = 1`, `em->atck_no = pl2d_at_chaos_drop` (`s_pl2d.c:1773-1779`); nothing in that path checks that the victim is still the point. A tag of the victim during the hold would leave `em->routine_2` stepped (`s_pl2d.c:1756`) on a work that is no longer in the fight, but the victim cannot tag in the hold, and a DHC out of Shuma frees him with `team_no` 0 and without the drop's `catch_type = 1` write (round 3). Round 4 tried the vitality route to a point change (victim at 3, 10 or 25 vitality, so the grab's damage kills him): that damage arrives with the drop, after the release write (`catch_type` 1 and `vital_new` 0 on the same tick, 319), so the change of point comes after the drop (ticks 507 to 567), not in the hold, and he goes up no further than a plain drop does. Confidence: low.
- In our build: the escape exists once the victim is let out of the hold (round 5, `set:150:p2.routine_1:3:1`, one tick, while Ryu is held in Shuma's Chaos Dimension grab): Ryu leaves the hold at tick 152, lands, does his own hyper (Shinkuu Hadouken, act 29 at tick 210) while Shuma's grab hyper still runs, and a second P2 motion at tick 300 makes a DHC into Strider: two hypers by the escaped victim, Shuma at vitality 200. No natural route in 6 attempts: the victim's inputs do nothing in the hold (a hyper motion, a counter-tag chord and both assist buttons, 3 hyper levels), the DHC out of the hold frees him normally and a point knocked out by the grab's own damage changes after the drop; the mod's counter-tag gate refuses a held fighter (`pl_counter_tag_ready_ck` needs `routine_1` == `PL_DAMAGE`, `src/pl_com.c`), and the game's `pl_caught` never gives him that state, so no `CTAG` line appears. The victim's up and down motion and the blow-up on a point change (claims 1 and 3) show nothing, forced or not. The mod forbids a counter-tag during a hold ("Not while the fighter is held by a throw or any other capture") and the point cannot tag when captured.
- The mod today: counter-tag is refused while the fighter is held (system.md, Counter-tag). An ordinary tag while held was already impossible.
- Fix idea: none until seen. If the blow-up is real, check `pl_catch_ck` and `pl_sp_catch_set` for a victim whose `team_no` changes during the hold.
- Recommendation: **decide**: one author's claim, no reproduction; needs a test run before it is worth a fix.

### 2d-G3 Chaos Dimension stops grabbing at the last moment of its timer
- What happens: at the very end of the 500-frame power-up, Chaos Dimension's touch stops grabbing.
- How: hit with a powered normal in the last frames of the timer.
- Sources: Joo `03_Skill2` sheet 033 "timed moves" (line 267, item 11, line 514).
- Versions in the sources: not stated.
- Cause: `power_color` (`s_pl2d.c:296-312`) clears `power_step` and resets the colour when `power_timer` reaches 0, while a powered attack can still be in the air; the grab itself (`power_move`, `power_jump_move`, `s_pl2d.c:1870-1895`) does not read `power_step`: it asks `pl_sp_catch_ck` (`src/pl_act.c:942`), which wants a hit that is not guarded or armored on a point fighter in `PL_DAMAGE`. So a powered attack started before the timer ends should still grab, and the claim does not match the code. The attacks themselves are chosen only while `power_step` is set (`s_pl2d.c:690`, `774`). Confidence: low.
- In our build: probably the same as the sources say if they are right; not reproduced.
- The mod today: nothing. PDS knows the power-up as an install (`PDS_INST_SHUMA_CHAOS`, `src/pl_pds.c:212`), but `pds_exempt_installs` (`src/rules/pds_exempt_installs.h`) lists only Hayato's field, so Shuma's powered moves lose properties like any other.
- Fix idea: none until seen. If real, make `power_move` and `power_jump_move` ignore the timer for an attack already out.
- Recommendation: **keep**: a timed-move exception with no harm; players lose a grab only at the very end.

### 2d-G4 Mystic Stare eyes: set-ups with several sets of eyes and a rare launch
- What happens: Joo records (1) an eye sometimes launches an air-hit opponent high (seen once, 2P left edge, Roll after Psylocke alpha then HP eye, not reproduced); (2) the gap between two eyes' explosions can be set by attaching another eye after several; (3) characters who cannot normally carry several eyes can if the eyes are first attached to another character and then swapped in; (4) a set of eyes acts as a wall or permanent set-up in combos.
- How: eyes on several characters, or eyes kept on a tagged-out opponent.
- Sources: Joo `07_System` sheet 9 Shuma-Gorath (line 436); Joo `01_Combo` (lines 233, 424, 431); TDChateau (GameFAQs 14687); SHINPHISH (GameFAQs 7405).
- Versions in the sources: not stated.
- Cause: the eyes are six `CHAIN_SHL` works (`shl2d_00_set`, `src/shl2d_00.c:46-60`) that stick to the work they hit (`ew->em_w`, `shl2d_00_fly`, `shl2d_00.c:178`). In `shl2d_00_keep` (`shl2d_00.c:225-257`) nothing checks that `em_w` is still the point: only `!em_w->vital_new` ends them. So the eyes stay on a tagged-out opponent, follow its off-screen position, and keep Shuma's `orb_flag` set (`stare_ck`, `s_pl2d.c:140`, refuses a new Stare while it is set) until `shl2d_00_free` clears the bit (`shl2d_00.c:312`). When the opponent tags back in, the same work stands there and the eyes are on it again: that is the "carry eyes by swapping" of Joo, and the timer (0x1e0 = 480 frames, `shl2d_00.c:196`) keeps running. The high launch has no code behind it: hit row `pl2d_at_stare_2` has no launch (`data/hit_dt2d.c:92`). Confidence: medium for the eyes staying on a tagged-out opponent; not found for the launch.
- In our build: yes (same code). The mod's counter-tag keeps the tagged fighter in the combo; eyes stuck on it follow it.
- The mod today: nothing. Active tag and counter-tag give more ways to swap an eyed opponent in and out.
- Fix idea: none needed for the swap; if the user wants eyes to leave with the opponent, stop them in `shl2d_00_keep` when `em_w->team_no != 0`.
- Recommendation: **keep**: a set-up technique with a visible cost (Shuma cannot fire another Stare); the launch is one unreproduced sighting.

### 2d-G5 Frozen-pose hurtbox
- What happens: Joo's "strange judgement" sheet lists Shuma-Gorath for the pose in which he froze ("フリーズしたときのポーズ"). No other detail.
- How: not stated.
- Sources: Joo `01_Combo` sheet 014 (line 450, index item 10 line 513).
- Versions in the sources: not stated.
- Cause: not found. The sheet is a hurtbox oddity, so the place to look is `data/frame_box2d.c` and `data/hit_2d.c` for the frame he holds during a freeze (a hyper flash or a hit stop). Confidence: not found.
- In our build: not reproduced (rounds 3 to 5, 6 round-5 attempts; no recipe): the sources name no pose and no `frame_box` audit was made. Shuma frozen by an opponent's hyper flash (Ryu's Shinkuu Hadouken) in a standing HP, in a jump and in the crouching forward HP the Mystic Smash input came out as keeps a tall hurtbox over the eye and body with the tentacle tips outside it; frozen in hit stop (a standing HP, a crouching MK, an air HK of Ryu's) the box fits the figure; frozen by Iceman's 6HP throw (`dm_no` 23, round 3) it covers the thrown-flight frame. The Devitalization input hit Ryu before the flash, so no frame was frozen. A wrong box cannot be told from a generous one without the audit.
- The mod today: nothing.
- Fix idea: list the frames of `data/char_2d.c` whose `frame_box2d.c` row has no body box and compare with the frames shown during `hyper_stop`.
- Recommendation: **decide**: too little to act on; a data audit of the frame boxes would settle it.

## Unblockables and guard breaks

### 2d-U1 Mystic Stare eye explosion, forced by a tag, a DHC or a counter
- What happens: once the eyes are stuck, their explosion cannot be guarded. Leaving the screen (tag, DHC, Variable Counter) makes them explode at once, so the hyper that comes in (Proton Cannon, any instant hyper) hits a fighter in hit stun and cannot be guarded.
- How: Mystic Stare (`charge b, f + p`, or the alpha assist), then tag or DHC out; "the long list of unblockable Shuma DHCs with the eyeballs up".
- Sources: SuperCombo wiki Shuma page ("MikeZ Unblockable Setup", section 3); TDChateau (GameFAQs 14687, lines 264-266, 406-420); bahmat (GameFAQs 14001, line 1665); ReCharredSigh (GameFAQs 14578, lines 3098-3102); SRK thread 18604 "unblockable" (#2 gouki10, 2006-09-21); SRK thread (RisunoMeijin, 2008-02-21: "the long list of unblockable shuma dhc's with the eyeballs up"); SRK thread 4-list #33, #40; code-jasper.md "Unblockables from missing proximity guard, and unblockable DHCs".
- Versions in the sources: not stated.
- Cause: two parts. (1) The explosion is hit row `pl2d_at_stare_2` with `A_GUARD_NG` (`data/hit_dt2d.c:92`), and `guard_ck` returns 0 for it before it looks at the stance (`src/pl_dmg.c:615`): designed unblockable. (2) The forced explosion: in `shl2d_00_keep`, `if( pl_w->act_st == N_CHANGE ){ ew->timer0 = 1 ; ew->timer1 = 1 ; }` (`src/shl2d_00.c:241-244`) makes the eye go to `shl2d_00_atck` on the next frame, where `hit_work_set` has been called (`shl2d_00.c:253-255`). The same two lines are set when the eye first sticks if either side is not the point (`shl2d_00.c:200-203`, `em_w->team_no || pl_w->team_no`), so the assist's eyes (`pl2d_sp_assist`, `s_pl2d.c:2115`) explode at once too. The victim is then in hit stun when the next fighter's hyper starts. The eyes do not explode when the opponent tags out first: `keep` follows the off-screen `em_w` and the explosion has no body to hit. Alpha Counter and Variable Counter by the opponent are not in the code: if the opponent hits Shuma the eyes stop (`pl_w->routine_1 != PL_NORM`, `shl2d_00.c:231`), and only Shuma's own leaving (`N_CHANGE`) makes them explode. Confidence: high for the design and the forced explosion; medium for how it meets a DHC flash (the eyes run as `CHAIN_SHL`, so they stand still during the flash, `all_move.c`, per code-jasper.md "Super Flash glitch", and explode on the first frame after it).
- In our build: yes, shown in round 3 for the DHC route: Stare stuck on a guarding Ryu, Hyper Mystic Smash, DHC into Iron Man; when Iron Man's flash ends the eyes explode on the guarding Ryu 190 frames after they stuck (their own fuse is 480) and the Proton Cannon then hits him in the hit stun; the same chain without the Stare is guarded. The tag variant was not run. No `BUILD_DATE` block touches `shl2d_00.c`.
- The mod today: nothing. Guard protection and the 8 frames of auto guard do not apply (the victim is hit, not guarding), and PDS never counts a hyper's hits.
- Fix idea: if the user wants it gone, make the forced explosion in `shl2d_00_keep` (`N_CHANGE`) and the `team_no` shortcut (`shl2d_00_fly`) use a guardable row, or stop the eyes at `N_CHANGE` (set `routine_1 = 4`). That also removes Shuma DHC unblockables but keeps the eyes' own explosion unblockable after the 480 frames. A second row without `A_GUARD_NG` is the smallest data change.
- Recommendation: **fix** (the user, 2026-12-17) (F32): the eyes stay for their normal duration (the 480-frame fuse) and do not explode because Shuma was tagged out, DHC'd out or left on a Variable Counter. Their own explosion stays unblockable. Steps: drop the `N_CHANGE` forcing in `shl2d_00_keep` (`src/shl2d_00.c:241-244`), then check that the stop test (`pl_w->routine_1 != PL_NORM`, `lw->power_step`, `shl2d_00.c:231`, `:249`) does not end the eyes while Shuma is off the screen; a test run of each route (tag, DHC, Variable Counter) shows the eyes going off at their 480 frames. The assist's eyes, which explode at once when either side is not the point (`shl2d_00.c:200-203`), are not part of the ruling.

### 2d-U2 Chaos Dimension turns a guarded assist into a hit (Spiral assist)
- What happens: a Spiral projectile assist (video `12FATT1FdBM`) becomes unblockable if Chaos Dimension is out while it is guarded. Posters call it a mini guard break; the Shuma poster says it is not one.
- How: Spiral assist guarded, then Shuma's Chaos Dimension touch; tested on the CPU and on a human.
- Sources: SRK thread 61385 "Shuma unblockable" (#1, #3, #5-10, 2009-04-05 to 10-18); SRK thread 18604 #3 (System_1, Chaos Dimension out of blockstun).
- Versions in the sources: not stated.
- Cause: not shown by the code. The posters' own explanation is that the Chaos Dimension touch grabs out of guard stun. In this code the touch grab needs the victim to be in `PL_DAMAGE` and not guarding (`pl_sp_catch_ck`, `src/pl_act.c:942-958`), so it cannot take a guarding fighter. What the code does give is the general flash rule of code-jasper.md: the hyper's flash (`pl_hyper_start`, `s_pl2d.c:1620`) freezes the opponent's side, and 10 frames of hit stop follow it (`hyper_ef_nml_move`, `src/hyper_ef.c:84-87`), so a guarded fighter cannot refresh his guard and the assist's next hit lands when the flash ends. Confidence: low.
- In our build: not reproduced (rounds 2 to 5, 6 round-5 attempts): Spiral's assist stays guarded in every timing when Shuma's Chaos Dimension flash freezes the game and ends, including hits 2 to 10 ticks after it (inside the 10-tick hit stop) and the powered HP after the power-up (A1, `236+PP`, the HP active at tick 208 to 236 with the assist's six hits at 218 to 230): P2 keeps act 18 and takes chip only (200 to 194; 197 with Sentinel's assist), and the touch does not grab him (`pl_sp_catch_ck` refuses a guarding fighter, `src/pl_act.c:942-958`). His guard stun is frozen with him and the assist's hits come 2 to 4 ticks apart, so it never runs out before the next hit. Only with P2's guard forced away does the assist land as a hit and the powered HP catch him (`routine_1` 2, act 31); the game's CPU does not guard the assist at all.
- The mod today: the hit stop of the flash and the missing auto guard stay as in code-jasper.md; guard protection does not start (no guarded first hit).
- Fix idea: the system fix of code-jasper.md (no 10-frame act freeze after a flash, or auto guard after it) covers this too.
- Recommendation: **keep** (the user, 2026-12-17, with [SYS-U1](../system.md)): it follows the system-level flash rule, which stays.

## Infinites and loops

### 2d-I1 Air-combo and jump loop ("Shuma-Gorath Infinite Explored")
- Loop: FAQ: `LK, MK, /\, sj.LP, sj.Up+HP, sj.Up+HP \/ walk forward(re-jump straight up, j.LP, j.MK, j.LP, j.Up+HP, \/)`; wiki: `LK > MK /\ sj.LP > sj.u+HP > sj.u+HP ( \/ j.LP > j.MK > j.LP > j.u+HP )`; repeating part: `j.LP, j.MK, j.LP, j.Up+HP`, then land and jump again.
- Conditions: no opponent limit stated.
- Sources: FAQ (Will Moose 2001), Shuma Gorath infinite 1; SuperCombo wiki "Shuma-Gorath Infinite Explored" (video `dyHV-WRmWD4`); zachd.com list (one unnamed video).
- What ends it in the original: not stated; the loop is the infinite.
- Against PDS: j.LP counts twice a loop, j.MK once, j.Up+HP (`j.8HP`, atck_no 19) once; they are four counted uses a loop. j.LP reaches its 4th use in the second loop, so it loses properties from the 4th use of j.LP and the opponent is freed by its 7th to 8th use at the latest (the fourth loop); the hit stun cut and the tech at once come well before the 22nd use. The loop needs the opponent to stay in the air; the PDS tech lets the opponent recover as soon as j.LP's property stops (step 5). PDS ends it.
- Recommendation: **covered**: a normal-only loop is ended by PDS in about four repeats.

### 2d-I2 Corner infinite on Sentinel
- Loop: no notation on the wiki page (link-only, video `FZ6y5aBgL7M`).
- Conditions: corner; Sentinel only. Round 5 (6 runs, 7 attempts) did not reproduce it: every route written for Shuma on a Sentinel in the corner ends within 5 to 6 hits (the combo counter reaches 5 with a Mystic Smash, 5 with a ground chain then the Smash, 3 with the FAQ air loop repeated three times, over at tick 193), and the Mystic Stare's eyes explode 480 ticks later as a combo of their own; holding Sentinel unable to air recover (forced `recover_ng_flag`) kept the combo alive 88 ticks longer but added no hit.
- Sources: SuperCombo wiki Shuma page (sections 2 and 5).
- What ends it in the original: not stated.
- Against PDS: the moves are unknown, so PDS cannot be judged; any loop of normals and Mystic Smash repeats is a counted use each, with Sentinel's light weight.
- Recommendation: **decide**: watch the video and write the loop; if it is normals and specials only PDS covers it; needs the video.

### 2d-I3 Psylocke alpha assist, normal-jump loop on Colossus
- Loop: Joo `01_Combo` sheet 004: `サイロックα＞｛ＮＪ＞小Ｐ中Ｋ小Ｐ↑大Ｐ｝＊Ｎ` (Psylocke alpha, then `{NJ, LP MK LP up-HP} xN`); patterns 40, 149; repeating part: the same four normals as 2d-I1.
- Conditions: Psylocke alpha assist; Colossus.
- Sources: Joo `01_Combo` sheet 004 (lines 361, 392; the nearby comment says this is the limit).
- What ends it in the original: the assist is the opener; the loop is `xN`.
- Against PDS: same four normals as 2d-I1; PDS frees the opponent by the fourth loop. The assist hits count as a use of their own.
- Recommendation: **covered**: same normals as 2d-I1.

## Quirks

### 2d-Q1 Devitalization fails while Shuma's assist is out
- What happens: the command grab (`f, df, d, db, b + k`) does not work if Shuma's own assist is on screen in any way.
- How: call Shuma's assist from a partner, then use Devitalization.
- Sources: TDChateau (GameFAQs 14687, lines 285-286).
- Versions in the sources: not stated.
- Cause: not found. `devital_catch` asks `pl_catch_ck( pl_w )` (`s_pl2d.c:1466`) the reason it refuses with an assist out is not visible there. Confidence: not found.
- In our build: yes in the hit-stun window only, shown in round 2: Shuma on point calls a second Shuma (the Mystic Stare assist) and inputs Devitalization (63214+LK) 30 ticks later: the assist's eyes explode on Ryu, he is in hit stun (act 32) when the grab comes out and it catches nothing. With the grab 10 or 60 ticks after the call it catches him normally (60: after the hit stun), so the page's "does not work if the assist is out in any way" holds only while the assist's hit has him in hit stun.
- The mod today: nothing; with the mod an assist can be called during a special, so the case is more common.
- Fix idea: read `pl_catch_ck` for what makes it refuse with an assist out.
- Recommendation: **fix** (the user, 2026-12-17) (F33): the Mystic Stare eyes never explode while their victim is held. If the fuse runs out during a hold or a throw, by anyone, the eyes wait and explode 1 frame after the hold ends. Today the fuse in `shl2d_00_keep` (`src/shl2d_00.c`) pauses only while Shuma himself holds (`pl_w->routine_1 != PL_CATCH`); the fix tests the victim (`ew->em_w` in `PL_CAUGHT`) instead, in the same function as F32, and covers the assist's eyes too. It does not change round 2's case, where the assist's eyes went off before the grab and Devitalization met a victim already in hit stun.

## Port-only
None documented.
