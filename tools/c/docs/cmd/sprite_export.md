# sprite_export

Paths in this page are relative to `tools/c`.

- `sprite_export --dat PLxx_DAT.BIN (--spr N[,N...|A-B] | --anim GROUP:ANIM) --out DIR [--color N] [--scale K] [--grid N] [--codes]` writes one PNG per sprite of a character file (`spr_<hex>.png`, and a scaled copy with `--scale`).
  With `--rotate-poly`, `--pivot`, `--angle` and `--rot-mode nearest|rotsprite|both` it also cuts the polygon out of the sprite, turns it around the pivot and draws it back (`lib/pl_spr_rot.c`), without blending colours; `--poly-preview` draws the polygon and pivot instead.
  `--codes` also writes `spr_<hex>.txt`, the picture as text: one character per pixel (`.` transparent, a hex digit the colour index, `:` a pixel of another palette line), one grid per palette line, with the coordinates along the top and the left.
  `sprite_export --dat PLxx_DAT.BIN --recipe FILE --out DIR [--spr ...] [--color N] [--scale K] [--grid N] [--codes]` shows the sprites a recipe adds instead (numbered from its `base_sprites` on), made in memory without writing the character file,
  with the grid and the text numbered in the coordinates the recipe's steps use.
  It has no Python original.
