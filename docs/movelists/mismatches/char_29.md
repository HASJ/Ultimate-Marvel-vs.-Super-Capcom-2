# Computed versus measured mismatches: Juggernaut (29)

8 move(s) where the in-game measurement differs from the computed frame data.

## Juggernaut (29): Stand MK `norm_5mk`

Input `5MK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 24 | 24 |  |
| rec | 22 | 22 |  |
| hit | -27 | -19 | +8 |
| blk | -32 | -24 | +8 |

Harness note: st_from_hit,keep_act,chain

## Juggernaut (29): Earthquake Punch (LP) `sp_quake:LP`

Input `632+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | 8 | 8 |  |
| rec | 46 | 46 |  |
| hit | -29 | +6 | +35 |
| blk | -36 | -27 | +9 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `shl29_00_row:114 timer1 {'LP': -1, 'HP': -1}`
- code timer: `quake_move:769 timer0 {'LP': 46, 'HP': 56}`
- code timer: `quake_move:774 cancel_timer {'LP': 16, 'HP': 16}`

## Juggernaut (29): Earthquake Punch (HP) `sp_quake:HP`

Input `632+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 18 | 18 |  |
| act | 6 | 6 |  |
| rec | 56 | 56 |  |
| hit | -37 | -20 | +17 |
| blk | -44 | -37 | +7 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `shl29_00_row:114 timer1 {'LP': -1, 'HP': -1}`
- code timer: `quake_move:769 timer0 {'LP': 46, 'HP': 56}`
- code timer: `quake_move:774 cancel_timer {'LP': 16, 'HP': 16}`

## Juggernaut (29): Juggernaut Punch (LP) `sp_punch:LP`

Input `41236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | 12 | 12 |  |
| rec | 40 | 40 |  |
| hit | KD | HKD |  |
| blk | -34 | -26 | +8 |
| vs air | KD | HKD |  |
| vs downed | OTG | OTG |  |

## Juggernaut (29): Juggernaut Punch (HP) `sp_punch:HP`

Input `41236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 23 | 23 |  |
| act | 9 | 9 |  |
| rec | 62 | 62 |  |
| hit | KD | HKD |  |
| blk | -53 | -48 | +5 |
| vs air | KD | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec

## Juggernaut (29): Juggernaut Body Press (LK) `sp_press:LK`

Input `41236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 24 | 24 |  |
| rec | 46 | 46 |  |
| hit | KD | KD |  |
| blk | - | -18 |  |
| vs air | KD | KD |  |

## Juggernaut (29): Juggernaut Body Press (HK) `sp_press:HK`

Input `41236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | 31 | 31 |  |
| rec | 59 | 59 |  |
| hit | KD | KD |  |
| blk | - | -25 |  |
| vs air | KD | KD |  |

Harness note: far_whiff

## Juggernaut (29): Juggernaut Headcrush `sp_headcrush:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 6 | 6 |  |
| act | 6 | 39 | +33 |
| rec | - | 44 |  |
| hit | KD | HKD |  |
| blk | - | -46 |  |
| vs air | KD | HKD |  |
| vs downed | OTG | DM2 |  |

Harness note: st_from_hit,contact_cut,contact_move
- code timer: `headcrush_init:826 timer1 {'LP': 0, 'HP': 0}`
- code timer: `headcrush_start:858 timer0 {'LP': 0, 'HP': 0}`
- code timer: `headcrush_rush:887 timer0 {'LP': 8, 'HP': 8}`
