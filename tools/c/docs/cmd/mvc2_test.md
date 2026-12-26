# mvc2_test

Paths in this page are relative to `tools/c`.

- `mvc2_test` starts the registered tests (`tests/registry` of the repository) and answers from recorded results while nothing they depended on has changed (`docs/superpowers/specs/2026-12-24-one-way-to-test-design.md` in the repository).
  How to work with it is in [docs/TESTING.md](../../../../docs/TESTING.md); this page has every option.
- `mvc2_test need [--merge]` lists the parts that do not stand, why, and how long they usually take; `--merge` adds the tests that are only needed before a merge.
- `mvc2_test run TEST[/PART,...] ...` answers from the store or runs; `run --needed [--merge]` does that for the list of `need`, and `run --all` for every test but those that are run only when they are named (`when asked` in their file).
  It refuses what stands, what goes over the test's limit, and a build that lacks a change, and says how to go on ([test_run](../lib/test_run.md)).
  - `--again "<reason>"`, with names or `--all`: also what stands; `"flake: ..."` once on the same inputs, `"fixed: ..."` for a part that is marked flaky.
  - `--long "<reason>"`: over the limit; a run that needs both reasons takes both.
- `mvc2_test new NAME [--reads "INPUT ..."] ["QUESTION"]` lists the tests that read some of the same inputs, with their questions, and writes `tests/registry/NAME.txt` once it has the question, as an argument or on standard input.
- `mvc2_test times` lists every test with its usual time and its limit, the slowest first.
- `mvc2_test log` lists every override and every stopped run, the newest first.
- `mvc2_test show TEST[/PART,...] ...` prints a recorded result, and says whether it still stands.
- `mvc2_test accept MEASUREMENT[/PART,...]` writes the measured rows as the accepted ones and shows what changed; it takes only a result that stands, and runs nothing.
- `mvc2_test compare TEST[/PART,...] VERSION|KEY VERSION|KEY` says how two recorded results differ, rows or verdict, and runs nothing.
  A version means the newest result that was recorded on it; a key needs its first 8 digits.
  It exits 0 when they are the same, 1 when not, and 4 when one of them is not recorded.
- `mvc2_test probe [OPTION ...] JOBS` runs a job file ([its form](../../../../ports/docs/measuring.md)) in the installed game once and shows the rows; `mvc2_test probe [OPTION ...] -- ARG ...` runs the game with those arguments ([test_probe](../lib/test_probe.md)).
  - `--teams A,B/X,Y,Z`: player 1's two partners and player 2's team, as character ids.
  - `--trace` keeps a trace of the measured ticks; `--sound` leaves the sound emulation on.
  - `--frames N`, with `--`: the game ends after `N` frames.
  - `--build DIR`: another build than `ports/build-dist`.
  - `--long "<reason>"`: more than 25 s of processor time, through the PC's queue.
  - `--again "<reason>"`: although its answer stands.
- `--root DIR` before the command names the checkout; without it, it is the one around the current folder.
- Exit codes: 0 passed, 1 a test failed, 2 a usage error, 3 refused, 4 could not run (no result).
  When several parts differ, it is the highest one.
  A repeat that shows a part to be flaky exits with 1 even when it passed.
  `need` exits 0 also when parts are due, and 4 when some inputs could not be told.
- `MVC2_TEST_STORE` moves the store ([test_store](../lib/test_store.md)).
- The parts are [test_registry](../lib/test_registry.md), [test_inputs](../lib/test_inputs.md), [test_store](../lib/test_store.md), [test_run](../lib/test_run.md), [test_probe](../lib/test_probe.md) and [game_run](../lib/game_run.md).

`test_mvc2_test stand` checks all of this on a made-up repository, `test_mvc2_test game` the probes, with a stand-in for the game, and `test_mvc2_test measure` measurements, the game's self-checks and the suites of a runner; `test_mvc2_test refuse` checks the refusals, the queue, the log and `new`, and `test_mvc2_test traced` the suites that are known by what they read.
