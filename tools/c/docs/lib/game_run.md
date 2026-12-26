# game_run

Paths in this page are relative to `tools/c`.

- `game_run`: one hidden run of the game in a folder of its own, with the standard settings of every game run.
- `game_folder_make` prepares the folder; `game_run` does it itself, starts the game, reads its log, and leaves only what the game wrote.

| In the run folder | How |
|---|---|
| `mvc2dc.exe`, every DLL beside it, `patches/<id>/` of the build | copied; the program and the patch's DLL must have the hashes that `build_inputs.txt` lists |
| `disc`, `sections`, `paintings`, `movelists`, `selects` | junctions to the build's folders |
| `mvc2.cfg` | `mode = dc` and `log = on`, all else at the game's defaults; never the player's |

- There is no memory card file.
- A build without `build_inputs.txt` does not say which patch is its own, so all its patches are junctions and nothing is compared.
- `patches` itself is the run's own folder, because the game's `--patch-check` makes `patches/_tmp_tamper_test` in it.
  `disc`, `sections`, `paintings`, `movelists` and `selects` are only read by the game.
- **Removing a run folder removes the junctions, never what they lead to.**
  `game_folder_strip` takes the junctions out first and deletes copies only when no junction is left; `np_rmtree`, which clears the folder of a killed run, stops at junctions.
  Use nothing else on such a folder.
- The registered tests that use `{dist}` get their folder from `game_folder_make` too ([test_run](test_run.md)).
- The game gets the caller's environment without its `MVC2_*` variables, and with `MVC2_TEST_RUN=1`, `MVC2_ARMFAST=1`, `MVC2_DEV_PATCHES=1`, `SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0` and `MVC2_SOUND=0` (`1` when sound is asked for).
- It starts minimized without focus, at Below Normal, in a job that ends with the caller.
- A run is stopped by the processor time it used (`cpu_limit_ms`), after 60 s without any, or by the clock (`wall_limit_ms`), which is only the last safety net ([proc](proc.md)).
- The patch that `mvc2.log` names must be the one in `build_inputs.txt`; else the run counts as not run.
- The log of a build before the end of 2026-12-25 now and then begins with a gap of NULs and lacks its first lines: a thread logged while the game's restart had cleared the log's handle, and that opened the file again.
  The handle now outlives a restart (`ports/port/sys/restart.c`).
  A gap is still left out.
