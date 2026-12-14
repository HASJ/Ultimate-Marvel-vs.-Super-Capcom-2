# Computed versus measured mismatches: Dhalsim (25)

15 move(s) where the in-game measurement differs from the computed frame data.

## Dhalsim (25): 2LK (far) `norm_2lk:far`

Input `2LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 5 |  |
| act | - | 13 |  |
| rec | - | 8 |  |
| hit | - | +1 |  |
| blk | - | -8 |  |

Harness note: anim=0a03

## Dhalsim (25): 2MK (far) `norm_2mk:far`

Input `2MK`, status RANGE_MISMATCH.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | - |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: anim=0a01,want=0a04,gap=190,dy=0

## Dhalsim (25): 2HK (far) `norm_2hk:far`

Input `2HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 5 |  |
| act | - | 17 |  |
| rec | - | 10 |  |
| hit | - | KD |  |
| blk | - | -8 |  |

Harness note: anim=0a05

## Dhalsim (25): j.MP (far) `norm_jmp:far`

Input `j.MP`, status RANGE_UNPROVEN.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | - |  |
| act | 4 | - |  |
| rec | 16 | - |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: no_chained_anim,first=0b06,want=0b07,gap=190

## Dhalsim (25): Jump HP, stick down `cmd_j_2hp`

Input `j.2HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | 16 | 37 | +21 |
| rec | - | 1 |  |
| hit | - | +12 |  |
| blk | - | +5 |  |
| vs air | Launch | Launch |  |

## Dhalsim (25): Jump LK, stick down `cmd_j_2lk`

Input `j.2LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | 16 | 37 | +21 |
| rec | - | 6 |  |
| hit | - | +0 |  |
| blk | - | -1 |  |
| vs air | Launch | Launch |  |

Harness note: far_whiff

## Dhalsim (25): Jump HK, stick down `cmd_j_2hk`

Input `j.2HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | 16 | 20 | +4 |
| rec | - | 6 |  |
| hit | - | -2 |  |
| blk | - | -7 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Dhalsim (25): Yoga Fire `sp_fire:*`

Input `236+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 17 |  |
| act | - | 1 |  |
| rec | 35 | 35 |  |
| hit | -20 | -20 |  |
| blk | -14 | -14 |  |
| vs air | Launch | Launch |  |

## Dhalsim (25): Yoga Flame (LP) `sp_frei:LP`

Input `63214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 25 |  |
| act | - | 1 |  |
| rec | 61 | 61 |  |
| hit | KD | KD |  |
| blk | -40 | -40 |  |
| vs air | KD | KD |  |

Harness note: st_from_hit
- code timer: `shl25_01_init:75 timer0 {'HP': 60}`
- code timer: `shl25_01_init:80 timer0 {'LP': 20}`
- code timer: `shl25_01_move:131 timer0 {'LP': 0, 'HP': 0}`

## Dhalsim (25): Yoga Flame (HP) `sp_frei:HP`

Input `63214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 31 | 31 |  |
| act | - | 1 |  |
| rec | 107 | 107 |  |
| hit | KD | KD |  |
| blk | -35 | -35 |  |
| vs air | KD | KD |  |

Harness note: st_from_hit
- code timer: `shl25_01_init:75 timer0 {'HP': 60}`
- code timer: `shl25_01_init:80 timer0 {'LP': 20}`
- code timer: `shl25_01_move:131 timer0 {'LP': 0, 'HP': 0}`

## Dhalsim (25): Yoga Blast (LK) `sp_brast:LK`

Input `63214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | - | 1 |  |
| rec | 51 | 51 |  |
| hit | KD | KD |  |
| blk | -30 | -30 |  |
| vs air | KD | KD |  |

Harness note: unblocked
- code timer: `shl25_03_init:76 timer0 {'HK': 60}`
- code timer: `shl25_03_init:81 timer0 {'LK': 20}`
- code timer: `shl25_03_move:132 timer0 {'LK': 0, 'HK': 0}`

## Dhalsim (25): Yoga Blast (HK) `sp_brast:HK`

Input `63214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 19 | 19 |  |
| act | - | 1 |  |
| rec | 100 | 100 |  |
| hit | KD | KD |  |
| blk | -22 | -22 |  |
| vs air | KD | KD |  |

Harness note: unblocked
- code timer: `shl25_03_init:76 timer0 {'HK': 60}`
- code timer: `shl25_03_init:81 timer0 {'LK': 20}`
- code timer: `shl25_03_move:132 timer0 {'LK': 0, 'HK': 0}`

## Dhalsim (25): Yoga Inferno `sp_inferno:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 34 |  |
| act | - | 1 |  |
| rec | - | 155 |  |
| hit | - | HKD |  |
| blk | - | -42 |  |

Harness note: st_from_hit
- code timer: `inferno_init:1775 timer0 {'*': 3}`
- code timer: `inferno_init:1776 timer1 {'*': 0}`

## Dhalsim (25): Yoga Strike `sp_strike:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | - | 130 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `strike_jump:2074 timer0 {'LK': 2, 'HK': 2}`
- code timer: `strike_up:2129 timer1 {'LK': 16, 'HK': 16}`

## Dhalsim (25): Yoga Fire (air) `sp_fire_air:*`

Input `air 236+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 21 | 21 |  |
| act | - | 1 |  |
| rec | 35 | 35 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed,unblocked
