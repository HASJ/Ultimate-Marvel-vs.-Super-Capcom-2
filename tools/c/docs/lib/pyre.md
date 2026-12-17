# pyre

Paths in this page are relative to `tools/c`.

- `pyre`: Python's `re` calls (compile with I/M/S, match, search, fullmatch with pos and endpos, finditer, findall, sub and subn with Python templates or a callback, split, escape) over PCRE2, linked statically.
  `pyre.h` lists the bridged differences and the limits.
  `tests/test_pyre.c` holds fixed cases taken from Python.
