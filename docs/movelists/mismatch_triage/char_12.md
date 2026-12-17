# Mismatch triage: Hayato (12)

## adv-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `12:sp_black:*` | Hayato: Black Hayato | blk +1 | timers |  |

## proj-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `12:sp_field:*` | Hayato: Plasma Field | st -2, rec -11, blk +11 | timers |  |

## open-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `12:cmd_j_2hk` | Hayato: Jumping down + HK | act +4 | air | Hayato's j.2HK holds still while 12:6 shows cg_type rows and then falls from rest with acc.y = -DOT_Y(0.375) (dive_init); dive_move keeps him in 12:6 until pos.y < ground_y, then sets the landing 20:21. The END mark of 12:6 goes on into a row of box 35 that loops on itself (pl_char_move), so the box stays on until the landing. The model has no routine for a command normal and counts the box rows of 12:6 once (5 ticks) against the measured 9. The fall time depends on the height of the press (air:12), so no single number is right. (situational, `src/s_pl12.c:1549-1597; src/pl_char.c:101-106; tools/gen_movelists.py:696-700; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/movelist_measure_jobs.txt:638`) |

## startup (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `12:cmd_6_hp` | Hayato: Forward + standing HP | st +1 |  | Hayato's 6HP starts in hop_init, which advances routine_3 and sets the hop speeds and calls no pl_char_move (src/s_pl12.c:1511-1519), so the animation first steps in hop_move on tick 2 (src/s_pl12.c:1522-1534) and the box comes on tick 17, not 16; the active time of 3 and the recovery of 12 do not change. Every pass of the job gives st 17, act 3 and rec 12 (trace lines 58, 185 and 305). A command normal read from the source is timed from its animation without routines (tools/gen_movelists.py:1137-1140), so no routine run happens and the row keeps the animation's startup of 16. (residual, `src/s_pl12.c:1511-1534; tools/gen_movelists.py:1137-1140; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9a/trace-12.txt:58,185,305`) |

## mixed (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `12:sp_engetsu:*` | Hayato: Engetsu | st +3, rec -6 |  | Hayato's Engetsu gives 16/5(3)/113 on a whiff, which the routine run computes and the far 1 pass shows (trace line 580: st 16, act 5, 3 hits, rec 113). In that pass the spawned shl12_00 crosses the screen and hits the dummy (p2stun=1 on line 580), so the harness takes the close far 0 pass (note st_from_hit), which gives 19/1/107 (trace line 853). (situational, `src/s_pl12.c:2842-2896; src/shl12_00.c:550-563; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9a/trace-12.txt:580,853`) |
