# Computed versus measured mismatches: Silver Samurai (2f)

7 move(s) where the in-game measurement differs from the computed frame data.

## Silver Samurai (2f): Shuriken `sp_shuriken:*`

Input `236+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | - | 1 |  |
| rec | 49 | 49 |  |
| hit | -31 | -11 | +20 |
| blk | -25 | -4 | +21 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl2f_00_init:91 timer0 {'LP': 64, 'HP': 64}`
- code timer: `shl2f_00_init:92 timer1 {'LP': 100, 'HP': 100}`
- code timer: `shl2f_00_move:202 timer1 {'LP': 1000, 'HP': 1000}`
- code timer: `sp_shuriken:914 cancel_timer {'LP': 16, 'HP': 16}`

## Silver Samurai (2f): Hyakuretsutou `sp_rapid:*`

Input `P mash`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 1 | 5 | +4 |
| act | - | 53(23) |  |
| rec | - | 17 |  |
| hit | Launch | -3 |  |
| blk | - | -11 |  |
| vs air | Launch | Launch |  |
- code timer: `rapid_init:1092 timer0 {'LP': 30, 'HP': 30}`

## Silver Samurai (2f): Running Hyakuretsutou `sp_dash:*`

Input `6,6+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 1 | 1 |  |
| act | 48(24) | 43(23) |  |
| rec | 66 | 66 |  |
| hit | Launch | Launch |  |
| blk | -49 | -48 | +1 |
| vs air | Launch | Launch |  |

Harness note: far_clock,keep_rec

## Silver Samurai (2f): Raimeiken `sp_raimei:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 21 | +10 |
| act | - | 1 |  |
| rec | 136 | 125 | -11 |
| hit | Launch | Launch |  |
| blk | -119 | -3 | +116 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `raimei_init:987 timer0 {'LK': 128, 'HK': 128}`
- code timer: `raimei_init:988 timer1 {'LK': 30, 'HK': 30}`

## Silver Samurai (2f): Cho-Shuriken `sp_hshuriken:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | - | 1 |  |
| rec | 77 | 77 |  |
| hit | Launch | Launch |  |
| blk | -57 | -42 | +15 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl2f_00_init:91 timer0 {'LP': 64, 'HP': 64}`
- code timer: `shl2f_00_init:92 timer1 {'LP': 100, 'HP': 100}`
- code timer: `shl2f_00_move:202 timer1 {'LP': 1000, 'HP': 1000}`

## Silver Samurai (2f): Toki-Rai / Toki-Hyo / Toki-En (P / LK / HK) `sp_elem_k:*`

Input `214+KK/PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 96 | 95 | -1 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `pls2f_03_init:57 timer0 {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`
- code timer: `pls2f_03_move:75 timer0 {'LP': 8, 'LK': 8, 'HP': 8, 'HK': 8}`
- code timer: `pls2f_04_init:121 timer0 {'LP': 0, 'LK': 0, 'HP': 0, 'HK': 0}`
- code timer: `pls2f_04_move:157 timer0 {'LP': 8, 'LK': 8, 'HP': 8, 'HK': 8}`
- code timer: `elem_k_init:1639 timer0 {'LP': 32, 'LK': 32, 'HP': 32, 'HK': 32}`

## Silver Samurai (2f): Cho-Shuriken (air) `sp_hshuriken_air:*`

Input `air 236+PP`, status NO_ATTACK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | - |  |
| act | - | - |  |
| rec | 35 | - |  |
| hit | Launch | - |  |
| blk | - | - |  |

Harness note: hyper_not_started
- code timer: `shl2f_00_init:91 timer0 {'LP': 64, 'HP': 64}`
- code timer: `shl2f_00_init:92 timer1 {'LP': 100, 'HP': 100}`
- code timer: `shl2f_00_move:202 timer1 {'LP': 1000, 'HP': 1000}`
