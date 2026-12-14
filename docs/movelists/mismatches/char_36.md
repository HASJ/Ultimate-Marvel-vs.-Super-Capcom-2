# Computed versus measured mismatches: Thanos (36)

6 move(s) where the in-game measurement differs from the computed frame data.

## Thanos (36): Death Sphere (LK) `sp_sphere:LK`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 20 | 20 |  |
| act | - | 1 |  |
| rec | 29 | 29 |  |
| hit | +6 | +72 | +66 |
| blk | -1 | -1 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl36_03_catch:155 timer0 {'LK': 60, 'HK': 60}`
- code timer: `sp_sphere:855 timer0 {'LK': 17, 'HK': 17}`
- code timer: `sp_sphere:873 cancel_timer {'LK': 16, 'HK': 16}`

## Thanos (36): Death Sphere (HK) `sp_sphere:HK`

Input `236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 23 | 23 |  |
| act | - | 1 |  |
| rec | 35 | 35 |  |
| hit | +0 | +66 | +66 |
| blk | -7 | -7 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl36_03_catch:155 timer0 {'LK': 60, 'HK': 60}`
- code timer: `sp_sphere:855 timer0 {'LK': 17, 'HK': 17}`
- code timer: `sp_sphere:873 cancel_timer {'LK': 16, 'HK': 16}`

## Thanos (36): Gauntlet Reality `sp_reality:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 16 |  |
| act | - | 1 |  |
| rec | 176 | 176 |  |
| hit | Launch | KD |  |
| blk | -150 | -112 | +38 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl36_01_move:104 timer0 {'LP': 1, 'HP': 1}`
- code timer: `pls36_03_move:121 timer0 {'LP': 60, 'HP': 60}`
- code timer: `shl36_01_start:121 timer0 {'LP': 20, 'HP': 20}`
- code timer: `pls36_03_move:122 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl36_01_wait:145 timer1 {'LP': 49152, 'HP': 49152}`
- code timer: `shl36_01_rush_end:210 timer0 {'LP': 30, 'HP': 30}`
- code timer: `reality_wait:932 timer0 {'LP': 180, 'HP': 180}`

## Thanos (36): Gauntlet Space `sp_space:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 27 | +12 |
| act | - | 1 |  |
| rec | 185 | 172 | -13 |
| hit | HKD | HKD |  |
| blk | -168 | -40 | +128 |
| vs air | HKD | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `pls36_01_init0:117 timer0 {'LK': 140, 'HK': 140}`
- code timer: `pls36_01_init0:118 timer1 {'LK': 0, 'HK': 0}`
- code timer: `pls36_03_move:121 timer0 {'LK': 60, 'HK': 60}`
- code timer: `pls36_03_move:122 timer1 {'LK': 0, 'HK': 0}`
- code timer: `pls36_01_init1:136 timer0 {'LK': 130, 'HK': 130}`
- code timer: `pls36_01_init1:137 timer1 {'LK': 258, 'HK': 258}`
- code timer: `pls36_01_move1:207 timer0 {'LK': 0, 'HK': 0}`
- code timer: `space_wait:1031 timer0 {'LK': 185, 'HK': 185}`
- code timer: `space_wait:1032 timer1 {'LK': 0, 'HK': 0}`

## Thanos (36): Power Gem `sp_power:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | - | 1 |  |
| rec | 70 | 70 |  |
| hit | Launch | Launch |  |
| blk | +12 | +13 | +1 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `pls36_03_move:121 timer0 {'LP': 60, 'HP': 60}`
- code timer: `pls36_03_move:122 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl36_00_head_grow:219 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl36_00_head_fly:256 timer0 {'LP': 48, 'HP': 48}`
- code timer: `shl36_00_head_fly:257 timer1 {'LP': 0, 'HP': 0}`
- code timer: `power_wait:1122 timer0 {'LP': 1, 'HP': 1}`
- code timer: `power_start:1144 timer0 {'LP': 17, 'HP': 17}`

## Thanos (36): Soul Gem `sp_soul:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | - | 1 |  |
| rec | 8 | 210 | +202 |
| hit | +14 | HKD |  |
| blk | +20 | -57 | -77 |
| vs air | Launch | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl36_04_init:98 timer1 {'LK': 20, 'HK': 20}`
- code timer: `pls36_03_move:121 timer0 {'LK': 60, 'HK': 60}`
- code timer: `pls36_03_move:122 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl36_04_fly:147 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl36_04_fly:151 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl36_04_catch:178 timer0 {'LK': 120, 'HK': 120}`
- code timer: `shl36_04_catch:179 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl36_04_hold:213 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl36_04_hold:217 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shl36_04_free:257 timer0 {'LK': 50, 'HK': 50}`
- code timer: `shl36_04_flash_set:373 timer1 {'LK': 32, 'HK': 32}`
- code timer: `soul_wait:1221 timer0 {'LK': 420, 'HK': 420}`
- code timer: `soul_start:1235 timer0 {'LK': 420, 'HK': 420}`
