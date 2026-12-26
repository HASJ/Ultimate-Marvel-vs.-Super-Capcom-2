# Tests

Paths in this page are relative to `tools/c`.

To test a change, use `mvc2_test need` and `mvc2_test run --needed` ([docs/TESTING.md](../../../docs/TESTING.md)): they start the runners below as the tests `tools-fast` and `tools-full`, and skip what still stands.
This page is for work on the runners and the suites; a runner started by hand only says so and exits 2 (`--list` works).
The few uses that are no test, such as rewriting pins or a survey, set `MVC2_TEST_RUN=1` themselves.

Both test runners (`tools_c_tests` and `move_editor_tests`, one `tests/runner.c`) take `--jobs N` (default: the physical cores, at most 8; a larger N is cut to 8; `--jobs 1` runs everything in the runner's own process),
`--fast` (keeps only the curated `fast_suites` allow-list out of the selection — suites taking about two seconds or less on their own, with no `gen_movelists`, no pages store and no `app_*` editor windows;
CMake registers `tools_c_tests_fast` and `move_editor_tests_fast` under `CONFIGURATIONS Fast` with label `fast`, so plain `ctest` still runs every suite once),
`--exact NAME ...` (run exactly these suites; a name that is not a suite stops the run) and `--timeout S` (seconds a child may run, default 1800).
`--list` runs nothing and prints a line for each suite, its name, its parts and `fast` or `slow`, with tabs between; `mvc2_test` takes the parts of `tools-full` from it.
A suite split in parts (a `TEST_SUITE_PARTS(n)` line in its `test_<suite>.c`, see `tests/test.h`) also answers to `--exact <suite>#<k>` (k from 1 to n), and only `--exact` selects a part;
a parallel run replaces a selected whole split suite by its parts, which each have a separate result line and `suite_times` entry, while a run in one process runs it whole.
The split suites are `pages_changed` (4 parts), `shot_tracks` (3, grouped by character so each character loads in one worker), `preview_roster` (3), `preview_fresh_main` (2) and the editor's `whole_cast` (4) and `app_dialogs` (2).
With more than one job the runner starts up to N hidden copies of itself (`CreateProcess` with `CREATE_NO_WINDOW`, no window, nothing activated), each with `--exact <its share of the suites>` and its own scratch folder, `MVC2_TEST_TMP=<run folder>/job<k>`,
and sets `MVC2_GEN_JOBS` (when not already set by the caller) to `clamp(3 * physical_cores / jobs, 2, 4)` so nested `gen_movelists` runs inside children do not oversubscribe CPU cores;
it collects their output and prints the suite lines in the order of `test_suites.inc` and the usual `total:` line.
The shares come from `tests/runner_shares.c`:
every `pages_*` suite but a part of a split one goes in one share (the pages store is filled once per process by one `gen_movelists --dump-pages` run), the others longest first into the share with the least time so far,
by the times in `<build>/suite_times/<suite>.txt` (one file per suite, written after each run to `<file>.<pid>.tmp` and moved over the old one with `MoveFileEx`, so two runs at once never leave or read half a file; a suite with no time counts 10 s).
When both `pages_changed#2` and `pages_changed#4` are selected, the runner schedules them together using the sum of their times.
Part 4 rechecks and reuses the tree from a successful part 2 in the same scratch folder.
It starts fresh when run alone, after a failure, or when part 3 ran in between.
Part 3 keeps its independent reference build and damaged-index recovery run.
The suite builds six characters as if they were all (`MVC2_GEN_TEST_ALL`, [gen_movelists](cmd/gen_movelists.md)), and a part whose first full run fails ends there.
A child that ends without the line of a suite, or runs past the timeout, counts one failure per suite it did not report, and the runner names them;
a share whose suites all reported still counts one failure, named, when its child was stopped at the timeout (for instance a helper process it left running), ended without its `total:` line, or exited with a code that disagrees with the failures it reported (0, else 1).
The runner reads the last line of a suite and a `total:` line only after the last suite line (a test may echo another run's output), and writes the child's lines again in text mode (no doubled carriage returns);
a child gets `--one-output`, which sends its standard error where its standard output goes, so what a suite prints on either stands before its own line.
`--reads DIR` runs each suite in a process of its own and writes into `DIR/<suite>.txt` which files of the repository it read, each with its hash (see "What a suite reads" below);
the suites named after `--declared` run in shares as always and get the word `declared` there.
The longest child starts first, and no more run at once than `--jobs` says.
The runner sets `SEM_NOGPFAULTERRORBOX` for its children, so that a crash opens no error window that takes the focus.
An option that is not the runner's own (`--stream-owner-helper` of `tools_c_tests editor_data`, `--jobs-helper`, `--save-helper`, `--tg-helper` of the editor suites: the tests start the runner again as their helper process) is not read, selects nothing and keeps the run in one process,
so the helper sees its own `argv`;
every other argument is a filter, as before.
The runner sets `MVC2_TEST_NO_TIMES=1` for the processes it starts, so that a test's own cold run (`input_log`) does not write the times file.
A test that needs the build directory asks `test_build_dir()`, not `test_tmp()`, whose folder differs per run and in a child.
A suite that cannot run without the game's disc data (`ports/build-dist/disc`, which git does not hold, so a new worktree has none) starts with `if (!test_disc()) return;` (`tests/runner.c`):
without the data the suite, or each part of a split one, counts one failure that names the folder and says to copy it from an installed build, and the other suites of the process still run.
`c_data` asks it only in the case that patches an archive, since the rest of that suite reads the sources.
The cases that skip themselves without a disc file print a note, as before (`art`, `frame_data_load`, `pl_dat_build`, `pl_spr_pack`, `sound_names`).
Every top-level run (one started without `MVC2_TEST_TMP` in its environment) makes its own scratch folder `<build>/test_tmp/r_<pid>_<tick>` (hex) and puts it in `MVC2_TEST_TMP`, so its children and the helper processes its tests start inherit it,
and two runs of the same build at once (two `tools_c_tests`, or `move_editor_tests` beside them) never share scratch files.
A run that ends with no failure removes its folder at exit; a failed run keeps it, so the files a failed check left (`switch_*_1.txt` and the like) can be read; and each top-level run removes the `r_*` folders more than a day old (runs that were killed), never following a link.
`<build>/suite_times/` stays outside the run folders.
A run started with `MVC2_TEST_TMP` set uses that folder as it is and removes nothing.
The suite `runner_shares` checks this with two top-level runs at once (its helper `--print-test-tmp-helper` prints `test_tmp()`) and two concurrent `--jobs 2 --exact span util` runs.

## What a suite reads

`mvc2_test` runs a suite of `tools-full` again only when something it read has changed, and takes what it read from the list that `--reads` writes (`tests/runner_reads.c`).

- The list has the files that the suite read or looked for through the readers of the library ([input_log](lib/input_log.md)), and the names in each folder that it listed.
  A file that is not there counts too, as does one below `ports/build-dist`.
  The scratch folder, the folder for temporary files and the build folders `tools/c/build` and `ports/build` are left out.
  So is `VERSION`: the editor shows it, and every commit changes it.
- A suite that looks a name up in the index of the sources (a V or T entry of the log) gets all of `src/` and `include/` in its list, as the index reads them as a whole.
- Each file is hashed after the suite and must have the size and time that it had at its first read.
  Otherwise the list is only a line `no list: ` with the reason, and the suite gets no record.
  The same goes for a read outside the repository, and for a suite that started a program: the runner counts the processes of its job.
- `key_event_suite` hands the log on to the thread that it starts, and `fx_copy_tree` notes what it copies.
- **What the list cannot see** is a file that a suite or the library opens with `fopen`, `CreateFile`, `CopyFile`, `sha256_file`, `FindFirstFile` or `GetFileAttributes` without a note, a read on another thread, and a read while the notes are suspended.
  A suite that does such a thing with a file of the repository must be named in a `declared` line of `tests/registry/tools-full.txt`, with the reason; it is then due after any change of the files that the `reads` lines name.
  When you add such a call for a file of the repository, note it first (`input_log_note_read`, `input_log_note_dir`) or declare the suites that run it.
- Not in any list: what Windows and Tcl look up for themselves (fonts, DLLs, Tcl's search for `tclIndex` and `pkgIndex.tcl` in folders above its program).

## The layout of the tests

- Each suite line of the runner reads `<suite>: N checks, M failures, S.SSS s`, and the last line `total: S suites, N checks, M failures, S.SSS s`; the seconds are wall time on the performance counter.
  The editor's `move_editor_tests` prints the same lines.
- Timing: `lib/span.h` holds `span_begin(name)`, `span_end()`, `span_note(name, ms)`, `span_enabled()` and `span_reload()`.
  When the environment variable `MVC2_TIMING` names a file (read at the first call; `span_reload` reads it again), each `span_end` appends one line `<depth>\t<name>\t<ms, 3 decimals>` to it (depth 0 for the outermost span, up to 32 deep per thread), written at once and in append mode,
  so several processes may share the file.
  Without the variable every call is a no-op costing one branch.
  The suite `span` (`tests/test_span.c`) checks it.
  The spans the paths carry (v0.6.70), one pair per step: `editor.start` (the editor's start-up, from after the repository lookup to the first idle of the main loop, the window ready) with `editor.tk_init` (`tkc_new`) and `editor.build_ui` (`build_ui`, also in `app_new`);
  `load.<hex id>` (`app_load_char` after the unsaved prompt) with `nav_read.c_data`, `nav_read.tables`, `nav_read.normals`, `nav_read.catalog`, `nav_read.pl_dat`,
  `nav_read.editor_moves` and `nav_read.stage` (the reads of `nav_read`) and `load.panels` (with `panels.character`: `char.parse`, `char.build`, `char.values`; `panels.assists`: `assists.parse`, `assists.clear`, `assists.build`, `assists.timers`, `assists.tips`; and `panels.statusbar`),
  `load.move_dropdown`, `load.tree`, `load.movelist` (the override panel), `load.actions` (the Action / State list and the attack dropdown), `load.canvas` and `load.baseline` (the refreshes);
  `gen.changed` (the stamp check of `gen_movelists --changed`, with the sums `gen.changed.files`, `.dirs`, `.tags`, `.values` and `.validate` of its entry checks), `gen.char.<hex id>` (`gen_build_page` of one character in `gen_movelists`) and `gen.outputs` (the writers);
  `measure.gen_before` (the editor's `gen_movelists.exe --changed --chars XX` run before a measure, `editor_data_measure_and_sync`), `measure.batch` (each game run of `measure_run`) and `measure.gen_after` (`measure_movelists`' regeneration of the pages).
  Child processes inherit `MVC2_TIMING`, so a measure's `gen_movelists` and the editor's spans share one file.
- `tests/fixtures/` contains 23 support files (11 C sources and 12 headers) retained solely for `tools_c_tests`; none is linked into `mvc2tools` or a production command.
  Nine of the sources are comparison printers; the other two are `line_pins` and `src_pin` (see "Pins" below).
  The suites using them are `code_timing`, `code_timing_reader`, `flash_call`, `move_catalog1`, `move_catalog2`, `move_preview`, `rearm`, `routine_run`, `routine_run_expr`, `shot_hit`, `state_groups` and `throw_states`.
  CMake discovers the sources with its globs.

## Pins: where a test says a thing is in the source

- A test names a thing of the game's source by function and statement, never by the line number of its file: a line moves with every edit above it, a function stays where it is until it is renamed.
  The expected answers of `code_timing` (`tests/ct_cases.inc`) and `flash_call` (`tests/fc_cases.inc`) hold `line=@N` and `name:@N` in a case on a file of `src/`: N is the offset from the first line of the function (`func="name"` beside `line=`, or the `name` before the colon).
  A line outside its function, a file name (`s_pl27.c:2918`) and every case on text inside the case stay absolute.
  The tests compare a row that holds an `@` with the relative form of the engine's answer (`line_pins_relativize`, `tests/fixtures/line_pins.c`) and a row that does not with the absolute one.
- When a case fails and the answers differ only in their numbers, the test says "only line numbers differ".
  `CT_REPIN=1` (with `MVC2_TEST_RUN=1`, as the runner is then started by hand) rewrites those numbers in the case file (every other byte kept, in the form the row has); build the tests and run again, since the compiled array still holds the old numbers.
  `CT_RELATIVIZE=1` rewrites a row of a file of `src/` that still holds absolute numbers as relative ones, and counts on stderr the numbers it left absolute.
- A hand-written pin in a test (`test_move_preview.c`, `test_routine_run.c`, `test_rearm.c`) calls `src_pin_line(root, file, function, fragment)` (`tests/fixtures/src_pin.c`): the file line of the first line of the function that holds the fragment, a piece of the statement (`->timer0 = `), not of a comment.
  It stops the run with a message naming file, function and fragment when one is missing.
- The roster baseline `tests/preview_roster_baseline.inc` has the move's label, its total ticks and its span count after the two hashes; they are not compared, they are what a failure prints (`00 Stand LP (norm_5lp): total 13 -> 14, spans 5 -> 4`).
  The suite also has a table of reviewed throws (`throw_cases`) with what their previews must say, and checks that a throw without its reach, or with a held hit that may kill, is refused.
  The capture program that writes the rows is `PREVIEW_ROSTER_CAPTURE` in `tests/test_preview_roster.c`; the compile line is in the file's header.
- A number of the game that the move runner or a test assumes is read from the source, not copied: `lib/engine_values.h` holds the full vital (`ENGINE_VITAL_MAX`, 200) and the rows of `src/chrdef.c` that the runner copies (the first four rows of `vital_rate_tbl`, row 0 of `dm_hit_rate_tbl`, `def_rate_tbl[0]`), and the move runner (`lib/routine_run_*.c`) and the preview tests use its macros instead of a literal 200 or a copy of those rows.
  The suite `engine_values` (`tests/test_engine_values.c`, in the fast tier) reads `VITAL_MAX` of `include/pl_work.h` and those tables of `src/chrdef.c`, with `VITAL_PART( n )` evaluated as `n * VITAL_MAX / 144`, and fails naming the value that differs; a change of `VITAL_MAX` is one edit in the header of the table.

## The suites that only test

- `doc_refs` (`tests/test_doc_refs.c`): the code references of `docs/HOW_THE_GAME_WORKS.md` and `docs/MOVES_CHANGED_BY_EARLIER_ACTIONS.md`, read on the real docs and sources (no fixture; in the fast tier, about 0.15 s).
  The docs cite the game's code by name and file, never by `file:line` (a line moves with every edit above it; a name stays until it is renamed), in the form of `docs/balance`: `` (`guard_ck`, `src/pl_dmg.c`) ``.
  A path span is a code span that is a path with a folder and ends in `.c`, `.h`, `.inc`, `.tsv` or `.src` (a name with `XX` or `YY` in it is a pattern, not a file).
  The names of a path span are the code spans that are one identifier (a trailing `()` is allowed) directly before it: the nearest joined to it by `, `, ` in ` or ` (` (a line end counts as a space), each earlier one to the next by `, `.
  A path span with no name before it is a file mention.
  The suite fails on a file that does not exist; on a name that is not in that file (a function of it by `csrc_parse_functions`, or else a whole word of the file with its comments left out: a macro, a type, a table, a field, an enum constant, a function of a port-style file);
  on any `path.ext:digits`, a code span of line numbers alone (`:12-14`), a `#L<digits>` anchor and a link into the upstream repository (`github.com/gibletto`).
  A failure prints the doc, the line, the file, the name and the reason, and a name that is a function of another file is a failure too: the reference is repointed, never skipped.
  The report has two sections: the results (path spans per doc and kind, names checked as functions or other words, each failure; the same on every run of one tree), then the run metadata.
  Not read: the generated pages (`docs/movelists`, which keep their lines because a tool writes them), `docs/balance` (named already), the dated cause notes and snapshots, `docs/superpowers` (finished plans) and the roadmap (a record).
- `sel_pose` (`tests/test_sel_pose.c`): the six tests of the former `tools/test_sel_pose.py` (deleted after `bd9d7e3`), which check `src/sel_pose.c` (the select preview's taunt and win poses) against `data/char_XX.c`, with the Python's messages.
  What they read equals the Python on the 59 rows.
  The suite also writes `<build>/test_tmp/sel_pose/char_XX.txt`, one line per character.
- `form_palettes` (`tests/test_form_palettes.c`): the ModeMovesTests of `tools/move_editor/test_form_palettes.py` for the four mode characters (01, 14, 22, 37):
  the catalog's forms block, the forms of the mode-only moves, and that a frame of each mode-only move draws in other colours in the mode (`ports/build-dist/disc/PLXX_DAT.BIN`).
  The C editor's form-selection tests are in `editor/tests/test_app_forms.c` (see also `editor/tests/ported_cases.md`); EngineFormulaTests are in `test_pl_dat.c`.
- `pages_rearm` (`tests/test_pages_rearm.c`):
  OtherHitsTests, RunHitsTests, RunMotionTests and RunPushTests of `tools/move_editor/test_rearm.py`, and the `reader_none`/`reader_error` cases of RearmRowTests and RunAdvantageRowTests as one case per class on one move each,
  on fresh builds of Ryu's page with the rearm readers' test overrides (`rearm_set_*_override`; NULL, the default, runs the real reader, and no program sets one).
  The MEASURED rows of the two classes pin real page rows and are not ported: `pages_generated` compares every generated file with the tracked one.
- `pages_forms` (`tests/test_pages_forms.c`): SubsetWriteTests of `tools/move_editor/test_form_pages.py` on made-up pages, and DhalsimVariantsTests.test_untagged_measurement_does_not_overlay_a_variant on a copy of Dhalsim's shared page.
  SakuraPageTests are in `test_gen_build.c`; EditorMoveFormTests are in `test_editor_data.c`.
  The other three DhalsimVariantsTests pin real rows and are not ported.
- `pages_movelists` (`tests/test_pages_movelists.c`): the cases of `tools/test_movelists.py` on made-up input: the refill and loops cases on made-up animations, and MergeMeasuredTests on made-up measurements merged into a copy of Ryu's shared page.
  The cases that pin rows of real pages or check the structure of the written files are not ported: `pages_generated` stands in for them.
- `pages_movelists3` (`tests/test_pages_movelists3.c`):
  GeneratorTests.test_check_detects_damage (Ryu's shared page written to an out-root under `test_tmp()`; `gen_movelists --chars 00 --check` passes on it and fails once the .ml is damaged), the round trip of the override files, and the invuln label on made-up spans.
- `pages_movelists4` (`tests/test_pages_movelists4.c`): AutoMergeTests (4 cases) of `tools/test_movelists.py` with their literals.
  It runs `gen_movelists` (built next to the runner) four times, each on a fresh out-root under `test_tmp()` holding `tools/movelist_measured/char_00.txt` (`--chars 00`, merged or `--no-measured`), and reads the `.ml` it wrote (about 10 s).
- `pages_movelists5` (`tests/test_pages_movelists5.c`): the cases of `tools/test_movelists.py` that `mock.patch` a reader on made-up input:
  SpawnFlagValueTests and SpawnFlagMaskHintTests (`gen_build_set_spawn_flag_override`) and CatalogHitRowsTests' unread command check (`move_catalog_set_ck_level_map_override`), plus OverrideCompatibilityTests' unknown-keys case.
  NULL, the default, runs the real reader; a test sets one and restores NULL, and no program sets one.
  No page is built (about 11 s).
- `pages_routine_run` (`tests/test_pages_routine_run.c`): GeneratorTests.test_no_environment_variable_switches_the_run_off (on Hulk's sp_charge:LK row of the shared page) and StopGainRuleTests on made-up routines, from `tools/move_editor/test_routine_run.py`.
- `pages_generated` (`tests/test_pages_generated.c`, `tests/pages_shared.h`): the pages the pages suites share, and every generated file against the tracked one.
  - The store holds every character's page, filled once per process by the first suite that asks for any page (`pages_shared_page`, `pages_shared_copy`):
    one run of the built `gen_movelists.exe` (next to the runner) with `--dump-pages <test_tmp>/store_<pid>_<tick> --no-measured --repo-root <repo>` (a folder of this process's own,
    so two runs given the same `MVC2_TEST_TMP` never empty each other's store) and its default `--jobs` (`MVC2_GEN_JOBS` when set by a parallel test run, else 4),
    hidden (`proc_run`, `CREATE_NO_WINDOW`, `SW_SHOWMINNOACTIVE`, killed with its tree at 10 minutes; `tools_c_tests` depends on the `gen_movelists` target in `CMakeLists.txt`, so a build of the tests also builds it).
    The store loads each `char_XX.json` with the page reader and removes the folder.
    The folder is emptied before the run, so that no page of an earlier run can stand in, but the `char_XX.ms` times that balance the jobs are kept in `<build>/suite_times/gen_ms/`:
    copied into the folder before the run (only files that hold 1 to 10 digits, because `gen_movelists` dies on a number that does not fit) and back after an exit 0 or 1, each written to `<file>.<pid>.tmp` and moved over the old one, so runs at once never read half a file.
    That folder is written even under `--no-times`, because it is `gen_movelists`' load-balance cache and not the runner's suite times, and the children of a parallel run always run with no-times.
    The pages are the ones `gen_movelists --no-measured` builds, kept for the other pages suites; nothing is built in the runner's own process (`pages_shared_options`, which the rearm case and `pages_shared_check_fresh_row` use for their own in-process builds, still loads Ryu's data).
    A failure shows loudly, and the store never falls back to building in process: a run that cannot start, runs past the timeout or ends with any code but 0 and 1 leaves every character with no page (a run that died may have left a page cut off, which the page reader would die on);
    a run that ends with 1, the code of "jobs failed" that `gen_movelists` returns after it has written the pages of the jobs that worked, has those pages loaded, and only a character with no page file, or whose page carries a "generation failed: ..." note, has none.
    The gen_movelists output (standard output, a `--- standard error:` line, standard error) goes to stderr, `pages_shared: character XX has no page` follows for each such character a suite asks for, and that suite fails a check.
    Run the pages suites in one process: started alone, each asks for the run itself (all 59 characters, in parallel, even for a suite that needs one page).
  - The suite merges the tracked measured results into a copy of the 59 pages and renders every file a full run writes: the .ml, the docs .txt, the jobs, INDEX.md and `docs/movelists/mismatches`.
  - It compares each with the tracked file byte for byte, naming the file and the first differing line.
    A tracked character file that the generator does not write is a failure too.
  - It then runs the whole-page checks on the pages as built: no doubled button pair, every combo_/throw_ job skipped, no 720 on Zangief's page, refill on 0d and 2c, spawn overrides that cite a source, and the measured chain rows.
- Cases of the Python tests with no C case (the user's ruling of 2026-11-26 on the tests):
  - the cases that only show which reader a value comes from: the four "rows are as before" cases of `tools/test_movelists.py`, the case of `test_routine_run.py` on the rows without the run, and eight cases of the catalog-forms and flash tests;
  - the cases that pin rows of a real character's page, for which `pages_generated` stands in:
    those of `tools/test_movelists.py` and `test_routine_run.py`, the MEASURED tables of `test_rearm.py`, three DhalsimVariantsTests, ShotRowTests (10), FlashRowTests (2), DhalsimFlameTests (1) and MechaLariatTests (3);
  - the checks of the structure of the written files and of `--check` on the repository, for which the byte comparison of `pages_generated` stands in.

## Timing a full test run

After a change to suite costs or the worker count, run each executable once with the intended `--jobs` count to refresh its scheduling estimates.
A focused or single-process rerun can overwrite those estimates with times measured under a different load.
Use `--no-times` for focused checks and for repeated measurements with the same split.

```bash
tools/c/build/tools_c_tests.exe --jobs 4
tools/c/build/move_editor_tests.exe --jobs 4
tools/c/build/move_editor_tests.exe --jobs 1 --no-times --exact shell
```

For a comparison, save a copy of `tools/c/build/suite_times/` after the refresh.
Restore that copy in the benchmark build before each pair, including `gen_ms/`.
The generator updates its character timings independently of `--no-times`.
Run the two executables in sequence with `--jobs 4 --no-times` and add their elapsed times.
Suite durations overlap within each executable.

## Historical comparison tools and retained tests

The Stage 8 switch retired the 17 standalone comparison commands and the production dump library.
Earlier porting sweeps and replay comparisons remain historical evidence.
The 19 files in `tests/fixtures/` preserve the printers required by the nine C suites listed above; the other comparison sources are removed.
The editor test inventory in `editor/tests/ported_cases.md` records the coverage of former window tests and the reasons for any omissions.
