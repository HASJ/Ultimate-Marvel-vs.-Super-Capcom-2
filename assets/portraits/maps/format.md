# Portrait palette maps

Open preview.html in a browser to compare the three busts with the idle sprites.
Select a portrait to edit its palette temporarily and save a transparent PNG.
The PNG includes just the portrait. The idle sprite and backdrop are for comparison.
The six stock previews per fighter are also in renders, numbered from 1 to 6 in DAT order.
The viewer is offline. It never writes to the game.

## V2 color maps

`v2/roster.json` lists the V2 maps in the order they were saved, starting with Magneto.
Each entry has a source JSON and compiled LUT in `v2/`.
These are snapshots. The compiler and viewer still use the working maps in this directory.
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
