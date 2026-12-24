# Anakaris

- Royal Judgement (236K in the air)
  - [x] The curse no longer resets PDS: the uses of each move and the spent bounces last until the doll form ends, so the curse loop runs into PDS's steps (F18; `pl_mod_combo_reset`, `src/pl_mod.c`). The hit counter, the damage scaling and the stun still start over when the doll lands
