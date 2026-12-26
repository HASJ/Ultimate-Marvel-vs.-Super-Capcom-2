# Anakaris

- Air stall
  - [x] The first three special moves of a jump hold him still in the air. From the fourth on he sinks 4 dots a frame while the move runs, and his fall goes on from that speed (the user, 2026-12-16; `pl04_sp_atck`, `src/s_pl04.c`; `PL04_AIR_STALLS` and `PL04_AIR_SINK`, `include/pl04_def.h`)
    - Coffin Dance (22+button), Royal Judgement (236K), Cobra Blow (46P) and Mummy Drop (236P) count, on hit or whiff. Hyper combos, normals and the air dash do not
    - The count starts over on the ground and when he is hit or thrown
- Royal Judgement (236K in the air)
  - [x] The curse no longer resets PDS: the uses of each move and the spent bounces last until the doll form ends, so the curse loop runs into PDS's steps (F18; `pl_mod_combo_reset`, `src/pl_mod.c`). The hit counter, the damage scaling and the stun still start over when the doll lands
- Coffin Fall (22+PP), ground and air
  - [x] Its start makes a defender who holds back guard before the super flash, so an assist timed on the flash can be guarded (`pl04_super_06`, `pl04_super_08`, `data/char_04.c`)
