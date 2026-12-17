# The shell

Paths in this page are relative to `tools/c`.

- The shell (`editor/app_shell.c`) is the window: the menus, toolbar, status bar, the Output pane and the six workspaces (Move, Character, Assists & Timers, Movelist, Tables, Sprites; Ctrl+1 to Ctrl+6 and View > Workspace select them).
  Every other section of `app.py` is one `editor/app_<section>.c` (`char_panel.c` for the Character workspace) with its prototypes in `app_<section>.h` (`char_panel.h`), which `editor/app.h` includes after `struct App`, and its fields in `app_<section>_fields.inc` (`char_panel_fields.inc`),
  included inside `struct App`;
  each file's head comment says where it differs from the Python.
  Every `app_<name>.c` has an `app_<name>.h` of its prototypes and a fields file exists only where the section keeps state in `struct App`;
  the exceptions are `app_shell`, `app_baseline`, `app_move_preview` and `app_mutation` (no fields file), `app_pds` (its fields file `app_pds_fields.inc` comes through `app_vars_fields.inc`) and `char_panel` (no `app_` prefix);
  the dock is four files, `app_dock.c`, `app_dock_strip.c`, `app_dock_frame.c` and `app_dock_play.c`, which share `app_dock.h` and the private `app_dock_priv.h`; `app_areas.h`, `app_fields.h` and `app_test_journal.h` are stand-alone headers outside that umbrella.
  The section headers are not stand-alone (they need `App` and the types above it): they are included by `app.h` only, and say so with an `#error`.
  Save is `app_save.c`, Measure & Update Movelist and Rebuild EXE are `app_jobs.c`, Test in Game is `app_test_game.c`, Backups / Restore and Git Commit are `app_dialogs.c`, the Output pane is `app_output.c`.
  No command answers "Not built yet".
