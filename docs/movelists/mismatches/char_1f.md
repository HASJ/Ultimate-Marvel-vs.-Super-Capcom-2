# Computed versus measured mismatches: B.B. Hood (1f)

15 move(s) where the in-game measurement differs from the computed frame data.

## B.B. Hood (1f): Stand HP `norm_5hp`

Input `5HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | 38(14) | 38(14) |  |
| rec | 26 | 26 |  |
| hit | -15 | -15 |  |
| blk | -16 | -28 | -12 |
| vs air | Launch | Launch |  |

## B.B. Hood (1f): Crouch HP `norm_2hp`

Input `2HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | 38(14) | 38(14) |  |
| rec | 28 | 28 |  |
| hit | -17 | -17 |  |
| blk | -18 | -30 | -12 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## B.B. Hood (1f): Crouch Back HK `cmd_1_hk`

Input `1+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 14 |  |
| act | - | 1 |  |
| rec | - | 35 |  |
| hit | - | Launch |  |
| blk | - | -10 |  |

## B.B. Hood (1f): Cheer & Fire (LP) `sp_cheer:LP`

Input `623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 10 | -1 |
| act | - | 1 |  |
| rec | 105 | 49 | -56 |
| hit | Launch | Launch |  |
| blk | -82 | -82 |  |
| vs air | Launch | Launch |  |

Harness note: unblocked
- code timer: `shl1f_00_spark_main:75 timer1 {'LP': 15, 'HP': 15}`
- code timer: `shl1f_00_spark_main:76 timer0 {'LP': 15, 'HP': 15}`
- code timer: `shl1f_00_spark_main:85 timer1 {'LP': 4, 'HP': 4}`
- code timer: `shl1f_00_spark_main:86 timer0 {'LP': 25}`
- code timer: `shl1f_00_spark_main:87 timer0 {'HP': 30}`
- code timer: `shl1f_00_spark_main:112 timer1 {'LP': 4, 'HP': 4}`
- code timer: `shl1f_00_spark_main:123 timer0 {'LP': 0, 'HP': 0}`
- code timer: `cheer_init:2107 timer0 {'LP': 5, 'HP': 5}`
- code timer: `cheer_wait:2137 cancel_timer {'LP': 16, 'HP': 16}`

## B.B. Hood (1f): Cheer & Fire (HP) `sp_cheer:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 12 | -1 |
| act | - | 1 |  |
| rec | 112 | 61 | -51 |
| hit | Launch | Launch |  |
| blk | -89 | -89 |  |
| vs air | Launch | Launch |  |

Harness note: unblocked
- code timer: `shl1f_00_spark_main:75 timer1 {'LP': 15, 'HP': 15}`
- code timer: `shl1f_00_spark_main:76 timer0 {'LP': 15, 'HP': 15}`
- code timer: `shl1f_00_spark_main:85 timer1 {'LP': 4, 'HP': 4}`
- code timer: `shl1f_00_spark_main:86 timer0 {'LP': 25}`
- code timer: `shl1f_00_spark_main:87 timer0 {'HP': 30}`
- code timer: `shl1f_00_spark_main:112 timer1 {'LP': 4, 'HP': 4}`
- code timer: `shl1f_00_spark_main:123 timer0 {'LP': 0, 'HP': 0}`
- code timer: `cheer_init:2107 timer0 {'LP': 5, 'HP': 5}`
- code timer: `cheer_wait:2137 cancel_timer {'LP': 16, 'HP': 16}`

## B.B. Hood (1f): Smile & Missile (LP) `sp_missile:LP`

