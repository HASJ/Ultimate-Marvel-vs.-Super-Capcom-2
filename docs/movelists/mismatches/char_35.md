# Computed versus measured mismatches: Blackheart (35)

11 move(s) where the in-game measurement differs from the computed frame data.

## Blackheart (35): Stand HP `norm_5hp`

Input `5HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 17 |  |
| act | 2 | 2 |  |
| rec | 38 | 38 |  |
| hit | Launch | Launch |  |
| blk | -22 | +12 | +34 |
| vs air | Launch | Launch |  |

## Blackheart (35): Stand HK `norm_5hk`

Input `5HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 14 | 14 |  |
| rec | 44 | 44 |  |
| hit | -33 | Freeze |  |
| blk | -40 | +6 | +46 |
| vs air | Launch | Freeze |  |
| vs downed | OTG | OTG |  |

## Blackheart (35): Crouch HP `norm_2hp`

Input `2HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 13 |  |
| act | 26(14) | 26(14) |  |
| rec | 23 | 23 |  |
| hit | -6 | Launch |  |
| blk | -13 | +15 | +28 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Blackheart (35): Dark Thunder (LP) `sp_thunder:LP`

Input `41236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 18 | 18 |  |
| act | - | 1 |  |
| rec | 86 | 86 |  |
| hit | KD | KD |  |
| blk | -61 | -55 | +6 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `thunder_init:1277 timer0 {'LP': 80, 'HP': 80}`

## Blackheart (35): Dark Thunder (HP) `sp_thunder:HP`

Input `41236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 18 | 18 |  |
| act | - | 1 |  |
| rec | 86 | 86 |  |
| hit | KD | KD |  |
| blk | -61 | -61 |  |
| vs air | KD | KD |  |

Harness note: unblocked
- code timer: `thunder_init:1277 timer0 {'LP': 80, 'HP': 80}`

## Blackheart (35): Inferno (LP) `sp_inferno:LP`

Input `63214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 33 |  |
| act | - | 1 |  |
| rec | - | 79 |  |
| hit | - | KD |  |
| blk | - | -59 |  |
- code timer: `inferno_init:1324 timer0 {'LP': 112, 'HP': 112}`
- code timer: `inferno_move:1341 cancel_timer {'LP': 16, 'HP': 16}`

## Blackheart (35): Inferno (HP) `sp_inferno:HP`

Input `63214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 33 |  |
| act | - | 1 |  |
| rec | - | 79 |  |
| hit | - | KD |  |
| blk | - | -59 |  |

Harness note: st_from_hit
- code timer: `inferno_init:1324 timer0 {'LP': 112, 'HP': 112}`
- code timer: `inferno_move:1341 cancel_timer {'LP': 16, 'HP': 16}`

## Blackheart (35): Heart of Darkness `sp_heart:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 19 | 19 |  |
| act | - | 1 |  |
| rec | 155 | 155 |  |
| hit | Launch | Launch |  |
| blk | -90 | -4 | +86 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `heart_wait:1089 timer0 {'LP': 128, 'HP': 128}`
- code timer: `heart_wait:1090 timer1 {'LP': 6, 'HP': 6}`
- code timer: `heart_move:1131 timer1 {'LP': 5, 'HP': 5}`

## Blackheart (35): Armageddon `sp_armageddon:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 32 |  |
| act | - | 1 |  |
| rec | - | 97 |  |
| hit | - | HKD |  |
| blk | - | +20 |  |

Harness note: st_from_hit
- code timer: `armageddon_init:1169 timer0 {'*': 112}`

## Blackheart (35): Judgement Day `sp_judgement:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 20 | 20 |  |
| act | - | 1 |  |
| rec | 119 | 119 |  |
| hit | KD | Launch |  |
| blk | -28 | -28 |  |
| vs air | KD | Launch |  |

Harness note: st_from_hit,unblocked
- code timer: `shl35_04_judgement_init:1327 timer0 {'LP': 48, 'HP': 48}`
- code timer: `judgement_init:1395 timer0 {'LP': 96, 'HP': 96}`
- code timer: `judgement_init:1396 timer1 {'LP': 2, 'HP': 2}`
- code timer: `shl35_04_jjudgement_init:1406 timer0 {'LP': 96, 'HP': 96}`
- code timer: `judgement_move:1434 timer1 {'LP': 4, 'HP': 4}`

## Blackheart (35): Judgement Day (air) `sp_judgement_air:*`

Input `air 214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 31 | 31 |  |
| act | - | 1 |  |
| rec | 119 | 119 |  |
| hit | KD | -21 |  |
| blk | - | -44 |  |
| vs air | KD | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl35_04_judgement_init:1327 timer0 {'LP': 48, 'HP': 48}`
- code timer: `judgement_init:1395 timer0 {'LP': 96, 'HP': 96}`
- code timer: `judgement_init:1396 timer1 {'LP': 2, 'HP': 2}`
- code timer: `shl35_04_jjudgement_init:1406 timer0 {'LP': 96, 'HP': 96}`
- code timer: `judgement_move:1434 timer1 {'LP': 4, 'HP': 4}`
