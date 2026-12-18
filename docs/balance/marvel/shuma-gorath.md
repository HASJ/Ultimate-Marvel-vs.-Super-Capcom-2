# Shuma-Gorath

- [x] Mystic Ray (new move)
  - Charge down for 40 counts, then press up and punch on the ground (`ray_ck`, `src/s_pl2d.c`).
  - The beam starts 45 degrees down and sweeps up from the eye, following the MvC3 example (`shuma-gorath_mystic-glare-move.mkv`).
    - `[2]8LP` (L) ends horizontal.
    - `[2]8HP` (M) ends 45 degrees up.
    - `[2]8LP+HP` (H) ends straight up.
  - The beam stops at the floor and leaves a fading trail that does no damage (`ray_floor_disp`, `src/disp.c`).
  - Above the floor it has no range limit and can hit above the screen (`pl2d_ray_hit`, `src/s_pl2d.c`).
  - Each hit has 4 base damage and can be blocked. The beam can hit again after 4 ticks (`pl2d_at_ray`, `data/hit_dt2d.c`, and `ray_move`, `src/s_pl2d.c`).
  - The eye turns in 3.75-degree steps through 37 poses. Shuma leans forward, straightens as he aims up, then draws back from each strength's final angle. The six tentacles and eye come from sprite 281 (`pl2d_special_21`, `pl2d_special_22`, `pl2d_special_23` and `pl2d_special_24`, `data/char_2d.c`, and `data/sprites/char_2d.txt`).
- [x] Hyper Mystic Ray (new move)
  - Level 1 hyper combo on the ground with `214PP`, also available via DHC (`hray_ck`, `hray_delay_ck`, `sp_hray`, `src/s_pl2d.c`).
  - Fires two rapid upward sweeps from -45 to 90 degrees (`ray_move`, `src/s_pl2d.c`) with a 60% wider beam (`PL2D_HRAY_RADIUS` 19.2 vs `PL2D_RAY_RADIUS` 12.0, `include/pl2d_def.h`, `ray_disp`, `src/disp.c`).
  - Pops grounded and downed opponents off the floor (`ATR_DOWN_LIFT`, `pl2d_at_hray`, `data/hit_dt2d.c`) so the two sweeps combo continuously.
