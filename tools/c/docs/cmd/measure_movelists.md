# measure_movelists

Paths in this page are relative to `tools/c`.

- `measure_movelists`: a results line (`RES`, tab-separated) has eleven fields and, since 2026-12-14, a twelfth: the measured outcome against an opponent in the air (a reaction's name, `-` when the move did not touch him, empty when not tried; a line written before it reads as not tried).
  The tool keeps each line as the game wrote it.
  `gen_movelists` works out what the data gives for the same (`gen_build_air_outcomes`, `lib/gen_build.h`: the page is built once more with the reactions of the air stance, `dm_tbl`'s third row through `hit_audit_handler`, any bounce of `bounce_rules` and `soft_down_rules`;
  a knockdown of `air_hit_rules` is read from the row's own properties),
  only for a character that has such a measurement, and a difference is a mismatch of its own:
  the entry's `computed` and `measured` get an `air` value and the report a `vs air` line.
  A thirteenth field is the same against an opponent lying down (`OTG`, `Snap`, `Hold`, `-`), with `gen_build_down_outcomes` for the data's side (`dm_tbl`'s fourth row: nearly every reaction is the hit on a lying fighter, `dm_air`; the rule tables do not apply there),
  the entry's `down` value and the report's `vs downed` line.
  Whether a move reaches a lying body at all is not in the data, so `-` is never a mismatch.
  The move editor shows both measured outcomes in the status line under its Live `[C]`/`[M]` grid (`vs air: HKD`, `vs downed: OTG`),
  beside what the data on show gives when that is another (`editor_data_live_outcome`: the move's row computed once more with that stance's reactions, from the unsaved data), and then turns the line to the warning colour (`editor/app_dock_play.c`, `live_outcome_diff`).

 The former `tools/measure_movelists.py` (deleted after `bd9d7e3`) in `lib/measure.c` and the program `measure_movelists` (
`--moves KEY[,KEY...]`, `--chars`, `--all`, `--batch N`, `--timeout SECONDS`, `--no-gen`, `--out-dir DIR`, `--p1 A,B`, `--p2 A,B,C`, `--dist DIR`, `--cancel-file PATH`).
`--timeout` is the seconds one batch may run (default 600; six characters, the default batch, took up to about 200 s on 2026-12-14).
A batch that ends badly (its time limit, a crash) is a PROBLEM line and exit code 1; in a `--chars` or `--all` run a character it left with only some of its rows gives none, so its file keeps its earlier rows, and a second PROBLEM line names it (`drop_cut_characters`, `lib/measure.c`);
a `--moves` run keeps every row it got.
With `--cancel-file PATH` the run stops once PATH exists (looked for before each batch, and by `measure_run_batch` while the game runs, which then ends the game): nothing is written or regenerated, and it prints `CANCELLED` and exits with code 3 (`MeasureRun.cancelled`).
With `--out-dir DIR` only the run's rows are written, one `DIR/char_XX.txt` per character (`measure_results_path` gives the name, `measure_read_results` reads the folder), replacing a measured character's earlier file there, with no merge into `tools/movelist_measured/` and no regeneration.
`--p1 A,B` does the same for player 1's two partners (`MVC2_MEASURE_P1_PARTNERS`).
`--dist DIR` starts the game of another folder than `ports/build-dist`, and writes its files there; `mvc2_test` gives each part of `measure-cast` a run folder of its own that way.
`--p2 A,B,C` (checked by `measure_parse_team`: three hex ids `00` to `3a`, else exit code 2) reaches the game as `MVC2_MEASURE_P2` through the `MeasureGameOptions` that `measure_run_batch` takes as its context.
After new results it regenerates with `gen_movelists --repo-root ROOT --out-root ROOT` plus the arguments of `measure_regen_args` (`lib/measure.c`): `--chars IDS` (the measured characters, as the Python does) for `--moves`;
`--changed --chars IDS` for `--chars` (IDS: the requested characters that have a jobs file; an id without one is only reported as a PROBLEM), which rebuilds the measured characters and every character whose stamp is not current (see `gen_movelists --changed`),
so a Measure & Update of one character costs one character's build;
no extra argument for `--all`, which rebuilds all 59.
The batches, the parsing and merging of results, the move selection and the summary equal the Python's on the tracked jobs and results.
The game launch (`proc_run` with `SW_SHOWMINNOACTIVE`, the Python's environment plus `MVC2_ARMFAST=1` (the sound CPU's table scans run many turns at once and the driver's call (push, nop, branch) runs as one step, with the same registers, flags and cycle count: `measure_game_env`),
the last line of the game's standard error as the batch note) was run once,
for one move (`--moves 00:norm_5lp --repo-root ROOT`), before `MVC2_ARMFAST`:
the result and the regenerated outputs equal the tracked ones.
With `MVC2_ARMFAST`, one Strider measure (`--chars 05`) took 21.5 s in the game instead of 25.1 s, with rows byte-equal to the earlier measure.
`measure_game_env` also sets `MVC2_SOUND=0` (the sound emulation off, as the frame-capture runs have it): the same measure took 7.7 s, with equal rows (`MVC2_SNDNATIVE=1` alone: 20.1 s).
With the sound off no sound CPU runs, so `MVC2_ARMFAST` matters only for a measure run with the sound back on.
The `measure` suite also runs the built CLI against stand-in game and generator processes.
It checks the environment passed to the game, the arguments used for regeneration in all three selection modes, `--out-dir` (rows under the folder, the tracked results byte-identical, no regeneration), `--p2` and its usage errors,
`--cancel-file` (a stand-in game that creates the file and waits is stopped at once, and a file there before the run starts no batch: exit code 3, the tracked results byte-identical), and an accented repository path on Windows code page 1252.
One whole-roster measure (`--all`, 366 s) with both settings gave rows equal to the tracked ones for all 59 characters (compared after sorting: the merge, not the game, sets the order).
- `measure_movelists`' stamps and `gen_movelists --stale-measured`: the game writes `BUILD<TAB>patch id` (`patch_dll_active_id()`, `training_measure_run_cli`) after its `MVC2MRES 1` line; every reader but `measure_build_id` skips it.
  `measure_run` (`stamp_fresh_rows`, `lib/measure.c`) puts a line `STAMP<TAB>patch id<TAB>data hash<TAB>job hash` before each fresh `RES` row of a batch:
  the id from the `BUILD` line, the first 16 hex digits of the sha256 of the character's `PLxx_DAT.BIN` in the disc folder the game used (`measure_data_hash`), hashed before the launch and again after the run (the rows stay unstamped when it changed),
  and the first 16 of the sha256 of the row's `JOB` line (`measure_job_hash`).
  A batch with no `BUILD` line (an older game) gives rows with no stamp.
  `measure_parse_results` keeps the stamp with its row (`MeasureResult.stamp`), `measure_merge_results` and `measure_merge_moves` carry it, a row measured again replaces the old row whole (its stamp too, even with none), and `measure_render_results` writes the stamp before its row,
  so a file with no stamps renders byte for byte as before.
  `gen_movelists --stale-measured [--chars IDS] [--out-root DIR] [--repo-root DIR] [--disc DIR] [--patch-id ID]` writes no page, stamp or measured file;
  it reads the build's patch id from `ports/build/gen/patch_api/patch_id.txt` under the repository root (it names the file; `--patch-id` overrides), hashes each character's `PLxx_DAT.BIN` now, and prints per character with a measured file its rows and how many have no stamp,
  a changed data hash (the character's data changed, whatever the patch), a changed patch id (the engine changed) or are current (`measure_stale_count`, each row in one class, the data hash tested first), then a total line.
  The measured files tracked today have no stamp.
