# Sprite tools: new poses from existing sprites

Three programs in `tools/c` make new sprites for a character and put them in the game's character file: out of the
sprites it has, or from pictures drawn by hand as PNG files. They were written for Morrigan's Diagonal Soul Fist (her
upper body turned 30 and 60 degrees), grew for the follow-up to Akuma's Gou Shoryuken (first six poses put together
from parts of several sprites, now hand-drawn pictures read from PNG files) and work for any character. Their options are listed in `tools/c/docs/cmd/sprite_export.md`, `tools/c/docs/cmd/sprite_import.md` and `tools/c/docs/cmd/char_dat_build.md`; this page is how to use them together.

| Program | What it does |
| --- | --- |
| `sprite_export` | Writes a character's sprites as PNGs or as text, lists the sprites of an animation, tries a turn on one sprite, and shows the sprites of a recipe |
| `sprite_import` | Adds the sprites a recipe describes to a `PLxx_DAT.BIN`, and checks the result |
| `char_dat_build` | Rebuilds a `PLxx_DAT.BIN` from `data/` and the character's recipe, writing only when it differs |

Build them with `C:\msys64\mingw32\bin` first on the PATH:
`cmake --build tools/c/build --target sprite_export sprite_import char_dat_build`.

## When new sprites are needed

The game can turn a whole sprite when it draws it (`rot[2]` of the work, `src/disp.c` and `src/sprite.c`;
`src/shl04_05.c` uses it), so a shot or a whole body that only has to point another way needs no new art. New sprites
are for a change of pose: one part of the body turned while the rest stays, or a pose the character does not have.

## The steps

1. **Find the sprites.** An animation is a group and a number (`Char_Special` is group 21; the routine's
   `pl_char_set( group, anim )` names it). This prints its rows (sprite, ticks, flags) and writes the pictures:

   ```
   sprite_export --dat ports/build-dist/disc/PL03_DAT.BIN --anim 21:0 --out OUT --scale 6 --grid 8
   ```

   The scaled copy has a grid numbered in source pixels and an orange cross at the sprite's origin. Sprites face left.

2. **Choose the part and the pivot** by reading coordinates off the grid. The part is a polygon in source pixels;
   `--poly-preview` draws it and the pivot on the picture without turning anything.

3. **Try the turn** on one sprite and look at it:

   ```
   sprite_export --dat ... --spr 578 --out OUT --scale 6 --grid 16 --angle -30 --rot-mode rotsprite \
     --pivot 68,47 --rotate-poly "0,0;112,0;112,28;90,28;86,32;80,32;78,34;78,47;62,47;57,45;0,45"
   ```

   - A positive angle is counter-clockwise on screen. The sprites face left, so a negative angle raises an arm.
   - `rotsprite` gives cleaner outlines than `nearest`. Neither blends colours, so the palette survives.
   - The canvas grows when the turned part leaves it; the tool prints the new size and how far the origin moved.

4. **Write the recipe**, one tracked file per character, `data/sprites/char_XX.txt`. Its header explains the format:
   `base_sprites` and `base_cells` (the counts of the original file), then one item per new sprite: a
   `sprite SOURCE ANGLE MODE PIVOT POLYGON` line (one part of one sprite turned, as in step 3), a `compose` block (a
   pose made in steps, see "Compose blocks" below) or an `image` line (a picture from a PNG file, see "Image items"). The new sprites are numbered from `base_sprites` on, in the order of
   the items, so add new items at the end: one put in the middle renumbers the ones after it.

5. **Build the file.** `char_dat_build --char XX` rebuilds `ports/build-dist/disc/PLxx_DAT.BIN`: parts 0 and 1 (cells
   and sprites) from the recipe, parts 5 to 8 (animations, boxes, hit data) from `data/`, the rest as it is. A second
   run says "up to date" and does not touch the file. `--check` only reports. To check a recipe on its own:

   ```
   sprite_import --dat PLxx_DAT.BIN --out NEW.BIN --recipe data/sprites/char_XX.txt --verify
   ```

   `--verify` compares every new sprite with the turned picture at three costume colours (the sprite of a compose
   block with the block made again from the input file, palette line and colour index per pixel), and every old sprite
   and every other part with the original file.

