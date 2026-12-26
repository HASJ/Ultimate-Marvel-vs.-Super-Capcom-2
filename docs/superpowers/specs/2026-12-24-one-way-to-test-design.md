# One way to test, measure and review: design

Status: approved by the user on 2026-12-24. The plan, `docs/superpowers/plans/2026-12-24-one-way-to-test.md`, shows what is built.

## Why

The user, 2026-12-24, after a measurement went from about 4 hours to 145 seconds:

- "we need design a way to standardize tests, measurements and reviews for this repo. it is getting out of hand."
- "we need a better way to devise new tests and how to optimize them when they take to long, while also preventing repeated tests whose results have not become obsolete."
- "it was very often the cause of a long test finishing only for a review to execute the same test again, when it should have done only a small fraction of it."
- "i've lost count of how many tests i had to ask the agents to cancel because they were taking too long, would be redundant or were simply unnecessary."

Asked how hard the system should stop an agent, the user chose: **refuse unless overridden**.

What the repo does today, and why a written rule was not enough:

- Two suite runners are registered with ctest. Every script, game self-check and measurement is started by hand, each its own way, so nothing sees all the runs.
- The 4 hours came from a session's own script that left the sound emulation on. The repo's `measure_movelists` turns it off, but nothing led the session there.
- "Is this result still good?" has three partial answers (the `.sum.txt` of the cast scripts, the `STAMP` lines of the measured rows, the stamps of `gen_movelists --changed`), each with its own key. None covers tests in general.
- "A pass stands until a change reaches the test" is a rule in prose. An agent has no way to look up which changes reach which test, so it reruns to be safe.

## Goals

1. One command starts every test and measurement of this repo, and it is the easiest way to do it.
2. A result is kept with what it depended on, and stands for as long as none of that changed: in another worktree, after a merge, after a rebuild, in a review, in another session.
3. After a change, one command says what is unproven and how long proving it takes, and runs only that.
4. A run that is redundant or too long is refused, with the reason and the way forward. An agent can override with a reason, and the user can read every override in one place.
5. Fast settings are the default for every game run, not something each script has to know.
6. A new test starts from a stated question and a check that no existing test answers it.
7. A review reads recorded results and spends its runs on what nobody ran.

## Not goals

- The trainer and Ultron projects (`rl-ai/`), and any other repository.
- Rewriting the existing suites or scripts. They are registered as they are.
- New unit tests. The user's standing rule holds: new tests are end-to-end, and the existing suites stay.
- Tests in CI. There are none today and this adds none.
- Tracking which functions a run executed. Whole files are precise enough while a full cast takes 145 seconds.

## What would make this a failure

- A result that is called good when a change did reach it. Where the system does not know, it must rerun, never skip.
- A gate so tedious that agents route around it.
- One more place to look, beside the old ones. The old ways are retired as each kind of test moves over.

## Approaches considered

1. **A front door in the repo: one program, one small file per test, one shared store of results (chosen).** It knows what each test reads, so it can answer "does this still stand?" and "what does my change need?". It costs the most to build, and tests have to be registered.
2. **Put it in the PC's job queue (`heavy.py`).** Every heavy command already goes through it. But it sees only command lines: it could refuse the same command twice, and could never tell that a merge did not reach a test. Short tests do not pass through it, and it serves other projects.
3. **Make tests build targets (ctest or ninja stamps).** The build tool then skips what is up to date. But it judges by file times inside one build folder, so a new worktree, a checkout or a merge makes everything out of date, and those are the reruns to stop. It has no word for "too long" and no reasons.

The queue stays what it is: the front door uses it, so agents no longer have to.

## The design

### Words

- **Test**: one registered question with a command that answers it. **Part**: a piece of a test that can run alone (one character, one suite, one scenario).
- **Check**: a test that passes or fails. **Measurement**: a test whose result is rows, compared with the accepted rows.
- **Probe**: a one-off game run to find something out. It is not registered and proves nothing later.
- **Input**: anything whose change could change the result.
- **Stands**: a recorded result whose inputs are all the same now.

### 1. The program: `mvc2_test`

