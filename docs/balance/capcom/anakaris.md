# Anakaris

- Royal Judgement (236K in the air)
  - [x] The curse no longer resets PDS: the uses of each move and the spent bounces last until the doll form ends, so the curse loop runs into PDS's steps (F18; `pl_mod_combo_reset`, `src/pl_mod.c`). The hit counter, the damage scaling and the stun still start over when the doll lands
- Coffin Fall (22+PP), ground and air
  - [x] Its start makes a defender who holds back guard before the super flash, so an assist timed on the flash can be guarded (`pl04_super_06`, `pl04_super_08`, `data/char_04.c`)
