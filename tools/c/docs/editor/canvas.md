# The canvas

Paths in this page are relative to `tools/c`.

- Picking on the canvas (`editor/app_canvas.c`): a click selects the first of the fighter's boxes under the pointer (4 pixels of margin) in slot order (`atck_box`, `atck_box2`, `body_box0` to `body_box3`, `catch_box`, `push_box`);
  a click on the box already selected, released within 3 pixels of the press, takes the next box under the pointer, after the last the first, and with more than one box there the status line names the pick ("body_box0 selected (2 of 2 boxes here; click again for the next).").
  The resize handles of the selected box keep their priority, a drag (past 3 pixels) moves or resizes the selected box and never changes the selection, and shot items are never picked.
  While the pointer is over the canvas, a disabled text item tagged `readout` in its top-left corner shows the pointer's place in dots as the box form's X and Y give it (X mirrored with Face Right) and the box a click there takes,
  with `(+N)` for the other boxes under the pointer (`x 10  y -45   atck_box (+1)`);
  each redraw draws it last, and `<Leave>` clears it.
  The wheel over the canvas zooms as + and - do (a step per notch of 120, finer wheels adding up, up zooms in), so an automatic view keeps the sprite centred, and no other wheel binding runs; the frame strip's wheel still scrolls the strip.
  Ctrl+0, with the canvas focused, is View > Center View.
