# shot_hit

Paths in this page are relative to `tools/c`.

- `shot_hit`: `move_editor/shot_hit.py`.
  `shot_hit.c` holds the shot family, `shot_owner_stop`, `shot_atck_no`, `shot_rearm` and `ShotHit`; `shot_hit_reg.c` holds `_RegInterp` (code_timing's path runner with the overrides of `CtInterpHooks`) and `shot_register_lag`; `shot_hit_priv.h` holds the names the two files share.
  A caller sets `calc_root_set` before an answer.
  `tests/test_shot_hit.c` also holds the seven ComputeAdvantageTests of `test_shot_hit.py` (`frame_data_compute_advantage` with a `ShotHit`), and the cases that mock a reader through the test switches of `shot_hit_priv.h` (`sh_test_set_readers_none`, `sh_test_set_runs_hit_work_set`):
  no program sets them.
