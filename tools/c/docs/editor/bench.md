# The load bench

Paths in this page are relative to `tools/c`.

- `move_editor_bench.exe` (`editor/bench_main.c`, a console program built like `move_editor_tests`: 32-bit, no large-address flag) is the speed work's bench:
  `move_editor_bench [--repo DIR] ID [ID ...]` opens the editor withdrawn through `app_new` (which loads character 00 first), calls `app_load_char(app, ID, false)` for each hex ID in order, closes it and exits 0 (1 when a load fails).
  `move_editor_bench [--repo DIR] --startup ID` runs the editor's own start-up path (`app_run_gui_startup`: Tk, the state file read, the character chosen, then the repository lock and recovery and that character's load in `app_new_impl`) with the window forced hidden and ends at the first idle,
  so `editor.start` is the start-up path's time without the sweep of old mirrors (only `editor/main.c` starts that background thread; in the real editor it runs during the first load and shares the disk with it, which the bench does not measure).
  With `MVC2_TIMING` set the spans above land in that file; every load's wall time goes to stdout and the process's peak memory (`PeakPagefileUsage`, `PeakWorkingSetSize`, MB) to stderr.
  The bench, the editor started hidden, and tests that use the withdrawn bridge suppress Tk window activation and focus.
  `tkc_new(true, ...)` creates a withdrawn root, and Tk makes the first wrapper window it creates the thread's active window and gives it the focus even then (and `wm deiconify` ends in `SetForegroundWindow`), which Windows turns into the foreground window whenever the process may take it.
  A CBT hook that refuses the activation is too late (Windows has already deactivated the user's window and leaves no foreground window), so `tkc_new` patches the import table of `tk86.dll` once per process:
  `SetActiveWindow`, `SetFocus` and `SetForegroundWindow` do nothing, `ShowWindow` and `SetWindowPos` get their non-activating forms, for a thread that holds a withdrawn Tkc (`quiet_install` in `editor/tkc.c`; a warning on stderr when the table is not as expected).
  The real editor (`tkc_new(false, ...)`) calls the real functions as before.
  The suite `tkc` checks, for a withdrawn root and for one shown with `wm deiconify` (1x1, off screen), that the Tk thread has no active window and no focus window.
  Native dialogs can still activate without a dialog hook.