6. **Use the sprites.** An animation row in `data/char_XX.c` names a sprite by number. Copy the animation, put the new
   numbers in, add it to the group's table, and run `char_dat_build` again. The game reads animations from the disc
   file, not from the compiled `data/char_XX.c`, so the file must be rebuilt after every edit of either.
   `cmake --install` does it for every character outside Abyss, when the prefix has a `disc` folder.

7. **See it in the game.** A measurement run draws no frames; `MVC2_MEASURE_SHOT=1,130` with `MVC2_SHOT=1,2,...,130`
   saves every tick of the move as `shot_n.bmp` (`ports/docs/measuring.md`). Morrigan's Diagonal Soul Fist (`dsoul_init` in
   `src/s_pl03.c`, shot type 2 in `src/shl03_00.c`) is the worked example of a move that uses new sprites and turns its
   shot with `rot[2]`.

## Compose blocks: a pose in steps

A `compose` block makes one new sprite from a base sprite and a list of steps. The base is an original sprite or a sprite
an earlier item of the recipe makes, such as an `image` item (its number, `base_sprites` or more; the canvas is then that
item's own grid: for an `image` item, the PNG's pixel coordinates). The canvas starts as the base sprite's
picture and each step changes it, in order:

```
# 526: 005b with the striking arm raised over the head (the arm of 00a3)
compose 91
  erase 0,12;24,12;24,26;21,26;21,40;0,40 only=123456ef
  paste 163 0 nearest 21,39 0,0;21,0;21,13;26,19;26,40;0,40 19,39 behind only=123456ef
  row 12,37 06554
  row 15,38 6544
  row 15,39 06555
end
```

| Step | What it does |
| --- | --- |
| `turn ANGLE MODE PIVOT POLYGON` | Cuts the pixels inside the polygon out of the canvas, turns them around the pivot and draws them back |
| `move POLYGON DX,DY` | Cuts the pixels inside the polygon and draws them back `DX` to the right and `DY` down |
| `erase POLYGON` | Makes the pixels inside the polygon transparent |
| `paste SOURCE ANGLE MODE PIVOT POLYGON X,Y` | Takes the pixels inside the polygon of the sprite `SOURCE`, turns them around the pivot and draws them so that the pivot lands on the canvas point `X,Y` |
| `row X,Y CHARS` | Sets pixels by hand, one character per pixel from `X,Y` to the right: `.` leaves the pixel, `0` makes it transparent, `1` to `f` sets that colour index |
| `stripes PERIOD RESIDUES` | Makes transparent every pixel column whose x, modulo `PERIOD` (2 to 10), is one of the digits in `RESIDUES` (each below `PERIOD`): `stripes 5 0` takes out one column in five, `stripes 5 0123` four in five. Akuma's teleport after the Gou Shoryuken (sprites 541 to 545) is made with it, as the vertical-line version of Strider's Vajra vanish |
| `bank N` | The palette line the `row` steps after it write (at the start: the line most of the base sprite's pixels use) |
| `origin X,Y` | The new sprite's origin (at the start: the base sprite's) |

Words after a step change it:

- `behind` (`turn`, `move`, `paste`): the part is drawn only where the canvas is empty, so what is there stays in front.
- `only=DIGITS` (`turn`, `move`, `erase`, `paste`): only the pixels of those colour indices are taken; `only=123456ef`
  is Akuma's skin and gloves without his gi.
- `flip` (`paste`): the part is mirrored left to right around the pivot before it is turned.

The rules of the format:

- **Coordinates** are the pixels of the base sprite's picture, the numbers `sprite_export --grid` shows on it. They stay
  the same through the block: the canvas grows when a part leaves it, so a coordinate can be negative or past the
  picture's size. The polygon and pivot of a `paste` are pixels of the source sprite's picture.
