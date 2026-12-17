# src_stage

Paths in this page are relative to `tools/c`.

- `src_stage`:
  `tools/move_editor/src_stage.py`,
  the editor's source edits (assist moves and levels, team hypers, counters, entry offsets, assist types, timer lengths, character properties and constants, normal cancel rules, and, beyond the Python, the literal speeds of shot files:
  a "shot" op through `shot_props`) staged as ops on a private mirror of the character's source files (its shot files `src/shlXX_*.c` and `src/plsXX_*.c` too: `src_stage_files_at`) in the temp folder until Save.
  The readers show the mirror's values; `preflight` replays the ops on a fresh copy, `backup_files` lists the real files a commit writes, and `commit` replays the ops on the real source with the writers of `src_patch`, `char_props` and `nml_cancels`.
  A failed `reset` keeps the staged ops.
  The stage files and the character's own header are copied by `CopyFileA` (the copies are plain files: read-only, hidden and system are cleared), each source file's size and write time is noted when it is copied (`SrcStageStamp`), each copy's write time is set to the time of the copy (`touch_now`),
  and the stamp records that copy time;
  the remaining non-stage `include/plXX_def.h` headers (read-only: neither the stage writers nor Save/Test in Game write or copy onto them) are hardlinked via `CreateHardLinkA` when on the same NTFS volume and the source is plain (keeping the source's write time untouched;
  `linked` is set in `SrcStageStamp`, and `util_write_bytes` breaks multi-link files via temp + `MoveFileExA(..., MOVEFILE_REPLACE_EXISTING)` before writing so repo files stay untouched),
  falling back to `CopyFileA` across volumes or non-plain attributes.
  `src_stage_open` is timed in the sub-spans `stage.mkdir`, `stage.list`, `stage.copy` (and the line `stage.copy.files=N.bytes=M.links=K`) and `stage.discard` (`src_stage_close`: the rename to trash; the removal is the worker's and is not timed).
  After it clears the readers' caches for the mirror (`char_props_forget_root`, `frame_data_clear_source_caches`), `src_stage_close` forgets the thread's first-read states of the mirror's files (`input_log_forget_prefix`):
  every open makes a new folder, so without it each reload (Ctrl+R) would leave its paths in the table; the states of the repository's files stay, and `src_stage_park` forgets none (a parked mirror is read again).
  `test_closing_a_stage_forgets_its_mirror_states` opens, reads and closes a stage five times and checks that the table grows while the stage is open and is back to its size after each close, and that a repository file edited afterwards is still noted with its first-read state.
  A stage with no staged op can be parked (`src_stage_park`: the readers' caches for its folder go, as at a close) and used again (`src_stage_reuse`:
  true when every file the copy listed has the size and write time it had and its mirror copy is there with that size and the write time the stamp recorded for the copy (so a mirror file written again is not current), and no op is staged;
  `nav_open_stage` also requires the stage's root and character to be the load's; the readers' caches are emptied as at an open; `src_stage_files_copied` counts the files copied by the process, for the tests).
  The editor does this for a kept character (`nav_open_stage`, `app_load_char`): a switch back that is taken from the store costs the stat of about 140 files (`nav_read.stage` 6 ms against 100 ms for the copy of 72 files, 0.8 MB, that a first load makes).
  Where it differs from the Python is listed in `src_stage.h`: above all, the mirror also holds every `include/plXX_def.h`, because the C move names are read under the root they are given.
  `frame_data_timer_source_files` gives it the names of a character's timer sources.
  The suite `src_stage` holds the stage cases of `test_char_props.py`, `test_frame_data.py`, `test_editor.py` and `test_nml_cancels.py` that need no Tk, and checks the normals of `nml_cancels` on a mirror against the real root,
  the reuse of a parked stage (only while every source and mirror file is as the copy left it) and the sweep (an orphan and a trash folder are removed, a stage's own mirror and other folders are not, folders younger than the age are not; a folder of the older prefix, `mvc2_src_pl*`, is never taken,
  new or dated 1981; a helper process of the test exe holds a stage, the sweep spares it, and after the helper is killed a sweep (tried for up to 2 s) removes it, another helper checks that exit waits for 40 mirrors to be removed, a mirror held open without delete sharing keeps its name, emptied,
  until closed, a junction inside an orphan or named like a mirror is not followed, and copied files get the copy's write time).
  - Omega Red's Character workspace has a **Carbonadium Coil** group for the four integer drain amounts in `src/shl30_01.c:shl30_01_dm`: health restored (1), victim health lost (2), meter gained (1), victim meter lost (2), per drain event.
    The source uses punch for health and kick for meter; the values are shared by the ground and air held-opponent drain routine.
    The team_type 8 assist auto-throws rather than entering that drain loop (s_pl30.c:coil_hold/coil_act).
    Health fields accept 0..144 internal units (one full health bar); meter fields accept 0..72 before the optional Dreamcast double-gauge rule.
    All engine arguments are Sint16, but gauge_add performs only one carry/borrow of 144; the 72 cap preserves a legal gauge remainder even when doubled.
    This is a conservative gameplay-safe editor limit, not the storage type maximum.
    The sign of each source argument is retained.
    An unrecognized drain routine is read-only.
    Edits are staged with Undo/Redo; Save writes the source file with the usual backup, and Rebuild EXE is required.
    The game's health cap, recoverable health, and gauge rules still apply; these numbers do not set drain frequency, and `move_preview_build_coil` (`routine_run_coil.c`) consumes staged `coil:*` amounts when running the Carbonadium Coil capture preview.
