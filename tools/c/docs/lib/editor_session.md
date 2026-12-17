# session

Paths in this page are relative to `tools/c`.

- `session`: `tools/move_editor/session.py`, what the move editor keeps between runs and how it meets the display, with no Tk:
  the state file read and cleaned (`session_load_state`, `session_clean_state`: a missing, damaged or foreign file remembers nothing, a value of the wrong type is dropped), saved through a temp file and a rename (`session_save_state`),
  DPI awareness asked of Windows before the first window (`session_enable_dpi_awareness`), the Tk scaling kept in range (`session_sane_scaling`, `session_dpi_factor`), a remembered window moved back on the screen (`session_fit_geometry`) and the old inspector tab names (`session_inspector_tab_name`).
  `session.h` lists where it differs from the Python:
  a state file with a number beyond int64 or a lone surrogate escape remembers nothing, a string that is not valid UTF-8 is dropped, the temp file carries the process id, `session_default_path` takes the repository root, paths are ANSI, and the DPI calls are loaded by their full System32 path.
  The suite `session` holds SessionTests of `test_keyboard2.py` and the `clean_state` cases of Polish14Tests (`test_polish14.py`); the DPI case runs on fakes.
