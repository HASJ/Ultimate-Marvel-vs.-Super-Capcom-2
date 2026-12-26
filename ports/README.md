# Ports

Marvel vs. Capcom 2, both the NAOMI arcade game and the Dreamcast version, ported to PC, Linux, 3DS, PSP and
MiSTer. It's built from the decompilation in the rest of this repo. It's not an emulator: the game's own C is
compiled for each machine, and the port fills in what the arcade board, the Dreamcast and Sega's libraries did.

In this fork only the Windows build is switched on. The 3DS, the PSP, the MiSTer and the Linux ports below are kept, but the build
stops with a message for them unless it gets `-DMVC2_OTHER_PORTS=ON`; they are unsupported, and the mod's changes
have not been run on them.

The arcade version is switched off too. The Windows build makes the Dreamcast version alone (`mvc2dc.exe`); the
arcade's program and `mvc2.exe`, which holds both programs, build only with `-DMVC2_ARCADE=ON` (the 3DS port needs it).
Everything below that describes the arcade program documents code that is still there, and is not built or tested by
default.

To play on Windows, unzip a release, put the disc's files in `disc` beside `mvc2dc.exe`, and
run it; `PLAYING.md` has the keys and settings. For the 3DS, see [3DS.md](3DS.md); for the PSP, which plays the
Dreamcast version, [PSP.md](PSP.md); for the MiSTer, with the Pinedra GPU core,
[MISTER.md](MISTER.md). [OSC.md](OSC.md) has the fight's state sent over the network, for scoreboards and lights.

## Playing

- **Windows:** unzip a release, put the game's data in `roms/mvsc2` and `disc` next to `mvc2.exe`, and run it.
  `PLAYING.md` has the keys and settings.
- **Linux:** the same, with the `.AppImage`.
- **3DS:** see [3DS.md](3DS.md).
- **PSP** (Dreamcast version only): see [PSP.md](PSP.md).
- **MiSTer** (with the Pinedra GPU core): see [MISTER.md](MISTER.md).
- **Scoreboards and lights:** [OSC.md](OSC.md) sends the fight's state over the network (PC, Linux and MiSTer).

For the Dreamcast version, put any one of these in `disc` (PC, 3DS and PSP alike):

