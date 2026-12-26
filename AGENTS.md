Every commit in this repo (and its worktrees) bumps the mod's version, `v0.A.B.C.D`, kept in `VERSION`:

- A is the roadmap version (`docs/Ultimate Marvel vs Super Capcom 2.md`). B counts major changes: a new system or roadmap item. C counts minor changes: any other feature or change of behaviour. D counts everything else: bug fixes, docs, build, refactors, tests and chores. A bump sets the numbers after it to 0, and nothing carries into the number before.
- Before each commit, run `tools/c/build/mod_version bump roadmap|major|minor|fix` and stage `VERSION` with the change. Start the subject with the new version (`v0.6.16.5.0 feat: ...`). After committing, run `tools/c/build/mod_version tag`. If the tag already exists (another branch took the number), renumber (the user, 2026-12-20): bump again until `VERSION` is past every `v` tag and every branch's `VERSION`, amend the unpushed commit's `VERSION` and subject, and tag again. Never use `git tag -f`, and never amend a pushed commit: tell the user instead.
- If `mod_version` is missing, build it: `cmake -G Ninja -S tools/c -B tools/c/build -DCMAKE_C_COMPILER=C:/msys64/mingw32/bin/gcc.exe`, then `cmake --build tools/c/build`, with `C:\msys64\mingw32\bin` first on the PATH.
- Never rewrite old commits to add versions, and never push tags unless the user asks.
- The `0.x` tags without a `v` are upstream's (gibletto's) port releases and are unrelated to this numbering.

## The balance docs

`docs/balance/` holds the mod's balance docs: `system.md` lists every change to the rules all characters play by, and each character with changes has a file of its own (`docs/balance/README.md` lists them and says how a character's file is laid out). Keep them in step with the code (the user, 2026-12-15):

- A commit that adds, changes or removes a system rule updates `system.md` in the same commit; one that changes what a character does (a move, a property, a rule-table row that names the character, a cost) updates that character's file in the same commit. A new entry, the changed numbers and names, or the entry taken out, each with its marker (the markers are listed in `docs/balance/README.md`).
- A character without a file gets one, made as `docs/balance/README.md` says, with its line added to that README's list.
- Write what the code does, naming the function and file that decide it where the other entries do. Where a doc and the code disagree, the code wins: fix the doc, unless the code is the bug.
- A change that touches both the system and particular characters goes in both: the rule in `system.md`, what it does to each character in that character's file.
- The move editor's Save writes its own items, ending in "(move editor)", into a character's file; a change made outside the editor is written by hand.
- Work on a branch updates the docs on that branch, so they reach main with the merge.
- A rule row is changed in its row file, `src/rules/<table>.h` (17 tables, each included inside its table in `src/pl_com.c`, `src/pl_bounce.c` or `src/pl_pds.c`), not in the engine file, and a rows-only change rebuilds one object; name the row file in the balance entry.

## Writing the docs

- Cite the game's code in docs by name and file, never by `file:line`: write `` (`guard_ck`, `src/pl_dmg.c`) ``, a code span with the function (or macro, type, table or field) and then the path; line numbers belong only to the generated pages (`docs/movelists`). The suite `doc_refs` (`tools/c/tests/test_doc_refs.c`) fails on a cited file or name that is gone and on any `file:line` in `docs/HOW_THE_GAME_WORKS.md` and `docs/MOVES_CHANGED_BY_EARLIER_ACTIONS.md`, so a commit that renames, moves or deletes a function those docs name fixes the doc in the same commit.
- A module of `tools/c` is documented in its own page under `tools/c/docs/` (`lib/`, `cmd/`, `editor/`, `tests.md`), and `tools/c/README.md` is only the index: a module's text goes in its page, a new page gets one row in the README, paths in a page are relative to `tools/c`, and the README and the pages are written one sentence a line.

## GitHub issues mirror the beads

The beads are mirrored as GitHub issues on `HASJ/Ultimate-Marvel-vs.-Super-Capcom-2`. Whenever you create, close, reopen or retitle a bead, or change its labels, run `tools/c/build/bead_push` once before ending your turn, after the last bead change: it pushes the beads that changed, with their open or closed state, from any folder (`tools/c/docs/cmd/bead_push.md`; if it is missing, build it as `mod_version` above). Do not run `bd github sync`: with this many beads it takes minutes and holds the store all along. Never pull or run a two-way sync unless the user asks. Never store a token in bd's config.

