# Four new select screens, chosen in F1

The user, 2026-12-24, on four playable mockups (`previews/select-screen/index.html`, outside this repo): "i love all of them. implement all and let it be chosen from the f1 menu". The mockups are the approved look; `previews/select-screen/BRIEF.md` holds the user's own words about what the screen must do. The study of the code this rests on: `handoffs/select-screens/scout-*.md` (outside this repo).

## What the player gets

- F1 > SYSTEM has two new rows. `SELECT SCREEN`: Classic (the default), Ribbon, Globe, Spread, Reels. `SELECT THEME`: As life bars (the default), Chrome Circuit, Panel Break, After Hours; "As life bars" with Classic life bars gives Chrome Circuit. In `mvc2.cfg`: `select_screen` = `classic|ribbon|globe|spread|reels`, `select_theme` = `auto|chrome|panel|jazz`.
- A changed screen shows from the next time a select opens (the cursor's way of moving goes with it); a changed theme shows at once.
- In each new screen: browsing shows the whole painting in its own colours and the sprite beneath it; the colour button wipes the palette over the painting; the assist plate comes up; the confirmed member is a banner behind, a third of the section, see-through; the third one makes the banners solid and all three sprites play their taunt and win poses.
- Left half looks right, right half looks left, whatever the fighter's side of the roster.
- Classic is as it was, to the pixel.

## Everything else on the screen

The game's steps and their timing stay (`src/select.c`); the new screens draw them in their own style:

- Intro and exit (`r_no_3` 0, 1, 4): the backdrop, frames and roster enter and leave within the time the classic camera takes.
- Versus stage and handicap (`sel_02`): the stage's name and each side's handicap on theme plates over the backdrop. The win, loss and draw box stays the game's.
- Speed: a plate like the assist's, in the middle.
- One player: the other half keeps its backdrop, empty; "PRESS START BUTTON" stays the game's. The computer's team (`sel_cpu_move`, `sel_main`): its three banners arrive one after another, solid, its three sprites with them. The challenger scene (list 11) stays the game's.
- Training, rematch, undo, direct assist by LP, LK, HP: they work, since the logic is the game's.
- Timer: the number of `sel_w.sel_timer` where it runs (`HOME_NETWORK`); elsewhere no digits, and the clock's place shows the theme's clock with an infinity sign.
- Locked fighters are dark cells with no face; taken ones as in the mockups.

## Design

**The game** (`src/`), shared by every platform, new parts under `MVC2_SELECT_LOOK` (port only, as `MVC2_FIGHT_HUD`):

- `sel_look[2]`: each side's layout, 0 to 4, in the game's state. `sel_init` takes both from `host_select_layout( side )`. Nothing else in the game's logic asks the host.
- `src/sel_look.c`: the neighbours of each layout, as tables made by the bake script (character, direction -> character); `sel_pl_pick_char` steps through them when `sel_look[side]` is not 0. From every character, every direction repeated must reach every free character's column or row again, so its loop ends. `cur_col` and `cur_row` follow the character (`sel_cursor_set`). Layout 0 runs the old code.
- `disp_all`: when the host draws a new screen (`host_select_on()`), list 5 is calculated but not drawn, `sel_preview_disp` is replaced, and the game fills `SELECT_VIEW` on its stack (every number a drawer needs, for both sides and all members) and calls `host_select( &view )`. The state it leaves is the classic's.
- Six previews: `[2][3]`, each with its buffer, palettes at `16 + ( member * 2 + side ) * 8`; reload rule and `mod skip` as the two have. The logic of the previews runs the same whatever the screen, so that peers with different screens have the same state. The game draws their sprites at the places `host_select_foot( side, member, &x, &y, &scale, &w )` gives, between the host's layers.

**Agreement:** the host freezes both layouts for a session. Offline both sides have the F1 choice. GekkoNet: the joiner's in the hello, both in the welcome (`PROTO` up). GGPO: a control packet before match 0. Replays: two more bytes in the carry (`DC_CARRY_VERSION` 4). Scripted runs, training's own steering (`training_pick.c`) and match bots: layout 0 unless the test asks (`MVC2_SELECT_LAYOUT` = `n` or `n,n`; `MVC2_SELECT_THEME`).

**Pictures:** `paint_pack` also writes each painting's original colours, cut out, for the new screens, and all 56 faces. `ports/port/nl/select_art.c` keeps a pool of its own: a whole painting with alpha and smaller levels for (fighter, colour or original), newest request first, made on a thread; small originals of all 56 are ready before the screen opens, so a fast cursor never shows a hole. Nothing of it is in the game's state.

**Layout art:** `tools/select_bake/bake.cjs` (run by hand, as `ports/port/nl/bake_hud.cjs`) loads the mockups' pages, captures their layers at 4/3 (1707x960, two texels to a game pixel) into one packed file per layout and theme (`selects/<layout>-<theme>.SEL`, installed as files), and writes the geometry (cells, portrait boxes, banner outlines, feet, plates, text boxes, times of the entrances, at 16:9 and at 4:3) and the neighbours as C tables. The pages it bakes are copied into `tools/select_bake/pages/`, so that the repo is whole.

**Drawing:** `ports/port/nl/select_draw.c`, one engine: layers, cells, clipped banners, tweens, text from a baked alphabet per theme; `select_globe.c` and `select_reels.c` for what only those have. Coordinates of the 640x480 screen, x from -107 to 747 at 16:9. 4:3 has its own column of geometry: the same composition with the 120 spare rows given to larger plates and names, nothing cropped. All three renderers.

## Proof

One end-to-end script, `ports/tools/select_test.ps1`: each layout in each theme walks a whole selection in shots (16:9 and 4:3, GPU; one each on soft and GL1); the state's log is the same with every screen when `MVC2_SELECT_LAYOUT` gives the same cursor; a run that rolls back 8 frames at each frame agrees; a two-peer run with different layouts stays in step; a replay of a match picked in a new layout plays back; Classic's shots equal those of the build before. Report in two sections, results and run.

## Plan

- [x] 1. Contract: the headers, `sel_look`, hidden classic list, `SELECT_VIEW`, stubs of the host calls; builds; Classic unchanged
- [x] 2. In parallel: (a) F1 rows, config, session agreement, carry; (b) paintings pool and packing; (c) bake pages, layers, geometry, neighbours
- [x] 3. The engine and the Ribbon, whole, with six previews
- [/] 4. Globe, Spread, Reels
- [ ] 5. Stage, speed, computer's team; 4:3, soft, GL1; on the way out the frame stays till the white, for without it the banners end at the knees; the versus shows each handicap once
- [ ] 6. End-to-end script, docs (`PLAYING.md`, `mvc2.cfg`, `ENV.md`, `HOW_THE_GAME_WORKS.md`, `balance/system.md`), install, merge
