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

The test runners (`tools_c_tests` and `move_editor_tests`), their options, the layout of the tests, the suites that only test and the timing of a full run are in [docs/tests.md](docs/tests.md).

The build must stay free of warnings (`-Wall -Wextra -Wpedantic -Wshadow -Wstrict-prototypes -Wmissing-prototypes`).
Build directories named `tools/c/build*` are git-ignored.

In addition to PCRE2 (`mingw-w64-i686-pcre2`), the configure needs two MSYS2 packages beside the compiler, linked statically into `gen_unifont` and `make_filter_sheet`: `mingw-w64-i686-zlib` and `mingw-w64-i686-libunistring`.
Without one of them it stops and names the `pacman` line.
The move editor (built by default, see "The move editor") also needs `mingw-w64-i686-tcl`, `mingw-w64-i686-tk` and CMake 3.26; `-DMVC2_EDITOR=OFF` leaves it out.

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

### Libraries (`lib/`, `sound/`)

- [util](docs/lib/util.md): Helpers that copy Python behaviour: integers, strings, files, an insertion-ordered string map, a growable string buffer
- [input_log](docs/lib/input_log.md): The record of what a run read, and the stamps of generated files (`gen_stamp`)
- [pyre](docs/lib/pyre.md): Python's `re` calls: compile with I/M/S, match, search, fullmatch, finditer, findall, sub and subn
- [constants](docs/lib/constants.md): The tables and constants of `constants.py` up to `BACK_STEP_TBL`, with lookups by key
- [pl_dat](docs/lib/pl_dat.md): The `PLXX_DAT.BIN` archives: LZ, twiddled cells, palettes and forms, sprites
- [csrc](docs/lib/csrc.md): The C source reader (comments, functions, jump and integer tables, `c_eval`) and the function walker
- [move_catalog](docs/lib/move_catalog.md): The move catalog: its source reader, and the derive, build and override parts of `move_catalog.py`
- [throw_states](docs/lib/throw_states.md): The throws a character's code starts (`extract_throw_specs`, `extract_chain_states`)
- [mismatch_triage](docs/lib/mismatch_triage.md): The triage of mismatch rows (from the former `tools/mismatch_triage.py`)
- [sel_move_names](docs/lib/sel_move_names.md): The writer half of the former `tools/sel_move_names.py`: `c_string`, `render`, `assist_moves`
- [sign_patch](docs/lib/sign_patch.md): Signing the patch manifest (the former `tools/sign_patch_manifest.py`)
- [gen_build_timing](docs/lib/gen_build_timing.md): The timing half of `gen_movelists`: `disp_name` through `fill_timing`, the advantage rules
- [filter_weights](docs/lib/filter_weights.md): The weights of the port's filters (the former `gen_filter_weights.py`)
- [frame_data](docs/lib/frame_data.md): The frame-data calculator: the `PL??_DAT.BIN` loader, `calc_core` and the command-normal part
- [code_timing](docs/lib/code_timing.md): The code timing reader and walker (`move_editor/code_timing.py`)
- [sha256](docs/lib/sha256.md): SHA-256 of a buffer, a stream and a file
- [proc](docs/lib/proc.md): Hidden child processes: run to the end, or started and waited for later (`proc_spawn`, `proc_wait`)
- [backup_git](docs/lib/backup_git.md): The editor's backups (`BackupManager`), its git helper (`GitManager`) and `rebuild_pc_port`
- [field_bits](docs/lib/field_bits.md): The bit helpers of the editor's form handlers
- [src_patch](docs/lib/src_patch.md): The writers that change one gameplay constant in the game's C source and nothing else
- [char_props](docs/lib/char_props.md): A character's movement and body properties in the game's C source
- [nml_cancels](docs/lib/nml_cancels.md): The per-move normal-into-normal cancel rules
- [shot_props](docs/lib/shot_props.md): A shot file's speed assignments (`ew->spd.x`, `ew->spd.y`)
- [src_stage](docs/lib/src_stage.md): The editor's source edits: assist moves and levels, team hypers, counters, and the staged copy they go through
- [override_edit](docs/lib/override_edit.md): Where each kind of move (normal, command normal, special, hyper, throw) keeps its edits
- [editor_data](docs/lib/editor_data.md): The movelist pipeline's view of one character, built from the editor's input
- [keymap](docs/lib/keymap.md): The editor's keyboard shortcuts as one table, with no Tk
- [session](docs/lib/editor_session.md): What the editor keeps between runs and how it meets the display, with no Tk
- [state_groups](docs/lib/state_groups.md): The rows of the editor's Action / State dropdown
- [flash_call](docs/lib/flash_call.md): The routine call that starts a hyper's super freeze
- [shot_hit](docs/lib/shot_hit.md): The shot family: `shot_owner_stop`, `shot_atck_no` and a shot's hit
- [rearm](docs/lib/rearm.md): The sites of a `HIT_RESET` or a clear, and the `Rearm` reader
- [netplay_test](docs/lib/netplay_test.md): The helpers the two netplay test programs share
- [routine_run](docs/lib/routine_run.md): The move runner: the integer core, the float stage, the effects stage and the rule for changing it
- [c_data](docs/lib/c_data.md): The character data reader and writer: `data/*.c`, `include/plXX_def.h`, `src/s_plXX.c` and the rule tables
- [src_regions](docs/lib/src_regions.md): The game source files and marked regions the tools and the editor read and write, listed once
- [pyfloat](docs/lib/pyfloat.md): Python's float conversions: `float(str)`, `repr` and `str`
- [pyjson](docs/lib/pyjson.md): Python's `json` module: `pyjson_loads` and `pyjson_dumps`
- [sound_names](docs/lib/sound_names.md): The names of the sounds: one text file per character and `effects.txt`
- [sound_render](docs/lib/sound_render.md): One voice or effect of the disc made into stereo samples by the port's emulated sound (`sound/`, in `mvc2sound`)

