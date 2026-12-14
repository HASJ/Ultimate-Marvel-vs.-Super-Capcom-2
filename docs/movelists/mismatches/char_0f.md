# Computed versus measured mismatches: Doctor Doom (0f)

9 move(s) where the in-game measurement differs from the computed frame data.

## Doctor Doom (0f): Plasma Beam (LP) `sp_plasma:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 20 | 20 |  |
| act | - | 1 |  |
| rec | 43 | 43 |  |
| hit | Launch | Launch |  |
| blk | -40 | -16 | +24 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `plasma_gnd_move:1307 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `plasma_air_init:1340 timer0 {'LP': 48, 'HP': 48}`
- code timer: `plasma_air_move:1354 cancel_timer {'LP': 16, 'HP': 16}`

## Doctor Doom (0f): Plasma Beam (HP) `sp_plasma:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 20 | 20 |  |
| act | - | 1 |  |
| rec | 43 | 43 |  |
| hit | Launch | Launch |  |
| blk | -40 | -16 | +24 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `plasma_gnd_move:1307 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `plasma_air_init:1340 timer0 {'LP': 48, 'HP': 48}`
- code timer: `plasma_air_move:1354 cancel_timer {'LP': 16, 'HP': 16}`

## Doctor Doom (0f): Photon Shot `sp_photon:*`

Input `63214+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 28 | 28 |  |
| act | 4 | 4 |  |
| rec | 52 | 52 |  |
| hit | -31 | Launch |  |
| blk | -38 | -31 | +7 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Doctor Doom (0f): Molecular Shield `sp_shield:*`

Input `63214+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 2 |  |
| act | - | 1 |  |
| rec | - | 129 |  |
| hit | - | Launch |  |
| blk | - | -16 |  |

Harness note: st_from_hit
- code timer: `shield_wait:1538 timer0 {'LK': 36, 'HK': 36}`
- code timer: `shield_wait:1539 timer1 {'LK': 0, 'HK': 0}`
- code timer: `shield_shot:1554 timer0 {'LK': 90, 'HK': 90}`

## Doctor Doom (0f): Photon Array `sp_array:*`

Input `63214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 29 | 28 | -1 |
| act | 88(80) | 89(81) |  |
| rec | 21 | 21 |  |
| hit | -12 | HKD |  |
| blk | -19 | -38 | -19 |
| vs air | Launch | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `array_gnd_start:1622 timer0 {'LP': 90, 'HP': 90}`
- code timer: `array_gnd_start:1623 timer1 {'LP': 0, 'HP': 0}`
- code timer: `array_gnd_move:1654 timer1 {'LP': 10, 'HP': 10}`
- code timer: `array_air_start:1716 timer0 {'LP': 90, 'HP': 90}`
- code timer: `array_air_start:1717 timer1 {'LP': 0, 'HP': 0}`
- code timer: `array_air_move:1747 timer1 {'LP': 10, 'HP': 10}`

## Doctor Doom (0f): Electric Cage `sp_cage:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 25 |  |
| act | - | - |  |
| rec | 47 | 47 |  |
| hit | -23 | Launch |  |
| blk | -30 | -32 | -2 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `shl0f_00_fly:132 timer0 {'LP': 90, 'HP': 90}`
- code timer: `cage_move:1854 timer0 {'LP': 20, 'HP': 20}`

## Doctor Doom (0f): Sphere Flame `sp_flame:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 15 | -1 |
| act | 3 | 3 |  |
| rec | 14 | 70 | +56 |
| hit | Launch | Launch |  |
| blk | +6 | -51 | -57 |
| vs air | Launch | Launch |  |
- code timer: `shl0f_01_rise:118 timer0 {'LK': 120, 'HK': 120}`
- code timer: `flame_init:1913 timer0 {'LK': 48, 'HK': 48}`

## Doctor Doom (0f): Plasma Beam (air) (LP) `sp_plasma_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 24 | 24 |  |
| act | - | 1 |  |
| rec | 43 | 43 |  |
| hit | KD | KD |  |
| blk | - | -16 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `plasma_gnd_move:1307 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `plasma_air_init:1340 timer0 {'LP': 48, 'HP': 48}`
- code timer: `plasma_air_move:1354 cancel_timer {'LP': 16, 'HP': 16}`

## Doctor Doom (0f): Plasma Beam (air) (HP) `sp_plasma_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 24 | 24 |  |
| act | - | 1 |  |
| rec | 43 | 43 |  |
| hit | KD | KD |  |
| blk | - | -16 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `plasma_gnd_move:1307 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `plasma_air_init:1340 timer0 {'LP': 48, 'HP': 48}`
- code timer: `plasma_air_move:1354 cancel_timer {'LP': 16, 'HP': 16}`
