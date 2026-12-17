# Mismatch triage: Anakaris (04)

## chain (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `04:norm_5mp` | Anakaris: Stand MP | hit +2, blk +2 |  | The chain job's 5LP hits from the 120 gap (tm_chain_press in training_measure_input.c) and the 5MP is pressed after it. The 5MP's first box row (box 18, two ticks) lies above the top of the standing dummy's hurt boxes, so the hit lands on the third active tick with box 19: two ticks more advantage on hit and on block than the model, which counts from the first active tick. (situational, `ports/port/training/training_measure_input.c (tm_chain_press, tm_chain_out) and training_measure.c (tm_run_pass); PL04_DAT.BIN animation 7:1 rows t5 (box 18, 2 ticks) and t7 (box 19)`) |

## busy (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `04:sp_magic:*` | Anakaris: Pharaoh Magic | rec +149 | timers | On a whiff Anakaris's Pharaoh Magic fires one shl04_01 orb, waits in magic_wait until timer1 runs out and plays its ending, and the row computes 201 frames for that path. In magic_wait a set hit_flag sends the routine back to the shot step with timer1 = 43 (src/s_pl04.c:1547-1550), the shot step fires another orb while timer0 is below 4 (src/s_pl04.c:1509,1523), and shl04_01 sets pl_w->hit_flag = HR_HIT on contact (src/shl04_01.c:219-223). The job carries non_attack, so the harness runs one pass at far 0 with the guard off and stores the busy time, from the first frame P1 cannot act until it can again (ports/port/training/training_measure.c (tm_measure_job_passes, the non_attack pass)). In that pass the leading HK hits the dummy at trace line 83, the hyper's animation 16:00 starts at line 112, the dummy is in hit stop at lines 163, 195, 268 and 341 while 16:00 plays, the ending 16:02 starts at line 415, and P1 can act again at line 440, 350 frames after the first busy frame. (situational, `src/s_pl04.c:1500-1560; src/shl04_01.c:216-226; ports/port/training/training_measure.c (tm_measure_job_passes, the non_attack pass); .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9a/trace-04.txt:83,112,163,195,268,341,415,440`) |

## open-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `04:sp_illusion:*` | Anakaris: Pharaoh Illusion | act +1 | timers | The attack box of 22:20 is on its last three rows: a row of 3 ticks, a row of 2 ticks, and the single row of pl04_super_20_loop, 3 ticks, which names itself. The calculator stops at that row's end flag and counts 3 + 2 + 3 = 8. The game does not leave 22:20 at the script's end: illusion_rise moves Anakaris up by spd.y on each tick with cg_type set and goes to the next phase only when pos.y passes the top of the screen. In the measurement that happens on the first tick of the loop row's second pass, so the box is out for 9 ticks, clocks 15 to 23, and the phase entry has no box. The count depends on the rise speed and the screen's top, not on the script. The Wall and Launch tags of the row are not covered by this entry. (residual, `data/char_04.c:2256-2269; src/s_pl04.c:1789-1817; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9d/trace-04-fix4.txt:221-269,275-278`) |
