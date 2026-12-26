# Zangief

- Final Atomic Buster (360PP) and Ultimate Atomic Buster (360KK)
  - [x] When the last grab in the air is lost he lands and can act again. The game had no floor in that step, so he fell below the stage and never came back (`fab_g_catch` and `uab_g_catch`, `src/s_pl01.c`). Nobody has reached it by playing; it was tested with an opponent held in the air
