# The Tables workspace

Paths in this page are relative to `tools/c`.

- The Tables workspace (`editor/app_gauge.c`, its page `ws_gauge`; `editor_state.json` stores it as "Gauge tables", its old title, so an older state file still opens on it) holds the on-whiff meter of the normals and, under it, the attack rows table:
  one row per attack row (hit data) of the loaded character, with its number, the name the Attack choice shows, the hit form's fields in the form's order and labels, and "Used by", the row's first user with "(+N)" when there are more.
  The choices (Guard, Strength, Element, Reaction Type, Bounce Property) are shown as the form shows them and are read-only there.
  A click on a heading sorts the rows by that column (numbers as numbers), a second click reverses.
  Double-click, Enter or F2 edits a number in its cell: the edit goes through the hit form's field (its range check and refusal text, then `app_on_hit_data_changed`: the undo step and the dirty state), and the form then shows the row it showed before.
  A row that differs from the saved file (`app_saved_hit_data`,
  the undo section's baseline) has the tag `changed` (the theme's info colour) and each changed cell starts with a bullet. "Go to Move" and Ctrl+Enter (Edit > Go to Move of Attack Row) show the selected row's first user in the Move workspace with its hit row selected in the tree.
  The users of a row come from one function, `app_attack_row_users`:
  every entry of the move tree with a hit row of it, in tree order (an entry that is a catalog move once per version with a hit of the row, "Hadouken (LP)", each going to the same tree row), then the catalog moves and versions with a hit of it that the tree does not list (", not in the move tree");
  the Used by column, Go to Move and the jump of the hit form's Attack choice with Sync on (`app_select_atck_no`, `app_nav.c`) take its first element.
  Beside Go to Move, a "Used by (N)" menu button lists every user of the selected row; choosing one shows it as Go to Move does, a user the tree does not list is greyed, and a row no move uses reads "Used by (0)" with the one greyed entry "no catalog match".
  The hit form of the Move workspace has the same button for the row it shows, at the end of its Attack Identity row (after Name / Note; `app_inspector.c`).
  Each menu is filled when it is posted.
  The table is filled again after a load, a reload, a Save, an undo or redo, Discard Action, a hit form edit and a new attack row, never while a cell is being edited.
  The table is `editor/movelist_table.c`, the movelist's widget, whose columns are a parameter (`MlOptions`: the columns, the tree column, sorting, a horizontal scrollbar, several selected rows).
- The attack rows table takes several selected rows (`MlOptions.multiselect`: Ctrl+click adds or takes away a row, Shift+click a run of rows, Ctrl+A or Edit > Select All Attack Rows every row);
  the row clicked last is the selected row that Go to Move, Used by and the cell editor use, and a cell edit or a refresh keeps the selection.
  Three commands act on the selected rows (`editor/app_tables_batch.c`), each a button of the workspace's bar, an entry of the table's right-click menu and of the Edit menu:
  Scale Column... opens a window with the column (the number columns; the column of the cell last clicked is preselected, and the window says so when that column has no numbers),
  "Scale by" a percent (-100 to +1000, an optional sign and decimals; rounded to the nearest whole number, halves away from zero; a row at 0 stays 0 and the window counts those) or "Set to" a whole number, and a preview of every selected row's old and new value:
  a row that would not change is greyed, one that would leave the hit form's range is in the error colour, and Apply is disabled while the input is not a number, nothing would change or any row is out of range (the window names those rows and the range).
  Copy Row Values (Ctrl+C in the table) remembers one row's numbers, choices and bounce rule, never its name or note, with the character it came from;
  Paste Row Values... (Ctrl+V) opens the same kind of window with a check box per field (the numbers ticked, the choices Guard, Strength, Element, Reaction Type and Bounce Property not; Bounce Property pastes the whole bounce rule) and lists per row what would change;
  after a character switch it is refused with the reason.
  Apply writes through `app_attack_rows_write` (`app_gauge.c`):
  every value is checked against the form's range first and one out of range refuses the whole batch, the rest is one undo step named for it ("scale Damage on Hit by -10% on 12 rows", "set Hitstop to 12 on 3 rows", "paste row 0x12 onto 3 rows"), and the rows then carry the changed tag,
  the Changes list has one line per changed field as after a cell edit, and the status line says what was done.
  From another workspace, with no row selected, with several rows for Copy, or with nothing copied, the commands say why and offer the way (`app_cmd_attack_*`, `app_cannot.c`).
  The table's keys are a scope of their own (`KEYMAP_TABLE`), shown in the F1 sheet.
  The suite `app_tables_batch` covers it.
