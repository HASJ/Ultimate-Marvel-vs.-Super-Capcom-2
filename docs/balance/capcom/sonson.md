# SonSon

- Peach (Alpha assist)
  - [x] It meets fighters only: a team-mate's effect with a body no longer takes the health (`hit_ck_side`, `src/hit.c`)
- POW (236KK)
  - [x] The fruit catches the opponent also when it strikes a projectile or an object on the same tick. It used to count only the object, let the opponent go and strike them again: twice through one fireball, over 100 times inside the Servbots' team hyper (`shl14_02_em_set`, `src/shl14_02.c`)
