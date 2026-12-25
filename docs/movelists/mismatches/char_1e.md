# Computed versus measured mismatches: Akuma (1e)

21 move(s) where the in-game measurement differs from the computed frame data.

## Akuma (1e): Hop Kick `cmd_6_hk`

Input `6+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 19 | 17 | -2 |
| act | 2 | 2 |  |
| rec | 4 | 9 | +5 |
| hit | +13 | +8 | -5 |
| blk | +8 | +3 | -5 |
| vs air | Launch | Launch |  |

## Akuma (1e): Gou Hadouken (LP) `sp_hadou:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | - | 1 |  |
| rec | 43 | 43 |  |
| hit | -14 | -14 |  |
| blk | -21 | -21 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit

## Akuma (1e): Gou Hadouken (HP) `sp_hadou:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | - | 1 |  |
| rec | 40 | 40 |  |
| hit | -11 | -11 |  |
| blk | -18 | -18 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit

## Akuma (1e): Gou Shouryuuken (LP) `sp_shouryuu:LP`

Input `623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 5 |  |
| act | 14 | 14 |  |
| rec | 36 | 36 |  |
| hit | Launch | KD |  |
| blk | -32 | -32 |  |
| vs air | Launch | KD |  |
- code timer: `pls1e_05_init:94 timer0 {'LP': 0, 'HP': 0}`
- code timer: `pls1e_05_init:95 timer1 {'LP': 0, 'HP': 0}`

## Akuma (1e): Gou Shouryuuken (HP) `sp_shouryuu:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 2 | 2 |  |
| act | 25 | 25 |  |
| rec | 62 | 62 |  |
| hit | Launch | Launch |  |
| blk | - | -66 |  |
| vs air | Launch | Launch |  |
- code timer: `pls1e_05_init:94 timer0 {'LP': 0, 'HP': 0}`
- code timer: `pls1e_05_init:95 timer1 {'LP': 0, 'HP': 0}`

## Akuma (1e): Tatsumaki Zankuukyaku in the air (LK) `sp_jtatsumaki:LK`

Input `air 214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 3 | 15(6) |  |
| rec | 9 | 19 | +10 |
| hit | - | +15 |  |
| blk | - | +8 |  |
| vs air | Launch | Launch |  |
- code timer: `jtatsumaki_init:2013 timer0 {'LK': 1, 'HK': 3}`

## Akuma (1e): Tatsumaki Zankuukyaku in the air (HK) `sp_jtatsumaki:HK`

Input `air 214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 3 | 27(9) |  |
| rec | 9 | 7 | -2 |
| hit | - | +15 |  |
| blk | - | +8 |  |
| vs air | Launch | Launch |  |
- code timer: `jtatsumaki_init:2013 timer0 {'LK': 1, 'HK': 3}`

## Akuma (1e): Zankuu Hadouken (LP) `sp_zankuu:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | - | 1 |  |
| rec | 19 | 19 |  |
| hit | - | +10 |  |
| blk | - | +3 |  |
| vs air | Launch | Launch |  |

## Akuma (1e): Zankuu Hadouken (HP) `sp_zankuu:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | - | 1 |  |
| rec | 21 | 21 |  |
| hit | - | +8 |  |
| blk | - | +1 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit

## Akuma (1e): Ashura Senkuu F (LK+HP) `sp_ashura:LP`

