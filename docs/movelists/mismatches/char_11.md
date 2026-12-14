# Computed versus measured mismatches: Jill (11)

14 move(s) where the in-game measurement differs from the computed frame data.

## Jill (11): Cerberus Escape `sp_cerberus:*`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 2 | 2 |  |
| act | - | 1 |  |
| rec | 39 | 42 | +3 |
| hit | Launch | Launch |  |
| blk | -15 | +11 | +26 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `shl11_00_a_init:83 timer0 {'LK': 16, 'HK': 16}`
- code timer: `shl11_00_a_hit_fall:219 timer0 {'LK': 3, 'HK': 3}`
- code timer: `cerberus_wait:1194 cancel_timer {'LK': 16, 'HK': 16}`

## Jill (11): Crow Escape `sp_crow:*`

Input `236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 2 | 2 |  |
| act | - | 1 |  |
| rec | 23 | 51 | +28 |
| hit | +8 | +8 |  |
| blk | +1 | +1 |  |

Harness note: whiffed,unblocked
- code timer: `shl11_00_b_init:323 timer0 {'LK': 16, 'HK': 16}`
- code timer: `crow_wait:1310 cancel_timer {'LK': 16, 'HK': 16}`
- code timer: `crow_shot:1324 timer0 {'LK': 32, 'HK': 32}`

## Jill (11): Zombie Escape (LK) `sp_zombie:LK`

Input `214+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 37 | 37 |  |
| act | - | 1 |  |
| rec | 7 | 7 |  |
| hit | +23 | +23 |  |
| blk | +16 | +16 |  |

Harness note: whiffed,unblocked
- code timer: `shl11_01_a_init:133 timer0 {'LK': 600}`
- code timer: `shl11_01_a_seek:215 timer1 {'LK': 128}`
- code timer: `shl11_01_a_held:272 timer1 {'LK': 1}`
- code timer: `shl11_01_a_held:273 timer1 {'LK': 1}`
- code timer: `shl11_01_a_fall_move:355 timer1 {'LK': 3}`
- code timer: `shl11_01_a_fall_bound:381 timer1 {'LK': 120}`
- code timer: `shl11_01_a_down:421 timer1 {'LK': 128}`
- code timer: `shl11_01_a_down_held:448 timer1 {'LK': 1}`
- code timer: `shl11_01_a_down_held:449 timer1 {'LK': 1}`
- code timer: `shl11_01_back:516 timer1 {'LK': 32}`
- code timer: `shl11_01_c_init:666 timer0 {'HK': 60}`
- code timer: `shl11_01_c_move:690 timer0 {'HK': 60}`
- code timer: `shl11_01_c_move:697 timer0 {'HK': 10}`
- code timer: `shl11_01_c_fall:750 timer1 {'HK': 3}`
- code timer: `zombie_move:1391 cancel_timer {'LK': 16, 'HK': 16}`

## Jill (11): Zombie Escape (HK) `sp_zombie:HK`

Input `214+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 37 | 37 |  |
| act | - | 1 |  |
| rec | 7 | 7 |  |
| hit | Launch | Launch |  |
| blk | +21 | +21 |  |

Harness note: whiffed,unblocked
- code timer: `shl11_01_a_init:133 timer0 {'LK': 600}`
- code timer: `shl11_01_a_seek:215 timer1 {'LK': 128}`
- code timer: `shl11_01_a_held:272 timer1 {'LK': 1}`
- code timer: `shl11_01_a_held:273 timer1 {'LK': 1}`
- code timer: `shl11_01_a_fall_move:355 timer1 {'LK': 3}`
- code timer: `shl11_01_a_fall_bound:381 timer1 {'LK': 120}`
- code timer: `shl11_01_a_down:421 timer1 {'LK': 128}`
- code timer: `shl11_01_a_down_held:448 timer1 {'LK': 1}`
- code timer: `shl11_01_a_down_held:449 timer1 {'LK': 1}`
- code timer: `shl11_01_back:516 timer1 {'LK': 32}`
- code timer: `shl11_01_c_init:666 timer0 {'HK': 60}`
- code timer: `shl11_01_c_move:690 timer0 {'HK': 60}`
- code timer: `shl11_01_c_move:697 timer0 {'HK': 10}`
- code timer: `shl11_01_c_fall:750 timer1 {'HK': 3}`
- code timer: `zombie_move:1391 cancel_timer {'LK': 16, 'HK': 16}`

## Jill (11): Charging Stars (LP) `sp_stars:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 4 | 17 | +13 |
| rec | - | 23 |  |
| hit | Launch | KD |  |
| blk | - | -7 |  |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `pls11_00_shell_fall:160 timer0 {'LP': 48, 'HP': 48}`
- code timer: `pls11_00_t1_fall:248 timer0 {'LP': 48, 'HP': 48}`
- code timer: `pls11_00_appear_move:648 timer0 {'LP': 32, 'HP': 32}`
- code timer: `pls11_00_win_shot_init:707 timer0 {'LP': 2, 'HP': 2}`
- code timer: `pls11_00_win_shot_move:720 timer0 {'LP': 2, 'HP': 2}`
- code timer: `stars_start:1549 timer0 {'HP': 30}`
- code timer: `stars_start:1550 timer0 {'LP': 15}`
- code timer: `stars_rush:1579 timer0 {'LP': 1, 'HP': 1}`
- code timer: `stars_j_start:1649 timer0 {'HP': 30}`
- code timer: `stars_j_start:1650 timer0 {'LP': 15}`
- code timer: `stars_j_rush:1683 timer0 {'LP': 1, 'HP': 1}`

