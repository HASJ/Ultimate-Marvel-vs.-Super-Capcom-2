# Magneto

- Hyper-grav
  - [x] It shouldn't be techable or the projectiles should be much faster to balance it out
  - [x] The hold cannot be mashed out of: it always lasts its 64 frames. It ends early only on a KO, a hit on the held opponent or the round's end (`shl2c_03_hold`, `src/shl2c_03.c`)
  - [x] The held side may counter-tag during it, from the magnet's hit through the hold and the drag: the partner comes in, and the held fighter stays caught until the magnets let go (see [system.md](system.md), Counter-tag)
  - [x] The Beta assist is the HK version (it was the LK one), and so is the Beta variable counter (`pl2c_sp_assist`, `pl2c_sp_zero`, `src/s_pl2c.c`)
- Magnetic Blast
  - Add 3f airdash cancellable window 2f after the projectile has been launched
- 5HP
  - [x] Wall bounce on hit, only against an airborne opponent (`bounce_rules[]` with `need_air`, `src/pl_bounce.c`)
    - A grounded opponent takes its launch as before
    - It counts as one of the combo's wall bounces
