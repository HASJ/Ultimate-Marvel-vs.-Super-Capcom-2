# Mismatch triage: Magneto (2c)

## adv-normal (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `2c:norm_5hk` | Magneto: Stand HK | blk -2 |  | Magneto's 5HK re-arms pl2c_at_stand_hk_2 on its cg_type rows, and the model takes the re-armed hit at rows 6 to 8. Those rows use box 32, whose attack box sits at y -106, above the body boxes of Ryu's crouch guard, which the harness's auto guard holds. So on block the last hit is the first one at tick 7, with a gain of 6: 30 ticks remain and 18 - 30 = -12 against -10. (situational, `src/s_pl2c.c:444-450; src/dc/training_api.c:16,112,120; ports/port/training/training_measure.c (tm_run_pass, the guard option of the pass); ports/port/training/training_dummy.c:495-502; src/pl_dmg.c:716-729; src/hit.c:64; src/hit.c:230-261; include/pl_def.h:22-26; tools/move_editor/frame_data.py:1129-1184`) |

## proj-hyper (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `2c:sp_shock:*` | Magneto: Magnetic Shockwave | rec +16, blk -5 | timers | The owner is not frozen by the shot's hit stop, now applied to the first hit. The hyper makes several works; the measured block belongs to a hit 11 ticks after the measured hit tick. The effect run (entry 4.3c) gives the shot's last hit tick. (residual, `src/shl2c_02.c:25-26,245`) |
| `2c:sp_tempest:*` | Magneto: Magnetic Tempest | st +21, rec -22, blk +125 | timers | Magneto's Magnetic Tempest flashes on the type 1 END row of 22:16 (tick 5, not counted), sets 22:17 with timer1 = 96 on the step past it (tick 7), and tempest_move sets a debris shot every second call from tick 9 until tick 103, then 22:18 ends on tick 157: T = 156, 155 counted, the measured st + rec (36 + 119); the model's busy_timer total, 156, does not take off the flash call. Each piece picks its offset, its wait animation (21:8 + Rnd() & 3), its direction and its speed with Rnd() and only hits while it flies on screen, so which piece first reaches the opponent, and the startup and block advantage that follow, change from run to run. The model takes the flash row as the spawn of one shot (st 15). The routine run stops at tempest_move's Rnd(). (situational, `src/s_pl2c.c:834; src/s_pl2c.c:845-859; src/s_pl2c.c:867-881; src/s_pl2c.c:887; src/shl2c_01.c:59-71; src/shl2c_01.c:79-81; src/shl2c_01.c:88-100; src/shl2c_01.c:107-111`) |

## proj-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `2c:sp_grav:*` | Magneto: Hyper Grav | st +15, rec -10, blk +12 | timers | grav_init steps into grav_move, which makes the four magnets on the type frame of 21:1 at call 10; each magnet's first pass sets 21:2 (16 ticks, no attack box) and falls through to shl2c_03_start, which steps it, so 21:2 ends at call 10 + 16 - 1 = 25 and sets 21:3, whose box is on every frame: the measured startup is 25. The model takes 21:3 as the shot's attacking animation from the spawn tick and does not add the 21:2 before it, so it gives 10. The fighter then stays in grav_end until timer1 = 60 runs below 0 on its 61st count, at call 71, where sp_ret frees it: the busy time is 70 (measured 25 + 45), and the model ends the move with 21:1, 66 - 1 = 65 ticks. The block column takes the longer total and a later hit; which of the four magnets, each registering its box every fourth pass from its own place, is blocked first depends on the distance. (residual, `src/s_pl2c.c:738-783; src/s_pl2c.c:786-797; src/s_pl2c.c:306-321; src/shl2c_03.c:22-39; src/shl2c_03.c:56-107; src/shl2c_03.c:123-138; src/shl2c_03.c:183-188; tools/move_editor/frame_data.py:826-830`) |

## open-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `2c:norm_2hk` | Magneto: Crouch HK | act +23 |  | Magneto's 2HK sets spd.x = DOT_X(5) and acc.x = -DOT_X(0.125) on the first cg_type row of 10:2 (call 7). pl2c_atck adds the speed and kick_move adds it again, so it falls by two steps a call and crosses zero after 20 calls in float32: kick_move sets 10:3 on call 27, while the END mark of 10:2 loops six rows of box 49. 10:3 keeps box 49 for 15 more ticks (to call 41) and ends with 8 ticks without a box, so the box lasts 41 - 7 + 1 = 35 ticks. The model has no routine for the normal and counts the box rows of 10:2 once (12). (residual, `src/s_pl2c.c:411-442; src/s_pl2c.c:458-470; src/pl_char.c:101-106; tools/gen_movelists.py:696-700`) |
