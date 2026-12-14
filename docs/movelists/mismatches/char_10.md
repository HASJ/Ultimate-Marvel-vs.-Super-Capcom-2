# Computed versus measured mismatches: Tron Bonne (10)

8 move(s) where the in-game measurement differs from the computed frame data.

## Tron Bonne (10): Stand HP `norm_5hp`

Input `5HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 34(14) | 34(14) |  |
| rec | 47 | 47 |  |
| hit | Launch | Launch |  |
| blk | -33 | -54 | -21 |
| vs air | Launch | Launch |  |

## Tron Bonne (10): Stand HK `norm_5hk`

Input `5HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | 2 | 2 |  |
| rec | 46 | 46 |  |
| hit | Launch | Launch |  |
| blk | -24 | +7 | +31 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Tron Bonne (10): Bonne Strike `sp_strike:*`

Input `236+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 36 | 18 | -18 |
| rec | - | 33 |  |
| hit | - | Launch |  |
| blk | - | -16 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff
- code timer: `strike_init:1446 timer1 {'LK': 1, 'HK': 1}`
- code timer: `strike_air_init:1548 timer1 {'LK': 1, 'HK': 1}`
- code timer: `strike_renda:1662 timer1 {'LK': 4, 'HK': 4}`

## Tron Bonne (10): Beacon Bomb (LP) `sp_beacon:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 44 | 44 |  |
| act | - | 1 |  |
| rec | 33 | 33 |  |
| hit | -9 | +149 | +158 |
| blk | -16 | -16 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl10_04_catch_hit:210 timer0 {'LP': 180, 'HP': 180}`
- code timer: `pls10_00_beacon_head_init:249 timer1 {'LP': 10}`
- code timer: `pls10_00_beacon_head_init:253 timer1 {'LP': 9}`
- code timer: `shl10_04_ring_set:278 timer1 {'LP': 10, 'HP': 10}`
- code timer: `shl10_04_ring_init:345 timer0 {'LP': 10, 'HP': 10}`
- code timer: `shl10_04_ring_init:346 timer1 {'LP': 3200, 'HP': 3200}`
- code timer: `pls10_00_beacon_up_head_init:366 timer1 {'HP': 10}`
- code timer: `pls10_00_beacon_up_head_init:370 timer1 {'HP': 9}`
- code timer: `shl10_04_ring_shrink:372 timer0 {'LP': 6, 'HP': 6}`
- code timer: `shl10_04_ring_out:386 timer0 {'LP': 6, 'HP': 6}`
- code timer: `shl10_04_ring_in:400 timer0 {'LP': 6, 'HP': 6}`
- code timer: `shl10_04_bot_jump:485 timer0 {'LP': 0, 'HP': 0}`

## Tron Bonne (10): Beacon Bomb (HP) `sp_beacon:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 44 | 44 |  |
| act | - | 1 |  |
| rec | 33 | 33 |  |
| hit | -9 | +149 | +158 |
| blk | -16 | -16 |  |
| vs air | Launch | Launch |  |

Harness note: unblocked
- code timer: `shl10_04_catch_hit:210 timer0 {'LP': 180, 'HP': 180}`
- code timer: `pls10_00_beacon_head_init:249 timer1 {'LP': 10}`
- code timer: `pls10_00_beacon_head_init:253 timer1 {'LP': 9}`
- code timer: `shl10_04_ring_set:278 timer1 {'LP': 10, 'HP': 10}`
- code timer: `shl10_04_ring_init:345 timer0 {'LP': 10, 'HP': 10}`
- code timer: `shl10_04_ring_init:346 timer1 {'LP': 3200, 'HP': 3200}`
- code timer: `pls10_00_beacon_up_head_init:366 timer1 {'HP': 10}`
- code timer: `pls10_00_beacon_up_head_init:370 timer1 {'HP': 9}`
- code timer: `shl10_04_ring_shrink:372 timer0 {'LP': 6, 'HP': 6}`
- code timer: `shl10_04_ring_out:386 timer0 {'LP': 6, 'HP': 6}`
- code timer: `shl10_04_ring_in:400 timer0 {'LP': 6, 'HP': 6}`
- code timer: `shl10_04_bot_jump:485 timer0 {'LP': 0, 'HP': 0}`

## Tron Bonne (10): Kobun Launch `sp_kobun:*`

Input `623+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 20 | 20 |  |
| act | - | 1 |  |
| rec | 35 | 35 |  |
| hit | -7 | -7 |  |
| blk | -8 | -8 |  |

Harness note: whiffed,unblocked

## Tron Bonne (10): King Kobun `sp_king:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 12 |  |
| act | - | 1 |  |
| rec | - | 138 |  |
| hit | - | Launch |  |
| blk | - | -88 |  |

Harness note: st_from_hit

## Tron Bonne (10): Bonne Strike (air) `sp_strike_air:*`

Input `air 236+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 36 | 18 | -18 |
| rec | - | 20 |  |
| hit | - | -20 |  |
| blk | - | -14 |  |
| vs air | Launch | Launch |  |
- code timer: `strike_init:1446 timer1 {'LK': 1, 'HK': 1}`
- code timer: `strike_air_init:1548 timer1 {'LK': 1, 'HK': 1}`
- code timer: `strike_renda:1662 timer1 {'LK': 4, 'HK': 4}`
