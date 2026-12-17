# Mismatch triage: Jill (11)

## adv-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `11:sp_rocket:*` | Jill: Rocket Launcher | blk +183 | timers |  |

## proj-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `11:sp_tyrant:*` | Jill: Tyrant Escape | st +3, rec -192, blk +192 | timers | Jill's Tyrant Escape flashes on the type 1 row 5 of 22:9 (tick 21, not counted); the Tyrant work waits in shl11_03_b_wait for her next type row (row 6, tick 25) and sets 23:24, whose box comes 20 ticks in, tick 45, counted 44 as measured. Jill then stands on row 6 in tyrant_catch_ck until the Tyrant sets tyrant_reach_st: 1 when pl_sp_catch_ck takes the opponent (the hold, the slide and the shot follow), -1 when 23:24 ends without a catch (tyrant_end). Which branch and when depend on where the Tyrant meets the opponent and whether it is guarded. The model sums all listed states of every branch, 337 ticks, against the measured 148. (situational, `src/s_pl11.c:2374-2392; src/s_pl11.c:2395-2410; src/s_pl11.c:2560-2570; src/shl11_03.c:209-235; src/shl11_03.c:243-268`) |

## proj-special (4)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `11:sp_cerberus:*` | Jill: Cerberus Escape | rec +3, blk +26 | timers | cerberus_shot holds the fighter while the shot keeps lw->cerberus_shot_flag set; the model ends the fighter with its animation (entry 4.3c). (residual, `src/s_pl11.c:1183-1212`) |
| `11:sp_crow:*` | Jill: Crow Escape | rec +28 | timers | As Cerberus Escape: the shot type 1 keeps the fighter in its wait routine (entry 4.3c). (residual, `src/s_pl11.c:1305`) |
| `11:sp_grenade:LP` | Jill: Grenade Launcher (LP) | rec +7 | timers | grenade_wait holds the fighter until the grenade sets lw->grenade_end_flag (entry 4.3c). (residual, `src/s_pl11.c:1766,1782-1789`) |
| `11:sp_grenade:HP` | Jill: Grenade Launcher (HP) | rec +7 | timers | grenade_wait holds the fighter until the grenade sets lw->grenade_end_flag (entry 4.3c). (residual, `src/s_pl11.c:1766,1782-1789`) |

## open-special (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `11:sp_stars:LP` | Jill: Charging Stars (LP) | act +13 | timers | Jill's Charging Stars LP sets timer0 = 15 on the type 1 row of 21:7 (call 9, stars_start), and on a whiff stars_rush sets 21:9 when --timer0 reaches 0, on call 24; until then the END mark of 21:7 loops box 49. 21:9 keeps box 49 for its first 2 ticks, so the box runs from call 9 to call 25, 17 ticks, and its other rows give the 23 of recovery, as measured. The routine run gives no result for this move, so the row counts the box rows of 21:7 once (4). (residual, `src/s_pl11.c:1527-1599; src/pl_char.c:101-106; tools/gen_movelists.py:796-813`) |
| `11:sp_stars:HP` | Jill: Charging Stars (HP) | st +3, act +28 | timers | The measurement is the whiff pass from the wide gap (note far_whiff), where no contact cuts the move; before, it was read from the contact pass. The move keeps its attack box for 32 ticks. The model counts the box rows of its animation (4) and reads no exit for the move. Closes with entry 4.3b (the exit of finding R6, Cause 3). (residual, `ports/port/training/training_measure.c (tm_measure_job_passes, the far whiff pass)`) |
