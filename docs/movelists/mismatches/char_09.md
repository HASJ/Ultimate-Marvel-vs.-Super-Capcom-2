# Computed versus measured mismatches: Iceman (09)

11 move(s) where the in-game measurement differs from the computed frame data.

## Iceman (09): Jump HP, stick down `cmd_j_2hp`

Input `j.2HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 19 |  |
| act | - | 1 |  |
| rec | - | - |  |
| hit | - | +24 |  |
| blk | - | +21 |  |

Harness note: keep_rec

## Iceman (09): Ice Avalanche (LK) `sp_avalanche:LK`

Input `236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 31 | 31 |  |
| act | - | 1 |  |
| rec | 72 | 72 |  |
| hit | Launch | Launch |  |
| blk | -41 | -41 |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit,whiffed,unblocked
- code timer: `shl09_02_block_init:137 timer0 {'LK': 180, 'HK': 180}`
- code timer: `shl09_02_block_init:138 timer1 {'LK': 20, 'HK': 20}`
- code timer: `shl09_02_trail_init:191 timer0 {'LK': 16, 'HK': 16}`
- code timer: `shl09_02_shard_init:220 timer0 {'LK': 30, 'HK': 30}`
- code timer: `shl09_02_break:289 timer1 {'LK': 10, 'HK': 10}`
- code timer: `avalanche_init:970 timer1 {'LK': 2, 'HK': 2}`
- code timer: `avalanche_init:981 timer1 {'LK': 0, 'HK': 0}`

## Iceman (09): Ice Avalanche (HK) `sp_avalanche:HK`

Input `236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 31 | 31 |  |
| act | - | 1 |  |
| rec | 72 | 72 |  |
| hit | Launch | Launch |  |
| blk | -41 | -41 |  |

Harness note: st_from_hit,whiffed,unblocked
- code timer: `shl09_02_block_init:137 timer0 {'LK': 180, 'HK': 180}`
- code timer: `shl09_02_block_init:138 timer1 {'LK': 20, 'HK': 20}`
- code timer: `shl09_02_trail_init:191 timer0 {'LK': 16, 'HK': 16}`
- code timer: `shl09_02_shard_init:220 timer0 {'LK': 30, 'HK': 30}`
- code timer: `shl09_02_break:289 timer1 {'LK': 10, 'HK': 10}`
- code timer: `avalanche_init:970 timer1 {'LK': 2, 'HK': 2}`
- code timer: `avalanche_init:981 timer1 {'LK': 0, 'HK': 0}`

## Iceman (09): Ice Beam (LP) `sp_beam:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 20 |  |
| act | - | 1 |  |
| rec | - | 47 |  |
| hit | - | Launch |  |
| blk | - | -18 |  |

Harness note: st_from_hit
- code timer: `shl09_03_color:78 timer1 {'LP': 1, 'HP': 1}`
- code timer: `shl09_03_beam_init:204 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl09_03_beam_init:207 timer1 {'LP': 1, 'HP': 1}`
- code timer: `shl09_03_beam_move:301 timer0 {'LP': 1, 'HP': 1}`
- code timer: `beam_init:1043 timer0 {'LP': 40, 'HP': 40}`

## Iceman (09): Ice Beam (HP) `sp_beam:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 16 |  |
| act | - | 1 |  |
| rec | - | 48 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed,unblocked
- code timer: `shl09_03_color:78 timer1 {'LP': 1, 'HP': 1}`
- code timer: `shl09_03_beam_init:204 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl09_03_beam_init:207 timer1 {'LP': 1, 'HP': 1}`
- code timer: `shl09_03_beam_move:301 timer0 {'LP': 1, 'HP': 1}`
- code timer: `beam_init:1043 timer0 {'LP': 40, 'HP': 40}`

## Iceman (09): Ice Beam (air) (LP) `sp_jbeam:LP`

Input `air 236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 20 |  |
| act | - | 1 |  |
| rec | - | 47 |  |
| hit | - | Launch |  |
| blk | - | -8 |  |
- code timer: `shl09_03_color:78 timer1 {'LP': 1, 'HP': 1}`
- code timer: `shl09_03_beam_init:204 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl09_03_beam_init:207 timer1 {'LP': 1, 'HP': 1}`
- code timer: `shl09_03_beam_move:301 timer0 {'LP': 1, 'HP': 1}`
- code timer: `jbeam_init:1290 timer0 {'LP': 40, 'HP': 40}`

## Iceman (09): Ice Beam (air) (HP) `sp_jbeam:HP`

Input `air 236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 20 |  |
| act | - | 1 |  |
| rec | - | 52 |  |
| hit | - | Launch |  |
| blk | - | -26 |  |

