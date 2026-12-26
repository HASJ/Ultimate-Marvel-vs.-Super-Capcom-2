# test_probe

Paths in this page are relative to `tools/c`.

- `test_probe`: `mvc2_test probe`, one game run to find something out, in a run folder ([game_run](game_run.md)).
- It depends on the installed build byte for byte (the program, its DLLs, its patch, `disc`, the folders that `game_data.txt` names, [game_data](game_data.md)), the job file's content, the arguments and the settings.
  When all of that is the same, the last answer is shown and nothing runs, unless `--again "<reason>"` asks for it or `--trace` asks for a trace that is gone.
  The tree does not count: a probe asks the build that is installed, also when a source was edited since.
- Its record is `probe/game/<key>/` of the store ([test_store](test_store.md)); `files/` has the log, the rows (`out.txt`) and the trace (`trace.txt`).
- The teams are always set and shown.
  The standard ones are those of the game's measuring run: player 2 has `00,05,27`, and player 1's partners are `00,27`, for character `00` `05,27` and for `27` `00,06`.
  A job file with characters whose standard partners differ needs `--teams`.
- With arguments in place of a job file, the run also gets `MVC2_HEADLESS=1`, so it has no window, no sound device and does not register the program's link.
  A path in the arguments is relative to the run folder, and what the game writes there is kept.
- The limit is 25 s of **processor time**, not of the clock: on a loaded PC the same probe takes several times as long by the clock, and would then be stopped for the load.
  A run that uses no processor time for 60 s is stopped as hung, and 15 minutes by the clock (4 hours with `--long`) end what neither of these sees.
- `--long "<reason>"` takes the limit away and goes through the PC's queue (`test_run_queued`): the command of the line `queue = ...` in the store's `settings.txt`.
  Without that line, or inside a slot of the queue (`HEAVY_SLOT` is set), it runs at once.
- `--again` and `--long` each leave a line in the store's log, and so does a stopped probe.
- No answer, and nothing recorded (exit code 4):
  - a stopped run;
  - fewer or more rows than jobs, a fighter that could not be brought into the match, or a measuring run that ends with another code than 0;
  - with arguments, an exit code other than 0 and 1;
  - an installed program that is not the one of `build_inputs.txt`, or an installed file that changed while the game ran.
- A build without `build_inputs.txt` can be probed (`--build DIR`); nothing of it is kept, its log and trace included.
- `probe limit ms = N` in `settings.txt` lowers the limit; it is there for the test, and cannot raise it.
