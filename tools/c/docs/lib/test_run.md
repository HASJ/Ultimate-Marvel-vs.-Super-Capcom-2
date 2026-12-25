# test_run

Paths in this page are relative to `tools/c`.

- `test_run`: what is due, running it, and the answers of `mvc2_test` ([its page](../cmd/mvc2_test.md)).
- `test_run.c` holds the answers (`need`, `run`, `show`, `accept`, `compare`), `test_run_parts.c` the runs.
- One part goes this way:
  - its inputs are taken; a build that lacks a change is refused, and a result that stands is the answer;
  - otherwise it takes the lock of the part and its key, waits if another run has it, and looks at everything again: the other run may have answered it;
  - the command runs in a job of its own, which ends with `mvc2_test`, at Below Normal priority;
  - the inputs are taken again, and the result is recorded only when they are the same.
- Exit code 0 of the command is a pass and 1 a failure; both are recorded and stand.
  Any other code, a command that cannot be started, and a file `not-run` in `{out}` (its first line is the reason) are no verdict: nothing is recorded.
  A command that somebody else kills with exit code 1 cannot be told from one that failed.
- A check with a `passes` line passes only with exit code 0 and that text in the game's log.
  It fails with exit code 0 without the text, and with exit code 1 when the log has a line with `FAIL`; without one the game could not start, which is no result.
  A check that fails because a suite runner lost a suite (`no result`, a child that did not end well) is no verdict.
- A measurement is judged by its rows ([test_rows](test_rows.md)); its command must end with 0.
  The record holds the rows and no verdict: pass or fail is worked out at each look against the accepted file as it is then.
  So `accept` needs no run, and accepted rows that came with a merge are judged again without one.
- Parts of a test run side by side, as many as its `pc` line says, the longest first: a character by the number of its jobs, any other part by its usual time.
  One thread takes the locks, looks at the inputs and records; the others only wait for the commands.
  A part that another process is running is left for later while there is something else to do.
- With `{dist}` in the run line each part gets the run folder of a game ([game_run](game_run.md)), `run/` in the folder of its run.
  The log must name the patch of `build_inputs.txt`, or it is no result; a self-check that plays no match may name none, but no other one.
  The copies and links are taken out before anything is recorded; what the game wrote there is kept with the record.
- With `{parts}` in the run line one command runs all due parts of one runner, under the locks of all of them.
  Each suite that the runner prints a result line for gets a record of its own, with its part of the output; a suite with `no result`, or in a share whose process did not end well, gets none.
- **The safety net**, for a command that hangs: it is stopped after 60 s without processor time, or once it has used three times the test's limit in processor time (times the PC's processors with `{parts}`), or after 4 hours by the clock.
  Nothing is recorded of it (exit code 4), and the other parts go on.
  `part limit ms = N` in the store's `settings.txt` lowers the limit of processor time; it is there for the test, and cannot raise it.
- The command gets the caller's environment without its `MVC2_*` variables, with `MVC2_TEST_RUN=1`.
  A test that reads the game also gets the standard settings of a game run (`test_run_settings`): no sound unless it `needs` it or the game's table marks the check `keeps_sound`, the teams of its `team` line (`MVC2_MEASURE_P1_PARTNERS`, `MVC2_MEASURE_P2`), kept-state resets, unsigned patches allowed, no focus.
- `TEST_JUDGE_VERSION` goes up when the code that judges a run or sets one up changes what a result means; every result is then due.
- `test_run_queued` runs `mvc2_test` again through the PC's queue; only `probe --long` uses it so far.
- `need` and `run` give one line to more than four parts of a test that do not stand for the same reason.
  The expected time counts parts that run side by side as such.
- Not built yet: the test's limit as a judgement, the queue for registered tests, and running a standing result again.
