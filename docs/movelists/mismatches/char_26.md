# Computed versus measured mismatches: M. Bison (26)

14 move(s) where the in-game measurement differs from the computed frame data.

## M. Bison (26): Psycho Shot (LP) `sp_shot:LP`

Input `41236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | - | 1 |  |
| rec | 23 | 23 |  |
| hit | +6 | +6 |  |
| blk | -1 | -1 |  |

Harness note: whiffed,unblocked

## M. Bison (26): Psycho Shot (HP) `sp_shot:HP`

Input `41236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | - | 1 |  |
| rec | 23 | 23 |  |
| hit | +6 | +18 | +12 |
| blk | -1 | +11 | +12 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## M. Bison (26): Double Knee Press (LK) `sp_knee:LK`

Input `41236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | 6 | 6 |  |
| rec | 22 | 22 |  |
| hit | KD | KD |  |
| blk | -10 | -7 | +3 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

## M. Bison (26): Double Knee Press (HK) `sp_knee:HK`

Input `41236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | 12 | 12 |  |
| rec | 22 | 22 |  |
| hit | KD | KD |  |
| blk | -16 | -13 | +3 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff

## M. Bison (26): Head Press `sp_head:*`

Input `[2]8+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | 21 |  |
| act | 4 | 11 | +7 |
| rec | - | - |  |
| hit | - | -77 |  |
| blk | - | -71 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec
- code timer: `head_init:1684 timer0 {'LK': 0, 'HK': 0}`
- code timer: `head_init:1686 timer0 {'LK': 5, 'HK': 5}`
- code timer: `head_air:1783 timer0 {'LK': 10, 'HK': 10}`

## M. Bison (26): Somersault Skull Diver `sp_skull:*`

Input `[2]8+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 45 | 41 | -4 |
| act | 12 | 22 | +10 |
| rec | - | 22 |  |
| hit | KD | KD |  |
| blk | - | -12 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

## M. Bison (26): Psycho Field `sp_field:*`

Input `63214+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 45 | 45 |  |
| act | - | 1 |  |
| rec | 5 | 5 |  |
| hit | +10 | +27 | +17 |
| blk | +16 | +33 | +17 |
| vs air | Launch | Launch |  |
- code timer: `shl26_00_field_head_init:233 timer0 {'LP': 20, 'HP': 20}`
- code timer: `shl26_00_field_head_wait:261 timer0 {'LP': 20, 'HP': 80}`
- code timer: `shl26_00_field_head_fly:283 timer0 {'LP': 50, 'HP': 50}`
- code timer: `shl26_00_field_head_fly:286 timer1 {'LP': 2, 'HP': 2}`
- code timer: `shl26_00_field_spark_init:389 timer0 {'LP': 50, 'HP': 50}`
- code timer: `shl26_00_field_spark_init:390 timer1 {'LP': 2, 'HP': 2}`
- code timer: `shl26_00_field_spark2_init:501 timer0 {'LP': 50, 'HP': 50}`
- code timer: `shl26_00_field_spark2_init:502 timer1 {'LP': 2, 'HP': 2}`

## M. Bison (26): Knee Press Nightmare `sp_nightmare:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 31 | 31 |  |
| act | 65(61) | 65(61) |  |
| rec | 22 | 22 |  |
| hit | -35 | KD |  |
| blk | -36 | -34 | +2 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec
- code timer: `shl26_01_fly:175 timer1 {'LK': 2, 'HK': 2}`
- code timer: `shl26_01_fall:207 timer1 {'LK': 2, 'HK': 2}`
- code timer: `shl26_01_land:230 timer1 {'LK': 2, 'HK': 2}`
- code timer: `nightmare_flash:2045 timer0 {'LK': 2, 'HK': 2}`
- code timer: `nightmare_kick_init:2099 timer0 {'LK': 4, 'HK': 4}`

## M. Bison (26): Psycho Crusher `sp_crusher:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 34 | 34 |  |
| act | 9(6) | 9(6) |  |
| rec | - | - |  |
| hit | KD | KD |  |
| blk | - | -27 |  |
| vs air | KD | KD |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `crusher_g_start:2342 timer0 {'LP': 96, 'HP': 96}`
- code timer: `crusher_g_start:2343 timer1 {'LP': 7, 'HP': 7}`
- code timer: `crusher_j_start:2496 timer0 {'LP': 96, 'HP': 96}`
- code timer: `crusher_j_start:2497 timer1 {'LP': 7, 'HP': 7}`

## M. Bison (26): Psycho Explosion `sp_explosion:*`

Input `63214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 27 | 27 |  |
| act | - | - |  |
| rec | 37 | 37 |  |
| hit | -12 | KD |  |
| blk | -19 | -9 | +10 |
| vs air | Launch | KD |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `shl26_00_explosion_fly:606 timer0 {'LP': 14, 'HP': 14}`
- code timer: `shl26_00_explosion_fly:607 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl26_00_explosion_hit:620 timer1 {'LP': 0, 'HP': 0}`
- code timer: `explosion_shot:2846 timer0 {'LP': 0, 'HP': 0}`
- code timer: `explosion_wait:2862 timer0 {'LP': 1, 'HP': 1}`

## M. Bison (26): Double Knee Press (air) `sp_knee_air:*`

Input `air 41236+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | 14 | 15 | +1 |
| rec | - | 28 |  |
| hit | - | KD |  |
| blk | - | -14 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## M. Bison (26): Head Press (air) `sp_head_air:*`

Input `air [2]8+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | 21 |  |
| act | 4 | 11 | +7 |
| rec | - | - |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: far_clock,keep_rec,whiffed,not_air
- code timer: `head_init:1684 timer0 {'LK': 0, 'HK': 0}`
- code timer: `head_init:1686 timer0 {'LK': 5, 'HK': 5}`
- code timer: `head_air:1783 timer0 {'LK': 10, 'HK': 10}`

## M. Bison (26): Somersault Skull Diver (air) `sp_skull_air:*`

Input `air [2]8+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 45 | 41 | -4 |
| act | 12 | 22 | +10 |
| rec | - | 22 |  |
| hit | KD | KD |  |
| blk | - | - |  |

Harness note: whiffed,not_air

## M. Bison (26): Psycho Crusher (air) `sp_crusher_air:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | 15 | 39 | +24 |
| rec | - | 6 |  |
| hit | KD | KD |  |
| blk | - | -2 |  |
| vs air | KD | KD |  |
- code timer: `crusher_g_start:2342 timer0 {'LP': 96, 'HP': 96}`
- code timer: `crusher_g_start:2343 timer1 {'LP': 7, 'HP': 7}`
- code timer: `crusher_j_start:2496 timer0 {'LP': 96, 'HP': 96}`
- code timer: `crusher_j_start:2497 timer1 {'LP': 7, 'HP': 7}`
