# Computed versus measured mismatches: Rogue (0a)

19 move(s) where the in-game measurement differs from the computed frame data.

## Rogue (0a): Crouch MP `norm_2mp`

Input `2MP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 10 | 10 |  |
| rec | 10 | 10 |  |
| hit | -1 | +1 | +2 |
| blk | -2 | -1 | +1 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit,keep_act,chain

## Rogue (0a): Jump Down HK `cmd_j_2hk`

Input `j.2HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | 4 | 11 | +7 |
| rec | - | 6 |  |
| hit | - | +14 |  |
| blk | - | +7 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Rogue (0a): Repeating Punches (LP) `sp_repeat:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 9 |  |
| act | - | 37(22) |  |
| rec | - | 28 |  |
| hit | - | Launch |  |
| blk | - | -28 |  |

## Rogue (0a): Repeating Punches (HP) `sp_repeat:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 9 |  |
| act | - | 52(25) |  |
| rec | - | 28 |  |
| hit | - | Launch |  |
| blk | - | -28 |  |

Harness note: far_whiff

## Rogue (0a): Leap (Ken's power) (LK) `sp_leap:LK`

Input `236+LK`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 47 | - |  |
| hit | - | - |  |
| blk | - | - |  |

## Rogue (0a): Leap (Ken's power) (HK) `sp_leap:HK`

Input `236+HK`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 74 | - |  |
| hit | - | - |  |
| blk | - | - |  |

## Rogue (0a): Power Drain (LK) `sp_drain:LK`

Input `214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 37 | 47 | +10 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `pls0a_02_init:73 timer0 {'LK': 0, 'HK': 0}`
- code timer: `pls0a_02_init:90 timer1 {'LK': 23, 'HK': 23}`
- code timer: `drain_wait:1396 timer0 {'LK': 16, 'HK': 16}`

## Rogue (0a): Power Drain (HK) `sp_drain:HK`

Input `214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 37 | 47 | +10 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `pls0a_02_init:73 timer0 {'LK': 0, 'HK': 0}`
- code timer: `pls0a_02_init:90 timer1 {'LK': 23, 'HK': 23}`
- code timer: `drain_wait:1396 timer0 {'LK': 16, 'HK': 16}`

## Rogue (0a): Screw Piledriver (Zangief's power) `sp_screw:*`

Input `360+P`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 38 | - |  |
| hit | - | - |  |
| blk | - | - |  |

## Rogue (0a): Rising Repeating Punches (LP) `sp_rising:LP`

Input `623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 4 |  |
| act | - | 36(24) |  |
| rec | - | 29 |  |
| hit | - | KD |  |
| blk | - | -47 |  |
- code timer: `rising_init:1560 timer1 {'LP': 0, 'HP': 0}`
- code timer: `rising_move:1584 timer1 {'LP': 0, 'HP': 0}`

## Rogue (0a): Rising Repeating Punches (HP) `sp_rising:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 13 |  |
| act | - | 36(24) |  |
| rec | - | 29 |  |
| hit | - | KD |  |
| blk | - | -47 |  |
- code timer: `rising_init:1560 timer1 {'LP': 0, 'HP': 0}`
- code timer: `rising_move:1584 timer1 {'LP': 0, 'HP': 0}`

## Rogue (0a): Dive Punch (LK) `sp_dive:LK`

Input `623+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 59 | 59 |  |
| act | 25 | 25 |  |
| rec | 28 | 28 |  |
| hit | KD | KD |  |
| blk | -35 | -11 | +24 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec
- code timer: `pls0a_02_init:73 timer0 {'LK': 0, 'HK': 0}`
- code timer: `pls0a_02_init:90 timer1 {'LK': 23, 'HK': 23}`

## Rogue (0a): Dive Punch (HK) `sp_dive:HK`

Input `623+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 69 | 69 |  |
| act | 34 | 34 |  |
| rec | 28 | 28 |  |
| hit | KD | KD |  |
| blk | -44 | -14 | +30 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `pls0a_02_init:73 timer0 {'LK': 0, 'HK': 0}`
- code timer: `pls0a_02_init:90 timer1 {'LK': 23, 'HK': 23}`

## Rogue (0a): Goodnight Sugah `sp_sugah:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | 16 | 16 |  |
| rec | 30 | 30 |  |
| hit | -34 | KD |  |
| blk | -20 | -13 | +7 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `shl0a_00_init:85 timer1 {'LP': 200, 'HP': 200}`
- code timer: `sugah_dash_init:1937 timer0 {'LP': 24, 'HP': 24}`
- code timer: `sugah_catch:2014 timer0 {'LP': 18, 'HP': 18}`
- code timer: `sugah_rise:2050 timer0 {'LP': 64, 'HP': 64}`

## Rogue (0a): Shun Goku Satsu (Akuma's power) `sp_shungoku:*`

Input `LP, LP, 6, LK, HP`, status SKIP.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 79 | - |  |
| hit | - | - |  |
| blk | - | - |  |
- code timer: `shungoku_init:2352 timer0 {'*': 32}`
- code timer: `shungoku_init:2353 timer1 {'*': 6}`
- code timer: `shungoku_hold:2421 timer0 {'*': 64}`
- code timer: `shungoku_hold:2422 timer1 {'*': 0}`
- code timer: `shungoku_drain:2457 timer0 {'*': 64}`
- code timer: `shungoku_catch_set:3059 timer0 {'*': 16}`

## Rogue (0a): Repeating Punches (air) (LP) `sp_repeat_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 9 |  |
| act | - | 37(22) |  |
| rec | - | 41 |  |
| hit | - | -44 |  |
| blk | - | -45 |  |

## Rogue (0a): Repeating Punches (air) (HP) `sp_repeat_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 9 |  |
| act | - | 52(25) |  |
| rec | - | 41 |  |
| hit | - | -44 |  |
| blk | - | -45 |  |

## Rogue (0a): Power Drain (air) (LK) `sp_drain_air:LK`

Input `air 214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 20 | 51 | +31 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `pls0a_02_init:73 timer0 {'LK': 0, 'HK': 0}`
- code timer: `pls0a_02_init:90 timer1 {'LK': 23, 'HK': 23}`
- code timer: `drain_wait:1396 timer0 {'LK': 16, 'HK': 16}`

## Rogue (0a): Power Drain (air) (HK) `sp_drain_air:HK`

Input `air 214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 20 | 51 | +31 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `pls0a_02_init:73 timer0 {'LK': 0, 'HK': 0}`
- code timer: `pls0a_02_init:90 timer1 {'LK': 23, 'HK': 23}`
- code timer: `drain_wait:1396 timer0 {'LK': 16, 'HK': 16}`
