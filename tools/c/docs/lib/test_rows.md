# test_rows

Paths in this page are relative to `tools/c`.

- `test_rows`: the rows of a measurement (`measure_movelists --out-dir`), for [test_run](test_run.md).
- **Whole or not** (`test_rows_problem`): the game writes exactly one row for each `JOB` line, under the same move id (`training_measure_run_cli`).
  That holds for a move id with a wildcard (`sp_x:*` is one job with one row of that name), for a sweep, for a job that is skipped and for one whose line is wrong.
  So the rows must be those of the character's jobs in `tools/movelist_measure_jobs`, one each, and no others.
- Fewer or other rows, a row of another character, or any row `UNSELECTABLE` (a fighter could not be brought into the match) is no result, although the game ends with 0.
- **Compared** (`test_rows_diff`) by character and move over the 13 fields; the order and the `STAMP` lines do not count, and a field that an older row does not have counts as empty.
- **Accepted** (`test_rows_accept`): a row that is the same keeps its line, place and stamp, a row that changed is replaced in its place, a new one comes last, and one that is gone is left out.
