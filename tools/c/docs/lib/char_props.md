# char_props

Paths in this page are relative to `tools/c`.

- `char_props`: `tools/move_editor/char_props.py`, a character's movement and body properties in the game's C source:
  the per-character tables of `src/chrmove.c` and `src/chrdef.c` (with names, units, scales, read sites and descriptions), the jumps stepped in float32, and the literal speeds and frames of the character's dash, own air dash, Morrigan's and Ken's air dash tables and Sentinel's flight;
  the writers `set_property`, `set_constant` and `apply_change` change one number through `src_patch`'s file helpers.
  A failure is false with the Python's exception class and text in a `SrcPatchErr`; where it differs from the Python is listed in `char_props.h`.
  The suite `char_props` holds 13 of the 15 cases of `test_char_props.py` and the case of `test_copied_tables.py`, on copies under `test_tmp()`; of the two others, the stage case is in the suite `src_stage` and the last needs a headless run of the port.
