# Palette sections: more parts of a fighter with colours of their own

Agreed with the user on 2026-12-22 from the mockup of Storm's cape picture (sprite 93). Status: approved by the user on 2026-12-22 ("go"). Storm is done (2026-12-24): her sprites, her painting and the drawing in the PC port. The other fighters are paused until the user says so.

Words used here: a **slot** is one of the 16 colours of a palette line. A **section** is a part of the fighter with colours of its own (the cape's outside, the boots). A section's colour has a **parent**: the slot of the game's own palette that it copies until someone edits it. A **cell** is one of the rectangles of pixels a sprite is put together from; many sprites share a cell. A **picture** is a sprite as it is seen, all its cells together.

## Why

The palette editor comes next (after the RL AI V3), and the user wants it to "go wild": Storm's hair, suit and cape share the same few greys today, so no palette can give her a red cape over a black suit. The character paintings will follow the same colours, on the character select screen and in the game when a hyper calls on a portrait, so sprite and painting need the same sections.

## Goals

1. Storm has these 21 sections, in every one of her pictures that shows them (13 at first; the user asked for the gold pieces and the cape round the arms on 2026-12-22):
   - **Outfit:** suit top, shoulder pads, forearms (elbow to the gold bracelet, both arms), suit legs, boots (just below the knee to the ankle), shoes (the whole foot). The boot tops rise to a point over the knee and the shoes open low in front like a pump: the pointed cut, which the user chose out of four.
   - **Gold:** belt, wristbands, earrings, suit lining (the gold lines on the chest and along the collar), pad edges.
   - **Cape:** outside, lining, trim (the gold edge with its shades).
   - **Cape round the arms:** arm outside, arm lining, arm trim: the loops from the shoulder pads to the wrists, apart from the big cape.
   - **Hair:** roots, lengths, tips, and a streak from the front hairline sweeping back along the longest strands.
2. Until a section is edited she looks exactly as she does today, pixel for pixel, in all six colours.
3. Hit flashes, burns, shocks, her lightning glow and the hyper's darkening still take her whole body, edited or not.
4. Her painting's maps carry the same sections.
5. Other fighters follow with the same tools. The user named the next ones: Sabretooth, Juggernaut and Zangief (whose shoes share the colours of his trunks today). Then the rest, Thanos, B.B. Hood, Mega Man, Ruby Heart and Roll included.

## Not in this work

- The palette editor, its files, and sending a player's palette to an online opponent. Until then a test file gives the sections colours.
- The character select remake, and drawing the paintings in the game.
- The console builds: they keep today's sprites and colours. The PSP and 3DS ports too.
- Abyss (character ids `18`, `19`, `1a`).

## What must never happen

- A change to how an unedited fighter looks, on any of the three renderers or with any of the texture filters.
- A colour leaking past the drawn outline into the section next to it. This is what the user checks first.
- A streak, a boot top or an elbow line that jumps between frames of one animation.
- A change to the game's own memory, its save states or what online play compares.

## How it works today

- A fighter has eight palette lines of 16 colours (`col_no_tbl`, `src/pl_data_tbl.c`). Storm uses lines 0 to 3; her body is line 0.
- `sprite_tex_set` (`src/sprite.c`) unpacks each cell of a sprite (4 bits a pixel) and loads it as textures of 8, 16 or 32 pixels, at most 0x180 for everything in a frame. The port runs it through `ports/port/game/sprite_host.c`.
- `pl_color_set`, `pl_color_trans` and `ef_color_set` (`src/pl_char.c`) write the lines into `col_work`; `src/sprite.c` sends the changed ones each frame (halved while the hyper darkens the fight). The port keeps them in `pal_work` and draws with `rd_palette`, 1024 colours (`ports/port/nl/nl_tex.c`).
- The port's three renderers already draw pictures of 256 colours (`RD_PAL8`).
- Storm: 1174 sprites, 784 with her body, 573 different ones, made of 2788 body cells.

## Approaches considered

1. **Wider pictures on the PC port (chosen).** The sprite data stays as it is. A file per fighter says which section each pixel of each cell belongs to, and the port draws those cells with 256 colours instead of 16. No more tiles, no more of the game's memory. Limit: the console builds don't get it.
2. **Sprites cut in layers, one per section.** Would work on every build, but a sprite needs more tiles of the 0x180 and its file more memory, and Storm's has 87 KB left before the place her animations unpack to.
3. **Recolour by position at draw time** (what is left of this line is cape). No labelling, but it leaks: the first mockups did this, and the user found every leak.

## Design

### The section file

`assets/sections/pl2a.sec`, made from the sources next to it (`assets/sections/storm/`), installed as `sections/PL2A.SEC` beside the exe. It holds the sections' names, the list of section colours (which section, which parent slot; at most 240 for a fighter whose body is on one palette line, 16 fewer for each further line), and for each labelled cell its number, its size, a hash of its pixels, and one section number a pixel. A picture with pixels of its own has its own labels for that cell, found by sprite and by place in the sprite's list of cells. A cell whose pixels don't match the hash (a changed disc) is drawn as today. A missing file is not an error: that fighter is drawn as today.

A section holds a copy of every slot it may show, not only of the ones in one picture: cloth 2 to 8, gold 10 to 15, hair 2 to 7. Storm's 21 sections take 136 colours. The outline (slot 1), the skin, the eyes and the emblem's red stay on line 0, as today.

### Drawing

- `rd_palette` grows from 1024 to 4096 colours. Each of the six places a fighter can have gets a block of 256 after the game's 1024: first the lines its section file is about (one for Storm, of its eight), then its section colours.
- `sprite_host.c` gives a labelled cell to the port as a 256-colour texture whose pixels point into the block of the fighter that owns the palette lines the sprite asks for. A sprite drawn with any other lines (an afterimage) is drawn as today.
- The section colours are worked out again whenever the palette is sent, from the game's lines alone, so a rollback or a loaded state needs nothing new:
  - a section nobody edited takes its parent's colour as it is now;
  - an edited one takes its own colour while its parent has the fighter's normal colour, its own colour halved while the parent's line is the normal one halved (the hyper's darkening), and the parent's colour in every other case (a flash, a burn, the lightning).

### Colours to try it with

`MVC2_SECTION_COLOURS=FILE` reads a text file, one line a section: the character id, the colour (0 to 5, or `*`), the section's name, then its colours from light to dark. It is for the tests and for looking at the result; the palette editor will replace it.

### Labelling the pictures

- The source is a file per picture group (an animation, or neighbouring ones), with the sections written on the picture as a person sees it. The compiler turns pictures into cells. A cell seen in several pictures must get the same labels from all of them: a disagreement stops the compiler and is listed. The game reuses small cells, though, and now and then one pixel really is two things: the gold end of the cape's edge in picture 92 is the end of the shoulder pad's gold in picture 122. Where both pictures are right, one of them keeps the pixel as its own (`own` in the source).
- A picture is labelled along the drawn outlines, the way the final mockup was.
- Checks by program: no pixel left without a decision, no stray pixel of one section inside another, no section on a slot it has no colour for, and a list of the pixels whose section changes between neighbouring frames more than the drawing moved.
- Checks by eye: every picture enlarged in loud colours, by someone other than its author, and every animation played.

### The painting

Storm's V2 full-painting map gets the same 21 sections. The map's slots are 1 to 15; the section colours come from 16 on, the same numbers the sprite's pixels have, so one palette colours both. The painting's look in the six game palettes stays what it is now.

## How it is proven

An end-to-end run of the port with Storm on screen, on each renderer:
1. shots with the section file are the same as shots without it, pixel for pixel, in all six colours, through an idle, a jump, an attack, a hit, a burn, a hyper and a mirror match;
2. with a test colour for one section, only that section's pixels change, and none of them during a flash or burn;
3. a run with rollbacks draws what a run without them draws.

## Order

1. The port draws sections (palette, file, test colours), proven with the mockup's picture.
2. The labelling tools, then Storm's standing and walking pictures. The user sees them move.
3. The rest of Storm's pictures, group by group.
4. Storm's painting.
5. Paused after Storm (the user, 2026-12-23: "after storm, pause everything"); when the user resumes: Sabretooth, Juggernaut, Zangief, then the others. Each fighter's list of sections goes to the user with a mockup first.
