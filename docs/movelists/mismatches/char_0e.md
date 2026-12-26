# Computed versus measured mismatches: Venom (0e)

9 move(s) where the in-game measurement differs from the computed frame data.

## Venom (0e): Venom Fang (LP) `sp_fang:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 50 | 19 | -31 |
| rec | - | 23 |  |
| hit | - | Launch |  |
| blk | - | -8 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `fang_init:920 timer0 {'LP': 1, 'HP': 1}`
- code timer: `fang_move:977 timer0 {'LP': 0, 'HP': 0}`

## Venom (0e): Venom Fang (HP) `sp_fang:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | 61 | 29 | -32 |
| rec | - | 23 |  |
| hit | - | Launch |  |
| blk | - | -9 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `fang_init:920 timer0 {'LP': 1, 'HP': 1}`
- code timer: `fang_move:977 timer0 {'LP': 0, 'HP': 0}`

## Venom (0e): Venom Rush (LK) `sp_rush:LK`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 24 | +8 |
| act | - | 1 |  |
| rec | 16 | 56 | +40 |
| hit | Launch | Launch |  |
| blk | +7 | -21 | -28 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `pls0e_01_init:74 timer0 {'LK': 8, 'HK': 8}`
- code timer: `pls0e_01_hold:130 timer0 {'LK': 8, 'HK': 8}`

## Venom (0e): Web Throw (LP) `sp_webthrow:LP`

Input `63214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 23 | 23 |  |
| act | - | 1 |  |
| rec | 173 | 103 | -70 |
| hit | -162 | KD |  |
| blk | -156 | -156 |  |
| vs air | Launch | KD |  |

Harness note: st_from_hit,unblocked
- code timer: `webthrow_init:1107 timer0 {'LP': 0, 'HP': 0}`
- code timer: `webthrow_shot:1136 timer1 {'LP': 360, 'HP': 360}`
- code timer: `webthrow_shot:1138 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `webthrow_wait:1160 timer0 {'LP': 0, 'HP': 0}`
- code timer: `webthrow_wait:1161 timer1 {'LP': 0, 'HP': 0}`
- code timer: `webthrow_throw:1205 timer0 {'LP': 0, 'HP': 0}`
- code timer: `webthrow_throw:1220 timer0 {'LP': 0, 'HP': 0}`
- code timer: `webthrow_throw:1221 timer1 {'LP': 1, 'HP': 1}`

## Venom (0e): Web Throw (HP) `sp_webthrow:HP`

Input `63214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 23 | 23 |  |
| act | - | 1 |  |
| rec | 173 | 49 | -124 |
| hit | KD | KD |  |
| blk | -156 | -156 |  |

Harness note: whiffed,unblocked
- code timer: `webthrow_init:1107 timer0 {'LP': 0, 'HP': 0}`
- code timer: `webthrow_shot:1136 timer1 {'LP': 360, 'HP': 360}`
- code timer: `webthrow_shot:1138 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `webthrow_wait:1160 timer0 {'LP': 0, 'HP': 0}`
- code timer: `webthrow_wait:1161 timer1 {'LP': 0, 'HP': 0}`
- code timer: `webthrow_throw:1205 timer0 {'LP': 0, 'HP': 0}`
- code timer: `webthrow_throw:1220 timer0 {'LP': 0, 'HP': 0}`
- code timer: `webthrow_throw:1221 timer1 {'LP': 1, 'HP': 1}`

## Venom (0e): Venom Web `sp_web:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 72 |  |
| act | - | 59(34) |  |
| rec | - | - |  |
| hit | - | HKD |  |
| blk | - | -36 |  |
| vs air | Launch | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec
- code timer: `pls0e_04_grab_init:90 timer0 {'LP': 40, 'HP': 40}`
- code timer: `pls0e_04_mash:147 timer0 {'LP': 0, 'HP': 0}`
- code timer: `pls0e_04_mash:168 timer0 {'LP': 0, 'HP': 0}`
- code timer: `web_init:1361 timer0 {'LP': 16, 'HP': 16}`
- code timer: `web_init:1362 timer1 {'LP': 0, 'HP': 0}`
- code timer: `web_aim:1477 timer0 {'LP': 8, 'HP': 8}`

## Venom (0e): Death Bite `sp_bite:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 42 | 18 | -24 |
| act | 2 | 2 |  |
| rec | 21 | 84 | +63 |
| hit | KD | HKD |  |
| blk | -5 | -44 | -39 |
| vs air | KD | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl0e_02_init:60 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl0e_02_init:69 timer1 {'LK': 20, 'HK': 20}`
- code timer: `shl0e_02_hit:112 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl0e_02_hit_ck:161 timer0 {'LK': 1, 'HK': 1}`
- code timer: `bite_init:1658 timer0 {'LK': 0, 'HK': 0}`
- code timer: `bite_shot:1713 timer0 {'LK': 360, 'HK': 360}`

## Venom (0e): Venom Fang (air) (LP) `sp_fang_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 45 | 19 | -26 |
| rec | - | 23 |  |
| hit | Launch | Launch |  |
| blk | - | -13 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `fang_init:920 timer0 {'LP': 1, 'HP': 1}`
- code timer: `fang_move:977 timer0 {'LP': 0, 'HP': 0}`

## Venom (0e): Venom Fang (air) (HP) `sp_fang_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 31 | 30 | -1 |
| rec | - | - |  |
| hit | Launch | Launch |  |
| blk | - | -12 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec
- code timer: `fang_init:920 timer0 {'LP': 1, 'HP': 1}`
- code timer: `fang_move:977 timer0 {'LP': 0, 'HP': 0}`
