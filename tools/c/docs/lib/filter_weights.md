# filter_weights

Paths in this page are relative to `tools/c`.

- `filter_weights`: the former `ports/port/tools/gen_filter_weights.py` (deleted after `bd9d7e3`), which reads the weights of the ArtCNN and NNEDI3 upscalers from the shader files in `ports/port/render/` and writes `rd_gpu_weights.h`.
  The program is `gen_filter_weights [--verify] [--root ROOT] [--out OUT]`.