## Jill (11): Charging Stars (HP) `sp_stars:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 20 | +3 |
| act | 4 | 32 | +28 |
| rec | - | 23 |  |
| hit | Launch | KD |  |
| blk | - | -7 |  |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff
- code timer: `pls11_00_shell_fall:160 timer0 {'LP': 48, 'HP': 48}`
- code timer: `pls11_00_t1_fall:248 timer0 {'LP': 48, 'HP': 48}`
- code timer: `pls11_00_appear_move:648 timer0 {'LP': 32, 'HP': 32}`
- code timer: `pls11_00_win_shot_init:707 timer0 {'LP': 2, 'HP': 2}`
- code timer: `pls11_00_win_shot_move:720 timer0 {'LP': 2, 'HP': 2}`
- code timer: `stars_start:1549 timer0 {'HP': 30}`
- code timer: `stars_start:1550 timer0 {'LP': 15}`
- code timer: `stars_rush:1579 timer0 {'LP': 1, 'HP': 1}`
- code timer: `stars_j_start:1649 timer0 {'HP': 30}`
- code timer: `stars_j_start:1650 timer0 {'LP': 15}`
- code timer: `stars_j_rush:1683 timer0 {'LP': 1, 'HP': 1}`

## Jill (11): Grenade Launcher (LP) `sp_grenade:LP`

Input `623+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 28 | 28 |  |
| act | - | 1 |  |
| rec | 42 | 49 | +7 |
| hit | KD | KD |  |
| blk | -17 | -17 |  |

Harness note: whiffed,unblocked
- code timer: `shl11_02_a_shot:153 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl11_02_a_shot:154 timer1 {'LP': 2, 'HP': 2}`
- code timer: `shl11_02_a_fly:175 timer1 {'LP': 3, 'HP': 3}`

## Jill (11): Grenade Launcher (HP) `sp_grenade:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 28 | 28 |  |
| act | - | 1 |  |
| rec | 42 | 49 | +7 |
| hit | KD | KD |  |
| blk | -17 | -17 |  |

Harness note: whiffed,unblocked
- code timer: `shl11_02_a_shot:153 timer0 {'LP': 0, 'HP': 0}`
- code timer: `shl11_02_a_shot:154 timer1 {'LP': 2, 'HP': 2}`
- code timer: `shl11_02_a_fly:175 timer1 {'LP': 3, 'HP': 3}`

## Jill (11): Hyper Charging Stars `sp_hstars:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 17 |  |
| act | 33 | 33 |  |
| rec | 32 | 32 |  |
| hit | Launch | Launch |  |
| blk | - | -17 |  |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: far_whiff
- code timer: `hstars_start:1894 timer0 {'LP': 30, 'HP': 30}`
- code timer: `hstars_start:1895 timer1 {'LP': 9, 'HP': 9}`
- code timer: `hstars_rush:1930 timer0 {'LP': 1, 'HP': 1}`
- code timer: `hstars_j_start:2015 timer0 {'LP': 30, 'HP': 30}`
- code timer: `hstars_j_start:2016 timer1 {'LP': 9, 'HP': 9}`
- code timer: `hstars_j_rush:2053 timer0 {'LP': 1, 'HP': 1}`

## Jill (11): Tyrant Escape `sp_tyrant:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 41 | 44 | +3 |
| act | - | 1 |  |
| rec | 296 | 104 | -192 |
| hit | KD | KD |  |
| blk | -269 | -77 | +192 |
| vs downed | OTG | OTG |  |
- code timer: `shl11_03_b_wait:234 timer0 {'LK': 0, 'HK': 0}`
- code timer: `shl11_03_b_near_wait:322 timer0 {'LK': 4, 'HK': 4}`
- code timer: `shl11_03_b_near_wait:323 timer1 {'LK': 3, 'HK': 3}`
- code timer: `shl11_03_b_near_hit:357 timer1 {'LK': 3, 'HK': 3}`
- code timer: `shl11_02_c_init:368 timer0 {'LK': 16, 'HK': 16}`
- code timer: `shl11_03_b_far_wait:393 timer0 {'LK': 4, 'HK': 4}`
- code timer: `shl11_03_b_far_wait:394 timer1 {'LK': 3, 'HK': 3}`
- code timer: `shl11_02_c_fly:395 timer0 {'LK': 12, 'HK': 12}`
- code timer: `shl11_03_b_far_hit:429 timer1 {'LK': 2, 'HK': 2}`
- code timer: `shl11_03_b_last_wait:464 timer0 {'LK': 3, 'HK': 3}`
- code timer: `shl11_03_b_last_wait:465 timer1 {'LK': 3, 'HK': 3}`
- code timer: `shl11_03_b_last_hit:486 timer0 {'LK': 45, 'HK': 45}`
- code timer: `shl11_03_b_last_hit:518 timer1 {'LK': 3, 'HK': 3}`
- code timer: `shl11_03_b_throw_wait:546 timer0 {'LK': 120, 'HK': 120}`
- code timer: `shl11_03_b_shot_wait:558 timer0 {'LK': 60, 'HK': 60}`
- code timer: `shl11_03_b_shot_wait:559 timer1 {'LK': 1, 'HK': 1}`
- code timer: `shl11_03_b_burst:599 timer1 {'LK': 8, 'HK': 8}`
- code timer: `tyrant_catch_ck:2406 timer0 {'LK': 32, 'HK': 32}`

