# Palette sections (Storm) Implementation Plan

> **For agentic workers:** Carry out this plan task by task per the `delegation` skill. Steps use checkbox (`- [ ]`) syntax for tracking: `[ ]` open, `[/]` in progress, `[-]` deferred, `[x]` finished, `[?]` for the user to decide.

**Goal:** Storm's sprite and painting get 21 sections with colours of their own, and look as they do today until a colour is edited.

**Architecture:** The game's code and data stay as they are. A section file says which section each pixel of a sprite's cells belongs to; the PC port draws those cells as 256-colour textures from a block of its enlarged palette, worked out each frame from the game's own palette lines.

**Tech Stack:** C (the port, `ports/port`), HLSL built by `ports/port/tools/gpu_shaders.sh`, Node scripts for the labelling tools (as in `assets/portraits/maps`), PowerShell for the headless test.

**Spec:** `docs/superpowers/specs/2026-12-22-palette-sections-design.md`

## Global Constraints

- Work in the worktree `J:/Users/Dudu/Documents/Programas/XMvSF2/wt/palette-sections`, branch `feat/palette-sections`. Workers never commit: the main session does, with a version bump and tag per commit (`AGENTS.md`).
- Nothing under `src/` or `include/` changes, and nothing is written to the game's memory: save states and online play compare it.
- An unedited fighter is the same picture, pixel for pixel, with and without the section file.
- PSP and 3DS builds must still compile: new code there is compiled out or unreachable.
- Test runs follow `.agent/rules/headless-test.md` (hidden window, `MVC2_FRAMES` always set). Never install into the main checkout's `ports/build-dist`: use this worktree's own.
- Any command over about 10 seconds goes through `heavy.py` (see the session's rules), at most two waiting.
- A new `MVC2_` name gets its row in `ports/port/env/host_env.c`, and `ports/ENV.md` is written again.
- Abyss (`18`, `19`, `1a`) is out of scope.

## Review Focus

- **A mirror match** with two different colours: each Storm keeps her own section colours. Pinned in Task 2.
- **A changed or foreign disc** (cells that differ from the labelled ones): drawn as today, no garbage. Pinned in Task 2.
- **A flash, burn or lightning in the middle of an edited section**: the whole body changes. Pinned in Task 2.
- **A loaded state or a rollback**: the first frame drawn after it has the right colours. Pinned in Task 2.
- **A tag to another fighter in the same place**: the next fighter never takes Storm's section colours. Pinned in Task 2.

---

### Task 1: The drawn palette holds 4096 colours

**Files:**
- Modify: `ports/port/render/rd.h`, `rd.c`, `rd_gl1.c`, `rd_gl1_tex.c`, `rd_gpu.c`, `rd_gpu_filter.c`, `rd_soft.c`, `rd_gpu.hlsl`, `rd_gpu_filter.hlsl`, and the two generated shader headers; `ports/port/nl/nl_tex.c`; any tool that reads a saved frame (`ports/port/tools/rd_frame_file.c`).

**Interfaces:**
- Produces: `#define RD_PALETTE 4096` in `rd.h`; `extern uint32_t rd_palette[RD_PALETTE]`; every `& 1023` on a palette index becomes `& (RD_PALETTE - 1)`. Entries 0 to 1023 are the game's, as today. `pal_work` stays 1024.

- [x] **Step 1:** Record the baseline: from an unchanged build, 12 shots of one scripted fight (`MVC2_PRESS`, `MVC2_SHOT`) with `MVC2_RENDERER` soft, gpu and the OpenGL 1 one, and with one texture filter on.
- [x] **Step 2:** Make the change, build the shaders again with `gpu_shaders.sh`, build the port.
- [x] **Step 3:** Run the same script. Expected: every shot equals its baseline byte for byte. `--savestate-check` and `--synctest` pass.
- [x] **Step 4:** Commit (`fix` bump: no change to be seen).

### Task 2: The port draws sections

**Files:**
- Create: `ports/port/nl/nl_section.c`, `ports/port/nl/nl_section.h` (the file, the labels, the colour blocks)
- Create: `ports/tools/sections_test.ps1` and `sections_test.mjs` (the end-to-end test, and its files and picture checks)
- Modify: `ports/port/game/sprite_host.c` (both sprite paths), `ports/port/nl/nl_sprite.c` (a labelled tile drawn from its copy with 8 bits a pixel), `ports/port/nl/nl_tex.c` (the blocks made with the palette), `ports/port/sdl/main_sdl.c` (the files' folder, given again after a restart of the game), `ports/port/env/host_env.c`, `ports/ENV.md`, `ports/CMakeLists.txt` (install `sections/`), `ports/docs/environment.md`

**Interfaces:**
- Consumes: `RD_PALETTE` (Task 1).
- Produces the section file, little endian:

| Bytes | What |
| --- | --- |
| 4 | `SEC1` |
| 1, 1, 1, 1 | character id; sections `n`; section colours `m` (at most 256 - 16 * `l`, `l` the number of palette lines that are parents: 240 for Storm); 0 |
| 16 × n | each section's name, ASCII, zero filled |
| 2 × m | each section colour: section (1 to n), parent (palette line × 16 + slot) |
| 4 | cells `c` |
| 12 × c | each cell, by number: u16 number, u8 width / 8, u8 height / 8, u32 FNV-1a of its unpacked 4-bit bytes, u32 offset of its labels from the start of the file |
| 4 | exceptions `v` |
| 8 × v | each, by sprite and then by part: u16 sprite, u16 part (its place in the sprite's list of cells, from 0), u32 offset of the labels this sprite shows for that cell |
| rest | labels: runs of (section, 0 for none; length 1 to 255), in the order of the unpacked cell's nibbles, low nibble first |

- `int nl_section_load(int id, const void* file, size_t n)`: 0 when the file is not valid.
- `const uint8_t* nl_section_cell(int id, int sprite, int part, int cell, int line, const void* unpacked, int w, int h)`: the cell with 8 bits a pixel, `line` the one of the fighter's eight it is drawn in, in the same twiddled order, with the labels of the exception for that sprite and part if there is one; `NULL` when it has no labels, no label finds a section colour, or the hash differs. The file's lines are the `l` palette lines its section colours have as parents, lowest first (Storm: line 0 alone, so `l` is 1). A pixel's value is `16 * j + slot` when its section has no colour for that slot, `j` the place of the cell's line among the file's lines, else `16 * l + k`, `k` its section colour's place in the list. A cell drawn in a line that is not one of the file's has no labels.
- `void nl_section_lines(int place, int id, int colour, const uint16_t normal[128])`: which fighter owns the eight lines from `0x10 + 8 * place` (0 to 5; -1 as id for nobody), which of the six colours that fighter is in, and that colour's lines.
- The block of place `p` is `rd_palette[1024 + 256 * p]`: the file's `l` lines out of the place's eight, then its section colours. So a fighter with one body line has room for 240 section colours (the user, 2026-12-22, asked for more than the 128 that eight lines left).
- `MVC2_SECTION_COLOURS=FILE`: lines of `<id hex> <colour 0-5 or *> <section name> <slot>=<ARGB4444 hex> ...`.
- `MVC2_SECTIONS=0` draws as if there were no section files.

- [x] **Step 1:** Make a section file for the test that labels every pixel of every body cell by a pattern (a section for each slot group in each of four patches), so that every cell goes the new way. No file was made with the mockup's labels alone (sprite 93): they are in the sources (`assets/sections/storm`), so the real `pl2a.sec` has them, and the test draws her with that file as `installed` and with `-Sections`.
- [x] **Step 2:** Write `sections_test.ps1`. It runs a scripted training fight with Storm (idle, walk, jump, cape attack, Lightning Attack, Lightning Storm, being hit, being burned, a tag to another fighter, a mirror match with two colours) on the soft, gpu and OpenGL 1 renderers, and writes a report with the results in one section and the run's times in another. Its checks:
  - `unedited`: shots with the pattern file equal shots with `MVC2_SECTIONS=0`;
  - `edited`: with every section coloured, the shots equal those of a disc whose palette has the same colours, drawn without sections, and differ from the unedited ones;
  - `one`: with one section coloured `F0F0`, the shots differ only where that section is, and there is at least one such pixel. Where it is, is worked out from the character file, in shots that show one whole sprite of hers;
  - `each`: with each of the 12 sections in a colour of its own, every pixel of those shots has its section's;
  - `flash`: during a hit flash, a burn and the lightning glow, edited equals unedited;
  - `darkened`: during a hyper's darkening an edited section is half its colour;
  - `mirror`: only the Storm with the edited colour changes;
  - `tag`: the fighter who comes in is the same with and without the file;
  - `disc`: with one label's hash changed, that cell is drawn as today;
  - `own`: with an exception for one sprite and part, that sprite shows its own labels there and every other sprite with the cell the cell's;
  - `rollback`: with `MVC2_NET_STRESS=8`, the shots equal those of a run without it;
  - `loaded`: in training (which restarts the game, from its patch DLL), the first frame after a state is loaded, out of a glow and into one, has the right colours;
  - `memory`: the hash of the game's state and the checksum netplay's peers compare are the same, each frame, with every section coloured and without a file;
  - `discard`: frames that are run but not drawn (a measuring run) take no more memory with the file than without;
  - `installed`: with nothing set, the section file beside the exe is read and drawn.
- [x] **Step 3:** Run it. Expected: FAIL at `edited` (nothing reads the file yet).
- [x] **Step 4:** Write the module and the two hooks. The game's textures stay as they are, with 4 bits a pixel: the saved state and its hashes hold them. As a sprite is drawn (`sprite_disp`, both for the tiles `sprite_tex_set` loads each frame and for the first sprites `sprite_set_load` loads once a round), a labelled cell's tiles are drawn from copies with 8 bits a pixel, kept on the port's side and checked against the texture's own texels. A sprite whose lines are not one of the six places' (`col_no` of an afterimage) keeps the old way.
- [x] **Step 5:** Work the blocks out in `nlLoadCorePaletteData`, by the design's three rules, whenever `pal_work`, a normal colour, an owner or an edited colour differs from the last time.
- [x] **Step 6:** Run the test. Expected: every check passes on the three renderers. `--savestate-check`, `--synctest`, `--training-check` and `--netplay-match-check` pass. (2026-12-24: all pass but `--netplay-match-check`, which fails in the same way, 36 mismatches from frame 840 on, on `main`'s v0.6.86.35.0 build without any of this.)
- [x] **Step 7:** Measure: the scripted run unpaced (`MVC2_FPS=0`), three times each with and without the pattern file. Expected: under 2% slower. (2026-12-24, OpenGL 1 and GPU: the least CPU time of three runs is 0.1% and 1.0% lower with the file, on a busy PC; the frame log's game and drawing time is 1.1% and 0.8% higher over the run.)
- [ ] **Step 8:** Commit (`major` bump: a new system).

### Task 3: The labelling tools

**Files:**
- Create in `assets/sections/`: `format.md`, `dat.mjs`, `sections.mjs`, `view.mjs`
- Create: `assets/sections/storm/sections.json` (the names, their slots, the ruling for each)

**Interfaces:**
- Produces, one source file per picture group, `assets/sections/storm/NNNN-name.json`: `{"pictures": {"93": {"rows": {"<section>": {"<y>": [[x0, x1], ...]}}, "poly": [["<section>", "x,y x,y ..."], ...]}}}`. Polygons are painted first, in order, then rows. The outline and the slots a section has no colour for are never painted, whatever a shape covers.
- `node sections.mjs build storm` writes `pl2a.sec`; `node sections.mjs check storm [group]` lists undecided pixels, stray pixels, cells labelled in two ways (with both pictures) and jumps between neighbouring frames; `node sections.mjs seed storm GROUP` fills a new group from cells already labelled and, where a neighbouring picture has the same outline shape, from that.
- `node view.mjs storm GROUP OUT.png [loud|colour N|edit FILE] [zoom]`: the group's pictures side by side, with coordinates.

- [x] **Step 1:** Move the mockup's labels (sprite 93) into the source form; `build`, then `view`: the loud picture equals the approved mockup's second panel.
- [x] **Step 2:** `check` finds the four kinds of fault when each is put in on purpose, and none in the clean group.
- [x] **Step 3:** List the groups: runs of sprites that one animation plays, at most 12 different pictures each, every body picture in exactly one group.
- [x] **Step 4:** Commit.

### Task 4: Storm standing and walking

- [/] **Step 1:** Label the groups of her stance, walks, crouch and jump. One agent a group, the picture before and after it given for steadiness.
- [/] **Step 2:** A second agent checks each group in loud colours at 8 times the size, pixel rows along every border, and plays the frames in order. Fixes go back until a check finds nothing.
- [x] **Step 3:** The eight sections asked for later: the gold pieces (marked by a program, put right by eye), the cape round the arms (by eye), the hair's dark strokes. Every finished picture gets them; the pictures after that are labelled with all 21 from the start.
- [ ] **Step 4:** When every picture is labelled, one program gives all boot tops and shoes the pointed cut, one label a cell pixel; then a check by eye.
- [ ] **Step 5:** Run `check`; run the game with the wild colours and shoot the stance, the walks and a jump.
- [ ] **Step 6:** Commit, and show the user a moving picture of it. Go on with Task 5 meanwhile; a ruling of theirs is applied to every finished group.

### Task 5: The rest of Storm's pictures

- [ ] **Step 1:** Attacks, specials, hypers, hurt, falls, throws, wins, and the cape-only sprites (731 to 849), as in Task 4, committing every few groups.
- [ ] **Step 2:** `check` finds nothing in the whole fighter, and no body cell is without labels.
- [ ] **Step 3:** Run `sections_test.ps1` with the real file in place of the pattern one.
- [ ] **Step 4:** Commit.

### Task 6: Storm's painting

- [x] **Step 1:** Split the parts of `assets/portraits/maps/v2/storm.json` into the same sections: a part that shows a section names the section's colours (from 16 on, the numbers the sprites' pixels have: `16 * l + k`).
- [x] **Step 2:** The painting in the six game palettes, every section colour taken from its parent, equals the V2 painting as committed.
- [x] **Step 3:** The painting beside the sprite in the wild colours, checked by a second agent for leaks. Commit.

### Task 7: Finish

- [ ] **Step 1:** The docs say what was built: the spec's status line, `ports/README.md`'s index, `assets/sections/format.md`.
- [ ] **Step 2:** Merge into `main` (renumbered if the tags moved), build, install, run the test again there.
- [ ] **Step 3:** Beads: close Storm's, open Sabretooth's, Juggernaut's and Zangief's as deferred, push them to GitHub. Then stop: the user (2026-12-23) said "after storm, pause everything". No mockup, labelling or other work on the next fighters starts until the user says so.
