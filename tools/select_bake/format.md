# The select screens' bake

`bake.cjs` draws the four pages in `pages/` in a headless browser and writes what the game needs to draw them itself:

- `selects/<layout>-<theme>.SEL`: the pictures of one layout (`ribbon`, `globe`, `spread`, `reels`) in one theme (`chrome`, `panel`, `jazz`), for 16:9 and for 4:3.
- `out/select_geom.h`: the numbers (cells, boxes, outlines, text places, entrances) as C tables.
- `out/sel_look_tbl.h`: the cell next to each character's in each layout.

`out/geom.json` is the same numbers for the checker and is not kept in git.

## Running it

By hand, after a page changed; the game's build does not need it.

    set NODE_PATH=<a node_modules folder with playwright-core>
    node bake.cjs CHROMIUM ART [--only a-ribbon,chrome,picked] [--check FOLDER] [--no-bake] [--tables]

- `CHROMIUM` is the executable of Chrome or Chromium; the fonts are the system's Arial, Arial Black, Impact and Georgia.
- `ART` is the folder with `paint/`, `face/` and `sprite/` (`previews/select-screen`, outside the repo). Nothing of it goes into the output.
- `--only` narrows by page, theme and scene; the numbers of the rest are kept from `out/geom.json`. The tables are written when nothing is narrowed or with `--tables`; `node tables.cjs` writes them alone.
- `--check` puts the pictures together again from the `.SEL` file and the numbers and saves the page's own picture (`-mock.png`) and the rebuilt one (`-baked.png`) of every scene.

To see a page by itself, open `pages/a-ribbon.html?art=<url of ART>`; add `&aspect=43` for the 4:3 composition, `&theme=panel`, `&scene=browse|picked|two|full`, `&still`, `&bare`.
Each page has a `.bake.js` beside it with its layers, its numbers and `draw()`, the order in which the checker (`pages/check.js`) draws a scene.
That `draw()` is the reference for the drawer in C.

## Units

The pages' stage is 1280 x 720 units at 16:9 and 1280 x 960 at 4:3.
Every number in `select_geom.h` is in units, `SEL_UNIT` and `SEL_LEFT` take it to the 640 x 480 screen:

| | texels a unit | screen x | screen y |
|---|---|---|---|
| 16:9 (aspect 0) | 4/3 | x * 2/3 - 106.67 | y * 2/3 |
| 4:3 (aspect 1) | 1 | x / 2 | y / 2 |

Places and sizes in a `.SEL` file are in texels, two to a screen pixel in both aspects: screen = texel / 2 (and - 106.67 for x at 16:9).
A part drawn at another size than it was baked at is scaled by (width wanted / width baked), both in units.

## The .SEL file

Little endian, no padding between the tables.

| Part | Size | Content |
|---|---|---|
| Header | 16 | `SEL1`, then u16: pages, layers, pieces, fonts, glyphs, 0 |
| Page | 20 each | u8 aspect, u8 format (0 RGB565, 1 ARGB4444), u16 width, u16 height, u16 0, u32 offset in the file, u32 packed bytes, u32 unpacked bytes |
| Layer | 28 each | char name[14], u8 aspect, u8 solid, u16 first piece, u16 pieces, s16 x, y, w, h: the box of all its pieces |
| Piece | 14 each | u8 page, u8 0, u16 u, v, w, h: its place in the page; s16 x, y: its place from the layer's origin |
| Font | 16 each | char name[8], u8 aspect, u8 colour, u16 size, u16 first glyph, u16 glyphs, u16 0 |
| Glyph | 8 each | u16 character, u16 advance, u16 piece of the letter, u16 piece of the letter with its outline (65535: none) |
| Pages | | raw deflate of the page's texels, then of its half size (width/2 x height/2) in the same stream |

- A page is 2048 wide and a power of two high, at most 2048. A loader reads only the pages of its aspect.
- Texels are `RD_TEXTURE`'s RGB565 and ARGB4444, dithered in slow gradients as `ports/port/nl/bake_hud.cjs` does. ARGB4444 is not multiplied by its alpha, and clear texels have the colour beside them.
- A large layer with alpha is cut in pieces of 128 rows without its empty parts. Two texels round every piece hold what is beside it, so that pieces drawn next to each other show no seam, also in the half size. Equal pieces share their texels.
- A layer may have no pieces (`globe_rim` in Chrome Circuit).
- A layer's origin is the stage's corner, or its own: see below. A glyph's is the pen on the line.
- Font size and advance are in sixteenths of a texel. Letters are white, for the vertex colour. A line of text is drawn twice: first all outlines in the edge colour, then all letters. The font `clock` has colour 1: its digits are pictures, drawn in white and only once.

## The layers

Origin: S the stage, else what it says. `s` is the side, `i` the member (0 to 2).

Every file: `plate` (a name's plate without the name, of side 0; mirror it for side 1; origin its corner, baked `plate_w` wide), `assist` (the assists' plate, `assist_w` wide), `assist_cell`, `assist_on` (one of the three, plain and chosen: origin the plate's corner, moved by `assist.step`), `assist_dot` (white, for the colour of the assist's kind), `assist_ring`, `clock` (no digits, no lit ticks; origin its corner).

Fonts of every file: `name` (plates), `assist` (moves), `sign` (alpha, beta, gamma), `clock` (0 to 9 and the infinity sign). All but `sign` and `clock` have ASCII 32 to 126. The Globe has `bold` (32 to 95: names on the band) and `ring` (the letters of SELECT YOUR HEROES).

