# Computed versus measured mismatches: Ruby Heart (13)

10 move(s) where the in-game measurement differs from the computed frame data.

## Ruby Heart (13): Schwarzaile (LP) `sp_schwarz:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | 30 | 38 | +8 |
| rec | 27 | 27 |  |
| hit | Launch | Launch |  |
| blk | - | -31 |  |
| vs air | Launch | Launch |  |

Harness note: far_clock,keep_rec
- code timer: `schwarz_init:1276 timer0 {'LP': 30, 'HP': 30}`
- code timer: `schwarz_init:1277 timer1 {'LP': 0, 'HP': 0}`
- code timer: `schwarz_next:1445 timer0 {'LP': 30, 'HP': 30}`

## Ruby Heart (13): Schwarzaile (HP) `sp_schwarz:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | 30 | 30 |  |
| rec | 69 | 69 |  |
| hit | Launch | Launch |  |
| blk | - | -88 |  |
| vs air | Launch | Launch |  |
- code timer: `schwarz_init:1276 timer0 {'LP': 30, 'HP': 30}`
- code timer: `schwarz_init:1277 timer1 {'LP': 0, 'HP': 0}`
- code timer: `schwarz_next:1445 timer0 {'LP': 30, 'HP': 30}`

## Ruby Heart (13): Sublimation `sp_sublimation:*`

Input `236+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 34 | 34 |  |
| act | - | 1 |  |
| rec | 15 | 15 |  |
| hit | Launch | Launch |  |
| blk | +16 | +39 | +23 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |
- code timer: `pls13_00_sublimation_init:235 timer0 {'LK': 40, 'HK': 40}`
- code timer: `ef_sublimation_init:269 timer1 {'LK': 4, 'HK': 4}`
- code timer: `pls13_00_sublimation_keep:722 timer0 {'LK': 8, 'HK': 8}`
- code timer: `sublimation_shot:1554 timer0 {'HK': 16}`
- code timer: `sublimation_shot:1555 timer0 {'LK': 16}`

## Ruby Heart (13): Rafale Cannon `sp_rafale:*`

Input `63214+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 15 | 15 |  |
| act | - | 1 |  |
| rec | 198 | 92 | -106 |
| hit | Launch | Launch |  |
| blk | -169 | +0 | +169 |
| vs air | Launch | Launch |  |

Harness note: st_from_hit
- code timer: `ef_throw_init:307 timer0 {'LP': 80, 'HP': 80}`
- code timer: `ef_throw_fall:1227 timer1 {'LP': 20, 'HP': 20}`
- code timer: `ef_throw_fall:1236 timer1 {'LP': 2, 'HP': 2}`
- code timer: `ef_rafale_catch_ck:1544 timer0 {'LP': 1, 'HP': 1}`
- code timer: `rafale_init:1609 timer0 {'LP': 0, 'HP': 0}`
- code timer: `rafale_throw_init:1694 timer0 {'LP': 24, 'HP': 24}`

## Ruby Heart (13): Flammeile `sp_flammeile:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 7 |  |
| act | 30 | 38 | +8 |
| rec | 21 | 21 |  |
| hit | KD | KD |  |
| blk | - | -26 |  |
| vs air | KD | KD |  |

Harness note: far_clock,keep_rec
- code timer: `flammeile_init:1863 timer0 {'LP': 30, 'HP': 30}`
- code timer: `flammeile_init:1864 timer1 {'LP': 0, 'HP': 0}`
- code timer: `flammeile_next:2040 timer0 {'LP': 30, 'HP': 30}`
- code timer: `flammeile_auto:2073 timer0 {'LP': 30, 'HP': 30}`
- code timer: `ef_mille_start:2599 timer0 {'LP': 10, 'HP': 10}`
- code timer: `ef_mille_end:2640 timer0 {'LP': 10, 'HP': 10}`

## Ruby Heart (13): Mille Fantomes `sp_mille:*`

Input `214+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 27 | 61 | +34 |
| act | - | 1 |  |
| rec | 207 | 173 | -34 |
| hit | -183 | Launch |  |
| blk | -190 | -73 | +117 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `ef_mille_start:2599 timer0 {'LK': 10, 'HK': 10}`
- code timer: `ef_mille_end:2640 timer0 {'LK': 10, 'HK': 10}`

## Ruby Heart (13): Pare-tonn're `sp_paretonnre:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | - | 1 |  |
| rec | 54 | 248 | +194 |
| hit | Launch | Launch |  |
| blk | -29 | -43 | -14 |
| vs air | Launch | Launch |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `ef_paretonnre_start:2120 timer0 {'LK': 60, 'HK': 60}`
- code timer: `ef_paretonnre_start:2129 timer0 {'LK': 24, 'HK': 24}`
- code timer: `ef_paretonnre_rush:2146 timer0 {'LK': 60, 'HK': 60}`
- code timer: `ef_paretonnre_rush:2161 timer0 {'LK': 2, 'HK': 2}`
- code timer: `ef_paretonnre_back:2182 timer0 {'LK': 60, 'HK': 60}`
- code timer: `ef_paretonnre_back:2189 timer0 {'LK': 24, 'HK': 24}`
- code timer: `paretonnre_init:2190 timer1 {'LK': 0, 'HK': 0}`
- code timer: `ef_paretonnre_wait:2210 timer0 {'LK': 60, 'HK': 60}`
- code timer: `ef_paretonnre_wait:2219 timer0 {'LK': 60, 'HK': 60}`
- code timer: `ef_paretonnre_wait:2225 timer0 {'LK': 120, 'HK': 120}`
- code timer: `ef_paretonnre_keep:2242 timer0 {'LK': 60, 'HK': 60}`
- code timer: `ef_paretonnre_keep:2253 timer0 {'LK': 60, 'HK': 60}`
- code timer: `ef_paretonnre_atck_hit:2316 timer0 {'LK': 3, 'HK': 3}`
- code timer: `ef_paretonnre_atck_hit:2317 timer1 {'LK': 6, 'HK': 6}`

