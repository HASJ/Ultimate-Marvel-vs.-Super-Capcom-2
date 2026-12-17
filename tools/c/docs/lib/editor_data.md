# editor_data

Paths in this page are relative to `tools/c`.

- `editor_data`: `tools/move_editor/editor_data.py`, the movelist pipeline's view of one character built from the move editor's in-memory data, in `lib/editor_data.c` and `editor_data_run.c`:
  the editor's moves by category (assist links with their THC hypers, forms and form index), `live_row` (a move's row computed again after an edit), the measured table (cached per root, behind a lock), `render_temp_ml`, `write_temp_ml` and `restore_ml` for the temporary page in the game folder,
  and `measure_and_sync`,
  which runs `gen_movelists.exe --repo-root R --out-root R --changed --chars XX` (the characters whose inputs changed, plus the one being measured) and then `measure_movelists.exe --chars XX` (with `--cancel-file` when the caller gives one: `measure_and_sync_gated`'s Cancel;
  exit code 3 with a last line `CANCELLED` is a cancel, false with the message "cancelled" and no copy),
  hidden in a job object that is ended at the timeout, with every process they started.
  Where it differs from the Python is listed in `editor_data.h`.
  The suite `editor_data` runs its pass over the characters (live row = page row = binary-page row, and the rendered page against the file on disk) in process for Ryu (`00`), Strider (`05`) and Sakura (`22`).
  `EDITOR_DATA_TEST_CHARS=lo-hi` (hex, e.g. `00-0e`) runs that pass alone over a wider range on request; it reports `0a`, `16` and `30`, whose tracked pages and `PL??_DAT.BIN` differ from their sources for five normals.
  The former Tk app cases are covered by the C editor tests (see `editor/tests/ported_cases.md`).
