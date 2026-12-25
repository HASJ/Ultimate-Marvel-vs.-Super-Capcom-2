# Portrait palette maps

Open preview.html in a browser to compare the three busts with the idle sprites.
Select a portrait to edit its palette temporarily and save a transparent PNG.
The PNG includes just the portrait. The idle sprite and backdrop are for comparison.
The six stock previews per fighter are also in renders, numbered from 1 to 6 in DAT order.
The viewer is offline. It never writes to the game.

## V2 color maps

`v2/roster.json` lists the V2 maps in the order they were saved, starting with Magneto.
Each entry has a source JSON and compiled LUT in `v2/`.
compile.mjs and preview.html still use the bust maps in this directory.
Magneto's first pass is preserved in Git at `v0.6.86.19.0`.

## Mapping

Each JSON file names the fighter ID in hex, the idle sprite in decimal and a square crop [left, top, side] in the original 1280 by 1162 PNG.
Polygon vertices are in original image coordinates, starting at the top left.
The last matching region wins. The base material covers the remainder.
Each material gives RGB weights for measuring the source tone, then pairs of [tone, palette slot] written as a flat list.
For example, a tone halfway between the stops for slots 4 and 5 gets equal parts of their colours.
The curves are artistic choices based on the idle sprites. They preserve ink and hatching even where the painting and sprite use different shades.
Morrigan's irises follow her hair. Captain Commando's deepest skin shadow shares gold slot 14 with his sprite.
Changing shared shades can affect more than one feature.

## Seeded maps

A JSON file with `seeds` is a seeded map, compiled by seeded.mjs instead of the polygon code.
It names the fighter, the idle sprite and the crop as above, plus `ink` (the slot every part darkens to, unless a part gives its own), `parts` and `seeds`.
Each part gives `ramp`, its palette slots from dark to light as the idle sprite uses them, and may give `ink`, `weights` (three channel weights for the tone), `curve` (a fixed [tone, slot, ...] list) or `inkShare` (the darkest fraction of its pixels that goes to the ink slot, 0.04 by default).
Each seed is [part, "x,y x,y ..."], a stroke in original image coordinates.
Optional `regions` use the same coordinates for polygon vertices to correct boundaries after the strokes grow.
The last matching region wins. Use a null part to keep the grown labels inside a cutout.
Every opaque pixel takes the part of the stroke it reaches most cheaply: a step costs 1, plus 30 times the OKLab colour change, plus 120 times how far its hue lies from the stroke's own colour beyond 0.025 (weighted by the pixel's chroma), so parts stop at ink outlines and colour edges.
A part's tone weights are its colours' first principal component, unless given.
Its curve puts the ink slot at the darkest pixels and spreads the ramp's slots over the rest in the proportions the idle sprite uses them, each at least a twentieth.
`tune` can override the edge, hue and tolerance costs for one fighter.
Magneto, Captain Commando and Morrigan use polygon maps.
Magneto uses slot 1 for near-black hatching above the black anchor, slots 11 through 15 for the helmet trim and cape, and the skin ramp for the exposed neck and reflected light under the arm.

## Full-art maps

The maps in `full/` and `v2/` cover the whole painting, not just the bust (the user, 2026-12-21).
`full/` holds the first pass and `v2/` the second, detailed pass; `v2/roster.json` lists the fighters whose second pass is done, in the order they were saved.
`node full.mjs SCRATCH full|v2|shout NAME[,NAME] [--check[=PIXELS] [--bust]]` builds them; the paintings and sprite codes it decodes and the layers it draws stay in SCRATCH/look.
Only the V2 LUTs are kept in Git: `full/*.lut` is rebuilt from the JSON.

The JSON is a seeded map with these differences:

