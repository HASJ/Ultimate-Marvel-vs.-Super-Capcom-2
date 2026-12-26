/*
 * host_env.c  The table of the MVC2_* environment variables, the readers that answer through it, and the page of it
 *
 * One row a name: its kind, the truth rule the code has for it today, who reads it, a line on what it does. The rules
 * are not unified here: each reader keeps its own (see host_env.h). To add a switch, add its row; a name that the
 * table lacks is logged at start-up (host_env_report_unknown) and still answered. ports/ENV.md is this table, written by
 * `mvc2dc.exe --env-list=FILE`; the end-to-end test tools/c/cmd/test_env_list.c compares the two.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host_env.h"
#include "naomi_host.h"

#ifdef _WIN32
#define HOST_ENVIRON _environ
#else
#define HOST_ENVIRON environ
extern char** environ;
#endif

#define ROW(n, k, r, o, f, w) { n, HE_##k, HE_R_##r, HE_##o, f, w }
#define PL HE_PLAYS
#define NC HE_NOCACHE
#define TS HE_TESTS

/* in no order: the readers sort an index of it at first use */
const HOST_ENV_ROW host_env_rows[] = {
    /* ---- the run: test runs, frames, the clock, the files ---- */
    ROW("MVC2_FRAMES", NUM, VALUE, GAME, TS, "a test run of that many frames (a hidden window, no audio, the player's files left alone); 0 or empty gives a hidden run that never ends. Also read by the game (src/s_pl27.c: the gate of MVC2_KEN_DASH_GAUGE)"),
    ROW("MVC2_HEADLESS", BOOL, FLAG, HOST, TS, "a test run with no frame count: the window hidden (same as --headless); 0, off, no or false are off, any other value on (before: set at all, so =0 turned it on)"),
    ROW("MVC2_SHOW_TEST_WINDOW", STR, VALUE, HOST, 0, "a test run's window: unset hidden; front on screen with focus; any other value minimized without focus"),
    ROW("MVC2_CLOCK", NUM, VALUE, HOST, TS, "UTC seconds that fix the game's clock; acts only in a run with MVC2_FRAMES (a netplay host sends it)"),
    ROW("MVC2_CONFIG", PATH, VALUE, HOST, TS, "the folder (or the .cfg file's folder) of mvc2.cfg, mvc2.log and the saves; --config alone is ignored"),
    ROW("MVC2_LOG", BOOL, WORDS, HOST, 0, "0 or off: no mvc2.log (naomi_board.c); off, no, false or 0 in any case (start.c's config_log_off); unset follows mvc2.cfg's log"),
    ROW("MVC2_FPS", NUM, VALUE, HOST, TS, "the display's frame rate for a run, any number; 0 runs as fast as it can; a run with MVC2_FRAMES and no MVC2_FPS runs unpaced"),
    ROW("MVC2_PRESS", LIST, VALUE, HOST, TS, "the press list of a test run: [n][+dur]:[p1:|p2:]key,... (start, up, down, left, right, b1-b6, dash, sjump, coin, select, pause, soft, gpu, minimize, restore)"),
    ROW("MVC2_PAUSE_TURNS", NUM, VALUE, HOST, 0, "how many turns a test run keeps a pause (default 60)"),
    ROW("MVC2_SHOT", LIST, VALUE, HOST, TS, "frame numbers saved as shot_n.bmp, comma separated"),
    ROW("MVC2_SHOTVIEW", BOOL, SET, HOST, TS, "GPU renderer: a shot is the GPU's view at its own size; set at all"),
    ROW("MVC2_SHOTWINDOW", BOOL, FLAG, HOST, 0, "a shot is the window's own picture at 640 by 480 with the HUDs; 0, off, no or false are off, any other value on (before: set at all, so =0 turned it on)"),
    ROW("MVC2_LATE", NUM, VALUE, HOST, 0, "a test run waits that many milliseconds in every frame before showing it"),
    ROW("MVC2_FRAMELOG", PATH, VALUE, HOST, TS, "writes a line a frame (milliseconds, disc reads, hashes) to this file"),
    ROW("MVC2_FRAMELOG_NOHASH", BOOL, NUM, HOST, 0, "with MVC2_FRAMELOG: no frame hashes, so a minimized window is not asked to draw; on when not 0"),
    ROW("MVC2_FL_AUDIO", BOOL, SET, HOST, 0, "a test run opens the audio device anyway (to time it); set at all"),
    ROW("MVC2_DIAG_TEST", STR, VALUE, HOST, 0, "crash or stall: the watchdog's note is tried at turn 600"),
    ROW("MVC2_RECORD_LOCAL", BOOL, SET, HOST, TS, "a test run records its versus match to a replay as a player's run does; set at all"),
    ROW("MVC2_TRAINING_PERSIST", BOOL, SET, HOST, 0, "a test run saves the training settings to mvc2.cfg and loads them from it; set at all"),
    ROW("MVC2_TRAINING_KEYS", LIST, VALUE, HOST, 0, "test runs only: tick:name,... fires training actions (save, load, slotprev, ...)"),
    ROW("MVC2_DISPLAYS", LIST, VALUE, HOST, 0, "all, or boxes, meter, inputs, readouts: turns those training displays on"),
    ROW("MVC2_JUKEBOX", STR, VALUE, HOST, 0, "stage or a stage's number: training's jukebox for a run, ignoring mvc2.cfg"),
    ROW("MVC2_DUMMY_CHECK_ONLY", STR, VALUE, HOST, 0, "--dummy-check runs only the named part"),
    ROW("MVC2_SAVESTATE_TEST", BOOL, SET, HOST, 0, "runs the save-state self-test as --savestate-check does; set at all"),
    ROW("MVC2_SYNCTEST", BOOL, SET, HOST, TS, "a GGPO synctest session of 1500 frames (as --synctest); set at all"),
    ROW("MVC2_REGION", STR, VALUE, HOST, 0, "japan, usa, export, korea or australia: the board's country"),
    ROW("MVC2_UNLOCK", BOOL, NUM, HOST, TS, "every character, colour and stage unlocked; on when not 0"),
    ROW("MVC2_FREEPLAY", BOOL, NUM, HOST, 0, "free play; on when not 0"),
    ROW("MVC2_ROM", PATH, VALUE, HOST, 0, "the arcade ROM folder or file (the arcade program, switched off in this fork)"),
    ROW("MVC2_DC_DISC", PATH, VALUE, HOST, TS, "the Dreamcast game data's folder or image"),
    ROW("MVC2_DEV_PATCHES", BOOL, ONE, HOST, TS, "a patch folder with no manifest.sig loads; on only for the word 1"),
    ROW("MVC2_HUNT", PATH, VALUE, HOST, 0, "a test run's memory-hunt script"),
    ROW("MVC2_HUNT_SYMS", LIST, VALUE, HOST, 0, "name=address,... for the hunt script"),
    ROW("MVC2_HUNT_DUMP", LIST, VALUE, HOST, 0, "name=address,... the hunt dumps"),
    ROW("MVC2_HUNT_TRACE", PATH, VALUE, HOST, 0, "the hunt's trace file"),
    ROW("MVC2_OSC", STR, VALUE, HOST, 0, "HOST or HOST:PORT (9000) that OSC messages go to; off or 0: none; wins over mvc2.cfg's osc"),
    ROW("MVC2_OSC_HOST", STR, VALUE, HOST, 0, "OSC's host; with MVC2_OSC_PORT it replaces MVC2_OSC"),
    ROW("MVC2_OSC_PORT", NUM, VALUE, HOST, 0, "OSC's port"),
    ROW("MVC2_WAV", PATH, VALUE, HOST, 0, "records the sound to this .wav file (also keeps the sound CPU on in a test run)"),
    ROW("MVC2_DEVWAV", PATH, VALUE, HOST, 0, "records what the audio device is given to this .wav file"),
    ROW("MVC2_SNDDBG", NUM, VALUE, HOST, 0, "sound debug lines every that many frames; set at all also logs the audio device's dry runs"),

    /* ---- the view: read through mvc2.cfg's keys too, the variable wins when it is not empty ---- */
    ROW("MVC2_RENDERER", STR, VALUE, HOST, TS, "soft or gpu (or the GL one); wins over mvc2.cfg's renderer"),
    ROW("MVC2_RESOLUTION", NUM, VALUE, HOST, TS, "the render scale of the GPU renderer, 1 or more; 0 for the window's size"),
    ROW("MVC2_AA", NUM, VALUE, HOST, 0, "anti-aliasing level, 1 to 4"),
    ROW("MVC2_SPRITES", STR, VALUE, HOST, 0, "arcade, sharp, pixel, smooth or texel"),
    ROW("MVC2_HUD", STR, VALUE, HOST, 0, "sharp, smooth or arcade"),
    ROW("MVC2_TEXEL_GRID", STR, VALUE, HOST, 0, "object keeps the texel grid on the object; anything else the screen"),
    ROW("MVC2_ASPECT", STR, VALUE, HOST, TS, "4:3 or 16:9"),
    ROW("MVC2_TEX_FILTER", STR, VALUE, HOST, TS, "off, bilinear, cubic, xbr, nnedi3 or artcnn"),
    ROW("MVC2_FILTER_TARGET", STR, VALUE, HOST, TS, "all, sprites or 3d: what the texture filter works on"),
    ROW("MVC2_FILTER_SCALE", NUM, VALUE, HOST, TS, "the texture filter's scale"),
    ROW("MVC2_ANISO", NUM, VALUE, HOST, TS, "anisotropic filtering level"),
    ROW("MVC2_FULLSCREEN", STR, VALUE, HOST, 0, "the full screen kind (off, desktop, ...); wins over mvc2.cfg"),
    ROW("MVC2_GL1", STR, VALUE, HOST, 0, "words that switch parts of the OpenGL 1 renderer"),

    /* ---- the renderers ---- */
    ROW("MVC2_RDQUALITY", STR, VALUE, HOST, 0, "the renderer's quality; wins over mvc2.cfg's render"),
    ROW("MVC2_RDTHREADS", NUM, VALUE, HOST, 0, "worker threads of the soft renderer (default: the CPU count)"),
    ROW("MVC2_RDTIME", BOOL, SET, HOST, 0, "the soft renderer logs its times; set at all"),
    ROW("MVC2_RDSAVE", STR, VALUE, HOST, 0, "the soft renderer saves its textures (debug)"),
    ROW("MVC2_RDLOG", STR, VALUE, HOST, 0, "the soft renderer logs a frame's lists (debug)"),
    ROW("MVC2_RDPIX", STR, VALUE, HOST, 0, "x,y of a pixel the soft renderer traces"),
    ROW("MVC2_RDTEX", BOOL, SET, HOST, 0, "dump the textures of the traced triangle; set at all"),
    ROW("MVC2_RDVTX", NUM, VALUE, HOST, 0, "dump the vertices of the triangles in that state"),
    ROW("MVC2_GPUSTATS", PATH, VALUE, HOST, 0, "GPU renderer: a line a frame to this file"),
    ROW("MVC2_GPUSTATS_SYNC", BOOL, NUM, HOST, 0, "with MVC2_GPUSTATS: wait for each frame's GPU work; on when not 0"),
    ROW("MVC2_GPUSTATS_DUMP", LIST, VALUE, HOST, 0, "with MVC2_GPUSTATS: frames n,m,... whose translucent list is written to file.n.txt"),
    ROW("MVC2_GPUSORT", BOOL, NUMON, HOST, 0, "GPU renderer: the translucent sorter; 0 peels the whole list"),
    ROW("MVC2_GPULAYERS", NUM, VALUE, HOST, 0, "most layers a peel draws (12, or 4 with the sorter off)"),
    ROW("MVC2_GPUCOUNT", BOOL, NUMON, HOST, 0, "GPU renderer: 0 draws every layer with no count"),
    ROW("MVC2_GPUEDGES", STR, VALUE, HOST, 0, "0 leaves a triangle's edges to the GPU"),
    ROW("MVC2_GPUCUT", NUM, VALUE, HOST, 0, "how the sorter cuts crossing triangles (default 1)"),
    ROW("MVC2_SORTTHREADS", NUM, VALUE, HOST, 0, "threads of the translucent sorter (default: the CPU count, at most 4)"),
    ROW("MVC2_GPUDEBUG", BOOL, SET, HOST, 0, "gpu_bench creates its GPU device with the debug layer; set at all"),

    /* ---- the disc and the files ---- */
    ROW("MVC2_DISC_FILES", BOOL, NUM, HOST, 0, "the disc read as a folder of files; on when not 0"),
    ROW("MVC2_DISC_CHD", BOOL, NUM, HOST, 0, "a CHD image is read in place; on when not 0 (unset: the platform's choice)"),
    ROW("MVC2_DISC_IN_PLACE", BOOL, NUM, HOST, 0, "3DS and PSP only: an image is read in place; on when not 0"),
    ROW("MVC2_DISC_WARM", BOOL, NUM, HOST, 0, "Windows, a disc as a folder: the warm-up thread; 1 or 0 (unset: on in a normal run, off in a test run)"),
    ROW("MVC2_DC_HOLD", BOOL, NUM, HOST, 0, "the disc's files read ahead on a thread; on when not 0 (Windows needs it set, elsewhere 0 turns it off)"),
    ROW("MVC2_UNPACK_AGAIN", BOOL, NUM, HOST, 0, "a test: the disc image unpacked even over its files; on when not 0"),
    ROW("MVC2_GD_SEEK", NUM, VALUE, HOST, 0, "the GD drive's simulated seek time"),
    ROW("MVC2_GD_LATER", BOOL, NUMON, HOST, 0, "GD reader: read the disc later than the mount; 0 turns it off"),
    ROW("MVC2_GD_OPEN_TEST", BOOL, NUM, HOST, 0, "PSP only: a disc open test; on when not 0"),
    ROW("MVC2_GD_ASYNC", BOOL, NUM, HOST, 0, "GD reads on a thread, in a run with no fixed host frame time; on when not 0"),
    ROW("MVC2_GD_AHEAD", BOOL, NUM, HOST, 0, "GD reader reads ahead; on when not 0"),
    ROW("MVC2_GD_NEXT", BOOL, NUM, HOST, 0, "with MVC2_GD_AHEAD: the next file too; on when not 0"),
    ROW("MVC2_GD_KEEP", NUM, VALUE, HOST, 0, "GD reader keeps read files: 0 off, 1 on, a larger number is how many"),
    ROW("MVC2_GD_HANDLES", NUM, VALUE, HOST, 0, "how many open files the GD reader holds"),
    ROW("MVC2_GD_PROGS", BOOL, NUM, HOST, 0, "GD reader keeps the program files; on when not 0"),
    ROW("MVC2_GD_NOBUF", BOOL, NUM, HOST, 0, "GD reader opens files with no buffer; on when not 0"),
    ROW("MVC2_TRACE_GD", BOOL, SET, HOST, 0, "logs the GD reader's reads; set at all"),
    ROW("MVC2_ADX_AHEAD", BOOL, NUM, HOST, 0, "ADX music read ahead on a thread; on when not 0 (the second reader, music_ahead, is on when unset)"),
    ROW("MVC2_ADX_FILL", BOOL, NUM, HOST, 0, "ADX buffer refilled between frames; on when not 0"),
    ROW("MVC2_ADX_THREAD", BOOL, NUM, HOST, 0, "ADX buffer refilled on a thread; on when not 0"),
    ROW("MVC2_VMU", PATH, VALUE, HOST, 0, "the memory card file; a run with MVC2_FRAMES has a card only with it"),
    ROW("MVC2_VMU_LATER", BOOL, NUM, HOST, 0, "the memory card read later than the mount; on when not 0"),

    /* ---- the sound ---- */
    ROW("MVC2_SOUND", BOOL, FLAG, HOST, TS, "the sound CPU: 0, off, no or false turn it off, any other value on; unset: on, except in a test run (before: only a number not 0 was on, so MVC2_SOUND=on turned it off)"),
    ROW("MVC2_SNDLOG", BOOL, FLAG, HOST, 0, "logs the sound requests and each ADX song started or stopped; 0, off, no or false are off, any other value on (before: set at all, so =0 turned it on)"),
    ROW("MVC2_NETPLAY", BOOL, SET, HOST, 0, "keeps the sound CPU on in a test run, as a netplay session does; set at all"),
    ROW("MVC2_DSP", NUM, VALUE, HOST, 0, "the DSP: a mode number for aica_set_dsp"),
    ROW("MVC2_DSPJIT", NUM, VALUE, HOST, 0, "the DSP's translator mode"),
    ROW("MVC2_DSPDUMP", BOOL, SET, HOST, 0, "dumps the DSP's program; set at all"),
    ROW("MVC2_REVERB", NUM, VALUE, HOST, 0, "reverb: 1 adds a cheap one"),
    ROW("MVC2_ARMRATE", NUM, VALUE, HOST, 0, "the sound CPU's rate"),
    ROW("MVC2_ARMJIT", BOOL, NUM, HOST, 0, "the sound CPU's translator; on when not 0 (off by default)"),
    ROW("MVC2_ARMJIT2", NUM, VALUE, HOST, 0, "the sound CPU's second translator level (default 0)"),
    ROW("MVC2_ARMFAST", BOOL, NUM, HOST, TS, "the sound CPU's fast paths; on when not 0"),
    ROW("MVC2_ARMSMALL", NUM, VALUE, HOST, 0, "the sound CPU's inlining level (2 is the commonest inline)"),
    ROW("MVC2_ARMDEC8", BOOL, NUM, HOST, 0, "the sound CPU's 8-bit decode cache; on when not 0"),
    ROW("MVC2_ARMTRACK", BOOL, NUMON, HOST, 0, "the sound CPU tracks its translated code; 0 turns it off"),
    ROW("MVC2_FIQFAST", BOOL, NUMON, HOST, 0, "the sound CPU's fast FIQ path; 0 turns it off"),
    ROW("MVC2_SNDNATIVE", NUM, VALUE, HOST, 0, "the sound driver's native mode (default 0)"),
    ROW("MVC2_SNDREQ_WAIT", NUM, VALUE, HOST, 0, "cycles the sound driver waits for a request (above 0)"),
    ROW("MVC2_SNDTRACE", STR, VALUE, HOST, 0, "the sound CPU's trace spec"),
    ROW("MVC2_SNDWATCH", STR, VALUE, HOST, 0, "the sound driver's watch spec"),
    ROW("MVC2_WATCHFAST", NUM, VALUE, HOST, 0, "the watch's fast mode"),
    ROW("MVC2_WATCHMEMO", NUM, VALUE, HOST, 0, "the watch's memo mode"),
    ROW("MVC2_MIXFAST", BOOL, NUMON, HOST, 0, "the mixer's fast path; 0 turns it off"),
    ROW("MVC2_MIXSIMD", NUM, VALUE, HOST, 0, "the mixer's SIMD level (default 0)"),
    ROW("MVC2_TIMERFAST", BOOL, NUMON, HOST, 0, "the sound timers' fast path; 0 turns it off"),
    ROW("MVC2_SNDCHUNK", NUM, VALUE, HOST, 0, "the sound's chunk size"),
    ROW("MVC2_SNDHALF", NUM, VALUE, HOST, 0, "the sound's half-rate mode"),
    ROW("MVC2_FILTER", NUM, VALUE, HOST, 0, "the sound's output filter"),

    /* ---- the game's own memory: board, save state, trace ---- */
    ROW("MVC2_FLUSH", BOOL, NUMON, HOST, 0, "the board flushes the CPU's cache lines; 0 turns it off"),
    ROW("MVC2_STATE_FILL", NUM, VALUE, HOST, 0, "byte (0 to 255) the game's stack is filled with at the start"),
    ROW("MVC2_TRACE_ROM", BOOL, SET, HOST, 0, "logs the ROM reads; set at all"),
    ROW("MVC2_LOAD_KB", NUM, VALUE, HOST, 0, "kilobytes the game's loader may use"),
    ROW("MVC2_CHECK_LOG", PATH, VALUE, HOST, 0, "MVC2_CHECK builds: the file of the checks' log (default check.log)"),
    ROW("MVC2_TABLES_LOG", PATH, VALUE, HOST, 0, "MVC2_CHECK_TABLES builds: the file of the tables' log (default tables.log)"),
    ROW("MVC2_STATE_MIN", STR, VALUE, HOST, 0, "the list of saved variables: unset the build's, a file's name, or all for the whole state"),
    ROW("MVC2_STATE_MIN_CHECK", BOOL, FLAG, HOST, 0, "logs each range that differs when a frame is saved again; 0, off, no or false are off, any other value on (before: set at all, so =0 turned it on)"),
    ROW("MVC2_STATE_MIN_PARTS", PATH, VALUE, HOST, 0, "writes the pieces of the checksum to this file"),
    ROW("MVC2_STATE_MIN_PARTS_AT", NUM, VALUE, HOST, 0, "the frame MVC2_STATE_MIN_PARTS starts at"),
    ROW("MVC2_STATE_RAM", STR, VALUE, HOST, 0, "which RAM the save state covers (all or a list)"),
    ROW("MVC2_STATE_REGIONS", BOOL, SET, HOST, 0, "logs the save state's regions; set at all"),
    ROW("MVC2_STATE_UNDO", NUM, VALUE, HOST, 0, "0 all copied; 1 main RAM kept by the undo log; 2 (default) the program's data and bss too"),
    ROW("MVC2_STATE_SUMCHECK", NUM, VALUE, HOST, 0, "check the page sums every that many saves"),
    ROW("MVC2_STATE_SUMS", PATH, VALUE, HOST, 0, "writes the next four checksums' pieces to this file"),
    ROW("MVC2_STATE_SUMS_AT", NUM, VALUE, HOST, 0, "the frame MVC2_STATE_SUMS starts at"),
    ROW("MVC2_STATE_PEER", STR, VALUE, HOST, 0, "the other host's image span, for comparing two hosts"),
    ROW("MVC2_STATE_TEST", NUM, VALUE, HOST, 0, "the save state's self-test: how many frames back it loads"),
    ROW("MVC2_STATE_TEST_AHEAD", NUM, VALUE, HOST, 0, "the self-test runs this many frames ahead"),
    ROW("MVC2_STATE_LOG", PATH, VALUE, HOST, TS, "writes a line of hashes a frame to this file"),
    ROW("MVC2_STATE_MAP", PATH, VALUE, HOST, 0, "writes the dirty map to this file"),
    ROW("MVC2_STATE_MAP_BLOCK", STR, VALUE, HOST, 0, "the block size of the map"),
    ROW("MVC2_STATE_XLOG", PATH, VALUE, HOST, 0, "writes the extended log to this file"),
    ROW("MVC2_STATE_XSYMS", PATH, VALUE, HOST, 0, "the symbols the extended log names"),
    ROW("MVC2_STATE_XRAM", NUM, VALUE, HOST, 0, "the extended log's RAM sampling interval"),
    ROW("MVC2_STATE_DIRTY", PATH, VALUE, HOST, 0, "writes the dirty pages to this file"),
    ROW("MVC2_STATE_DUMP", STR, VALUE, HOST, 0, "dumps the state at the frames listed"),
    ROW("MVC2_STATE_DIR", PATH, VALUE, HOST, 0, "the folder the dumps go to"),
    ROW("MVC2_STATE_FAULTS", NUM, VALUE, HOST, 0, "page-fault watch of the state: 0 off, default 1"),
    ROW("MVC2_RESIM_NODRAW", BOOL, NUM, HOST, 0, "rollback does not draw the frames it replays; unset: on with the small state, off with all"),
    ROW("MVC2_MTRACE", PATH, VALUE, HOST, 0, "the memory trace: the folder its report goes to"),
    ROW("MVC2_MTRACE_FROM", NUM, VALUE, HOST, 0, "the frame the memory trace starts at"),
    ROW("MVC2_MTRACE_WATCH", STR, VALUE, HOST, 0, "a hex address the memory trace watches"),
    ROW("MVC2_MTRACE_GAME", LIST, VALUE, HOST, 0, "hex ranges of the game's memory the trace covers"),
    ROW("MVC2_SECTIONS", PATH, VALUE, HOST, TS, "the folder of the palette section files (PL2A.SEC) in place of sections beside the exe; 0: none, every sprite in the game's own colours"),
    ROW("MVC2_SECTION_COLOURS", PATH, VALUE, HOST, TS, "a file that colours palette sections, a line each: <id hex> <colour 0-5 or *> <section> <slot>=<ARGB4444 hex> ..."),
    ROW("MVC2_PAINTINGS", PATH, VALUE, HOST, TS, "the folder of the packed paintings and shouting drawings (PL2A.PNT, PL2AS.PNT, GLOW.PNT) in place of paintings beside the exe; 0: none, the game's own pictures of the fighters"),
    ROW("MVC2_SELECT_LAYOUT", LIST, VALUE, HOST, TS, "how the cursors move over the select screen: n, or n,n for the two players; 0 the game's grid, 1 Ribbon, 2 Globe, 3 Spread, 4 Reels. In netplay each machine sends its own side's. The screen drawn is player 1's (2's where his is 0), or mvc2.cfg's select_screen where that is set. Unset: mvc2.cfg's select_screen, and in a test run the game's grid"),
    ROW("MVC2_SELECT_THEME", STR, VALUE, HOST, TS, "the new select screens' theme, over mvc2.cfg's select_theme: auto (as the life bars), chrome, panel or jazz"),
    ROW("MVC2_TEX_SKIP", BOOL, NUMON, HOST, 0, "textures not wanted are skipped; the word 0 turns it off"),
    ROW("MVC2_TEX_KEEP_FREED", BOOL, NOT0, HOST, 0, "freed textures kept; on when set and not 0"),
    ROW("MVC2_TEX_LATER", BOOL, NUM, HOST, 0, "textures decoded later; on when not 0 (unset: the platform's choice)"),
    ROW("MVC2_LZ_CACHE", NUM, VALUE, HOST, 0, "the LZ unpack cache mode (default 0)"),
    ROW("MVC2_LZ_KEYS", NUM, VALUE, HOST, 0, "the LZ cache's key mode"),
    ROW("MVC2_MESH_CHECK", NUM, VALUE, HOST, 0, "meshes checked per frame, 0 to 255 (default 64)"),
    ROW("MVC2_PROF_GROUPS", NUM, VALUE, HOST, 0, "object groups profiled (default 0)"),
    ROW("MVC2_OBJLOG", STR, VALUE, HOST, 0, "logs the objects drawn"),
    ROW("MVC2_TRIGMEMO", BOOL, NUMON, HOST, 0, "the sine and cosine table's memo; 0 turns it off"),

    /* ---- netplay ---- */
    ROW("MVC2_NET_DELAY", NUM, VALUE, HOST, 0, "the input delay; wins over mvc2.cfg's net_delay"),
    ROW("MVC2_NET_DELAY_MOST", NUM, VALUE, HOST, 0, "the most delay auto picks (1 to 10)"),
    ROW("MVC2_NET_DELAY_FIXED", BOOL, ONE, HOST, 0, "delay-based play uses the delay as set; on only for the word 1"),
    ROW("MVC2_NET_TEST_DELAYS", LIST, VALUE, HOST, 0, "rollback takes these delays as the matches start, one each"),
    ROW("MVC2_NET_PREDICTION", NUM, VALUE, HOST, 0, "the prediction window (0 to 16)"),
    ROW("MVC2_NET_MODE", STR, VALUE, HOST, TS, "delay: delay-based play"),
    ROW("MVC2_NET_LIMITED", BOOL, NUM, HOST, 0, "limited saving; on when not 0"),
    ROW("MVC2_NET_LAG", LIST, VALUE, HOST, TS, "delay,jitter,loss in ms, ms and percent: a bad connection"),
    ROW("MVC2_NET_CUT", LIST, VALUE, HOST, 0, "every,for in ms: a lag switch"),
    ROW("MVC2_NET_SUM_PARTS", NUM, VALUE, HOST, 0, "delay-based play's checksum in that many parts (1 to 4096, default 256)"),
    ROW("MVC2_NET_RELAY", STR, VALUE, HOST, 0, "ip:port: host through a relay; wins over mvc2.cfg's net_relay"),
    ROW("MVC2_NET_PEER", STR, VALUE, HOST, 0, "the peer's link code or address; wins over mvc2.cfg's net_peer"),
    ROW("MVC2_NET_STUN", STR, VALUE, HOST, 0, "the STUN server; off: none (a test run asks none unless this names one)"),
    ROW("MVC2_NET_STRESS", NUM, VALUE, HOST, TS, "a stress session: roll back that many frames (1 to 30) every frame and compare"),
    ROW("MVC2_NET_STRESS_SUMS", NUM, VALUE, HOST, 0, "the stress session's checksums a frame (1 to 600)"),
    ROW("MVC2_NET_TEST_DESYNC", NUM, VALUE, HOST, TS, "test runs: this side alone holds left for 30 frames from that frame"),
    ROW("MVC2_NET_TEST_ROUND30", BOOL, SET, HOST, TS | NC, "a 30-second round at the first match; net_match_check.c sets it itself with _putenv, so it is read every time"),
    ROW("MVC2_NET_TEST_AHEAD", BOOL, SET, HOST, TS, "a match's end holds each side as if the peer were ahead by the whole window; set at all"),
    ROW("MVC2_NET_TEST_FAIL_OPEN", NUM, VALUE, HOST, TS, "match n's session fails to open"),
    ROW("MVC2_NET_LOG", PATH, VALUE, HOST, TS, "each side's checksums, to compare"),
    ROW("MVC2_NET_FRAMES", PATH, VALUE, HOST, 0, "each side's frame times"),
    ROW("MVC2_NET_FIXED", NUM, VALUE, HOST, 0, "a fixed-rate front end: 1 keeps in step; 2 does not catch up"),
    ROW("MVC2_NET_STALL", LIST, VALUE, HOST, 0, "every,ms: the front end stalls on purpose"),
    ROW("MVC2_NETSIM", LIST, VALUE, HOST, TS, "a simulated connection: delay_ms=,jitter_ms=,loss_pct="),
    ROW("MVC2_NET_SOCK_THREAD", BOOL, VALUE, HOST, 0, "the socket's sends and reads on a thread of their own (3DS and Linux)"),
    ROW("MVC2_NET_SOCK_CORE", NUM, VALUE, HOST, 0, "that thread's core"),
    ROW("MVC2_NET_SOCK_WAIT", NUM, VALUE, HOST, 0, "milliseconds that thread waits for a send (default 2)"),
    ROW("MVC2_NET_SOCK_CPU", NUM, VALUE, HOST, 0, "Linux: the core the thread picks"),
    ROW("MVC2_SERVER_URL", STR, VALUE, HOST, TS, "the lobby server's URL; wins over --server"),
    ROW("MVC2_SYNC_DIAG", BOOL, SET, HOST, TS, "with --synctest: logs which save-state parts differ; set at all"),

    /* ---- the game's own: read by the game's code through host_env_on, cached in its saved data ---- */
    ROW("MVC2_PDS_TEST", BOOL, NOT0, GAME, PL, "src/pl_pds.c: flags Ryu's six standing normals, Ken's 5HK and Morrigan's 5LP as PDS moves, for a test"),
    ROW("MVC2_PDS_TEST_EXEMPT", BOOL, NOT0, GAME, PL, "with MVC2_PDS_TEST: the exempt install"),
    ROW("MVC2_PDS_TEST_FLOOR", BOOL, NOT0, GAME, PL, "with MVC2_PDS_TEST: the floor rule"),
    ROW("MVC2_PDS_TEST_STEP1", BOOL, NOT0, GAME, PL, "with MVC2_PDS_TEST: adds 1 to every flagged hit's step"),
    ROW("MVC2_PDS_TEST_STEP2", BOOL, NOT0, GAME, PL, "with MVC2_PDS_TEST: adds 2 to every flagged hit's step"),
    ROW("MVC2_PDS_TEST_STEP4", BOOL, NOT0, GAME, PL, "with MVC2_PDS_TEST: adds 4 to every flagged hit's step"),
    ROW("MVC2_MIRROR_TEST", BOOL, NOT0, GAME, PL, "src/pls03_mirror.c: Morrigan's Mirror Image installed from the fight's start"),
    ROW("MVC2_MIRROR_NO_AUTO_GAUGE", BOOL, NOT0, GAME, PL, "training's auto gauge off while the double is on"),
    ROW("MVC2_MIRROR_HIT_HER", BOOL, NOT0, GAME, PL, "the opponent's standing LP strikes her 150 frames into the double's following"),
    ROW("MVC2_MIRROR_HIT_EARLY", BOOL, NOT0, GAME, PL, "the same 48 frames in, leaving her a point of gauge"),
    ROW("MVC2_MIRROR_NO_PUSH", BOOL, NOT0, GAME, PL, "her body shoves the opponent as it did before the double had a position box"),
    ROW("MVC2_MIRROR_ONLY_DOUBLE", BOOL, NOT0, GAME, PL, "her own attacks never strike: only the double does"),
    ROW("MVC2_MIRROR_LOW_VITAL", BOOL, NOT0, GAME, PL, "the opponent has 3 points of vital left, and the training knocks out"),
    ROW("MVC2_KEN_DASH_GAUGE", BOOL, NOT0, GAME, PL | TS, "src/s_pl27.c: Ken's side starts with a full gauge (5 levels, 720 points); only with MVC2_FRAMES"),
    ROW("MVC2_RBEAT_TRACE", BOOL, NOT0, GAME, TS, "logs RBEAT lines of the reverse beat (src/pl_act.c, pl_dmg.c)"),
    ROW("MVC2_SPLAT_TRACE", BOOL, NOT0, GAME, 0, "logs a WALLSPLAT line for each step of a wall splat (src/pl_bounce.c)"),
    ROW("MVC2_GRAV_TRACE", BOOL, NOT0, GAME, 0, "logs the counter tag's gravity and wait lines, and the tag freeze, portrait and control lines of the counter tag and the super tag (src/pl_tag.c, pl_team.c, shl2c_03.c)"),
    ROW("MVC2_GUARD_TRACE", BOOL, NOT0, GAME, TS, "logs the guard's lines (src/pl_main.c)"),
    ROW("MVC2_PB_TRACE", BOOL, NOT0, GAME, 0, "logs a PUSHBLOCK line when a pushblock starts (src/pl_pbgc.c)"),
    ROW("MVC2_PUNISH_TRACE", BOOL, NOT0, GAME, 0, "logs a PUNISH line for the first hit of each combo: punish, counter hit or neither, and the phase of the fighter hit (src/pl_punish.c)"),
    ROW("MVC2_HOP_TRACE", BOOL, NOT0, GAME, TS, "logs a hop line a frame (src/pl_sub.c): the jump measurement"),
    ROW("MVC2_KEN_DASH_TRACE", BOOL, NOT0, GAME, TS, "logs KENDASH lines (src/s_pl27.c)"),
    ROW("MVC2_READY_TRACE", BOOL, NOT0, GAME, 0, "logs the round's ready lines (src/s_play.c)"),
    ROW("MVC2_DRAIN_TRACE", BOOL, NOT0, GAME, TS, "logs a DRAIN line when a Soul Drain shot ends (src/shl03_00.c)"),
    ROW("MVC2_PDS_TRACE", BOOL, NOT0, GAME, 0, "logs a PDS line for every hit of a PDS move (src/pl_pds.c)"),
    ROW("MVC2_MIRROR_TRACE", BOOL, NOT0, GAME, 0, "logs a line a frame of Morrigan's double (src/pls03_mirror.c)"),
    ROW("MVC2_WORK_TRACE", BOOL, NOT0, GAME, 0, "logs a WORKFAIL line when the game's work pool is empty (src/hit_work.c); a measuring probe with a trace prints each tick's failures too"),

    /* ---- the measuring run (training_measure.c) ---- */
    ROW("MVC2_MEASURE_SHOT", STR, VALUE, HOST, 0, "n[,limit]: a measurement draws every n-th tick to be shot with MVC2_SHOT"),
    ROW("MVC2_MEASURE_FULL_RESET", BOOL, NOT0, HOST, 0, "every reset of a measurement runs the game's own restart instead of loading the state kept after the first one of its kind (ports/docs/measuring.md)"),
    ROW("MVC2_MEASURE_NO_AIR", BOOL, SET, HOST, 0, "leaves the air pass out; set at all"),
    ROW("MVC2_MEASURE_NO_DOWN", BOOL, SET, HOST, 0, "leaves the down pass out; set at all"),
    ROW("MVC2_MEASURE_REFIRE", BOOL, SET, HOST, 0, "has a job fire again; set at all"),
    ROW("MVC2_MEASURE_TRACE", STR, VALUE, HOST, TS, "traces the measuring ticks (which jobs: the form training_measure.c reads)"),
    ROW("MVC2_MEASURE_JOB", STR, VALUE, HOST, 0, "the jobs MVC2_MEASURE_TRACE follows"),
    ROW("MVC2_MEASURE_P2", LIST, VALUE, HOST, TS, "player 2's team as three hex ids, 03,05,27: a mirror match"),
    ROW("MVC2_MEASURE_P1_PARTNERS", LIST, VALUE, HOST, 0, "player 1's two partners as hex ids, 39,1b: the assists A1 and A2 call"),
    ROW("MVC2_MEASURE_P1_TYPES", LIST, VALUE, HOST, 0, "player 1's three assist types, 0,1,2 (0 alpha, 1 beta, 2 gamma, point fighter first), unless the first job's type1: token says"),
    ROW("MVC2_MEASURE_P2_TYPES", LIST, VALUE, HOST, 0, "player 2's three assist types, as MVC2_MEASURE_P1_TYPES (the type2: token)"),
    ROW("MVC2_MEASURE_WATCH", LIST, VALUE, HOST, 0, "with MVC2_MEASURE_TRACE: <who>.<field>,... a probe or a measuring pass prints those fields of the player works and the globals each tick (a W line; ports/docs/measuring.md)"),
    ROW("MVC2_MEASURE_EF", LIST, VALUE, HOST, 0, "with MVC2_MEASURE_TRACE: <ef_no hex>,... or all: a probe or a measuring pass prints the live works of those effects each tick (E lines; ports/docs/measuring.md)"),

    /* ---- the tools' own: read by programs of tools/c and by the scripts of ports/tools ---- */
    ROW("MVC2_GEN_JOBS", NUM, VALUE, TOOL, 0, "gen_movelists: child processes when --jobs is not given (1 to 64)"),
    ROW("MVC2_GEN_TEST_ALL", LIST, VALUE, TOOL, 0, "gen_movelists, for its test: the characters that stand for all 59, 00,05"),
    ROW("MVC2_GEN_TEST_FAIL_CHAR", STR, VALUE, TOOL, 0, "gen_movelists, for its test: the children of that character fail on purpose"),
    ROW("MVC2_TEST_STORE", PATH, VALUE, TOOL, 0, "mvc2_test: the folder of the recorded results; unset: test-store beside the main checkout"),
    ROW("MVC2_TEST_RUN", BOOL, SET, TOOL, 0, "mvc2_test sets it for the commands it starts, and takes every other MVC2_ variable of the caller away; the game's sockets then listen on 127.0.0.1 only, and without it the self-checks and the test suites do not start"),
    ROW("MVC2_TEST_NO_TIMES", BOOL, SET, TOOL, 0, "the test runners write no times file; the runners set it for their children"),
    ROW("MVC2_TIMING", PATH, VALUE, TOOL, 0, "timing spans (lib/span.c): the file they are written to"),
    ROW("MVC2_EDITOR_KEEP", NUM, VALUE, TOOL, 0, "the move editor keeps that many characters in memory (0 to 255)"),
    ROW("MVC2_GROUND_AIR_SURVEY", PATH, VALUE, TOOL, 0, "test_ground_air_survey: the folder to write the survey to"),
    ROW("MVC2_SURVEY_CHARS", LIST, VALUE, TOOL, 0, "test_ground_air_survey: only those characters, 03,27"),
    ROW("MVC2_INPUT_LOG_COLD", STR, VALUE, TOOL, 0, "test_input_log: a cold run, <id>|<stamp path>[|<root>]"),
    ROW("MVC2_DUMP_SAMPLE", NUM, VALUE, TOOL, 0, "the catalog fixture dumper walks every K-th function of a file"),
    ROW("MVC2_NO_ROUTINE_RUN", BOOL, SET, TOOL, 0, "set by a test of the routine run; nothing reads it"),
    ROW("MVC2_RULE_ROWS_BASELINE", PATH, VALUE, TOOL, 0, "the suite rule_rows_dump compares the 17 rule tables' dump with this folder (from rule_rows_dump --out)"),
};

