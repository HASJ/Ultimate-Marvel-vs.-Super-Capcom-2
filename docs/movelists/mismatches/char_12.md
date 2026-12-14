# Computed versus measured mismatches: Hayato (12)

19 move(s) where the in-game measurement differs from the computed frame data.

## Hayato (12): Forward + standing HP `cmd_6_hp`

Input `6+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 17 | +1 |
| act | 3 | 3 |  |
| rec | 12 | 12 |  |
| hit | +10 | +10 |  |
| blk | +3 | +3 |  |
| vs air | Launch | Launch |  |

## Hayato (12): Jumping down + HK `cmd_j_2hk`

Input `j.2HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 17 |  |
| act | 5 | 9 | +4 |
| rec | - | 12 |  |
| hit | - | -26 |  |
| blk | - | -33 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Hayato (12): Plasma Combo (4 hits) `combo_4lp_lp_lp_lp`

Input `4LP, LP, LP, LP`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | - |  |
| act | 4 | - |  |
| rec | 22 | - |  |
| hit | Launch | - |  |
| blk | -12 | - |  |

## Hayato (12): Plasma Combo (6 hits) `combo_4lp_lp_lp_hk_lp_lp`

Input `4LP, LP, LP, HK, LP, LP`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 47 | - |  |
| act | 4 | - |  |
| rec | 48 | - |  |
| hit | Launch | - |  |
| blk | -34 | - |  |

## Hayato (12): Plasma Combo (6 hits) `combo_4lp_lp_hp_hk_lp_lp`

Input `4LP, LP, HP, HK, LP, LP`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 47 | - |  |
| act | 4 | - |  |
| rec | 48 | - |  |
| hit | Launch | - |  |
| blk | -34 | - |  |

## Hayato (12): Plasma Combo (5 hits) `combo_4hp_lp_hp_hp_hp`

Input `4HP, LP, HP, HP, HP`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | - |  |
| act | 6 | - |  |
| rec | 27 | - |  |
| hit | Launch | - |  |
| blk | -15 | - |  |

## Hayato (12): Plasma Combo (5 hits) `combo_4hp_lp_hp_lk_hp`

Input `4HP, LP, HP, LK, HP`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | - |  |
| act | 6 | - |  |
| rec | 27 | - |  |
| hit | Launch | - |  |
| blk | -15 | - |  |

## Hayato (12): Shiden (LP) `sp_shiden:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 8 |  |
| act | 25(6) | 25(6) |  |
| rec | 32 | 32 |  |
| hit | -10 | Launch |  |
| blk | -17 | -17 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec
- code timer: `shiden_move:2589 timer0 {'LP': 0, 'HP': 0}`

## Hayato (12): Shiden (HP) `sp_shiden:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 25(6) | 25(6) |  |
| rec | 32 | 32 |  |
| hit | -10 | Launch |  |
| blk | -17 | -17 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec
- code timer: `shiden_move:2589 timer0 {'LP': 0, 'HP': 0}`

## Hayato (12): Guren (LP) `sp_guren:LP`

Input `623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | 19 | 19 |  |
| rec | 27 | 27 |  |
| hit | Launch | Launch |  |
| blk | - | -26 |  |
| vs air | Launch | Launch |  |
- code timer: `guren_move:2703 timer0 {'LP': 1, 'HP': 1}`
- code timer: `guren_up:2732 timer0 {'LP': 6, 'HP': 6}`

## Hayato (12): Guren (HP) `sp_guren:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 16 |  |
| act | 35 | 35 |  |
| rec | 40 | 40 |  |
| hit | Launch | Launch |  |
| blk | - | -55 |  |
| vs air | Launch | Launch |  |
- code timer: `guren_move:2703 timer0 {'LP': 1, 'HP': 1}`
- code timer: `guren_up:2732 timer0 {'LP': 6, 'HP': 6}`

## Hayato (12): Byakkou Hou `sp_byakko:*`

