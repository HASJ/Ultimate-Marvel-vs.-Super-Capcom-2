# Mismatch triage: Tron Bonne (10)

## adv-proj (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `10:sp_beacon:LP` | Tron Bonne: Beacon Bomb (LP) | hit +158 | timers | The claw carries ATR_SHOT_HOLD and its hit row has hit stop 0. On a hit its next call catches the defender, the call after puts it in the dizzy animation and sets timer0 = 180, and the hold frees it with pl_stand_ret on the 181st call: the defender is free 183 ticks after the hit where the model counts a hitstun of 25. So the hit advantage is 158 above the model's (-9 against +149). The block column agrees. (residual, `src/shl10_04.c:148,170-180,199-215,226-237`) |
| `10:sp_beacon:HP` | Tron Bonne: Beacon Bomb (HP) | hit +158 | timers | The claw carries ATR_SHOT_HOLD and its hit row has hit stop 0. On a hit its next call catches the defender, the call after puts it in the dizzy animation and sets timer0 = 180, and the hold frees it with pl_stand_ret on the 181st call: the defender is free 183 ticks after the hit where the model counts a hitstun of 25. So the hit advantage is 158 above the model's (-9 against +149). The block column agrees. (residual, `src/shl10_04.c:148,170-180,199-215,226-237`) |

## adv-normal (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `10:norm_5hp` | Tron Bonne: Stand HP | blk -21 |  | Tron Bonne's 5HP re-arms ATCK_STAND_HP on each cg_type row, at ticks 20, 29 and 41. The harness starts her 72 dots from Ryu at the wall, and his crouch guard's pushback moves her back, so on block the hits at ticks 11 and 20 connect and the box at tick 29 (reach 165 dots) meets him at 194 dots and misses. The model takes the last re-arm at tick 41; the game's last block is tick 20, so 18 - (91 - 20 + 1) = -54 against -33. (situational, `src/s_pl10.c:547-559; src/dc/training_api.c:16,112,120; ports/port/training/training_measure.c (tm_run_pass, the guard option of the pass); ports/port/training/training_dummy.c:495-502; src/pl_dmg.c:716-729; src/pl_dmg.c:843-864; src/pl_dmg.c:1015-1056; src/chrdef.c:14-19; src/pl_main.c:885-892; src/pl_dm.c:259-269; src/pl_sub.c:1108-1119; src/hit.c:64; src/hit.c:230-261; include/pl_def.h:22-26; tools/move_editor/frame_data.py:1129-1184`) |
| `10:norm_5hk` | Tron Bonne: Stand HK | blk +31 |  | Tron Bonne's first box is blocked, and P2 leaves that blockstun before a second block with Tron's body box inactive. The move spawns shl10_02 from its later animation mark, and the shot has its own attack box and hitstop. The last block ends seven ticks after Tron is free, while the model's -24 uses the normal's body hit. (situational, `src/s_pl10.c:610-639; src/shl10_02.c:22-34,85-93; tools/move_editor/frame_data.py:1154-1171; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9d/trace-10-new.txt:216,248,255,272,279`) |

## open-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `10:sp_strike:*` | Tron Bonne: Bonne Strike | act -18 | timers | Tron Bonne's Bonne Strike starts its box on call 7, because strike_init steps 21:3 in the call that sets it, and strike_accel adds DOT_X(2) to spd.x a call from call 8 until it reaches 20.0, which in float32 is the 6th add, call 13, where it sets timer0 = 12 (strike_time_tbl[0][0]). strike_rush sets 21:4, which has no box, when --timer0 reaches 0 on call 25; until then the END mark of 21:3 loops six rows of box 71. The box lasts 25 - 7 = 18 ticks and 21:4 gives the 33 of recovery (note far_whiff). The routine run gives no result for this move, so the row counts the box rows of 21:3 once (36). (residual, `src/s_pl10.c:1398; src/s_pl10.c:1436-1516; src/pl_char.c:101-106; tools/gen_movelists.py:796-813`) |
