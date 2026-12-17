# Kept characters and reused panels

Paths in this page are relative to `tools/c`.

- The suite `switch` (`editor/tests/test_switch.c`) is the gate of the work that keeps loaded characters in memory: what a load puts on screen is the same after another character was shown in between.
  `app_test_dump` (`editor/tests/app_test.h`) turns it into text:
  the character box and status, every row of the Move tree and of the movelist table (id, text, values, tags, open flag, the selection), the movelist panel's variables, the form selector, the dirty and undo state, every widget below the Character,
  Assists and Timers boxes (class, text, variable value, values, state, style, from, to, increment, width, justify, padding, anchor, the ttk state flags, the grid or pack options without the parent path, and the tooltip text, named by child index; not -wraplength, which follows the window's width),
  the choice lists (moves, versions, attacks, Action / State), and the selected state's and move's frame fields, and the assist slots' jump contexts (`app_assist_ctx_text`, the `[assist jump contexts]` section), with no pointer, timing or widget path name.
  It does not yet dump the sprite cache, strip, timeline or canvas: the task that caches sprites must add it.
  `app_test_dump_picked` adds the selected attack row, hitbox slot, hit-data fields and Live readout.
  The real-data switch case compares these fields on the first load and immediately after switching back from Venom Web.
  The move-pick comparisons flush the Live readout before taking the dump.
  Two cases, each comparing the text right after the load and with the first move that has an attack row picked: Strider (`05`) loaded, Venom (`0e`) loaded, `05` loaded again against the first load of `05` (an editor started on it with `app_new_with_char`) (the real data, read only);
  and `05` with its Walk forward field saved into a scratch copy of the repo (`data/`, `src/`, `include/`, `tools/move_editor` and three disc files under `test_tmp()`), then `0e` and `05`, against a fresh editor's load of the scratch copy.
  Further cases follow the kept characters (see the next item): an edited, unsaved `05` (the edit is discarded at the switch) is not put back, and its next load shows what the files hold;
  a data file (`data/char_05.c`) touched in a scratch copy makes the kept `05` not taken, and the next switch back is taken again, while a touched source file (`src/s_pl05.c`) makes it not taken; with `MVC2_EDITOR_KEEP=2`, loading four characters keeps two;
  and the store alone (`CharKeep` with made-up entries: the oldest leaves first, a take removes the entry, a changed file makes an entry not given back, the variable is read);
  a source file of both pages (the first `src/` or `include/` file both logs list) given another size and time, `0e` reloaded while it differs, then the file put back to its first size and time:
  `0e` is not given back after `05` (it was never put, because its log was not current at the end of its read), and its dump equals a fresh load;
  a reload of the shown `05` (`app_load_char` with the id on show, twice, with a made-up entry of `05` in the store) is never answered from the store, drops the entry and keeps the count; a clean `05` (saved, history forgotten) whose file the Save wrote is not put and not taken;
  and a change to `src/s_pl0e.c`, which the page-build index scanned and the page of `05` did not read, makes `ct_repo_index_reads_current` false (the fast path of the V entries is not taken) while `05` is still given back with the same dump;
  a text cache of the timing build filled with a newer text of a source file of `05` (the file saved, `gen_build_timing_clear_caches`, a reload of `05`), the file then put back to its first bytes and time and `05` loaded after `0e`, then a cache clear and `05` again:
  not given back, and its dump equals a fresh load (with a cache hit that noted the first state instead of the fill state, this fails);
  and the fast path of the store alone, with a made-up root (`a.c` defining `foo`, `b.c`), two made-up entries whose V value is the reach of `foo` and whose `idx_gen` is the current generation:
  the first is given back, and after `a.c` is rewritten to define no `foo` the second is not (with `ct_repo_index_reads_current` replaced by true it is, so the case has teeth); and a Save empties the timing caches:
  the super freeze length is cached, `src/hyper_ef.c` is changed by hand, the editor saves a field, and the length asked again is the new one (without `gen_build_timing_clear_caches` in `app_keep_clear` it is the cached one);
  and a reload of the shown character clears the kept fields' marks and memory: a constant of `05` marked invalid, then Ctrl+R, and the field is not marked, Escape is not eaten by its old memory, and the dump equals the first load.
  Two cases are about the kept mirror: the switch back to `05` copies no file (`src_stage_files_copied`) and shows the same folder, `app_keep_clear` removes the kept folders (gone from their names at once), and closing the editor removes the shown one;
  and with a file deleted under the mirror of the kept `05` the entry is still taken, a new folder is copied (the old one is gone) and the dump equals the first load.
  The suite sets `MVC2_EDITOR_KEEP=8` for its cases and puts the old value back;
  the shared test editor (`app_test_shared_get`) sets 4 in a single-process run (`--jobs 1`) and 16 in a parallel child when the variable is not set, because the many tests that load characters one after another need few kept ones.
  The first cases also check `app_keep_hits` (the switches served from the store: 1 after `05`, `0e`, `05`; 0 after a save).
  `move_editor_tests switch` takes about 120 s.
  The runner has no `--jobs`: its arguments are substring filters of the suite names, so a full run is `move_editor_tests` with none.
- Kept characters (`editor/char_keep.c`, `editor/app_nav.c`): `app_load_char` keeps the characters shown lately in memory, so a switch back skips the read.
  What is kept is the `NavLoad` (everything `nav_read` reads before the window changes: the C data, the tables, the catalog, the editor moves, the PL archive) with the `InputLog` of that read and a snapshot of it (`gen_stamp_snapshot`, `lib/gen_stamp.c`);
  the Tk widgets of the Character and Assists & Timers panels are kept where they would be the same ("Reused panels", below; the other panels are built again) and the entry also owns the mirror folder of its source stage (kept with it, so a switch back copies no source file; see `src_stage` below:
  `src_stage_reuse` checks every source file it copied, and the mirror's copy of it, against size and write time at the take, and when one differs the old mirror is dropped and a new one copied).
  Dropping the entry (`char_keep_drop`, `char_keep_clear`, the oldest beyond the maximum, `char_keep_free`) renames its folder to a trash name in the same parent (about a millisecond) and a worker thread removes it, so a Save,
  a Measure or a Test that empties the store does not wait for the removal (measured before: 21 `stage.rmtree` of 19 ms, 397 ms, for the 20 kept of a bench of 20 loads);
  the folders left are given to the worker when the program exits, which waits until the worker's queue is empty (at most 10 s, a guard against a hang).
  A killed editor leaves up to the store's count plus one folders in the temp folder;
  each editor start sweeps them (`src_stage_sweep_start`, `editor/main.c`, on a background thread of low CPU and I/O priority; started with 40 trash folders of 72 files it returns at once and finishes in about a second):
  every folder named `mvc2_src_g_*` (mirrors and trash; links are not followed or removed through) older than a minute (by its creation time) that a rename claims is removed,
  and a live editor's mirrors are never claimed because each holds a handle on its folder opened without `FILE_SHARE_DELETE` (its guard; `src_stage_open` fails like any stage error when the guard cannot be opened, after one retry), which the system closes when the process dies.
  The `g` in the name says that the folder is guarded;
  only guarded `mvc2_src_g_*` folders are swept, and the folders of the older builds and of the Python editor (`mvc2_src_pl*`, no guard) are never touched,
  whatever their age (nothing proves their owner gone: a wall clock that jumps forward can make a live editor's unsaved mirror look as old as any limit).
  `char_keep_take` gives an entry back only when every file, folder listing and value its read saw still looks as the snapshot says, else it is freed and the load reads the files.
  The snapshot holds the first state the process saw of each file (the rule of `input_log_note_read`: a cache that lives for the process holds a file's text from its first read, so the state of that first read is the one that describes the cache's content).
  That state can be older than the content of an entry (a file saved or restored since, then read again by a load that finds the older content in no cache), so four rules keep an entry from being shown stale:
  an entry is put only when its log is current at the end of its own read (`nav_read_guarded` checks the file states, `GEN_STAMP_FILE_STATES`, and drops the log of a read that saw a file change under it);
  the store is emptied, and the shown character loses its right to be put,
  whenever the editor writes the repository (`app_keep_clear`, in `app_mutation_begin`, `app_mutation_end`, `app_note_sources_saved`, `app_save_recover` and `app_restore_temp_test_patch`: Save, Restore, Backup, Git Commit, Measure, Rebuild, Test);
  and a reload of the shown character (Ctrl+R, Restore: `app_load_char` with the id on show) never takes from the store, drops any entry of that id and frees the instance it replaces instead of putting it;
  and the text caches of the timing build (`lib/gen_build_timing.c`: the source, the definitions, the freeze and the effect-step caches) are emptied by every move preview and filled again while the process runs, so they can hold text NEWER than the first state of a file,
  which is why `app_keep_clear` empties them too (`gen_build_timing_clear_caches`) and a cache hit notes the state the text was read at,
  not the first state (`input_log_note_file_state`; a log that holds two different states of one file records size -3, which no file has, so that entry is never current and is neither put nor taken).
  The snapshot can still describe a file as older than the content of an entry in one case, a cache that nothing clears (the page build, the catalog, the routine runner) that is first filled after a file changed and whose file is then put back to its first size and time outside the editor;
  the snapshot is checked against the disk at every take,
  which catches every other case (the check is split into spans: `keep.take.files` for the file, folder and tag entries, `keep.take.index` and, only when it fails, `keep.take.values` for the V entries;
  the entries made by the page build from the source index (`repo_values.c`) are a function of the files that index scanned, so they are taken as current, without being computed again (a second scan of 856 files, 700 ms),
  when the process has made only one page-build index (`ct_repo_index_generation` is 1, the entry's `idx_gen`) and every file and listing its scan read is as the scan saw it (`ct_repo_index_reads_current`); otherwise, after a change of root or of a scanned file, each V entry is computed and compared);
  the editor never resets those first states (it never calls `input_log_reset_states`).
  The files read fresh by every load and held by no cache (`data/char_XX.c`, `frame_boxXX.c`, `hit_XX.c`, `hit_dtXX.c`, the overrides JSON of the character, the character's own `PLXX_DAT.BIN`) take their state at each load (`input_log_forget_state`, `nav_forget_fresh_states`),
  so after an edit and a switch back the next entry is current again.
  Three `PL` files are not in that list:
  `PL00_DAT.BIN` (the damage reference is made once from it) and `PL24_DAT.BIN` and `PL2C_DAT.BIN` (the routine runner takes the grip tables of Cammy and Magneto from them, `routine_run_bee.c` and `routine_run_grav.c`, and keeps the routine's result in caches nothing clears:
  a kept page of those two characters could carry a value derived from the older file),
  so they keep the state of their first read;
  the effect is only that a changed one makes entries miss.
  A source file (`src/`, `include/`) saved or edited by hand keeps the state of its first read too,
  so the entries that read it are not taken again until the editor restarts (they are read again, correct, and only slower; a Ctrl+R after a Save of a source file makes the log hold two states of it, so the entries of the characters loaded after that are not kept at all until the editor restarts).
  Memory: when an entry is put, the archive's decoded-cell cache (`pl_dat_cell_cache_free`, which grows with every sprite drawn) is freed; the cells are decoded again on demand.
  A character is put back only when it has no staged operation, no undo or redo history and nothing unsaved; otherwise it is dropped when another is chosen.
  The store holds at most 40 characters (`CHAR_KEEP_DEFAULT_MAX`; measured on 2026-12-02 with all 58 other characters loaded in turn: 195 MB peak with nothing kept, 350 MB with all kept, 2.7 MB a kept character, 10 MB the largest growth of one load, so (600 - 195) / 10 = 40),
  and drops the one put first beyond that.
  `MVC2_EDITOR_KEEP=n` (0 to 255) sets the count; 0 keeps nothing.
  `app_keep_hits(app)` counts the switches served from the store, for the tests.
- Reused panels (`editor/char_panel.c`, `editor/app_assists.c`): a character switch keeps the widgets of the Character and the Assists & Timers panels where the new character would have the same ones, and gives them the new values (a Tk widget costs about 0.3 ms to make, more than its values do).
  The Character panel runs each group builder (Walk, Jump, Super Hop, the groups of constants, ...) once as a dry run, with `fp_out` set: the leaf makers (`char_label`, `char_spin`, `char_const_field`, `char_group`, ...) then record their arguments, the group's fingerprint, instead of making a widget.
  A group of the old panel with the same fingerprint (the tooltip texts, which carry the character's table index, are left out of it and set again with `tooltip_set_text` on the paths recorded per group in `char_gtip` (`char_gfp` holds the fingerprints);
  a constants group's variable names carry its list index, so the index is in the fingerprint) stays with its widgets,
  traces and variables and gets its values from `put_values`, as a refresh does;
  the others are destroyed (their fields untraced and freed) and made again, and `raise` puts the groups back in reading order, since the tab order is the stacking order.
  The kept fields of the Character panel start as fresh ones (`app_field_reset_orig`: Escape does nothing before a focus), and a build that died half way is swept at the next one (`sweep_grid`).
  The Assists panel keeps the slots' widgets, on every refresh (a staged edit, Undo, Save, a refused offset) as well as on a switch, while `assist_sig` (the slots, their team hyper rows and their counter row) is the same, and `slot_apply` puts in the move lists, the variables, the level boxes' states,
  the team hyper jump contexts and the props line;
  the timer rows are made again each time (their rows differ per character).
  `app_test_dump` compares both panels' widgets with a fresh load (`move_editor_tests switch`).
