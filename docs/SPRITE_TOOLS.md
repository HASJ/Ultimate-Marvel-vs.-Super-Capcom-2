# Sprite tools: new poses from existing sprites

Three programs in `tools/c` make new sprites for a character out of the ones it has, and put them in the game's
character file. They were written for Morrigan's Diagonal Soul Fist (her upper body turned 30 and 60 degrees), grew
for the follow-up to Akuma's Gou Shoryuken (six poses put together from parts of several sprites and finished by
hand) and work for any character. Their options are listed in `tools/c/README.md`; this page is how to use them together.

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
   `sprite SOURCE ANGLE MODE PIVOT POLYGON` line (one part of one sprite turned, as in step 3) or a `compose` block (a
   pose made in steps, see "Compose blocks" below). The new sprites are numbered from `base_sprites` on, in the order of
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
   `cmake --install` does it for every character that has a recipe, when the prefix has a `disc` folder.

7. **See it in the game.** A measurement run draws no frames; `MVC2_MEASURE_SHOT=1,130` with `MVC2_SHOT=1,2,...,130`
   saves every tick of the move as `shot_n.bmp` (`ports/README.md`). Morrigan's Diagonal Soul Fist (`dsoul_init` in
   `src/s_pl03.c`, shot type 2 in `src/shl03_00.c`) is the worked example of a move that uses new sprites and turns its
   shot with `rot[2]`.

## Compose blocks: a pose in steps

A `compose` block makes one new sprite from a base sprite and a list of steps. The canvas starts as the base sprite's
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

- **Start from the hand-drawn sprite closest to the pose** and change as little as possible. The six sprites of the
  follow-up are each one stock sprite with one limb changed; a pose glued from the upper half of one sprite and the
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
  (`src/sprite.c`); Morrigan's new sprites use 9 to 13 tiles each and Akuma's 7 to 9, fewer than their sources.
- The character file must stay under 0x140000 bytes (the game's buffer ends at 0x145000, `include/load.h`). Each new
  sprite of Morrigan's or Akuma's size costs about 2 KB.
- Hit boxes do not turn with a sprite: they come from the animation row.
- The disc files are not in git. A stock file is hard-linked to a pristine copy; the tools replace the file through a
  temporary file, which leaves the pristine copy as it was.
