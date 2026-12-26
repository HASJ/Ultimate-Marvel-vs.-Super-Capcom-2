# Computed versus measured mismatches: Chun-Li (1b)

11 move(s) where the in-game measurement differs from the computed frame data.

## Chun-Li (1b): Reishiki Kikou Ken `cmd_6_hp`

Input `6+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 11 |  |
| act | - | 1 |  |
| rec | - | 38 |  |
| hit | - | Launch |  |
| blk | - | -14 |  |

## Chun-Li (1b): Down-back + HK `cmd_1_hk`

Input `1+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 33 | 34 | +1 |
| act | 12 | 18 | +6 |
| rec | - | 4 |  |
| hit | Launch | Launch |  |
| blk | - | -1 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Chun-Li (1b): Kikou Ken `sp_kikou:*`

Input `41236+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 22 | 22 |  |
| act | - | 1 |  |
| rec | 37 | 37 |  |
| hit | -6 | -6 |  |
| blk | -13 | -13 |  |
| vs air | Launch | Launch |  |

## Chun-Li (1b): Tenshoukyaku (LK) `sp_tenshou:LK`

Input `623+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 4 | 4 |  |
| act | 21(15) | 21(15) |  |
| rec | 36 | 36 |  |
| hit | Launch | Launch |  |
| blk | -26 | -35 | -9 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Chun-Li (1b): Tenshoukyaku (HK) `sp_tenshou:HK`

Input `623+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 4 | 4 |  |
| act | 36(25) | 36(25) |  |
| rec | 37 | 37 |  |
| hit | Launch | Launch |  |
| blk | -27 | -50 | -23 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Chun-Li (1b): Sen'en Shuu (HK) `sp_senen:HK`

Input `63214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 25 |  |
| act | 10 | 10 |  |
| rec | 23 | 23 |  |
| hit | KD | KD |  |
| blk | -15 | -13 | +2 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff
- code timer: `senen_init:1361 timer1 {'LK': 0, 'HK': 0}`
- code timer: `senen_move:1377 timer1 {'LK': 1, 'HK': 1}`

## Chun-Li (1b): Hyakuretsukyaku (LK) `sp_hyakuretsu:LK`

Input `K mash`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 4 | -5 |
| act | 27(15) | 50(22) |  |
| rec | - | 21 |  |
| hit | Launch | Launch |  |
| blk | - | -12 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `hyakuretsu_init:1835 timer1 {'LK': 60, 'HK': 60}`

## Chun-Li (1b): Hyakuretsukyaku (HK) `sp_hyakuretsu:HK`

Input `K mash`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 8 | -1 |
| act | 9(5) | 40(19) |  |
| rec | - | 25 |  |
| hit | Launch | Launch |  |
| blk | - | -18 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `hyakuretsu_init:1835 timer1 {'LK': 60, 'HK': 60}`

## Chun-Li (1b): Kikoushou `sp_kikoushou:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 23 | 27 | +4 |
| act | - | 1 |  |
| rec | 74 | 135 | +61 |
| hit | -50 | KD |  |
| blk | -57 | -41 | +16 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `shl1b_00_kikoushou_init:215 timer0 {'LP': 8, 'HP': 8}`

## Chun-Li (1b): Senretsukyaku `sp_senretsu:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 27 | 27 |  |
| act | 65(31) | 65(31) |  |
| rec | 40 | 40 |  |
| hit | KD | HKD |  |
| blk | -26 | -26 |  |
| vs air | KD | HKD |  |
| vs downed | OTG | DM0 |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `senretsu_init:1557 timer0 {'LK': 60, 'HK': 60}`

## Chun-Li (1b): Hyakuretsukyaku (air) `sp_hyakuretsu_air:*`

Input `air K mash`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 3 | -6 |
| act | 27(15) | 51(26) |  |
| rec | - | 8 |  |
| hit | Launch | Launch |  |
| blk | - | +7 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `hyakuretsu_init:1835 timer1 {'LK': 60, 'HK': 60}`
