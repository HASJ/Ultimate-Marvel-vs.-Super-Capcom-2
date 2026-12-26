# Felicia

- `214KK` Please Help Me
  - [x] The helper holding someone stops at the screen's edges and takes the one held with it, as a fighter's throw does (`catch_em_pos_set`, `src/pl_dm.c`)
    - Before, they could stand partly off the screen
  - [x] A helper left from an earlier use no longer reports for the new one (`help_w`, `include/pl20_def.h`)
    - Before, a second Please Help Me done while a helper of the first was still on the screen ended as a miss at once, and if its helper caught in that moment it held the opponent, untouchable, to the end of the round
  - [x] The helpers let the opponent go when Felicia is out of the move (`shl20_01_off_ck`, `src/shl20_01.c`)
