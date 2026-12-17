# Mismatch triage: Akuma (1e)

## adv-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `1e:sp_gou_shouryuu:*` | Akuma: Messatsu Gou Shouryuu | blk +6 |  |  |

## proj-spawn (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `1e:sp_tenma:*` | Akuma: Tenma Gou Zankuu | st +2, rec -2 | air, timers |  |

## proj-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `1e:sp_gou_hadou:*` | Akuma: Messatsu Gou Hadou | st -16, rec +30, blk +16 | timers | Akuma's Messatsu Gou Hadou flashes on the type 1 row of 22:1 (tick 26), and in the next call gou_hadou_start sets 22:8, so the last 15 ticks of 22:1 never play; the shot is set on the first type 0x80 row of 22:8 (tick 29, counted 28). gou_hadou_beam then holds the fighter for timer0 = 40 calls (ticks 30 to 69) before 22:2 plays its 36 ticks, T = 104 and 103 counted ticks, so st 28 and rec 75. The model sums 22:1 whole (41) before 22:8 (st 44) and plays 22:8 once instead of the 40-call hold (rec 9 + 36 = 45). The routine run stops on the flash, whose row has cg_prm < 0. The beam's parts re-arm their hit while the fighter stays in 22:8, so the measured block (-8) belongs to a later hit than the model's first. (residual, `src/s_pl1e.c:2367-2370; src/s_pl1e.c:2381-2391; src/s_pl1e.c:2395-2401; src/s_pl1e.c:2410-2418; src/s_pl1e.c:2429-2441; src/s_pl1e.c:2447; src/shl1e_01.c:249-253; src/shl1e_01.c:340-352`) |

## open-special (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `1e:sp_kuujin:LK` | Akuma: Tenma Kuujinkyaku (LK) | act +5 | air, timers | Akuma's Tenma Kuujinkyaku LK holds still while cg_type is set (kuujin_move moves him only when it is clear), so the dive at DOT_Y(8) a call starts with the box row of 21:25 at call 13, and its END mark loops box 46 until pos.y reaches the floor, where kuujin_move sets 21:27, the 12 ticks of recovery measured. The time to the floor depends on the height of the jump, which the job sets with air:12: from that height the box lasts 11 ticks, and HK, which holds the same height until call 17, also takes 11. The routine run stops at kuujin_move's float compare against ground_y, so the row counts the box row of 21:25 once (6). (situational, `src/s_pl1e.c:2467-2575; src/pl_char.c:101-106; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/gen_movelists.py:796-813`) |
| `1e:sp_kuujin:HK` | Akuma: Tenma Kuujinkyaku (HK) | act +8 | air, timers | Akuma's Tenma Kuujinkyaku HK holds still while cg_type is set (kuujin_move moves him only when it is clear), so the dive at DOT_Y(8) a call starts with the box row of 21:26 at call 17, and its END mark loops box 46 until pos.y reaches the floor, where kuujin_move sets 21:28; kuujin_end steps its 12 ticks up to three times a call, the 4 of recovery measured. The time to the floor depends on the height of the jump, which the job sets with air:12: from that height the box lasts 11 ticks, as it does for LK. The routine run stops at kuujin_move's float compare against ground_y, so the row counts the box row of 21:26 once (3). (situational, `src/s_pl1e.c:2467-2575; src/pl_char.c:101-106; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/gen_movelists.py:796-813`) |

## recovery (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `1e:sp_jtatsumaki:LK` | Akuma: Tatsumaki Zankuukyaku in the air (LK) | rec +10 | air, timers | Akuma's Tatsumaki Zankuukyaku in the air keeps the jump's vertical speed and gravity (the init only adds to spd.x), spins a counted number of turns and ends on the floor, which the spin and the fall both test, and then plays Jump 1:3, 6 ticks, on the floor. So the move ends where the jump started by the job (air:12) reaches the floor: the measured totals are 40 ticks for both strengths (21 + 19 here), and the active time runs to the landing when the spin is still on. The routine run stops at jtatsumaki_init's branch on the jump's spd.x (line 1509), which it does not hold, so the row keeps the first animation's own 7/3/9 against the measured 7/15(6)/19. (situational, `src/s_pl1e.c:1498-1519; src/s_pl1e.c:1522-1546; src/s_pl1e.c:1549-1568; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/move_editor/frame_data.py:698-700`) |
| `1e:sp_jtatsumaki:HK` | Akuma: Tatsumaki Zankuukyaku in the air (HK) | rec -2 | air, timers | Akuma's Tatsumaki Zankuukyaku in the air keeps the jump's vertical speed and gravity (the init only adds to spd.x), spins a counted number of turns and ends on the floor, which the spin and the fall both test, and then plays Jump 1:3, 6 ticks, on the floor. So the move ends where the jump started by the job (air:12) reaches the floor: the measured totals are 40 ticks for both strengths (33 + 7 here), and the active time runs to the landing when the spin is still on. The routine run stops at jtatsumaki_init's branch on the jump's spd.x (line 1509), which it does not hold, so the row keeps the first animation's own 7/3/9 against the measured 7/27(9)/7. (situational, `src/s_pl1e.c:1498-1519; src/s_pl1e.c:1522-1546; src/s_pl1e.c:1549-1568; ports/port/training/training_measure_setup.c (tm_reset_and_setup, the air: token); tools/move_editor/frame_data.py:698-700`) |

## mixed (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `1e:cmd_6_hk` | Akuma: Hop Kick | st -2, rec +5, hit -5, blk -5 |  | 6+HK sets 20:1 with routine_2 = 1, and stand_kick_move steps the animation twice a call until the type frame 1 loads, so the 4-tick frame 0 lasts 2 calls and the box of frame 6 comes on tick 17, not 19. The type frame starts a hop (spd.y DOT_Y(3), acc.y -0.7533482) that nml_move advances each call; pl_land_y_ck sees the ground on the 19th update, tick 22, which sets 20:10 (6 ticks), and the fighter stands when it runs out on tick 28, so the recovery is ticks 19 to 27 = 9. The model plays 20:1 alone (frames 7 and 8, 4 ticks) and runs no routine for a command normal; the 5 extra recovery ticks take the advantages from +13/+8 to the measured +8/+3. (residual, `src/s_pl1e.c:530-539; src/s_pl1e.c:704-709; src/s_pl1e.c:810-821; src/s_pl1e.c:823-846; src/pl_act.c:1070-1076`) |