Input `[4]6+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | - | 1 |  |
| rec | 27 | 27 |  |
| hit | -3 | -3 |  |
| blk | -4 | -4 |  |

Harness note: whiffed,unblocked
- code timer: `shl1f_01_init:74 timer0 {'LP': 96, 'HP': 96}`
- code timer: `pls1f_00_t5_init:235 timer0 {'LP': 129, 'HP': 129}`
- code timer: `pls1f_00_t6_init:252 timer0 {'LP': 24, 'HP': 24}`
- code timer: `pls1f_00_t6_init:253 timer1 {'LP': 16, 'HP': 16}`
- code timer: `pls1f_00_t7_init:277 timer0 {'LP': 24, 'HP': 24}`
- code timer: `pls1f_00_t7_init:278 timer1 {'LP': 16, 'HP': 16}`
- code timer: `pls1f_00_t6_move:431 timer1 {'LP': 0, 'HP': 0}`
- code timer: `pls1f_00_t7_move:463 timer1 {'LP': 0, 'HP': 0}`
- code timer: `sp_missile:2192 cancel_timer {'LP': 16, 'HP': 16}`

## B.B. Hood (1f): Smile & Missile (HP) `sp_missile:HP`

Input `[4]6+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | - | 1 |  |
| rec | 27 | 27 |  |
| hit | KD | KD |  |
| blk | -4 | +21 | +25 |
| vs air | KD | KD |  |
- code timer: `shl1f_01_init:74 timer0 {'LP': 96, 'HP': 96}`
- code timer: `pls1f_00_t5_init:235 timer0 {'LP': 129, 'HP': 129}`
- code timer: `pls1f_00_t6_init:252 timer0 {'LP': 24, 'HP': 24}`
- code timer: `pls1f_00_t6_init:253 timer1 {'LP': 16, 'HP': 16}`
- code timer: `pls1f_00_t7_init:277 timer0 {'LP': 24, 'HP': 24}`
- code timer: `pls1f_00_t7_init:278 timer1 {'LP': 16, 'HP': 16}`
- code timer: `pls1f_00_t6_move:431 timer1 {'LP': 0, 'HP': 0}`
- code timer: `pls1f_00_t7_move:463 timer1 {'LP': 0, 'HP': 0}`
- code timer: `sp_missile:2192 cancel_timer {'LP': 16, 'HP': 16}`

## B.B. Hood (1f): Smile & Missile (LK) `sp_happy:LK`

Input `[4]6+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | - | 1 |  |
| rec | 27 | 27 |  |
| hit | -3 | -3 |  |
| blk | -4 | -4 |  |
| vs downed | OTG | OTG |  |

Harness note: whiffed,unblocked
- code timer: `shl1f_01_init:74 timer0 {'LK': 96, 'HK': 96}`
- code timer: `pls1f_00_t5_init:235 timer0 {'LK': 129, 'HK': 129}`
- code timer: `pls1f_00_t6_init:252 timer0 {'LK': 24, 'HK': 24}`
- code timer: `pls1f_00_t6_init:253 timer1 {'LK': 16, 'HK': 16}`
- code timer: `pls1f_00_t7_init:277 timer0 {'LK': 24, 'HK': 24}`
- code timer: `pls1f_00_t7_init:278 timer1 {'LK': 16, 'HK': 16}`
- code timer: `pls1f_00_t6_move:431 timer1 {'LK': 0, 'HK': 0}`
- code timer: `pls1f_00_t7_move:463 timer1 {'LK': 0, 'HK': 0}`
- code timer: `sp_happy:2215 cancel_timer {'LK': 16, 'HK': 16}`

## B.B. Hood (1f): Smile & Missile (HK) `sp_happy:HK`

Input `[4]6+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | - | 1 |  |
| rec | 27 | 27 |  |
| hit | KD | KD |  |
| blk | -4 | +15 | +19 |
| vs downed | OTG | OTG |  |
- code timer: `shl1f_01_init:74 timer0 {'LK': 96, 'HK': 96}`
- code timer: `pls1f_00_t5_init:235 timer0 {'LK': 129, 'HK': 129}`
- code timer: `pls1f_00_t6_init:252 timer0 {'LK': 24, 'HK': 24}`
- code timer: `pls1f_00_t6_init:253 timer1 {'LK': 16, 'HK': 16}`
- code timer: `pls1f_00_t7_init:277 timer0 {'LK': 24, 'HK': 24}`
- code timer: `pls1f_00_t7_init:278 timer1 {'LK': 16, 'HK': 16}`
- code timer: `pls1f_00_t6_move:431 timer1 {'LK': 0, 'HK': 0}`
- code timer: `pls1f_00_t7_move:463 timer1 {'LK': 0, 'HK': 0}`
- code timer: `sp_happy:2215 cancel_timer {'LK': 16, 'HK': 16}`

