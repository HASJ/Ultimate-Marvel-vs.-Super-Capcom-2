# Computed versus measured mismatches: Amingo (15)

6 move(s) where the in-game measurement differs from the computed frame data.

## Amingo (15): Crouch HP `norm_2hp`

Input `2HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 20(8) | 20(8) |  |
| rec | 16 | 16 |  |
| hit | +9 | -7 | -16 |
| blk | +2 | +2 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff

## Amingo (15): Crouch HK `norm_2hk`

Input `2HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | 12(6) | 12(6) |  |
| rec | 18 | 18 |  |
| hit | KD | KD |  |
| blk | +2 | -7 | -9 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

## Amingo (15): Midori no Kanki (LP) `sp_midori:LP`

Input `214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | 2 | 35(25) |  |
| rec | 12 | 27 | +15 |
| hit | Launch | KD |  |
| blk | +4 | -18 | -22 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `midori_start:1631 timer0 {'LP': 32}`
- code timer: `midori_start:1632 timer1 {'LP': 27}`
- code timer: `midori_start:1641 timer0 {'HP': 24}`
- code timer: `midori_start:1642 timer1 {'HP': 19}`

## Amingo (15): Midori no Kanki (HP) `sp_midori:HP`

Input `214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | 2 | 27(17) |  |
| rec | 12 | 27 | +15 |
| hit | Launch | KD |  |
| blk | +4 | -14 | -18 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `midori_start:1631 timer0 {'LP': 32}`
- code timer: `midori_start:1632 timer1 {'LP': 27}`
- code timer: `midori_start:1641 timer0 {'HP': 24}`
- code timer: `midori_start:1642 timer1 {'HP': 19}`

## Amingo (15): Taiyou no Megumi `sp_taiyou:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | 2 | 66(36) |  |
| rec | - | 46 |  |
| hit | Launch | KD |  |
| blk | - | -32 |  |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `pls15_02_wait:110 timer0 {'LK': 21, 'HK': 21}`
- code timer: `taiyou_init:1249 timer0 {'LK': 60, 'HK': 60}`
- code timer: `taiyou_init:1250 timer1 {'LK': 40, 'HK': 40}`

## Amingo (15): Shokubutsu no Okite `sp_okite:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 21 | -1 |
| act | - | 1 |  |
| rec | 246 | 258 | +12 |
| hit | Launch | KD |  |
| blk | -229 | +0 | +229 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl15_02_reach:125 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl15_02_reach:144 timer0 {'LP': 0, 'HP': 0}`
- code timer: `okite_reach_start:1401 timer0 {'LP': 120, 'HP': 120}`
- code timer: `okite_catch_pull:1467 timer0 {'LP': 24, 'HP': 24}`
