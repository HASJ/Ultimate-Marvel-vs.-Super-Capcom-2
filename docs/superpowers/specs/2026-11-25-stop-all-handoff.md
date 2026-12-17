# Handoff: all work stopped at 19:09 on 2026-11-25

The user stopped everything ("stop everything. write handoff for the tasks at their current point. i will restart everything"). This file is the state of each task at that point and what each restarted agent needs. It replaces `2026-11-25-round9-crash-recovery-handoff.md` as the place to start; that file keeps the history of the first crash.

This file is untracked and is never staged.

## State on 2026-11-26, 14:10, a new supervisor session (read this first, then the 10:55 block)

The supervisor is Magneto (Facade `a12@dudu`, Fable). Head `bd9d7e3` `v0.6.24.43.5` (at 18:18: the user chose no Python test run, the install now signs with `tools/c/build/sign_patch_manifest.exe`, the workers Tenon, Lintel and Truss are stopped and their seven worktrees removed; the next task, asked at 18:06, is to remove the dependencies on the Python tools, starting with a report of what needs them; at 17:58: THE PORT IS COMPLETE: the page tests landed, 46 suites, 52,838 checks, 0 failures, `tools_c_tests` linked with `--large-address-aware`; what is left is the user's: the deferred Python test run, `ports/CMakeLists.txt:821`, the worktree cleanup; at 17:01: the notes on `pages_forms` fixed; at 16:58: DOC, the doc lines and comments, and TP2, the suites `pages_rearm` and `pages_forms`, landed; 43 suites; at 16:48: the generator is in C whole, GM2c, after the use-after-free fix `8964605`; the 59 pages and the 356 tracked files are byte-equal without `--pages`; every tool of v0.6.50 is now in C, and the page tests (TP) and the doc lines (DOC) are what is left; at 15:56: GM2a, the timing half of the generator, and with it CX, the calculator's replay with all three stages, equal for 59 characters; before it INV modules 1 to 4 landed: `sel_pose`, `sel_move_names`, `form_palettes`, `sign_patch_manifest` on Monocypher 4.0.2 vendored in `tools/c/third_party`), nothing pushed. Open question for the user: `ports/CMakeLists.txt:821` still runs `tools/sign_patch_manifest.py`; switching it to the C program needs `tools/c` built before the port's install.

