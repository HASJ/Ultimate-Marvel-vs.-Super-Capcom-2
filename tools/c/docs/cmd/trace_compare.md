# trace_compare

Paths in this page are relative to `tools/c`.

- `trace_compare --trace FILE --char ID --move MOVE_ID [--pass whiff|hit|block|N] [--bound-x U] [--bound-y U] [--bound-shot U] [--offset auto|N] [--work N] [--repo-root DIR]` shows where the move runner's preview of one move leaves the game's own per-tick trace of it.
  It reads one pass of one job from a trace file (`MVC2_MEASURE_TRACE`, and `MVC2_MEASURE_EF` for the shots; the lines are in `ports/docs/measuring.md`, "The per-tick trace lines"), builds the editor's preview of the same move,
  and prints the first tick on which each compared quantity differs by more than its bound, then `FIRST <tick> <what>` for the earliest of them, or `MATCH`.
  It fixes nothing and starts no game.
  One move a call, with the same file for every move of a character.
- The program is `cmd/trace_compare.c` alone, a sibling of `shot_coverage` (`cmd/shot_coverage.c`), which builds the same preview for every move of a character and only counts what the shots know; this one needs a trace and a move, and reads no other source than the preview's.
  The preview is built as `shot_coverage` builds it: `editor_data_build_editor_moves` for the character, the editor move whose `move_id` is `MOVE_ID`, then `move_preview_build_editor_status` (`lib/move_preview.h`).
  `MOVE_ID` is the id the job file gives (`tools/movelist_measure_jobs/char_XX.txt`, `norm_5lp`, `cmd_6_hk`, `sp_hadou:LP`, `sp_shinkuu:*`), which is the editor move's `move_id`, so there is no mapping of its own.
- The exit code is 0 when no quantity leaves its bound (`MATCH`), 1 when one does (the last line is `FIRST`), and 2 for a usage or input error: no such job or pass in the trace, a trace from before the per-tick fields (its `P1` lines have no `fx=`, `fy=` or `anim=`), a move with no preview.
  `--repo-root` defaults to the repository found from the current folder upward.
  Abyss (`18`, `19`, `1a`) is refused.

## The pass

- A job's trace holds several passes between `PASS` and `PASSEND`.
  `--pass whiff` (the default) is the first pass with `far=1`, `hit` the first with `far=0` and `guard=0`, `block` the first with `far=0` and a guard, and a number the Nth `PASS` line of the job.
  The preview models a move played out with no victim, so the whiff pass is the one it can match; a hit or block pass has hit stop in it and the end of the move parts at once.
- A chain normal (the medium and heavy normals that follow a light one, `norm_5mp`) comes out only on a hit: its whiff pass never holds the move's first animation, and the program says so (`offset: not found`, with `--pass hit` as the way out).

## The two clocks

- The trace's tick `k` and the preview's tick are one frame each.
  `k` is 0 on the pass's first tick, the one in which the job's input is first applied (`tm_run_pass`, `ports/port/training/training_measure.c`); a motion command (`236+LP`) has its own ticks before the move's first animation, a normal has none.
  The preview's tick 0 is the first call of the move's routine, its first row.
  So the program takes `offset` from the trace: the first tick on which P1's `anim=` is the preview's first animation, and then `k = tick + offset`.
  Hadouken (LP) starts at 4 (the motion), a normal at 0.
  `--offset N` gives it instead.
  The offset is the input's phase and is never counted as a difference; a move whose first animation never comes out is `FIRST 0 fighter anim`.
- The fighter's animation is the trace's `anim=` (P1's `anim_no`, the game's `char_no`: the group in the high byte, the animation in the low one) against the preview span's `group << 8 | anim` on each tick from 0 to the preview's total minus 1.

## The frames

- The preview keeps the fighter's position only on the ticks the runner records (`MovePreview.fighter_pos`) and knows the fighter's x only where it can anchor the run at the round-start x (`MovePreviewPos.x_known`).
  A tick it does not know is skipped, and a quantity it never knows is `unknown`, not a difference.
- A position is compared as the change since the first tick both sides have, so the two frames need not agree (the preview of a move that does not anchor has no x at all, and an air move starts in a jump the job set up and the preview's own).
  The fighter's x is also turned forward: the trace's facing is the side P2 stands on at the offset tick, the preview's is `MovePreviewPos.dir` (1 right, 0 left), and each side's change is multiplied by its own, so a fighter that starts at the right wall compares the same.
  y is the change since the start, in game units.
- A shot is compared on the ticks of the preview's shot track against the work of P1 in the `E` lines that starts on the same tick: `mw` is P1's work number (`--work`, default 0), the work comes from the first tick it is listed and goes on while it is listed on every following tick, and of the works that start on that tick the closest to the shot's first position is taken.
  The shot's x is forward of the fighter's start x and its y the change since the fighter's start y, each side in its own frame.
  The `E` lines have one decimal, so the shot's bound (`--bound-shot`, default 4) is wider than the fighter's.
- The shot's life line compares the preview's last tick with the work's, when the preview ends the shot (freed, left the screen) and the work is gone before the trace ends.
  A work that hit (its `hit=` is not 0) has stopped on the victim the preview does not have: it is compared up to that tick and its life is `unknown`.

## What is printed

- A header (the pass, the preview's total, the offset, the frames, the bounds), then one line per compared quantity:
  `fighter x`, `fighter y`, `fighter anim`, `end of the move` and, for each shot of the preview, `x`, `y` and `life`.
  A line says `ok through tick N` with the number of ticks compared and the largest difference, `unknown (why)`, or `FIRST tick N: ...` with both values and the bound.
- `end of the move` compares the preview's total with the first tick after the offset on which the game says P1 can act again (the `act=` of the `T` line, `FIRST` is the earlier of the two).
- The `E` lines are cut by the game at 32 a tick (`E k=.. more=N`), and with `MVC2_MEASURE_EF=all` a fight has about 80, so the shots of a long hyper may not be listed: a shot whose first tick lost its lines is `unknown`, not a difference (the header says how many ticks were cut).
  A shot with an `ef_no` can be asked for by number; the Hadouken's work has `ef=0000`, so only `all` lists it.
  A trace without any `E` line of P1 (`MVC2_MEASURE_EF` unset) leaves the shots `unknown`.

## Tests

- The suite `trace_compare` (`tests/test_trace_compare.c`, no game run) builds the preview of Ryu's Hadouken (LP), writes the trace the game would print if it played exactly that preview (a lead of 3 ticks, the `T`, `P1` and `P2` lines, the Hadouken's `E` lines and a work of P1 that stays), and runs the built `trace_compare` on it:
  that trace gives `MATCH` and the offset 3; the same trace with y raised from tick 20, with another group's animation on tick 10, or with the shot's x moved 12 units from tick 30, gives `FIRST 20 fighter y`, `FIRST 10 fighter anim` and `FIRST 30 shot 0 shl00_00_set x`, each with exit code 1.