const unsigned host_env_nrows = (unsigned)(sizeof host_env_rows / sizeof host_env_rows[0]);

/* the run leaves the player's files alone (mvc2.cfg's unlocks, the memory card, the clock, message boxes): MVC2_FRAMES is set. Not
   host_test_run (the window), which a measuring run or MVC2_HEADLESS also makes true with no MVC2_FRAMES */
int host_scripted_run(void) {
    return host_env_str("MVC2_FRAMES") != NULL;
}

/* a name the table lacks, answered from the environment, once per name (a patch DLL may ask for one) */
#define STRAY_MOST 32
static struct {
    char name[64];
    const char* value;
} stray[STRAY_MOST];
static int nstray;

static unsigned short* order;       /* the rows by name */
static const char** value;          /* each row's value, read at first use */
static unsigned char* have;

static int by_name(const void* a, const void* b) {
    return strcmp(host_env_rows[*(const unsigned short*)a].name, host_env_rows[*(const unsigned short*)b].name);
}

static void init(void) {
    unsigned i;
    if (order != NULL) {
        return;
    }
    {
        unsigned short* o = malloc(host_env_nrows * sizeof *o);
        const char** v = calloc(host_env_nrows, sizeof *v);
        unsigned char* h = calloc(host_env_nrows, 1);
        if (o == NULL || v == NULL || h == NULL) {
            return;
        }
        for (i = 0; i < host_env_nrows; i++) {
            o[i] = (unsigned short)i;
        }
        qsort(o, host_env_nrows, sizeof *o, by_name);
        value = v;
        have = h;
        order = o;
    }
}

