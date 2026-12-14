# Computed versus measured mismatches: Roll (1d)

12 move(s) where the in-game measurement differs from the computed frame data.

## Roll (1d): Roll Buster `sp_buster:*`

Input `236+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 14 |  |
| act | - | 1 |  |
| rec | - | 49 |  |
| hit | - | -19 |  |
| blk | - | -26 |  |

Harness note: st_from_hit

## Roll (1d): Flowers `sp_flower:*`

Input `623+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 6 |  |
| act | - | 1 |  |
| rec | - | 43 |  |
| hit | - | +7 |  |
| blk | - | - |  |

Harness note: unblocked

## Roll (1d): Weapon Activation (LP) `sp_item:LP`

Input `214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 41 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `shl1c_04_a_init:104 timer0 {'LP': 300, 'HP': 300}`
- code timer: `shl1c_04_a_hold:185 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl1c_02_a_wait:207 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl1c_02_a_fly:248 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl1c_02_a_out:285 timer0 {'LP': 7, 'HP': 7}`
- code timer: `shl1c_02_chain:349 timer1 {'LP': 0, 'HP': 0}`

## Roll (1d): Weapon Activation (HP) `sp_item:HP`

Input `214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 41 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `shl1c_04_a_init:104 timer0 {'LP': 300, 'HP': 300}`
- code timer: `shl1c_04_a_hold:185 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl1c_02_a_wait:207 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl1c_02_a_fly:248 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl1c_02_a_out:285 timer0 {'LP': 7, 'HP': 7}`
- code timer: `shl1c_02_chain:349 timer1 {'LP': 0, 'HP': 0}`

## Roll (1d): Rush Drill `sp_drill:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 67 |  |
| act | - | 1 |  |
| rec | - | 0 |  |
| hit | - | +20 |  |
| blk | - | +18 |  |
- code timer: `shl1c_07_init:92 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl1c_07_drill:186 timer1 {'LK': 2, 'HK': 2}`
- code timer: `shl1c_07_drill:195 timer1 {'LK': 2, 'HK': 2}`
- code timer: `shl1c_07_bob:426 timer0 {'LK': 15, 'HK': 15}`
- code timer: `drill_jump_init:2644 timer0 {'LK': 6, 'HK': 6}`
- code timer: `drill_jump_f_init:2669 timer0 {'LK': 6, 'HK': 6}`
- code timer: `drill_jump_b_init:2695 timer0 {'LK': 6, 'HK': 6}`
- code timer: `drill_fall:2739 timer0 {'LK': 10, 'HK': 10}`
- code timer: `drill_shot_init:2773 timer0 {'LK': 6, 'HK': 6}`
- code timer: `drill_shot_wait:2788 timer0 {'LK': 24, 'HK': 24}`
- code timer: `drill_shot_slide:2797 timer0 {'LK': 10, 'HK': 10}`
- code timer: `drill_shot_stop:2811 timer0 {'LK': 10, 'HK': 10}`

## Roll (1d): Beat Plane `sp_beat:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 113 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `shl1c_08_init:67 timer0 {'LK': 0, 'HK': 0}`

## Roll (1d): Hyper Roll `sp_hyper_roll:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 24 | 24 |  |
| act | 40 | 40 |  |
| rec | 4 | 133 | +129 |
| hit | KD | KD |  |
| blk | -26 | -31 | -5 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `pls1c_00_t4_init:258 timer0 {'LP': 0, 'HP': 0}`
- code timer: `hyper_roll_fire:3782 timer1 {'LP': 4, 'HP': 4}`
- code timer: `hyper_roll_main_init:3815 timer1 {'LP': 18, 'HP': 18}`
- code timer: `hyper_roll_main_init:3818 timer0 {'LP': 60, 'HP': 60}`

## Roll (1d): Roll Buster (air) `sp_buster_air:*`

Input `air 236+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 14 |  |
| act | - | 1 |  |
| rec | - | 51 |  |
| hit | - | KD |  |
| blk | - | -30 |  |

## Roll (1d): Flowers (air) `sp_flower_air:*`

Input `air 623+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 6 |  |
| act | - | 1 |  |
| rec | - | 43 |  |
| hit | - | +4 |  |
| blk | - | +3 |  |

Harness note: air_low

## Roll (1d): Weapon Activation (air) (LP) `sp_item_air:LP`

Input `air 214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 59 | 27 | -32 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `shl1c_04_a_init:104 timer0 {'LP': 300, 'HP': 300}`
- code timer: `shl1c_04_a_hold:185 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl1c_02_a_wait:207 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl1c_02_a_fly:248 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl1c_02_a_out:285 timer0 {'LP': 7, 'HP': 7}`
- code timer: `shl1c_02_chain:349 timer1 {'LP': 0, 'HP': 0}`

## Roll (1d): Weapon Activation (air) (HP) `sp_item_air:HP`

Input `air 214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 59 | 28 | -31 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `shl1c_04_a_init:104 timer0 {'LP': 300, 'HP': 300}`
- code timer: `shl1c_04_a_hold:185 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl1c_02_a_wait:207 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl1c_02_a_fly:248 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl1c_02_a_out:285 timer0 {'LP': 7, 'HP': 7}`
- code timer: `shl1c_02_chain:349 timer1 {'LP': 0, 'HP': 0}`

## Roll (1d): Hyper Roll (air) `sp_hyper_roll_air:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 25 |  |
| act | 40 | 40 |  |
| rec | 4 | 124 | +120 |
| hit | KD | KD |  |
| blk | - | -23 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `pls1c_00_t4_init:258 timer0 {'LP': 0, 'HP': 0}`
- code timer: `hyper_roll_fire:3782 timer1 {'LP': 4, 'HP': 4}`
- code timer: `hyper_roll_main_init:3815 timer1 {'LP': 18, 'HP': 18}`
- code timer: `hyper_roll_main_init:3818 timer0 {'LP': 60, 'HP': 60}`
