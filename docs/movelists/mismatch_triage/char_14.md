# Mismatch triage: SonSon (14)

## adv-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `14:sp_seiten:LP` | SonSon: Seiten Rengeki (LP) | blk +1 | timers |  |

## proj-spawn (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `14:sp_shienbu:*` | SonSon: Shienbu | st +8, rec -8, hit +15, blk +15 | timers | The ground row no longer sums the air start's animation, which covered a gap by accident: the startup of the ground start is not derived yet (unit R3, cause A). (residual, `src/s_pl14.c:1340`) |

## proj-hyper (2)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `14:sp_tenchi:*` | SonSon: Tenchi Tsuukan | st +12, rec +80, blk -41 | timers | The ground row no longer sums the air start's animation, which covered a gap by accident: the ground start's stages are not timed (entry 4.3, unit R4). (residual, `src/s_pl14.c:1641,1667`) |
| `14:sp_pow:*` | SonSon: Pow (ride the effect) | rec +100, blk +144 | timers | SonSon's Pow fires a bubble (shl14_02) and then waits in pow_ride_ck, which stands her up as soon as the bubble is gone and starts the ride only on the bubble's later routines (s_pl14.c:1882-1887). The bubble takes the opponent through pl_sp_catch_ck on a hit and otherwise flies on until it leaves the screen (shl14_02_fly, shl14_02.c). So the busy time depends on the pass: 334 ticks in the hit pass, 99 in the block pass and 374 in the far pass (trace-14.txt lines 1075, 1299 and 558). The measured rec 313 is the hit pass's and the measured -45 is the block pass's, where the defender leaves block stun on line 1252 and SonSon is free on line 1297; the model has one busy time for every pass (rec 213), so it cannot give both. (residual, `src/s_pl14.c:1875-1888; src/shl14_02.c (shl14_02_fly); handoff/trace-14.txt line 558; handoff/trace-14.txt line 1075; handoff/trace-14.txt line 1252; handoff/trace-14.txt line 1297; handoff/trace-14.txt line 1299`) |

## open-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `14:sp_enou:*` | SonSon: En'Ou (giant monkey) | st +1, act +22 | timers | The static prefix uses 22 ticks for 22:54 and 24 for 22:63, making the first box tick 47. En'Ou starts the freeze on entry, so 22:54 contributes 21 counted ticks, and the growth routine keeps 22:63 for 26 ticks until the scale exceeds one, making the first box tick 48. The same routine holds 22:55 for 30 ticks by timer even though the data lists an eight-tick looping animation. enou_grow_end sets phase 1 and returns, so enou_wait first reads input on the tick after the phase entry, two ticks after the last boxed tick, and the measured recovery is 1 with block -13. (residual, `data/char_14.c:2644-2660,2709-2715; src/s_pl14.c:2148-2171,2200-2249,2273-2279; tools/move_editor/frame_data.py:694-702; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9d/trace-14-new.txt:78,144-145,169-171,321,602; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9d/trace-14-fix3.txt:448-451,1406,1466-1471`) |

## recovery (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `14:sp_fuusetsu:*` | SonSon: Fuusetsu Zan | rec +24, hit -31, blk -31 | timers | SonSon's Fuusetsu Zan plays 21:2 until timer0 runs out (24 frames, plus 2 for each mash sw_renda_ck sees in the first 30 calls), then sets 21:3, 26 ticks with no attack box, and fuusetsu_end calls pl_stand_ret when it ends. The routine run stops at the sw_renda_ck call (line 1432), which it does not model, so the row keeps 21:2 whole, 54(28) active, and its own recovery of 2; the model appends no later state to an attack's recovery. In the game the recovery is 21:3's 26 ticks after the cut, as measured; the cut itself, and so the measured active time of 41(17), depends on the presses the job's eight LP give, which this entry does not count. (residual, `src/s_pl14.c:1389-1414; src/s_pl14.c:1420-1440; src/s_pl14.c:1443-1453; tools/move_editor/frame_data.py:698-700`) |