- `crop` is the painting's own box, [left, top, width, height]. `bust` is the square the cut-in portrait takes from it.
- `regions` are laid in order and the last one that covers a pixel wins. A traced edge does not have to be exact: the strip `snap` pixels wide on each side of it (5 by default; a third element `{"snap": 2}` sets one region's own, 0 keeps the line as drawn) is grown again from both sides, so the edge settles on the ink line or colour edge nearby. Where the paint has no edge the drawn line stands.
- A part may give `share`, the weight of each ramp slot, in place of the sprite's own proportions. A measured curve keeps its stops at least 16 tones apart.
- `smooth` is the tone range evened out against the paper's grain (9 by default, 0 for none).
- `inner` names an approved bust map in this directory, copied in byte for byte. `redo` lists polygons of that bust that take the full map's pixels instead. `innerParts` renames the bust's parts to this map's. `redoFringe` lets the outline clean-up below change the bust's silhouette too (V2 only).
- `pins` are laid last and exactly as drawn, for small corrections: [part, path], where the path is a polygon, or a single pixel "x,y", or a one-pixel line "x,y x,y". Nothing below changes a pinned pixel, and a pin never moves the edges beside it, which a region with `snap` 0 can do.

Four clean-ups run on every map after its parts are laid:

- The ink line between two parts. A pixel on the far slope of the line, with the ink between it and its own part, goes to the part on its side, so the border lies on the ink. It must run on in that part's colour and touch it on three sides or corners. Regions with `snap` 0 and pins are left alone, and `"tidy": 0` turns it off with the next one.
- Leaks. A pixel on the border of two parts goes to the other part when its colour is much more usual there and it runs on from that part's paint with no ink between; a scrap of 12 pixels or less, cut off from its own part, joins the part it looks like. Regions with `snap` 0 and pins are left alone. `tidy` is the size of a scrap; 0 turns all of it off.
- The scan's fringe. The paintings carry a light, orange fringe, 1 to 3 pixels wide, outside the ink outline. It takes the tone of the outline beside it, so the silhouette ends in ink. Parts under 1000 pixels (an eye on the silhouette) are left alone, and so is a part with `"fringe": false` (a glow or flame with no outline of its own). `"fringe": false` on the map turns it off. A gap in the outline is closed too: a pixel darker than the paint inside it, with ink on both sides of it along the edge and none beside it. A thicker scrap of the fringe is not recognised: pin it to a part whose only slot is the ink's.
- Fading. Where the painting fades out over many pixels (Silver Samurai's sword and foot), the tone is measured from the colour alone.

`--check` prints two lists with coordinates: patches of 14 pixels or more whose paint looks like a neighbouring part's (the usual sign of a leak), and small separate pieces of a part (specks, or real details such as an eye). `--check=5` lists patches from 5 pixels up. Patches inside an approved bust are only counted, unless `--bust` is given.
Not every line is a fault: reflected light, blush and shared colours show up too. Each one has to be looked at.

tools/look.py draws the sheets: `study NAME OUT.png` (the painting on a grid, the sprite, each slot in magenta, the palettes), `proof DIR NAME OUT.png` (the whole figure in six colours beside the sprite), `zoom DIR NAME OUT.png X,Y,W,H COLOUR` (one area: the painting on a grid, the part outlines, the parts in flat hues, one colour; more `OUT.png X,Y,W,H COLOUR` groups draw more areas in the same run) and `tiles DIR NAME PREFIX COLOUR` (the whole figure in overlapping zooms). At most two runs draw at the same time on the PC, so agents working side by side take turns.

`node preview.mjs full|v2 SCRATCH` writes preview.html in that folder, a viewer of every fighter built so far: the painting and the six colours beside the sprite, the bust alone, palette editing and PNG export. It is not kept in Git.

### Mapping one fighter

Ryu (`full/ryu.json`) is the worked example.

1. Read the study sheet. Decide which slots each body part of the sprite uses, dark to light, from the magenta thumbnails and the pixel counts. Every part of the painting takes the slots of the same part of the sprite. A detail the sprite lacks takes the slots of the nearest thing it does have.
2. Put a broad region over every large area first, then the smaller things that lie on top of it, in painting order: body, clothes, belts and straps, gloves, hair, face, eyes, teeth, buckles, emblems. Trace along the ink lines. Do not lean on seeds alone: they run through any gap in the ink.
3. Build with `--check`, look at the proof, then zoom into every area at a colour whose parts contrast strongly, and fix what is wrong.
4. Repeat until a full round of zooms shows nothing to fix.

What has gone wrong before, and must be looked for on every fighter:

- One part's colour leaking over the ink into its neighbour: hair and forehead, cap and hair, chin and collar, braid and suit, glove and arm, belt and skirt, strap and chest, thigh and leotard.
- Small things missed: eye whites, irises, brows, teeth, lips, nails, buckles, studs, emblem lettering, trim, the inside of a sleeve or cape, a second glove or strap partly hidden, hair seen behind the neck.
- Eyes: the white takes the sprite's white slot, the iris and pupil stay dark or take the iris slots. An iris must never come out white.
- A part in the wrong slots: compare every part with the sprite in all six colours, not only in colour 1, since two slots can look alike in one colour and differ in another.
- Flat black or flat bright areas: a dark part (black belt, black suit) must keep its folds. Give it slot 0 as ink and spread its own slots, or blend a little towards the next lighter slot the sprite uses beside it.
- Shading turned around: the ramp must run from the darkest slot to the lightest in all six colours, or at least in most of them.

## The shouting drawings

`../shout` maps the full-figure drawings the game cuts its hyper cut-ins from, with the same method and the same slots as the paintings: a part takes the slots its approved map in `v2/` gives it.
`../shout/art/NAME.png` is the drawing without the light and the paper, at the source's own size, with plain alpha. It is not in Git: `clean.py` makes it from the sources (`SHOUT_SOURCES`; the folder is at the top of the script).

`uv run --with numpy,scipy,pillow,opencv-python-headless ../shout/clean.py [NAME ...] [--sheets DIR] [--spots]` makes all of them, or the named ones. `--sheets` adds contact sheets on a dark and on a mid ground and before and after. `--measure` compares the six drawings that also exist without the light.
Each drawing on its paper with the light off stays in `SHOUT_SCRATCH/unlit`; delete it there after a change to `light` in `clean/NAME.json` or to `light.py`.

How the light comes off (`light.py`):

- It is one flat orange (246, 146, 37 over black) laid on with the blend "screen": full on the left, then falling along one straight, slightly tilted band, always along the same curve, to nothing. No part of a figure has a light of its own; what looks like an arm lit further in is the tilt.
- So a drawing's light is four numbers, kept in `clean/NAME.json` as `light`: the angle, where the fall begins and ends along it, and the most red it gives. Along the fall the darkest ink shows the light alone, which gives the numbers to about two pixels; without `light` they are searched for again.
- Under the full light only 9 of 255 steps of red are left. The red takes the shape of the green and blue around it and keeps of its own what stands out of the noise, so a small patch that differs from its surroundings in red alone may be off.
- Cyclops, Doctor Doom, Guile, Hayato, Hulk and Jill use their real unlit files. Those are CMYK without a profile (Doom's is mirrored); the conversion is learned from the places the light does not reach. Cable's unlit file is a different drawing, so his light is taken off like the others'.

How the paper goes (`clean.py`): what the paper's colour reaches from outside is paper, gaps in the ink under 8 pixels hold it back, and a pale wash of paint is told from it by its pinker tint. The outer slope of the outline takes the ink's colour and its cover as alpha.
`clean/NAME.json` holds what one drawing needs: `holes` (a point in each enclosed hole; `--spots` lists the candidates), `keep` and `drop` (polygons that are figure or paper), `hold` (a polygon close around a thin pale stroke that the clean-ups take for stain or dust, or around pale paint they bite), `walls` (lines the paper does not cross), `deep` (how far it goes into narrow nooks), `gap`, `tint`, `pink`.

`node full.mjs SCRATCH shout NAME --check` builds `../shout/NAME.lut` from `../shout/NAME.json`. tools/look.py takes `shout` as DIR in `proof`, `zoom` and `tiles`, and `study shout NAME OUT.png` draws the study sheet; it reads the scratch folder from PORTRAIT_SCRATCH.
Differences from a full-art map:

- Coordinates are the drawing's own. `crop` may be left out: it is then the whole drawing.
- The drawings are about twice as large as the paintings, so every distance tuned on the paintings is doubled and every count of pixels taken four times: the stroke's radius (6), `snap` (10), `tidy` (48), the strip around a traced edge, the reach of the grain, fringe and ink-line clean-ups, `--check` (56), and the cost of a step in the growth is halved. `"scale"` in the JSON (a whole number, 2 by default) changes that for one drawing. A `snap`, `radius`, `tidy` or pin written in the JSON is in the drawing's pixels as it stands.
- The alpha is plain cover, so the tone of an edge pixel is measured from its colour alone.
- There is no approved bust, so no `inner`.

### Fixed colours

Most palettes have no red that stays red in all six colours, and a shouting mouth needs one.
So six slots of a map, 240 to 245, are not the palette's: `fixed.json` gives their colours (RGB, a hex digit each), the same for every fighter and every colour. 240 is the dark of a throat, 241 the mouth, 242 the light on a tongue; 243 to 245 are teeth, from their shade to their light.
A part uses them in its `ramp` and its `curve` like any slot, and must have a `curve` of its own, for example `[24, 1, 62, 240, 118, 241, 190, 242]` (`mouth` in `../shout/wolverine.json`).
240 to 242 are for the inside of a mouth, a tongue and gums, and only where the approved painting's slots for them, or any others of the palette, do not read as red or pink in all six colours. Lips, eyes and clothes never take a fixed colour.
Teeth take 243 to 245 only where the user asked for it, in a part of their own (`teeth` in `../shout/m_bison.json`: his palette has no white of its own, and they were blue in one colour and gold in another, with his armour).

## Sections

A fighter whose sprites have palette sections (`assets/sections/format.md`) has them on its painting too.
`v2/NAME.sections.json` says which section each pixel of the painting belongs to, and sections.mjs makes `v2/NAME.sections.lut` from it and the approved `v2/NAME.lut`.
The new file has the size and the form of the map (see "Reading a map"), but a slot that the pixel's section may show is written as that section colour's number, from 16 on: the number the sprites' pixels have.
So one palette colours the sprite and the painting. A slot the section may not show (the ink above all) stays the plain slot, and the weight and the alpha are the map's.

`node sections.mjs SCRATCH NAME [--check] [--sheet OUT.png X,Y,W,H|all ZOOM LOOK[+LOOK...]]...` builds it in about three seconds.
The sections and their colours' numbers come from `assets/sections`, never from a copy here.
Each build puts every section colour back to its parent's slot and compares the result with the approved map, byte for byte. If one byte differs it writes nothing and names the pixel.
After a change to the approved map, or to the sections' names, order or slots, build the layer again.

The JSON has a list of `kinds`. A kind names the `parts` of the approved map it covers (cloth, hair, gold) and has the shapes of their sections. Parts that no kind names (skin, eyes, lips, emblem) have no section.
What is drawn in one kind never touches the others: a cloth polygon may run over a gold line, and a gold one over the cloth beside it.
Coordinates are those of the original painting. In each kind:

- `regions`: `[section, polygon, {"snap": 3}]`, laid in order, the last one wins. Edges settle on the ink line nearby, as in "Full-art maps", with the same `snap` (5 by default, 0 keeps the edge as drawn). `none` is a section too.
- `cuts`: `[section, from, polygon]`, for a border that the painting does not show. A cut turns the pixels of the section `from` inside its polygon into the new section, exactly as drawn. So a boot is cut out of the leg by its top edge, and the outline of the leg stays where the leg has it.
- `{"curve": true}` on a region or a cut draws a smooth line through its points. A point written twice is a corner.
- `pins`: `[section, path]`, laid last and exactly as drawn: a polygon, a single pixel `x,y`, or a one-pixel line.
- `tidy`: scraps of up to so many pixels (40 by default) that are cut off from the rest of their section join the one they touch most, and pixels on the far slope of an ink line go to their side. 0 turns both off.

`--check` lists, with coordinates: cloth, hair and gold that no region covers, and what a region says has no section; scraps of a section cut off from the rest; pixels in a section that has no colour for them, such as gold in a cloth section or cloth in a gold one; and gold without a section.
Not every line is a fault: the far earring, the tip of a lock beyond the outline or a strip of cape between two lines is a small piece of its own.
A dark speck on a gold line or at the end of a lock, where the map has a cloth slot, is listed as having no colour: it keeps the game's own colour in an edit.

`--sheet` draws the painting or an area of it, one panel for each LOOK beside the other: `art` (on a grid of the original's coordinates), `lines` (the borders over the painting), `loud` (each section in its loud colour, with borders), `colour=N` (the game's colour 0 to 5) and `edit=FILE` (a file of `MVC2_SECTION_COLOURS` over colour 0, as the sprites' `view.mjs` reads it).
Go along every border at 4 to 6 times, in `loud` first and then in a wild `edit`: a leak that the loud colours hide shows there.

Storm (`v2/storm.sections.json`) is the worked example. Where her sections begin and end is in `assets/sections/format.md`; the painting adds:

- The wristband is the gold cuff the approved map has at her near hand. The far hand shows none.
- The gold line behind her near shoulder that ends at the top of the arm's loop is the big cape's, with the lining under it and the outside above it, as on her far side. The light strip between that lining and the loop's own gold is the loop's outside.
- The bands of the hair end on strands, at about 75 pixels from the hairline and about 165, measured along them. The streak is the lower half of the long lock over the forehead, to its curled tip.

## Checking a map

`node compile.mjs SCRATCH name,name` rebuilds only those fighters and leaves preview.html; for a seeded map it also writes SCRATCH/name.parts (one byte per crop pixel: 1 + the part's index, 0 for none) and SCRATCH/name.parts.json (the parts and the weights and curves they got).
A file is written only when its bytes change, and a refused open (another program holding the file) is retried for five seconds.
tools/study.py NAME OUT.png draws the art on a grid in image coordinates, the idle sprite in all six colours, each used slot highlighted on the sprite, and the palette with the sprite's count of each slot.
tools/proof.py NAME[,NAME] OUT.png draws, per fighter, the art, the parts with their strokes and the portrait in all six colours, with the part ramps and the idle sprite in the same six colours under them.
Both read the sprite exports that compile.mjs writes to SCRATCH/ID_codes (proof.py) or the older ones in the roster scratch folder (study.py; see the paths at the top of each).

## Reading a map

Each .lut is headerless, side by side pixels in row-major order, top row first.
The four bytes at 4 * (y * side + x) are the low slot, high slot, weight and alpha.
For each RGB channel use round(((255 - weight) * low + weight * high) / 255).
Use the map alpha as straight alpha, independent of the palette. Zero coverage means transparent.
Slot 0 is the black ink anchor for these maps. Slots 1 through 15 use the first palette line for the selected fighter colour.
The six palettes begin at the third little-endian offset in PLxx_DAT.BIN, with 256 bytes between sets.
Each entry is little-endian ARGB4444, with RGB nibbles expanded by multiplying by 17.
The game loads eight lines per colour (`pl_data_set`, `src/am_load.c`).
Use current palette values for both slots. Recolour before downsampling so the renderer never interpolates indices.

## Rebuilding

From this directory, run `node compile.mjs J:/path/to/existing/scratch` with a dedicated scratch folder.
The compiler reads the PNGs one directory up and the character archives in ports/build-dist/disc.
It uses ImageMagick 7 for RGBA input and tools/c/build/sprite_export.exe for the idle pose codes.
It writes the LUT of every fighter in roster.json and builds preview.html from viewer.html. The scratch folder receives the sprite exports.
The saved PNGs and verification report describe the checked run and are separate from compilation.
