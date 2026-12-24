# The paintings in the hyper cut-in, the tag freeze and the team hyper

Bead `mvc2-naomi-dc-jrzs`. The user, 2026-12-24: "now we have to integrate the palette/art sync into the game". Shown a mockup in a game frame, they chose look A (the painting in the player's colours over the game's own orange glow, in the arrow-shaped panel) and "Yes, all of them": the hyper, the tag freeze and the team hyper's small pictures.

Status: built and checked on `feat/cutin-paintings` (2026-12-24); it goes into main when the user has seen the 56 pictures. The game's own shouting drawings replace the paintings in the hyper later, fighter by fighter (bead `mvc2-naomi-dc-gdyy`).

## What the player sees

- In each of the three places the picture is the fighter's approved painting (`assets/portraits/maps/v2`) in the colours that fighter is wearing, over the game's glow. Two players with the same fighter in different colours each see their own, also when both pictures are up at once.
- Place, size, movement, timing, fading, mirroring for player 1 and everything drawn in front stay as they are: only what the picture shows changes.
- The colours are the fighter's normal ones for the chosen colour (`col_adrs`, `pl_color`), so a flash, a burn or the hyper's darkening never tints the painting.
- Storm's painting shows her palette sections as her sprite does: a section that `MVC2_SECTION_COLOURS` edits has that colour on both.
- Without the paintings' files, for Abyss, and on the PSP and the 3DS: the game's own picture, as today.

## How the game's picture works

- `pl_pic_send` (`src/sel_sub.c`) puts part 1 of `PLxx_FAC.BIN` (256x256) into common texture `0xc99`, drawn by `obj_dm00->obj[108]`: for a hyper by `pl_pic_main` (`src/pl_pic_ef.c`, type 0; `ef_w` is the fighter) and for a tag by `tag_portrait_main` (`src/pl_tag.c`). `pl_pic_send2` puts part 2 (128x128) into `0xca6` + the fighter's half work number, drawn by `obj[109 + work_no / 2]` (type 1).
- The object is an arrow: flat at the screen's side, its tip at the middle of its height. Texture v runs from the bottom up, and player 1 sees it mirrored.
- At rest the hyper's picture covers x -22 to 314 and y -55 to 625 of the 640x480 screen for player 1 (tip at 303, 283), so v shows from 0.08 to 0.79 of its height counted from the top, with the life bars over the first 100 lines and the hyper gauge from line 432. The tag's shows the whole arrow, a third of the screen high.

## Design

- **Framing:** `assets/portraits/cutin/frames.json`, `{"hyper": {"storm": [x, y, w], ...}, "team": {...}}`, the same names as `v2/roster.json`. [x, y] is the painting's pixel (original 1280x1162 coordinates, may lie outside it) at the picture's upper left corner as player 2 sees it (not mirrored), w the painting's width across the picture. The height follows from the shape on screen: for the hyper 681 / 336 of the width; for the team picture the ratio of its own object. The tag uses the hyper's.
- **Glow:** `assets/portraits/cutin/glow.png` (and `glow_team.png` if the small pictures' differs): the game's glow with no fighter in it, rebuilt from the parts of the 56 pictures that show it, smooth, without seams.
- **Files:** the build packs, for each fighter, the painting's map (V2; Storm's `sections.lut`), its size and its two frames into one compressed file in the prefix's `paintings` folder, beside `sections`. The packed files are made by the build and are not committed. The full painting is kept, since the character select remake will use it.
- **Drawing:** in the port only (`ports/port`), the way `nl_section.c` does it. As one of these works is drawn, the port finds the fighter from the work itself, not from what the texture last held, and draws from a texture of its own: glow and painting put together at the art's own resolution, recoloured before scaling, with smaller levels so it is clean at every size. The game's texture, its memory, its states, netplay's checksums and the fight itself do not change. A loaded state or a rolled back frame needs nothing special.
- **No stutter:** the pictures of the fighters in the fight are ready before they are needed; no drawn frame waits for one to be read, unpacked or put together.
- `MVC2_PAINTINGS`: a folder in place of the installed one; `0`: the game's pictures. It has its row in `ports/port/env/host_env.c`.

## Proof

One end-to-end script, `ports/tools/paintings_test.ps1`, short: a hyper, a tag and a team hyper on the soft, GPU and OpenGL 1 renderers show the painting in the right colours; a mirror match in two colours; Storm with an edited section; `MVC2_PAINTINGS=0` draws what the build before drew; the state's hash is the same with and without paintings; frame times at the start of a hyper. Its report has the two sections the user's rules ask for.