A command of `tools/c` (`tools/c/cmd/mvc2_test.c`, its parts in `tools/c/lib/`), in C like its neighbours. The library already has the hidden process runner (`proc_run`) and SHA-256.

| Command | What it does |
|---|---|
| `mvc2_test need` | Lists the tests and parts that do not stand for this tree, why (which file changed), and the expected time. `--merge` adds the tests that are only needed before a merge. |
| `mvc2_test run --needed` | Runs that list. |
| `mvc2_test run <test>[/<part>,...]` | Runs one test or some of its parts. A part that stands is answered from the store. |
| `mvc2_test probe <jobs file>` or `probe -- <game arguments>` | One game run with the standard settings. |
| `mvc2_test show <test>[/<part>]` | The recorded result: what was checked, the rows, where the trace is. |
| `mvc2_test compare <test> <version or key> <version or key>` | Compares two recorded results; runs nothing. |
| `mvc2_test accept <measurement>` | Writes the new rows as the accepted ones, to be committed with the change that caused them. |
| `mvc2_test new <name>` | Starts a new test (section 6). |
| `mvc2_test times` | Every test with its usual time and its limit, slowest first. |
| `mvc2_test log` | Every override and every stopped run, newest first. |

What a session sees after changing one line of Shuma-Gorath's eyes (Ryu, Strider and Ken stand in every measuring run, so a change to one of them makes the whole cast due):

```
> mvc2_test need
measure-cast/2d          src/shl2d_00.c changed since v0.6.86.47.3  about 9 s
tools-fast/code_timing   src/shl2d_00.c changed since v0.6.86.47.3  about 1 s
2 parts to run, about 10 s. 190 parts stand.
Before a merge: 12 more parts, about 6 min (need --merge)
```

And when a reviewer asks for the whole cast on the same tree afterwards:

```
> mvc2_test run measure-cast
STANDS: 56 of 56 parts passed and nothing they read has changed.
  2d ran 14:20 today on this code; the other 55 ran on v0.6.86.47.3.
  Rows: mvc2_test show measure-cast
Nothing was run. To run it anyway: --again "<reason>"
```

(The numbers and suite names in both are examples.)

A result that stands exits with the recorded result's code (0 for a pass), so scripts carry on. A refusal has an exit code of its own.

### 2. The registry: one small text file per test

`tests/registry/<name>.txt`. One file each, so that two branches adding tests do not conflict.

```
name     measure-cast
asks     Does every move of every character still measure the same?
kind     measurement
parts    char                      # every character outside Abyss
run      measure_movelists --chars {part} --out-dir {out}
accepted tools/movelist_measured/char_{part}.txt
team     {part} with 00,27 against 00,05,27     # 00 plays with 05,27 and 27 with 00,06
reads    game:shared game:team tool:measure_movelists
reads    file:tools/movelist_measure_jobs/char_{part}.txt
when     change
limit    180 s for all parts
pc       4 at once, alone
```

- `reads` names inputs (section 3). `team` says who stands in the run; `game:team` is then the code and the data file of every one of them, so partners and opponents cannot be forgotten.
- `when` is `change` (needed after any change that reaches it), `merge` (needed before a merge to main) or `release` (once per roadmap version).
- `limit` is the time this test may take, all its due parts together. It is a limit for each test, not for a whole `run --needed`. Changing it is a commit like any other.
- A test that needs a slow setting says so with its reason, for example `needs sound: the check plays the game and compares the sound CPU's state`.
- A test that names no inputs reads everything: any change to a tracked file makes it due. That is the safe default, and the reason to write the line.

The suites of `tools_c_tests` and `move_editor_tests` are parts too, taken from the runners' own lists, so a new suite needs no registering. They make two tests, because their costs lie far apart:

- `tools-fast`, needed after every change: the suites on the runners' fast list.
- `tools-full`, needed before a merge: all the others, with a limit of 15 minutes. By the stored times (`tools/c/build/suite_times`, taken on a loaded PC) 79 of the 159 suites and suite parts take over 10 seconds, led by `whole_cast` and `pages_changed` with over 16 minutes each. They are the first candidates for section 7 (stage 5).