static int find(const char* name) {
    int lo = 0, hi = (int)host_env_nrows - 1;
    if (order == NULL) {
        return -1;
    }
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        int c = strcmp(name, host_env_rows[order[mid]].name);
        if (c == 0) {
            return order[mid];
        }
        if (c < 0) {
            hi = mid - 1;
        } else {
            lo = mid + 1;
        }
    }
    return -1;
}

const HOST_ENV_ROW* host_env_row(const char* name) {
    int i;
    init();
    i = find(name);
    return i < 0 ? NULL : &host_env_rows[i];
}

const char* host_env_str(const char* name) {
    int i, k;
    init();
    i = find(name);
    if (i >= 0) {
        if (host_env_rows[i].flags & HE_NOCACHE) {
            return getenv(name);
        }
        if (!have[i]) {
            value[i] = getenv(name);
            have[i] = 1;
        }
        return value[i];
    }
    if (strncmp(name, "MVC2_", 5) != 0) {
        return getenv(name);
    }
    for (k = 0; k < nstray; k++) {
        if (strcmp(stray[k].name, name) == 0) {
            return stray[k].value;
        }
    }
    if (nstray < STRAY_MOST && strlen(name) < sizeof stray[0].name) {
        memcpy(stray[nstray].name, name, strlen(name) + 1);
        stray[nstray].value = getenv(name);
        host_log("env: %s is read but is not in the table of port/env/host_env.c", name);
        return stray[nstray++].value;
    }
    return getenv(name);
}

