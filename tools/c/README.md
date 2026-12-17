# tools/c

The C11 tools and move editor replace the former Python implementation (roadmap v0.6.50).
The main tools and editor build for 32-bit Windows with MSYS2 MINGW32, like the PC port.
The standalone `host/` project builds the portable generation tools for the build machine.
References to Python modules and test cases below describe historical porting provenance, not installed scripts or current commands.
This file is written one sentence a line, so a change to one sentence is a change to one line.
A sentence of more than about 300 characters breaks after a `;` or a `,` (after a `:` too, and last of all after a `,` inside parentheses), and a line never breaks inside a code span.

## Build and test

```bash
export PATH=/c/msys64/mingw32/bin:$PATH
cmake -G Ninja -S tools/c -B tools/c/build -DCMAKE_C_COMPILER=C:/msys64/mingw32/bin/gcc.exe
cmake --build tools/c/build
tools/c/build/tools_c_tests.exe            # every suite, in parallel hidden child processes
tools/c/build/tools_c_tests.exe --fast     # fast tier (seconds; no pages store, no editor windows)
tools/c/build/tools_c_tests.exe util       # suites whose name contains "util"
tools/c/build/tools_c_tests.exe --jobs 1   # every suite in this one process, as before
tools/c/build/tools_c_tests.exe --exact sha256 util   # exactly these suites
ctest --test-dir tools/c/build -C Fast -L fast --output-on-failure   # fast tier of both executables
```