## Ruby Heart (13): Tour De Magie `sp_magie:*`

Input `HK, LP, 2, LK, HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 14 | 10 | -4 |
| act | - | 2 |  |
| rec | 183 | 353 | +170 |
| hit | Wall | Launch |  |
| blk | -156 | -59 | +97 |
| vs downed | OTG | OTG |  |
- code timer: `ef_magie_fall:1845 timer0 {'LP': 20, 'HP': 20}`
- code timer: `ef_magie_fall:1854 timer0 {'LP': 0, 'HP': 0}`
- code timer: `ef_magie_land:1880 timer0 {'LP': 0, 'HP': 0}`
- code timer: `ef_magie_land:1902 timer0 {'LP': 0, 'HP': 0}`
- code timer: `ef_magie_keep:1935 timer0 {'LP': 60, 'HP': 60}`
- code timer: `ef_magie_burst:1954 timer0 {'LP': 8, 'HP': 8}`
- code timer: `ef_magie_obj_keep:2066 timer0 {'LP': 30, 'HP': 30}`
- code timer: `magie_init:2338 timer0 {'LP': 0, 'HP': 0}`
- code timer: `magie_init:2339 timer1 {'LP': 0, 'HP': 0}`
- code timer: `magie_shot:2356 timer0 {'LP': 180, 'HP': 180}`
- code timer: `magie_wait:2369 timer0 {'LP': 120, 'HP': 120}`
- code timer: `magie_catch:2381 timer0 {'LP': 180, 'HP': 180}`
- code timer: `magie_pick:2403 timer0 {'LP': 16, 'HP': 16}`
- code timer: `magie_pick:2408 timer0 {'LP': 16, 'HP': 16}`
- code timer: `magie_pick:2416 timer0 {'LP': 16, 'HP': 16}`
- code timer: `magie_pick:2423 timer0 {'LP': 16, 'HP': 16}`
- code timer: `magie_pick:2429 timer0 {'LP': 10, 'HP': 10}`
- code timer: `magie_pick_move:2441 timer0 {'LP': 10, 'HP': 10}`
- code timer: `magie_strike:2453 timer0 {'LP': 10, 'HP': 10}`
- code timer: `magie_result:2489 timer0 {'LP': 23, 'HP': 23}`
- code timer: `magie_keep:2505 timer0 {'LP': 20, 'HP': 20}`
- code timer: `magie_next:2527 timer0 {'LP': 120, 'HP': 120}`
- code timer: `magie_miss:2545 timer0 {'LP': 10, 'HP': 10}`

## Ruby Heart (13): Schwarzaile (air) `sp_schwarz_air:*`

Input `air 236+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 12 | 12 |  |
| act | 12 | 30 | +18 |
| rec | - | 40 |  |
| hit | Launch | Launch |  |
| blk | - | -40 |  |
| vs air | Launch | Launch |  |
- code timer: `schwarz_init:1276 timer0 {'LP': 30, 'HP': 30}`
- code timer: `schwarz_init:1277 timer1 {'LP': 0, 'HP': 0}`
- code timer: `schwarz_next:1445 timer0 {'LP': 30, 'HP': 30}`

## Ruby Heart (13): Flammeile (air) `sp_flammeile_air:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 13 | 7 | -6 |
| act | 16 | 30 | +14 |
| rec | - | 34 |  |
| hit | KD | KD |  |
| blk | - | -35 |  |
| vs air | KD | KD |  |
- code timer: `flammeile_init:1863 timer0 {'LP': 30, 'HP': 30}`
- code timer: `flammeile_init:1864 timer1 {'LP': 0, 'HP': 0}`
- code timer: `flammeile_next:2040 timer0 {'LP': 30, 'HP': 30}`
- code timer: `flammeile_auto:2073 timer0 {'LP': 30, 'HP': 30}`
- code timer: `ef_mille_start:2599 timer0 {'LP': 10, 'HP': 10}`
- code timer: `ef_mille_end:2640 timer0 {'LP': 10, 'HP': 10}`
