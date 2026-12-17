# state_groups

Paths in this page are relative to `tools/c`.

- `state_groups`: `state_groups.py`, the rows of the editor's Action / State dropdown (`group_actions`, `ternary_links`, the name table `STATE_NAMES`) and the move tree (`_Builder`, `build_move_tree`, `MoveTree`).
  `build_move_tree` takes the movelist rows (`SgEditorMove`, the 8 fields `_Builder` reads), the throw specs, the throw kinds and the chains as arguments: the editor supplies them through `editor_data` and `frame_data`.
  The sets `MoveTree.anims()` and `hit_rows()` come back sorted.
  `state_groups_branch.c` (new C, no Python behind it) splits a move entry into its Ground and Air branches from the catalog's stances and the move's `{ X, jX }` jump table (`state_groups_split_branches`).
