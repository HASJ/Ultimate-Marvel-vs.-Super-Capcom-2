# Computed versus measured mismatches: Omega Red (30)

9 move(s) where the in-game measurement differs from the computed frame data.

## Omega Red (30): Crouch HP `norm_2hp`

Input `2HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | 36 | 36 |  |
| rec | 3 | 3 |  |
| hit | +16 | +4 | -12 |
| blk | +9 | -3 | -12 |
| vs air | Launch | Launch |  |

## Omega Red (30): Carbonadium Coil (LP) `sp_coil:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 1 | 23 | +22 |
| act | - | - |  |
| rec | - | - |  |
| hit | - | Launch |  |
| blk | - | -10 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `pls30_00_init:88 timer0 {'LP': 0, 'HP': 0}`
- code timer: `pls30_00_move:110 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl30_01_hit:759 timer0 {'LP': 45, 'HP': 45}`
- code timer: `shl30_01_head_drain_set:1356 timer0 {'LP': 60, 'HP': 60}`
- code timer: `shl30_01_head_drain_set:1368 timer0 {'LP': 2, 'HP': 2}`
- code timer: `shl30_01_head_drain_set:1369 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl30_01_head_drain:1422 timer0 {'LP': -1, 'HP': -1}`
- code timer: `shl30_01_head_drain:1436 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl30_01_head_drain:1437 timer1 {'LP': 0, 'HP': 0}`

## Omega Red (30): Carbonadium Coil (HP) `sp_coil:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 1 | 23 | +22 |
| act | - | 4 |  |
| rec | - | 72 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed,unblocked
- code timer: `pls30_00_init:88 timer0 {'LP': 0, 'HP': 0}`
- code timer: `pls30_00_move:110 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl30_01_hit:759 timer0 {'LP': 45, 'HP': 45}`
- code timer: `shl30_01_head_drain_set:1356 timer0 {'LP': 60, 'HP': 60}`
- code timer: `shl30_01_head_drain_set:1368 timer0 {'LP': 2, 'HP': 2}`
- code timer: `shl30_01_head_drain_set:1369 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl30_01_head_drain:1422 timer0 {'LP': -1, 'HP': -1}`
- code timer: `shl30_01_head_drain:1436 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl30_01_head_drain:1437 timer1 {'LP': 0, 'HP': 0}`

## Omega Red (30): Kuuchuu Carbonadium Coil (LK) `sp_jcoil:LK`

Input `air 236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 1 | 16 | +15 |
| act | - | 4 |  |
| rec | - | 55 |  |
| hit | - | Launch |  |
| blk | - | - |  |
| vs air | Launch | Launch |  |

Harness note: unblocked,air_low,not_air
- code timer: `pls30_00_init:88 timer0 {'LK': 0, 'HK': 0}`
- code timer: `pls30_00_move:110 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_01_hit:759 timer0 {'LK': 45, 'HK': 45}`
- code timer: `shl30_01_head_drain_set:1356 timer0 {'LK': 60, 'HK': 60}`
- code timer: `shl30_01_head_drain_set:1368 timer0 {'LK': 2, 'HK': 2}`
- code timer: `shl30_01_head_drain_set:1369 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl30_01_head_drain:1422 timer0 {'LK': -1, 'HK': -1}`
- code timer: `shl30_01_head_drain:1436 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl30_01_head_drain:1437 timer1 {'LK': 0, 'HK': 0}`

## Omega Red (30): Kuuchuu Carbonadium Coil (HK) `sp_jcoil:HK`

Input `air 236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 1 | 16 | +15 |
| act | - | 4 |  |
| rec | - | 56 |  |
| hit | - | -12 |  |
| blk | - | - |  |

Harness note: far_whiff,unblocked,air_low,not_air
- code timer: `pls30_00_init:88 timer0 {'LK': 0, 'HK': 0}`
- code timer: `pls30_00_move:110 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_01_hit:759 timer0 {'LK': 45, 'HK': 45}`
- code timer: `shl30_01_head_drain_set:1356 timer0 {'LK': 60, 'HK': 60}`
- code timer: `shl30_01_head_drain_set:1368 timer0 {'LK': 2, 'HK': 2}`
- code timer: `shl30_01_head_drain_set:1369 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl30_01_head_drain:1422 timer0 {'LK': -1, 'HK': -1}`
- code timer: `shl30_01_head_drain:1436 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl30_01_head_drain:1437 timer1 {'LK': 0, 'HK': 0}`

## Omega Red (30): Omega Strike (LK) `sp_strike:LK`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | 40 | 40 |  |
| rec | - | - |  |
| hit | Launch | Launch |  |
| blk | - | -10 |  |
| vs air | Launch | Launch |  |

Harness note: far_clock,keep_rec
- code timer: `shl30_03_move:198 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl30_03_head_move:227 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_head_move:230 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_head_out:266 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_head_out:271 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_head_wind:312 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_head_wind:317 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_part_move:345 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_part_out:386 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_part_out:392 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_part_wind:434 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_part_wind:440 timer0 {'LK': 1, 'HK': 1}`

## Omega Red (30): Omega Strike (HK) `sp_strike:HK`

Input `236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | 40 | 40 |  |
| rec | - | 11 |  |
| hit | Launch | Launch |  |
| blk | - | +4 |  |
| vs air | Launch | Launch |  |
- code timer: `shl30_03_move:198 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl30_03_head_move:227 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_head_move:230 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_head_out:266 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_head_out:271 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_head_wind:312 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_head_wind:317 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_part_move:345 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_part_out:386 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_part_out:392 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_part_wind:434 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl30_03_part_wind:440 timer0 {'LK': 1, 'HK': 1}`

## Omega Red (30): Omega Destroyer `sp_destroyer:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 34 |  |
| act | - | - |  |
| rec | - | - |  |
| hit | - | KD |  |
| blk | - | -37 |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec

## Omega Red (30): Omega Destroyer in the air `sp_jdestroyer:*`

Input `air 214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 23 | 23 |  |
| act | 16 | 16 |  |
| rec | 12 | 12 |  |
| hit | DM6 | KD |  |
| blk | - | +5 |  |

Harness note: air_low
- code timer: `pls30_00_init:88 timer0 {'LP': 0, 'HP': 0}`
- code timer: `pls30_00_move:110 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl30_01_hit:759 timer0 {'LP': 45, 'HP': 45}`
- code timer: `shl30_01_head_drain_set:1356 timer0 {'LP': 60, 'HP': 60}`
- code timer: `shl30_01_head_drain_set:1368 timer0 {'LP': 2, 'HP': 2}`
- code timer: `shl30_01_head_drain_set:1369 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl30_01_head_drain:1422 timer0 {'LP': -1, 'HP': -1}`
- code timer: `shl30_01_head_drain:1436 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl30_01_head_drain:1437 timer1 {'LP': 0, 'HP': 0}`
- code timer: `jdestroyer_dash_start:1888 timer0 {'LP': 16, 'HP': 16}`
