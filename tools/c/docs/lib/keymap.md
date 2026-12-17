# keymap

Paths in this page are relative to `tools/c`.

- `keymap`: `tools/move_editor/keymap.py`, the move editor's keyboard shortcuts as one table, with no Tk:
  the keys with their Tk sequences, menu text, scope and the widget classes that keep a key (`keymap_applies`), a sequence as a person writes it (`keymap_seq_text`), a key's sequence for a keysym (`keymap_seq_for`), the clashes between sequences and the groups of the F1 sheet.
  `keymap_clashes` and `keymap_sheet` take the table as an argument, a clash is one line (`scope seq: id id`, in the order the sequences first appear), a sheet row points to its key in that table, and a NULL id or keysym stands for the Python's `None`.
  The suite `keymap` holds the cases of `test_keyboard2.py` that need no window (`seq_text`, the clashes, the sheet's groups); the cases on handlers, bindings and menus drive the editor's window and come with it.
