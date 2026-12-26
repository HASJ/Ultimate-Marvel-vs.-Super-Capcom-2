# The shouting drawings and the calm paintings in their places

Beads `mvc2-naomi-dc-gdyy` (drawings) and `mvc2-naomi-dc-jrzs` (paintings). It follows `2026-12-24-cutin-paintings-design.md`. The user, 2026-12-24: "keep the normal drawings for the select screen and the life bar portraits / use the shouting ones for the versus/loading screen and use in battle (hypers, super tag, counter tag, guard counter, etc.)". The select screen comes with its remake.

Status: in work on `feat/shouting-port`; the colour maps are made on `feat/shouting-maps`.

## What the player sees

- Hyper cut-in, delayed hyper, super tag, counter tag, Gold Tag, team hyper: the fighter's shouting drawing in the colours worn, over the game's glow. The crop starts from the one the game's own small picture has of the same drawing, and is lowered for most fighters (a few are a little larger or smaller too), so that the head clears the life bars that hide it in the game's. The tag, the counter tag and the variable counter show the same crop, where no bars are: more glow above the head there than in the game's. The team hyper's and the versus screen's crop is the game's.
- Versus/loading screen: the shouting drawing of all six fighters in the chosen colours, in the game's hexagons, from the first frame the pictures show. White border, slide, fades and letters stay.
- Life bars, in all four styles: a close-up of the calm painting's face in the colours worn, in the frame's shape, for the fighter in front and the two partners. Behind it the flat green, red or blue of today's picture, which tells the assist type. A fighter whose painting looks away from the middle is mirrored, so that all look to the middle as today. Fading, half brightness, the red X, moving at a tag and the sizes stay.
- A fighter without a finished drawing shows the calm painting in all the shouting places.
- Never a visible change of a picture: the game's own picture is the fallback only for missing files, `MVC2_PAINTINGS=0`, Abyss, PSP, 3DS and MiSTer. If a picture is late on the versus screen, it may take its place during the white fade and slide (the first 30 frames) and not after.
- Counter tag: the screen turns to its colour negative as today, but the picture (drawing, glow and panel) stands over it in its real colours, for every frame of the freeze (the user, 2026-12-24: "show the real colours over the negative"). What the game draws in front of the picture stays in front of it.
- Variable counter (back, down-back or down + assist in guard stun; the user's "guard counter"): it shows no picture today and gets one (the user, 2026-12-24: "yes, i meant variable counter"): the incoming fighter's drawing in the super tag's shape, size, place and side, for as long as the counter's stop lasts and never longer; it fades in and out quickly at most, and nothing about the stop, the timing or the fight changes. If the picture is not ready, nothing is drawn.

Not part of this: the ranking screen, the secret shop's icons, bead `mvc2-naomi-dc-c1r0` (deferred; a second face in the life bar later should be cheap).

## Parts

- **Frames.** `assets/portraits/cutin/shout.json`, the form of `frames.json` (`hyper` and `team`, [x, y, w] in the drawing's own pixels), found by registering the game's 256x256 and 128x128 pictures (`PLxx_FAC.BIN` parts 1 and 2) in the drawings; the hyper's then lowered to clear the life bars. `assets/portraits/cutin/life.json`: [x, y, w] of a square in the painting's pixels, plus `true` where it is mirrored. `frames.json` stays for the fallback. `sheet.mjs` draws all of them.
- **Fixed colours.** Slots 240 to 242 of a map are the colours of `assets/portraits/maps/fixed.json`, not the palette's. Everything that colours a map knows them: paint_pack, the port, `sheet.mjs`, the end-to-end test.
- **Files.** paint_pack writes `PLxx.PNT` (calm: hyper, team and life frames) and, for a drawing whose map is there, `PLxxS.PNT` (shouting: hyper and team frames). A new mark in place of `PNT1`; the fixed colours are in the file. A fighter's JSON in `shout/` needs its `crop`.
- **The port.** All in `ports/port`; the hooks and the request only read the game's memory, so state, hashes, netplay and rollback stay as they are. No change in `src/`, and no new field in `HudLife`.
  - A fighter's pictures: the faces (256x256, one for each of the three flat colours), the small one (1024x1024, for the team hyper and the versus screen) and the large one (1024x2048), each with a state of its own. Order of making and of sending to the graphics card: what the next screen needs, first the small ones for the versus screen, then the faces, then the large ones. Once the versus screen is over, or when it is not shown at all, the faces come first.
  - Asked for from the character select on, as soon as a fighter and colour are chosen (the computer's team and a rematch too). A replay runs its select and versus screen without drawing them (`rd_lead_in`), and asks there all the same, so that the faces are made before the life bars show. Until the fight has loaded the palettes, the port reads them itself from `PLxx_DAT.BIN` at `load_color`, on the game's thread, never through the game's own file functions.
  - Hooks: the hyper, tag and team ones that are there; the versus pictures at `nlObjPutUseViewMatrix` by the model's pointer and the scene; the life bars in the Classic style by the gauge's works and in the others at the portrait's draw, sharp also with `hud = arcade`.
  - The counter tag's picture: `game_disp` (`src/disp.c`) turns the screen after everything is drawn, so the port leaves the picture's own dots out of it, or draws it turned beforehand so that it comes out right; on all three renderers, with its soft edges and fades right too.
  - The variable counter's picture is drawn by the port alone from what the game's memory already says (section BATTLE of the facts): no work is made, no state or hash changes, and a replayed frame draws the same.
- Facts behind all this, checked against the code: `wt/shout-scratch/places/facts.md` (outside the repository).

## Proof

`ports/tools/paintings_test.ps1` grows by: the life bar portraits in the four styles, the versus screen (first fight and rematch), the shouting drawing in the hyper, tag and team hyper with a fixed colour in it, the counter tag's picture in its real colours over the turned screen, the variable counter's picture, that it ends with the stop and that the partner passes behind it, the Classic life bars' faces filling their frames, a fighter without a drawing. A replay played at the game's own pace has every face made when its life bars go up. The state's hash is the same with and without paintings, and a run that rolls back is the same too, also under `--synctest`, on the DLL that netplay runs. A scripted run waits for the pictures, except one with a frame rate (`MVC2_FPS`), as the replay's here; lateness elsewhere is measured apart, in a run in real time that logs the frame each picture is made and the frame it is first needed.

## Checklist

- [x] shout.json and life.json
- [x] paint_pack, the build, sheet.mjs
- [x] The port: pictures, request, hooks
- [x] End-to-end test, docs (`ports/README.md`, `ports/docs/environment.md`, `tools/c/docs/cmd/paint_pack.md`, `docs/HOW_THE_GAME_WORKS.md`, `docs/balance/system.md` where they name the pictures)
- [x] Two check passes: both made, the second's faults repaired
- [x] All maps in (v0.6.86.7x, 56 of 56; the user approved them in the game, 2026-12-26); tested, merged into main (v0.6.86.76.5), built, installed
- [x] SonSon: her drawing rebuilt from the small sketch and the game's own picture (the user, 2026-12-24), then the whole process: drawing, map and frames made; the map's files come with `feat/shouting-maps`
