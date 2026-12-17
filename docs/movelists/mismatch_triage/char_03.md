# Mismatch triage: Morrigan (03)

## adv-proj (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `03:sp_shower:*` | Morrigan: Finishing Shower | blk +78 | timers |  |
| `03:sp_dsoul:LP` | Morrigan: Diagonal Soul Fist (LP) | hit +2 |  |  |

## adv-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `03:sp_blade:HP` | Morrigan: Shadow Blade (HP) | blk +2 |  | Morrigan's HP Shadow Blade (21:6) shows its first box on tick 4 with row 49; the next frame, on tick 6, carries cg_flag1 1, and blade_move re-arms the hit with row 50 (HIT_RESET), which lands again on the guarding defender. From that frame on she rises at DOT_Y(13) and moves forward at DOT_X(11) a tick, so the re-arms on ticks 10, 14 and 18 do not reach the defender at the measured distance, and the last hit on tick 6 leaves 72 of the 77 ticks: 18 - 72 = -54. The model counts only the first box on tick 4 and gives -56, because the run moves by its speed between the hits and the re-arm reader gives None. (situational, `src/s_pl03.c:2205-2208; src/s_pl03.c:2211-2233; src/s_pl03.c:2238-2268; tools/move_editor/rearm.py:688-693`) |

## proj-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `03:sp_silhouette:*` | Morrigan: Silhouette Blade | rec -2, blk +10 | timers |  |

## open-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `03:cmd_j_2hk` | Morrigan: Jump Down HK (stop) | act -6 | air | Morrigan's j.2HK sets spd.y on the first cg_type row of 12:5, and jump_hk_dive keeps her in 12:5 until ground_y > pos.y, then sets the landing 1:3. The END mark of 12:5 goes on into three rows of box 67 that loop (pl_char_move), so the box stays on until the landing. The model has no routine for a command normal and counts the box rows of 12:5 once (13 ticks) against the measured 7: from the job's press 12 ticks into the jump (air:12) she lands before the animation ends. The time to the floor depends on that height, so no single number is right. (situational, `src/s_pl03.c:1000-1041; src/pl_char.c:101-106; tools/gen_movelists.py:696-700; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/movelist_measure_jobs.txt:145`) |
