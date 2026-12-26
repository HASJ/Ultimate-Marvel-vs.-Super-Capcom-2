# code_timing

Paths in this page are relative to `tools/c`.

- `code_timing`: `move_editor/code_timing.py`.
  The reader (`code_timing_parse.c`: the preprocessor on build constants, the statement parser, the tree cache, parameters and local tables; `code_timing_eval.c`: `evaluate`, `_number`, `parse_defines` and the text helpers),
  the path runner (`code_timing_interp.c`: the states, the interpreter and the repo index behind `_repo_touches`, read under `calc_root()`) and the answers (`code_timing_answers.c`: `init_step`, `handover_by_end`, `bumps_on_end`, `effect_init_step`, `spawn_flag`).
  `code_timing_priv.h` holds the names the module's files share.
  The runner follows `continue` as a path of its own beside `break` and `return`: it goes on with the step of the `for` or the test of the loop.
  `handover_by_end` says "cond" when a test that can leave the routine stands before the set: the tests inside a routine it calls do not count once that routine returns, and a branch of an `if` or a case of a `switch` counts as leaving also when its paths end in a jump table with no routine that reaches the target.
  A caller sets `calc_root_set` before an answer, and clears the caches with `code_timing_reader_caches_clear()` before it frees the `CFunc`s.
  `tests/test_code_timing.c` also holds the cases of `test_code_timing.py` that read the helpers of `code_timing_priv.h` (`_RepoIndex`, `_repo_touches`, `_work_entries`) or the interpreter (`ct_interp_steps`, `ct_interp_refine`, an index of hand-given definitions through `ct_repo_index_add`),
  and EveryInitTests' sweep of every `*_init` of `src/s_pl*.c`.
  `ct_test_set_work_entries_unsupported` is a test switch: no program sets it.