### 3. What a result depends on

Every input is identified by its **content**, never by time or place. The same content in another worktree or after a merge is the same input.

| Input | Identity |
|---|---|
| `game:shared` | Everything the build of the game reads that is not one character's own: sources, headers, the port's tables and generator scripts, the compiler and its options |
| `game:char/XX` | The sources of character XX and of any other character they refer to, and its data: the files of `data/` and the installed `PLXX_DAT.BIN` made from them |
| `file:<path or pattern>` | A file of the repo, byte for byte |
| `tool:<name>` | A program of `tools/c` that takes part in the run, by the sources it was built from |

- **Comments do not count in compiled code.** `game:` and `tool:` sources are hashed with comments and blank space reduced, so a comment edit makes no game run due. `file:` inputs count to the byte, because the suites that pin source text read the comments too. The stripper must know strings: the library's `csrc_strip_comments` does not, and would take the `"%s/*"` in `ports/port/net/replay_store.c` for the start of a comment and hide the code after it.
- **A character's files** are found by name (`s_plXX.c`, `plsXX_*.c`, `shlXX_*.c`, `atckXX.c` and the other per-character families). A file that fits no family is shared, so a forgotten family costs a rerun and never a wrong skip. References between characters are followed: a rough search found three such files (`s_pl1d.c`, `s_pl39.c`, `s_pl3a.c`).
- **Shared code that calls a character's file** makes that file shared, because it can then run in anybody's match: `caught_shock_wait` (`src/pl_main.c`) calls `pls38_02_set` whoever is fighting. The exception is a call made only for that character, such as the table set-up in `src/pl_sub.c`. Those calls stand in a short list in the repository, each looked at once; a call that is not on the list counts as shared. About 13 shared files make such calls today.
- **The version number is left out.** Every commit bumps `VERSION` and the build compiles it in, so counting it would make every game test due after every commit.
- **The suites record what they read.** The tools library can note the files a suite opens (`input_log`), when they are opened through its own readers (`util_*`). The runner turns that on for each suite and hashes the content of what was read. A suite's inputs are those files, its own source, the shared sources of `tools/c` and, for the editor, the port's sound sources it compiles in. A suite that opens files another way is moved to those readers first. One that is not, or that starts another program, declares its inputs in the registry or reads everything.
- **Every build says what it was made from.** The port build writes `build_inputs.txt`, one line per file it read with its content hash plus one for the compiler and options, and the install puts it beside `mvc2dc.exe` and adds the `data/` files each installed `PLXX_DAT.BIN` was made from. The build of `tools/c` writes the same for its programs. Tests take their `game:` and `tool:` inputs from these files, not from the tree. So:
  - an old, copied or frozen build is still known for what it is;
  - when the tree has a change the test reads and the build or the installed data does not, `need` says so and the run is refused: `the installed build does not have your change to src/pl_dmg.c: build and install first`, with the commands. Today such a run passes, and proves nothing.
  - a build made before this file existed can run probes, and its results do not enter the store.

### 4. The store of results

One folder on the PC, shared by every worktree, copy and session, outside the repository: `test-store/` beside the main checkout. `MVC2_TEST_STORE` overrides it.

- A record is `<test>/<part>/<key>/report.md`; the key is the hash of the inputs. The report has the two standard sections: **Results** (the same for the same inputs) and **Run metadata** (time, duration, version, worktree). Beside it lie the inputs with their hashes, which is how `need` can name the file that changed, and the rows or output.
- Failures are recorded too. The same test on the same inputs would fail the same way, so a failure also stands, and the answer shows it.
- A failure means the test ran and its answer was no. A run that could not do its work (a locked file, a program that did not start, a build replaced midway, a kill, a timeout) is not a failure: it leaves no result and may simply be started again.
- A record is moved into place whole, after the run has ended by itself.
- Two sessions asking for the same part at once: the second waits for the first and gets its result.
- **Space.** Rows and logs are small. Traces are not: the known-bugs work alone holds 1.9 GB of them. Traces are kept for the newest 3 records of a part, and the store removes the oldest beyond 5 GB. A removed trace leaves its record.

