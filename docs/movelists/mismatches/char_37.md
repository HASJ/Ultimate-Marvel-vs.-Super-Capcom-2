# Computed versus measured mismatches: Jin (37)

12 move(s) where the in-game measurement differs from the computed frame data.

## Jin (37): Stand MK `norm_5mk`

Input `5MK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | 20(8) | 20(8) |  |
| rec | 20 | 20 |  |
| hit | KD | KD |  |
| blk | +0 | -11 | -11 |
| vs air | KD | KD |  |

Harness note: st_from_hit,keep_act,keep_rec,chain

## Jin (37): Stand HK `norm_5hk`

Input `5HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 23 | 23 |  |
| act | 8 | 20 | +12 |
| rec | - | - |  |
| hit | KD | KD |  |
| blk | - | -20 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec

## Jin (37): Crouch MK `norm_2mk`

Input `2MK`, status RANGE_UNPROVEN.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | - |  |
| act | 19(10) | - |  |
| rec | 18 | - |  |
| hit | Launch | - |  |
| blk | +2 | - |  |

Harness note: chain_not_touched,first=0a00

## Jin (37): Crouch HK `norm_2hk`

Input `2HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | 8 | 19 | +11 |
| rec | - | 24 |  |
| hit | KD | KD |  |
| blk | - | -25 |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff

## Jin (37): Saotome Typhoon (LP) `sp_typhoon:LP`

Input `[4]6+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 29 | 11 | -18 |
| act | 18 | 32 | +14 |
| rec | - | 22 |  |
| hit | KD | KD |  |
| blk | - | -5 |  |
| vs air | KD | KD |  |
- code timer: `typhoon_dash:1726 timer0 {'LP': 0, 'HP': 0}`

## Jin (37): Saotome Typhoon (HP) `sp_typhoon:HP`

Input `[4]6+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 29 | 15 | -14 |
| act | 18 | 56 | +38 |
| rec | - | - |  |
| hit | KD | KD |  |
| blk | - | -19 |  |
| vs air | KD | KD |  |

Harness note: far_clock,keep_rec
- code timer: `typhoon_dash:1726 timer0 {'LP': 0, 'HP': 0}`

## Jin (37): Saotome Dynamite (LP) `sp_dynamite:LP`

Input `[2]8+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | - | 1 |  |
| rec | 56 | 65 | +9 |
| hit | Launch | Launch |  |
| blk | -39 | -42 | -3 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `shl37_00_init:125 timer0 {'LP': 20, 'HP': 20}`
- code timer: `shl37_00_fly:167 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl37_00_fly:173 timer0 {'LP': 16, 'HP': 16}`
- code timer: `dynamite_init:1781 timer0 {'LP': 16, 'HP': 16}`

## Jin (37): Saotome Dynamite (HP) `sp_dynamite:HP`

Input `[2]8+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | - | 1 |  |
| rec | 56 | 65 | +9 |
| hit | Launch | Launch |  |
| blk | -39 | -42 | -3 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `shl37_00_init:125 timer0 {'LP': 20, 'HP': 20}`
- code timer: `shl37_00_fly:167 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl37_00_fly:173 timer0 {'LP': 16, 'HP': 16}`
- code timer: `dynamite_init:1781 timer0 {'LP': 16, 'HP': 16}`

## Jin (37): Saotome Crash `sp_crush:*`

Input `63214+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 24 | 24 |  |
| act | 10 | 10 |  |
| rec | 28 | 28 |  |
| hit | -13 | KD |  |
| blk | -20 | -20 |  |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

## Jin (37): Blodia Vulcan `sp_vulcan:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 28 | 31 | +3 |
| act | - | - |  |
| rec | 162 | 162 |  |
| hit | KD | KD |  |
| blk | -145 | -54 | +91 |
| vs air | KD | KD |  |
| vs downed | OTG | DM2 |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `shl37_01_0_in:220 timer0 {'LP': 18, 'HP': 18}`
- code timer: `shl37_01_0_fire:266 timer0 {'LP': 24, 'HP': 24}`
- code timer: `shl37_01_0_stop:278 timer0 {'LP': 14, 'HP': 14}`
- code timer: `shl37_01_9_init:1055 timer0 {'LP': 24, 'HP': 24}`
- code timer: `vulcan_start:1929 timer0 {'LP': 80, 'HP': 80}`
- code timer: `vulcan_burn_init:2066 timer0 {'LP': 96, 'HP': 96}`
- code timer: `vulcan_hit_ck:2160 timer0 {'LP': 100, 'HP': 100}`

## Jin (37): Blodia Punch `sp_blodia:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 35 | 19 | -16 |
| act | 15 | 11(6) |  |
| rec | 19 | 75 | +56 |
| hit | +1 | HKD |  |
| blk | -6 | -43 | -37 |
| vs air | Launch | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl37_02_init:86 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl37_02_run:166 timer0 {'LP': 8, 'HP': 8}`
- code timer: `shl37_02_run:184 timer0 {'LP': 48, 'HP': 48}`
- code timer: `shl37_02_run:185 timer1 {'LP': 24, 'HP': 24}`
- code timer: `shl37_02_end_init:242 timer0 {'LP': 8, 'HP': 8}`
- code timer: `blodia_start:2252 timer0 {'LP': 4, 'HP': 4}`
- code timer: `blodia_dash:2281 timer0 {'LP': 12, 'HP': 12}`

## Jin (37): Saotome Cyclone `sp_cyclone:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 26 | 26 |  |
| act | 49 | 49 |  |
| rec | 28 | 28 |  |
| hit | Launch | KD |  |
| blk | - | -26 |  |
| vs air | Launch | KD |  |
- code timer: `cyclone_wait:2381 timer0 {'LK': 0, 'HK': 0}`
- code timer: `cyclone_spin_start:2401 timer1 {'LK': 16, 'HK': 16}`
- code timer: `cyclone_spin_move:2443 timer0 {'LK': 80, 'HK': 80}`
- code timer: `cyclone_spin:2541 timer1 {'LK': 16, 'HK': 16}`
