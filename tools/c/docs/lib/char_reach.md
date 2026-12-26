# char_reach

Paths in this page are relative to `tools/c`.

- `char_reach`: which source files are one character's own, and which can run in anybody's match.
  An edit of a character's own file can only change the results of that character and of those that use its files.
- `char_reach_new` reads the sources a build of the game read (`lib/build_inputs`), as they are now.
  It takes about a second of processor time, reads nothing of the installed game and keeps nothing between calls.
  `char_reach_text` and `char_reach_parse` write its answer as lines and read it back: `test_inputs` keeps it so with the hash of the sources that it was read from.
- A file is a character's by its name: `src/s_plXX.c`, `src/plsXX_*`, `src/shlXX_*`, `include/plXX_*`, `include/shlXX_*` and `ports/port/game/shlXX_*` in the repository, XX from `00` to `3a`.
  Any other name is shared, those of `data/` too: a character's data is checked by building it.
- `char_reach_chars` gives the characters whose own files a character uses, also through one another, such as Roll with Mega Man's.

## When a character's file is shared

- A shared file includes it.
- A shared file names one of its functions or variables: a call, an address, a table, a name pasted together by a macro, a name inside a string.
  A declaration does not count.
  The exception is a call listed in `tests/character_calls.txt` (below).
- A character's file that is itself shared includes or names it.
- Its definitions cannot be read with certainty: a macro stands at file scope, a definition has no name or type that can be read, or the braces do not add up.

`char_reach_shared_file` gives each one with its reason.
The definitions are read from the source, never guessed from a name: `pl04_voice_req` is defined in `src/sound.c`.

## What the reader does

- Both branches of an `#if` count, and a shared file whose braces do not add up has every name in it counted.
- A macro that can lead to a character's name is expanded where it is used; where it cannot be followed, every name it could make counts.
- An `#include` is matched by the file name alone, in any case; one that gives its file by a macro counts as including every character's file.
- The port edits some sources as it builds (`ports/port/data/*.tsv`: module, routine, old text, new text).
  A name that an edit adds counts as the module's own: so Sabretooth's `pls2b_06.c` uses Magneto's `pls2c_00.c`.
  `SH4(name)` in an edit is the number of an address and does not count.
- `host_data.c`, which the port build generates, puts addresses of some characters' functions into the data of the original program.
  They do not count: the game reads that data only through the names in `ports/port/data/bound_dc.tsv`, and none of those holds such an address.
- It does not see a function that shared code runs through a pointer which the character's own code stored (its moves, its effects): that runs only where the character is.

## The listed calls

- `tests/character_calls.txt` lists the calls from shared code that run for one character alone: file, calling function, called function, characters, guard, with tabs between them.
  One line stands for one call, so a second call in the same function needs a second line.
- Read the call before listing it.
  The guard must hold in the shared code: a test inside the called function does not count, since an edit of the character's file could remove it.
- The guard is text that must stand in the calling function before the call, or anywhere in the function named after an `@`.
  That it really guards the call is the reader's judgement; the program only checks that the text is still there.
- Characters other than the owner of the called file count as using it: `pls1c_06_start` runs for Mega Man and for Roll.
- A line that no longer matches a call, or whose guard is gone, is an error that names the line: left in place, it would excuse a call that somebody adds later.
  Without the file nothing is excused.

`test_mvc2_test reach` checks all of this, and its report lists every shared character file with the reason.