### 5. Refusals and overrides

| Case | Answer | Way past it |
|---|---|---|
| The result stands | Shows it and runs nothing | `--again "<reason>"` |
| A suspected flake | Runs once more. If the two results differ, the part is marked flaky: `need` says so and its results stop standing. The mark goes when the test was repaired and passes twice in a row with `--again "fixed: <what>"` | `--again "flake: <what looked wrong>"`, once |
| The expected time is over the limit | Refuses, shows the expected time and where it goes, and names the narrower runs that exist | `--long "<reason>"` |
| No time is known yet | Runs one part first and works out the rest from it, then applies the row above | |
| The build lacks the change | Refuses with the build commands | none: the result would be untrue |
| The run passes 3 times its expected processor time | Stops it, keeps the log, records no result | `--long "<reason>"` |

- **Limits.** A test without a `limit` line gets 5 minutes, for all its due parts together. Expected times are the middle of the last three runs.
- **Processor time, not the clock.** A run is judged by the processor time it used, because on a loaded PC the clock says little: Strider's file took 259 s one day and 50 s another. A run that uses no processor time for 60 s counts as hung.
- **The log.** Every override and stop is one line in `test-store/overrides.txt`: when, which worktree, which test, the reason, what it cost. The PC's queue session reads it in its hourly check and tells the user what is new, so the user sees overrides without asking.
- An agent's own caution ("to be sure", "final check", "review") is not a reason, and the refusal text says so. The program does not judge the words; the user does, from the log.

### 6. New tests

`mvc2_test new <name>` asks for the `asks` line first and lists the registered tests that read the same inputs, with their questions. The steps, in `docs/TESTING.md`:

1. Write the question in one line. If a listed test already answers it, add a part or a job to that test instead.
2. Find the answer with a probe, on the smallest case that shows it: one character, one move.
3. Show that it can fail: run it on a build without the change, or with the change undone. A test that was never seen failing is not registered.
4. Write the registry file with its inputs and limit. Widen from the smallest case only as far as the question asks.

Most questions end at step 2. A probe that answered its question is not turned into a test unless the behaviour has to keep holding.

**Probes** run at once when short: stopped after 25 seconds, as the known-bugs runner does now. With `--long "<reason>"` they go through the queue. A probe on the same build with the same job file and settings is answered from the last one.

### 7. Speed

**Standard settings of every game run**, applied by the front door:

- sound emulation off, kept-state resets on, no trace unless asked for;
- as many games at once as the PC has cores, the longest parts first;
- hidden, no focus, Below Normal priority, a run folder of its own;
- a clean environment: no `MVC2_*` variable of the caller and no personal `mvc2.cfg` reaches the game, and the teams are always written out. A caller's leftover team variables have already spoiled comparisons (F14, F20).

`measure_movelists` always works in `ports/build-dist` with fixed file names today, so games side by side would overwrite each other. It learns to take a run folder in stage 1.

