# Test in Game and Push Edits to Game

Paths in this page are relative to `tools/c`.

- Test in Game (the Build menu, the toolbar button, Ctrl+T, and F5 as its second key, which has its own menu entry as Redo's second key has; Tk's own Ctrl+T on a text or number field, which swaps two characters, is replaced;
  `editor/app_test_game.c`) starts `mvc2dc.exe --training-char=XX` with the loaded character's id,
  so the game boots into training with that character as player 1's point (one not on the select grid stays at training's character select).
  The data edits are patched on the Tk thread; with unsaved source, table or assist edits, or a rebuild due, the edited sources are staged into the live tree through the recovery journal and the temporary build runs as a job (`app_start_test_build`, into the journal's private prefix):
  the button and the menu entry read "Preparing Test..." and are disabled, the status shows "Building temporary test mvc2dc.exe (m:ss)...", and Save, Measure, Rebuild, a character switch, a second Test and Close are refused until it ends.
  Edits made meanwhile do not go into that test.
  The poll that takes the result (`app_test_build_done`) publishes the runtime files, puts the live sources back and starts the game; a failed build restores every file and shows a short box (its first line and the last 15 lines of cmake's output) and the Output pane;
  a cancelled one restores them with a status line only.
  An editor torn down during the build abandons the job and leaves the journal on disk, which the next start recovers.
  A test with data edits only has no build and starts at once.
  `app_prepare_temp_test_patch` keeps the whole preparation, the build included, on the calling thread for the tests.
- Push Edits to Game (the Build menu, Shift+F5 and the toolbar button; `app_push_edits` in `editor/app_test_game.c`) sends the unsaved data edits to the game Test in Game started, which reads the character again inside the fight (the `RELOAD XX` message, `ports/README.md`).
  It composes `PLXX_DAT.BIN` (from the journal's original) and the movelist page as Test in Game does;
  a job of `app_jobs.c` replaces the two published files through the test journal (the original goes back over a file first, then the new one, so the journal's manifest permits what is there at every step and a restore still gives the first original), tries again for two seconds while Windows refuses,
  sends the message to the port in the game's `mvc2_ipc.port` (`lib/game_reload.c`) and waits five seconds for the answer.
  The status reads "Pushed to the running game." (the game's line goes to the Output pane) or why it failed.
  A push writes no source file, so it does not check the saved baseline.
  Restoring the test (the game closed, Stop Test & Restore, the editor closed) ends a running push first.
  It says why and offers the way through `app_cannot`: no game from Test in Game is running (Test in Game);
  edits that need a compile (character properties, shots, assists, the rule and gauge tables) which the running game was not built with, named, also when one it was built with has been undone (Restart Test in Game); Test in Game still preparing, Measure, Rebuild or another push running (no way).
