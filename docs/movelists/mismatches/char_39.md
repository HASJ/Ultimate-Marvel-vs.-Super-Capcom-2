# Computed versus measured mismatches: Wolverine (Bone) (39)

10 move(s) where the in-game measurement differs from the computed frame data.

## Wolverine (Bone) (39): Jump Down HK (high) `cmd_j_2hk`

Input `j.2HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | 2 | 9 | +7 |
| rec | - | 16 |  |
| hit | - | +24 |  |
| blk | - | +17 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Wolverine (Bone) (39): Drill Claw `cmd_hp_lk`

Input `HP+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 13 |  |
| act | - | 24 |  |
| rec | - | - |  |
| hit | - | Launch |  |
| blk | - | -30 |  |

Harness note: keep_rec

## Wolverine (Bone) (39): Tornado Claw (LP) `sp_tornado:LP`

Input `623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 11 | 23 | +12 |
| rec | - | 25 |  |
| hit | Launch | Launch |  |
| blk | - | -26 |  |
| vs air | Launch | Launch |  |
- code timer: `tornado_init:1321 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_init:1322 timer1 {'LP': 3, 'HP': 5}`
- code timer: `tornado_up:1389 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_keep:1409 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_sw_ck:1502 timer0 {'LP': 1, 'HP': 1}`

## Wolverine (Bone) (39): Tornado Claw (HP) `sp_tornado:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 11 | 25 | +14 |
| rec | - | 39 |  |
| hit | Launch | Launch |  |
| blk | - | -42 |  |
| vs air | Launch | Launch |  |
- code timer: `tornado_init:1321 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_init:1322 timer1 {'LP': 3, 'HP': 5}`
- code timer: `tornado_up:1389 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_keep:1409 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_sw_ck:1502 timer0 {'LP': 1, 'HP': 1}`

## Wolverine (Bone) (39): Berserker Barrage (LP) `sp_berserker:LP`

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
- code timer: `berserker_init:1827 timer0 {'LP': 4, 'HP': 8}`
- code timer: `berserker_init:1828 timer1 {'LP': 0, 'HP': 0}`
- code timer: `berserker_move:1892 timer0 {'LP': 1, 'HP': 1}`

## Wolverine (Bone) (39): Berserker Barrage (HP) `sp_berserker:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 8 |  |
| act | - | 1 |  |
| rec | 31 | 40 | +9 |
| hit | Launch | Launch |  |
| blk | -14 | -6 | +8 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `berserker_init:1827 timer0 {'LP': 4, 'HP': 8}`
- code timer: `berserker_init:1828 timer1 {'LP': 0, 'HP': 0}`
- code timer: `berserker_move:1892 timer0 {'LP': 1, 'HP': 1}`

## Wolverine (Bone) (39): Weapon X `sp_weapon_x:*`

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
- code timer: `weapon_x_float_init:2238 timer0 {'LP': 50, 'HP': 50}`

## Wolverine (Bone) (39): Berserker Barrage X `sp_berserker_x:*`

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
- code timer: `berserker_x_move_init:2379 timer0 {'LP': 17, 'HP': 17}`
- code timer: `berserker_x_move_init:2380 timer1 {'LP': 0, 'HP': 0}`

## Wolverine (Bone) (39): Tornado Claw (air) (LP) `sp_tornado_air:LP`

Input `air 623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 11 | 23 | +12 |
| rec | - | 33 |  |
| hit | Launch | Launch |  |
| blk | - | -35 |  |
| vs air | Launch | Launch |  |
- code timer: `tornado_init:1321 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_init:1322 timer1 {'LP': 3, 'HP': 5}`
- code timer: `tornado_up:1389 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_keep:1409 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_sw_ck:1502 timer0 {'LP': 1, 'HP': 1}`

## Wolverine (Bone) (39): Tornado Claw (air) (HP) `sp_tornado_air:HP`

Input `air 623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 11 | 25 | +14 |
| rec | - | 46 |  |
| hit | Launch | Launch |  |
| blk | - | -49 |  |
| vs air | Launch | Launch |  |
- code timer: `tornado_init:1321 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_init:1322 timer1 {'LP': 3, 'HP': 5}`
- code timer: `tornado_up:1389 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_keep:1409 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tornado_sw_ck:1502 timer0 {'LP': 1, 'HP': 1}`
