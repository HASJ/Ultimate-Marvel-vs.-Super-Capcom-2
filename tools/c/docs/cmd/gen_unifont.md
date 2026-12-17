# gen_unifont

Paths in this page are relative to `tools/c`.

- `gen_unifont`: replaces the former Python generator with `cmd/gen_unifont.c`.
  `gen_unifont FONT.hex.gz COMBINING.txt OUT.c` writes the overlays' glyph table from GNU Unifont, matching the Python 3.15 reference `OUT.c` byte for byte.
  The gzip is read by zlib; the upper case and the NFD decompositions come from GNU libunistring (`u16_toupper` with no language, `u16_normalize`), so the upper-case pairs and decompositions follow libunistring's Unicode version (17.0 with libunistring 1.4.2, the same as Python 3.15's).
  Windows' own data gives fewer pairs: its NLS calls lack 73 and add 27, its ICU 72.1 (Unicode 15.1) lacks 7.
  A failure is one line on stderr and exit code 1, where the Python prints a traceback.
  SDL port builds compile and run the C tool automatically on the build machine (see host generators below).
