# Mismatch triage: Hulk (0d)

## adv-proj (3)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `0d:sp_slam:LP` | Hulk: Gamma Slam (LP) | hit +12, blk +12 | timers | Gamma Slam's wave runs 10 units a tick from 80 units in front of Hulk and throws up a column on its first call and every 12 ticks after, for timer1 = 24 ticks with LP (2 columns, at about 90 and 210 units) and 48 with HP (4 columns). Each column registers in its init call and has the same hit row, so the second column hits 12 ticks after the first. The measured advantages are the second column's, 12 above the model's first-column numbers (-21/-28 against -9/-16); how many columns reach the defender depends on the distance. (situational, `src/shl0d_01.c:103-107,126-136,156-181,194-205`) |
| `0d:sp_slam:HP` | Hulk: Gamma Slam (HP) | hit +12, blk +12 | timers | Gamma Slam's wave runs 10 units a tick from 80 units in front of Hulk and throws up a column on its first call and every 12 ticks after, for timer1 = 48 ticks with HP (4 columns, at about 90, 210, 330 and 450 units). Each column registers in its init call and has the same hit row, so the second column hits 12 ticks after the first. The measured advantages are the second column's, 12 above the model's first-column numbers (-43/-50 against -31/-38), so the third column did not reach the defender at the harness's distance; which columns reach depends on the distance. (situational, `src/shl0d_01.c:103-107,126-136,156-181,194-205`) |
| `0d:sp_wave:*` | Hulk: Gamma Wave | blk +10 | timers | Gamma Wave's wave runs 15 units a tick from 80 units in front of Hulk and throws up a column on its first call and every 10 ticks after, until it leaves the screen. Each column registers in its init call and has the same hit row, so the second column hits 10 ticks after the first. The measured block advantage is the second column's, 10 above the model's first-column number (-36 against -26); how many columns reach the defender depends on the distance. (situational, `src/shl0d_01.c:263-267,283-295,311-339,356-361`) |

## open-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `0d:sp_crush:*` | Hulk: Gamma Crush | act +30 | timers | Hulk's 22:0 ends in the loop row pl0d_super_00_loop (box 57, attack box 62), which is its own CG_NEXT and starts on tick 16, after box 69 on tick 15. crush_rise keeps it running for timer0 = 24 calls and crush_turn waits 10 more calls without stepping, and only then sets 22:1, 22:2 or 22:3, whose box 58 has no attack box (the fall hits with the shots shl0d_00_set starts). So Hulk's own box shows ticks 15 to 49 = 35, the measured active time read from the move's clock (far_clock); the model plays the loop row once and gives 5. The startup of 14 is the same in both, and the recovery is the model's (keep_rec). (residual, `src/s_pl0d.c:1764-1788; src/s_pl0d.c:1791-1810; src/s_pl0d.c:1813-1835; src/s_pl0d.c:1838-1860; src/s_pl0d.c:1866-1908; data/char_0d.c:1151-1166; ports/port/training/training_measure.c (tm_measure_job_passes, far_clock)`) |

## startup (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `0d:sp_quake:*` | Hulk: Gamma Quake | st -10, blk +66 | timers | Hulk's Gamma Quake shows its body hitbox on ticks 17 to 20 with 80 frames of recovery, the model's 17/4/80. Its effect shl0d_02 drops rocks whose first hitbox comes on tick 7, so the measured span is 7/14(5)/80: one rock tick, a 9-tick gap and Hulk's 4 body ticks. The effect run stops at shl0d_02_rock_init, which calls Rnd() for the rock's position and sprite (src/shl0d_02.c:177,179,188), a call the run does not model, so the row has no shot box and reports Hulk's body hitbox alone. The far 1 pass ends with st 7, act 14, 5 hits and rec 80, with the body box from tick 17 to tick 20 (trace line 242: mv1=17, mvlast=20). (residual, `src/shl0d_02.c:125-190; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9a/trace-0d.txt:242`) |
