# Computed versus measured mismatches: Sakura (22)

26 move(s) where the in-game measurement differs from the computed frame data.

## Sakura (22): Air Shunpukyaku (LK) `sp_jshunpu:LK`

Input `air 214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 8 |  |
| act | 15(6) | 15(6) |  |
| rec | 3 | 9 | +6 |
| hit | - | +16 |  |
| blk | - | +9 |  |
| vs air | Launch | Launch |  |
- code timer: `jshunpu_init:2019 timer0 {'LK': 1, 'HK': 3}`

## Sakura (22): Air Shunpukyaku (HK) `sp_jshunpu:HK`

Input `air 214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | 15(6) | 25(7) |  |
| rec | 3 | 6 | +3 |
| hit | - | +13 |  |
| blk | - | +6 |  |
| vs air | Launch | Launch |  |
- code timer: `jshunpu_init:2019 timer0 {'LK': 1, 'HK': 3}`

## Sakura (22): Shououken (LP) `sp_shouou:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 5 |  |
| act | 24 | 16 | -8 |
| rec | - | 27 |  |
| hit | - | Launch |  |
| blk | - | -21 |  |
| vs air | Launch | Launch |  |
- code timer: `pls22_00_armor:420 timer0 {'LP': 32, 'HP': 32}`
- code timer: `shouou_init:1435 timer0 {'LP': 16, 'HP': 40}`

## Sakura (22): Shououken (HP) `sp_shouou:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 24 | 24 |  |
| rec | - | - |  |
| hit | - | Launch |  |
| blk | - | -42 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `pls22_00_armor:420 timer0 {'LP': 32, 'HP': 32}`
- code timer: `shouou_init:1435 timer0 {'LP': 16, 'HP': 40}`

## Sakura (22): Hadouken (LP) `sp_hadou:LP`

Input `214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | - | 1 |  |
| rec | 53 | 53 |  |
| hit | Launch | Launch |  |
| blk | -26 | -26 |  |
| vs air | Launch | Launch |  |

Harness note: unblocked
- code timer: `hadou_init:1806 timer0 {'LP': 50, 'HP': 60}`
- code timer: `hadou_shot:1824 cancel_timer {'LP': 16, 'HP': 16}`

## Sakura (22): Hadouken (HP) `sp_hadou:HP`

Input `214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | - | 1 |  |
| rec | 69 | 69 |  |
| hit | Launch | Launch |  |
| blk | -42 | -42 |  |
| vs air | Launch | Launch |  |

Harness note: unblocked
- code timer: `hadou_init:1806 timer0 {'LP': 50, 'HP': 60}`
- code timer: `hadou_shot:1824 cancel_timer {'LP': 16, 'HP': 16}`

## Sakura (22): Air Hadouken (LP) `sp_jhadou:LP`

Input `air 214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | - | 1 |  |
| rec | 38 | 38 |  |
| hit | - | -12 |  |
| blk | - | -13 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `jhadou_init:1869 timer0 {'LP': 40, 'HP': 54}`

## Sakura (22): Air Hadouken (HP) `sp_jhadou:HP`

Input `air 214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 16 |  |
| act | - | 1 |  |
| rec | 48 | 48 |  |
| hit | - | -22 |  |
| blk | - | -23 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `jhadou_init:1869 timer0 {'LP': 40, 'HP': 54}`

## Sakura (22): Air Shououken (LP) `sp_jshouou:LP`

Input `air 236+LP`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | - |  |
| act | 12 | - |  |
| rec | - | - |  |
| hit | Launch | - |  |
| blk | - | - |  |
- code timer: `pls22_00_armor:420 timer0 {'LP': 32, 'HP': 32}`
- code timer: `jshouou_init:1630 timer0 {'LP': 16, 'HP': 24}`

## Sakura (22): Air Shououken (HP) `sp_jshouou:HP`

Input `air 236+HP`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | - |  |
| act | 12 | - |  |
| rec | - | - |  |
| hit | Launch | - |  |
| blk | - | - |  |
- code timer: `pls22_00_armor:420 timer0 {'LP': 32, 'HP': 32}`
- code timer: `jshouou_init:1630 timer0 {'LP': 16, 'HP': 24}`

## Sakura (22): Dark Shououken (LP) `sp_shouou@dark:LP`

Input `623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 5 |  |
| act | 24 | 50 | +26 |
| rec | - | 24 |  |
| hit | - | Launch |  |
| blk | - | -21 |  |
| vs air | Launch | Launch |  |

Harness note: far_whiff
- code timer: `shouou_init:1435 timer0 {'LP': 16, 'HP': 40}`

## Sakura (22): Dark Shououken (HP) `sp_shouou@dark:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 24 | 24 |  |
| rec | - | - |  |
| hit | - | Launch |  |
| blk | - | -42 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `shouou_init:1435 timer0 {'LP': 16, 'HP': 40}`

## Sakura (22): Dark Hadouken (LP) `sp_hadou@dark:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | - | 1 |  |
| rec | 53 | 53 |  |
| hit | -19 | -19 |  |
| blk | -26 | -26 |  |
| vs air | Launch | Launch |  |
- code timer: `hadou_init:1806 timer0 {'LP': 50, 'HP': 60}`
- code timer: `hadou_shot:1824 cancel_timer {'LP': 16, 'HP': 16}`

