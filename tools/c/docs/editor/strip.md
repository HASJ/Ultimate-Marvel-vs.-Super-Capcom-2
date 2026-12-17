# The frame strip

Paths in this page are relative to `tools/c`.

- The frame strip as a selection (`editor/app_dock_strip.c`).
  The strip is 50 px tall: a band of brackets above the blocks, the blocks, and a selection mark under them.
  The band has, for each state of the strip whose timing is an attack, a bracket over its startup frames, one over each active run ("Active 1", "Active 2" when a state has several) and one over its recovery, labelled when it has room;
  they come from the timing line's own computation (`state_timing`: the hold sentinel at `FRAME_DATA_HOLD_DUR`, the ATK flag alone not active), walked with its test for an active frame and kept only when they give its startup, run count and recovery (`app_strip_brackets`).
  A state that is no attack, a shot row's strip and a list of plain animations have an empty band.
  The strip keeps a range of blocks beside the cursor (`app_strip_sel_first`, `_last`, `_count`, `_has` in `app_dock.h`):
  a plain click makes it the clicked block, Shift+click runs it from the anchor (the block of the last plain click or bracket click) to the clicked block, a click on a bracket selects the bracket's blocks with the cursor on its first,
  and Shift+Left / Shift+Right on the focused strip move the cursor one drawn block (no wrap) with the range running from the anchor to it;
  a plain Left / Right or Ctrl+Left / Ctrl+Right make it the cursor's block again.
  The selected blocks carry a bar in the theme's selection colour under them.
  A character load, a move pick, a frame duplicated or deleted, and a strip rebuild that changes the blocks make the range the cursor's block; on any other strip than the one it was made on it is the cursor's block alone.
  Every command acts on the cursor's frame, except Paste Boxes and the group edit.
  The group edit (`editor/app_group_edit.c`):
  with a range of more than one block that holds the cursor, the switch Edit Selected Frames Together on (a checkbutton in the Edit menu and the strip's menu, on by default, remembered as `group_edit` in the state file) and a slot other than `push_box`,
  an edit of the selected slot's box acts on that slot's box in every selected frame, as one undo step named for the frames ("move atk box on 8 frames").
  The canvas drag (move and each handle), the arrow keys and Alt+arrows give every box the same change, so boxes that differ keep their differences;
  X, Y, Half-W, Half-H and HitBox ID typed into the box form are set to the typed value in each (only the numbers that differ from the box on show; the HitBox ID only when the frame on show has a box in the slot).
  The flags, the lift, Add Box, Remove Box, Clone FrameBox, Paste Boxes and the frame fields stay on the cursor's frame.
  A selected frame whose FrameBox has nothing in the slot is skipped, and frames that name one FrameBox count it once.
  With Clone Shared on Edit on, a FrameBox that a frame outside the range also names (`c_data_frame_box_uses`) is cloned once and every selected frame that named it names the clone, then a HitBox of the slot that another FrameBox (or another slot of these) names is cloned once for them,
  so the edit changes no frame outside the range;
  one undo removes the clones with the edit, and a redo makes them again with the same numbers.
  A change that would put any box out of the form's range (X and Y -2048 to 2048, Half-W and Half-H 1 to 2048) is refused, naming the first such frame, and nothing changes; during a drag the motion is refused and the boxes keep the last values.
  The drag clones at its first motion and changes the other selected boxes with each motion; the release makes the step.
  The status line says what happened: "Moved atk box on 7 frames (1 FrameBox; 1 cloned because frames outside the selection use it; 1 HitBox cloned because other FrameBoxes use it).
  Ctrl+Z to undo.", with "N frames have no box in this slot" for the skipped ones.
  Off, with one block, or on the shot view, every edit acts on the cursor's frame, and with Clone Shared on Edit on it changes that frame alone (the user's ruling of 2026-12-14):
  a drag, a nudge or resize key, the box form's numbers, HitBox ID and flags, Add Box and Remove Box first clone a FrameBox that any other frame names, in another animation or in the same one, and the drag,
  the keys and the form's numbers then clone a HitBox that another FrameBox names (`app_box_other_frames`, `app_ensure_unshared_for_drag`).
  The status line says what was cloned ("Moved atk box on this frame.
  FrameBox cloned because 7 other frames use it.
  HitBox cloned because other FrameBoxes use it.
  Ctrl+Z to undo."), one undo removes the clones with the edit, and an apply that would change nothing, or Remove Box on an empty slot, makes no clone and no step.
  With the switch off nothing is cloned and every frame that names the row changes.
  When the cursor frame's FrameBox holds a box and another frame of the character names it, every block whose frame names it has a small white dot at its top right,
  and the box form's share label reads how many frames name the row outside the range ("FrameBox#87 shared with 7 frames outside the selection"),
  from `c_data_frame_box_uses` (`lib/c_data.c`: every frame of every sequence that names a FrameBox row; `c_data_count_frame_box_users` still names each sequence once).
  A right click on a block moves the cursor there (keeping the range when the block is in it) and opens the editor's first context menu (`app_strip_context`; the theme recolours it): Duplicate Frame, Delete Frame (the buttons below the strip stay), Copy Boxes and Paste Boxes.
  Copy Boxes remembers the cursor frame's FrameBox reference with its character, inside the editor;
  Paste Boxes makes every frame of the range name that row, as one undo step, writing no box data (the frames share the row as the game's data shares rows; Clone Shared on Edit separates them on an edit), and is refused with the reason in the status line on the shot view,
  with nothing copied and for another character's copy.
  A drag with the left button held after a press on the blocks moves the cursor to the block under the pointer, the canvas following, and leaves the range as the press made it.
  The strip's keys are a keymap scope of their own, "On the frame strip" in the F1 sheet (`lib/keymap.c`): Shift+Left / Right, Ctrl+Shift+C (Copy Boxes) and Ctrl+Shift+V (Paste Boxes), also in the Edit menu.
- Preview whole move marks code countdowns that hold an animation with amber bands above the playback strip.
  The status line shows the countdown at the selected tick, and the list below shows each countdown's assigning routine, timer field, value, and source lines.
