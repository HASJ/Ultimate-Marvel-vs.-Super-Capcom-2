# Mismatch triage: Omega Red (30)

## adv-normal (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `30:norm_2hp` | Omega Red: Crouch HP | hit -12, blk -12 |  | The harness starts P1 72 dots from P2 at the wall. Each hit pushes P1 back (back_step_2): the fourth re-armed hit (tick 44, box 67) starts at 228 dots on hit and 264 on block, against a reach of 218 and 223, and misses. The measured advantage is the third hit's (+4/-3), 12 frames before the last hit the routine re-arms. (situational, `src/dc/training_api.c:16,112,118-121; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the placement); src/pl_dmg.c:177-178,841-848,1022-1040,1325-1331,2516-2527; src/pl_main.c:238-244,885-892; src/pl_dm.c:259-269; src/pl_sub.c:1108-1119; src/chrdef.c:16; src/s_pl30.c:607-618`) |

## proj-special (4)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `30:sp_coil:LP` | Omega Red: Carbonadium Coil (LP) | st +22 | timers | The row has no fighter state: coil_init plays coil_no_tbl[atck_level], a file-level table the catalog does not read, and the drain effect pls30_00 that the coil spawns sets no atck_flag, so the model's startup is that effect's first box. (residual, `src/s_pl30.c:1190,1199,1219-1226; src/pls30_00.c`) |
| `30:sp_coil:HP` | Omega Red: Carbonadium Coil (HP) | st +22 | timers | As 30:sp_coil:LP. (residual, `src/s_pl30.c:1190,1199,1219-1226; src/pls30_00.c`) |
| `30:sp_jcoil:LK` | Omega Red: Kuuchuu Carbonadium Coil (LK) | st +15 | air, timers | As 30:sp_coil:LP, for the air coil. (residual, `src/s_pl30.c:1431; src/pls30_00.c`) |
| `30:sp_jcoil:HK` | Omega Red: Kuuchuu Carbonadium Coil (HK) | st +15 | air, timers | As 30:sp_coil:LP, for the air coil. (residual, `src/s_pl30.c:1431; src/pls30_00.c`) |
