# Moves that change with earlier actions

Some moves, or the shots they spawn, read a value that the fighter's earlier actions in the round have changed: a counter of shots already out, a power taken from the opponent, an install that is still running. The move then does something different from what it does as the first action of a round.

The move editor's ordinary preview shows a move as the fighter's first action of a round, against a still opponent, so it shows only the round-start version of these moves (user ruling, 2026-12-03: round start is enough for now). The values and the game source that sets each are in `tools/c/lib/routine_run_round.c`. The preview also has no input after the move, so these values stay as they are while the move's shots go on after its end.

This file lists every such move found so far, so that the other versions can be added to the preview later. When a new one comes up, add a row.

## Shown in its round-start version

| Character | Move or shot | Value it reads | What changes the value | The preview shows |
|---|---|---|---|---|
| Morrigan (03) | Soul Fist, Diagonal Soul Fist and Soul Drain: the shot's end (`shl03_00_flag_free`, `src/shl03_00.c`) | `shot_gen` (`include/pl03_def.h`), which says whose `shot_flag` it is; one ground Soul Fist may be out at a time (`soul_ck`, `dsoul_ck`, `drain_ck`, `src/s_pl03.c`) | a dash cancel of a shot move counts it (`shot_dash_ck`, `src/s_pl03.c`) | `shot_gen` 0: no shot was dash-cancelled before |
| Anakaris (04) | Coffin Dance, Royal Judgement, Cobra Blow and Mummy Drop in the air: whether they hold him still or let him sink (`pl04_sp_atck`, `src/s_pl04.c`) | `air_sp_cnt` (`include/pl04_def.h`) | each of them started in the air counts it; the ground, a hit or a throw sets it to 0 (`pl04_main`, `src/s_pl04.c`) | the first of the jump: he stays at his height |
| Morrigan (03) | her air normals after a Shell Pierce (`j.2HK`): whether another may start (`jump_atck_ck`, `src/pl_act.c`) | `pierce_free` (`include/pl03_def.h`), which keeps `jump_atk_cnt` full (`pl03_main`, `src/s_pl03.c`) | a Shell Pierce that touches the opponent sets it; landing, a hit or a catch clears it | `pierce_free` 0: one punch and one kick a jump |
| Strider (05) | Ouroboros (`shl05_00_circle`, `src/shl05_00.c`) and Formation B (`shl05_02_4_wait`, `src/shl05_02.c`): both stop when he has no life left | the owner's `vital_new`, his life | the opponent's hits (`dm_life_take`, `guard_ef_set`, `dm_ko_req`, `src/pl_dmg.c`) and his own `vital_sub` (`src/pl_dmg.c`) | full life, 144 (`pl_restart_set`, `src/pl_sub.c`) |
| Wolverine (07) | the shot of Berserker Barrage X (`shl07_00_init`, `src/shl07_00.c`) | `pl_w->type` | the special barrage (`barrage_move`, `src/s_pl07.c`); escape and win (`escape_first`, `escape_second`, `act_win`, `src/pl_act.c`) | `type` 0 |
| Iceman (09) | `shl09_00_move` (`src/shl09_00.c`) | `pl_w->speed_up_flag`, made every frame from `speed_up_timer` and `speed_plus_timer` (`src/pl_main.c`) | a speed-up set in a character's own file (`charge_wait`, `src/s_pl07.c`, `pl0a_main`, `src/s_pl0a.c`, `sp_speed`, `src/s_pl31.c`, `charge_wait`, `src/s_pl39.c`) | no speed-up |
| Iceman (09) | Ice Fist (LP), (HP): the ice arm (`pls09_02_move`, `src/pls09_02.c`); the move is refused while the arm is on (`fist_ck`, `src/s_pl09.c`) and his punches change with it (`stand_punch_move`, `crouch_punch_move`, `jump_punch_move`, `src/s_pl09.c`) | `arm_flag` and `arm_hit_cnt` (`include/pl09_def.h`) | Ice Fist sets the arm with three hits (`fist_move`, `src/s_pl09.c`); each punch that hits uses one (`shl09_04_move`, `src/shl09_04.c`) and his main takes the arm off at none (`pl09_main`, `src/s_pl09.c`) | the round's first Ice Fist: the arm stays on, and the preview stops following it after 600 frames |
| Rogue (0a) | `pls0a_02_move` (`src/pls0a_02.c`), and her main (`pl0a_main`, `src/s_pl0a.c`) | `power_type`, `glow_timer` and the power timers `tlocal[11..19]` (`TM_POWER_1`, `TM_POWER_2`, `TM_POWER_3`, `include/pl0a_def.h`) | the drains and the Dive Punch (`drain_wait`, `drain_move`, `sp_drain_end`, `dive_turn`, `dive_dive`, `dive_end`, `src/s_pl0a.c`), the catches that take a power (`drain_move`, `sugah_rise`, `src/s_pl0a.c`, `power_set`) | no power taken |
| Captain America (0b) | Shield Slash (LP), (HP) and (L) as an assist: the shield's two parts (`shl0b_01_move`, `src/shl0b_01.c`); the move is refused while the shield is out (`slash_ck`, `src/s_pl0b.c`) and several normals change with it (`stand_punch`, `crouch_punch`, `src/s_pl0b.c`) | `shield_st` (`include/pl0b_def.h`) | the shield sets it when it is thrown (`shl0b_00_away_move`, `src/shl0b_00.c`) and clears it when it comes back (`shl0b_00_follow_move`, `src/shl0b_00.c`) | the shield in his hand when the move begins: `shield_st` 0. The shield is followed through its throw and back to his hand, where its track ends (the game never frees it); its two parts are hidden on every one of those frames, as the game's code hides them (`shl0b_01_rot_move`, `shl0b_01_norm_move`, `src/shl0b_01.c`). The (L) assist is shown the same way |
| Captain America (0b) | Shield Slash (LP), (HP) and (L) as an assist: where the shield in his hand is drawn (`shl0b_00_frame_set`, `src/shl0b_00.c`) | `rot[2]`, `rot_ofs_x`, `rot_ofs_y` | a hit or a catch on him (`pl_rot_ofs_set`, `catch_pos_set`, `caught_pos_set`, `src/pl_dm.c`, `caught_down`, `src/pl_main.c`) | all three 0: he has not been hit or caught |
| Morrigan (03) | Aerial Soul Drain (HK): the drain when the shot touches the floor (`shl03_00_drain`, `src/shl03_00.c`) | both fighters' hyper gauges (`gauge_level`, `gauge`) | every attack and every hit fills them, a hyper combo spends them | the shot without a hit, where the amounts decide nothing (they feed only a trace line of the port); the preview does not hold the amounts, which would set the drain on a hit |
| Magneto (2c) | Magnetic Blast from the top of the jump: his fall after the move's end, which the blast's screen check follows through the camera (`shl2c_00_jblast`, `src/shl2c_00.c`) | `fly_flag` (`pl2c_main`, `src/s_pl2c.c`) | his flight command sets it (`fly_init`, `src/s_pl2c.c`) | `fly_flag` 0: no flight, so his main leaves the fall's speeds alone and the blast is followed to the floor or off the screen |
| Iron Man (2e) | Flight: the two flames, which last as long as the flight (`pls2e_00_fly_move`, `src/pls2e_00.c`; `pls2e_00_fly_ground_move`) | `fly_flag` and the flight's timer `fly_timer` (`fly_init`, `src/s_pl2e.c`) | a second Flight while flying ends the flight instead (`fly_init`, `src/s_pl2e.c`); a jump attack ends it too (`jump_kick`, `src/s_pl2e.c`) | `fly_flag` 0 when the move begins: the take-off, then the hover with nothing pressed until the timer of 480 frames runs out and the flames go; his fall after that is not shown |
| Every character that flies | the height of a flying fighter after the wall check (`pl_wall_ck`, `src/pl_sub.c`), and of a shot that copies it, such as the first flame of Iron Man's Flight (`pls2e_00_fly_move`, `src/pls2e_00.c`) | `wall_ng_timer` and `wall_wide_timer`, which switch the check off while above 0 (`pl_wall_ck`, `src/pl_sub.c`, counted down in `pl_move_fight`, `src/pl_main.c`) | a tag or an assist's change action (`act_change_out`, `act_change_gattai`, `act_change_zero`, `act_change_assist`, `act_change_hyper`, `act_change_tag_end`, `src/pl_main.c`, `change_tag`, `change_in`, `src/pl_team.c`, `change_active_tag`, `change_counter_tag`, `act_change_counter_tag`, `src/pl_tag.c`), a hit taken (`dm_away_move`, `dm_snap_move`, `src/pl_dm.c`), a bounce (`pl_bounce_on_damage_post`, `src/pl_bounce.c`) | both 0: the check runs on every frame against the still opponent standing on the floor, so Iron Man's Flight rises to a height of 166.339 and hovers there, and its first flame is drawn at that height |
| Doctor Doom (0f), Dhalsim (25), M. Bison (26), Storm (2a), Magneto (2c), War Machine (2e), Iron Man (33), Sentinel (34) | their air normals: whether another may start in the same jump (`jump_atck_ck`, `src/pl_act.c`); and 22+KK, which takes off or turns unfly off (`pl_unfly_ck`, `src/pl_unfly.c`) | `unfly_on` (`include/pl_work.h`), which keeps `jump_atk_cnt` full (`pl_unfly_main`, `src/pl_unfly.c`) | `22+KK` turns it on and off; a hit, an empty gauge or leaving the point turns it off | `unfly_on` 0: one punch and one kick a jump, and 22+KK takes off |
| Every character | where a fighter that reaches the screen's edge during a move is held (`pl_wall_ck`, `src/pl_sub.c`), and every shot placed from the fighter or the camera after that, such as the hail of Storm's Hail Storm | `wall_ng_timer` and `wall_wide_timer`, which switch the hold off while above 0 (`pl_wall_ck`, `src/pl_sub.c`), and the camera's place, which follows both fighters (`scr_x_normal`, `src/scr.c`) | the same as the row above for the timers; every earlier step of either fighter for the camera | both timers 0 and the camera at rest between the two round-start places when the move begins: the fighter is held 285 from the camera's centre of the frame before. The push of two bodies against each other (`pl_push`, `src/pl_sub.c`) is not shown, so a move that travels through the opponent's place, such as Rogue's Dive Punch (HK) or Sabretooth's Berserker Claw X, goes on through it |
| Tron (10) | Kobun Launch: the Servbot's landing (`shl10_01_land`, `src/shl10_01.c`; `shl10_01_safe_land`); the move is refused while a Servbot is out (`kobun_ck`, `src/s_pl10.c`) | `throw_cnt` (`include/pl10_def.h`) | each Servbot launched counts it (`shl10_01_set`, `src/shl10_01.c`) and takes it back when it lands | no Servbot out before |
| Jill (11) | Zombie Escape (LK) (`shl11_01_a_move`, `src/shl11_01.c`; `shl11_01_b_move`): her main acts after the move's end only with the value set (`pl11_main`, `src/s_pl11.c`) | `charge_flag` (`include/pl11_def.h`) | a Stars charge held from before the move (`stars_ck`, `src/s_pl11.c`) | no charge held |
| Ruby Heart (13) | the Fantome effects (`ef_fantome_move`, `ef_fantome_shot_move`, `ef_fantome_front_move`, `src/shl13_00.c`) | `mille_shot_flag` (`include/pl13_def.h`) | Mille Fantomes sets it (`ef_mille_init`, `src/shl13_00.c`) and clears it at its end (`ef_mille_end`, `ef_mille_vanish`, `src/shl13_00.c`) | Fantome without Mille Fantomes running |
| Roll (1d) | Flowers and Flowers (H) as an assist: each flower's end (`shl1d_00_end`, `src/shl1d_00.c`); on the ground the move is refused while one is out (`flower_ck`, `src/s_pl1d.c`) | `shot_cnt` (`include/pl1d_def.h`) | each flower counts it up when it is made (`shl1d_00_set`, `src/shl1d_00.c`) and down at its end | no flower out before |
| Mega Man (1c), Roll (1d) | Weapon Activation: which item it uses (`item_jmp[lw->item]`, `sp_item`, `src/s_pl1c.c`, `sp_item`, `src/s_pl1d.c`) | `item` (`include/pl1c_def.h`) | picking up the item of a Special Weapon Change sets it (`pls1c_05_hit`, `src/pls1c_05.c`) and the shot `pls1c_02` sets it to 1 (`pls1c_02_init`, `src/pls1c_02.c`); it is kept from round to round (`pl1c_tlocal_init`, `src/s_pl1c.c`) | item 0, the Rock Ball: no item picked up in the match |
| Mega Man (1c), Roll (1d) | Special Weapon Change, all six rows: the picked item's pickup check (`pls1c_05_hit_ck`, `src/pls1c_05.c`) | `shield_flag` (`include/pl1c_def.h`) | a Leaf Shield of Weapon Activation sets it while it circles the fighter (`shl1c_04_set`, `src/shl1c_04.c`) and clears it when it goes | `shield_flag` 0: no Leaf Shield out. The fighter stands still after the move, so the falling item drops into his catch box and he picks it up (`pls1c_05_box_ck`, `src/pls1c_05.c`); walking, jumping or a new command would change where and when, or leave the item until its 300-frame timer ends. A Mega Man or Roll opponent could catch it too (`pls1c_05_hit_ck`, `src/pls1c_05.c`); the preview's opponent is Ryu |
| B.B. Hood (1f) | Smile & Missile (LP), (HP): the pose she lands in after the move, which its shot compares with its own copy (`shl1f_01_move`, `src/shl1f_01.c`; `pl_land_set`, `src/pl_act.c`) | `jump_dir` | the action before the command: a walk sets it (`act_walk`, `src/pl_act.c`), and holding back for the charge walks back, which gives 1 (`act_walk`, `src/pl_main.c`) | -1, from the stand (`act_stand`, `src/pl_act.c`): `Char_Jump` 3 |
| Charlie (21) | Moonsault Slash (LK), (HK): the pose he falls in after the move, which its shot compares with its own copy (`shl21_00_follow_move`, `src/shl21_00.c`; `jump_ret_set`, `src/pl_act.c`) | `jump_dir` | the jump before this air special: the stick at takeoff sets it (`act_jump`, `src/pl_act.c`: neutral -1, forward 0, back 1) | -1, a neutral jump: `Char_Jump` 9 |
| Gambit (28) | Cajun Explosion: the pose he falls in after the move, which its first shot compares with its own copy (`shl28_00_t2_main`, `src/shl28_00.c`; `jump_ret_set`, `src/pl_act.c`) | `jump_dir` | the action before the command: a walk sets it (`act_walk`, `src/pl_act.c`), the stand sets -1 (`act_stand`, `src/pl_act.c`) | -1, from the stand |
| Dhalsim (25) | `shl25_04_init` (`src/shl25_04.c`) | `flame_no` (`include/pl25_def.h`) | Yoga Inferno (`inferno_flame`, `src/s_pl25.c`) | `flame_no` 0 |
| Spiral (31) | Dancing Sword and its assists (`shl31_00_out`, `src/shl31_00.c`; `shl31_00_follow`); the move is refused with all six swords out (`sp_sword_ck`, `src/s_pl31.c`) | `sword_flag[6]` (`sword_flag`, `include/pl31_def.h`) | the move sets a flag for each sword it makes (`sword_move`, `swords_move`, `src/s_pl31.c`); a sword clears its own when it is fired or she is hit (`shl31_00_out`, `shl31_00_follow`, `src/shl31_00.c`) | no sword out before: six swords come out |
| Shuma-Gorath (2d) | Mystic Smash (LK, HK, the beta assist): how long the four after-images stay once he lands from his rebound off a guard (`shl2d_02_move`, `src/shl2d_02.c`, `timer0 = 4 - type`) | `type` | a Chaos Dimension catch leaves it 1 (`chaos_catch_drop`, `chaos_catch_appear`, `src/s_pl2d.c`); his throw catch sets it from the stance (`k_catch_init`, `src/s_pl2d.c`) | `type` 0: the after-images stay their longest |
| Silver Samurai (2f) | every move the element changes: see "Silver Samurai's element" below | `elem` (`include/pl2f_def.h`) | a Toki hyper combo sets it (`elem_k_set`, `src/s_pl2f.c`); it returns to 0 when the element runs out (`pl2f_main`, `elem_cnt`, `src/s_pl2f.c`) | no element |
| Blackheart (35) | `shl35_04` (`shl35_04_link`, `shl35_04_end_ck`, `src/shl35_04.c`) | `shot_no` (`include/pl35_def.h`), compared with the shot's own copy | `shot_init` of the heavy normals counts it (`shot_init`, `src/s_pl35.c`) | the first shot of the round |
| every character | a shot that reads the fighter's action or pose after the end of a ground move whose own code never writes the stance: Charging Star (0b), Hyper Mega Man (1c), Hyper Roll (1d), Special Weapon Change (1c, 1d) | `pl_stance` when the move begins | a command whose directions pass through down (236, 623, 214) can be finished while the fighter still crouches from them: then `pl_stand_ret` goes to `N_STAND_UP` and `pl_turn_ck` to `N_CROUCH_TURN` (`src/pl_act.c`) | the fighter stood when the move began |
| every character | a shot that reads the fighter's `alpha` | `pl_w->alpha` | round start sets 1 (`pl_restart_set`, `pl_work_set`, `pl_work_init`, `src/pl_sub.c`) | the fighter fully opaque |

