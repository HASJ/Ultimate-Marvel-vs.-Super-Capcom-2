# Computed versus measured mismatches: Cammy (24)

11 move(s) where the in-game measurement differs from the computed frame data.

## Cammy (24): Axle Spin Knuckle (LP) `sp_knuckle:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 25 |  |
| act | 19 | 19 |  |
| rec | 12 | 12 |  |
| hit | Launch | Launch |  |
| blk | -12 | +0 | +12 |
| vs air | Launch | Launch |  |

## Cammy (24): Axle Spin Knuckle (HP) `sp_knuckle:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 33 | 33 |  |
| act | 20 | 20 |  |
| rec | 12 | 12 |  |
| hit | Launch | Launch |  |
| blk | -12 | +0 | +12 |
| vs air | Launch | Launch |  |

## Cammy (24): Hooligan Combination (LK) `sp_hooligan:LK`

Input `214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 45 | 67 | +22 |
| act | 9 | 12 | +3 |
| rec | - | 22 |  |
| hit | KD | KD |  |
| blk | - | -16 |  |
| vs downed | OTG | OTG |  |

## Cammy (24): Hooligan Combination (HK) `sp_hooligan:HK`

Input `214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 45 | 58 | +13 |
| act | 9 | 11 | +2 |
| rec | - | - |  |
| hit | KD | KD |  |
| blk | - | -15 |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec

## Cammy (24): Cannon Strike (LK) `sp_strike:LK`

Input `air 214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 19 | 19 |  |
| act | 9 | 12 | +3 |
| rec | - | 10 |  |
| hit | Launch | Launch |  |
| blk | - | -2 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Cammy (24): Cannon Drill (LK) `sp_drill:LK`

Input `air 236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 8 | 12 | +4 |
| rec | - | 31 |  |
| hit | KD | KD |  |
| blk | - | -17 |  |
| vs air | KD | KD |  |

## Cammy (24): Cannon Drill (HK) `sp_drill:HK`

Input `air 236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 8 | 24 | +16 |
| rec | - | 30 |  |
| hit | KD | KD |  |
| blk | - | -29 |  |
| vs air | KD | KD |  |

## Cammy (24): Spin Drive Smasher `sp_smasher:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 19 | 19 |  |
| act | 64(60) | 64(60) |  |
| rec | 51 | 51 |  |
| hit | KD | KD |  |
| blk | -69 | -61 | +8 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec

## Cammy (24): Killer Bee Assault `sp_killerbee:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 41 |  |
| act | - | - |  |
| rec | - | - |  |
| hit | - | KD |  |
| blk | - | -45 |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `killerbee_init:2146 timer0 {'*': 32}`
- code timer: `killerbee_init:2147 timer1 {'*': 0}`
- code timer: `killerbee_dive:2254 timer1 {'*': 1}`
- code timer: `killerbee_dive:2268 timer0 {'*': 16}`
- code timer: `killerbee_catch:2469 timer1 {'*': 8}`
- code timer: `killerbee_keep:2485 timer1 {'*': 24}`

## Cammy (24): Reverse Shaft Breaker `sp_shaft:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | 48 | 48 |  |
| rec | 76 | 76 |  |
| hit | KD | HKD |  |
| blk | -106 | -101 | +5 |
| vs air | KD | HKD |  |
| vs downed | OTG | OTG |  |
- code timer: `shaft_up:2796 timer0 {'*': 0}`

## Cammy (24): Killer Bee Assault (air) `sp_killerbee_air:*`

Input `air 214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 41 |  |
| act | - | - |  |
| rec | - | - |  |
| hit | - | KD |  |
| blk | - | -49 |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `killerbee_init:2146 timer0 {'*': 32}`
- code timer: `killerbee_init:2147 timer1 {'*': 0}`
- code timer: `killerbee_dive:2254 timer1 {'*': 1}`
- code timer: `killerbee_dive:2268 timer0 {'*': 16}`
- code timer: `killerbee_catch:2469 timer1 {'*': 8}`
- code timer: `killerbee_keep:2485 timer1 {'*': 24}`
