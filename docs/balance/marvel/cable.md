# Cable

- Electrap (214K)
  - [x] The grenade holds, and lets go, the fighter it caught. When a capture assist (Spider-Man's Web Ball, Thanos's sphere) caught Cable during the hold, it let the assist go instead and its victim stayed caught until the next hit (`shl17_01_hold`, `src/shl17_01.c`)
- [x] Hyper Viper Beam in the air without gauge, or with Time Flip's shot still out, gives Viper Beam, as on the ground. It used to give nothing and to cost him the jump's attacks and air special (`hviper_ck`, `src/s_pl17.c`)
- [x] Electrap in the air, refused because a grenade is out, no longer costs him the jump's attacks and air special (`electrap_ck`, `src/s_pl17.c`)
