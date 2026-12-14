# Computed versus measured mismatches: Mega Man (1c)

12 move(s) where the in-game measurement differs from the computed frame data.

## Mega Man (1c): Mega Buster (charged) `sp_buster:*`

Input `[HP] release`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | - | 1 |  |
| rec | 37 | 37 |  |
| hit | +0 | +0 |  |
| blk | -7 | -7 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl1c_01_init:53 timer0 {'LP': -1, 'HP': -1}`

## Mega Man (1c): Mega Uppercut (LP) `sp_upper:LP`

Input `623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | 15 | 15 |  |
| rec | - | 27 |  |
| hit | Launch | Launch |  |
| blk | - | -24 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Mega Man (1c): Mega Uppercut (HP) `sp_upper:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 29 | 29 |  |
| rec | - | 29 |  |
| hit | Launch | Launch |  |
| blk | - | -40 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Mega Man (1c): Weapon Activation `sp_item:*`

Input `236+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 26 | +16 |
| act | - | 1 |  |
| rec | 195 | 39 | -156 |
| hit | -167 | Launch |  |
| blk | -168 | +1 | +169 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `shl1c_04_a_init:104 timer0 {'LP': 300, 'HP': 300}`
- code timer: `shl1c_04_a_hold:185 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl1c_02_a_wait:207 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl1c_02_a_fly:248 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl1c_02_a_out:285 timer0 {'LP': 7, 'HP': 7}`
- code timer: `shl1c_02_chain:349 timer1 {'LP': 0, 'HP': 0}`

## Mega Man (1c): Rush Drill `sp_drill:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 51 |  |
| act | - | 1 |  |
| rec | - | 0 |  |
| hit | - | +20 |  |
| blk | - | +26 |  |
- code timer: `shl1c_07_init:92 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl1c_07_drill:186 timer1 {'LK': 2, 'HK': 2}`
- code timer: `shl1c_07_drill:195 timer1 {'LK': 2, 'HK': 2}`
- code timer: `shl1c_07_bob:426 timer0 {'LK': 15, 'HK': 15}`
- code timer: `drill_jump_init:2742 timer0 {'LK': 6, 'HK': 6}`
- code timer: `drill_jump_f_init:2767 timer0 {'LK': 6, 'HK': 6}`
- code timer: `drill_jump_b_init:2793 timer0 {'LK': 6, 'HK': 6}`
- code timer: `drill_fall:2837 timer0 {'LK': 10, 'HK': 10}`
- code timer: `drill_shot_init:2871 timer0 {'LK': 6, 'HK': 6}`
- code timer: `drill_shot_wait:2886 timer0 {'LK': 24, 'HK': 24}`
- code timer: `drill_shot_slide:2895 timer0 {'LK': 10, 'HK': 10}`
- code timer: `drill_shot_stop:2909 timer0 {'LK': 10, 'HK': 10}`

## Mega Man (1c): Beat Plane `sp_beat:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 92 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `shl1c_08_init:67 timer0 {'LK': 0, 'HK': 0}`

## Mega Man (1c): Hyper Mega Man `sp_hyper_rock:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 20 | 20 |  |
| act | 36 | 36 |  |
| rec | 4 | 136 | +132 |
| hit | KD | KD |  |
| blk | -22 | -30 | -8 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `pls1c_00_t4_init:258 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl1c_06_missile_init:343 timer0 {'LP': 1, 'HP': 1}`
- code timer: `hyper_rock_fire:3880 timer1 {'LP': 4, 'HP': 4}`
- code timer: `hyper_rock_main_init:3913 timer1 {'LP': 18, 'HP': 18}`
- code timer: `hyper_rock_main_init:3916 timer0 {'LP': 60, 'HP': 60}`

## Mega Man (1c): Mega Uppercut (air) (LP) `sp_upper_air:LP`

Input `air 623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 5 |  |
| act | 15 | 15 |  |
| rec | - | 41 |  |
| hit | Launch | Launch |  |
| blk | - | -35 |  |
| vs air | Launch | Launch |  |

## Mega Man (1c): Mega Uppercut (air) (HP) `sp_upper_air:HP`

Input `air 623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 5 |  |
| act | 29 | 29 |  |
| rec | - | 35 |  |
| hit | Launch | Launch |  |
| blk | - | -43 |  |
| vs air | Launch | Launch |  |

## Mega Man (1c): Weapon Activation (air) `sp_item_air:*`

Input `air 236+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 2 | -8 |
| act | - | 16 |  |
| rec | 43 | 6 | -37 |
| hit | - | +8 |  |
| blk | - | +7 |  |
| vs air | Launch | Launch |  |
- code timer: `shl1c_04_a_init:104 timer0 {'LP': 300, 'HP': 300}`
- code timer: `shl1c_04_a_hold:185 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl1c_02_a_wait:207 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl1c_02_a_fly:248 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl1c_02_a_out:285 timer0 {'LP': 7, 'HP': 7}`
- code timer: `shl1c_02_chain:349 timer1 {'LP': 0, 'HP': 0}`

## Mega Man (1c): Beat Plane (air) `sp_beat_air:*`

Input `air 214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 92 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `shl1c_08_init:67 timer0 {'LK': 0, 'HK': 0}`

## Mega Man (1c): Hyper Mega Man (air) `sp_hyper_rock_air:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | 21 |  |
| act | 36 | 36 |  |
| rec | 4 | 128 | +124 |
| hit | KD | KD |  |
| blk | - | -23 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `pls1c_00_t4_init:258 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl1c_06_missile_init:343 timer0 {'LP': 1, 'HP': 1}`
- code timer: `hyper_rock_fire:3880 timer1 {'LP': 4, 'HP': 4}`
- code timer: `hyper_rock_main_init:3913 timer1 {'LP': 18, 'HP': 18}`
- code timer: `hyper_rock_main_init:3916 timer0 {'LP': 60, 'HP': 60}`
