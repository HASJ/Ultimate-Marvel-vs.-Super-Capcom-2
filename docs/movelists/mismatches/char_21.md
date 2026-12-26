# Computed versus measured mismatches: Charlie (21)

5 move(s) where the in-game measurement differs from the computed frame data.

## Charlie (21): Sonic Boom `sp_sonic:*`

Input `[4]6+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | - | 1 |  |
| rec | 29 | 29 |  |
| hit | -1 | -1 |  |
| blk | -8 | -8 |  |

Harness note: whiffed,unblocked

## Charlie (21): Somersault Shell (LK) `sp_smr:LK`

Input `[2]8+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 15 | 15 |  |
| rec | 42 | 42 |  |
| hit | Launch | Launch |  |
| blk | -39 | -24 | +15 |
| vs air | Launch | Launch |  |

## Charlie (21): Sonic Break `sp_break:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 34 | 33 | -1 |
| act | - | 1 |  |
| rec | 11 | 55 | +44 |
| hit | +13 | +8 | -5 |
| blk | +6 | +9 | +3 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `break_init:1255 timer0 {'LP': 0, 'HP': 0}`
- code timer: `break_init:1256 timer1 {'LP': 2, 'HP': 2}`
- code timer: `break_move:1321 timer0 {'LP': 1, 'HP': 1}`

## Charlie (21): Somersault Justice `sp_justice:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 77(52) | 77(52) |  |
| rec | 49 | 49 |  |
| hit | KD | KD |  |
| blk | - | -61 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff
- code timer: `justice_init:1385 timer0 {'LK': 0, 'HK': 0}`
- code timer: `justice_move:1434 timer0 {'LK': 0, 'HK': 0}`
- code timer: `justice_move:1442 timer0 {'LK': 0, 'HK': 0}`

## Charlie (21): Crossfire Blitz `sp_blitz:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 23 | 23 |  |
| act | 32 | 15 | -17 |
| rec | - | 20 |  |
| hit | DM5 | HKD |  |
| blk | - | -3 |  |

Harness note: far_whiff
- code timer: `blitz_init:1574 timer0 {'LK': 16, 'HK': 16}`
- code timer: `blitz_dash:1626 timer0 {'LK': 1, 'HK': 1}`
