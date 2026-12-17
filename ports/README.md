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
  routine the port lacks yet. It reads the objects of the link (the response files `gen_host_game.rsp` and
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

The game's C, symbols and pointer tables come from the folder above. To use a separate checkout of the decomp, pass
`-DMVC2_DECOMP=FOLDER` and make its tables with `tools/pointers.py` (and `PROGRAM=dc`).

`cmake --install build --prefix FOLDER` makes a folder to play from: the executable (`mvc2dc.exe`, and `mvc2.exe` with
`-DMVC2_ARCADE=ON`), SDL's DLL, the signed patch folder, the movelists, `PLAYING.md` and a sample `mvc2.cfg` (kept if
the folder has one), from `port/dist`, and `licenses/unifont/`. On Windows the install signs the patch folder with
`tools/c/build/sign_patch_manifest.exe`: build `tools/c` first (`tools/c/README.md`), or the install stops and names the
missing program. When the prefix has a `disc` folder, the install also runs `tools/c/build/char_dat_build.exe` for every
character outside Abyss (every `data/char_XX.c` but ids 18, 19 and 1a): it rebuilds that character's `PLxx_DAT.BIN` from `data/`
(and the sprite recipe `data/sprites/char_XX.txt`, where there is one) and writes it only when it differs, so a disc folder
the move editor has not saved into gets the mod's data of every character. A character whose data the tool cannot read stops
the install and is named. The install prints one line for each file it rebuilt and a last line with the counts
(`character data: 56 characters checked, 0 rebuilt`); a second install changes nothing (`docs/SPRITE_TOOLS.md`).
The install also runs `tools/c/build/state_list_check.exe` (GekkoNet's state list against the build's names, `ports/NETPLAY.md`, "The state list"): it stops when a line of `port/naomi/state_mod.c` names nothing in the build or when more bss than it allows is named by no line.

Every host build compiles `gen_unifont` and, for a Windows target, `gen_patch_api` from the standalone
`tools/c/host` project (six source files: `util.c`, `input_log_stub.c`, `sha256.c`, `proc.c` and the two generators),
under the port's build directory (`host-gen/build` on native Windows, `host-tools/build` for the other hosts).
Native Windows uses the port's compiler; the other SDL builds use a native host compiler (`MVC2_HOST_C_COMPILER`),
not the target compiler. The host needs CMake 3.21 or newer, zlib and libunistring (and OpenSSL Crypto for the patch
API generator on a non-Windows host), and no PCRE2. The project does not link the tools library: `input_log_stub.c`
defines the two `input_log_note_*` calls that `util.c` makes as empty functions, because neither generator writes a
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

The self-checks are flags of `mvc2dc.exe`, and each is a row of `port/sdl/check_flags.h`, which also says which flags make a run a
test run and which words after a flag are its own (a `--` flag that has no row is logged as unknown). A check runs once the game has
started and ends the program with its exit code. Every check and `--headless` (or `MVC2_HEADLESS`, which `0`, `off`, `no` or `false` leave off; it used to be on whenever it was set) is a test run: a hidden window on
the soft renderer, no audio or gamepad, no focus, and `mvc2.cfg`'s window settings left alone. `MVC2_FRAMES` is another thing: it also
leaves the player's unlocks and memory card alone and lets `MVC2_CLOCK` act. Tests keep setting
`MVC2_FRAMES` (`.agent/rules/headless-test.md`): the table is a second safety. `mvc2dc.exe --check-list=FILE` writes the list below and exits (a
byte-for-byte copy of it: `sed -n '/^<!-- check-flags: begin/,/^<!-- check-flags: end/{//!p}' README.md | cmp - FILE`):

<!-- check-flags: begin -->
- `--savestate-check` (or the variable `MVC2_SAVESTATE_TEST`): the save state's round trip: save, run on, load, run again, and the two must agree
- `--patch-check`: the patch DLL loader's self-test
- `--training-check`: training mode's self-test
- `--dummy-check`: the scripted dummy's self-test
- `--measure-movelist`: the movelist measuring run: `--measure-movelist JOBS OUT`, or `--measure-movelist=JOBS --measure-out=OUT`
- `--vs-names-check`: the versus names' self-test
- `--versus-rec-check`: the versus recording's self-test
- `--netplay-match-check`: the netplay match loop's self-test
- `--replay-chapter-check`: the replay chapters' self-test
- `--text-check`: the menu text's self-test (case, shaping, the text field)
- `--display-check`: the training displays' self-test (hitboxes, meter, input display, readouts, the replay overlay)
- `--movelist-check`: the training movelist's self-test
- `--replay-store-check`: the replay folders' self-test
- `--replay-sets-check`: the replay sets' self-test
- `--input-check`: the input and controls screen's self-test
- `--replay-verify`: `--replay-verify FILE` plays a replay and checks its hashes
- `--takeover-test`: `--takeover-test FILE` takes over a replay's side part of the way and checks it
- `--ui-smoke-test`: the netplay screens' smoke test
- `--headless` (or the variable `MVC2_HEADLESS`): a test run with no check: the window hidden
- `--synctest` (or the variable `MVC2_SYNCTEST`): a GGPO synctest session of 1500 frames (`--synctest N`, with `MVC2_FRAMES` not set)
<!-- check-flags: end -->