Input `623+LK+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 58 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `pls1e_02_init:52 timer0 {'LP': 8, 'LK': 8, 'HP': 8, 'HK': 8}`
- code timer: `ashura_ef_set:2312 timer0 {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_air_init:2341 timer0 {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`
- code timer: `ashura_air_glide:2371 cancel_timer {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_init:2403 timer0 {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`
- code timer: `ashura_move:2425 cancel_timer {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_stop:2448 cancel_timer {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_end:2467 cancel_timer {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_end:2469 cancel_timer {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`

## Akuma (1e): Ashura Senkuu F (LP+HK) `sp_ashura:LK`

Input `623+LP+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 51 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `pls1e_02_init:52 timer0 {'LP': 8, 'LK': 8, 'HP': 8, 'HK': 8}`
- code timer: `ashura_ef_set:2312 timer0 {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_air_init:2341 timer0 {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`
- code timer: `ashura_air_glide:2371 cancel_timer {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_init:2403 timer0 {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`
- code timer: `ashura_move:2425 cancel_timer {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_stop:2448 cancel_timer {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_end:2467 cancel_timer {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_end:2469 cancel_timer {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`

## Akuma (1e): Ashura Senkuu B (LK+HP) `sp_ashura_b:LP`

Input `421+LK+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 30 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `pls1e_02_init:52 timer0 {'LP': 8, 'LK': 8, 'HP': 8, 'HK': 8}`
- code timer: `ashura_ef_set:2312 timer0 {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_air_init:2341 timer0 {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`
- code timer: `ashura_air_glide:2371 cancel_timer {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_b_init:2506 timer0 {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`

## Akuma (1e): Ashura Senkuu B (LP+HK) `sp_ashura_b:LK`

Input `421+LP+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 32 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `pls1e_02_init:52 timer0 {'LP': 8, 'LK': 8, 'HP': 8, 'HK': 8}`
- code timer: `ashura_ef_set:2312 timer0 {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_air_init:2341 timer0 {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`
- code timer: `ashura_air_glide:2371 cancel_timer {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_b_init:2506 timer0 {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`

## Akuma (1e): Tenma Kuujinkyaku (LK) `sp_kuujin:LK`

Input `air 236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | 6 | 11 | +5 |
| rec | - | 12 |  |
| hit | - | +1 |  |
| blk | - | +0 |  |
| vs air | HKD | HKD |  |
| vs downed | OTG | OTG |  |
- code timer: `kuujin_init:3100 timer0 {'LK': 0, 'HK': 0}`

## Akuma (1e): Tenma Kuujinkyaku (HK) `sp_kuujin:HK`

Input `air 236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 17 |  |
| act | 3 | 11 | +8 |
| rec | - | 4 |  |
| hit | - | +12 |  |
| blk | - | +11 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `kuujin_init:3100 timer0 {'LK': 0, 'HK': 0}`

## Akuma (1e): Tenma Gou Zankuu `sp_tenma:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 17 | +2 |
| act | - | 1 |  |
| rec | 89 | 87 | -2 |
| hit | KD | KD |  |
| blk | - | +5 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl1e_02_init:120 timer0 {'LP': 0, 'HP': 0}`
- code timer: `tenma_shot:2253 timer0 {'LP': 6, 'HP': 6}`
- code timer: `tenma_shot:2254 timer1 {'LP': 80, 'HP': 80}`
- code timer: `tenma_beam:2274 timer0 {'LP': 4, 'HP': 4}`

## Akuma (1e): Shun Goku Satsu `sp_shungoku:*`

Input `LP, LP, 6, LK, HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 5 |  |
| act | - | 3 |  |
| rec | - | 167 |  |
| hit | - | KD |  |
| blk | - | - |  |

Harness note: unblocked
- code timer: `shungoku_init:2609 timer0 {'LP': 40, 'HP': 40}`
- code timer: `shungoku_run:2681 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shungoku_catch:2697 timer0 {'LP': 64, 'HP': 64}`
- code timer: `shungoku_catch:2698 timer1 {'LP': 4, 'HP': 4}`
- code timer: `shungoku_hits:2726 timer1 {'LP': 4, 'HP': 4}`
- code timer: `shungoku_hits:2751 timer0 {'LP': 64, 'HP': 64}`

## Akuma (1e): Messatsu Gou Shouryuu `sp_gou_shouryuu:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 5 |  |
| act | 58(40) | 58(40) |  |
| rec | 64 | 64 |  |
| hit | Launch | Launch |  |
| blk | -60 | -54 | +6 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec

## Akuma (1e): Messatsu Gou Hadou `sp_gou_hadou:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 44 | 28 | -16 |
| act | - | 1 |  |
| rec | 45 | 75 | +30 |
| hit | KD | KD |  |
| blk | -24 | -8 | +16 |
| vs air | KD | KD |  |

Harness note: st_from_hit
- code timer: `pls1e_01_init:81 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl1e_01_anim_up:141 timer0 {'LP': 2, 'HP': 2}`
- code timer: `shl1e_01_anim_down:150 timer0 {'LP': 2, 'HP': 2}`
- code timer: `shl1e_01_head_init:198 timer0 {'LP': 2, 'HP': 2}`
- code timer: `shl1e_01_head_wait:237 timer0 {'LP': 2, 'HP': 2}`
- code timer: `shl1e_01_head_wait:245 timer0 {'LP': 2, 'HP': 2}`
- code timer: `gou_hadou_init:2993 timer0 {'LP': 40, 'HP': 40}`

## Akuma (1e): Messatsu Gou Rasen `sp_gou_rasen:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 25 |  |
| act | 42(22) | 42(22) |  |
| rec | 50 | 50 |  |
| hit | Launch | HKD |  |
| blk | - | -88 |  |
| vs air | Launch | HKD |  |
- code timer: `gou_rasen_wait:3443 timer0 {'LK': 45, 'HK': 45}`
- code timer: `gou_rasen_wait:3444 timer1 {'LK': 0, 'HK': 0}`
- code timer: `gou_rasen_rise:3472 timer0 {'LK': 1, 'HK': 1}`

## Akuma (1e): Messatsu Gou Rasen (air) `sp_gou_rasen_air:*`

Input `air 236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 25 |  |
| act | 6(4) | 9(5) |  |
| rec | 2 | 5 | +3 |
| hit | Launch | HKD |  |
| blk | - | -88 |  |
| vs air | Launch | HKD |  |
| vs downed | OTG | OTG |  |
- code timer: `gou_rasen_wait:3443 timer0 {'LK': 45, 'HK': 45}`
- code timer: `gou_rasen_wait:3444 timer1 {'LK': 0, 'HK': 0}`
- code timer: `gou_rasen_rise:3472 timer0 {'LK': 1, 'HK': 1}`
