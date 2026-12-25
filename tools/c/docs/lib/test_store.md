# test_store

Paths in this page are relative to `tools/c`.

- `test_store`: the recorded results, in one folder that all worktrees share: `test-store` beside the main checkout, or `MVC2_TEST_STORE`.
- A record is the folder `<test>/<part>/<key>/`: `report.md` (results, then run metadata), `inputs.txt` (each input with its hash), `output.txt` (what the command printed) `files/` (what it wrote into `{out}`) and `run/` (what the game left in `{dist}`).
  The report of a measurement says `ROWS` in place of a verdict.
- `settings.txt` in the store has lines `name = value`; `queue` is the command of the PC's queue, such as `queue = python C:/tools/heavy.py`.
  That command must wait for its turn, pass output and exit code through, and set `HEAVY_SLOT` for what it starts.
- A record appears whole or not at all: it is made in `.tmp` of the store and renamed into place.
  A report that is cut off, or inputs whose hash is not the folder's name, are no record: the test runs again.
- `test_store_last` gives the newest record of a part, which is how `need` can name the file that changed.
  `test_store_seconds` gives the usual time: the middle of the newest three records.
- `test_store_lock` lets one process at a time run a part on the same inputs.
  The lock is a locked file in `.locks`: Windows releases it when the process ends, however it ends, so nothing needs cleaning up.
- `.hashes` remembers the hashes of each checkout's files ([test_inputs](test_inputs.md)); deleting it only makes the next look slower.
- The folder of a run that was killed stays in `.tmp` until the next run of any test removes it.