int host_env_int(const char* name, int def) {
    const char* v = host_env_str(name);
    return v != NULL ? atoi(v) : def;
}

int host_env_flag(const char* name, int def, int was) {
    static const char* logged[8];
    static int nlogged;
    const char* v = host_env_str(name);
    int now, before, i;
    if (v == NULL) {
        return def;
    }
    now = host_env_word_on(v);
    before = was == HE_R_SET ? 1 : atoi(v) != 0;
    if (now != before) {
        for (i = 0; i < nlogged && strcmp(logged[i], name) != 0; i++) {
        }
        if (i == nlogged && nlogged < 8) {
            logged[nlogged++] = name;
            host_log("env: %s=%s is read as %s now (before: %s)", name, v, now ? "on" : "off",
                     before ? "on" : "off");
        }
    }
    return now;
}

int host_env_report_unknown(void) {
    char** e;
    int n = 0;
    init();
    for (e = HOST_ENVIRON; e != NULL && *e != NULL; e++) {
        const char* eq;
        char name[96];
        size_t len;
        if (strncmp(*e, "MVC2_", 5) != 0) {
            continue;
        }
        eq = strchr(*e, '=');
        len = eq != NULL ? (size_t)(eq - *e) : strlen(*e);
        if (len == 0 || len >= sizeof name) {
            continue;
        }
        memcpy(name, *e, len);
        name[len] = 0;
        if (find(name) < 0) {
            host_log("env: %s is set but no row of port/env/host_env.c has it: a misspelt switch is ignored", name);
            n++;
        }
    }
    return n;
}

