# gen_source_map

Paths in this page are relative to `tools/c`.

- `gen_source_map [--root DIR]`: writes `docs/source_map/`, the map of the source names:
  `README.md` with the name patterns, a line for each shared file of `src/`, `src/dc/`, `include/` and `data/` (not `src/lib/`) and the list of characters, and `characters/XX-NAME.md` with each character's code, headers and data.
  A file's line is the first paragraph of the comment it opens with (`include/button_timing.h`, which the move editor keeps to one line, has its line in the program).
  The character names are `constants_characters`'.
  Run it from the root after a file is added, renamed or its opening comment changed; a run on the same sources writes the same bytes.
