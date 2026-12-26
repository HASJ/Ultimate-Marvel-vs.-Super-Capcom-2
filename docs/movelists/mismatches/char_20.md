# Computed versus measured mismatches: Felicia (20)

12 move(s) where the in-game measurement differs from the computed frame data.

## Felicia (20): Stand HP `norm_5hp`

Input `5HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | 11(7) | 11(7) |  |
| rec | 20 | 20 |  |
| hit | +7 | +7 |  |
| blk | +0 | -7 | -7 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Felicia (20): Delta Kick (LK) `sp_delta:LK`

Input `623+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 34(30) | 34(30) |  |
| rec | 34 | 34 |  |
| hit | -24 | KD |  |
| blk | -31 | -20 | +11 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Felicia (20): Delta Kick (HK) `sp_delta:HK`

Input `623+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 40(36) | 40(36) |  |
| rec | 34 | 34 |  |
| hit | -28 | KD |  |
| blk | -35 | -25 | +10 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff

## Felicia (20): Rolling Buckler (LP) `sp_rolling:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 5 |  |
| act | 16 | 29 | +13 |
| rec | - | 12 |  |
| hit | - | -17 |  |
| blk | - | -24 |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff
- code timer: `rolling_init:1334 timer0 {'LP': 30, 'HP': 30}`

## Felicia (20): Rolling Buckler (HP) `sp_rolling:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 8 | 8 |  |
| rec | - | - |  |
| hit | - | -19 |  |
| blk | - | -26 |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `rolling_init:1334 timer0 {'LP': 30, 'HP': 30}`

## Felicia (20): Sand Splash (LK) `sp_sand:LK`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | 3 | 3 |  |
| rec | 33 | 33 |  |
| hit | -11 | Launch |  |
| blk | -18 | -2 | +16 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Felicia (20): Sand Splash (HK) `sp_sand:HK`

Input `236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | 3 | 3 |  |
| rec | 33 | 33 |  |
| hit | -11 | Launch |  |
| blk | -18 | -2 | +16 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Felicia (20): Dancing Flash `sp_dancing:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | 9 | 9 |  |
| rec | - | - |  |
| hit | - | KD |  |
| blk | - | -28 |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `dancing_start:1839 timer0 {'*': 40}`

## Felicia (20): Please Help Me `sp_help:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 2 | 2 |  |
| act | - | 1 |  |
| rec | 82 | 172 | +90 |
| hit | DM5 | KD |  |
| blk | -55 | -17 | +38 |
| vs downed | Hold | Hold |  |

Harness note: st_from_hit
- code timer: `pls20_00_help_init:257 timer1 {'LK': 0, 'HK': 0}`
- code timer: `pls20_00_help_hit:297 timer1 {'LK': 0, 'HK': 0}`
- code timer: `pls20_00_help_wait:311 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl20_01_0_catch:416 timer0 {'LK': 2, 'HK': 2}`
- code timer: `shl20_01_0_catch:417 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl20_01_0_hit:437 timer0 {'LK': 2, 'HK': 2}`
- code timer: `shl20_01_1_wait:594 timer0 {'LK': 16, 'HK': 16}`
- code timer: `shl20_01_2_wait:757 timer0 {'LK': 16, 'HK': 16}`
- code timer: `shl20_01_3_wait:920 timer0 {'LK': 16, 'HK': 16}`
- code timer: `help_check:2105 timer0 {'LK': 23, 'HK': 23}`
- code timer: `help_hold:2140 timer0 {'LK': 60, 'HK': 60}`
- code timer: `help_hold:2142 timer1 {'LK': 0, 'HK': 0}`
- code timer: `help_mash:2159 timer1 {'LK': 0, 'HK': 0}`
- code timer: `help_mash:2167 timer0 {'LK': 24, 'HK': 24}`

## Felicia (20): Super Sand Splash `sp_ssand:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 8 |  |
| act | 3 | 3 |  |
| rec | 138 | 138 |  |
| hit | -116 | HKD |  |
| blk | -123 | -49 | +74 |
| vs air | Launch | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl20_00_ssand_init:327 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl20_00_ssand_init:347 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl20_00_ssand_init:358 timer1 {'LK': 10, 'HK': 10}`
- code timer: `shl20_00_ssand_init:367 timer0 {'LK': 128, 'HK': 128}`
- code timer: `shl20_00_ssand_part_init:471 timer0 {'LK': 128, 'HK': 128}`
- code timer: `ssand_shot:2271 timer0 {'LK': 104, 'HK': 104}`
- code timer: `ssand_shot:2272 timer1 {'LK': 27, 'HK': 27}`

## Felicia (20): Delta Kick (air) (LK) `sp_delta_air:LK`

Input `air 623+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 1 | -4 |
| act | 6 | 36(32) |  |
| rec | - | 34 |  |
| hit | - | KD |  |
| blk | - | -19 |  |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

## Felicia (20): Delta Kick (air) (HK) `sp_delta_air:HK`

Input `air 623+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 1 | -4 |
| act | 6 | 37(33) |  |
| rec | - | 34 |  |
| hit | - | KD |  |
| blk | - | -20 |  |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff
