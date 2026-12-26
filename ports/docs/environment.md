# The environment variables

Paths in this page are written as in `ports/README.md`: `port/` is under `ports/`; `src/`, `tools/` and `docs/` are under the repository root.

The `MVC2_*` environment variables are the rows of one table, `port/env/host_env.c`, and [`ENV.md`](../ENV.md) is that table as a page (`mvc2dc.exe --env-list=FILE` writes it, and the registered test `env-list` (`tools/c/build/test_env_list.exe`) checks it, with every `MVC2_` name the tools and scripts of this repository use): for each name its kind, its truth rule (the rules differ: `MVC2_HEADLESS=0` still turns it on), who reads it and what it does. A variable that starts with `MVC2_` and has no row is logged once at start-up (`env: MVC2_X is set but no row ...`), so a misspelt switch is no longer ignored in silence. A new switch is a new row, and its page is written again. The code reads them through `host_env_str`, `host_env_int` and `host_env_on` (`port/env/host_env.h`), once each. `host_test_run()` (the hidden window, the soft renderer, no audio: any check, `--headless`, `MVC2_HEADLESS` or `MVC2_FRAMES`) and `host_scripted_run()` (`MVC2_FRAMES` is set: the player's files are left alone) are the two predicates the code asks.

Test runs show no message boxes and run as fast as they can unless `MVC2_FPS` is set:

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
  minimized; a window shown with `MVC2_SHOW_TEST_WINDOW` is put on screen by a restore). On Windows no frame is drawn
  while the window is minimized but those of `MVC2_SHOT`, which come out as they would have, and the game runs the
  same: a test that looks at its shots alone starts with `1:minimize`; `n:nodraw` drops the game's drawing from frame n on, for
  a test that looks at no picture (ignored with `MVC2_SHOT` or the hashes of `MVC2_FRAMELOG`);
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
- `MVC2_PUNISH_TRACE=1` logs a `PUNISH` line in `mvc2.log` for the first hit of each combo (`pl_punish_hit`, `src/pl_punish.c`): `kind=` `punish` (the defender was in the recovery of his own attack), `counter` (in its startup or active frames) or `none`, with the defender's `act`, `anim`, `atck` byte, `phase`, `rec=elapsed+left`, `total`, `risky` and the side's two counts.
- `MVC2_PDS_TRACE=1` logs a `PDS` line in `mvc2.log` for every hit of a move flagged for PDS (its use in the combo, its free uses, its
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
- `MVC2_SECTIONS=folder` reads the fighters' palette section files (`PL2A.SEC`, made from `assets/sections`; the format is
  in `assets/sections/format.md`) from that folder in place of `sections` beside the exe; `0` reads none, and every
  sprite is drawn in the game's own 16 colours a line. The log names each file read, or says that it is not valid;
- `MVC2_SECTION_COLOURS=file` gives palette sections colours of their own (`port/nl/nl_section.c`), a line each:
  `<id> <colour> <section> <slot>=<ARGB4444> ...`, such as `2A * boots 2=FFFF 3=FEEE`: the fighter's id in hex, one of
  the six colours (0 to 5) or `*` for all, the section's name in the file, and the slots it takes over (`a` to `f` from
  10 on; two digits when the palette line is not the first). A line that starts with `#` is skipped, and one that names
  nothing in the file is logged. A section keeps the game's colour through a flash, a burn or a glow, and is halved with the
  rest while a hyper darkens the fight. Only the picture changes: no save state or netplay check knows of it;
  `ports/tools/sections_test.ps1` is the end-to-end test of both (`mvc2_test run sections`);
- `MVC2_PAINTINGS=folder` reads the fighters' packed pictures (`PL2A.PNT`, the painting; `PL2AS.PNT`, the shouting
  drawing; `GLOW.PNT`; made by the build with `paint_pack`, `tools/c/docs/cmd/paint_pack.md`) from that folder in place of
  `paintings` beside the exe; `0` reads none. A fighter's shouting drawing, in the colours he wears, takes the place of
  the game's picture of him in the hyper cut-in, the tag freeze, the team hyper and on the versus screen, and shows in a
  variable counter's stop too, where the game has none; his painting's face takes it in the life bars, in all their
  styles, over the flat colour of his assist type (`port/nl/nl_painting.c`, `portrait` in `port/nl/fight_hud.c`). His edited palette sections
  (`MVC2_SECTION_COLOURS`) show in a map that has sections: today's paintings, not the drawings. A fighter without a
  drawing, or whose drawing's file is not valid (the log says so), has his painting everywhere, and one with no file the game's picture. The pictures are made from the character
  select on; the log says when each is made and when one goes up on the screen, and which one was not ready (the game's picture
  then stays for as long as that one is up; in the life bars of the port's looks only the flat colour shows until the face is made). A scripted run (`MVC2_FRAMES`) waits for them unless it has a frame rate (`MVC2_FPS`), and a player's game does not. Only
  the picture changes: no save state or netplay check knows of it.
  The new select screens take the paintings and the faces from the same folder (`SELECT.PNS`, `PL2A.PNO`,
  `port/nl/select_art.c`), and with `0` have none.
  `ports/tools/paintings_test.ps1` is its end-to-end test (`mvc2_test run paintings`);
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
- `MVC2_CLOCK=seconds` (UTC) fixes the clocks;
