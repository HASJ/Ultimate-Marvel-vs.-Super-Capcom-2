# Computed versus measured mismatches: Captain Commando (38)

12 move(s) where the in-game measurement differs from the computed frame data.

## Captain Commando (38): Stand HK `norm_5hk`

Input `5HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 4 | 4 |  |
| rec | 91 | 39 | -52 |
| hit | Launch | Launch |  |
| blk | -75 | -25 | +50 |
| vs air | Launch | Launch |  |

## Captain Commando (38): Crouch HP `norm_2hp`

Input `2HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 8 | 8 |  |
| rec | 13 | 25 | +12 |
| hit | +4 | -8 | -12 |
| blk | -3 | -15 | -12 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Captain Commando (38): Captain Fire (LP) `sp_fire:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 16 |  |
| act | - | 1 |  |
| rec | - | 25 |  |
| hit | - | Launch |  |
| blk | - | +0 |  |

Harness note: st_from_hit
- code timer: `fire_move:1164 cancel_timer {'LP': 16, 'HP': 16}`

## Captain Commando (38): Captain Fire (HP) `sp_fire:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 16 |  |
| act | - | 1 |  |
| rec | - | 25 |  |
| hit | - | KD |  |
| blk | - | +0 |  |

Harness note: st_from_hit
- code timer: `fire_move:1164 cancel_timer {'LP': 16, 'HP': 16}`

## Captain Commando (38): Captain Corridor (LP) `sp_corridor:LP`

Input `214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 12 |  |
| act | - | 1 |  |
| rec | - | 51 |  |
| hit | - | Launch |  |
| blk | - | -34 |  |

## Captain Commando (38): Captain Corridor (HP) `sp_corridor:HP`

Input `214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 14 |  |
| act | - | 1 |  |
| rec | - | 59 |  |
| hit | - | Launch |  |
| blk | - | -42 |  |

## Captain Commando (38): Captain Sword `sp_sword:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 22 |  |
| act | - | - |  |
| rec | - | - |  |
| hit | - | HKD |  |
| blk | - | -33 |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec

## Captain Commando (38): Captain Storm `sp_storm:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 17 |  |
| act | 10 | 10 |  |
| rec | 39 | 39 |  |
| hit | KD | HKD |  |
| blk | -31 | -31 |  |
| vs air | KD | HKD |  |

Harness note: far_clock,keep_rec

## Captain Commando (38): Captain Kick (air) (LK) `sp_jkick:LK`

Input `air 214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 3 | 3 |  |
| act | 18(11) | 18(11) |  |
| rec | 3 | 3 |  |
| hit | Launch | KD |  |
| blk | - | +10 |  |
| vs air | Launch | KD |  |

## Captain Commando (38): Captain Kick (air) (HK) `sp_jkick:HK`

Input `air 214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 3 | 3 |  |
| act | 22(13) | 22(13) |  |
| rec | 10 | 21 | +11 |
| hit | Launch | KD |  |
| blk | - | -3 |  |
| vs air | Launch | KD |  |

## Captain Commando (38): Captain Fire (air) (LP) `sp_fire_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 16 |  |
| act | - | 1 |  |
| rec | - | 25 |  |
| hit | - | Launch |  |
| blk | - | - |  |

Harness note: unblocked,air_low,not_air
- code timer: `fire_move:1164 cancel_timer {'LP': 16, 'HP': 16}`

## Captain Commando (38): Captain Fire (air) (HP) `sp_fire_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 16 |  |
| act | - | 1 |  |
| rec | - | 25 |  |
| hit | - | Launch |  |
| blk | - | - |  |

Harness note: unblocked,air_low,not_air
- code timer: `fire_move:1164 cancel_timer {'LP': 16, 'HP': 16}`
