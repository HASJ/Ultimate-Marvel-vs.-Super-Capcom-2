# csrc

Paths in this page are relative to `tools/c`.

- `csrc`: the C source reader of `csrc.py` before the walker (comment stripping, functions, jump and integer tables, `c_eval` with its three outcomes, guards and blocks, the switch skips).
  `tests/csrc_cases.inc` holds expected values taken from the Python, but for expressions with a negative right operand:
  `c_eval` computes them like any other, and a shift by a negative count is Unknown, like a division by zero (the Python raised on all of them, which ended the build of a character whose code has one).
- `csrc_walk`: the walker half of `csrc.py`, `FunctionWalker` and `referenced_functions`.
  A walker is an object with a create, a walk and a free call, and it keeps its state between walks as the Python's does.
  Version sets hold at most 64 distinct versions, and the walker keeps `defs` by pointer.
