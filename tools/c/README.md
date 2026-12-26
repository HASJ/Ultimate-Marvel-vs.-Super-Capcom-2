# tools/c

The C11 tools and move editor replace the former Python implementation (roadmap v0.6.50).
The main tools and editor build for 32-bit Windows with MSYS2 MINGW32, like the PC port.
The standalone `host/` project builds the portable generation tools for the build machine.
References to Python modules and test cases below describe historical porting provenance, not installed scripts or current commands.
This README and the pages under `docs/` are written one sentence a line, so a change to one sentence is a change to one line.
A sentence of more than about 300 characters breaks after a `;` or a `,` (after a `:` too, and last of all after a `,` inside parentheses), and a line never breaks inside a code span.

## Build and test

Tests are started with `mvc2_test` ([docs/TESTING.md](../../docs/TESTING.md)); the commands of the runners below are what it starts, for work on the runners themselves.
Without `MVC2_TEST_RUN=1` the runners only say so and exit 2; `ctest` sets it.

```bash
export PATH=/c/msys64/mingw32/bin:$PATH
cmake -G Ninja -S tools/c -B tools/c/build -DCMAKE_C_COMPILER=C:/msys64/mingw32/bin/gcc.exe
cmake --build tools/c/build
export MVC2_TEST_RUN=1                     # for work on the runners only: a test goes through mvc2_test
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
A full build ends by writing what each program was made from to `<build>/build_inputs/<program>.txt` ([build_inputs](docs/lib/build_inputs.md)).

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
  The tests get the repo root from `test_root()` (`MVC2_REPO_ROOT`, defined for `runner.c` alone and the suite that tests it) and write their scratch files under `<build>/test_tmp` (`MVC2_TEST_TMP`, through `test_tmp()`): a top-level run uses its own `<build>/test_tmp/r_<pid>_<tick>`, removed after a pass;
  the environment variable of that name, which a parallel child gets as `<run folder>/job<k>`, takes precedence over the compiled-in value.

## The move editor

The default launcher, `move_editor.bat` at the repository root, starts `tools/c/build/move_editor.exe` with `--repo` set to that checkout.
The editor lives in `editor/`; the separate C launcher and former Python editor have been removed.

The editor's pages are in `docs/editor/`:

- [The editor's program](docs/editor/overview.md): The program, its library and tests, its saved state, its build and its packages
- [The Tk bridge](docs/editor/tk-bridge.md): `editor/tkc.c`, the only file that includes `tcl.h` and `tk.h`, and its callbacks
- [Theme](docs/editor/theme.md): The 43 colour roles of the light and dark palettes
- [The load bench](docs/editor/bench.md): `move_editor_bench`, the console program that times a character load
- [The shell](docs/editor/shell.md): The window: the menus, toolbar, status bar, the Output pane and the six workspaces
- [The Output pane](docs/editor/output.md): The pane between the workspaces and the status bar
- [Commands, undo names and finding a character](docs/editor/commands.md): A command that cannot act says why, the names of undo steps, Go to
- [The Tables workspace](docs/editor/tables.md): The gauge tables and the attack rows table with its multiple selection
- [The Sprites workspace](docs/editor/sprites.md): Picking, importing and exporting a character's sprites
- [The Changes list](docs/editor/changes.md): The unsaved changes field by field against the saved files
- [Save and outside changes](docs/editor/save.md): The saved baseline, Save, undo and the historical save parity
- [Drafts](docs/editor/drafts.md): What is kept while anything is unsaved
- [The jobs](docs/editor/jobs.md): Measure, Rebuild EXE and Save, Rebuild & Measure on a worker thread
- [Test in Game and Push Edits to Game](docs/editor/test-in-game.md): The temporary build and the push of unsaved edits
- [Differences from the Python editor](docs/editor/python-differences.md): What differs on purpose, by the user's rulings
- [The canvas](docs/editor/canvas.md): Picking a box on the canvas
- [The frame strip](docs/editor/strip.md): The strip as a selection, the move as one animation strip and the whole-move preview
- [A frame's sound](docs/editor/sound.md): A frame's sound by name
- [Kept characters and reused panels](docs/editor/characters.md): How a character switch keeps what was loaded, and the suite that gates it
- [The editor's tests](docs/editor/tests.md): The shell suite, the shared window, the 32-bit runner and the suites that show a window

## Modules

Each module has a page of its own under `docs/lib/`, `docs/cmd/` or `docs/editor/`, and the test runners and suites that only test have `docs/tests.md`.
Paths in a page are relative to `tools/c`, and its first line says so.
A module's text goes in its page, and this README stays the index: a new module adds a page and one row here.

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
- [code_hash](docs/lib/code_hash.md): The content hash of a file, exact or as code (comments and blanks reduced)
- [build_inputs](docs/lib/build_inputs.md): What a finished build read: every file with its hash, the compiler and its options
- [game_data](docs/lib/game_data.md): The data files of an install and what each is made from, as the install lists them
- [char_reach](docs/lib/char_reach.md): Which source files are one character's own, and which can run in anybody's match
- [test_files](docs/lib/test_files.md): UTF-8 paths, lists, patterns and file states for the modules of `mvc2_test`
- [test_registry](docs/lib/test_registry.md): The registered tests: the form of the files in `tests/registry`
- [test_inputs](docs/lib/test_inputs.md): What a test's result depends on, each input by its content, and when a build cannot be used
- [test_store](docs/lib/test_store.md): The recorded results, their locks and usual times, the override log and the flaky marks, in one folder for all worktrees
- [test_run](docs/lib/test_run.md): What is due, what is refused, the queue, running (side by side, or several suites by one command) and recording
- [test_rows](docs/lib/test_rows.md): The rows of a measurement: whether they are whole, how they differ, accepting them
- [game_run](docs/lib/game_run.md): One hidden run of the game in a folder of its own, with the standard settings
- [test_probe](docs/lib/test_probe.md): `mvc2_test probe`: one game run to find something out, answered from the store when nothing changed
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

- [gen_build_inputs](docs/cmd/gen_build_inputs.md): Writes what the programs of a build were made from (`host/build_inputs_main.c`)
- [gen_patch_api](docs/cmd/gen_patch_api.md): Writes `patch_api_gen.h`, `host_api_fill.c`, `dll_thunks.c` and `patch_id.txt` from `dc.o`
- [gen_unifont](docs/cmd/gen_unifont.md): Writes the overlays' glyph table from GNU Unifont
- [paint_pack](docs/cmd/paint_pack.md): Packs the fighters' paintings and shouting drawings, the glow behind them, and the select screens' faces for the port
- [make_filter_sheet](docs/cmd/make_filter_sheet.md): Builds RGB PNG sheets from 24- or 32-bit BMP captures
- [sprite_export](docs/cmd/sprite_export.md): Exports sprites or an animation from a `PLxx_DAT.BIN`, with an optional rotated polygon
- [sprite_import](docs/cmd/sprite_import.md): Adds new sprites to a character file from a recipe
- [char_dat_build](docs/cmd/char_dat_build.md): Builds a character's `PLxx_DAT.BIN` from its sources, or checks the installed one
- [state_list_check](docs/cmd/state_list_check.md): Checks GekkoNet's state list against the build's bss variables
- [shot_coverage](docs/cmd/shot_coverage.md): Measures how well the move runner knows where a move's shots are
- [trace_compare](docs/cmd/trace_compare.md): Shows where the move runner's preview of one move leaves the game's per-tick trace of it
- [hit_audit](docs/cmd/hit_audit.md): Lists what decides a hit's outcome outside its hit row
- [decl_audit](docs/cmd/decl_audit.md): Lists the functions that two files of the game's source declare differently
- [rule_rows_dump](docs/cmd/rule_rows_dump.md): Writes what the tools read of the mod's 17 rule tables into a folder
- [mod_version](docs/cmd/mod_version.md): The mod's version in `VERSION`: show, the four bumps and `tag`
- [bead_push](docs/cmd/bead_push.md): Pushes the beads that changed to their GitHub issues
- [art_gdip](docs/cmd/art_gdip.md): The two art programs on Windows GDI+ (`dm0c_netplay_art` and `sel_label_art`)
- [test_netplay](docs/cmd/test_netplay.md): `test_netplay_e2e` and `test_netplay_match`, the two netplay tests that start the game
- [test_training_settings](docs/cmd/test_training_settings.md): The check of the training settings that `mvc2.cfg` keeps, run by hand with the port installed
- [mvc2_test](docs/cmd/mvc2_test.md): Starts the registered tests, answers from recorded results while they stand, and refuses redundant or over-long runs; runs one-off game probes
- [test_mvc2_test](docs/cmd/test_mvc2_test.md): The end-to-end check of the one way to test, by section
- [gen_movelists](docs/cmd/gen_movelists.md): The movelist pages generator: the build, `--changed`, `--dump-pages`, `--jobs` and `--check` modes
- [measure_movelists](docs/cmd/measure_movelists.md): The results lines (`RES`) and the stamps of measured moves, and `gen_movelists --stale-measured`
- [gen_sound_names](docs/cmd/gen_sound_names.md): Fills the sound names files from where each sound is used
- [gen_source_map](docs/cmd/gen_source_map.md): Writes `docs/source_map/`, the map of the source names

## Host generators

Every port build (native Windows included) builds its generators from the standalone `tools/c/host` project, eight source files (`proc.c` on Windows only) that do not link the tools library (`input_log_stub.c` defines the two `input_log_note_*` calls of `util.c` as empty functions),
with CMake 3.21+, a C compiler (the port's own on native Windows, a native host one elsewhere), zlib and GNU libunistring (1.4.2, Unicode 17, for the verified Python 3.15 glyph baseline).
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