Both test runners (`tools_c_tests` and `move_editor_tests`, one `tests/runner.c`) take `--jobs N` (default: the physical cores, at most 8; a larger N is cut to 8; `--jobs 1` runs everything in the runner's own process),
`--fast` (keeps only the curated `fast_suites` allow-list out of the selection — suites taking about two seconds or less on their own, with no `gen_movelists`, no pages store and no `app_*` editor windows;
CMake registers `tools_c_tests_fast` and `move_editor_tests_fast` under `CONFIGURATIONS Fast` with label `fast`, so plain `ctest` still runs every suite once),
`--exact NAME ...` (run exactly these suites; a name that is not a suite stops the run) and `--timeout S` (seconds a child may run, default 1800).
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
A child that ends without the line of a suite, or runs past the timeout, counts one failure per suite it did not report, and the runner names them;
a share whose suites all reported still counts one failure, named, when its child was stopped at the timeout (for instance a helper process it left running), ended without its `total:` line, or exited with a code that disagrees with the failures it reported (0, else 1).
The runner reads the last line of a suite and a `total:` line only after the last suite line (a test may echo another run's output), and writes the child's lines again in text mode (no doubled carriage returns);
the stderr of each child follows the suite lines under a `share k (suites) stderr:` heading.
The runner sets `SEM_NOGPFAULTERRORBOX` for its children, so that a crash opens no error window that takes the focus.
An option that is not the runner's own (`--stream-owner-helper` of `tools_c_tests editor_data`, `--jobs-helper`, `--save-helper`, `--tg-helper` of the editor suites: the tests start the runner again as their helper process) is not read, selects nothing and keeps the run in one process,
so the helper sees its own `argv`;
every other argument is a filter, as before.
The runner sets `MVC2_TEST_NO_TIMES=1` for the processes it starts, so that a test's own cold run (`input_log`) does not write the times file.
A test that needs the build directory asks `test_build_dir()`, not `test_tmp()`, whose folder differs per run and in a child.
Every top-level run (one started without `MVC2_TEST_TMP` in its environment) makes its own scratch folder `<build>/test_tmp/r_<pid>_<tick>` (hex) and puts it in `MVC2_TEST_TMP`, so its children and the helper processes its tests start inherit it,
and two runs of the same build at once (two `tools_c_tests`, or `move_editor_tests` beside them) never share scratch files.
A run that ends with no failure removes its folder at exit; a failed run keeps it, so the files a failed check left (`switch_*_1.txt` and the like) can be read; and each top-level run removes the `r_*` folders more than a day old (runs that were killed), never following a link.
`<build>/suite_times/` stays outside the run folders.
A run started with `MVC2_TEST_TMP` set uses that folder as it is and removes nothing.
The suite `runner_shares` checks this with two top-level runs at once (its helper `--print-test-tmp-helper` prints `test_tmp()`) and two concurrent `--jobs 2 --exact span util` runs.

The build must stay free of warnings (`-Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes -Wmissing-prototypes`).
Build directories named `tools/c/build*` are git-ignored.

In addition to PCRE2 (`mingw-w64-i686-pcre2`), the configure needs two MSYS2 packages beside the compiler, linked statically into `gen_unifont` and `make_filter_sheet`: `mingw-w64-i686-zlib` and `mingw-w64-i686-libunistring`.
Without one of them it stops and names the `pacman` line.
The move editor (built by default, see "The move editor") also needs `mingw-w64-i686-tcl`, `mingw-w64-i686-tk` and CMake 3.26; `-DMVC2_EDITOR=OFF` leaves it out.

### Timing a full test run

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

## Layout

- `lib/*.c` form the static library `mvc2tools`.
  A module `foo` declares its functions in `lib/foo.h`, prefixed `foo_`.
- `cmd/*.c` are programs, one per file, named after the file stem and linked with `mvc2tools`.
- `sound/` forms the static library `mvc2sound`: `sound_render.c`, `port_host.c` (what the port's sound code asks of a game, answered for the tools) and the port's own sound sources from `ports/port/snd`.
  It is built with the editor only, which links it.
- `tests/test_<name>.c` each define `void suite_<name>(void)`.
  `tests/runner.c` runs them as `tools_c_tests`.
  CMake lists the suites in `test_suites.inc` in the build directory.
  The tests get the repo root as `MVC2_REPO_ROOT` and write their scratch files under `<build>/test_tmp` (`MVC2_TEST_TMP`, through `test_tmp()`): a top-level run uses its own `<build>/test_tmp/r_<pid>_<tick>`, removed after a pass;
  the environment variable of that name, which a parallel child gets as `<run folder>/job<k>`, takes precedence over the compiled-in value.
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
- `tests/fixtures/` contains 19 comparison support files (9 C sources and 10 headers) retained solely for `tools_c_tests`; none is linked into `mvc2tools` or a production command.
  The nine suites using them are `code_timing`, `code_timing_reader`, `flash_call`, `move_catalog1`, `move_catalog2`, `routine_run_expr`, `shot_hit`, `state_groups` and `throw_states`.
  CMake discovers the sources with its globs.

## The move editor

The default launcher, `move_editor.bat` at the repository root, starts `tools/c/build/move_editor.exe` with `--repo` set to that checkout.
The editor lives in `editor/`; the separate C launcher and former Python editor have been removed.
`editor/*.c`, except the programs' `main.c` and `bench_main.c`, form the static library `mvc2editor`, which links `mvc2tools`, `mvc2sound`, `winmm` and Tcl/Tk 8.6.
Its tests, `editor/tests/test_<name>.c`, run as `move_editor_tests`, with the runner of `tools_c_tests` and their own `<build>/editor_tests/test_suites.inc`:

```bash
tools/c/build/move_editor_tests.exe          # every editor suite (in parallel; --jobs 1 for one process)
tools/c/build/move_editor_tests.exe tkc      # the Tk bridge
tools/c/build/move_editor.exe --repo .       # the editor
tools/c/build/move_editor_bench.exe --repo . 05 0e 05   # the load bench (below)
```

- `editor/tkc.c`, the Tk bridge, is the only file that includes `tcl.h` and `tk.h`.
  The other editor modules issue Tk commands through it, each argument one word that is never parsed again (`Tcl_EvalObjv`).
  No Tcl call is made from a second thread.
- The bridge's callbacks (`tkc_command`, `tkc_bind`, `tkc_var_trace`, `tkc_after`) each run under a recovery point of their own: a `util_die` inside one goes to the handler of `tkc_set_error_handler` (by default a `tk_messageBox`) and the editor keeps running;
  Tcl background errors go to the same handler.
  A command deleted while a callback runs is only marked and goes at idle.
  The suite `tkc_events` covers them.
- `theme` (`editor/theme.c`): `tools/move_editor/theme.py`, the 43 colour roles of the light and dark palettes and the Theme that applies them:
  the clam ttk styles and the option database (call for call, as the Python), Windows' app mode read again on refresh when the mode is follow, the dark title bar (`DwmSetWindowAttribute` 20), listeners after every apply, and recolor of the Text and Menu widgets made before a change.
  Where it differs from the Python is listed in `theme.h`.
  The suite `theme` holds the plan's cases on fake Windows settings.
  A dump of the styles, the option database and the recolored widgets on a withdrawn root in both modes equals theme.py's, apart from the defaults clam has in Tk 9.0, the Python's Tk.
- `move_editor.exe` (`editor/main.c`) is the editor's program, built for the Windows GUI subsystem: `move_editor [--repo DIR] [--char ID]`.
  `--repo` names the repository; without it, the program looks three folders above itself, then in the working folder and its `mvc2-naomi-dc`.
  `--char` is the character shown first, read as Python's `int(s, 0)` (`0x1e`); without it the character remembered in the state file is shown (an int from 0 to 0x3a, else 00).
  The start-up reads the state file first, picks the character (`app_initial_char`), takes the repository lock and recovers, then builds the window on that character alone (`app_new_impl` with the lock; `app_new_with_char`, with no lock or recovery, is its form for the tests):
  one `load.XX` span, no `load.00` first.
  `app_start_finish` then sets the DPI sizes and restores the rest of the state; `app_restore_state` restores the window, theme, tree search, folded groups, tabs and sashes but no longer loads a character.
  A character that cannot be read is replaced by the remembered one (when `--char` was the one that failed) and then by 00, so a start-up loads one character, or more after a failure, and the status line keeps the first failure's message.
  After the restore the status line is the one the load left, as before (a saved theme does not replace "Loaded 05..."), except for a remembered 00 with no `--char`, where the theme change names itself.
  A bad argument, or an error before the window opens, prints to stderr (the handle the parent gave, else the parent's console); a bad argument exits with 2, a start-up error with 1.
- `move_editor_bench.exe` (`editor/bench_main.c`, a console program built like `move_editor_tests`: 32-bit, no large-address flag) is the speed work's bench:
  `move_editor_bench [--repo DIR] ID [ID ...]` opens the editor withdrawn through `app_new` (which loads character 00 first), calls `app_load_char(app, ID, false)` for each hex ID in order, closes it and exits 0 (1 when a load fails).
  `move_editor_bench [--repo DIR] --startup ID` runs the editor's own start-up path (`app_run_gui_startup`: Tk, the state file read, the character chosen, then the repository lock and recovery and that character's load in `app_new_impl`) with the window forced hidden and ends at the first idle,
  so `editor.start` is the start-up path's time without the sweep of old mirrors (only `editor/main.c` starts that background thread; in the real editor it runs during the first load and shares the disk with it, which the bench does not measure).
  With `MVC2_TIMING` set the spans above land in that file; every load's wall time goes to stdout and the process's peak memory (`PeakPagefileUsage`, `PeakWorkingSetSize`, MB) to stderr.
  The bench, the editor started hidden, and tests that use the withdrawn bridge suppress Tk window activation and focus.
  `tkc_new(true, ...)` creates a withdrawn root, and Tk makes the first wrapper window it creates the thread's active window and gives it the focus even then (and `wm deiconify` ends in `SetForegroundWindow`), which Windows turns into the foreground window whenever the process may take it.
  A CBT hook that refuses the activation is too late (Windows has already deactivated the user's window and leaves no foreground window), so `tkc_new` patches the import table of `tk86.dll` once per process:
  `SetActiveWindow`, `SetFocus` and `SetForegroundWindow` do nothing, `ShowWindow` and `SetWindowPos` get their non-activating forms, for a thread that holds a withdrawn Tkc (`quiet_install` in `editor/tkc.c`; a warning on stderr when the table is not as expected).
  The real editor (`tkc_new(false, ...)`) calls the real functions as before.
  The suite `tkc` checks, for a withdrawn root and for one shown with `wm deiconify` (1x1, off screen), that the Tk thread has no active window and no focus window.
  Native dialogs can still activate without a dialog hook.
- It reads and writes the existing `tools/move_editor/editor_state.json` (window, theme, character, workspace, tree search, inspector tab, folded groups and sashes).
  The existing `tools/move_editor/move_overrides/char_XX.json` files are retained and used by the C editor and generator; the directory is no longer a Python package.
- Started hidden (`SW_HIDE`, as `Start-Process -WindowStyle Hidden` does), the window stays withdrawn and the remembered state is read but never written.
  Started minimised, it opens iconified, and a remembered maximised window is maximised when it is first shown.
- The shell (`editor/app_shell.c`) is the window: the menus, toolbar, status bar, the Output pane and the six workspaces (Move, Character, Assists & Timers, Movelist, Tables, Sprites; Ctrl+1 to Ctrl+6 and View > Workspace select them).
  Every other section of `app.py` is one `editor/app_<section>.c` (`char_panel.c` for the Character workspace) with its prototypes in `app_<section>.h` (`char_panel.h`), which `editor/app.h` includes after `struct App`, and its fields in `app_<section>_fields.inc` (`char_panel_fields.inc`),
  included inside `struct App`;
  each file's head comment says where it differs from the Python.
  Every `app_<name>.c` has an `app_<name>.h` of its prototypes and a fields file exists only where the section keeps state in `struct App`;
  the exceptions are `app_shell`, `app_baseline`, `app_move_preview` and `app_mutation` (no fields file), `app_pds` (its fields file `app_pds_fields.inc` comes through `app_vars_fields.inc`) and `char_panel` (no `app_` prefix);
  the dock is four files, `app_dock.c`, `app_dock_strip.c`, `app_dock_frame.c` and `app_dock_play.c`, which share `app_dock.h` and the private `app_dock_priv.h`; `app_areas.h`, `app_fields.h` and `app_test_journal.h` are stand-alone headers outside that umbrella.
  The section headers are not stand-alone (they need `App` and the types above it): they are included by `app.h` only, and say so with an `#error`.
  Save is `app_save.c`, Measure & Update Movelist and Rebuild EXE are `app_jobs.c`, Test in Game is `app_test_game.c`, Backups / Restore and Git Commit are `app_dialogs.c`, the Output pane is `app_output.c`.
  No command answers "Not built yet".
- The Tables workspace (`editor/app_gauge.c`, its page `ws_gauge`; `editor_state.json` stores it as "Gauge tables", its old title, so an older state file still opens on it) holds the on-whiff meter of the normals and, under it, the attack rows table:
  one row per attack row (hit data) of the loaded character, with its number, the name the Attack choice shows, the hit form's fields in the form's order and labels, and "Used by", the row's first user with "(+N)" when there are more.
  The choices (Guard, Strength, Element, Reaction Type, Bounce Property) are shown as the form shows them and are read-only there.
  A click on a heading sorts the rows by that column (numbers as numbers), a second click reverses.
  Double-click, Enter or F2 edits a number in its cell: the edit goes through the hit form's field (its range check and refusal text, then `app_on_hit_data_changed`: the undo step and the dirty state), and the form then shows the row it showed before.
  A row that differs from the saved file (`app_saved_hit_data`,
  the undo section's baseline) has the tag `changed` (the theme's info colour) and each changed cell starts with a bullet. "Go to Move" and Ctrl+Enter (Edit > Go to Move of Attack Row) show the selected row's first user in the Move workspace with its hit row selected in the tree.
  The users of a row come from one function, `app_attack_row_users`:
  every entry of the move tree with a hit row of it, in tree order (an entry that is a catalog move once per version with a hit of the row, "Hadouken (LP)", each going to the same tree row), then the catalog moves and versions with a hit of it that the tree does not list (", not in the move tree");
  the Used by column, Go to Move and the jump of the hit form's Attack choice with Sync on (`app_select_atck_no`, `app_nav.c`) take its first element.
  Beside Go to Move, a "Used by (N)" menu button lists every user of the selected row; choosing one shows it as Go to Move does, a user the tree does not list is greyed, and a row no move uses reads "Used by (0)" with the one greyed entry "no catalog match".
  The hit form of the Move workspace has the same button for the row it shows, at the end of its Attack Identity row (after Name / Note; `app_inspector.c`).
  Each menu is filled when it is posted.
  The table is filled again after a load, a reload, a Save, an undo or redo, Discard Action, a hit form edit and a new attack row, never while a cell is being edited.
  The table is `editor/movelist_table.c`, the movelist's widget, whose columns are a parameter (`MlOptions`: the columns, the tree column, sorting, a horizontal scrollbar, several selected rows).
- The attack rows table takes several selected rows (`MlOptions.multiselect`: Ctrl+click adds or takes away a row, Shift+click a run of rows, Ctrl+A or Edit > Select All Attack Rows every row);
  the row clicked last is the selected row that Go to Move, Used by and the cell editor use, and a cell edit or a refresh keeps the selection.
  Three commands act on the selected rows (`editor/app_tables_batch.c`), each a button of the workspace's bar, an entry of the table's right-click menu and of the Edit menu:
  Scale Column... opens a window with the column (the number columns; the column of the cell last clicked is preselected, and the window says so when that column has no numbers),
  "Scale by" a percent (-100 to +1000, an optional sign and decimals; rounded to the nearest whole number, halves away from zero; a row at 0 stays 0 and the window counts those) or "Set to" a whole number, and a preview of every selected row's old and new value:
  a row that would not change is greyed, one that would leave the hit form's range is in the error colour, and Apply is disabled while the input is not a number, nothing would change or any row is out of range (the window names those rows and the range).
  Copy Row Values (Ctrl+C in the table) remembers one row's numbers, choices and bounce rule, never its name or note, with the character it came from;
  Paste Row Values... (Ctrl+V) opens the same kind of window with a check box per field (the numbers ticked, the choices Guard, Strength, Element, Reaction Type and Bounce Property not; Bounce Property pastes the whole bounce rule) and lists per row what would change;
  after a character switch it is refused with the reason.
  Apply writes through `app_attack_rows_write` (`app_gauge.c`):
  every value is checked against the form's range first and one out of range refuses the whole batch, the rest is one undo step named for it ("scale Damage on Hit by -10% on 12 rows", "set Hitstop to 12 on 3 rows", "paste row 0x12 onto 3 rows"), and the rows then carry the changed tag,
  the Changes list has one line per changed field as after a cell edit, and the status line says what was done.
  From another workspace, with no row selected, with several rows for Copy, or with nothing copied, the commands say why and offer the way (`app_cmd_attack_*`, `app_cannot.c`).
  The table's keys are a scope of their own (`KEYMAP_TABLE`), shown in the F1 sheet.
  The suite `app_tables_batch` covers it.
- The Sprites workspace (`editor/app_sprites.c`, its page `ws_sprites`, stored in `editor_state.json` as "Sprites"; Ctrl+6) picks a frame's sprite from pictures.
  Its grid shows every sprite of the loaded character's `PLxx_DAT.BIN` as a thumbnail with its number, in rows as wide as the grid:
  the new sprites, numbered from the `base_sprites` line of the character's recipe `data/sprites/char_XX.txt` (`docs/SPRITE_TOOLS.md`), come first under the heading "New", then the rest under "Original" in number order (no headings for a character without new sprites).
  Only the rows on show, with two rows of margin, are drawn;
  a thumbnail is made when its row is first drawn and kept in a cache of at most 300 (`APP_SPRITES_THUMB_MAX`), the least recently drawn going first, and every 200 thumbnails made (`APP_SPRITES_CELL_FLUSH`) the archive's decoded-cell cache is freed,
  so a walk through a character does not keep all its decoded cells (the Move canvas decodes its cells again on demand).
  The thumbnails follow the Move workspace's palette and form.
  A sprite the archive cannot draw shows its number and "no picture". "Go to number" scrolls to a sprite and picks it.
  A click picks a sprite and shows it in the preview beside the grid, with the boxes of the frame on show in the Move workspace in the canvas's colours and layer switches, at the largest zoom from 1 to 8 at which all of it fits; a click writes nothing.
  A double click, Enter or "Use for Frame" sets the picked sprite on that frame through the frame form's Sprite field (its range check, an undo step named "set sprite N", the dirty state and the Changes list) and shows the Move workspace on the frame;
  with a range of frames selected on the strip only the frame on show changes.
  Escape or "Back" goes back with nothing changed; the arrow keys move the pick.
  The button "..." beside the frame form's Sprite field (`editor/app_dock.c`) opens the workspace scrolled to the frame's sprite, picked; opened from its tab or key it browses, and Use for Frame with no frame on show says why and offers "Find a move" (`app_cannot`).
  A character switch empties the grid and its cache (`app_sprites_reset`, from `app_load_char`).
  A character with no sprite archive, and the shot view of the Move workspace, show a sentence in place of the grid.
  The suite `app_sprites` covers it.
- The Output pane (`editor/app_output.c`) sits between the workspaces and the status bar, folded at start; its heading opens and folds it, and whether it is open is remembered with the folded groups (the name `Output pane open`, so an older state file leaves it folded).
  Its notebook has two tabs, Output and Changes (next bullet).
  Output is a read-only text of lines `HH:MM:SS  text` in local time, at most 3000 (the oldest go first).
  It holds every status line (`app_set_status`; the running clocks of Rebuild EXE, Measure & Update Movelist and Test in Game's temporary build go through `app_set_status_quiet` and stay out),
  every line of those jobs as it comes (the rebuild streams cmake's output through `backup_git_rebuild_pc_port_lines`), one result line per finished job, and the errors.
  An error (`app_report_error`, `app_report_error_tk` for a helper that has only the Tkc) is marked in the theme's warning colour, becomes the status line, opens the pane and still goes to stderr; an edit, redraw or readout that cannot run reports so instead of only printing to stderr.
  A failed build's message box shows the first line and the last 15 lines of cmake's output and points to the pane.
  Every line also goes to `backups/move_editor/logs/YYYY-MM-DD.log` under the repository (git-ignored), flushed per line, once the start-up names that folder (`app_output_set_log_dir`), which it does only when it remembers state: a hidden start and the tests write no file.
  A failed write is reported once in the pane and ends the logging.
  The suite `app_output` covers the pane and the file.
- Changes (`editor/app_changes.c`) lists the unsaved changes field by field against the saved files: the undo section's baseline, read through `app_saved_data`.
  Each line names a place (the move that plays the state, and the frame step) and a field with its saved and current value ("5HK, frame 3: Duration (ctr) 4 to 5", "attack row 0x12 (5HK): Damage on Hit 30 to 26").
  It covers frames, hit boxes (one line per box, "(used by N frames)" when shared), box sets, attack rows (the hit form's labels), bounce, cancel and From rules, reverse beat, chains, the gauge tables, the edited special whiffs, the staged source edits, the movelist overrides,
  and a catch-all line for an area nothing else names ("changed (the order of its rows, or what the list cannot name)").
  The list is empty exactly when nothing is unsaved.
  It shows in five places: the Output pane's Changes tab ("Changes (N)"; a double-click or Enter on a line goes to the move, frame and box or the attack row, and the status reads "Change: <line>"); the Move tree, where a move with a change is bold in the theme's info colour;
  a dot before the window title; ghost boxes, the saved frame's boxes drawn dashed under the current ones while the canvas switch "Saved" is on; and the prompts before a character switch, Close and Restore, which list the first 12 lines and "and N more".
  The views refresh 150 ms after the last edit of a burst, so a drag does not recompute the list per motion.
  Save writes "Saving N changes:" and the lines to the Output pane.
  After a successful Save the lines are added to `backups/move_editor/changes/char_xx.txt` (git-ignored, one tab-separated record per line), merging repeated edits of one field into the first saved value and the last new value.
  Git Commit proposes a subject from them (at most 72 characters, then "; and N more") and a body with every line, and empties the file after the commit.
  The folder is named only when the editor remembers state, so a hidden start and the tests write no file (`app_changes_set_dir` is their seam).
  The suite `app_changes` covers it.
  While "Write changes to the balance document" is on (the Build menu and the Movelist workspace beside "Update movelist (.ml) on Save"; on by default, remembered in the state file), Save also writes the changes it saved into the character's own file in its company's folder,
  `docs/balance/capcom/` or `docs/balance/marvel/`, under the game root (`editor/app_balance_doc.c`, `lib/balance_doc.c`), after its data files:
  one done item per line of the list, ending "(move editor)", in the list's words without the part of the place the move already says ("  - [x] Damage on Hit 30 to 26 (move editor)" under "- 5HK"; the frame step stays, the attack row only when the move has more than one).
  The file is the one whose `# Name` or `## Name` heading names the character (the editor's name, case ignored, or its first or last word when no other character has that word: "Bison", "Strider"), else a new one there named after it (`capcom/strider-hiryu.md`; the folder is made when missing).
  The item goes under that heading, under the move's top-level item (its text, after an optional marker, starts with the move's input or name), else under a new item "- <input> (<name>) (move editor)" at the end of the section; a change of no move goes under "- General (move editor)".
  A new file starts with the heading "# <the editor's name>", and the Save adds its line, linking the file by its path in that folder (`capcom/ryu.md`), to the list in `docs/balance/README.md` (`balance_doc_list_add`),
  under its side (`ConstChar.side` in `lib/constants.c`: Capcom or Marvel, none for Abyss) in the list's alphabetical order, keeping every other byte and the file's line ends;
  the "Balance document:" line says "; added to the list in docs/balance/README.md under Capcom", or why not (the line is already there, the README is missing, has no such group or cannot be written: it is then left as it was, and the Save stands).
  A field saved again rewrites its line with its first old value and the newest; back at its first value, the line goes, and so does an item the editor made that is left empty.
  The modder's own lines (no "(move editor)" at their end) are never changed or removed, and every line the editor does not own keeps its bytes and its line end (LF or CRLF); the file is written through a temporary file renamed over it.
  The Output pane gets "Balance document: N lines under Strider".
  A document that cannot be written (no `docs/balance/` folder, read-only) does not fail the Save: the error is reported once and the lines not written go to the Output pane.
  The editor's undo does not reach past a Save, so the document write has no undo: Revert and a restore from backup leave the document as it is.
  While a Save wrote the loaded character's document since the last commit that had it, Git Commit checks it in the character's own presets, so it goes into the commit of the changes it describes;
  `docs/balance/README.md` is checked there the same way while a Save added the character's line to it (the whole file is committed, so a line added for another character goes with it).
  The suite `app_balance_doc` covers it, on a scratch game root with a small document, and once with a copy of Ken's real file alone, so that the Save makes Ryu's;
  Ryu's and Cyclops's new files are listed on scratch READMEs, and `balance_doc_list_add` is checked on them for order, a line already there, a missing group or README and the line ends.
- Save and outside changes (`editor/app_baseline.c`, with `app_save.c` and `app_undo.c`).
  The saved baseline holds every file the editor read for the character: its four data files and `PLxx_DAT.BIN`, the stage files, the overrides file, and the shared `src/pl_act.c`, `src/pl_bounce.c` and `src/pl_com.c`.
  `app_save_targets` gives the files a Save of the pending edits writes, and Save's list of destinations is that list:
  `PLxx_DAT.BIN` and the four data files (every Save makes them again; the `hit`, `frame_box` and `hit_dt` files keep their own header comment, `CharSourceData.hit_header` and the like, so a character's first Save does not replace the explanation of its columns;
  the data files of the 56 characters outside Abyss were all written in the editor's form once, in one commit, so a first Save changes only the lines that were edited),
  each edited special's whiff file, `src/pl_act.c` with an edit of the normals' on-whiff table, `src/pl_bounce.c` with a bounce rule edit, `src/pl_com.c` with a cancel, reverse beat, chains or From edit, the files the staged source edits change, and the overrides file with an override edit.
  Before writing, Save compares the disk with the baseline (`app_baseline_settle`).
  A changed file the Save does not write is accepted:
  its content becomes the baseline's,
  what the editor shows from it is read again (the bounce rules; the cancel, reverse beat, chains and From rules; the normals' on-whiff table; the chain tables of `src/s_plXX.c`; the overrides; for a stage file,
  the stage made again from the disk with the staged edits replayed and the Character and Assists panels),
  the unsaved edits of other files stay, and the status line and the Output pane say "Accepted outside changes to src/pl_com.c (not touched by your edits).";
  the Save then goes on.
  An undo or redo step whose data of that file were the baseline's takes the new data; a step with its own keeps them.
  A changed file the Save writes is refused and nothing is written: the box "Save refused" names the file and the first six lines of the Changes list that write it, and asks whether to reload the character and lose the unsaved changes it lists (Yes reloads once the Save has ended; No keeps editing).
  An undo or redo that changes the staged sources (the only steps that checked the disk before) compares in the same way: a file that neither the pending edits nor the state the step brings back would write is accepted, any other refuses the step with "Undo refused:
  <file> changed outside the editor, and this step or your unsaved edits write it." ("Redo refused" for a redo).
  A baseline that cannot be compared (another root, a file that cannot be read) still refuses with "Source files changed outside the editor.
  Reload the character before saving.".
  Test in Game keeps its own check.
  The suite `app_baseline` covers it on a scratch game root.
- Drafts (`editor/app_drafts.c`, with `app_save.c`, `app_nav.c` and `app_shell.c`).
  While anything is unsaved, the editor keeps the unsaved state of the shown character in `backups/move_editor/drafts/char_xx/` (git-ignored; only while it remembers state, so a hidden start and the tests write none unless a test names a folder with `app_drafts_set_dir`).
  A draft is what a Save of that state would write, made by Save's own writers on a private mirror (`app_save_generate`; no preflight, backup or journal, and nothing published): `files/` holds every file the Save would change and the four data files (every Save makes them again), never `PLxx_DAT.BIN`;
  `changes.txt` holds the Changes list;
  `draft.json`, the index written last, holds the editor's version (`VERSION`), the time, the edited areas, for each file the hash of the repository's file as the saved baseline has it and of the draft's copy, the edited special whiffs and the staged source operations.
  It is written in `char_xx.tmp` and renamed over `char_xx`, 3 seconds after the last edit (a draft of 0C, the largest character, takes about 125 ms), and always before a character switch, a reload and the close; nothing in the repository is touched.
  When nothing is unsaved (a Save, an undo back to the saved state) the draft is deleted.
  After every load, and at the start, a complete draft of the character comes back by itself as one undo step "restore draft" (Undo gives the saved state back):
  the character is loaded from the repository as usual, so the baseline is the saved files, and the edited areas are read from the draft (the data records the draft changed, the rule and gauge tables, the overrides file, the whiff amounts, the staged operations replayed on a fresh stage).
  The status line and the Output pane say `Restored the draft of 2026-12-11 14:02 (7 unsaved changes). Discard Draft puts the saved files back.`, and the status bar's unsaved text ends `, from a draft of 14:02` until the state is saved or clean.
  An area whose file changed in the repository since the draft was written is not restored: the Output pane names the file and lists the draft's Changes lines of that area to redo by hand; nothing is merged or written over the outside change.
  Such a draft, one of another version of the editor, and one that cannot be read are moved to `char_xx.kept-<time>` and reported.
  While drafts are on, the prompt of a character switch or a reload with unsaved edits offers Yes (keep them as a draft, the default), No (discard them and delete the draft) and Cancel; the close prompt offers Yes (save), No (close, keeping the draft) and Cancel;
  Save's refusal of an outside change says that the other files' changes come back after its Reload.
  File > Discard Draft (enabled while a draft or an unsaved edit exists) asks once with the list of what is lost, deletes the draft and loads the saved files.
  A draft does not keep the undo history, the selection, or a new animation sequence the loaded character does not have (it is left out and reported).
  The suite `app_drafts` covers it on a scratch game root.
- The jobs (`editor/app_jobs.c`): Measure & Update Movelist, Rebuild EXE and Test in Game's temporary build each run on a worker thread of their own, one at a time, with the progress bar in the status bar and a Cancel button beside it while one runs.
  Push Edits to Game's job runs on such a thread too, with the bar and no Cancel.
  Cancel stops the job: a build's `cmake --build` process tree is ended through `backup_git_rebuild_pc_port_hooked`'s stop question (a stopped ninja build is safe to run again), and the button is disabled while `cmake --install` runs;
  a measurement gets a fresh cancel file under the system's temp folder, which Cancel creates and `measure_movelists --cancel-file` watches (it stops its game and writes nothing), a Cancel during the `gen_movelists --changed` step before it skips the measurement,
  and the button is disabled once the tool prints its `measured ` line.
  A cancelled job ends like a finished one for the guards (the mutation is released, the buttons come back), with a status and an Output line and no message box: "Rebuild cancelled." (the rebuild-needed marker stays set; only a finished build clears it), "pl00 movelist NOT updated:
  cancelled" (no page copied), "Test build cancelled; restored original files.".
- What Measure measures (`editor/app_jobs.c`, with `lib/editor_data_run.c`):
  Measure & Update Movelist (the Movelist workspace's first button, the Build menu, Ctrl+M) measures the selected move with `measure_movelists --moves XX:id[,XX:id...]` (`editor_data_measure_and_sync` takes the move ids; NULL measures the whole character with `--chars XX`):
  the Movelist workspace's selected row when that workspace is on show, else the Move workspace's move with all its versions (the editor moves of its catalog move and category).
  The ids are those of the selection's `JOB` lines in `tools/movelist_measure_jobs/char_XX.txt`.
  A selection with none (nothing selected, an animation no catalog move plays, an assist entry) asks one yes/no question that says why and ends "Measure the whole character instead?"; nothing runs without a yes.
  Measure Whole Character (the Whole Character button, the Build menu, Ctrl+Shift+M) and "Update movelist (.ml) on Save" measure the whole character.
  The result line, the status and the box name what was measured: the move's name (the catalog move's when several versions were measured) or "whole character".
  Before it starts, a measurement with anything unsaved asks a yes/no/cancel box that lists the unsaved kinds in the status bar's words (`app_unsaved_areas`) and says the installed game has none of them (and that source edits also need Rebuild EXE):
  Yes runs Save, Rebuild & Measure, No measures the installed game as it is, Cancel does nothing; with nothing unsaved but the EXE needing a rebuild, a yes/no box offers Save, Rebuild & Measure or nothing.
- Save, Rebuild & Measure (`app_save_rebuild_measure` in `editor/app_jobs.c`: the Build menu and a button beside Measure in the Movelist workspace) runs Save when anything is unsaved (with whatever Save asks before it writes; a Save that fails or is refused ends the chain),
  Rebuild EXE when `app_rebuild_needed` says so after the Save, then the measurement of the selection, whose question is asked before the Save.
  No box opens between the steps (Save's "C Code Edited" question and its measurement on Save are skipped while the chain runs, the rebuild's and the measurement's result boxes too).
  It ends with one status line, which the Output pane logs, such as `Save, Rebuild & Measure pl00 Hadouken: saved, rebuilt in 1:12, measured in 0:06: ok.` (a step that did not run is left out);
  a failed step ends it with one `app_report_error` that names the step and why (`...: saved; rebuild failed: cmake --build failed.`), and the later steps do not run; Cancel cancels the running step and the rest (`...: saved; rebuild cancelled.`).
  A second chain is refused while one runs.
  When "Update movelist (.ml) on Save" skips its measurement because the EXE needs a rebuild, the status names Save, Rebuild & Measure as the way.
- Test in Game (the Build menu, the toolbar button, Ctrl+T, and F5 as its second key, which has its own menu entry as Redo's second key has; Tk's own Ctrl+T on a text or number field, which swaps two characters, is replaced;
  `editor/app_test_game.c`) starts `mvc2dc.exe --training-char=XX` with the loaded character's id,
  so the game boots into training with that character as player 1's point (one not on the select grid stays at training's character select).
  The data edits are patched on the Tk thread; with unsaved source, table or assist edits, or a rebuild due, the edited sources are staged into the live tree through the recovery journal and the temporary build runs as a job (`app_start_test_build`, into the journal's private prefix):
  the button and the menu entry read "Preparing Test..." and are disabled, the status shows "Building temporary test mvc2dc.exe (m:ss)...", and Save, Measure, Rebuild, a character switch, a second Test and Close are refused until it ends.
  Edits made meanwhile do not go into that test.
  The poll that takes the result (`app_test_build_done`) publishes the runtime files, puts the live sources back and starts the game; a failed build restores every file and shows a short box (its first line and the last 15 lines of cmake's output) and the Output pane;
  a cancelled one restores them with a status line only.
  An editor torn down during the build abandons the job and leaves the journal on disk, which the next start recovers.
  A test with data edits only has no build and starts at once.
  `app_prepare_temp_test_patch` keeps the whole preparation, the build included, on the calling thread for the tests.
- Push Edits to Game (the Build menu, Shift+F5 and the toolbar button; `app_push_edits` in `editor/app_test_game.c`) sends the unsaved data edits to the game Test in Game started, which reads the character again inside the fight (the `RELOAD XX` message, `ports/README.md`).
  It composes `PLXX_DAT.BIN` (from the journal's original) and the movelist page as Test in Game does;
  a job of `app_jobs.c` replaces the two published files through the test journal (the original goes back over a file first, then the new one, so the journal's manifest permits what is there at every step and a restore still gives the first original), tries again for two seconds while Windows refuses,
  sends the message to the port in the game's `mvc2_ipc.port` (`lib/game_reload.c`) and waits five seconds for the answer.
  The status reads "Pushed to the running game." (the game's line goes to the Output pane) or why it failed.
  A push writes no source file, so it does not check the saved baseline.
  Restoring the test (the game closed, Stop Test & Restore, the editor closed) ends a running push first.
  It says why and offers the way through `app_cannot`: no game from Test in Game is running (Test in Game);
  edits that need a compile (character properties, shots, assists, the rule and gauge tables) which the running game was not built with, named, also when one it was built with has been undone (Restart Test in Game); Test in Game still preparing, Measure, Rebuild or another push running (no way).
- A command that cannot act says why and offers the way (`editor/app_cannot.c`): it is not disabled and does not stay silent.
  `app_cannot(app, why, way_label, way, then)` shows the reason as the status line (a status line of the Output pane, not an error) and, when the editor can take a way for the modder, a button at the status bar's right end labelled with it;
  pressing it, or Enter while it has the focus (no global key), takes the way and then runs `then` (the command again, or nothing).
  The button goes at the next status text, the next command of a key or a menu entry, or a workspace switch; a reason with no way has no button.
  The keys and the menu entries run the `app_cmd_*` commands of that file, which check what the section's function needs:
  a command of the Move workspace run from another workspace (Duplicate Frame, Delete Frame, Discard Action, Add Box, Remove Box, Move Box, Resize Box, Toggle Layer, the playback steps, Previous / Next state, the move tree's Select Move, Fold Row and Unfold Row, Zoom In, Zoom Out, Center View,
  Next / Previous Box) changes nothing and says "Duplicate Frame works on a frame of the Move workspace." with "Go to the Move workspace";
  the press goes there and runs the command again unless it edits data (an edit waits, so the modder sees what it would change).
  With no move on show they say "... needs a move on show: pick one in the move tree." with "Find a move"; Remove Box and Move / Resize Box on a slot with no box keep their words and offer "Select <the frame's first box>" or "Add <slot>";
  Go to Move of Attack Row offers "Go to the Tables workspace" and "Select the first row" and does not jump until it is run again.
  Pause stops playback from any workspace.
  Find Move, Go to, the inspector tab keys and the pane keys switch to the Move workspace themselves; Undo and Redo, Measure and Rebuild stay disabled while they cannot run.
  A later command follows the same rule through `app_cannot`.
  The suite `app_cannot` covers it.
- Undo steps are named after what the user did (`app_push_undo(app, "move atk box")`; `app_undo_box_name`, `app_undo_frame_name`, `app_undo_hit_data_name` and `app_undo_op_name` build the names from the box slot, the changed frame or hit row field, or the staged source op): the Edit menu reads "Undo:
  move atk box" and "Redo: hit row damage" (plain "Undo" / "Redo" when there is nothing to take), the toolbar buttons' tooltips name the step first, and the status after an undo or a redo reads "Undid: move atk box" or "Redid: move atk box".
  With no step to take, Ctrl+Z, Ctrl+Y, Ctrl+Shift+Z and the "Redo (second key)" entry say "Nothing to undo." or "Nothing to redo." in the status line (the Undo and Redo entries and buttons are disabled then).
  The suite `app_undo` covers them.
- Three things differ from the Python editor on purpose (the user's rulings of 2026-11-28): the sprite is shown in the middle of the drawing area at the start, on a character load and on Center View, and stays there through a resize or a zoom change until a pan by hand (`app_canvas.c`);
  the frame strip is drawn again when it gets its width (`app_dock_strip.c`); a Test in Game press after the game has ended ends that test, restore included, before it starts the next one (`app_test_game.c`).
  Beyond Python,
  the frame strip gives each step block at least 14 px and scrolls sideways when a move is longer than the canvas (scrollbar, wheel, Shift+wheel; Left / Right step a block and Ctrl+Left / Ctrl+Right a state while the strip has the focus; the range of blocks, the band and the strip's menu are below),
  and the Move Timeline & Chained States panel is the second tab of the Move Property Summary box instead of a box beside the player (`app_dock.c`, `app_inspector.c`).
  The inspector has a fourth tab, "Projectiles", only while the selected move spawns at least one shot (a work set through an `shlXX_YY_set` or `plsXX_YY_set` routine):
  one read-only block per shot with its set routine and file, its spawn frames, the code that sets it and its spawn ticks, its states with their steps, the attack boxes per step, its attack row and the fields its code writes on the fighter,
  and the buttons Go to shot and Show with the move (Preview whole move) (`app_projectiles.c`).
  The spawn ticks come from the move's preview, one cache for the tab and the canvas (`app_shots.c`):
  it is built once (`move_preview_build_editor_status`) for a move that spawns a shot, when the tab is shown or the canvas draws the move with its Shots switch on, and kept until the move, the character, the loaded data or the staged source changes;
  none is built while another inspector tab is selected and the switch is off, and the open Preview whole move window's preview of the move is read instead when there is one.
  A shot's states are its fx rows in the move's tree entry, plus the states the preview's works of its file showed (each row of its tracks mapped to a state and step through the flat row table and checked against the editor's frame; a work's leading row copied from the fighter is not counted),
  marked "seen in the preview" when the shot has fx rows too;
  without a preview of its works, the states its file sets with `pl_char_set( ew, G, A )` and two number literals (a computed A is named with its line, without frames).
  The attack row adds the `ew->atck_no = X ;` lines of the shot's file (a number or a row name, else "computed" with the line).
  A Speed line gives the shot's movement per tick from the preview's track of its first work of the file:
  in dots as the canvas places it (x + toward the fighter's facing on the shot's first tick, y + down), the game's units in brackets, one value when it never changes, else each value with its ticks (1 = the shot's first tick; four runs, then "...");
  then the lines of the shot's file that write `ew->spd.x` and `ew->spd.y`, each "a number", "a table" (a value read through a const pointer or from a table of the file, a local name followed to its assignments) or "computed", with its line;
  without a track of the file it says why, as the spawn tick does.
  A line that sets the speed to one plain number (`ew->spd.x = -5.0f ;`, `= -DOT_X( 5.0f ) ;`: a decimal or hex literal with an optional sign, inside `DOT_X` / `DOT_Y` or not) gets a field under the Speed line when the file is one of the character's own shot files:
  its place (`speed x, shl02_00.c:63 (shl02_00_init):`), a spinbox with the number in the line's own unit (dots inside `DOT_X` / `DOT_Y`, else game units) and the same speed in dots and game units a tick;
  once under the fields, the other moves of the tree that spawn the file ("also sets Sonic Boom (H) ..."), since the line is one number for all of them.
  Enter or leaving the field stages a "shot" source operation (`lib/shot_props.c` finds and patches the literal, named by its function and its place among that function's assignments of the axis, and refuses a literal whose value changed since it was read):
  one undo step ("set Sonic Boom (LP) speed x to -7"), a Changes line with the file's value and the last staged one ("Sonic Boom (LP) speed x (src/shl02_00.c, shl02_00_init): speed -5 to -7"),
  written by Save through the stage (the file is among `app_save_targets`, the rebuild is marked as needed, and the "C Code Edited" question names the file), and built by Test in Game.
  A value a float cannot hold, or a text that is no number, is refused on the status line and the field shows the number again.
  The preview runs on the staged mirror, shot files included (`routine_run_run` reads a shot file from the preview's staged source root while it runs), so the measured speed and the shots on the canvas follow the staged number at once.
  A table or computed line, or a number written as an expression or through a local name, keeps no field and the block says why in one sentence; a file with no such literal says "No speed field: ..." with the reason.
  Go to shot selects the shot's fx row, else (no fx row under the move) a tree row anywhere that plays one of those states, else it is off and its tooltip says why.
  The canvas draws a move's shots with its frames while the "Shots" switch beside the layer switches is on (the default; `app_shots.c`):
  on the tick of the selected strip frame (the first tick of the preview span that shows that state and step, the n-th time the strip plays the state taking the n-th span, plus the ticks the player has stepped into the frame, kept inside the span),
  every shot work alive on that tick is drawn with its sprite and its attack boxes (the atk and atk2 layer switches apply), at its position minus the fighter's on that tick, converted to dots with `DOT_X` / `DOT_Y` of `include/player.h`, and mirrored by the work's facing against the fighter's.
  The tracks hold the fighter's `disp_dir` per tick (the preview starts him at 1; a move can turn him):
  the "Face Right (P1)" switch is his facing, so the picture is the run's when the switch agrees with his `disp_dir` on the tick (on for 1) and mirrored when it does not, and a work facing as he does is drawn as he is; a facing the track does not hold is taken as 1 and a note says so.
  Each part is drawn as the game draws it on that tick (`src/disp.c:540-562`, `src/sprite.c:590-678`):
  its sprite sized by the work's `scale.x` and `scale.y` and turned by `rot[2]` (65536 to a circle) about `rot_ofs_x`, `rot_ofs_y` dots from its position, or with the frame's `SPR_PRM` record when it has one (its size multiplies, its angle adds, its centre replaces `rot_ofs`, its flip mirrors),
  resampled nearest-neighbour into a cached image (`app_canvas_sprite_xform_at` in `app_canvas.c`);
  its attack boxes sized by the scale (x and w by `scale.x`, y and h by `scale.y`) and never turned (`src/hit.c:236-258`).
  A part at scale 0 on the tick is not drawn ("N shot parts at scale 0, not drawn"); a part whose scale, turn or (for a turn) centre the track does not hold is drawn at scale 1, unturned, and counted in "N shot parts drawn at scale 1, unturned".
  These items are tagged `shot` (`shot_sprite`, `shot_box`, `shot_note`), have no handles, are not in `box_screen_rects` and are never dragged; a click on one (off the fighter's boxes) selects the tree row of the state it shows.
  What the preview does not know is said on the canvas, never drawn at a guessed place: a work whose position or facing is not known on the tick, or a tick without the fighter's position, is counted in "N shot parts alive, position not known";
  a frame the run never shows says "the run does not show this frame"; a move the runner does not model says why.
  A move without a shot builds nothing and draws what it drew before.
  Each shot file a move spawns (those the Projectiles tab lists) also gets one row under the move's tree entry, before its fx rows: "shot  shl00_01", kind `shot`, key the file's stem (`app_tree.c`).
  Selecting it opens the move's strip as a pick of the entry does, then the strip shows the shot's ticks instead,
  one block per preview tick from the first tick of the file's first work to the last tick of its last (the tail after the move included; numbered from 1 as the Projectiles tab counts, red where a work has an attack box, a line where the move ends), and the play, step,
  first / last and seek controls and the strip's keys move on those ticks.
  On each tick the canvas draws every work of that file alive on it, placed as above against the fighter's place and facing on the shot's first tick, and, while the move lasts, the fighter's sprite at his place with the frame the preview shows,
  mirrored against that first tick's picture when he has turned since (tag `shot_fighter`);
  after the move's end the shot plays on alone ("The move ended after tick N").
  Nothing of it is editable; a click on a part selects its state's row, which ends the shot view.
  A work the run loses keeps the row: the canvas says how many ticks the run followed it and the track's reason, and draws what it has up to then; a move the runner does not model, or whose preview made no work of the file, gets the row with a line that says so.
  The shot view lasts while its row is the selected one (`app_dock_strip.c`, `app_shots.c`).
- Picking on the canvas (`editor/app_canvas.c`): a click selects the first of the fighter's boxes under the pointer (4 pixels of margin) in slot order (`atck_box`, `atck_box2`, `body_box0` to `body_box3`, `catch_box`, `push_box`);
  a click on the box already selected, released within 3 pixels of the press, takes the next box under the pointer, after the last the first, and with more than one box there the status line names the pick ("body_box0 selected (2 of 2 boxes here; click again for the next).").
  The resize handles of the selected box keep their priority, a drag (past 3 pixels) moves or resizes the selected box and never changes the selection, and shot items are never picked.
  While the pointer is over the canvas, a disabled text item tagged `readout` in its top-left corner shows the pointer's place in dots as the box form's X and Y give it (X mirrored with Face Right) and the box a click there takes,
  with `(+N)` for the other boxes under the pointer (`x 10  y -45   atck_box (+1)`);
  each redraw draws it last, and `<Leave>` clears it.
  The wheel over the canvas zooms as + and - do (a step per notch of 120, finer wheels adding up, up zooms in), so an automatic view keeps the sprite centred, and no other wheel binding runs; the frame strip's wheel still scrolls the strip.
  Ctrl+0, with the canvas focused, is View > Center View.
- Finding a character (`editor/key_actions.c`, `editor/app_shell.c`): Go to (Ctrl+P) lists, after the loaded character's moves, groups, animations and hit rows, every character of the character box whose text ("0A: Rogue") holds the query, ASCII case ignored, as "character: 0A: Rogue";
  a blank query lists none.
  The loaded character's rows keep their limit of 200 and the character rows come after them.
  Choosing a character row picks it as the character box does (`app_on_char_selected`): the same "Unsaved Changes" question and the same refusal while a repository operation runs.
  The character box takes typing: letters typed less than a second apart make a prefix, and the box shows the first character in its order whose name starts with it (case ignored; a prefix no name starts with starts again from the last letter).
  Typing loads nothing: Enter picks the shown character as a pick from the list does (`<<ComboboxSelected>>`), and Escape or the box losing the focus puts the loaded character back.
- The frame strip as a selection (`editor/app_dock_strip.c`).
  The strip is 50 px tall: a band of brackets above the blocks, the blocks, and a selection mark under them.
  The band has, for each state of the strip whose timing is an attack, a bracket over its startup frames, one over each active run ("Active 1", "Active 2" when a state has several) and one over its recovery, labelled when it has room;
  they come from the timing line's own computation (`state_timing`: the hold sentinel at `FRAME_DATA_HOLD_DUR`, the ATK flag alone not active), walked with its test for an active frame and kept only when they give its startup, run count and recovery (`app_strip_brackets`).
  A state that is no attack, a shot row's strip and a list of plain animations have an empty band.
  The strip keeps a range of blocks beside the cursor (`app_strip_sel_first`, `_last`, `_count`, `_has` in `app_dock.h`):
  a plain click makes it the clicked block, Shift+click runs it from the anchor (the block of the last plain click or bracket click) to the clicked block, a click on a bracket selects the bracket's blocks with the cursor on its first,
  and Shift+Left / Shift+Right on the focused strip move the cursor one drawn block (no wrap) with the range running from the anchor to it;
  a plain Left / Right or Ctrl+Left / Ctrl+Right make it the cursor's block again.
  The selected blocks carry a bar in the theme's selection colour under them.
  A character load, a move pick, a frame duplicated or deleted, and a strip rebuild that changes the blocks make the range the cursor's block; on any other strip than the one it was made on it is the cursor's block alone.
  Every command acts on the cursor's frame, except Paste Boxes and the group edit.
  The group edit (`editor/app_group_edit.c`):
  with a range of more than one block that holds the cursor, the switch Edit Selected Frames Together on (a checkbutton in the Edit menu and the strip's menu, on by default, remembered as `group_edit` in the state file) and a slot other than `push_box`,
  an edit of the selected slot's box acts on that slot's box in every selected frame, as one undo step named for the frames ("move atk box on 8 frames").
  The canvas drag (move and each handle), the arrow keys and Alt+arrows give every box the same change, so boxes that differ keep their differences;
  X, Y, Half-W, Half-H and HitBox ID typed into the box form are set to the typed value in each (only the numbers that differ from the box on show; the HitBox ID only when the frame on show has a box in the slot).
  The flags, the lift, Add Box, Remove Box, Clone FrameBox, Paste Boxes and the frame fields stay on the cursor's frame.
  A selected frame whose FrameBox has nothing in the slot is skipped, and frames that name one FrameBox count it once.
  With Clone Shared on Edit on, a FrameBox that a frame outside the range also names (`c_data_frame_box_uses`) is cloned once and every selected frame that named it names the clone, then a HitBox of the slot that another FrameBox (or another slot of these) names is cloned once for them,
  so the edit changes no frame outside the range;
  one undo removes the clones with the edit, and a redo makes them again with the same numbers.
  A change that would put any box out of the form's range (X and Y -2048 to 2048, Half-W and Half-H 1 to 2048) is refused, naming the first such frame, and nothing changes; during a drag the motion is refused and the boxes keep the last values.
  The drag clones at its first motion and changes the other selected boxes with each motion; the release makes the step.
  The status line says what happened: "Moved atk box on 7 frames (1 FrameBox; 1 cloned because frames outside the selection use it; 1 HitBox cloned because other FrameBoxes use it).
  Ctrl+Z to undo.", with "N frames have no box in this slot" for the skipped ones.
  Off, with one block, or on the shot view, every edit acts on the cursor's frame, and with Clone Shared on Edit on it changes that frame alone (the user's ruling of 2026-12-14):
  a drag, a nudge or resize key, the box form's numbers, HitBox ID and flags, Add Box and Remove Box first clone a FrameBox that any other frame names, in another animation or in the same one, and the drag,
  the keys and the form's numbers then clone a HitBox that another FrameBox names (`app_box_other_frames`, `app_ensure_unshared_for_drag`).
  The status line says what was cloned ("Moved atk box on this frame.
  FrameBox cloned because 7 other frames use it.
  HitBox cloned because other FrameBoxes use it.
  Ctrl+Z to undo."), one undo removes the clones with the edit, and an apply that would change nothing, or Remove Box on an empty slot, makes no clone and no step.
  With the switch off nothing is cloned and every frame that names the row changes.
  When the cursor frame's FrameBox holds a box and another frame of the character names it, every block whose frame names it has a small white dot at its top right,
  and the box form's share label reads how many frames name the row outside the range ("FrameBox#87 shared with 7 frames outside the selection"),
  from `c_data_frame_box_uses` (`lib/c_data.c`: every frame of every sequence that names a FrameBox row; `c_data_count_frame_box_users` still names each sequence once).
  A right click on a block moves the cursor there (keeping the range when the block is in it) and opens the editor's first context menu (`app_strip_context`; the theme recolours it): Duplicate Frame, Delete Frame (the buttons below the strip stay), Copy Boxes and Paste Boxes.
  Copy Boxes remembers the cursor frame's FrameBox reference with its character, inside the editor;
  Paste Boxes makes every frame of the range name that row, as one undo step, writing no box data (the frames share the row as the game's data shares rows; Clone Shared on Edit separates them on an edit), and is refused with the reason in the status line on the shot view,
  with nothing copied and for another character's copy.
  A drag with the left button held after a press on the blocks moves the cursor to the block under the pointer, the canvas following, and leaves the range as the press made it.
  The strip's keys are a keymap scope of their own, "On the frame strip" in the F1 sheet (`lib/keymap.c`): Shift+Left / Right, Ctrl+Shift+C (Copy Boxes) and Ctrl+Shift+V (Paste Boxes), also in the Edit menu.
- A fourth, the user's ruling of 2026-12-01: a move is one animation strip.
  A tree entry of kind "move" opens every animation state the character plays for it, in the entry's order, with a line between states, and one such strip per version when the move has versions (`app_rebuild_strip` in `app_dock_strip.c`).
  The tree lists those sequences as child rows of the entry, in the strip's play order (`move_tree_view.c`);
  a pick of a state row opens the entry's strip with the cursor on that state's first frame and keeps that row highlighted, and the strip cursor moving into another state (playback, arrow keys, a click) moves the highlight to that state's row (`app_follow_tree_highlight` in `app_tree.c`).
  Picking the entry, a version or a hit row keeps that row highlighted.
  A projectile or effect keeps its own `fx` row and strip, and the entries that are lists of animations ("Stand and walk", "Hit reactions", "Unlinked") keep one row and one strip per state.
  `state_groups_item_in_strip` is the one test both sides use.
  When a shot of a move picks its state with a number its code computes (Shinkuu Hadouken's beam, `pl_char_set( ew, 25, no )` in `shl00_01.c`), and the group is one no move entry plays as its own state and that has no home folder,
  the move's entry lists every state of that group nothing else lists as an `fx` row, with the note "its shot computes the number", instead of leaving them in Unlinked (`state_groups_builder_shot_groups` in `lib/state_groups_shots.c`).
  Since 2026-12-02 a move whose code plays a ground and an air version in one catalog move (Morrigan's Darkness Illusion and Shadow Blade, Doom's Photon Array) is two branches under its entry, Ground and Air, each a row with a strip of its own states in play order,
  those states being its child rows (`state_groups_split_branches` in `lib/state_groups_branch.c`, `app_open_tree_branch` in `app_nav.c`);
  a state of both versions is in both strips and has a row under each branch, a hit row of one version sits under its branch's row, and a move with one version only, or whose air version is a move of its own (Ken's Shouryuuken in the air), is not split.
  `docs/movelists/ground_air_survey/` lists every split, one file per character.
  The suite `whole_cast` checks every strip, each branch's included, for every character but Abyss and takes about three minutes: `move_editor_tests whole_cast`; `move_branches` checks Morrigan's two moves and Ken.
- A frame's sound by name (`editor/app_sound.c`, the Sound group of the frame form).
  Beside "se:" the label says what the number asks for, "voice 12: Hadouken" or "effect 20:
  swing, light" ("no sound", "plays nothing" for a number outside both ranges), from the names files of `tools/move_editor/sound_names/` (`lib/sound_names.h`; a file changed outside the editor is read again). "(?)" marks a name derived from use that nobody has heard.
  Changes, and so the balance document, keep the two numbers and add the new value's name in brackets. "Rename..." writes the name at once into the character's file (`effects.txt` for an effect, which every character shares) and marks it heard, so the generator keeps it.
  The names are the tools' own data:
  Rename is no part of Save, of undo, of drafts or of the Changes list. "Play" makes the sound with the port's own sound code (`sound/sound_render.c`) from the disc in `ports/build-dist/disc` (`AICADRV.BIN`, `SE_COMN.BIN`, `PLxx_VOI.BIN`), centred and at full volume,
  and plays it through `winmm` without a window;
  a sound that loops is cut after 6 seconds.
  A number whose bank entry is empty or names the dummy sample makes nothing, and the status line says so (1288 of the 2534 voice numbers and 17 of the 81 effects).
  The label says it before Play is pressed: "voice 6: empty, plays nothing" for a number nothing names, else the name followed by "(plays nothing)".
  It is read from the bank's data (`sound_names_bank_silent`), with no sound made; without the bank in `ports/build-dist/disc` the label says nothing of it.
  The suites `sound_names` and `app_dock` cover it; the Play case needs the disc's driver and plays nothing.
- Preview whole move marks code countdowns that hold an animation with amber bands above the playback strip.
  The status line shows the countdown at the selected tick, and the list below shows each countdown's assigning routine, timer field, value, and source lines.
- Historical save parity (2026-11-28): the former scratch-only comparison command produced the same saved files as the Python editor for Ryu, Sakura and Strider, byte for byte.
  That comparison executable has been retired.
- The suite `shell` (`editor/tests/test_shell.c`) builds the shell on withdrawn roots, with no main loop and a fake Windows theme reader, and checks the window, the menus, the toolbar, the status bar, the theme and the remembered state.
  `move_editor_tests shell` runs it alone.
- The suite `switch` (`editor/tests/test_switch.c`) is the gate of the work that keeps loaded characters in memory: what a load puts on screen is the same after another character was shown in between.
  `app_test_dump` (`editor/tests/app_test.h`) turns it into text:
  the character box and status, every row of the Move tree and of the movelist table (id, text, values, tags, open flag, the selection), the movelist panel's variables, the form selector, the dirty and undo state, every widget below the Character,
  Assists and Timers boxes (class, text, variable value, values, state, style, from, to, increment, width, justify, padding, anchor, the ttk state flags, the grid or pack options without the parent path, and the tooltip text, named by child index; not -wraplength, which follows the window's width),
  the choice lists (moves, versions, attacks, Action / State), and the selected state's and move's frame fields, and the assist slots' jump contexts (`app_assist_ctx_text`, the `[assist jump contexts]` section), with no pointer, timing or widget path name.
  It does not yet dump the sprite cache, strip, timeline or canvas: the task that caches sprites must add it.
  `app_test_dump_picked` adds the selected attack row, hitbox slot, hit-data fields and Live readout.
  The real-data switch case compares these fields on the first load and immediately after switching back from Venom Web.
  The move-pick comparisons flush the Live readout before taking the dump.
  Two cases, each comparing the text right after the load and with the first move that has an attack row picked: Strider (`05`) loaded, Venom (`0e`) loaded, `05` loaded again against the first load of `05` (an editor started on it with `app_new_with_char`) (the real data, read only);
  and `05` with its Walk forward field saved into a scratch copy of the repo (`data/`, `src/`, `include/`, `tools/move_editor` and three disc files under `test_tmp()`), then `0e` and `05`, against a fresh editor's load of the scratch copy.
  Further cases follow the kept characters (see the next item): an edited, unsaved `05` (the edit is discarded at the switch) is not put back, and its next load shows what the files hold;
  a data file (`data/char_05.c`) touched in a scratch copy makes the kept `05` not taken, and the next switch back is taken again, while a touched source file (`src/s_pl05.c`) makes it not taken; with `MVC2_EDITOR_KEEP=2`, loading four characters keeps two;
  and the store alone (`CharKeep` with made-up entries: the oldest leaves first, a take removes the entry, a changed file makes an entry not given back, the variable is read);
  a source file of both pages (the first `src/` or `include/` file both logs list) given another size and time, `0e` reloaded while it differs, then the file put back to its first size and time:
  `0e` is not given back after `05` (it was never put, because its log was not current at the end of its read), and its dump equals a fresh load;
  a reload of the shown `05` (`app_load_char` with the id on show, twice, with a made-up entry of `05` in the store) is never answered from the store, drops the entry and keeps the count; a clean `05` (saved, history forgotten) whose file the Save wrote is not put and not taken;
  and a change to `src/s_pl0e.c`, which the page-build index scanned and the page of `05` did not read, makes `ct_repo_index_reads_current` false (the fast path of the V entries is not taken) while `05` is still given back with the same dump;
  a text cache of the timing build filled with a newer text of a source file of `05` (the file saved, `gen_build_timing_clear_caches`, a reload of `05`), the file then put back to its first bytes and time and `05` loaded after `0e`, then a cache clear and `05` again:
  not given back, and its dump equals a fresh load (with a cache hit that noted the first state instead of the fill state, this fails);
  and the fast path of the store alone, with a made-up root (`a.c` defining `foo`, `b.c`), two made-up entries whose V value is the reach of `foo` and whose `idx_gen` is the current generation:
  the first is given back, and after `a.c` is rewritten to define no `foo` the second is not (with `ct_repo_index_reads_current` replaced by true it is, so the case has teeth); and a Save empties the timing caches:
  the super freeze length is cached, `src/hyper_ef.c` is changed by hand, the editor saves a field, and the length asked again is the new one (without `gen_build_timing_clear_caches` in `app_keep_clear` it is the cached one);
  and a reload of the shown character clears the kept fields' marks and memory: a constant of `05` marked invalid, then Ctrl+R, and the field is not marked, Escape is not eaten by its old memory, and the dump equals the first load.
  Two cases are about the kept mirror: the switch back to `05` copies no file (`src_stage_files_copied`) and shows the same folder, `app_keep_clear` removes the kept folders (gone from their names at once), and closing the editor removes the shown one;
  and with a file deleted under the mirror of the kept `05` the entry is still taken, a new folder is copied (the old one is gone) and the dump equals the first load.
  The suite sets `MVC2_EDITOR_KEEP=8` for its cases and puts the old value back;
  the shared test editor (`app_test_shared_get`) sets 4 in a single-process run (`--jobs 1`) and 16 in a parallel child when the variable is not set, because the many tests that load characters one after another need few kept ones.
  The first cases also check `app_keep_hits` (the switches served from the store: 1 after `05`, `0e`, `05`; 0 after a save).
  `move_editor_tests switch` takes about 120 s.
  The runner has no `--jobs`: its arguments are substring filters of the suite names, so a full run is `move_editor_tests` with none.
- Kept characters (`editor/char_keep.c`, `editor/app_nav.c`): `app_load_char` keeps the characters shown lately in memory, so a switch back skips the read.
  What is kept is the `NavLoad` (everything `nav_read` reads before the window changes: the C data, the tables, the catalog, the editor moves, the PL archive) with the `InputLog` of that read and a snapshot of it (`gen_stamp_snapshot`, `lib/gen_stamp.c`);
  the Tk widgets of the Character and Assists & Timers panels are kept where they would be the same ("Reused panels", below; the other panels are built again) and the entry also owns the mirror folder of its source stage (kept with it, so a switch back copies no source file; see `src_stage` below:
  `src_stage_reuse` checks every source file it copied, and the mirror's copy of it, against size and write time at the take, and when one differs the old mirror is dropped and a new one copied).
  Dropping the entry (`char_keep_drop`, `char_keep_clear`, the oldest beyond the maximum, `char_keep_free`) renames its folder to a trash name in the same parent (about a millisecond) and a worker thread removes it, so a Save,
  a Measure or a Test that empties the store does not wait for the removal (measured before: 21 `stage.rmtree` of 19 ms, 397 ms, for the 20 kept of a bench of 20 loads);
  the folders left are given to the worker when the program exits, which waits until the worker's queue is empty (at most 10 s, a guard against a hang).
  A killed editor leaves up to the store's count plus one folders in the temp folder;
  each editor start sweeps them (`src_stage_sweep_start`, `editor/main.c`, on a background thread of low CPU and I/O priority; started with 40 trash folders of 72 files it returns at once and finishes in about a second):
  every folder named `mvc2_src_g_*` (mirrors and trash; links are not followed or removed through) older than a minute (by its creation time) that a rename claims is removed,
  and a live editor's mirrors are never claimed because each holds a handle on its folder opened without `FILE_SHARE_DELETE` (its guard; `src_stage_open` fails like any stage error when the guard cannot be opened, after one retry), which the system closes when the process dies.
  The `g` in the name says that the folder is guarded;
  only guarded `mvc2_src_g_*` folders are swept, and the folders of the older builds and of the Python editor (`mvc2_src_pl*`, no guard) are never touched,
  whatever their age (nothing proves their owner gone: a wall clock that jumps forward can make a live editor's unsaved mirror look as old as any limit).
  `char_keep_take` gives an entry back only when every file, folder listing and value its read saw still looks as the snapshot says, else it is freed and the load reads the files.
  The snapshot holds the first state the process saw of each file (the rule of `input_log_note_read`: a cache that lives for the process holds a file's text from its first read, so the state of that first read is the one that describes the cache's content).
  That state can be older than the content of an entry (a file saved or restored since, then read again by a load that finds the older content in no cache), so four rules keep an entry from being shown stale:
  an entry is put only when its log is current at the end of its own read (`nav_read_guarded` checks the file states, `GEN_STAMP_FILE_STATES`, and drops the log of a read that saw a file change under it);
  the store is emptied, and the shown character loses its right to be put,
  whenever the editor writes the repository (`app_keep_clear`, in `app_mutation_begin`, `app_mutation_end`, `app_note_sources_saved`, `app_save_recover` and `app_restore_temp_test_patch`: Save, Restore, Backup, Git Commit, Measure, Rebuild, Test);
  and a reload of the shown character (Ctrl+R, Restore: `app_load_char` with the id on show) never takes from the store, drops any entry of that id and frees the instance it replaces instead of putting it;
  and the text caches of the timing build (`lib/gen_build_timing.c`: the source, the definitions, the freeze and the effect-step caches) are emptied by every move preview and filled again while the process runs, so they can hold text NEWER than the first state of a file,
  which is why `app_keep_clear` empties them too (`gen_build_timing_clear_caches`) and a cache hit notes the state the text was read at,
  not the first state (`input_log_note_file_state`; a log that holds two different states of one file records size -3, which no file has, so that entry is never current and is neither put nor taken).
  The snapshot can still describe a file as older than the content of an entry in one case, a cache that nothing clears (the page build, the catalog, the routine runner) that is first filled after a file changed and whose file is then put back to its first size and time outside the editor;
  the snapshot is checked against the disk at every take,
  which catches every other case (the check is split into spans: `keep.take.files` for the file, folder and tag entries, `keep.take.index` and, only when it fails, `keep.take.values` for the V entries;
  the entries made by the page build from the source index (`repo_values.c`) are a function of the files that index scanned, so they are taken as current, without being computed again (a second scan of 856 files, 700 ms),
  when the process has made only one page-build index (`ct_repo_index_generation` is 1, the entry's `idx_gen`) and every file and listing its scan read is as the scan saw it (`ct_repo_index_reads_current`); otherwise, after a change of root or of a scanned file, each V entry is computed and compared);
  the editor never resets those first states (it never calls `input_log_reset_states`).
  The files read fresh by every load and held by no cache (`data/char_XX.c`, `frame_boxXX.c`, `hit_XX.c`, `hit_dtXX.c`, the overrides JSON of the character, the character's own `PLXX_DAT.BIN`) take their state at each load (`input_log_forget_state`, `nav_forget_fresh_states`),
  so after an edit and a switch back the next entry is current again.
  Three `PL` files are not in that list:
  `PL00_DAT.BIN` (the damage reference is made once from it) and `PL24_DAT.BIN` and `PL2C_DAT.BIN` (the routine runner takes the grip tables of Cammy and Magneto from them, `routine_run_bee.c` and `routine_run_grav.c`, and keeps the routine's result in caches nothing clears:
  a kept page of those two characters could carry a value derived from the older file),
  so they keep the state of their first read;
  the effect is only that a changed one makes entries miss.
  A source file (`src/`, `include/`) saved or edited by hand keeps the state of its first read too,
  so the entries that read it are not taken again until the editor restarts (they are read again, correct, and only slower; a Ctrl+R after a Save of a source file makes the log hold two states of it, so the entries of the characters loaded after that are not kept at all until the editor restarts).
  Memory: when an entry is put, the archive's decoded-cell cache (`pl_dat_cell_cache_free`, which grows with every sprite drawn) is freed; the cells are decoded again on demand.
  A character is put back only when it has no staged operation, no undo or redo history and nothing unsaved; otherwise it is dropped when another is chosen.
  The store holds at most 40 characters (`CHAR_KEEP_DEFAULT_MAX`; measured on 2026-12-02 with all 58 other characters loaded in turn: 195 MB peak with nothing kept, 350 MB with all kept, 2.7 MB a kept character, 10 MB the largest growth of one load, so (600 - 195) / 10 = 40),
  and drops the one put first beyond that.
  `MVC2_EDITOR_KEEP=n` (0 to 255) sets the count; 0 keeps nothing.
  `app_keep_hits(app)` counts the switches served from the store, for the tests.
- Reused panels (`editor/char_panel.c`, `editor/app_assists.c`): a character switch keeps the widgets of the Character and the Assists & Timers panels where the new character would have the same ones, and gives them the new values (a Tk widget costs about 0.3 ms to make, more than its values do).
  The Character panel runs each group builder (Walk, Jump, Super Hop, the groups of constants, ...) once as a dry run, with `fp_out` set: the leaf makers (`char_label`, `char_spin`, `char_const_field`, `char_group`, ...) then record their arguments, the group's fingerprint, instead of making a widget.
  A group of the old panel with the same fingerprint (the tooltip texts, which carry the character's table index, are left out of it and set again with `tooltip_set_text` on the paths recorded per group in `char_gtip` (`char_gfp` holds the fingerprints);
  a constants group's variable names carry its list index, so the index is in the fingerprint) stays with its widgets,
  traces and variables and gets its values from `put_values`, as a refresh does;
  the others are destroyed (their fields untraced and freed) and made again, and `raise` puts the groups back in reading order, since the tab order is the stacking order.
  The kept fields of the Character panel start as fresh ones (`app_field_reset_orig`: Escape does nothing before a focus), and a build that died half way is swept at the next one (`sweep_grid`).
  The Assists panel keeps the slots' widgets, on every refresh (a staged edit, Undo, Save, a refused offset) as well as on a switch, while `assist_sig` (the slots, their team hyper rows and their counter row) is the same, and `slot_apply` puts in the move lists, the variables, the level boxes' states,
  the team hyper jump contexts and the props line;
  the timer rows are made again each time (their rows differ per character).
  `app_test_dump` compares both panels' widgets with a fresh load (`move_editor_tests switch`).
- A suite that needs the whole window opens it once: `app_test_shared_get(char_id)` at the start of a test and `app_test_shared_end()` at its end (`editor/tests/app_test.h`, "one editor per suite"), `app_test_shared_close()` at the end of the suite.
  The end of a test restores an edited character from its saved state; a test that changes a ui variable puts it back.
  A test about opening, closing, the remembered state, the theme at start or a failed load opens its own editor with `app_test_open`.
  Opening the window costs seconds (every ttk widget is a real window), so a new test should not open one of its own without such a reason.
- `move_editor_tests` is a 32-bit program without the large-address flag, on purpose: memory that a character load does not give back shows up as an out-of-memory stop when every suite runs in one process; only `--jobs 1` makes that check, a parallel run gives each child a share of the suites.
  `src_stage_close` drops the cached text of its mirror's files (`char_props_forget_root`), and `frame_data_clear_source_caches` drops the per-root name maps.
- The editor needs the MSYS2 packages `mingw-w64-i686-tcl` and `mingw-w64-i686-tk`, and CMake 3.26.
  With the option `MVC2_EDITOR` (default ON), the configure stops without `tcl.h` (it names the `pacman` line) and below CMake 3.26; `-DMVC2_EDITOR=OFF` leaves the editor out.
- The build copies `tcl86.dll`, `tk86.dll`, `zlib1.dll`, `libgcc_s_dw2-1.dll` and `libwinpthread-1.dll` beside the programs, and `lib/tcl8.6`, `lib/tk8.6` and `lib/tcl8` of the compiler's root into `tcl/` (about 9 MB together).
  The bridge points Tcl's library, Tk's library and Tcl's encodings at those copies, so the editor runs without MSYS2 on the PATH.
  The copy only adds and replaces files: after an MSYS2 update of Tcl or Tk, delete `<build>/tcl` so that no script of the old version stays.
- Tests that need a real window show it for their own duration.
  The keyboard cases in `fold_group`, `key_actions`, `move_tree_view` and `movelist_table` acquire Tk focus on a separate Windows desktop and send the keys through Tk's event bindings.
  The keypad Enter binding is checked directly because Windows Tk reports the physical keypad key as Return.
  The other suites use the withdrawn Tk bridge.
  No test runs a main loop or opens a message box.

## Modules

- `util`: the helpers that copy Python behaviour (integers, strings, files, an insertion-ordered string map, a growable string buffer and array).
- `input_log` and `gen_stamp` (`tests/test_input_log.c`, suite `input_log`): the record of what a run read, the base of "regenerate only what changed".
  `input_log_push(log)` makes a log collect, `input_log_pop` ends it, and the logs form a per-thread stack (a note goes to every pushed log; with none pushed a note does nothing, so no output changes).
  `util_read_bytes`, `util_read_text`, `util_file_exists` and `util_list_dir` note what they touch (a file path, or a folder and its pattern with the names found).
  Paths are stored absolute, with `/`, a lower-case drive, deduplicated and sorted.
  A cache of a source file or of something parsed from one must note that file on a hit too, because a hit skips the read: `input_log_note_file`, `input_log_note_join`, or `input_log_capture_begin/end/replay` (a log kept beside each entry and replayed on a hit).
  A mass read that a build uses only a little of is not noted file by file:
  the repo index (the 856 files `code_timing_interp.c` scans) is noted as one V entry per name the build looked up, and the files that hold a character's tag (`PLxx_L`, `routine_run_tagged_sources`) as one T entry plus an F entry for each of those files only;
  the index scan itself runs in `input_log_private_begin/end`, out of every log.
  A cache that answers such a lookup from memory must note the same entries on a hit.
  `gen_stamp_write(path, log)` writes one line per entry, of four kinds:
  `F<TAB>path<TAB>size<TAB>FILETIME`, `D<TAB>dir<TAB>pattern<TAB>sha256 of the sorted names`,
  `T<TAB>dir<TAB>pattern<TAB>PLxx_L<TAB>sha256 of the sorted names of the files that hold the tag` and `V<TAB>domain<TAB>key<TAB>value` (domains `repo_reach` and `repo_hitwork`, key `<root>|<name>`, computed again from the current files by `repo_values.c` when the stamp is checked);
  the text ends with a closing line `E<TAB>count` (the number of entry lines before it).
  The file is written to a temporary file beside it and renamed over the old one (`MoveFileExA` with `MOVEFILE_REPLACE_EXISTING`), so a run killed in the middle leaves the old stamp.
  `gen_stamp_current(path)` is true while the stamp ends with its closing line, has that many entry lines (at least one) and every entry still matches; an empty, cut-off or malformed stamp is not current.
  It is false when an entry differs (a changed or deleted file, a file added to a listed folder, a file that gains or loses the tag, or a name whose reach in the repo index changes, makes it false; an edit of a source that leaves every looked-up answer as it was does not),
  and `gen_stamp_read` loads a stamp into a log.
  `gen_stamp_to_text` and `gen_stamp_text_current` do the same on text in memory.
  The suite checks the cold run of a page (alone, in a child process) and the warm run (after Ryu's page) note the same sets (F, D, T and V) for characters 05 and 22, and edits of a copy of the inputs show what a stamp depends on:
  a value of Strider's own source changes only Strider's stamp, a value in a shared function changes none, a change of what a looked-up name reaches changes the stamps that hold the name, and a file that gains the tag of one character changes the stamp of that character only.
  It also checks that an empty, a cut-off and a malformed stamp are not current and that a write leaves no temporary file.
  The size and time of an F entry are recorded when the entry is noted (the first-read rule below; a read is noted before the file is opened, so the state is not newer than the content read; `input_log_merge` and capture/replay carry the states), not those of the end of the run:
  a file edited while a run is in progress makes that run's stamp stale.
  An output is noted with `input_log_note_written` right after its write, which takes the state after the write and replaces an earlier one.
  A cache that outlives the log that filled it and notes a file again at a hit without a captured log (`load_cached_src`, `load_src`, the `hyper_ef.c`, `sel_*` and `chrdef.c` caches, the files the routine runner reads once) gets the state of the FIRST read of the file by the thread:
  `input_log_note_read` (called by `util_read_bytes` and `util_file_exists`, with a log pushed or not) keeps the state the file has at the first read of each path and never updates it.
  With no log recording (none pushed, or notes suspended) and the path already in the table, `input_log_note_read` returns after one lookup;
  it skips the copy of the path only for an absolute path under 512 bytes that is already full (`already_full`: a drive letter, a separator and no `.`, `..` or empty part; its separators and drive letter are made as `input_log_normalize` makes them in a stack buffer),
  and any other path is normalized as before.
  The first read of a path still stats it and keeps its state, with or without a log, so no stamp or snapshot changes.
  Every later note of the path under any log, a fresh read or a hit (`input_log_note_file`), takes that first state, not a stat at the time.
  A file edited after its first read therefore stamps as it was, so the character is built again next time and a page built from older cached text is never called current (the price is one extra rebuild when a file is edited in the middle of a run).
  A path no read has touched is noted with its state now.
  A private log (`input_log_private_begin`, the repo index scan) is the exception: its owner checks itself against it, so it takes the state now.
  `input_log_note_written` (outputs) sets the kept state to the state after the write, and `input_log_reset_states()` forgets the table, for a task that drops its caches (`gen_movelists` never calls it).
  `input_log_forget_state(path)` forgets one path (the move editor does it for the files each of its loads reads fresh, and never calls `input_log_reset_states`: the first states of the files the process caches stay).
  `input_log_forget_prefix(dir)` forgets the first state of every path in the folder `dir` or under it (a sibling whose name starts the same, such as `dir_other`, and every other path stay; on Windows the folder is compared without case, and a trailing separator is ignored),
  with the tag scans and the recent-note entries kept for those paths;
  `src_stage_close` calls it for the mirror it retires, so a reload leaves no state behind.
  `input_log_state_count()` is the number of paths in the table (for the tests; `test_forget_prefix` checks that the two files under a folder are forgotten and take their new state at the next read, while a sibling folder and another folder keep their first state).
  `input_log_note_file_state(path, size, time)` is the note of a hit of a cache that is cleared and filled again while the process runs (the text caches of `gen_build_timing.c`, whose text can be newer than the first read):
  the log takes the state the text was read at, not the first state, and a log that already holds a different state of the file gets size -3 and time 0 (`STATE_MIXED`), which no file has,
  so a stamp or snapshot of it is never current (`test_note_file_state` in the suite checks the explicit state, both orders against a read, and a different explicit state, and an explicit state followed by `input_log_note_file` of a different first-read state,
  which also gives -3 (an equal one leaves the entry as it was): a note of a cache that is never cleared does not leave the entry with the newer fill state).
  `gen_stamp_snapshot_current_part(snap, part)` checks one kind of entry (`GEN_STAMP_FILES`: all but V; `GEN_STAMP_VALUES`: V only; `GEN_STAMP_FILE_STATES`: F only),
  and `ct_repo_index_generation` / `ct_repo_index_reads_current` (`lib/code_timing_priv.h`) tell which page-build index the process made and whether every file its scan read is as it was.
  The table is per thread (the build is single-threaded).
  The generator notes its running executable by canonical path (a path that does not fit the buffer dies); `LOG_STACK_MAX` (8) is the depth of the stack.
  `input_log_check_run_begin/end` open and close a check run on the thread (`gen_outputs_changed_chars` does, around its 59 stamp checks):
  until the end, `input_log_file_state_cached` (the F check), the folder listings (`input_log_hash_dir`, and the listing and tag masks of `input_log_char_tag_scan`) and `input_log_value_compute` give the answer of their first computation for the same path, folder or value.
  These answers only feed comparisons: `input_log_file_state`, the first-read table, the tag memo, the repo-index log and `input_log_note_written` always take a real stat, `util_read_bytes` and `util_list_dir` are not cached, nothing may be written during a run, and a second begin is ignored;
  `input_log_check_run_serial` is 0 outside a run and differs for each run, `input_log_stat_count` counts the real stats (for the tests).
  `test_check_run` checks that two stamps that hold one file, one folder and one value cost one stat and one computation in a run (and one per stamp outside), that a change of the file or of the folder makes both stale in the next run, and that nothing outlives a run;
  `test_check_run_tags` (two stamps that hold the tag listing of one folder cost one listing, `input_log_listing_count`; a file that gains or loses the tag makes the T entry stale in the next run; `PL0a_L`, `XX0A_L`, `PL0A_X` and `PL0_L` are never current, `PL0A_L` is);
  `test_check_run_index` (a second run in the same process sees a change to a file the repo index scanned); `test_check_run_stored_state` (a file whose first read falls inside a run, after its F check and a change made by hand, is recorded with the state at the read, not the one the check kept);
  `test_first_read_without_log` checks that a read made with no log pushed keeps the first state of the file for a log that notes it later.
- `pyre`: Python's `re` calls (compile with I/M/S, match, search, fullmatch with pos and endpos, finditer, findall, sub and subn with Python templates or a callback, split, escape) over PCRE2, linked statically.
  `pyre.h` lists the bridged differences and the limits.
  `tests/test_pyre.c` holds fixed cases taken from Python.
- `constants`: the tables and constants of `constants.py` up to `BACK_STEP_TBL`, in the Python's order, with lookups by key.
  `constants_compute_move_physics` is `compute_move_physics` (`MovePhysicsSummary`).
- `pl_dat`: the `PLXX_DAT.BIN` archives of `pl_dat.py` (LZ, twiddled cells, palettes and forms, sprites, nearest-neighbour scaling, PNG with stored deflate blocks, `patch_pl_dat`).
- `csrc`: the C source reader of `csrc.py` before the walker (comment stripping, functions, jump and integer tables, `c_eval` with its three outcomes, guards and blocks, the switch skips).
  `tests/csrc_cases.inc` holds expected values taken from the Python.
- `csrc_walk`: the walker half of `csrc.py`, `FunctionWalker` and `referenced_functions`.
  A walker is an object with a create, a walk and a free call, and it keeps its state between walks as the Python's does.
  Version sets hold at most 64 distinct versions, and the walker keeps `defs` by pointer.
- `move_catalog_src`: the first part of `move_catalog.py`: `_Src`, `_src_from_text`, `_load_src` (without its cache), `_Defs` and `_parse_defs`.
- `move_catalog`: with `move_catalog_cmd.c`, `move_catalog_walk.c` and `move_catalog_r2.c`, the first half of `move_catalog.py`, everything above `_derive_move`:
  the data model, `parse_forms`, the names and labels, the command readers, `_dfs_collect` and `_resolve_spawn`, the version sets and level maps, and the `routine_2` and assist readers.
  The comparison printers needed by the tests are in `tests/fixtures/dump_catalog1.c` and its header.
  `_title` and `short_comment` handle ASCII text only.
- `throw_states`: `throw_states.py`, the throws a character's code starts (`extract_throw_specs`, `extract_chain_states`, `ThrowSpec`).
  The `eval` of its integer tables is a reader of ints, lists and the integer operators, and it stops the program on any other value.
- `mismatch_triage`:
  the triage of the former `tools/mismatch_triage.py` (deleted after `bd9d7e3`), the library in `lib/mismatch_triage.c` and the program `mismatch_triage` with its commands `ledger`, `rows` and `gate`,
  their argparse texts (the help names `tools/c/build/gen_movelists` where the Python named `gen_movelists.py`) and exit codes, and a `--root <dir>` option the Python lacks.
  The report (`docs/movelists/mismatches/`), the causes (`docs/movelists/mismatch_causes/`) and the ledger (`docs/movelists/mismatch_triage/`) are folders of per-character files; `gate --base` and `--new` take a folder or one JSON file.
  It writes the Python's output byte for byte on the per-character report and on hand-made sets.
- `sel_pose` (`tests/test_sel_pose.c`): the six tests of the former `tools/test_sel_pose.py` (deleted after `bd9d7e3`), which check `src/sel_pose.c` (the select preview's taunt and win poses) against `data/char_XX.c`, with the Python's messages.
  What they read equals the Python on the 59 rows.
  The suite also writes `<build>/test_tmp/sel_pose/char_XX.txt`, one line per character.
- `sel_move_names`: the writer half of `tools/sel_move_names.py` (`c_string`, `render`, `assist_moves`, `main`).
  The reader half (`read_moves`) is `frame_data_sel_moves` in `frame_data_assist.c`, which the calculator's move names also use.
  The program `sel_move_names [--root DIR] [--check]` writes `src/sel_move_name.c`.
  With `--check` it lists the assists' moves with no name and exits 1 when one has none or the file is stale, with the Python's lines.
  Equal to the Python per character on the 59 tables and on the whole file.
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
- `sign_patch`: the former `tools/sign_patch_manifest.py` (deleted after `bd9d7e3`) in `lib/sign_patch.c`.
  The Ed25519 is Monocypher's (built through `lib/monocypher_core.c` and `lib/monocypher_ed25519.c`), and the SHA-256 is `sha256`'s.
  The program `sign_patch_manifest PATCH_DIR PATCH_ID [--seed-file PATH | --seed-hex HEX]`, `sign_patch_manifest [--seed-file PATH | --seed-hex HEX] --pubkey` and `sign_patch_manifest --keygen OUT` takes the Python's arguments and prints its messages with its exit codes.
  Signing writes `manifest.json` and `manifest.sig` into PATCH_DIR, and `--keygen` writes only OUT.
  Without a seed it reads `ports/port/tools/dev_patch_seed.hex` under the root, three folders above the program's own folder (`tools/c/build/`).
  Equal to the Python on `manifest.json` and `manifest.sig` of three real patch dlls and a disc folder, with throwaway seeds, and on RFC 8032's test vectors.
  The port's install (`ports/CMakeLists.txt`) runs this program to sign the patch folder, so `tools/c` is built before `cmake --install`; on the installed patch (the default seed) its `manifest.json` and `manifest.sig` equal the Python's.
- `gen_patch_api`: replaces the former Python generator with `cmd/gen_patch_api.c`.
  `gen_patch_api NM DC_O OUTDIR [--underscore]` writes `patch_api_gen.h`, `host_api_fill.c`, `dll_thunks.c` and `patch_id.txt` byte for byte as the Python does:
  the undefined symbols of the port's `dc.o` from `nm -u` (run through `lib/proc` on Windows or a POSIX child process on other hosts), and the patch id hashed from `dc.o` and `dll_thunks.c` (`lib/sha256`).
  The generated comment lines still name `gen_patch_api.py`, because `dll_thunks.c` is hashed into the id.
  A failure is one line on stderr and exit code 1, where the Python prints a traceback.
  Port builds needing the Windows patch API compile and run the C tool automatically on the build machine (see host generators below).
- `gen_unifont`: replaces the former Python generator with `cmd/gen_unifont.c`.
  `gen_unifont FONT.hex.gz COMBINING.txt OUT.c` writes the overlays' glyph table from GNU Unifont, matching the Python 3.15 reference `OUT.c` byte for byte.
  The gzip is read by zlib; the upper case and the NFD decompositions come from GNU libunistring (`u16_toupper` with no language, `u16_normalize`), so the upper-case pairs and decompositions follow libunistring's Unicode version (17.0 with libunistring 1.4.2, the same as Python 3.15's).
  Windows' own data gives fewer pairs: its NLS calls lack 73 and add 27, its ICU 72.1 (Unicode 15.1) lacks 7.
  A failure is one line on stderr and exit code 1, where the Python prints a traceback.
  SDL port builds compile and run the C tool automatically on the build machine (see host generators below).
- `make_filter_sheet --out PATH [--cols N] [--tile-w N] [--tile-h N] [--box X0,Y0,X1,Y1] LABEL=PATH ...` builds RGB PNG sheets from 24- or 32-bit BMP captures.
  Its decoded pixels match the Python reference.
  Compressed PNG bytes can differ across zlib builds.
- `sprite_export --dat PLxx_DAT.BIN (--spr N[,N...|A-B] | --anim GROUP:ANIM) --out DIR [--color N] [--scale K] [--grid N] [--codes]` writes one PNG per sprite of a character file (`spr_<hex>.png`, and a scaled copy with `--scale`).
  With `--rotate-poly`, `--pivot`, `--angle` and `--rot-mode nearest|rotsprite|both` it also cuts the polygon out of the sprite, turns it around the pivot and draws it back (`lib/pl_spr_rot.c`), without blending colours; `--poly-preview` draws the polygon and pivot instead.
  `--codes` also writes `spr_<hex>.txt`, the picture as text: one character per pixel (`.` transparent, a hex digit the colour index, `:` a pixel of another palette line), one grid per palette line, with the coordinates along the top and the left.
  `sprite_export --dat PLxx_DAT.BIN --recipe FILE --out DIR [--spr ...] [--color N] [--scale K] [--grid N] [--codes]` shows the sprites a recipe adds instead (numbered from its `base_sprites` on), made in memory without writing the character file,
  with the grid and the text numbered in the coordinates the recipe's steps use.
  It has no Python original.
- `sprite_import --dat IN --out OUT --recipe FILE [--verify]` adds new sprites to a character file.
  The recipe is a tracked text file per character (`data/sprites/char_XX.txt`, format in `docs/SPRITE_TOOLS.md`) with one item per new sprite, in palette indices so every costume colour follows.
  A `sprite SOURCE ANGLE MODE PIVOT POLYGON` line is an original sprite with one polygon turned as `sprite_export` turns it.
  An `image FILE X,Y [flip] [bank=N] [colors=RRGGBB,...] [map=RRGGBB:I,...] [alt=MASK.png]` line makes a sprite from a PNG file (read by `lib/png_read.c`, relative to the recipe file's folder; its opaque pixels become palette codes by `map=`, then `colors=`,
  then a search of palette line `bank` at costume colour 0, and a colour the line has at two indices takes the lower, or the higher where the `alt=` mask PNG is opaque; a colour that maps to nothing is an error naming the pixel; `flip` mirrors the picture and its origin).
  A `compose BASE` block, closed by `end`, starts from the picture of the sprite `BASE` (an original sprite, or an earlier item of the recipe such as an `image` item, in that item's own pixel grid) and takes it through steps:
  `turn ANGLE MODE PIVOT POLYGON`, `move POLYGON DX,DY`, `erase POLYGON`, `stripes PERIOD RESIDUES` (the pixel columns whose x modulo PERIOD is one of the digits RESIDUES go), `paste SOURCE ANGLE MODE PIVOT POLYGON X,Y` (a part of an original sprite or of a sprite an earlier item makes),
  `row X,Y CHARS` (pixels set by hand: `.` leaves one, `0` clears it, `1` to `f` sets that colour index), `bank N` (the palette line of the rows after it) and `origin X,Y`;
  the words `behind`, `flip` and `only=DIGITS` after a step draw the part only on empty pixels, mirror a pasted part, and take only the pixels of those colour indices.
  The recipe, the build of the new parts 0 and 1 and the `--verify` checks are in `lib/pl_spr_import.c`, the pictures of the items in `lib/pl_spr_compose.c` (`char_dat_build` calls them too);
  the cells are cut into 8, 16 and 32 dot squares and packed by `lib/pl_spr_pack.c` (the packer of the cells' LZ, which the game's `lz_unpack` reads), and `pl_dat_assemble` writes the file with parts 0 and 1 grown and the other parts as they were.
  Old sprite and cell numbers do not change, a second run gives the same file,
  and `--verify` compares every new sprite with the turned picture (the sprite of a `compose` block or an `image` line with the item made again from the input file and its PNG, palette line and colour index per pixel) and every old sprite with the original file.
  It has no Python original.
- `char_dat_build --char XX [--root DIR] [--disc DIR] [--check]` builds a character's `PLxx_DAT.BIN` (`XX` is the id in hex) from the sources, which until now only the move editor's save did, in `lib/pl_dat_build.c`:
  parts 5 to 8 are compiled from `data/char_XX.c` and its companions with the same calls and arguments as the editor's save (`c_data_load_character`, then `c_data_compile_char_bin`, `_frame_box_bin`, `_hit_box_bin` and `_hit_data_bin` with 128 rows),
  parts 0 and 1 come from the sprite recipe `data/sprites/char_XX.txt` when it exists (as `sprite_import` makes them) and stay as they are when it does not, and every other part is the file's own.
  `--root` defaults to the repository found from the current folder upward and `--disc` to `ROOT/ports/build-dist/disc`.
  The file is written only when the result differs from it, through a temporary file and a rename (so a hard link to the old file keeps the old bytes), and one line says "up to date" or which parts changed, with their old and new sizes.
  `--check` never writes and exits with status 1 when the file is out of date.
  It has no Python original.
- `state_list_check [--root DIR] [--syms FILE] [--max-unlisted BYTES]` checks GekkoNet's state list (`ports/port/naomi/state_min.c` and the supplement `state_mod.c`) against the port build's `gen/dc/state_syms.txt`:
  it prints the 20 largest bss variables that no line names, and exits 1 when a supplement line names nothing in the build (or names what `state_min.c` or an earlier line names), or when the unlisted bss passes `--max-unlisted` (the constant `MAX_UNLISTED` of the program, 3,200,000 now).
  The port's install runs it.
  It has no Python original.
- `shot_coverage [--out DIR] [ID ...]` measures how well the move runner knows where a move's shots are.
  It builds the preview of every editor move of each character (`ID` in hex; without one, every character but Abyss, `18`, `19` and `1a`) and writes `DIR/shot_coverage_<id>.txt`, one tab-separated record per line:
  `M` a modeled move with at least one shot (category, label, input, total, tail, shots, where the shots' positions come from: `anchored`, `differs` or `plain`, and the reason, `-` when none),
  `S` one line per shot under its move (stem, set routine, first and last preview tick, ticks alive, ticks with x, y and both known, how it ended: `freed`, `left_screen`, `lost`, `cut` or `open`, and the reason of a lost one),
  `U` a move that is not modeled and has a state played by an effect (category, label, input, status, reason),
  and last the `T` line of the character's totals (modeled moves, moves with shots, unmodeled moves with an effect, shots, ticks alive, ticks with both known, the five endings, then the moves `anchored`, the moves where the anchored run `differs`, and the shot ticks with x known).
  Each `T` line, with the id in front, goes to standard output and to `DIR/summary.txt`.
  `DIR` defaults to `tools/c/build/shot_coverage`.
  The tracks come from `MovePreview.shots` (the runner records one per shot work in preview runs, and steps the shots alone for up to 600 ticks after the move ends).
  For a move whose ordinary run has shots and does not know the fighter's x, the preview runs the move a second time with the fighter at its round-start x (`preview_anchor_start`) and takes the shots,
  the fighter's positions and the tail from that run when it plays the same move (equal total, states, ticks and freeze ticks):
  `anchored`; when it fails or plays another move the ordinary run's are kept: `differs`, with the reason (`total differs`, `states differ`, `ticks differ`, `freeze ticks differ` or the run's own failure);
  otherwise `plain` (`x known`, or the runner did not anchor: `x held`, `no facing`, `x unknowable`).
  It has no Python original.
  One exception:
  when the second run followed a shot that sets the fighter's own animation and the ordinary run did not (`RrRoutineRun.shot_anim`), the whole preview (fighter, shots and tail) is the second run's, `anchored` with the reason `a shot sets the fighter's animation`,
  as the round-start x is the preview's premise:
  Royal Flush, whose shower cuts the fighter's hold to `cg_ctr` 8 (src/shl28_00.c:926-928) and whose ordinary run loses the type-8 cards on the camera's x first.
- `hit_audit [--root DIR] [ID ...]` lists what decides a hit's outcome outside its hit row, found in the game's source by its shape and not from a list of moves (`lib/hit_audit.h`).
  Four kinds:
  `code`,
  a character's own code that writes one of the opponent's reaction fields (`ukemi_flag`, `recover_ng_flag`, `dm_no`, `dm_dir`, `dm_lv`, `recover_timer`, `dm_recover_time`, `dm_down_time`, `down_hit_flag`, `down_lift_flag`, `fly_screen_flag`) through a pointer that is not the function's own work;
  `attribute`, code that gives the attack an `ATR_*` attribute or `ATCK_DIR`; `table`, a row of any table in `src/` whose row type starts with `pl_type` and `atck_no`; `engine`, a line outside the character's own files that names one of its hit rows (`plXX_at_name`).
  With ids (hex) it prints each finding of those characters with its file and line, the hit rows its function family sets and the states that family plays; without one, a count per character (Abyss left out).
  A code or attribute finding is tied to a move through its function family: the function, the functions that dispatch to it (three levels up, a dispatcher of more than 12 functions left out) and what those reach (a function more than 4 others share left out).
  The move editor shows the same findings for the hit row on show ("Also Decided Outside This Hit Row", Knockback & Bounce tab), with what an opponent in the air or lying down takes from the reaction (`dm_tbl`, `src/pl_dmg.c`).
  It reads the source only: it does not run the game, so it says where an outcome can be decided, not what the outcome is.
  It has no Python original.
  The move list's builder takes the rule tables from it:
  `hit_audit_table_effect` says by a table's name what its rows do to a hit (`soft_down_rules`: the launch without the air recovery; `hard_down_rules`: the bounce ends in a hard knockdown; the others nothing a move list shows, or a table the builder reads itself as the move editor does:
  `bounce_rules`, `air_hit_rules` and `ground_hit_rules`, through `c_data_parse_bounce_rules`),
  and `gen_build_page` and `gen_build_refill` (`lib/gen_build_rows.c`) put the resulting reactions in use (`frame_data_reactions_use`, `lib/frame_data.h`) while they build rows, so the on-hit column,
  the assist details and the properties are what the game makes of the hit on a standing opponent and not only its hit row:
  a bounce that needs no airborne opponent, and a row of `soft_down_rules`, read `KD`; with a row of `hard_down_rules` the bounce reads `HKD`;
  a knockdown of `ground_hit_rules` reads `KD` or, hard, `HKD` where the hit's reaction ends lying down,
  for the row's version (`c_data_ground_down`; the reactions in use hold the light version's in `dm` and the heavy one's in `dm_heavy`, and `frame_data_reactions_version` says which a row is built with);
  a knockdown that `air_hit_rules` gives against an airborne opponent is the property `Soft KD vs Air` or `Hard KD vs Air` of the row's version.
  The version is the row's own level or, without one, the one its input's last button gives (`row_rule_level`, `lib/gen_build_rows.c`: LP, LK, MP and MK light, HP and HK heavy, as the game sets `atck_level`), so a normal reads its button's rule.
  A row whose input names no single button reads the light rule on hit and names both in its properties where they differ (`Hard KD (H)`).
  The move editor edits both tables in its Knockback & Bounce tab ("Against an Airborne Opponent", "Against a Grounded Opponent"; `editor/app_hit_data.c`), and `c_data_save_bounce_rules` writes each between its two marks in `src/pl_bounce.c`.
  A bounce that only an opponent in the air takes (`need_air`) is the property `Ground Bounce vs Air` or `Wall Bounce vs Air`.
  A rule table found in the source that the list in `lib/hit_audit.c` does not name is `HA_EFFECT_UNKNOWN`, and the suite `hit_audit` fails until the list says what it does.
  The audit's scan of `src/` is not noted in the input logs; `hit_audit_note_inputs` notes the files that hold a table with an effect and the character's header of row names, so a page's stamp depends on those and not on every source file.
  `hit_audit_shared(root)` keeps one audit per root for the process and reads it again when a file that held a rule table has changed.
  `hit_audit_pds_conflicts` names every hit row that PDS counts (a non-hyper row outside the `pds_rules` exemption list) while the move's own code writes what PDS takes from a hit (`ukemi_flag`, `recover_ng_flag`, `recover_timer`, `dm_recover_time`, `dm_no`):
  such a write comes after the hit and puts the property back, so PDS cannot take it.
  The program prints these after its counts and exits with 1 when there is one, the editor's readout shows the line for the hit row on show, and the suite `hit_audit` fails on any outside reviewed scripted catches and holds.
  The 20 move-code writes of that day were reviewed on 2026-12-14:
  Wolverine's and Bone Wolverine's Weapon X, Captain America's Final Justice (3), Shuma-Gorath's catches (4), Captain Commando's Captain Storm, Blackheart's demon hold (4) and Akuma's hold of the air Messatsu Gou Rasen and his follow-up's take-over (3) are scripted catches,
  holds and finishes that the player cannot cancel and that are not a hit's properties:
  they stay in code.
  Hayato's write (`chain08_atck`, the stock game's: the ground recovery of an opponent his chained knock away had sent off, taken each frame while the chain's next attack ran) became a rule on the user's word the same day:
  hit row `0x4a` is a hard knockdown in `ground_hit_rules` and `air_hit_rules`, and the write is gone.
- `decl_audit [--root DIR] [--all]` lists the functions that two files of the game's source declare differently (`lib/decl_audit.h`).
  The game is compiled with `-std=gnu89 -w`, so a prototype that disagrees with its definition is never reported and the call is compiled with the wrong argument or return type.
  It reads each module as the DC program builds it (`src/*.c` without the files `src/dc` replaces, and `src/dc/*.c` without `strt2.c`; the edits of `board_reads.tsv`, `arg_order.tsv` and `unset_locals.tsv` whose routine is `-` applied), the headers of `include`, `src` and `src/dc`,
  and the port's `port_prefix.h` and `naomi_host.h`, with `TARGET_DC`, `HOST_PORT` and `BUILD_DATE=20000529` defined.
  It takes the prototypes, `extern` lines and definitions at file scope, drops the parameter names,
  and compares the types as the build sees them (`Sint8`, `Uint8`, ... and the plain types by width and sign, `int` and `long` as one, `const` ignored, every pointer one type, `()` matches any parameter list, a declaration that returns `void` agrees with any return).
  A non-static function is compared across every file with its definition, or with the first declaration when it has none; a static one only inside its own file.
  A declaration it cannot read (a function pointer, a macro that makes a function) is left out.
  The allow-list in `lib/decl_audit.c` holds the 23 known differences with their reasons (19 are Capcom's own, 2 are `pl_sub.h`'s paired prototypes that a module selects with a macro, 2 are the wrappers' renames):
  a difference outside it, an edit row that does not find its text, and an allow-list row that no difference matches any more are failures (exit code 1), so the list shrinks with the code.
  The results (each failure; with `--all`, the allowed ones with their reason; the counts) come first and are the same on every run; the run metadata (folder, files read, time) follows.
  The suite `decl_audit` seeds a mismatch into a tree of its own and runs the tool's library on the game's tree (about 1.5 s: not in the fast tier).
  It has no Python original.
- `rule_rows_dump --out DIR [--root DIR]` writes what the tools read of the mod's 17 rule tables (`cancel_rules`, `nml_cancel_rules`, `rbeat_chain_len`, `rbeat_rules`, `chain_off_rules`, `nml_from_rules`, `rbeat_cmd_nmls`, `bounce_rules`, `launch_rules`, `hard_down_rules`, `soft_down_rules`,
  `air_hit_rules`, `ground_hit_rules`, `catch_bounce_rules`, `pds_rules`, `pds_move_opts`, `pds_exempt_installs`) into a folder (`lib/rule_rows.h`):
  one file `NAME.txt` per table (its rows as the compiler sees them: the file with its `#include "rules/NAME.h"` lines spliced in, comments cut, white space collapsed, one row a line, the sentinel included) and one `reader_NAME.txt` per reader that returns rows (`c_data`'s cancel, reverse beat, chain,
  From, bounce and PDS parsers, `rbeat_chain_len` through `c_data_parse_rbeat_default`, `nml_cancels_read_rules`, `hit_audit`'s table items).
  It is the proof of the move of the tables' rows into `src/rules/` (item C1): the dump of the tree before and after must be equal, file by file.
  The suite `rule_rows_dump` (in the fast tier) dumps the repository's tree, checks that each of the 17 tables is found and that a table read through its include is the same as one written in place,
  and with `MVC2_RULE_ROWS_BASELINE=DIR` (a folder from an earlier run of the tool) compares every file with it and names each one that differs;
  it ends with its results, then its run metadata.
  `rule_rows_dump --dups [--root DIR]` is the same-key check (`rule_rows_dups`):
  in a table where the first row that matches decides (`rbeat_rules`, `rbeat_cmd_nmls`, `bounce_rules`, `launch_rules`, `hard_down_rules`, `air_hit_rules`, `ground_hit_rules`, `catch_bounce_rules`, `pds_move_opts`) two rows with the same key leave the second dead,
  and a union merge of two branches' rows keeps both;
  `rbeat_chain_len` is indexed by `pl_type`, so each of its rows must carry its own type in hex at the start of its comment.
  It lists each finding and exits with code 1 when there is one.
  `rbeat_cmd_nmls` rows of one group (Anakaris's j.1K and j.3K) are one move reached twice and are not findings.
  The suite `rule_keys` (fast tier) runs it on the repository's tables (none allowed) and on scratch roots built to hold each kind of finding.
 Akuma's two writes in `kuujin_hard_down` repeated the row of `air_hit_rules` and would have undone a PDS step:
 they are gone since the same day, after the measurement against an airborne dummy read `HKD` for `j236LK` with them and again without them (the function still stops the dive's loop from hitting again).

- `gen_build_timing`: the timing half of `tools/gen_movelists.py` (`disp_name` through `fill_timing`, lines 211 to 1326) in `lib/gen_build_timing.c` and `gen_build_timing2.c`, with `gen_build_timing.h` the interface the rows half calls.
  It holds:
  - the code readers (`init_step_of`, `flash_call_of`, `end_entered_of`, `effect_steps_of`, `spawn_hint_for`, `shot_hit_of`, `shot_atck_no_of`);
  - `busy_timer`, `loops` and their checks, `super_freeze_ticks`, the hit-row readers and `routine_run_of`;
  - Rule A and Rule B of the advantage (`leave_kind`, `stop_gain_rule`, `run_timed_advantage`);
  - `fill_timing`.

  Equal to the Python on the replay of every `fill_timing` call of the generator's page build (59 characters, 2,199 calls, the whole row after each call and the log lines it adds).
  The routine runs use the full hooks (core, float, effects).
- `mod_version`: the former `tools/version.py` (deleted after `bd9d7e3`), the mod's version `v0.A.B.C.D` in `VERSION` (read with the Python's check of the form and its `repr` in the message, show, the four bumps, `tag`).
  `mod_version_tag` runs git only when `ROOT/.git` exists and `git rev-parse --show-toplevel` reports ROOT itself, so git never acts on a parent repository, and git runs without `GIT_DIR`, `GIT_WORK_TREE`, `GIT_COMMON_DIR`,
  `GIT_INDEX_FILE` and `GIT_OBJECT_DIRECTORY` (stricter than the Python, which passes them on). git is started with `CreateProcessA` and `CREATE_NO_WINDOW`.
- `move_catalog` part 2: `move_catalog_derive.c`, `move_catalog_build.c` and `move_catalog_ovr.c` (declared at the end of `move_catalog.h`) port the second half of `move_catalog.py`, from `_derive_move` to the end:
  deriving a move, stances and variable counters, naming, forms, `build_catalog`, and the override files (`load_overrides`, `save_overrides`, `dump_overrides`, `apply_overrides`).
  The retained comparison printers are in `tests/fixtures/dump_catalog2.c` and its header.
  A move gives versions by strength when its own routines read `atck_level` or `atck_pk`;
  a move whose strength only a shot it starts reads (the walk follows only `shlXX_YY..._set(...)` spawns) gets them from its override `"strength_versions": true`,
  which `build_catalog` passes to `move_catalog_derive_move` (Blackheart's Inferno: its fiends gather 160 px ahead for LP and at the target's x for HP, `src/shl35_03.c:147-155`).
- `filter_weights`: the former `ports/port/tools/gen_filter_weights.py` (deleted after `bd9d7e3`), which reads the weights of the ArtCNN and NNEDI3 upscalers from the shader files in `ports/port/render/` and writes `rd_gpu_weights.h`.
  The program is `gen_filter_weights [--verify] [--root ROOT] [--out OUT]`.
- `frame_data`: `frame_data.h` and `frame_data_load.c`, the loader half of `move_editor/frame_data.py` (`PL??_DAT.BIN` Part 5 and the source path, flat rows, `frame_duration`, `frame_is_active`).
  Public names start with `frame_data_`, private ones with `fd_`.
  `frame_data_timing.c`,
  `frame_data_adv.c` and `frame_data_assist.c` port the calculator half of `move_editor/frame_data.py` up to `assist_type_names` (the timing of a sequence, the move chain and invulnerability, code defense, the hit stop gain, the advantage, the properties, the assists, the timers and the move names);
  `frame_data_move.c` ports `compute_move_timing` (with `SpawnHint`, `_flash_match` and `_flash_tick`); the command normals are in `frame_data_cmd`.
- `calc_core`: what every module of the frame-data calculator shares: interned names, an arena, maps and sets that keep insertion order as Python's do, and the tagged value `CalcVal`.
- `code_timing`: `move_editor/code_timing.py`.
  The reader (`code_timing_parse.c`: the preprocessor on build constants, the statement parser, the tree cache, parameters and local tables; `code_timing_eval.c`: `evaluate`, `_number`, `parse_defines` and the text helpers),
  the path runner (`code_timing_interp.c`: the states, the interpreter and the repo index behind `_repo_touches`, read under `calc_root()`) and the answers (`code_timing_answers.c`: `init_step`, `handover_by_end`, `bumps_on_end`, `effect_init_step`, `spawn_flag`).
  `code_timing_priv.h` holds the names the module's files share.
  A caller sets `calc_root_set` before an answer, and clears the caches with `code_timing_reader_caches_clear()` before it frees the `CFunc`s.
  `tests/test_code_timing.c` also holds the cases of `test_code_timing.py` that read the helpers of `code_timing_priv.h` (`_RepoIndex`, `_repo_touches`, `_work_entries`) or the interpreter (`ct_interp_steps`, `ct_interp_refine`, an index of hand-given definitions through `ct_repo_index_add`),
  and EveryInitTests' sweep of every `*_init` of `src/s_pl*.c`.
  `ct_test_set_work_entries_unsupported` is a test switch: no program sets it.
- `sha256`: SHA-256 of a buffer, a stream and a file, equal to `hashlib`.
  It uses Windows CNG (`bcrypt`) on Windows and OpenSSL Crypto on non-Windows hosts for the standalone patch API generator.
- `proc`:
  one hidden child process (`CreateProcessW`, `CREATE_NO_WINDOW`, standard input from `NUL`) with both outputs captured, an optional environment, directory,
  timeout and show-window value (`use_show_window`, `show_window`, e.g. 7 for `SW_SHOWMINNOACTIVE`) and a callback that gets each chunk of output as it is read (`on_output`);
  `list2cmdline` and the text mode of `subprocess`.
- `backup_git`: `backup_git.py`: the move editor's backups (`BackupManager`), its git helper (`GitManager`) and `rebuild_pc_port`.
  A character's default backup (the original baseline and a snapshot made without a list of files: `backup_git_default_char_files`) holds the files of its `PLxx_DAT.BIN`, its four data files,
  `src/s_plXX.c` and the four game source files of the rule tables (`src_files[]` of `lib/src_regions.h`: `src/pl_act.c`, `src/pl_bounce.c`, `src/pl_com.c`, `src/pl_pds.c`; the Python's list ended at `pl_bounce.c`), those that exist;
  a restore of that backup puts all of them back.
  Every git call drops the `GIT_DIR` family from its environment, and `commit_files` commits only at the top level of the root's own repository; `backup_git.h` lists these and the other differences.
  `tests/backup_git_cases.inc` holds the Python's results of the comparison's 257 steps.
  Its tests work only on scratch roots under the temp directory.
  The program is `backup_tool --root DIR [--time "YYYY-mm-dd HH:MM:SS"] original|snapshot|list|restore|isrepo|status|diff|log|groups|commit|rebuild ...`.
  `backup_git_rebuild_pc_port_lines` runs the same rebuild and hands each line of cmake's output to a callback while it runs (the move editor's Rebuild EXE puts them in its Output pane);
  `backup_git_rebuild_pc_port_hooked` adds a phase callback (before `cmake --build` and before `cmake --install`) and a stop question asked while `cmake --build` runs, which ends its process tree (`ProcOptions.should_stop` of `lib/proc.c`) and gives `*cancelled`; the install is never stopped.
- `field_bits`: `tools/move_editor/field_bits.py`, the bit helpers of the editor's form handlers (`merge_bits`, `choice_label` over a constants table, the `catch_box2` lift word and `lift_note`).
  `tests/test_field_bits.c` holds the five cases of `test_field_bits.py`.
- `src_patch`: `tools/move_editor/src_patch.py`, the writers that change one gameplay constant in the game's C source and nothing else of the file.
  They are `set_assist` / `set_unison` (with the twin routine `plXX_sp_zero` / `plXX_sp_gattai` in the same write), `set_counter`, `set_entry_offset` (`change_in_ofs_tbl`), `set_assist_type` (`sel_glow_step_tbl`) and `set_timer_frames` (a `Timer_Gauge_Set` length, hex kept as hex).
  Each returns the files it wrote, or false with the `SrcPatchError` text of the Python; where it differs from the Python (the texts of read and write failures, ASCII-only name checks, a missing `sel_light.c`) is listed in `src_patch.h`.
  The suite `src_patch` holds the 47 cases of `test_src_patch.py` (OverridesTests on `move_catalog`'s override files), all on copies under `test_tmp()`.
- `char_props`: `tools/move_editor/char_props.py`, a character's movement and body properties in the game's C source:
  the per-character tables of `src/chrmove.c` and `src/chrdef.c` (with names, units, scales, read sites and descriptions), the jumps stepped in float32, and the literal speeds and frames of the character's dash, own air dash, Morrigan's and Ken's air dash tables and Sentinel's flight;
  the writers `set_property`, `set_constant` and `apply_change` change one number through `src_patch`'s file helpers.
  A failure is false with the Python's exception class and text in a `SrcPatchErr`; where it differs from the Python is listed in `char_props.h`.
  The suite `char_props` holds 13 of the 15 cases of `test_char_props.py` and the case of `test_copied_tables.py`, on copies under `test_tmp()`; of the two others, the stage case is in the suite `src_stage` and the last needs a headless run of the port.
- `nml_cancels`: `tools/move_editor/nml_cancels.py`, the per-move normal-into-normal cancel rules in the `NML_CANCEL_RULES_BEGIN` / `NML_CANCEL_RULES_END` region of `src/pl_com.c`:
  `read_rules` and `set_rules` (which replaces one character's rows and keeps every other row as it is, CRLF and the `0xff` terminator included; `apply_change` is the `SrcOp("nml", ...)` of `src_stage`), `format_rule` (which refuses a comment the region cannot hold, as `c_data_comment_problem` says),
  a character's `normals` (the eighteen plain ones and the command normals of `frame_data_cmd`, each with its direction classes and the records it runs), `expand_sources`, `names_for` / `rules_from_names` and `warnings`.
  A failure is false with the Python's exception class and text in a `SrcPatchErr`;
  where it differs from the Python (bytes, not Unicode, for strip and the patterns; the texts of read and write failures; a NUL byte stops the program; the move names are read from the given root, so a root without every `include/plXX_def.h` stops the program) is listed in `nml_cancels.h`.
  The suite `nml_cancels` holds 22 of the 28 cases of `test_nml_cancels.py`, on copies under `test_tmp()`; the six StageTests are in the suite `src_stage`.
- `shot_props`: a shot file's speed assignments (`ew->spd.x`, `ew->spd.y` in `src/shlXX_YY.c` and `src/plsXX_YY.c`), each called a number, a table or computed (the Projectiles tab's Speed part);
  the ones that are one plain literal are named by their function and their place among its assignments of the axis,
  and `shot_props_set_speed` writes a new value into one through `src_patch`'s file helpers (only the sign and the number change; a value equal to the literal's keeps its text, another keeps its form: an integer while whole, a float with the literal's count of decimals and its f),
  refusing a literal whose value is not the one read, with the file and the line.
  The suite `shot_props` runs every literal of the cast's 351 shot files (Abyss left out) to another value and back on copies, byte equal afterwards, and prints the counts per file (148 files have at least one literal; 859 literal lines, 118 other numbers, 6 tables, 1412 computed).
- `src_stage`:
  `tools/move_editor/src_stage.py`,
  the editor's source edits (assist moves and levels, team hypers, counters, entry offsets, assist types, timer lengths, character properties and constants, normal cancel rules, and, beyond the Python, the literal speeds of shot files:
  a "shot" op through `shot_props`) staged as ops on a private mirror of the character's source files (its shot files `src/shlXX_*.c` and `src/plsXX_*.c` too: `src_stage_files_at`) in the temp folder until Save.
  The readers show the mirror's values; `preflight` replays the ops on a fresh copy, `backup_files` lists the real files a commit writes, and `commit` replays the ops on the real source with the writers of `src_patch`, `char_props` and `nml_cancels`.
  A failed `reset` keeps the staged ops.
  The stage files and the character's own header are copied by `CopyFileA` (the copies are plain files: read-only, hidden and system are cleared), each source file's size and write time is noted when it is copied (`SrcStageStamp`), each copy's write time is set to the time of the copy (`touch_now`),
  and the stamp records that copy time;
  the remaining non-stage `include/plXX_def.h` headers (read-only: neither the stage writers nor Save/Test in Game write or copy onto them) are hardlinked via `CreateHardLinkA` when on the same NTFS volume and the source is plain (keeping the source's write time untouched;
  `linked` is set in `SrcStageStamp`, and `util_write_bytes` breaks multi-link files via temp + `MoveFileExA(..., MOVEFILE_REPLACE_EXISTING)` before writing so repo files stay untouched),
  falling back to `CopyFileA` across volumes or non-plain attributes.
  `src_stage_open` is timed in the sub-spans `stage.mkdir`, `stage.list`, `stage.copy` (and the line `stage.copy.files=N.bytes=M.links=K`) and `stage.discard` (`src_stage_close`: the rename to trash; the removal is the worker's and is not timed).
  After it clears the readers' caches for the mirror (`char_props_forget_root`, `frame_data_clear_source_caches`), `src_stage_close` forgets the thread's first-read states of the mirror's files (`input_log_forget_prefix`):
  every open makes a new folder, so without it each reload (Ctrl+R) would leave its paths in the table; the states of the repository's files stay, and `src_stage_park` forgets none (a parked mirror is read again).
  `test_closing_a_stage_forgets_its_mirror_states` opens, reads and closes a stage five times and checks that the table grows while the stage is open and is back to its size after each close, and that a repository file edited afterwards is still noted with its first-read state.
  A stage with no staged op can be parked (`src_stage_park`: the readers' caches for its folder go, as at a close) and used again (`src_stage_reuse`:
  true when every file the copy listed has the size and write time it had and its mirror copy is there with that size and the write time the stamp recorded for the copy (so a mirror file written again is not current), and no op is staged;
  `nav_open_stage` also requires the stage's root and character to be the load's; the readers' caches are emptied as at an open; `src_stage_files_copied` counts the files copied by the process, for the tests).
  The editor does this for a kept character (`nav_open_stage`, `app_load_char`): a switch back that is taken from the store costs the stat of about 140 files (`nav_read.stage` 6 ms against 100 ms for the copy of 72 files, 0.8 MB, that a first load makes).
  Where it differs from the Python is listed in `src_stage.h`: above all, the mirror also holds every `include/plXX_def.h`, because the C move names are read under the root they are given.
  `frame_data_timer_source_files` gives it the names of a character's timer sources.
  The suite `src_stage` holds the stage cases of `test_char_props.py`, `test_frame_data.py`, `test_editor.py` and `test_nml_cancels.py` that need no Tk, and checks the normals of `nml_cancels` on a mirror against the real root,
  the reuse of a parked stage (only while every source and mirror file is as the copy left it) and the sweep (an orphan and a trash folder are removed, a stage's own mirror and other folders are not, folders younger than the age are not; a folder of the older prefix, `mvc2_src_pl*`, is never taken,
  new or dated 1981; a helper process of the test exe holds a stage, the sweep spares it, and after the helper is killed a sweep (tried for up to 2 s) removes it, another helper checks that exit waits for 40 mirrors to be removed, a mirror held open without delete sharing keeps its name, emptied,
  until closed, a junction inside an orphan or named like a mirror is not followed, and copied files get the copy's write time).
  - Omega Red's Character workspace has a **Carbonadium Coil** group for the four integer drain amounts in `src/shl30_01.c:shl30_01_dm`: health restored (1), victim health lost (2), meter gained (1), victim meter lost (2), per drain event.
    The source uses punch for health and kick for meter; the values are shared by the ground and air held-opponent drain routine.
    The team_type 8 assist auto-throws rather than entering that drain loop (s_pl30.c:coil_hold/coil_act).
    Health fields accept 0..144 internal units (one full health bar); meter fields accept 0..72 before the optional Dreamcast double-gauge rule.
    All engine arguments are Sint16, but gauge_add performs only one carry/borrow of 144; the 72 cap preserves a legal gauge remainder even when doubled.
    This is a conservative gameplay-safe editor limit, not the storage type maximum.
    The sign of each source argument is retained.
    An unrecognized drain routine is read-only.
    Edits are staged with Undo/Redo; Save writes the source file with the usual backup, and Rebuild EXE is required.
    The game's health cap, recoverable health, and gauge rules still apply; these numbers do not set drain frequency, and `move_preview_build_coil` (`routine_run_coil.c`) consumes staged `coil:*` amounts when running the Carbonadium Coil capture preview.
- `override_edit`: `tools/move_editor/override_edit.py`, where each kind of move (normal, command normal, special, hyper, throw, combo, assist, follow-up) keeps its name, properties and measure hints in `move_overrides/char_XX.json`, and the edits of that JSON in memory:
  `describe`, `set_field` (an emptied entry is pruned), `get_traits`, `set_traits` and `traits_text`.
  A refused edit is false with the Python's `ValueError` text.
  Where it differs from the Python is listed in `override_edit.h` (a malformed override file stops the program; text is matched as bytes; a NUL byte cuts a string).
  The suite `override_edit` holds the five cases of `OverrideEditTests` (`test_editor.py`) on moves written out as literals; their checks that rebuild the moves after a write wait for `editor_data`.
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
- `keymap`: `tools/move_editor/keymap.py`, the move editor's keyboard shortcuts as one table, with no Tk:
  the keys with their Tk sequences, menu text, scope and the widget classes that keep a key (`keymap_applies`), a sequence as a person writes it (`keymap_seq_text`), a key's sequence for a keysym (`keymap_seq_for`), the clashes between sequences and the groups of the F1 sheet.
  `keymap_clashes` and `keymap_sheet` take the table as an argument, a clash is one line (`scope seq: id id`, in the order the sequences first appear), a sheet row points to its key in that table, and a NULL id or keysym stands for the Python's `None`.
  The suite `keymap` holds the cases of `test_keyboard2.py` that need no window (`seq_text`, the clashes, the sheet's groups); the cases on handlers, bindings and menus drive the editor's window and come with it.
- `session`: `tools/move_editor/session.py`, what the move editor keeps between runs and how it meets the display, with no Tk:
  the state file read and cleaned (`session_load_state`, `session_clean_state`: a missing, damaged or foreign file remembers nothing, a value of the wrong type is dropped), saved through a temp file and a rename (`session_save_state`),
  DPI awareness asked of Windows before the first window (`session_enable_dpi_awareness`), the Tk scaling kept in range (`session_sane_scaling`, `session_dpi_factor`), a remembered window moved back on the screen (`session_fit_geometry`) and the old inspector tab names (`session_inspector_tab_name`).
  `session.h` lists where it differs from the Python:
  a state file with a number beyond int64 or a lone surrogate escape remembers nothing, a string that is not valid UTF-8 is dropped, the temp file carries the process id, `session_default_path` takes the repository root, paths are ANSI, and the DPI calls are loaded by their full System32 path.
  The suite `session` holds SessionTests of `test_keyboard2.py` and the `clean_state` cases of Polish14Tests (`test_polish14.py`); the DPI case runs on fakes.
- `state_groups`: `state_groups.py`, the rows of the editor's Action / State dropdown (`group_actions`, `ternary_links`, the name table `STATE_NAMES`) and the move tree (`_Builder`, `build_move_tree`, `MoveTree`).
  `build_move_tree` takes the movelist rows (`SgEditorMove`, the 8 fields `_Builder` reads), the throw specs, the throw kinds and the chains as arguments: the editor supplies them through `editor_data` and `frame_data`.
  The sets `MoveTree.anims()` and `hit_rows()` come back sorted.
  `state_groups_branch.c` (new C, no Python behind it) splits a move entry into its Ground and Air branches from the catalog's stances and the move's `{ X, jX }` jump table (`state_groups_split_branches`).
- `art_gdip`: the two art programs on Windows GDI+ (`gdiplus`, linked in `CMakeLists.txt`), the C ports of the former `tools/dm0c_netplay_art.ps1` and `tools/sel_label_art.ps1` (both deleted after `8441df9`): `dm0c_netplay_art` (`art_gdip_dm0c_netplay`) and `sel_label_art` (`art_gdip_sel_label`).
  Each System.Drawing call of the former scripts goes to the flat GDI+ function .NET calls, with .NET's arguments; GDI+ starts as .NET 11 starts it (`GdiplusStartupInputEx`, version 2).
  The programs are `dm0c_netplay_art [--disc-dir DIR] [--preview FILE] [--root DIR] [--out FILE]` and `sel_label_art [--preview FILE] [--root DIR] [--out FILE] [--header FILE]`; their files are equal, byte for byte, to what the former scripts wrote with pwsh 7.7 on .NET 11.
  `tests/test_art.c` compares them with the tracked files and skips without Arial or the disc files.
- `flash_call`: `move_editor/flash_call.py`.
  This is the routine call that starts a hyper's super freeze (`flash_call_find`, with `flash_call_why_none`).
  It stands on `code_timing` and `csrc`.
- `shot_hit`: `move_editor/shot_hit.py`.
  `shot_hit.c` holds the shot family, `shot_owner_stop`, `shot_atck_no`, `shot_rearm` and `ShotHit`; `shot_hit_reg.c` holds `_RegInterp` (code_timing's path runner with the overrides of `CtInterpHooks`) and `shot_register_lag`; `shot_hit_priv.h` holds the names the two files share.
  A caller sets `calc_root_set` before an answer.
  `tests/test_shot_hit.c` also holds the seven ComputeAdvantageTests of `test_shot_hit.py` (`frame_data_compute_advantage` with a `ShotHit`), and the cases that mock a reader through the test switches of `shot_hit_priv.h` (`sh_test_set_readers_none`, `sh_test_set_runs_hit_work_set`):
  no program sets them.
- `frame_data_cmd`: the last third of `move_editor/frame_data.py` (from `CommandNormal` to the end):
  `extract_plain_normals`, `range_normal_variants`, `extract_command_normals`, `extract_extra_throws` and `extract_target_combos`, which read a character's `src/s_plXX.c` for the normals that have no table.
  It keeps the Python's cache of a character's source, which `frame_data_cmd_caches_clear` empties, and `frame_data_clear_source_caches` with it; the move names come from `frame_data_move_names`.
  `tests/test_frame_data_cmd.c` holds the cases of `test_frame_data.py` and `test_movelists.py` that call these functions, with the Python's values in `tests/frame_data_cmd_cases.inc`.
- `rearm`: `move_editor/rearm.py` whole.
  `rearm.c` holds the reader: `Rearm`, the sites a `HIT_RESET` or a clear of `hit_flag` stands on, `_ShortCircuit` and `_Watch` as `CtInterpHooks` (`value`, `run` and `opaque_replace`), `rearms_in`, `normal_rearm` and `normal_prm_clear`.
  `rearm_hit.c` holds `last_hit`, `advantage` and the lever helpers.
  `rearm_run.c` holds the functions that take a routine run (`RrRoutineRun`): `run_fighter_hits`, `run_moves`, `run_pushes_by_place`, `run_advantage` and `run_other_hits`, equal to the Python on the 747 real calls of the generator's page build for 59 characters.
  The module keeps its own `rearm_unknown_log`.
  A caller sets `calc_root_set` before an answer.
  `CtInterpHooks` also takes `value`, `run` and `opaque_replace`, which `rearm` uses; `ct_interp_value_base` and `ct_interp_opaque_base` are the base behaviour a hook can call.
- `netplay_test`:
  the helpers of the former `tools/test_netplay_e2e.py` that the former `tools/test_netplay_match.py` imported too (both deleted after `ac79b0e`; free ports, `http_json` and `http_bytes` over WinHTTP, `spawn_mvc2dc` and `run_mvc2dc`, `without_played_at`,
  `make_synthetic_ko_replay`) and `forged_packets`.
  The game starts minimized without activation (`SW_SHOWMINNOACTIVE`), the server with `CREATE_NO_WINDOW`.
  `mvc2tools` links `winhttp` and `ws2_32` for it.
- `proc` also starts a child without waiting (`proc_spawn`, `proc_wait`, `proc_poll`, `proc_kill`, `proc_close`), with a show-window value, creation flags and NUL or no standard handles.
- The programs `test_netplay_e2e` and `test_netplay_match [match|ahead|spoof|openfail|kill|desync ...]` are the two netplay tests.
  They start the game (and the first also `netplay-server.exe`), so they are not part of `tools_c_tests`.
  `--dump DIR` starts nothing and writes the synthetic replay, `without_played_at` of it and the forged packets, one file each.
  Each was run once for real on 2026-11-26: `test_netplay_match` passed its six scenarios (exit 0, 1278 s) and `test_netplay_e2e` its six steps (exit 0, 45 s).
  Both drive GGPO.
  `test_netplay_gekko [--report FILE] [rollback|delay|lag|desync|stress|trace|patch|patch_old|patch_mix|play_mix ...]` (all by default) is the third:
  it tests the game's own GekkoNet session (`ports/port/net/net_play.c`) with two copies of `mvc2dc.exe --host PORT` and `--join 127.0.0.1:PORT` (one process with `MVC2_NET_STRESS=8` for `stress`), a test run with its own `MVC2_CONFIG` folder and `MVC2_NET_LOG` file for each side,
  a fixed `MVC2_CLOCK` and a press list that reaches a fight.
  The scenarios are `rollback`, `delay` (`MVC2_NET_MODE=delay`), `lag` (`MVC2_NET_LAG=40,15,5`), `desync` (`MVC2_NET_TEST_DESYNC` on side 2: both sessions must find the difference and end), `stress`,
  `trace` (side 1 alone with `MVC2_GUARD_TRACE=1` and `MVC2_HOP_TRACE=1`: the two sides still agree, as the trace variables are not in the state list),
  `patch` (both sides started with `--patch <the default patch>`, whose DLL is linked from the same `dc.o` as the executable and so shares its state names),
  `patch_old` (both sides on another patch of `ports/build-dist/patches`: each refuses before it connects, in words that name the patch, and no session starts),
  `patch_mix` (the host on the default patch's DLL, the joiner on the executable's own program: the hello carries where the program runs from, so the host refuses it) and `play_mix` (the host with `MVC2_PDS_TEST=1`, one of the 14 switches that change play, the joiner without:
  the hello carries a hash of them, so the host refuses it);
  each session scenario checks the two `mvc2.log` files (session opened and started, the two sides' data agree, the state list read, no `frame N differs`, `0 desyncs`, an end line, no `can't be kept`, no time-out) and that the two checksum logs agree on every frame both have.
  It ends by writing a report in two sections, Results (each scenario and check, PASS or FAIL, the same on every run) and Run metadata (times, ports, frame, rollback and checksum counts, the build),
  to `FILE` or `report.txt` in its scratch folder (the last line printed says where; `NETGEKKO_KEEP` keeps the logs and `NETGEKKO_FRAMES` sets `MVC2_FRAMES`).
  It exits 1 when a check failed.
  A scenario takes about 60 to 130 s.
  First run, 2026-12-16 (v0.6.83.3.8, the default press list, 4600 frames): `delay` (twice) and `desync` pass;
  `rollback` (twice), `lag` and `stress` fail on `frame N differs` at 3803 to 3808, just after the press list's `b1` of frame 3800 (defect A7: `PLAYER_WORK` was 0x5a8 bytes, so the state list compared the wrong bytes).
  On v0.6.84.5.2, with B9 (`PLAYER_WORK` is 0x5a4 again), `rollback`, `lag` and `stress` pass.
- `test_training_settings [--report FILE] [--baseline REPORT] [--char XX] [--patch ID]` is the check of the training settings that `mvc2.cfg` keeps (`ports/port/training/training_persist.c`), run by hand with the port installed (it starts the game, so it is not part of `tools_c_tests`).
  For each state of `training_limitless_ctags` it writes a scratch config folder whose `mvc2.cfg` holds every keyed setting at its highest value (`tr_stance=3`, `tr_dummy_guard=2`, `tr_air_recover=1`, `tr_dummy_change=1`, `tr_damage_disp=1`, `tr_renda_level=7`, `tr_damage_level=3`, `tr_game_speed=2`,
  `tr_delay_hyper_free=1`, `training_gauge=infinite`),
  starts `mvc2dc.exe --training-char=XX` (default `00`) as a test run (hidden, minimized without focus; `MVC2_FRAMES`, `MVC2_CLOCK`, `MVC2_RENDERER=soft`, `MVC2_TRAINING_PERSIST=1`,
  its own `MVC2_CONFIG`) and reads the `training_persist: settings blob N bytes, fnv1a H, tail ...` line the host logs once at the first live fight.
  It checks the 11 tail bytes against the values it wrote and, with `--baseline REPORT` (the report of an earlier build), the blob's length and FNV-1a hash against that report's: the blob of a canonical boot must stay byte for byte what it was across a refactor of the settings code.
  It ends by writing a report in two sections, Results (each case's length, hash, tail and checks, PASS or FAIL, the same on every run) and Run metadata (times, patch id, scratch folder),
  to `FILE` or `report.txt` in its scratch folder (the last line printed says where; `TRAINSET_KEEP` keeps the folders, `TRAINSET_FRAMES` sets `MVC2_FRAMES`, default 1800).
  `--patch ID` starts the game on another patch of `ports/build-dist/patches`: an older one has no settings table (ABI 14), so the host's own numbers stand in for it and the tail must still be the same; its blob hash is not the default patch's, so give no `--baseline`.
  It exits 1 when a check failed.
  A case takes about 15 s.
- `routine_run`: the C port of `move_editor/routine_run.py`, the integer core (the float and effects stages install their hooks through `routine_run_hooks.c`).
  `routine_run.h` is the contract the machine, the float stage and the effects stage build on:
  the statuses (`RrStatus` and `routine_run_err` for the six exception classes), the values (`CalcVal` kinds), the works (`RrWork`, `Local`, `Scratch`, `OpaquePtr`, `VsSys`, `ScrWork`, `Fn`, `Tbl`), the ops tables (`RrWorkOps`, `RrScratchOps`, `RrFxOps`), `RrMachine`, `RrRoutineRun`, `RrHooks`,
  `RrExpr`, `RrRunOpts` and `RrTimingPatch`.
  `routine_run_value.c` holds the values, `truth` and the work get and set; `routine_run_fields.c` the source and shot analyses and `reach_of`; `routine_run_expr.c` the expression parser;
  `routine_run_machine.c` the `Machine` (animation stepping, field reads and writes, the evaluator, calls, statements, the joins of an unknown `if`, snapshots and the main routine's paths; when the main fails in a preview the run does not run it again and what it writes is unknown,
  except a member it writes only with one integer constant that the fighter holds as that constant, which stays known while the fighter holds it);
  `routine_run_engine.c` `_split_semicolons`, `custom_sp_types` and the core engine calls; `routine_run_run.c` `routine_run_run`, `entry_covering`, `entry_for`, `timing_from_run` and `busy_from_run`;
  `routine_run_round.c` the fighter's own state at round start, which a preview with the round-start fight camera reads,
  and the corner run (`preview_corner_whiff`, also a fresh entry) too (a table of fighter fields and tlocal members, each with its round-start value and the game source that sets it, used for a character only when its entrance,
  its main and the effects they start do not write the member with another value, or for an entry marked by hand when its comment cites each such write and shows it keeps the value; an entry marked for an assist is for an assist's partner instead of the point, whose tlocal round start also sets;
  the values it gives stay in the tail of the move, since only the player's next input changes them and a preview has none; an assist's `team_no`, `be_flag` and `disp_flag` are unknown there, because it leaves the fight by itself;
  after an air end call the end tick holds `routine_1` and the `act_st` that call sets);
  `routine_run_tail.c` the fighter's own state in the shot tail after a ground end call (`pl_stand_ret`, `pl_stop_stand_ret`) of the fighter's own code:
  the `act_st`, `old_act_st`, `team_type`, `cancel_timer`, `routine_1..3`, `pl_stance`, `fly_flag` and `char_no` that `pl_act_set` and `act_stand` or `act_stand_up` give with nothing pressed against the still opponent, on the end call's frame and, while the fighter stands on the ground,
  on the frames after (N_STAND_UP until its animation in the character's data ends, then N_STAND; a turn toward the still opponent, `pl_turn_ck`'s N_TURN or N_CROUCH_TURN to its end, where the stance at the end call is known; `cancel_timer` counts down), each made unknown,
  with the cause in the lost shot's reason,
  from the frame it depends on what the run does not hold (a turn from a stance the run does not hold, a flight, a hovering stand, a field that a line of the character's main able to run in the tail may write, Rogue's, Captain America's and Captain Commando's own stand poses after the first),
  and after an air end call (`pl_jump_ret`, `pl_jump_ret2`, `pl_sjump_ret`) of the fighter's own code:
  `pl_jump_ret2`'s `N_JUMP_AIR` and `jump_ret_set`'s pose on the end call's frame,
  then the fall of `pl_jump_move` (`pos.y`, `spd.y` and `acc.y` move in the tail, with Storm's EX0 when nothing is held; `pos.x` and `spd.x` follow `pl_jump_move`'s sideways step and `pl_wall_ck` against the camera,
  and `pos.x` goes on after the landing past a turn or a hovering stand) to the frame `pl_land_ck` lands the fighter,
  which `pos.y`, `spd.y`, `acc.y` and `ground_y` at the end call decide, `pl_land_set`'s `N_LAND` and `act_land`'s `N_STAND` when `Char_Jump` 3 ends,
  each unknown from the frame it depends on what the run does not hold (a turn, a flight, a super jump, hit stop, a fall or a `pos.x` the character's main may change outside hit stop, a wall or speed timer not held at 0, a `pl_push` against the still opponent);
  after the fighter's own `pl_land_set` (a move that ends by landing): `N_LAND` and `act_land`'s `N_STAND` when the landing pose ends; and for an assist after its ground end call:
  `team_end_ck`'s `N_CHANGE`, `act_change_assist_end`'s 40 frames and `act_change_out`'s hop to the frame it leaves the screen, where `be_flag` and `disp_flag` go to 0 (that frame only where the camera, the assist's place, the wall and the push are held; the hop's place is not given);
  `routine_run_hooks.c` `CORE_INERT`, `install_core` and the hook table.
  A caller sets `calc_root_set` first.
  Equal to the Python on the model dump for 59 characters, on `parse_expr` for 131,700 expression texts and on the replay of the generator's real calls with the core hooks (59 characters, 1,901 distinct calls).
  In the tail a ground move whose own code never writes `pl_stance` stands, since the preview's fighter stands when the move begins (`start_stance`: round start's `act_stand`; one version of the game's, as a command can be finished from a crouch),
  and Captain Commando's stand pose after the end call is `pl38_char_rnd_set_3`'s with the preview's fixed `Rnd()`;
  a line of the character's main after `if( !lw->M ) return ;` never runs in the tail when a round-start entry gives M 0 and the fighter holds 0 (Jill's `pl11_main`).
  `routine_run_round.c` gives `jump_dir` its round-start -1 (`act_stand`, which a neutral jump writes too) and Jill's `charge_flag` 0 (only her Stars command sets it).
  When the character's main fails in a preview,
  a member it writes only as `if( lw->a && !lw->b ) lw->name = K ;` in its own body (a conjunction of tests of the fighter's fields or tlocal that the main writes nowhere else) stays known on each frame where one of those tests is false (`routine_run_main_const_guards`, `rr_main_guard_false`):
  Iceman's `arm_flag` after Ice Fist.
  Round start also holds Iceman's `arm_flag` and an assist's Roll's `shot_cnt` at 0 (`routine_run_round.c`), and an assist's Amingo holds `team_no` 1, the first partner's slot (one version; his shots only compare it with their copy).
  An air throw keeps the fight camera where its paired jumps leave it: the x while both took off within 200 of eye 0, the y as the replay of `scr_y_normal`'s easing over both jumps (`rr_ground_throw_start`, src/scr.c:461-467,842-890);
  Cyclops's air throw holds its opponent through the Beam Throw's `hold_hit` and grip table, which `move_preview_throw.c` now loads for it too (src/s_pl06.c:2239,2779-2799, src/pl_dm.c:39-56).
  A part of Captain America's shield (`shl0b_01_move`) whose shield's `disp_flag` the run does not hold lives by its end check alone, with its display fields unknown, since no other way through it frees it or writes outside it (src/shl0b_01.c:110-230).
  A shot's code that walks the global `pl_work` to the opponent's team (`shl2d_01_body_ck`, src/shl2d_01.c:192-215) reads the still opponent as the point (`be_flag` 1) and two partners with `be_flag` 0 and nothing else known (src/pl_sub.c:121-156,171);
  the fighter's own team, an index outside the six and a scenario with another opponent work end the track lost (`rrv_pl_work_elem`).
  Where a shot reads the still opponent's body, it is Ryu's (`size_top` and `size_bottom` of `pl_size_tbl[0]`, src/chrdef.c:49), the user's ruling of 2026-12-03: one version of the game's, since another opponent has another size.
  The run reads Captain America's frame table (`ef_pos_tbl`, block 4 of his PL0B_DAT.BIN) and runs `shl0b_00_frame_set`, `shl0b_01_rot_move` and `shl0b_01_norm_move` from it, so the shield he holds is placed and drawn as the game does (src/shl0b_00.c:1052-1090, src/shl0b_01.c:158-230),
  with his `rot[2]`, `rot_ofs_x` and `rot_ofs_y` at their round-start 0;
  the fallback above stays for the runs where his place is not held.
  The shot tail counts a write the character's main makes to the fall's floats only on a line that may run with nothing pressed (`main_writes_float`, `main_scan`):
  Magneto's `fly_end` writes `spd.x`, `spd.y` and `acc.y` only under `fly_flag` (src/s_pl2c.c:296-298), which stays 0, so the camera follows his fall after Magnetic Blast.
  In a shot's code the fighter's `gauge` and `gauge_level` pointers read as set, as `pl_init` sets them for every fighter (src/pl_sub.c:313-314), and the amounts behind them stay unknown (`vs_gauge`); the port's test switches (`host_env_on`) read unset (Morrigan's Soul Drain, src/shl03_00.c:38-45).
  A preview row whose recipe has `command_sets` (gen_build's `command_versions`) runs with that tlocal field at the value its command's `_ck` routine sets for a player (`preview_local_name`):
  Special Weapon Change's item_sel 0, 1 or 2 (src/s_pl1c.c:597,614,631), which picks the item its shot pls1c_05 shows.
  The still opponent's `pl_type` is Ryu's 0x00, as `pl_work_init` sets it from `load_type` (src/pl_sub.c:365, include/fighter.h:5), under the same ruling: the Special Weapon Change item's opponent half then runs only for a Mega Man or a Roll (src/pls1c_05.c:389).
  After a ground end call in a flight, `pl_stand_ret` starts `N_FLY` (src/pl_act.c:54-57):
  the tail gives its first frame (`act_fly`'s `act_st`, routines 0, `STANCE_AIR` and the pose `Char_Fly` 1, src/pl_act.c:1477-1488),
  and for Iron Man the hover with nothing pressed to the end of his flight's `fly_timer` as the run holds it (`pl2e_main` and `fly_end`, src/s_pl2e.c:284-291,1858-1867; `pl_fly`, src/pl_fly.c:53-73):
  `fly_flag` 1 then 0, his place kept, `pl_dir` and `disp_dir` from `pl_dir_set`, and the animation frame's fields (`cg_type` and the rest) stepped over the pose's rows by `pl_char_move` (`flight_end`, `pose_step`).
  The fall after the flight's end is not modelled, and another flier's flight is given on its first frame only.
  The round-start table holds the point's `wall_ng_timer` and `wall_wide_timer` at 0 (pl_work_init's memset; only tags, hits, bounces and the characters' own files set them), which a flier's `pl_wall_ck` reads.
  Where the original game's code read past the end of a table, the game's source now holds the values the PC port's build read there, so a preview reads the source as written:
  Iceman's trail piece 16 reads the two entries `shl09_02_trail_ofs` gained, the first two of `shl09_02_shard_ofs` (src/shl09_02.c:32,67-71,180), and Ruby Heart's Flammeile flame calls `ef_mille_jmp`'s functions from the entries `ef_flammeile_jmp` gained (src/shl13_00.c:2544-2553).
  A write of a work's whole `char_no.w` or `char_no.s` also sets its bytes `char_no.b.no` and `char_no.b.grp` (the union of include/pl_work.h:18-22), which Shuma-Gorath's after-images then give to `pl_char_set2` (src/shl2d_02.c:152-153);
  the round-start table holds his `type` at 0 (read when a Mystic Smash lands, src/shl2d_02.c:106).
  A frame that `pl_char_set2` or `ef_char_set2` asks past an animation's last row is the next rows of the character's PLxx_DAT.BIN, which the game holds whole (src/dc/am_load.c:896, src/tex_load.c:134),
  when the disc's file has another animation starting right there with the same rows (`rr_row_after_end_in_file`; Cable's Viper Beam muzzle, src/pls17_00.c:181, shows 27:18 and 27:19 after 27:17);
  otherwise the frame stays unknown.
  A shot's code that sets its own fighter's animation (a write of `cg_ctr`, `pl_char_set`, `pl_char_set2`, `pl_char_move` on the fighter) runs as the game runs it, after the fighter's own code in the same frame (`all_move.c:18-25`; `rr_shot_anim_of_fighter`):
  Storm's Double Typhoon (src/shl2a_01.c:114), Royal Flush (src/shl28_00.c:927), Chaos Dimension (src/pls2d_00.c:389) and Captain Sword (src/shl38_02.c:258); after the move's end call it stays unknown, since the tail models the fighter's pose from its own code.
  Such a call is not added to `steppers`, which lists the fighter's own routines.
  The tail's hovering stand entered at `pos.y == ground_y` is a plain stand (`act_stand` sets `float_y` to `pos.y`, the bob stays under 16 dots, so `pl_fall_ck` does not fall: src/pl_act.c:1319-1323,966-971, src/pl_main.c:323-327,361-370), so Storm's shots are followed after her Double Typhoon.
- `routine_run_effects`: the effects stage of `move_editor/routine_run_effects.py` (shots and effects a routine spawns, their works, boxes and hits) in `lib/routine_run_effects.c` and `lib/routine_run_effects_walk.c`, installed by `routine_run_hooks_init` at `RR_STAGE_FULL`.
  In a preview, a pointer made from a row of a table declared `[A][B]` walks on into the next rows, for a file's tables and a routine's own (`rrx_flat_rows_add`, `rrx_flat_local_tables`), and the still opponent's `hit_stop` as a shot reads it is 0 except for the frames 45 to 55 after a flash,
  when the flash's end gives it 10 and the opponent counts it down (`rrx_still_rival_hit_stop`).
  Equal to the Python on its source analyses for 59 characters and on the replay of the generator's real calls with the core and effects hooks (1,917 distinct calls).
  A new `shl05_02` work's `pos.y` is the 0 `Pull_work` leaves, to which Legion's types 1 and 2 add their height (src/hit_work.c:93, src/shl05_02.c:156,184).
  In the corner scenario the tail after the end call holds the camera at the stage end with the still opponent on its wall, as the scenario places them (`rrx_shot_tail`; src/scr.c:842-866,1427-1436, src/pl_sub.c:1109-1119), for a point fighter and for an assist,
  whose point partner stands still inside that screen.
  Captain America's shield and its two parts are followed in the tail until the shield is his again (`shl0b_00_back` with type 0, his `shield_st` 0, src/shl0b_00.c:1205-1213):
  their tracks stop there and stay open, alive when the run stopped, since the game never frees them while he holds it (`shield_held_stop`).
  The Special Weapon Change item asks `pls1c_05_box_ck` whether it is inside the catch box of the fighter's current frame (src/pls1c_05.c:376-425):
  the run answers from the character's frame rows, frame boxes and hit boxes, on the row the move steps during the move and, after the end call, over every row `pl_char_set` and `pl_char_move` reach from the pose the tail gives (src/pl_char.c:97-131),
  lost only when those rows answer differently (`rrx_item_catch_ck`);
  the fighter standing still after the move catches the falling item, which starts the worn picture `pls1c_00` (src/pls1c_05.c:359-369).
  In the shot tail a corner run with a wall target holds the corner camera too while that target is still on the outer wall at the end call (`rrx_shot_tail`):
  `pl_turn_ck` reads its x as `target_w->pos.x` (src/pl_act.c:553-565) and `scr_x_normal` keeps the eye at the stage end (src/scr.c:842-866,1427-1436), so Mystic Smash (LK) and its assist reach `pl_stand_ret`'s N_STAND and their after-images are freed (src/shl2d_02.c:92-96).
- `routine_run_float`:
  the float stage of `move_editor/routine_run_float.py` (the float32 numbers, float members, structs and tables, the float evaluator, the landing and brake calls) in `lib/routine_run_float.c` and `lib/routine_run_float_eval.c`, installed by `routine_run_hooks_init` at `RR_STAGE_FLOAT` and above.
  Equal to the Python on its pure functions for 59 characters (374,056 cases), on `float_tables` of every routine (12,582 tables) and on the replay of the generator's real calls with the core and float hooks (2,173 distinct calls).
  An air special or air hyper is previewed as a neutral normal jump from the round-start place with the move's command on the jump's top frame (the user's ruling "jump's peak"):
  `move_preview.c` asks for it with `preview_jump_direction = RR_PREVIEW_JUMP_PEAK` in place of the plain airborne run and the generic first-airborne-tick jump, and `rrf_preview_jump_to_peak` plays `pl_jump_move` (src/pl_sub.c:889-920) and the fight camera's step once a frame while `spd.y > 0`,
  so the command's frame starts at the greatest `pos.y` with the camera following the rise.
  Rows with their own scenario (the coil, wall actions, corner previews) and jump normals keep theirs.
  A flier's height after `pl_wall_ck` (src/pl_sub.c:1097-1107) is given in the ordinary preview against the still opponent on the floor (`still_rival_wall_y`: raised by half its depth below `ground_y` + DOT_Y( 16 ), lowered by an eighth of its height above DOT_Y( 128 ),
  held under `stage_top` - DOT_Y( 96 )) where `pos.y`,
  `ground_y`, `fly_flag`, `routine_1` and both wall timers at 0 are held;
  else it is unknown as before, and the Beat Plane route keeps its own.
  So Iron Man's Flight holds its take-off height on every frame and its hover and first flame keep it.
  Hayato's Rasetsu Zan part 7 reads the eighth entry `shl12_00_pos` gained, 0.0f (src/shl12_00.c:16-22,277,293), where the PC port's build read a code address under 2.2e-19 as a Float, which left its height that of part 0 as 0.0f does.
  Captain Sword's chain works at dir 0xff (src/shl38_02.c:45,103,350), on the frames before the head's dir changes, take the values the source now gives there in place of reading past their tables of 36 (:363-383): 0.0f and 1.0f, as the PC port's build read,
  and 0.0f for the two denormals it read from `ofs_tbl`, places of hidden works that nothing reads.
  After the fighter's action in the ordinary (anchored) preview, with `wall_ng_timer` and `wall_wide_timer` held at 0, `still_rival_wall_x` gives `pl_wall_ck`'s second half: `pos.x` held between the camera's `eye[0].x` of the frame before - 285 and + 285 and `wall_flag` set (src/pl_sub.c:1108-1119);
  with a wall timer set, its countdown and `pl_wall_wide_ck` (293.33334) are not modelled and the frame is left as before, and `pl_push` against the still opponent is not modelled (the preview holds no contact).
- The rule for the move runner (`routine_run*`: the machine, the float stage, the effects stage and the scenario modules), since the engine is the oracle (item C4):
  when the runner and the engine disagree on a move, the fix is a general model (a rule the whole routine family follows) or the disagreement is recorded as a cause on the mismatch report; a new `char_id == 0x..` branch or a branch on a routine's name inside `routine_run*` is not a fix.
  The count today is the output of `git grep -o -E 'char_id == 0x' -- tools/c/lib | wc -l` run from the repository root:
  517 matches on 2026-12-17 (a figure to compare with, not a limit: what the existing special cases add up to, most of them in `routine_run_machine.c` (128), `move_preview.c` (89), `routine_run_run.c` (76), `routine_run_float_eval.c` (69) and `gen_build_timing.c` (53);
  `git grep -c -E 'char_id == 0x' -- tools/c/lib` gives the same count per file).
  The engine's own numbers stay the way to see a disagreement: `shot_coverage` and the mismatch reports show where the runner's preview leaves a measured row.
- `gen_movelists`: `tools/gen_movelists.py`.
  The first half (`build_page` and everything above `row_props`) is `lib/gen_build_rows.c` (`gen_build.h`) on the timing half `gen_build_timing`.
  The second half (from `row_props` to the end: the page types, the page texts, `INDEX.md`, the port's `.ml` files, the measure jobs, the overlay of the measured results and the mismatch report `docs/movelists/mismatches/`) is `lib/gen_page.c`, `gen_render.c`, `gen_merge.c` and `gen_outputs.c`.
  A move whose override has `"strength_versions": true` keeps its versions as rows even when they read the same.
  A move whose override lists `command_versions` (Mega Man's and Roll's Special Weapon Change: one entry per command with its `id`, `command`, `name` and the tlocal field its `_ck` routine `sets`) gets a row per command and strength,
  `<move>: <command name> (<strength>)` with the command's own input and the move id `<key>.<id>:<version>`, and the row's recipe carries the field as `command_sets` (`build_command_versions`).

  The program has four modes:
  - `gen_movelists [--chars IDS] [--out-root DIR] [--repo-root DIR] [--disc DIR] [--merge-measured PATH] [--no-measured] [--jobs N]` builds the pages from the character data, the catalogue and the calculator and writes the outputs.
    A character whose page fails gets a `WARN` line and a page with the note `generation failed: …`.
    `--pages DIR` takes the pages from JSON files instead.
  - `gen_movelists --changed [--chars IDS] [--out-root DIR] [--repo-root DIR] [--disc DIR]` builds the characters in IDS and every character whose stamp is not current, writes their files and updates the shared indexes,
    and prints `changed: <ids>` (`changed: none` and nothing else when every stamp is current: no file is touched).
    It takes no `--no-measured`, `--merge-measured`, `--pages` or `--check`.
    A selection of exactly the 59 characters runs as a full build and rewrites the indexes from scratch.
    A missing main index or a missing or stale `<out-root>/tools/movelist_stamps/shared.txt` selects all 59, including the first incremental run under an existing out-root without the shared stamp.
    The shared stamp records the state of both `docs/movelists/INDEX.md` and `docs/movelists/mismatches/INDEX.md`.
    With no measured folder, a normal build clears old mismatch reports for the characters it rebuilt if the report folder exists.
    Every build run (full, `--chars`, `--changed`) writes the stamp of each character it built to `<out-root>/tools/movelist_stamps/char_XX.txt` (untracked, `/tools/movelist_stamps/` in `.gitignore`; the format is `lib/gen_stamp.h`):
    the reads made before the loop (Ryu's `PL00_DAT.BIN`, the bounce rules), the reads of the character's page build and of its rendering (including `tools/movelist_measured/char_XX.txt` of the out-root), the generator's own executable, and, noted right after they are written,
    the character's own outputs (the `.ml`, the text page, the jobs file and its mismatch report `char_XX.json` and `.md`), so an output deleted or changed by something else makes the character stale.
    A stamp counts only for the out-root it was written for: one that does not list the character's `.ml` under the out-root being checked (a stamps folder copied from another out-root) is not current.
    A character whose page failed gets no stamp.
    A run that does not use the out-root's own measured results (`--no-measured`, `--merge-measured`, `--pages`) writes no stamp and removes those of the characters it builds.
    A stamp made for another `--repo-root`, `--disc` or generator program (another canonical path to the executable, such as a copy in another worktree) is not current.
    The selection is `gen_outputs_changed_chars` (`lib/gen_outputs.c`), the function `--changed` calls.
    The 59 checks run inside one check run (`input_log_check_run_begin/end`, `lib/input_log.h`):
    while it is open, `input_log_file_state_cached` (the F check), the folder listings (`input_log_hash_dir`, and the listing and the per-file tag masks of `input_log_char_tag_scan`) and `input_log_value_compute` answer each path, folder or value from the first computation, so `src/pl_bounce.c`,
    which 59 stamps list, is stat'ed once, the listing of `src/*.c` that the 59 T entries hold is made once, each source is scanned for tags once, and a V entry shared by stamps is computed once;
    `repo_values_validate` (the check that the files the index scanned are unchanged) also runs once per run, and the index is built at the first V entry that needs it.
    The answers are dropped at the end of the run (the editor never opens one, so its checks look at the disk every time), and a file changed during the run is not seen by it.
    A stamp is searched as text for the three required F entries (`pl_bounce.c`, `PL00_DAT.BIN`, the executable) instead of being parsed into a log first.
    The check is split into the spans `gen.changed.files`, `.dirs`, `.tags`, `.values` and `.validate` (sums over all stamps, `gen_stamp_check_spans_note`; the file checks made by `.validate` are also in `.files`).
    On an unchanged tree of 59 stamps the check took 4.1 s before and 1.0 s after (the 0.6 s left is the repo index built once for the V entries, the 0.2 s of tags is each source read once, measured on 2026-12-02 with other builds running).
    The suite `pages_changed` (`tests/test_pages_changed.c`) runs the built `gen_movelists` on a copy of the inputs under `test_tmp()`:
    a full run, `--changed` with nothing changed (nothing built, no file touched), after a touch of `src/s_pl05.c` (`05` only), after an overwritten page of `05` (`05` only), and after a value edit of its overrides, whose tree equals a second full run's byte for byte.
    It checks that either damaged index selects all 59, a full incremental rebuild repairs the index and removes stray jobs files, and starting the same executable through another case or 8.3 spelling leaves all stamps current.
    It also checks that a subset run clears stale reports for a rebuilt character when the measured folder is gone;
    the selections for a touched `src/pl_bounce.c` (the characters whose stamps list it: all 59) and for another size of the executable's entry (all 59) and for the executable at another path (all 59) call the library function and build nothing,
    as do the selections for a touched `PL05_DAT.BIN` (`05` only) and a touched `data/char_05.c` (none: no page reads it);
    the stamp of `05` written by a cold `--changed` run lists the same F, D, T and V entries as the one of the full run.
    It also runs `--chars 00,05,22` with `--jobs 1` and twice with `--jobs 2` (the second split by the times the first left): the trees are equal byte for byte and the stamps of the three equal the `--jobs 1` ones (the entries under the out-root without their states), each with its `.ms` file;
    and `--chars 05,22 --jobs 2` with an empty repository folder (no `data/char_00.c`), where both children fail: exit code other than 0, both characters named on the standard error, no page, INDEX.md or stamp written; `--dump-pages` with `--jobs 2` writes the same page files as `--jobs 1`;
    the `gen.jobs` span shows that `--jobs 2` started children and `--jobs 1` did not; and one full run with the child of `22` (and the characters of its share) failing on purpose: exit code 1, their files are as they were, INDEX.md is unchanged, their stamps are gone and no other character is stale.
  - `--dump-pages DIR` writes the built pages, one JSON file per character, in the Python dataclass's field order, and beside each `char_XX.ms` (the milliseconds its build took); with `--dump-inputs` also `char_XX.inputs` (the stamp text of its input log).
    An in-process run that dies after it found the repository (the children, which get `--repo-root`, are such runs) leaves its message in `DIR/error.txt`; a parallel `--dump-pages` parent that dies writes no `error.txt`: it removes its temporary folder and prints the message on the standard error.
    These files are what the children of `--jobs` hand to the parent.
  - `--jobs N` (1 to 64; when `--jobs` is not given, `default_jobs` in `cmd/gen_movelists.c` honors `MVC2_GEN_JOBS` when in `1..64`, else `GEN_JOBS_DEFAULT` 4: a full `--no-measured` run with known times took 47.4 s at 2, 34.4 s at 4, 35.0 s at 6 and 34.3 s at 8; character `21` alone is about 25 s,
    so more than 4 gains nothing and 4 starts the fewest processes) builds the pages in N hidden child processes (`CREATE_NO_WINDOW` through `proc_spawn`, a job object that ends them with the parent),
    in every build mode (full, `--chars`, `--changed`).
    A run whose build set has fewer than two characters, or `--jobs 1`, builds in the process itself with no child.
    The parent splits the characters into min(N, characters) shares: by the build times of the last runs, heaviest first onto the share with the least load (a character with no time counts as the mean of the known ones), else interleaved.
    The times are kept one small file per character, `<out-root>/tools/movelist_stamps/char_XX.ms`, written by every run that builds pages (stamps or not; not by `--pages`).
    Each child runs `--chars <share> --dump-pages <temp>/gen_movelists_<pid>_<tick>/job<k>` (with `--dump-inputs` when the run writes stamps);
    the parent loads the pages and reads each character's `char_XX.inputs` back into the log of that page (the states are those of the first read in the child; the parent's own executable entry is the state it had before the children started), then renders and writes every output once,
    as in a run without `--jobs` (paths use the system code page in the generator and are converted to UTF-8 when launching its children):
    its own reads while rendering are added to that log, its outputs take their state after its write, and the stamp is written from it.
    The stamp of a character equals the one a `--jobs 1` run writes (the suite `pages_changed` compares the stamps of `00`, `05` and `22` and the written files of both).
    A `WARN` line of a failed page is printed by the parent, in character order.
    If a child fails (exit code other than 0, or no page), the parent names its characters on the standard error (with the child's message from `error.txt`), writes nothing for them,
    writes the characters of the other children as a subset run (so the old files of the failed ones stay as they were, and INDEX.md keeps their entries when INDEX.md existed before the run; when it did not, the new INDEX.md lacks them),
    removes the stamps of the failed characters (so the next `--changed` builds them again) and exits with 1;
    when every child failed it writes nothing at all.
    A parent that dies removes its temporary folder; folders of killed runs more than a day old are removed at the next parallel run.
    `--jobs` with `--check` or `--pages` is a usage error (exit 2).
    With `--dump-pages` it builds the pages in children the same way (the children are given `--jobs 1`), takes the times that guide the split from the `char_XX.ms` files of the dump folder,
    writes the pages and `.ms` files there and exits 1 when a child failed (the characters of the failed children get no page);
    the page files equal those of a `--jobs 1` dump (each `.ms` file holds its own run's time).
    The environment variable `MVC2_GEN_TEST_FAIL_CHAR=<hex id>`, read only by a `--dump-pages` run that builds in process, makes it die when its characters include that id: the tests use it to fail one child on purpose.
    The spans `gen.jobs` (the children running) and `gen.load` (reading their output) show in `MVC2_TIMING`.
  - `gen_movelists --check [--chars IDS] [--out-root DIR]` is the output validation mode (`check_outputs`), with the Python's lines and exit code (`CHECK PASS N characters`).

  A full run removes a stale character file.
  A `--chars` run writes only its characters and the indexes.
  The built pages equal the Python's byte for byte on the 59 characters.
  The earlier full parity run (`59 characters, 1853 rows, 594 mismatches`) wrote the 356 tracked files byte for byte, and full and subset out-roots matched the Python reference.
  That run took about 90 s, against about six minutes for the Python.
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
`--moves KEY[,KEY...]`, `--chars`, `--all`, `--batch N`, `--timeout SECONDS`, `--no-gen`, `--out-dir DIR`, `--p2 A,B,C`, `--cancel-file PATH`).
`--timeout` is the seconds one batch may run (default 600; six characters, the default batch, took up to about 200 s on 2026-12-14).
A batch that ends badly (its time limit, a crash) is a PROBLEM line and exit code 1; in a `--chars` or `--all` run a character it left with only some of its rows gives none, so its file keeps its earlier rows, and a second PROBLEM line names it (`drop_cut_characters`, `lib/measure.c`);
a `--moves` run keeps every row it got.
With `--cancel-file PATH` the run stops once PATH exists (looked for before each batch, and by `measure_run_batch` while the game runs, which then ends the game): nothing is written or regenerated, and it prints `CANCELLED` and exits with code 3 (`MeasureRun.cancelled`).
With `--out-dir DIR` only the run's rows are written, one `DIR/char_XX.txt` per character (`measure_results_path` gives the name, `measure_read_results` reads the folder), replacing a measured character's earlier file there, with no merge into `tools/movelist_measured/` and no regeneration.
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
- `c_data`: the character data reader and writer of `c_data.py`.
  It parses `data/*.c`, `include/plXX_def.h` and `src/s_plXX.c`, compiles the four character binaries, edits boxes, and saves the `.c` files and the tables in `pl_act.c`, `pl_bounce.c`, `pl_com.c` and `pl_pds.c`.
  Every saver writes the line ends its file has now (CRLF when the file holds a CR, else LF; a new file gets LF: `util_write_text_like`), so a Save in a tree that holds LF changes no byte but its own;
  the marked regions of `pl_com.c`, `pl_bounce.c` and `pl_pds.c` are rewritten through one helper (`cd_replace_region`), which doubles the backslashes of a comment;
  and a comment with a comment end, a control character or a byte above 0x7f is refused (`c_data_comment_problem`: the saver stops with the reason and the row's character, and the editor's Name entry reports it and keeps the old name).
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
- `pyfloat`: Python's float conversions: `float(str)` (underscores, `inf` and `nan`, Unicode spaces and digits), `repr` and `str`, `format(x, spec)` without `,`, `_` or `n`, `round(x, n)`, and `fmt % x` for one `e`, `E`, `f`, `F`, `g` or `G` conversion.
  All of them are exact, with big integers, so halfway cases and the shortest `repr` match Python.
  The 32-bit mingw `strtod` is not correctly rounded, so the Python-compatible calculator conversions avoid relying on `strtod` or a `printf` float format.
  `pyfloat.h` lists the limits.
- `pyjson`: Python's `json` module: `pyjson_loads` (with the same `JSONDecodeError` texts), `pyjson_dumps` (indent, `sort_keys`, `ensure_ascii`, float `repr`) and `pyjson_equal` (`==`), over a value tree whose objects keep insertion order.
  Integers are int64 only, and a lone surrogate is an error.
  Its numbers go through `pyfloat`.
- `sound_names`: the names of the sounds, one text file per character (`char_XX.txt`, its voices) and `effects.txt` in `tools/move_editor/sound_names/`, a line `<number> <use|heard> <name>` per sound with `#` comment lines under it;
  reading, writing through a temporary file, the generator's merge (a `heard` name stays), a person's rename, the numbers a bank file has an entry for and which numbers of a bank play nothing (read from its data as the driver reads it; nothing is decoded).
  `sound_names.h` says what a frame's `se` number and the code's voice and effect numbers mean.
  The suite `sound_names` covers it.
- `gen_sound_names [--root DIR] [--out DIR] [--char N]...`: fills the names files from where each sound is used (a move's frames or code, another animation's frames, a call in the character's code or the shared code); `cmd/gen_sound_names.c` says how a name is made.
  Running it again keeps every `heard` name.
  A number that plays nothing is named "empty" when nothing uses it, and keeps its name with a `# silent:` comment under it when something does (a `heard` line gets the comment too); "unused" is a number with a recording that nothing was found to use.
  Without a bank file nothing is said of silence.
  A whole-cast run takes about two minutes and is the only one that writes `effects.txt`.
- `gen_source_map [--root DIR]`: writes `docs/source_map/`, the map of the source names:
  `README.md` with the name patterns, a line for each shared file of `src/`, `src/dc/`, `include/` and `data/` (not `src/lib/`) and the list of characters, and `characters/XX-NAME.md` with each character's code, headers and data.
  A file's line is the first paragraph of the comment it opens with (`include/button_timing.h`, which the move editor keeps to one line, has its line in the program).
  The character names are `constants_characters`'.
  Run it from the root after a file is added, renamed or its opening comment changed; a run on the same sources writes the same bytes.
- `sound_render` (`sound/`, in `mvc2sound`): one voice or effect of the disc made into stereo samples by the port's emulated sound hardware, without the game and without a sound device; the clip as a WAV file in memory.
  Two renders of one sound can differ by a few samples of timing.

## Historical comparison tools and retained tests

The Stage 8 switch retired the 17 standalone comparison commands and the production dump library.
Earlier porting sweeps and replay comparisons remain historical evidence.
The 19 files in `tests/fixtures/` preserve the printers required by the nine C suites listed above; the other comparison sources are removed.
The editor test inventory in `editor/tests/ported_cases.md` records the coverage of former window tests and the reasons for any omissions.


## Host generators

Every port build (native Windows included) builds its generators from the standalone `tools/c/host` project, six source files that do not link the tools library (`input_log_stub.c` defines the two `input_log_note_*` calls of `util.c` as empty functions), with CMake 3.21+,
a C compiler (the port's own on native Windows, a native host one elsewhere), zlib and GNU libunistring (1.4.2, Unicode 17, for the verified Python 3.15 glyph baseline).
For a Windows target the host project also builds `gen_patch_api`, requiring Windows CNG on Windows or OpenSSL Crypto on POSIX hosts.
The port builds these executables under `host-gen/` (native Windows) or `host-tools/` (other hosts) in its build directory, and selects the host compiler of the other hosts (`MVC2_HOST_C_COMPILER`);
the target's compiler is not used for cross-build generators. 3DS and PSP do not use either generator.
To build just the host generators independently, use `cmake -S tools/c/host -B <host-build>` and `cmake --build <host-build>`; pass `-DMVC2_HOST_PATCH_API=OFF` for Unifont alone.
Native generator builds and reference output parity were verified; cross-host support was checked by syntax and harness tests, not a full cross-port build or installation.
Windows-target cross packaging remains unsupported (the install signer still requires a runnable Windows `tools/c/build/sign_patch_manifest.exe`).
Python 3 remains needed for unrelated decompilation/port tools and the graphics benchmark summary.

## mod_version

```
mod_version [--root DIR]               prints the version
mod_version [--root DIR] bump KIND     KIND: roadmap, major, minor or fix; writes VERSION and prints it
mod_version [--root DIR] tag           tags HEAD with the version, after checking its subject starts with it
```

The output, messages and exit codes are those of the former `tools/version.py`, with `mod_version:` in place of `version.py:`.
Without `--root`, the root is the nearest directory upward from the current one that holds a file `VERSION` and an entry `.git`.

## Third party

- Monocypher 4.0.2, in `tools/c/third_party/monocypher/`, unchanged from https://monocypher.org/download/monocypher-4.0.2.tar.gz (BSD-2-Clause or CC0, `LICENCE.md`).
- zlib and GNU libunistring are not in the tree: `gen_unifont` and `make_filter_sheet` link the static libraries of the MSYS2 packages (`libz.a`, `libunistring.a`) on MinGW; the standalone host project uses host libraries.
- Tcl and Tk 8.6 are not in the tree: the move editor links the DLLs of the MSYS2 packages, and the build copies them and their script folders beside the programs (see "The move editor").
