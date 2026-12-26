# test_mvc2_test

Paths in this page are relative to `tools/c`.

- `test_mvc2_test [--report FILE] [SECTION ...]` is the end-to-end check of the one way to test (`docs/superpowers/specs/2026-12-24-one-way-to-test-design.md` in the repository), on files it writes itself in a scratch folder; `reach` also reads this checkout's sources.
  The sections named run, always in the same order; without a name all run.
  Four registered tests share them (`tests/registry/`): `front-door` runs most of them as its parts, four at once, `front-door-cpu` runs `cpu`, `front-door-sources` runs `reach` and `reads`, and `gate` runs `gate`.
  - `hash`: the hash of a file, exact and as code (`lib/code_hash.c`).
  - `build`: what a program was made from (`lib/build_inputs.c`), on small builds by the `ninja` on the PATH and the `gcc` that built the tools (`MVC2_COMPILER_DIR`).
  - `reach`: which files are one character's own (`lib/char_reach.c`), on a few made-up files and on this checkout's sources, which `git` lists.
    It needs no build of the game.
    After its checks it lists every shared character file with the reason, and each character that uses another's files.
  - `stand`: the registry, the store, and `need`, `run` and `show` of the `mvc2_test` beside it, on a made-up repository in a folder with a blank and an accented letter.
    Its tests are small scripts that count their runs; it uses stores and `git` repositories inside the scratch folder only, and needs neither the game nor its disc.
  - `cpu`: the processor time of a started program and its limits (`lib/proc.c`), on copies of the program itself.
    One check keeps the last processor busy for 8 s, and one keeps the watcher from looking for 6 s, as on a PC that sleeps.
    It measures against the clock, so it is a test of its own (`front-door-cpu`) and the parts of `front-door` do not run beside it.
  - `game`: `mvc2_test probe` and the run folder of a game (`lib/game_run.c`, `lib/test_probe.c`), on the repository of `stand` with a copy of the program itself as the game.
    After every way a run can end (done, stopped, killed) it compares the whole stand-in build, which the run folders linked to, with what it was.
    It needs neither the game nor its disc.
  - `measure`: a measurement, the game's self-checks and a runner's suites as registered tests (`lib/test_run_parts.c`, `lib/test_rows.c`), with that stand-in for the game, the built `measure_movelists` and a stand-in for the runner.
    It also reads this checkout's own registry and accepted rows.
  - `refuse`: redundant and over-long runs, flaky parts, the queue (with a stand-in), the override log, the room for traces and `mvc2_test new` (`lib/test_run_time.c`, `lib/test_run_new.c`, `lib/test_store_notes.c`).
    It writes the times of earlier runs into its records instead of waiting for them, so it takes about half a minute.
  - `traced`: suites whose inputs are what they read, on the repository of `stand` with a stand-in for the runner: which change makes which suite due, several records of one suite, another worktree, runs that leave no record, a suite in parts by its plain name, and what `show` says of a failure.
  - `reads`: the lists that the built `tools_c_tests` and `move_editor_tests` write (`tests/runner_reads.c`), for a few quick suites of this checkout.
  - `gate`: the suite runners and the game's self-checks do not start without `MVC2_TEST_RUN`, and what may start by hand still does: `--versus-rec-check`, runs of `MVC2_FRAMES`, `--training-char` and `measure_movelists`.
    The game looks for a refusal before the first line of its log, so a `--versus-rec-check` is stopped once its log has that line; the verdict of the check itself is not read.
    It starts the built runners and the installed game, so it is a test of its own.
- It writes a report in two sections to `FILE` or to the console: Results (each check, PASS or FAIL, the same on every run) and Run metadata (times, mod version, scratch folder).
- It exits 0 when every check passed, 1 when one failed and 2 on a usage error, such as an unknown section.
- A new section is a function and a row of the table `SECTIONS` in `cmd/test_mvc2_test.c`, and a name in one of the four registered tests; its checks may not name a scratch path or a time.
- `front-door` lists what its sections read of this checkout: `world_make` copies the data of the characters in `CAST` and builds their data file, which also reads their sources (`c_data_load_character`), and `measure` reads the registry and the accepted rows.
  A section that reads more, or another character in `CAST`, needs its files in the `reads` lines there.
