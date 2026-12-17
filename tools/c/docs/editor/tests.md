# The editor's tests

Paths in this page are relative to `tools/c`.

- The suite `shell` (`editor/tests/test_shell.c`) builds the shell on withdrawn roots, with no main loop and a fake Windows theme reader, and checks the window, the menus, the toolbar, the status bar, the theme and the remembered state.
  `move_editor_tests shell` runs it alone.
- A suite that needs the whole window opens it once: `app_test_shared_get(char_id)` at the start of a test and `app_test_shared_end()` at its end (`editor/tests/app_test.h`, "one editor per suite"), `app_test_shared_close()` at the end of the suite.
  The end of a test restores an edited character from its saved state; a test that changes a ui variable puts it back.
  A test about opening, closing, the remembered state, the theme at start or a failed load opens its own editor with `app_test_open`.
  Opening the window costs seconds (every ttk widget is a real window), so a new test should not open one of its own without such a reason.
- A suite that works on a scratch game root under `test_tmp()` takes its helpers from the scratch fixture (`editor/tests/scratch_fixture.h`) and keeps only what is its own (its root, its clock state and the files it adds to the root): `fx_fmt`, `fx_read_all`, `fx_mkparent`, `fx_put_file` (and `fx_put_file_attrs`, which first clears the name's attributes), `fx_remove_tree`, `fx_copy_tree`, `fx_copy_in`, `fx_spin_until`, `fx_clock` (the backup manager's clock, 12:00:00 and one second a call, counting in an `FxClock` the suite owns) and `fx_fresh_root` (a root of an `FxRootSpec`: the data and stage files of the listed characters, the game source files of the rule tables, the listed files and the include tree).
  `APP_TEST_REQUIRE(cond)` in `editor/tests/app_test.h` is the check that ends a test with `app_test_shared_end()` and returns when it fails; a suite that ends its tests another way (`balance_doc`, `nav`) keeps its own `REQUIRE`.
  `scratch_fixture.c` is not a suite (it is not named `test_*.c`) and is listed by hand in `CMakeLists.txt` beside `key_event_fixture.c`.
- `move_editor_tests` is a 32-bit program without the large-address flag, on purpose: memory that a character load does not give back shows up as an out-of-memory stop when every suite runs in one process; only `--jobs 1` makes that check, a parallel run gives each child a share of the suites.
  `src_stage_close` drops the cached text of its mirror's files (`char_props_forget_root`), and `frame_data_clear_source_caches` drops the per-root name maps.
- Tests that need a real window show it for their own duration.
  The keyboard cases in `fold_group`, `key_actions`, `move_tree_view` and `movelist_table` acquire Tk focus on a separate Windows desktop and send the keys through Tk's event bindings.
  The keypad Enter binding is checked directly because Windows Tk reports the physical keypad key as Return.
  The other suites use the withdrawn Tk bridge.
  No test runs a main loop or opens a message box.
