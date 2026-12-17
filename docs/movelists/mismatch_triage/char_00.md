# Mismatch triage: Ryu (00)

## adv-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `00:sp_shin_shouryu:*` | Ryu: Shin Shoryuken | blk +10 | timers |  |

## proj-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `00:sp_shinkuu:*` | Ryu: Shinkuu Hadouken | rec +54, blk +24 | timers | The ground row no longer sums the air start's animation, which covered a gap by accident: the hold and tail states of the beam are not timed (entry 4.3, unit R4). (residual, `src/s_pl00.c:1502-1512,1583`) |

## recovery (3)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `00:cmd_6_hk` | Ryu: Jumping Kick | rec +10, hit -10, blk -10 |  | Ryu's 6HK hops on the first row with a cg_type signal (DOT_X(4.25), DOT_Y(4.0), acc.y -0.7533482), lands through pl_land_y_ck at tick 29 and plays 20:10, 6 ticks, to a total of 34. The model lists the normal without its routines, so no routine run happens and the row keeps the animation's recovery of 4. The game's 34 ticks against the last box at 20 give the measured recovery of 14, 10 frames more, and the hit and block advantages fall by the same 10. (residual, `src/s_pl00.c:402-412; src/s_pl00.c:585-599; src/s_pl00.c:655-691; tools/gen_movelists.py:698-700`) |
| `00:sp_jtatsu:LK` | Ryu: Air Tatsumaki Senpuukyaku (LK) | rec +22 | air, timers | Ryu's Air Tatsumaki Senpuukyaku keeps the jump's vertical speed and gravity (the init only adds to spd.x), spins a counted number of turns and ends on the floor, which the spin and the fall both test, and then plays Jump 1:3, 6 ticks, on the floor. So the move ends where the jump started by the job (air:12) reaches the floor: the measured totals are 40 ticks for both strengths (9 + 31 here), and the active time runs to the landing when the spin is still on. The routine run stops at jtatsu_init's branch on the jump's spd.x (line 1343), which it does not hold, so the row keeps the first animation's own 7/3/9 against the measured 7/3/31. (situational, `src/s_pl00.c:1333-1352; src/s_pl00.c:1355-1379; src/s_pl00.c:1382-1401; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/move_editor/frame_data.py:698-700`) |
| `00:sp_jtatsu:HK` | Ryu: Air Tatsumaki Senpuukyaku (HK) | rec -2 | air, timers | Ryu's Air Tatsumaki Senpuukyaku keeps the jump's vertical speed and gravity (the init only adds to spd.x), spins a counted number of turns and ends on the floor, which the spin and the fall both test, and then plays Jump 1:3, 6 ticks, on the floor. So the move ends where the jump started by the job (air:12) reaches the floor: the measured totals are 40 ticks for both strengths (33 + 7 here), and the active time runs to the landing when the spin is still on. The routine run stops at jtatsu_init's branch on the jump's spd.x (line 1343), which it does not hold, so the row keeps the first animation's own 7/3/9 against the measured 7/27(9)/7. (situational, `src/s_pl00.c:1333-1352; src/s_pl00.c:1355-1379; src/s_pl00.c:1382-1401; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/move_editor/frame_data.py:698-700`) |
