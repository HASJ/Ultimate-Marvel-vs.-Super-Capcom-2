# c_data

Paths in this page are relative to `tools/c`.

- `c_data`: the character data reader and writer of `c_data.py`.
  It parses `data/*.c`, `include/plXX_def.h` and `src/s_plXX.c`, compiles the four character binaries, edits boxes, and saves the `.c` files and the tables in `pl_act.c`, `pl_bounce.c`, `pl_com.c` and `pl_pds.c`.
  Every saver writes the line ends its file has now (CRLF when the file holds a CR, else LF; a new file gets LF: `util_write_text_like`), so a Save in a tree that holds LF changes no byte but its own;
  the marked regions of `pl_com.c`, `pl_bounce.c` and `pl_pds.c` are rewritten through one helper (`cd_replace_region`), which doubles the backslashes of a comment;
  and a comment with a comment end, a control character or a byte above 0x7f is refused (`c_data_comment_problem`: the saver stops with the reason and the row's character, and the editor's Name entry reports it and keeps the old name).
