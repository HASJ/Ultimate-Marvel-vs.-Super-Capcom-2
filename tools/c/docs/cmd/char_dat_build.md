# char_dat_build

Paths in this page are relative to `tools/c`.

- `char_dat_build --char XX [--char XX ...] [--root DIR] [--disc DIR] [--check]` builds a character's `PLxx_DAT.BIN` (`XX` is the id in hex) from the sources, which until now only the move editor's save did, in `lib/pl_dat_build.c`:
  parts 5 to 8 are compiled from `data/char_XX.c` and its companions with the same calls and arguments as the editor's save (`c_data_load_character`, then `c_data_compile_char_bin`, `_frame_box_bin`, `_hit_box_bin` and `_hit_data_bin` with 128 rows),
  parts 0 and 1 come from the sprite recipe `data/sprites/char_XX.txt` when it exists (as `sprite_import` makes them) and stay as they are when it does not, and every other part is the file's own.
  `--root` defaults to the repository found from the current folder upward and `--disc` to `ROOT/ports/build-dist/disc`.
  The file is written only when the result differs from it, through a temporary file and a rename (so a hard link to the old file keeps the old bytes), and one line says "up to date" or which parts changed, with their old and new sizes.
  `--check` never writes and exits with status 1 when a file is out of date.
  Several `--char` are built in the order given and in one process, with one line each; the first that fails stops it, and its file is named in the error.
  The port's install gives it every character at once (`ports/README.md`).
  It has no Python original.
