# test_run

Paths in this page are relative to `tools/c`.

- `test_run`: what is due, running it, and the answers of `mvc2_test` ([its page](../cmd/mvc2_test.md)).
- One part goes this way:
  - its inputs are taken; a build that lacks a change is refused, and a result that stands is the answer;
  - otherwise it takes the lock of the part and its key, waits if another run has it, and looks at everything again: the other run may have answered it;
  - the command runs in a job of its own, which ends with `mvc2_test`, at Below Normal priority;
  - the inputs are taken again, and the result is recorded only when they are the same.
- Exit code 0 of the command is a pass and 1 a failure; both are recorded and stand.
  Any other code, a command that cannot be started, and a file `not-run` in `{out}` (its first line is the reason) are no verdict: nothing is recorded.
  A command that somebody else kills with exit code 1 cannot be told from one that failed.
- The command gets the caller's environment without its `MVC2_*` variables, with `MVC2_TEST_RUN=1`.
  A test that reads the game also gets the standard settings of a game run (`test_run_settings`): no sound unless it `needs` it, kept-state resets, unsigned patches allowed, no focus.
- `TEST_JUDGE_VERSION` goes up when the code that judges a run or sets one up changes what a result means; every result is then due.
- `test_run_queued` runs `mvc2_test` again through the PC's queue; only `probe --long` uses it so far.
- Not built yet: measurements, `{dist}` run folders, limits, the queue for registered tests, and running a standing result again.
  A test that needs one of the first two could not run (exit code 4).
