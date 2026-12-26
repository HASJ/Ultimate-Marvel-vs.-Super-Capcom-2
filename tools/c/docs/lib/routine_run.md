# routine_run

Paths in this page are relative to `tools/c`.

- `routine_run`: the C port of `move_editor/routine_run.py`, the integer core (the float and effects stages install their hooks through `routine_run_hooks.c`).
  `routine_run.h` is the contract the machine, the float stage and the effects stage build on:
  the statuses (`RrStatus` and `routine_run_err` for the six exception classes), the values (`CalcVal` kinds), the works (`RrWork`, `Local`, `Scratch`, `OpaquePtr`, `VsSys`, `ScrWork`, `Fn`, `Tbl`), the ops tables (`RrWorkOps`, `RrScratchOps`, `RrFxOps`), the `RrMachine` type name, `RrRoutineRun`, `RrHooks`,
  `RrExpr`, `RrRunOpts` and `RrTimingPatch`.
  `struct RrMachine` itself is in `routine_run_machine.h`: include it only where a member is read.
  `routine_run_value.c` holds the values, `truth` and the work get and set; `routine_run_fields.c` the source and shot analyses and `reach_of`; `routine_run_expr.c` the expression parser;
  `routine_run_machine.c` the `Machine` (animation stepping, field reads and writes, the evaluator, calls, statements, the joins of an unknown `if`, snapshots and the main routine's paths; when the main fails in a preview the run does not run it again and what it writes is unknown,
  except a member it writes only with one integer constant that the fighter holds as that constant, which stays known while the fighter holds it);
  `routine_run_engine.c` `_split_semicolons`, `custom_sp_types` and the core engine calls; `routine_run_run.c` `routine_run_run`, `entry_covering`, `entry_for`, `timing_from_run` and `busy_from_run`;
  `routine_run_round.c` the fighter's own state at round start, which a preview with the round-start fight camera reads,
  and the corner run (`preview_corner_whiff`, also a fresh entry) too (a table of fighter fields and tlocal members, each with its round-start value and the game source that sets it, used for a character only when its entrance,
  its main and the effects they start do not write the member with another value, or for an entry marked by hand when its comment cites each such write and shows it keeps the value; an entry marked for an assist is for an assist's partner instead of the point, whose tlocal round start also sets;
  the values it gives stay in the tail of the move, since only the player's next input changes them and a preview has none; an assist's `team_no`, `be_flag` and `disp_flag` are unknown there, because it leaves the fight by itself;
  after an air end call the end tick holds `routine_1` and the `act_st` that call sets);
  `routine_run_tail.c` the fighter's own state in the shot tail after a ground end call (`pl_stand_ret`, `pl_stop_stand_ret`) of the fighter's own code:
  the `act_st`, `old_act_st`, `team_type`, `cancel_timer`, `routine_1..3`, `pl_stance`, `fly_flag` and `char_no` that `pl_act_set` and `act_stand` or `act_stand_up` give with nothing pressed against the still opponent, on the end call's frame and, while the fighter stands on the ground,
  on the frames after (N_STAND_UP until its animation in the character's data ends, then N_STAND; a turn toward the still opponent, `pl_turn_ck`'s N_TURN or N_CROUCH_TURN to its end, where the stance at the end call is known; `cancel_timer` counts down), each made unknown,
  with the cause in the lost shot's reason,
  from the frame it depends on what the run does not hold (a turn from a stance the run does not hold, a flight, a hovering stand, a field that a line of the character's main able to run in the tail may write, Rogue's, Captain America's and Captain Commando's own stand poses after the first),
  and after an air end call (`pl_jump_ret`, `pl_jump_ret2`, `pl_sjump_ret`) of the fighter's own code:
  `pl_jump_ret2`'s `N_JUMP_AIR` and `jump_ret_set`'s pose on the end call's frame,
  then the fall of `pl_jump_move` (`pos.y`, `spd.y` and `acc.y` move in the tail, with Storm's EX0 when nothing is held; `pos.x` and `spd.x` follow `pl_jump_move`'s sideways step and `pl_wall_ck` against the camera,
  and `pos.x` goes on after the landing past a turn or a hovering stand) to the frame `pl_land_ck` lands the fighter,
  which `pos.y`, `spd.y`, `acc.y` and `ground_y` at the end call decide, `pl_land_set`'s `N_LAND` and `act_land`'s `N_STAND` when `Char_Jump` 3 ends,
  each unknown from the frame it depends on what the run does not hold (a turn, a flight, a super jump, hit stop, a fall or a `pos.x` the character's main may change outside hit stop, a wall or speed timer not held at 0, a `pl_push` against the still opponent);
  after the fighter's own `pl_land_set` (a move that ends by landing): `N_LAND` and `act_land`'s `N_STAND` when the landing pose ends; and for an assist after its ground end call:
  `team_end_ck`'s `N_CHANGE`, `act_change_assist_end`'s 40 frames and `act_change_out`'s hop to the frame it leaves the screen, where `be_flag` and `disp_flag` go to 0 (that frame only where the camera, the assist's place, the wall and the push are held; the hop's place is not given);
  `routine_run_hooks.c` `CORE_INERT`, `install_core` and the hook table.
  A caller sets `calc_root_set` first.
  Equal to the Python on the model dump for 59 characters, on `parse_expr` for 131,700 expression texts and on the replay of the generator's real calls with the core hooks (59 characters, 1,901 distinct calls).
  In the tail a ground move whose own code never writes `pl_stance` stands, since the preview's fighter stands when the move begins (`start_stance`: round start's `act_stand`; one version of the game's, as a command can be finished from a crouch),
  and Captain Commando's stand pose after the end call is `pl38_char_rnd_set_3`'s with the preview's fixed `Rnd()`;
  a line of the character's main after `if( !lw->M ) return ;` never runs in the tail when a round-start entry gives M 0 and the fighter holds 0 (Jill's `pl11_main`).
  `routine_run_round.c` gives `jump_dir` its round-start -1 (`act_stand`, which a neutral jump writes too) and Jill's `charge_flag` 0 (only her Stars command sets it).
  When the character's main fails in a preview,
  a member it writes only as `if( lw->a && !lw->b ) lw->name = K ;` in its own body (a conjunction of tests of the fighter's fields or tlocal that the main writes nowhere else) stays known on each frame where one of those tests is false (`routine_run_main_const_guards`, `rr_main_guard_false`):
  Iceman's `arm_flag` after Ice Fist.
  Round start also holds Iceman's `arm_flag` and an assist's Roll's `shot_cnt` at 0 (`routine_run_round.c`), and an assist's Amingo holds `team_no` 1, the first partner's slot (one version; his shots only compare it with their copy).
  An air throw keeps the fight camera where its paired jumps leave it: the x while both took off within 200 of eye 0, the y as the replay of `scr_y_normal`'s easing over both jumps (`rr_ground_throw_start`, src/scr.c:461-467,842-890);
  Cyclops's air throw holds its opponent through the Beam Throw's `hold_hit` and grip table, which `move_preview_throw.c` now loads for it too (src/s_pl06.c:2239,2779-2799, src/pl_dm.c:39-56).
  A part of Captain America's shield (`shl0b_01_move`) whose shield's `disp_flag` the run does not hold lives by its end check alone, with its display fields unknown, since no other way through it frees it or writes outside it (src/shl0b_01.c:110-230).
  A shot's code that walks the global `pl_work` to the opponent's team (`shl2d_01_body_ck`, src/shl2d_01.c:192-215) reads the still opponent as the point (`be_flag` 1) and two partners with `be_flag` 0 and nothing else known (src/pl_sub.c:121-156,171);
  the fighter's own team, an index outside the six and a scenario with another opponent work end the track lost (`rrv_pl_work_elem`).
  Where a shot reads the still opponent's body, it is Ryu's (`size_top` and `size_bottom` of `pl_size_tbl[0]`, src/chrdef.c:49), the user's ruling of 2026-12-03: one version of the game's, since another opponent has another size.
  The run reads Captain America's frame table (`ef_pos_tbl`, block 4 of his PL0B_DAT.BIN) and runs `shl0b_00_frame_set`, `shl0b_01_rot_move` and `shl0b_01_norm_move` from it, so the shield he holds is placed and drawn as the game does (src/shl0b_00.c:1052-1090, src/shl0b_01.c:158-230),
  with his `rot[2]`, `rot_ofs_x` and `rot_ofs_y` at their round-start 0;
  the fallback above stays for the runs where his place is not held.
  The shot tail counts a write the character's main makes to the fall's floats only on a line that may run with nothing pressed (`main_writes_float`, `main_scan`):
  Magneto's `fly_end` writes `spd.x`, `spd.y` and `acc.y` only under `fly_flag` (src/s_pl2c.c:296-298), which stays 0, so the camera follows his fall after Magnetic Blast.
  In a shot's code the fighter's `gauge` and `gauge_level` pointers read as set, as `pl_init` sets them for every fighter (src/pl_sub.c:313-314), and the amounts behind them stay unknown (`vs_gauge`); the port's test switches (`host_env_on`) read unset (Morrigan's Soul Drain, src/shl03_00.c:38-45).
  A preview row whose recipe has `command_sets` (gen_build's `command_versions`) runs with that tlocal field at the value its command's `_ck` routine sets for a player (`preview_local_name`):
  Special Weapon Change's item_sel 0, 1 or 2 (src/s_pl1c.c:597,614,631), which picks the item its shot pls1c_05 shows.
  The still opponent's `pl_type` is Ryu's 0x00, as `pl_work_init` sets it from `load_type` (src/pl_sub.c:365, include/fighter.h:5), under the same ruling: the Special Weapon Change item's opponent half then runs only for a Mega Man or a Roll (src/pls1c_05.c:389).
  After a ground end call in a flight, `pl_stand_ret` starts `N_FLY` (src/pl_act.c:54-57):
  the tail gives its first frame (`act_fly`'s `act_st`, routines 0, `STANCE_AIR` and the pose `Char_Fly` 1, src/pl_act.c:1477-1488),
  and for Iron Man the hover with nothing pressed to the end of his flight's `fly_timer` as the run holds it (`pl2e_main` and `fly_end`, src/s_pl2e.c:284-291,1858-1867; `pl_fly`, src/pl_fly.c:53-73):
  `fly_flag` 1 then 0, his place kept, `pl_dir` and `disp_dir` from `pl_dir_set`, and the animation frame's fields (`cg_type` and the rest) stepped over the pose's rows by `pl_char_move` (`flight_end`, `pose_step`).
  The fall after the flight's end is not modelled, and another flier's flight is given on its first frame only.
  The round-start table holds the point's `wall_ng_timer` and `wall_wide_timer` at 0 (pl_work_init's memset; only tags, hits, bounces and the characters' own files set them), which a flier's `pl_wall_ck` reads.
  Where the original game's code read past the end of a table, the game's source now holds the values the PC port's build read there, so a preview reads the source as written:
  Iceman's trail piece 16 reads the two entries `shl09_02_trail_ofs` gained, the first two of `shl09_02_shard_ofs` (src/shl09_02.c:32,67-71,180), and Ruby Heart's Flammeile flame calls `ef_mille_jmp`'s functions from the entries `ef_flammeile_jmp` gained (src/shl13_00.c:2544-2553).
  A write of a work's whole `char_no.w` or `char_no.s` also sets its bytes `char_no.b.no` and `char_no.b.grp` (the union of include/pl_work.h:18-22), which Shuma-Gorath's after-images then give to `pl_char_set2` (src/shl2d_02.c:152-153);
  the round-start table holds his `type` at 0 (read when a Mystic Smash lands, src/shl2d_02.c:106).
  A frame that `pl_char_set2` or `ef_char_set2` asks past an animation's last row is the next rows of the character's PLxx_DAT.BIN, which the game holds whole (src/dc/am_load.c:896, src/tex_load.c:134),
  when the disc's file has another animation starting right there with the same rows (`rr_row_after_end_in_file`; Cable's Viper Beam muzzle, src/pls17_00.c:181, shows 27:18 and 27:19 after 27:17);
  otherwise the frame stays unknown.
  A shot's code that sets its own fighter's animation (a write of `cg_ctr`, `pl_char_set`, `pl_char_set2`, `pl_char_move` on the fighter) runs as the game runs it, after the fighter's own code in the same frame (`all_move.c:18-25`; `rr_shot_anim_of_fighter`):
  Storm's Double Typhoon (src/shl2a_01.c:114), Royal Flush (src/shl28_00.c:927), Chaos Dimension (src/pls2d_00.c:389) and Captain Sword (src/shl38_02.c:258); after the move's end call it stays unknown, since the tail models the fighter's pose from its own code.
  Such a call is not added to `steppers`, which lists the fighter's own routines.
  The tail's hovering stand entered at `pos.y == ground_y` is a plain stand (`act_stand` sets `float_y` to `pos.y`, the bob stays under 16 dots, so `pl_fall_ck` does not fall: src/pl_act.c:1319-1323,966-971, src/pl_main.c:323-327,361-370), so Storm's shots are followed after her Double Typhoon.
- `routine_run_effects`: the effects stage of `move_editor/routine_run_effects.py` (shots and effects a routine spawns, their works, boxes and hits) in `lib/routine_run_effects.c` and `lib/routine_run_effects_walk.c`, installed by `routine_run_hooks_init` at `RR_STAGE_FULL`.
  In a preview, a pointer made from a row of a table declared `[A][B]` walks on into the next rows, for a file's tables and a routine's own (`rrx_flat_rows_add`, `rrx_flat_local_tables`), and the still opponent's `hit_stop` as a shot reads it is 0 except for the frames 45 to 55 after a flash,
  when the flash's end gives it 10 and the opponent counts it down (`rrx_still_rival_hit_stop`).
  A shot's read of `Work_chain_top[n]` gives the first work of the run's own list, and is unknown once a work was lost (`routine_run_ev`); `shot_clash_absorb` answers 0, as a preview has no shot of the opponent's.
  A preview shows a move alone, so what an earlier move would leave in the fighter's local state is clear for Morrigan and Shuma-Gorath (`rr_machine_new`), whose mains read it on every frame.
  A chained float write (`a->rot_ofs_x = a->rot_ofs_y = 0.0f`) is read in a preview only (`rr_assign`).
  Equal to the Python on its source analyses for 59 characters and on the replay of the generator's real calls with the core and effects hooks (1,917 distinct calls).
  A new `shl05_02` work's `pos.y` is the 0 `Pull_work` leaves, to which Legion's types 1 and 2 add their height (src/hit_work.c:93, src/shl05_02.c:156,184).
  In the corner scenario the tail after the end call holds the camera at the stage end with the still opponent on its wall, as the scenario places them (`rrx_shot_tail`; src/scr.c:842-866,1427-1436, src/pl_sub.c:1109-1119), for a point fighter and for an assist,
  whose point partner stands still inside that screen.
  Captain America's shield and its two parts are followed in the tail until the shield is his again (`shl0b_00_back` with type 0, his `shield_st` 0, src/shl0b_00.c:1205-1213):
  their tracks stop there and stay open, alive when the run stopped, since the game never frees them while he holds it (`shield_held_stop`).
  The Special Weapon Change item asks `pls1c_05_box_ck` whether it is inside the catch box of the fighter's current frame (src/pls1c_05.c:376-425):
  the run answers from the character's frame rows, frame boxes and hit boxes, on the row the move steps during the move and, after the end call, over every row `pl_char_set` and `pl_char_move` reach from the pose the tail gives (src/pl_char.c:97-131),
  lost only when those rows answer differently (`rrx_item_catch_ck`);
  the fighter standing still after the move catches the falling item, which starts the worn picture `pls1c_00` (src/pls1c_05.c:359-369).
  In the shot tail a corner run with a wall target holds the corner camera too while that target is still on the outer wall at the end call (`rrx_shot_tail`):
  `pl_turn_ck` reads its x as `target_w->pos.x` (src/pl_act.c:553-565) and `scr_x_normal` keeps the eye at the stage end (src/scr.c:842-866,1427-1436), so Mystic Smash (LK) and its assist reach `pl_stand_ret`'s N_STAND and their after-images are freed (src/shl2d_02.c:92-96).
- `routine_run_float`:
  the float stage of `move_editor/routine_run_float.py` (the float32 numbers, float members, structs and tables, the float evaluator, the landing and brake calls) in `lib/routine_run_float.c` and `lib/routine_run_float_eval.c`, installed by `routine_run_hooks_init` at `RR_STAGE_FLOAT` and above.
  Equal to the Python on its pure functions for 59 characters (374,056 cases), on `float_tables` of every routine (12,582 tables) and on the replay of the generator's real calls with the core and float hooks (2,173 distinct calls).
  An air special or air hyper is previewed as a neutral normal jump from the round-start place with the move's command on the jump's top frame (the user's ruling "jump's peak"):
  `move_preview.c` asks for it with `preview_jump_direction = RR_PREVIEW_JUMP_PEAK` in place of the plain airborne run and the generic first-airborne-tick jump, and `rrf_preview_jump_to_peak` plays `pl_jump_move` (src/pl_sub.c:889-920) and the fight camera's step once a frame while `spd.y > 0`,
  so the command's frame starts at the greatest `pos.y` with the camera following the rise.
  Rows with their own scenario (the coil, wall actions, corner previews) and jump normals keep theirs.
  A flier's height after `pl_wall_ck` (src/pl_sub.c:1097-1107) is given in the ordinary preview against the still opponent on the floor (`still_rival_wall_y`: raised by half its depth below `ground_y` + DOT_Y( 16 ), lowered by an eighth of its height above DOT_Y( 128 ),
  held under `stage_top` - DOT_Y( 96 )) where `pos.y`,
  `ground_y`, `fly_flag`, `routine_1` and both wall timers at 0 are held;
  else it is unknown as before, and the Beat Plane route keeps its own.
  So Iron Man's Flight holds its take-off height on every frame and its hover and first flame keep it.
  Hayato's Rasetsu Zan part 7 reads the eighth entry `shl12_00_pos` gained, 0.0f (src/shl12_00.c:16-22,277,293), where the PC port's build read a code address under 2.2e-19 as a Float, which left its height that of part 0 as 0.0f does.
  Captain Sword's chain works at dir 0xff (src/shl38_02.c:45,103,350), on the frames before the head's dir changes, take the values the source now gives there in place of reading past their tables of 36 (:363-383): 0.0f and 1.0f, as the PC port's build read,
  and 0.0f for the two denormals it read from `ofs_tbl`, places of hidden works that nothing reads.
  After the fighter's action in the ordinary (anchored) preview, with `wall_ng_timer` and `wall_wide_timer` held at 0, `still_rival_wall_x` gives `pl_wall_ck`'s second half: `pos.x` held between the camera's `eye[0].x` of the frame before - 285 and + 285 and `wall_flag` set (src/pl_sub.c:1108-1119);
  with a wall timer set, its countdown and `pl_wall_wide_ck` (293.33334) are not modelled and the frame is left as before, and `pl_push` against the still opponent is not modelled (the preview holds no contact).
- The rule for the move runner (`routine_run*`: the machine, the float stage, the effects stage and the scenario modules), since the engine is the oracle (item C4):
  when the runner and the engine disagree on a move, the fix is a general model (a rule the whole routine family follows) or the disagreement is recorded as a cause on the mismatch report; a new `char_id == 0x..` branch or a branch on a routine's name inside `routine_run*` is not a fix.
  The count today is the output of `git grep -o -E 'char_id == 0x' -- tools/c/lib | wc -l` run from the repository root:
  517 matches on 2026-12-17 (a figure to compare with, not a limit: what the existing special cases add up to, most of them in `move_preview.c` (89), `routine_run_run.c` (76), `routine_run_float_eval.c` (69), `gen_build_timing.c` (53), `routine_run_machine_new.c` (47) and `routine_run_machine.c` (47);
  `git grep -c -E 'char_id == 0x' -- tools/c/lib` gives the same count per file).
  The engine's own numbers stay the way to see a disagreement: `shot_coverage` and the mismatch reports show where the runner's preview leaves a measured row.
- Where a new call model goes (item C5): the call model of `routine_run_call_named` is the table above it in `routine_run_machine.c` and the entries of `rr_call_runs`; the first entry that answers wins, so the order is behaviour.
  A new model is a function in the group file whose topic it matches (`routine_run_calls_<topic>.c`: camera, heal, effect_anim, combo, shot, shield, cosmetic, quiet, throw, spawn),
  put in the table at a place its names allow (never across a name another branch, a hook or the inert table also matches), with its row in the table's comment.
  `rr_machine_new` and its options are in `routine_run_machine_new.c`.
