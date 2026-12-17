# Differences from the Python editor

Paths in this page are relative to `tools/c`.

- Three things differ from the Python editor on purpose (the user's rulings of 2026-11-28): the sprite is shown in the middle of the drawing area at the start, on a character load and on Center View, and stays there through a resize or a zoom change until a pan by hand (`app_canvas.c`);
  the frame strip is drawn again when it gets its width (`app_dock_strip.c`); a Test in Game press after the game has ended ends that test, restore included, before it starts the next one (`app_test_game.c`).
  Beyond Python,
  the frame strip gives each step block at least 14 px and scrolls sideways when a move is longer than the canvas (scrollbar, wheel, Shift+wheel; Left / Right step a block and Ctrl+Left / Ctrl+Right a state while the strip has the focus; the range of blocks, the band and the strip's menu are below),
  and the Move Timeline & Chained States panel is the second tab of the Move Property Summary box instead of a box beside the player (`app_dock.c`, `app_inspector.c`).
  The inspector has a fourth tab, "Projectiles", only while the selected move spawns at least one shot (a work set through an `shlXX_YY_set` or `plsXX_YY_set` routine):
  one read-only block per shot with its set routine and file, its spawn frames, the code that sets it and its spawn ticks, its states with their steps, the attack boxes per step, its attack row and the fields its code writes on the fighter,
  and the buttons Go to shot and Show with the move (Preview whole move) (`app_projectiles.c`).
  The spawn ticks come from the move's preview, one cache for the tab and the canvas (`app_shots.c`):
  it is built once (`move_preview_build_editor_status`) for a move that spawns a shot, when the tab is shown or the canvas draws the move with its Shots switch on, and kept until the move, the character, the loaded data or the staged source changes;
  none is built while another inspector tab is selected and the switch is off, and the open Preview whole move window's preview of the move is read instead when there is one.
  A shot's states are its fx rows in the move's tree entry, plus the states the preview's works of its file showed (each row of its tracks mapped to a state and step through the flat row table and checked against the editor's frame; a work's leading row copied from the fighter is not counted),
  marked "seen in the preview" when the shot has fx rows too;
  without a preview of its works, the states its file sets with `pl_char_set( ew, G, A )` and two number literals (a computed A is named with its line, without frames).
  The attack row adds the `ew->atck_no = X ;` lines of the shot's file (a number or a row name, else "computed" with the line).
  A Speed line gives the shot's movement per tick from the preview's track of its first work of the file:
  in dots as the canvas places it (x + toward the fighter's facing on the shot's first tick, y + down), the game's units in brackets, one value when it never changes, else each value with its ticks (1 = the shot's first tick; four runs, then "...");
  then the lines of the shot's file that write `ew->spd.x` and `ew->spd.y`, each "a number", "a table" (a value read through a const pointer or from a table of the file, a local name followed to its assignments) or "computed", with its line;
  without a track of the file it says why, as the spawn tick does.
  A line that sets the speed to one plain number (`ew->spd.x = -5.0f ;`, `= -DOT_X( 5.0f ) ;`: a decimal or hex literal with an optional sign, inside `DOT_X` / `DOT_Y` or not) gets a field under the Speed line when the file is one of the character's own shot files:
  its place (`speed x, shl02_00.c:63 (shl02_00_init):`), a spinbox with the number in the line's own unit (dots inside `DOT_X` / `DOT_Y`, else game units) and the same speed in dots and game units a tick;
  once under the fields, the other moves of the tree that spawn the file ("also sets Sonic Boom (H) ..."), since the line is one number for all of them.
  Enter or leaving the field stages a "shot" source operation (`lib/shot_props.c` finds and patches the literal, named by its function and its place among that function's assignments of the axis, and refuses a literal whose value changed since it was read):
  one undo step ("set Sonic Boom (LP) speed x to -7"), a Changes line with the file's value and the last staged one ("Sonic Boom (LP) speed x (src/shl02_00.c, shl02_00_init): speed -5 to -7"),
  written by Save through the stage (the file is among `app_save_targets`, the rebuild is marked as needed, and the "C Code Edited" question names the file), and built by Test in Game.
  A value a float cannot hold, or a text that is no number, is refused on the status line and the field shows the number again.
  The preview runs on the staged mirror, shot files included (`routine_run_run` reads a shot file from the preview's staged source root while it runs), so the measured speed and the shots on the canvas follow the staged number at once.
  A table or computed line, or a number written as an expression or through a local name, keeps no field and the block says why in one sentence; a file with no such literal says "No speed field: ..." with the reason.
  Go to shot selects the shot's fx row, else (no fx row under the move) a tree row anywhere that plays one of those states, else it is off and its tooltip says why.
  The canvas draws a move's shots with its frames while the "Shots" switch beside the layer switches is on (the default; `app_shots.c`):
  on the tick of the selected strip frame (the first tick of the preview span that shows that state and step, the n-th time the strip plays the state taking the n-th span, plus the ticks the player has stepped into the frame, kept inside the span),
  every shot work alive on that tick is drawn with its sprite and its attack boxes (the atk and atk2 layer switches apply), at its position minus the fighter's on that tick, converted to dots with `DOT_X` / `DOT_Y` of `include/player.h`, and mirrored by the work's facing against the fighter's.
  The tracks hold the fighter's `disp_dir` per tick (the preview starts him at 1; a move can turn him):
  the "Face Right (P1)" switch is his facing, so the picture is the run's when the switch agrees with his `disp_dir` on the tick (on for 1) and mirrored when it does not, and a work facing as he does is drawn as he is; a facing the track does not hold is taken as 1 and a note says so.
  Each part is drawn as the game draws it on that tick (`src/disp.c:540-562`, `src/sprite.c:590-678`):
  its sprite sized by the work's `scale.x` and `scale.y` and turned by `rot[2]` (65536 to a circle) about `rot_ofs_x`, `rot_ofs_y` dots from its position, or with the frame's `SPR_PRM` record when it has one (its size multiplies, its angle adds, its centre replaces `rot_ofs`, its flip mirrors),
  resampled nearest-neighbour into a cached image (`app_canvas_sprite_xform_at` in `app_canvas.c`);
  its attack boxes sized by the scale (x and w by `scale.x`, y and h by `scale.y`) and never turned (`src/hit.c:236-258`).
  A part at scale 0 on the tick is not drawn ("N shot parts at scale 0, not drawn"); a part whose scale, turn or (for a turn) centre the track does not hold is drawn at scale 1, unturned, and counted in "N shot parts drawn at scale 1, unturned".
  These items are tagged `shot` (`shot_sprite`, `shot_box`, `shot_note`), have no handles, are not in `box_screen_rects` and are never dragged; a click on one (off the fighter's boxes) selects the tree row of the state it shows.
  What the preview does not know is said on the canvas, never drawn at a guessed place: a work whose position or facing is not known on the tick, or a tick without the fighter's position, is counted in "N shot parts alive, position not known";
  a frame the run never shows says "the run does not show this frame"; a move the runner does not model says why.
  A move without a shot builds nothing and draws what it drew before.
  Each shot file a move spawns (those the Projectiles tab lists) also gets one row under the move's tree entry, before its fx rows: "shot  shl00_01", kind `shot`, key the file's stem (`app_tree.c`).
  Selecting it opens the move's strip as a pick of the entry does, then the strip shows the shot's ticks instead,
  one block per preview tick from the first tick of the file's first work to the last tick of its last (the tail after the move included; numbered from 1 as the Projectiles tab counts, red where a work has an attack box, a line where the move ends), and the play, step,
  first / last and seek controls and the strip's keys move on those ticks.
  On each tick the canvas draws every work of that file alive on it, placed as above against the fighter's place and facing on the shot's first tick, and, while the move lasts, the fighter's sprite at his place with the frame the preview shows,
  mirrored against that first tick's picture when he has turned since (tag `shot_fighter`);
  after the move's end the shot plays on alone ("The move ended after tick N").
  Nothing of it is editable; a click on a part selects its state's row, which ends the shot view.
  A work the run loses keeps the row: the canvas says how many ticks the run followed it and the track's reason, and draws what it has up to then; a move the runner does not model, or whose preview made no work of the file, gets the row with a line that says so.
  The shot view lasts while its row is the selected one (`app_dock_strip.c`, `app_shots.c`).
- A fourth, the user's ruling of 2026-12-01: a move is one animation strip.
  A tree entry of kind "move" opens every animation state the character plays for it, in the entry's order, with a line between states, and one such strip per version when the move has versions (`app_rebuild_strip` in `app_dock_strip.c`).
  The tree lists those sequences as child rows of the entry, in the strip's play order (`move_tree_view.c`);
  a pick of a state row opens the entry's strip with the cursor on that state's first frame and keeps that row highlighted, and the strip cursor moving into another state (playback, arrow keys, a click) moves the highlight to that state's row (`app_follow_tree_highlight` in `app_tree.c`).
  Picking the entry, a version or a hit row keeps that row highlighted.
  A projectile or effect keeps its own `fx` row and strip, and the entries that are lists of animations ("Stand and walk", "Hit reactions", "Unlinked") keep one row and one strip per state.
  `state_groups_item_in_strip` is the one test both sides use.
  When a shot of a move picks its state with a number its code computes (Shinkuu Hadouken's beam, `pl_char_set( ew, 25, no )` in `shl00_01.c`), and the group is one no move entry plays as its own state and that has no home folder,
  the move's entry lists every state of that group nothing else lists as an `fx` row, with the note "its shot computes the number", instead of leaving them in Unlinked (`state_groups_builder_shot_groups` in `lib/state_groups_shots.c`).
  Since 2026-12-02 a move whose code plays a ground and an air version in one catalog move (Morrigan's Darkness Illusion and Shadow Blade, Doom's Photon Array) is two branches under its entry, Ground and Air, each a row with a strip of its own states in play order,
  those states being its child rows (`state_groups_split_branches` in `lib/state_groups_branch.c`, `app_open_tree_branch` in `app_nav.c`);
  a state of both versions is in both strips and has a row under each branch, a hit row of one version sits under its branch's row, and a move with one version only, or whose air version is a move of its own (Ken's Shouryuuken in the air), is not split.
  `docs/movelists/ground_air_survey/` lists every split, one file per character.
  The suite `whole_cast` checks every strip, each branch's included, for every character but Abyss and takes about three minutes: `move_editor_tests whole_cast`; `move_branches` checks Morrigan's two moves and Ken.