| What                                   | Example                                                 |
|----------------------------------------|---------------------------------------------------------|
| a CHD                                  | `Marvel vs. Capcom 2 (USA).chd`                         |
| a GDI with its tracks                  | `disc.gdi`, `track01.bin`, `track02.raw`, `track03.bin` |
| a CUE with its BINs (Redump's set)     | `Marvel vs. Capcom 2 (USA).cue` and its three `.bin`s   |
| track 3 alone, raw or as an ISO        | `Marvel vs. Capcom 2 (USA) (Track 3).bin`, `mvc2.iso`   |
| the files already extracted            | `1ST_READ.BIN` and the rest                             |

On the PC, a GDI, CUE or ISO is read as it is. A CHD gets unpacked into `disc` on the first start, because reading
one in place slows down every load (it's still read in place if `disc` isn't writable). The 3DS and PSP unpack any
image. A CHD made with zstd (`chdman createcd -c cdzs,cdfl`) unpacks fastest.

Sound: the game's own sound driver runs on an emulated ARM7 and DSP, and the port decodes the Dreamcast's ADX music.
`MVC2_SOUND=0` (or `off`, `no`, `false`) turns sound off, any other value turns it on (`MVC2_SOUND=on` used to turn it off), and `MVC2_WAV=file` records it. The 3DS skips the DSP; `MVC2_REVERB=1` adds a cheap
reverb instead.

Sound: the AICA's own driver runs on an emulated ARM7 with its DSP; the Dreamcast's ADX music is decoded by
the port. `MVC2_SOUND=0` (or `off`, `no`, `false`) turns it off; `MVC2_WAV=file` records it. On the 3DS the DSP is off, and `MVC2_REVERB=1` adds a cheap reverb in its place.

**No game data is included.** You need your own USA disc: an image of it (a `.chd`, a `.gdi` or Redump `.cue` with its tracks, or an `.iso`
or `.bin` of track 3), or its files already extracted.

## How it fits together

- `CMakeLists.txt` compiles the decompilation's C as it is (`MVC2_DECOMP`) as the Dreamcast's program (`TARGET_DC`,
  with `src/dc`), and, with `-DMVC2_ARCADE=ON`, a second time as the arcade's, with the options in
  `port/include/port_prefix.h` standing in for SHC's built-ins. Each program becomes one relocatable object (`dc.o`,
  `arc.o`) whose only global name is `dc_program` or `arc_program`, so both link into one executable over one host
  (`mvc2.exe`; `mvc2dc.exe` holds the Dreamcast's alone).
- `port/tools/gen_host.py` finds what a program uses that nothing defines: its data left in place (filled
  from the user's program image at start-up and relocated), fixed buffers, and a stub for each library
  routine the port lacks yet. It writes a file only when its text changed, so an edit that adds no such name compiles none of them again.
  It reads the objects of the link (the response files `gen_host_game.rsp` and
  `gen_host_host.rsp` that the build writes under `gen/<program>/`), never the build folder, so one commit gives
  one stub list and one patch id in every folder. The Dreamcast program's stubs and image-bound names are
  pinned in `port/data/stubs_dc.tsv` and `port/data/bound_dc.tsv`, each with its reason: a routine or an
  image-bound name outside them (a mod routine or variable lost from `src/`, a new library call) stops the
  build, naming the name, until it is defined or listed. `mvc2.log` still says when a listed stub is called.
- `port/render/rd_gpu_shaders.h` and `rd_gpu_filter_shaders.h` are generated and committed. `port/tools/gpu_shaders.sh`
  (the one generator; it needs `sh`, `od`, `sed` and `sha256sum`) builds them from `rd_gpu.hlsl`, `rd_gpu_resolve.hlsl`,
  `rd_gpu_count.hlsl` and `rd_gpu_filter.hlsl` with fxc (the newest Windows SDK's, or `FXC`) and dxc (`build-deps` of this
  checkout or of the main one, which is where a worktree finds it, or `DXC`), and stamps each header's second line with the
  SHA-256 of its sources and of the script (`RD_GPU_SHADERS_SRC_HASH`, `RD_GPU_FILTER_SHADERS_SRC_HASH`). The configure
  compares the stamps (every build after an edit of a `.hlsl` file or the script configures again) and stops with the
  command to run; `gpu_shaders.sh --stamp` rewrites only the stamps, for a change that leaves the shaders as they are, a
  comment. `.gitattributes` marks these two headers and `rd_gpu_weights.h` (from `gen_filter_weights`) `-diff -merge
  linguist-generated`: `git diff` prints one "Binary files differ" line for them (`git diff --text` prints the lines), a
  patch that touches one is made with `git diff --binary`, and a conflict in one is resolved by running the script, never by hand.
- `port/naomi/` is the board: main RAM mapped at its arcade address (0x0C000000), the cartridge ROM, the
  game run as a coroutine, its interrupts, and Sega's library routines as the port implements them.
- `port/dc/` is what the Dreamcast adds: its program from `1ST_READ.BIN`, the disc (gdFs) over a folder,
  Shinobi's calls, the memory card and the ADX music's decoder.
- `port/snd/` is the sound: the AICA's ARM7 and DSP, which run the game's own sound driver, and Sega's sound
  libraries' calls over them.
- `port/sdl/` is the PC front end (`start.c` picks the version from the data it finds), `port/ctr/` the 3DS
  one. `port/sys/` runs the game as a coroutine and makes a division by zero give 0, as SHC's code did.

## PC (Windows, MSYS2 mingw32)

32-bit, because the game stores addresses in 32 bits. Needs `mingw-w64-i686-gcc`, `-cmake`, `-ninja` and
Python 3 (for the remaining decompilation tools, including `fmac.py` and `gen_host.py`), and SDL3: MSYS2's `mingw-w64-i686-sdl3` where it still has one, or the `i686-w64-mingw32` folder of
libsdl's `SDL3-devel-VERSION-mingw.tar.gz`, given as `-DCMAKE_PREFIX_PATH=FOLDER`. From this folder:

    cmake -G Ninja -B build -DCMAKE_C_COMPILER=gcc
    ninja -C build
    build/mvc2dc [FOLDER]

That makes the Dreamcast version alone, `mvc2dc.exe`. The arcade version is switched off in this fork; to build it too
(the arcade's program, and `mvc2.exe` which holds both programs), add `-DMVC2_ARCADE=ON`:

    cmake -G Ninja -B build -DCMAKE_C_COMPILER=gcc -DMVC2_ARCADE=ON
    ninja -C build
    build/mvc2 [--arcade | --dc] [FOLDER]

In a new git worktree one command does all of it, from nothing to an installed `ports/build-dist` that the tests can use
(it builds `tools/c`, finds the main checkout's SDL3 and copies its disc data; run again, it builds only what changed):

    pwsh -NoProfile -NonInteractive -File ports/tools/worktree_build.ps1

When `ccache` is on the PATH at the first configure, both builds compile through it (`-DMVC2_CCACHE=OFF` turns it off): an
object that any checkout on this PC has made from the same text and options is taken from its cache, so a new worktree, a
merge or a branch switch compiles only what no checkout has compiled yet. The debug information of such an object names the
folder that compiled it first. `ccache -s` shows how much came from the cache.

The game's C, symbols and pointer tables come from the folder above. To use a separate checkout of the decomp, pass
`-DMVC2_DECOMP=FOLDER` and make its tables with `tools/pointers.py` (and `PROGRAM=dc`).

`cmake --install build --prefix FOLDER` makes a folder to play from: the executable (`mvc2dc.exe`, and `mvc2.exe` with
`-DMVC2_ARCADE=ON`), SDL's DLL, the signed patch folder, the movelists, `PLAYING.md` and a sample `mvc2.cfg` (kept if
the folder has one), from `port/dist`, and `licenses/unifont/`. On Windows the install signs the patch folder with
`tools/c/build/sign_patch_manifest.exe`: build `tools/c` first (`tools/c/README.md`), or the install stops and names the
missing program. When the prefix has a `disc` folder, the install also runs `tools/c/build/char_dat_build.exe` once, with every
character outside Abyss (every `data/char_XX.c` but ids 18, 19 and 1a): it rebuilds that character's `PLxx_DAT.BIN` from `data/`
(and the sprite recipe `data/sprites/char_XX.txt`, where there is one) and writes it only when it differs, so a disc folder
the move editor has not saved into gets the mod's data of every character. A character whose data the tool cannot read stops
the install and is named. The install prints one line for each file it rebuilt and a last line with the counts
(`character data: 56 characters checked, 0 rebuilt`); a second install changes nothing (`docs/SPRITE_TOOLS.md`).
The install also runs `tools/c/build/state_list_check.exe` (GekkoNet's state list against the build's names, `ports/NETPLAY.md`, "The state list"): it stops when a line of `port/naomi/state_mod.c` names nothing in the build or when more bss than it allows is named by no line.
It writes `game_data.txt` as well, the data files it put in folders (movelists, sections, paintings) and what each is made from, which `mvc2_test` goes by (`tools/c/docs/lib/game_data.md`): install such a file with `install_data_copy` or `install_data_made` (`ports/CMakeLists.txt`), or the install stops and names it.
Last of all it copies `build_inputs.txt`: what the installed `mvc2dc.exe` and `dc_game.dll` were made from, each file with its
hash. Every full Windows build in the repository writes it (`build/build_inputs.txt`, `tools/c/docs/lib/build_inputs.md`).

Every host build compiles `gen_unifont`, `paint_pack` and, for a Windows target, `gen_patch_api` from the standalone
`tools/c/host` project; the native Windows build also compiles `gen_build_inputs`, which writes `build_inputs.txt`. They are built
under the port's build directory (`host-gen/build` on native Windows, `host-tools/build` for the other hosts).
Native Windows uses the port's compiler; the other SDL builds use a native host compiler (`MVC2_HOST_C_COMPILER`),
not the target compiler. The host needs CMake 3.21 or newer, zlib and libunistring (and OpenSSL Crypto for the patch
API generator on a non-Windows host), and no PCRE2. The project does not link the tools library: `input_log_stub.c`
defines the two `input_log_note_*` calls that `util.c` makes as empty functions, because no generator writes a
stamp or a log, and a third `input_log_*` call in `util.c` is a link error there. The install still needs
`tools/c/build` (`sign_patch_manifest.exe`, `char_dat_build.exe`, `state_list_check.exe`). Use libunistring 1.4.2 (Unicode 17) for the
verified Python 3.15 glyph baseline. The 3DS and PSP do not use these generators. Native generator builds and
reference parity were verified; cross-host checks covered syntax and the generator harness only. A full cross-port
build/install was not verified, and Windows-target cross packaging is unsupported: the install still invokes the
Windows `sign_patch_manifest.exe` described above.

The repository's `move_editor.bat` launches the C move editor. It retains the existing overrides and editor state
under `tools/move_editor/`; see [tools/c/README.md](../tools/c/README.md) for its build instructions.

For graphics comparisons, `ports/tools/graphics_test.ps1` uses `tools/c/build/make_filter_sheet.exe`
to write one PNG sheet per captured frame. Configure `tools/c/build` as described in the tools README (the editor
can be disabled with `-DMVC2_EDITOR=OFF`), then run `cmake --build tools/c/build --target make_filter_sheet`
from the repository root. The benchmark summary still uses Python 3. The harness runs the game; the standalone
converter can process existing BMP captures without it.

The fighters' palette sections (`port/nl/nl_section.c`; the files' format is in `assets/sections/format.md`) have an
end-to-end test of their own, `ports/tools/sections_test.ps1`: scripted fights on the three renderers, their shots
compared pixel by pixel. It needs an installed build and Node.js.
`tools/c/build/mvc2_test run sections` runs it in its parts; by itself it writes `ports/build/sections_test/report.txt`.

The hyper cut-in, the tag freeze, the team hyper, the variable counter and the versus screen show the fighters'
shouting drawings, and the life bars their paintings' faces (`port/nl/nl_painting.c`). The build packs the colour maps
(`assets/portraits/maps/v2`; `assets/portraits/shout`, only the fighters whose `.lut` is there), the frames and the
glow (`assets/portraits/cutin`) into `build/paintings`, again only when they change, and the install puts them in the
prefix's `paintings` folder (about 27 MB of paintings and 2 MB for each drawing, and
for the new select screens, `port/nl/select_art.c`, about 26 MB of the paintings in their own colours and the faces). A fighter without a packed drawing
shows his painting in its places. The PSP, the 3DS and the MiSTer show the game's own pictures.
`ports/tools/paintings_test.ps1` is their end-to-end test: it needs an installed build and Node.js.
`tools/c/build/mvc2_test run paintings` runs it; by itself it writes `ports/build/paintings_test/report.txt`, and
`-Part NAME` does one of its parts, `-Only NAMES` the named runs alone.

The SDL builds' own screens (the controls screen, the training HUD and notes, the name boxes, the playback list and the
netplay menu) draw text in any language. ASCII is the 5 by 7 font; every other character is GNU Unifont 18.0.01's
(`port/font`, under the SIL Open Font License 1.1). `gen_unifont` builds the table using GNU
libunistring's uppercase mappings and Unicode decompositions (Unicode 17 with libunistring 1.4.2). Letters are drawn upper case, as in the 5 by 7 font. Both fonts are antialiased in the shared glyph code (`aa_blit` in `port/sdl/menu_sdl.c`): the bitmap is smoothed twice with EPX (a diagonal step is filled in) and each output pixel gets the share of it the smoothed shape covers, drawn as alpha on the 640 by 480 HUD layer, so the GPU and soft renderers show the same pixels; sizes and positions do not change. `--text-check` counts a pixel as lit from half coverage.
An accented Latin letter combines the 5 by 7 font's letter with Unifont's marks, and a combining mark goes over the
character before it. Characters past U+FFFF (emoji) and bytes that are not UTF-8 show as U+FFFD, and scripts whose
letters join or reorder (Arabic, the Indic scripts) are drawn letter by letter, unshaped. Typed text comes from the
keyboard and the IME through SDL's text input, and Backspace removes a whole character. `--text-check` is the
self-test of the UTF-8 handling, the glyphs and their placement. The game's own text is pictures in its textures and
stays as it is.

