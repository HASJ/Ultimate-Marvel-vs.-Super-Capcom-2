# Computed versus measured mismatches: Guile (02)

10 move(s) where the in-game measurement differs from the computed frame data.

## Guile (02): Back Light Kick `cmd_4_lk`

Input `4+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 6 | 6 |  |
| act | 7 | 7 |  |
| rec | 3 | 20 | +17 |
| hit | +15 | -2 | -17 |
| blk | +8 | -9 | -17 |
| vs air | Launch | Launch |  |

## Guile (02): Sonic Boom (LP) `sp_sonic:LP`

Input `[4]6+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 6 | 12 | +6 |
| act | - | 1 |  |
| rec | 28 | 22 | -6 |
| hit | +0 | +0 |  |
| blk | -7 | -7 |  |

Harness note: whiffed,unblocked

## Guile (02): Sonic Boom (HP) `sp_sonic:HP`

Input `[4]6+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 6 | 12 | +6 |
| act | - | 1 |  |
| rec | 28 | 22 | -6 |
| hit | +0 | +27 | +27 |
| blk | -7 | +21 | +28 |
| vs air | Launch | Launch |  |

## Guile (02): Somersault Kick (LK) `sp_smr:LK`

Input `[2]8+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 5(4) | 5(4) |  |
| rec | 42 | 42 |  |
| hit | Launch | Launch |  |
| blk | -26 | -18 | +8 |
| vs air | Launch | Launch |  |

## Guile (02): Somersault Kick (HK) `sp_smr:HK`

Input `[2]8+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 7(6) | 7(6) |  |
| rec | 56 | 56 |  |
| hit | Launch | Launch |  |
| blk | -42 | -45 | -3 |
| vs air | Launch | Launch |  |

## Guile (02): Somersault Kick (air) (LK) `sp_jsmr:LK`

Input `air 28+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 9 | -1 |
| act | 5(4) | 5(4) |  |
| rec | 11 | 11 |  |
| hit | Launch | Launch |  |
| blk | - | - |  |

Harness note: whiffed,unblocked,not_air
- code timer: `jsmr_init:1348 timer0 {'LK': 0, 'HK': 0}`

## Guile (02): Somersault Kick (air) (HK) `sp_jsmr:HK`

Input `air 28+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 7 | -1 |
| act | 7(6) | 7(6) |  |
| rec | 17 | 19 | +2 |
| hit | Launch | Launch |  |
| blk | - | - |  |

Harness note: whiffed,unblocked,not_air
- code timer: `jsmr_init:1348 timer0 {'LK': 0, 'HK': 0}`

## Guile (02): Somersault Strike `sp_strike:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 77(55) | 77(55) |  |
| rec | 49 | 49 |  |
| hit | HKD | HKD |  |
| blk | - | -61 |  |
| vs air | HKD | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff
- code timer: `strike_init:1457 timer0 {'LK': 0, 'HK': 0}`
- code timer: `strike_move:1506 timer0 {'LK': 0, 'HK': 0}`
- code timer: `strike_move:1514 timer0 {'LK': 0, 'HK': 0}`

## Guile (02): Sonic Hurricane `sp_hurricane:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | - | 1 |  |
| rec | 150 | 150 |  |
| hit | -9 | KD |  |
| blk | -16 | -18 | -2 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `shl02_01_init:93 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl02_01_init:102 timer0 {'LP': 130, 'HP': 130}`
- code timer: `shl02_01_move:142 timer0 {'LP': 2, 'HP': 2}`
- code timer: `shl02_01_move:157 timer1 {'LP': 0, 'HP': 0}`
- code timer: `hurricane_init:1652 timer0 {'LP': 0, 'HP': 0}`

## Guile (02): Crossfire Assault (air) `sp_crossfire:*`

Input `air 236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 24 | 24 |  |
| act | 30 | 10 | -20 |
| rec | - | 24 |  |
| hit | DM5 | HKD |  |
| blk | - | -20 |  |

Harness note: air_low
- code timer: `crossfire_init:1840 timer0 {'LK': 16, 'HK': 16}`
- code timer: `crossfire_dash:1891 timer0 {'LK': 1, 'HK': 1}`
- code timer: `crossfire_kick_init:2023 timer0 {'LK': 0, 'HK': 0}`
- code timer: `crossfire_kick_jump:2080 timer0 {'LK': 1, 'HK': 1}`
