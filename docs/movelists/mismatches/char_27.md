# Computed versus measured mismatches: Ken (27)

10 move(s) where the in-game measurement differs from the computed frame data.

## Ken (27): Hadouken (LP) `sp_hadou:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | - | 1 |  |
| rec | 40 | 40 |  |
| hit | -11 | -11 |  |
| blk | -18 | -18 |  |
| vs air | Launch | Launch |  |
- code timer: `shl27_00_init:103 timer1 {'LP': 61, 'HP': 61}`
- code timer: `shl27_00_air_init:246 timer1 {'LP': 24, 'HP': 24}`
- code timer: `hadou_move:1458 cancel_timer {'LP': 100, 'HP': 100}`

## Ken (27): Hadouken (HP) `sp_hadou:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | - | 1 |  |
| rec | 43 | 43 |  |
| hit | -14 | -14 |  |
| blk | -21 | -21 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl27_00_init:103 timer1 {'LP': 61, 'HP': 61}`
- code timer: `shl27_00_air_init:246 timer1 {'LP': 24, 'HP': 24}`
- code timer: `hadou_move:1458 cancel_timer {'LP': 100, 'HP': 100}`

## Ken (27): Shouryuuken (HP) `sp_shouryuu:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 3 | 3 |  |
| act | 32 | 32 |  |
| rec | 55 | 55 |  |
| hit | HKD | HKD |  |
| blk | -69 | -67 | +2 |
| vs air | HKD | HKD |  |
| vs downed | OTG | OTG |  |

## Ken (27): Tatsumaki Senpuukyaku (LK) `sp_tatsumaki:LK`

Input `214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 3 | 3 |  |
| act | 36(10) | 36(10) |  |
| rec | 32 | 32 |  |
| hit | KD | KD |  |
| blk | -16 | -20 | -4 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff
- code timer: `tatsumaki_rise:1660 timer0 {'LK': 3, 'HK': 3}`

## Ken (27): Tatsumaki Senpuukyaku (HK) `sp_tatsumaki:HK`

Input `214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 3 | 3 |  |
| act | 36(10) | 36(10) |  |
| rec | 44 | 44 |  |
| hit | KD | KD |  |
| blk | -28 | -52 | -24 |
| vs air | KD | KD |  |
- code timer: `tatsumaki_rise:1660 timer0 {'LK': 3, 'HK': 3}`

## Ken (27): Tatsumaki Senpuukyaku in the air (LK) `sp_jtatsumaki:LK`

Input `air 214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 2 | 10(4) |  |
| rec | 6 | 18 | +12 |
| hit | KD | KD |  |
| blk | - | +16 |  |
| vs air | KD | KD |  |
- code timer: `jtatsumaki_init:1794 timer0 {'LK': 1, 'HK': 3}`

## Ken (27): Tatsumaki Senpuukyaku in the air (HK) `sp_jtatsumaki:HK`

Input `air 214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 2 | 26(8) |  |
| rec | 6 | 2 | -4 |
| hit | KD | KD |  |
| blk | - | +16 |  |
| vs air | KD | KD |  |
- code timer: `jtatsumaki_init:1794 timer0 {'LK': 1, 'HK': 3}`

## Ken (27): Shouryuu Reppa `sp_reppa:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 6 | 6 |  |
| act | 62(38) | 62(38) |  |
| rec | 60 | 60 |  |
| hit | KD | KD |  |
| blk | -60 | -54 | +6 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: far_clock,keep_rec

## Ken (27): Shinryuuken `sp_shinryuu:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 10 |  |
| act | 51 | 51 |  |
| rec | 57 | 57 |  |
| hit | KD | HKD |  |
| blk | -90 | -78 | +12 |
| vs air | KD | HKD |  |
| vs downed | OTG | OTG |  |
- code timer: `pls27_01_init:82 timer0 {'LK': 0, 'HK': 0}`

## Ken (27): Shippuu Jinraikyaku `sp_shippu:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 28 | 28 |  |
| act | 51(23) | 126(43) |  |
| rec | 38 | 38 |  |
| hit | KD | KD |  |
| blk | -24 | -24 |  |
| vs air | KD | KD |  |

Harness note: far_clock,keep_rec
- code timer: `shippu_init:2462 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shippu_kick:2508 timer0 {'LK': 1, 'HK': 1}`
- code timer: `shippu_kick:2520 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shippu_kick:2522 timer1 {'LK': 4, 'HK': 4}`
- code timer: `shippu_rush:2554 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shippu_mash:2651 timer0 {'LK': 6, 'HK': 6}`
