# Palette sections of the sprites

A fighter's sprites show 16 colours a palette line, and Storm's hair, suit and cape share the same few greys.
The files here say which part of the fighter, its *section*, each pixel of her sprites belongs to, so that every section can have colours of its own.
Until a section is given colours, she looks as the game draws her.
The design is in `docs/superpowers/specs/2026-12-22-palette-sections-design.md`.

Words used here:

- A *slot* is one of the 16 colours of a palette line, written as a hex digit.
- A *cell* is one of the rectangles of pixels a sprite is put together from. Many sprites share a cell.
- A *picture* is a sprite as it is seen, all its cells together. Sprites made of the same cells in the same places are one picture, and so are their mirrored or shifted copies: only one of them, named by its sprite number, is labelled. A copy that shows pixels covered in that one is a picture of its own, so a pixel that some sprite shows is always in a picture. `groups.json` has every picture. Storm's 784 sprites with her body are 485 pictures.
- A *group* is a run of the pictures one animation plays, at most 12, labelled together in one file.

## The files

- `storm/sections.json`: the fighter's id and palette line, the sections, and the names of the animations.
  A section has a name (at most 15 letters, no spaces), the slots it may show (`2-8`, `a-f`), the loud colour the tools draw it in, and the ruling that says where it begins and ends.
  `"thin": true` marks one that is a line rather than a surface (the trim): its pixels are joined by their corners too.
  `"small": true` marks the gold pieces: they are specks by nature and share the skin's slots, so `check` does not call one stray for lying on skin.
  `"blends": true` marks sections that meet each other without an ink line (the bands of the hair): `check` expects small ends of them there.
- `storm/groups.json`: every group, and the animations as the sprites they play in order. `sections.mjs groups` makes it from `data/char_2a.c`; it is not edited by hand.
- `storm/NNNN-name.json`: the labels of one group. These are the sources.
- `pl2a.sec`: the file the port reads, made from all the sources by `sections.mjs build`.
- `dat.mjs`: reads the sprites, cells and colours of a character file, and writes PNGs. It is the one place that knows the order of a cell's pixels in the file.

The tools read the character file from the main checkout's `ports/build-dist/disc`; `--disc DIR` names another folder.
`--dir DIR` reads and writes the sources in another folder than the fighter's, for trying things out. `build` then writes its file into that folder too, unless it is given a name, so a trial never touches the `pl2a.sec` here.
A tool stops, with nothing read or written, at an option it does not know and at one whose value is missing: write `--dir FOLDER`, not `--dir=FOLDER`.
It stops the same way at words left over at the end of the line, such as pixels without their quotes or pictures without commas between them.

## A group's source

```json
{
  "pictures": {
    "93": {
      "confirmed": true,
      "fill": [
        ["cape-trim", "78,30 5,52"]
      ],
      "poly": [
        ["suit-legs", "31,41 47,41 54,50 45,70 16,66 20,52"],
        ["cape-lining", "2,43 14,28 21,26 20,38", "7-8"]
      ],
      "rows": {
        "boots": {"66": [[16, 26]], "70": [[19, 32], [38, 45]]}
      },
      "fix": [
        ["shoes", "33,80 33-37,81 32-38,82-83"]
      ],
      "own": [
        ["cape-trim", "15,36"]
      ]
    }
  }
}
```

Coordinates are pixels of the picture, from 0,0 at its top left, as the ruler of `view.mjs` shows them.
Both ends always count: `[16, 26]` is 11 pixels, and a polygon takes the pixels its line passes as well as those inside.

What is painted later wins, in this order whatever the order in the file:

1. `fill`: the section spreads from each pixel named to the pixels joined to it side by side, until ink, the edge or a slot the section has no colour for.
2. `poly`: polygons, in their order. A third element keeps one to some slots, as `7-8` above.
3. `rows`: runs of pixels, by section and row.
4. `fix`: single pixels `x,y`, runs `x0-x1,y` and boxes `x0-x1,y0-y1`, in their order. A correction goes here: nothing else has to be written again.
5. `own`: written as `fix` is, for what is so in this picture alone. See below.

- A section never paints the outline (slot 1) or a slot it has no colour for, whatever a shape covers. So a shape may run over the outline, and a suit polygon may cross the belt.
- `none` is a section too: it says that a pixel keeps the game's own colour. The face, the hands and the eyes are painted `none`. Slots that no section shows (the ink, the red of the emblem) need nothing.
- Every other pixel must be decided. A gold pixel under a suit polygon still is not: it may be the cape's edge.
- A cell labelled in one picture is labelled in all of them (but for `own`), so a picture's file holds only what no other picture has decided. If two pictures paint the same pixel of a cell differently, `build` stops and `check` names both: one of them has to be corrected.