## Jill (11): Rocket Launcher `sp_rocket:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 4 | 4 |  |
| rec | 261 | 261 |  |
| hit | Launch | KD |  |
| blk | -247 | -64 | +183 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |
- code timer: `shl11_02_b_init:261 timer0 {'LK': 4, 'HK': 4}`
- code timer: `shl11_02_b_fly:291 timer0 {'LK': 4, 'HK': 4}`
- code timer: `rocket_wait:2163 timer0 {'LK': 7, 'HK': 7}`
- code timer: `rocket_wait:2164 timer1 {'LK': 0, 'HK': 0}`

## Jill (11): Charging Stars (air) (LP) `sp_stars_air:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 9 | 9 |  |
| act | 4 | 19 | +15 |
| rec | - | 24 |  |
| hit | Launch | Launch |  |
| blk | - | -4 |  |
| vs air | Launch | Launch |  |
- code timer: `pls11_00_shell_fall:160 timer0 {'LP': 48, 'HP': 48}`
- code timer: `pls11_00_t1_fall:248 timer0 {'LP': 48, 'HP': 48}`
- code timer: `pls11_00_appear_move:648 timer0 {'LP': 32, 'HP': 32}`
- code timer: `pls11_00_win_shot_init:707 timer0 {'LP': 2, 'HP': 2}`
- code timer: `pls11_00_win_shot_move:720 timer0 {'LP': 2, 'HP': 2}`
- code timer: `stars_start:1549 timer0 {'HP': 30}`
- code timer: `stars_start:1550 timer0 {'LP': 15}`
- code timer: `stars_rush:1579 timer0 {'LP': 1, 'HP': 1}`
- code timer: `stars_j_start:1649 timer0 {'HP': 30}`
- code timer: `stars_j_start:1650 timer0 {'LP': 15}`
- code timer: `stars_j_rush:1683 timer0 {'LP': 1, 'HP': 1}`

## Jill (11): Charging Stars (air) (HP) `sp_stars_air:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 17 |  |
| act | 4 | 34 | +30 |
| rec | - | 25 |  |
| hit | Launch | Launch |  |
| blk | - | -5 |  |
| vs air | Launch | Launch |  |
- code timer: `pls11_00_shell_fall:160 timer0 {'LP': 48, 'HP': 48}`
- code timer: `pls11_00_t1_fall:248 timer0 {'LP': 48, 'HP': 48}`
- code timer: `pls11_00_appear_move:648 timer0 {'LP': 32, 'HP': 32}`
- code timer: `pls11_00_win_shot_init:707 timer0 {'LP': 2, 'HP': 2}`
- code timer: `pls11_00_win_shot_move:720 timer0 {'LP': 2, 'HP': 2}`
- code timer: `stars_start:1549 timer0 {'HP': 30}`
- code timer: `stars_start:1550 timer0 {'LP': 15}`
- code timer: `stars_rush:1579 timer0 {'LP': 1, 'HP': 1}`
- code timer: `stars_j_start:1649 timer0 {'HP': 30}`
- code timer: `stars_j_start:1650 timer0 {'LP': 15}`
- code timer: `stars_j_rush:1683 timer0 {'LP': 1, 'HP': 1}`

## Jill (11): Hyper Charging Stars (air) `sp_hstars_air:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 17 | 17 |  |
| act | 4 | 34 | +30 |
| rec | - | 24 |  |
| hit | Launch | Launch |  |
| blk | - | -4 |  |
| vs air | Launch | Launch |  |
- code timer: `hstars_start:1894 timer0 {'LP': 30, 'HP': 30}`
- code timer: `hstars_start:1895 timer1 {'LP': 9, 'HP': 9}`
- code timer: `hstars_rush:1930 timer0 {'LP': 1, 'HP': 1}`
- code timer: `hstars_j_start:2015 timer0 {'LP': 30, 'HP': 30}`
- code timer: `hstars_j_start:2016 timer1 {'LP': 9, 'HP': 9}`
- code timer: `hstars_j_rush:2053 timer0 {'LP': 1, 'HP': 1}`
