# Dhalsim

- Yoga Flame (63214P) and Yoga Blast (63214K)
  - [x] He no longer freezes when the flame cannot be made or leaves early: he goes on to the move's ending (`sp_frei_shot` and `sp_brast_shot`, `src/s_pl25.c`; `shl25_01_end`, `src/shl25_01.c`; `shl25_03_end`, `src/shl25_03.c`). No input reached it; it was tested with the pool of effects emptied by the test
- Yoga Strike (236+KK)
  - [x] Its start makes a defender who holds back guard before the super flash, so an assist timed on the flash can be guarded (`pl25_super_01`, `data/char_25.c`). The leap still gives no cue, so a fighter already in the air is caught as before. One who starts a back jump just as the Strike starts, and holds back without up, now guards on the ground instead of leaving it, and the grab passes over him; with up-back held he is caught a few ticks later
- Yoga Float
  - [x] Unfly is a move, `22+KK`: a take-off in 10 frames, 20 in the normal Yoga Float (see [system.md](../system.md), Unfly)
- [x] Yoga Fire in the air, refused because a fireball is out, no longer costs him the jump's attacks and air special (`fire_ck`, `src/s_pl25.c`)