static const char* const kind_name[] = { "switch", "number", "text", "list", "file or folder" };
static const char* const rule_name[] = {
    "the value", "set at all", "set and not 0", "number, not 0", "off only for number 0", "only 1", "off for 0, off, no, false", "off for 0, off, no, false or empty; any other value on"
};
static const char* const owner_name[] = { "port", "game", "tools" };


int host_env_write_list(const char* path) {
    FILE* f = fopen(path, "wb");     /* binary: the page's line ends are LF */
    unsigned short* o;
    unsigned i;
    if (f == NULL) {
        fprintf(stderr, "--env-list: cannot write %s\n", path);
        return 1;
    }
    o = malloc(host_env_nrows * sizeof *o);
    if (o == NULL) {
        fclose(f);
        return 1;
    }
    for (i = 0; i < host_env_nrows; i++) {
        o[i] = (unsigned short)i;
    }
    qsort(o, host_env_nrows, sizeof *o, by_name);
    fprintf(f, "# The MVC2_* environment variables\n\n");
    fprintf(f, "Written by `mvc2dc.exe --env-list=FILE` from the table in `ports/port/env/host_env.c`; do not edit it by hand.\n");
    fprintf(f, "`tools/c/build/test_env_list.exe` checks that this page is the table, and that every `MVC2_` name the tools and\n");
    fprintf(f, "scripts of this repository use is a row. A name of the environment that starts with `MVC2_` and has no row is\n");
    fprintf(f, "logged at start-up.\n\n");
    fprintf(f, "- **kind**: a switch, a number, a text, a list or the name of a file or folder.\n");
    fprintf(f, "- **rule**: how the code decides today. Each name keeps its own, and they differ: for a switch,\n");
    fprintf(f, "  \"set at all\" means that `=0` turns it on; \"set and not 0\" is `host_env_on`; \"number, not 0\" is `atoi() != 0`;\n");
    fprintf(f, "  \"off only for number 0\" is on when unset; for a number, a text, a list or a file the value itself is the setting.\n");
    fprintf(f, "- **read by**: `port` is the port's own code (`ports/port`); `game` is the game's code (`src/`, through\n");
    fprintf(f, "  `host_env_on`); `tools` is a program of `tools/c` or a script of `ports/tools`.\n");
    fprintf(f, "- **flags**: `plays`: changes play, so a netplay session sends a hash of these in its hello and refuses a peer\n");
    fprintf(f, "  that differs; `tests`: the tests and scripts of this repository set it; `uncached`: read every time (a test\n");
    fprintf(f, "  changes it inside one process); the others are read once, at first use.\n\n");
    fprintf(f, "| name | kind | rule | read by | flags | what it does |\n|---|---|---|---|---|---|\n");
    for (i = 0; i < host_env_nrows; i++) {
        const HOST_ENV_ROW* r = &host_env_rows[o[i]];
        char fl[40] = "";
        if (r->flags & HE_PLAYS) strcat(fl, "plays ");
        if (r->flags & HE_TESTS) strcat(fl, "tests ");
        if (r->flags & HE_NOCACHE) strcat(fl, "uncached ");
        if (fl[0] != 0) fl[strlen(fl) - 1] = 0;
        fprintf(f, "| `%s` | %s | %s | %s | %s | %s |\n", r->name, kind_name[r->kind],
                r->kind == HE_BOOL || r->kind == HE_NUM ? rule_name[r->rule] : "the value", owner_name[r->owner], fl, r->what);
    }
    fprintf(f, "\n%u names.\n", host_env_nrows);
    free(o);
    return fclose(f) == 0 ? 0 : 1;
}

