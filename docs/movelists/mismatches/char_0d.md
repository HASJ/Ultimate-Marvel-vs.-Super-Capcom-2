# Computed versus measured mismatches: Hulk (0d)

7 move(s) where the in-game measurement differs from the computed frame data.

## Hulk (0d): Gamma Slam (LP) `sp_slam:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 16 |  |
| act | - | 1 |  |
| rec | 51 | 51 |  |
| hit | -21 | -9 | +12 |
| blk | -28 | -16 | +12 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `shl0d_01_slam_init:106 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl0d_01_slam_init:107 timer1 {'LP': 24, 'HP': 48}`
- code timer: `shl0d_01_slam_run:129 timer0 {'LP': 12, 'HP': 12}`

## Hulk (0d): Gamma Slam (HP) `sp_slam:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 26 | 26 |  |
| act | - | 1 |  |
| rec | 73 | 73 |  |
| hit | -43 | -31 | +12 |
| blk | -50 | -38 | +12 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl0d_01_slam_init:106 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl0d_01_slam_init:107 timer1 {'LP': 24, 'HP': 48}`
- code timer: `shl0d_01_slam_run:129 timer0 {'LP': 12, 'HP': 12}`

## Hulk (0d): Gamma Tornado (LP) `sp_tornado:LP`

Input `63214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 17 |  |
| act | 2 | 2 |  |
| rec | 23 | 23 |  |
| hit | Launch | KD |  |
| blk | -7 | -7 |  |
| vs air | Launch | KD |  |

Harness note: unblocked

## Hulk (0d): Gamma Tornado (HP) `sp_tornado:HP`

Input `63214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | 21 |  |
| act | 2 | 2 |  |
| rec | 37 | 37 |  |
| hit | Launch | KD |  |
| blk | -21 | -21 |  |
| vs air | Launch | KD |  |

Harness note: unblocked

## Hulk (0d): Gamma Crush `sp_crush:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | 5 | 35 | +30 |
| rec | - | - |  |
| hit | HKD | HKD |  |
| blk | - | -48 |  |
| vs air | HKD | HKD |  |
| vs downed | OTG | DM0 |  |

Harness note: far_clock,keep_rec
- code timer: `shl0d_00_atck_init:92 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl0d_00_atck_rise:126 timer1 {'LP': 1, 'HP': 1}`
- code timer: `shl0d_00_rock_wait:250 timer0 {'LP': 60, 'HP': 60}`
- code timer: `shl0d_00_trail_init:312 timer0 {'LP': 0, 'HP': 0}`
- code timer: `crush_jump:1832 timer0 {'LP': 24, 'HP': 24}`
- code timer: `crush_jump:1833 timer1 {'LP': 3, 'HP': 3}`
- code timer: `crush_rise:1847 timer1 {'LP': 0, 'HP': 0}`
- code timer: `crush_rise:1858 timer0 {'LP': 10, 'HP': 10}`
- code timer: `crush_fall:1933 timer0 {'LP': 16, 'HP': 16}`

## Hulk (0d): Gamma Wave `sp_wave:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 24 | 24 |  |
| act | - | 1 |  |
| rec | 59 | 59 |  |
| hit | KD | HKD |  |
| blk | -36 | -26 | +10 |
| vs air | KD | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl0d_01_wave_init:266 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl0d_01_wave_run:288 timer0 {'LP': 10, 'HP': 10}`

## Hulk (0d): Gamma Quake `sp_quake:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 7 | -10 |
| act | 4 | 14(5) |  |
| rec | 80 | 80 |  |
| hit | KD | KD |  |
| blk | -66 | +0 | +66 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `shl0d_02_quake_init:103 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl0d_02_quake_init:104 timer1 {'LK': 48, 'HK': 48}`
- code timer: `shl0d_02_quake_drop:128 timer0 {'LK': 3, 'HK': 3}`
