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
| `beside:PATH` | A file in the folder that the main checkout lies in, byte for byte, such as the netplay server's program, which no worktree has; `absent` when there is none. No pattern |
| `file:PATH` | Files of the tree, byte for byte: those git tracks and those it does not ignore. A path without a file is an error |

| In a record only | |
| `read:PATH` | A file that a suite read, by its runner's list, byte for byte; `absent` when it was not there, `folder` when it is one |
| `list:FOLDER/PATTERN` | The names in a folder that a suite listed |

- A path may be a pattern with `*`, `?` and `**`.
- Without a `reads` line a test reads every file of the tree.
  That says nothing about the installed game: a test that starts it must name it.
- These count without being named: the `run` line, the team, `needs`, the settings of a run, `TEST_JUDGE_VERSION`, the program when it is one of `tools/c` (also as a path, `tools/c/build/NAME.exe`), and the scripts and files that the `run` line names.
- `game:` and `tool:` hashes come from the lists that the builds write ([build_inputs](build_inputs.md)), so a comment does not count.
- Not an input: a program that the `run` line finds on the PATH (`cmd`, `python`), and a checkout inside this one that git lists as a folder.

## A suite that is known by its list

What such a suite reads is only known after it ran ([test_registry](test_registry.md), `declared`).

- `test_inputs_of` gives what is known before: the program that runs it, by its sources, and what the registry says that decides the result.
  Only its own runner counts, so a change to the editor leaves the suites of the tools alone.
- After the run `test_inputs_add_list` adds the runner's list, and the key is the hash of both.
- To see whether a result stands, `test_inputs_again` takes the files and folders that its record names as they are now.
  With the same content the program would read the same files again, so the key is the record's own exactly when the result stands.
  Every record of the part is tried, the newest first, so the result of an earlier state stands again when that state comes back, also in another worktree.
- A file that cannot be read now fits no record.
- The list is about the content that the suite got: a file that changes after the suite has ended leaves it its record, and the next look finds it due.

## When the build cannot be used

`stale` says why, with the commands that help:

- there is no list, or it is not whole;
- a source differs from the list, or changed during the build;
- a file of a library that the tool was linked without (an `N` line) differs from the list, or the library's folder (`tools/c/lib`, `tools/c/editor`) has a new source: the next link may take it, and only a build can tell.
  Such a file is no input, so the result stands when the build leaves it out again;
- `src/`, `src/dc/` or `include/` has a file that the build does not know;
- an installed or built program is not the one its list names;
- an installed data file (a movelist, a palette section, a painting) differs from its source, or is older than what the build makes it from, or the install does not have it any more;
  what each is made from says the install's own list, [game_data](game_data.md), and an install without that list is refused as well;
- an installed `PLXX_DAT.BIN` is not what `data/` makes (`lib/pl_dat_build.c`); for Abyss, which the install never builds, its bytes alone count.

Only what the part reads can make it stale.

## Looking twice

- A `TestTree` hashes a file once.
  After `test_tree_refresh` it looks at every file again, but reads only those whose size, times or identity changed, or that changed less than 2 seconds before they were read.
- What it hashed is kept in the store for the next program (`.hashes`), under the same rule: a file is read again when its size, a time or its identity is another one.
  The time of the last change of any kind is part of that, so a file put in place with its old time is seen.
  The comparison of `PLXX_DAT.BIN` with `data/` is kept with the hash of every file it read (`lib/input_log`), and only for the program that made it.
  So is the answer of `char_reach`, with the hash of all that it was read from.
- What many parts ask for is found once in a round: the listing of a folder, the comparison of a `PLXX_DAT.BIN`, the new sources that a build does not know.
- After a run only what the run used counts: a source edited meanwhile is not in the installed build, so it does not spoil the result.
  The programs are compared too, although their hashes are not in the key: two builds of one source differ in their bytes.
- An input that cannot be read is an error, never a hash.
