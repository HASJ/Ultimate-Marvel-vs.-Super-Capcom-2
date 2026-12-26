# Testing

One program, `mvc2_test`, starts every test and measurement of this repository.
It keeps each result with everything the result depended on, and the result stands until some of that changes: after a commit, a rebuild or a merge, in another worktree and in another session.
So nothing has to run twice, and what a change needs is a question it can answer.

In a new worktree, `ports/tools/worktree_build.ps1` builds and installs everything it needs, itself included.
Run it from anywhere in the checkout as `tools/c/build/mvc2_test` (below just `mvc2_test`); [its page](../tools/c/docs/cmd/mvc2_test.md) has every option.

## The five commands of a day

**1. After a change: what is unproven?** Build and install first; `need` says so when you forgot.

```
> mvc2_test need
front-door  the compiler and its options changed, and 25 more since v0.6.86.47.13  about 75 s
tools-fast  docs/TESTING.md is new, and 23 more since v0.6.86.47.13  about 5 s
2 parts to run, about 80 s. 70 parts stand, of which 28 failed: ...
Before a merge: 101 more parts, time not known yet (need --merge)
```

**2. Run just that.**
`mvc2_test run --needed`, or one test or part by its name.
A test of 10 s or more goes through the PC's queue by itself and waits there for its turn: do not put `mvc2_test` in the queue yourself.
The short tests of the same command do not wait with it: they run at once, and their answers come first.

```
> mvc2_test run --needed
STANDS: measure-cast/02 FAILED, and nothing it read has changed.
...
56 of 58 parts stand.
running tools-fast
PASS tools-fast in 5 s
Left: front-door.
Through the PC's queue, as this takes about 75 s. Waiting for its turn.
running front-door
PASS front-door in 2 min
```

**3. Read a result.**
A failed check shows what failed, a measurement the rows that differ from the accepted ones; `compare <test> <version> <version>` says how two results differ.

```
> mvc2_test show measure-cast/2d,05
measure-cast/2d  FAILED  ran 00:27 today on v0.6.86.47.13  key c89229c20ec0
measure-cast/05  FAILED  ran 00:25 today on v0.6.86.47.13  key f54a39727ffe
```

For a failed suite or self-check the lines that say what failed follow.
A suite in parts answers to its plain name as well: `mvc2_test show tools-full/whole_cast`.

**4. Try something out in the game.**
A probe is one game run with fast settings, hidden and in a folder of its own, stopped after 25 s of processor time.
A [job file](../ports/docs/measuring.md) says which moves to do; `probe -- <arguments>` starts the game with your own arguments.

```
> mvc2_test probe two.txt
teams: 00 with 05,27 against 00,05,27 (the standard teams)
RES	00	norm_5lp	OK	4	3	3	8	+4	+3		Launch	-
RES	00	norm_5mp	OK	6	4	4	16	-1	-6	st_from_hit,keep_act,chain	Launch
2 rows in 1.2 s, 1.2 s of processor time; 1258 frames after the boots, 53% of them round restarts.
```

**5. See what was overridden, and what is slow.** `mvc2_test log` and `mvc2_test times`.

```
> mvc2_test times
measure-cast  3 min    limit 3 min    56 parts, the slowest 01 36 s, 2a 35 s, 26 26 s
game-checks   2 min    limit 5 min    14 parts, the slowest netplay-match-check 2 min, savestate-check 2 min, training-check 36 s
tools-fast    5 s      limit 60 s
```

## When something else refuses

The suites (`tools_c_tests`, `move_editor_tests`), the game's self-checks (`mvc2dc.exe --text-check` and the others) and `--measure-movelist` start through `mvc2_test` only.
By hand they print the command to use and exit 2.
The scripts of `ports/tools` that use them, started by hand, report that refusal as a failure of theirs: start them as the test they are (`mvc2_test run super-tag`).
A check that takes a file goes through a probe: `mvc2_test probe -- --replay-verify FILE`.
Playing, `MVC2_FRAMES` runs, the move editor and `measure_movelists` start as always.

## When it refuses

It says why, and gives the command to go on. The exit codes are 0 passed, 1 failed, 2 wrong usage, 3 refused, 4 could not run, which is no result.

- **The result stands**: take it. A failure stands too: the same code fails again.
- **It looked like a flake**: `--again "flake: <what looked wrong>"`, once. A part that gives two answers on the same code is marked flaky, and none of its results stand until it was repaired and passes twice with `--again "fixed: <what>"`.
- **It takes longer than its limit**: run the part your question is about, or give `--long "<reason>"`.
- **The build lacks your change**: build and install. There is no way past this one, as the result would be about other code.

**What counts as a reason:** something outside the code changed (a new compiler outside the build, a repaired disc), the result looks wrong and you can say how, or the user asked.
"To be sure", "final check", "for the review" and "a new session" do not count: an agent's own caution is no reason.
The program does not judge the words; the user reads every one of them in `mvc2_test log`.

## A new test

1. Write the question in one line: `mvc2_test new <name> --reads "<inputs>"` shows the tests that read the same. If one of them nearly answers it, add a part or a job to that one.
2. Find the answer with a probe on the smallest case: one character, one move. Most questions end here.
3. See it fail once, on a build without the change. What cannot fail is no test.
4. `mvc2_test new <name> "<question>" --reads "<inputs>"` writes `tests/registry/<name>.txt`. Put its command in, all its [inputs](../tools/c/docs/lib/test_inputs.md) and its limit ([the words](../tools/c/docs/lib/test_registry.md)), and widen the case only as far as the question asks.

A new suite of the tools or the editor needs no file: `tools-full` finds it, lists what it reads and runs it again only when some of that changes.
Suites that read in a way the list cannot see are named in `tests/registry/tools-full.txt`; [what that is](../tools/c/docs/tests.md#what-a-suite-reads).

A script that starts games itself is a test too when it gives a verdict: `tests/registry/sections.txt` and the ones beside it show how it gets its run folder.
Not registered, because they give no verdict: `graphics_test.ps1`, `hop_trace.ps1`, `ken_dash_trace.ps1`, `hunt` and `fcreplay` (all in `ports/tools/`).
They are tools for looking, started by hand; for a look at the game itself use a probe.

## A test that takes too long

1. See where the time goes: the refusal has the slowest parts and, for a game run, the frames a second and the share of round restarts.
2. Take out what does not serve the question: sound, restarts, drawing, repeated set-up.
   A run started with `MVC2_PRESS=1:minimize,...` draws only the frames of `MVC2_SHOT` and plays all of them as before; drawing and showing the others is most of such a run's time.
   A run that needs no picture at all starts with `0:nodraw`: the game's drawing is dropped as it is asked for, which saves the work before the picture too (it is ignored in a run with `MVC2_SHOT`).
3. Run its parts side by side (`pc 4 at once` in its file).
4. Cut the cases that answer nothing new.
5. Show with `mvc2_test compare` that the rows are those of the slow way.
6. Only then raise its limit, in a commit that says why. File a bead with the label `category::complaints` and the numbers of step 1, once.

## A review

1. `mvc2_test need`. Empty means that the registered tests are done: do not run them again.
2. Read the records (`show`, `compare`): is the right thing checked, and do the rows say what the report claims?
3. Spend runs on what nobody ran: probe the cases you suspect.
4. After a repair, `mvc2_test run --needed` runs only what the repair reached.

A report names a result as `<test>/<part>` with its key instead of pasting output.
