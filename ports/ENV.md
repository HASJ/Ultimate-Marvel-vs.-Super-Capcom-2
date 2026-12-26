# The MVC2_* environment variables

Written by `mvc2dc.exe --env-list=FILE` from the table in `ports/port/env/host_env.c`; do not edit it by hand.
`tools/c/build/test_env_list.exe` checks that this page is the table, and that every `MVC2_` name the tools and
scripts of this repository use is a row. A name of the environment that starts with `MVC2_` and has no row is
logged at start-up.

- **kind**: a switch, a number, a text, a list or the name of a file or folder.
- **rule**: how the code decides today. Each name keeps its own, and they differ: for a switch,
  "set at all" means that `=0` turns it on; "set and not 0" is `host_env_on`; "number, not 0" is `atoi() != 0`;
  "off only for number 0" is on when unset; for a number, a text, a list or a file the value itself is the setting.
- **read by**: `port` is the port's own code (`ports/port`); `game` is the game's code (`src/`, through
  `host_env_on`); `tools` is a program of `tools/c` or a script of `ports/tools`.
- **flags**: `plays`: changes play, so a netplay session sends a hash of these in its hello and refuses a peer
  that differs; `tests`: the tests and scripts of this repository set it; `uncached`: read every time (a test
  changes it inside one process); the others are read once, at first use.

