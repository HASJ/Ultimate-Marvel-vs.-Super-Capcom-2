# decl_audit

Paths in this page are relative to `tools/c`.

- `decl_audit [--root DIR] [--all]` lists the functions that two files of the game's source declare differently (`lib/decl_audit.h`).
  The game is compiled with `-std=gnu89 -w`, so a prototype that disagrees with its definition is never reported and the call is compiled with the wrong argument or return type.
  It reads each module as the DC program builds it (`src/*.c` without the files `src/dc` replaces, and `src/dc/*.c` without `strt2.c`; the edits of `board_reads.tsv`, `arg_order.tsv` and `unset_locals.tsv` whose routine is `-` applied), the headers of `include`, `src` and `src/dc`,
  and the port's `port_prefix.h` and `naomi_host.h`, with `TARGET_DC`, `HOST_PORT` and `BUILD_DATE=20000529` defined.
  It takes the prototypes, `extern` lines and definitions at file scope, drops the parameter names,
  and compares the types as the build sees them (`Sint8`, `Uint8`, ... and the plain types by width and sign, `int` and `long` as one, `const` ignored, every pointer one type, `()` matches any parameter list, a declaration that returns `void` agrees with any return).
  A non-static function is compared across every file with its definition, or with the first declaration when it has none; a static one only inside its own file.
  A declaration it cannot read (a function pointer, a macro that makes a function) is left out.
  The allow-list in `lib/decl_audit.c` holds the 23 known differences with their reasons (19 are Capcom's own, 2 are `pl_sub.h`'s paired prototypes that a module selects with a macro, 2 are the wrappers' renames):
  a difference outside it, an edit row that does not find its text, and an allow-list row that no difference matches any more are failures (exit code 1), so the list shrinks with the code.
  The results (each failure; with `--all`, the allowed ones with their reason; the counts) come first and are the same on every run; the run metadata (folder, files read, time) follows.
  The suite `decl_audit` seeds a mismatch into a tree of its own and runs the tool's library on the game's tree (about 1.5 s: not in the fast tier).
  It has no Python original.