Both versions run at 59.94 frames a second by default, the Dreamcast's VGA (858 by 525 at 27 MHz), whatever the
monitor's refresh rate: a timer paces every renderer, and vsync only times each present to a refresh. The arcade
board runs a little slower: its Kamui library sets 852 by 530 at 31 kHz (59.79 Hz) and 852 by 537 interlaced at
15 kHz (59.01 fields a second, a frame each). `rate` in `mvc2.cfg` (`dc`, `arcade`, `arcade15` or 57 to 61) sets the timer and each frame's sound
together. Where vsync would hold the game back (a display slower than the rate, by its mode or measured: frames
late with vsync on and in time without), it is turned off and the log says so; `vsync = on` or `off` decides it
instead. Frames made while the window is minimized or hidden, and the 120 after it is back, are not measured. A
minimized window is shown no frames: the timer paces the game as ever, nothing is drawn to the window, and it is
presented once in 60 frames. `MVC2_FPS=n` sets any rate for a test, and `MVC2_FPS=0` runs as fast as it can.

Both versions run at 59.94 fps, the Dreamcast's rate, whatever your monitor's refresh rate. A timer paces the game;
vsync only lines each frame up with a refresh. `rate` in `mvc2.cfg` changes the speed and the sound together:

- `dc` (the default): 59.94 fps.
- `arcade`: 59.79 fps, the arcade board on a 31 kHz monitor.
- `arcade15`: 59.01 fps, the board at 15 kHz.
- or any number from 57 to 61.

The self-checks are flags of `mvc2dc.exe`, each a row of `port/sdl/check_flags.h`: the list of them, which flags make a run a test run and how a check ends are in [docs/self-checks.md](docs/self-checks.md).

The `MVC2_*` environment variables are the rows of one table, `port/env/host_env.c`, and [`ENV.md`](ENV.md) is that table as a page (`mvc2dc.exe --env-list=FILE` writes it). What several of them do, and the two predicates the code asks, are in [docs/environment.md](docs/environment.md).

`build/mvc2dc` is the Dreamcast alone, and what this fork builds by default.

The measuring switches and setup tokens are in [docs/measuring.md](docs/measuring.md).

- in training, the stage is the training room unless a pad holds LK at any moment from the end of the character select
  until the versus/loading screen (the start demo) begins: then the stage is one of the normal eight, drawn from the game's
  own `nlRand()` plus the frames counted since the boot (`stage_lk_*` in `src/sel_decide.c`), so a match's recording and
  replay give the same stage. Versus, arcade and network games are unchanged.
- `--training` (Dreamcast, Windows) boots into training mode's character select; `--training-check` runs the headless
  training self-test; `--dummy-check` runs the headless scripted-dummy, 10 character-specific state (`MVC2_CS_*`),
  menu layout, isolation, 8-slot dummy recording, facing, `.mvc2d` file validation, and frame-1 reversal
  self-test; `--input-check` runs the headless input and controls-screen self-test;
- `--training` boots canonically through the active patch into training's character select; the options, the button
  config and the training menu's settings (the saved `tr_*` ones over them) are carried through the boot. Nothing
  is recorded (training session recording was removed on 2026-12-04); save slots are kept from one stay in
  training to the next. A patch (`--patch <id>`, a replay's or a peer's) whose snapshot is not the struct the host
  reads (`MVC2_TRAINING_SNAPSHOT`, `MVC2_TR_DUMMY_INFO`: an older layout) shows no training displays and no dummy, and
  `mvc2.log` says so. From patch ABI 13 the patch reports the two sizes through the training API's `sizes`; an older
  patch is measured by calling its `get_snapshot` on a filled buffer before any game code runs
  (`patch_program_for_abi` in `port/sys/patch_dll.c`). That function also trims the tables of an older patch by the
  ABI table `abi_rows` (`MVC2_PATCH_ABI` in `port/include/mvc2_training_api.h` is the number, 15 today, which
  `tools/c/cmd/gen_patch_api.c` prints into the DLL): a member a patch's ABI predates is NULL in the host's copy, and
  the header states the layout rule for a new ABI step (a struct an entry fills never changes: a new layout is a new
  entry). ABI 15's `get_punish_info` (`MVC2_TR_PUNISH_INFO`, 128 bytes; `dc_training_get_punish_info` in
  `src/dc/training_api.c`) is live where `get_snapshot` is (a fight, and READY with `MVC2_CS_READY_SNAPSHOT`) and gives,
  per side, the punishes and counter hits landed, the frame of the latest of each and what the latest punish hit (its
  victim, `act_st`, animation, the recovery frames left and its total, whether it was risky); per fighter (indexed by
  work number) `phase` (`MVC2_TR_PHASE_*`: 0 none, 1 startup, 2 active, 3 recovery), `recovery_elapsed`,
  `recovery_left`, `recovery_total`, `risky` (a recovery of `MVC2_TR_RISKY_MIN`, 20 frames, or more; Ken's HP Shoryuken
  is, a jab is not), `invincible` (`MVC2_TR_INV_STRIKE` and `MVC2_TR_INV_NO_THROW` bits) and `invuln_left`
  (`MVC2_TR_INV_UNKNOWN`, 255, when it cannot be told). The game decides all of it (`src/pl_punish.c`; how in
  `docs/HOW_THE_GAME_WORKS.md`, "Counter hits and punishes"). A punish also shows the word PUNISH on the hitter's side;
  `MVC2_PUNISH_TRACE=1` logs each combo's first hit with its verdict, and the measuring probe's trace prints a `PUN` line
  each tick from it (`ports/docs/measuring.md`);
- `--training-char=XX` (or `--training-char XX`; XX a character id in hex, `00` to `3a`) is `--training`'s boot, with
  its settings carried the same way, and then the port picks the teams at the select with player 1's pad, drawing
  nothing and playing no sound, and the game goes on in the training fight. Player 1 is XX with `00` and `27` as
  partners (`05` in place of `00` when XX is `00`, `06` in place of `27` when XX is `27`); player 2 is `00`, `05`,
  `27`. The pick is `training_pick_teams` in `port/training/training_pick.c`, the one the movelist measurement's boot
  uses, and takes about half a second. The log says `training: started on character XX`. An id that is not a hex
  number from `00` to `3a`, or a character not on the select grid (Abyss's `18`, `19` and `1a`), logs why and leaves
  the game at training's character select, as `--training` does; a pick that fails on the way (the cursor never
  answers) logs why and leaves the game where it stopped;
