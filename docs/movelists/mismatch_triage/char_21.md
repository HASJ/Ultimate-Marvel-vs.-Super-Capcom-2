# Mismatch triage: Charlie (21)

## adv-special (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `21:sp_smr:LK` | Charlie: Somersault Shell (LK) | blk +15 |  |  |

## proj-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `21:sp_break:*` | Charlie: Sonic Break | st -1, rec +44, hit -5, blk +3 | st-1, timers | The shot's box shows one tick before the hit check sees it (lag 1, hit stop 0), now applied to the first hit. The shot re-arms its hit. With the measured recovery the block is 46 ticks and the hit 38 ticks after the measured hit tick; the two disagree, and the cause is not known. The effect run (entry 4.3c) gives the shot's last hit tick. The shot's states after entry 4.5b put the block one more tick away. (residual, `src/shl21_00.c:89,105,129,260,263`) |

## open-hyper (1)

| Row | Move | Deltas | Tags | Cause |
|-----|------|--------|------|-------|
| `21:sp_blitz:*` | Charlie: Crossfire Blitz | act -17 | timers | The measurement is the whiffed rush from the wide gap (note far_whiff); before, its active time was the cinematic of the hit (69). The rush has its box for 15 ticks and the model counts 32 box rows. The reason is not known. (residual, `ports/port/training/training_measure.c (tm_measure_job_passes, the far whiff pass)`) |
