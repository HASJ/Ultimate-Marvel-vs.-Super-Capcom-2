# paint_pack

Paths in this page are relative to `tools/c`.

- `paint_pack` (`cmd/paint_pack.c`) packs the fighters' shouting drawings and paintings for the game's pictures of them, for the port to read (`../../ports/port/nl/nl_painting_art.c`), and the paintings for the new select screens (`../../ports/port/nl/select_art.c`).
  `paint_pack fighter MAPS NAME FIXED.json FRAMES.json [LIFE.json] OUT.PNT` packs one map: that of `MAPS/NAME.json` (its `id` and `crop`) and `NAME.lut` (`../../assets/portraits/maps/format.md`), or `NAME.sections.lut` when there is one, with its box and its frames.
  `FRAMES.json` has the hyper's and the team picture's frame of every fighter (`../../assets/portraits/cutin/frames.json` for the paintings, `shout.json` for the drawings), and `LIFE.json` the square of a life bar's face (`life.json`, the paintings' alone).
  A frame is `[x, y, width]`: the art's pixel at the picture's upper left corner, in the original's coordinates, and the art's width across the picture; its height follows from the shape of the model that shows it.
  A fourth value, `true`, mirrors what the frame shows.
  `FIXED.json` (`../../assets/portraits/maps/fixed.json`) gives the numbers of a map that no palette changes; the file has their colours.
  With palette sections each number of the map also gets the slot of the plain map it stands for, found by comparing the two maps, so the port needs no section file to draw the unedited colours.
  `paint_pack glow HYPER.png TEAM.png OUT.PNT` packs the two glows behind the paintings, PNGs of 8 bits a channel without interlace.
  `paint_pack original MAPS NAME PAINTING.png OUT.PNO` packs one painting in its own colours: the map's box of it, cut out by the map's alpha, so that nothing of the scan's glow is left.
  Its lightness is kept in steps of 6 and its two colours in steps of 10 (about 0.4 MB a fighter), which is under what the port's 16-bit textures show.
  `paint_pack select MAPS PAINTINGS FRAMES.json LOOKS_RIGHT.json OUT.PNS` packs what the select screens need of every fighter at once: a table (the box, the middle and width of his face, which way he looks as painted), a sheet of all the paintings 212 pixels high, and a sheet of the faces, 128 by 113, in colour and in grey.
  A face is the painting's `team` frame of `FRAMES.json`, with what is round him; `LOOKS_RIGHT.json` (`../../assets/portraits/cutin/looks_right.json`) lists the paintings that look to the right.
  The sheets are ready-made textures, with their smaller levels, made by the code that the port makes its own with (`../../ports/port/nl/nl_picture.h`).
  The comment at the top of `cmd/paint_pack.c` gives the layout of the files.
  Compression is zlib's.
  A failure is one line on stderr and exit code 1.
  The port's build compiles it for the build machine (`host/CMakeLists.txt`) and runs it for each fighter of `../../assets/portraits/maps/v2/roster.json` whose map, frames or packer changed: `PLxx.PNT` for the painting, and `PLxxS.PNT` for the drawing when `../../assets/portraits/shout` has its `.lut`; `PLxx.PNO` and `SELECT.PNS` for the select screens, again when a painting changed too.
