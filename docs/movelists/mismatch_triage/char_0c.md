# Mismatch triage: Spider-Man (0c)

## adv-proj (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `0c:sp_webball:LP` | Spider-Man: Web Ball (LP) | hit +12 | timers | The ground row no longer sums the air start's animation, which covered a gap by accident: the hit column is the hold of the web's catch, which is not modelled (unit R2). (residual, `src/s_pl0c.c:1499-1520`) |
| `0c:sp_webball:HP` | Spider-Man: Web Ball (HP) | hit +56 | timers | The hit column is the hold of the web's catch, which is not modelled, as in the LP row. (residual, `src/shl0c_00.c:92,191,224`) |

## proj-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `0c:sp_hwebthrow:*` | Spider-Man: Ultimate Web Throw | st +39, rec -130, blk +118 | timers | Spider-Man's Ultimate Web Throw jumps in 22:32, flashes on its type 2 row (tick 36, not counted) and sets the web (shl0c_02_set) on the next type row, row 7, on tick 42; the web's box comes 8 ticks into 23:23, tick 50, counted 49 as measured. The model takes the type 1 row 0 as the spawn (tick 2, st 10). After the web the game plays one branch: the catch (22:35 twice, 22:36 and the throw) when pl_sp_catch_ck takes the opponent, or the miss (22:34, a fall from the jump and a landing) when the web's animation ends first, and when the web meets the opponent sets when that branch starts. The model sums every listed state of both branches, 211 ticks, so its recovery (201) is far past the measured 71, and its hit row 0x63 has no reaction tag where the measured pass shows KD. (situational, `src/s_pl0c.c:2648; src/s_pl0c.c:2659-2677; src/s_pl0c.c:2703-2707; src/s_pl0c.c:2721-2748; src/s_pl0c.c:2767-2770; src/shl0c_02.c:81-101; src/s_pl0c.c:2837-2861`) |

## proj-special (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `0c:sp_webthrow:LP` | Spider-Man: Web Throw (LP) | rec -105, blk +183 | timers | Spider-Man's Web Throw catches only when the web's hit passes pl_sp_catch_ck, and then sets the throw (pls0c_02_set) and the catch states; a hit that is not a catch, such as a blocked one, sets the web's end animation instead (shl0c_01.c:105-124). So the busy time depends on the pass: 128 ticks in the hit pass, 50 in the block pass and 140 in the far pass, where the web also catches (trace-0c.txt lines 447, 519 and 230). The measured rec 103 is the hit pass's, and the measured -8 is the block pass's, where the defender leaves block stun on line 509 and Spider-Man is free on line 517; the model has one busy time for every pass (rec 208), so it cannot give both. (residual, `src/shl0c_01.c:101-129; handoff/trace-0c.txt line 230; handoff/trace-0c.txt line 447; handoff/trace-0c.txt line 509; handoff/trace-0c.txt line 517; handoff/trace-0c.txt line 519`) |
| `0c:sp_webthrow:HP` | Spider-Man: Web Throw (HP) | rec -168 | timers |  |

## open-special (4)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `0c:sp_sting:LP` | Spider-Man: Spider Sting (LP) | act -8 |  | Spider-Man's Spider Sting LP climbs from the type 1 row of 21:0 at call 7 and sets the top speeds, spd.y DOT_Y(6) and acc.y -DOT_Y(0.5625) (pl0c_sting_spd_tbl[1]), on the next type 1 row at call 11. sting_top adds them from call 12 and, with no hit to follow up, sets 21:3, which has no box, once spd.y is not above 0, which is the 11th update, call 22; until then the END mark of 21:0 loops two rows of box 99. The box runs from call 5 to call 21, 17 ticks, as measured. The routine run stops at sting_rise's test of hit_flag, a value it does not hold, so the row counts the box rows of 21:0 once (25). (residual, `src/s_pl0c.c:10-13; src/s_pl0c.c:1300-1475; src/pl_char.c:101-106; tools/gen_movelists.py:796-813`) |
| `0c:sp_sting:HP` | Spider-Man: Spider Sting (HP) | act -1 |  | Spider-Man's Spider Sting HP climbs from the type 1 row of 21:1 at call 10 and sets the top speeds, spd.y DOT_Y(10) and acc.y -DOT_Y(0.5625) (pl0c_sting_spd_tbl[1]), on the next type 1 row at call 14. sting_top adds them from call 15 and, with no hit to follow up, sets 21:3, which has no box, once spd.y is not above 0, which is the 18th update, call 32; until then the END mark of 21:1 loops two rows of box 99. The box runs from call 8 to call 31, 24 ticks, as measured. The routine run stops at sting_rise's test of hit_flag, a value it does not hold, so the row counts the box rows of 21:1 once (25). (residual, `src/s_pl0c.c:10-13; src/s_pl0c.c:1300-1475; src/pl_char.c:101-106; tools/gen_movelists.py:796-813`) |
| `0c:sp_swing:LK` | Spider-Man: Web Swing (LK) | act +14 |  | The measurement is the whiff pass from the wide gap (note far_whiff), where no contact cuts the move; before, it was read from the contact pass. The move keeps its attack box for 24 ticks. The model counts the box rows of its animation (10) and reads no exit for the move. Closes with entry 4.3b where a speed or a landing ends the move. (residual, `ports/port/training/training_measure.c (tm_measure_job_passes, the far whiff pass)`) |
| `0c:sp_swing:HK` | Spider-Man: Web Swing (HK) | act +16 |  | The measurement is the whiff pass from the wide gap (note far_whiff), where no contact cuts the move; before, it was read from the contact pass. The move keeps its attack box for 26 ticks. The model counts the box rows of its animation (10) and reads no exit for the move. Closes with entry 4.3b where a speed or a landing ends the move. (residual, `ports/port/training/training_measure.c (tm_measure_job_passes, the far whiff pass)`) |
