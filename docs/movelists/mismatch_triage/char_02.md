# Mismatch triage: Guile (02)

## adv-proj (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `02:sp_hurricane:*` | Guile: Sonic Hurricane | blk -2 | timers |  |

## adv-special (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `02:sp_smr:LK` | Guile: Somersault Kick (LK) | blk +8 |  |  |
| `02:sp_smr:HK` | Guile: Somersault Kick (HK) | blk -3 |  |  |

## proj-spawn (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `02:sp_sonic:LP` | Guile: Sonic Boom (LP) | st +6, rec -6 |  | sonic_move tests cg_type and then cg_prm before pl_char_move. The cg_type frame of 21:0 (tick 6) only sets shl02_03, the flash, whose animation 23:6 has no attack box; the attacking shot shl02_00 leaves on the frame whose cg_prm is 1 (tick 12), which loads at call 11 because sonic_init steps and is seen by the test at call 12, where shl02_00_init sets atck_flag, a boxed 23:0 and calls hit_work_set. The model takes the spawn from the cg_type frame and gives a startup of 6 against the measured 12; the total is 34 on both sides, so the recovery is 28 against 22. (residual, `src/s_pl02.c:1196-1223; src/shl02_03.c:50,58; src/shl02_00.c:55,67-71,75-90`) |
| `02:sp_sonic:HP` | Guile: Sonic Boom (HP) | st +6, rec -6, hit +27, blk +28 |  | The startup and recovery differ as in the LP row: the attacking shot shl02_00 leaves on the cg_prm frame at call 12, not on the cg_type flash at tick 6 the model takes (12 against 6, recovery 22 against 28). The advantages depend on the distance: the job holds back for 50 ticks before the input (charge_back:50), so Guile walks back from the 120 gap at 768/256 dots a tick, and the HP shot flies DOT_X(5.0) a tick. The measured +27 and +21 put its contact at tick 33 on the hit pass and tick 34 on the block pass, about 22 ticks after it leaves, where the model puts the hit on the spawn tick. (situational, `src/s_pl02.c:1211-1222; src/shl02_00.c:63-65,88-89; src/chrmove.c:8; src/pl_sub.c:836-846; tools/movelist_measure_jobs.txt:116; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the charge_back: token); src/dc/training_api.c:16`) |

## open-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `02:sp_crossfire:*` | Guile: Crossfire Assault (air) | act -20 | air, timers | crossfire_init sets 22:6 on call 1 and crossfire_wait reaches its type 1 row on call 19 (5 + 4 + 9 = 18 frames before), which starts the freeze; after it crossfire_dash steps the last 2 ticks of that row and the 3 of row 4, so the box row 5 loads on the 6th call after the freeze and the startup is 18 + 5 + 1 = 24, as measured. crossfire_init set timer0 = 16, and on a whiff the dash sets 1:9 on its 16th call, so the box shows on dash calls 6 to 15, 10 frames, as measured. crossfire_catch with sub_type 1 then lets Guile fall from the height of the press (spd.y -DOT_Y(1), acc.y -DOT_Y(0.375)) until pos.y is below the floor and sets the 4-tick landing 1:3, so the recovery of 24 is that fall plus 4 and depends on the height (air_low). The routine run stops at crossfire_init's read of em->pl_type (line 1839), so the model has no recovery and does not know the dash's timer. (residual, `src/s_pl02.c:1812-1817; src/s_pl02.c:1821-1866; src/s_pl02.c:1868-1921; src/s_pl02.c:1924-1955; src/s_pl02.c:1980-1983; data/char_02.c:2252-2261; data/char_02.c:420-426; tools/movelist_measured.txt:120`) |

## startup (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `02:sp_jsmr:LK` | Guile: Somersault Kick (air) (LK) | st -1 | st-1, air, timers | Guile's air Somersault Kick steps its animation twice in the call where 21:6's cg_type turns 0: jsmr_start calls jsmr_jump, whose rising branch ends with pl_char_move, and then steps again itself. Every later row of 21:6 comes one call sooner, so the box on row 4 (after ctr 2, 2, 2 and 4) is on at call 9. The model steps once per call and gives 10; the routine run, which would follow both steps, stops at jsmr_jump's test of pos.y against ground_y (line 1384), the jump's height, which it does not hold. (residual, `src/s_pl02.c:1354-1374; src/s_pl02.c:1377-1402`) |

## recovery (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `02:cmd_4_lk` | Guile: Back Light Kick | rec +17, hit -17, blk -17 |  | Guile's 4LK hops on the row with a cg_type signal (DOT_X(4.0), DOT_Y(3.0), acc.y -DOT_Y(0.375)), lands when pos.y goes below the floor at tick 24 and plays 8:9, 9 ticks, to a total of 32. The model lists the normal without its routines, so no routine run happens and the row keeps the animation's recovery of 3. The game's 32 ticks against the last box at 12 give the measured recovery of 20, 17 frames more, and the hit and block advantages fall by the same 17. (residual, `src/s_pl02.c:637-648; src/s_pl02.c:792-835; tools/gen_movelists.py:698-700`) |

## mixed (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `02:sp_jsmr:HK` | Guile: Somersault Kick (air) (HK) | st -1, rec +2 | st-1, air, timers | When frame 1 of 21:7 clears cg_type, jsmr_start calls jsmr_jump, which steps the animation, and then steps it again itself, so the box frame 4 comes on tick 7, not 8. The last row of 21:7 is pl02_special_07_loop, whose CG_NEXT is itself: on tick 31 its END runs out while spd.y is still above 0 (4.77e-6 in float32 after 26 updates of DOT_Y(13) less DOT_Y(0.5)), the rising branch ignores the return and the row plays again, and pl_jump_ret comes on tick 33 in the falling branch. The recovery is ticks 14 to 32 = 19; the model plays the rows of 21:7 once and gives 17. The routine run stops at jsmr_jump on the ground test, which needs the height the air job starts from. (residual, `src/s_pl02.c:1349-1350; src/s_pl02.c:1358-1373; src/s_pl02.c:1384; src/s_pl02.c:1397-1407; src/s_pl02.c:64-66; data/char_02.c:2101-2118`) |
