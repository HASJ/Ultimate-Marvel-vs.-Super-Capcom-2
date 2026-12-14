# Computed versus measured mismatches: Zangief (01)

6 move(s) where the in-game measurement differs from the computed frame data.

## Zangief (01): Jump Down LP (dive) `cmd_j_2lp`

Input `j.2LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | 7 | 9 | +2 |
| rec | - | 45 |  |
| hit | KD | KD |  |
| blk | - | -32 |  |

## Zangief (01): Banishing Flat (LP) `sp_banish:LP`

Input `623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | - | 1 |  |
| rec | 35 | 35 |  |
| hit | -5 | -5 |  |
| blk | -6 | -6 |  |
| vs air | Launch | Launch |  |

## Zangief (01): Banishing Flat (HP) `sp_banish:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | - | 1 |  |
| rec | 35 | 35 |  |
| hit | -5 | -5 |  |
| blk | -6 | -6 |  |
| vs air | Launch | Launch |  |

## Zangief (01): Vodka Fire (Mecha Zangief) (LP) `sp_vodka:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 26 | 26 |  |
| act | - | 1 |  |
| rec | 69 | 69 |  |
| hit | KD | KD |  |
| blk | -15 | -15 |  |
| vs air | KD | KD |  |

Harness note: st_from_hit,unblocked
- code timer: `shl01_01_init:59 timer0 {'LP': 30, 'HP': 60}`
- code timer: `shl01_01_move:95 timer0 {'LP': 1, 'HP': 1}`

## Zangief (01): Vodka Fire (Mecha Zangief) (HP) `sp_vodka:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 26 | 26 |  |
| act | - | 1 |  |
| rec | 93 | 93 |  |
| hit | KD | KD |  |
| blk | -15 | -15 |  |
| vs air | KD | KD |  |

Harness note: st_from_hit,unblocked
- code timer: `shl01_01_init:59 timer0 {'LP': 30, 'HP': 60}`
- code timer: `shl01_01_move:95 timer0 {'LP': 1, 'HP': 1}`

## Zangief (01): Siberian Blizzard (Mecha Zangief) `sp_blizzard:*`

Input `360+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 51 | 51 |  |
| rec | 46 | 46 |  |
| hit | Launch | Launch |  |
| blk | -79 | -76 | +3 |
| vs air | Launch | Launch |  |