## Silver Samurai's element

`elem` is 0 with no element, 1 with lightning (Toki-Rai), 2 with ice (Toki-Hyo) and 3 with fire (Toki-En) (`raimei_tbl`, `src/s_pl2f.c`). It changes more than the attacks' properties: several moves play another animation or become another move. The preview shows all of them with no element.

| Move | What the element changes | Source |
|---|---|---|
| Shuriken (ground, air) | his own animation: `Char_Special` row 56 or 60 plus `elem` | `sp_shuriken`, `sp_jshuriken`, `src/s_pl2f.c` |
| Shuriken's shot (`shl2f_00`) | not its animation (always 21:2), but its speed (lightning 1.5 times, fire divided by 0.75), its time out (ice 4 times), its number of hits and its attack number | `shl2f_00_init`, `src/shl2f_00.c` |
| Hyakuretsutou | its animation, by element and strength (`rapid_char_tbl`), and its attack number | `rapid_init`, `rapid_move`, `src/s_pl2f.c` |
| Running Hyakuretsutou (`sp_dash_move`) | its attack number | `sp_dash_move`, `src/s_pl2f.c` |
| Raimeiken (236+KK) | the move itself: Hyougaken with ice, Homuraken with fire | `raimei_ck`, `raimei_delay_ck`, `src/s_pl2f.c` |
| Cho-Shuriken | in the air only with lightning | `hshuriken_ck`, `src/s_pl2f.c` |
| Jumping normals | with lightning they use the super jump's table | `nml_atck`, `jump_atck`, `src/s_pl2f.c` |
| The launcher (`pl2f_upper`) | attack number 93 instead of 61 with fire | `pl2f_upper`, `src/s_pl2f.c` |

