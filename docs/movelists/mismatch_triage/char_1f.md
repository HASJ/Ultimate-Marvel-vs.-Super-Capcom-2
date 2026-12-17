# Mismatch triage: B.B. Hood (1f)

## adv-proj (3)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `1f:sp_missile:HP` | B.B. Hood: Smile & Missile (HP) | blk +25 | timers |  |
| `1f:sp_happy:HK` | B.B. Hood: Smile & Missile (HK) | blk +19 | timers |  |
| `1f:sp_hunting:*` | B.B. Hood: Cool Hunting | blk +101 | timers |  |

## adv-normal (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `1f:norm_5hp` | B.B. Hood: Stand HP | blk -12 |  | The harness starts P1 72 dots from P2 at the wall. On block each 0x02 hit pushes P1 back (back_step_0) and the hit at tick 35 lands at 126 dots against a reach of 129; the re-armed hits at ticks 41 and 47 start at 150 and 156 dots and miss, so the measured block is the tick 35 hit's (-28). On hit, dm_ko_shake moves P2 off the wall and P2 spends the first step itself, so all eight hits connect (-15). (situational, `src/dc/training_api.c:16,112,118-121; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the placement); src/pl_dmg.c:177-178,841-848,1022-1040,1325-1331,2516-2527; src/pl_main.c:238-244,885-892; src/pl_dm.c:259-269; src/pl_sub.c:1108-1119; src/chrdef.c:14; src/s_pl1f.c:683-695`) |
| `1f:norm_2hp` | B.B. Hood: Crouch HP | blk -12 |  | The harness starts P1 72 dots from P2 at the wall. On block each 0x08 hit pushes P1 back (back_step_0) and the hit at tick 35 lands at 126 dots against a reach of 132; the re-armed hits at ticks 41 and 47 start at 150 and 156 dots and miss, so the measured block is the tick 35 hit's (-30). On hit, dm_ko_shake moves P2 off the wall and P2 spends the first step itself, so all eight hits connect (-17). (situational, `src/dc/training_api.c:16,112,118-121; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the placement); src/pl_dmg.c:177-178,841-848,1022-1040,1325-1331,2516-2527; src/pl_main.c:238-244,885-892; src/pl_dm.c:259-269; src/pl_sub.c:1108-1119; src/chrdef.c:14; src/s_pl1f.c:733-742`) |

## proj-special (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `1f:sp_cheer:LP` | B.B. Hood: Cheer & Fire (LP) | st -1, rec +24 | st-1, timers |  |
| `1f:sp_cheer:HP` | B.B. Hood: Cheer & Fire (HP) | st -1, rec +29 | st-1, timers |  |
