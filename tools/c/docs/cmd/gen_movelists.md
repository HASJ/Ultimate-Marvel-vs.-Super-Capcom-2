# gen_movelists

Paths in this page are relative to `tools/c`.

- `gen_movelists`: `tools/gen_movelists.py`.
  The first half (`build_page` and everything above `row_props`) is `lib/gen_build_rows.c` (`gen_build.h`) on the timing half `gen_build_timing`.
  The second half (from `row_props` to the end: the page types, the page texts, `INDEX.md`, the port's `.ml` files, the measure jobs, the overlay of the measured results and the mismatch report `docs/movelists/mismatches/`) is `lib/gen_page.c`, `gen_render.c`, `gen_merge.c` and `gen_outputs.c`.
  A move whose override has `"strength_versions": true` keeps its versions as rows even when they read the same.
  A move whose override lists `command_versions` (Mega Man's and Roll's Special Weapon Change: one entry per command with its `id`, `command`, `name` and the tlocal field its `_ck` routine `sets`) gets a row per command and strength,
  `<move>: <command name> (<strength>)` with the command's own input and the move id `<key>.<id>:<version>`, and the row's recipe carries the field as `command_sets` (`build_command_versions`).

  The program has four modes:
  - `gen_movelists [--chars IDS] [--out-root DIR] [--repo-root DIR] [--disc DIR] [--merge-measured PATH] [--no-measured] [--jobs N]` builds the pages from the character data, the catalogue and the calculator and writes the outputs.
    A character whose page fails gets a `WARN` line and a page with the note `generation failed: …`.
    `--pages DIR` takes the pages from JSON files instead.
  - `gen_movelists --changed [--chars IDS] [--out-root DIR] [--repo-root DIR] [--disc DIR]` builds the characters in IDS and every character whose stamp is not current, writes their files and updates the shared indexes,
    and prints `changed: <ids>` (`changed: none` and nothing else when every stamp is current: no file is touched).
    It takes no `--no-measured`, `--merge-measured`, `--pages` or `--check`.
    A selection of exactly the 59 characters runs as a full build and rewrites the indexes from scratch.
    A missing main index or a missing or stale `<out-root>/tools/movelist_stamps/shared.txt` selects all 59, including the first incremental run under an existing out-root without the shared stamp.
    The shared stamp records the state of both `docs/movelists/INDEX.md` and `docs/movelists/mismatches/INDEX.md`.
    With no measured folder, a normal build clears old mismatch reports for the characters it rebuilt if the report folder exists.
    Every build run (full, `--chars`, `--changed`) writes the stamp of each character it built to `<out-root>/tools/movelist_stamps/char_XX.txt` (untracked, `/tools/movelist_stamps/` in `.gitignore`; the format is `lib/gen_stamp.h`):
    the reads made before the loop (Ryu's `PL00_DAT.BIN`, the bounce rules), the reads of the character's page build and of its rendering (including `tools/movelist_measured/char_XX.txt` of the out-root), the generator's own executable, and, noted right after they are written,
    the character's own outputs (the `.ml`, the text page, the jobs file and its mismatch report `char_XX.json` and `.md`), so an output deleted or changed by something else makes the character stale.
    A stamp counts only for the out-root it was written for: one that does not list the character's `.ml` under the out-root being checked (a stamps folder copied from another out-root) is not current.
    A character whose page failed gets no stamp.
    A run that does not use the out-root's own measured results (`--no-measured`, `--merge-measured`, `--pages`) writes no stamp and removes those of the characters it builds.
    A stamp made for another `--repo-root`, `--disc` or generator program (another canonical path to the executable, such as a copy in another worktree) is not current.
    The selection is `gen_outputs_changed_chars` (`lib/gen_outputs.c`), the function `--changed` calls.
    The 59 checks run inside one check run (`input_log_check_run_begin/end`, `lib/input_log.h`):
    while it is open, `input_log_file_state_cached` (the F check), the folder listings (`input_log_hash_dir`, and the listing and the per-file tag masks of `input_log_char_tag_scan`) and `input_log_value_compute` answer each path, folder or value from the first computation, so `src/pl_bounce.c`,
    which 59 stamps list, is stat'ed once, the listing of `src/*.c` that the 59 T entries hold is made once, each source is scanned for tags once, and a V entry shared by stamps is computed once;
    `repo_values_validate` (the check that the files the index scanned are unchanged) also runs once per run, and the index is built at the first V entry that needs it.
    The answers are dropped at the end of the run (the editor never opens one, so its checks look at the disk every time), and a file changed during the run is not seen by it.
    A stamp is searched as text for the three required F entries (`pl_bounce.c`, `PL00_DAT.BIN`, the executable) instead of being parsed into a log first.
    The check is split into the spans `gen.changed.files`, `.dirs`, `.tags`, `.values` and `.validate` (sums over all stamps, `gen_stamp_check_spans_note`; the file checks made by `.validate` are also in `.files`).
    On an unchanged tree of 59 stamps the check took 4.1 s before and 1.0 s after (the 0.6 s left is the repo index built once for the V entries, the 0.2 s of tags is each source read once, measured on 2026-12-02 with other builds running).
    The suite `pages_changed` (`tests/test_pages_changed.c`) runs the built `gen_movelists` on a copy of the inputs under `test_tmp()`:
    a full run, `--changed` with nothing changed (nothing built, no file touched), after a touch of `src/s_pl05.c` (`05` only), after an overwritten page of `05` (`05` only), and after a value edit of its overrides, whose tree equals a second full run's byte for byte.
    "All the characters" are six there: the suite sets `MVC2_GEN_TEST_ALL=00,05,0e,22,29,38` and looks at the real 59 only as the list a run without the variable takes; `pages_generated` builds those.
    A part of the suite whose first full run fails ends there.
    It checks that either damaged index selects all of them, a full incremental rebuild repairs the index and removes stray jobs files, and starting the same executable through another case or 8.3 spelling leaves all stamps current.
    It also checks that a subset run clears stale reports for a rebuilt character when the measured folder is gone;
    the selections for a touched `src/pl_bounce.c` (the characters whose stamps list it: all) and for another size of the executable's entry (all) and for the executable at another path (all) call the library function and build nothing,
    as do the selections for a touched `PL05_DAT.BIN` (`05` only) and a touched `data/char_05.c` (none: no page reads it);
    the stamp of `05` written by a cold `--changed` run lists the same F, D, T and V entries as the one of the full run.
    It also runs `--chars 00,05,22` with `--jobs 1` and twice with `--jobs 2` (the second split by the times the first left): the trees are equal byte for byte and the stamps of the three equal the `--jobs 1` ones (the entries under the out-root without their states), each with its `.ms` file;
    and `--chars 05,22 --jobs 2` with an empty repository folder (no `data/char_00.c`), where both children fail: exit code other than 0, both characters named on the standard error, no page, INDEX.md or stamp written; `--dump-pages` with `--jobs 2` writes the same page files as `--jobs 1`;
    the `gen.jobs` span shows that `--jobs 2` started children and `--jobs 1` did not; and one full run with the child of `22` (and the characters of its share) failing on purpose: exit code 1, their files are as they were, INDEX.md is unchanged, their stamps are gone and no other character is stale.
  - `--dump-pages DIR` writes the built pages, one JSON file per character, in the Python dataclass's field order, and beside each `char_XX.ms` (the milliseconds its build took); with `--dump-inputs` also `char_XX.inputs` (the stamp text of its input log).
    An in-process run that dies after it found the repository (the children, which get `--repo-root`, are such runs) leaves its message in `DIR/error.txt`; a parallel `--dump-pages` parent that dies writes no `error.txt`: it removes its temporary folder and prints the message on the standard error.
    These files are what the children of `--jobs` hand to the parent.
  - `--jobs N` (1 to 64; when `--jobs` is not given, `default_jobs` in `cmd/gen_movelists.c` honors `MVC2_GEN_JOBS` when in `1..64`, else `GEN_JOBS_DEFAULT` 4: a full `--no-measured` run with known times took 47.4 s at 2, 34.4 s at 4, 35.0 s at 6 and 34.3 s at 8; character `21` alone is about 25 s,
    so more than 4 gains nothing and 4 starts the fewest processes) builds the pages in N hidden child processes (`CREATE_NO_WINDOW` through `proc_spawn`, a job object that ends them with the parent),
    in every build mode (full, `--chars`, `--changed`).
    A run whose build set has fewer than two characters, or `--jobs 1`, builds in the process itself with no child.
    The parent splits the characters into min(N, characters) shares: by the build times of the last runs, heaviest first onto the share with the least load (a character with no time counts as the mean of the known ones), else interleaved.
    The times are kept one small file per character, `<out-root>/tools/movelist_stamps/char_XX.ms`, written by every run that builds pages (stamps or not; not by `--pages`).
    Each child runs `--chars <share> --dump-pages <temp>/gen_movelists_<pid>_<tick>/job<k>` (with `--dump-inputs` when the run writes stamps);
    the parent loads the pages and reads each character's `char_XX.inputs` back into the log of that page (the states are those of the first read in the child; the parent's own executable entry is the state it had before the children started), then renders and writes every output once,
    as in a run without `--jobs` (paths use the system code page in the generator and are converted to UTF-8 when launching its children):
    its own reads while rendering are added to that log, its outputs take their state after its write, and the stamp is written from it.
    The stamp of a character equals the one a `--jobs 1` run writes (the suite `pages_changed` compares the stamps of `00`, `05` and `22` and the written files of both).
    A `WARN` line of a failed page is printed by the parent, in character order.
    If a child fails (exit code other than 0, or no page), the parent names its characters on the standard error (with the child's message from `error.txt`), writes nothing for them,
    writes the characters of the other children as a subset run (so the old files of the failed ones stay as they were, and INDEX.md keeps their entries when INDEX.md existed before the run; when it did not, the new INDEX.md lacks them),
    removes the stamps of the failed characters (so the next `--changed` builds them again) and exits with 1;
    when every child failed it writes nothing at all.
    A parent that dies removes its temporary folder; folders of killed runs more than a day old are removed at the next parallel run.
    `--jobs` with `--check` or `--pages` is a usage error (exit 2).
    With `--dump-pages` it builds the pages in children the same way (the children are given `--jobs 1`), takes the times that guide the split from the `char_XX.ms` files of the dump folder,
    writes the pages and `.ms` files there and exits 1 when a child failed (the characters of the failed children get no page);
    the page files equal those of a `--jobs 1` dump (each `.ms` file holds its own run's time).
    The environment variable `MVC2_GEN_TEST_FAIL_CHAR=<hex id>`, read only by a `--dump-pages` run that builds in process, makes it die when its characters include that id: the tests use it to fail one child on purpose.
    The environment variable `MVC2_GEN_TEST_ALL=<hex ids, as --chars takes them>` stands for the 59 wherever a run means all the characters: a run without `--chars`, the selection of `--changed` and the test whether that selection is a full build (`gen_outputs_all_chars`, `lib/gen_outputs.c`).
    Only the suite `pages_changed` sets it; `measure_movelists` does not read it.
    The spans `gen.jobs` (the children running) and `gen.load` (reading their output) show in `MVC2_TIMING`.
  - `gen_movelists --check [--chars IDS] [--out-root DIR]` is the output validation mode (`check_outputs`), with the Python's lines and exit code (`CHECK PASS N characters`).

  A full run removes a stale character file.
  A `--chars` run writes only its characters and the indexes.
  The built pages equal the Python's byte for byte on the 59 characters.
  The earlier full parity run (`59 characters, 1853 rows, 594 mismatches`) wrote the 356 tracked files byte for byte, and full and subset out-roots matched the Python reference.
  That run took about 90 s, against about six minutes for the Python.
