# The Sprites workspace

Paths in this page are relative to `tools/c`.

- The Sprites workspace (`editor/app_sprites.c`, its page `ws_sprites`, stored in `editor_state.json` as "Sprites"; Ctrl+6) picks a frame's sprite from pictures.
  Its grid shows every sprite of the loaded character's `PLxx_DAT.BIN` as a thumbnail with its number, in rows as wide as the grid:
  the new sprites, numbered from the `base_sprites` line of the character's recipe `data/sprites/char_XX.txt` (`docs/SPRITE_TOOLS.md`), come first under the heading "New", then the rest under "Original" in number order (no headings for a character without new sprites).
  Only the rows on show, with two rows of margin, are drawn;
  a thumbnail is made when its row is first drawn and kept in a cache of at most 300 (`APP_SPRITES_THUMB_MAX`), the least recently drawn going first, and every 200 thumbnails made (`APP_SPRITES_CELL_FLUSH`) the archive's decoded-cell cache is freed,
  so a walk through a character does not keep all its decoded cells (the Move canvas decodes its cells again on demand).
  The thumbnails follow the Move workspace's palette and form.
  A sprite the archive cannot draw shows its number and "no picture". "Go to number" scrolls to a sprite and picks it.
  A click picks a sprite and shows it in the preview beside the grid, with the boxes of the frame on show in the Move workspace in the canvas's colours and layer switches, at the largest zoom from 1 to 8 at which all of it fits; a click writes nothing.
  A double click, Enter or "Use for Frame" sets the picked sprite on that frame through the frame form's Sprite field (its range check, an undo step named "set sprite N", the dirty state and the Changes list) and shows the Move workspace on the frame;
  with a range of frames selected on the strip only the frame on show changes.
  Escape or "Back" goes back with nothing changed; the arrow keys move the pick.
  The button "..." beside the frame form's Sprite field (`editor/app_dock.c`) opens the workspace scrolled to the frame's sprite, picked; opened from its tab or key it browses, and Use for Frame with no frame on show says why and offers "Find a move" (`app_cannot`).
  A character switch empties the grid and its cache (`app_sprites_reset`, from `app_load_char`).
  A character with no sprite archive, and the shot view of the Move workspace, show a sentence in place of the grid.
  The suite `app_sprites` covers it.
