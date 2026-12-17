# sprite_import

Paths in this page are relative to `tools/c`.

- `sprite_import --dat IN --out OUT --recipe FILE [--verify]` adds new sprites to a character file.
  The recipe is a tracked text file per character (`data/sprites/char_XX.txt`, format in `docs/SPRITE_TOOLS.md`) with one item per new sprite, in palette indices so every costume colour follows.
  A `sprite SOURCE ANGLE MODE PIVOT POLYGON` line is an original sprite with one polygon turned as `sprite_export` turns it.
  An `image FILE X,Y [flip] [bank=N] [colors=RRGGBB,...] [map=RRGGBB:I,...] [alt=MASK.png]` line makes a sprite from a PNG file (read by `lib/png_read.c`, relative to the recipe file's folder; its opaque pixels become palette codes by `map=`, then `colors=`,
  then a search of palette line `bank` at costume colour 0, and a colour the line has at two indices takes the lower, or the higher where the `alt=` mask PNG is opaque; a colour that maps to nothing is an error naming the pixel; `flip` mirrors the picture and its origin).
  A `compose BASE` block, closed by `end`, starts from the picture of the sprite `BASE` (an original sprite, or an earlier item of the recipe such as an `image` item, in that item's own pixel grid) and takes it through steps:
  `turn ANGLE MODE PIVOT POLYGON`, `move POLYGON DX,DY`, `erase POLYGON`, `stripes PERIOD RESIDUES` (the pixel columns whose x modulo PERIOD is one of the digits RESIDUES go), `paste SOURCE ANGLE MODE PIVOT POLYGON X,Y` (a part of an original sprite or of a sprite an earlier item makes),
  `row X,Y CHARS` (pixels set by hand: `.` leaves one, `0` clears it, `1` to `f` sets that colour index), `bank N` (the palette line of the rows after it) and `origin X,Y`;
  the words `behind`, `flip` and `only=DIGITS` after a step draw the part only on empty pixels, mirror a pasted part, and take only the pixels of those colour indices.
  The recipe, the build of the new parts 0 and 1 and the `--verify` checks are in `lib/pl_spr_import.c`, the pictures of the items in `lib/pl_spr_compose.c` (`char_dat_build` calls them too);
  the cells are cut into 8, 16 and 32 dot squares and packed by `lib/pl_spr_pack.c` (the packer of the cells' LZ, which the game's `lz_unpack` reads), and `pl_dat_assemble` writes the file with parts 0 and 1 grown and the other parts as they were.
  Old sprite and cell numbers do not change, a second run gives the same file,
  and `--verify` compares every new sprite with the turned picture (the sprite of a `compose` block or an `image` line with the item made again from the input file and its PNG, palette line and colour index per pixel) and every old sprite with the original file.
  It has no Python original.