### What is so in one picture alone

Now and then one pixel of a cell is one thing in one picture and another thing in the next, and both are right.
In picture 92 the gold pixel at 15,36 is the edge of the cape, and in picture 122 the same pixel of the same cell, at 64,20, ends the gold edge of the far shoulder pad.
Then one of the two pictures says so with `own`.

- `own` holds for its picture, and for every sprite that is that picture, a mirrored or shifted copy too.
- A copy may show a pixel that is covered in its picture. There it follows the picture that shows the pixel, of those made of the same cells in the same places, with that picture's `own`. So every pixel of a copy can be decided in some picture.
- It says nothing about the cell. The other pictures show what is decided without it, and where nothing else decides the pixel, it is undecided in them.
- It covers what the same picture paints there in any other way, a proposal too. That no longer counts for the other pictures either.
- So a `fix` cannot correct an `own`. Take the `own` out of the file, or add another `own`: the later one wins.
- It names the pixel where the picture shows it. Of a cell that is in the picture twice, only the pixel named is meant.
- Two pictures that paint a cell's pixel differently, neither of them by `own`, are still labelled two ways.

Use it only when both pictures were looked at enlarged and both are right.
Never use it to get rid of a conflict: most conflicts are a mistake in one of the pictures, and `own` would hide it.
Give it to the side that fewer pictures are on: every picture on that side needs an `own`, and the other side is decided once, for the cell.
A sprite that the game loads as part of a set cannot have one, and a tool that finds one there stops.
The sets are the first sprites of each fighter, as many as `spr_set_cnt_tbl` says (`src/spr_tbl.src`): Storm's are 0 to 65, and no picture of hers is among them.
The tools look for that file in their own checkout, then in the one the character file is from.

### Proposals, and what `check` may pass over

`proposed` has the same form as `rows` and is written by `seed`. It lies under everything else, and under what other pictures decide.
A pixel of a cell has one proposal in a group, and all its pictures show that one; another group's is shown only where the group has none.
The proposals of a picture count as decided once it has `"confirmed": true`. Let the command `confirm` write it, not a hand: it keeps the proposals that are shown and drops those hidden under other labels.
`lone` lists pixels by section, written as `fix` is, that `check` calls stray and that are right.
`steady` lists pictures, as `"92 94"`, the step to or from which `check` calls a jump and is right.

## The commands

Run them from this folder. A group is named by its number (`92`) or its whole name.

Both tools take any number of commands in one run, with a `+` between them:
`node view.mjs storm 92 A.png both 12 --only 93 --crop 0-40,0-40 + storm 92 B.png loud 6 + storm 92 - now --only 93 --slots`, `node sections.mjs check storm 92 + check storm 82`.
Always do that when there is more than one picture to draw or group to check: every start of a program costs this computer more than the drawing does.
`view` and `check` with a group read every source, but paint only the pictures they are about and those that show a cell of theirs, so a mistake in what another picture's source says (a section or a key that does not exist, say) stops them only if it is in one of these. `check` without a group and every command that writes find it wherever it is.

