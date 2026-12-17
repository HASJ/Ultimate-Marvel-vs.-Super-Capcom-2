# Mismatch triage: Felicia (20)

## adv-normal (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `20:norm_5hp` | Felicia: Stand HP | blk -7 |  | The harness starts P1 72 dots from P2 at the wall. On block the first two hits push P1 back 31 and 24 dots (back_step_2), so the third hit (tick 19, box 41) starts at 127 dots against a reach of 118 and misses; the measured block is the second hit's (-7). On hit P2 spends the first steps after dm_ko_shake, the third hit lands at 96 dots, and the hit column is the third hit's (+7). (situational, `src/dc/training_api.c:16,112,118-121; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the placement); src/pl_dmg.c:177-178,841-848,1022-1040,1325-1331,2516-2527; src/pl_main.c:238-244,885-892; src/pl_dm.c:259-269; src/pl_sub.c:1108-1119; src/chrdef.c:16; src/s_pl20.c:619-631`) |

## adv-special (5)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `20:sp_delta:LK` | Felicia: Delta Kick (LK) | blk +11 |  | When Felicia's delta kick touches the opponent in the air, delta_fall reads hit_flag, re-arms the attack with atck_no 53, 55, 89 or 91 and plays animation 4 or 5. A guard therefore starts a second attack whose busy ticks the block column does not time. The column counts only the first attack and its guarded pass, so it is too short. (residual, `src/s_pl20.c:1199-1210`) |
| `20:sp_delta:HK` | Felicia: Delta Kick (HK) | blk +10 |  | When Felicia's delta kick touches the opponent in the air, delta_fall reads hit_flag, re-arms the attack with atck_no 53, 55, 89 or 91 and plays animation 4 or 5. A guard therefore starts a second attack whose busy ticks the block column does not time. The column counts only the first attack and its guarded pass, so it is too short. (residual, `src/s_pl20.c:1199-1210`) |
| `20:sp_sand:LK` | Felicia: Sand Splash (LK) | blk +16 |  | sand_move sets the sand, shl20_00 type 1, with LIST_TOP on the cg_type frame of 21:16 at tick 10, and its init runs in the same tick after the fighters: it stands 64 dots in front of Felicia on the ground with row 66 (hit stop 10, Launch) and starts its animation 23:3, whose first boxed frame comes 6 ticks later. shl20_00_sand_move calls hit_work_set after pl_char_move, so the sand lands on tick 16; it has no HIT_OWNER, so Felicia's 30 remaining ticks of the 45 lose the 10 ticks of hit stop and the block advantage is 18 - 20 = -2, with Launch on hit. The model reads Felicia's own box on tick 10 (row 92, hit stop 0) and gives -18 and -11. (residual, `src/s_pl20.c:1555-1569; src/s_pl20.c:1573-1582; src/shl20_00.c:24-35; src/shl20_00.c:243-265; src/shl20_00.c:268-279; src/all_move.c:15-26; src/pl_dmg.c:178-180`) |
| `20:sp_sand:HK` | Felicia: Sand Splash (HK) | blk +16 |  | The same as the LK row on 21:17: the sand shl20_00 type 1 is set on the cg_type frame at tick 10, takes row 67 (hit stop 10, Launch) from atck_level + 66, and lands on tick 16, when its animation 23:3 reaches its first boxed frame and shl20_00_sand_move calls hit_work_set. With no HIT_OWNER, Felicia's 30 remaining ticks lose the 10 ticks of hit stop, so the block advantage is -2 with Launch on hit, where the model reads Felicia's own box on tick 10 (row 93, hit stop 0) and gives -18 and -11. (residual, `src/s_pl20.c:1558,1569; src/s_pl20.c:1579-1582; src/shl20_00.c:257-264; src/shl20_00.c:268-279; src/pl_dmg.c:178-180`) |
| `20:sp_ssand:*` | Felicia: Super Sand Splash | blk +74 | timers |  |

## proj-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `20:sp_help:*` | Felicia: Please Help Me | rec +90, blk +38 | timers | Felicia's Please Help Me sets four kittens (shl20_01) and then help_check branches on catch_flag: 1 goes to the hold and mash states, 2 or more goes to help_miss, which stands her up once catch_flag is negative (s_pl20.c:2095-2131). A kitten's hit sets catch_flag 1 when pl_sp_catch_ck takes the opponent and 2 when it does not (shl20_01.c:331-345). So the busy time depends on the pass: 174 ticks in the hit pass and 74 in the block pass (trace-20.txt lines 699 and 898). The measured rec 172 is the hit pass's, and the measured -17 is the block pass's, where the defender leaves block stun on line 879 and Felicia is free on line 896; the model has one busy time for every pass (rec 82), so it cannot give both. (residual, `src/s_pl20.c:2060-2131; src/shl20_01.c:331-345; handoff/trace-20.txt line 699; handoff/trace-20.txt line 879; handoff/trace-20.txt line 896; handoff/trace-20.txt line 898`) |

## open-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `20:sp_rolling:LP` | Felicia: Rolling Buckler (LP) | act +13 | timers | The measurement is the whiff pass from the wide gap (note far_whiff), where no contact cuts the move; before, it was read from the contact pass. The move keeps its attack box for 29 ticks. The model counts the box rows of its animation (16) and reads no exit for the move. Closes with entry 4.3b where a speed or a landing ends the move. (residual, `ports/port/training/training_measure.c (tm_measure_job_passes, the far whiff pass)`) |
