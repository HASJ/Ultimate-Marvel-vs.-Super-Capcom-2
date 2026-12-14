# Computed versus measured mismatches: Anakaris (04)

4 move(s) where the in-game measurement differs from the computed frame data.

## Anakaris (04): Stand MP `norm_5mp`

Input `5MP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 6 | 6 |  |
| act | 5 | 5 |  |
| rec | 16 | 16 |  |
| hit | -2 | +0 | +2 |
| blk | -7 | -5 | +2 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit,keep_act,chain

## Anakaris (04): Pharaoh Magic `sp_magic:*`

Input `HK, LP, 2, LK, HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 201 | 350 | +149 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `magic_init:1449 timer0 {'LP': 0, 'HP': 0}`
- code timer: `magic_init:1450 timer1 {'LP': 0, 'HP': 0}`
- code timer: `magic_shot:1514 timer1 {'LP': 0, 'HP': 0}`
- code timer: `magic_shot:1522 timer1 {'LP': 96, 'HP': 96}`
- code timer: `magic_wait:1549 timer1 {'LP': 43, 'HP': 43}`

## Anakaris (04): Pharaoh Illusion `sp_illusion:*`

Input `LP, LP, 6, LK, HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | 8 | 9 | +1 |
| rec | - | 0 |  |
| hit | Wall | Launch |  |
| blk | - | +9 |  |
| vs downed | OTG | OTG |  |
- code timer: `shl04_05_init:94 timer1 {'LP': 0, 'HP': 0}`
- code timer: `fly_move:1724 timer1 {'LP': 0, 'HP': 0}`
- code timer: `illusion_init:1756 timer1 {'LP': 0, 'HP': 0}`
- code timer: `illusion_rise:1805 timer0 {'LP': 32, 'HP': 32}`
- code timer: `illusion_appear:1837 timer0 {'LP': 180, 'HP': 180}`

## Anakaris (04): Pharaoh Magic (air) `sp_magic_air:*`

Input `air HK, LP, 2, LK, HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 205 | 225 | +20 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `magic_init:1449 timer0 {'LP': 0, 'HP': 0}`
- code timer: `magic_init:1450 timer1 {'LP': 0, 'HP': 0}`
- code timer: `magic_shot:1514 timer1 {'LP': 0, 'HP': 0}`
- code timer: `magic_shot:1522 timer1 {'LP': 96, 'HP': 96}`
- code timer: `magic_wait:1549 timer1 {'LP': 43, 'HP': 43}`
