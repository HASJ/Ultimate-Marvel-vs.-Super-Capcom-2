# Servbot

- The pieces that give back a point of red vital
  - [x] They meet fighters only: the one a Servbot carries passes through a team-mate's effects, and the ones scattered where he came in pass through the opponent's (`hit_ck_side`, `src/hit.c`)
- [x] Damage smoke
  - [x] It starts below 44 vitality, 22% of the bar as in the original game, and thickens below 33, 22 and 11. The numbers were still those of the 144 bar: 32, 24, 16 and 8 (`pl3a_main`, `src/s_pl3a.c`; `pls3a_02_low_vital_move`, `src/pls3a_02.c`)
