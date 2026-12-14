# Computed versus measured mismatches: Sentinel (34)

10 move(s) where the in-game measurement differs from the computed frame data.

## Sentinel (34): Rocket Punch (LP) `sp_rocket:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 16 |  |
| act | - | 1 |  |
| rec | - | 31 |  |
| hit | - | Launch |  |
| blk | - | -4 |  |

Harness note: st_from_hit

## Sentinel (34): Rocket Punch (HP) `sp_rocket:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 16 |  |
| act | - | 1 |  |
| rec | - | 32 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: st_from_hit,whiffed,unblocked

## Sentinel (34): Sentinel Force `sp_force:*`

Input `236+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | - | 1 |  |
| rec | 70 | 70 |  |
| hit | -37 | +26 | +63 |
| blk | -44 | +19 | +63 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl34_01_fire:198 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl34_01_ready:245 timer0 {'LK': 60, 'HK': 60}`
- code timer: `force_init:1320 timer0 {'LK': 72, 'HK': 72}`

## Sentinel (34): Flight `sp_fly:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 13 | 16 | +3 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `flight_init:1431 timer0 {'*': 16}`

## Sentinel (34): Plasma Storm `sp_plasma:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | - | 1 |  |
| rec | 120 | 120 |  |
| hit | Launch | Launch |  |
| blk | -5 | -16 | -11 |
| vs air | Launch | Launch |  |
- code timer: `plasma_wait:1256 timer0 {'LP': 90, 'HP': 90}`

## Sentinel (34): Hyper Sentinel Force `sp_hforce:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | - | 1 |  |
| rec | 78 | 78 |  |
| hit | KD | KD |  |
| blk | -2 | +5 | +7 |
| vs air | KD | KD |  |

Harness note: st_from_hit
- code timer: `shl34_01_fire:198 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shl34_01_ready:245 timer0 {'LK': 60, 'HK': 60}`
- code timer: `hforce_wait:1557 timer0 {'LK': 1, 'HK': 1}`
- code timer: `hforce_wait:1558 timer1 {'LK': 3, 'HK': 3}`
- code timer: `hforce_fire:1584 timer0 {'LK': 30, 'HK': 30}`

## Sentinel (34): Hard Drive `sp_hdrive:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 8 | 32 | +24 |
| rec | - | 13 |  |
| hit | Launch | KD |  |
| blk | - | +9 |  |
| vs air | Launch | KD |  |
- code timer: `hdrive_wait:1677 timer0 {'LP': 30, 'HP': 30}`
- code timer: `hdrive_wait:1678 timer1 {'LP': 9, 'HP': 9}`
- code timer: `hdrive_rush:1702 timer0 {'LP': 1, 'HP': 1}`

## Sentinel (34): Rocket Punch (air) (LP) `sp_rocket_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 14 |  |
| act | - | 1 |  |
| rec | - | 31 |  |
| hit | - | Launch |  |
| blk | - | -3 |  |

Harness note: st_from_hit

## Sentinel (34): Rocket Punch (air) (HP) `sp_rocket_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 14 |  |
| act | - | 1 |  |
| rec | - | 57 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed,unblocked

## Sentinel (34): Flight (air) `sp_fly_air:*`

Input `air 214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 13 | 16 | +3 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `flight_init:1431 timer0 {'*': 16}`
