# paint_pack

Paths in this page are relative to `tools/c`.

- `paint_pack` (`cmd/paint_pack.c`) packs the fighters' paintings for the hyper cut-in, the tag freeze, the team hyper and the life bars, for the port to read (`../../ports/port/nl/nl_painting_art.c`).
  `paint_pack fighter MAPS NAME FRAMES.json LIFE.json OUT.PNT` packs one fighter: the colour map of `MAPS/NAME.json` and `NAME.lut` (`../../assets/portraits/maps/format.md`), or `NAME.sections.lut` when there is one, with its box and its three frames.
  A frame in `FRAMES.json` is `[x, y, width]`: the painting's pixel at the picture's upper left corner, in the original's coordinates, and the painting's width across the picture; its height follows from the shape of the model that shows it.
  `LIFE.json` has the life bars' faces the same way, each a square, with `true` after the width for one that shows mirrored.
  With palette sections each number of the map also gets the slot of the plain map it stands for, found by comparing the two maps, so the port needs no section file to draw the unedited colours.
  `paint_pack glow HYPER.png TEAM.png OUT.PNT` packs the two glows behind the paintings, PNGs of 8 bits a channel without interlace.
  The comment at the top of `cmd/paint_pack.c` gives the layout of both files.
  Compression is zlib's.
  A failure is one line on stderr and exit code 1.
  The port's build compiles it for the build machine (`host/CMakeLists.txt`) and runs it for each fighter of `../../assets/portraits/maps/v2/roster.json` whose map, frames or packer changed.
