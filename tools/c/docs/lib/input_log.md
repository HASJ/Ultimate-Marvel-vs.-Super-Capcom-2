# input_log

Paths in this page are relative to `tools/c`.

- `input_log` and `gen_stamp` (`tests/test_input_log.c`, suite `input_log`): the record of what a run read, the base of "regenerate only what changed".
  `input_log_push(log)` makes a log collect, `input_log_pop` ends it, and the logs form a per-thread stack (a note goes to every pushed log; with none pushed a note does nothing, so no output changes).
  The runners' `--reads` lists what a suite read from such a log ([tests](../tests.md)).
  `util_read_bytes`, `util_read_text`, `util_file_exists` and `util_list_dir` note what they touch (a file path, or a folder and its pattern with the names found).
  Paths are stored absolute, with `/`, a lower-case drive, deduplicated and sorted.
  A cache of a source file or of something parsed from one must note that file on a hit too, because a hit skips the read: `input_log_note_file`, `input_log_note_join`, or `input_log_capture_begin/end/replay` (a log kept beside each entry and replayed on a hit).
  A mass read that a build uses only a little of is not noted file by file:
  the repo index (the 856 files `code_timing_interp.c` scans) is noted as one V entry per name the build looked up, and the files that hold a character's tag (`PLxx_L`, `routine_run_tagged_sources`) as one T entry plus an F entry for each of those files only;
  the index scan itself runs in `input_log_private_begin/end`, out of every log.
  A cache that answers such a lookup from memory must note the same entries on a hit.
  `gen_stamp_write(path, log)` writes one line per entry, of four kinds:
  `F<TAB>path<TAB>size<TAB>FILETIME`, `D<TAB>dir<TAB>pattern<TAB>sha256 of the sorted names`,
  `T<TAB>dir<TAB>pattern<TAB>PLxx_L<TAB>sha256 of the sorted names of the files that hold the tag` and `V<TAB>domain<TAB>key<TAB>value` (domains `repo_reach` and `repo_hitwork`, key `<root>|<name>`, computed again from the current files by `repo_values.c` when the stamp is checked);
  the text ends with a closing line `E<TAB>count` (the number of entry lines before it).
  The file is written to a temporary file beside it and renamed over the old one (`MoveFileExA` with `MOVEFILE_REPLACE_EXISTING`), so a run killed in the middle leaves the old stamp.
  `gen_stamp_current(path)` is true while the stamp ends with its closing line, has that many entry lines (at least one) and every entry still matches; an empty, cut-off or malformed stamp is not current.
  It is false when an entry differs (a changed or deleted file, a file added to a listed folder, a file that gains or loses the tag, or a name whose reach in the repo index changes, makes it false; an edit of a source that leaves every looked-up answer as it was does not),
  and `gen_stamp_read` loads a stamp into a log.
  `gen_stamp_to_text` and `gen_stamp_text_current` do the same on text in memory.
  The suite checks the cold run of a page (alone, in a child process) and the warm run (after Ryu's page) note the same sets (F, D, T and V) for characters 05 and 22, and edits of a copy of the inputs show what a stamp depends on:
  a value of Strider's own source changes only Strider's stamp, a value in a shared function changes none, a change of what a looked-up name reaches changes the stamps that hold the name, and a file that gains the tag of one character changes the stamp of that character only.
  It also checks that an empty, a cut-off and a malformed stamp are not current and that a write leaves no temporary file.
  The size and time of an F entry are recorded when the entry is noted (the first-read rule below; a read is noted before the file is opened, so the state is not newer than the content read; `input_log_merge` and capture/replay carry the states), not those of the end of the run:
  a file edited while a run is in progress makes that run's stamp stale.
  An output is noted with `input_log_note_written` right after its write, which takes the state after the write and replaces an earlier one.
  A cache that outlives the log that filled it and notes a file again at a hit without a captured log (`load_cached_src`, `load_src`, the `hyper_ef.c`, `sel_*` and `chrdef.c` caches, the files the routine runner reads once) gets the state of the FIRST read of the file by the thread:
  `input_log_note_read` (called by `util_read_bytes` and `util_file_exists`, with a log pushed or not) keeps the state the file has at the first read of each path and never updates it.
  With no log recording (none pushed, or notes suspended) and the path already in the table, `input_log_note_read` returns after one lookup;
  it skips the copy of the path only for an absolute path under 512 bytes that is already full (`already_full`: a drive letter, a separator and no `.`, `..` or empty part; its separators and drive letter are made as `input_log_normalize` makes them in a stack buffer),
  and any other path is normalized as before.
  The first read of a path still stats it and keeps its state, with or without a log, so no stamp or snapshot changes.
  Every later note of the path under any log, a fresh read or a hit (`input_log_note_file`), takes that first state, not a stat at the time.
  A file edited after its first read therefore stamps as it was, so the character is built again next time and a page built from older cached text is never called current (the price is one extra rebuild when a file is edited in the middle of a run).
  A path no read has touched is noted with its state now.
  A private log (`input_log_private_begin`, the repo index scan) is the exception: its owner checks itself against it, so it takes the state now.
  `input_log_note_written` (outputs) sets the kept state to the state after the write, and `input_log_reset_states()` forgets the table, for a task that drops its caches (`gen_movelists` never calls it).
  `input_log_forget_state(path)` forgets one path (the move editor does it for the files each of its loads reads fresh, and never calls `input_log_reset_states`: the first states of the files the process caches stay).
  `input_log_forget_prefix(dir)` forgets the first state of every path in the folder `dir` or under it (a sibling whose name starts the same, such as `dir_other`, and every other path stay; on Windows the folder is compared without case, and a trailing separator is ignored),
  with the tag scans and the recent-note entries kept for those paths;
  `src_stage_close` calls it for the mirror it retires, so a reload leaves no state behind.
  `input_log_state_count()` is the number of paths in the table (for the tests; `test_forget_prefix` checks that the two files under a folder are forgotten and take their new state at the next read, while a sibling folder and another folder keep their first state).
  `input_log_note_file_state(path, size, time)` is the note of a hit of a cache that is cleared and filled again while the process runs (the text caches of `gen_build_timing.c`, whose text can be newer than the first read):
  the log takes the state the text was read at, not the first state, and a log that already holds a different state of the file gets size -3 and time 0 (`STATE_MIXED`), which no file has,
  so a stamp or snapshot of it is never current (`test_note_file_state` in the suite checks the explicit state, both orders against a read, and a different explicit state, and an explicit state followed by `input_log_note_file` of a different first-read state,
  which also gives -3 (an equal one leaves the entry as it was): a note of a cache that is never cleared does not leave the entry with the newer fill state).
  `gen_stamp_snapshot_current_part(snap, part)` checks one kind of entry (`GEN_STAMP_FILES`: all but V; `GEN_STAMP_VALUES`: V only; `GEN_STAMP_FILE_STATES`: F only),
  and `ct_repo_index_generation` / `ct_repo_index_reads_current` (`lib/code_timing_priv.h`) tell which page-build index the process made and whether every file its scan read is as it was.
  The table is per thread (the build is single-threaded).
  The generator notes its running executable by canonical path (a path that does not fit the buffer dies); `LOG_STACK_MAX` (8) is the depth of the stack.
  `input_log_check_run_begin/end` open and close a check run on the thread (`gen_outputs_changed_chars` does, around its 59 stamp checks):
  until the end, `input_log_file_state_cached` (the F check), the folder listings (`input_log_hash_dir`, and the listing and tag masks of `input_log_char_tag_scan`) and `input_log_value_compute` give the answer of their first computation for the same path, folder or value.
  These answers only feed comparisons: `input_log_file_state`, the first-read table, the tag memo, the repo-index log and `input_log_note_written` always take a real stat, `util_read_bytes` and `util_list_dir` are not cached, nothing may be written during a run, and a second begin is ignored;
  `input_log_check_run_serial` is 0 outside a run and differs for each run, `input_log_stat_count` counts the real stats (for the tests).
  `test_check_run` checks that two stamps that hold one file, one folder and one value cost one stat and one computation in a run (and one per stamp outside), that a change of the file or of the folder makes both stale in the next run, and that nothing outlives a run;
  `test_check_run_tags` (two stamps that hold the tag listing of one folder cost one listing, `input_log_listing_count`; a file that gains or loses the tag makes the T entry stale in the next run; `PL0a_L`, `XX0A_L`, `PL0A_X` and `PL0_L` are never current, `PL0A_L` is);
  `test_check_run_index` (a second run in the same process sees a change to a file the repo index scanned); `test_check_run_stored_state` (a file whose first read falls inside a run, after its F check and a change made by hand, is recorded with the state at the read, not the one the check kept);
  `test_first_read_without_log` checks that a read made with no log pushed keeps the first state of the file for a log that notes it later.