Every bead carries one objective label, and its GitHub issue the same: `category::bugfix`, `category::character-rebalance`, `category::combat-system`, `category::character-animation`, `category::system-ui`, `category::qol` (training mode and other conveniences), `category::netplay`, `category::tools` (move editor, measuring, generators and their tests), `category::performance`, `category::port-and-build` (port, build, upstream merges), `category::docs`, `category::other` or `category::complaints` (an agent's end-of-task complaint about what slowed its work: a flaky test, a broken script, a stale doc). A bug gets `category::bugfix` plus the label of the area it breaks. Give it at creation (`bd create ... --labels category::<name>`); the push carries it to GitHub.

## Testing

Every test, measurement and review of this repo goes through `tools/c/build/mvc2_test` (the user, 2026-12-25). It keeps each result with what the result depended on, so a result stands, in every worktree and session, until a change reaches it.

- **After a change**: build and install, then `mvc2_test need` lists the tests the change reaches and `mvc2_test run --needed` runs them. The change is proven when `need` lists nothing and no part it reaches is failing.
- **Before a merge to `main`**: the same two with `--merge`.
- **To try something in the game**: `mvc2_test probe <jobs file>`, or `probe -- <game arguments>`. Start with one character and one move.
- **In a review**: run `need` first, then read the recorded results with `show` and `compare`, and spend runs on cases nobody ran.
- A result that stands is the answer, a failure too: cite it as `<test>/<part>` with its key. `--again "<reason>"` and `--long "<reason>"` are for a reason outside your own caution, such as a suspected flake you can describe; the user reads every reason.
- Started by hand, the suites and the game's self-checks refuse (exit code 2) and name the command to use. Do not set `MVC2_TEST_RUN` to get around it: it is for work on the runners themselves.
- It joins the PC's queue by itself: call it directly, not through `heavy.py`. Exit codes: 0 passed, 1 failed, 2 wrong usage, 3 refused, 4 no result.
- A question no test answers yet: `mvc2_test new <name>`. A new measured row becomes the accepted one with `mvc2_test accept`, once the change behind it is known.

`docs/TESTING.md` has examples, the steps for a new test, and what to do when a test takes too long.

## Complaints

Every task on this mod ends with complaints (the user, 2026-12-25; a trial since 2026-12-24):

- Name what slowed you down: flaky tests, broken scripts, stale docs. Two at most a task, the worst ones; none if nothing did.
- File each one yourself as a bead labelled `category::complaints` and push it to GitHub as its issue. Say what happened, how to reproduce it and what it cost.
- Do not fix it inside the task that raised it. Once that task is finished, open the pull requests for your own complaints yourself, related ones grouped in one: a branch from `origin/main`, commits by the version rules of `AGENTS.md`, the issues named in the text. This is standing permission to push that branch, and only that: never `main`, never a tag. Leave the merge to the user.
- Anything risky gets no pull request: leave its issue open and ask the user. A complaint about a file outside the repository has no pull request either: say in its issue where the file is.
- A subagent or worker, which never commits, ends its report with a section `## Complaints`; the session that started it files them and opens the pull requests.

<!-- BEGIN BEADS INTEGRATION v:1 profile:minimal hash:46cd31e7 -->
## Beads Issue Tracker

This project uses **bd (beads)** for issue tracking. Run `bd prime` to see full workflow context and commands.

### Quick Reference

```bash
bd ready              # Find available work
bd show <id>          # View issue details
bd update <id> --claim  # Claim work
bd close <id>         # Complete work
```

### Rules

- Track project work in `bd`: tasks, follow-ups, and anything another session must resume. A built-in checklist (TodoWrite, TaskCreate) is for the current turn's steps only; markdown TODO files are never the record.
- Run `bd prime` for detailed command reference and session close protocol

**Architecture in one line:** issues live in a local Dolt DB; sync uses `refs/dolt/data` on your git remote; `.beads/issues.jsonl` is a passive export. See https://github.com/gastownhall/beads/blob/main/docs/core-concepts/sync-concepts.md for details and anti-patterns.

## Agent Context Profiles

The managed Beads block is task-tracking guidance, not permission to override repository, user, or orchestrator instructions.

- **Conservative (default)**: Use `bd` for task tracking. Commits follow the version rules at the top of this file and are made by the supervising session only; workers never commit. Run `git push`, tag pushes and Dolt remote sync only when the user asks. The one exception is the branch of a complaint's pull request ("Complaints", above). At handoff, report changed files, validation, and suggested next commands.
- **Minimal**: Keep tool instruction files as pointers to `bd prime`; use the same conservative git policy unless active instructions say otherwise.
- **Team-maintainer**: Only when the repository explicitly opts in, agents may close beads, run quality gates, commit, and push as part of session close. A current "do not commit" or "do not push" instruction still wins.

## Session Completion

This protocol applies when ending a Beads implementation workflow. It is subordinate to explicit user, repository, and orchestrator instructions.

1. **File issues for remaining work** - Create beads for anything that needs follow-up
2. **Run quality gates** (if code changed) - Tests, linters, builds
3. **Update issue status** - Close finished work, update in-progress items
4. **Handle git/sync by active profile**:
   ```bash
   # Conservative/minimal/default: commit per the version rules (supervisor only); report status and the push/sync commands, and wait for approval.
   git status

   # Team-maintainer opt-in only, unless current instructions forbid it:
   git pull --rebase
   bd dolt push
   git push
   git status
   ```
5. **Hand off** - Summarize changes, validation, issue status, and any blocked sync/commit/push step

**Critical rules:**
- Explicit user or orchestrator instructions override this Beads block.
- Do not commit or push without clear authority from the active profile or the current user request.
- If a required sync or push is blocked, stop and report the exact command and error.
<!-- END BEADS INTEGRATION -->
