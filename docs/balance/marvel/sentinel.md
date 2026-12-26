# Sentinel

- Fly/unfly
  - [x] Unfly is a move, `22+KK`: he takes off in 8 frames, 16 in the normal flight (see [system.md](../system.md), Unfly)
    - [x] Fix the unfly glitch into a move that costs meter to maintain
    - [x] Unfly mode is entered by the command 22+KK
    - [x] Assist calls during unfly mode cost an additional 25% gauge units
    - [x] A badge signifies that unfly is currently on
- HP/2HP
  - [x] The last frames of the crouching laser can be guarded: while the beam pulls back a defender who holds back stays in guard, in the air too (`pl34_crouch_p_03`, `data/char_34.c`). The standing laser stops hitting when it starts to pull back
- [x] Flight (214KK)
  - [x] The blue flame goes with the flight in every way out of it: a DHC, a tag and Anakaris's curse too. It used to stay on Sentinel, his assist included, until the next flight (`pl34_tlocal_init`, `src/s_pl34.c`)
- [x] Hard Drive (j.236PP)
  - [x] In flight, the end of the flight's time waits for it instead of cutting it, as it already did for a special move (`pl34_main`, `src/s_pl34.c`)
