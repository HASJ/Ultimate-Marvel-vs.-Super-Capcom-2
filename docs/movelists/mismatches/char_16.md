# Computed versus measured mismatches: Marrow (16)

12 move(s) where the in-game measurement differs from the computed frame data.

## Marrow (16): Stand HP `norm_5hp`

Input `5HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 3 | 3 |  |
| rec | 16 | 32 | +16 |
| hit | Launch | Launch |  |
| blk | -6 | -22 | -16 |
| vs air | Launch | Launch |  |

## Marrow (16): Bone-merang (LP) `sp_bone:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 37 | +15 |
| act | - | 1 |  |
| rec | 28 | 13 | -15 |
| hit | +0 | +0 |  |
| blk | -7 | -7 |  |

Harness note: st_from_hit,whiffed,unblocked
- code timer: `shl16_00_init:114 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl16_00_init:116 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl16_00_fly:165 timer0 {'LP': 60, 'HP': 60}`
- code timer: `shl16_00_strike:192 timer1 {'LP': 0, 'HP': 0}`

## Marrow (16): Bone-merang (HP) `sp_bone:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 37 | +15 |
| act | - | 1 |  |
| rec | 28 | 13 | -15 |
| hit | +0 | +0 |  |
| blk | -7 | -7 |  |

Harness note: st_from_hit,whiffed,unblocked
- code timer: `shl16_00_init:114 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl16_00_init:116 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl16_00_fly:165 timer0 {'LP': 60, 'HP': 60}`
- code timer: `shl16_00_strike:192 timer1 {'LP': 0, 'HP': 0}`

## Marrow (16): Ricochet Slash (LK) `sp_ricochet:LK`

Input `214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 41 | 40 | -1 |
| act | 4 | 21 | +17 |
| rec | - | 16 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed,unblocked
- code timer: `ricochet_turn:1232 timer0 {'LK': 3, 'HK': 3}`
- code timer: `ricochet_turn:1233 timer1 {'LK': 0, 'HK': 0}`
- code timer: `ricochet_atck:1254 timer1 {'LK': 1, 'HK': 1}`
- code timer: `ricochet_atck:1282 timer1 {'LK': 0, 'HK': 0}`

## Marrow (16): Ricochet Slash (HK) `sp_ricochet:HK`

Input `214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 41 | 48 | +7 |
| act | 4 | 4 |  |
| rec | - | - |  |
| hit | - | KD |  |
| blk | - | -35 |  |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `ricochet_turn:1232 timer0 {'LK': 3, 'HK': 3}`
- code timer: `ricochet_turn:1233 timer1 {'LK': 0, 'HK': 0}`
- code timer: `ricochet_atck:1254 timer1 {'LK': 1, 'HK': 1}`
- code timer: `ricochet_atck:1282 timer1 {'LK': 0, 'HK': 0}`

## Marrow (16): Ride and Slash `sp_ride:*`

Input `63214+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 30 | 30 |  |
| act | 15 | 15 |  |
| rec | 16 | 16 |  |
| hit | -6 | KD |  |
| blk | -38 | -30 | +8 |
| vs air | Launch | KD |  |

## Marrow (16): Stinger Bones `sp_stinger:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 28 | 28 |  |
| act | - | - |  |
| rec | 80 | 80 |  |
| hit | -56 | HKD |  |
| blk | -63 | -37 | +26 |
| vs air | Launch | HKD |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `shl16_03_init:72 timer0 {'LP': 0, 'HP': 0}`
- code timer: `pls16_04_move:79 timer0 {'LP': 30, 'HP': 30}`
- code timer: `shl16_03_move:92 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl16_03_move:104 timer0 {'LP': 0, 'HP': 0}`
- code timer: `stinger_move:1566 timer0 {'LP': 0, 'HP': 0}`

## Marrow (16): Bone Burst `sp_burst:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 29 |  |
| act | - | 1 |  |
| rec | - | 50 |  |
| hit | - | Launch |  |
| blk | - | -6 |  |

Harness note: st_from_hit
- code timer: `shl16_01_init:103 timer1 {'LP': 1, 'HP': 1}`
- code timer: `shl16_01_init:118 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl16_01_move:134 timer1 {'LP': 0, 'HP': 0}`
- code timer: `burst_init:1644 timer0 {'LP': 16, 'HP': 16}`
- code timer: `burst_j_init:1754 timer0 {'LP': 16, 'HP': 16}`

## Marrow (16): Bone-merang (air) (LP) `sp_bone_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | 36 | +15 |
| act | - | 1 |  |
| rec | 17 | 2 | -15 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed
- code timer: `shl16_00_init:114 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl16_00_init:116 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl16_00_fly:165 timer0 {'LP': 60, 'HP': 60}`
- code timer: `shl16_00_strike:192 timer1 {'LP': 0, 'HP': 0}`

## Marrow (16): Bone-merang (air) (HP) `sp_bone_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | 36 | +15 |
| act | - | 1 |  |
| rec | 17 | 2 | -15 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed
- code timer: `shl16_00_init:114 timer0 {'LP': 16, 'HP': 16}`
- code timer: `shl16_00_init:116 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl16_00_fly:165 timer0 {'LP': 60, 'HP': 60}`
- code timer: `shl16_00_strike:192 timer1 {'LP': 0, 'HP': 0}`

## Marrow (16): Ride and Slash (air) `sp_ride_air:*`

Input `air 63214+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | 30 | +9 |
| act | - | 24 |  |
| rec | 15 | 16 | +1 |
| hit | - | KD |  |
| blk | - | -28 |  |
| vs air | Launch | KD |  |

## Marrow (16): Bone Burst (air) `sp_burst_air:*`

Input `air 214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 29 |  |
| act | - | 1 |  |
| rec | - | 60 |  |
| hit | - | Launch |  |
| blk | - | -15 |  |

Harness note: st_from_hit
- code timer: `shl16_01_init:103 timer1 {'LP': 1, 'HP': 1}`
- code timer: `shl16_01_init:118 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl16_01_move:134 timer1 {'LP': 0, 'HP': 0}`
- code timer: `burst_init:1644 timer0 {'LP': 16, 'HP': 16}`
- code timer: `burst_j_init:1754 timer0 {'LP': 16, 'HP': 16}`
