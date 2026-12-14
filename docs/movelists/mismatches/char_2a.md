# Computed versus measured mismatches: Storm (2a)

12 move(s) where the in-game measurement differs from the computed frame data.

## Storm (2a): Lightning Attack `cmd_hp_lk`

Input `HP+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 11 |  |
| act | - | 32 |  |
| rec | - | - |  |
| hit | - | Launch |  |
| blk | - | -15 |  |

Harness note: far_clock,keep_rec

## Storm (2a): Typhoon (LK) `sp_typhoon:LK`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | - | 1 |  |
| rec | 63 | 63 |  |
| hit | -29 | -20 | +9 |
| blk | -36 | -27 | +9 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl2a_00_move:91 timer0 {'LK': 28, 'HK': 28}`
- code timer: `sp_typhoon:871 cancel_timer {'LK': 16, 'HK': 16}`

## Storm (2a): Typhoon (HK) `sp_typhoon:HK`

Input `236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 26 | 26 |  |
| act | - | 1 |  |
| rec | 67 | 67 |  |
| hit | -33 | -24 | +9 |
| blk | -40 | -31 | +9 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl2a_00_move:91 timer0 {'LK': 28, 'HK': 28}`
- code timer: `sp_typhoon:871 cancel_timer {'LK': 16, 'HK': 16}`

## Storm (2a): Double Typhoon `sp_dtyphoon:*`

Input `63214+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 44 | 73 | +29 |
| act | - | 1 |  |
| rec | 43 | 13 | -30 |
| hit | Launch | Launch |  |
| blk | -16 | +16 | +32 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl2a_01_init:110 timer0 {'LK': 60, 'HK': 60}`
- code timer: `shl2a_01_move:133 timer0 {'LK': 60, 'HK': 60}`

## Storm (2a): Lightning Sphere (LP) `sp_jsphere:LP`

Input `air 214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 19 | 19 |  |
| act | - | 1 |  |
| rec | 42 | 42 |  |
| hit | - | -14 |  |
| blk | - | -15 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit,air_low
- code timer: `shl2a_04_init:75 timer0 {'LP': 60, 'HP': 60}`

## Storm (2a): Lightning Sphere (HP) `sp_jsphere:HP`

Input `air 214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 19 | 19 |  |
| act | - | 1 |  |
| rec | 36 | 36 |  |
| hit | - | -8 |  |
| blk | - | - |  |
| vs air | Launch | Launch |  |

Harness note: unblocked,air_low,not_air
- code timer: `shl2a_04_init:75 timer0 {'LP': 60, 'HP': 60}`

## Storm (2a): Lightning Storm `sp_lstorm:*`

Input `41236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 38 |  |
| act | - | 1 |  |
| rec | - | 101 |  |
| hit | - | KD |  |
| blk | - | -44 |  |

Harness note: st_from_hit
- code timer: `lstorm_init:913 timer0 {'LP': 48, 'HP': 48}`
- code timer: `lstorm_init:914 timer1 {'LP': 16, 'HP': 16}`

## Storm (2a): Hail Storm `sp_hail:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 49 |  |
| act | - | 1 |  |
| rec | - | 39 |  |
| hit | - | KD |  |
| blk | - | +32 |  |

Harness note: st_from_hit
- code timer: `shl2a_03_init:78 timer0 {'LP': 100, 'HP': 100}`
- code timer: `hail_init:1209 timer0 {'LP': 40, 'HP': 40}`
- code timer: `hail_wait:1244 timer0 {'LP': 8, 'HP': 8}`
- code timer: `hail_move:1259 timer0 {'LP': 32, 'HP': 32}`
- code timer: `hail_move:1260 timer1 {'LP': 16, 'HP': 16}`

## Storm (2a): Typhoon (air) (LK) `sp_typhoon_air:LK`

Input `air 236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | - | 1 |  |
| rec | 63 | 63 |  |
| hit | - | -28 |  |
| blk | - | -35 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `shl2a_00_move:91 timer0 {'LK': 28, 'HK': 28}`
- code timer: `sp_typhoon:871 cancel_timer {'LK': 16, 'HK': 16}`

## Storm (2a): Typhoon (air) (HK) `sp_typhoon_air:HK`

Input `air 236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 26 | 26 |  |
| act | - | 1 |  |
| rec | 67 | 67 |  |
| hit | - | -32 |  |
| blk | - | -39 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `shl2a_00_move:91 timer0 {'LK': 28, 'HK': 28}`
- code timer: `sp_typhoon:871 cancel_timer {'LK': 16, 'HK': 16}`

## Storm (2a): Double Typhoon (air) `sp_dtyphoon_air:*`

Input `air 63214+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 44 | 73 | +29 |
| act | - | 1 |  |
| rec | 43 | 13 | -30 |
| hit | Launch | Launch |  |
| blk | - | +14 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl2a_01_init:110 timer0 {'LK': 60, 'HK': 60}`
- code timer: `shl2a_01_move:133 timer0 {'LK': 60, 'HK': 60}`

## Storm (2a): Lightning Storm (air) `sp_lstorm_air:*`

Input `air 41236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 38 |  |
| act | - | 1 |  |
| rec | - | 101 |  |
| hit | - | KD |  |
| blk | - | -44 |  |

Harness note: st_from_hit
- code timer: `lstorm_init:913 timer0 {'LP': 48, 'HP': 48}`
- code timer: `lstorm_init:914 timer1 {'LP': 16, 'HP': 16}`
