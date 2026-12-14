# Computed versus measured mismatches: Cable (17)

13 move(s) where the in-game measurement differs from the computed frame data.

## Cable (17): Stand HP `norm_5hp`

Input `5HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 2 | 2 |  |
| rec | 8 | 45 | +37 |
| hit | +17 | +4 | -13 |
| blk | +10 | -27 | -37 |
| vs air | Launch | Launch |  |

## Cable (17): Psy-Charge `sp_psycharge:*`

Input `63214+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | 5 | 5 |  |
| rec | 17 | 17 |  |
| hit | -10 | KD |  |
| blk | -4 | -4 |  |
| vs air | Launch | KD |  |

Harness note: unblocked

## Cable (17): Viper Beam (LP) `sp_viper:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 20 | 23 | +3 |
| act | - | 1 |  |
| rec | 42 | 52 | +10 |
| hit | -14 | -16 | -2 |
| blk | -21 | -23 | -2 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl17_00_curve:266 timer1 {'LP': 0, 'HP': 0}`
- code timer: `viper_move:1764 timer1 {'LP': 14, 'HP': 40}`
- code timer: `viper_move:1765 cancel_timer {'LP': 16, 'HP': 16}`

## Cable (17): Viper Beam (HP) `sp_viper:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | 24 | +3 |
| act | - | 1 |  |
| rec | 42 | 78 | +36 |
| hit | -14 | -18 | -4 |
| blk | -21 | -25 | -4 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl17_00_curve:266 timer1 {'LP': 0, 'HP': 0}`
- code timer: `viper_move:1764 timer1 {'LP': 14, 'HP': 40}`
- code timer: `viper_move:1765 cancel_timer {'LP': 16, 'HP': 16}`

## Cable (17): Crackdown (LK) `sp_crackdown:LK`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 6 | 18 | +12 |
| act | - | 2 |  |
| rec | 11 | 32 | +21 |
| hit | KD | KD |  |
| blk | +6 | -14 | -20 |
| vs air | KD | KD |  |

Harness note: point_blank
- code timer: `shl17_04_show_init:140 timer0 {'LK': 14, 'HK': 14}`
- code timer: `crackdown_move:1896 timer0 {'LK': 8, 'HK': 12}`

## Cable (17): Crackdown (HK) `sp_crackdown:HK`

Input `236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 6 | 18 | +12 |
| act | - | 2 |  |
| rec | 11 | 35 | +24 |
| hit | KD | KD |  |
| blk | +6 | -19 | -25 |
| vs air | KD | KD |  |

Harness note: point_blank,far_whiff
- code timer: `shl17_04_show_init:140 timer0 {'LK': 14, 'HK': 14}`
- code timer: `crackdown_move:1896 timer0 {'LK': 8, 'HK': 12}`

## Cable (17): Electrap `sp_electrap:*`

Input `214+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 35 | 35 |  |
| act | - | 1 |  |
| rec | 11 | 11 |  |
| hit | +10 | +10 |  |
| blk | +16 | +16 |  |

Harness note: whiffed,unblocked
- code timer: `shl17_01_move:146 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl17_01_move:161 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl17_01_move:162 timer1 {'LK': 360, 'HK': 360}`
- code timer: `shl17_01_burst:208 timer1 {'LK': 20, 'HK': 20}`
- code timer: `shl17_01_burst:216 timer1 {'LK': 48, 'HK': 48}`
- code timer: `shl17_01_shock:251 timer1 {'LK': 20, 'HK': 20}`
- code timer: `shl17_01_shock:261 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl17_01_shock:266 timer1 {'LK': 20, 'HK': 20}`
- code timer: `shl17_01_catch:310 timer0 {'LK': 60, 'HK': 60}`
- code timer: `shl17_01_spark_set:380 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl17_01_spark_init:419 timer0 {'LK': 8, 'HK': 8}`

## Cable (17): Hyper Viper Beam `sp_hviper:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 51 | 29 | -22 |
| act | - | 1 |  |
| rec | 64 | 198 | +134 |
| hit | Launch | Launch |  |
| blk | -37 | -37 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit,unblocked
- code timer: `shl17_03_curve:217 timer1 {'LP': 0, 'HP': 0}`
- code timer: `hviper_move:1373 timer1 {'LP': 135, 'HP': 135}`

## Cable (17): Time Flip `sp_timeflip:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 35 | 35 |  |
| act | - | 1 |  |
| rec | 47 | 2 | -45 |
| hit | -35 | KD |  |
| blk | -29 | +32 | +61 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl17_05_init:81 timer0 {'LK': 24, 'HK': 24}`
- code timer: `pls17_06_init0:82 timer0 {'LK': 0, 'HK': 0}`
- code timer: `pls17_04_init1:158 timer0 {'LK': 10, 'HK': 10}`
- code timer: `pls17_06_init1:173 timer0 {'LK': 30, 'HK': 30}`
- code timer: `pls17_04_grow1:173 timer0 {'LK': 24, 'HK': 24}`
- code timer: `pls17_04_spin1:190 timer0 {'LK': 9, 'HK': 9}`
- code timer: `pls17_04_stretch1:205 timer0 {'LK': 10, 'HK': 10}`

## Cable (17): Viper Beam (air) (LP) `sp_viper_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 20 | +3 |
| act | - | 1 |  |
| rec | 30 | 40 | +10 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed,unblocked,not_air
- code timer: `shl17_00_curve:266 timer1 {'LP': 0, 'HP': 0}`
- code timer: `viper_move:1764 timer1 {'LP': 14, 'HP': 40}`
- code timer: `viper_move:1765 cancel_timer {'LP': 16, 'HP': 16}`

## Cable (17): Viper Beam (air) (HP) `sp_viper_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 19 | 22 | +3 |
| act | - | 1 |  |
| rec | 30 | 66 | +36 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed,unblocked,not_air
- code timer: `shl17_00_curve:266 timer1 {'LP': 0, 'HP': 0}`
- code timer: `viper_move:1764 timer1 {'LP': 14, 'HP': 40}`
- code timer: `viper_move:1765 cancel_timer {'LP': 16, 'HP': 16}`

## Cable (17): Electrap (air) `sp_electrap_air:*`

Input `air 214+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | - | 1 |  |
| rec | 22 | 22 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed,unblocked
- code timer: `shl17_01_move:146 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl17_01_move:161 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl17_01_move:162 timer1 {'LK': 360, 'HK': 360}`
- code timer: `shl17_01_burst:208 timer1 {'LK': 20, 'HK': 20}`
- code timer: `shl17_01_burst:216 timer1 {'LK': 48, 'HK': 48}`
- code timer: `shl17_01_shock:251 timer1 {'LK': 20, 'HK': 20}`
- code timer: `shl17_01_shock:261 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl17_01_shock:266 timer1 {'LK': 20, 'HK': 20}`
- code timer: `shl17_01_catch:310 timer0 {'LK': 60, 'HK': 60}`
- code timer: `shl17_01_spark_set:380 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl17_01_spark_init:419 timer0 {'LK': 8, 'HK': 8}`

## Cable (17): Hyper Viper Beam (air) `sp_hviper_air:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 39 | 13 | -26 |
| act | - | 1 |  |
| rec | 26 | 158 | +132 |
| hit | Launch | Launch |  |
| blk | - | - |  |

Harness note: whiffed,unblocked
- code timer: `shl17_03_curve:217 timer1 {'LP': 0, 'HP': 0}`
- code timer: `hviper_move:1373 timer1 {'LP': 135, 'HP': 135}`
