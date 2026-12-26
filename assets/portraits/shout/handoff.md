# The shouting drawings: the light taken off, cut out, colour maps

Bead: `mvc2-naomi-dc-gdyy`. The user, 2026-12-24: "do both. for the shouting drawings, same process. remove the glow, create the color maps. 2 pass checks". Both = the paintings go into the hyper, the tag and the team hyper first (branch `feat/cutin-paintings`); each shouting drawing then takes its painting's place in the hyper as it is finished. The paintings stay for the character select remake.

## What is what

- Sources: `J:/Users/Dudu/Documents/Programas/XMvSF2/previews/shouting-portraits`: `full-art` (55 full figures on paper, an orange light painted on the left), `full-art-no-light` (7 of them without it, CMYK JPEGs; Cable's is a different drawing), `original-256x256` (what the game shows), `SOURCES.txt`.
- `art/NAME.png` here: the drawing with the light off and the paper gone, transparent, at the source's own size. Not in Git; made again by the tool from the sources.
- `NAME.json` and `NAME.lut` here: the colour map, in the form of "Full-art maps" in `../maps/format.md`. The same names as `../maps/v2/roster.json`.
- Rules and method: `../maps/format.md`, and "Goal and rulings" in `../maps/handoff.md`. The slots each part of a fighter takes are the ones its approved painting map (`../maps/v2/NAME.json`) gives that part: the drawing must match both the sprite and the painting in all six colours. Nothing under `../maps/v2`, and no approved bust, is ever changed.
- One fighter at a time, an agent of its own. First pass, then two check passes, each: a fresh reader who finds faults without changing anything, then a fixer.

## Learned on Wolverine

- `light` found by the search can be wrong although the ink is black on the left: his ended 55 pixels too early and left a warm veil on half a glove. The flat paints tell it better than the ink: a paint that is also found where no light falls (his two blues) gives the light in each of its pixels, and the four numbers fitted to those are right to about 1 of 100. Look at the ink lines near the end of the fall: they must be black there too.
- A drawing can have more of the light, or less of it, on one place alone (a soft brush): the raised fist, the end of the shoulder pad and the black band of the thigh. `dabs` in `clean/NAME.json` takes it off: a coarse grid in percent, `at` its first point, `step` the way to the next, `rows` the numbers, less than nothing where light is missing. Take a glow off the drawing with it, never with parts of their own in the map.
- After a change to `light` or `dabs`, delete `SHOUT_SCRATCH/unlit/NAME.png` first.
- `clean.py` closes see-through slits in the outline by itself (paint inside a thin outline that does not open to the paper). What was orange in such a slit may need a `line` pin in the map.
- A stained outline that stays half see-through (look at it on white) is closed with `solid` in `clean/NAME.json`: polygons in which the figure is whole. `keep` does not help there: it only holds the paper back. The stain comes back with its own colour, so lay a `line` pin over it in the map. A smear outside the solid line goes with `drop`.
- Pins change what the leak clean-up counts as usual for a part, so a border far from the pin can move by a pixel or two. After a round of pins, compare the whole map with the one before, not only the places touched.
- Where white metal or red meets its outline, a pin of the paint itself (`claw`, `red`), laid out onto the ink, gives a softer edge than a `line` pin: its curve ends in ink by itself.
- Paint that slopes outward near the picture's edge can lose a wedge there whatever `keep`, `hold` and `solid` say: clean.py takes the outer 32 pixels of a row or column for paper when the 12 behind them are paper. A `walls` line across the bare paper 32 to 44 pixels from the edge stops it and leaves no trace.
- A `drop` works only where it touches the paper: draw it out into the paper.
- A thin hair, or pale paint at the edge, that vanishes although `keep` covers it: `hold` keeps it from every clean-up. A pale stroke then needs a `line` pin or its own part in the map.
- `drop` and `solid` take the pixels on their polygon's border too; a `pins` polygon takes only pixels whose middle lies inside, so its right and lower edges go one further.
- A pin that ends at the paint leaves a coloured fringe on the neighbour's side: lay it to the middle of the ink line.
- Where a line ends at the drawing's cut edge, clean.py thins the bare paint within about 4 pixels: `solid`, traced exactly along the paint, cures it.
- Seen on nearly every one of the first seven, so look there first: gums and tongue meeting on two different reds, dust specks in pale cloth, strays beside the outline, a gold or white trim that turns into a streak where the paint is pale, the corner where an outline meets the cut edge.

## The user's decisions, 2026-12-24 (after seeing the 56 paintings and Wolverine)

- Wolverine: "great even". The other 54 go ahead.
- Mouths: "ok" to the question that recommended a fixed red (one that no palette changes) wherever a fighter's palette has no steady red. Read as: use the fixed red. Wolverine gets it too.
- M. Bison's teeth: "give bison's teeth a separate color section". They have a part of their own, `teeth`, in fixed tooth colours (slots 243 to 245), no longer the armour's. His eyes stay as they were.
- The paintings go into the main game now: "yes".
- "keep the normal drawings for the select screen and the life bar portraits". The normal drawings are the calm paintings.
- "use the shouting ones for the versus/loading screen and use in battle (hypers, super tag, counter tag, guard counter, etc.)". So also the team hyper's small pictures.
- Deferred: the life bar portrait follows what the fighter does: the shouting drawing while attacking or called to assist, the calm one otherwise.

## State, 2026-12-25 14:47

The PC is shared: at most 3 agents at a time over all the workflows (the queue thread, for the user). All first maps and first fault lists are done (`wt/shout-scratch/faults1/NAME.json`). What is left of the two check passes runs one agent a lane with `shouting-maps-slow.js` (session d8389d17, `workflows/scripts`), args `{todo: [{name, fix1: true when the first repair is still open}], notes}`; a run that stopped goes on with `resumeFromRunId`.

- [x] Lane A: war_machine omega_red ken sakura guile rogue magneto spider_man wolverine_bone hulk doctor_doom juggernaut colossus sentinel silver_samurai blackheart dan m_bison megaman hayato anakaris tron kobun jill (the first two and those from colossus on with their first repair)
- [x] Lane B, first batch: cammy akuma chun_li
- [x] Lane B, second batch: psylocke gambit sabretooth thanos
- [x] Lane B, third batch: captain_america ironman, and with their first repair marrow cable
- [x] Lane B, fourth batch, with their first repair: shumagorath spiral dhalsim zangief
- [x] Lane B, fifth batch, with their first repair: nash felicia bb_hood hiryu
- [x] After it, with their first repair (only while the game's side has one agent; `wt/shout-scratch/tools/state.js RUN...` shows it, `tools/save.sh NAME...` commits finished maps): jin roll captain_commando ruby_heart amingo
- [x] SonSon: rebuilt from the small sketch and the game's picture (`sonson.png` here is her source, scripts in `wt/shout-scratch/sonson`), corrected three times, mapped, two check passes. Never run clean.py for her
- [x] The game's side: built, two check passes and their repairs, merged into this branch with main's life bar frames (v0.6.86.72.0)

- [x] The registered test `paintings` (`tools/c/build/mvc2_test`, `docs/TESTING.md`) on the build with every drawing, before the merge into main. The user has seen the drawings in the game and approved them ("more than happy... simply perfect", 2026-12-26)

## Checklist

- [x] Tools: the light off (learned from the seven pairs), the paper off, full.mjs and look.py able to read this folder
- [x] Wolverine, the pilot: first pass and two check passes (20 and 15 faults, all repaired); his pictures are `previews/wolverine-shouting-hyper.png` and `-clean.png`
- [x] The user has seen the pilot. His mouth was brown, since his palette has no red that stays red in all six colours; it has the fixed red now
- [x] Then the others, one agent a fighter, with the steps and briefs of the pilot's workflow (`shouting-pilot-wf_1274216b-5ee.js`, session d8389d17, folder `workflows/scripts`; the tools' report with the commands and the drawings that need an eye is the first result line of its `journal.jsonl`)
- [x] The maps (`*.lut`, 11 to 17 MB each before compression) are in Git, committed once, when all were finished; `art/` stays out
- [x] SonSon: the user, 2026-12-24: rebuild her; done
- [x] akuma
- [x] amingo
- [x] anakaris
- [x] bb_hood
- [x] blackheart
- [x] cable
- [x] cammy
- [x] captain_america
- [x] captain_commando
- [x] chun_li
- [x] colossus
- [x] cyclops
- [x] dan
- [x] dhalsim
- [x] doctor_doom
- [x] felicia
- [x] gambit
- [x] guile
- [x] hayato
- [x] hiryu
- [x] hulk
- [x] iceman
- [x] ironman
- [x] jill
- [x] jin
- [x] juggernaut
- [x] ken
- [x] kobun
- [x] m_bison
- [x] magneto
- [x] marrow
- [x] megaman
- [x] morrigan
- [x] nash
- [x] omega_red
- [x] psylocke
- [x] rogue
- [x] roll
- [x] ruby_heart
- [x] ryu
- [x] sabretooth
- [x] sakura
- [x] sentinel
- [x] shumagorath
- [x] silver_samurai
- [x] spider_man
- [x] spiral
- [x] storm
- [x] thanos
- [x] tron
- [x] venom
- [x] war_machine
- [x] wolverine_bone
- [x] zangief
- [x] The drawings take the paintings' place in the hyper
- [x] SonSon's frames in `../cutin/shout.json` (branch `feat/shouting-port`), lower than the game's picture so that the life bars leave her brow free
- [x] When the maps are finished: `crop` ([0, 0, width, height]) in every JSON here that lacks one, for paint_pack
- [x] The paintings are in main (v0.6.86.40.0), built and installed. V3's copy does not need them (the user, 2026-12-24)
- [x] A fixed red for mouths ("Fixed colours" in `../maps/format.md`): done in the maps' form, full.mjs, look.py and on Wolverine; paint_pack, the port, `../cutin/sheet.mjs` and the end-to-end test come with the drawings' way into the game
- [x] The calm paintings in the life bar portraits, in the player's colours
- [x] The shouting drawings on the versus/loading screen, in the player's colours
- [-] The life bar portrait changes with what the fighter is doing

## The way into main (2026-12-26)

The user approved the drawings in the game and chose "the tests this work can break" before the merge. Everything is on `feat/shouting-maps` (v0.6.86.73.0 on), which holds `feat/shouting-port` and main up to v0.6.86.72.0.

- [x] Tests (all of paintings passes; the seven failures are the same as on main), log `wt/shout-scratch/port/final-tests.log`: paintings, fight-hud/looks, netplay-e2e, netplay-gekko, super-tag/tag, then `run --needed`. Failing on main before this work: game-checks/display-check, movelist-check and netplay-match-check; measure-cast/04, 05, 28 and 2d; netplay-e2e; super-tag/tag; tools-fast (Killer Bee preview); compare those with main's records
- [x] Merged into local main (v0.6.86.76.5; its two uncommitted docs are the user's and were kept), built, installed into `ports/build-dist`, not pushed
- [x] Closed the beads `gdyy` and `jrzs`, pushed the beads, `graphify update`, pull request #919 for the complaint `3utn` (the merge is the user's), one line to the queue thread (ca2829dc-218d-49fe-9a40-60756d55a953)