## The fighter's place in the team

These do not come from an earlier move but from a tag or an assist call. The ordinary preview shows the fighter on point and in the fight; an assist's preview does not use these values.

| Character | Move or shot | Value it reads | The preview shows |
|---|---|---|---|
| Rogue (0a) | `pls0a_02_move` (`src/pls0a_02.c`) | the owner's `be_flag` (`include/pl_work.h`) | 1, in the fight |
| Jill (11) | `shl11_01_a_move` (`src/shl11_01.c`) | `pl_w->team_no` (`team_no`, `include/pl_work.h`) | 0, on point |
| B.B. Hood (1f) | Apple for You's scrap (`shl1f_03_scrap_move`, `src/shl1f_03.c`) | `pl_w->team_no` | 0, on point |
| Strider (05) | Ouroboros (`shl05_00_move`, `src/shl05_00.c`) and Formation B (`shl05_02_4_wait`, `src/shl05_02.c`) | the owner's `disp_flag` (`include/pl_work.h`) | 1, in the fight |
| Jin (37) | Blodia Vulcan (`shl37_01_0_ride`, `src/shl37_01.c`) | `pl_w->disp_flag` | 1, in the fight |
| Cable (17) | Viper Beam as an assist (`shl17_00_curve`, `src/shl17_00.c`) | `beam_lv[0]`, the beam's level: on point `beam_lv_ck` raises and lowers it with the buttons (`beam_lv_ck`, `src/s_pl17.c`); an assist's partner keeps its round-start 0 until it has acted on point (`pl_init`, `pl_work_init`, `src/pl_sub.c`) | level 0 |
| Morrigan (03) | Soul Fist (H) as an assist (`shl03_00_flag_free`, `src/shl03_00.c`) | `shot_gen`, as on point above; an assist's partner keeps its round-start 0 until it has acted on point | 0: no shot was dash-cancelled before |
| Rogue (0a) | Power Drain (H) as an assist (`pls0a_02_move`, `src/pls0a_02.c`) and her main (`pl0a_main`, `src/s_pl0a.c`) | `power_type`, `glow_timer` and the power timers, as on point above; a partner that has not acted on point has taken no power | no power taken |
| Amingo (15) | Bite (H) as an assist (`shl15_00_ck`, `src/shl15_00.c`; `shl15_00_dm_main`; `shl15_00_head_move`) | `pl_w->team_no`, the partner's slot (1 or 2), which the shot only compares with its own copy (`shl15_00_set`, `shl15_00_part_set`, `src/shl15_00.c`); a tag changes it | slot 1, the first partner: the same shot as for slot 2 |

