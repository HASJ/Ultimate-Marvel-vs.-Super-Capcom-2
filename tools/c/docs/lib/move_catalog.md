# move_catalog

Paths in this page are relative to `tools/c`.

- `move_catalog_src`: the first part of `move_catalog.py`: `_Src`, `_src_from_text`, `_load_src` (without its cache), `_Defs` and `_parse_defs`.
- `move_catalog`: with `move_catalog_cmd.c`, `move_catalog_walk.c` and `move_catalog_r2.c`, the first half of `move_catalog.py`, everything above `_derive_move`:
  the data model, `parse_forms`, the names and labels, the command readers, `_dfs_collect` and `_resolve_spawn`, the version sets and level maps, and the `routine_2` and assist readers.
  The comparison printers needed by the tests are in `tests/fixtures/dump_catalog1.c` and its header.
  `_title` and `short_comment` handle ASCII text only.
- `move_catalog` part 2: `move_catalog_derive.c`, `move_catalog_build.c` and `move_catalog_ovr.c` (declared at the end of `move_catalog.h`) port the second half of `move_catalog.py`, from `_derive_move` to the end:
  deriving a move, stances and variable counters, naming, forms, `build_catalog`, and the override files (`load_overrides`, `save_overrides`, `dump_overrides`, `apply_overrides`).
  The retained comparison printers are in `tests/fixtures/dump_catalog2.c` and its header.
  A move gives versions by strength when its own routines read `atck_level` or `atck_pk`;
  a move whose strength only a shot it starts reads (the walk follows only `shlXX_YY..._set(...)` spawns) gets them from its override `"strength_versions": true`,
  which `build_catalog` passes to `move_catalog_derive_move` (Blackheart's Inferno: its fiends gather 160 px ahead for LP and at the target's x for HP, `src/shl35_03.c:147-155`).
- A command's check is a call of `com_nml_ck`, `com_tame_ck`, `com_seq_ck`, `com_rot_ck`, `com_renda_ck` or `com_hold_ck` with the command's array, or of Shuma-Gorath's `tame_punch_ck` (`src/s_pl2d.c`), which is a charge check (`CHECK_CALL_RE_TEXT`, `lib/move_catalog_cmd.c`).
  A level the check sets on a line that asks for both buttons (`sw == KEY_PUNCH`) belongs to LP+HP and to neither version (`both_buttons_line`, `lib/move_catalog_walk.c`).
