# The Output pane

Paths in this page are relative to `tools/c`.

- The Output pane (`editor/app_output.c`) sits between the workspaces and the status bar, folded at start; its heading opens and folds it, and whether it is open is remembered with the folded groups (the name `Output pane open`, so an older state file leaves it folded).
  Its notebook has two tabs, Output and Changes (next bullet).
  Output is a read-only text of lines `HH:MM:SS  text` in local time, at most 3000 (the oldest go first).
  It holds every status line (`app_set_status`; the running clocks of Rebuild EXE, Measure & Update Movelist and Test in Game's temporary build go through `app_set_status_quiet` and stay out),
  every line of those jobs as it comes (the rebuild streams cmake's output through `backup_git_rebuild_pc_port_lines`), one result line per finished job, and the errors.
  An error (`app_report_error`, `app_report_error_tk` for a helper that has only the Tkc) is marked in the theme's warning colour, becomes the status line, opens the pane and still goes to stderr; an edit, redraw or readout that cannot run reports so instead of only printing to stderr.
  A failed build's message box shows the first line and the last 15 lines of cmake's output and points to the pane.
  Every line also goes to `backups/move_editor/logs/YYYY-MM-DD.log` under the repository (git-ignored), flushed per line, once the start-up names that folder (`app_output_set_log_dir`), which it does only when it remembers state: a hidden start and the tests write no file.
  A failed write is reported once in the pane and ends the logging.
  The suite `app_output` covers the pane and the file.