## Air specials: the jump before the move

An air special or air hyper needs a jump before it. The preview shows it from a neutral normal jump out of the round-start place, with the move's command on the jump's top frame: the first frame on which the fighter no longer rises (user ruling, 2026-12-03: "jump's peak"). The code is `rrf_preview_jump_to_peak` in `tools/c/lib/routine_run_float_eval.c`, and `tools/c/lib/move_preview.c` picks the scenario. Jump normals, air throws and the air rows with a scenario of their own (Strider's Excalibur, Iceman's air Ice Beam, Omega Red's air Coil, Sentinel's Hard Drive) keep theirs.

| Value | What changes it | The preview shows |
|---|---|---|
| the height and the fall speed when the command is entered (`pos.y`, `spd.y`) | when in the jump the command is entered | the top of the jump. A move that keeps the jump's speed falls at once from there (Akuma's air Tatsumaki Zankuukyaku lasts 30 frames), one that rises first falls farther (Sakura's Air Shououken lasts 57 and 81 frames), and a shot made higher flies longer |
| `jump_dir` | the stick at takeoff (`act_jump`, `src/pl_act.c`: neutral -1, forward 0, back 1) | a neutral jump, -1 |
| the kind of jump | a super jump sets `sjump_flag` and has its own speeds (`act_sjump`, `src/pl_act.c`) | a normal jump |
| what the fighter's own main, its animation and its timers did during the rise | the rise is played only for the fighter's place and the camera | their round-start values |

## After the move's end

The preview goes on after the move's end while its shots are out, with nothing pressed. What the fighter does then (`tools/c/lib/routine_run_tail.c`) rests on these values, which earlier actions change:

| Value | What changes it | The preview shows |
|---|---|---|
| `sjump_flag` at the end of an air move (`pl_jump_ret2`, `src/pl_act.c`) | a super jump before the move sets it (`act_sjump`, `src/pl_act.c`), and the move then ends in the super jump's fall | a normal jump before the move |
| `fly_flag` at the end of a move (`pl_stand_ret`, `pl_jump_ret2`, `src/pl_act.c`) | a flight started before the move (the character's own routine sets it) | no flight |
| `speed_up_timer`, `speed_plus_timer` | a speed-up widens the bounds of the sideways speed in a fall (`pl_move_fight`, `src/pl_main.c`, `pl_jump_move`, `src/pl_sub.c`); this changes the fall after Guile's air Somersault Kick and Storm's Hail Storm | no speed-up |
| `wall_ng_timer`, `wall_wide_timer` | a tag, a change, an assist or a hit sets them (`act_change_out`, `act_change_gattai`, `act_change_zero`, `act_change_assist`, `act_change_hyper`, `act_change_tag_end`, `src/pl_main.c`, `change_tag`, `change_in`, `src/pl_team.c`, `change_active_tag`, `change_counter_tag`, `act_change_counter_tag`, `src/pl_tag.c`, `dm_away_move`, `dm_snap_move`, `src/pl_dm.c`, `pl_bounce_on_damage_post`, `src/pl_bounce.c`); while one is set the fighter is not held by the camera's edge at 285 (`pl_wall_ck`, `src/pl_sub.c`) | both 0 |
| the opponent's place | the push between the bodies and the turn after landing compare with its x (`pl_push`, `src/pl_sub.c`; `pl_turn_ck`, `src/pl_act.c`) | the opponent at its round-start place |
| Storm (2a): the stick and buttons in her fall | held, they steer her hover (`pl2a_float`, `src/s_pl2a.c`), which changes where she is after Hail Storm and so when its hail leaves the screen | nothing held |
| Kobun (3a): his life while a shot of his is still out | under 44 (`VITAL_PART( 32 )`) his main starts another effect every frame it can (`pl3a_main`, `src/s_pl3a.c`); the opponent's hits lower it (`src/pl_dmg.c`) | full life |
| an assist with a shot still out after its move: a tag-out waiting for it | with none waiting the assist stands 40 frames and hops off the screen (`team_end_ck`, `src/pl_team.c`; `act_change_gattai_init`, `act_change_gattai_move`, `src/pl_main.c`); a tag or a counter tag asked for before changes how it leaves | none waiting |

## Buttons after the command

The preview presses the move's own command and then nothing. A move that reads a button still held after its command is shown as if the button were let go, and one that waits for a later press never gets it.

| Character | Move or shot | Value it reads | The preview shows |
|---|---|---|---|
| Cable (17) | Electrap: the trap (`shl17_01_move`, `src/shl17_01.c`) | `sw_hold[0]`, the kicks of the command while they stay held (`electrap_ck`, `src/s_pl17.c`; `pl17_main`) | the kicks let go: the trap bursts when its timer ends. Held, they keep it for up to 60 more frames |
| Spiral (31) | Dancing Sword: the swords beside her (`shl31_00_follow`, `src/shl31_00.c`) | a press fires them; a hit on her drops them | nothing pressed: the swords stay, and the preview stops following them after 600 frames |

## Shots shown in one version

Some shots read the game's frame counter (`Sys->game_timer0`, which `sys_task`, `src/sys_task.c` counts on every frame of the game) or draw a random number (`nlRand`, `nlRandom`, `src/lib/libnaomi/nlmath.c`). Nothing ties either to the move: in a round the counter and the generator are wherever the frames before the move left them, so the same move comes out in several versions.

The preview shows one of them (user ruling, 2026-12-03). In a shot's code the frame counter is 0 on the move's first frame and counts every frame from there, hit stop and hyper flash included. A shot's random numbers come from the game's own generator, started at its start value 1 on the move's first frame; only the shots' draws are counted, not those of the fighter's own code, the smoke and dust, the stage or the opponent. The code is `rrx_preview_clock` and `rrx_preview_rand` in `tools/c/lib/routine_run_effects.c`.

| Character | Move | Shot routine | Reads | What it decides |
|---|---|---|---|---|
| Magneto (2c) | Magnetic Tempest | `shl2c_01_wait`, `src/shl2c_01.c` | frame counter (`& 3`) | which of two attacks a spark carries: one on three frames of four, the other on the fourth |
| Blackheart (35) | Judgement Day | `shl35_04_judgement_init`, `src/shl35_04.c` | frame counter (`& 1`) | which of two attacks a spirit carries |
| Blackheart (35) | Armageddon | `shl35_02_drop_stay`, `src/shl35_02.c` | frame counter (`& 7`) | on which frames the drop makes a bat (every 8th) |
| Blackheart (35) | Armageddon | `shl35_02_bat_fly`, `src/shl35_02.c` | frame counter (`& 31`) | on which frames a bat sets its attack again |
| Kobun (3a) | Paper Planes (L), (H) | `shl3a_02_move`, `src/shl3a_02.c` | frame counter (`& 4`) | on which frames the plane shakes and turns, and its blink after its timer |
| Sentinel (34) | Stand HP, Crouch HP | `shl34_03_part_move`, `src/shl34_03.c` | frame counter (`& 1`) | on which frames an arm part sets its hit (every other frame) |
| Ruby Heart (13) | Sublimation | `ef_sublimation_rise`, `src/shl13_00.c` | frame counter (`% 14`, `& 1`) | on which frames the rise sets its attack again, and its width |
| Strider (05) | Legion | `shl05_02_init1`, `shl05_02_init2`, `src/shl05_02.c` | random number | how fast each of the 16 soldiers falls |
| Gambit (28) | Cajun Explosion | `shl28_01_2_init`, `src/shl28_01.c` | random number | which of two animations a blast shows |
| Psylocke (08) | Psy-Blast, all four | `shl08_00_init`, `shl08_00_fall`, `shl08_00_fly`, `src/shl08_00.c` | random number | when the shot drops each spark: the first after 1 to 8 frames, the next every 1 to 4 |
| Psylocke (08) | Psy-Blast, all four | the spark, `pls08_01_init`, `src/pls08_01.c` | random number | how each spark looks |
| Cable (17) | Electrap | the trap's sparks, `shl17_01_spark_init`, `src/shl17_01.c` | random number | each spark's angle and which of two animations it shows |
| Captain Commando (38) | Captain Corridor (LP), (HP) and as an assist | `shl38_00_mark_main`, `src/shl38_00.c` | random number (the fighter's own `Rnd()`, in `pl38_char_rnd_set_3`, `src/s_pl38.c`) | which stand pose he takes after the move; the mark frees itself when his pose changes |
| Shuma-Gorath (2d) | Hyper Mystic Smash | `shl2d_01_init`, `src/shl2d_01.c` | random number (`Rnd() & 3`) | which of four kinds each of the ten eyes is; the preview shows all ten as kind 1, and the other kinds light up on other frames |
| Storm (2a) | Double Typhoon (63214+K, the gamma assist) | `shl2a_01_init`, `src/shl2a_01.c` | random number (`(Rnd() & 3) + 1`), written to her own animation counter | how long she holds the pose, 1 to 4 frames; the preview shows 2, a move of 86 frames, the length the game measured |
| Gambit (28) | Royal Flush | `shl28_00_t9_stay`, `src/shl28_00.c` | where he stands on the stage, through the camera the cards are checked against | when the shower of cards cuts his last hold from 127 frames to 8; the preview shows the move from his round-start place, 215 frames, the length the game measured |

A shot that reads the counter only to pick its look (a blink, a palette, one of two sprites with the same boxes) follows the same counter and is not listed.

### The opponent's body

A shot can also read who the opponent is. Each eye of Shuma-Gorath's Hyper Mystic Smash checks whether it is inside the body of a fighter of the opponent's team (`shl2d_01_body_ck`, `src/shl2d_01.c`, on `size_top` and `size_bottom`), and lights up when it is. The preview's opponent is Ryu (user ruling, 2026-12-03): the point of the team has Ryu's sizes (`pl_size_tbl`, `src/chrdef.c`) and its two partners are off the screen. Against a taller or shorter opponent an eye lights up on another frame. The code is `still_rival` and `rrv_pl_work_elem` in `tools/c/lib/routine_run_value.c`.

An air throw is shown for one pair of jumps too. Cyclops's Air Beam Throw (06) fires a beam whose screen check (`shl06_01_in_view`, `src/shl06_01.c`) reads the camera, and the camera's height at the catch follows from when in the two jumps he catches the opponent (`scr_y_normal`, `src/scr.c`). The preview shows the pair of jumps its throw scenario plays (`rr_ground_throw_start`, `tools/c/lib/routine_run_throw.c`).

### Reads past the game's own data

A shot's code may also set its fighter's own animation, and the preview runs it as the game does, after the fighter's code of the same frame (`all_work_move`, `src/all_move.c`; user ruling, 2026-12-04): Storm's Double Typhoon, Gambit's Royal Flush, Shuma-Gorath's Chaos Dimension (`pls2d_00_t5_move`, `src/pls2d_00.c`) and Captain Commando's Captain Sword (`shl38_02_head_start`, `src/shl38_02.c`). Such a write after the move's end call is not followed.

In one shot the game's code steps past the end of one of its own animations. What it gets is whatever the character's data file has after it, so the result belongs to the file's layout, not to the move. The preview reads the disc's file each time and shows the next rows only where another animation starts right there; otherwise the frame stays unknown (user ruling, 2026-12-04).

Four more shots read past the end of a table in the game's code: Iceman's Ice Avalanche (`src/shl09_02.c`), Hayato's Rasetsu Zan (`src/shl12_00.c`), Ruby Heart's Flammeile (`src/shl13_00.c`) and Captain Commando's Captain Sword (`src/shl38_02.c`). What they got depended on the build's layout. Since `v0.6.70.43.1` the source holds those values itself, the ones the PC port's build read, so the moves are as before and neither the game nor the preview depends on the layout.

| Character | Move | Routine | Reads past | The preview reads |
|---|---|---|---|---|
| Cable (17) | Viper Beam (LP, HP, the alpha assist) | `pls17_00_move2`, `src/pls17_00.c` | animation 27:17 of the muzzle flash: frames 3 to 7 are asked of an animation of 3 rows (`pl17_grp27_17`, `data/char_17.c`) | the next rows of `PL17_DAT.BIN`, which the game holds whole: the rows of 27:18 and 27:19, which follow 27:17 in the file |

## Not shown yet

Nothing at the moment: every shot that was listed here is now shown in its round-start version, in the tables above.

## Not modelled

What the game does and the preview leaves out. No shot track is lost to any of these; each changes only where or how long something is drawn.

| Situation | In the game | The preview shows | Why it is left |
|---|---|---|---|
| Two bodies pushing each other | `pl_push` moves a fighter whose body overlaps the opponent's (`pl_push`, `src/pl_sub.c`, run after both wall checks by `pl_push_ck`, `src/pl_sub.c`) | a move that travels through the opponent's place goes on through it: Rogue's Dive Punch (HK), Sabretooth's Berserker Claw X | the preview holds no contact between the fighter and the still opponent, the same as for hits |
| The screen's edge while a wall timer is set | the timers count down each frame (`pl_move_fight`, `src/pl_main.c`); while `wall_ng_timer` is above 0 the fighter is not held at 285, and while `wall_wide_timer` is above 0 it is held at 293.33334 (`pl_wall_wide_ck`, `src/pl_sub.c`) | the fighter is not held at the edge on such a frame: Hulk's Gamma Charge, whose crush timer may set `wall_ng_timer` (`src/s_pl0d.c`), and the attacking assists of Sakura (22), Storm (2a) and Sabretooth (2b), whose arrival sets it (`act_change_out_init`, `act_change_out_fall`, `act_change_out_recover`, `src/pl_main.c`) | the other moves that set a timer (Yoga Teleport, Strider's Warp, the holds and throws) fire no shot, so no previewed move reaches this code and it could not be checked on real data |
| The fighter's own motion after the move's end | the fighter recovers, falls, lands or hovers while its shots are still out | the fighter drawn at the last place of its move while the shots play out (`tools/c/editor/app_shots.c`); the values the shots read from it are followed (`tools/c/lib/routine_run_tail.c`) | the editor draws the fighter only from the move's own frames; drawing the rest would be a new display, offered to the user on 2026-12-04 and not asked for |
| The end of a flight | Iron Man falls when Flight's timer runs out (`fly_end`, `src/s_pl2e.c`); every other flier's flight ends the same way in its own file | Iron Man's Flight up to the frame its flames go, which is the frame the flight ends; another flier's flight up to the move's end call | the preview goes on after a move only while one of its shots is out, and no other flier's flight fires one |
| A shot that sets the fighter's animation after the move's end call | the write runs like any other (`all_work_move`, `src/all_move.c`) | not followed: the shot's track would end lost there | no move does this, so there is nothing to check it against |

## Adding a move

1. Add a row to the table that fits: the character with its id, the move or shot with the routine and line that reads the value, the value, what changes it, and what the preview shows.
2. If the preview should show the round-start version, add the value to `rr_round_table` in `tools/c/lib/routine_run_round.c` with the game source that sets it at round start.
