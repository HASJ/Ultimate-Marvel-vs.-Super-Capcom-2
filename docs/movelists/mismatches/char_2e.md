# Computed versus measured mismatches: War Machine (2e)

12 move(s) where the in-game measurement differs from the computed frame data.

## War Machine (2e): Crouch HK `norm_2hk`

Input `2HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | 3 | 3 |  |
| rec | 34 | 34 |  |
| hit | Launch | Launch |  |
| blk | -16 | -14 | +2 |
| vs air | Launch | Launch |  |

## War Machine (2e): Smart Bomb `cmd_hp_lk`

Input `HP+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 60 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack

## War Machine (2e): Repulsor Blast (LP) `sp_repulsor:LP`

Input `63214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 68(18) | 68(18) |  |
| rec | 18 | 18 |  |
| hit | KD | KD |  |
| blk | -3 | -40 | -37 |
| vs air | KD | KD |  |
- code timer: `repulsor_init:1653 timer0 {'LP': 4, 'HP': 4}`
- code timer: `repulsor_init:1654 timer1 {'LP': 8, 'HP': 12}`
- code timer: `repulsor_shot:1674 timer1 {'LP': 8, 'HP': 12}`
- code timer: `repulsor_shot:1677 timer0 {'LP': 40, 'HP': 40}`

## War Machine (2e): Repulsor Blast (HP) `sp_repulsor:HP`

Input `63214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 81(21) | 81(21) |  |
| rec | 21 | 21 |  |
| hit | KD | KD |  |
| blk | -6 | -46 | -40 |
| vs air | KD | KD |  |
- code timer: `repulsor_init:1653 timer0 {'LP': 4, 'HP': 4}`
- code timer: `repulsor_init:1654 timer1 {'LP': 8, 'HP': 12}`
- code timer: `repulsor_shot:1674 timer1 {'LP': 8, 'HP': 12}`
- code timer: `repulsor_shot:1677 timer0 {'LP': 40, 'HP': 40}`

## War Machine (2e): Shoulder Cannon (LP) `sp_cannon:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | - | 1 |  |
| rec | 37 | 37 |  |
| hit | +4 | +1 | -3 |
| blk | +3 | +3 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit,unblocked
- code timer: `cannon_move:1428 timer0 {'LP': 0, 'HP': 0}`
- code timer: `cannon_move:1429 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `cannon_shot:1441 timer0 {'LP': 3, 'HP': 3}`
- code timer: `cannon_air_init:1488 timer1 {'LP': 0, 'HP': 0}`
- code timer: `cannon_air_move:1500 timer0 {'LP': 0, 'HP': 0}`
- code timer: `cannon_air_move:1501 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `cannon_air_shot:1512 timer0 {'LP': 3, 'HP': 3}`

## War Machine (2e): Shoulder Cannon (HP) `sp_cannon:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | - | 1 |  |
| rec | 54 | 54 |  |
| hit | +0 | -8 | -8 |
| blk | -1 | -1 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit,unblocked
- code timer: `cannon_move:1428 timer0 {'LP': 0, 'HP': 0}`
- code timer: `cannon_move:1429 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `cannon_shot:1441 timer0 {'LP': 3, 'HP': 3}`
- code timer: `cannon_air_init:1488 timer1 {'LP': 0, 'HP': 0}`
- code timer: `cannon_air_move:1500 timer0 {'LP': 0, 'HP': 0}`
- code timer: `cannon_air_move:1501 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `cannon_air_shot:1512 timer0 {'LP': 3, 'HP': 3}`

## War Machine (2e): Shoulder Cannon, crouching (LK) `sp_ccannon:LK`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | - | 1 |  |
| rec | 45 | 45 |  |
| hit | -4 | -5 | -1 |
| blk | -5 | -7 | -2 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `ccannon_move:1596 timer0 {'LK': 0, 'HK': 0}`
- code timer: `ccannon_move:1597 cancel_timer {'LK': 16, 'HK': 16}`
- code timer: `ccannon_shot:1607 timer0 {'LK': 3, 'HK': 3}`

