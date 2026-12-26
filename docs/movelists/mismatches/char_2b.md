# Computed versus measured mismatches: Sabretooth (2b)

5 move(s) where the in-game measurement differs from the computed frame data.

## Sabretooth (2b): Stand LP `norm_5lp`

Input `5LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 5 |  |
| act | 11(4) | 11(4) |  |
| rec | 8 | 8 |  |
| hit | +4 | +4 |  |
| blk | +3 | -6 | -9 |
| vs air | Launch | Launch |  |

## Sabretooth (2b): Wild Fang `sp_fang:*`

Input `63214+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 17 |  |
| act | 28 | 28 |  |
| rec | 16 | 16 |  |
| hit | -19 | HKD |  |
| blk | - | -20 |  |
| vs air | Launch | HKD |  |

## Sabretooth (2b): Berserker Claw X `sp_clawx:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 34 | 34 |  |
| act | 11 | 101(37) |  |
| rec | 35 | 35 |  |
| hit | DM5 | KD |  |
| blk | -28 | -28 |  |

Harness note: far_clock,keep_rec
- code timer: `clawx_ready:1406 timer0 {'LP': 20, 'HP': 20}`
- code timer: `clawx_ready:1407 timer1 {'LP': 0, 'HP': 0}`
- code timer: `clawx_hit:1507 timer0 {'LP': 20, 'HP': 20}`

## Sabretooth (2b): Hyper Birdie `sp_hbirdie:*`

Input `63214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | 49 | +28 |
| act | - | 1 |  |
| rec | 26 | 181 | +155 |
| hit | -2 | -20 | -18 |
| blk | -3 | -25 | -22 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl2b_01_init:86 timer0 {'LK': 20, 'HK': 20}`
- code timer: `shl2b_00_move:100 timer0 {'LK': 3, 'HK': 3}`
- code timer: `shl2b_00_move:101 timer1 {'LK': 0, 'HK': 1}`
- code timer: `shl2b_00_move:105 timer0 {'LK': 32, 'HK': 32}`

## Sabretooth (2b): Weapon X Rush `sp_weapon:*`

Input `623+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 35 | 35 |  |
| act | 31 | 31 |  |
| rec | 23 | 23 |  |
| hit | DM5 | KD |  |
| blk | - | -25 |  |

Harness note: far_whiff
- code timer: `weapon_drag:1880 timer0 {'LP': 50, 'HP': 50}`
- code timer: `weapon_dash:1901 timer0 {'LP': 8, 'HP': 8}`
