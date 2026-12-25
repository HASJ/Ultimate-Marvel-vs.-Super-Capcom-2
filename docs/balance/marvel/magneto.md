# Magneto

- Flight
  - [x] Unfly is a move, `22+KK`: a take-off in 12 frames, 24 in the normal flight (see [system.md](../system.md), Unfly)
- Hyper-grav
  - [x] It shouldn't be techable or the projectiles should be much faster to balance it out
  - [x] The hold cannot be mashed out of: it always lasts its 64 frames. It ends early only on a KO, a hit on the held opponent or the round's end (`shl2c_03_hold`, `src/shl2c_03.c`)
  - [x] The held side may counter-tag during it, from the magnet's hit through the hold and the drag: the partner comes in, and the held fighter stays caught until the magnets let go (see [system.md](../system.md), Counter-tag)
  - [x] The Beta assist is the HK version (it was the LK one), and so is the Beta variable counter (`pl2c_sp_assist`, `pl2c_sp_zero`, `src/s_pl2c.c`)
- Magnetic Blast
  - [ ] Add 3f airdash cancellable window 2f after the projectile has been launched
- 5HK
  - [x] The first hit super jump cancels on hit only: a super jump input (`2` then `8`, or KK) made from the hit through the hitstop to the end of the first hit's active frames gives a super jump; `8` alone gives no jump, and a guarded or whiffed kick no cancel (the kara super jump of the startup's first frames, in `system.md`, is unchanged). The second hit keeps its own launcher cancel (`cancel_rules[]` row `ATCK_STAND_HK` with `CANCEL_SJUMP`, `src/rules/cancel_rules.h`)
- 2HK
  - [x] Its super jump cancel window is wider on hit: a super jump input made in the hitstop is kept for the first frame after it (it was dropped), and the cancel lasts to the end of the move's recovery (it ended with the slide's active frames); `8` alone gives no jump, and a guarded or whiffed slide no cancel (`cancel_rules[]` row `ATCK_CROUCH_HK` with `CANCEL_SJUMP`, `src/rules/cancel_rules.h`)
- 5HP
  - [x] Wall bounce on hit, only against an airborne opponent (`bounce_rules[]` with `need_air`, `src/rules/bounce_rules.h`)
    - A grounded opponent takes its launch as before
- [x] Magnetic Tempest in the air without gauge, and Hyper Grav in the air while a magnet is out, no longer cost him the jump's attacks and air special (`tempest_ck`, `grav_ck`, `src/s_pl2c.c`)
