# Computed versus measured mismatches: Magneto (2c)

12 move(s) where the in-game measurement differs from the computed frame data.

## Magneto (2c): Stand HK `norm_5hk`

Input `5HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 20(18) | 20(18) |  |
| rec | 16 | 16 |  |
| hit | Launch | Launch |  |
| blk | -10 | -12 | -2 |
| vs air | Launch | Launch |  |

## Magneto (2c): Crouch HK `norm_2hk`

Input `2HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 12 | 35 | +23 |
| rec | - | 8 |  |
| hit | KD | KD |  |
| blk | - | -25 |  |
| vs downed | OTG | OTG |  |

## Magneto (2c): EM Disruptor (LP) `sp_disrupt:LP`

Input `41236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 5 |  |
| act | - | - |  |
| rec | - | - |  |
| hit | - | Launch |  |
| blk | - | -13 |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `sp_disrupt:710 cancel_timer {'LP': 16, 'HP': 16}`

## Magneto (2c): EM Disruptor (HP) `sp_disrupt:HP`

Input `41236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 12 |  |
| act | - | - |  |
| rec | - | - |  |
| hit | - | Launch |  |
| blk | - | -19 |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `sp_disrupt:710 cancel_timer {'LP': 16, 'HP': 16}`

## Magneto (2c): Hyper Grav `sp_grav:*`

Input `63214+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 25 | +15 |
| act | - | 1 |  |
| rec | 55 | 45 | -10 |
| hit | -44 | Launch |  |
| blk | -38 | -26 | +12 |
| vs air | Launch | Launch |  |
- code timer: `shl2c_03_start:170 timer0 {'LK': 32, 'HK': 32}`
- code timer: `shl2c_03_start:171 timer1 {'LK': 16, 'HK': 16}`
- code timer: `shl2c_03_fly:204 timer0 {'LK': 64, 'HK': 64}`
- code timer: `shl2c_03_fly:205 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl2c_03_fly:218 timer1 {'LK': 16, 'HK': 16}`
- code timer: `shl2c_03_hold:262 timer1 {'LK': 4, 'HK': 4}`
- code timer: `grav_move:778 timer1 {'LK': 60, 'HK': 60}`
- code timer: `grav_move:781 cancel_timer {'LK': 16, 'HK': 16}`

## Magneto (2c): Magnetic Blast `sp_jblast:*`

Input `air 896+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | - | 1 |  |
| rec | 40 | 40 |  |
| hit | - | -6 |  |
| blk | - | -13 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `sp_jblast:1066 cancel_timer {'LP': 16, 'HP': 16}`

## Magneto (2c): Magnetic Shockwave `sp_shock:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 24 | 24 |  |
| act | - | 1 |  |
| rec | 71 | 87 | +16 |
| hit | KD | HKD |  |
| blk | -46 | -51 | -5 |
| vs air | KD | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl2c_02_shock_wait:145 timer0 {'LP': 10, 'HP': 10}`
- code timer: `shl2c_02_shock_end:173 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shock_start:934 timer0 {'LP': 24, 'HP': 24}`
- code timer: `shock_start:935 timer1 {'LP': 0, 'HP': 0}`

## Magneto (2c): Magnetic Tempest `sp_tempest:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 36 | +21 |
| act | - | 1 |  |
| rec | 141 | 119 | -22 |
| hit | KD | KD |  |
| blk | -114 | +11 | +125 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `tempest_start:847 timer1 {'LK': 96, 'HK': 96}`
- code timer: `tempest_start:848 timer0 {'LK': 2, 'HK': 2}`
- code timer: `tempest_move:878 timer0 {'LK': 2, 'HK': 2}`

## Magneto (2c): EM Disruptor (air) (LP) `sp_disrupt_air:LP`

Input `air 41236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 5 |  |
| act | - | 1 |  |
| rec | - | 52 |  |
| hit | - | Launch |  |
| blk | - | -17 |  |
- code timer: `sp_disrupt:710 cancel_timer {'LP': 16, 'HP': 16}`

## Magneto (2c): EM Disruptor (air) (HP) `sp_disrupt_air:HP`

Input `air 41236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 12 |  |
| act | - | 1 |  |
| rec | - | 58 |  |
| hit | - | Launch |  |
| blk | - | -27 |  |
- code timer: `sp_disrupt:710 cancel_timer {'LP': 16, 'HP': 16}`

## Magneto (2c): Hyper Grav (air) `sp_grav_air:*`

Input `air 63214+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 25 | +15 |
| act | - | 1 |  |
| rec | 55 | 45 | -10 |
| hit | - | Launch |  |
| blk | - | -26 |  |
| vs air | Launch | Launch |  |
- code timer: `shl2c_03_start:170 timer0 {'LK': 32, 'HK': 32}`
- code timer: `shl2c_03_start:171 timer1 {'LK': 16, 'HK': 16}`
- code timer: `shl2c_03_fly:204 timer0 {'LK': 64, 'HK': 64}`
- code timer: `shl2c_03_fly:205 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl2c_03_fly:218 timer1 {'LK': 16, 'HK': 16}`
- code timer: `shl2c_03_hold:262 timer1 {'LK': 4, 'HK': 4}`
- code timer: `grav_move:778 timer1 {'LK': 60, 'HK': 60}`
- code timer: `grav_move:781 cancel_timer {'LK': 16, 'HK': 16}`

## Magneto (2c): Magnetic Tempest (air) `sp_tempest_air:*`

Input `air 236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 36 | +21 |
| act | - | 1 |  |
| rec | 141 | 119 | -22 |
| hit | KD | KD |  |
| blk | - | +11 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `tempest_start:847 timer1 {'LK': 96, 'HK': 96}`
- code timer: `tempest_start:848 timer0 {'LK': 2, 'HK': 2}`
- code timer: `tempest_move:878 timer0 {'LK': 2, 'HK': 2}`
