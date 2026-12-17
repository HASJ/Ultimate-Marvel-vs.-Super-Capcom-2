# Mismatch triage: Servbot (3a)

## proj-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `3a:sp_engo:*` | Servbot: Engo Kougeki, punch | rec +59, blk -22 | timers | The owner is not frozen by the shot's hit stop, now applied. The file makes many works and re-arms hits; the measured block belongs to a hit 37 ticks after the measured hit tick, which one is not known. (residual, `src/shl3a_01.c:39-40,74-75,696,736,1175`) |

## recovery (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `3a:sp_bull:LK` | Servbot: Bull Mover (LK) | rec +75, blk -115 | timers | Servbot's Bull Mover holds still through 18 ticks of type 1 rows, then rolls with spd.x DOT_X(2.0) and acc.x -0.052083332 until spd.x goes below 0 at tick 83; bull_wait counts timer0 = 60 to tick 143 and bull_end plays the 16-tick end animation, for a total of 158. The routine run stops at bull_roll's test of hit_flag (line 1620), a field it never holds, so the row keeps 21:11's own recovery of 4, and the model appends no later state to an attack's recovery. The game's 158 ticks against the measured last box at 79 give the measured recovery of 79. (residual, `src/s_pl3a.c:1570-1601; src/s_pl3a.c:1604-1633; src/s_pl3a.c:1636-1652; tools/move_editor/routine_run.py:470-472; tools/move_editor/frame_data.py:698-700`) |
| `3a:sp_bull:HK` | Servbot: Bull Mover (HK) | rec +75, blk -99 | timers | The whiff pass from the wide gap gives the whiff's recovery (79, as the LK row). Before, the near pass hit with the body and the routine took its hit branch, which the stored row then described. The model computes 4. Closes with entry 4.3b (the roll ends on a speed sign). (residual, `src/s_pl3a.c:1619-1622; ports/port/training/training_measure.c (tm_measure_job_passes, the far whiff pass)`) |

## mixed (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `3a:sp_lunch:*` | Servbot: Lunch Rush | st -27, act -4, rec +331, blk -113 | timers | Lunch Rush starts its freeze after three attacker ticks and steps the first boxed row inside the freeze, leaving two active ticks when the move clock resumes. The model counts those stepped rows as startup and active, giving 31 and six where the harness shows four and two. After the attack Servbot stays in the two timed phases and 22:4, so the completed pass has 343 recovery and reads the spawned attack's later block. (residual, `src/s_pl3a.c:893-951; src/pl_main.c:141-147; src/pl_sub.c:1606-1627; data/char_3a.c:2011-2075; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9d/trace-3a-new.txt:692,722,876,1031,1091,1170,1742`) |
| `3a:sp_king:*` | Servbot: King Kobun | act -10, rec -1, blk +20 | timers | King Kobun's first five boxed ticks precede the hyper freeze, and the two five-tick boxed rows marked for stepping finish inside it, so the model's 15 active ticks and one tick of recovery from the initial animation's end row exceed the measured 5 and 0. king_next sets phase 3 and runs king_loop in the same tick, so the player can walk or attack on the install's first tick, immediately after the last boxed tick on the measured clock. On block, the defender has 22 ticks left when the attacker regains control. (residual, `src/s_pl3a.c:1002-1093,1226-1294; src/pl_main.c:141-147; src/pl_sub.c:1606-1627; data/char_3a.c:2076-2093; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9d/trace-3a-review-900.txt:3663-3664; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9d/trace-3a-review-final.txt:1871,1981-1982,2669-2670,2692-2694; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9d/trace-3a-fix3.txt:1417-1420,1463`) |
