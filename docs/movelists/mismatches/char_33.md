# Computed versus measured mismatches: Iron Man (33)

9 move(s) where the in-game measurement differs from the computed frame data.

## Iron Man (33): Crouch HK `norm_2hk`

Input `2HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 3 | 3 |  |
| rec | 36 | 36 |  |
| hit | Launch | Launch |  |
| blk | -18 | -16 | +2 |
| vs air | Launch | Launch |  |

## Iron Man (33): Smart Bomb `cmd_hp_lk`

Input `HP+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 65 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack

## Iron Man (33): Repulsor Blast (LP) `sp_repulsor:LP`

Input `63214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 68(18) | 68(18) |  |
| rec | 8 | 8 |  |
| hit | KD | KD |  |
| blk | +7 | -28 | -35 |
| vs air | KD | KD |  |
- code timer: `repulsor_init:1496 timer0 {'LP': 4, 'HP': 4}`
- code timer: `repulsor_init:1497 timer1 {'LP': 8, 'HP': 12}`
- code timer: `repulsor_shot:1518 timer1 {'LP': 8, 'HP': 12}`
- code timer: `repulsor_shot:1521 timer0 {'LP': 40, 'HP': 40}`

## Iron Man (33): Repulsor Blast (HP) `sp_repulsor:HP`

Input `63214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 81(21) | 81(21) |  |
| rec | 11 | 11 |  |
| hit | KD | KD |  |
| blk | +4 | -36 | -40 |
| vs air | KD | KD |  |
- code timer: `repulsor_init:1496 timer0 {'LP': 4, 'HP': 4}`
- code timer: `repulsor_init:1497 timer1 {'LP': 8, 'HP': 12}`
- code timer: `repulsor_shot:1518 timer1 {'LP': 8, 'HP': 12}`
- code timer: `repulsor_shot:1521 timer0 {'LP': 40, 'HP': 40}`

## Iron Man (33): Unibeam (LP) `sp_unibeam:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 18 | 18 |  |
| act | - | 1 |  |
| rec | 41 | 41 |  |
| hit | +3 | -5 | -8 |
| blk | +9 | +1 | -8 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl33_00_head_init:101 timer0 {'LP': 1, 'HP': 1}`
- code timer: `unibeam_move:1331 timer0 {'LP': 10, 'HP': 10}`
- code timer: `unibeam_wait:1343 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `unibeam_air_init:1394 timer1 {'LP': 0, 'HP': 0}`
- code timer: `unibeam_air_move:1406 timer0 {'LP': 10, 'HP': 10}`
- code timer: `unibeam_air_shot:1429 timer0 {'LP': 28, 'HP': 28}`

## Iron Man (33): Unibeam (HP) `sp_unibeam:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 25 |  |
| act | - | 1 |  |
| rec | 58 | 58 |  |
| hit | -1 | -6 | -5 |
| blk | +5 | +0 | -5 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl33_00_head_init:101 timer0 {'LP': 1, 'HP': 1}`
- code timer: `unibeam_move:1331 timer0 {'LP': 10, 'HP': 10}`
- code timer: `unibeam_wait:1343 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `unibeam_air_init:1394 timer1 {'LP': 0, 'HP': 0}`
- code timer: `unibeam_air_move:1406 timer0 {'LP': 10, 'HP': 10}`
- code timer: `unibeam_air_shot:1429 timer0 {'LP': 28, 'HP': 28}`

## Iron Man (33): Proton Cannon `sp_proton:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | - | 1 |  |
| rec | 199 | 199 |  |
| hit | Launch | KD |  |
| blk | -52 | -31 | +21 |
| vs air | Launch | KD |  |

Harness note: st_from_hit
- code timer: `shl33_04_head_init:100 timer0 {'LP': 4, 'HP': 4}`
- code timer: `shl33_04_open:146 timer1 {'LP': 0, 'HP': 0}`
- code timer: `proton_shot:1798 timer0 {'LP': 120, 'HP': 120}`
- code timer: `proton_shot:1799 timer1 {'LP': 0, 'HP': 0}`
- code timer: `proton_hold:1820 timer0 {'LP': 10, 'HP': 10}`

## Iron Man (33): Unibeam (air) (LP) `sp_unibeam_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 18 | 18 |  |
| act | - | 1 |  |
| rec | 47 | 47 |  |
| hit | - | -11 |  |
| blk | - | -5 |  |
| vs air | Launch | Launch |  |
- code timer: `shl33_00_head_init:101 timer0 {'LP': 1, 'HP': 1}`
- code timer: `unibeam_move:1331 timer0 {'LP': 10, 'HP': 10}`
- code timer: `unibeam_wait:1343 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `unibeam_air_init:1394 timer1 {'LP': 0, 'HP': 0}`
- code timer: `unibeam_air_move:1406 timer0 {'LP': 10, 'HP': 10}`
- code timer: `unibeam_air_shot:1429 timer0 {'LP': 28, 'HP': 28}`

## Iron Man (33): Unibeam (air) (HP) `sp_unibeam_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 24 | 24 |  |
| act | - | 1 |  |
| rec | 60 | 60 |  |
| hit | - | -8 |  |
| blk | - | -2 |  |
| vs air | Launch | Launch |  |
- code timer: `shl33_00_head_init:101 timer0 {'LP': 1, 'HP': 1}`
- code timer: `unibeam_move:1331 timer0 {'LP': 10, 'HP': 10}`
- code timer: `unibeam_wait:1343 cancel_timer {'LP': 16, 'HP': 16}`
- code timer: `unibeam_air_init:1394 timer1 {'LP': 0, 'HP': 0}`
- code timer: `unibeam_air_move:1406 timer0 {'LP': 10, 'HP': 10}`
- code timer: `unibeam_air_shot:1429 timer0 {'LP': 28, 'HP': 28}`