- `node sections.mjs seed storm GROUP [PICTURES]` proposes labels for the pictures of a group that are not confirmed. What is already labelled in a shared cell carries over by itself. Every other pixel takes the section of the pixel with the likest surroundings, near the same place, in the two likest pictures that have all their labels, and each area between ink lines then settles on one section or on smooth borders. A pixel that shows in several of the pictures, or twice in one, gets one proposal, in the picture seeded first. With PICTURES, what the group's other pictures propose stays. Run it again after a picture is put right: the rest of the group gets better proposals, and what was painted by hand stays.
- `node view.mjs storm GROUP OUT.png [LOOK] [ZOOM]` draws the group with a ruler of pixels on both edges. LOOK is `both` (the game's colours beside the sections in loud ones), `now`, `loud`, `colour N` (0 to 5) or `edit FILE` (a file of `MVC2_SECTION_COLOURS` over colour 0). ZOOM is 8 unless given. In loud colours an undecided pixel is magenta and a proposed one has a black dot.
  - `--only 93,94` draws those pictures, `--crop 20-60,10-50` a part of them, `--borders` a line wherever two sections touch, `--grid` a line every 10 pixels. `--wide 2400` is the width a row of pictures may have.
  - `--slots` prints the slots as rows of hex digits, `--sections` the sections as rows of letters, `--areas` each area between ink lines with its size, its box, a pixel to fill it from and its sections. With `-` for OUT.png nothing is drawn.
- `node sections.mjs set storm GROUP PICTURE SECTION "40,25 26-33,27"` adds a `fix`.
  - `--own` adds an `own` in place of it: `node sections.mjs set storm 92 92 cape-trim "15,36" --own`.
- `node sections.mjs confirm storm GROUP PICTURES` says that the pictures were looked at and are right, as `view` shows them: every proposal seen in them is decided from then on, in every other picture with those cells too, whichever picture of the group it was written in. A picture with undecided pixels is refused, and so is one with a cell that is labelled two ways. An `own` pixel is a decided one, in its picture.
- `node sections.mjs check storm [GROUP]` lists what is left to see to, and ends with exit code 1 if there is anything:
  - undecided pixels, and pictures with proposals nobody confirmed (and how many of these another group proposes otherwise: the first to be confirmed decides them);
  - stray pixels: up to 12 of a section, cut off from the rest of it, that touch another one that could show them with no ink between, beside an outline as well as in the open. Between sections that blend, only those mostly surrounded by another or more than 5 pixels from the rest of their own. A wrong pixel with ink all round it is not found;
  - cells that two pictures label differently, with the two commands that write an `own`, one for each side, for when both are right. A command names every place where its picture shows its side of it, and leaves that picture as `view` shows it. A picture may show a cell twice and paint one place only. Then the other place may show the other picture's section, and the line says where: look at it as well. The other pictures that paint a side are named in brackets: the conflict stands until every picture of one side has its `own`;
  - jumps: pixels drawn alike in two pictures shown one after the other, and in different sections; and a section that shrinks or grows by more than two fifths between two pictures much alike;
  - fixes that paint nothing: a pixel, a run or a box without one pixel that the section can show. `set` says so at once;
  - fixes that lie wholly under an `own` of their picture that says something else: they do nothing, there or for the cell. Take out the one of the two that is not meant. `set` says so at once. A fix that says the same as the `own` over it may stay;
  - an `own` that paints nothing, and an `own` that says what the cell says there anyway: it is not needed, take it out. `set` says this at once too. An `own` that keeps the cell from being labelled two ways is not listed: one over another label of its own picture, say, or one on a pixel that other pictures still label two ways;
  - pictures written in another group's file than their own. Without a group, also a picture that is in no group or in two.
- `node sections.mjs build storm [OUT.sec]` writes the section file, and counts what is undecided or only proposed. Undecided pixels go in as `none`, proposals as they are. It also counts the pixels that lie under other cells in every sprite and so stay without a section; `--hidden` lists them, in the coordinates of each cell. The exceptions it counts are the parts of sprites that have labels apart from their cell's, because of an `own`.
- `node sections.mjs groups storm` makes `groups.json` again, after a change to the animations. It names the labelled pictures that are in another group then. Move the entry of each, by hand, into the file of its new group: nothing drops it from the old one, its labels hold meanwhile, and `seed`, `set` and `confirm` refuse the picture until it is moved.

## Labelling a group

1. `seed` the group, and `view` it.
2. Take the picture that came out best. Look at it at 12 to 16 times with `--borders`, a part at a time with `--crop`. Large mistakes are quickest as a `poly` or a `fill`, a pixel or a row as a `fix`; `--slots` shows which pixel is which.
3. `confirm` it, `seed` the group again and go on with the next picture. The pictures before and after it are the measure for where a border without an ink line runs.
4. `check` the group until it finds nothing. Look before writing `lone`, `steady` or `own`: most of what it lists is a leak. What `lone` is for: the far shoulder pad in picture 93, nine pixels between the collar and the arm.
5. Someone else looks at every picture in loud colours, along every border.

What goes wrong most:

- A colour leaking past the outline into the next section. The outline has gaps, and dark slots (7 and 8) stand in for ink.
- The cape's two sides mixed up where it folds.
- A strip of cape between the arm and the body, or between the legs, taken for suit.
- The trim's dark shades (slots c to f) left as skin, or a hand's as trim.
- A knee, ankle, elbow or streak that sits elsewhere than in the frame before.

## Storm's sections

- `suit-top`: the suit from the collar to the belt, and the sleeves down to the elbow.
- `shoulder-pads`: the white of both pads. The red emblem has no section.
- `forearms`: both sleeves from the elbow to the gold bracelet.
- `suit-legs`: from the belt to just below the knee.
- `boots`: from just below the knee to the ankle.
- `shoes`: the whole foot, from the ankle on.
  The boot tops have the pointed cut the user chose: a point at the front, just below the knee, falling away to both sides. The shoe's opening is a court shoe's: low over the instep, higher at the sides and the heel. One program gave it to every picture at once, from the straight lines in the labels of `v0.6.86.34.7`; a picture labelled later follows its neighbours.
- `cape-outside`: the side of the big cape away from her body, with every fold that turns it to view. Everything past the gold edge is the outside.
- `cape-lining`: the side of the big cape towards her body. It is what the gold edge closes in.
- `cape-trim`: the gold edge of the big cape with all its shades, slots a to f, the dark ones that the skin also uses included.
- `arm-outside`, `arm-lining`, `arm-trim`: the same three for the cape round her arms. The cape is fastened at the shoulders and at both wrists, so that each arm carries a loop of it between the pad and the bracelet.
  What hangs in that loop, behind, under and over the arm, belongs to these three, folds included, and the whole gold line round it is `arm-trim`.
  The big cape is the sheet behind her body and legs, or flying above or behind her, with its own long gold edge and its hem.
  An ink line or a gold line parts the two nearly everywhere, and a gold line that crosses in front of the sheet is the loop's. A strip between the arm and the body with a gold line of its own that goes on down to the hem is the big cape's.
  Where loop and sheet are one piece of cloth without a line, the border runs straight from the place where their gold edges meet to the nearest point of the arm, at the same place in the frames before and after.
  Pictures 92, 93 and 94 show it.
- `belt`: the gold belt, all its shades.
- `wristbands`: the gold bracelets, all their shades. The skin beside them has the same dark slots: it stays `none`.
- `earrings`: the gold at her ears.
- `suit-lining`: the gold lines on the chest and down the front, and the gold edge of the collar, along the jaw too.
- `pad-edges`: the gold edge of both shoulder pads.
- `hair-roots`, `hair-lengths`, `hair-tips`: three bands round the face. In picture 93, measured from the middle of the hairline and with the distance across counted as four fifths, the roots reach 9 pixels, the lengths 13.5, and the tips are the rest.
- `hair-streak`: one lock, about 3 pixels wide at the front hairline and thinner towards its end, swept back along the longest strands. It lies over the three bands.

The cloth sections may show slots 2 to 8, the hair 2 to 7, the gold ones a to f.
Slots 6 and 7 are dark strokes in the hair here and there: a stroke that hair closes in is hair. The soft edge between the hair and something else stays what it is.
The outline, the skin, the lips, the eyes and the red of the emblem have no section.
Where a part is drawn all in ink (slot 1), as the far shin and foot in the idle pictures, no section can colour it.
Picture 93 is the one the user approved: when in doubt, do as it does.

## The section file

Little endian:

| Bytes | What |
| --- | --- |
| 4 | `SEC1` |
| 1, 1, 1, 1 | character id; sections `n`; section colours `m` (at most 256 less 16 for each palette line that is a parent: 240 for Storm); 0 |
| 16 × n | each section's name, ASCII, zero filled |
| 2 × m | each section colour: section (1 to n), parent (palette line × 16 + slot) |
| 4 | cells `c` |
| 12 × c | each cell, by number: u16 number, u8 width / 8, u8 height / 8, u32 FNV-1a of its unpacked 4-bit bytes, u32 offset of its labels from the start of the file |
| 4 | exceptions `v` |
| 8 × v | each exception, by sprite and then by part: u16 sprite number, u16 part (its place in that sprite's list of parts in the character file, from 0), u32 offset of its labels from the start of the file |
| rest | labels: runs of (section, 0 for none; length 1 to 255), in the order of the unpacked cell's nibbles, low nibble first |

Cells without a section are left out, but for those that an exception is about. Cells with the same labels may share them.
An exception is a part of a sprite that shows a pixel its picture has by `own`, or a copy's pixel that follows another picture's `own`.
Its labels are those of the whole cell, with these pixels in place, and stand for the cell's when that part of that sprite is drawn.
The size and the hash are in the cell's row.
A part whose labels come out the same as its cell's has none, and equal labels are stored once, whether a cell's or an exception's.
