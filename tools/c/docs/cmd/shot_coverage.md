# shot_coverage

Paths in this page are relative to `tools/c`.

- `shot_coverage [--out DIR] [ID ...]` measures how well the move runner knows where a move's shots are.
  It builds the preview of every editor move of each character (`ID` in hex; without one, every character but Abyss, `18`, `19` and `1a`) and writes `DIR/shot_coverage_<id>.txt`, one tab-separated record per line:
  `M` a modeled move with at least one shot (category, label, input, total, tail, shots, where the shots' positions come from: `anchored`, `differs` or `plain`, and the reason, `-` when none),
  `S` one line per shot under its move (stem, set routine, first and last preview tick, ticks alive, ticks with x, y and both known, how it ended: `freed`, `left_screen`, `lost`, `cut` or `open`, and the reason of a lost one),
  `U` a move that is not modeled and has a state played by an effect (category, label, input, status, reason),
  and last the `T` line of the character's totals (modeled moves, moves with shots, unmodeled moves with an effect, shots, ticks alive, ticks with both known, the five endings, then the moves `anchored`, the moves where the anchored run `differs`, and the shot ticks with x known).
  Each `T` line, with the id in front, goes to standard output and to `DIR/summary.txt`.
  `DIR` defaults to `tools/c/build/shot_coverage`.
  The tracks come from `MovePreview.shots` (the runner records one per shot work in preview runs, and steps the shots alone for up to 600 ticks after the move ends).
  For a move whose ordinary run has shots and does not know the fighter's x, the preview runs the move a second time with the fighter at its round-start x (`preview_anchor_start`) and takes the shots,
  the fighter's positions and the tail from that run when it plays the same move (equal total, states, ticks and freeze ticks):
  `anchored`; when it fails or plays another move the ordinary run's are kept: `differs`, with the reason (`total differs`, `states differ`, `ticks differ`, `freeze ticks differ` or the run's own failure);
  otherwise `plain` (`x known`, or the runner did not anchor: `x held`, `no facing`, `x unknowable`).
  It has no Python original.
  One exception:
  when the second run followed a shot that sets the fighter's own animation and the ordinary run did not (`RrRoutineRun.shot_anim`), the whole preview (fighter, shots and tail) is the second run's, `anchored` with the reason `a shot sets the fighter's animation`,
  as the round-start x is the preview's premise:
  Royal Flush, whose shower cuts the fighter's hold to `cg_ctr` 8 (src/shl28_00.c:926-928) and whose ordinary run loses the type-8 cards on the camera's x first.
