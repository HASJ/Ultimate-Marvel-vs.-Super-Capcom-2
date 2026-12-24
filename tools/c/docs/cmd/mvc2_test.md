# mvc2_test

Paths in this page are relative to `tools/c`.

- `mvc2_test` starts the registered tests (`tests/registry` of the repository) and answers from recorded results while nothing they depended on has changed (`docs/superpowers/specs/2026-12-24-one-way-to-test-design.md` in the repository).
- `mvc2_test need [--merge]` lists the parts that do not stand, why, and how long they usually take; `--merge` adds the tests that are only needed before a merge.
- `mvc2_test run TEST[/PART,...] ...` answers from the store or runs; `run --needed [--merge]` does that for the list of `need`, and `run --all` for every test.
- `mvc2_test show TEST[/PART,...] ...` prints a recorded result, and says whether it still stands.
- `--root DIR` before the command names the checkout; without it, it is the one around the current folder.
- Exit codes: 0 passed, 1 a test failed, 2 a usage error, 3 refused, 4 could not run (no result).
  When several parts differ, it is the highest one.
  `need` exits 0 also when parts are due, and 4 when some inputs could not be told.
- `MVC2_TEST_STORE` moves the store ([test_store](../lib/test_store.md)).
- The parts are [test_registry](../lib/test_registry.md), [test_inputs](../lib/test_inputs.md), [test_store](../lib/test_store.md) and [test_run](../lib/test_run.md).

`test_mvc2_test stand` checks all of this on a made-up repository.
