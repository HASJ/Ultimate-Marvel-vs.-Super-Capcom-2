# test_run

Paths in this page are relative to `tools/c`.

- `test_run`: what is due, running it, and the answers of `mvc2_test` ([its page](../cmd/mvc2_test.md)).
- `test_run.c` holds the answers (`need`, `run`, `show`, `accept`, `compare`) and the queue, `test_run_parts.c` the runs, `test_run_time.c` the limits, `times` and `log`, and `test_run_new.c` the start of a new test.
- One part goes this way:
  - its inputs are taken; a build that lacks a change is refused, and a result that stands is the answer;
  - otherwise it takes the lock of the part and its key, waits if another run has it, and looks at everything again: the other run may have answered it;
  - the command runs in a job of its own, which ends with `mvc2_test`, at Below Normal priority;
    `mvc2_test` itself keeps the priority it was started with, so `need` and `show` typed by hand work at Normal, and a run in the queue's slot stays at Below Normal: at Below Normal a loaded PC gave the looks no processor time for minutes;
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
  A script that is only given `{dist}` and starts games itself may keep their logs elsewhere: the folder holds one game and one patch, both compared with `build_inputs.txt` when they were copied.
  The copies and links are taken out before anything is recorded; what the game wrote there is kept with the record.
- With `{parts}` in the run line one command runs all due parts of one runner, under the locks of all of them.
  Each suite that the runner prints a result line for gets a record of its own, with all it printed, standard error included; a suite with `no result`, or in a share whose process did not end well, gets none.
  A suite that is known by its list ([test_inputs](test_inputs.md)) also gets none when the runner cannot list what it read.
- A suite in parts goes by its plain name too: `tools-full/whole_cast` is `whole_cast#1` to `#4`, for every command.
- `show` prints what a failed check says of its failure: its output when that has 20 lines or less, else the lines that name a failure, and those of the game's log.
- **Usual times.**
  The usual time of a part is the middle of its last three runs ([test_store](test_store.md)).
  A test's time is that of its parts as they run: side by side as its `pc` line says (for `{parts}`, as many as the runner starts: half the PC's processors, at most 8), and never less than its slowest part.
  A part without a time counts as the mean of the test's others.
- **Over the limit** (`test_run_time.c`): a test's due parts are refused when their usual time is more than a quarter over its limit, as two runs of the same work differ by up to that much.
  What is compared is the processor time of each part, not the clock: on a loaded PC the clock grows and the work does not.
  It counts for no more than the clock (a command of several processes) and for no less than a third of it (one that mostly waits).
  A record without a processor time counts by the clock.
  The whole cast is about 155 s that way at 4 side by side, its limit 180 s, and it is refused from 225 s on.
- With no time known one part runs first, its record is kept, and the rest is judged by it; a part that gave no result leaves the next one to go first.
- **Stopped**: a command that has used 3 times its usual processor time, though not before 10 s, as a short run may differ by more.
  One whose processor time is not known is stopped at 3 times the test's limit (times the PC's processors with `{parts}`).
  60 s without processor time and 4 hours by the clock stop any.
  Nothing is recorded of it (exit code 4), it gets a line in the log, what it printed is kept in `stopped.txt` beside the part's records, and the other parts go on.
  `part limit ms` and `least limit ms` in the store's `settings.txt` lower these limits; they are there for the test, and cannot raise them.
- **`--long`** takes away the limit of the test and those of processor time; **`--again`** runs what stands.
  Neither does the other's work.
  `--again` is answered by a result that ended after it was asked, so two sessions that ask at once cause one run.
  A repeat with `--again "flake: ..."` is refused when these inputs had one already; the record counts them.
- **Flaky**: a repeat that gives another verdict, or other rows, on the same inputs marks the part, and no result of it stands: `need` lists it until two passes in a row on the same inputs with `--again "fixed: ..."`.
  A suite that gave another answer is flaky also when it read other files this time: what counts is that the record before still stands.
  For a measurement two runs with the same rows count, whatever the accepted ones are.
  Only the part is marked, not the whole test: a part has its own command, inputs and record, and one flaky suite or character would otherwise make all the others run again each time.
  A run without a verdict changes no mark.
- **The queue**: the tests of a `run` whose due parts take 10 s or more by the clock, or whose time is not known, wait for a turn, all of them for the same one.
  The caller first answers the rest itself: what stands, what is refused, and the shorter tests, which run at once.
  Then it runs `mvc2_test` again with the due parts of the others through the command of the line `queue = ...` in `settings.txt`, with `--all` when one of these is `alone`.
  It holds no lock while it waits, passes the output on, and ends with the worse of the two exit codes; in its slot the new process looks at those parts again, so what another session did meanwhile is the answer.
  The moment of asking goes along in the variable `UMVSC2_TEST_ASKED`, not as an argument, because the queue knows a repeated command by its words.
  Without that line, or with `HEAVY_SLOT` set, it runs at once.
- `test_run_new.c` is `mvc2_test new`: it lists the tests that read some of the same inputs, then writes the file.
  A question on standard input is read from a file or a pipe, for 5 s at most; a keyboard is never asked.
  The file loads, and its command cannot be started until somebody writes the real one.
- The command gets the caller's environment without its `MVC2_*` variables, with `MVC2_TEST_RUN=1`.
  A test that reads the game also gets the standard settings of a game run (`test_run_settings`): no sound unless it `needs` it or the game's table marks the check `keeps_sound`, the teams of its `team` line (`MVC2_MEASURE_P1_PARTNERS`, `MVC2_MEASURE_P2`), kept-state resets, unsigned patches allowed, no focus.
- `TEST_JUDGE_VERSION` goes up when the code that judges a run or sets one up changes what a result means; every result is then due.
- `need` and `run` give one line to more than four parts of a test that do not stand for the same reason.
  The expected time counts parts that run side by side as such.
