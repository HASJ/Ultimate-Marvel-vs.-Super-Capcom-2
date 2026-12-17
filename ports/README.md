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
`MVC2_SOUND=0` turns sound off and `MVC2_WAV=file` records it. The 3DS skips the DSP; `MVC2_REVERB=1` adds a cheap
reverb instead.

Sound: the AICA's own driver runs on an emulated ARM7 with its DSP; the Dreamcast's ADX music is decoded by
the port. `MVC2_SOUND=0` turns it off; `MVC2_WAV=file` records it. On the 3DS the DSP is off, and `MVC2_REVERB=1` adds a cheap reverb in its place.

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
  routine the port lacks yet.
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
character with a sprite recipe (`data/sprites/char_XX.txt`): it rebuilds that character's `PLxx_DAT.BIN` from `data/`
and the recipe, and writes it only when it differs (`docs/SPRITE_TOOLS.md`).

Native Windows builds compile `gen_unifont` and `gen_patch_api` under the port's build directory.
They use `tools/c` with `MVC2_EDITOR=OFF` and require the MSYS2 MinGW32 packages for PCRE2, zlib and GNU libunistring.
Other SDL builds use the standalone `tools/c/host` project and a native host compiler (`MVC2_HOST_C_COMPILER`),
not the target compiler. The host needs CMake 3.21 or newer, zlib and libunistring; a Windows target also needs
the patch API generator (OpenSSL Crypto on non-Windows hosts). Use libunistring 1.4.2 (Unicode 17) for the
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

`build/mvc2dc` is the Dreamcast alone, and what this fork builds by default. Test runs show no message boxes and run as fast as they can unless
`MVC2_FPS` is set:

- `MVC2_FRAMES=n` stops after n frames; `MVC2_SHOT=n,m,...` saves those frames as `shot_n.bmp` (on the GPU, the
  window's picture at 640 by 480; with a HUD on, the frame with the HUDs drawn over it on the CPU;
  `MVC2_SHOTVIEW=1` (GPU) saves the GPU's view at its own size instead, the HUDs drawn in the same way;
  `MVC2_SHOTWINDOW=1`, on any renderer, saves the window's own picture at 640 by 480 with the HUDs as the window
  draws them); a test run keeps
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
  `n:coin` and `n:switch` put a coin in or switch versions; `n:pause` pauses and, `MVC2_PAUSE_TURNS` (60) turns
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
  each of those 6 frames (`left=`) (`src/pl_main.c`, `docs/HOW_THE_GAME_WORKS.md`, Red Pushblock and Pushblock guard
  cancel);
