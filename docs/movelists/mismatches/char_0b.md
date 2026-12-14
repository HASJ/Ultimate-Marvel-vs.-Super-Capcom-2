# Computed versus measured mismatches: Captain America (0b)

8 move(s) where the in-game measurement differs from the computed frame data.

## Captain America (0b): Shield Slash (HP) `sp_slash:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 14 |  |
| act | - | 1 |  |
| rec | - | 31 |  |
| hit | - | +1 |  |
| blk | - | -6 |  |

## Captain America (0b): Stars & Stripes (LP) `sp_stars:LP`

Input `623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 3 | 3 |  |
| act | 16 | 16 |  |
| rec | 15 | 30 | +15 |
| hit | Launch | Launch |  |
| blk | -13 | -28 | -15 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Captain America (0b): Stars & Stripes (HP) `sp_stars:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 3 | 3 |  |
| act | 24 | 24 |  |
| rec | 16 | 47 | +31 |
| hit | Launch | Launch |  |
| blk | -22 | -53 | -31 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Captain America (0b): Charging Star (LK) `sp_charge:LK`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | 15 | 15 |  |
| rec | 32 | 32 |  |
| hit | Launch | Launch |  |
| blk | -29 | -25 | +4 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Captain America (0b): Charging Star (HK) `sp_charge:HK`

Input `236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | 27 | 27 |  |
| rec | 36 | 36 |  |
| hit | Launch | Launch |  |
| blk | -45 | -41 | +4 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec

## Captain America (0b): Hyper Stars & Stripes `sp_hstars:*`

Input `623+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | 64(38) | 64(38) |  |
| rec | 56 | 56 |  |
| hit | Launch | Launch |  |
| blk | -60 | -54 | +6 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec

## Captain America (0b): Final Justice `sp_justice:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 28 | 28 |  |
| act | 20 | 20 |  |
| rec | 36 | 36 |  |
| hit | KD | HKD |  |
| blk | -19 | -19 |  |
| vs air | KD | HKD |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff
- code timer: `justice_drop:2405 timer0 {'*': 16}`

## Captain America (0b): Hyper Charging Star `sp_hcharge:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 24 | 24 |  |
| act | 6 | 6 |  |
| rec | - | - |  |
| hit | Launch | KD |  |
| blk | - | -8 |  |
| vs air | Launch | KD |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `hcharge_charge:2746 timer0 {'LK': 32, 'HK': 32}`