## War Machine (2e): Shoulder Cannon, crouching (HK) `sp_ccannon:HK`

Input `236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 17 |  |
| act | - | 1 |  |
| rec | 58 | 58 |  |
| hit | -4 | -11 | -7 |
| blk | -5 | -12 | -7 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `ccannon_move:1596 timer0 {'LK': 0, 'HK': 0}`
- code timer: `ccannon_move:1597 cancel_timer {'LK': 16, 'HK': 16}`
- code timer: `ccannon_shot:1607 timer0 {'LK': 3, 'HK': 3}`

## War Machine (2e): Proton Cannon `sp_proton:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 29 | 29 |  |
| act | - | 1 |  |
| rec | 199 | 199 |  |
| hit | Launch | KD |  |
| blk | -45 | -33 | +12 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl2e_06_head_init:95 timer0 {'LP': 4, 'HP': 4}`
- code timer: `shl2e_06_wait:131 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl2e_06_fire:141 timer0 {'LP': 2, 'HP': 2}`
- code timer: `proton_shot:1961 timer0 {'LP': 120, 'HP': 120}`
- code timer: `proton_shot:1962 timer1 {'LP': 0, 'HP': 0}`
- code timer: `proton_hold:1983 timer0 {'LP': 10, 'HP': 10}`

## War Machine (2e): War Destroyer `sp_destroyer:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 20 | 20 |  |
| act | - | 1 |  |
| rec | 138 | 138 |  |
| hit | KD | KD |  |
| blk | -22 | -22 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `pls2e_00_appear_init:94 timer0 {'*': 60}`
- code timer: `pls2e_00_appear_start:113 timer0 {'*': 16}`
- code timer: `pls2e_00_appear_up:128 timer0 {'*': 16}`
- code timer: `pls2e_00_appear_up_next:144 timer0 {'*': 30}`
- code timer: `pls2e_00_appear_ground_init:207 timer0 {'*': 60}`
- code timer: `destroyer_move:2058 timer0 {'*': 48}`
- code timer: `destroyer_shot:2084 timer0 {'*': 64}`

## War Machine (2e): Shoulder Cannon (air) (LP) `sp_cannon_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | - | 1 |  |
| rec | 45 | 45 |  |
| hit | - | -8 |  |
| blk | - | - |  |
| vs air | Launch | Launch |  |

Harness note: unblocked,air_low
- code timer: `cannon_move:1428 timer0 {'LP': 0, 'HP': 0}`
- code timer: `cannon_move:1429 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `cannon_shot:1441 timer0 {'LP': 3, 'HP': 3}`
- code timer: `cannon_air_init:1488 timer1 {'LP': 0, 'HP': 0}`
- code timer: `cannon_air_move:1500 timer0 {'LP': 0, 'HP': 0}`
- code timer: `cannon_air_move:1501 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `cannon_air_shot:1512 timer0 {'LP': 3, 'HP': 3}`

## War Machine (2e): Shoulder Cannon (air) (HP) `sp_cannon_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | 21 |  |
| act | - | 1 |  |
| rec | 58 | 58 |  |
| hit | - | -13 |  |
| blk | - | - |  |
| vs air | Launch | Launch |  |

Harness note: unblocked,air_low
- code timer: `cannon_move:1428 timer0 {'LP': 0, 'HP': 0}`
- code timer: `cannon_move:1429 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `cannon_shot:1441 timer0 {'LP': 3, 'HP': 3}`
- code timer: `cannon_air_init:1488 timer1 {'LP': 0, 'HP': 0}`
- code timer: `cannon_air_move:1500 timer0 {'LP': 0, 'HP': 0}`
- code timer: `cannon_air_move:1501 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `cannon_air_shot:1512 timer0 {'LP': 3, 'HP': 3}`