### Programs (`cmd/`)

- [gen_patch_api](docs/cmd/gen_patch_api.md): Writes `patch_api_gen.h`, `host_api_fill.c`, `dll_thunks.c` and `patch_id.txt` from `dc.o`
- [gen_unifont](docs/cmd/gen_unifont.md): Writes the overlays' glyph table from GNU Unifont
- [make_filter_sheet](docs/cmd/make_filter_sheet.md): Builds RGB PNG sheets from 24- or 32-bit BMP captures
- [sprite_export](docs/cmd/sprite_export.md): Exports sprites or an animation from a `PLxx_DAT.BIN`, with an optional rotated polygon
- [sprite_import](docs/cmd/sprite_import.md): Adds new sprites to a character file from a recipe
- [char_dat_build](docs/cmd/char_dat_build.md): Builds a character's `PLxx_DAT.BIN` from its sources, or checks the installed one
- [state_list_check](docs/cmd/state_list_check.md): Checks GekkoNet's state list against the build's bss variables
- [shot_coverage](docs/cmd/shot_coverage.md): Measures how well the move runner knows where a move's shots are
- [hit_audit](docs/cmd/hit_audit.md): Lists what decides a hit's outcome outside its hit row
- [decl_audit](docs/cmd/decl_audit.md): Lists the functions that two files of the game's source declare differently
- [rule_rows_dump](docs/cmd/rule_rows_dump.md): Writes what the tools read of the mod's 17 rule tables into a folder
- [mod_version](docs/cmd/mod_version.md): The mod's version in `VERSION`: show, the four bumps and `tag`
- [art_gdip](docs/cmd/art_gdip.md): The two art programs on Windows GDI+ (`dm0c_netplay_art` and `sel_label_art`)
- [test_netplay](docs/cmd/test_netplay.md): `test_netplay_e2e` and `test_netplay_match`, the two netplay tests that start the game
- [test_training_settings](docs/cmd/test_training_settings.md): The check of the training settings that `mvc2.cfg` keeps, run by hand with the port installed
- [gen_movelists](docs/cmd/gen_movelists.md): The movelist pages generator: the build, `--changed`, `--dump-pages`, `--jobs` and `--check` modes
- [measure_movelists](docs/cmd/measure_movelists.md): The results lines (`RES`) and the stamps of measured moves, and `gen_movelists --stale-measured`
- [gen_sound_names](docs/cmd/gen_sound_names.md): Fills the sound names files from where each sound is used
- [gen_source_map](docs/cmd/gen_source_map.md): Writes `docs/source_map/`, the map of the source names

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
