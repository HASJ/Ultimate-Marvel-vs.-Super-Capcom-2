# pyfloat

Paths in this page are relative to `tools/c`.

- `pyfloat`: Python's float conversions: `float(str)` (underscores, `inf` and `nan`, Unicode spaces and digits), `repr` and `str`, `format(x, spec)` without `,`, `_` or `n`, `round(x, n)`, and `fmt % x` for one `e`, `E`, `f`, `F`, `g` or `G` conversion.
  All of them are exact, with big integers, so halfway cases and the shortest `repr` match Python.
  The 32-bit mingw `strtod` is not correctly rounded, so the Python-compatible calculator conversions avoid relying on `strtod` or a `printf` float format.
  `pyfloat.h` lists the limits.
