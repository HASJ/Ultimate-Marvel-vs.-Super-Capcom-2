# Drafts

Paths in this page are relative to `tools/c`.

- Drafts (`editor/app_drafts.c`, with `app_save.c`, `app_nav.c` and `app_shell.c`).
  While anything is unsaved, the editor keeps the unsaved state of the shown character in `backups/move_editor/drafts/char_xx/` (git-ignored; only while it remembers state, so a hidden start and the tests write none unless a test names a folder with `app_drafts_set_dir`).
  A draft is what a Save of that state would write, made by Save's own writers on a private mirror (`app_save_generate`; no preflight, backup or journal, and nothing published): `files/` holds every file the Save would change and the four data files (every Save makes them again), never `PLxx_DAT.BIN`;
  `changes.txt` holds the Changes list;
  `draft.json`, the index written last, holds the editor's version (`VERSION`), the time, the edited areas, for each file the hash of the repository's file as the saved baseline has it and of the draft's copy, the edited special whiffs and the staged source operations.
  It is written in `char_xx.tmp` and renamed over `char_xx`, 3 seconds after the last edit (a draft of 0C, the largest character, takes about 125 ms), and always before a character switch, a reload and the close; nothing in the repository is touched.
  When nothing is unsaved (a Save, an undo back to the saved state) the draft is deleted.
  After every load, and at the start, a complete draft of the character comes back by itself as one undo step "restore draft" (Undo gives the saved state back):
  the character is loaded from the repository as usual, so the baseline is the saved files, and the edited areas are read from the draft (the data records the draft changed, the rule and gauge tables, the overrides file, the whiff amounts, the staged operations replayed on a fresh stage).
  The status line and the Output pane say `Restored the draft of 2026-12-11 14:02 (7 unsaved changes). Discard Draft puts the saved files back.`, and the status bar's unsaved text ends `, from a draft of 14:02` until the state is saved or clean.
  An area whose file changed in the repository since the draft was written is not restored: the Output pane names the file and lists the draft's Changes lines of that area to redo by hand; nothing is merged or written over the outside change.
  Such a draft, one of another version of the editor, and one that cannot be read are moved to `char_xx.kept-<time>` and reported.
  While drafts are on, the prompt of a character switch or a reload with unsaved edits offers Yes (keep them as a draft, the default), No (discard them and delete the draft) and Cancel; the close prompt offers Yes (save), No (close, keeping the draft) and Cancel;
  Save's refusal of an outside change says that the other files' changes come back after its Reload.
  File > Discard Draft (enabled while a draft or an unsaved edit exists) asks once with the list of what is lost, deletes the draft and loads the saved files.
  A draft does not keep the undo history, the selection, or a new animation sequence the loaded character does not have (it is left out and reported).
  The suite `app_drafts` covers it on a scratch game root.
