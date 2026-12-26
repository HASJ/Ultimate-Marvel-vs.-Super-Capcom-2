# Computed versus measured mismatches: Spider-Man (0c)

16 move(s) where the in-game measurement differs from the computed frame data.

## Spider-Man (0c): Spider Sting (LP) `sp_sting:LP`

Input `623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 5 |  |
| act | 25 | 17 | -8 |
| rec | - | 27 |  |
| hit | KD | KD |  |
| blk | - | -36 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

## Spider-Man (0c): Spider Sting (HP) `sp_sting:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 8 | 8 |  |
| act | 25 | 24 | -1 |
| rec | - | 45 |  |
| hit | KD | KD |  |
| blk | - | -51 |  |
| vs air | KD | KD |  |
| vs downed | OTG | OTG |  |

## Spider-Man (0c): Web Ball (LP) `sp_webball:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 14 |  |
| act | - | 1 |  |
| rec | 31 | 31 |  |
| hit | -20 | -8 | +12 |
| blk | -14 | -14 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl0c_00_fly:177 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_catch:201 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_catch:206 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_hold:232 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_hold:244 timer0 {'LP': 0, 'HP': 0}`

## Spider-Man (0c): Web Ball (HP) `sp_webball:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 29 | 29 |  |
| act | - | 1 |  |
| rec | 37 | 37 |  |
| hit | -26 | +30 | +56 |
| blk | -20 | -20 |  |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `shl0c_00_fly:177 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_catch:201 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_catch:206 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_hold:232 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_hold:244 timer0 {'LP': 0, 'HP': 0}`

## Spider-Man (0c): Web Swing (LK) `sp_swing:LK`

Input `214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 10 | 24 | +14 |
| rec | - | - |  |
| hit | KD | KD |  |
| blk | - | -24 |  |
| vs air | KD | KD |  |

Harness note: far_whiff,keep_rec

## Spider-Man (0c): Web Swing (HK) `sp_swing:HK`

Input `214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | 10 | 26 | +16 |
| rec | - | - |  |
| hit | KD | KD |  |
| blk | - | -19 |  |
| vs air | KD | KD |  |

Harness note: far_whiff,keep_rec

## Spider-Man (0c): Web Throw (LP) `sp_webthrow:LP`

Input `63214+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 25 | 25 |  |
| act | - | 1 |  |
| rec | 208 | 103 | -105 |
| hit | -197 | KD |  |
| blk | -191 | -8 | +183 |
| vs air | Launch | KD |  |

Harness note: st_from_hit
- code timer: `webthrow_shot:1819 cancel_timer {'LP': 16, 'HP': 16}`

## Spider-Man (0c): Web Throw (HP) `sp_webthrow:HP`

Input `63214+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 20 | 20 |  |
| act | - | 1 |  |
| rec | 208 | 40 | -168 |
| hit | -197 | KD |  |
| blk | -191 | -191 |  |
| vs air | Launch | KD |  |

Harness note: unblocked
- code timer: `webthrow_shot:1819 cancel_timer {'LP': 16, 'HP': 16}`

## Spider-Man (0c): Maximum Spider `sp_maximum:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 45 |  |
| act | - | - |  |
| rec | - | - |  |
| hit | - | HKD |  |
| blk | - | -44 |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `maximum_init:2017 timer0 {'*': 40}`
- code timer: `maximum_dash_start:2155 timer0 {'*': 30}`
- code timer: `maximum_dash_hit:2309 timer0 {'*': 30}`

## Spider-Man (0c): Crawler Assault `sp_crawler:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 32 | 32 |  |
| act | 61(20) | 61(20) |  |
| rec | 37 | 37 |  |
| hit | KD | KD |  |
| blk | -23 | -23 |  |
| vs air | KD | KD |  |
| vs downed | OTG | DM0 |  |

Harness note: far_clock,keep_rec

## Spider-Man (0c): Ultimate Web Throw `sp_hwebthrow:*`

Input `214+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 10 | 49 | +39 |
| act | - | 1 |  |
| rec | 201 | 71 | -130 |
| hit | -171 | KD |  |
| blk | -172 | -54 | +118 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `hwebthrow_init:2633 timer0 {'LP': 2, 'HP': 2}`

## Spider-Man (0c): Web Ball (air) (LP) `sp_webball_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 19 | 19 |  |
| act | - | 1 |  |
| rec | 19 | 19 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed,unblocked,not_air
- code timer: `shl0c_00_fly:177 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_catch:201 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_catch:206 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_hold:232 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_hold:244 timer0 {'LP': 0, 'HP': 0}`

## Spider-Man (0c): Web Ball (air) (HP) `sp_webball_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 29 | 29 |  |
| act | - | 1 |  |
| rec | 37 | 37 |  |
| hit | - | +54 |  |
| blk | - | +4 |  |

Harness note: keep_rec,air_low
- code timer: `shl0c_00_fly:177 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_catch:201 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_catch:206 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_hold:232 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl0c_00_hold:244 timer0 {'LP': 0, 'HP': 0}`

## Spider-Man (0c): Web Swing (air) (LK) `sp_swing_air:LK`

Input `air 214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 11 | 11 |  |
| act | 9 | 24 | +15 |
| rec | - | 61 |  |
| hit | KD | KD |  |
| blk | - | -32 |  |

Harness note: air_low

## Spider-Man (0c): Web Swing (air) (HK) `sp_swing_air:HK`

Input `air 214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | 10 | 26 | +16 |
| rec | - | 61 |  |
| hit | KD | KD |  |
| blk | - | -33 |  |

Harness note: air_low

## Spider-Man (0c): Maximum Spider (air) `sp_maximum_air:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 45 |  |
| act | - | - |  |
| rec | - | - |  |
| hit | - | HKD |  |
| blk | - | -54 |  |

Harness note: st_from_hit,contact_cut,keep_act,keep_rec
- code timer: `maximum_init:2017 timer0 {'*': 40}`
- code timer: `maximum_dash_start:2155 timer0 {'*': 30}`
- code timer: `maximum_dash_hit:2309 timer0 {'*': 30}`
