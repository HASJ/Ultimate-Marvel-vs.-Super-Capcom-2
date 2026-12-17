# Commands, undo names and finding a character

Paths in this page are relative to `tools/c`.

- A command that cannot act says why and offers the way (`editor/app_cannot.c`): it is not disabled and does not stay silent.
  `app_cannot(app, why, way_label, way, then)` shows the reason as the status line (a status line of the Output pane, not an error) and, when the editor can take a way for the modder, a button at the status bar's right end labelled with it;
  pressing it, or Enter while it has the focus (no global key), takes the way and then runs `then` (the command again, or nothing).
  The button goes at the next status text, the next command of a key or a menu entry, or a workspace switch; a reason with no way has no button.
  The keys and the menu entries run the `app_cmd_*` commands of that file, which check what the section's function needs:
  a command of the Move workspace run from another workspace (Duplicate Frame, Delete Frame, Discard Action, Add Box, Remove Box, Move Box, Resize Box, Toggle Layer, the playback steps, Previous / Next state, the move tree's Select Move, Fold Row and Unfold Row, Zoom In, Zoom Out, Center View,
  Next / Previous Box) changes nothing and says "Duplicate Frame works on a frame of the Move workspace." with "Go to the Move workspace";
  the press goes there and runs the command again unless it edits data (an edit waits, so the modder sees what it would change).
  With no move on show they say "... needs a move on show: pick one in the move tree." with "Find a move"; Remove Box and Move / Resize Box on a slot with no box keep their words and offer "Select <the frame's first box>" or "Add <slot>";
  Go to Move of Attack Row offers "Go to the Tables workspace" and "Select the first row" and does not jump until it is run again.
  Pause stops playback from any workspace.
  Find Move, Go to, the inspector tab keys and the pane keys switch to the Move workspace themselves; Undo and Redo, Measure and Rebuild stay disabled while they cannot run.
  A later command follows the same rule through `app_cannot`.
  The suite `app_cannot` covers it.
- Undo steps are named after what the user did (`app_push_undo(app, "move atk box")`; `app_undo_box_name`, `app_undo_frame_name`, `app_undo_hit_data_name` and `app_undo_op_name` build the names from the box slot, the changed frame or hit row field, or the staged source op): the Edit menu reads "Undo:
  move atk box" and "Redo: hit row damage" (plain "Undo" / "Redo" when there is nothing to take), the toolbar buttons' tooltips name the step first, and the status after an undo or a redo reads "Undid: move atk box" or "Redid: move atk box".
  With no step to take, Ctrl+Z, Ctrl+Y, Ctrl+Shift+Z and the "Redo (second key)" entry say "Nothing to undo." or "Nothing to redo." in the status line (the Undo and Redo entries and buttons are disabled then).
  The suite `app_undo` covers them.
- Finding a character (`editor/key_actions.c`, `editor/app_shell.c`): Go to (Ctrl+P) lists, after the loaded character's moves, groups, animations and hit rows, every character of the character box whose text ("0A: Rogue") holds the query, ASCII case ignored, as "character: 0A: Rogue";
  a blank query lists none.
  The loaded character's rows keep their limit of 200 and the character rows come after them.
  Choosing a character row picks it as the character box does (`app_on_char_selected`): the same "Unsaved Changes" question and the same refusal while a repository operation runs.
  The character box takes typing: letters typed less than a second apart make a prefix, and the box shows the first character in its order whose name starts with it (case ignored; a prefix no name starts with starts again from the last letter).
  Typing loads nothing: Enter picks the shown character as a pick from the list does (`<<ComboboxSelected>>`), and Escape or the box losing the focus puts the loaded character back.
