# src_patch

Paths in this page are relative to `tools/c`.

- `src_patch`: `tools/move_editor/src_patch.py`, the writers that change one gameplay constant in the game's C source and nothing else of the file.
  They are `set_assist` / `set_unison` (with the twin routine `plXX_sp_zero` / `plXX_sp_gattai` in the same write), `set_counter`, `set_entry_offset` (`change_in_ofs_tbl`), `set_assist_type` (`sel_glow_step_tbl`) and `set_timer_frames` (a `Timer_Gauge_Set` length, hex kept as hex).
  Each returns the files it wrote, or false with the `SrcPatchError` text of the Python; where it differs from the Python (the texts of read and write failures, ASCII-only name checks, a missing `sel_light.c`) is listed in `src_patch.h`.
  The suite `src_patch` holds the 47 cases of `test_src_patch.py` (OverridesTests on `move_catalog`'s override files), all on copies under `test_tmp()`.
