# Computed versus measured mismatches: Wolverine (07)

9 move(s) where the in-game measurement differs from the computed frame data.

## Wolverine (07): Jump Down HK (high) `cmd_j_2hk`

Input `j.2HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 8 |  |
| act | 4 | 13 | +9 |
| rec | - | 16 |  |
| hit | - | +24 |  |
| blk | - | +17 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Wolverine (07): Tornado Claw (LP) `sp_tornado:LP`

Input `623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 11 | 23 | +12 |
| rec | - | 25 |  |
| hit | Launch | Launch |  |
| blk | - | -26 |  |
| vs air | Launch | Launch |  |
- code timer: `tornado_init:1352 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_init:1353 timer1 {'LP': 3, 'HP': 5}`
- code timer: `tornado_up:1415 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_keep:1435 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_sw_ck:1528 timer0 {'LP': 1, 'HP': 1}`

## Wolverine (07): Tornado Claw (HP) `sp_tornado:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 11 | 25 | +14 |
| rec | - | 39 |  |
| hit | Launch | Launch |  |
| blk | - | -42 |  |
| vs air | Launch | Launch |  |
- code timer: `tornado_init:1352 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_init:1353 timer1 {'LP': 3, 'HP': 5}`
- code timer: `tornado_up:1415 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_keep:1435 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_sw_ck:1528 timer0 {'LP': 1, 'HP': 1}`

## Wolverine (07): Berserker Barrage (LP) `sp_barrage:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 8 |  |
| act | - | 1 |  |
| rec | 28 | 34 | +6 |
| hit | Launch | Launch |  |
| blk | -11 | -3 | +8 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `barrage_init:1858 timer0 {'LP': 4, 'HP': 8}`
- code timer: `barrage_init:1859 timer1 {'LP': 0, 'HP': 0}`
- code timer: `barrage_move:1923 timer0 {'LP': 1, 'HP': 1}`

## Wolverine (07): Berserker Barrage (HP) `sp_barrage:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 16 |  |
| act | - | 1 |  |
| rec | 40 | 49 | +9 |
| hit | Launch | Launch |  |
| blk | -23 | -15 | +8 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `barrage_init:1858 timer0 {'LP': 4, 'HP': 8}`
- code timer: `barrage_init:1859 timer1 {'LP': 0, 'HP': 0}`
- code timer: `barrage_move:1923 timer0 {'LP': 1, 'HP': 1}`

## Wolverine (07): Weapon X `sp_weapon_x:*`

Input `623+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 40 | 40 |  |
| act | 12 | 12 |  |
| rec | - | - |  |
| hit | - | HKD |  |
| blk | - | -9 |  |
| vs air | Launch | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `weapon_x_float_init:2269 timer0 {'LP': 50, 'HP': 50}`

## Wolverine (07): Berserker Barrage X `sp_barrage_x:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 74 | +52 |
| act | 4 | 4 |  |
| rec | 52 | 52 |  |
| hit | -31 | HKD |  |
| blk | -38 | -38 |  |
| vs air | Launch | HKD |  |
| vs downed | OTG | DM0 |  |

Harness note: far_clock,keep_rec
- code timer: `barrage_x_move_init:2413 timer0 {'LP': 17, 'HP': 17}`
- code timer: `barrage_x_move_init:2414 timer1 {'LP': 0, 'HP': 0}`

## Wolverine (07): Fatal Claw `sp_fatal:*`

Input `623+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 28 | +16 |
| act | - | 1 |  |
| rec | 36 | 107 | +71 |
| hit | KD | KD |  |
| blk | -13 | -38 | -25 |
| vs air | KD | KD |  |
- code timer: `shl07_02_init:71 timer0 {'LK': 4, 'HK': 4}`
- code timer: `shl07_02_move:102 timer1 {'LK': 1, 'HK': 1}`
- code timer: `fatal_wait:2547 timer0 {'LK': 8, 'HK': 8}`
- code timer: `fatal_wait:2548 timer1 {'LK': 0, 'HK': 0}`

## Wolverine (07): Fatal Claw (air) `sp_fatal_air:*`

Input `air 623+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 38 | +30 |
| act | - | 1 |  |
| rec | 14 | 105 | +91 |
| hit | KD | KD |  |
| blk | - | -22 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `shl07_02_init:71 timer0 {'LK': 4, 'HK': 4}`
- code timer: `shl07_02_move:102 timer1 {'LK': 1, 'HK': 1}`
- code timer: `fatal_wait:2547 timer0 {'LK': 8, 'HK': 8}`
- code timer: `fatal_wait:2548 timer1 {'LK': 0, 'HK': 0}`
