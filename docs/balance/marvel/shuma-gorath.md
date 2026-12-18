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
- [x] Gamma assist replaced with H Mystic Ray
  - The gamma assist (`pl_personal` 2) does `pl2d_sp_ray` at strength H (`atck_level` 2, the `LP+HP` sweep that ends straight up) instead of Mystic Stare (`pl2d_sp_assist`, `src/s_pl2d.c`). The alpha (Mystic Stare) and beta (Mystic Smash) assists and the variable counter (`pl2d_sp_zero`) are unchanged.
  - Shuma comes in at the corner of the screen. His jump in lands on the wall behind the point, the wall `eye.x` 285 away on the side the point's back is to, not at the usual distance from the point (`pl_assist_in_set`, `src/pl_act.c`, a branch for `PL_SHUMA_GORATH` with `pl_personal` 2; the wall is the one `pl_wall_ck`, `src/pl_sub.c`, holds fighters to). He comes down in the same 21 steps as any partner (`act_change_assist_move`, `src/pl_main.c`), turns to the opponent (`pl_dir_set`, in `sp_ray`) and fires from there; the beam is the normal Mystic Ray's (`sp_ray`, `ray_move`, `src/s_pl2d.c`, row `pl2d_at_ray`, `data/hit_dt2d.c`), so it hits, can be blocked and leaves the same trail.
  - The character select names the move from the assist slot (`sel_assist_move`, `src/sel_label.c`), so the gamma label reads "Mystic Ray".