Input `4,6+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 36 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack

## Hayato (12): Engetsu `sp_engetsu:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 19 | +3 |
| act | 5(3) | 1 |  |
| rec | 113 | 107 | -6 |
| hit | KD | KD |  |
| blk | -93 | -93 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit

## Hayato (12): Rasetsu Zan `sp_rasetsu:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 28 | 28 |  |
| act | 85(15) | 83(13) |  |
| rec | 40 | 40 |  |
| hit | Launch | Launch |  |
| blk | -24 | -24 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec
- code timer: `rasetsu_move:2952 timer0 {'*': 2}`

## Hayato (12): Plasma Field `sp_field:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 23 | -2 |
| act | - | 1 |  |
| rec | 47 | 48 | +1 |
| hit | Wall | Launch |  |
| blk | -24 | -25 | -1 |
| vs downed | OTG | OTG |  |
- code timer: `field_init:183 timer1 {'LK': 1, 'HK': 1}`
- code timer: `engetsu_init:311 timer0 {'LK': 5, 'HK': 5}`
- code timer: `engetsu_part_init:332 timer0 {'LK': 6, 'HK': 6}`
- code timer: `field_grow:414 timer1 {'LK': 1, 'HK': 1}`
- code timer: `field_grow:430 timer0 {'LK': 35, 'HK': 35}`
- code timer: `engetsu_thin:576 timer0 {'LK': 8, 'HK': 8}`
- code timer: `engetsu_part_widen:646 timer0 {'LK': 6, 'HK': 6}`

## Hayato (12): Black Hayato `sp_black:*`

Input `LP, HP, 4, LK, HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | 21 |  |
| act | 1 | 1 |  |
| rec | 24 | 24 |  |
| hit | +0 | KD |  |
| blk | -7 | -6 | +1 |
| vs downed | OTG | OTG |  |
- code timer: `black_catch:3221 timer0 {'*': 100}`
- code timer: `black_cut:3259 timer0 {'*': 80}`

## Hayato (12): Guren (air) (LP) `sp_guren_air:LP`

Input `air 623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | 6 | 19 | +13 |
| rec | 27 | 32 | +5 |
| hit | Launch | Launch |  |
| blk | - | -27 |  |
| vs air | Launch | Launch |  |
- code timer: `guren_move:2703 timer0 {'LP': 1, 'HP': 1}`
- code timer: `guren_up:2732 timer0 {'LP': 6, 'HP': 6}`

## Hayato (12): Guren (air) (HP) `sp_guren_air:HP`

Input `air 623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 16 |  |
| act | 6 | 35 | +29 |
| rec | 33 | 45 | +12 |
| hit | Launch | Launch |  |
| blk | - | -59 |  |
| vs air | Launch | Launch |  |
- code timer: `guren_move:2703 timer0 {'LP': 1, 'HP': 1}`
- code timer: `guren_up:2732 timer0 {'LP': 6, 'HP': 6}`

## Hayato (12): Plasma Field (air) `sp_field_air:*`

Input `air 214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 23 | -2 |
| act | - | 1 |  |
| rec | 56 | 71 | +15 |
| hit | Wall | Launch |  |
| blk | - | -41 |  |
| vs downed | OTG | OTG |  |
- code timer: `field_init:183 timer1 {'LK': 1, 'HK': 1}`
- code timer: `engetsu_init:311 timer0 {'LK': 5, 'HK': 5}`
- code timer: `engetsu_part_init:332 timer0 {'LK': 6, 'HK': 6}`
- code timer: `field_grow:414 timer1 {'LK': 1, 'HK': 1}`
- code timer: `field_grow:430 timer0 {'LK': 35, 'HK': 35}`
- code timer: `engetsu_thin:576 timer0 {'LK': 8, 'HK': 8}`
- code timer: `engetsu_part_widen:646 timer0 {'LK': 6, 'HK': 6}`