- **`SOURCE` of a `paste`** is an original sprite, or a sprite an earlier item of the same recipe makes (its number,
  `base_sprites` or more; the polygon is then in that item's coordinates).
- **Angles and modes** are those of step 3: positive is counter-clockwise on screen, the mode is `nearest` or
  `rotsprite`. An angle of 0 with `nearest` copies the part as it is.
- **A polygon** selects the pixels whose centre is inside it, so `0,12;24,12;24,40;0,40` is the pixels 0 to 23 across
  and 12 to 39 down.
- **Every pixel keeps its palette line and colour index** in every step, so the new sprite follows every costume
  colour. The finished picture is cropped to its visible pixels.

To work on a block, show the recipe's sprites without building anything:

```
sprite_export --dat PL1E_DAT.BIN --recipe data/sprites/char_1e.txt --spr 526 --out OUT --scale 6 --grid 8 --codes
```

The scaled picture has its grid numbered in the block's coordinates. `--codes` writes `OUT/spr_020e.txt`, the picture
as text with one character per pixel (`.` transparent, a hex digit the colour index), which is where the characters of
a `row` step come from: copy the rows of the part to redraw, change the characters, and put `.` wherever a pixel stays.
`--codes` works with `--spr` on the original sprites too.

## Image items: a picture drawn by hand

An `image` line makes one new sprite from a PNG file:

```
image char_1e/misogi_dive.png 81,145 flip alt=char_1e/misogi_dive_alt.png
image char_1e/misogi_fx_4.png 80,149 bank=7 colors=A12610,D7410E,FF7010,FFA31A,FFD835,FFF38B,FFFDE8
```

`image FILE X,Y [flip] [bank=N] [colors=RRGGBB,...] [map=RRGGBB:I,...] [alt=MASK.png]`:

- **FILE** is relative to the folder of the recipe file (`data/sprites/`), so the pictures of Akuma are in
  `data/sprites/char_1e/`, one file per sprite.
- **X,Y** is the sprite's origin (the point the game puts at the character's position, his feet on the floor), in pixels
  of the PNG as drawn, before `flip`. Akuma's cells are 160x160 with the floor line at y 148 and his origin at 81,145:
  found by laying the stock stance on the art (the printed origin of `sprite_export` plus the offset of the
  sprite's top-left corner in the cell), so every frame of a set uses the same point.
- **flip** mirrors the picture left to right, and its origin with it (`160 - X`). The game's sprites face left.
- **Colours.** A pixel is fully transparent or fully opaque (a partly transparent one is an error). Each opaque pixel
  becomes a palette line and a colour index, the way the other items keep them, so the sprite follows every costume.
  The line is `bank=N` (default 0, the body). The colour index comes from, in this order: `map=` (a colour made index I,
  1 to f, by hand), `colors=` (the colour is the index of its place in the list, 1 first), and, when the item has no
  `colors=`, the first index 1 to f of line N that has exactly that colour at costume colour 0. A colour that maps to
  nothing stops the build with the file and the pixel (`pixel 83,62 has colour FFDDBB, which is not in ...`).
- **alt=MASK.png** is a picture of the same size; where it is opaque the pixel takes the highest index that has its colour
  instead of the lowest (see the next point). Where it is transparent, or without `alt=`, the lowest is taken.
- A line of a character can have one colour twice at costume 0 (Akuma's 111111, 661100 and 440000 each sit at two
  indices, 1 and c, 5 and e, 6 and f, that are the same colour only at costume 0: in the others 1 is black but c is a
  gi shade, 5 and 6 are skin but e and f are the gloves). The pixel's role decides which index is right, and the
  colour does not tell it, so the lower index is taken unless `alt=` says the higher one, pixel by pixel; `map=` chooses
  for the whole picture. Akuma's masks (`misogi_NAME_alt.png`, one for each body picture) are opaque where the higher
  index is meant. Look at every costume of a new sprite before keeping it.
- A line the character's data leaves empty can be filled by the game's code at run time: the recipe's `colors=` then only
  names the colours in the picture, the code writes the same colours into the line (Akuma's impact fire is bank 7 and
  `src/pls1e_05.c` writes its seven colours into his line 7 every frame).
- The picture is cropped to its visible pixels like every item, and the origin is moved with the crop.

`sprite_export --recipe` shows an image item like any other and `sprite_import --verify` reads it back from the output
file and compares the palette codes with the picture made again from the PNG (and the input file's palette).

## What was learned on Morrigan

- **Turn the upper body at the hip, not the arm at the shoulder.** Her shoulder is under her chin in the firing pose,
  so the raised arm covered her face. Everything above the waist turned around the hip keeps the arm, head and torso
  together and leaves a small seam at the waist. Wings and legs were left out of the polygon.
- **Turn only the frames where the pose is held.** Of the Soul Fist's nine sprites, the five from the swing to the end
  of the recovery were turned; the two wind-up sprites and the two that return to the stance were not.
- **One polygon and pivot serve several sprites** when the pose is the same and only shifted: shift the numbers by
  the difference between the origins.
- **Check the set as an animation.** Compose each frame on one canvas with its origin at the same point and play them
  with the rows' ticks (a tick is 1/60 s). With ImageMagick, per frame and then for the set:

  ```
  magick -size 140x145 xc:#bebebe spr_XXXX.png -geometry +$((40-OX))+$((135-OY)) -composite f00.png
  magick -delay 7 f00.png -delay 10 f01.png ... -loop 0 -filter point -resize 400% out.gif
  ```

## What was learned on Akuma

The follow-up to the Gou Shoryuken is 16 `image` items and five compose blocks: the body (sprites 525 to 532: coil,
turn, pitch, dive, legs, knees, kneel, lift, in `Char_Special` 29 to 33), the eight pictures of the impact fire (533 to
540) and the teleport's vanish and reappear (541 to 545, `stripes` over the stock 241 and over the coil). The poses of
the uppercut and of the return to the stance are the game's own sprites.

- **Look at which way the art faces.** The hand-drawn pictures face right and the game's sprites face left, so every
  body item has `flip`.
- **Set the origin from a stock sprite, not from the art's floor line.** The stock stance (69 and 78) has its feet 4
  pixels below its origin, so the art's bottom row (y 148) is put there: origin 81,145 in every body cell, with the x
  one pixel right of the middle as the stock stance has it. The fist of the dive is then at the origin, so the dive
  can aim the origin at the opponent and the fire is set at the origin.
- **A mask per picture** (`alt=`) says where the higher of two equal colours is meant (see "Image items"). Look at every
  costume of a new sprite before keeping it.
- **A move drawn as a fist straight down must come from above, and the strike must be seen.** The dive picture is 126
  dots tall and a fighter about 100, so the two share the screen only when he is close over them and they are not near
  its top: 22P cuts the opponent's launch short when the vanish starts (`fu_cut_launch`, `src/s_pl1e.c`), and
  `fu_over` still puts him over them if the stage's top kept him low.
- **The lessons below are from the first six poses of the follow-up, made with compose blocks** from stock sprites
  before the hand-drawn art replaced them; they hold for any pose made that way.
- **Start from the hand-drawn sprite closest to the pose** and change as little as possible. The six sprites of the
  follow-up were each one stock sprite with one limb changed; a pose glued from the upper half of one sprite and the
  lower half of another showed its seam at the waist.
- **Swap a limb under the clothes.** `erase` the old arm with `only=` its skin and glove colours, then `paste` the new
  one `behind` with the same filter: the torn sleeve that hung over the old arm stays in front of the new one and hides
  the joint.
- **Finish the joint by hand.** A cut or a turn leaves a ragged edge and single holes where the part met the body. A few
  `row` steps redraw the outline (a dark skin index) and fill the holes.
- **A small part turned needs its outline redrawn; a whole sprite turned mostly does not.** The pitched dive is the
  whole pose turned 20 degrees with `rotsprite` and no hand work after the turn.
- **Check which arm it is.** The sprites face left and the body turns between sprites: the arm on the right of a back
  view is the arm on the left of the front view that follows.
- **A sprite drawn for the air has its origin below the feet.** Give it an `origin` at the feet when it is used on the
  ground.

## Limits

- A cell has one 16-colour palette line. The importer keeps each pixel's line and index, so a new sprite follows every
  costume colour, and it cuts one layer per line.
- New cells are 8, 16 or 32 dot squares, one tile each. Everything on screen shares 384 tiles a frame
  (`src/sprite.c`); Morrigan's new sprites use 9 to 13 tiles each and Akuma's follow-up body pictures 8 to 10 and his fire pictures 3 to 13.
- The character file must stay under 0x140000 bytes (the game's buffer ends at 0x145000, `include/load.h`). Each new
  sprite of Morrigan's or Akuma's size costs about 2 KB.
- Hit boxes do not turn with a sprite: they come from the animation row.
- The disc files are not in git. A stock file is hard-linked to a pristine copy; the tools replace the file through a
  temporary file, which leaves the pristine copy as it was.