| name | kind | rule | read by | flags | what it does |
|---|---|---|---|---|---|
| `MVC2_AA` | number | the value | port |  | anti-aliasing level, 1 to 4 |
| `MVC2_ADX_AHEAD` | switch | number, not 0 | port |  | ADX music read ahead on a thread; on when not 0 (the second reader, music_ahead, is on when unset) |
| `MVC2_ADX_FILL` | switch | number, not 0 | port |  | ADX buffer refilled between frames; on when not 0 |
| `MVC2_ADX_THREAD` | switch | number, not 0 | port |  | ADX buffer refilled on a thread; on when not 0 |
| `MVC2_ANISO` | number | the value | port | tests | anisotropic filtering level |
| `MVC2_ARMDEC8` | switch | number, not 0 | port |  | the sound CPU's 8-bit decode cache; on when not 0 |
| `MVC2_ARMFAST` | switch | number, not 0 | port | tests | the sound CPU's fast paths; on when not 0 |
| `MVC2_ARMJIT` | switch | number, not 0 | port |  | the sound CPU's translator; on when not 0 (off by default) |
| `MVC2_ARMJIT2` | number | the value | port |  | the sound CPU's second translator level (default 0) |
| `MVC2_ARMRATE` | number | the value | port |  | the sound CPU's rate |
| `MVC2_ARMSMALL` | number | the value | port |  | the sound CPU's inlining level (2 is the commonest inline) |
| `MVC2_ARMTRACK` | switch | off only for number 0 | port |  | the sound CPU tracks its translated code; 0 turns it off |
| `MVC2_ASPECT` | text | the value | port | tests | 4:3 or 16:9 |
| `MVC2_CHECK_LOG` | file or folder | the value | port |  | MVC2_CHECK builds: the file of the checks' log (default check.log) |
| `MVC2_CLOCK` | number | the value | port | tests | UTC seconds that fix the game's clock; acts only in a run with MVC2_FRAMES (a netplay host sends it) |
| `MVC2_CONFIG` | file or folder | the value | port | tests | the folder (or the .cfg file's folder) of mvc2.cfg, mvc2.log and the saves; --config alone is ignored |
| `MVC2_DC_DISC` | file or folder | the value | port | tests | the Dreamcast game data's folder or image |
| `MVC2_DC_HOLD` | switch | number, not 0 | port |  | the disc's files read ahead on a thread; on when not 0 (Windows needs it set, elsewhere 0 turns it off) |
| `MVC2_DEVWAV` | file or folder | the value | port |  | records what the audio device is given to this .wav file |
| `MVC2_DEV_PATCHES` | switch | only 1 | port | tests | a patch folder with no manifest.sig loads; on only for the word 1 |
| `MVC2_DIAG_TEST` | text | the value | port |  | crash or stall: the watchdog's note is tried at turn 600 |
| `MVC2_DISC_CHD` | switch | number, not 0 | port |  | a CHD image is read in place; on when not 0 (unset: the platform's choice) |
| `MVC2_DISC_FILES` | switch | number, not 0 | port |  | the disc read as a folder of files; on when not 0 |
| `MVC2_DISC_IN_PLACE` | switch | number, not 0 | port |  | 3DS and PSP only: an image is read in place; on when not 0 |
| `MVC2_DISC_WARM` | switch | number, not 0 | port |  | Windows, a disc as a folder: the warm-up thread; 1 or 0 (unset: on in a normal run, off in a test run) |
| `MVC2_DISPLAYS` | list | the value | port |  | all, or boxes, meter, inputs, readouts: turns those training displays on |
| `MVC2_DRAIN_TRACE` | switch | set and not 0 | game | tests | logs a DRAIN line when a Soul Drain shot ends (src/shl03_00.c) |
| `MVC2_DSP` | number | the value | port |  | the DSP: a mode number for aica_set_dsp |
| `MVC2_DSPDUMP` | switch | set at all | port |  | dumps the DSP's program; set at all |
| `MVC2_DSPJIT` | number | the value | port |  | the DSP's translator mode |
| `MVC2_DUMMY_CHECK_ONLY` | text | the value | port |  | --dummy-check runs only the named part |
| `MVC2_DUMP_SAMPLE` | number | the value | tools |  | the catalog fixture dumper walks every K-th function of a file |
| `MVC2_EDITOR_KEEP` | number | the value | tools |  | the move editor keeps that many characters in memory (0 to 255) |
| `MVC2_FILTER` | number | the value | port |  | the sound's output filter |
| `MVC2_FILTER_SCALE` | number | the value | port | tests | the texture filter's scale |
| `MVC2_FILTER_TARGET` | text | the value | port | tests | all, sprites or 3d: what the texture filter works on |
| `MVC2_FIQFAST` | switch | off only for number 0 | port |  | the sound CPU's fast FIQ path; 0 turns it off |
| `MVC2_FLUSH` | switch | off only for number 0 | port |  | the board flushes the CPU's cache lines; 0 turns it off |
| `MVC2_FL_AUDIO` | switch | set at all | port |  | a test run opens the audio device anyway (to time it); set at all |
| `MVC2_FPS` | number | the value | port | tests | the display's frame rate for a run, any number; 0 runs as fast as it can; a run with MVC2_FRAMES and no MVC2_FPS runs unpaced |
| `MVC2_FRAMELOG` | file or folder | the value | port | tests | writes a line a frame (milliseconds, disc reads, hashes) to this file |
| `MVC2_FRAMELOG_NOHASH` | switch | number, not 0 | port |  | with MVC2_FRAMELOG: no frame hashes, so a minimized window is not asked to draw; on when not 0 |
| `MVC2_FRAMES` | number | the value | game | tests | a test run of that many frames (a hidden window, no audio, the player's files left alone); 0 or empty gives a hidden run that never ends. Also read by the game (src/s_pl27.c: the gate of MVC2_KEN_DASH_GAUGE) |
| `MVC2_FREEPLAY` | switch | number, not 0 | port |  | free play; on when not 0 |
| `MVC2_FULLSCREEN` | text | the value | port |  | the full screen kind (off, desktop, ...); wins over mvc2.cfg |
| `MVC2_GD_AHEAD` | switch | number, not 0 | port |  | GD reader reads ahead; on when not 0 |
| `MVC2_GD_ASYNC` | switch | number, not 0 | port |  | GD reads on a thread, in a run with no fixed host frame time; on when not 0 |
| `MVC2_GD_HANDLES` | number | the value | port |  | how many open files the GD reader holds |
| `MVC2_GD_KEEP` | number | the value | port |  | GD reader keeps read files: 0 off, 1 on, a larger number is how many |
| `MVC2_GD_LATER` | switch | off only for number 0 | port |  | GD reader: read the disc later than the mount; 0 turns it off |
| `MVC2_GD_NEXT` | switch | number, not 0 | port |  | with MVC2_GD_AHEAD: the next file too; on when not 0 |
| `MVC2_GD_NOBUF` | switch | number, not 0 | port |  | GD reader opens files with no buffer; on when not 0 |
| `MVC2_GD_OPEN_TEST` | switch | number, not 0 | port |  | PSP only: a disc open test; on when not 0 |
| `MVC2_GD_PROGS` | switch | number, not 0 | port |  | GD reader keeps the program files; on when not 0 |
| `MVC2_GD_SEEK` | number | the value | port |  | the GD drive's simulated seek time |
| `MVC2_GEN_JOBS` | number | the value | tools |  | gen_movelists: child processes when --jobs is not given (1 to 64) |
| `MVC2_GEN_TEST_ALL` | list | the value | tools |  | gen_movelists, for its test: the characters that stand for all 59, 00,05 |
| `MVC2_GEN_TEST_FAIL_CHAR` | text | the value | tools |  | gen_movelists, for its test: the children of that character fail on purpose |
| `MVC2_GL1` | text | the value | port |  | words that switch parts of the OpenGL 1 renderer |
| `MVC2_GPUCOUNT` | switch | off only for number 0 | port |  | GPU renderer: 0 draws every layer with no count |
| `MVC2_GPUCUT` | number | the value | port |  | how the sorter cuts crossing triangles (default 1) |
| `MVC2_GPUDEBUG` | switch | set at all | port |  | gpu_bench creates its GPU device with the debug layer; set at all |
| `MVC2_GPUEDGES` | text | the value | port |  | 0 leaves a triangle's edges to the GPU |
| `MVC2_GPULAYERS` | number | the value | port |  | most layers a peel draws (12, or 4 with the sorter off) |
| `MVC2_GPUSORT` | switch | off only for number 0 | port |  | GPU renderer: the translucent sorter; 0 peels the whole list |
| `MVC2_GPUSTATS` | file or folder | the value | port |  | GPU renderer: a line a frame to this file |
| `MVC2_GPUSTATS_DUMP` | list | the value | port |  | with MVC2_GPUSTATS: frames n,m,... whose translucent list is written to file.n.txt |
| `MVC2_GPUSTATS_SYNC` | switch | number, not 0 | port |  | with MVC2_GPUSTATS: wait for each frame's GPU work; on when not 0 |
| `MVC2_GRAV_TRACE` | switch | set and not 0 | game |  | logs the counter tag's gravity and wait lines, and the tag freeze, portrait and control lines of the counter tag and the super tag (src/pl_tag.c, pl_team.c, shl2c_03.c) |
| `MVC2_GROUND_AIR_SURVEY` | file or folder | the value | tools |  | test_ground_air_survey: the folder to write the survey to |
| `MVC2_GUARD_TRACE` | switch | set and not 0 | game | tests | logs the guard's lines (src/pl_main.c) |
| `MVC2_HEADLESS` | switch | off for 0, off, no, false or empty; any other value on | port | tests | a test run with no frame count: the window hidden (same as --headless); 0, off, no or false are off, any other value on (before: set at all, so =0 turned it on) |
| `MVC2_HOP_TRACE` | switch | set and not 0 | game | tests | logs a hop line a frame (src/pl_sub.c): the jump measurement |
| `MVC2_HUD` | text | the value | port |  | sharp, smooth or arcade |
| `MVC2_HUNT` | file or folder | the value | port |  | a test run's memory-hunt script |
| `MVC2_HUNT_DUMP` | list | the value | port |  | name=address,... the hunt dumps |
| `MVC2_HUNT_SYMS` | list | the value | port |  | name=address,... for the hunt script |
| `MVC2_HUNT_TRACE` | file or folder | the value | port |  | the hunt's trace file |
| `MVC2_INPUT_LOG_COLD` | text | the value | tools |  | test_input_log: a cold run, <id>|<stamp path>[|<root>] |
| `MVC2_JUKEBOX` | text | the value | port |  | stage or a stage's number: training's jukebox for a run, ignoring mvc2.cfg |
| `MVC2_KEN_DASH_GAUGE` | switch | set and not 0 | game | plays tests | src/s_pl27.c: Ken's side starts with a full gauge (5 levels, 720 points); only with MVC2_FRAMES |
| `MVC2_KEN_DASH_TRACE` | switch | set and not 0 | game | tests | logs KENDASH lines (src/s_pl27.c) |
| `MVC2_LATE` | number | the value | port |  | a test run waits that many milliseconds in every frame before showing it |
| `MVC2_LOAD_KB` | number | the value | port |  | kilobytes the game's loader may use |
| `MVC2_LOG` | switch | off for 0, off, no, false | port |  | 0 or off: no mvc2.log (naomi_board.c); off, no, false or 0 in any case (start.c's config_log_off); unset follows mvc2.cfg's log |
| `MVC2_LZ_CACHE` | number | the value | port |  | the LZ unpack cache mode (default 0) |
| `MVC2_LZ_KEYS` | number | the value | port |  | the LZ cache's key mode |
| `MVC2_MEASURE_EF` | list | the value | port |  | with MVC2_MEASURE_TRACE: <ef_no hex>,... or all: a probe or a measuring pass prints the live works of those effects each tick (E lines; ports/docs/measuring.md) |
| `MVC2_MEASURE_FULL_RESET` | switch | set and not 0 | port |  | every reset of a measurement runs the game's own restart instead of loading the state kept after the first one of its kind (ports/docs/measuring.md) |
| `MVC2_MEASURE_JOB` | text | the value | port |  | the jobs MVC2_MEASURE_TRACE follows |
| `MVC2_MEASURE_NO_AIR` | switch | set at all | port |  | leaves the air pass out; set at all |
| `MVC2_MEASURE_NO_DOWN` | switch | set at all | port |  | leaves the down pass out; set at all |
| `MVC2_MEASURE_P1_PARTNERS` | list | the value | port |  | player 1's two partners as hex ids, 39,1b: the assists A1 and A2 call |
| `MVC2_MEASURE_P1_TYPES` | list | the value | port |  | player 1's three assist types, 0,1,2 (0 alpha, 1 beta, 2 gamma, point fighter first), unless the first job's type1: token says |
| `MVC2_MEASURE_P2` | list | the value | port | tests | player 2's team as three hex ids, 03,05,27: a mirror match |
| `MVC2_MEASURE_P2_TYPES` | list | the value | port |  | player 2's three assist types, as MVC2_MEASURE_P1_TYPES (the type2: token) |
| `MVC2_MEASURE_REFIRE` | switch | set at all | port |  | has a job fire again; set at all |
| `MVC2_MEASURE_SHOT` | text | the value | port |  | n[,limit]: a measurement draws every n-th tick to be shot with MVC2_SHOT |
| `MVC2_MEASURE_TRACE` | text | the value | port | tests | traces the measuring ticks (which jobs: the form training_measure.c reads) |
| `MVC2_MEASURE_WATCH` | list | the value | port |  | with MVC2_MEASURE_TRACE: <who>.<field>,... a probe or a measuring pass prints those fields of the player works and the globals each tick (a W line; ports/docs/measuring.md) |
| `MVC2_MESH_CHECK` | number | the value | port |  | meshes checked per frame, 0 to 255 (default 64) |
| `MVC2_MIRROR_HIT_EARLY` | switch | set and not 0 | game | plays | the same 48 frames in, leaving her a point of gauge |
| `MVC2_MIRROR_HIT_HER` | switch | set and not 0 | game | plays | the opponent's standing LP strikes her 150 frames into the double's following |
| `MVC2_MIRROR_LOW_VITAL` | switch | set and not 0 | game | plays | the opponent has 3 points of vital left, and the training knocks out |
| `MVC2_MIRROR_NO_AUTO_GAUGE` | switch | set and not 0 | game | plays | training's auto gauge off while the double is on |
| `MVC2_MIRROR_NO_PUSH` | switch | set and not 0 | game | plays | her body shoves the opponent as it did before the double had a position box |
| `MVC2_MIRROR_ONLY_DOUBLE` | switch | set and not 0 | game | plays | her own attacks never strike: only the double does |
| `MVC2_MIRROR_TEST` | switch | set and not 0 | game | plays | src/pls03_mirror.c: Morrigan's Mirror Image installed from the fight's start |
| `MVC2_MIRROR_TRACE` | switch | set and not 0 | game |  | logs a line a frame of Morrigan's double (src/pls03_mirror.c) |
| `MVC2_MIXFAST` | switch | off only for number 0 | port |  | the mixer's fast path; 0 turns it off |
| `MVC2_MIXSIMD` | number | the value | port |  | the mixer's SIMD level (default 0) |
| `MVC2_MTRACE` | file or folder | the value | port |  | the memory trace: the folder its report goes to |
| `MVC2_MTRACE_FROM` | number | the value | port |  | the frame the memory trace starts at |
| `MVC2_MTRACE_GAME` | list | the value | port |  | hex ranges of the game's memory the trace covers |
| `MVC2_MTRACE_WATCH` | text | the value | port |  | a hex address the memory trace watches |
| `MVC2_NETPLAY` | switch | set at all | port |  | keeps the sound CPU on in a test run, as a netplay session does; set at all |
| `MVC2_NETSIM` | list | the value | port | tests | a simulated connection: delay_ms=,jitter_ms=,loss_pct= |
| `MVC2_NET_CUT` | list | the value | port |  | every,for in ms: a lag switch |
| `MVC2_NET_DELAY` | number | the value | port |  | the input delay; wins over mvc2.cfg's net_delay |
| `MVC2_NET_DELAY_FIXED` | switch | only 1 | port |  | delay-based play uses the delay as set; on only for the word 1 |
| `MVC2_NET_DELAY_MOST` | number | the value | port |  | the most delay auto picks (1 to 10) |
| `MVC2_NET_FIXED` | number | the value | port |  | a fixed-rate front end: 1 keeps in step; 2 does not catch up |
| `MVC2_NET_FRAMES` | file or folder | the value | port |  | each side's frame times |
| `MVC2_NET_LAG` | list | the value | port | tests | delay,jitter,loss in ms, ms and percent: a bad connection |
| `MVC2_NET_LIMITED` | switch | number, not 0 | port |  | limited saving; on when not 0 |
| `MVC2_NET_LOG` | file or folder | the value | port | tests | each side's checksums, to compare |
| `MVC2_NET_MODE` | text | the value | port | tests | delay: delay-based play |
| `MVC2_NET_PEER` | text | the value | port |  | the peer's link code or address; wins over mvc2.cfg's net_peer |
| `MVC2_NET_PREDICTION` | number | the value | port |  | the prediction window (0 to 16) |
| `MVC2_NET_RELAY` | text | the value | port |  | ip:port: host through a relay; wins over mvc2.cfg's net_relay |
| `MVC2_NET_SOCK_CORE` | number | the value | port |  | that thread's core |
| `MVC2_NET_SOCK_CPU` | number | the value | port |  | Linux: the core the thread picks |
| `MVC2_NET_SOCK_THREAD` | switch | the value | port |  | the socket's sends and reads on a thread of their own (3DS and Linux) |
| `MVC2_NET_SOCK_WAIT` | number | the value | port |  | milliseconds that thread waits for a send (default 2) |
| `MVC2_NET_STALL` | list | the value | port |  | every,ms: the front end stalls on purpose |
| `MVC2_NET_STRESS` | number | the value | port | tests | a stress session: roll back that many frames (1 to 30) every frame and compare |
| `MVC2_NET_STRESS_SUMS` | number | the value | port |  | the stress session's checksums a frame (1 to 600) |
| `MVC2_NET_STUN` | text | the value | port |  | the STUN server; off: none (a test run asks none unless this names one) |
| `MVC2_NET_SUM_PARTS` | number | the value | port |  | delay-based play's checksum in that many parts (1 to 4096, default 256) |
| `MVC2_NET_TEST_AHEAD` | switch | set at all | port | tests | a match's end holds each side as if the peer were ahead by the whole window; set at all |
| `MVC2_NET_TEST_DELAYS` | list | the value | port |  | rollback takes these delays as the matches start, one each |
| `MVC2_NET_TEST_DESYNC` | number | the value | port | tests | test runs: this side alone holds left for 30 frames from that frame |
| `MVC2_NET_TEST_FAIL_OPEN` | number | the value | port | tests | match n's session fails to open |
| `MVC2_NET_TEST_ROUND30` | switch | set at all | port | tests uncached | a 30-second round at the first match; net_match_check.c sets it itself with _putenv, so it is read every time |
| `MVC2_NO_ROUTINE_RUN` | switch | set at all | tools |  | set by a test of the routine run; nothing reads it |
| `MVC2_OBJLOG` | text | the value | port |  | logs the objects drawn |
| `MVC2_OSC` | text | the value | port |  | HOST or HOST:PORT (9000) that OSC messages go to; off or 0: none; wins over mvc2.cfg's osc |
| `MVC2_OSC_HOST` | text | the value | port |  | OSC's host; with MVC2_OSC_PORT it replaces MVC2_OSC |
| `MVC2_OSC_PORT` | number | the value | port |  | OSC's port |
| `MVC2_PAINTINGS` | file or folder | the value | port | tests | the folder of the packed paintings and shouting drawings (PL2A.PNT, PL2AS.PNT, GLOW.PNT) in place of paintings beside the exe; 0: none, the game's own pictures of the fighters |
| `MVC2_PAUSE_TURNS` | number | the value | port |  | how many turns a test run keeps a pause (default 60) |
| `MVC2_PB_TRACE` | switch | set and not 0 | game |  | logs a PUSHBLOCK line when a pushblock starts (src/pl_pbgc.c) |
| `MVC2_PDS_TEST` | switch | set and not 0 | game | plays | src/pl_pds.c: flags Ryu's six standing normals, Ken's 5HK and Morrigan's 5LP as PDS moves, for a test |
| `MVC2_PDS_TEST_EXEMPT` | switch | set and not 0 | game | plays | with MVC2_PDS_TEST: the exempt install |
| `MVC2_PDS_TEST_FLOOR` | switch | set and not 0 | game | plays | with MVC2_PDS_TEST: the floor rule |
| `MVC2_PDS_TEST_STEP1` | switch | set and not 0 | game | plays | with MVC2_PDS_TEST: adds 1 to every flagged hit's step |
| `MVC2_PDS_TEST_STEP2` | switch | set and not 0 | game | plays | with MVC2_PDS_TEST: adds 2 to every flagged hit's step |
| `MVC2_PDS_TEST_STEP4` | switch | set and not 0 | game | plays | with MVC2_PDS_TEST: adds 4 to every flagged hit's step |
| `MVC2_PDS_TRACE` | switch | set and not 0 | game |  | logs a PDS line for every hit of a PDS move (src/pl_pds.c) |
| `MVC2_PRESS` | list | the value | port | tests | the press list of a test run: [n][+dur]:[p1:|p2:]key,... (start, up, down, left, right, b1-b6, dash, sjump, coin, select, pause, soft, gpu, minimize, restore) |
| `MVC2_PROF_GROUPS` | number | the value | port |  | object groups profiled (default 0) |
| `MVC2_PUNISH_TRACE` | switch | set and not 0 | game |  | logs a PUNISH line for the first hit of each combo: punish, counter hit or neither, and the phase of the fighter hit (src/pl_punish.c) |
| `MVC2_RBEAT_TRACE` | switch | set and not 0 | game | tests | logs RBEAT lines of the reverse beat (src/pl_act.c, pl_dmg.c) |
| `MVC2_RDLOG` | text | the value | port |  | the soft renderer logs a frame's lists (debug) |
| `MVC2_RDPIX` | text | the value | port |  | x,y of a pixel the soft renderer traces |
| `MVC2_RDQUALITY` | text | the value | port |  | the renderer's quality; wins over mvc2.cfg's render |
| `MVC2_RDSAVE` | text | the value | port |  | the soft renderer saves its textures (debug) |
| `MVC2_RDTEX` | switch | set at all | port |  | dump the textures of the traced triangle; set at all |
| `MVC2_RDTHREADS` | number | the value | port |  | worker threads of the soft renderer (default: the CPU count) |
| `MVC2_RDTIME` | switch | set at all | port |  | the soft renderer logs its times; set at all |
| `MVC2_RDVTX` | number | the value | port |  | dump the vertices of the triangles in that state |
| `MVC2_READY_TRACE` | switch | set and not 0 | game |  | logs the round's ready lines (src/s_play.c) |
| `MVC2_RECORD_LOCAL` | switch | set at all | port | tests | a test run records its versus match to a replay as a player's run does; set at all |
| `MVC2_REGION` | text | the value | port |  | japan, usa, export, korea or australia: the board's country |
| `MVC2_RENDERER` | text | the value | port | tests | soft or gpu (or the GL one); wins over mvc2.cfg's renderer |
| `MVC2_RESIM_NODRAW` | switch | number, not 0 | port |  | rollback does not draw the frames it replays; unset: on with the small state, off with all |
| `MVC2_RESOLUTION` | number | the value | port | tests | the render scale of the GPU renderer, 1 or more; 0 for the window's size |
| `MVC2_REVERB` | number | the value | port |  | reverb: 1 adds a cheap one |
| `MVC2_ROM` | file or folder | the value | port |  | the arcade ROM folder or file (the arcade program, switched off in this fork) |
| `MVC2_RULE_ROWS_BASELINE` | file or folder | the value | tools |  | the suite rule_rows_dump compares the 17 rule tables' dump with this folder (from rule_rows_dump --out) |
| `MVC2_SAVESTATE_TEST` | switch | set at all | port |  | runs the save-state self-test as --savestate-check does; set at all |
| `MVC2_SECTIONS` | file or folder | the value | port | tests | the folder of the palette section files (PL2A.SEC) in place of sections beside the exe; 0: none, every sprite in the game's own colours |
| `MVC2_SECTION_COLOURS` | file or folder | the value | port | tests | a file that colours palette sections, a line each: <id hex> <colour 0-5 or *> <section> <slot>=<ARGB4444 hex> ... |
| `MVC2_SELECT_LAYOUT` | list | the value | port | tests | how the cursors move over the select screen: n, or n,n for the two players; 0 the game's grid, 1 Ribbon, 2 Globe, 3 Spread, 4 Reels. In netplay each machine sends its own side's. The screen drawn is player 1's (2's where his is 0), or mvc2.cfg's select_screen where that is set. Unset: mvc2.cfg's select_screen, and in a test run the game's grid |
| `MVC2_SELECT_THEME` | text | the value | port | tests | the new select screens' theme, over mvc2.cfg's select_theme: auto (as the life bars), chrome, panel or jazz |
| `MVC2_SERVER_URL` | text | the value | port | tests | the lobby server's URL; wins over --server |
| `MVC2_SHOT` | list | the value | port | tests | frame numbers saved as shot_n.bmp, comma separated |
| `MVC2_SHOTVIEW` | switch | set at all | port | tests | GPU renderer: a shot is the GPU's view at its own size; set at all |
| `MVC2_SHOTWINDOW` | switch | off for 0, off, no, false or empty; any other value on | port |  | a shot is the window's own picture at 640 by 480 with the HUDs; 0, off, no or false are off, any other value on (before: set at all, so =0 turned it on) |
| `MVC2_SHOW_TEST_WINDOW` | text | the value | port |  | a test run's window: unset hidden; front on screen with focus; any other value minimized without focus |
| `MVC2_SNDCHUNK` | number | the value | port |  | the sound's chunk size |
| `MVC2_SNDDBG` | number | the value | port |  | sound debug lines every that many frames; set at all also logs the audio device's dry runs |
| `MVC2_SNDHALF` | number | the value | port |  | the sound's half-rate mode |
| `MVC2_SNDLOG` | switch | off for 0, off, no, false or empty; any other value on | port |  | logs the sound requests and each ADX song started or stopped; 0, off, no or false are off, any other value on (before: set at all, so =0 turned it on) |
| `MVC2_SNDNATIVE` | number | the value | port |  | the sound driver's native mode (default 0) |
| `MVC2_SNDREQ_WAIT` | number | the value | port |  | cycles the sound driver waits for a request (above 0) |
| `MVC2_SNDTRACE` | text | the value | port |  | the sound CPU's trace spec |
| `MVC2_SNDWATCH` | text | the value | port |  | the sound driver's watch spec |
| `MVC2_SORTTHREADS` | number | the value | port |  | threads of the translucent sorter (default: the CPU count, at most 4) |
| `MVC2_SOUND` | switch | off for 0, off, no, false or empty; any other value on | port | tests | the sound CPU: 0, off, no or false turn it off, any other value on; unset: on, except in a test run (before: only a number not 0 was on, so MVC2_SOUND=on turned it off) |
| `MVC2_SPLAT_TRACE` | switch | set and not 0 | game |  | logs a WALLSPLAT line for each step of a wall splat (src/pl_bounce.c) |
| `MVC2_SPRITES` | text | the value | port |  | arcade, sharp, pixel, smooth or texel |
| `MVC2_STATE_DIR` | file or folder | the value | port |  | the folder the dumps go to |
| `MVC2_STATE_DIRTY` | file or folder | the value | port |  | writes the dirty pages to this file |
| `MVC2_STATE_DUMP` | text | the value | port |  | dumps the state at the frames listed |
| `MVC2_STATE_FAULTS` | number | the value | port |  | page-fault watch of the state: 0 off, default 1 |
| `MVC2_STATE_FILL` | number | the value | port |  | byte (0 to 255) the game's stack is filled with at the start |
| `MVC2_STATE_LOG` | file or folder | the value | port | tests | writes a line of hashes a frame to this file |
| `MVC2_STATE_MAP` | file or folder | the value | port |  | writes the dirty map to this file |
| `MVC2_STATE_MAP_BLOCK` | text | the value | port |  | the block size of the map |
| `MVC2_STATE_MIN` | text | the value | port |  | the list of saved variables: unset the build's, a file's name, or all for the whole state |
| `MVC2_STATE_MIN_CHECK` | switch | off for 0, off, no, false or empty; any other value on | port |  | logs each range that differs when a frame is saved again; 0, off, no or false are off, any other value on (before: set at all, so =0 turned it on) |
| `MVC2_STATE_MIN_PARTS` | file or folder | the value | port |  | writes the pieces of the checksum to this file |
| `MVC2_STATE_MIN_PARTS_AT` | number | the value | port |  | the frame MVC2_STATE_MIN_PARTS starts at |
| `MVC2_STATE_PEER` | text | the value | port |  | the other host's image span, for comparing two hosts |
| `MVC2_STATE_RAM` | text | the value | port |  | which RAM the save state covers (all or a list) |
| `MVC2_STATE_REGIONS` | switch | set at all | port |  | logs the save state's regions; set at all |
| `MVC2_STATE_SUMCHECK` | number | the value | port |  | check the page sums every that many saves |
| `MVC2_STATE_SUMS` | file or folder | the value | port |  | writes the next four checksums' pieces to this file |
| `MVC2_STATE_SUMS_AT` | number | the value | port |  | the frame MVC2_STATE_SUMS starts at |
| `MVC2_STATE_TEST` | number | the value | port |  | the save state's self-test: how many frames back it loads |
| `MVC2_STATE_TEST_AHEAD` | number | the value | port |  | the self-test runs this many frames ahead |
| `MVC2_STATE_UNDO` | number | the value | port |  | 0 all copied; 1 main RAM kept by the undo log; 2 (default) the program's data and bss too |
| `MVC2_STATE_XLOG` | file or folder | the value | port |  | writes the extended log to this file |
| `MVC2_STATE_XRAM` | number | the value | port |  | the extended log's RAM sampling interval |
| `MVC2_STATE_XSYMS` | file or folder | the value | port |  | the symbols the extended log names |
| `MVC2_SURVEY_CHARS` | list | the value | tools |  | test_ground_air_survey: only those characters, 03,27 |
| `MVC2_SYNCTEST` | switch | set at all | port | tests | a GGPO synctest session of 1500 frames (as --synctest); set at all |
| `MVC2_SYNC_DIAG` | switch | set at all | port | tests | with --synctest: logs which save-state parts differ; set at all |
| `MVC2_TABLES_LOG` | file or folder | the value | port |  | MVC2_CHECK_TABLES builds: the file of the tables' log (default tables.log) |
| `MVC2_TEST_NO_TIMES` | switch | set at all | tools |  | the test runners write no times file; the runners set it for their children |
| `MVC2_TEST_RUN` | switch | set at all | tools |  | mvc2_test sets it for the commands it starts, and takes every other MVC2_ variable of the caller away; the game's sockets then listen on 127.0.0.1 only, and without it the self-checks and the test suites do not start |
| `MVC2_TEST_STORE` | file or folder | the value | tools |  | mvc2_test: the folder of the recorded results; unset: test-store beside the main checkout |
| `MVC2_TEXEL_GRID` | text | the value | port |  | object keeps the texel grid on the object; anything else the screen |
| `MVC2_TEX_FILTER` | text | the value | port | tests | off, bilinear, cubic, xbr, nnedi3 or artcnn |
| `MVC2_TEX_KEEP_FREED` | switch | set and not 0 | port |  | freed textures kept; on when set and not 0 |
| `MVC2_TEX_LATER` | switch | number, not 0 | port |  | textures decoded later; on when not 0 (unset: the platform's choice) |
| `MVC2_TEX_SKIP` | switch | off only for number 0 | port |  | textures not wanted are skipped; the word 0 turns it off |
| `MVC2_TIMERFAST` | switch | off only for number 0 | port |  | the sound timers' fast path; 0 turns it off |
| `MVC2_TIMING` | file or folder | the value | tools |  | timing spans (lib/span.c): the file they are written to |
| `MVC2_TRACE_GD` | switch | set at all | port |  | logs the GD reader's reads; set at all |
| `MVC2_TRACE_ROM` | switch | set at all | port |  | logs the ROM reads; set at all |
| `MVC2_TRAINING_KEYS` | list | the value | port |  | test runs only: tick:name,... fires training actions (save, load, slotprev, ...) |
| `MVC2_TRAINING_PERSIST` | switch | set at all | port |  | a test run saves the training settings to mvc2.cfg and loads them from it; set at all |
| `MVC2_TRIGMEMO` | switch | off only for number 0 | port |  | the sine and cosine table's memo; 0 turns it off |
| `MVC2_UNLOCK` | switch | number, not 0 | port | tests | every character, colour and stage unlocked; on when not 0 |
| `MVC2_UNPACK_AGAIN` | switch | number, not 0 | port |  | a test: the disc image unpacked even over its files; on when not 0 |
| `MVC2_VMU` | file or folder | the value | port |  | the memory card file; a run with MVC2_FRAMES has a card only with it |
| `MVC2_VMU_LATER` | switch | number, not 0 | port |  | the memory card read later than the mount; on when not 0 |
| `MVC2_WATCHFAST` | number | the value | port |  | the watch's fast mode |
| `MVC2_WATCHMEMO` | number | the value | port |  | the watch's memo mode |
| `MVC2_WAV` | file or folder | the value | port |  | records the sound to this .wav file (also keeps the sound CPU on in a test run) |
| `MVC2_WORK_TRACE` | switch | set and not 0 | game |  | logs a WORKFAIL line when the game's work pool is empty (src/hit_work.c); a measuring probe with a trace prints each tick's failures too |

253 names.