A run expected to take over 10 seconds goes through the PC's queue by itself. The front door queues its own command line and does the work once it has the slot, so it starts, watches and stops the game itself. What it relies on: the queue's command (a line in the store's `settings.txt`; without it, runs start directly) waits for its turn, passes output and exit code through, takes `--all` for a run alone on the PC, and sets `HEAVY_SLOT` for what it starts. When that is set, because an agent queued `mvc2_test` by habit, the front door does not queue again.

**When a test is over its limit**, in this order:

1. Look where the time goes. A game run reports frames played, frames per second, the share spent on round restarts, the slowest jobs, and the time it waited. These are the numbers that explained the 4 hours.
2. Remove what does not serve the question (sound, restarts, drawing, repeated set-up).
3. Run parts side by side.
4. Cut the cases that answer nothing new.
5. Prove it: `mvc2_test compare` shows that the rows equal those of the slow way.
6. Only then raise the limit, in a commit that says why.

A test over its limit also gets a bead with the label `category::complaints`, once, with the numbers of step 1.

### 8. Reviews

For any agent that checks work, its own or another's (`docs/TESTING.md`, for briefs to point at):

1. Run `mvc2_test need`. Empty means the registered tests are done: do not run them again.
2. Read the records (`show`, `compare`) and judge them: is the right thing checked, do the rows say what the report claims?
3. Spend runs on what nobody ran: probes for the cases you suspect.
4. After a repair, run `mvc2_test run --needed`, which is only what the repair reached.

A plan that tries a change in a trial build and a writer who then types in the same change share the store: the same code gives the same inputs, so the proof is not run twice.

A report cites results as `<test>/<part>` and key instead of pasting output.

### 9. What closes the old ways

- `tools_c_tests`, `move_editor_tests` and the game's self-check and measuring flags look for a variable that the front door sets. Without it they stop and name the command to use. The move editor's Measure button and `measure_movelists` set it themselves, so the editor works as before.
- Runs with `MVC2_FRAMES` alone are not blocked: the player's own scripts and other projects use them. The rules send agents to `probe`.
- The refusal itself names the command to use and `docs/TESTING.md`, which is tracked. That matters because `AGENTS.md`, `GEMINI.md` and `.agent/rules/` are not in git and do not reach other worktrees.
- The rule goes in short form into the repo's agent rules (`AGENTS.md`, `GEMINI.md`, `.agent/rules/headless-test.md`, the root `CLAUDE.md`), pointing at `docs/TESTING.md`. Lines that ask for full suites after every round, or for repeating a proof, are taken out.

This refusal is switched on last (stage 4), so that no work under way is stopped.

### 10. Trust

- Unknown means rerun, in every rule above.
- Once per roadmap version, before the release commit, every test runs from scratch (`mvc2_test run --all --again release`). A test that fails there while its result stood has a missing input: that is a bug of its registry file, and is fixed there.
- The front door has one end-to-end test of its own, registered like the others. On a small made-up repository it shows: a pass stands; a change to an input makes exactly that part due; the same content in a second folder stands; a comment edit in game code does not make a run due; a stale build and stale installed data are refused; a locked file leaves no result; an over-long run is refused and then runs with a reason; a killed run leaves no result; the log has the overrides.

## Stages

Each stage is useful alone; its commits are split as the plan says.

- [ ] 1. The front door, the store, `build_inputs.txt`, and the first tests: the measuring of the cast, `tools-fast`, `tools-full`, the game's self-checks. Plus `probe`, and `docs/TESTING.md`.
- [ ] 2. Refusals, limits, the override log, and its line in the queue's hourly check.
- [ ] 3. The end-to-end scripts (`ports/tools/`: sections, paintings, graphics, tag, fight HUD, traces) and the standalone checks (netplay, environment list, state list, audits).
- [ ] 4. After the known-bugs work (`v0.6.90`) is merged: the old ways refuse, and the rules change.
- [ ] 5. The slowest tests are sped up as section 7 says, from the top of `mvc2_test times`.

Until stage 4 the known-bugs sessions keep their own scripts.

## Decided by the user

- One standard for tests, measurements and reviews, which prevents repeats, helps write new tests and helps speed up slow ones.
- Refuse unless overridden with a reason.
- Complaints go into the category `complaints` (`category::complaints`).

## My calls, open to correction

- A 5 minute limit for a test that sets none, 25 seconds for a probe, 3 times the expected processor time before a run is stopped.
- The cast's measurement after every change that reaches it: seconds for one character's own file, the whole cast (about two and a half minutes) for shared code.
- The fast suites after every change, the slow ones only before a merge, with 15 minutes for them.
- One full run from scratch per roadmap version.
- A failure stands like a pass, with one repeat for a suspected flake.
- The store outside the repo, shared by all worktrees, at most 5 GB.
- The old ways close only after `v0.6.90`.

## Left to the builder

- The exact syntax of the registry files and the layout of the library modules.
- How the parts of a measuring run are spread over games, as long as each part's rows equal those of `measure_movelists` today.
- How the build writes `build_inputs.txt`, as long as it is written by the build that made the program and not by the install.
- Message wording beyond what is quoted here.
