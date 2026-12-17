# Mismatch triage: Juggernaut (29)

## chain (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `29:norm_5mk` | Juggernaut: Stand MK | hit +8, blk +8 |  | After the chain job's 5LK hit pushes Juggernaut back, the 5MK's first box (box 37, eight ticks) falls short of the dummy, and box 38 hits on the ninth active tick: eight ticks more advantage on hit and on block than the model, which counts from the first active tick. (situational, `ports/port/training/training_measure_input.c (tm_chain_press, tm_chain_out) and training_measure.c (tm_run_pass); PL29_DAT.BIN animation 8:1 rows t6 (box 37, 8 ticks) and t14 (box 38)`) |

## adv-special (4)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `29:sp_quake:LP` | Juggernaut: Earthquake Punch (LP) | hit +35, blk +9 | timers | The close hit pass takes the first fighter hit, then two separate rock contacts while Juggernaut remains in recovery. The last rock keeps P2 in hitstun until six ticks after Juggernaut can act, while the model's body-hit clock gives -29. On block the body hit touches four ticks after its first box, and P2 remains in hitstop alone for five ticks, giving nine more frames than -36. (situational, `src/s_pl29.c:773-789; src/shl29_00.c:96-106; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9d/trace-29.txt:169,262,278,305-311,342,358,398-415,433,460`) |
| `29:sp_quake:HP` | Juggernaut: Earthquake Punch (HP) | hit +17, blk +7 | timers | The close hit pass takes another rock hit while the fighter has no body box and keeps recovering. P2 leaves hitstun at tick 84 and Juggernaut acts at 104, yielding -20 instead of the body-only -37. The block contacts two ticks after the first body box and P2 remains in hitstop alone for five ticks, giving -37 instead of -44. (situational, `src/s_pl29.c:773-789; src/shl29_00.c:96-106; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9d/trace-29.txt:637,720,753,773,808,816,856-873,891,928`) |
| `29:sp_punch:LP` | Juggernaut: Juggernaut Punch (LP) | blk +8 |  | The model puts the block on the first boxed tick of animation 21:8. At the harness spacing the first box is at trace tick 32 and the first block is at tick 40. The eight later ticks leave eight fewer ticks of Juggernaut's move after contact, giving -26 instead of -34. (situational, `src/s_pl29.c:1040-1075; src/hit.c:230; tools/move_editor/frame_data.py:1154-1171; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9d/trace-29.txt:1346,1378,1462,1488`) |
| `29:sp_punch:HP` | Juggernaut: Juggernaut Punch (HP) | blk +5 |  | The model puts the block on the first boxed tick of animation 21:10. In the close pass the box appears at trace tick 41 and the block starts at tick 46. The five later ticks reduce Juggernaut's remaining move time by five, giving -48 instead of -53. (situational, `src/s_pl29.c:1040-1075; src/hit.c:230; tools/move_editor/frame_data.py:1154-1171; .superpowers/sdd/2026-11-24-movelist-mismatch-fixes/traces-9d/trace-29.txt:2187,2207,2291,2339`) |

## open-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `29:sp_headcrush:*` | Juggernaut: Juggernaut Headcrush | act +33 | timers | The model's 6 active frames are not the whole charge. The charge runs until it has hit three times (up to seven with presses), a wall stops it before the first hit, or 80 ticks pass, then the finishing hit plays; it reaches P2 from every gap, so the harness reads the contact pass on the move's own clock (setup token contact_move): first box at 6, last box at 44 from the close gap with no extra presses (39 active), and 44 frames after the last box, the same from all three gaps. The active span grows with the gap and with each extra hit. (situational, `src/s_pl29.c:837,881,885-938; ports/port/training/training_measure.c (tm_contact_move, tm_measure_job_passes)`) |
