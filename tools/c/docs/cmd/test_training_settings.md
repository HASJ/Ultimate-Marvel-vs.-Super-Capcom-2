# test_training_settings

Paths in this page are relative to `tools/c`.

- `test_training_settings [--game DIR] [--report FILE] [--baseline REPORT] [--char XX] [--patch ID]` is the check of the training settings that `mvc2.cfg` keeps (`ports/port/training/training_persist.c`), the registered test `training-settings` ([TESTING](../../../../docs/TESTING.md); it starts the game, so it is not part of `tools_c_tests`).
  For each state of `training_limitless_ctags` it writes a scratch config folder whose `mvc2.cfg` holds every keyed setting at its highest value (`tr_stance=3`, `tr_dummy_guard=2`, `tr_air_recover=1`, `tr_dummy_change=1`, `tr_damage_disp=1`, `tr_renda_level=7`, `tr_damage_level=3`, `tr_game_speed=2`,
  `tr_delay_hyper_free=1`, `training_gauge=infinite`),
  starts `mvc2dc.exe --training-char=XX` (default `00`) as a test run (hidden, minimized without focus; `MVC2_FRAMES`, `MVC2_CLOCK`, `MVC2_RENDERER=soft`, `MVC2_TRAINING_PERSIST=1`, `MVC2_PRESS=1:minimize` so that the frames after the first are not drawn,
  its own `MVC2_CONFIG`) and reads the `training_persist: settings blob N bytes, fnv1a H, tail ...` line the host logs once at the first live fight.
  It checks the 11 tail bytes against the values it wrote and, with `--baseline REPORT` (the report of an earlier build), the blob's length and FNV-1a hash against that report's: the blob of a canonical boot must stay byte for byte what it was across a refactor of the settings code.
  It ends by writing a report in two sections, Results (each case's length, hash, tail and checks, PASS or FAIL, the same on every run) and Run metadata (times, patch id, scratch folder),
  to `FILE` or `report.txt` in its scratch folder (the last line printed says where; `TRAINSET_KEEP` keeps the folders, `TRAINSET_FRAMES` sets `MVC2_FRAMES`, default 60: the line stands at the first tick of the fight).
  `--patch ID` starts the game on another patch of `ports/build-dist/patches`: an older one has no settings table (ABI 14), so the host's own numbers stand in for it and the tail must still be the same; its blob hash is not the default patch's, so give no `--baseline`.
  `--game DIR` takes the game from a run folder that `mvc2_test` prepared and not from `ports/build-dist`.
  It exits 1 when a check failed, and with `--game` 2 when the game could not be started or did not end in time, which is no verdict.
  A case takes about 2 s.
