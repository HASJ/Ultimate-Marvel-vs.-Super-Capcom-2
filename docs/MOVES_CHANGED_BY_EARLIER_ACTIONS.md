# Moves that change with earlier actions

Some moves, or the shots they spawn, read a value that the fighter's earlier actions in the round have changed: a counter of shots already out, a power taken from the opponent, an install that is still running. The move then does something different from what it does as the first action of a round.

The move editor's ordinary preview shows a move as the fighter's first action of a round, against a still opponent, so it shows only the round-start version of these moves (user ruling, 2026-12-03: round start is enough for now). The values and the game source that sets each are in `tools/c/lib/routine_run_round.c`. The preview also has no input after the move, so these values stay as they are while the move's shots go on after its end.

This file lists every such move found so far, so that the other versions can be added to the preview later. When a new one comes up, add a row.

## Shown in its round-start version

| Character | Move or shot | Value it reads | What changes the value | The preview shows |
|---|---|---|---|---|
| Morrigan (03) | Soul Fist, Diagonal Soul Fist and Soul Drain: the shot's end (`shl03_00_flag_free`, `src/shl03_00.c:83-86`) | `shot_gen` (`include/pl03_def.h:126`), which says whose `shot_flag` it is; one ground Soul Fist may be out at a time (`src/s_pl03.c:227,247,307`) | a dash cancel of a shot move counts it (`src/s_pl03.c:1848-1872`) | `shot_gen` 0: no shot was dash-cancelled before |
| Strider (05) | Ouroboros (`shl05_00_circle`, `src/shl05_00.c:143`) and Formation B (`shl05_02_4_wait`, `src/shl05_02.c:660`): both stop when he has no life left | the owner's `vital_new`, his life | the opponent's hits (`src/pl_dmg.c:436-443,1192-1199,2366`) and his own `vital_sub` (`src/pl_dmg.c:2263-2279`) | full life, 144 (`src/pl_sub.c:214`) |
| Wolverine (07) | the shot of Berserker Barrage X (`shl07_00_init`, `src/shl07_00.c:64`) | `pl_w->type` | the special barrage (`src/s_pl07.c:1906-1924`); escape and win (`src/pl_act.c:531,545,1687`) | `type` 0 |
| Iceman (09) | `shl09_00_move` (`src/shl09_00.c:188`) | `pl_w->speed_up_flag`, made every frame from `speed_up_timer` and `speed_plus_timer` (`src/pl_main.c:261-264`) | a speed-up set in a character's own file (`src/s_pl07.c:2714-2715`, `src/s_pl0a.c:364`, `src/s_pl31.c:1539`, `src/s_pl39.c:2682`) | no speed-up |
| Iceman (09) | Ice Fist (LP), (HP): the ice arm (`pls09_02_move`, `src/pls09_02.c:113`); the move is refused while the arm is on (`fist_ck`, `src/s_pl09.c:193`) and his punches change with it (`src/s_pl09.c:583-667`) | `arm_flag` and `arm_hit_cnt` (`include/pl09_def.h:33`) | Ice Fist sets the arm with three hits (`src/s_pl09.c:1253-1254`); each punch that hits uses one (`src/shl09_04.c:99`) and his main takes the arm off at none (`src/s_pl09.c:246`) | the round's first Ice Fist: the arm stays on, and the preview stops following it after 600 frames |
| Rogue (0a) | `pls0a_02_move` (`src/pls0a_02.c:121`), and her main (`src/s_pl0a.c:344-400`) | `power_type`, `glow_timer` and the power timers `tlocal[11..19]` (`include/pl0a_def.h:35-58`) | the drains and the Dive Punch (`src/s_pl0a.c:1397-1452,2283-2310`), the catches that take a power (`:1432-1433,2041-2042`, `power_set` `:3410-3514`) | no power taken |
| Captain America (0b) | Shield Slash (LP), (HP) and (L) as an assist: the shield's two parts (`shl0b_01_move`, `src/shl0b_01.c:118`); the move is refused while the shield is out (`src/s_pl0b.c:202`) and several normals change with it (`src/s_pl0b.c:329,336,360,367,379`) | `shield_st` (`include/pl0b_def.h:52`) | the shield sets it when it is thrown (`src/shl0b_00.c:1034`) and clears it when it comes back (`:292`) | the shield in his hand when the move begins: `shield_st` 0. The shield is followed through its throw and back to his hand, where its track ends (the game never frees it); its two parts are hidden on every one of those frames, as the game's code hides them (`src/shl0b_01.c:158-230`). The (L) assist is shown the same way |
| Captain America (0b) | Shield Slash (LP), (HP) and (L) as an assist: where the shield in his hand is drawn (`shl0b_00_frame_set`, `src/shl0b_00.c:1052-1090`) | `rot[2]`, `rot_ofs_x`, `rot_ofs_y` | a hit or a catch on him (`src/pl_dm.c:25-31,68,105`, `src/pl_main.c:2264`) | all three 0: he has not been hit or caught |
| Morrigan (03) | Aerial Soul Drain (LK): the drain when the shot touches the floor (`shl03_00_drain`, `src/shl03_00.c:38-39`) | both fighters' hyper gauges (`gauge_level`, `gauge`) | every attack and every hit fills them, a hyper combo spends them | the shot without a hit, where the amounts decide nothing (they feed only a trace line of the port); the preview does not hold the amounts, which would set the drain on a hit |
| Magneto (2c) | Magnetic Blast from the top of the jump: his fall after the move's end, which the blast's screen check follows through the camera (`shl2c_00_jblast`, `src/shl2c_00.c:94`) | `fly_flag` (`pl2c_main`, `src/s_pl2c.c:296`) | his flight command sets it (`fly_init`, `src/s_pl2c.c:993-1011`) | `fly_flag` 0: no flight, so his main leaves the fall's speeds alone and the blast is followed to the floor or off the screen |
| Iron Man (2e) | Flight: the two flames, which last as long as the flight (`pls2e_00_fly_move`, `src/pls2e_00.c:315`; `pls2e_00_fly_ground_move`, `:497`) | `fly_flag` and the flight's timer `fly_timer` (`fly_init`, `src/s_pl2e.c:1819-1842`) | a second Flight while flying ends the flight instead (`src/s_pl2e.c:1821-1824`); a jump attack ends it too (`:552-556`) | `fly_flag` 0 when the move begins: the take-off, then the hover with nothing pressed until the timer of 480 frames runs out and the flames go; his fall after that is not shown |
| Every character that flies | the height of a flying fighter after the wall check (`pl_wall_ck`, `src/pl_sub.c:1095-1107`), and of a shot that copies it, such as the first flame of Iron Man's Flight (`pls2e_00_fly_move`, `src/pls2e_00.c:312`) | `wall_ng_timer` and `wall_wide_timer`, which switch the check off while above 0 (`src/pl_sub.c:1095-1096`, counted down in `src/pl_main.c:271-272`) | a tag or an assist's change action (`src/pl_main.c:1199-1658`, `src/pl_team.c:163-281, src/pl_tag.c:337-488`), a hit taken (`src/pl_dm.c:621,756`), a bounce (`src/pl_bounce.c:411`) | both 0: the check runs on every frame against the still opponent standing on the floor, so Iron Man's Flight rises to a height of 166.339 and hovers there, and its first flame is drawn at that height |
| Every character | where a fighter that reaches the screen's edge during a move is held (`pl_wall_ck`, `src/pl_sub.c:1108-1119`), and every shot placed from the fighter or the camera after that, such as the hail of Storm's Hail Storm | `wall_ng_timer` and `wall_wide_timer`, which switch the hold off while above 0 (`src/pl_sub.c:1095-1096`), and the camera's place, which follows both fighters (`src/scr.c:842-866`) | the same as the row above for the timers; every earlier step of either fighter for the camera | both timers 0 and the camera at rest between the two round-start places when the move begins: the fighter is held 285 from the camera's centre of the frame before. The push of two bodies against each other (`pl_push`, `src/pl_sub.c:589-641`) is not shown, so a move that travels through the opponent's place, such as Rogue's Dive Punch (HK) or Sabretooth's Berserker Claw X, goes on through it |
| Tron (10) | Kobun Launch: the Servbot's landing (`shl10_01_land`, `src/shl10_01.c:210`; `shl10_01_safe_land`, `:344`); the move is refused while a Servbot is out (`kobun_ck`, `src/s_pl10.c:168`) | `throw_cnt` (`include/pl10_def.h:41`) | each Servbot launched counts it (`src/shl10_01.c:35`) and takes it back when it lands | no Servbot out before |
| Jill (11) | Zombie Escape (LK) (`shl11_01_a_move`, `src/shl11_01.c:164`; `shl11_01_b_move`, `:604`): her main acts after the move's end only with the value set (`src/s_pl11.c:365`) | `charge_flag` (`include/pl11_def.h:58`) | a Stars charge held from before the move (`stars_ck`, `src/s_pl11.c:200-226`) | no charge held |
| Ruby Heart (13) | the Fantome effects (`src/shl13_00.c:790,863,2837`) | `mille_shot_flag` (`include/pl13_def.h:52`) | Mille Fantomes sets it (`src/shl13_00.c:632-646`) and clears it at its end (`:2628-2658`) | Fantome without Mille Fantomes running |
| Roll (1d) | Flowers and Flowers (H) as an assist: each flower's end (`shl1d_00_end`, `src/shl1d_00.c:184`); on the ground the move is refused while one is out (`flower_ck`, `src/s_pl1d.c:488`) | `shot_cnt` (`include/pl1d_def.h:70`) | each flower counts it up when it is made (`src/shl1d_00.c:36`) and down at its end | no flower out before |
| Mega Man (1c), Roll (1d) | Weapon Activation: which item it uses (`item_jmp[lw->item]`, `src/s_pl1c.c:3473`, `src/s_pl1d.c:3374`) | `item` (`include/pl1c_def.h:47`) | picking up the item of a Special Weapon Change sets it (`pls1c_05_hit`, `src/pls1c_05.c:365`) and the shot `pls1c_02` sets it to 1 (`src/pls1c_02.c:133`); it is kept from round to round (`pl1c_tlocal_init`, `src/s_pl1c.c:4607-4613`) | item 0, the Rock Ball: no item picked up in the match |
| Mega Man (1c), Roll (1d) | Special Weapon Change, all six rows: the picked item's pickup check (`pls1c_05_hit_ck`, `src/pls1c_05.c:382`) | `shield_flag` (`include/pl1c_def.h:55`) | a Leaf Shield of Weapon Activation sets it while it circles the fighter (`src/shl1c_04.c:29`) and clears it when it goes | `shield_flag` 0: no Leaf Shield out. The fighter stands still after the move, so the falling item drops into his catch box and he picks it up (`pls1c_05_box_ck`, `src/pls1c_05.c:405-425`); walking, jumping or a new command would change where and when, or leave the item until its 300-frame timer ends. A Mega Man or Roll opponent could catch it too (`:389`); the preview's opponent is Ryu |
| B.B. Hood (1f) | Smile & Missile (LP), (HP): the pose she lands in after the move, which its shot compares with its own copy (`shl1f_01_move`, `src/shl1f_01.c:122`; `pl_land_set`, `src/pl_act.c:1116-1119`) | `jump_dir` | the action before the command: a walk sets it (`src/pl_act.c:1360`), and holding back for the charge walks back, which gives 1 (`src/pl_main.c:465`) | -1, from the stand (`act_stand`, `src/pl_act.c:1328`): `Char_Jump` 3 |
| Charlie (21) | Moonsault Slash (LK), (HK): the pose he falls in after the move, which its shot compares with its own copy (`shl21_00_follow_move`, `src/shl21_00.c:192`; `jump_ret_set`, `src/pl_act.c:131-133`) | `jump_dir` | the jump before this air special: the stick at takeoff sets it (`act_jump`, `src/pl_act.c:1380-1383`: neutral -1, forward 0, back 1) | -1, a neutral jump: `Char_Jump` 9 |
| Gambit (28) | Cajun Explosion: the pose he falls in after the move, which its first shot compares with its own copy (`shl28_00_t2_main`, `src/shl28_00.c:135`; `jump_ret_set`, `src/pl_act.c:131-133`) | `jump_dir` | the action before the command: a walk sets it (`src/pl_act.c:1360`), the stand sets -1 (`:1328`) | -1, from the stand |
| Dhalsim (25) | `shl25_04_init` (`src/shl25_04.c:75,106`) | `flame_no` (`include/pl25_def.h:12`) | Yoga Inferno (`src/s_pl25.c:1849-1850`) | `flame_no` 0 |
| Spiral (31) | Dancing Sword and its assists (`shl31_00_out`, `src/shl31_00.c:144`; `shl31_00_follow`, `:176`); the move is refused with all six swords out (`src/s_pl31.c:144-145`) | `sword_flag[6]` (`include/pl31_def.h:44`) | the move sets a flag for each sword it makes (`src/s_pl31.c:1280,1999`); a sword clears its own when it is fired or she is hit (`src/shl31_00.c:150,184,207,214`) | no sword out before: six swords come out |
| Shuma-Gorath (2d) | Mystic Smash (LK, HK, the beta assist): how long the four after-images stay once he lands (`shl2d_02_move`, `src/shl2d_02.c:106`, `timer0 = 4 - type`) | `type` | a Chaos Dimension catch leaves it 1 (`src/s_pl2d.c:1787,1801`); his throw catch sets it from the stance (`k_catch_init`, `src/s_pl2d.c:2478,2482`) | `type` 0: the after-images stay their longest |
| Silver Samurai (2f) | every move the element changes: see "Silver Samurai's element" below | `elem` (`include/pl2f_def.h`) | a Toki hyper combo sets it (`src/s_pl2f.c:1680`); it returns to 0 when the element runs out (`src/s_pl2f.c:361,373-376`) | no element |
| Blackheart (35) | `shl35_04` (`src/shl35_04.c:1628,1887`) | `shot_no` (`include/pl35_def.h:54`), compared with the shot's own copy | `shot_init` of the heavy normals counts it (`src/s_pl35.c:1963-1967`) | the first shot of the round |
| every character | a shot that reads the fighter's action or pose after the end of a ground move whose own code never writes the stance: Charging Star (0b), Hyper Mega Man (1c), Hyper Roll (1d), Special Weapon Change (1c, 1d) | `pl_stance` when the move begins | a command whose directions pass through down (236, 623, 214) can be finished while the fighter still crouches from them: then `pl_stand_ret` goes to `N_STAND_UP` and `pl_turn_ck` to `N_CROUCH_TURN` (`src/pl_act.c:65-68,562-563`) | the fighter stood when the move began |
| every character | a shot that reads the fighter's `alpha` | `pl_w->alpha` | round start sets 1 (`src/pl_sub.c:213,311,401`) | the fighter fully opaque |