## Sakura (22): Dark Hadouken (HP) `sp_hadou@dark:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | - | 1 |  |
| rec | 63 | 63 |  |
| hit | -29 | -29 |  |
| blk | -36 | -36 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `hadou_init:1806 timer0 {'LP': 50, 'HP': 60}`
- code timer: `hadou_shot:1824 cancel_timer {'LP': 16, 'HP': 16}`

## Sakura (22): Dark Air Hadouken (LP) `sp_jhadou@dark:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 5 |  |
| act | - | 1 |  |
| rec | 45 | 45 |  |
| hit | - | -11 |  |
| blk | - | -18 |  |
| vs air | Launch | Launch |  |
- code timer: `jhadou_init:1869 timer0 {'LP': 40, 'HP': 40}`

## Sakura (22): Dark Air Hadouken (HP) `sp_jhadou@dark:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | - | 1 |  |
| rec | 41 | 41 |  |
| hit | - | -7 |  |
| blk | - | -14 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `jhadou_init:1869 timer0 {'LP': 40, 'HP': 40}`

## Sakura (22): Dark Air Shououken (LP) `sp_jshouou@dark:LP`

Input `air 623+LP`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | - |  |
| act | 12 | - |  |
| rec | - | - |  |
| hit | Launch | - |  |
| blk | - | - |  |
- code timer: `pls22_00_armor:420 timer0 {'LP': 32, 'HP': 32}`
- code timer: `jshouou_init:1630 timer0 {'LP': 16, 'HP': 24}`

## Sakura (22): Dark Air Shououken (HP) `sp_jshouou@dark:HP`

Input `air 623+HP`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | - |  |
| act | 12 | - |  |
| rec | - | - |  |
| hit | Launch | - |  |
| blk | - | - |  |
- code timer: `pls22_00_armor:420 timer0 {'LP': 32, 'HP': 32}`
- code timer: `jshouou_init:1630 timer0 {'LP': 16, 'HP': 24}`

## Sakura (22): Ashura Senkuu F (PP) `sp_ashura_f:LP`

Input `623+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 46 | 64 | +18 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `pls22_00_ashura:466 timer0 {'LP': 8, 'LK': 8, 'HP': 8, 'HK': 8}`
- code timer: `ashura_f_color:1124 timer0 {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_f_init:1186 timer0 {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`

## Sakura (22): Ashura Senkuu F (KK) `sp_ashura_f:LK`

Input `623+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 46 | 57 | +11 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `pls22_00_ashura:466 timer0 {'LP': 8, 'LK': 8, 'HP': 8, 'HK': 8}`
- code timer: `ashura_f_color:1124 timer0 {'LP': 2, 'LK': 2, 'HP': 2, 'HK': 2}`
- code timer: `ashura_f_init:1186 timer0 {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`

## Sakura (22): Haru Ichiban `sp_haru:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 16 |  |
| act | 54(28) | 54(28) |  |
| rec | 47 | 47 |  |
| hit | Launch | HKD |  |
| blk | - | -83 |  |
| vs air | Launch | HKD |  |
- code timer: `haru_wait:2490 timer0 {'*': 60}`

## Sakura (22): Midare Zakura `sp_midare:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 26 | 26 |  |
| act | 25 | 25 |  |
| rec | 37 | 37 |  |
| hit | DM6 | KD |  |
| blk | -33 | -33 |  |
- code timer: `midare_init:2123 timer0 {'LP': 30, 'HP': 30}`

## Sakura (22): Shinkuu Hadouken `sp_shinkuu:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 15 |  |
| act | - | 1 |  |
| rec | - | 127 |  |
| hit | - | Launch |  |
| blk | - | -60 |  |
- code timer: `shinkuu_init:2383 timer0 {'*': 0}`

## Sakura (22): Dark Midare Zakura `sp_midare@dark:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 26 | 26 |  |
| act | 25 | 25 |  |
| rec | 37 | 37 |  |
| hit | DM6 | KD |  |
| blk | -33 | -33 |  |
- code timer: `midare_init:2123 timer0 {'LK': 30, 'HK': 30}`

## Sakura (22): Dark Shinkuu Hadouken `sp_dshinkuu:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 6 | 17 | +11 |
| act | - | 1 |  |
| rec | 48 | 82 | +34 |
| hit | KD | KD |  |
| blk | -27 | -5 | +22 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl22_01_next:139 timer0 {'LP': 2, 'HP': 2}`
- code timer: `shl22_01_prev:149 timer0 {'LP': 2, 'HP': 2}`
- code timer: `shl22_01_init:191 timer0 {'LP': 2, 'HP': 2}`
- code timer: `shl22_01_wait:228 timer0 {'LP': 2, 'HP': 2}`
- code timer: `shl22_01_wait:236 timer0 {'LP': 2, 'HP': 2}`
- code timer: `dshinkuu_init:2610 timer0 {'LP': 48, 'HP': 48}`

## Sakura (22): Shun Goku Satsu `sp_shungoku:*`

Input `LP, LP, 6, LK`, status NO_ATTACK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 104 | - |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack,hyper_not_started
- code timer: `shungoku_init:1230 timer0 {'*': 40}`
- code timer: `shungoku_dash:1293 timer0 {'*': 16}`
- code timer: `shungoku_hold:1315 timer0 {'*': 64}`
- code timer: `shungoku_hold:1316 timer1 {'*': 4}`
- code timer: `shungoku_hit:1338 timer1 {'*': 4}`
- code timer: `shungoku_hit:1364 timer0 {'*': 64}`
