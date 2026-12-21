# Handoff: palette maps for the portrait roster (bead mvc2-naomi-dc-jrzs)

Written 2026-12-18 by a Claude Opus session whose context filled up. Read this, then format.md, then say what comes next and ask the user before starting.

## Goal and rulings

- Each fighter's portrait (the official Capcom art in `assets/portraits/<name>.png`, cropped to a bust) must take the fighter's palette: in every one of the six colours it should look like the idle sprite in that colour, while keeping the painting's ink, hatching and shading.
- The method is the absolute one: each pixel is a blend of two palette slots, chosen by its tone along its part's ramp (format.md). The user rejected a "shift the painting by the palette change" method.
- **Do not touch Magneto, Captain Commando or Morrigan** (user's order). They are the prototype polygon maps and the user calls them perfect. `compile.mjs` rebuilds them byte for byte and no longer rewrites unchanged files; check with `sha1sum` against the hashes below after any compiler change.
  - Magneto hashes reflect the requested second pass on 2026-12-21.
  - magneto.lut 62061f8b0f865bffa153244816242915cb9e1bbc, captain_commando.lut 567b76e0acb28ae23e5a74a76afd1e98b3525881, morrigan.lut cf8e7e533ada3de3a1ec8882ae26a070c3a14fc4
  - magneto.json 487c8e27b3d09a822e7693b70e69497cdd1441dd, captain_commando.json 480080498853d98b805bc619f96a695e27dd5694, morrigan.json 7f50467f5e17e79167c7650d993d057dc607463b
- The other 53 maps from the Codex roster pass are bad (wrong slots, rough polygons). Each is being redone as a seeded map (format.md, "Seeded maps"). The user expects the quality of the three prototypes.
- Nothing is committed; `assets/` is untracked. Abyss is out of scope.
- **Never run** `J:/Users/Dudu/AppData/Local/Temp/mvc2-palette-jrzs/build.cjs`: it regenerates every roster JSON from the old spec and would overwrite the seeded ones.

## How to do one fighter (Cyclops is the worked example: `cyclops.json`)

PATH must not start with `C:\msys64\mingw32\bin` when running Python (that Python has no Pillow). Scratch folder: `J:/Users/Dudu/AppData/Local/Temp/mvc2-seeded`.

1. `python tools/study.py NAME OUT.png` and read the image: which slots the sprite uses for each body part (the magenta thumbnails), and the palette in all six colours.
   Ramps are usually runs of neighbouring slots, dark to light, e.g. Cyclops: suit 5 4 3 2 1, gold 10 9 8 7 6, hair 10 9 8, skin 13 12 11, red 14, dark 15.
2. Write `NAME.json` as a seeded map: keep `name`, `id`, `idle`, `crop` from the old file, set `ink` (a near-black slot, 15 for Cyclops), `parts` with ramps, and `seeds`: one or more strokes per part, in image coordinates read off the study grid. Seed every separate area of a part (each strap, each glove, the emblem).
3. `node compile.mjs J:/Users/Dudu/AppData/Local/Temp/mvc2-seeded NAME` (from this folder), then `python tools/proof.py NAME OUT.png` and read it.
   Check the parts overlay (second tile) for areas that went to the wrong part, and each colour against the sprite under it. Add or move strokes, change ramps, then repeat.
   A stroke off the art prints "stroke off the art" and is ignored.
4. When a batch is done, `node compile.mjs J:/Users/Dudu/AppData/Local/Temp/mvc2-seeded` with no names rebuilds every LUT and preview.html; open preview.html for the user.

## Notes gathered for the next two

- Cammy (24, idle 9, crop 370,10,550): the sprite's leotard is blue in colour 1 (slots 8 9 10 11 12, light to dark: 6cf 6ac 489 266 044); skin 2 3 4 5 6 7 (fda fb8 e96 c64 842 520, 7 darkest); 13 f50 is the red-orange gauntlets; 14 ffb and 15 ff0 the yellow hair; 1 is 111 (ink). The painting's leotard is green and its cap green; the sprite has a blue cap too. Braids are yellow-blonde.
- Amingo (15, idle 51, crop 210,50,815): green body 9 8 7 6 (030 062 194 2c8, dark to light); orange trousers 4 3 2 (e70 f90 fc0); 5 f00 red (spots, tongue); cream wrap 13 12 11 10 (642 a86 dcb eee); hat 15 14 (009 00d, blue); 1 010 ink.

## Checklist

- [x] Seeded mapper (seeded.mjs), compile.mjs path for it, study and proof tools, format.md sections
- [x] Cyclops
- [x] Cammy
- [x] Akuma, Ken, Strider Hiryu, Shuma-Gorath
- [x] Amingo
- [ ] Ryu, Zangief, Guile, Anakaris, Wolverine, Psylocke, Iceman, Rogue, Captain America
- [ ] Spider-Man, Hulk, Venom, Doctor Doom, Tron, Jill, Hayato, Ruby Heart, SonSon, Marrow
- [ ] Cable, Chun-Li, Mega Man, Roll, B.B. Hood, Felicia, Charlie (nash), Sakura, Dan
- [ ] Dhalsim (dhalism), M. Bison, Gambit, Juggernaut, Storm, Sabretooth, War Machine, Silver Samurai
- [ ] Omega Red, Spiral, Colossus, Iron Man, Sentinel, Blackheart, Thanos, Jin, Bone Claw Wolverine, Servbot (kobun)
- [ ] Recheck crops that frame badly (Silver Samurai's arm covers most of it)
- [ ] Rebuild preview.html with every fighter and show it to the user
- [ ] Update bead mvc2-naomi-dc-jrzs notes and close the mapping part when the user approves
