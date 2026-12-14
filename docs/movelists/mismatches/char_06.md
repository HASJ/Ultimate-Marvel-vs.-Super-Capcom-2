# Computed versus measured mismatches: Cyclops (06)

10 move(s) where the in-game measurement differs from the computed frame data.

## Cyclops (06): Optic Blast (LP) `sp_blast:LP`

Input `236+LP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 19 |  |
| act | - | 1 |  |
| rec | - | 44 |  |
| hit | - | -11 |  |
| blk | - | -18 |  |

Harness note: st_from_hit
- code timer: `shl06_01_head_move:296 timer0 {'LP': 10, 'HP': 10}`
- code timer: `blast_init:1133 timer0 {'LP': 10, 'HP': 10}`
- code timer: `blast_init:1149 timer0 {'LP': 12}`
- code timer: `blast_init:1152 timer0 {'HP': 10}`
- code timer: `blast_fire:1179 timer0 {'LP': 8, 'HP': 8}`

## Cyclops (06): Optic Blast (HP) `sp_blast:HP`

Input `236+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 17 |  |
| act | - | 1 |  |
| rec | - | 42 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed,unblocked
- code timer: `shl06_01_head_move:296 timer0 {'LP': 10, 'HP': 10}`
- code timer: `blast_init:1133 timer0 {'LP': 10, 'HP': 10}`
- code timer: `blast_init:1149 timer0 {'LP': 12}`
- code timer: `blast_init:1152 timer0 {'HP': 10}`
- code timer: `blast_fire:1179 timer0 {'LP': 8, 'HP': 8}`

## Cyclops (06): Gene Splice (HP) `sp_gene:HP`

Input `623+HP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | 6 | 6 |  |
| act | 20 | 20 |  |
| rec | 34 | 34 |  |
| hit | Launch | Launch |  |
| blk | -36 | -34 | +2 |
| vs air | Launch | Launch |  |
- code timer: `shl06_00_init:65 timer1 {'LP': 257, 'HP': 257}`
- code timer: `shl06_00_up_init:132 timer0 {'LP': 120, 'HP': 120}`
- code timer: `kick_init:1578 timer0 {'LP': 1, 'HP': 3}`

## Cyclops (06): Running Neckbreaker `sp_neckbreaker:*`

Input `[4]6+K`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | - |  |
| act | - | - |  |
| rec | 47 | 74 | +27 |
| hit | - | - |  |
| blk | - | - |  |

Harness note: non_attack
- code timer: `grab_init:1716 timer0 {'*': 28}`

## Cyclops (06): Optic Sweep `sp_sweep:*`

Input `632+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 24 |  |
| act | - | 1 |  |
| rec | - | 44 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: st_from_hit,whiffed,unblocked
- code timer: `shl06_01_head_move:296 timer0 {'LP': 10, 'HP': 10}`
- code timer: `sweep_start:1875 timer0 {'LP': 10, 'HP': 10}`
- code timer: `sweep_fire:1888 timer0 {'LP': 8, 'HP': 8}`

## Cyclops (06): Super Optic Blast `sp_super:*`

Input `236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 28 |  |
| act | - | 1 |  |
| rec | - | 80 |  |
| hit | - | -3 |  |
| blk | - | - |  |

Harness note: st_from_hit,unblocked
- code timer: `shl06_01_head_move:296 timer0 {'LK': 10, 'HK': 10}`
- code timer: `super_start:1293 timer0 {'LK': 50, 'HK': 50}`
- code timer: `super_fire:1328 timer0 {'LK': 8, 'HK': 8}`

## Cyclops (06): Mega Optic Blast `sp_mega:*`

Input `236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 35 |  |
| act | - | 1 |  |
| rec | - | 108 |  |
| hit | - | KD |  |
| blk | - | -25 |  |

Harness note: st_from_hit
- code timer: `shl06_02_head_move:204 timer0 {'LP': 4, 'HP': 4}`
- code timer: `mega_start:1495 timer0 {'LP': 60, 'HP': 60}`

## Cyclops (06): Optic Blast (air) `sp_blast_air:*`

Input `air 236+P`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 17 |  |
| act | - | 1 |  |
| rec | - | 36 |  |
| hit | - | - |  |
| blk | - | - |  |

Harness note: whiffed,unblocked,not_air
- code timer: `shl06_01_head_move:296 timer0 {'LP': 10, 'HP': 10}`
- code timer: `blast_init:1133 timer0 {'LP': 10, 'HP': 10}`
- code timer: `blast_init:1149 timer0 {'LP': 12}`
- code timer: `blast_init:1152 timer0 {'HP': 10}`
- code timer: `blast_fire:1179 timer0 {'LP': 8, 'HP': 8}`

## Cyclops (06): Super Optic Blast (air) `sp_super_air:*`

Input `air 236+KK`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 29 |  |
| act | - | 1 |  |
| rec | - | 77 |  |
| hit | - | +0 |  |
| blk | - | -7 |  |
- code timer: `shl06_01_head_move:296 timer0 {'LK': 10, 'HK': 10}`
- code timer: `super_start:1293 timer0 {'LK': 50, 'HK': 50}`
- code timer: `super_fire:1328 timer0 {'LK': 8, 'HK': 8}`

## Cyclops (06): Mega Optic Blast (air) `sp_mega_air:*`

Input `air 236+PP`, status OK.

| Field | Computed | Measured | Delta |
|-------|---------:|---------:|------:|
| st | - | 29 |  |
| act | - | 1 |  |
| rec | - | 92 |  |
| hit | - | KD |  |
| blk | - | -9 |  |
- code timer: `shl06_02_head_move:204 timer0 {'LP': 4, 'HP': 4}`
- code timer: `mega_start:1495 timer0 {'LP': 60, 'HP': 60}`
