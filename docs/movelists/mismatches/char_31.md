# Computed versus measured mismatches: Spiral (31)

8 move(s) where the in-game measurement differs from the computed frame data.

## Spiral (31): Stand HP `norm_5hp`

Input `5HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | 21(18) | 21(18) |  |
| rec | 26 | 26 |  |
| hit | -18 | -5 | +13 |
| blk | -23 | -20 | +3 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Spiral (31): Dancing Sword: the swords come out `sp_sword:*`

Input `63214+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 6 | 21 | +15 |
| act | - | 1 |  |
| rec | 39 | 24 | -15 |
| hit | -22 | -22 |  |
| blk | -16 | -16 |  |

Harness note: whiffed,unblocked
- code timer: `shl31_00_shake:446 timer0 {'LP': 20, 'HP': 20}`
- code timer: `shl31_00_shake:447 timer1 {'LP': 7, 'HP': 7}`

## Spiral (31): Tsurugi Tobashi `sp_tobashi:*`

Input `236+any`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 1 |  |
| act | - | 1 |  |
| rec | - | 46 |  |
| hit | - | -4 |  |
| blk | - | -6 |  |

Harness note: st_from_hit

## Spiral (31): Teleport Dance `sp_tele:*`

Input `214+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 47 | 64 | +17 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `tele_out:1395 timer0 {'*': 16}`
- code timer: `tele_out:1396 timer1 {'*': 0}`
- code timer: `tele_wait:1413 timer1 {'*': 1}`
- code timer: `tele_wait:1414 timer1 {'*': 2}`
- code timer: `tele_wait:1415 timer1 {'*': 3}`
- code timer: `tele_wait:1416 timer1 {'*': 4}`

## Spiral (31): Stampede Sword `sp_stampede:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 24 | 39 | +15 |
| act | - | 1 |  |
| rec | 141 | 126 | -15 |
| hit | -118 | -18 | +100 |
| blk | -125 | -24 | +101 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl31_01_shake:261 timer0 {'LP': 20, 'HP': 20}`
- code timer: `shl31_01_shake:262 timer1 {'LP': 7, 'HP': 7}`
- code timer: `stampede_move:2281 timer0 {'LP': 10, 'HP': 10}`
- code timer: `stampede_move:2282 timer1 {'LP': 3, 'HP': 3}`
- code timer: `stampede_end:2302 timer0 {'LP': 30, 'HP': 30}`

## Spiral (31): Dancing Sword (air) `sp_sword_air:*`

Input `air 63214+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 6 | 21 | +15 |
| act | - | 1 |  |
| rec | 39 | 24 | -15 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed,unblocked
- code timer: `shl31_00_shake:446 timer0 {'LP': 20, 'HP': 20}`
- code timer: `shl31_00_shake:447 timer1 {'LP': 7, 'HP': 7}`

## Spiral (31): Tsurugi Tobashi (air) `sp_tobashi_air:*`

Input `air 236+any`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 1 |  |
| act | - | 1 |  |
| rec | - | 46 |  |
| hit | - | -15 |  |
| blk | - | -9 |  |

## Spiral (31): Teleport Dance (air) `sp_tele_air:*`

Input `air 214+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 61 | 64 | +3 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `tele_out:1395 timer0 {'*': 16}`
- code timer: `tele_out:1396 timer1 {'*': 0}`
- code timer: `tele_wait:1413 timer1 {'*': 1}`
- code timer: `tele_wait:1414 timer1 {'*': 2}`
- code timer: `tele_wait:1415 timer1 {'*': 3}`
- code timer: `tele_wait:1416 timer1 {'*': 4}`