/* FNV-1a over name=1|0 of each row with HE_PLAYS, in the table's name order, as the game reads it (host_env_on) */
uint64_t host_env_plays_hash(void) {
    uint64_t h = 0xcbf29ce484222325ull;
    unsigned i;
    init();
    for (i = 0; i < host_env_nrows; i++) {
        const HOST_ENV_ROW* r = &host_env_rows[order[i]];
        const char* p;
        const char* v;
        if (!(r->flags & HE_PLAYS)) {
            continue;
        }
        for (p = r->name; *p != 0; p++) {
            h = (h ^ (unsigned char)*p) * 0x100000001b3ull;
        }
        v = host_env_str(r->name);
        h = (h ^ (v != NULL && strcmp(v, "0") != 0 ? '1' : '0')) * 0x100000001b3ull;
    }
    return h;
}

/* whether an environment variable is set to something other than "0": the game's own getenv is a stub, and this is the
   slot of the patch API that its code asks. The answer comes through the table and is kept at the first ask, by name:
   the game's code asks every frame and keeps no copy of it, because a copy in its .data is part of the state the replay's
   hash and the netplay's checks read, so a trace switch set for one run would change that state (A18). The names are
   compared as text, not by address: a patch DLL's literals can be unloaded and their address used again. */
int host_env_on(const char* name) {
    const char* v = host_env_str(name);
    return v != NULL && strcmp(v, "0") != 0;
}
