# test_registry

Paths in this page are relative to `tools/c`.

- `test_registry`: reads the registered tests, one file each in `tests/registry/<name>.txt` of the repository.
- A line is a word and what it says; `#` starts a comment at the start of a line or after a blank.
  Anything it does not know is an error that names the file and the line, and then no test runs.

| Word | What it says |
|---|---|
| `name` | The test's name, which is the file's; not `probe`, the store's folder for probes |
| `asks` | The question it answers |
| `kind` | `check` (passes or fails) or `measurement` (rows, compared with the accepted ones) |
| `parts` | `char` (every character outside Abyss), `checks`, `suites PROGRAM ...` or the names of the parts; without it the test is one part |
| `without` | With `parts checks`: `FLAG: why` for a check that is no part; may repeat |
| `passes` | With `parts checks`: `FLAG: text`, the text that the game's log must have; one line for each part |
| `run` | The command of one part; `"..."` holds a word with blanks |
| `accepted` | The file with a measurement's accepted rows |
| `team` | `A with B,C against X,Y,Z`, who stands in the run; `team XX: ...` is for part `XX` alone |
| `reads` | What the result depends on ([test_inputs](test_inputs.md)); may repeat |
| `when` | `change` (needed after a change that reaches it), `merge` (before a merge), `release` (once per roadmap version, and by `run --all`) or `asked` (only when it is named: `--all` leaves it out) |
| `limit` | `N s` or `N min` for all parts together; 5 minutes when left out |
| `pc` | `N at once`, `alone`, or both with a comma |
| `needs` | `sound: ` and the reason |
| `declared` | With `{declared}` in the run line: the suites, by their plain names, that go by the `reads` lines; may repeat |

- `{part}` is replaced in `run`, `accepted`, `team` and `reads`.
  In `run`, `{root}` is the repository, `{out}` a new folder for what the run writes, and `{dist}` the part's run folder of the game.
- The command starts in the repository.
  Its first word is a program of `tools/c` when there is one of that name, a path below the repository when it has a `/`, and otherwise looked up on the PATH.
- `parts checks`: every row of `ports/port/sdl/check_flags.h` that has a function.
  A row with neither a `passes` nor a `without` line is an error, and so is a line without its row: a new check of the game cannot be forgotten, as nothing runs until it is named.
  The rows marked `keeps_sound` run with the sound emulation on.
- `parts suites PROGRAM ...`: every suite that `PROGRAM --list` calls slow; a suite split in parts gives `suite#1`, `suite#2` and so on.
  The run line is `{runner} ... {parts}`: one command for each program, with the names of all parts that are due.
  A program that is not built, or has no `--list`, makes the test one part that is refused until it is built.
- With `{declared}` in the run line, which stands for the names of all `declared` lines, the runner lists what each other suite reads into `{out}/<part>.txt` ([tests](../tests.md)).
  Such a part depends on the files of its list and on its runner, and not on the `reads` lines.
  A name in a `declared` line that is no slow suite is an error, as a suite with a mistyped name would be taken by its list.
- A program that runs in its folder (`{dist}/mvc2dc.exe ...`) starts there.
- A measurement's parts are characters, and its rows are read from `{out}/char_{part}.txt`.
- A `passes` text that ends in a letter or digit must end a word in the log: `PASS all` is not in `PASS all_10_states`.
- A command given to `cmd /c` is written with `\`: `cmd` takes a `/` for the start of an option.
- A script that starts games itself takes `{dist}` as an argument, takes the game from there and keeps what it wants to keep in `{out}`.
  Its exit code is 0 or 1 when it has a verdict and 2 when it could not do its work.
- Several parts at once that start the game must use `{dist}`, or their games would write over each other; a run in `{dist}` must read the game.