## Silver Samurai's element

`elem` is 0 with no element, 1 with lightning (Toki-Rai), 2 with ice (Toki-Hyo) and 3 with fire (Toki-En) (`raimei_tbl`, `src/s_pl2f.c:185`). It changes more than the attacks' properties: several moves play another animation or become another move. The preview shows all of them with no element.

| Move | What the element changes | Source |
|---|---|---|
| Shuriken (ground, air) | his own animation: `Char_Special` row 56 or 60 plus `elem` | `src/s_pl2f.c:904,931` |
| Shuriken's shot (`shl2f_00`) | not its animation (always 21:2), but its speed (lightning 1.5 times, fire divided by 0.75), its time out (ice 4 times), its number of hits and its attack number | `src/shl2f_00.c:88-112` |
| Hyakuretsutou | its animation, by element and strength (`rapid_char_tbl`), and its attack number | `src/s_pl2f.c:1070-1094,1108` |
| Running Hyakuretsutou (`sp_dash_move`) | its attack number | `src/s_pl2f.c:1368-1371` |
| Raimeiken (236+KK) | the move itself: Hyougaken with ice, Homuraken with fire | `src/s_pl2f.c:185-193,351` |
| Cho-Shuriken | in the air only with lightning | `src/s_pl2f.c:164-175` |
| Jumping normals | with lightning they use the super jump's table | `src/s_pl2f.c:442-457,480` |
| The launcher (`pl2f_upper`) | attack number 93 instead of 61 with fire | `src/s_pl2f.c:698-699` |

