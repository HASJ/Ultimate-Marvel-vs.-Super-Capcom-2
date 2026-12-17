# rearm

Paths in this page are relative to `tools/c`.

- `rearm`: `move_editor/rearm.py` whole.
  `rearm.c` holds the reader: `Rearm`, the sites a `HIT_RESET` or a clear of `hit_flag` stands on, `_ShortCircuit` and `_Watch` as `CtInterpHooks` (`value`, `run` and `opaque_replace`), `rearms_in`, `normal_rearm` and `normal_prm_clear`.
  `rearm_hit.c` holds `last_hit`, `advantage` and the lever helpers.
  `rearm_run.c` holds the functions that take a routine run (`RrRoutineRun`): `run_fighter_hits`, `run_moves`, `run_pushes_by_place`, `run_advantage` and `run_other_hits`, equal to the Python on the 747 real calls of the generator's page build for 59 characters.
  The module keeps its own `rearm_unknown_log`.
  A caller sets `calc_root_set` before an answer.
  `CtInterpHooks` also takes `value`, `run` and `opaque_replace`, which `rearm` uses; `ct_interp_value_base` and `ct_interp_opaque_base` are the base behaviour a hook can call.