The `MVC2_*` environment variables are the rows of one table, `port/env/host_env.c`, and [`ENV.md`](ENV.md) is that table as a page (`mvc2dc.exe --env-list=FILE` writes it, and `tools/c/build/test_env_list.exe` checks it, with every `MVC2_` name the tools and scripts of this repository use): for each name its kind, its truth rule (the rules differ: `MVC2_HEADLESS=0` still turns it on), who reads it and what it does. A variable that starts with `MVC2_` and has no row is logged once at start-up (`env: MVC2_X is set but no row ...`), so a misspelt switch is no longer ignored in silence. A new switch is a new row, and its page is written again. The code reads them through `host_env_str`, `host_env_int` and `host_env_on` (`port/env/host_env.h`), once each. `host_test_run()` (the hidden window, the soft renderer, no audio: any check, `--headless`, `MVC2_HEADLESS` or `MVC2_FRAMES`) and `host_scripted_run()` (`MVC2_FRAMES` is set: the player's files are left alone) are the two predicates the code asks.

`build/mvc2dc` is the Dreamcast alone, and what this fork builds by default. Test runs show no message boxes and run as fast as they can unless
`MVC2_FPS` is set:

- `MVC2_FRAMES=n` stops after n frames; `MVC2_SHOT=n,m,...` saves those frames as `shot_n.bmp` (on the GPU, the
  window's picture at 640 by 480; with a HUD on, the frame with the HUDs drawn over it on the CPU;
  `MVC2_SHOTVIEW=1` (GPU) saves the GPU's view at its own size instead, the HUDs drawn in the same way;
  `MVC2_SHOTWINDOW=1`, on any renderer, saves the window's own picture at 640 by 480 with the HUDs as the window
  draws them; `0`, `off`, `no` or `false` leave it off, though it used to be on whenever it was set); a test run keeps
  its window hidden (`MVC2_SHOW_TEST_WINDOW` set to anything but `front` shows it minimized, without taking focus;
  `front` shows it on screen, in front, and lets it take focus; the window made anew after OpenGL is shown the same
  way);
- `MVC2_LATE=ms` (a test run) waits that long in every frame before it is shown, so that the frames come late;
- `MVC2_DISC_WARM=1` or `0` (Windows, the disc as a folder of files) turns the disc's warm-up on or off: a thread
  below normal priority opens, reads through and closes the files of the patch's overlay folder and of the disc folder
  (not its subfolders, nor a file over 64 MiB such as `DUMMY.DAT`), each pass the overlay's first, in three passes:
  what the boot and the menus open, then the characters' `PL*` files, then the rest. The first open of a file that
  the virus scanner has not seen (a copy just made, for one: how long the scanner remembers a file was not measured)
  costs the opening thread about 7 ms whatever its size, and a fight's load opens several on the game's thread; once
  the warm-up has passed (about 5 s for a disc's 181 MiB not yet seen, on an SSD; a tenth of a second for one already
  seen), an open costs about 0.1 ms and the read comes from the file cache. On in a normal run, off in a test run
  unless this says. The log says when it started and, once done, its files, MiB and seconds and when each pass ended,
  `(stopped)` when the game ended or the disc was opened again first. The game's reads and its pictures are the same
  with it and without;
- `MVC2_PRESS=n:key,...` has player 1 press start, up, down, left, right or b1 to b6 at frame n, and
  `n:coin` puts a coin in; `n:pause` pauses and, `MVC2_PAUSE_TURNS` (60) turns
  later, carries on again (`P` or `Pause` pauses a play by hand, not in netplay or while a replay plays); `n:soft` and `n:gpu` change the renderer once
  frame n is shown, as the settings menu does; `n:minimize` and `n:restore` minimize the window and bring it back
  once frame n is shown, each with a line in the log (a test run's hidden window stays hidden and is only taken as
  minimized; a window shown with `MVC2_SHOW_TEST_WINDOW` is put on screen by a restore);
- `MVC2_SPLAT_TRACE=1` logs a `WALLSPLAT` line in `mvc2.log` for each step of a wall splat (`src/pl_bounce.c`): `start`
  at the hit or the throw's release (the attack, `throw=1` for a throw, the side, the units the screen could still
  scroll, the victim's place and launch), `stick` at the wall (with the count in the combo), `slide` when it starts
  down, and `down` at the floor; and a `dmg` line for each hit of the move after it (the fighter behind the hit, the
  attack, the combo's hit count, `pct=` the damage percent the combo left the hit, `row=` its row damage, `heavy=1`
  when it is a heavy hit and gets the step of the move's first hit, and `to=` the step it got)
  and for the hit of another move that ends the rule (`end`, with the percent that hit keeps);
- `MVC2_PB_TRACE=1` logs a `PUSHBLOCK` line in `mvc2.log` when a pushblock starts (`start`: the defender's side and work,
  `red=1` for a Red Pushblock, `asked=1` when one was asked for, `air=1` in the air, the gauge in points before and
  after) and one for each fighter each step moves (`step`: its work and team slot, `dx=` the shove that step applied,
  0 at a wall, and `x=`); at the push's end an `end` line (`stun_left=` the guard stun a blow guarded in the push still
  had, `arm=11` when that opens the PBGC window: 11, less the one the same update's timers take, leaves 10 updates),
  a `take` line when the first action in the window takes the PBGC frames (`act=` its action), and an `inv` line for
  each of those 6 frames (`left=`) (`src/pl_pbgc.c`, `src/pl_main.c` for the take and inv lines, `docs/HOW_THE_GAME_WORKS.md`, Red Pushblock and Pushblock guard
  cancel);
- `MVC2_PDS_TRACE=1` logs a `PDS` line in `mvc2.log` for every hit of a move flagged for PDS (its use in the combo, its
  damage percent and its step), for the damage after the percent and for the reaction a step leaves;
  `MVC2_PDS_TEST=1` flags Ryu's six standing normals as one move, Ken's `5HK` as another and Morrigan's `5LP` as a
  third, since the table of flagged moves ships empty (`src/rules/pds_rules.h`), and makes her Mirror Image an exempt install
  (`MVC2_MIRROR_TEST=1` starts her in it; the trace's `exempt=` names the install); with it `MVC2_PDS_TEST_STEP1`, `_STEP2` and `_STEP4` add 1, 2 and 4
  to every flagged hit's step, so one use reaches a step. The trace switches (`MVC2_PDS_TRACE`, `MVC2_RBEAT_TRACE`,
  `MVC2_GUARD_TRACE`, `MVC2_HOP_TRACE` and the other `MVC2_*_TRACE` ones) no longer touch the game's state: the host
  keeps their answers (`host_env_on`, `port/naomi/naomi_board.c`) and the game keeps no copy, so a replay recorded with
  one set verifies with it unset. The switches that change play do touch it: a recording made with a `MVC2_PDS_TEST*`
  or `MVC2_MIRROR_*` switch, or with `MVC2_KEN_DASH_GAUGE`, verifies only with it set;
- `MVC2_GPUSTATS=file` (GPU renderer) writes a header and then a line a frame drawn: its number (`MVC2_FRAMELOG`'s),
  CPU times of each part of `rd_gpu.c`'s frame, the lists' sizes, what the translucent sorter did, its steps and peels,
  the GPU calls recorded, then the parts of `tex_ms` (`texloop_ms`, `upload_ms`, `fprep_ms`), of `build_ms` (`b_*_ms`)
  and of `filter_ms` (`fclus_ms`, `fup_ms`), `vbuf_ms` (the copy pass's start, the vertices' upload and the fog, in no
  other column), the frame's states, the textures, kilobytes and palette `upload_pending` sent, the calls for an
  upscaled texture, and the sprite clusters and those not found in the filter's cache (the header names the columns).
  Then the cuts: `cross` the pairs of translucent records each nearer somewhere (blocks included) before any cut,
  `cuts` the lines a record was cut along (one per line, at the crossing pairs and again in the groups that still
  tangle), `pieces` the records the cuts added, `peel_cost` the peel model's screens of fragments summed over the
  frame's peels, `cut_pairs` the crossing pairs cut and `tangle_pairs` the pairs of the cuts in the groups that still
  tangle (two a pair of records). The last four are `MVC2_GPUCUT=1`'s rule, before any cut: `rule_frags` the millions
  of fragments its model gives the tangled groups' peels, `rule_pairs` their crossing pairs, `rule_edges` their orders
  within, `rule_chosen` the groups it chose, counted at each of its two steps (one with no crossing pair passes the
  first at no cost). After a cut, `two_way` and `ties` count only the pairs looked at again. The last fourteen
  count the GPU memory made and freed since the line before: `mk_game` and `fr_game` the game's textures (a freed
  spare included), `spare_take` those taken from the spares instead of made, `mk_out` and `fr_out` the filter's
  outputs (its output pages included: 2, 4 or 16 textures of 2048 by 2048, made when the filter is first needed),
  `mk_canvas` and `fr_canvas` its canvases (its canvas page included), `mk_scratch` and `fr_scratch` its scratch
  targets, `mk_buf` and `fr_buf` buffers and transfer buffers, `mk_kb` the kilobytes of all made, then `out_own` the
  filter outputs given a texture of their own because no page had room and `canvas_own` the canvases given one
  because the canvas page was full (both 0 in a normal run);
- `MVC2_FRAMELOG=file` writes a line a frame: its number, the game's and the draw's milliseconds, the disc reads, the
  texture conversions, whether the picture is the frame before's and its hash, the wall clock in ms, the GL uploads,
  `present_ms` and `present_cpu_ms`, the wall time and this thread's CPU time inside `SDL_RenderPresent`
  (0 when the frame is not presented, as on all but one frame in 60 while the window is minimized; the CPU time is
  0 off Windows), and last `open_ms`, the time spent opening and closing disc files (the game's and the music
  player's, without the reads: about 0.1 ms a file once the virus scanner has seen it and about 7 ms before, as
  measured on Windows with its own scanner on; `MVC2_DISC_WARM`);
  Set `MVC2_FRAMELOG_NOHASH=1` to collect timings without asking a minimized window to draw.
  The 'same' and 'hash' fields are zero in that mode.
- `MVC2_GPUSTATS_SYNC=1` (with `MVC2_GPUSTATS`) waits for each frame's GPU work after submitting it and puts that time
  in `gpu_ms`; the CPU and GPU no longer overlap, so the frame rate is not the usual one;
- `MVC2_GPUSTATS_DUMP=n,m,...` (with `MVC2_GPUSTATS`) writes `file.n.txt` for those frames: the translucent list's
  records as the sorter saw them (after the cuts: `piece_of` the record a piece was cut from, `corners` the corners
  of its part of the game's triangle, 0 for a whole record, -1 for a piece with none), its steps and its batches;
- `MVC2_GPUSORT=0` (GPU renderer) peels all of the translucent list, with no sorter to draw in order what it can;
  `MVC2_GPULAYERS=n` sets the most layers a peel draws (12, or 4 with `nosort`); `MVC2_GPUCOUNT=0` draws them all,
  without the count of each pixel's translucent fragments, which ends a peel at the most found and, with a stencil,
  keeps each layer to the pixels that have one; `MVC2_GPUEDGES=0` leaves a triangle's edges to the GPU (the default
  draws `rd_soft.c`'s own);
- `MVC2_GPUCUT` (GPU renderer) sets how the translucent sorter cuts the triangles whose planes cross along the line
  where they meet, so that each piece can be ordered and needs no depth peel. `1` (the default) cuts a group of
  records that tangle only where the cuts' sorting time, estimated from its crossing pairs (then, for what still
  tangles, from the pairs of the further cuts), is below its peel's GPU time, estimated from the peel's fragments at
  the frame's size; a frame's cuts are estimated at 4 ms at most, the groups that gain most first, and the rule reads
  no clock. `0` makes no cut (the sorter as before), `3` cuts every tangle whatever it costs, `2` cuts every crossing
  pair and then peels the whole list (for comparing the pieces' pixels with `MVC2_GPUSORT=0`). It cuts only with
  exact edges (`MVC2_GPUEDGES=0` makes none);
- `MVC2_SORTTHREADS=n` (GPU renderer) sets how many threads the translucent sorter uses for a large list (its
  comparisons, cuts and bins), this one included: by default as many as the CPUs, at most 4. The order, the cuts and
  the peels are the same for any count;
- `MVC2_TRAINING_KEYS=tick:name,...` (test runs only) fires training actions (`save`, `load`, `slotprev`,
  `slotnext`, `reset`, `resetleft`, `resetright`, `resetcenter`, `pause`, `step`, `slower`, `faster`, `speed100`,
  `boxes`, `meter`, `inputs`, `readouts`, `drec`, `dplay`, `dslot-`, `dslot+`, `dguard`, `dstop`, `dclear`, `dtrig`,
  `dmode`, `dtiming`, plus headless menu/state actions `menu0`, `dsub0`..`dsub2`, `menuclose`, `dcs_<side>_<kind>_<a>`)
  at display tick `tick`;
- `MVC2_TRAINING_PERSIST=1` makes a test run save the training settings to `mvc2.cfg` and load them from it, as a
  normal run does (a test run leaves them alone otherwise, so the self-tests start from the same defaults);
- `MVC2_DISPLAYS=all` or a comma-separated list (`boxes`, `meter`, `inputs`, `readouts`) enables training displays
  for a headless/test run (ignoring `mvc2.cfg`); `--display-check` runs the headless self-test for hitboxes, frame
  meter, input display, readouts, toggles, and `--replay` overlay rendering; `--movelist-check` runs the headless
  movelist overlay self-test, and `--measure-movelist=JOBS --measure-out=FILE` the frame-data measurement (see Movelists);
- `MVC2_JUKEBOX=stage` or a stage's number (0 to 8, 11) sets the training jukebox (`FIGHT` -> `MUSIC`) for a run, ignoring
  `tr_jukebox` in `mvc2.cfg`; `MVC2_SNDLOG=1` (`0`, `off`, `no` and `false` are off; it used to be on whenever it was set) logs each ADX song started or stopped (with its sample position) and
  each `ADXT_Pause` the game makes (`adx: pause 1 at sample ...`; the training pause makes none);
- the frame meter (`port/training/frame_meter.c`) records a frame only when it changes frame data: startup,
  active (and the gap in a multi-hit), recovery, hitstun, blockstun, hitstop, super freeze, a projectile in flight, a jump's
  take-off, and a **landing** (`LAND`, `N_LAND`, the animation `pl_land_set` starts when a jump or an air attack touches the
  ground: the fighter can act out of it, but the frames are shown as their own kind and not counted as recovery, so the
  startup/active/recovery numbers do not change). A landing never starts a new sequence and never clears the held one: its frames are
  appended to the sequence it belongs to (an air attack that recovered in the air, a jump's take-off). With `MVC2_MEASURE_TRACE=1` the measurement prints the P1 row of each pass
  as letters (`S` startup, `A` active, `G` gap, `R` recovery, `L` landing, `F` hitstop, `f` freeze, `h`/`b` stun, `i` idle).
  A measurement draws no frames, so `MVC2_SHOT` alone saves nothing in one: `MVC2_MEASURE_SHOT=n[,limit]` draws every
  nth tick of the first special P1 performs in each job (at most `limit` frames in the run, 40 by default), and
  `MVC2_SHOT=1,2,3,...` then saves them in order as `shot_1.bmp`, `shot_2.bmp` and so on. `MVC2_MEASURE_REFIRE=1` has P1
  put the job's motion in again after the job's passes and prints `REFIRE` lines saying whether the move started. After a job's
  own passes one more runs for the outcome against an opponent in the air (`tm_air_outcome`): P2 jumps and is held 8 units above
  the floor in his jump (`MVC2_CS_HOLD_AIR` of `set_char_state`, called after each tick) until the move hits him, and the reaction's
  name (`HKD`, `KD`, `Launch` ...) is the results line's twelfth field; `-` when the move did not touch him there (a low attack),
  empty when the pass was not run (a job without a result, a throw's `close_in`, a job that moves P2's stick, a `probe`, a
  `non_attack`). `MVC2_MEASURE_NO_AIR=1` leaves the pass out. A third pass gives the outcome against an opponent lying down
  (`tm_down_outcome`), the thirteenth field: P2 is laid down in the lying step of a knockdown, where a hit still reaches him
  (`MVC2_CS_LIE_DOWN`), and the reaction he is in right after the move's first hit is named: `OTG` (the hit on a lying fighter,
  `dm_air`), `Snap`, `Hold`, or `-` when the move passed over him. It is left out for the same jobs and for a chain job;
  `MVC2_MEASURE_NO_DOWN=1` leaves it out everywhere. `MVC2_MEASURE_P2=03,05,27`


  sets P2's team (three hex ids; Ryu, Strider and Ken by default; `measure_movelists --p2` sets it), for a mirror match. The setup token `cs:<kind>:<a>[:<b>]` sets P1's
  `MVC2_CS_*` character state at the job's start (`cs:11:1` turns Morrigan's Mirror Image on), and the trace reads it back as a
  `FORM cs=` line. `MVC2_DRAIN_TRACE=1` logs a `DRAIN` line each time a Morrigan Soul Drain shot ends (hit, guard or no hit) with both gauges before and after and the points taken;
  The **throw probe** is a measurement job whose setup has the token `probe` (`tm_run_probe` in `port/training/training_measure.c`): it
  runs one pass with P2 unguarded, prints `PROBE <id> start/end` lines (positions, P2's vitality, P1's throw boxes and P2's catch boxes as
  `PROBE box` lines) and, with `MVC2_MEASURE_TRACE`, a `P2 k=.. r1=.. r2=.. dm=.. st=.. vit=.. x=.. y=.. gb=.. wb=.. hs=.. at=.. gt=.. g1=..` line each tick (`r1` 2 is
  caught and 3 hit, `dm` the hit reaction, `gb`/`wb` the ground and wall bounces the combo has spent, `at`/`gt` 1 while P2 can air recover / ground recover, `g1` P1's gauge in points). With `MVC2_MEASURE_SHOT=n[,limit]` a probe
  draws every nth tick from the input on (`SHOT` lines say which tick each shot is). Two more setup tokens serve it: `close_in` walks P1
  forward until the two fighters are pushed together (a throw's reach), and `p2:<digit>` has P2 hold that direction on the pad (1, 2, 3, 4, 6, and 7, 8, 9, which jump him: `p2:8` straight up, so a normal can be tried on an airborne P2;
  forward being toward P1) until he is caught or hit, which takes his pad off the idle default for the pass. `gap:<n>` walks P1 toward P2 (or away from him) until the two stand `n` stage units apart, within one walking step of about 4 units, so a normal can be tried at its tip: with `mid` (the center placement, a 427 gap) P2 is off the wall and slides back when hit, and the `PROBE <id> start x=` line gives the gap actually reached. `swap` has the two fighters change places at the reset, so at a wall (the default placement, or `left`) P1 is the one with his back to it and P2 stands a step out: a throw that flings its victim behind the thrower (Hulk's Gamma Tornado) then flings him into that wall. Morrigan's ground throws (HP
  and HK) end in a bounce (`pl_bounce_on_catch_release`, `src/pl_bounce.c`); the probe shows it as `r1` going from 2 to 3 with `dm` 2 and `gb` or `wb` set.
  No throw connects in a fight's first 60 frames (`CTRL_NO_THROW`, cleared by `vs_move_fight` in `src/vs_sys.c`), and the job's input starts with the fight: begin a throw's input with a wait, as in `w:70,6+HP`, or the press comes out as the normal.
  A probe also takes `guard:<n>` (the dummy's guard option, 0 off, 3 auto; default off) and any number of `dummy:<opt>:<val>` tokens, which start from the default dummy and set one dummy option each (`TDUMMY_OPT_*` order in `port/training/training_dummy.h`: 4 incoming, 10 assist slot, 11 assist type, 12 assist trigger; `dummy:4:1` has the incoming guard). `MVC2_MEASURE_P1_PARTNERS=39,1b` sets P1's two partners (hex ids, the A1 and A2 assists) for a measurement. `p2tag:<n>:<len>` has P2 press the counter tag (back, away from P1, held, and light punch with light kick on every other tick, so each is a fresh press) from `n` ticks after P2 is first caught or hit, for `len` ticks; it turns the dummy bypass on. `p2mash:<n>:<len>` has P2 mash instead (all six buttons on every other tick, down tapped every fourth, never back, so no counter tag) over the same ticks. With either token the pass runs at least 200 ticks after P2 is first caught or hit, since the counter tags freeze and a tagged-out fighters hold read as calm. `p2pbgc:<delay>:<len>:<keys>` tests the PBGC frames with the dummy's pushblock option on: P2's pad is empty from the tick after its advancing guard push is first seen (back let go, since back held at the push's end guards again) until `delay` ticks after the push ends, then holds `keys` for `len` ticks (`none`, a direction digit such as `8` for a jump, buttons as in an input such as `LP`, or a digit then buttons such as `2LK`); a delay of 0 presses on the update after the push's last one. The trace gets a `P2PBGC end` line and a `P2PBGC press` line; `JOB hsf HYPER 236+KK auto probe,close,gauge:3,guard:3,dummy:1:1,p2pbgc:6:3:LP` for Sentinel (`34`) has Ryu's 5LP pass through Hyper Sentinel Force's third wave. `MVC2_GRAV_TRACE=1` logs a `GRAV` line for each Hyper Grav magnet each frame (`src/shl2c_03.c`: its routine, Magneto's `hold_flag`, whether its catch pair still points back at it, and the victim's `work_no`, `routine_1`, `catch_type`, `team_no`, vital and counter-tag request and wait) and `CTAG` lines when a counter tag is asked for (`req`), carried out (`run`) and paid for (`fire`), and while a side waits after a counter tag, a `TEAM` line each frame with its three slots (`work_no`, `be_flag`, `routine_1`, `act_st`, `catch_type`, and whether a slot is the tagged-out point still on screen); `--measure-movelist` with `JOB grav_tag SPEC 63214+HK auto probe,p2tag:10:150` shows the partner come in while the magnets keep the victim to the release. `MVC2_GUARD_TRACE=1` logs `GUARDTRACE` lines for hits, guards, the guard protection, entry landings and the frame each attack box comes on (`docs/HOW_THE_GAME_WORKS.md`, What a hit does). Morrigan's Mirror Image double hits are damage only (no stun, push or reaction), scaled at the combo's current step and then counted in it (the combo count, the scaling step and the totals go up; a guarded one gives chip only and is not counted; its twin shots hit as ordinary shots): with `MVC2_MIRROR_TRACE` each double hit prints a `MIRROR_HIT` line (`how` 1 damage only, 2 guarded chip, 0 the ordinary path, taken when the hit would knock out). Test switches: `MVC2_MIRROR_ONLY_DOUBLE` makes her own attacks never strike so the double's hits can be read alone, and `MVC2_MIRROR_LOW_VITAL` leaves the opponent 3 points of vital and turns the training's knock-out on.
  Two probe tokens serve the recordings of `docs/known-bugs`: `tail:<n>` keeps the pass running until n ticks from the input's first (at most 900), whether P2 is calm or not, so a glitch that shows after the hits stays in the shots; `p2at:<tick>:<keys>:<len>`, any number of them, has P2 hold keys from probe tick `<tick>` (counted from the input's first, as the `SHOT` lines count) for `<len>` ticks: a direction digit (forward toward P1), buttons as in an input (`LP`, `PP`, `A1`), or both (`2LK`); several make a motion (`p2at:40:2:2,p2at:42:3:2,p2at:44:6PP:3`). With `p2at` the dummy lets go of P2's pad for the whole pass, so its guard option does nothing: hold back with a `p2at` instead.
  A probe also serves any input that is not a throw (its row ends `NO_ATTACK`; read the trace): with `MVC2_MEASURE_TRACE` it prints a `P1 k=.. act=.. x=.. y=..`
  line each tick (P1's act_st, position to two decimals; the `T` line rounds to whole units). The input language has a token `h:<D>:<N>` that holds the
  direction D (1..9, as in a motion) for N frames with no button, for a move that reads the stick some frames after the input that started it: Morrigan's
  air dash takes its direction when the dash begins, so a six-way test is `8,w:12,4PP,h:4:40` (jump, wait 12 frames, back with both punches, keep back held).
  Air dashes in a probe job: `PP` with a direction is the two-punch dash, `44` or `66` the double tap, and a run of `<D>PP,h:<D>:36` repeats the dash for
  a count test (one dash lasts about 38 frames); the dashes are the runs of `act=26` (`N_AIR_DASH`) in the `P1` lines.
  Morrigan's air dash cancels into the next one (`pl_air_dash_ck`, `src/pl_com.c`) from the tick she starts to move (about 6 ticks after the press; a press during
  the start-up does nothing): `8,w:12,6PP,h:6:8,4PP,h:4:60` is a forward dash and a back dash 12 ticks after it, and then the runs of `act=26` join into one, so count the
  dashes by the start-up pose (`anim=0204` in the `T` lines) or by the `x`/`y` turns. `66,w:8,44` is the double-tap version. `h:<D>:<N>:<BTN>` also holds buttons (`h:6:60:PP` keeps both
  punches down: one dash, not a second by itself). `m:<D>:<BTN>:<N>` mashes: BTN with the direction D down for one tick and up for two, N times (`m:5:HP:4`), for a cancel whose window is not known to the tick; `MVC2_RBEAT_TRACE=1` logs every normal a fighter starts (`RBEAT ... start`, with the strength it cancelled from) and every hit's damage before and after the reverse-beat penalty (`RBEAT ... hit`), and every press a reverse-beat string refused, with why (`RBEAT ... refuse ... why=no_cancel`, `no_hit` or `used`), the buttons refused (`keys=`) and those held from the hit stop (`held=`).
  `dash_at:<N>` (any job, probe or not) puts the dash button (`HOST_DASH`, one tick) into P1's pad so that the game reads it while
  P1's special (`act_st` 21) is on its frame N: frame 1 is the tick the move starts in, frame N the Nth tick the special is seen, and
  the press goes in with the tick after it (the game reads an input before it runs the frame, so the pose it sees is frame N's).
  The press is one tick; `dash_again:<K>` adds a second one K ticks after the first (the dash button is read on its press, so K 1 is a held button, not a second press: use 2 or more).
  `gauge_off` (any job) turns the training option "auto gauge" off for that job, so the hyper gauge stays where the reset left it (empty) instead of filling by 4 points a tick.
  Morrigan's ground LP Shadow Blade cancels into a dash on frames 3, 4 and 5 (`blade_dash_ck`, `src/s_pl03.c`); the trace's `T` lines show P1's `act`, `anim` and `y`.
  Her six shot moves (Soul Fist, Diagonal Soul Fist and Soul Drain, on the ground and in the air) cancel into a dash from the tick the shot is out (`lw->shot_out`) to the end of the move (`shot_dash_ck`): a fresh `PP` with the stick (`8PP`, `4PP`, `1PP`...) or `dash_at:N` in a job. On the ground the stick picks the forward, back, up or up-back dash (the two up ones are air dashes that do not count as one of the jump's three), in the air any of the six air dashes, each counted. The cancel frees the next ground shot at once (`lw->shot_gen`, `shl03_00_flag_free`). A special's command is read again about 10 ticks after an air dash starts (`sp_ng_timer`), so a chain in one job is `236+LP,w:24,8PP,w:6,214+LP,w:24,7PP,...`. A `2PP` leaves the stick on the 2 of the next 236, which the game keeps for 12 to 17 ticks (random): start the next motion within 11 ticks of it (`2PP,w:4,h:3:3,6+LP`) or after 17, or the command can be lost. In a combo (her combo count above 0) she may make only `PL03_SHOT_DASH_COMBO_MAX` (3) of these cancels, ground and air together (`lw->shot_dash_cnt`); a fourth is refused and the move plays to its end. The count goes back to 0 when her combo count is 0 (`pl03_main`) and when she tags in (`pl03_tlocal_init`); out of a combo there is no limit. With `MVC2_MEASURE_TRACE` the `P1` line ends with `cc=` (the combo P1 is making: its side's combo total) and `sd=` (Morrigan's `shot_dash_cnt`, 0 for any other character; `MVC2_TR_FIGHTER.shot_dash_cnt` in the training API).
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
  ABI table `abi_rows` (`MVC2_PATCH_ABI` in `port/include/mvc2_training_api.h` is the number, 14 today, which
  `tools/c/cmd/gen_patch_api.c` prints into the DLL): a member a patch's ABI predates is NULL in the host's copy, and
  the header states the layout rule for a new ABI step (a struct an entry fills never changes: a new layout is a new
  entry);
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
- `MVC2_CLOCK=seconds` (UTC) fixes the clocks;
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
character-specific states `MVC2_CS_*` — Ruby Heart buff, Sentinel unfly, Rogue buff, Strider Ouroboros, Wolverine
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
A job's setup is a comma separated list of tokens, and the list is `port/training/training_measure_fmt.h` (the harness reads each token through its macro there, the generator and the editor's setup field write them through the same macros). Without a value: `close` (the placement default; nothing reads it), `mid`, `left`, `swap`, `gauge_off`, `close_in`, `control_entry`, `non_attack`, `contact_move`, `point_blank`, `skip`, `probe`, `no_idle`. With a value after the colon: `gauge:N`, `cs:<kind>:<a>[:<b>]`, `dash_at:N`, `dash_again:N`, `p2:<digit>`, `gap:N`, `charge_back:N`, `charge_down:N`, `air:N`, `air_fwd:N`, `control_phase:N`, `tail:N`, `guard:N`, `range:near|far`, `pre:<input>|<frames or wait_act>`, `form:dark` (the only form the harness enters; Zangief's mecha and Juggernaut's giant are entered by their own `pre:`), `dummy:<opt>:<val>`, `p2tag:<n>:<len>`, `p2mash:<n>:<len>`, `p2pbgc:<delay>:<len>:<keys>` and `p2at:<tick>:<keys>:<len>`. A setup with another token, a token that needs a value and has none, a `form:` or `range:` value the harness does not know, or more than 111 bytes is refused where the text enters: `gen_movelists` stops and names the move (`gen_render_jobs`), the editor's setup field shows the error (`override_edit_set_field`), and the harness, for a hand-written job file, does not measure the job and writes the row with the status `BAD_SETUP` and the reason as its note (the generator's own row stays, as for every status that is not `OK`). The harness also logs a `MEASURE_MOVELIST FAIL line N:` line for a JOB line with fewer than six fields (or before any CHAR line) or longer than 510 bytes, which it drops.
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
