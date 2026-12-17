# make_filter_sheet

Paths in this page are relative to `tools/c`.

- `make_filter_sheet --out PATH [--cols N] [--tile-w N] [--tile-h N] [--box X0,Y0,X1,Y1] LABEL=PATH ...` builds RGB PNG sheets from 24- or 32-bit BMP captures.
  Its decoded pixels match the Python reference.
  Compressed PNG bytes can differ across zlib builds.
