# Gambit

- Royal Flush
  - [x] His staff is drawn in both places where he holds it: behind him as he throws it up, and in front of him as he catches it at the end, whichever way he faces (`shl28_00_t9_fall`, `src/shl28_00.c`)
    - Before, it was missing from his hands at the catch, and facing right also at the throw: it was drawn far off the screen. Only the picture changes: the staff hits where it did
  - [x] It always lasts three loops of the throw, also when no effect can be made because too many are on screen (`royal_wait`, `src/s_pl28.c`)
    - Before, it then kept the count an earlier blow had left, up to 255 loops, until a delayed hyper combo ended it
