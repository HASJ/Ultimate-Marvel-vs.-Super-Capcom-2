# Mismatch triage: Spiral (31)

## busy (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `31:sp_tele:*` | Spiral: Teleport Dance | rec +3 | timers | 214+LK on the ground runs tele_tele, since tele_ck sets routine_2 to atck_level 0. tele_init plays 21:2 (24 ticks, the first in the init frame), tele_out sets timer0 = 16 at its end, and tele_wait returns while timer0-- is not 0, so its 17th call sets 21:3 (24 ticks), whose end calls sp_end. Spiral is busy for 24 + 17 + 24 - 1 = 64 frames. The model sums 21:2, 21:3 and 21:4 less the init tick, 24 + 24 + 14 - 1 = 61: 21:4 belongs to tele_land, the other entry of sp_tele_jmp, and the 17 frames of the wait are not counted. (residual, `src/s_pl31.c:186-196; src/s_pl31.c:1348-1352; src/s_pl31.c:1365-1369; src/s_pl31.c:1384-1397; src/s_pl31.c:1402-1424; src/s_pl31.c:1427-1436; src/s_pl31.c:1440-1451`) |

## adv-normal (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `31:norm_5hp` | Spiral: Stand HP | hit +13, blk +3 |  | Spiral's 5HP re-arms pl31_at_stand_hp_2 on cg_type rows and ATCK_STAND_HP on cg_prm rows, inside a branch on maxspeed_flag that the model's reader does not follow, so it counts one hit. On hit the last hit is the 0x1a hit at tick 32, which gives -5. On block the box of row 10 (box 35, attack box at y -80) passes over Ryu's crouch guard, so the last block is the ATCK_STAND_HP hit at tick 28 with 14 ticks of blockstun: 34 ticks remain and the result is -20. (situational, `src/s_pl31.c:768-798; include/pl31_def.h:26; include/pl_work.h:571; src/dc/training_api.c:16,112,120; ports/port/training/training_measure.c (tm_run_pass, the guard option of the pass); ports/port/training/training_dummy.c:495-502; src/pl_dmg.c:716-729; src/hit.c:64; src/hit.c:230-261; include/pl_def.h:22-26; tools/move_editor/frame_data.py:1129-1184`) |

## proj-spawn (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `31:sp_sword:*` | Spiral: Dancing Sword: the swords come out | st +15, rec -15 | timers | The swords' shot plays 23:1 and then 23:3 from a direction frame (pl_char_set2 with frame ew->dir / 2). The catalog gives no state for an animation that starts mid-way, and the chain's timing is not read, so startup and recovery follow the fighter (6 and 39 against 21 and 24). (residual, `src/shl31_00.c:162-165; src/pl_char.c:141-160`) |
| `31:sp_stampede:*` | Spiral: Stampede Sword | st +15, rec -15, hit +100, blk +101 | timers | The fighter has no active row: the startup is the first tick the shots have a box (spawn at counted tick 24, eff_start 1), and the measured 39 is the first hit that connects. The totals agree (165). Each rhino waits Rnd() & 7 plus 4 ticks before it charges, so the effect run gives no tick for the first hit. (residual, `src/s_pl31.c:2302,2308 (six shots at :2302); src/shl31_01.c:144-146`) |
