# Mismatch triage: Zangief (01)

## adv-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `01:sp_blizzard:*` | Zangief: Siberian Blizzard (Mecha Zangief) | blk +3 |  | The run gives act 51 and rec 46 as measured. The re-arms leave atck_attr at 0, so each guarded hit slides the defender by the attack's facing, and whether the later boxes reach is a question of boxes and distance; the reader gives None and the block column keeps the old number. (situational, `src/pl_dmg.c:847,1028-1056; tools/move_editor/rearm.py:699`) |

## open-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `01:cmd_j_2lp` | Zangief: Jump Down LP (dive) | act +2 | air | Zangief's j.2LP sets its dive speed on the cg_rival mark of 11:8, and lever_atck0_dive keeps him in 11:8 until pl_land_ck sees the floor, then sets the landing 11:9. The END mark of 11:8 goes on into a row of box 38 that loops on itself (pl_char_move), so the box stays on until the landing. The model has no routine for a command normal, so no run, and counts the box rows of 11:8 once (7 ticks) against the measured 9. The time to the floor depends on the height of the press (the job jumps for 12 ticks first, air:12), so no single number is right. (situational, `src/s_pl01.c:918-950; src/pl_char.c:101-106; tools/gen_movelists.py:696-700; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/movelist_measure_jobs.txt:59`) |
