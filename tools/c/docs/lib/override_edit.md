# override_edit

Paths in this page are relative to `tools/c`.

- `override_edit`: `tools/move_editor/override_edit.py`, where each kind of move (normal, command normal, special, hyper, throw, combo, assist, follow-up) keeps its name, properties and measure hints in `move_overrides/char_XX.json`, and the edits of that JSON in memory:
  `describe`, `set_field` (an emptied entry is pruned), `get_traits`, `set_traits` and `traits_text`.
  A refused edit is false with the Python's `ValueError` text.
  Where it differs from the Python is listed in `override_edit.h` (a malformed override file stops the program; text is matched as bytes; a NUL byte cuts a string).
  The suite `override_edit` holds the five cases of `OverrideEditTests` (`test_editor.py`) on moves written out as literals; their checks that rebuild the moves after a write wait for `editor_data`.
