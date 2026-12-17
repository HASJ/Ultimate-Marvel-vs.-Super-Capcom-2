# The jobs

Paths in this page are relative to `tools/c`.

- The jobs (`editor/app_jobs.c`): Measure & Update Movelist, Rebuild EXE and Test in Game's temporary build each run on a worker thread of their own, one at a time, with the progress bar in the status bar and a Cancel button beside it while one runs.
  Push Edits to Game's job runs on such a thread too, with the bar and no Cancel.
  Cancel stops the job: a build's `cmake --build` process tree is ended through `backup_git_rebuild_pc_port_hooked`'s stop question (a stopped ninja build is safe to run again), and the button is disabled while `cmake --install` runs;
  a measurement gets a fresh cancel file under the system's temp folder, which Cancel creates and `measure_movelists --cancel-file` watches (it stops its game and writes nothing), a Cancel during the `gen_movelists --changed` step before it skips the measurement,
  and the button is disabled once the tool prints its `measured ` line.
  A cancelled job ends like a finished one for the guards (the mutation is released, the buttons come back), with a status and an Output line and no message box: "Rebuild cancelled." (the rebuild-needed marker stays set; only a finished build clears it), "pl00 movelist NOT updated:
  cancelled" (no page copied), "Test build cancelled; restored original files.".
- What Measure measures (`editor/app_jobs.c`, with `lib/editor_data_run.c`):
  Measure & Update Movelist (the Movelist workspace's first button, the Build menu, Ctrl+M) measures the selected move with `measure_movelists --moves XX:id[,XX:id...]` (`editor_data_measure_and_sync` takes the move ids; NULL measures the whole character with `--chars XX`):
  the Movelist workspace's selected row when that workspace is on show, else the Move workspace's move with all its versions (the editor moves of its catalog move and category).
  The ids are those of the selection's `JOB` lines in `tools/movelist_measure_jobs/char_XX.txt`.
  A selection with none (nothing selected, an animation no catalog move plays, an assist entry) asks one yes/no question that says why and ends "Measure the whole character instead?"; nothing runs without a yes.
  Measure Whole Character (the Whole Character button, the Build menu, Ctrl+Shift+M) and "Update movelist (.ml) on Save" measure the whole character.
  The result line, the status and the box name what was measured: the move's name (the catalog move's when several versions were measured) or "whole character".
  Before it starts, a measurement with anything unsaved asks a yes/no/cancel box that lists the unsaved kinds in the status bar's words (`app_unsaved_areas`) and says the installed game has none of them (and that source edits also need Rebuild EXE):
  Yes runs Save, Rebuild & Measure, No measures the installed game as it is, Cancel does nothing; with nothing unsaved but the EXE needing a rebuild, a yes/no box offers Save, Rebuild & Measure or nothing.
- Save, Rebuild & Measure (`app_save_rebuild_measure` in `editor/app_jobs.c`: the Build menu and a button beside Measure in the Movelist workspace) runs Save when anything is unsaved (with whatever Save asks before it writes; a Save that fails or is refused ends the chain),
  Rebuild EXE when `app_rebuild_needed` says so after the Save, then the measurement of the selection, whose question is asked before the Save.
  No box opens between the steps (Save's "C Code Edited" question and its measurement on Save are skipped while the chain runs, the rebuild's and the measurement's result boxes too).
  It ends with one status line, which the Output pane logs, such as `Save, Rebuild & Measure pl00 Hadouken: saved, rebuilt in 1:12, measured in 0:06: ok.` (a step that did not run is left out);
  a failed step ends it with one `app_report_error` that names the step and why (`...: saved; rebuild failed: cmake --build failed.`), and the later steps do not run; Cancel cancels the running step and the rest (`...: saved; rebuild cancelled.`).
  A second chain is refused while one runs.
  When "Update movelist (.ml) on Save" skips its measurement because the EXE needs a rebuild, the status names Save, Rebuild & Measure as the way.
