# frame_data

Paths in this page are relative to `tools/c`.

- `frame_data`: `frame_data.h` and `frame_data_load.c`, the loader half of `move_editor/frame_data.py` (`PL??_DAT.BIN` Part 5 and the source path, flat rows, `frame_duration`, `frame_is_active`).
  Public names start with `frame_data_`, private ones with `fd_`.
  `frame_data_timing.c`,
  `frame_data_adv.c` and `frame_data_assist.c` port the calculator half of `move_editor/frame_data.py` up to `assist_type_names` (the timing of a sequence, the move chain and invulnerability, code defense, the hit stop gain, the advantage, the properties, the assists, the timers and the move names);
  `frame_data_move.c` ports `compute_move_timing` (with `SpawnHint`, `_flash_match` and `_flash_tick`); the command normals are in `frame_data_cmd`.
- `calc_core`: what every module of the frame-data calculator shares: interned names, an arena, maps and sets that keep insertion order as Python's do, and the tagged value `CalcVal`.
- `frame_data_cmd`: the last third of `move_editor/frame_data.py` (from `CommandNormal` to the end):
  `extract_plain_normals`, `range_normal_variants`, `extract_command_normals`, `extract_extra_throws` and `extract_target_combos`, which read a character's `src/s_plXX.c` for the normals that have no table.
  It keeps the Python's cache of a character's source, which `frame_data_cmd_caches_clear` empties, and `frame_data_clear_source_caches` with it; the move names come from `frame_data_move_names`.
  `tests/test_frame_data_cmd.c` holds the cases of `test_frame_data.py` and `test_movelists.py` that call these functions, with the Python's values in `tests/frame_data_cmd_cases.inc`.