## The fighter's place in the team

These do not come from an earlier move but from a tag or an assist call. The ordinary preview shows the fighter on point and in the fight; an assist's preview does not use these values.

| Character | Move or shot | Value it reads | The preview shows |
|---|---|---|---|
| Rogue (0a) | `pls0a_02_move` (`src/pls0a_02.c:98`) | the owner's `be_flag` (`include/pl_work.h:39`) | 1, in the fight |
| Jill (11) | `shl11_01_a_move` (`src/shl11_01.c:164`) | `pl_w->team_no` (`include/pl_work.h:371`) | 0, on point |
| B.B. Hood (1f) | Apple for You's scrap (`shl1f_03_scrap_move`, `src/shl1f_03.c:298`) | `pl_w->team_no` | 0, on point |
| Strider (05) | Ouroboros (`shl05_00_move`, `src/shl05_00.c:128`) and Formation B (`shl05_02_4_wait`, `src/shl05_02.c:656`) | the owner's `disp_flag` (`include/pl_work.h:100`) | 1, in the fight |
| Jin (37) | Blodia Vulcan (`shl37_01_0_ride`, `src/shl37_01.c:246`) | `pl_w->disp_flag` | 1, in the fight |
| Cable (17) | Viper Beam as an assist (`shl17_00_curve`, `src/shl17_00.c:281`) | `beam_lv[0]`, the beam's level: on point `beam_lv_ck` raises and lowers it with the buttons (`src/s_pl17.c:1811-1826`); an assist's partner keeps its round-start 0 until it has acted on point (`src/pl_sub.c:168-181,408`) | level 0 |
| Morrigan (03) | Soul Fist (H) as an assist (`shl03_00_flag_free`, `src/shl03_00.c:85`) | `shot_gen`, as on point above; an assist's partner keeps its round-start 0 until it has acted on point | 0: no shot was dash-cancelled before |
| Rogue (0a) | Power Drain (H) as an assist (`pls0a_02_move`, `src/pls0a_02.c:121`) and her main (`src/s_pl0a.c:344-400`) | `power_type`, `glow_timer` and the power timers, as on point above; a partner that has not acted on point has taken no power | no power taken |
| Amingo (15) | Bite (H) as an assist (`shl15_00_ck`, `src/shl15_00.c:131`; `shl15_00_dm_main`, `:209`; `shl15_00_head_move`, `:283`) | `pl_w->team_no`, the partner's slot (1 or 2), which the shot only compares with its own copy (`src/shl15_00.c:19,37`); a tag changes it | slot 1, the first partner: the same shot as for slot 2 |

