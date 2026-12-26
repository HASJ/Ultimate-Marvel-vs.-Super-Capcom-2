# Computed versus measured mismatches: Colossus (32)

9 move(s) where the in-game measurement differs from the computed frame data.

## Colossus (32): Power Tackle (LK) `sp_tackle:LK`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 26 | 26 |  |
| rec | - | - |  |
| hit | Launch | Launch |  |
| blk | - | -19 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `tackle_move:1150 timer1 {'LK': 0, 'HK': 0}`

## Colossus (32): Power Tackle (HK) `sp_tackle:HK`

Input `236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 26 | 26 |  |
| rec | - | 43 |  |
| hit | Launch | Launch |  |
| blk | - | -19 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `tackle_move:1150 timer1 {'LK': 0, 'HK': 0}`

## Colossus (32): Giant Swing (LP) `sp_swing:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | 30 | 10 | -20 |
| rec | - | 17 |  |
| hit | - | HKD |  |
| blk | - | -9 |  |
| vs air | Launch | HKD |  |
| vs downed | OTG | OTG |  |
- code timer: `swing_move:1266 timer0 {'LP': 10, 'HP': 20}`

## Colossus (32): Giant Swing (HP) `sp_swing:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | 30 | 20 | -10 |
| rec | - | 17 |  |
| hit | - | HKD |  |
| blk | - | -19 |  |
| vs air | Launch | HKD |  |
| vs downed | OTG | OTG |  |
- code timer: `swing_move:1266 timer0 {'LP': 10, 'HP': 20}`

## Colossus (32): Super Armor `sp_armor:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 58 | 108 | +50 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `sp_armor_init:1354 timer0 {'*': 60}`

## Colossus (32): Super Dive `sp_dive:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 86 | 86 |  |
| rec | 52 | 52 |  |
| hit | HKD | HKD |  |
| blk | -120 | -39 | +81 |
| vs air | HKD | HKD |  |
- code timer: `dive_init:1425 timer0 {'*': 50}`
- code timer: `dive_rise:1461 timer0 {'*': 0}`

## Colossus (32): Giant Swing (air) (LP) `sp_swing_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | 30 | 10 | -20 |
| rec | - | 23 |  |
| hit | - | HKD |  |
| blk | - | -8 |  |
| vs air | Launch | HKD |  |
- code timer: `swing_move:1266 timer0 {'LP': 10, 'HP': 20}`

## Colossus (32): Giant Swing (air) (HP) `sp_swing_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | 30 | 20 | -10 |
| rec | - | 23 |  |
| hit | - | HKD |  |
| blk | - | -18 |  |
| vs air | Launch | HKD |  |
- code timer: `swing_move:1266 timer0 {'LP': 10, 'HP': 20}`

## Colossus (32): Super Dive (air) `sp_dive_air:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 4 | 90 | +86 |
| rec | - | 52 |  |
| hit | HKD | HKD |  |
| blk | - | -38 |  |
| vs air | HKD | HKD |  |
| vs downed | OTG | OTG |  |
- code timer: `dive_init:1425 timer0 {'*': 50}`
- code timer: `dive_rise:1461 timer0 {'*': 0}`