## B.B. Hood (1f): Smile & Missile (LP) `sp_missile_j:LP`

Input `[2]8+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 23 | 23 |  |
| act | - | 1 |  |
| rec | 23 | 23 |  |
| hit | +1 | +1 |  |
| blk | +0 | +0 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: keep_rec
- code timer: `shl1f_01_init:74 timer0 {'LP': 96, 'HP': 96}`
- code timer: `pls1f_00_t5_init:235 timer0 {'LP': 129, 'HP': 129}`
- code timer: `pls1f_00_t6_init:252 timer0 {'LP': 24, 'HP': 24}`
- code timer: `pls1f_00_t6_init:253 timer1 {'LP': 16, 'HP': 16}`
- code timer: `pls1f_00_t7_init:277 timer0 {'LP': 24, 'HP': 24}`
- code timer: `pls1f_00_t7_init:278 timer1 {'LP': 16, 'HP': 16}`
- code timer: `pls1f_00_t6_move:431 timer1 {'LP': 0, 'HP': 0}`
- code timer: `pls1f_00_t7_move:463 timer1 {'LP': 0, 'HP': 0}`

## B.B. Hood (1f): Smile & Missile (HP) `sp_missile_j:HP`

Input `[2]8+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 23 | 23 |  |
| act | - | 1 |  |
| rec | 23 | 23 |  |
| hit | KD | KD |  |
| blk | +0 | +0 |  |
| vs air | KD | KD |  |

Harness note: st_from_hit,keep_rec
- code timer: `shl1f_01_init:74 timer0 {'LP': 96, 'HP': 96}`
- code timer: `pls1f_00_t5_init:235 timer0 {'LP': 129, 'HP': 129}`
- code timer: `pls1f_00_t6_init:252 timer0 {'LP': 24, 'HP': 24}`
- code timer: `pls1f_00_t6_init:253 timer1 {'LP': 16, 'HP': 16}`
- code timer: `pls1f_00_t7_init:277 timer0 {'LP': 24, 'HP': 24}`
- code timer: `pls1f_00_t7_init:278 timer1 {'LP': 16, 'HP': 16}`
- code timer: `pls1f_00_t6_move:431 timer1 {'LP': 0, 'HP': 0}`
- code timer: `pls1f_00_t7_move:463 timer1 {'LP': 0, 'HP': 0}`

## B.B. Hood (1f): Beautiful Memory `sp_memory:*`

Input `41236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 17 |  |
| act | 16 | 16 |  |
| rec | 36 | 36 |  |
| hit | -27 | KD |  |
| blk | - | -43 |  |
| vs air | Launch | KD |  |
- code timer: `pls1f_03_t4:115 timer0 {'LK': 2, 'HK': 2}`
- code timer: `pls1f_03_t4:125 timer0 {'LK': 2, 'HK': 2}`
- code timer: `memory_init:1196 timer0 {'LK': 15, 'HK': 15}`
- code timer: `memory_wait:1233 timer0 {'LK': 15, 'HK': 15}`
- code timer: `memory_dash:1260 timer0 {'LK': 47, 'HK': 47}`
- code timer: `memory_dash:1261 timer1 {'LK': 0, 'HK': 0}`
- code timer: `memory_catch:1336 timer0 {'LK': 63, 'HK': 63}`
- code timer: `memory_catch:1344 timer0 {'LK': 63, 'HK': 63}`
- code timer: `memory_fall:1445 timer0 {'LK': 36, 'HK': 36}`

## B.B. Hood (1f): Cool Hunting `sp_hunting:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 26 | 26 |  |
| act | - | 1 |  |
| rec | 167 | 167 |  |
| hit | HKD | HKD |  |
| blk | -143 | -42 | +101 |
| vs air | HKD | HKD |  |

