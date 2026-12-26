# Sabretooth

- Hyper Birdie (63214KK)
  - [x] It lasts until its own Birdie has left, also in a team hyper started with a Birdie still out. The first Birdie to leave used to end it (`hbirdie_move`, `src/s_pl2b.c`; `hbirdie_w`, `include/pl2b_def.h`)
  - [x] As a DHC it is refused while a Birdie is out, as it already was on the ground (`hbirdie_delay_ck`, `src/s_pl2b.c`)
- Weapon X Rush (623PP)
  - [x] As a DHC it is read before Berserker Claw X (236PP), the order of the ground checks: 6236PP gives Weapon X Rush (`pl2b_delay_ck`, `src/s_pl2b.c`)
    - So a 236PP done right after holding forward gives Weapon X Rush in a DHC too, as it can on the ground; it used to give Berserker Claw X. Letting go of forward about 10 frames before the motion mostly avoids it
