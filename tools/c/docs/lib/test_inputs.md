# test_inputs

Paths in this page are relative to `tools/c`.

- `test_inputs`: what the result of one part of a test depends on, as names with hashes.
  Their SHA-256 is the key that the result is kept under, so the same content in another worktree or after a merge gives the same key.

| `reads` | What it stands for |
|---|---|
| `game:shared` | Every source of the installed build that is not one character's own, its compiler and options, the installed DLLs and every file of `disc` that is no `PLXX_DAT.BIN` |
| `game:char/XX` | The files of character `XX` and of those it uses ([char_reach](char_reach.md)), and its installed `PLXX_DAT.BIN` |
| `game:all` | `game:char` for every character |
| `game:team` | `game:char` for everybody in the part's `team` line |
| `tool:NAME` | The sources that a program of `tools/c` was linked from, its compiler and options |
| `dist:PATH` | Installed files below `ports/build-dist`, byte for byte; `absent` when there is none |
| `file:PATH` | Files of the tree, byte for byte: those git tracks and those it does not ignore. A path without a file is an error |

- A path may be a pattern with `*`, `?` and `**`.
- Without a `reads` line a test reads every file of the tree.
  That says nothing about the installed game: a test that starts it must name it.
- These count without being named: the `run` line, the team, `needs`, the settings of a run, `TEST_JUDGE_VERSION`, the program when it is one of `tools/c` (also as a path, `tools/c/build/NAME.exe`), and the scripts and files that the `run` line names.
- `game:` and `tool:` hashes come from the lists that the builds write ([build_inputs](build_inputs.md)), so a comment does not count.
- Not an input: a program that the `run` line finds on the PATH (`cmd`, `python`), and a checkout inside this one that git lists as a folder.

## When the build cannot be used

`stale` says why, with the commands that help:

- there is no list, or it is not whole;
- a source differs from the list, or changed during the build;
- a file of a library that the tool was linked without (an `N` line) differs from the list, or the library's folder (`tools/c/lib`, `tools/c/editor`) has a new source: the next link may take it, and only a build can tell.
  Such a file is no input, so the result stands when the build leaves it out again;
- `src/`, `src/dc/` or `include/` has a file that the build does not know;
- an installed or built program is not the one its list names;
- an installed movelist or palette section differs from its source, or a painting is older than what it is packed from;
- an installed `PLXX_DAT.BIN` is not what `data/` makes (`lib/pl_dat_build.c`); for Abyss, which the install never builds, its bytes alone count.

Only what the part reads can make it stale.

## Looking twice

- A `TestTree` hashes a file once.
  After `test_tree_refresh` it looks at every file again, but reads only those whose size, times or identity changed, or that changed less than 2 seconds before they were read.
- What it hashed is kept in the store for the next program (`.hashes`), under the same rule: a file is read again when its size, a time or its identity is another one.
  The time of the last change of any kind is part of that, so a file put in place with its old time is seen.
  The comparison of `PLXX_DAT.BIN` with `data/` is kept with the hash of every file it read (`lib/input_log`), and only for the program that made it.
- After a run only what the run used counts: a source edited meanwhile is not in the installed build, so it does not spoil the result.
  The programs are compared too, although their hashes are not in the key: two builds of one source differ in their bytes.
- An input that cannot be read is an error, never a hash.