## Air specials: the jump before the move

An air special or air hyper needs a jump before it. The preview shows it from a neutral normal jump out of the round-start place, with the move's command on the jump's top frame: the first frame on which the fighter no longer rises (user ruling, 2026-12-03: "jump's peak"). The code is `rrf_preview_jump_to_peak` in `tools/c/lib/routine_run_float_eval.c`, and `tools/c/lib/move_preview.c` picks the scenario. Jump normals, air throws and the air rows with a scenario of their own (Strider's Excalibur, Iceman's air Ice Beam, Omega Red's air Coil, Sentinel's Hard Drive) keep theirs.

| Value | What changes it | The preview shows |
|---|---|---|
| the height and the fall speed when the command is entered (`pos.y`, `spd.y`) | when in the jump the command is entered | the top of the jump. A move that keeps the jump's speed falls at once from there (Akuma's air Tatsumaki Zankuukyaku lasts 30 frames), one that rises first falls farther (Sakura's Air Shououken lasts 57 and 81 frames), and a shot made higher flies longer |
| `jump_dir` | the stick at takeoff (`act_jump`, `src/pl_act.c:1380-1383`: neutral -1, forward 0, back 1) | a neutral jump, -1 |
| the kind of jump | a super jump sets `sjump_flag` and has its own speeds (`act_sjump`, `src/pl_act.c:1543`) | a normal jump |
| what the fighter's own main, its animation and its timers did during the rise | the rise is played only for the fighter's place and the camera | their round-start values |

## After the move's end

The preview goes on after the move's end while its shots are out, with nothing pressed. What the fighter does then (`tools/c/lib/routine_run_tail.c`) rests on these values, which earlier actions change:

| Value | What changes it | The preview shows |
|---|---|---|
| `sjump_flag` at the end of an air move (`pl_jump_ret2`, `src/pl_act.c:103`) | a super jump before the move sets it (`act_sjump`, `src/pl_act.c:1543`), and the move then ends in the super jump's fall | a normal jump before the move |
| `fly_flag` at the end of a move (`src/pl_act.c:54,102`) | a flight started before the move (the character's own routine sets it) | no flight |
| `speed_up_timer`, `speed_plus_timer` | a speed-up widens the bounds of the sideways speed in a fall (`src/pl_main.c:261-264`, `src/pl_sub.c:899-901`); this changes the fall after Guile's air Somersault Kick and Storm's Hail Storm | no speed-up |
| `wall_ng_timer`, `wall_wide_timer` | a tag, a change, an assist or a hit sets them (`src/pl_main.c:1199-1658`, `src/pl_team.c:163-281, src/pl_tag.c:337-488`, `src/pl_dm.c:621,756`, `src/pl_bounce.c:411`); while one is set the fighter is not held by the camera's edge at 285 (`pl_wall_ck`, `src/pl_sub.c:1089-1120`) | both 0 |
| the opponent's place | the push between the bodies and the turn after landing compare with its x (`pl_push`, `src/pl_sub.c:589-641`; `pl_turn_ck`, `src/pl_act.c:553-565`) | the opponent at its round-start place |
| Storm (2a): the stick and buttons in her fall | held, they steer her hover (`pl2a_float`, `src/s_pl2a.c:1617-1640`), which changes where she is after Hail Storm and so when its hail leaves the screen | nothing held |
| Kobun (3a): his life while a shot of his is still out | under 32 his main starts another effect every frame it can (`src/s_pl3a.c:307`); the opponent's hits lower it (`src/pl_dmg.c`) | full life |
| an assist with a shot still out after its move: a tag-out waiting for it | with none waiting the assist stands 40 frames and hops off the screen (`team_end_ck`, `src/pl_team.c:509-520`; `src/pl_main.c:1606-1629`); a tag or a counter tag asked for before changes how it leaves | none waiting |

## Buttons after the command

The preview presses the move's own command and then nothing. A move that reads a button still held after its command is shown as if the button were let go, and one that waits for a later press never gets it.

| Character | Move or shot | Value it reads | The preview shows |
|---|---|---|---|
| Cable (17) | Electrap: the trap (`src/shl17_01.c:144-147`) | `sw_hold[0]`, the kicks of the command while they stay held (`electrap_ck`, `src/s_pl17.c:216-217`; `pl17_main`, `:301`) | the kicks let go: the trap bursts when its timer ends. Held, they keep it for up to 60 more frames |
| Spiral (31) | Dancing Sword: the swords beside her (`shl31_00_follow`, `src/shl31_00.c:171-200`) | a press fires them; a hit on her drops them | nothing pressed: the swords stay, and the preview stops following them after 600 frames |

## Shots shown in one version

Some shots read the game's frame counter (`Sys->game_timer0`, which `src/sys_task.c:239-243` counts on every frame of the game) or draw a random number (`nlRand`, `nlRandom`, `src/lib/libnaomi/nlmath.c:352-362`). Nothing ties either to the move: in a round the counter and the generator are wherever the frames before the move left them, so the same move comes out in several versions.

The preview shows one of them (user ruling, 2026-12-03). In a shot's code the frame counter is 0 on the move's first frame and counts every frame from there, hit stop and hyper flash included. A shot's random numbers come from the game's own generator, started at its start value 1 on the move's first frame; only the shots' draws are counted, not those of the fighter's own code, the smoke and dust, the stage or the opponent. The code is `rrx_preview_clock` and `rrx_preview_rand` in `tools/c/lib/routine_run_effects.c`.

| Character | Move | Shot routine | Reads | What it decides |
|---|---|---|---|---|
| Magneto (2c) | Magnetic Tempest | `shl2c_01_wait`, `src/shl2c_01.c:90` | frame counter (`& 3`) | which of two attacks a spark carries: one on three frames of four, the other on the fourth |
| Blackheart (35) | Judgement Day | `shl35_04_judgement_init`, `src/shl35_04.c:1318` | frame counter (`& 1`) | which of two attacks a spirit carries |
| Blackheart (35) | Armageddon | `shl35_02_drop_stay`, `src/shl35_02.c:299` | frame counter (`& 7`) | on which frames the drop makes a bat (every 8th) |
| Blackheart (35) | Armageddon | `shl35_02_bat_fly`, `src/shl35_02.c:447` | frame counter (`& 31`) | on which frames a bat sets its attack again |
| Kobun (3a) | Paper Planes (L), (H) | `shl3a_02_move`, `src/shl3a_02.c:99,106` | frame counter (`& 4`) | on which frames the plane shakes and turns, and its blink after its timer |
| Sentinel (34) | Stand HP, Crouch HP | `shl34_03_part_move`, `src/shl34_03.c:197` | frame counter (`& 1`) | on which frames an arm part sets its hit (every other frame) |
| Ruby Heart (13) | Sublimation | `ef_sublimation_rise`, `src/shl13_00.c:1059,1072` | frame counter (`% 14`, `& 1`) | on which frames the rise sets its attack again, and its width |
| Strider (05) | Legion | `shl05_02_init1`, `shl05_02_init2`, `src/shl05_02.c:154,182` | random number | how fast each of the 16 soldiers falls |
| Gambit (28) | Cajun Explosion | `shl28_01_2_init`, `src/shl28_01.c:245` | random number | which of two animations a blast shows |
| Psylocke (08) | Psy-Blast, all four | `src/shl08_00.c:105,143,171` | random number | when the shot drops each spark: the first after 1 to 8 frames, the next every 1 to 4 |
| Psylocke (08) | Psy-Blast, all four | the spark, `src/pls08_01.c:57,61` | random number | how each spark looks |
| Cable (17) | Electrap | the trap's sparks, `src/shl17_01.c:421-426` | random number | each spark's angle and which of two animations it shows |
| Captain Commando (38) | Captain Corridor (LP), (HP) and as an assist | `shl38_00_mark_main`, `src/shl38_00.c:332` | random number (the fighter's own `Rnd()`, in `pl38_char_rnd_set_3`, `src/s_pl38.c:2180-2190`) | which stand pose he takes after the move; the mark frees itself when his pose changes |
| Shuma-Gorath (2d) | Hyper Mystic Smash | `shl2d_01_init`, `src/shl2d_01.c:63` | random number (`Rnd() & 3`) | which of four kinds each of the ten eyes is; the preview shows all ten as kind 1, and the other kinds light up on other frames |
| Storm (2a) | Double Typhoon (63214+K, the gamma assist) | `shl2a_01_init`, `src/shl2a_01.c:114` | random number (`(Rnd() & 3) + 1`), written to her own animation counter | how long she holds the pose, 1 to 4 frames; the preview shows 2, a move of 86 frames, the length the game measured |
| Gambit (28) | Royal Flush | `shl28_00_t9_stay`, `src/shl28_00.c:926-928` | where he stands on the stage, through the camera the cards are checked against | when the shower of cards cuts his last hold from 127 frames to 8; the preview shows the move from his round-start place, 215 frames, the length the game measured |

A shot that reads the counter only to pick its look (a blink, a palette, one of two sprites with the same boxes) follows the same counter and is not listed.

### The opponent's body

A shot can also read who the opponent is. Each eye of Shuma-Gorath's Hyper Mystic Smash checks whether it is inside the body of a fighter of the opponent's team (`shl2d_01_body_ck`, `src/shl2d_01.c:192-215`, on `size_top` and `size_bottom`), and lights up when it is. The preview's opponent is Ryu (user ruling, 2026-12-03): the point of the team has Ryu's sizes (`pl_size_tbl`, `src/chrdef.c:49`) and its two partners are off the screen. Against a taller or shorter opponent an eye lights up on another frame. The code is `still_rival` and `rrv_pl_work_elem` in `tools/c/lib/routine_run_value.c`.

An air throw is shown for one pair of jumps too. Cyclops's Air Beam Throw (06) fires a beam whose screen check (`shl06_01_in_view`, `src/shl06_01.c:581`) reads the camera, and the camera's height at the catch follows from when in the two jumps he catches the opponent (`scr_y_normal`, `src/scr.c:461-467,873-890`). The preview shows the pair of jumps its throw scenario plays (`rr_ground_throw_start`, `tools/c/lib/routine_run_throw.c`).

### Reads past the game's own data

A shot's code may also set its fighter's own animation, and the preview runs it as the game does, after the fighter's code of the same frame (`src/all_move.c:18-25`; user ruling, 2026-12-04): Storm's Double Typhoon, Gambit's Royal Flush, Shuma-Gorath's Chaos Dimension (`src/pls2d_00.c:389`) and Captain Commando's Captain Sword (`src/shl38_02.c:258`). Such a write after the move's end call is not followed.

In one shot the game's code steps past the end of one of its own animations. What it gets is whatever the character's data file has after it, so the result belongs to the file's layout, not to the move. The preview reads the disc's file each time and shows the next rows only where another animation starts right there; otherwise the frame stays unknown (user ruling, 2026-12-04).

Four more shots read past the end of a table in the game's code: Iceman's Ice Avalanche (`src/shl09_02.c`), Hayato's Rasetsu Zan (`src/shl12_00.c`), Ruby Heart's Flammeile (`src/shl13_00.c`) and Captain Commando's Captain Sword (`src/shl38_02.c`). What they got depended on the build's layout. Since `v0.6.70.43.1` the source holds those values itself, the ones the PC port's build read, so the moves are as before and neither the game nor the preview depends on the layout.

| Character | Move | Routine | Reads past | The preview reads |
|---|---|---|---|---|
| Cable (17) | Viper Beam (LP, HP, the alpha assist) | `pls17_00_move2`, `src/pls17_00.c:176-181` | animation 27:17 of the muzzle flash: frames 3 to 7 are asked of an animation of 3 rows (`data/char_17.c:2510-2514`) | the next rows of `PL17_DAT.BIN`, which the game holds whole: the rows of 27:18 and 27:19, which follow 27:17 in the file |

## Not shown yet

Nothing at the moment: every shot that was listed here is now shown in its round-start version, in the tables above.

## Not modelled

What the game does and the preview leaves out. No shot track is lost to any of these; each changes only where or how long something is drawn.

| Situation | In the game | The preview shows | Why it is left |
|---|---|---|---|
| Two bodies pushing each other | `pl_push` moves a fighter whose body overlaps the opponent's (`src/pl_sub.c:589-641`, run after both wall checks by `pl_push_ck`, `src/pl_tag.c:222`) | a move that travels through the opponent's place goes on through it: Rogue's Dive Punch (HK), Sabretooth's Berserker Claw X | the preview holds no contact between the fighter and the still opponent, the same as for hits |
| The screen's edge while a wall timer is set | the timers count down each frame (`src/pl_main.c:271-272`); while `wall_ng_timer` is above 0 the fighter is not held at 285, and while `wall_wide_timer` is above 0 it is held at 293.33334 (`pl_wall_wide_ck`, `src/pl_sub.c:1132-1154`) | the fighter is not held at the edge on such a frame: Hulk's Gamma Charge, whose crush timer may set `wall_ng_timer` (`src/s_pl0d.c:320-323`), and the attacking assists of Sakura (22), Storm (2a) and Sabretooth (2b), whose arrival sets it (`src/pl_main.c:1486-1530`) | the other moves that set a timer (Yoga Teleport, Strider's Warp, the holds and throws) fire no shot, so no previewed move reaches this code and it could not be checked on real data |
| The fighter's own motion after the move's end | the fighter recovers, falls, lands or hovers while its shots are still out | the fighter drawn at the last place of its move while the shots play out (`tools/c/editor/app_shots.c`); the values the shots read from it are followed (`tools/c/lib/routine_run_tail.c`) | the editor draws the fighter only from the move's own frames; drawing the rest would be a new display, offered to the user on 2026-12-04 and not asked for |
| The end of a flight | Iron Man falls when Flight's timer runs out (`fly_end`, `src/s_pl2e.c:1858`); every other flier's flight ends the same way in its own file | Iron Man's Flight up to the frame its flames go, which is the frame the flight ends; another flier's flight up to the move's end call | the preview goes on after a move only while one of its shots is out, and no other flier's flight fires one |
| A shot that sets the fighter's animation after the move's end call | the write runs like any other (`src/all_move.c:18-25`) | not followed: the shot's track would end lost there | no move does this, so there is nothing to check it against |

## Adding a move

1. Add a row to the table that fits: the character with its id, the move or shot with the routine and line that reads the value, the value, what changes it, and what the preview shows.
2. If the preview should show the round-start version, add the value to `rr_round_table` in `tools/c/lib/routine_run_round.c` with the game source that sets it at round start.
