# Handoff: finishing v0.6 (2026-11-23, evening session)

Untracked, like the other handoffs here. It replaces `2026-11-23-frame-data-mismatches-handoff.md` for the current state; that file still holds the background.

## The goal and the setup the user asked for

- Goal: finish the v0.6 roadmap. Before concluding: sweep for stale tests, delete the unneeded ones, commit, and merge into `main` (the user said "master"; the repo's default branch is `main`).
- The supervisor coordinates 4 Sonnet 5.5 workers (native `Agent`, `subagent_type: worker`, `model: sonnet`, `effort: high`), each in its own worktree. One Gemini reviewer reviews every worker diff: `agy --print ... --model "Gemini 4 Neon (Medium)" --mode accept-edits --add-dir <worktree> --add-dir <repo>/handoff`, with a brief in `handoff/task-review-*.md` and a report in `handoff/report-review-*.md`. If Gemini hits its limit, the review goes to Opus 5.5 (high). Only the supervisor commits.
- Worker rules are in `handoff/v06-harness.md` (gitignored folder). Every brief points to it.

## Where the branch stands

See the checklist below: it holds the current head, the mismatch count and what is left. Never stage `docs/Ultimate Marvel vs Super Capcom 2 - Character balance.md` (the user's edits), the untracked handoffs in `docs/superpowers/specs/`, or `.agents/`.

## Checklist (current state, 2026-11-24 morning, second session; `[]` to do, `[/]` in progress, `[-]` deferred, `[x]` done)

Read this section first. On 2026-11-24 the user asked for four things "before moving to main" (so the fast-forward of `main` is now wanted, after them), then added three more during the session.

**How this session works (the user asked for it):**
- Coding goes to Sonnet 5.5 / high `worker` subagents; the supervisor reviews, tests and commits.
- Nothing is edited in the main checkout. Workers and the supervisor work in worktrees, and each commit is made there on top of the branch head and brought in with `git merge --ff-only` (script: `scratchpad/land.sh WORKTREE KIND "subject" FILE...`, in this session's scratchpad; it bumps, commits, tags and fast-forwards).
- **Another session (Agent Mail `DarkPuma`, plan `docs/superpowers/plans/2026-11-24-move-editor-form-fixes.md`) commits on the same branch from the main checkout** and has `tools/move_editor/app.py`, `constants.py`, `tooltip.py`, `field_bits.py` and its tests dirty there. Never stage or edit those. This session is registered in Agent Mail as `TopazLeopard`, thread `task-v06-finish`, with file reservations until about 10:30 local.

Branch head when this was written: `31678f4` (`v0.6.23.4.3`; the other session's `787bb9f`, `v0.6.23.4.0`, is below it). `main` is still at `f896c3a`.

- [x] **Item 2, the test of `SrcStage.unison_entries()`**: `9d2858a` (`UnisonEntriesTests.test_the_stage_reads_its_mirror`).
- [x] **Item 4, first-review LOW 6 (eight PSP helpers without a caller)**: `3276bec`. Not compiled: no PSP toolchain here, and the PSP job of CI is now off, so nothing will compile it. Checked by search only.
- [x] **Item 3 (`pl_w->cg_type & N`) and item 4's other LOW items (second-review LOW 4 and LOW 5)**: `01d630f` (`v0.6.23.4.1`, the alias, cast and short-circuit gaps), `b00995f` (`v0.6.23.4.2`, the bit mask: `SpawnFlag.mask` of a `type` flag, `SpawnHint.type_mask`, `spawn_hint_for`), `31678f4` (`v0.6.23.4.3`, the mismatch report). A Sonnet worker wrote it (`handoff/task-fix-filament6.md`, report `handoff/report-fix-filament6.md`); the supervisor read the whole diff, made `SpawnFlagMaskTests.test_real_routines_that_test_a_bit` assert firmly (five real routines), ran the alias and cast part alone (`test_code_timing`, 143 OK) and the four quick modules on the whole (478 OK), and regenerated the pages at the branch head (719 mismatches, the same report as the worker's, no page changed). The roadmap's count stays 719.
  - [] **Found, not fixed: the catalog lists the air animation for a move that is done on the ground or in the air.** Spider-Man's `sp_webball` gets `(21,9)` / `(21,10)` (the `no = 9` of the air branch of `webball_init`, `s_pl0c.c:1493-1521`); the ground branch's `(21,7)` / `(21,8)` are not in the move at all, in the movelist or in the move editor. With the bit mask the LP row computes st 19, rec 19, blk -2 against the measured 14, 31, -14; with `(21,7)` it computes 14, 31, -14 exactly (checked by hand with `fill_timing`). The row was a mismatch before too (13 against 14), so the count is the same. The fix belongs in `move_catalog._derive_move` (a local that two branches of `pl_stance` assign), and other ground-or-air moves may have the same problem.
- [x] **Ports other than Windows switched off** (user, 2026-11-24): `d67b026`. `MVC2_OTHER_PORTS` (default off) in `ports/CMakeLists.txt`; the 3DS and PSP jobs of `build.yml` and `release.yml` have `if: false`; the READMEs say so. No file removed. Not verified: the workflows were not run on GitHub (the `publish` job's new `if` is checked by reading).
- [x] **Arcade version switched off** (user, 2026-11-24): `9949f26`. `MVC2_ARCADE` (default off): the build makes `mvc2dc.exe` alone, no `arc` program and no `mvc2.exe`. A worker built and installed it in `wt/harbor/ports/build`; the game was not run on it. Workspace `CLAUDE.md` and `.agent/rules/build-dist.md`, `test-binary.md` are updated (they are outside git).
  - [x] Sent by Agent Mail (not edited here): `DarkPuma` has the four strings of `app.py` (`:5035`, `:5167`, `:5176`, `:5425`) and `tooltip.py:291` that still say "mvc2.exe and mvc2dc.exe"; `_bak` at `app.py:5403` tolerates the missing file.
- [x] **Final verification on the last commit (`31678f4`), then `main`** (2026-11-24, about 07:40 local):
  - [x] Python, in `wt/filament` at `31678f4`: 22 modules (the 20 of the command below plus `move_editor.test_field_bits` and `move_editor.test_form_round_trip`), 865 tests, 1 skipped, 1 failure that came from the worktree and not from the commit: `test_src_patch.OverridesTests.test_the_dump_layout_is_the_files_layout` read `char_2f.json` and `char_34.json` with CRLF line ends that an earlier run had left in that worktree's copies (the repository stores LF). With the copies restored from the index, `move_editor.test_src_patch` gives 47 OK. `test_netplay_e2e` and `test_netplay_match` are not in the run, as before.
  - [x] Main checkout: `cmake --build ports/build` (re-ran configure; `MVC2_ARCADE` and `MVC2_OTHER_PORTS` are OFF in the cache; no `arc` or `mvc2.exe` target), `cmake --install ports/build --prefix ports/build-dist` (`build-dist/mvc2dc.exe` is the same file as `build/mvc2dc.exe`), the stale `ports/build-dist/mvc2.exe` deleted (`ports/build/mvc2.exe` of 05:07 is still in the build folder; nothing installs it), the 15 port checks on `mvc2dc.exe` all exit 0.
  - [x] `git log main..origin/main` was empty; `main` moved from `f896c3a` to `31678f4` with `git update-ref` (old value checked). Not pushed. It carries the other session's `2833840`, `69e5122` and `787bb9f`, which sit below `31678f4`. The branch is ahead of `main` again (`8b382d3`, the other session's).
  - [x] Agent Mail: 17 reservations released, `completed` snapshot posted. Memory file `v06-work-queue.md` updated.

## Checklist of the earlier session (state at 2026-11-24 05:15)

The sections from here down are older background. The session of 2026-11-24 (03:35 to 05:15) did LOW 3, the review the user asked for before the merge, and the fixes for it. **The user chose "commit only": `main` is not moved.**

Branch `feat/v0.6-training-mode`, HEAD `7522247` (`v0.6.23.3.13`), every commit tagged, **719 mismatches**. The tree is clean but for the user's Character balance doc and the untracked handoffs. `ports/build-dist` is built and installed from that head. `main` is still at `f896c3a`, an ancestor of the branch (379 commits behind): the merge is a fast-forward. An untracked `docs/superpowers/plans/2026-11-24-move-editor-form-fixes.md` appeared during the session; it is not this session's.

### To do, in order

- [x] **LOW 3** (the user set it back to to-do on 2026-11-24; done in `7374d8c`). `tm_observe` in `ports/port/training/training_measure.c`: `chain_contact` is set on `g_tr.seg_no > 0` (the attack number changed) without `g_tr.anim_seg > 0` (the animation changed), which `tm_chain_startup` does require. A multi-hit light normal that changes `atck_no` inside one animation could count as the chained normal touching. Suspected only (`handoff/report-review-probe4.md`, finding 3); never tested.
  - [x] Add the `anim_seg > 0` condition (2026-11-24 03:37, uncommitted). Read `:205-256` first: `anim_seg` counts animation changes while attacking, `seg_no` attack-number changes.
  - [x] Build, install, `--display-check`, `--training-check` (both exit 0; `build-dist` holds this build).
  - [x] Review before the merge, asked by the user on 2026-11-24: `agy --model "Orchestrator (Neon)"` (the CLI rejects `--effort` for that model), brief `handoff/task-review-final.md`, report `handoff/report-review-final.md`. Scope: `f76a0a7..848f21f` and the LOW 3 change. Eight findings; netplay, the worktree merges and the cleanup commits came out clean.
    - [x] Findings 1 to 3 (harness: Cammy `5MK` and Morrigan `2MP` showed the light normal's numbers; the second press stopped at the light's second hit): `7374d8c` (`v0.6.23.3.6`), together with LOW 3.
    - [x] Finding 5 (`evaluate("(1")` raised): `8310e89`. Finding 8 (README, chapters after a rollback): `9b2df33`.
    - [x] Finding 4 (`ebd6bd1`, `9d48282`; `code_timing.py` answers it has not proven, 4a to 4f): the user chose "fix before the merge". Worker brief `handoff/task-fix-filament5.md`, done in `wt/filament`, applied to the main checkout, plus `spawn_hint_for` dropping a flag compared with a value (five rows of the mismatch report move by one tick: Hayato `sp_field`, Ruby Heart `sp_magie`, `sp_mille`, `sp_paretonnre`, B.B. Hood `sp_hunting`). Second review: `handoff/task-review-final2.md` / `report-review-final2.md`: the harness commits, the two rows and `gen_movelists.py` are clean; three MEDIUM gaps in `code_timing.py`, fixed by the supervisor with tests (`LeavingTestTests`, `FlagTermTests`; no page changed).
      - [-] Left from the second review: LOW 4 (alias forms no real routine uses: `const PLAYER_WORK *p = pl_w`, a cast in double parentheses, an alias made inside a condition, `bumps_on_end` without the alias refusal) and LOW 5 (a cast to `Float` or a pointer type makes `0 && ...` give `None`: conservative).
      - [-] Left from the worker's report: `pl_w->cg_type & N` is still read as "any non-zero value" (40 routines). For `N != 0x80` that is unproven but changes no page row today; for `0x80` it matches the measurement on B.B. Hood's `sp_missile` and `sp_happy`. `SpawnFlag.value` has no consumer: `SpawnHint` cannot look for one `type` value yet, so such a flag is dropped.
    - [-] Findings 6 (eight PSP helpers without a caller) and 7 (no test calls `SrcStage.unison_entries()`): left.
  - [x] Full measurement on the `7374d8c` build (the user first said to skip it, then chose the full run): exactly two rows changed, `03 norm_2mp` (startup 4, hit +3, recovery left to the generator) and `24 norm_5mk` (only the block advantage is kept). 721 to 719 mismatches.
  - [x] Rows to look at (`09 norm_jmp` did not change; the review explains why: Iceman's j.LP fires a shot, so the light never touches): the three OK rows with startup 0 and `keep_st`: `03 norm_2mp` (Morrigan), `24 norm_5mk` (Cammy), `09 norm_jmp` (Iceman; the review says his j.LP fires a projectile, `s_pl09.c:454`, so this one may be right).
  - [x] If a ground chain that keeps the light's animation (one animation, two attack numbers) loses a real contact, the narrowing is wrong for it: the review audited all 59 `s_pl*.c` and found no medium normal that shares its light normal's animation; no row lost a contact.
  - [x] Commits: harness `7374d8c`, `evaluate` `8310e89`, README `9b2df33`, `code_timing` `ebd6bd1`, generator `9d48282`, measured rows `a682a74`, pages `068955c`, roadmap count `7522247`.
- [x] Full Python run after that (20 modules; command below): 823 tests OK, 1 skipped, before the three second-review fixes to `code_timing.py`; after them the five modules that use it (`test_movelists`, `test_code_timing`, `test_frame_data`, `test_editor`, `test_editor_data`) ran again: 484 OK. The 15 port checks exit 0 on the build of `7522247`, which is installed in `ports/build-dist`.
- [-] Merge into `main`, no push (the user chose "commit only" on 2026-11-24; ask before doing it): `git fetch . feat/v0.6-training-mode:main` fast-forwards the local ref without a checkout (the Character balance doc stays untouched). Check `git log main..origin/main` is empty first. No merge commit, so no version bump.

### Done this session

- [x] Ion (netplay): `49d884c` (`v0.6.23.0.0`), `ea66e26` (roadmap lines).
- [x] Probe (harness): `398b9f5` (`v0.6.23.1.0`), `b93c1e8` (`v0.6.23.2.0`), `fdbae7c`, `c69416e` (pages, 736), `9304980`.
  - [x] follow-up `2dd2d4b` (`v0.6.23.2.4`): three failures the full suite found in modules the three-module run does not cover: `measured_page_values` now applies `until_land`, `char_14.json` rewritten in `dump_overrides`' layout, the Mecha lariat test looks the entry up as a listed move.
- [x] Filament (`code_timing.py`): `4e452c0` (`v0.6.23.3.0`), pages `524b270` (721).
  - [x] the MEDIUM: `bumps_on_end` returns `None` on any nested write; `spawn` overrides take `end_entered`; `char_0b.json` `sp_hcharge` cites `s_pl0b.c:2688-2691, 2857, 2869`.
- [x] Stale-test sweep, section 2; the user chose all four groups: `6821ff0` (near-duplicates and migration guards), `d42b36f` (`--dummy-rec-check` flag), `12fd9d6` (nine unread option names), `bfda16e` (`ports/port/psp/me_test.c` and its target; not built, no PSP toolchain; `psp_me.c` keeps the helpers only the spike called).
- [x] Full-manifest measurement on the merged build: 1859 rows, the file came out byte for byte as stored (1615 OK, 105 SKIP, 59 RANGE_UNPROVEN, 1 RANGE_MISMATCH, 79 UNSELECTABLE).
- [x] Roadmap doc: `848f21f` (`v0.6.23.3.5`).
- [x] Worktrees `wt/visor`, `wt/relay`, `wt/filament`, `wt/abacus` are clean on the branch (visor and relay at `9304980`, filament at `bfda16e`, abacus at `f76a0a7`; none holds work). Their old diffs: scratchpad `wt-backup/` of session `a7815b3e`.
- [x] Verified on the final build (`848f21f`): the 15 port checks exit 0 (`training`, `display`, `dummy`, `session`, `versus-rec`, `replay-chapter`, `replay-store`, `replay-sets`, `vs-names`, `netplay-match`, `input`, `text`, `movelist`, `savestate`, `patch`); the Python suite: 786 tests OK, 1 skipped; `python tools/test_netplay_match.py match desync`: both PASS.
- Not verified: the netplay scenarios `ahead`, `spoof`, `openfail`, `kill` on this build (the worker ran them in `wt/visor` before the option-table change); the PSP and 3DS builds; the Go server.

Full Python run, from `tools/`:
`MVC2_SKIP_HOP_TRACE=1 python -m unittest test_movelists test_sel_pose move_editor.test_catalog_forms move_editor.test_char_props move_editor.test_char_workspace move_editor.test_code_timing move_editor.test_dhalsim_variants move_editor.test_editor move_editor.test_editor_data move_editor.test_form_pages move_editor.test_form_palettes move_editor.test_frame_data move_editor.test_keyboard2 move_editor.test_layout_shell move_editor.test_move_tree_view move_editor.test_nml_cancels move_editor.test_polish14 move_editor.test_src_patch move_editor.test_state_groups move_editor.test_tooltips`
The three-module run in "Procedures" misses `test_editor_data`, `test_form_palettes` and `test_src_patch`, which is how the three failures above got committed first. Do not run the netplay scenarios at the same time: both slow down.

Notes for whoever continues:
- Workers cannot write files outside their worktree: their report is their final message. Briefs live in `handoff/task-fix-*.md`; reviews run with `agy --print "... read handoff/task-review-X.md ..." --model "Gemini 4 Neon (Medium)" --mode accept-edits --print-timeout 40m --add-dir <worktree> --add-dir <repo>/handoff --log-file handoff/review-X.log`.
- The user added a global rule on 2026-11-24: plans, briefs and handoffs of some size keep a checklist like this one, updated as work moves.
- Still open in the data after this: Dhalsim `25 cmd_j_2mk` cannot be measured with the manifest's input (it holds down from the first press); 47 air chain rows are unproven (cause not established: the chained normal comes out in the air and whiffs).

## History (all of it is done and committed; kept for background only)

Everything from here to "What will remain open" describes the state before the session of 2026-11-24: the three worktrees' work is merged and committed, their review findings are fixed, and the "After the merges" steps are done except the merge into `main`.

## Resume log (session of 2026-11-23, night)

- All four worktrees are now on `f76a0a7`. `wt/abacus` is clean. `wt/relay`, `wt/filament` and `wt/visor` had their work reapplied with `git apply --3way` (backups of the old diffs and untracked files: scratchpad `rebase/` of session `91630620`). Conflict markers were left for the workers in `wt/relay` (`tools/movelist_measured.txt`) and `wt/filament` (`gen_movelists.py`, `test_movelists.py`, `char_2f.json`, `char_34.json`).
- Fix briefs: `handoff/task-fix-probe2.md`, `task-fix-filament2.md`, `task-fix-ion.md`; reports go to `handoff/report-fix-*.md`. Three Sonnet workers dispatched; the fourth seat has no independent task.
- Rulings in the briefs. Probe: a landing never clears the meter, it extends the held sequence; rows with computed columns keep `[M]` and get a generated Properties note naming the computed columns. Ion: a barrier timeout with a final end frame stays unflagged (the spec is corrected, not the code); the leaving peer repeats `READY` up to 3 s. Filament: `None` over any guessed answer.
- Merge order after the fixes and their review: relay, then filament (3-way on the generator files), then visor.

## Worktrees: uncommitted work waiting

| Worktree | Base | State | Next |
|---|---|---|---|
| `wt/abacus` | `6f417af` | merged and committed (`24692b3`..`f76a0a7`) | reset to the branch head |
| `wt/relay` (Probe) | `0fccd88` | round 2 done, reviewed, **not merged** | fix the review findings, then merge |
| `wt/filament` | `6f417af` | round 2 done, re-reviewed, **not merged** | fix the review findings, then merge |
| `wt/visor` (Ion, netplay) | `6f417af` | implemented, reviewed, **not merged** | fix the review findings, then merge |

Reset a worktree only after its work is merged: `git -C ../wt/X checkout -q -f --detach feat/v0.6-training-mode`.

### Probe round 2 (`wt/relay`): 718 mismatches in the worktree

Done: landings on the frame meter (`FM_LANDING`, the user decided landings are recorded), `until_land` / `keep_rec` for landing-bound moves, Dhalsim rows, Cable's Crackdown at point-blank, Zangief's and Mecha Zangief's lariats, giant Son Son's normals. Review: `handoff/report-review-probe2.md`. To fix before merging:
1. HIGH: `until_land` fires on 17 of 30 rows that are ordinary chained air normals cut off by the floor (Ryu's j.MK), and on Juggernaut's `norm_jmp`, whose second press came out on the ground. Their real active frames are erased and a false "stays active until it lands" note is printed. The rule must fire only for a box that would have lasted (a dive), not for a short box the floor cut.
2. HIGH: three Dhalsim rows (`norm_jmp:near`, `norm_jmk:near`, `cmd_j_2mk`) have startup 0: unproven passes shown as `[M]`. They must stay unproven (`[C]`).
3. MEDIUM: a landing after an air attack that recovered in the air wipes the meter's held sequence. A landing must extend the sequence it belongs to, not start a new one after idle.
4. MEDIUM: `merge_measured` marks rows `[M]` whose shown columns are computed (`keep_rec`). Decide how the page marks it.
5. LOW: `tm_setup_has` lacks the trailing delimiter check; weak tests.
Round 1's review (`handoff/feedback-probe.md`) findings were answered with "no manifest row affected"; none were changed.

### Filament round 2 (`wt/filament`): 785 on the old generator

Done: `tools/move_editor/code_timing.py` (a path interpreter over the C routines: `init_step`, `spawn_flag`, effect init step), `SpawnHint` in `frame_data.py`, spawn overrides for the 17 projectile rows, init-step busy time (12 rows cleared), the attack-startup step. It overlaps `gen_movelists.py`, `test_movelists.py`, `csrc.py` and override JSONs with the Abacus commit: merge with `git apply --3way` on the non-generated files, then regenerate. Its worktree still has the duplicate `HitRowFromTablesOrAnimationTests` class; the branch no longer does.
Re-review done: `handoff/report-review-filament2.md`. All six round-1 counter-examples are fixed. To fix before merging:
1. HIGH: `_tokens()` keeps the `U`/`L` suffix, so `int(t, 0)` raises `ValueError` on real routines (`s_pl20.c:1124` `delta_init`, `s_pl24.c:1087` `spike_init`) instead of returning `None` (`code_timing.py:327,356,455`).
2. MEDIUM: the `end_entered` gate (`bumps_on_end` / `handover_by_end`) is fitted to `hcharge_init` and misclassifies common patterns (`code_timing.py:696-713,970,1170,1177-1203`).
3. MEDIUM: wrong answers instead of `None` on `do/while` conditions, `for` steps and multi-iteration loops, `#ifdef ROM_BOARD` and opaque macros (`code_timing.py:65,92,715-729,910,919,936`).
4. MEDIUM: `effect_init_step` / `effect_steps_of` miss cast `work_func` assignments and effects outside `shlXX_*.c` or with several entries (`code_timing.py:1226-1258`, `gen_movelists.py:260-287`).
5. LOW: the frame-0 attack test in `test_movelists.py:717-723` never puts a box on frame 0.
Open rows it lists: Silver Samurai's rapid, Mille Fantomes, Charlie's three hypers (one tick over), Morrigan's Finishing Shower.

### Ion (`wt/visor`): netplay, one replay file per match

The user's decisions (2026-11-23): design A (a new rollback session per match, about a 1 s pause); a match ended early or desynced is kept and flagged; after QUIT both land on the netplay screen; names are exchanged, Host and Guest when a side has none. Supervisor: reload the kept snapshot, canonical options, recording on by default, derived seed per match, no server work.
Spec: `wt/visor/docs/superpowers/specs/2026-11-23-netplay-replay-per-match.md` (untracked there; it should be committed with the feature). Design write-up: scratchpad `ion/netplay-per-match-design.md`.
Verified by the worker: `--netplay-match-check`, the existing replay checks, a two-instance loopback with `MVC2_NETSIM`, kill-a-peer, desync injection. Not verified: the Go server, a real network, the netplay screen by eye.
Review: `handoff/report-review-ion.md`. To fix before merging:
1. HIGH: prediction-barrier deadlock at match end when one peer is 7-8 frames ahead (`ggpo_glue.c:1407-1425`): the wait loop never checks `end_is_final()`.
2. HIGH: control and checksum packets are accepted from any source address; the carry copied from the peer is applied unvalidated (`dc_match_set_carry`). Check the source address and validate the carry's fields.
3. MEDIUM: chapters stamped on forward frames only can differ between peers after a rollback; `match_done` uses the local end kind; the QUIT linger of 600 ms can strand the peer.
4. LOW: an unexpected GGPO error still exits from menu netplay; a failed `session_open` on a later match skips the final log; the barrier-timeout flag disagrees with the spec.
The worker ticked the roadmap line; keep it ticked only after the fixes and the checks pass again.

## After the merges

1. One full-manifest measurement on the final harness build (main checkout: build, install, `python tools/measure_movelists.py --all`), compare with the stored rows, commit code, data and pages separately.
2. Roadmap doc (`docs/Ultimate Marvel vs Super Capcom 2.md`, v0.6 section): update the lines at "Next, the leftover rows" and "In progress: Dhalsim's near and far rows", the meter description (landings), the "What is left" line, and the Move editor item (all its sub-items are done).
3. Stale-test sweep, remaining items. Report: scratchpad `sweep/stale-tests.md`. Section 1 is done (the seven tests in `a8487cf`, the duplicate class in `24692b3`). Section 2 is "owner decides": finished migration guards (`test_nml_cancels::test_03_shipped_table_is_empty`, `test_layout_shell::test_no_hard_coded_grey_left`, `test_polish14::test_the_version_and_hit_row_strips_are_gone`, `test_char_props` tests 06-08), near-duplicates, the `--dummy-rec-check` flag, `ports/port/psp/me_test.c`, and dead option names in `start.c:455-460`. Ask the user or leave them.
4. Full test run: all Python modules under `tools/` and `tools/move_editor/`, and the port checks (`--training-check`, `--display-check`, `--dummy-check`, `--session-check`, `--versus-rec-check`, the replay checks, `--netplay-match-check`).
5. Merge `feat/v0.6-training-mode` into `main` (check `git log main..` and `git status` first; a version bump and tag go with the merge commit if one is made; do not push unless asked).

## What will remain open in v0.6 after this

- The mismatch list will not reach zero. The handoff's unexplained groups stay: G7, the 0x81 hit-stop gap, air-time physics rows, Dan's Densetsu, Colossus's armor (49 off), Sentinel's fly.
- The session-recording item needs the user's own check with the real renderer and audio.

## Procedures

- Version: `python tools/version.py bump fix|minor|major`, stage `VERSION`, subject starts with the version, commit, `python tools/version.py tag`. No Co-Authored-By trailer. Never `git tag -f`.
- Tests: the full run in the checklist (786 tests on `848f21f`). The three-module run (`test_movelists move_editor.test_frame_data move_editor.test_editor`) is a quick check only.
- Build (bash): `export PATH="/c/msys64/mingw32/bin:$PATH"; cmake --build ports/build; cmake --install ports/build --prefix ports/build-dist`.
- Agent Mail was not available as a tool this session; task state lives in this file.
