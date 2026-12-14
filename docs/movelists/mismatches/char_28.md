# Computed versus measured mismatches: Gambit (28)

11 move(s) where the in-game measurement differs from the computed frame data.

## Gambit (28): Kinetic Card (LP) `sp_card:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 23 | +1 |
| act | - | 1 |  |
| rec | 27 | 26 | -1 |
| hit | KD | KD |  |
| blk | -8 | -6 | +2 |
| vs air | KD | KD |  |

Harness note: st_from_hit
- code timer: `card_init:1197 timer0 {'LP': 0, 'HP': 0}`

## Gambit (28): Kinetic Card (HP) `sp_card:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 30 | 31 | +1 |
| act | - | 1 |  |
| rec | 27 | 26 | -1 |
| hit | KD | KD |  |
| blk | -8 | -6 | +2 |
| vs air | KD | KD |  |

Harness note: st_from_hit
- code timer: `card_init:1197 timer0 {'LP': 0, 'HP': 0}`

## Gambit (28): Trick Card (LP) `sp_trick:LP`

Input `214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 28 | 29 | +1 |
| act | - | 1 |  |
| rec | 30 | 29 | -1 |
| hit | KD | KD |  |
| blk | -11 | -11 |  |
| vs air | KD | KD |  |

Harness note: unblocked
- code timer: `trick_init:1277 timer0 {'LP': 0, 'HP': 0}`

## Gambit (28): Trick Card (HP) `sp_trick:HP`

Input `214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 36 | 37 | +1 |
| act | - | 1 |  |
| rec | 32 | 31 | -1 |
| hit | KD | KD |  |
| blk | -13 | -13 |  |
| vs air | KD | KD |  |

Harness note: unblocked
- code timer: `trick_init:1277 timer0 {'LP': 0, 'HP': 0}`

## Gambit (28): Cajun Slash (HP) `sp_slash:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 20 | 20 |  |
| act | 10 | 34(14) |  |
| rec | 6 | 6 |  |
| hit | +13 | KD |  |
| blk | +6 | +1 | -5 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec

## Gambit (28): Cajun Strike `sp_strike:*`

Input `[2]8+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 54 | 40 | -14 |
| act | 6 | 5 | -1 |
| rec | - | - |  |
| hit | KD | KD |  |
| blk | - | - |  |

Harness note: far_clock,keep_rec,whiffed,unblocked
- code timer: `strike_jump_set:1495 timer0 {'LK': 1, 'HK': 1}`
- code timer: `strike_jump_set:1509 timer1 {'LK': 20, 'HK': 20}`
- code timer: `strike_wall:1588 timer0 {'LK': 0, 'HK': 0}`

## Gambit (28): Cajun Escape `sp_escape:*`

Input `[2]8+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 51 | 38 | -13 |
| act | 6 | 6 |  |
| rec | 12 | 46 | +34 |
| hit | KD | KD |  |
| blk | +3 | +3 |  |

Harness note: whiffed,unblocked
- code timer: `strike_jump_set:1495 timer0 {'LP': 1, 'HP': 1}`
- code timer: `strike_jump_set:1509 timer1 {'LP': 20, 'HP': 20}`
- code timer: `escape_wall:1888 timer0 {'LP': 0, 'HP': 0}`
- code timer: `escape_dive:1915 timer0 {'LP': 1, 'HP': 1}`

## Gambit (28): Royal Flush `sp_royal:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 29 | 5 | -24 |
| act | - | 1 |  |
| rec | 211 | 164 | -47 |
| hit | KD | KD |  |
| blk | -192 | -50 | +142 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `royal_init:1664 timer0 {'LP': 0, 'HP': 0}`
- code timer: `royal_wait:1700 timer1 {'LP': 3, 'HP': 3}`
- code timer: `royal_move:1730 timer0 {'LP': 1, 'HP': 1}`

## Gambit (28): Cajun Explosion `sp_explosion:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 18 | 50 | +32 |
| act | - | 1 |  |
| rec | 39 | 34 | -5 |
| hit | KD | KD |  |
| blk | -21 | +11 | +32 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl28_01_3_init:308 timer1 {'*': 4}`
- code timer: `shl28_01_3_init:309 timer0 {'*': 1}`
- code timer: `explosion_init:1973 timer0 {'*': 33}`

## Gambit (28): Kinetic Card (air) (LP) `sp_card_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 26 | +1 |
| act | - | 1 |  |
| rec | 34 | 33 | -1 |
| hit | KD | KD |  |
| blk | - | -11 |  |
| vs air | KD | KD |  |

Harness note: st_from_hit
- code timer: `card_init:1197 timer0 {'LP': 0, 'HP': 0}`

## Gambit (28): Kinetic Card (air) (HP) `sp_card_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 31 | 32 | +1 |
| act | - | 1 |  |
| rec | 34 | 33 | -1 |
| hit | KD | KD |  |
| blk | - | -11 |  |
| vs air | KD | KD |  |

Harness note: st_from_hit
- code timer: `card_init:1197 timer0 {'LP': 0, 'HP': 0}`
