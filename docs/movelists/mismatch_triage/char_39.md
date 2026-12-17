# Mismatch triage: Wolverine (Bone) (39)

## proj-special (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `39:sp_berserker:LP` | Wolverine (Bone): Berserker Barrage (LP) | rec +6, blk +8 | timers |  |
| `39:sp_berserker:HP` | Wolverine (Bone): Berserker Barrage (HP) | rec +9, blk +8 | timers |  |

## open-special (3)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `39:cmd_j_2hk` | Wolverine (Bone): Jump Down HK (high) | act +7 | air | Bone Wolverine's j.2HK sets his dive speed on the cg_type row of 12:5 (dive_wait), and dive_fall keeps him in 12:5 until pos.y < ground_y, then sets the landing 1:3. The END mark of 12:5 goes on into two rows of box 204 that loop (pl_char_move), so the box stays on until the landing. The model has no routine for a command normal and counts the box rows of 12:5 once (2 ticks) against the measured 9. The time to the floor depends on the height of the press (air:30), so no single number is right. (situational, `src/s_pl39.c:894-949; src/pl_char.c:101-106; tools/gen_movelists.py:696-700; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/movelist_measure_jobs.txt:1875`) |
| `39:sp_tornado:LP` | Wolverine (Bone): Tornado Claw (LP) | act +12 | timers | Bone Wolverine's Tornado Claw LP with no button pressed in time keeps timer0 at 0, so at the END of 21:0 (call 18) tornado_up sets 21:3, a box row held at ctr 255, with tornado_spd_tbl1's spd.y DOT_Y(5.5) and acc.y -DOT_Y(0.5), and tornado_last keeps it until spd.y is below 0, which in float32 is call 30, where it sets 21:4, which has no box. The box runs from call 7 to call 29, 23 ticks; tornado_fall then lands on call 48 and 21:5 gives 7 ticks, 25 of recovery, as measured. The routine run stops at tornado_spd_set's read of tornado_spd_tbl, a pointer table it does not know, so the row counts the box rows of 21:0 once (11). (residual, `src/s_pl39.c:59-64; src/s_pl39.c:1315-1479; src/pl_char.c:101-106; tools/gen_movelists.py:796-813`) |
| `39:sp_tornado:HP` | Wolverine (Bone): Tornado Claw (HP) | act +14 | timers | Bone Wolverine's Tornado Claw HP with no button pressed in time keeps timer0 at 0, so at the END of 21:0 (call 18) tornado_up sets 21:3, a box row held at ctr 255, with tornado_spd_tbl1's spd.y DOT_Y(13.5) and acc.y -DOT_Y(1.0), and tornado_last keeps it until spd.y is below 0, which in float32 is call 32, where it sets 21:4, which has no box. The box runs from call 7 to call 31, 25 ticks; tornado_fall then lands on call 56 and 21:6 gives 15 ticks, 39 of recovery, as measured. The routine run stops at tornado_spd_set's read of tornado_spd_tbl, a pointer table it does not know, so the row counts the box rows of 21:0 once (11). (residual, `src/s_pl39.c:59-64; src/s_pl39.c:1315-1479; src/pl_char.c:101-106; tools/gen_movelists.py:796-813`) |

## startup (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `39:sp_berserker_x:*` | Wolverine (Bone): Berserker Barrage X | st +52 | timers | Bone Wolverine's Berserker Barrage X opens with 22:5 (17 ticks) unless team_type is 4 or 5, and berserker_x_move dashes through the 3-tick 22:7 and 22:8 for timer0 = 17 plays before 22:10, whose box comes on its tick 7. The model times 22:6, the team hyper's 12-tick opening, and one play of 22:7, for 12 + 3 + 7 = 22. The game's 17 + 51 + 7 is 53 ticks more, and the measured 74 is one less again: the call that starts the super freeze, which the frame meter counts as freeze and the model takes off only when it finds the flash call, which it does not find for this row. (residual, `src/s_pl39.c:2326-2349; src/s_pl39.c:2352-2370; src/s_pl39.c:2373-2388; src/s_pl39.c:2391-2429; tools/move_editor/frame_data.py:714-717; ports/port/training/frame_meter.c:103-107; tools/move_editor/routine_run.py:473-474`) |
