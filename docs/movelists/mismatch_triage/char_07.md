# Mismatch triage: Wolverine (07)

## proj-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `07:sp_fatal:*` | Wolverine: Fatal Claw | st +16, rec +71, blk -25 | timers | The owner is not frozen by the shot's hit stop, now applied to the first hit. The hyper makes two works that re-arm their hit, and the measured block belongs to a hit 46 ticks after the measured hit tick. The effect run (entry 4.3c) gives the shot's last hit tick. (residual, `src/shl07_02.c:17-18,72,93,168; src/pl_dmg.c:177-179`) |

## proj-special (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `07:sp_barrage:LP` | Wolverine: Berserker Barrage (LP) | rec +6, blk +8 | timers |  |
| `07:sp_barrage:HP` | Wolverine: Berserker Barrage (HP) | rec +9, blk +8 | timers |  |

## open-special (3)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `07:cmd_j_2hk` | Wolverine: Jump Down HK (high) | act +9 | air | Wolverine's j.2HK sets spd.y = -DOT_Y(10) on the cg_type row of 12:5 (dive_wait), and dive_fall keeps him in 12:5 until pos.y < ground_y, then sets the landing 1:3. The END mark of 12:5 goes on into two rows of box 109 that loop (pl_char_move), so the box stays on until the landing. The model has no routine for a command normal and counts the box rows of 12:5 once (4 ticks) against the measured 13. The time to the floor depends on the height of the press (air:30), so no single number is right. (situational, `src/s_pl07.c:929-979; src/pl_char.c:101-106; tools/gen_movelists.py:696-700; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/movelist_measure_jobs.txt:304`) |
| `07:sp_tornado:LP` | Wolverine: Tornado Claw (LP) | act +12 | timers | Wolverine's Tornado Claw LP with no button pressed in time keeps timer0 at 0, so at the END of 21:0 (call 18) tornado_up sets 21:3, a box row held at ctr 255, with tornado_spd_tbl1's spd.y DOT_Y(5.5) and acc.y -DOT_Y(0.5), and tornado_last keeps it until spd.y is below 0, which in float32 is call 30, where it sets 21:4, which has no box. The box runs from call 7 to call 29, 23 ticks; tornado_fall then lands on call 48 and 21:5 gives 7 ticks, 25 of recovery, as measured. The routine run stops at tornado_spd_set's read of tornado_spd_tbl, a pointer table it does not know, so the row counts the box rows of 21:0 once (11). (residual, `src/s_pl07.c:46-52; src/s_pl07.c:1343-1505; src/pl_char.c:101-106; tools/gen_movelists.py:796-813`) |
| `07:sp_tornado:HP` | Wolverine: Tornado Claw (HP) | act +14 | timers | Wolverine's Tornado Claw HP with no button pressed in time keeps timer0 at 0, so at the END of 21:0 (call 18) tornado_up sets 21:3, a box row held at ctr 255, with tornado_spd_tbl1's spd.y DOT_Y(13.5) and acc.y -DOT_Y(1.0), and tornado_last keeps it until spd.y is below 0, which in float32 is call 32, where it sets 21:4, which has no box. The box runs from call 7 to call 31, 25 ticks; tornado_fall then lands on call 56 and 21:6 gives 15 ticks, 39 of recovery, as measured. The routine run stops at tornado_spd_set's read of tornado_spd_tbl, a pointer table it does not know, so the row counts the box rows of 21:0 once (11). (residual, `src/s_pl07.c:46-52; src/s_pl07.c:1343-1505; src/pl_char.c:101-106; tools/gen_movelists.py:796-813`) |

## startup (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `07:sp_barrage_x:*` | Wolverine: Berserker Barrage X | st +52 | timers | Wolverine's Berserker Barrage X opens with 22:5 (17 ticks) unless team_type is 4 or 5, and barrage_x_move dashes through the 3-tick 22:7 and 22:8 for timer0 = 17 plays before 22:10, whose box comes on its tick 7. The model times 22:6, the team hyper's 12-tick opening, and one play of 22:7, for 12 + 3 + 7 = 22. The game's 17 + 51 + 7 is 53 ticks more, and the measured 74 is one less again: the call that starts the super freeze, which the frame meter counts as freeze and the model takes off only when it finds the flash call, which it does not find for this row. (residual, `src/s_pl07.c:2360-2383; src/s_pl07.c:2386-2404; src/s_pl07.c:2407-2422; src/s_pl07.c:2425-2463; tools/move_editor/frame_data.py:714-717; ports/port/training/frame_meter.c:103-107; tools/move_editor/routine_run.py:473-474`) |
