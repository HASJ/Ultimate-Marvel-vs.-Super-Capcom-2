# Mismatch triage: Ken (27)

## adv-special (5)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `27:sp_shouryuu:HP` | Ken: Shouryuuken (HP) | blk +2 |  |  |
| `27:sp_tatsumaki:LK` | Ken: Tatsumaki Senpuukyaku (LK) | blk -20 | timers |  |
| `27:sp_tatsumaki:HK` | Ken: Tatsumaki Senpuukyaku (HK) | blk -34 | timers |  |
| `27:sp_reppa:*` | Ken: Shouryuu Reppa | blk +6 |  | The hit column is the KD of the re-arms the run lists. Ken moves by his speed from tick 7 on, so which re-armed hits reach a guarding defender depends on its place; the block column keeps the old number. (situational, `tools/move_editor/rearm.py:688 (RoutineRun.moved, speed writes from tick 7)`) |
| `27:sp_shinryuu:*` | Ken: Shinryuuken | blk +12 | timers |  |

## recovery (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `27:sp_jtatsumaki:LK` | Ken: Tatsumaki Senpuukyaku in the air (LK) | rec +12 | air, timers | Ken's Tatsumaki Senpuukyaku in the air keeps the jump's vertical speed and gravity (the init only adds to spd.x), spins a counted number of turns and ends on the floor, which the spin and the fall both test, and then calls pl_stand_ret at once on the floor (jtatsumaki_landed), with no landing animation. So the move ends where the jump started by the job (air:12) reaches the floor: the measured totals are 34 ticks for both strengths (16 + 18 here), and the active time runs to the landing when the spin is still on. The routine run stops at jtatsumaki_init's branch on the jump's spd.x (line 1764), which it does not hold, so the row keeps the first animation's own 7/2/6 against the measured 7/10(4)/18. (situational, `src/s_pl27.c:1752-1762; src/s_pl27.c:1785-1805; src/s_pl27.c:1808-1839; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/move_editor/frame_data.py:698-700`) |
| `27:sp_jtatsumaki:HK` | Ken: Tatsumaki Senpuukyaku in the air (HK) | rec -4 | air, timers | Ken's Tatsumaki Senpuukyaku in the air keeps the jump's vertical speed and gravity (the init only adds to spd.x), spins a counted number of turns and ends on the floor, which the spin and the fall both test, and then calls pl_stand_ret at once on the floor (jtatsumaki_landed), with no landing animation. So the move ends where the jump started by the job (air:12) reaches the floor: the measured totals are 34 ticks for both strengths (32 + 2 here), and the active time runs to the landing when the spin is still on. The routine run stops at jtatsumaki_init's branch on the jump's spd.x (line 1764), which it does not hold, so the row keeps the first animation's own 7/2/6 against the measured 7/26(8)/2. (situational, `src/s_pl27.c:1752-1762; src/s_pl27.c:1785-1805; src/s_pl27.c:1808-1839; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/move_editor/frame_data.py:698-700`) |
