# Computed versus measured mismatches: Psylocke (08)

19 move(s) where the in-game measurement differs from the computed frame data.

## Psylocke (08): Back Heavy Kick (flip) `cmd_4_hk`

Input `4+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 30 |  |
| act | - | 9 |  |
| rec | - | 16 |  |
| hit | - | +2 |  |
| blk | - | - |  |

Harness note: unblocked

## Psylocke (08): Forward HK (hop) `cmd_6_hk`

Input `6+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | 7 | 7 |  |
| rec | 17 | 15 | -2 |
| hit | +2 | +3 | +1 |
| blk | -5 | -4 | +1 |
| vs air | Launch | Launch |  |

## Psylocke (08): Psy-Blast (LP) `sp_blast:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 8 |  |
| act | - | 1 |  |
| rec | 34 | 34 |  |
| hit | -6 | +26 | +32 |
| blk | -7 | +25 | +32 |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl08_00_init:60 timer0 {'LP': 0, 'HP': 0}`

## Psylocke (08): Psy-Blast (HP) `sp_blast:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 8 |  |
| act | - | 1 |  |
| rec | 34 | 34 |  |
| hit | -6 | +26 | +32 |
| blk | -7 | +24 | +31 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl08_00_init:60 timer0 {'LP': 0, 'HP': 0}`

## Psylocke (08): Psy-Blade (LK) `sp_spin:LK`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 4 | 4 |  |
| act | 31 | 14 | -17 |
| rec | - | 21 |  |
| hit | KD | KD |  |
| blk | - | -14 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

## Psylocke (08): Psy-Blade (HK) `sp_spin:HK`

Input `236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 4 | 5 | +1 |
| act | 31 | 16 | -15 |
| rec | - | 36 |  |
| hit | KD | KD |  |
| blk | - | -34 |  |
| vs air | KD | KD |  |

## Psylocke (08): Ninjutsu (L) `sp_ninjitsu:L`

Input `63214+any`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 78 | 84 | +6 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `ninjitsu_vanish:2015 timer0 {'L': 1, 'H': 1}`

## Psylocke (08): Ninjutsu (H) `sp_ninjitsu:H`

Input `63214+any`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 78 | 84 | +6 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `ninjitsu_vanish:2015 timer0 {'L': 1, 'H': 1}`

## Psylocke (08): Leaping Slash (hidden) `sp_leap:*`

Input `LP, 4, HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 3 | 3 |  |
| act | 16(12) | 16(12) |  |
| rec | 46 | 46 |  |
| hit | KD | KD |  |
| blk | -35 | -44 | -9 |

## Psylocke (08): Kocho-Gakure `sp_butterfly:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 20 |  |
| act | - | 1 |  |
| rec | - | 135 |  |
| hit | - | KD |  |
| blk | - | -18 |  |

Harness note: st_from_hit
- code timer: `shl08_01_init:81 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl08_01_move:92 timer0 {'LK': 3, 'HK': 3}`
- code timer: `shl08_01_move:109 timer1 {'LK': 8, 'HK': 8}`
- code timer: `butterfly_init:1588 timer0 {'LK': 80, 'HK': 80}`
- code timer: `butterfly_init:1589 timer1 {'LK': 0, 'HK': 0}`
- code timer: `butterfly_shot:1633 timer0 {'LK': 56, 'HK': 56}`
- code timer: `butterfly_shot:1652 timer1 {'LK': 0, 'HK': 0}`

## Psylocke (08): Psy-Thrust `sp_thrust:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 25 |  |
| act | - | 45 |  |
| rec | 24 | 24 |  |
| hit | KD | KD |  |
| blk | -7 | -44 | -37 |
| vs air | KD | KD |  |

Harness note: far_clock,keep_rec

## Psylocke (08): Psy-Maelstrom `sp_maelstrom:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | 53(38) | 53(38) |  |
| rec | 58 | 58 |  |
| hit | KD | HKD |  |
| blk | -48 | -93 | -45 |
| vs air | KD | HKD |  |
| vs downed | OTG | OTG |  |

## Psylocke (08): Psy-Blast (air) (LP) `sp_blast_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 8 |  |
| act | - | 1 |  |
| rec | 28 | 28 |  |
| hit | - | +24 |  |
| blk | - | +17 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `shl08_00_init:60 timer0 {'LP': 0, 'HP': 0}`

## Psylocke (08): Psy-Blast (air) (HP) `sp_blast_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 8 |  |
| act | - | 1 |  |
| rec | 28 | 28 |  |
| hit | - | +7 |  |
| blk | - | +0 |  |
| vs air | Launch | Launch |  |

Harness note: air_low
- code timer: `shl08_00_init:60 timer0 {'LP': 0, 'HP': 0}`

## Psylocke (08): Psy-Blade (air) `sp_spin_air:*`

Input `air 236+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 4 | 4 |  |
| act | 31 | 14 | -17 |
| rec | - | 39 |  |
| hit | KD | KD |  |
| blk | - | -26 |  |
| vs air | KD | KD |  |

## Psylocke (08): Ninjutsu (air) (L) `sp_ninjitsu_air:L`

Input `air 63214+any`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 78 | 84 | +6 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `ninjitsu_vanish:2015 timer0 {'L': 1, 'H': 1}`

## Psylocke (08): Ninjutsu (air) (H) `sp_ninjitsu_air:H`

Input `air 63214+any`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 78 | 84 | +6 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `ninjitsu_vanish:2015 timer0 {'L': 1, 'H': 1}`

## Psylocke (08): Kocho-Gakure (air) `sp_butterfly_air:*`

Input `air 214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 20 |  |
| act | - | 1 |  |
| rec | - | 135 |  |
| hit | - | KD |  |
| blk | - | -4 |  |

Harness note: st_from_hit
- code timer: `shl08_01_init:81 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl08_01_move:92 timer0 {'LK': 3, 'HK': 3}`
- code timer: `shl08_01_move:109 timer1 {'LK': 8, 'HK': 8}`
- code timer: `butterfly_init:1588 timer0 {'LK': 80, 'HK': 80}`
- code timer: `butterfly_init:1589 timer1 {'LK': 0, 'HK': 0}`
- code timer: `butterfly_shot:1633 timer0 {'LK': 56, 'HK': 56}`
- code timer: `butterfly_shot:1652 timer1 {'LK': 0, 'HK': 0}`

## Psylocke (08): Psy-Thrust (air) `sp_thrust_air:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 27 | 27 |  |
| act | - | 45 |  |
| rec | 24 | 68 | +44 |
| hit | KD | KD |  |
| blk | - | -49 |  |
| vs air | KD | KD |  |
