# backup_git

Paths in this page are relative to `tools/c`.

- `backup_git`: `backup_git.py`: the move editor's backups (`BackupManager`), its git helper (`GitManager`) and `rebuild_pc_port`.
  A character's default backup (the original baseline and a snapshot made without a list of files: `backup_git_default_char_files`) holds the files of its `PLxx_DAT.BIN`, its four data files,
  `src/s_plXX.c` and the four game source files of the rule tables (`src_files[]` of `lib/src_regions.h`: `src/pl_act.c`, `src/pl_bounce.c`, `src/pl_com.c`, `src/pl_pds.c`; the Python's list ended at `pl_bounce.c`), those that exist;
  a restore of that backup puts all of them back.
  Every git call drops the `GIT_DIR` family from its environment, and `commit_files` commits only at the top level of the root's own repository; `backup_git.h` lists these and the other differences.
  `tests/backup_git_cases.inc` holds the Python's results of the comparison's 257 steps.
  Its tests work only on scratch roots under the temp directory.
  The program is `backup_tool --root DIR [--time "YYYY-mm-dd HH:MM:SS"] original|snapshot|list|restore|isrepo|status|diff|log|groups|commit|rebuild ...`.
  `backup_git_rebuild_pc_port_lines` runs the same rebuild and hands each line of cmake's output to a callback while it runs (the move editor's Rebuild EXE puts them in its Output pane);
  `backup_git_rebuild_pc_port_hooked` adds a phase callback (before `cmake --build` and before `cmake --install`) and a stop question asked while `cmake --build` runs, which ends its process tree (`ProcOptions.should_stop` of `lib/proc.c`) and gives `*cancelled`; the install is never stopped.
