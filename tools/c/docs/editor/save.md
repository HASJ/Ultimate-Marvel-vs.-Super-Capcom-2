# Save and outside changes

Paths in this page are relative to `tools/c`.

- Save and outside changes (`editor/app_baseline.c`, with `app_save.c` and `app_undo.c`).
  The saved baseline holds every file the editor read for the character: its four data files and `PLxx_DAT.BIN`, the stage files, the overrides file, and the shared `src/pl_act.c`, `src/pl_bounce.c`, `src/pl_com.c` and `src/pl_pds.c`.
  `app_save_targets` gives the files a Save of the pending edits writes, and Save's list of destinations is that list:
  `PLxx_DAT.BIN` and the four data files (every Save makes them again; the `hit`, `frame_box` and `hit_dt` files keep their own header comment, `CharSourceData.hit_header` and the like, so a character's first Save does not replace the explanation of its columns;
  the data files of the 56 characters outside Abyss were all written in the editor's form once, in one commit, so a first Save changes only the lines that were edited),
  each edited special's whiff file, `src/pl_act.c` with an edit of the normals' on-whiff table, `src/pl_bounce.c` with a bounce rule edit, `src/pl_com.c` with a cancel, reverse beat, chains or From edit, the files the staged source edits change, and the overrides file with an override edit.
  Before writing, Save compares the disk with the baseline (`app_baseline_settle`).
  A changed file the Save does not write is accepted:
  its content becomes the baseline's,
  what the editor shows from it is read again (the bounce rules; the cancel, reverse beat, chains and From rules; the normals' on-whiff table; the chain tables of `src/s_plXX.c`; the overrides; for a stage file,
  the stage made again from the disk with the staged edits replayed and the Character and Assists panels),
  the unsaved edits of other files stay, and the status line and the Output pane say "Accepted outside changes to src/pl_com.c (not touched by your edits).";
  the Save then goes on.
  An undo or redo step whose data of that file were the baseline's takes the new data; a step with its own keeps them.
  A changed file the Save writes is refused and nothing is written: the box "Save refused" names the file and the first six lines of the Changes list that write it, and asks whether to reload the character and lose the unsaved changes it lists (Yes reloads once the Save has ended; No keeps editing).
  An undo or redo that changes the staged sources (the only steps that checked the disk before) compares in the same way: a file that neither the pending edits nor the state the step brings back would write is accepted, any other refuses the step with "Undo refused:
  <file> changed outside the editor, and this step or your unsaved edits write it." ("Redo refused" for a redo).
  A baseline that cannot be compared (another root, a file that cannot be read) still refuses with "Source files changed outside the editor.
  Reload the character before saving.".
  Test in Game keeps its own check.
  The suite `app_baseline` covers it on a scratch game root.
- Historical save parity (2026-11-28): the former scratch-only comparison command produced the same saved files as the Python editor for Ryu, Sakura and Strider, byte for byte.
  That comparison executable has been retired.
- The editor's rule tables and the source files they are saved to are listed once (`app_areas[]` in `editor/app_areas.c`, declared in `editor/app_areas.h`; `src_files[]` in `lib/src_regions.c`), and Save, Test in Game, undo, drafts and the character switch walk those lists.
  A new rule table takes one row of `app_areas[]` (one more row of `src_files[]` for a new source file), its kind in `AppChangeKind`, its field and dirty flag in `App` and its field in `AppTableSet`,
  its diff function in `app_changes.c`, its five functions (parse, copy, free, equal, save) in `c_data.c` and its panel.