- `MVC2_PDS_TRACE=1` logs a `PDS` line in `mvc2.log` for every hit of a move flagged for PDS (its use in the combo, its
  damage percent and its step), for the damage after the percent and for the reaction a step leaves;
  `MVC2_PDS_TEST=1` flags Ryu's six standing normals as one move, Ken's `5HK` as another and Morrigan's `5LP` as a
  third, since the table of flagged moves ships empty (`src/pl_pds.c`), and makes her Mirror Image an exempt install
  (`MVC2_MIRROR_TEST=1` starts her in it; the trace's `exempt=` names the install); with it `MVC2_PDS_TEST_STEP1`, `_STEP2` and `_STEP4` add 1, 2 and 4
  to every flagged hit's step, so one use reaches a step;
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
  `tr_jukebox` in `mvc2.cfg`; `MVC2_SNDLOG=1` logs each ADX song started or stopped (with its sample position) and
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
  Two probe tokens serve the recordings of `docs/known-bugs`: `tail:<n>` keeps the pass running until n ticks from the input's first (at most 3600; a longer one is a JOBERR, see below), whether P2 is calm or not, so a glitch that shows after the hits stays in the shots; `p2at:<tick>:<keys>:<len>`, any number of them, has P2 hold keys from probe tick `<tick>` (counted from the input's first, as the `SHOT` lines count) for `<len>` ticks: a direction digit (forward toward P1), buttons as in an input (`LP`, `PP`, `A1`), or both (`2LK`); several make a motion (`p2at:40:2:2,p2at:42:3:2,p2at:44:6PP:3`). With `p2at` the dummy lets go of P2's pad for the whole pass, so its guard option does nothing: hold back with a `p2at` instead. The same recordings take more setup and input tokens. `vit1:<n>` and `vit2:<n>` set the point fighter's vitality of P1 and of P2 to n at the pass's start (the game's 200 scale: `vital_new`, `vital_red` and the combo's reference, so the bar shows it; `MVC2_CS_VITAL` of `set_char_state`, `src/dc/training_api.c`). `noheal` turns the training's no-knock-out rule off for the pass (`MVC2_CS_TRAINING_KO`: it sets `Sys->no_ko_flag` to 0, so `vital_drain_move` in `src/pl_dmg.c` no longer fills vitality back after a hit and a fighter at 0 is knocked out, `dm_ko_req`) and puts it back at the pass's end; `vit2:3,noheal` with a Hadouken has P2 go to 0 and fly off in the knock-out launch (`dm` 2, `vit=0` in the `P2` line), and without `noheal` the same hit leaves 1 and the vitality fills again. `seed:<n>` starts the game's random numbers from n at the pass's start (`rnd_set` and `nlRandomSeed`, as a measurement's reset starts them from 1; `MVC2_CS_RANDOM_SEED`), and the `P1` line then carries `rnd=<state>`, the game's random state each tick, with `ch=<id>`, the point fighter's character (it changes when a tag swaps the point). `type1:<a>,<b>,<c>` and `type2:<a>,<b>,<c>` give each side's three assist types (0 alpha, 1 beta, 2 gamma, the point fighter first; a partner's type decides which move his assist does), read at boot from the setup of the job (the types are picked at the character select, `tm_boot` and `training_pick_teams_typed`, `port/training/training_pick.c`, by right on the select's type row, so a job whose types differ from the previous job's of the same character starts a new run and boots again: each job has the types it names), or else from `MVC2_MEASURE_P1_TYPES=0,1,2` and `MVC2_MEASURE_P2_TYPES`, or else all alpha (a job without the token does not inherit the previous job's types); the picked types go to `mvc2.log` as `MEASURE_MOVELIST types p1=.. p2=..`. Four button names join the input language and the `p2at` and `onhit` keys: `TAG1` is LP+LK and `TAG2` is HP+HK (the tag of the first and the second partner, `pl_change_ck` in `src/pl_com.c`; it needs P1 free on the ground), and `START` is Start alone, which the game takes as its pause (`pause_sw_ck`, `src/pl_sw.c`; `Start` stays the taunt chord Start+LK). The measurement's ticks reach the game as they are set, past the training filter that keeps a bare Start for the reset chord (`training_filter_input` runs only in the player's input path), so `START` is the game's own Start. `onhit:<keys>:<delay>` has P1 press keys (buttons, a direction digit then buttons, `A1`, `TAG1`, `START`) for 3 ticks, starting `<delay>` ticks after P2 is first seen hit or caught in the pass (delay 0 is the first tick after the frame that put P2 in that state; the trace gets an `ONHIT press` line): `236+P` against a mid P2 with `onhit:A1:20` calls the assist 20 ticks after the Hadouken connects.
  A job's input and setup fields are read whole up to 2047 characters each, its move id up to 111, and a job line up to 8191 (`TM_FIELD`, `TM_ID_FIELD`, `TM_LINE` in
  `training_measure.c`; `tm_parse_jobs` reads the file). A field or line that is longer is never cut: the job is not run, its results row is `SKIP` with the note `job_error`,
  and the results file gets a line `JOBERR <id> field too long` (a move id, input or setup over the limit) or `JOBERR <id> line too long` (a line over 8191 characters), which
  `mvc2.log` repeats as `MEASURE_MOVELIST FAIL <id>: ...`; the jobs after it run as usual. (Before, an input or setup was cut silently at 111 characters and a line at 511,
  so a string of 16 `h:2:3:LK` presses stopped after about 7.) The buffers that copy a setup (the token buffers of `tm_run_token` and `tm_run_input`, `tm_air_job`'s copy, the
  `pre:` input of `tm_prelude`) have 32 characters of room beyond the longest setup the parser takes, for the tokens the harness itself appends (`air:<n>`, `p2:8`), and the key
  strings of `p2at`, `onhit` and `p2pbgc` take up to 63 characters. `m:<D>:<BTN>:<N>` has no cap on N: `m:2:LK:80` presses 2LK 80 times. A job holds about 4.3 KB (its two long
  fields), and the job list grows by doubling, so a manifest of a few thousand jobs stays in a few tens of MB.
  `MVC2_MEASURE_WATCH=<item>,<item>,...` is the field watch: with `MVC2_MEASURE_TRACE` on, a probe prints one `W k=<probe tick> <item>=<value> ...` line each tick right after its `P2` line, with each item as it was written, in the order written. An item is `<who>.<field>`; `<who>` is `p1` or `p2` (each side's point fighter, `vs_sys_work.team_w[side][0]`), `p1a`, `p1b`, `p2a`, `p2b` (the side's partners, `team_w[side][1]` and `[2]`, in team order) or `g` (globals). A field is a name of the table `tr_watch_fields` (`src/dc/training_api.c`), built with `offsetof` and `sizeof` on `PLAYER_WORK` (`include/pl_work.h`) and printed signed or unsigned by the member's own type, floats with two decimals. The table holds the player work's state (`routine_0` to `routine_3`, `act_st`, `old_act_st`, `pl_stance`, `pl_sp_type`, `be_flag`, `team_no`, `ko_flag`...), catch (`catch_type`, `catch_no`, `catch_cnt`, `catch_ng_timer`, `catch_dm_cnt`, `escape_timer`, `renda_timer`...), damage (`dm_flag`, `dm_no`, `dm_dir`, `dm_hit_cnt`, `combo_dm_cnt`, `hit_stop`, `hit_box_no`, `renda_cnt`, `down_timer`, `vital_new`, `vital_red`...), armour and display (`armor_flag`, `armor_timer_flag`, `armor_back_timer`, `disp_flag`, `disp_dir`, `pl_dir`, `alpha`, `rot_ofs_y`, `cg_type`, `pos_x`, `pos_y`, `spd_x`, `spd_y`...) and timers (`timer0`, `timer1`, `delay_flag`, `delay_timer`, `hyper_bg_tm`, `wall_hit_flag`, `wall_ng_timer`, `wall_wide_timer`, `jump_atk_cnt`...): read the table for the rest. A pointer to a work (`catch_w`, `catch_pair`, `dm_hit_w`, `dm_at_w`, `em_w`, `target_w`, `ef_w`, `master_w`, `em_atck_w`) prints as the `work_no` of the work it points to (a player's work or one of the pool), `-1` for NULL and `-2` for an address that is neither. Where a name of the spec is not a plain member: `rot2` is `rot[2]` (`rot0`, `rot1` too), `spd_y` is `spd.y`, and `hold_st` is Wolverine's (`0x07`) local-work byte (`PL07_LOCAL_W`, `include/pl07_def.h`), which is garbage on anyone else. Raw reads take what the table lacks: `<who>.w+<hex>:<1|2|4>` reads that many bytes at an offset of the player work and `<who>.lw+<hex>:<1|2|4>` at an offset of the character's own local work (`tlocal`, what `s_plXX.c` casts to its `PLxx_LOCAL_W`, at `0x2a8` of the work), both printed unsigned; use the compiled offsets (`offsetof` in a program that includes `player.h`: `vital_new` is `0x424`, `tlocal` `0x2a8`, `sizeof(PLAYER_WORK)` `0x5a8`), since the offset comments of `pl_work.h` drift after about `0x2a0`. The globals are `g.work_rest_cnt`, `g.work_free_ctr` (`Work_free_ctr`), `g.slow_bit`, `g.ko_cnt0`, `g.ko_cnt1` (`vs_sys_work.ko_cnt[side]`), `g.hit_work_cnt0`, `g.hit_work_cnt1` (the works each side entered for the tick's hit check, as `hit_work_old` holds them: `hit_ck0` ends in `hit_work_next`, which copies `hit_work_cnt` to `hit_work_old` and clears it, so `hit_work_cnt` itself is always 0 when the harness reads after the tick) and `g.scr_excep`, which the game has no variable of: it prints `<x_mode>/<y_mode>`, the camera's move modes that `scr_excep_set` (`src/scr.c`) writes (`0/0` is the fight camera), with `g.scr_x_mode`, `g.scr_y_mode` and `g.scr_excep_side` apart. The harness hands the list to the patch as text (`tm_watch_arm`, `MVC2_CS_WATCH_SET` of `set_char_state`, at the start of every job, since the patch is loaded again at a character's boot) and has each tick's line written by it (`tm_watch_text`, `MVC2_CS_WATCH_LINE` of `get_char_state`; `tr_watch_line`, which only reads); with the variable unset nothing changes. An item that is not valid (an unknown who, field or global, a raw read that is not `w+<hex>:<1|2|4>` or reaches past the work, an empty item, no `.`) is not dropped silently: the results file gets a line `WATCHERR <text> '<item>'` for it, once per run, which `mvc2.log` repeats, and the other items still print. A list holds up to 64 items and 2047 characters. `MVC2_MEASURE_WATCH=p2.catch_type,p2.routine_1,p2.catch_w` with `JOB 2c-F1a THROW w:70,6+HP auto probe,close_in,tail:90` for Magneto (`2c`) prints `routine_1=2 catch_w=0` (Magneto's `work_no`) from tick 71 through the hold, then `catch_type=5 routine_1=3` after it; `g.work_rest_cnt` with Ryu's `w:10,236+P` falls from 178 to 167 as the Hadouken's works are taken and climbs back as they leave.
  `MVC2_MEASURE_EF=<ef_no>,<ef_no>,...|all` is the effect trace: with `MVC2_MEASURE_TRACE` on, a probe prints, each tick after the `W` line (after the `P2` line when there is no watch), one `E k=<probe tick> w=<n> ef=<ef_no hex> pl=<side> r0=<routine_0> r1=<routine_1> x=<pos.x> y=<pos.y> disp=<disp_flag> hit=<hit_flag> anim=<char_no hex> mw=<work_no>` line for each live work of the game's pool (`Global_work`, `src/hit_work.c`) whose `ef_no` is in the list (`3401` the Sentinel drones, `3400` his hand, `3403` the beam parts, `2800` Gambit's cards...; an `ef_no` is hex with or without `0x`, up to `ffff`) or, with `all`, for every live work. A work of the pool is live while it is in one of its 13 lists (`Work_chain_top[1]` to `[13]`: a freed work keeps its old fields but leaves its list), so the lines come in list order, the shots (`CHAIN_SHL`) first; the six fighters are not listed. `w` is the work's place in the pool, `pl` the `pl_no` (side 0 or 1) of the fighter that made it (`master_w`) and `mw` that fighter's `work_no`, both `-1` when its `master_w` is not one of the six fighters; `x` and `y` print to one decimal and `anim` is the `char_no` the work last set (an effect that draws from `spr_no` shows `0000`). At most 32 lines print each tick, and `E k=<tick> more=<n>` says how many more matched (`all` on a fight matches about 80, the stage's and the gauges' works among them; a list of ef_no stays under the cap). An item that is not valid (not hex, past `ffff`, empty) is not dropped silently: the results file gets an `EFERR <text> '<item>'` line for it, once per run, which `mvc2.log` repeats, and the other items still print. A list holds up to 64 items and 1023 characters. The list goes to the patch as text (`tm_ef_arm`, `MVC2_CS_EF_SET` of `set_char_state`, at the start of every job) and the lines come from it (`tm_print_lines`, `MVC2_CS_EF_LINES` of `get_char_state`; `tr_ef_set` and `tr_ef_lines`, `src/dc/training_api.c`, which only read); with the variable unset nothing changes. `MVC2_WORK_TRACE=1` (the game's, read by `host_env_on` like `MVC2_GUARD_TRACE`) logs a `WORKFAIL f=<frame> ef=<ef_no of the neighbour work or -> chain=<list> ra=0x<caller's address> wg=0x<work_get's address> rest=<work_rest_cnt> free=<Work_free_ctr>` line to `mvc2.log` each time `work_get` finds `work_rest_cnt` at 0 or `Pull_work` finds no free work (`work_fail_log`, `src/hit_work.c`), and a probe with a trace prints each tick's failures as `WORKFAIL k=<tick> ef=.. chain=.. ra=.. wg=..` (`MVC2_CS_WORK_FAIL`, `work_fail_take`). The allocator does not know what its caller makes (the caller sets `ef_no` after the work comes), so `ef` is the `ef_no` of `m_work`, the work the new one was to join (set when a caller chains a second work behind a first, `-` when it is a first), and `kind=<list>` names the work's list (`chain`: `SHL` shots, `PLS` player effects, `EF` dust and sparks, `MARK`, `DM`, `PIT` and so on, `include/hit_work.h`), the one thing the allocator knows of what is being made; `ef=-` therefore is not a missing value: it is a work made with no neighbour (a first work, most effects), and the caller is `ra`: the module's address is fixed, so the caller is the last symbol at or before `ra` in `nm -n ports/build/dc_game.dll` (`wg` is `work_get`'s own, for a check). A caller that tests `work_rest_cnt` itself and gives up never reaches the allocator, so it is not logged; with the variable unset nothing is kept or printed. `MVC2_GUARD_TRACE=1` gets one more line where `pl_damage` (`src/pl_dmg.c`) decides the armour branch, after the unchanged `GUARDTRACE ... hit` line (which is printed before the decision, and `armor_ck` changes the armour's count): `GUARDTRACE f=<frame> armor pl<side> by_work=<work_no> armor=<0|1> via=<flag|timer|guard|->`: `armor=1` when the hit is taken by armour (`via=flag` for `armor_flag`, `timer` for `armor_timer_flag` and `armor_ck`, `guard` for the shield of Captain America, Sakura, Colossus and Mega Man, `armor_guard`, which returns before the hit line), `armor=0` when the hit goes on to the reaction (a knock-out too). The switch is read once per process and holds for every job and character of the run; a pass prints these lines only for hits that reach `pl_damage` (a Hadouken on a held fighter does, every pass), and none for a throw's catch or for a pass in which nothing but throws and caught-fighter hit stop touches the target. `MVC2_MEASURE_EF=3401` with `JOB 34-F2a HYPER 236+KK auto probe,mid,gauge:3,tail:300` for Sentinel (`34`) prints the three waves of three drones (`w=144` to `146`, `177` to `179`, `194` to `196`): each from its first tick at `x=0.0 disp=0`, drawn from `r0=1` at the screen's left edge, `x=560` to `635` when it leaves (`r0=3`) and gone after. `MVC2_MEASURE_EF=all` with Ryu's `w:10,236+P` prints the Hadouken's work from tick 21 to 47 (`w=135`, `ef=0000`, `anim=150b` to `150d`, `hit=-128` once it has hit).
  Setup tokens for state the probe cannot set (the recordings of `docs/known-bugs`; a probe job reads them at the pass's start, after the reset and the setup, and a non-probe job ignores them). A job whose setup has one of these tokens malformed or out of range is refused whole, like a field that does not fit: `JOBERR <id> setup <token>: <the form>` in the results, its row `SKIP`, nothing run (`tm_f5_check` in `training_measure.c`, read when the job file is parsed); a call the game refuses at run time is an `F5ERR <id> <what>` line in the results and in `mvc2.log`. With `MVC2_MEASURE_TRACE` each token that took prints an `F5 ...` line with what the game then holds, read back, before the first `P1` line. `ko:<side>:<n>`: side 1 (P1) or 2 (P2), n from 0 to 2: that side's last n partners are knocked out as the game leaves a dead partner and `vs_sys_work.ko_cnt[side]` is n (`MVC2_CS_KO`, `tr_ko_set` in `src/dc/training_api.c`): vital 0 (`vital_new`, `vital_red`, `combo_vital`), `ko_flag` 0xff, `be_flag` and `disp_flag` 0, in the team slots at the back (`team_w[side][2]`, then `[1]`; `change_next` in `src/pl_team.c` puts a dead point in the last slot there is), and the point stays the point. Nothing in the training rules writes them back: `vital_drain_move` fills only `team_w[side][0]`, `vital_red_recover` only a fighter whose `vital_red` is above its `vital_new`, and the next reset runs `vs_round_init` (`ko_cnt` 0) and `pl_restart_set` (vital 200, `ko_flag` 0), so the next pass starts clean (with `ko:2:2` the watch `p2a.vital_new`, `p2b.vital_new`, `g.ko_cnt1` read 0, 0, 2 for the whole pass, and the next job reads `ko_cnt` 0 and `ko_flag` 0). The partners' bars fade out after 32 ticks (`gauge_disp`, `src/gauge.c`: a `ko_flag` fighter that is not in the fight). `ko:1:2` on P1 gives Jin's Saotome Shine its second knock-out (`pl37_main` reads only `ko_cnt[pl_no] >= 2`, with `vital_new` at 50 or less: `vit1:50,ko:1:2` has Jin in `act=29` from the first tick; `ko:1:1` or `vit1:60` does not). `gauge2:<n>` (0 to 5): P2's hyper gauge at n levels with 0 points in the level (`MVC2_CS_GAUGE`, `vs_sys_work.gauge_level[1]`); `gauge:` fills only P1's, in `tm_reset_and_setup`, and the training's auto gauge adds to P2's each frame as to P1's (`gauge_auto_add`, `src/pl_team.c`), so `gauge_off` keeps the number (a reset leaves both sides at level 1: `gauge2:0,gauge_off` has P2 unable to do a hyper, `gauge2:3,gauge_off` has him do three, each from a `p2at` motion). `vit1b:<n>`, `vit1c:<n>`, `vit2b:<n>`, `vit2c:<n>` (1 to 200): the vitality of P1's and P2's first (b) and second (c) partner, team order, set as `vit1:` sets the point's (`MVC2_CS_VITAL` with the team slot in `b`: 0 the point as before, 1 or 2 a partner), before `ko:` so a knocked-out partner stays at 0; the watch `p2a.vital_new` reads it. `pos:<p1x>:<p2x>[:<p2y>]`: both points at exact stage x (the unit of the `x=` of the trace and the `P1` lines; a decimal such as `-1100.5` is read to hundredths), still, with the camera centred between them as `training_place_points` does it (`MVC2_CS_POS`, `tr_pos_set`); the game turns each to face the other (P1 on the left faces right; at exactly the same x it keeps P1 facing right and P2 left). The stage is the training stage, `scr_work.stage_left` -1280 and `stage_right` 1280 (`src/scr.c`), and a fighter is kept 35 inside them (`pl_stage_end_ck`), so x runs from -1245 (the left wall) to 1245 (the right wall; the game lets a fighter drift to 1245.49 there) and the two may stand at most 570 apart (the screen shows 2 times 285 of each): `pos:-1100:-1245` is P2 at the left wall with P1 beside him facing the wall, `pos:1100:1245` the same at the right wall, `pos:-1245:-1100` P1 at the left wall with his back to it. Two fighters closer than their push boxes (about 80) are pushed apart by the game at once (`pos:1180:1220` starts at 1160 and 1240). With `<p2y>` (1 to 300) P2 jumps (the pad's up, as the `p2:8` token) and is held that high above the floor (`MVC2_CS_HOLD_AIR`, after every tick) until he is hit or caught, before the pass's first tick, with both x set again on those ticks so that two fighters at the same x do not push each other off it on the ground: `pos:200:600:80` is P2 hanging 80 up at the far right, `pos:0:0:100` is P2 100 up exactly above P1; a Shoryuken from P1 releases him (`r1=3`, then the launch). A height he does not reach in 150 ticks is an `F5ERR`. `fillworks:<n>` (0 to 246): takes works from the game's pool with `Pull_work` until `work_rest_cnt` is n (`MVC2_CS_FILL_WORKS`, `tr_fill_set`), into list 13 (`CHAIN_PAUSE`, run only while the game is paused) with a routine that does nothing and `disp_flag` 0, so they neither draw nor hit nor move, and gives them all back at the pass's end (`Push_work`; a reset zeroes the pool anyway, and the give-back only pushes a work that still carries the idle routine). It is applied last, after the jump of `pos:`; the pool of a probe of Ryu starts with 178 free works (`g.work_rest_cnt`), so `fillworks:8` takes 170 and reads `work_rest_cnt=8` (`F5 fillworks:8 held=170 work_rest_cnt=8`), and a `fillworks:` above the free count is an `F5ERR` (`fillworks: 178 free works left, 246 wanted`). The works it holds are not listed by `MVC2_MEASURE_EF`. With `MVC2_WORK_TRACE=1`, `fillworks:0` and Ryu's `236+P`, the trace prints real `WORKFAIL` lines: five from the hit effects (chain 7, `sp_flash_set` and `sp_burst*_set`) at k=15 and one from the Hadouken itself (chain 1, `shl00_00_set`) at k=21, and no Hadouken comes out (the row is `NO_ATTACK`). `tail:<n>` now goes to 3600 for a probe (`TM_TAIL_MAX`; it was 900, `TM_PASS_FRAMES_HYPER`, which every other pass keeps): `tail:1500` with `MVC2_MEASURE_SHOT=2,750` gives 750 shots, and a `tail:` of more than 3600, of a letter or of nothing is a `JOBERR`, not a cut.
  `on:<event>:<delay>:<chain>` and `p2on:<event>:<delay>:<chain>` (probe jobs; the recordings of `docs/known-bugs`) play an input at an event instead of at a tick: `on:` on P1's pad, `p2on:` on P2's, `<delay>` ticks after the event (0 is the very next tick). `<chain>` is the input language of a job's input, motions, `+` buttons, `w:`, `h:`, `m:`, `A1`, `TAG1`, `START`, `[HP]` and the rest, with `|` where the job's input has a comma, because the setup field splits on commas: `on:hit:6:236+PP|w:3|214+KK`. Any number of them in one setup (16 at most), each fires once, in the order the setup lists them. A P2 chain's directions are P2's own, forward toward P1 as the `p2at` keys are. The chain is written down once before the pass (`tm_on_expand`: the same `tm_run_token` that plays a job's input runs with `tm_tick` recording the pad instead of running a frame, `forward` and `back` kept as such and turned into keys on the tick they are played, `tm_on_resolve`), so a motion gives the same ticks as a chain as it does as a job's input (checked over a 151-tick string of motions, charges, holds, mashes, a 360, an assist and a tag: no tick differs); the one step that cannot be the same is a second press of `MP` / `MK`, which has no move to watch in a chain: it is released for 6 ticks, pressed for 2, released for 1. `<event>` is `hit` (a fighter is hit or caught: its opponent's combo count goes up, or its `routine_1` leaves 0, so every hit of a combo counts, `hit#2` is the second hit of a chain), `guard` (it enters `N_GUARD` or `N_AIR_GUARD` from a tick out of it), `release` (its `routine_1` leaves `PL_CAUGHT` and the catcher has let go: into the free state, `routine_1` 0, as at the end of Omega Red's coil or of Venom's Web hold, or into the thrown flight, `routine_1` 3 still in `N_CAUGHT`, as Magneto's throw does; a leave into a fresh hit, `routine_1` 3 in `N_DAMAGE`, is no release when he is caught again on the next snapshot, as when a second catcher takes him from the first, Venom's Web and the Alpha coil, `routine_1` 2, 3, 2, so such a leave is counted one snapshot late if he is still out of `PL_CAUGHT`, at its own tick, with the chain's delay one shorter and a delay of 0 pressing one tick later than usual), `wake` (after `N_DOWN`, `N_GET_UP` or `PL_CAUGHT`, the first tick its snapshot's `actionable` is set: the game's own free-to-act test, `tr_fighter_actionable`; Omega Red's coil leaves his victim in `N_AIR_RECOVER`, never in `N_DOWN`, and he is first free in `N_SJUMP_AIR`), `land` (its height goes from above 0.5 to 0.5 or below), `flashend` (the hyper freeze ends: `hy` 1 to 0 in the `T` line) or `prev` (the tick after the chain before it in the setup played its last key down, for a step-by-step sequence; the first chain cannot be `prev`). Each of `hit`, `guard`, `release`, `wake`, `land` takes the fighter, `1` or `2`, and an occurrence `#<n>` (default 1) after the name: `hit#2`, `land2#1`, `guard1`; with no fighter `land` is the chain owner's own landing and the others are P2's, whoever's chain it is (so `p2on:guard:0:8` is P2's own first guard). `flashend` and `prev` take neither. The events are counted from the pass's first tick on the snapshot the last tick left (`tm_on_detect`, as `onhit` reads P2's `routine_1`), and `onhit:<keys>:<delay>` is untouched. Each chain prints, with `MVC2_MEASURE_TRACE`, `ON <owner 1|2> <event as written> k=<the probe tick of the lines that show the event> press k=<the probe tick whose input has the chain's first key down>` (the press is the event's k, plus 1, plus the delay), an `ONPAD <owner> k=<tick> bits=<keys>` line for each of its ticks with a key down (the keys as the game gets them), and at the pass's end `ON <owner> <event> never` for a chain whose event did not come. While a `p2on:` chain plays, its keys are P2's whole pad (`tm_tick`: the dummy's guard and options, `p2at`, `p2tag` and the rest do not fight it) and the dummy bypass is on for those ticks, as `p2at` has it, then given back (`set_dummy_bypass`, as the dummy had it); between chains P2's pad is what it was without the token. The probe's pass goes on while a chain plays and, up to `TM_PASS_FRAMES_HYPER` (900) ticks after the input, while one still waits for its event (`tm_on_live`); the calm stop waits too. A job whose setup has a malformed one is refused whole: an unknown event, a fighter or `#<n>` the event does not take, a delay not 0 to 3600, a step that is not an input (`foo`, an empty step), a chain that presses no key (`w:10`) or runs over 4096 ticks, more than 16 chains, or `on:` / `p2on:` with no `probe` token gives `JOBERR <id> setup <token>: <reason>` in the results file (and the `MEASURE_MOVELIST FAIL` line of `mvc2.log`) and the job does not run. `JOB 00-F3a NORM w:10,236+P auto probe,mid,on:hit:6:236+PP,tail:200` puts Ryu's Shinkuu Hadouken into the Hadouken's hitstun (the combo count 19, `ON 1 hit k=69 press k=76`; a delay of 20 is too late, the 30 ticks of hitstun are gone before the beam reaches P2 across the center gap); `probe,mid,guard:1,p2on:guard:8:8` with the same input has P2 jump out of his guard; `8` with `on:land:0:2LK` presses on the landing tick; `2HK` with `gap:70,on:wake2:0:2LK` presses 2LK on P2's first tick able to act (`ON 1 wake2 k=97 press k=98`, the hit lands at k=102); Magneto's `w:70,6+HP` with `close_in,p2on:release:0:8` presses up on the first tick after P2 is let go; `236+PP` with `gauge:3,on:flashend:0:236+PP` and `MVC2_MEASURE_P1_PARTNERS=2c,05` is a DHC into Magneto.
  `set:<tick>:<item>:<value>[:<len>]` and `seton:<event>:<delay>:<item>:<value>[:<len>]` (probe jobs; the recordings of `docs/known-bugs`) write a field of a fighter, to build a state that inputs cannot reach. `<item>` is the watch's own (the paragraph on `MVC2_MEASURE_WATCH`, parsed by the same `tr_watch_parse`): `<who>.<field>` of `tr_watch_fields`, or the raw `<who>.w+<hex>:<1|2|4>` and `<who>.lw+<hex>:<1|2|4>` (the size is after a colon of its own, so a raw item holds two colons: `set:14:p1.w+1c:2:0x10`). `<value>` is decimal (signed) or `0x` hex and is cut to the field's own size and signedness (`-1` in a byte is 255); a value past 32 bits is refused. A float field (`pos_x`, `pos_y`, `spd_x`, `spd_y`, `acc_y`) takes a decimal with or without a fraction (`-100.5`, stored as a float; no exponent, no hex), an integer field takes no fraction. `set:` writes on probe tick `<tick>` (0 to 9999, counted from the input's first as `p2at:` counts it) and again each tick for `<len>` ticks (0 to 3600, default 1; 0 is every tick to the pass's end); `seton:` is the same starting `<delay>` ticks after an event (0 to 3600), with the event syntax and the detector of `on:` / `p2on:` (`tm_on_event`, `tm_on_detect`: `hit`, `guard`, `release`, `wake`, `land` with a fighter 1 or 2 and `#<n>` after the name, `flashend`; with no fighter given, `hit`, `guard`, `release`, `wake` and `land` are read on P2; `prev` is refused), so `seton:hit:2:p2.pos_y:200` writes two ticks after the first hit. Any number of `set:` (at most 32) and the `seton:` count among the 16 `on:` / `p2on:` chains; a `seton:` whose event never comes holds the pass open until `TM_PASS_FRAMES_HYPER` as an `on:` does. **Which side of the tick**: the write is made in `tm_tick` after everything else it does (the dummy, the `on:` pads, `p2at:`) and just before the game runs the tick, so it comes after the trace lines of `k=<tick>` and before the game's tick `<tick>`+1: the first `W` / `P2` line that shows it is `k=<tick>`+1 (`set:40:p2.vital_new:60` with a `p2.vital_new` watch reads 200 on `W k=40` and 60 on `W k=41`, and the Hadouken's 14 comes off 60 to 46). The trace gets `SET k=<tick> <item>=<value>` on the first tick of a token's writes and on the last (one line for `<len>` 1; a `<len>` 0 hold prints only the first), a `seton:`'s first one led by `ON set <event> k=<the event's tick> write k=<the write's tick>` (the write's tick is the event's plus the delay), and `ON set <event> never` at the pass's end if the event did not come. **Errors**: a token that is not of that shape (a `<tick>` that is no number, a missing value, a `<len>` past 3600, `prev` or an unknown event, no `probe` in the setup) and an item or a value the patch refuses (`MVC2_CS_WATCH_WRITE`, `tr_watch_write` in `src/dc/training_api.c`, called with `check` set before the job runs) are `JOBERR <id> setup <token>: <reason>` and the job is not run (`SKIP`, `job_error`; the next job runs): `unknown field`, `unknown who`, `bad raw read`, a value that is no whole number (or no decimal for a float field), and the two it refuses by design, the globals (`g.`) and the pointers to a work (`catch_w`, `target_w` and the others the watch prints as a work number: a field the game follows). A write the game turns down while the pass runs (no fighter in the team slot, no fight) is a `SETERR <id> k=<tick> <item>=<value> <reason>` line in the results and in `mvc2.log`, once for the job, and in the trace each time. The watch table now holds the computer's own fields too (`cpu_flag`, `cpu_routine_1` to `3`, `cpu_cmd`, `cpu_cmd_old`, `cpu_lv`, `cpu_lock_flag`, `cpu_ev_lv`). **Handing P2 to the game's CPU works with no further token**: `set:0:p2.cpu_flag:1:0` (a `len` of 0, from tick 0) makes `pl_move_fight` (`src/pl_main.c`) call `em_play` for P2: with P1 only waiting (`w:10,w:400`) P2 walks to P1, stops, goes back and forth, jumps and throws Hadokens (`act_st` 1, 10, 21; `cpu_routine_1` 0 and 1, `cpu_cmd` 1, 2, 5, 17) and hits P1 (a recording of 100 shots every 4 ticks shows it), and with P1 throwing Hadokens (`w:10,236+LP,w:60,236+LP`) it blocks (`act_st` 18, `cpu_routine_1` 13, `cpu_cmd` 26: chip damage, vitality 199) and then jumps over the next one. The pass runs to its own limit, as P2 is never in hitstun; the CPU's choices come from the game's random numbers, so a run is repeatable only with the same `seed:` and inputs.
  A write that turns `cpu_flag` from 0 to 1 also gives that fighter the start the game gives a computer side at a round's start (`tr_watch_write`, `src/dc/training_api.c`: `cpu_loop_max` and `cpu_routine_2` to 0, then the game's own `em_init`, `src/em_cmd.c`, which picks the mode 0 command script with `em_cmd_sel` and clears the command state, one `Rnd()` among them, so a `seed:` still decides the picks). Before this the token only set the flag: the side's command scripts (`cpu_norm_sc`) were never picked, and `em_play` (`src/em_play.c`) read a null script (`cmd_start`, `src/em_script.c`) as soon as `em_norm_set` sent it back to mode 0 with `cpu_routine_2` already 1: an access violation at `dc_game.dll+0x10C1D` on the first or second tick, for most seeds and every first pass of a sweep (rounds 5 and 6, beads 0cra.40). A held `set:` of 1 over ticks, or one when the flag is already 1, runs `em_init` once at most (only the 0 to 1 change does); `em_init` also clears `fly_flag` (`em_cmd_clr`), as at a round's start, so a P2 written to the CPU while he flies loses it.
  Round 6 fixes to the tokens' reading (bead 0cra.40). **A setup token in the input field is a JOBERR**: `input <token>: a setup token, it belongs in the setup field` (`tm_input_check`, `tm_is_setup_token`) for `on:`, `p2on:`, `set:`, `seton:`, `sweep:`, `until:`, `rule:`, `tropt:`, `type1:`, `pos:`, `gap:`, `gauge:`, `tail:`, `seed:`, `shot:`, `p2at:`, `probe`, `mid` and the others of the setup language: the input language reads them as no input, so an `on:flashend:...` there ran the pass with no DHC. **`h:<D>:<N>[:<buttons>]` is read inside the `|` chain of an `on:` / `p2on:`** like anywhere in an input (`6|h:6:4:HP`, `h:4:40`; checked with the build of round 6 and the earlier one, no refusal); a step that is refused now carries the reason in the JOBERR (`the step 'h:6:4:XX' is not an input: h:6:4:<buttons: LP HP ...>`; a hold of direction 5 with no button is "the chain presses no key"). **`shot:` in a sweep job** draws its shots in the winning pass's replay when `MVC2_SHOT` lists the numbers; with the variable unset the job gets `F5ERR <id>@<pass> shot: MVC2_SHOT is not set` and no files (the round 6 job `2d-U2-7` ran so, and with `MVC2_SHOT=1,...,40` it draws shots 1 to 40). **`TAG1` / `TAG2` after a DHC** are read by the game by `pl_change_ck` (`src/pl_com.c`): they come out only when the point fighter is on the ground, free of his hyper (a Venom DHC'd in stays in act 29 from tick 165 to 400 of the pass; the job `20-G2-2`'s presses fall at about ticks 285, 345 and 405, so none comes out; a press swept over L = 230 to 340 first gives a tag at L=308, tick 472, after a stretch of act 0 (400 to 438) and a jump (act 10, 438 to 464) in which none did, the reason not traced further) and they pull the partner in that slot: after Felicia's DHC to Venom the team order is Venom, Strider, Felicia, so `TAG1` brings Strider and `TAG2` Felicia (Felicia, Venom as the partner, `236+KK`, `236+PP`, `w:340`, then `TAG1` or `TAG2`: Strider, Felicia at work 4, 0). Pressed inside the hyper the tag is refused: the game's rule, not a dropped token.
  Round 6, values and lines (bead 0cra.40). **`gauge:<n>` with `gauge_off`**: the wait for level n needs the training's auto gauge to fill the gauge, so with it off the job used to wait 240 ticks and start with the reset's level 1 (144 points); now `tm_reset_and_setup` sets P1's level to n with 0 points within it (`MVC2_CS_GAUGE`, as `gauge2:` does for P2) and waits one tick, so the job starts with the level asked for whatever `gauge_off` does (without `gauge_off` the gauge fills to level n and the points the wait stopped at). The trace has a `GAUGE p1=<level>:<points> p2=<level>:<points>` line after each probe's `PROBE ... start` line. **A held `set:`** (a `len` over 1 tick) follows the team slot, not the fighter: each tick `tr_watch_write` takes the fighter now in the slot named (`p2`, `p2a`, `p2b`), so after a tag it writes the fighter who came in, not the one it started on. **`set:<tick>:p1.cpu_flag:1:0`** works as P2's does (P1 under the game's CPU, started with `em_init`: with P1 given no input he walks, jumps and attacks). **`dm_hit_cnt`** reads 0 on the tick a fighter wakes up and keeps the count of an earlier hit until the game resets it, so an `until:` on it (`until:p2.dm_hit_cnt>=1`) can win on a count left from before the thing it is meant to see: give it an `untilwin:<from>:<to>` that starts after the earlier hits (round 6 found false wins this way).
  Every job starts as clean as the first (beads 0cra.41 and the first-job parts of 0cra.40; no token, every job of every run). What a pass leaves in the game is more than the fields a token wrote: the random numbers, the frame counters, the computer's flag, the training's options and gauge. And the run's first reset is not the later ones: `training_host_frame` (`src/dc/training_api.c`) reseeds the random numbers (`rnd_set`, `nlRandomSeed`) and zeroes `Sys->game_timer0` only once the harness has set the turbo bypass, which its first tick does, so the first job started from the boot's own random state and frame count and every job after it from the reseeded one. `game_timer0`'s parity decides which side the game handles first (`src/pl_team.c`), and the first job's gauge filled one tick sooner; the same `p2at:97:4:300` back press guarded in the first job and hit in the second and third (`2b-U1`, the claw of Sabretooth's `236+PP`), and a second job's trace differed from its own trace run first from its 20th line on. `cpu_flag` stayed set after a `set:0:p2.cpu_flag:1:0` job (the next job started with the computer playing P2). Now the end of `tm_boot` (`training_measure.c`) keeps the game's whole state (`savestate_save`, the save the training's state slots use) before the character's first reset, and `tm_job_clean`, called first in `tm_measure_job` for every job (the first one too), loads it back (`savestate_load` and `sdl_audio_notify_rollback`, as `training_slot_load` in `training.c` does), puts the dummy's options and runtime back to the run's start (`training_dummy_set_defaults`, `training_dummy_set_persist(0)`), clears the harness's per-pass variables and starts the front end's frame count at 0 (`host_present_count_reset`, `ports/port/sdl/main_sdl.c`: a job's shots are numbered from 1, see `shot:` below). So a job is the same wherever it stands in a file: one job three times gives three traces that differ only in the job id, a job in the middle of a file gives the trace it gives alone (checked with `1d-G2-3` and `1d-G1-4` of round 5 and a file of two characters), `p2.cpu_flag` reads 0 in the job after a `set:` of it, and the first job's trace is what it was (the `r3proof` baseline). The load comes before the watch and the effect trace are handed over (it puts back the patch's own state, which has neither), and the trace gets `CLEAN game_hash=<hex>` after each job's `JOB` line (`savestate_game_hash` of the loaded state: the same value at every job of a character in a run). A job whose state cannot be loaded (none was kept, or the game refused it) is an `F5ERR <id> clean: ...` line and runs from where the jobs before it left the game. The passes of one job that has several (a frame-data job) are not separated this way, only the jobs; `tm_job_clean` is the function a pass of a sweep calls to start fresh.
  `sweep:<name>:<from>:<to>[:<step>]`, `until:<cond>[+<cond>...][:<ticks>]`, `untilwin:<from>:<to>` and `sweepall` (probe jobs; round 6, the G2 of `research/known-bugs/round6/harness-spec.md`) find the one value of a timing that makes something happen, in one job line. **Form**: the setup holds one or two `sweep:` tokens (`<name>` 1 to 15 letters, digits or `_`; `<from>`, `<to>` whole numbers with from at most to; `<step>` at least 1, default 1; the first token is the outer loop) and one `until:`; the job's input and its other setup tokens hold `{<name>}` wherever the value goes (`w:{S},5LP`, `p2at:{T}:5LP:2`, `on:hit#2:{S}:2|8|w:{T}|HK`; `{<name>}` is a whole number, so `w:{S}` is a wait of that many ticks). A cond is `<item><op><value>`: `<item>` is the watch's own (`p2.act_st`, `p1.pos_y`, `p1a.w+34a:2`, `g.hit_work_cnt0`; the paragraph on `MVC2_MEASURE_WATCH`) and need not be in `MVC2_MEASURE_WATCH`, `<op>` is `=`, `!=`, `>=`, `<=`, `>` or `<`, `<value>` a decimal (a float field is compared as a float). Conds join with `+` (a `+` before any operator belongs to a raw item such as `w+34a`; the value takes no `+` sign); a last `:<digits>` is the number of ticks in a row all the conds must hold (1 to 3600, default 1); `untilwin:<from>:<to>` counts only those ticks of the pass (the trace's `k`, 1 to 99999). The patch reads the item (`MVC2_CS_WATCH_READ` of `get_char_state`, `tr_watch_read` in `src/dc/training_api.c`, on `tr_watch_parse`'s table: an integer field by its own size and signedness, a float as a float, a work pointer as the work number the watch prints, a global as its number; `g.scr_excep` has two numbers and is refused, `g.scr_x_mode` and `g.scr_y_mode` are its halves) and an item that cannot be read at the moment (no fight, no fighter in the team slot) does not hold. **Passes**: pass 1 is the first value (the outer name changes slowest); each pass is the job with the values written in and the sweep tokens taken out (`tm_sweep_expand`), id `<id>@<name>=<v>[,<name2>=<v2>]`, run by `tm_measure_job` as a job of its own, so it starts from the run's boot state (`tm_job_clean`, the G1 paragraph above) with the job's own `seed:` and setup; a search pass has no trace and no shots (`g_sweep_quiet`: `tm_measure_job` leaves `g_trace` off and `tm_shot_job` draws nothing), and after each tick it runs from the input's first `tm_until_tick` tests the conds on the state the tick left, the tick the trace's `W k=<tick>` line reads. The first run of ticks long enough wins, and its first tick is the win's `k`; the pass goes on to its own end as a pass without the test does. At most 1000 passes. **Output** (the results file; the trace as well, when there is one, and `mvc2.log`): `SWEEP <id> <name>=<v>[ <name2>=<v2>] win k=<tick>` or `... miss` for each pass; without `sweepall` the search stops at the first win, with it every pass runs and writes its result row (id `<id>@<name>=<v>`); then `SWEEP <id> first_win <name>=<v>...` (or `SWEEP <id> none` and a row of status `NO_WIN`, note `sweep_none`). The first winning pass is then run again by `tm_sweep_job` as an ordinary job (the job's `shot:` token on, the trace, the watch and the effect trace as for any job): its trace is the trace the same job gives alone (the same `JOB <id>@<name>=<v> ...` line, 443 lines of `g2-all` equal line for line, and the five shots equal by their MD5), and its result row (the job's row, id `<id>@<name>=<v>`) is the sweep's. If it does not win on the tick the search pass did, or ends in another status, `SWEEP <id> replay_differs search k=<k> <status>, replay k=<k> <status>` says the game did not do the same twice (the boot variance of the G1 paragraph can do it between runs, never inside one). **Errors**, all `JOBERR <id> <reason>` with the job not run (`SKIP`, `job_error`) when the file is read: a `{` in a job with no sweep, a `{name}` that no `sweep:` has, a swept name that no `{name}` uses, a `{` in the job id, a malformed `sweep:`, `until:` or `untilwin:` (each says its form), a second `until:`, a third `sweep:`, `until:` / `untilwin:` / `sweepall` with no `sweep:`, a `sweep:` with no `until:` or with no `probe`, more than 1000 passes, and a pass whose written-out input or setup is refused by the checks any job goes through (`sweep pass S=30: ...`); and `setup until:<item>: unknown field 'p2.nosuch'` (the patch's reason) when the character is booted. With no sweep token a job runs as it did, and the three baseline jobs of `runs/r3proof/baseline` (`36-G1`, `3a-G4`, `3a-G5`) give the same results file and a trace that differs only in G1's `CLEAN` line. `JOB g2-a NORM w:{S},5LP auto probe,close_in,seed:1,tail:90,guard:1,p2at:40:5LP:2,sweep:S:10:60,until:p2.act_st=32` (Ryu: P2 guards the jab until the tick his own jab comes out and leaves him open) prints `SWEEP g2-a S=37 win k=41`, `SWEEP g2-a first_win S=37` and the row `g2-a@S=37`, and its trace has `W k=41 p2.act_st=32`; with `sweepall` and `sweep:S:35:39` the lines are `miss, miss, win k=41, win k=42, win k=43`; `sweep:S:30:50:10,sweep:T:36:44:4` over `w:{S}` and `p2at:{T}:5LP:2` is nine passes in the order S=30 T=36, 40, 44, S=40 ..., and wins at `S=40 T=40 k=44`.
  Round 6, G3 to G5 (`research/known-bugs/round6/harness-spec.md`; probe jobs). **Flying Screen in the watch (G3)**: `fly_screen_flag` is a field of the watch table (`p1.fly_screen_flag`, `p2a.fly_screen_flag`, ...: set by `dm_buttobi` and `dm_air_combo_ck` at the end of an air combo, or by a hit row with `FLY_SCREEN`, `src/pl_dmg.c`), and `g.fly_cam` is 1 on a tick in which `scr_mode_move` (`src/scr.c`) took the Flying Screen camera (`scr_x_pl1`/`scr_y_pl1` or the P2 pair), else 0: `scr_move` clears the read-out `scr_fly_cam` at each frame's start and `scr_mode_move` sets it in the two branches that take that camera, which are the ones with a flagged point fighter and either unequal hit stops or none at all, so the camera is the ordinary one while both fighters share a hit stop (`g.fly_cam` 0 with the flag 1 for the hit stop of the blow that sets it) and while a hyper freeze or a partner's snap holds it; nothing in the game reads `scr_fly_cam`. `g.hyper_bit0`, `g.hyper_bit1`, `g.hyper_cnt0` and `g.hyper_cnt1` read each side's `vs_sys_work.hyper_bit[]` and `hyper_cnt[]` (the chain of hyper combos that `act_st_set`, `src/pl_act.c`, writes at an `N_SUPER`). **`rule:<n>:<v>`** sets the versus home rule `n` (0 to 15, the order of `net_rule_set` in `src/pl_sw.c`: 0 damage level, 1 time speed, 2 round time, 3 speed fix, 4 auto gauge, 5 gauge double, 6 red vital keep, 7 vital drain, 8 red vital rule, 9 guard damage rule, 10 share vital, 11 one character, 12 `delay_hyper_free`, 13 `armor_all`, 14 unused, 15 partner rule) to `v` for the pass: `net_rule_set` copies `net_w.rule[]` into `Sys` only when a network game starts, so the training fight reads the `Sys` field and that is what `MVC2_CS_RULE` (`tr_rule_set`, `src/dc/training_api.c`) writes (`net_w` is left alone; rule 11 is the two bits `one_char` and `unk_b7`, rule 15 `partner_ng` 1 or `partner_free` 2, as `net_rule_set` splits them). The value is 0 to the rule's largest (`tr_rule_max`: 1 for a flag, 2 or 3 for the levels). `rule:13:1` is `armor_all`: `pl_move_fight` (`src/pl_main.c`) gives every fighter without armour `armor_timer_flag` 1, so a hit takes vital and the hit stop but no hit reaction. **`tropt:<name>:<v>`** sets a training-menu option for the pass: `delay_hyper_free` (0 or 1: the DELAY HYPER FREE row; `act_st_set` then sets `hyper_bit` to 0x10 alone at an `N_SUPER`, so no fighter is barred from the chain by his own bit), `damage_level` (0 to 3), `game_speed` (0 to 2) and `damage_disp` (0 or 1), by `training_option_host` (`src/pl_sw.c`, behind `MVC2_CS_TROPT`), which sets the training's own work and the `Sys` field as `training_rule_set` does (`vs_rule_set` for the speed); the other options belong to the dummy or the gauge tokens and are refused. Both go in after the pass's reset (the reset runs `training_rule_set`, which would put the options back from the training's work) and are put back at the pass's end with the value the game held before, whatever the pass did; `tm_job_clean` (G1) starts each job from the boot state, so one job's token never reaches the next (a job with the token, then one without, then one with: the middle one is as if the token did not exist). The trace prints `F5 rule:<n>=<v>` / `F5 tropt:<name>=<v>` with the value read back after the write, and `F5 rule:<n> end=<v>` / `F5 tropt:<name> end=<v>` at the pass's end (`tm_rule_apply`, `tm_rule_restore`, `ports/port/training/training_measure.c`); a write the game refuses is an `F5ERR` line. A malformed token is a `JOBERR <id> setup <token>: <reason>` and the job does not run: a rule above 15 or no number, a value that is no whole number 0 to 127, an unknown name, the same rule or option twice, a token in a job with no `probe`, and (asked of the patch, with `set_char_state` side 1, before the job runs, and for each pass of a sweep) a value the rule or option does not have (`rule:13:2`, `tropt:delay_hyper_free:2`). Either takes `{<name>}` of a `sweep:` (`rule:13:{V}`). `JOB g4-on NORM w:10,5MP auto probe,close_in,tail:60,rule:13:1` against the same job without the token: P2's `act_st` stays 0 with `armor_timer_flag` 1 at the hit (vital 200 to 196, `hit_stop` 10 then 15, no `act_st` 32), against `act_st` 32 without it, and a third job with the token again reads as the first; `JOB g5-on HYPER w:70,63214+PP auto probe,pos:1100:1245,gauge:5,tropt:delay_hyper_free:1,on:flashend:0:236+PP,on:prev:63:236+PP,on:prev:50:63214+PP,tail:400` (Bison's team hyper chain, `MVC2_MEASURE_P1_PARTNERS=00,05`) with `g.hyper_bit0` in the watch reads 16 through the chain with the option and 17, 19, 23 without; and Strider's `p1.fly_screen_flag`/`g.fly_cam` in an air combo that ends with his blow-away read 1 and 1 (0 during the 10 ticks of the hit stop that follows the hit) against 0 and 0 on the ground.
  Three more probe features (bead 215i). **A knock-out that ends the round**: a `ko:` or `vit2:<n>,noheal` job whose hit kills the point fighter of a side whose partners are dead ends the round (`round_end_set`, from `vs_move_fight` in `src/vs_sys.c`, puts the round into `VS_END_WAIT`, then `VS_WIN`, `VS_BONUS`, `VS_EXIT`, and `vs_move_exit` sets `r_no_4` 3, which `play_end` in `src/s_play.c` takes on to the next stage of the game): the pass shows the dead body and the round's end, has no snapshot from then on and stops (`PROBE <id> end round_over ticks=<n>` in the trace). The job after it used to find the fight gone: the reset was only taken in `VS_FIGHT` (`dc_training_request_reset`), so its ten ticks ended in `TIMEOUT`, and every job of the run after it too. Now the reset is taken in the round's end steps as well (`dc_training_round_over` and `training_host_frame` in `src/dc/training_api.c`: while `r_no_4` is still 2, the `play_move` step, `training_restart_host` runs as it does from the pause menu's restart, `vs_round_init` and `pl_init` clearing the round, the ko count and every fighter's state), and the pass puts the training's no-knock-out rule back whatever the state (`MVC2_CS_TRAINING_KO` is handled before the point fighter is looked up, which a dead round no longer has; it stayed off before, so the passes after it could be knocked out too). The next job runs normally, from the reset's placement and vital 200. A normal fight never reaches those steps in the training (`Sys->no_ko_flag` 1: nothing is knocked out), so a player's reset is unchanged. The round end cannot be undone once the game has moved past `VS_EXIT` (`r_no_4` 3 and on; the end steps last the end wait, `vs_move_win`'s 130 ticks of the winner's pose and `vs_move_bonus`'s 120 of the fade, and the next job's reset comes a few ticks after the pass stops, so a run of jobs meets this only if something waits that long between two of them; not tried): a job that finds the fight not running after its reset is not run, its row is `NO_FIGHT` with the note `reset_failed` and the results get `F5ERR <id> the fight is not running after the reset (training state <n>): a round end (a knock-out) before this job cannot be undone` (also in `mvc2.log`), where it used to be a bare `TIMEOUT`. **Shots for one job**: `shot:<every>:<limit>[:<start tick>]` (probe jobs, and the first special of any other job) gives the job its own shots in place of `MVC2_MEASURE_SHOT`: every `<every>`th tick from the start tick (a probe's tick, as the `SHOT` lines count it; default 1, so ticks 1, 1+n, 1+2n ...; for a job that is not a probe, the special's own tick), at most `<limit>` frames in this job (`tm_shot_job`, `training_measure.c`). The frames are numbered from 1 in each job, because the game names a file by the count of frames drawn (`shot_due` and `screenshot_buf` in `ports/port/sdl/main_sdl.c`) and each job starts that count again (`tm_shot_job` calls `host_present_count_reset`, see "Every job starts as clean as the first" above): the second job's first shot is `shot_1.bmp` again, whatever the first one drew, and it writes over the first job's files of the same numbers (a recording that needs both keeps the first job's files before the second job runs, or runs it in a run of its own). `MVC2_SHOT` must list every number a job draws (`MVC2_SHOT=1,2,...,<the largest limit>`), or the frames are drawn and not saved, which is an `F5ERR <id> shot: MVC2_SHOT is not set` when the variable is not set at all. A job without the token has the environment's shots, numbered from 1 as well and cut by `MVC2_MEASURE_SHOT`'s limit (a job's own; 40 by default). Each shot's line is `SHOT <n> probe_tick=<t> job=<move id>` (a special's: `SHOT <n> special_tick=<t> anim=.. ano=.. x=.. y=.. job=<move id>`), `<n>` being the file's number. `shot:` with an every, limit or start outside 1 to 3600, 1 to 9999, 1 to 3600 or with a missing limit is a `JOBERR`. The first tick of a probe's input was drawn but never counted or listed, so each probe job's files ran one past its `SHOT` lines and a second job's numbers were off by one more: it is counted now (`tm_shot_probe_first`), a `SHOT <n> probe_tick=1` line, the ticks the environment's shots draw staying 1, then 2, 2+n ... as they were. **A button held through a walk**: `h:<D>:<N>:<buttons>` holds direction D and the buttons for N ticks, in a job's input, an `on:` / `p2on:` chain, a `pre:` and everywhere the input language is read (`tm_hold_parse`, `tm_run_token`; it has been in the language since the air dash's tests, see `h:<D>:<N>:<BTN>` above, and `h:6:40:LP` is the example): the buttons are the names of an input (`LP`, `PP`, `LP+LK`, `A1`, `TAG1`, `START` ...). The first of the N ticks is the button's press, so on the ground the normal it starts runs first (Ryu's `5LP`: about 12 ticks of `act=20` with `x` still) and the walk goes on after it with the button held and no second press, `in=00600` (forward and LP) in the `T` line all N ticks and `x` rising 6.7 a tick (checked with Ryu: `w:10,h:6:40:LP` is `act=20` with `x` still for 12 ticks, then `act=1` and `x` from -87 to 87). A malformed `h:` is no longer cut or read as 0 ticks: N must be a whole number 1 to 3600, D a digit 1 to 9, and every button a known name; a job's input with one is a `JOBERR <id> input h:..: <the form>` and the job is not run, an `on:` chain with one a `JOBERR` as every malformed chain, and a `pre:` or any other place that plays one prints `INPUTERR <token> <the form>` and goes on without it.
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
  `gauge_off` (any job) turns the training option "auto gauge" off for that job, so the hyper gauge stays where the reset left it (level 1, 0 points) instead of filling by 4 points a tick (a `gauge:<n>` in the same job sets P1's level to n by hand, see the round 6 notes).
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
  training to the next;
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
  of the exe;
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
  instances over loopback through the `match`, `ahead`, `spoof`, `openfail`, `kill` and `desync` cases;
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
| F9                           | switch to the other version                                       |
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
(`port/training/training_measure.c`), in batches with no window focus, and merges the results into one file per character, `tools/movelist_measured/char_XX.txt`, which the generator reads.
With `--moves` only the rows asked are measured and replaced, and only their characters are regenerated; with `--chars` the regeneration rebuilds the measured characters and every other character whose inputs changed (`gen_movelists --changed`), with `--all` all 59.
`--out-dir DIR` writes only the rows of this run, one `DIR/char_XX.txt` per character in the format of `tools/movelist_measured/` (the folder is made if missing, and a measured character's earlier file in it is replaced), and writes nothing in the repository: no merge into `tools/movelist_measured/` and no regeneration (it implies `--no-gen`); the move editor's "Try this move" reads them. `--p2 A,B,C` sets `MVC2_MEASURE_P2` (player 2's team, three hex ids from `00` to `3a`) for the game the tool starts; any other value is a usage error (exit code 2) before anything runs.
`--cancel-file PATH` makes the run stoppable from outside (the move editor's Cancel creates the file): the tool looks for PATH before each batch and while the game runs; once it exists the game is stopped, no further batch starts, nothing is merged, written or regenerated, and the tool prints `CANCELLED` and exits with code 3. From its `measured ` line on the results are being written and PATH is no longer looked for.
A measured value wins over the computed one. A move the harness cannot measure keeps its computed value.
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

F9 switches to the other version while playing, if its data was found too. It's a fresh start, exactly as if you'd
started that version from the command line.
