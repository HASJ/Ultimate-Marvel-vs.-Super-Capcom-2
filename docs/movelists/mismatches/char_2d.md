# Computed versus measured mismatches: Shuma-Gorath (2d)

9 move(s) where the in-game measurement differs from the computed frame data.

## Shuma-Gorath (2d): Stand HK `norm_5hk`

Input `5HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 27 | 27 |  |
| rec | 30 | 30 |  |
| hit | Launch | Launch |  |
| blk | -43 | -27 | +16 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

## Shuma-Gorath (2d): Dive Kick `cmd_j_2hk`

Input `j.2HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 3 | 3 |  |
| act | 9 | 15 | +6 |
| rec | 34 | 34 |  |
| hit | HKD | KD |  |
| blk | - | -23 |  |
| vs air | HKD | KD |  |
| vs downed | OTG | OTG |  |

## Shuma-Gorath (2d): Mystic Stare (LP) `sp_stare:LP`

Input `[4]6+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | - | 1 |  |
| rec | 32 | 43 | +11 |
| hit | -19 | -6 | +13 |
| blk | -13 | -3 | +10 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `shl2d_00_init:127 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl2d_00_init:130 timer0 {'LP': -1, 'HP': -1}`
- code timer: `shl2d_00_fly:195 timer1 {'LP': 11, 'HP': 11}`
- code timer: `shl2d_00_fly:227 timer0 {'LP': 120, 'HP': 120}`
- code timer: `shl2d_00_fly:228 timer1 {'LP': 8, 'HP': 8}`
- code timer: `shl2d_00_keep:266 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl2d_00_keep:273 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl2d_00_keep:288 timer0 {'LP': 8, 'HP': 8}`

## Shuma-Gorath (2d): Mystic Stare (HP) `sp_stare:HP`

Input `[4]6+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 16 | 16 |  |
| act | - | 1 |  |
| rec | 36 | 47 | +11 |
| hit | -23 | -8 | +15 |
| blk | -17 | -4 | +13 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `shl2d_00_init:127 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl2d_00_init:130 timer0 {'LP': -1, 'HP': -1}`
- code timer: `shl2d_00_fly:195 timer1 {'LP': 11, 'HP': 11}`
- code timer: `shl2d_00_fly:227 timer0 {'LP': 120, 'HP': 120}`
- code timer: `shl2d_00_fly:228 timer1 {'LP': 8, 'HP': 8}`
- code timer: `shl2d_00_keep:266 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl2d_00_keep:273 timer1 {'LP': 0, 'HP': 0}`
- code timer: `shl2d_00_keep:288 timer0 {'LP': 8, 'HP': 8}`

## Shuma-Gorath (2d): Mystic Smash (LK) `sp_smash:LK`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 25 | +20 |
| act | 10 | 13 | +3 |
| rec | - | 24 |  |
| hit | Launch | Launch |  |
| blk | - | -22 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `smash_drag_release:2877 timer1 {'LK': 0, 'HK': 0}`

## Shuma-Gorath (2d): Mystic Smash (HK) `sp_smash:HK`

Input `236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 41 | +36 |
| act | 10 | 15 | +5 |
| rec | - | - |  |
| hit | Launch | Launch |  |
| blk | - | - |  |

Harness note: far_clock,keep_rec,whiffed,unblocked
- code timer: `smash_drag_release:2877 timer1 {'LK': 0, 'HK': 0}`

## Shuma-Gorath (2d): Chaos Dimension `sp_chaos:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 8 |  |
| act | 20 | 13 | -7 |
| rec | 8 | 8 |  |
| hit | Launch | Launch |  |
| blk | -10 | -10 |  |
| vs downed | OTG | OTG |  |

Harness note: whiffed,unblocked
- code timer: `pls2d_00_t5_init:377 timer0 {'*': 8}`
- code timer: `pls2d_00_t7_wait:491 timer0 {'*': 10}`
- code timer: `chaos_catch_burst:3288 timer0 {'*': 48}`
- code timer: `chaos_catch_drop:3317 timer0 {'*': 64}`

## Shuma-Gorath (2d): Hyper Mystic Smash `sp_hsmash:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 18 | 21 | +3 |
| act | - | 1 |  |
| rec | 67 | 135 | +68 |
| hit | KD | KD |  |
| blk | -40 | -36 | +4 |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `hsmash_init:3483 timer0 {'LK': 10, 'HK': 10}`

## Shuma-Gorath (2d): Mystic Smash (air) (LK) `sp_smash_air:LK`

Input `air 236+LK`, status NO_ATTACK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | - |  |
| act | 10 | - |  |
| rec | - | - |  |
| hit | Launch | - |  |
| blk | - | - |  |

Harness note: no_hitbox
- code timer: `smash_drag_release:2877 timer1 {'LK': 0, 'HK': 0}`
