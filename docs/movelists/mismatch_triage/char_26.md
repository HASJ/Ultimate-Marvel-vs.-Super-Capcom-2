# Mismatch triage: M. Bison (26)

## adv-proj (3)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `26:sp_shot:HP` | M. Bison: Psycho Shot (HP) | hit +12, blk +12 |  |  |
| `26:sp_field:*` | M. Bison: Psycho Field | hit +17, blk +17 | timers | M. Bison's Psycho Field head turns on a circle and, while its hit_flag is set, counts lw->hit_cnt down each call and re-arms itself when the count passes zero, with no hit_stop gate (shl26_00.c:296-323). shot_rearm takes only the two hit_stop gates, so it returns None and the model counts one hit's stun (shot_hit.py:828-835). In the hit pass the opponent stays in hit stop from line 638 to line 658 and in hit stun to line 670, and Bison is free on line 644, which is the measured +27; in the block pass the block stun runs to line 775, which is the measured +33. Both columns are 17 ticks past the model's. (residual, `src/shl26_00.c:296-323; tools/move_editor/shot_hit.py:828-835; handoff/trace-26.txt line 638; handoff/trace-26.txt line 644; handoff/trace-26.txt line 658; handoff/trace-26.txt line 670; handoff/trace-26.txt line 775`) |
| `26:sp_explosion:*` | M. Bison: Psycho Explosion | blk +10 | timers | M. Bison's Psycho Explosion holds the opponent after its first hit: shl26_00_explosion_fly sets timer0 = 14, and shl26_00_explosion_hit re-arms the shot with HIT_RESET on every eighth call until timer0 runs out, the last hit with pl26_at_explosion_3 (shl26_00.c:589-642). The re-arm is gated by `++ew->timer1 & 7`, not by hit_flag, and the hit_flag block of explosion_fly decrements no counter, so shot_rearm takes neither and the model counts one hit's stun (shot_hit.py:806-812). In the block pass the hits come from line 2128 to line 2236, the defender's block stun runs from line 2131 to line 2261 and Bison is free on line 2271, which is the measured -9. The row's rec 37 is kept from the model (keep_rec); the traced hit pass gives rec 79 (trace-26.txt line 1977). (residual, `src/shl26_00.c:589-642; tools/move_editor/shot_hit.py:800-815; handoff/trace-26.txt line 1977; handoff/trace-26.txt line 2128; handoff/trace-26.txt line 2131; handoff/trace-26.txt line 2236; handoff/trace-26.txt line 2261; handoff/trace-26.txt line 2271`) |

## adv-special (3)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `26:sp_knee:LK` | M. Bison: Double Knee Press (LK) | blk +3 |  |  |
| `26:sp_knee:HK` | M. Bison: Double Knee Press (HK) | blk +3 |  |  |
| `26:sp_nightmare:*` | M. Bison: Knee Press Nightmare | blk +2 | timers |  |

## open-special (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `26:sp_head:*` | M. Bison: Head Press | act +7 | timers | M. Bison's Head Press rises from call 3 with spd.y DOT_Y(10.5) against a standing dummy (DOT_Y(6) plus DOT_Y(144) / 32) and acc.y -1.2053571, and head_rise sets the box 21:8 once spd.y is below 0, on the 19th update, call 21, the measured startup. spd.x is the distance to the dummy over 32, so the press reaches the dummy on the whiff pass too: the measured box of 11 ends on the hit, and the 98 of recovery is the bounce of head_bound and head_air, which only a hit starts (on a whiff he would land on call 41, a box of 20, and 21:12 would give 20 of recovery). The routine run gives no result for this move, so the row sums the rows of 21:7 (20) and counts the box row of 21:8 once (4). (situational, `src/s_pl26.c:1668-1808`) |
| `26:sp_skull:*` | M. Bison: Somersault Skull Diver | st -4, act +10 |  | M. Bison's Somersault Skull Diver jumps from call 3 with spd.y DOT_Y(10.5) and acc.y -0.9375, and skull_jump starts the dive 21:14 on the second LP, which the job presses 16 frames after the first (3 held, 1 idle, w:12), on call 17, 111.6 dots up. 21:14 reaches its box on tick 25, call 41, the measured startup; the dive starts at DOT_Y(6) with acc.y -DOT_Y(0.375) and lands on its 46th update, call 63, where skull_dive sets 21:15, the 22 ticks of recovery measured, so the box lasts 63 - 41 = 22 ticks. The routine run gives no result for this move, so the row sums the rows of 21:13 (20) and the unboxed rows of 21:14 (24) and counts its box rows once (12). (situational, `src/s_pl26.c:1880-1975; ports/port/training/training_measure_input.c (tm_run_token); ports/port/training/training_measure_input.c (tm_chain_press)`) |
