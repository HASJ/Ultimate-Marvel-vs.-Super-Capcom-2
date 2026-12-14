# Computed versus measured mismatches: Ryu (00)

10 move(s) where the in-game measurement differs from the computed frame data.

## Ryu (00): Jumping Kick `cmd_6_hk`

Input `6+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 19 | 19 |  |
| act | 2 | 2 |  |
| rec | 4 | 14 | +10 |
| hit | +6 | -4 | -10 |
| blk | +5 | -5 | -10 |
| vs air | Launch | Launch |  |

## Ryu (00): Hadouken (LP) `sp_hadou:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | - | 1 |  |
| rec | 41 | 41 |  |
| hit | -10 | -10 |  |
| blk | -17 | -17 |  |
| vs air | Launch | Launch |  |

## Ryu (00): Hadouken (HP) `sp_hadou:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | - | 1 |  |
| rec | 43 | 43 |  |
| hit | -12 | -12 |  |
| blk | -19 | -19 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit

## Ryu (00): Air Tatsumaki Senpuukyaku (LK) `sp_jtatsu:LK`

Input `air 214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 3 | 3 |  |
| rec | 9 | 31 | +22 |
| hit | Launch | Launch |  |
| blk | - | +8 |  |
| vs air | Launch | Launch |  |
- code timer: `jtatsu_init:1350 timer0 {'LK': 0, 'HK': 2}`

## Ryu (00): Air Tatsumaki Senpuukyaku (HK) `sp_jtatsu:HK`

Input `air 214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 3 | 27(9) |  |
| rec | 9 | 7 | -2 |
| hit | Launch | Launch |  |
| blk | - | +8 |  |
| vs air | Launch | Launch |  |
- code timer: `jtatsu_init:1350 timer0 {'LK': 0, 'HK': 2}`

## Ryu (00): Air Hadouken (LP) `sp_jhadou:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | - | 1 |  |
| rec | 49 | 49 |  |
| hit | - | -18 |  |
| blk | - | -25 |  |
| vs air | Launch | Launch |  |

Harness note: air_low

## Ryu (00): Air Hadouken (HP) `sp_jhadou:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | - | 1 |  |
| rec | 55 | 55 |  |
| hit | - | -24 |  |
| blk | - | -31 |  |
| vs air | Launch | Launch |  |

Harness note: air_low

## Ryu (00): Shinkuu Hadouken `sp_shinkuu:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 27 | 27 |  |
| act | - | 1 |  |
| rec | 57 | 111 | +54 |
| hit | KD | KD |  |
| blk | -40 | -16 | +24 |
| vs air | KD | KD |  |

Harness note: st_from_hit
- code timer: `pls00_01_init:86 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shinkuu_init:1509 timer0 {'LP': 64, 'HP': 64}`

## Ryu (00): Shin Shoryuken `sp_shin_shouryu:*`

Input `623+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 16 |  |
| act | 42 | 42 |  |
| rec | 43 | 43 |  |
| hit | KD | KD |  |
| blk | -66 | -56 | +10 |
| vs air | KD | KD |  |
- code timer: `shin_shouryu_init:1830 timer0 {'*': 0}`
- code timer: `shin_shouryu_dash:1876 timer1 {'*': 1}`
- code timer: `shin_shouryu_dash:1882 timer1 {'*': 0}`

## Ryu (00): Shinkuu Hadouken (air) `sp_shinkuu_air:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | - | 1 |  |
| rec | 77 | 131 | +54 |
| hit | KD | KD |  |
| blk | - | -36 |  |
| vs air | KD | KD |  |

Harness note: air_low
- code timer: `pls00_01_init:86 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shinkuu_init:1509 timer0 {'LP': 64, 'HP': 64}`
