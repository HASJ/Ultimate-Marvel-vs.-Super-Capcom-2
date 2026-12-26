# bead_push

Paths in this page are relative to `tools/c`.

`bead_push` brings the GitHub issues in step with the beads after a bead has changed (`cmd/bead_push.c`, `lib/bead_push.c`).
It takes the place of `bd github sync --push-only` and of the loop over the state of every issue after it.

```bash
tools/c/build/bead_push --dry-run   # says what would be pushed, changes nothing
tools/c/build/bead_push             # pushes the beads that changed
tools/c/build/bead_push --all       # compares with every issue on GitHub
```

- **Why not bd's own push**: bd 1.3.4 looks up one cache entry per bead, and with an embedded store each look-up opens the whole database again.
  With 1187 beads one push took 161 s of processor time and read 16.7 GB, and every other `bd` command waited for the store meanwhile.
- **What it does**: it reads the beads with one `bd list`, and with one `gh api` call the issues that changed on GitHub since the last complete push.
  A bead whose title, description, state or labels differ from its issue is pushed with one request; a bead without an issue gets one, and its link is written with `bd update --external-ref`.
  The store is not held while GitHub answers.
- **The fields** are those that bd sends: the labels are `type::`, `priority::` and `status::` (in progress, blocked, deferred) and the bead's own.
- **State**: an issue that a pull request closed while its bead is open is opened again, and one whose bead was made and closed before the first push is closed.
  A change that somebody made to an issue by hand is overwritten with what the bead says.
- **What it remembers** is in `.beads/github-push.json` of the store: the number of each bead's issue and the hash of what was pushed last.
  The file can be deleted: the next run then reads every issue once.
- Two runs at once wait for each other (`.beads/github-push.lock`), so that a new bead does not get two issues.
- A bead linked to another repository is left alone.
  A link under the repository's name before 2026-12-15 counts as this repository's.
- `gh` signs in by itself; the program asks for no token and keeps none.
- `--store`, `--repo`, `--bd` and `--gh` name another store, repository or program; the suite `bead_push` uses them to run against stand-ins.
- Exit codes: 0 done, 1 something was not pushed (the next run tries it again), 2 wrong usage.