Harness note: st_from_hit
- code timer: `pls1f_00_t5_init:235 timer0 {'LP': 129, 'HP': 129}`
- code timer: `pls1f_00_t6_init:252 timer0 {'LP': 24, 'HP': 24}`
- code timer: `pls1f_00_t6_init:253 timer1 {'LP': 16, 'HP': 16}`
- code timer: `pls1f_00_t7_init:277 timer0 {'LP': 24, 'HP': 24}`
- code timer: `pls1f_00_t7_init:278 timer1 {'LP': 16, 'HP': 16}`
- code timer: `pls1f_00_t6_move:431 timer1 {'LP': 0, 'HP': 0}`
- code timer: `pls1f_00_t7_move:463 timer1 {'LP': 0, 'HP': 0}`
- code timer: `hunting_init:1490 timer0 {'LP': 128, 'HP': 128}`

## B.B. Hood (1f): Apple for You `sp_apple:*`

Input `63214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 85 | 85 |  |
| act | - | - |  |
| rec | 253 | 253 |  |
| hit | Launch | KD |  |
| blk | -224 | -224 |  |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit,keep_rec,keep_st,keep_act
- code timer: `shl1f_03_scrap_init:193 timer0 {'LK': 0, 'HK': 0}`
- code timer: `apple_dash:1624 timer0 {'LK': 24, 'HK': 24}`
- code timer: `apple_grab:1657 timer0 {'LK': 4, 'HK': 4}`
- code timer: `apple_grab:1662 timer1 {'LK': 0, 'HK': 0}`
- code timer: `apple_grab:1684 timer0 {'LK': 40, 'HK': 40}`
- code timer: `apple_hit_hop:1762 timer0 {'LK': 96, 'HK': 96}`
- code timer: `apple_hit_fall:1833 timer0 {'LK': 96, 'HK': 96}`
- code timer: `apple_hit_keep:1861 timer1 {'LK': 0, 'HK': 0}`
- code timer: `apple_hit_keep:1888 timer0 {'LK': 24, 'HK': 24}`
- code timer: `apple_dish:1943 timer0 {'LK': 2, 'HK': 2}`
- code timer: `apple_dish:1952 timer0 {'LK': 32, 'HK': 32}`

## B.B. Hood (1f): Cheer & Fire (horizontal, air) `sp_cheer_air:*`

Input `air 623+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 4 | 10 | +6 |
| act | - | 1 |  |
| rec | 76 | 49 | -27 |
| hit | Launch | Launch |  |
| blk | - | -32 |  |
| vs air | Launch | Launch |  |
- code timer: `shl1f_00_spark_main:75 timer1 {'LP': 15, 'HP': 15}`
- code timer: `shl1f_00_spark_main:76 timer0 {'LP': 15, 'HP': 15}`
- code timer: `shl1f_00_spark_main:85 timer1 {'LP': 4, 'HP': 4}`
- code timer: `shl1f_00_spark_main:86 timer0 {'LP': 25}`
- code timer: `shl1f_00_spark_main:87 timer0 {'HP': 30}`
- code timer: `shl1f_00_spark_main:112 timer1 {'LP': 4, 'HP': 4}`
- code timer: `shl1f_00_spark_main:123 timer0 {'LP': 0, 'HP': 0}`
- code timer: `cheer_init:2107 timer0 {'LP': 5, 'HP': 5}`
- code timer: `cheer_wait:2137 cancel_timer {'LP': 16, 'HP': 16}`
