# Handoff: palette maps of the character paintings (bead mvc2-naomi-dc-jrzs)

Rewritten 2026-12-21. Read this, then "Seeded maps" and "Full-art maps" in format.md.

## Goal and rulings

- Each fighter's painting (the official Capcom art in `assets/portraits/<name>.png`) must take the fighter's palette: in every one of the six colours it should look like the idle sprite in that colour, while keeping the painting's ink, hatching and shading.
- The maps cover the **whole painting**, not just the bust (the user, 2026-12-21). The bust is a crop of it (`bust` in the JSON).
- One fighter at a time: the user found several faults when fighters were done in batches (2026-12-18). Each fighter gets an agent of its own, never a group.
- When every fighter has its first pass, all of them get a second, detailed review pass, V2 (the user, 2026-12-21). V2 maps are saved in `v2/`, JSON and LUT, and listed in `v2/roster.json`. Magneto's bust is V2 number one.
- The user approved the busts of Cyclops, Cammy, Akuma, Ken, Strider Hiryu, Shuma-Gorath and Amingo. The first pass keeps them byte for byte (`inner`).
- **Never write** `magneto`, `captain_commando` or `morrigan` `.json` and `.lut` in this folder. The user calls them perfect. Their full-art maps in `full/` and `v2/` copy the bust in.
  - magneto.lut 62061f8b0f865bffa153244816242915cb9e1bbc, captain_commando.lut 567b76e0acb28ae23e5a74a76afd1e98b3525881, morrigan.lut cf8e7e533ada3de3a1ec8882ae26a070c3a14fc4
  - magneto.json 487c8e27b3d09a822e7693b70e69497cdd1441dd, captain_commando.json 480080498853d98b805bc619f96a695e27dd5694, morrigan.json 7f50467f5e17e79167c7650d993d057dc607463b
- Abyss is out of scope.
- **Never run** `J:/Users/Dudu/AppData/Local/Temp/mvc2-palette-jrzs/build.cjs`: it regenerates every bust JSON from the old spec.

## How the work runs

PATH must not start with `C:\msys64\mingw32\bin` when running Python (that Python has no Pillow). Scratch folder: `J:/Users/Dudu/AppData/Local/Temp/mvc2-seeded`.
The bust maps of the seven approved fighters need their `.parts` and `.parts.json` in that folder; `node compile.mjs SCRATCH name,name` writes them again.

Every fighter has its first pass in `full/`.

V2 starts from a copy of the first pass in `v2/`. Each fighter goes through a chain of agents of its own: one reviews the whole figure tile by tile and fixes it, one that has not seen the work looks for faults without changing anything, one fixes those, and the check runs again (two rounds at most).
The supervisor then looks at each map (six-colour proof, and the places that changed most, before and after), commits its JSON and adds the fighter to `v2/roster.json`.
Faults inside the approved busts are corrected in the V2 copies only, with tight `redo` polygons.
Cyclops' forehead stays as the user approved it: the gold between the hair spikes is shaded skin, not hair.
Three V2 corrections change the look of a bust the user called perfect; the user was told and approved the V2 maps (2026-12-22): Captain Commando's forehead is skin (it was hair yellow), and Morrigan's heart and raised hand are skin (the heart was white, the hand the glove's colour). The sprites show skin in all three places. To undo one, delete its `redo` polygon in the V2 JSON.
The workflow script is `portrait-v2-review-3.js` in the session's `workflows/scripts` folder (session 91804b16-e94c-45cd-a030-7fb0c6e8ee34); its args are `[[name, "draft"|"approved"|"protected"], ...]`, and a third element with a list of faults runs only the fix.
The user approved all 56 V2 maps and the preview page on 2026-12-22, and the V2 LUTs were committed then, once, since they are 35 MB compressed. `node full.mjs SCRATCH v2 NAME` rebuilds a LUT from its JSON; after a change to a JSON, commit both.

## Checklist

- [x] Full-art mapper (full.mjs), sheets and leak check (tools/look.py, `--check`), method in format.md
- [x] First pass: Ryu, Zangief, Cyclops, Morrigan
- [x] First pass: the other 52
- [x] V2 review pass on all 56, saved in `v2/` and listed in `v2/roster.json`
- [x] V2 LUTs committed
- [x] Preview of every fighter shown to the user, who approved all 56 (2026-12-22)
- [x] Mapping part closed in bead mvc2-naomi-dc-jrzs
- [ ] The game and the character select remake draw the paintings in the player's colours (the rest of the bead)