- the match replay viewer opens a replay at the fight, having run only the select and loading before it. The
  keyframes are taken and the recorded hashes checked as the frames first run (played, held forward or jumped past),
  so a replay that does not re-simulate still opens and its bar shows DESYNC in red from the first mismatch; a jump
  past what has been played runs the frames up to it (about 0.6 ms each, with a progress screen when it is long). Up
  and Down move through its chapter list, Enter jumps to the selected one, PageUp and PageDown to the previous and
  next, B sets a bookmark, Space pauses, `.` and `,` step a frame on or back. Left held on either pad (or the
  keyboard's stick keys) rewinds and Right held plays forward, paused or not, at 1x; with LP at 1.5x, with HP at 3x,
  with LP and HP at 5x; a rewind stops at the fight's start. `-` and `=` set the speed of playing to 10%, 25%, 50%
  or 100% (slow motion), `0` back to 100%; a speed key also ends a pause. The sound plays only at 1x forward. A
  rewind starts from snapshots taken every few frames in the keyframe interval it is in, so each frame back costs a
  few frames run again; entering the next interval back runs that interval once (about 0.1 s, every 2 seconds
  rewound at 1x). F5 or F6 takes over P1 or P2 from the position shown (the pads, 32-bit as the game reads them,
  replace that side; the other side keeps playing the log, whose checks stop applying). During a takeover the
  playback's keys, bar and list are off and hidden, so the keyboard's keys, the arrows too, are the game's: F7 goes
  back to where the takeover began, and F5 or F6 again leaves it and returns there;
- replays are kept in a folder per pair of players and in it a folder per set:
  `replays/<P1> vs <P2>/<YYYY-MM-DD_HHMMSS>_<id>/<YYYY-MM-DD_HHMMSS>_<id>.mvc2r`. The stamp is when the match began,
  in local time; the id is a downloaded replay's server id (`R-` and 8 hex digits), or else the first 8 hex digits of
  the file's SHA-256. A set's folder is named after its first match, and a match goes on a set by the replay list's
  rule (the same two players on either side, less than 30 minutes after the last match ended). Opening the replay
  list moves the files older versions left in `replays/` into their folders (`replays/training/` is not touched).
  The list shows the sets, newest first, with their date, players, number of matches and score; Enter opens a set's
  matches, and its first row goes back. Online results are grouped by the same rule from their upload time.
  `--replay-store-check` is the self-test of the folders;
- a local versus match (Dreamcast, VS MODE from the game's menu) is recorded to its set's folder (above), one file
  per match. At the session's first versus select the port boots canonically into the same select once (a
  short pause) and keeps that state; each later match starts from it with no boot. The options (round time, speed,
  button config), each side's WIN/LOSE/DRAW record and a pending rematch are carried into every match and kept in its
  file. The file ends when the game is back at the select (after the prompt) or leaves versus, and a select with no
  fight keeps nothing. When the session leaves for the menus (QUIT, the reset keys), the game starts again normally,
  unseen, to the mode menu, so the memory card, the clock, the unlocks and saving are back; START is pressed for it
  only at the title and on the card screens that go on without saving (no card, card full), and a card that asks to
  make a file stops there for the player. Off in test
  runs unless `MVC2_RECORD_LOCAL=1`; `--versus-rec-check` is its self-test. The replay viewer opens a replay at its
  first match chapter (the match's intro): the select and loading before it run but are not shown, the seeks stop
  there, and the bar, the frame count and the replay list count from it. Replays are
  checked with the game's own state (RAM, `.data`, `.bss`), so they check the same on any build
  of the exe. A replay's carried state is checked whole by the patch's `check_carry` before it is applied
  (`replay_carry_check`, `replay_carry_apply` in `port/net/replay.c`); a patch of ABI below 7 has no `check_carry`
  (`abi_rows` in `port/sys/patch_dll.c` gives the host's copy of its match table six entries), so its carry
  is applied unchecked;
- `mvc2.exe` (built with `-DMVC2_ARCADE=ON`) runs the arcade's unless `--dc`, `mvc2dc.exe` the Dreamcast's always; no memory card unless `MVC2_VMU=FILE` (a missing file is a blank card);
  `eeprom.bin` and `backup.bin` in the current folder; only `MVC2_UNLOCK`, `MVC2_FREEPLAY` and `MVC2_REGION`, not `unlock =`, `freeplay =` or `region =`;
- after a console versus fight each player answers a prompt above their gauge: REMATCH, CHARACTER SELECT or QUIT.
  Both on REMATCH: the same teams, assists, colours, handicaps and stage, with no select. One on REMATCH and the other
  on CHARACTER SELECT: the select, where the REMATCH side keeps its characters and colours and picks only the assists.
  QUIT from either goes back to the mode menu;
- at the console versus select a player's SELECT (the pad's BACK, or 7 on player 1's keys) opens a box over their
  side for a name or a netplay player ID (`P-` and 8 hex digits): the stick moves on the letters, LP types, HP
  deletes, START keeps it, SELECT again closes it unchanged; the game gets none of that player's input meanwhile. The
  keyboard and IME also type into the box opened last, in any language (Enter keeps, Esc closes unchanged, Backspace
  deletes), and no key reaches the game while a box is open. A name holds up to 31 bytes of UTF-8. The local replays
  carry it: an ID as the player's ID, a name as `L-NAME`, so the replay list's sets keep named players apart (a name
  too long for the 16-byte ID is cut between characters, with a hash of the whole name after a `~`).
  `--vs-names-check` is its self-test, and `select` is a key in `MVC2_PRESS`;
- a netplay session (Dreamcast; from the netplay screen: a ranked match, a lobby, or serverless P2P) records **one
  replay per match**, filed in its set's folder like a local versus match (above). Each match is its own rollback
  session over the one open connection: when the game is back at the select (after the post-fight prompt) or leaves
  versus, both peers agree on the frame it ended at (a short exchange on the connection's control channel, repeated
  until answered, 10 s at most), save the file, reload the state kept from the first match's canonical boot and open a
  new session with the next match's seed (a pause of about a second). The match number `n` has the seed
  `mix(session seed ^ n * 0x9E3779B9)` (match 0 has the session's), the options and each side's record carry into the
  next file, and the two peers' files are the same but for `played_at_utc`. A match that ends early (a disconnect,
  QUIT in the fight, the program closing) is kept with no winner and `rules[0]` of its header `1`; one whose peers'
  checks differed is kept with `2`. The replay list shows them as `EARLY` and `DESYNC`. A session with no fight keeps
  nothing. Control and checksum packets count only from the peer's address and port (until the peer is known, which
  the serverless host learns from its first `PUNCH!`, none counts: no session sends them before); the state the peer carries into the next match is checked
  field by field before anything is written, and one the game cannot have ends the series with a message. If either
  side's `READY` says a player left, the series ends on both. A side that leaves repeats its `READY` every 100 ms
  until the other answers, 3 s at most. Chapters (KO marks) are stamped by the simulated frame, in re-simulation too,
  and a rollback drops those after its frame, so both peers' chapters match. Names are exchanged when the session opens; a side with none is `Host` (side 1) or `Guest` (side 2), and the
  server's player IDs, names and ratings from `match_start` are used when there are. QUIT after the fight, and a
  disconnect, end the series and open the netplay screen (F4) with the reason, not the mode menu; a session started
  from the command line (`--p2p`, `--synctest`) ends the program as before, and with no `--net-name` or `--net-bot`
  records only with `--record`, as one file. `--no-net-record` turns the recording off. Test options: `--net-name TEXT`
  (this side's name, as typed in the box), `--net-bot` (a scripted player plays whole matches: rematch, character
  select, quit), `--net-test-desync N` (flips a byte of this side's RAM at match 1's frame N, so the peers differ and
  the match is flagged `DESYNC`), `MVC2_NET_TEST_ROUND30=1` (a 30-second round at the first match, to see the carry),
  `MVC2_NET_TEST_AHEAD=1` (the wait for an input at a match's end is held, as for a peer ahead by the whole prediction
  window), `MVC2_NET_TEST_FAIL_OPEN=n` (match n's session fails to open); `tools/c/build/test_netplay_match [match|ahead|spoof|openfail|kill|desync ...]` (all by default) runs two
  instances over loopback through the `match`, `ahead`, `spoof`, `openfail`, `kill` and `desync` cases (GGPO's);
  `tools/c/build/test_netplay_gekko [rollback|delay|lag|desync|stress|trace|patch|patch_old|patch_mix|play_mix ...]` (all by default) does the same for the
  game's own GekkoNet session (`--host`, `--join`, `MVC2_NET_STRESS`) and writes a report (`ports/NETPLAY.md`, "Testing");
  `--netplay-match-check`
  runs three matches in one process (a synctest session each) and checks the files, a match closed mid-fight and one
  closed at the select, and `MVC2_NETSIM` with two instances (`--p2p side local peer --net-bot --record FILE`) gives
  files `FILE` and `FILE_m1`, `FILE_m2` (`_mN` before the extension; not filed in the replays folder);
- `MVC2_SYNC_DIAG=1` with `--synctest N` logs (`sync_diag:`) which savestate parts differ when a frame is
  re-simulated.

### Controls

Keyboard:

|                | Player 1               | Player 2 |
|----------------|------------------------|----------|
| move           | arrows                 | I J K L  |
| punch (L, H)   | A S                    | R T      |
| assist 1       | D                      | Y        |
| kick (L, H)    | Z X                    | F G      |
| assist 2       | C                      | H        |
| start          | 1                      | 2        |
| coin           | 5                      |          |
| extra L1, R1   | Q, W (default: A1)     |          |
| extra L2, R2   | E, 3 (default: A2)     |          |
| extra L3, R3   | 4, 6 (default: none)   |          |
| extra Select   | 7 (default: coin)      |          |

Controllers: the first one plugged in is player 1, the second is player 2. Buttons go by position, with the Xbox
letter in brackets:

| Button                         |                            |
|--------------------------------|----------------------------|
| d-pad, left stick              | move                       |
| West (X), North (Y)            | light, heavy punch         |
| South (A), East (B)            | light, heavy kick          |
| Start                          | start                      |
| L1, R1 (left/right shoulder)   | extra button (default: A1) |
| L2, R2 (left/right trigger)    | extra button (default: A2) |
| L3, R3 (left/right stick click) | extra button (default: none) |
| Select (Back)                  | extra button (default: coin) |

So on an arcade stick the top row punches and the bottom row kicks, like the cabinet. On the Dreamcast, the six
buttons (light punch to assist 2) are its X Y L A B R. A `gamecontrollerdb.txt` next to the executable adds
controllers SDL doesn't know.

| Key                          |                                                                   |
|------------------------------|-------------------------------------------------------------------|
| F1, Back + right shoulder, or L3 + R3 | controls screen (pauses the game)                        |
| F2                           | the arcade's test menu (arcade only)                              |
| 9                            | the arcade's service button                                       |
| F3                           | frame times and frame rate                                        |
| P, Pause                     | pause and carry on (P only when no control uses it; not in netplay) |
| F10                          | scaling: `aspect` (4:3), `integer` (whole multiples) or `stretch` |
| F11, Alt+Enter               | full screen, `desktop` or `exclusive` (`fullscreen` in mvc2.cfg)  |
| Escape                       | quit                                                              |
| Insert                       | training: save state to the selected slot                         |
| Home                         | training: load the selected slot                                  |
| Page Up / Page Down          | training: previous / next save slot (16 slots)                    |
| Delete                       | training: reset positions (Left/Right corner, Down center, none repeats; hold Delete to swap) |
| Start + Left/Right/Down (pad) | training: reset positions as with Delete (hold Start to swap); Start alone still pauses, on release |
| P                            | training: pause / unpause                                         |
| .                            | training: step one frame while paused                             |
| - / =                        | training: game speed -10% / +10% (10% to 100%)                    |
| 0                            | training: restore game speed to 100%                              |
| F12                          | training displays: toggle hitboxes / hurtboxes (training, playback, and replays) |
| Ctrl+1 / Ctrl+2 / Ctrl+3 / Ctrl+4 | training displays: toggle hitboxes / frame meter / input display / combat readouts |
| Ctrl+5 / Ctrl+M              | training: open / close the movelist overlay (Up/Down scroll, PageUp/PageDown page, Left/Right tab, Escape closes) |
| Ctrl+G                       | training dummy: toggle scripted guard on/off (restoring last non-off guard mode) |
| Ctrl+R / Ctrl+P              | training dummy: record (P1 pad drives P2) / play back active dummy recording slot |
| Ctrl+[ / Ctrl+]              | training dummy: select previous / next dummy recording slot (`Slot 1`..`Slot 8`) |

On the controls screen, Enter sets a control from the next key or button, Delete puts its default back, and
Escape closes; it also switches the renderer and the picture quality, opens `TRAINING DISPLAYS >` (where each of the
four displays — `HITBOXES`, `FRAME METER`, `INPUT DISPLAY`, `COMBAT READOUTS` — can be toggled by keyboard or gamepad
and persisted in `mvc2.cfg` as `tr_disp_boxes`, `tr_disp_meter`, `tr_disp_inputs`, `tr_disp_readouts`; the readouts
also list, under each side's, the moves of its combo that PDS counts, as `PLAYING.md` explains), opens
`FIGHT >` (training rules for both teams: `GAUGE` `NORMAL`/`REFILL`/`INFINITE` and `LIMITLESS C-TAGS`, on by
default, which lifts the one counter-tag per team member limit. A counter-tag costs 100% gauge in the first 600 fight frames and 250% afterward. `training_gauge` and
`training_limitless_ctags` in `mvc2.cfg`, handed to the game through ABI 8 `fight_rules`; the native `AUTO GAUGE`
row reads ON for `REFILL` or `INFINITE`; and `MUSIC`, the jukebox: `STAGE` for the stage's own song or any stage's
song, `STAGE 1` to `STAGE 8`, `FINAL STAGE` and `TRAINING STAGE` (the stages have no names in the data), played at once
and kept in `tr_jukebox` in `mvc2.cfg` (`stage` or the stage's number); the host module is
`port/training/training_jukebox.c`, the game's side `training_jukebox_host` in `src/sound.c` through ABI 10
`jukebox`, and the fight's load asks for the pick through `stage_stream_req`; the training stage's own song is the
one of stage 11; the boss's later forms' songs are not offered), opens
`TRAINING DUMMY >` (Page 3 in `port/sdl/menu_sdl.c`, with three sub-pages switched by `L1`/`R1` or `SUBPAGE`: `SCRIPTED (1/3)` in `port/training/training_dummy.c/.h` for
guard/pushblock/air & ground tech/incoming/variable counter/counter-tag (`COUNTER-TAG` `OFF`/`GROUND`/`INCOMING`/`SUPERJUMP`/`RANDOM`, with `PARTNER`, `ON HIT` 1st to 10th or random and `DELAY` 0 to 200 frames under it)/assist calls persisted as `td_*`; `RECORDINGS (2/3)` in `port/training/training_dummy_rec.c/.h`
for 8 facing-normalized slots, `ONCE`/`LOOP`/`RANDOM`/`WEIGHTED` playback, `AS RECORDED`/`INSTANT` timing,
`MANUAL`/`ON BLOCK`/`ON HIT`/`ON WAKEUP`/`ON TECH` reversal triggers, per-slot weights `0..10` as `td_rec_*`, and
`.mvc2d` export/import in `recordings/slot_1.mvc2d`..`slot_8.mvc2d`; and `CHARACTERS (3/3)` for the 11
character-specific states `MVC2_CS_*` — Ruby Heart buff, unfly (every flier), Rogue buff, Strider Ouroboros, Wolverine
charge, Juggernaut power-up, Silver Samurai install, Zangief mech, Colossus armor, Spiral install, Morrigan's Mirror
Image (on at no gauge cost, the drain still running; `src/pls03_mirror.c`) — set
through ABI 5 `port/include/mvc2_training_api.h` / `src/dc/training_api.c`, with native dummy
bypass `tr_dummy_bypass_host` in `src/pl_sw.c`, `src/pl_dmg.c`, and `src/pl_com.c`, tested by
`port/training/training_dummy_check.c` and `port/training/training_dummy_rec_check.c`), and opens `EXTRA BUTTONS` (where Left/Right
cycles each of `l1`, `r1`, `l2`, `r2`, `l3`, `r3`, `select` through `none`, `lp`, `lk`, `hp`, `hk`, `a1`, `a2`,
`up+a1`, `down+a1`, `up+a2`, `down+a2`, `dash`, `superjump`, `lp+hp`, `lk+hk`, `lp+lk`, `hp+hk`, `a1+a2`, `taunt`,
`coin`). `mvc2.cfg` keeps the controls (`p1 b1 = key:A, pad:x`; extra slots as `p1 l1 = key:Q, pad:leftshoulder` and
`p1 l1 action = up+a1`), and the settings, the scaling and the window's size. Its `SYSTEM >` page has full screen, the
sound's output, mode and volume (`volume` in `mvc2.cfg`), `UNLOCK ALL` and `REGION` (`unlock` and `region`; both wait
for a restart), netplay, the arcade's test menu, a restart of the game and the exit.

The game's own training pause menu has the same training options, and `TRAINING MENU` opens them at once (no first
page, no Right): a page (`training_menu_5` in `src/pl_sw.c`, port only) with seven tabs on a strip. `MENU` holds
`RESUME`, `RESTART` (the fight again from its start, with `training_restart_host`), `CHARACTER CHANGE` (back to the
character select, still in training, with the rules kept: the game's own restart, `training_restart`), `DUMMY CONTROL`
(the native page 1: `DUMMY`, `COMPUTER` or `SECOND PLAYER`; Left/Right choose, LK applies and goes back to the select
as the native page does) and `EXIT TRAINING` (the native `QUIT TRAINING?` window, which comes back to the page on NO).
`DISPLAYS` is the four displays and the movelist; `FIGHT` is the gauge and limitless counter-tags, the native page 2
(`DELAY HYPER FREE`, `DAMAGE DISPLAY`, `MASH LEVEL` 0 to 7, `DAMAGE LEVEL` 50% to 200%, `GAME SPEED` as the character
select names it) and the native page 4 (the dummy's stance, guard, air recovery and partner change, greyed unless the
other side is the dummy); grouped as `DUMMY` are `SCRIPTED`, `RECORDINGS` and `CHARACTERS` (page 3's sub-pages; only
the states of characters on either team are listed, and a line says so when there are none, in F1's page too);
`KEYBINDS` lists the training hotkeys with their keys as they are now (save and load state, slot, reset, freeze, step,
speed, record and play the dummy, the displays, the movelist, the note, the replay takeover, player 1's pause button
and F1), from the key names in `port/training/training_keys.h`, which the code that takes the keys uses too. Row 0
(the strip) picks the tab with Left/Right; Up/Down choose a row, Left/Right change it, LK selects (REC, PLAY, CLEAR,
EXPORT, IMPORT) and HK closes the menu and goes on with the fight. The page is a glass panel over the dimmed fight: the chosen row sits on a
tinted bar, its value shows as pips (one per choice), an ON/OFF switch or a bar (a wide number), a greyed row does
nothing now, and the chosen row's one-line description is under the rows (`draw_game_page` in `port/sdl/menu_sdl.c`,
whose head says how a row is described). REC and PLAY start only in a live fight (`training_dummy_rec_start`,
`training_dummy_rec_play`), and the pause holds it: on this page they answer with a message, and `Ctrl+R` /
`Ctrl+P` or F1 start them. The game keeps the tab and row and reads the pad; the host acts through the same
row code as F1 and draws the page on the training HUD layer, through ABI 7's `menu_page` / `menu_page_set` and ABI 9's
`menu_native` (the native settings, the commands, whether a character is on a team) in
`port/include/mvc2_training_api.h`, so the two menus show and set the same values. F1's Delete (put the default back)
has no in-game key. In training the pause leaves the music playing (`pause_music_hold` in `src/pl_sw.c` skips
`adx_pause` when `Sys->home_mode` is `HOME_TRAINING`; the other modes hold it), so the jukebox row's song is heard
while the menu is open. The character states are read and set while the game is paused too (`tr_fight_or_held` in
`src/dc/training_api.c`), on both menus.

**Saved training settings.** Every training setting except the character states (`CHARACTERS`) is written to
`mvc2.cfg` when it changes, from either menu, and comes back when a training session starts:

- the displays: `tr_disp_boxes`, `tr_disp_meter`, `tr_disp_inputs`, `tr_disp_readouts`, and `tr_disp_movelist` (the
  movelist is left open or shut; the first live fight of a training session opens it again if it was open, and Esc
  or Ctrl+5 shuts it and saves that);
- the fight rules: `training_gauge` (`normal`/`refill`/`infinite`, which is the native `AUTO GAUGE` row) and
  `training_limitless_ctags`;
- the scripted dummy: `td_guard`, `td_pushblock`, `td_air_tech`, `td_ground_tech`, `td_incoming`, `td_vcounter`,
  `td_counter_tag`, `td_ct_partner`, `td_ct_hit`, `td_ct_delay`, `td_assist_slot`, `td_assist_type`,
  `td_assist_trig`; and the recordings' play options `td_rec_slot`, `td_rec_mode`, `td_rec_timing`,
  `td_rec_trigger` and `td_rec_weights`;
- the game's own pause pages, in `port/training/training_persist.c` (the host reads `training_work` through
  `get_settings` and writes each change): `tr_stance`, `tr_dummy_guard`, `tr_air_recover`, `tr_dummy_change` (the
  dummy's sub-menu), `tr_damage_disp`, `tr_renda_level`, `tr_damage_level`, `tr_game_speed`, `tr_delay_hyper_free`
  (the settings page; its numbers are the row's choices counted from 0). Not `DUMMY MODE` (dummy, computer, second
  player), which also decides who plays the other side and restarts the fight.

The numbers of these settings (how many values each takes, its default, its place in the blob's tail) are one table in
the game, `training_setting_tbl` at the end of `src/pl_sw.c`. The game's own pages, `training_init` and the blob
(`get_settings`, `set_settings`) read it, and ABI 14's `settings_table` gives it to the host: at the first tick that finds
the entry `training_persist.c` takes the maxima, the defaults and the tail positions from it (and the measuring harness
the auto gauge's byte, through `training_persist_gauge_index`), reads the `tr_*` keys again against them and the FIGHT
tab's counts (`nat_max` in `ports/port/sdl/menu_sdl.c`) follow. A patch of an older ABI has no such entry, and
`training_persist_init` runs before any patch is loaded, so the host keeps today's numbers (`tp_max_own` and the others)
for them. To add a setting: a field of `TRAINING_WORK`, one row of the table with the count in `include/system.h`, a line in
the page that shows it (`training_menu_2` or `_4`), and its label in the FIGHT tab. With `MVC2_TRAINING_PERSIST=1` the
host logs once, at the first live fight, `training_persist: settings blob N bytes, fnv1a H, tail ...`
(`tools/c/cmd/test_training_settings.c` reads it).

The game starts a training session from them through ABI 11's `set_saved` (`training_init` in `src/pl_sw.c`, training
mode only: versus and netplay never read them, and training is off in netplay). The `SET TO DEFAULT` rows (F1 and
the game's pages) put the saved values back too. A canonical boot clears what the game holds, so a replay starts
from the game's defaults plus the settings carried in its file. A `--training` (or `--training-char`) launch fills the settings it carries
through its canonical boot from the saved ones (`training_persist_carry`), and `set_settings` keeps the carried
values for the training start that follows the boot. A test run keeps its own settings unless `MVC2_TRAINING_PERSIST=1`.

## Messages to the running game (`RELOAD`)

A running game listens on a UDP port of `127.0.0.1` and writes its number to `mvc2_ipc.port` in the config folder
(beside the program unless `--config` or `MVC2_CONFIG` says otherwise; `port/net/uri_ipc.c`). Two messages are taken:
`JOIN <uri>` (a second launch handing over a netplay link, answered `ACK`) and `RELOAD XX`, which the move editor's
"Push Edits to Game" sends.

`RELOAD XX` (`XX`: the character id in hex) reads `PLXX_DAT.BIN` of the disc folder again in the fight, for every
fighter of both teams that holds the character (`port/training/training_reload.c`; the game's side is
`dc_training_reload_char` in `src/dc/training_api.c`, ABI 12's `reload_char`). The fighter's pointers into the file,
palette and sprite set are set up again, the training round is reset (a move in progress ends), the save state slots
are cleared (a slot holds a copy of the RAM with the old data), the movelist page of the character is read again and
the screen says `DATA RELOADED`. Sounds, the other picture files and portraits are not read again.

The answer is one line, sent back to the sender and written to `mvc2.log` after `reload: `:

- `RELOAD XX OK: read again for N fighter(s); fight reset, save slots cleared`
- `RELOAD XX NO: <reason>`: not a character id; a netplay session or a replay; not training mode; a menu, test mode,
  the netplay screen or the pause; a training reset still running; the game still reading files; no live training fight (character select, loading,
  the round's start or the pause menu); the character on neither team; a build without the call; its data file missing,
  or not a file the fighter's buffer takes.
- `RELOAD NO: the message is RELOAD XX (XX: the character id in hex)` for anything else that starts with `RELOAD`.

## Movelists (Ctrl+5 / Ctrl+M, or `F1 -> TRAINING DISPLAYS >` -> `MOVELIST`)

In a training fight Ctrl+5 or Ctrl+M opens the frame data of the P1 point character, in `port/training/training_movelist.c`. The tabs are
`ALL`, `NORMALS`, `SPECIALS`, `HYPERS` and `INFO` (assists with their team hyper, unique traits, notes). Up/Down scroll, PageUp/PageDown
turn a page, Left/Right change the tab and Escape closes it. The page follows the character you tag in. Each row shows startup,
active, recovery, hit and block advantage and its properties (`Projectile`, `Invuln:1-13F`, `Armor`, ...), and a `[M]` (measured in the game),
`[C]` (computed from the character data) or `[-]` (no data) mark. Strider's wall follow-ups are listed under Kabe Hari Tsuki, indented with `>`.
The overlay never changes `mvc2.cfg`, and it is off during netplay and replays.

The pages are the 59 `movelists/char_XX.ml` files installed next to the executable (from `port/dist/movelists/`), generated by
`tools/c/build/gen_movelists` from the move editor's data (read by `tools/c/lib/frame_data*.c`) and the hand-written
`tools/move_editor/move_overrides/char_XX.json` (names, traits, assist notes, measurement hints). It also writes `docs/movelists/*.txt`,
the measurement jobs, one file per character (`tools/movelist_measure_jobs/char_XX.txt`), and a computed-versus-measured report, one file per character (`docs/movelists/mismatches/char_XX.json` and `char_XX.md`, with an `INDEX.md`). `tools/c/build/gen_movelists --check` verifies them.
`tools/c/build/measure_movelists --all` (or `--chars 00,05`, or `--moves 14:sp_seiten:HP` for single moves by their `docs/movelists/mismatches/` key `<char>:<move id>`) measures the moves in the game, with `mvc2dc.exe --measure-movelist=<jobs> --measure-out=<out>`
(`port/training/training_measure.c`, with `training_measure_input.c` for the input tokens, `training_measure_setup.c` for the setup tokens and `training_measure_io.c` for the job and results files), in batches with no window focus, and merges the results into one file per character, `tools/movelist_measured/char_XX.txt`, which the generator reads.
With `--moves` only the rows asked are measured and replaced, and only their characters are regenerated; with `--chars` the regeneration rebuilds the measured characters and every other character whose inputs changed (`gen_movelists --changed`), with `--all` all 59.
`--out-dir DIR` writes only the rows of this run, one `DIR/char_XX.txt` per character in the format of `tools/movelist_measured/` (the folder is made if missing, and a measured character's earlier file in it is replaced), and writes nothing in the repository: no merge into `tools/movelist_measured/` and no regeneration (it implies `--no-gen`); the move editor's "Try this move" reads them. `--p2 A,B,C` sets `MVC2_MEASURE_P2` (player 2's team, three hex ids from `00` to `3a`) for the game the tool starts; any other value is a usage error (exit code 2) before anything runs.
`--cancel-file PATH` makes the run stoppable from outside (the move editor's Cancel creates the file): the tool looks for PATH before each batch and while the game runs; once it exists the game is stopped, no further batch starts, nothing is merged, written or regenerated, and the tool prints `CANCELLED` and exits with code 3. From its `measured ` line on the results are being written and PATH is no longer looked for.
A measured value wins over the computed one. A move the harness cannot measure keeps its computed value.
A job's setup is a comma separated list of tokens, and the list is `port/training/training_measure_fmt.h` (the harness reads each token through its macro there, the generator and the editor's setup field write them through the same macros). Without a value: `close` (the placement default; nothing reads it), `mid`, `left`, `swap`, `gauge_off`, `close_in`, `control_entry`, `non_attack`, `contact_move`, `point_blank`, `skip`, `probe`, `no_idle`. With a value after the colon: `gauge:N`, `cs:<kind>:<a>[:<b>]`, `dash_at:N`, `dash_again:N`, `p2:<digit>`, `gap:N`, `charge_back:N`, `charge_down:N`, `air:N`, `air_fwd:N`, `control_phase:N`, `tail:N`, `guard:N`, `range:near|far`, `pre:<input>|<frames or wait_act>`, `form:dark` (the only form the harness enters; Zangief's mecha and Juggernaut's giant are entered by their own `pre:`), `dummy:<opt>:<val>`, `p2tag:<n>:<len>`, `p2mash:<n>:<len>`, `p2pbgc:<delay>:<len>:<keys>`, `p2at:<tick>:<keys>:<len>` and the probe tokens of the recordings, `vit1:N`, `vit2:N`, `vit1b:N`, `vit1c:N`, `vit2b:N`, `vit2c:N`, `seed:N`, `type1:a,b,c` and `type2:a,b,c` (the three assist types: the check takes the two digits after the token as its own), `onhit:<keys>:<delay>`, `ko:<side>:<n>`, `gauge2:N`, `pos:<p1x>:<p2x>[:<p2y>]`, `fillworks:N`, `shot:<every>:<limit>[:<start>]`, `on:<event>:<delay>:<chain>`, `p2on:<event>:<delay>:<chain>`, `set:<tick>:<item>:<value>[:<len>]` and `seton:<event>:<delay>:<item>:<value>[:<len>]` (and `noheal`, without a value). A setup with another token, a token that needs a value and has none, a `form:` or `range:` value the harness does not know, or more than 2047 bytes is refused where the text enters: `gen_movelists` stops and names the move (`gen_render_jobs`), the editor's setup field shows the error (`override_edit_set_field`), and the harness, for a hand-written job file, does not measure the job and writes the row with the status `BAD_SETUP` and the reason as its note (the generator's own row stays, as for every status that is not `OK`). The harness also logs a `MEASURE_MOVELIST FAIL line N:` line for a JOB line with fewer than six fields or before any CHAR line, which it drops. A field over 2047 bytes, a job line over 8191, or a probe token or `h:` input token that is malformed (`ko:3:1`, `h:6:0:LP`) is not a `BAD_SETUP` but a `JOBERR` (above): the job is not run and its row is `SKIP`; a malformed token is looked at first, then an unknown one.
An air chain row (j.LP / j.LK, then j.MP / j.MK) whose chained press never touches a standing P2 (the light normal reaches him only on the last frame of the fall) falls back to an airborne P2 (`p2:8`, `tm_air_dummy_chain`): it measures the chained normal's startup only (note `air_dummy`; `chain_whiffed` when the chained box found nothing and its first box is taken without a contact), and its hit and block advantage stay `-` and its active frames and recovery the generator's.
All 56 playable characters have curated `[FULL]` pages (`full_page: true` in their override file) with in-game `[M]` measurement; the 3 unselectable Abyss forms (18..1a) keep the automatic `[C]` pages. `mvc2dc.exe --movelist-check` is the headless self-test.

F2 opens the arcade's test menu: game data and settings (difficulty, damage, timer, continue, game speed and so on),
plus free play. Arrows choose, Enter sets, Escape goes back. SAVE & EXIT writes `eeprom.bin` (and `freeplay = on`
or `off` in `mvc2.cfg`), and the game restarts with the new settings. On the 3DS, the bottom screen's DIP button
opens it.

`unlock = all` in `mvc2.cfg` (or `MVC2_UNLOCK=1`) lets you pick every character, colour and stage. Your saves still
only keep what you really unlocked.

Saves sit next to the executable: the Dreamcast memory card is `vmu_save_A1.bin` (a 128 KB VMU image, the same as
Flycast's), and the arcade's settings and bookkeeping are `eeprom.bin` and `backup.bin`.

## Linux (32-bit x86 and ARM)

Switched off in this fork: the build stops unless it gets `-DMVC2_OTHER_PORTS=ON`, and it is unsupported. Without
`-DMVC2_ARCADE=ON` it makes the Dreamcast version alone.

On x86 it is the PC build for Linux (a Steam Machine, or any x86-64 system with 32-bit libraries): `i686`, as on
Windows. The release's is built in `tools/linux/Dockerfile`'s image (Debian bullseye's i386 gcc, so glibc 2.31, and
SDL 3.4.2 built there) by `sh tools/linux/build.sh VERSION OUTDIR`, which writes `mvc2-linux-VERSION.tar.gz`: the
Windows zip's files, with `MvC2-VERSION-i686.AppImage` for the executables (`mvc2`, its RPATH `$ORIGIN`, beside
`libSDL3.so.0` and the `libxkbcommon.so.0` that SDL's Wayland needs, with `tools/linux/mvc2.desktop` and the icon,
behind AppImage's type-2 runtime). Run from an
AppImage (`$APPIMAGE`), the game keeps its data, `mvc2.cfg` and saves in the AppImage's folder. Elsewhere, with
gcc's 32-bit libraries and an i686 SDL3:

    cmake -G Ninja -B build-linux -DCMAKE_C_FLAGS=-m32 -DCMAKE_PREFIX_PATH=SDL_PREFIX
    ninja -C build-linux

Drawn in software, its frames match Windows' bit for bit.

32-bit ARM (`armhf`: a Raspberry Pi's 32-bit OS, the MiSTer's Cortex-A9) builds natively or with a cross compiler,
against SDL3 or SDL2. Cross-building from Debian, with SDL built for `armhf`:

    cmake -G Ninja -B build-arm -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=armv7l \
          -DCMAKE_C_COMPILER=arm-linux-gnueabihf-gcc -DCMAKE_C_FLAGS="-mcpu=cortex-a9 -mfpu=neon" \
          -DCMAKE_FIND_ROOT_PATH=SDL_PREFIX -DMVC2_OTHER_PORTS=ON
    ninja -C build-arm

Main RAM goes at 0x0C000000 like on Windows; if it can't, the game says so and stops. Stick to plain `armv7-a`, like
the distros do: with a `-mcpu` that has hardware division (Cortex-A7, A15, A53), a remainder by zero gives the
dividend instead of 0, which isn't what the arcade does.

## 3DS (devkitARM, libctru, citro3d)

Switched off in this fork: the build stops unless it gets `-DMVC2_OTHER_PORTS=ON -DMVC2_ARCADE=ON` (the 3DS front end has
only ever been built with both programs), and it is unsupported.

One build for the Old 3DS and 2DS, which on a New 3DS also turns on the faster CPU. With `DEVKITPRO` set:

    cmake -G Ninja -B build-3ds -DCMAKE_TOOLCHAIN_FILE=port/cmake/3ds-native.cmake -DMVC2_OTHER_PORTS=ON -DMVC2_ARCADE=ON
    ninja -C build-3ds

That makes `mvc2.3dsx`, plus `mvc2.cia` if `makerom` and `bannertool` are on the path. On an Old 3DS the arcade
version needs the CIA: it asks for the 80 MB memory mode, which leaves room for a ROM cache. The 3dsx only gets
64 MB, so there it runs just the Dreamcast version.

`-DOLD_3DS_TEST=ON` makes the Old 3DS test build. It runs on a New 3DS like an Old 3DS would: its own title, no
faster CPU, and only an Old 3DS's memory (64 MB as a 3dsx, 80 MB as the CIA).

Everything lives in `sdmc:/3ds/mvc2`: `mvc2.cfg`, `roms/mvsc2` and `disc` like on the PC, and `mvc2.log`. The first
start unpacks the ROM set into one file, `roms/mvsc2/mvsc2.bin` (136 MB).

The GPU draws at 320 by 240, 1:1 in the middle of the top screen.

- `scale = stretch` (or `MVC2_STRETCH=1`) stretches it across.
- `render = exact` draws at 640 by 480 and halves it (slower).
- `wide = on` (or `MVC2_WIDE=1`, the default on a New 3DS) uses all 800 columns of the top screen: 640 by 240
  between the pillars, or 640 by 480 halved down the screen with `render = exact`.

Test runs read `env.txt`'s `NAME=value` lines as environment variables (`MVC2_FRAMES`, `MVC2_SHOT`, `MVC2_PRESS` work
like on the PC).

## PSP (pspdev)

Switched off in this fork: the build stops unless it gets `-DMVC2_OTHER_PORTS=ON` (`psp-cmake -G Ninja -B build-psp
-DMVC2_OTHER_PORTS=ON`), and it is unsupported.

The Dreamcast version alone, for now: the arcade's needs 32 MB of game RAM, more than the PSP has to spare. A PSP-2000,
PSP-3000 or PSP Go (64 MB) with custom firmware; [PSP.md](PSP.md) has the rest.

## Which game it runs

`mvc2dc.exe`, the fork's build, runs the Dreamcast version and looks only for the disc's files; the rest of this section
describes `mvc2.exe`, which holds both programs and is switched off (`-DMVC2_ARCADE=ON` builds it). At start-up `mvc2`
looks for each version's data, checking that the files are there with the right sizes
(it does not read them through):

- **Arcade:** the MAME `mvsc2` set (`epr-23085a.ic11` and `mpr-23048.ic17s` to `mpr-23084.ic32s`), or its
  `mvsc2.zip` in the folder or next to it. The first start unpacks the zip into `mvsc2.bin`.
- **Dreamcast:** the USA disc's files (`1ST_READ.BIN` and the rest), or an image of the disc: a `.chd`, a `.gdi`
  with its tracks, a `.cue` with its `.bin`s, an `.iso` of track 3, or track 3's `.bin` alone.
  - The PC reads images in place, except a CHD, which it unpacks once (`MVC2_DISC_CHD=1` reads a CHD in place).
  - The handhelds unpack any image once (`MVC2_DISC_IN_PLACE=1` reads it in place, `MVC2_DISC_CHD=1` a CHD too).
  - Unpacking writes each file as `NAME.part` and renames it when done, `1ST_READ.BIN` last, so a stopped unpack
    just starts again.
  - On the PC, Linux and MiSTer, once the game has started, a background thread reads the disc's files into memory
    (177 MB), like the arcade's ROM, so loads never wait on the disk. The system can take that memory back if it
    needs it. On the MiSTer, a CHD's unpacked pieces are kept and dropped when memory runs low. It doesn't change
    the game's timing or netplay. `MVC2_DC_HOLD=0` turns it off, and the CMake option `MVC2_DC_HOLD=OFF` builds
    without it. On Windows, with the disc as a folder of files, the read-ahead is `MVC2_DISC_WARM`'s thread
    (`dc_gd_warm.c`, see Test runs below) and `disc_hold`'s thread starts only with `MVC2_DC_HOLD=1`, so that two
    threads do not read the same files.

If it finds one version, it runs that. If it finds both, it asks which to play, once, and saves the answer in
`mvc2.cfg` (`mode=arcade` or `mode=dc`). `--arcade` or `--dc` picks one for a single run. If it finds neither, the
window says what each version needs and where to put it; press Enter to look again.

Where it looks, first match wins:

1. a `FOLDER` on the command line (for the version `--arcade` or `--dc` picks, or for whichever version is in it);
2. `MVC2_ROM` or `MVC2_DC_DISC`;
3. `arcade =` or `dc =` in `mvc2.cfg`;
4. `roms/mvsc2` and `disc`.

`mvc2.cfg` is in the executable's folder, and folders named in it are relative to that folder too. Folders on the
command line or in environment variables are relative to the current folder. For example:

    # where each version's data is, and which to start when both are found
    arcade = D:/games/mvsc2
    dc = D:/games/mvc2-disc
    mode = dc
    render = exact
