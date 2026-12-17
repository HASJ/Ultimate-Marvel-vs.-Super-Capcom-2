# src_regions

Paths in this page are relative to `tools/c`.

- `src_regions` (`lib/src_regions.h`, `.c`): the game source files and the marked regions the tools and the move editor read and write, listed once.
  `src_files[]` holds the files in Save's order (the four engine files `src/pl_act.c`, `src/pl_bounce.c`, `src/pl_com.c`, `src/pl_pds.c`, then each row file of `src/rules/`), each in the slash and the backslash spelling and with its `home` (the engine file a row file is included in),
  indexed by `SrcFileId`;
  `src_regions[]` holds the 17 marked regions (`CANCEL_RULES`, `NML_CANCEL_RULES`, `RBEAT_CHAIN_LEN`, `REVERSE_BEAT`, `CHAIN_RULES`, `NML_FROM_RULES`, `RBEAT_CMD_NMLS`, `BOUNCE_RULES`, `LAUNCH_RULES`, `HARD_DOWN_RULES`, `SOFT_DOWN_RULES`, `CATCH_BOUNCE_RULES`, `AIR_HIT_RULES`, `GROUND_HIT_RULES`,
  `PDS_RULES`, `PDS_OPTS`, `PDS_INSTALLS`) and the two unmarked writes (`atck_gauge_tbl` and the `pl_gauge_add` line),
  each with its file, its two marker names and the two regex texts built from them (three groups for the writers that keep the markers, one for the readers), indexed by `SrcRegionId`.
  `src_region_text` gives the text between a region's markers, and `src_read_spliced` a file's text with the `#include "rules/NAME.h"` lines of its tables replaced by the row files (with a map of each line's file and line number):
  the readers that need a table's head and its rows in one text (`hit_audit`, `rule_rows`) use it.
  `c_data.c`, `nml_cancels.c`, `backup_git.c`, `backup_git_git.c`, `move_preview.c`, `gen_outputs.c` and the editor (`app_areas.c`, `app_baseline.c`, `app_drafts.c`, `app_undo.c`, `app_test_game.c`, `app_canvas.c`) take these paths and marker texts from it,
  so a region that moves to another file changes one row.
  It holds no line number, no value and no data file's name (`data/char_XX.c` and the others), and not the files that are read by name and are not regions (`char_props_read_site_files`, `state_groups.c`).
  The suite `src_regions` (in the runner's fast suites) checks the table against the repository's own source: every file exists, every marker occurs once in its file with its begin before its end, and the regexes find the region.