| Layout | Layers |
|---|---|
| Ribbon | `back` S solid; `frames` S; `cells` S (the cells without faces); `box<s><i>_<k>` (k: 0 waiting with its number, 1 taken, 2 being chosen or complete; origin `box`); `bigtag<s>`, `tag<s>` (1P, 2P: origin the middle); `badge<assist>` (middle); `foot<s><i>` (a banner's name plate; middle); `star` (middle) |
| Globe | `back` S solid; `globe_under`, `globe_rim`, `globe_front` S (the wires go between the first two, the cells before the last); `band<s>` S; `cloth<s><i>` S solid, uncut (`pale<s><i>` in Panel Break while the team is not complete); `flag<s><i>` S (its frame); `num<s><i>` S; `cell<half>`, `cellover<half>`, `taken<s>`, `cursor<s>` (80 x 80 units, bent on to the cell; origin its corner, the cursor reaches 24 beyond); `chip<s>`, `chip_no<s>`, `chip_type<s>` (white, for the assist's kind; origin `chip`) |
| Spread | `back` S solid; `ground`, `ground_dim`, `lit`, `lit_mid` S solid (both sides' panels in one picture, uncut: open, waiting or taken, complete; `lit_mid` only in Panel Break, for the middle panel); `front` S; `title` S; `cells` S; `hot<half>` (a cell under a cursor; origin the cell); `bar<s><i>` (a divider: origin its middle at y 0); `num<i>` (200 x 200, the digit in the middle); `cursor<s><half>` (origin the cell); `tag<s>`; `shade` (92 x 15) |
| Reels | `strips`, `strips_now`, `strips_done` S solid (rows `top` to `floor`, uncut: a strip with the motif, the strip being chosen, a side that is complete); `lines` S; `words` S; `num<i>_<now>` (origin 100 left of the digit's middle, at `top`); `foot<s>` S; `rail<reel>` (origin 0, `reel_y`); `card<k>` (k: the cell's number in the reel, modulo 4), `black` (origin the card's left at the top reel's `card.y` 0), `open<who>_<reel>` (who: 0, 1, 2 both), `rtag<s>_<reel>`, `got<who>_<reel>` (origin the card's left, `reel_y`); `shade0`, `shade1` (110 x 10: in front, behind) |

## select_geom.h

A file defines `SEL_GEOM_ENGINE`, `SEL_GEOM_RIBBON`, `_GLOBE`, `_SPREAD`, `_REELS` or `_PAINTINGS` before it includes the header, for the tables it uses.
One structure a layout, one row a theme and aspect: `sel_ribbon_geom[theme][aspect]` and so on.
Tables by character have 59 rows, by the game's number; characters 18, 19 and 1a are 0.
Colours are `0xAARRGGBB`; a colour 0 in `cursor` stands for the player's, and an edge colour 0 means no outline.
Where the length of a list differs, `<name>_n` is its length.

Fields that need a word:

| Field | Meaning |
|---|---|
| `name` | text of a name plate in units of a plate 320 wide: the pen (side 1: 320 - x, the text ending there), its size, the width it is pressed into |
| `assist` | in units of a plate 480 wide: first cell, distance, then from the cell: the dot, the sign, the text's x, its line (one line; first and second of two), sizes (one line, two), the width it is pressed into, colours (plain, chosen). A move of 14 letters or more is cut in two at the blank that leaves the shorter longest line (`split` in `pages/check.js`) |
| `clock` | in units of a clock 72 wide, from its middle: the digits' line and size, and the ticks: `ticks` of them round it, lit clockwise from the top while tick / ticks < time / 99, every fifth 1.7 times as long |
| `banner_face`, `banner_zoom` | a banner's painting: scale k = max( w / face width * zoom, w / painting width * .8 ), then the middle of its face at this part of the box. The face (x, y, width in the painting) is `face` of `pages/roster.js` |
| `rows` | an outline: y, left, right; straight between rows |
| `art` | the whole painting fits this box, its feet on the lower edge, `align` of the room beside it on the left |
| `art_shadow`, `spr_shadow` | silhouettes behind it, the first first, each also behind the ones before: x, y, blur, colour |
| Ribbon `cells` | `quad`: the four corners, from the upper left clockwise; `face`: where the whole face picture goes, cut by the quad |
| Globe `ball` | the lens is `proj` of `pages/b-globe.html`; `yaw`, `pitch`: how far it leans to the middle of the cursors; `lift`, `face`: the cell under a cursor; `ease`, `cursor_ease`: time constants in ms |
| Globe `cells` | the middle in degrees; `jitter`: what Panel Break adds to the corners; `zoom`: `banner_zoom` for each flag |
| Globe `flag_columns` | the outline of the cloth from the flag's corner: x, top, bottom |
| Globe `flag_alpha` | cloth, painting, frame, number: empty, taken, complete |
| Spread `dividers` | x at y 0 of the four lines of a side (side 1 mirrored) while member 0, 1, 2 is chosen and (3) at the end; x grows by `slant` a row, but for the first |
| Spread `foot_back` | by the member being chosen, then the member |
| Reels `cells` | the reel and the place in it; `card`, `open`: a card's box, the face's box in it (`inset`), `hold`: where a face too high for its box is held |
| Reels `card_clip`, `open_clip` | corners as part of the face's box plus units: x = fx * w + ox. `card_clip[1]` is for odd places |
| Reels `art` | the painting's box by side and member, so that it goes clear of the seam, the clock and the sprite; `foot`: where the sprite stands beside it, from the side's own edge |

`sel_paintings` has the paintings' sizes, faces and which way they look; `sel_assist_kinds` the colours of the assists' kinds.

`sel_moves` lists the entrances, from `moves.cjs`: what moves, on what event, from which values to which. Values are of side 0; side 1 mirrors x and rot. The time p (0 to 1, after `start` + member * `step`) goes through `ease`, a cubic Bezier curve as in CSS, and then finds its place between the keys, which are joined by straight lines; with `per` the curve is taken for each stretch between two keys instead.
With `steps` n over 1 the curve is min( floor( p * n ), n - 1 ) / ( n - 1 ); with 1 each key holds until the next.
Before its start a thing stands at its first key.
What only changes its place has no entry: the Spread's dividers and sprites take 420 ms and its plates 300 (.3 .9 .25 1), the Reels' sprites 320 (.3 .9 .4 1) and cards 130 (0 0 .58 1), the Spread's cursor 110 (.2 .9 .3 1).
Those of the event `SEL_ON_IN` are not in the pages; the way out is the same backwards in half the time.

## Loss

What the rebuilt pictures show against the pages: letters stand by their advances without kerning; ARGB4444 turns fine shades of plates and frames into a dither; the banners run on where the page's canvas ends short of the outline.
