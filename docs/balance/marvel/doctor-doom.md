# Doctor Doom

- 2HK
  - [x] It can always be guarded low: a defender who holds down-back guards it on every frame. It hit through the guard about half of the time, because its startup did not show as an attack (`pl0f_crouch_k_02`, `data/char_0f.c`)
  - [x] A super jump leaves it only in the first frames, as with every other normal. It could leave the whole startup, for the same reason
- Flight
  - [x] Unfly is a move, `22+KK`: a take-off in 7 frames, 14 in the normal flight (see [system.md](../system.md), Unfly)
- [x] Photon Array in the air without gauge gives Photon Shot, as on the ground. It used to give an air dash; with the air dash spent it gave nothing and cost him the jump's attacks and air special (`array_ck`, `src/s_pl0f.c`)
