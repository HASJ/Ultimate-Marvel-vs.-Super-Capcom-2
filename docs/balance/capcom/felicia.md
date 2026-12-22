# Felicia

- `214KK` Please Help Me
  - [x] The helper holding someone at the screen's edge can stand partly off it (`catch_em_pos_set`, `src/pl_dm.c`)
    - Before, the game sometimes moved the pair inside, depending on which effect was in memory next to the helper. That check wrote past the helper's memory and could crash the game, so it is now for fighters only
