# sel_move_names

Paths in this page are relative to `tools/c`.

- `sel_move_names`: the writer half of `tools/sel_move_names.py` (`c_string`, `render`, `assist_moves`, `main`).
  The reader half (`read_moves`) is `frame_data_sel_moves` in `frame_data_assist.c`, which the calculator's move names also use.
  The program `sel_move_names [--root DIR] [--check]` writes `src/sel_move_name.c`.
  With `--check` it lists the assists' moves with no name and exits 1 when one has none or the file is stale, with the Python's lines.
  Equal to the Python per character on the 59 tables and on the whole file.
