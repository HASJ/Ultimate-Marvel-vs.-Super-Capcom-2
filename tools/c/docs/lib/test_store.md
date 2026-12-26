# test_store

Paths in this page are relative to `tools/c`.

- `test_store`: the recorded results, in one folder that all worktrees share: `test-store` beside the main checkout, or `MVC2_TEST_STORE`.
- A record is the folder `<test>/<part>/<key>/`: `report.md` (results, then run metadata), `inputs.txt` (each input with its hash), `output.txt` (what the command printed) `files/` (what it wrote into `{out}`) and `run/` (what the game left in `{dist}`).
  The report of a measurement says `ROWS` in place of a verdict.
- `settings.txt` in the store has lines `name = value`; `queue` is the command of the PC's queue, such as `queue = python C:/tools/heavy.py`.
  That command must wait for its turn, pass output and exit code through, and set `HEAVY_SLOT` for what it starts.
- A record appears whole or not at all: it is made in `.tmp` of the store and renamed into place.
  A report that is cut off, or inputs whose hash is not the folder's name, are no record: the test runs again.
- `test_store_match` gives the newest record of a part that a question of the caller says yes to: so a suite that is known by the list of what it read finds any record that still fits ([test_inputs](test_inputs.md)).
  A first question, on the text of the inputs before it is checked or taken apart, passes over the records of other states quickly.
- A report is read once: the next question reads it again only when its stamp ([test_files](test_files.md)) is another one.
- `test_store_last` gives the newest record of a part, which is how `need` can name the file that changed.
- `test_store_usual` gives the usual time, by the clock and in processor time: the middle of the last three runs.
  A run on the same inputs takes the place of the record before it, which keeps the times of the two runs before.
  Records of the first `mvc2_test` say no processor time and stand like any other.
- `test_store_lock` lets one process at a time run a part on the same inputs.
  The lock is a locked file in `.locks`: Windows releases it when the process ends, however it ends, so nothing needs cleaning up.
- `overrides.txt` has a line for every override and every stopped run: UTC time, worktree, test and parts, `again`, `long` or `stopped`, the reason, and the seconds it took, with tabs between.
  Each line is one write at the end of the file, so the lines of several processes stay whole; tabs and line ends in a reason become blanks.
  An override lies in `.overrides` while its run goes on; when that process was killed, the next override or `mvc2_test log` writes its line, with `(its end was not seen: killed?)` and `-` for the seconds.
- `<test>/<part>/flaky.txt` is the mark of a flaky part ([test_run](test_run.md)).
- **Room**: a trace is a file in `files/` or `run/` of a record with `trace` in its name.
  Traces stay for the newest 3 records of a part and up to 5 GB in all, the oldest going first; the records stay.
  Every probe is a question of its own, so for probes only the 5 GB count.
  This is looked at after a run that left a trace; links are not followed, and a record whose lock somebody holds is left alone.
  `trace room bytes = N` in `settings.txt` lowers the 5 GB, for the test.
- `test_store.c` has the records and locks, `test_store_notes.c` the log, the marks and the room.
- `.hashes` remembers the hashes of each checkout's files ([test_inputs](test_inputs.md)); deleting it only makes the next look slower.
- The folder of a run that was killed stays in `.tmp` until the next run of any test removes it.
