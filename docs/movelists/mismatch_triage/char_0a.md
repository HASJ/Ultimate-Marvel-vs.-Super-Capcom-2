# Mismatch triage: Rogue (0a)

## chain (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `0a:norm_2mp` | Rogue: Crouch MP | hit +2, blk +1 |  | After the chain job's 2LP hit pushes Rogue back, the 2MP's box (box 21) reaches the dummy only as she slides forward: on its third tick on hit and on its second tick against the crouching guard. The advantage is two ticks better on hit and one on block than the model, which counts from the first active tick. (situational, `ports/port/training/training_measure_input.c (tm_chain_press, tm_chain_out) and training_measure.c (tm_run_pass); PL0A_DAT.BIN animation 9:1 row t10 (box 21, 10 ticks)`) |

## busy (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `0a:sp_drain:LK` | Rogue: Power Drain (LK) | rec +10 | timers | drain_wait plays 21:22 up to its cg_type 0 frame, 10 ticks in, and sets timer0 = 16; drain_move counts it with !--timer0, so its 16th call sets 21:23 (21 ticks), whose end calls stand_ret. Rogue is busy for 11 + 16 + 21 - 1 = 47 frames whatever the button. The model sums 21:22 whole and 21:23, 16 + 21 = 37: the timer's 16 calls stand where the model plays the last 6 ticks of 21:22. (residual, `src/s_pl0a.c:1387; src/s_pl0a.c:1391-1399; src/s_pl0a.c:1403-1428; src/s_pl0a.c:1441-1454`) |
| `0a:sp_drain:HK` | Rogue: Power Drain (HK) | rec +10 | timers | drain_wait plays 21:22 up to its cg_type 0 frame, 10 ticks in, and sets timer0 = 16; drain_move counts it with !--timer0, so its 16th call sets 21:23 (21 ticks), whose end calls stand_ret. Rogue is busy for 11 + 16 + 21 - 1 = 47 frames whatever the button. The model sums 21:22 whole and 21:23, 16 + 21 = 37: the timer's 16 calls stand where the model plays the last 6 ticks of 21:22. (residual, `src/s_pl0a.c:1387; src/s_pl0a.c:1391-1399; src/s_pl0a.c:1403-1428; src/s_pl0a.c:1441-1454`) |

## adv-special (3)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `0a:sp_dive:LK` | Rogue: Dive Punch (LK) | blk +24 | timers |  |
| `0a:sp_dive:HK` | Rogue: Dive Punch (HK) | blk +30 | timers |  |
| `0a:sp_sugah:*` | Rogue: Goodnight Sugah | blk +7 | timers |  |

## open-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `0a:cmd_j_2hk` | Rogue: Jump Down HK | act +7 | air | Rogue's j.2HK sets her dive speed on the cg_type row of 12:5 (jump_dive_start), and jump_dive_fall keeps her in 12:5 until pos.y < ground_y, then sets the landing 1:3. The END mark of 12:5 goes on into two rows of box 43 that loop (pl_char_move), so the box stays on until the landing. The model has no routine for a command normal and counts the box rows of 12:5 once (4 ticks) against the measured 11. The time to the floor depends on the height of the press (air:12), so no single number is right. (situational, `src/s_pl0a.c:542-577; src/pl_char.c:101-106; tools/gen_movelists.py:696-700; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/movelist_measure_jobs.txt:397`) |
