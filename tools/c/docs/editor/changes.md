# The Changes list

Paths in this page are relative to `tools/c`.

- Changes (`editor/app_changes.c`) lists the unsaved changes field by field against the saved files: the undo section's baseline, read through `app_saved_data`.
  Each line names a place (the move that plays the state, and the frame step) and a field with its saved and current value ("5HK, frame 3: Duration (ctr) 4 to 5", "attack row 0x12 (5HK): Damage on Hit 30 to 26").
  It covers frames, hit boxes (one line per box, "(used by N frames)" when shared), box sets, attack rows (the hit form's labels), bounce, cancel and From rules, reverse beat, chains, the gauge tables, the edited special whiffs, the staged source edits, the movelist overrides,
  and a catch-all line for an area nothing else names ("changed (the order of its rows, or what the list cannot name)").
  The list is empty exactly when nothing is unsaved.
  It shows in five places: the Output pane's Changes tab ("Changes (N)"; a double-click or Enter on a line goes to the move, frame and box or the attack row, and the status reads "Change: <line>"); the Move tree, where a move with a change is bold in the theme's info colour;
  a dot before the window title; ghost boxes, the saved frame's boxes drawn dashed under the current ones while the canvas switch "Saved" is on; and the prompts before a character switch, Close and Restore, which list the first 12 lines and "and N more".
  The views refresh 150 ms after the last edit of a burst, so a drag does not recompute the list per motion.
  Save writes "Saving N changes:" and the lines to the Output pane.
  After a successful Save the lines are added to `backups/move_editor/changes/char_xx.txt` (git-ignored, one tab-separated record per line), merging repeated edits of one field into the first saved value and the last new value.
  Git Commit proposes a subject from them (at most 72 characters, then "; and N more") and a body with every line, and empties the file after the commit.
  The folder is named only when the editor remembers state, so a hidden start and the tests write no file (`app_changes_set_dir` is their seam).
  The suite `app_changes` covers it.
  While "Write changes to the balance document" is on (the Build menu and the Movelist workspace beside "Update movelist (.ml) on Save"; on by default, remembered in the state file), Save also writes the changes it saved into the character's own file in its company's folder,
  `docs/balance/capcom/` or `docs/balance/marvel/`, under the game root (`editor/app_balance_doc.c`, `lib/balance_doc.c`), after its data files:
  one done item per line of the list, ending "(move editor)", in the list's words without the part of the place the move already says ("  - [x] Damage on Hit 30 to 26 (move editor)" under "- 5HK"; the frame step stays, the attack row only when the move has more than one).
  The file is the one whose `# Name` or `## Name` heading names the character (the editor's name, case ignored, or its first or last word when no other character has that word: "Bison", "Strider"), else a new one there named after it (`capcom/strider-hiryu.md`; the folder is made when missing).
  The item goes under that heading, under the move's top-level item (its text, after an optional marker, starts with the move's input or name), else under a new item "- <input> (<name>) (move editor)" at the end of the section; a change of no move goes under "- General (move editor)".
  A new file starts with the heading "# <the editor's name>", and the Save adds its line, linking the file by its path in that folder (`capcom/ryu.md`), to the list in `docs/balance/README.md` (`balance_doc_list_add`),
  under its side (`ConstChar.side` in `lib/constants.c`: Capcom or Marvel, none for Abyss) in the list's alphabetical order, keeping every other byte and the file's line ends;
  the "Balance document:" line says "; added to the list in docs/balance/README.md under Capcom", or why not (the line is already there, the README is missing, has no such group or cannot be written: it is then left as it was, and the Save stands).
  A field saved again rewrites its line with its first old value and the newest; back at its first value, the line goes, and so does an item the editor made that is left empty.
  The modder's own lines (no "(move editor)" at their end) are never changed or removed, and every line the editor does not own keeps its bytes and its line end (LF or CRLF); the file is written through a temporary file renamed over it.
  The Output pane gets "Balance document: N lines under Strider".
  A document that cannot be written (no `docs/balance/` folder, read-only) does not fail the Save: the error is reported once and the lines not written go to the Output pane.
  The editor's undo does not reach past a Save, so the document write has no undo: Revert and a restore from backup leave the document as it is.
  While a Save wrote the loaded character's document since the last commit that had it, Git Commit checks it in the character's own presets, so it goes into the commit of the changes it describes;
  `docs/balance/README.md` is checked there the same way while a Save added the character's line to it (the whole file is committed, so a line added for another character goes with it).
  The suite `app_balance_doc` covers it, on a scratch game root with a small document, and once with a copy of Ken's real file alone, so that the Save makes Ryu's;
  Ryu's and Cyclops's new files are listed on scratch READMEs, and `balance_doc_list_add` is checked on them for order, a line already there, a missing group or README and the line ends.