Harness note: st_from_hit
- code timer: `shl09_03_color:78 timer1 {'LP': 1, 'HP': 1}`
- code timer: `shl09_03_beam_init:204 timer0 {'LP': 1, 'HP': 1}`
- code timer: `shl09_03_beam_init:207 timer1 {'LP': 1, 'HP': 1}`
- code timer: `shl09_03_beam_move:301 timer0 {'LP': 1, 'HP': 1}`
- code timer: `jbeam_init:1290 timer0 {'LP': 40, 'HP': 40}`

## Iceman (09): Arctic Attack `sp_arctic:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 7 | 16 | +9 |
| act | - | 1 |  |
| rec | 59 | 153 | +94 |
| hit | Launch | KD |  |
| blk | -28 | -35 | -7 |
| vs air | Launch | KD |  |
| vs downed | OTG | OTG |  |

Harness note: st_from_hit
- code timer: `shl09_01_init:84 timer1 {'LP': 3, 'HP': 3}`
- code timer: `shl09_01_init:102 timer1 {'LP': 35, 'HP': 35}`
- code timer: `shl09_01_move:140 timer1 {'LP': 3, 'HP': 3}`
- code timer: `arctic_init:1135 timer0 {'LP': 104, 'HP': 104}`
- code timer: `arctic_init:1136 timer1 {'LP': 30, 'HP': 30}`
- code timer: `arctic_keep:1202 timer0 {'LP': 60, 'HP': 60}`

## Iceman (09): Ice Avalanche (air) (LK) `sp_avalanche_air:LK`

Input `air 236+LK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 31 | 31 |  |
| act | - | 1 |  |
| rec | 72 | 72 |  |
| hit | Launch | Launch |  |
| blk | - | - |  |

Harness note: st_from_hit,whiffed,unblocked
- code timer: `shl09_02_block_init:137 timer0 {'LK': 180, 'HK': 180}`
- code timer: `shl09_02_block_init:138 timer1 {'LK': 20, 'HK': 20}`
- code timer: `shl09_02_trail_init:191 timer0 {'LK': 16, 'HK': 16}`
- code timer: `shl09_02_shard_init:220 timer0 {'LK': 30, 'HK': 30}`
- code timer: `shl09_02_break:289 timer1 {'LK': 10, 'HK': 10}`
- code timer: `avalanche_init:970 timer1 {'LK': 2, 'HK': 2}`
- code timer: `avalanche_init:981 timer1 {'LK': 0, 'HK': 0}`

## Iceman (09): Ice Avalanche (air) (HK) `sp_avalanche_air:HK`

Input `air 236+HK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 31 | 31 |  |
| act | - | 1 |  |
| rec | 72 | 72 |  |
| hit | Launch | Launch |  |
| blk | - | - |  |

Harness note: st_from_hit,whiffed,unblocked
- code timer: `shl09_02_block_init:137 timer0 {'LK': 180, 'HK': 180}`
- code timer: `shl09_02_block_init:138 timer1 {'LK': 20, 'HK': 20}`
- code timer: `shl09_02_trail_init:191 timer0 {'LK': 16, 'HK': 16}`
- code timer: `shl09_02_shard_init:220 timer0 {'LK': 30, 'HK': 30}`
- code timer: `shl09_02_break:289 timer1 {'LK': 10, 'HK': 10}`
- code timer: `avalanche_init:970 timer1 {'LK': 2, 'HK': 2}`
- code timer: `avalanche_init:981 timer1 {'LK': 0, 'HK': 0}`

## Iceman (09): Arctic Attack (air) `sp_arctic_air:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 5 | 14 | +9 |
| act | - | 1 |  |
| rec | 59 | 153 | +94 |
| hit | Launch | KD |  |
| blk | - | -35 |  |
| vs air | Launch | KD |  |

Harness note: st_from_hit
- code timer: `shl09_01_init:84 timer1 {'LP': 3, 'HP': 3}`
- code timer: `shl09_01_init:102 timer1 {'LP': 35, 'HP': 35}`
- code timer: `shl09_01_move:140 timer1 {'LP': 3, 'HP': 3}`
- code timer: `arctic_init:1135 timer0 {'LP': 104, 'HP': 104}`
- code timer: `arctic_init:1136 timer1 {'LP': 30, 'HP': 30}`
- code timer: `arctic_keep:1202 timer0 {'LP': 60, 'HP': 60}`