- THE USER ORDERED (14:02): "DO NOT run the slow python tests. finish the C port and then test". No Python test runs anywhere, in no brief. A permission check also refused the supervisor's run of `gen_movelists.py --check`: not worked around. The rule for workers is `tasks/facade-workers.md` in the C port's SDD folder (Python runs only for a brief's reference script, once).
- [x] SPLIT landed: `00ccd92` `v0.6.24.31.0` (the 13 files, the two folders, the two old files removed). Checked with the C checker only (`CHECK PASS 59 characters`, and 3 characters for `00,2b,17`). Not run: the Python `--check`, the full generator run, the subset run, the measurer scratch script, every Python test.
- [x] The C checker landed: `0196de6` `v0.6.24.32.0` (`tools/c/cmd/gen_movelists.c`, a README line). One build (0 warnings), one run (30 suites, 41,732 checks, 0 failures).
- The roster the user set: one Opus high reviewer, one agy for complex code, one Codex `gpt-6.2-sol` medium and one Opus medium for coding; an Opus medium takes the place of the agy or the Codex worker when its limit is hit. The user had started Widget (agy), Shaft (codex), Motor and Jet (claude) in Facade. They are outside the supervisor's creation tree (YOLO is off) and Facade refuses its messages to them, so the supervisor started its own four with the same roster. The user was told and has not ruled yet.
- THE USER ORDERED (15:09): "use a opus high subagent that reports back to you for reading/reviewing while you just accept and commit". So:
- [/] Loupe (`a14`, claude opus high, read only) reads every worker report and diff and sends a verdict (LAND, LAND AFTER FIXES, DO NOT LAND) with the final README lines; the supervisor applies, builds, runs the C checks and commits. Verdicts in `review/`: SPLIT, MSPLIT, GM1, FX, FL, INV1, INV23, INV4, GM2a, GM2c.
- [x] RR2 landed: `31b6f17` `v0.6.24.35.0` (Truss; the machine and the run; the core-stage replay equal for 59 characters, 1,901 calls, replayed again by the supervisor).
- [x] FX landed: `464301c` `v0.6.24.38.0` (Truss; the effects stage; sweep and `--stage fx` replay equal for 59 characters).
- [x] GM2a landed: `aef6b7d` `v0.6.24.42.0` (Truss; `gen_build_timing`; the `fill_timing` replay and the `--stage full` replay equal for 59 characters; references in `wt/calc-fx/handoff`).
- [x] Truss (`a15`, agy, Gemini 4 Neon (High)): hit its usage limit at about 17:17 on 2026-11-26 (resets about 19:05). Its page tests (`test_pages_movelists.c`, `test_pages_routine_run.c`) pass in the main checkout uncommitted; Loupe's review `review/review-TP.md` is LAND AFTER FIXES; Truss's fix edits in `wt/calc-fx` were never built and Tenon finishes them.
- [x] GM1 landed: `9649a37` `v0.6.24.36.0` (Lintel; the generator's second half and the measurer; the C generator on the 59 recorded pages writes the 356 tracked files byte for byte; the game launch never run). The recorded pages are `wt/calc-gm/handoff/gm-pages` (59 JSON files): GM2 and CX need them.
- [x] RA2 landed: `dd1e077` `v0.6.24.37.0` (Lintel; `lib/rearm_run.c`; 747 real calls equal).
- [x] Lintel (`a16`, codex gpt-6.2-sol medium): stopped at 15:45 with 11% of its weekly limit left (reset 2026-11-30 09:31). Its rows half of GM2 (never linked) and its `handoff` (`gm-pages`, `gm2-tracked`, `gm2_compare.mjs`) stay in `wt/calc-gm`; Tenon took them over. It only answers questions.
- [x] MOVE landed: `6fedd7c` `v0.6.24.33.0` (Tenon; `measure_movelists.py --moves`; checked by a scratch script on the pure functions, no game run). `tasks/patch-MOVE.diff` went to Lintel.
- [x] MSPLIT landed: `6ce1b91` `v0.6.24.34.0` (Tenon; the three folders `docs/movelists/mismatches/`, `mismatch_causes/`, `mismatch_triage/`; checked with the C build, the C runner, the C checker and the C gate, no Python test). The round-9 kit helper `causes_add.py` now writes the folder (the old one is `causes_add.single-file.py` beside it).
- [x] FL landed: `dff0ffa` `v0.6.24.39.0` (Tenon; the float stage; `routine_run_hooks.c` is core, float, effects). The calculator's three stages are in C; the replay with all three (CX) is Truss's next message.
- [x] INV landed (Tenon): the inventory `inventory-2026-11-26.md` and modules 1 to 4.
- [x] GM2c landed: `8964605` (the fix) and `ef444b4` `v0.6.24.43.0` (Lintel's rows half joined by Tenon).
- [x] TP landed: `4bef328` (Truss's two suites finished by Tenon, Tenon's `pages_movelists3`). Tenon (`a17`, claude opus, xhigh since 17:37 on the user's order) is idle in `wt/calc-fl` (at `66e9ee2` with landed files uncommitted: nothing there is unlanded).
- [] Next: CX's result from Truss (the `--stage full` replay for 59 characters), the two halves of GM2 (land the timing half, send its patch to Lintel, then the page comparison and the rows half), Tenon's modules one by one, then the tests in C and the Python test run the user deferred ("finish the C port and then test"): ask before it.
- Still only after asking the user: the real two-instance netplay run, any Python test run, the worktree cleanup (now also `wt/split2`, `wt/calc-rr2`, `wt/calc-gm`, `wt/move`, `wt/msplit`, `wt/calc-fl`, `wt/calc-fx`).

## State on 2026-11-26, 10:55, stopped again by the user (then the 10:13 block)

A new session resumed the deferred list at 10:25 with two Opus `worker` subagents. At 10:40 the user said "stop after the worker finishes its current task", at 10:52 "kill the test", at 10:54 "kill and stop all tests". Nothing runs: no worker, no test, no `python` of this work. Head `6300f37` `v0.6.24.30.0`, nothing pushed.

- [x] RR1 landed: `6300f37` `v0.6.24.30.0` (Purlin, `tasks/task-RR1-report.md`, DONE_WITH_CONCERNS). The model dump is equal for 59 characters and `parse_expr` on 131,700 expression texts of 676 source files. One build (0 warnings), one run (30 suites, 41,732 checks, 0 failures). Not compared by any output: the value functions, the work get and set, `_wrap` and `_s32`, the layouts; RR2's replay is their first test. `handoff/py/calc_fmt.py` is not written and goes to RR2. The tests left to RR2 are listed in the report.
- [/] SPLIT is NOT landed. It is in the new worktree `wt/split2` (detached at `a1ac2db`, uncommitted, with the disc files): the diff of `wt/split` applied clean, the two folders made by `split_once.py` from the head's files (byte-equal to `wt/split`'s, `INVARIANT PASS`), the two old files deleted, the leftover comment of `tools/test_movelists.py` re-pointed, the adapted `tools/c/cmd/gen_movelists.c` copied, the C built. Mortise was stopped during the tests. Not run on the head: `--check` in Python and in C, the full generator run into a scratch out-root, the subset run, the measurer scratch script, the C test runner. The state is at the end of `tasks/task-SPLIT-report.md`. `wt/split` (at `f6c84a8`) is superseded by `wt/split2`.
- THE USER STOPPED THE TESTS: `move_editor.test_editor_data` had run 16 minutes at a full core when the user had it killed. Do not put a Python test run of a calculator test file into a worker's brief again without asking the user; the SPLIT brief's "Verify" list names `move_editor.test_editor_data` and classes of `test_movelists.py`.
- [] To land SPLIT: decide with the user which checks still run (the cheap ones are `--check` in Python and C, seconds each; the full generator run is about 6 minutes). Then, in the main checkout: plain `git apply` of `git -C ../wt/split2 diff -- <the 13 tracked files>`, copy the two folders, `git rm` the two old files, commit; then copy and commit `tools/c/cmd/gen_movelists.c` (the untracked copy in the main checkout is Codex's first version and still reads the old jobs file) with its README line.
- [] THE USER ASKED (2026-11-26, 10:37): "instead of running the entire movelist measuring suite, measurements should be able to be made for a singular move, if needed." Task MOVE, after SPLIT lands and before GM1 ports the measurer: `tools/measure_movelists.py --moves XX:move_id[,...]` (the keys of the mismatch list, such as `14:sp_seiten:HP`) sends the game only those `JOB` lines, merges only those rows and regenerates only those characters' pages. Today the measurer selects whole characters only (`--chars`, `--all`) and regenerates all 59 pages afterwards. Not started; no brief.
- [] After SPLIT and MOVE: MSPLIT (Tenon, `wt/msplit`, `tasks/task-MSPLIT-brief.md`) and GM1 (Lintel, `wt/calc-gm`, `tasks/task-GM1-brief.md`). MSPLIT changes `merge_mismatches` and `render_mismatches`, which GM1 ports: GM1 takes those two last, from the head after MSPLIT lands. Both briefs' "Verify" lists hold Python test runs and a 6-minute generator run: trim them with the user first.
- [] After RR1 (landed): RR2 (no brief yet; its entry is in `plan-calculator.md`, and `tasks/task-RA1-brief.md` is the model for a replay brief), then FL beside FX, RA2, CX, GM2, the tests.
- Still only after asking the user: the real two-instance netplay run, the long Python run, the worktree cleanup (now also `wt/split2`). The port checks are never run unasked.

## State on 2026-11-26, 10:13, session closed (read this first; the sections below are the history)

- Head `a1ac2db` `v0.6.24.29.2` (the Midare Zakura fix `47aa4a6` and its regenerated files `a1ac2db`, see the round 9 line below; before it `084ff09` `v0.6.24.29.0`: the two netplay tests in C, built and byte-compared, their real run not done; before it `c52637a` `v0.6.24.28.1`: lane 9e landed as `1eab48a` and `c52637a`: 316 real rows, 236 explained, 80 open, gate base then `kit/base-22.json` (now `kit/base-23.json`, the list at `a1ac2db`); its 19 gate problems are accepted exceptions, 17 of them block values that became blanks; round 9 has no lane left; before it RA1 `ed48503`; before it FD4 `b6c06cd`; before it `0eaa7a1` `v0.6.24.25.0`; FD1 `5162ecd`, SH `ca15c55`, FD3 `0eaa7a1` landed after FC `f6c84a8`), nothing pushed. Since `65da80d`: Task 11 `8c55aa4`, Task 14 `49db339`, FD0 `57ddc67`, CT1 `ad9cab6`, lane 9b `264626b` and `ac74b7e`, Task 16 `0291553`, Task 15 `b35260b`, Task 17 `9babefc`, CT2 `6e948fe`.
- The user's rulings of 2026-11-26: bump and tag with `tools/c/build/mod_version`; no reviewer agent (the supervisor reviews only where it judges one needed); a port is accepted when it equals the Python on the real data and its tests pass, and findings on inputs that do not exist go to `follow-ups.md` in the C port's SDD folder; look for a library before writing a component from zero (`tasks/common.md`); no status line. The user asked why the generator is not ported yet: from now the worker slots go to the path to the generator, and no new side task starts ahead of it.
- THE USER DEFERRED THE REST (2026-11-26, about 09:24): "defer the rest of the tasks after round 9's end to a later session." Nothing runs. The supervisor stopped Mortise and Purlin mid-task; no process of theirs is left. A later session starts from here:
  - [/] SPLIT (the measure files per character), `wt/split` at `f6c84a8`, uncommitted, report `tasks/task-SPLIT-report.md`. Done there: the tools, the tests' edits, the docs, the C checker, the two folders (59 files each), the invariant, `--check` Python against C. Not done: the full generator run into a scratch out-root (started, result not recorded), the subset run, the measurer scratch script, the changed tests, the C test runner. To land: merge its diff over lane 9e (`gen_movelists.py`, `test_movelists.py`, `test_routine_run.py` and the old jobs file changed on the head) in a scratch worktree, run `wt/split/handoff/py/split_once.py` on the head's two old files, delete them, commit; then commit the adapted `tools/c/cmd/gen_movelists.c` (the untracked copy in the main checkout is Codex's first version and still reads the old jobs file).
  - [/] RR1 (`routine_run` part 1), `wt/calc-rr` at `c52637a`, report `tasks/task-RR1-report.md`. Stopped about 17 minutes in: `lib/routine_run.h` in progress, the other files are first drafts or empty, nothing built or compared. A new worker starts from the brief and reads what is there.
  - [] After SPLIT: GM1 (Lintel, `tasks/task-GM1-brief.md`) and MSPLIT (Tenon, the mismatch files per character, `tasks/task-MSPLIT-brief.md`).
  - [] After RR1: RR2, then FL, FX, RA2 (the `run_` functions of `rearm.py`), CX, GM2, the tests.
  - [] The real run of `test_netplay_e2e` and `test_netplay_match` (it starts two game instances; the commands are in `tasks/task-NP-report.md`): ask the user first.
  - Round 9 is closed: no lane left, 316 real rows, 236 explained, 80 open and listed in `docs/movelists/mismatch_triage.md`. The roadmap's v0.6 lines carry the new numbers in the working copy only (the file holds the user's own uncommitted lines and is never staged). Left from the round, each only after asking the user: the long Python run. THE PORT CHECKS ARE NOT OWED AND ARE NEVER RUN UNASKED (the user, 2026-11-26: "don't automatically run the port checks ever again, only if i ask when there is a bug. waste of time."); the run started at 09:55 was stopped after 10 of 15, all 10 PASS. `14:sp_seiten:HP` agreed before lane 9e (-33) and is a blank now. Sakura was measured again (2026-11-26, the user's pick): lane 9e had split Midare Zakura and Dark Midare Zakura into a light and a heavy row, the light row (-16 on block) is a level no input plays (236+PP and 236+KK hold a heavy button, `src/pl_com.c:1375-1376`), and 4 tests of `move_editor/test_form_pages.py` failed on the head since `1eab48a`. Fixed in `47aa4a6` (a hyper pressed with both buttons of its group runs at the heavy level; only Sakura's files changed) and `a1ac2db`: one row per form again, measured -33 on block, the 4 tests pass, gate 0 problems. The list holds 594 rows (the two rows are back with a difference in the hit label only, DM6 against KD, which is not a real disagreement); 316 real rows, 236 explained, 80 open, as before.
  - Landed in this session: FD1, SH, FD3, FD4, RA1 `ed48503`, lane 9e, NP `084ff09`, the Midare Zakura fix `47aa4a6` and `a1ac2db`. The worktree cleanup still waits for the user.
- THE USER RULED on 2026-11-26: "don't make monolithic files like tools/movelist_measured.txt and tools/movelist_measure_jobs.txt split it by characters" and "i meant when executing the measure jobs, don't make monolithic files. or any other tool or job that would result in a monolithic file. split its results into smaller ones." Task SPLIT does it for the measurer and the generator's jobs. The rule is in `tasks/calc-rules.md`. Next after lane 9e lands: the mismatch files under `docs/movelists/` per character (Python and the C `mismatch_triage`).
- A Codex worker the user ran left `tools/c/cmd/gen_movelists.c` (the `--check` mode in C) untracked in the main checkout. It is not committed: Mortise adapts it to the per-character files in `wt/split`, and it is committed with that task. The `.gitignore` change in the main checkout is not the supervisor's: never staged.
- When SPLIT lands: lane 9e changes the old jobs file, so run `wt/split/handoff/py/split_once.py` again on the head's files instead of copying the folders. ED0 is done: `design-editor.md` (Tcl/Tk 8.6 embedded from C, eight tasks, rulings in its 4.7). The briefs and the shared rules `tasks/calc-rules.md` are in the C port's SDD folder.
- [x] Landed: Task 16 (SHA-256 from Windows `bcrypt`), Task 15, Task 17 (the art scripts on GDI+), CT2. Each: copy, one build and one test run, commit.
- [] Land lane 9e when Rasp reports (recipe in the round 9 ledger; next base `kit/base-22.json`). Then round 9 closes: the open rows stay listed in `docs/movelists/mismatch_triage.md`; the long Python run and the 15 port checks only after asking the user.
- [] When 9e has landed: move `wt/calc` to the new head and start RR1 (Purlin, `tasks/task-RR1-brief.md`); make `wt/calc-gm` and start GM1 (Lintel, `tasks/task-GM1-brief.md`, the generator's writers on recorded pages).
- [] Land SH and FC when they report. Then RR2, FL, FX, RA, FD1 to FD3, GM2 (`plan-calculator.md`), one worktree per task.
- [] Then the tests and the netplay tests (ask the user before their two-instance run). The move editor is NOT ported: the user ruled on 2026-11-26 that it stays as it is (Python), with its data layer; `design-editor.md` is shelved.
- Ledger: 341 real rows, 236 explained, 105 open.

## What was stopped, and how

- [x] Watt `#a210`, Bit `#a211`, Magneto `#a212` and Glide `#a213`: stopped with Facade `stop_agent` at 19:09, about three minutes after their restart. Their processes are gone.
- [x] Meter's background session (pid 21072, Claude session `0b8e7052-fd15-4919-b71c-a77b51c485d1`) and its process tree: ended with `taskkill /T /F`. It had two workers running. It did not hand over.
- [x] Drone's two background shells (the 9a test run and the Meter watcher) and the test's leftover `python` process.
- [x] Checked after the stop: no `python`, `gcc`, `ninja`, `mvc2dc` or test process of this work is running.
- Left running on purpose: Drone's own session (`#a209`), the Agent Mail server (8765) with its dashboard (8766), an idle Claude Code daemon (pid 30168, no children), and the worktrees of other sessions (`abacus`, `filament`, `harbor`, `relay`, `visor`).

## Why the agents kept dying

- **18:33 to 18:36, the second crash: Windows ran out of commit memory.** System log, Resource-Exhaustion-Detector event 2004 at 18:32:47: `SWGR-Win64-Shipping.exe` (a game, pid 23548) held 14.5 GB of a 35.7 GB commit limit. Two `pwsh` processes died with `OutOfMemoryException`, Bit exited at 18:33:37, and at 18:36:49 the Facade daemon ended Watt, Glide, Shuttle and Magneto.
- **17:46, the first crash:** the Facade terminal daemon restarted. The Windows logs have no memory event near it. The cause is not shown.
- The page file is fixed at 12 to 16 GB (`J:\pagefile.sys`). The same event happened on 2026-11-23 with `rustc`. Running that game beside five agents can hit the limit again.
- At the stop: 12 GB of RAM and 16 GB of commit were free, and the game was not running.

## The repository

- Main checkout `J:/Users/Dudu/Documents/Programas/XMvSF2/mvc2-naomi-dc`, branch `feat/v0.6-training-mode`. At the stop the head was `04644a3` (`v0.6.23.23.1`); after the restart it is `412a7d2` (`v0.6.24.9.1`): the nine C port commits up to `7b7ba3b` (`v0.6.24.8.0`), which change only `tools/c/`, `.gitignore` and `VERSION`, then lane 9a's two commits. At 23:55 it is `65da80d` (`v0.6.24.12.1`): on top came Tasks 10, 12 and 13 of the C port and a fix to its float parser. `main` is at `7d171a4`. Nothing is pushed.
- Staged or modified by the user, never to be staged by an agent: the character balance doc and the roadmap (`MM`; the roadmap also holds the uncommitted v0.6.50 edit).
- Worktrees of this work, all detached and uncommitted: `wt/mm-run3` (9a fixes, `63acbf5`), `wt/mm-shot` (9b, `63acbf5`), `wt/tools-c` (C port, `63acbf5`), `wt/mm-run2` (9a as Prism reviewed it, `7d171a4`). `wt/mm-adv2` and `wt/mm-harness2` are landed lanes.

## The roster the user set (18:10)

| Agent | CLI, model, effort | Role |
|---|---|---|
| Drone | Claude | Supervisor of round 9 and of the C port. Plans, reviews, integrates, commits. |
| Watt | Claude, opus, xhigh | Read-only reviewer (Prism's task). |
| Glide | agy, Gemini 4 Neon (High) | Lane 9b, the shots (Scout's job). |
| Bit | Claude, opus, xhigh | Lead of the C port, with two Sonnet 5.5 high implementer subagents he reviews. |
| Magneto | Codex, gpt-6.2-sol, high | "Continues Meter's". Drone's reading: third implementer under Bit. Not confirmed by the user. |
| Shuttle | Claude | No task given. Not restarted. |

Agent numbers change at every Facade restart. Every brief addresses agents by name (`@Drone`, `@Bit`, `@Watt`, `@Glide`, `@Magneto`).

## Round 9: the open movelist mismatch rows

SDD folder: `.superpowers/sdd/2026-11-24-movelist-mismatch-fixes/` (git-ignored). Ledger: `progress.md`. Rules for workers: `constraints.md`. Current gate base on the head: `kit/base-19.json`. Worktrees at `63acbf5` gate against `kit/base-18.json`. Ledger count: 362 real rows, 303 explained, 59 open.

- [x] Lane 9d landed (`8250ee6`, `63acbf5`).
- [x] Lane 9c landed (`df23e94`, `04644a3`).
- [x] **Lane 9a (the routine run) landed after the restart: `ef69a03` (`v0.6.24.9.0`) and `412a7d2` (`v0.6.24.9.1`).** Ledger: 347 real rows, 256 explained, 91 open. New gate base: `kit/base-20.json`. Three Sabretooth rows (`2b:sp_berserk:LP`, `:HP`, `2b:sp_clawx:*`) have a computed block that 9c's stepper moves; they are open and go with the shared-stepper question.
  - [x] Code, report and cause files are written: `handoff/task-9a-fix-report.md` (`STATUS: DONE_WITH_CONCERNS`), `handoff/causes-9a.json` (12 entries), `handoff/causes-9a-remove.json` (37 keys to remove from the ledger), `handoff/gate.txt`, `handoff/check.txt`.
  - [x] All nine source files pass `git apply --check` on `04644a3`.
  - [x] Tests: everything passed. The six classes of `test_movelists` that had no result (`CommandRowTests`, `MergeResultsTests`, `MeasureRunnerTests`, `FormMoveRowTests`, `ComputedColumnNoteTests`, `StartRoutineRowTests`) ran once after the restart, each as its own command: 25 tests, all pass (`wt/mm-run3/handoff/owed-<Class>.txt`). The report's "Tests" section lists every run.
  - [x] Review Part 2: `review-9a-part2.md`, LAND AFTER FIXES, 0 blockers, 1 fix (four citations, corrected in `handoff/causes-9a.json` before the merge), 7 notes.
  - [x] Landed on `7b7ba3b` by the supervisor. Tests once on the head: 331 calculator tests and `StarterPageTests` (18) pass.
- [/] **Lane 9b (the shots), in `wt/mm-shot`.**
  - [x] Items 1 to 7 of 9, by Scout, written up in `handoff/task-9b-report.md`.
  - [] Items 8 and 9, `handoff/causes-9b.json` (now `{}`), the verify steps, the row table, the lists "Measure again", "Stale entries" and "Overlaps", the final `STATUS:` line. Brief: `task-9b-continue-brief.md`.
  - Two Glides were stopped. They changed no source file. The second saved `handoff/scout-tools.diff` and regenerated `docs/movelists/mismatch_triage.md` in the worktree.
  - [] Review by Watt, then landing after 9a.
- [] After both lanes: Prism's N5 citation pass (66 shifted ledger citations), and the question of one shared `pl_frame_jump` stepper (note N1 of `review-9c.md`).
- [] Then the supervisor names the frozen base to Bit, and the calculator port may start.
- [] End of round, each only after asking the user: the long Python run (about 65 minutes), the 15 port checks, the worktree cleanup.

### Landing a lane (the supervisor's steps)

1. `git -C ../wt/<name> diff -- <source files> > "$TEMP/p.patch"`, then plain `git apply` in the main checkout. Not `--3way`. Never `git restore --staged .`: the user's two docs are staged.
2. `MVC2_SKIP_HOP_TRACE=1 python tools/gen_movelists.py` (about two minutes), then `python tools/gen_movelists.py --check`.
3. `python SDD/kit/causes_add.py FILE [--replace] [--only=K,K]` with the lane's cause file; for 9a also remove the 37 keys.
4. `python tools/mismatch_triage.py ledger`, then `python tools/mismatch_triage.py gate --base SDD/kit/base-19.json`.
5. The relevant tests once on the head.
6. Two commits, each with `python tools/version.py bump ...`, explicit file lists plus `VERSION`, the version at the start of the subject, then `python tools/version.py tag`: one for code and tests, one for the regenerated report.
7. Copy `docs/movelists/mismatches.json` to the next base (`kit/base-20.json`).

9a's source files: `tools/gen_movelists.py`, `tools/move_editor/routine_run.py`, `routine_run_effects.py`, `routine_run_float.py`, `test_flash_call.py`, `test_routine_run.py`, `tools/movelist_measure_jobs.txt`, `tools/movelist_measured.txt`, `tools/test_movelists.py`.

## The C port (roadmap v0.6.50)

SDD folder: `.superpowers/sdd/2026-11-25-tools-c-port/` (git-ignored). Plan: `plan.md`. Ledger: `progress.md`; its last line, `STOPPED BY THE SUPERVISOR`, is the state at the stop. Worktree: `wt/tools-c` (untracked `tools/c/`, one `.gitignore` line). Acceptance: output equal to the Python's, byte for byte, for all 59 characters. The user chose design (a) for the calculator: the C interpreter that keeps the Python's structure (`design-calculator.md`).

- [x] Tasks 1 to 9, accepted by Meter: scaffold and `util`, `pyre`, `constants` and `pl_dat`, `c_data`, `csrc` parts 1 and 2 with the walker, `pyjson`, `pyfloat`, `throw_states`.
- [x] Step 2 commit material: `snap/step2` (57 files), `variants/`, `compare/commit_check.sh`. Meter built the nine commit prefixes once in `wt/tools-c/handoff/c1` to `c9`: 0 warnings and 0 failures each; the ninth is the clean build, 10 suites and 18574 checks. The order: scaffold and util; pyre; pyfloat; constants and pl_dat; csrc; c_data; the walker; pyjson; throw_states.
- [x] `step2-report.md` is written (after the restart, by a subagent in Bit's place).
- [x] Steps 1 and 2 are committed as nine commits, `055c68b` (`v0.6.24.0.0`) to `7b7ba3b` (`v0.6.24.8.0`), each tagged, from the snapshot and its variants. Each tree was compared with its tested prefix tree. One build of the committed tree on the head: 0 warnings, 10 suites, 18574 checks, 0 failures.
- [/] Task 10 (`move_catalog` part 1, brief `tasks/task-10-brief.md`): the C files are in the live tree (`lib/move_catalog.c`, `move_catalog.h`, `move_catalog_cmd.c`, `move_catalog_r2.c`, `move_catalog_walk.c`, `dump_catalog1.c`, `dump_catalog1.h`, edits to `lib/dump.h` and `cmd/reader_dump.c`). Its Python reference run (`handoff/py/catalog1_record.py`, output `handoff/catalog1/log.txt`) was cut off. No report, no review.
- [] Task 11 (`move_catalog` part 2): not started.
- [/] Task 12 (`mismatch_triage`, brief `tasks/task-12-brief.md`): one minute of work. Only `handoff/py/triage_run.py` and the data copy `handoff/triage/data/` exist.
- [x] `plan-calculator.md` is written (after the restart). Its seven decisions for the supervisor and the user are open.
- [] No calculator code until the supervisor names the frozen base.
- Not verified: the live `tools/c` was not built after the stop. The last file edits there were at 19:02 to 19:05, minutes before the stop, so a half-written file is unlikely.
- Finding of Meter's to keep: with `/c/msys64/mingw32/bin` first on the PATH, `python` is MSYS Python 3.14.10. The reference is `J:/Python315/python.exe` (3.15.2), called by its full path.

## Restarting the agents

**Restarted on 2026-11-25 (evening) by a new supervisor session** (Facade `#a257`), on the user's order: up to five Opus medium subagents of that session instead of the Facade roster, and the supervisor does the final review, the acceptance and the commits. The subagents report to the supervisor in their final reply, not by Facade message.

**The usage limit was reached during the restart.** The supervisor stopped three subagents that had only started: Task 11 (brief `tasks/task-11-brief.md` is written, no C file of part 2 exists), the read-only review of Task 10 (`tasks/task-10-review.md`, may be partly written), and a read-only diagnosis of the three Sabretooth block rows (output would be `handoff-sabretooth-blk.md` in the round 9 SDD folder, not written). Two subagents were left to finish because they were in their last runs: lane 9b (in its verify test runs, `wt/mm-shot`) and Task 12 (in its comparison runs, report `tasks/task-12-report.md`). They may have been cut off; read their report files for the state. Not done: acceptance and commit of Task 10 (reported `STATUS: DONE`, zero differences, `tasks/task-10-report.md`; not reviewed) and of Task 12, the review and landing of 9b, the N5 citation pass, the shared stepper, and the seven decisions of `plan-calculator.md`.

**Restarted again on 2026-11-25 (night) by a third supervisor session**, from this file. The user's answers below changed the roster: implementation goes to Codex workers (`gpt-6.2-sol`, high) through `codex exec`, one per worktree, started and awaited by the supervisor. Their briefs and logs are in the two SDD folders (`task-9b-finish-brief.md`, `tasks/task-12-finish-brief.md`, `codex/last-<id>.txt`, `codex/agent-<id>.log`). The supervisor reviews, accepts and commits.

What that session found on disk:

- Lane 9b: the report is complete except its `## Tests` section and its `STATUS:` line. Verify step 2 is done (20 gate lines, all explained). Two test failures wait for a decision, both from the spawn rules: one in `test_rearm` (Dhalsim's Yoga Flame hint) and `SpawnFlagSourceTests.test_a_shot_on_a_timer_has_no_flag` (Sentinel's `force_init` gets an `end` flag).
- Lane 9b's diff does not apply on `412a7d2`: `tools/gen_movelists.py` and `tools/move_editor/frame_data.py` conflict with lanes 9a and 9c. The other five files apply. The merge is done in a new worktree at the head, never with `--3way` in the main checkout.
- Task 10: `STATUS: DONE`, zero differences on 242,865 real calls and on the sweep of all 14,770 functions. The supervisor read its edits to the shared files and its string and buffer code and found no defect.
- Task 12: the code and the tests are written (58 checks). The comparison runs left 14377 files on each side; the comparison and the report are open.

**The user's goal of 21:58 replaced the Codex workers.** The order: the supervisor orchestrates, has the final say, accepts and commits, and finishes the pending tasks of v0.6 and v0.6.50; the workers are Claude subagents, up to four Opus at medium or high effort, each with a name; one agy worker on the model Orchestrator (Neon) reviews the code and reports to the supervisor; if Gemini's usage limit is hit, an Opus xhigh reviewer subagent takes its place. The three Codex workers had run for five minutes and were stopped; what they left is named in the briefs.

| Name | Kind | Work | Where | State at 23:55 |
|---|---|---|---|---|
| Rivet | Opus, high | Lane 9b: the two failing pins, the merge onto the head, the verify steps, the report. Brief `task-9b-finish-brief.md`. | `wt/mm-shot`, then `wt/mm-shot2` (detached at `412a7d2`, gate base `kit/base-20.json`) | done: lane 9b merged in `wt/mm-shot2`, uncommitted (CHECK PASS, 19 gate lines, 13 cause entries, 33 keys to remove); under review by Loupe |
| Lathe | Opus, high | Read-only diagnosis of the three Sabretooth block rows and the shared stepper. Output `handoff-sabretooth-blk.md`. | main checkout, read only | done |
| Anvil | Opus, medium | Task 12, the finish. Report `tasks/task-12-report.md`. | `wt/tools-c`, `tools/c/build-b` | done |
| Forge | Opus, high | Task 11, `move_catalog` part 2. Report `tasks/task-11-report.md`, frozen in `snap/task11`. | `wt/tools-c`, `tools/c/build` | done |
| Caliper | Opus, high | P1, the calculator's design note `design-calc-values.md`. | the SDD folder only | done |
| Chisel | Opus, medium | Task 10b, the test additions of Task 10's review. | `wt/tools-c`, `tools/c/build-c` | done, committed |
| Gauge | Opus, medium | Task 13, `tools/version.py` as `mod_version`. Report `tasks/task-13-report.md`, frozen in `snap/task13`. | `wt/tools-c`, `tools/c/build-d` | done |
| Burr | Opus, medium | Task 12b, the fixes of Task 12's review. Brief `tasks/task-12b-brief.md`. | `wt/tools-c`, `tools/c/build-b` | done, committed `a570d32` |
| Feeler | Opus, medium | Task 13b, the fixes of Task 13's review (two git safety findings). Brief `tasks/task-13b-brief.md`. | `wt/tools-c`, `tools/c/build-d` | done, committed `652c7fb` |
| Tenon | Opus, medium | FD0, the loader of `frame_data.py`. Brief `tasks/task-FD0-brief.md`. | `wt/tools-c`, `tools/c/build-f`, reference `wt/pyref-8d8bfef` | done, frozen in `snap/fd0`; reviewed by Lens (`tasks/task-FD0-review.md`, five fixes); the fixes are Tang's |
| Mortise | Opus, high | CT1, the reader of `code_timing.py`, with `lib/calc_core`. Brief `tasks/task-CT1-brief.md`. | `wt/tools-c`, `tools/c/build-e` | done 23:48, frozen in `snap/ct1`; review brief `tasks/task-CT1-review-brief.md` waits for Loupe |
| Shim | Opus, medium | Task 14, `gen_filter_weights.py`. Brief `tasks/task-14-brief.md`. | `wt/tools-c`, `tools/c/build-c` | done, frozen in `snap/task14`; review brief `tasks/task-14-review-brief.md` waits for Loupe |
| Vernier | Opus, high | P1b, the design note and `plan-calculator.md` revised after Lens's review (six blockers on task ownership and types). Brief `tasks/task-P1b-brief.md`. | the SDD folder only | done 23:46: note and plan revised, report `tasks/task-P1b-report.md` |
| Dowel | Opus, high | Task 15, `state_groups.py`. Brief `tasks/task-15-brief.md`. | `wt/tools-c`, `tools/c/build` | running since 23:48 |
| Rasp | Opus, high | Lane 9e, Rule A and Rule B for the block column (the three Sabretooth rows). Brief `task-9e-brief.md` in round 9's SDD folder. | `wt/mm-blk`, to be made at the head after 9b lands, gate base `kit/base-21.json` | waits for 9b's landing |
| Lens | agy, Orchestrator (Neon), plan mode | The code reviewer, one review at a time. Done: Task 10, Task 12, Task 13, the P1 note (`tasks/task-P1-review.md`, with the supervisor's rulings on top). Running: Task 11 (`review/lens-task11.md`). | read only | stopped: Gemini quota reached at 23:38 (resets near 2026-11-30 19:00). Its reviews: Tasks 10, 11, 12, 13, the P1 note, FD0 |
| Brace | Opus, high | Task 16, `backup_git.py` (`lib/sha256`, `lib/proc`, `lib/backup_git`, `cmd/backup_tool.c`). Brief `tasks/task-16-brief.md`. | `wt/tools-c`, `tools/c/build-d` | running |
| Awl | Opus, medium | Task 11b, the fixes of Task 11's review (nine rulings in `tasks/task-11-review.md`). Brief `tasks/task-11b-brief.md`. | `wt/tools-c`, `tools/c/build-b` | running |
| Tang | Opus, medium | FD0b, the fixes of FD0's review (rulings 1 to 5). Brief `tasks/task-FD0b-brief.md`. | `wt/tools-c`, `tools/c/build-f` | running since 23:46 |
| Loupe | Opus, xhigh, `reviewer` subagent | The code reviewer in Lens's place (the user's rule for a Gemini limit), one review at a time; its final message is the review. Queue: lane 9b (`review-9b-brief.md` in round 9's SDD folder), Task 14, CT1, then Task 16. | read only | running on lane 9b since 23:39 |

Commits of this restart: `599cc9e` (`v0.6.24.10.0`, Task 10) and `8d8bfef` (`v0.6.24.10.1`, Task 10b), both tagged, nothing pushed.

- [x] **Watt's review** (done, see round 9 above).
- [/] **Lane 9b** (Rivet): then Lens reviews the merged diff, and the supervisor lands it from `wt/mm-shot2` with a plain `git apply`.
- [x] **Task 10**: reviewed, committed `599cc9e`; its test gaps closed in `8d8bfef`.
- [x] **Task 12**: reviewed, fixed by Burr, committed `a570d32` (`v0.6.24.11.0`).
- [/] **Task 11**: written, frozen in `snap/task11`, in review with Lens. Then the commit, then Task 15 (`state_groups`, brief written).
- [x] **Task 13** (`mod_version`): reviewed, fixed by Feeler, committed `652c7fb` (`v0.6.24.12.0`). `CLAUDE.md`'s bump and tag commands change to `mod_version` only when the user agrees.
- [/] **The calculator**: P1 written and reviewed (accept after fixes). The rulings CT1 needs are at the top of `tasks/task-P1-review.md`; the note's revision is Task P1b (Vernier). CT1 (Mortise) and FD0 (Tenon) run before the freeze; every other calculator task waits for round 9's last landing and for P1b.
- [/] **The three Sabretooth block rows**: diagnosed by Lathe (Rule A, Rule B, the shared stepper). The fix and the N5 citation pass come after 9b lands.
- [] The end of round 9: the open rows of the roadmap's "Leftover rows" item, the long Python run, the 15 port checks. The worktree cleanup only after asking the user (own worktrees: `mm-run2`, `mm-run3`, `mm-shot`, `mm-shot2`, `mm-adv2`, `mm-harness2`, `tools-c`, `pyref-8d8bfef`).
- [] The rest of v0.6.50 in the roadmap's order: `state_groups`, the calculator's later tasks (`plan-calculator.md`), the generator, the measurement runner, the tests, the move editor, the small tools (Task 14 written; the netplay tests and the two PowerShell art scripts have no brief yet).

## The user's answers (given in this file before the third restart)

- [x] Magneto was meant to continue Meter's task after Meter crashed: the work of the C port, not a third implementer under Bit. The goal of 21:58 then replaced Codex by Claude subagents, so no Magneto runs: Anvil and Forge do the C port's work. Decision 5 of `plan-calculator.md` is settled by this.
- [x] Shuttle: the user does not remember whether it was started. It has no job and is not started.
- [/] The page file: the user said to raise its maximum (now 12128 to 16384 MB on `J:`). The supervisor's session is not elevated, so the user runs the command from the session's final report. It takes effect after a reboot.

## Rules that hold for everyone

- Only the supervisor commits. Workers never commit, tag, stash, reset, move a branch or edit `VERSION`.
- Every commit bumps the version (`python tools/version.py bump roadmap|major|minor|fix`), starts its subject with it, and is tagged with `python tools/version.py tag`. If the tag exists, stop and tell the user. No `git tag -f`, no push, no rewritten commits, no `Co-Authored-By` trailer.
- Never stage the character balance doc, the user's own lines in the roadmap, untracked files under `docs/superpowers/`, or `.agents/`.
- New programs and tests are C11 (`C:/msys64/mingw32/bin/gcc.exe`), never Python or C++.
- Fewer test runs: a test runs once, a worker's run is not repeated, and a run of minutes is asked for first.
- The game runs hidden, only through `tools/measure_movelists.py` and the port checks. Never start `mvc2dc.exe` from a shell. No window takes the focus. `pwsh`, never `powershell.exe`.
- Abyss (ids `18`, `19`, `1a`) is out of scope.
- `main` moved once at the user's request. A later move is a new decision: ask first.
- The worktrees `abacus`, `filament`, `harbor`, `relay` and `visor` belong to other sessions: never remove them.
- The Agent Mail server (8765) is never stopped unasked. Its tokens (`kit/am_token.txt`, `kit/am_token.cable.txt`) are never printed.
