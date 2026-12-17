/*
 * main_sdl.c  The PC front end on SDL3 (with the GPU renderer) or SDL2: the window, the frame loop, input
 */

#include <math.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <intrin.h>
#endif

#include "frame_log.h"
#include "sdl_front.h"
#ifdef MVC2_SDL3
#include <SDL3/SDL_main.h>
#endif

#include "naomi_host.h"
#include "diag.h"
#include "../nl/nl_port.h"
#include "snd.h"
#include "naomi_input.h"
#include "naomi_state.h"
#include "rd.h"
#ifdef MVC2_SDL3
#include "rd_gpu.h"
#include "gl_sdl.h"
#include "rd_gl1.h"
#endif
#include "input_sdl.h"
#include "menu_sdl.h"
#include "patch_dll.h"
#include "replay.h"
#include "replay_store.h"
#include "ggpo_glue.h"
#include "uri_ipc.h"
#include "net_ui.h"
#include "savestate.h"
#include "training.h"
#include "training_displays.h"
#include "training_movelist.h"
#include "training_reload.h"
#include "training_dummy.h"
#include "training_persist.h"
#include "training_dummy_rec.h"
#include "training_measure.h"
#include "training_pick.h"
#include "versus_rec.h"
#include "vs_names.h"
#include "playback.h"
#include "hunt.h"
#include "mod_version.h"
#include "test_mode.h"
#ifdef MVC2_NETPLAY
#include "netplay.h"
#include "netmenu_sdl.h"
#endif
#ifdef MVC2_OSC
#include "osc.h"
#endif
#ifdef _WIN32
#include "console_win32.h"
#include "display_win32.h"
#endif

void sdl_audio_open(void);         /* sdl_audio.c */
void sdl_audio_frame(void);
void sdl_audio_step_silent(void);
void sdl_audio_close(void);
void sdl_audio_event(const SDL_Event* e);   /* an output unplugged */
void snd_close(void);

static SDL_Window* window;
static SDL_Renderer* renderer;
static SDL_Texture* screen;

#ifdef MVC2_SDL3
static SDL_GPUDevice* gpu;
static SDL_Texture* gpu_screen;
static int glr;             /* the OpenGL renderer (gl_sdl.c), where SDL_GPU has neither Vulkan nor Direct3D 12 */
#define gl_uploads() (glr ? rd_gl1_stats.uploads : 0)
#define gl_upload_kb() (glr ? rd_gl1_stats.upload_bytes >> 10 : 0)
#else
#define gpu 0
#define glr 0
#define gl_uploads() 0
#define gl_upload_kb() 0u
#endif
static HOST_INPUT input;

const HOST_INPUT* host_input(void) {
    return &input;
}

void host_set_input(const HOST_INPUT* in) {
    if (in != NULL) {
        input = *in;
    }
}

static unsigned presented;

/* The measuring harness (training_measure.c) starts each job's frames at number 1: a frame saved is shot_<presented>.bmp, so the
   count goes back to 0 at a job's start and a job's `shot:` frames are shot_1.bmp on, whatever the jobs before drew */
void host_present_count_reset(void) {
    presented = 0;
}

static int switch_req;      /* F9 */
static int coin_req;
static int pause_req;       /* MVC2_PRESS's pause: a test's own, the pause kept MVC2_PAUSE_TURNS (60) turns */
static int select_req[2];   /* a test run's "select" press */
static int test_run;        /* MVC2_FRAMES or headless run: no focus steal, press list only */
static int console_read = 1;    /* stderr outlives the game: a file, a pipe or the terminal it was started from */

int host_is_headless(void) {
    return test_run;
}

/* MVC2_PRESS=[n][+dur]:[p1:|p2:]key,...: player holds key for dur frames (default 5); coin/switch/select/pause at n;
   soft/gpu at n are renderer_press's */
static void pressed(uint32_t out_bits[2]) {
    static const struct {
        const char* name;
        uint32_t bit;
    } keys[] = {
        { "start", JVS_START }, { "service", JVS_SERVICE }, { "up", JVS_UP }, { "down", JVS_DOWN },
        { "left", JVS_LEFT }, { "right", JVS_RIGHT }, { "b1", JVS_B1 }, { "b2", JVS_B2 },
        { "b3", JVS_B3 }, { "b4", JVS_B4 }, { "b5", JVS_B5 }, { "b6", JVS_B6 },
        { "dash", HOST_DASH }, { "sjump", HOST_SJUMP },
    };
    static unsigned coin_at = ~0u;      /* a coin is one turn's: netplay's turns waiting for the other side read again */
    static unsigned pause_at = ~0u;
    const char* p = getenv("MVC2_PRESS");
    out_bits[0] = 0;
    out_bits[1] = 0;
    while (p != NULL && *p != 0) {
        unsigned at = 0, dur = 5;
        int pl = 0, used = 0;
        char entry[48], rest[32];
        const char* keyname = rest;
        size_t n = strcspn(p, ",");
        /* an entry at a time: glibc's sscanf measures the whole string it's given, each call */
        snprintf(entry, sizeof entry, "%.*s", (int)(n < sizeof entry ? n : sizeof entry - 1), p);
        if (sscanf(entry, "%u+%u:%31[^,]", &at, &dur, rest) == 3) {
            used = 1;
        } else if (sscanf(entry, "%u:%31[^,]", &at, rest) == 2) {
            dur = 5;
            used = 1;
        }
        if (used) {
            if (strncmp(keyname, "p1:", 3) == 0) {
                pl = 0;
                keyname += 3;
            } else if (strncmp(keyname, "p2:", 3) == 0) {
                pl = 1;
                keyname += 3;
            }
            if (presented == at && strcmp(keyname, "switch") == 0) {
                switch_req = 1;
            } else if (presented == at && strcmp(keyname, "coin") == 0) {
                if (coin_at != at) {
                    coin_req = 1;
                    coin_at = at;
                }
            } else if (presented == at && strcmp(keyname, "pause") == 0) {
                if (pause_at != at) {
                    pause_req = 1;
                    pause_at = at;
                }
            } else if (presented == at && strcmp(keyname, "select") == 0) {
                select_req[pl] = 1;
            } else if (presented >= at && presented < at + dur) {
                size_t i;
                for (i = 0; i < sizeof keys / sizeof keys[0]; i++) {
                    if (strcmp(keyname, keys[i].name) == 0) {
                        out_bits[pl] |= keys[i].bit;
                        break;
                    }
                }
            }
        }
        p = p[n] == ',' ? p + n + 1 : NULL;
    }
}

static int hunting, hunt_done;

/* P (when no control has it) or Pause: the game stops on its frame, PAUSED on it, its sound held. No game frame runs
   until it ends. Not in netplay, or while a replay plays */
static int paused, pause_turns;

static void pause_ask(void) {
#ifdef MVC2_NETPLAY
    if (net_on()) {
        host_log("pause: not now: netplay");
        return;
    }
#endif
    if (hunting) {
        host_log("pause: not now: a replay plays");
        return;
    }
    paused = !paused;
    pause_turns = 0;
    host_log(paused ? "pause: at frame %u" : "pause: on again at frame %u", presented);
}

/* a RELOAD message the listener read this turn: done here, between frames, and answered */
static void reload_poll(int test_menu) {
    char line[200];
    int id;
    training_reload_tick();
    if (!uri_ipc_take_reload(&id)) {
        return;
    }
    training_reload(id, menu_active() ? "a menu is open" : test_menu ? "test mode is open" : net_ui_is_open() ? "the netplay screen is open" : paused ? "the game is paused" : NULL, line, sizeof line);
    uri_ipc_reload_reply(line);
}

static int pause_key(const SDL_Event* e) {
    int pl, a, k;
    if (e->type != SDL_EVENT_KEY_DOWN || e->key.repeat) {
        return 0;
    }
    if (key_scancode(e) == SDL_SCANCODE_PAUSE) {
        return 1;
    }
    if (key_scancode(e) != SDL_SCANCODE_P) {
        return 0;
    }
    for (pl = 0; pl < 2; pl++) {
        for (a = 0; a < ACTIONS; a++) {
            for (k = 0; k < MAX_BINDINGS && bindings[pl][a][k].type != BIND_NONE; k++) {
                if (bindings[pl][a][k].type == BIND_KEY && bindings[pl][a][k].code == SDL_SCANCODE_P) {
                    return 0;
                }
            }
        }
    }
    return 1;
}

static void read_input(void) {
    if (hunting) {
        hunt_done = hunt_frame(&input, presented);
        input.test = 0;
        return;
    }
    pressed(input.player);
    input.coin = 0;
    input.test = 0;
    if (!test_run) {
        input_keys_off(vs_names_wants_text());     /* a name box types with the keyboard */
        input_read(&input);
        if (key_held(SDL_SCANCODE_9)) {
            input.player[0] |= JVS_SERVICE;
        }
        if (training_movelist_is_open()) {
            /* the movelist takes the arrow keys to scroll: they are not the fighter's while it is up */
            input.player[0] &= ~(JVS_UP | JVS_DOWN | JVS_LEFT | JVS_RIGHT);
        }
    }
    if (coin_req) {
        input.coin = 1;
        coin_req = 0;
    }
    {
        /* SELECT at the versus select: a player's name box (vs_names.c) */
        static int select_was[2];
        int sel[2], pl;
        for (pl = 0; pl < 2; pl++) {
            int held = !test_run && input_select_held(pl);
            sel[pl] = select_req[pl] || (held && !select_was[pl]);
            select_was[pl] = held;
            select_req[pl] = 0;
        }
        vs_names_frame(&input, sel);
    }
}

static uint32_t frame[RD_WIDTH * RD_HEIGHT];

static void put32(unsigned char* p, uint32_t v) {
    p[0] = v & 0xFF, p[1] = v >> 8 & 0xFF, p[2] = v >> 16 & 0xFF, p[3] = v >> 24;
}

/* SDL2's BMP header (BITMAPV4HEADER), so shots match whichever SDL is used */
static void save_bmp(const char* name, const uint32_t* argb, int w, int h) {
    unsigned char hd[122];
    uint32_t* row = malloc((size_t)w * 4);
    FILE* f = row != NULL ? fopen(name, "wb") : NULL;
    int y, x;
    if (f == NULL) {
        free(row);
        return;
    }
    memset(hd, 0, sizeof hd);
    hd[0] = 'B', hd[1] = 'M';
    put32(hd + 2, sizeof hd + (uint32_t)(w * h * 4));
    put32(hd + 10, sizeof hd);
    put32(hd + 14, 108);
    put32(hd + 18, (uint32_t)w);
    put32(hd + 22, (uint32_t)h);
    hd[26] = 1, hd[28] = 32, hd[30] = 3;
    put32(hd + 34, (uint32_t)(w * h * 4));
    put32(hd + 54, 0x00FF0000), put32(hd + 58, 0x0000FF00), put32(hd + 62, 0x000000FF), put32(hd + 66, 0xFF000000);
    put32(hd + 70, 0x57696E20);             /* "Win " */
    fwrite(hd, sizeof hd, 1, f);
    for (y = h - 1; y >= 0; y--) {
        for (x = 0; x < w; x++) {
            put32((unsigned char*)&row[x], argb[(size_t)y * w + x]);
        }
        fwrite(row, (size_t)w * 4, 1, f);
    }
    fclose(f);
    free(row);
}

/* the GPU's frame read back, at most once a frame */
#ifdef MVC2_SDL3
static enum { FRAME_UNREAD, FRAME_READ, FRAME_CPU_ONLY } frame_read;
static char window_shot[32];    /* a shot show() takes from the window this frame */
#endif

static unsigned picture_pending;
static int pending_invert, picture_stale;
static int draw_pending_picture(void);

static int read_frame(void) {
    int gpu_work;
    if (picture_stale) {
        /* A state stores the render registers, but its game frame has not supplied new lists yet. */
        memset(frame, 0, sizeof frame);
        rd_end_frame(frame, RD_WIDTH);
        picture_stale = 0;
#ifdef MVC2_SDL3
        frame_read = FRAME_CPU_ONLY;
#endif
        return 0;
    }
    gpu_work = draw_pending_picture();
#ifdef MVC2_SDL3
    if (gpu && !frame_read) {
        gpu_work = 1;
        frame_read = rd_gpu_read(frame) ? FRAME_READ : FRAME_UNREAD;
    }
    if (glr && !frame_read) {
        gl_read(renderer, frame);
        frame_read = FRAME_READ;
    }
#endif
    return gpu_work;
}

/* MVC2_SHOT=n,m,...: frames saved as shot_n.bmp */
static int shot_due(unsigned number) {
    const char* list = getenv("MVC2_SHOT");
    char want[16];
    if (list == NULL) {
        return 0;
    }
    snprintf(want, sizeof want, "%u", number);
    for (;;) {
        size_t n = strcspn(list, ",");
        if (n == strlen(want) && strncmp(list, want, n) == 0) {
            return 1;
        }
        if (list[n] == 0) {
            return 0;
        }
        list += n + 1;
    }
}

static void screenshot_buf(const uint32_t* custom_buf) {
    char name[32];
    if (!shot_due(presented)) {
        return;
    }
    snprintf(name, sizeof name, "shot_%u.bmp", presented);
    if (custom_buf != NULL) {
        save_bmp(name, custom_buf, RD_WIDTH, RD_HEIGHT);
        return;
    }
#ifdef MVC2_SDL3
    /* MVC2_SHOTVIEW=1: the picture as the window shows it */
    if (gpu && frame_read != FRAME_CPU_ONLY && getenv("MVC2_SHOTVIEW") != NULL) {
        int w, h;
        uint32_t* big;
        rd_gpu_frame_size(&w, &h);
        big = malloc((size_t)w * h * 4);
        if (big != NULL && rd_gpu_read_view(big)) {
            save_bmp(name, big, w, h);
        }
        free(big);
        return;
    }
    if (gpu && frame_read != FRAME_CPU_ONLY) {
        snprintf(window_shot, sizeof window_shot, "%s", name);
        return;
    }
#endif
    read_frame();
    save_bmp(name, frame, RD_WIDTH, RD_HEIGHT);
}

static void draw_hud_layers(uint32_t* buf) {
    training_draw_hud(buf, RD_WIDTH, RD_HEIGHT);
    training_dummy_draw_hud(buf, RD_WIDTH, RD_HEIGHT);
    vs_names_draw(buf, RD_WIDTH, RD_HEIGHT);
    training_displays_draw_hud(buf, RD_WIDTH, RD_HEIGHT);
    training_movelist_draw_hud(buf, RD_WIDTH, RD_HEIGHT);
}

/* the HUDs are their own layer over the picture: a shot taken under one gets them drawn in */
static void screenshot(void) {
    static uint32_t with_hud[RD_WIDTH * RD_HEIGHT];
    int want_hud = training_has_hud() || training_dummy_has_hud() ||
                   vs_names_has_hud() || training_displays_has_hud() || training_movelist_has_hud();
#ifdef MVC2_SDL3
    /* MVC2_SHOTWINDOW=1: the window's own picture, the HUDs as show() draws them over it (shot_window) */
    if (getenv("MVC2_SHOTWINDOW") != NULL) {
        if (shot_due(presented)) {
            snprintf(window_shot, sizeof window_shot, "shot_%u.bmp", presented);
        }
        return;
    }
#endif
    if (shot_due(presented) && want_hud) {
#ifdef MVC2_SDL3
        if (gpu && frame_read != FRAME_CPU_ONLY && getenv("MVC2_SHOTVIEW") != NULL) {
            static uint32_t hud_only[RD_WIDTH * RD_HEIGHT];
            int w, h;
            uint32_t* big;
            char name[32];
            memset(hud_only, 0, sizeof hud_only);
            draw_hud_layers(hud_only);
            rd_gpu_frame_size(&w, &h);
            big = malloc((size_t)w * h * 4);
            if (big != NULL && rd_gpu_read_view(big)) {
                training_displays_draw_view_argb(big, w, h, hud_only, RD_WIDTH, RD_HEIGHT);
                snprintf(name, sizeof name, "shot_%u.bmp", presented);
                save_bmp(name, big, w, h);
            }
            free(big);
            return;
        }
#endif
        read_frame();
        memcpy(with_hud, frame, sizeof with_hud);
        training_displays_draw_boxes_argb(with_hud, RD_WIDTH, RD_HEIGHT);
        draw_hud_layers(with_hud);
        screenshot_buf(with_hud);
        return;
    }
    screenshot_buf(NULL);
}

/* the default rate, 59.94 Hz: 858 by 525 at 27 MHz */
#define BOARD_RATE (27000000.0 / (858.0 * 525.0))
static double frame_rate = BOARD_RATE;
static double next_at;      /* the next frame's time, in performance counter ticks */
static double sync_step;    /* exclusive full screen's (sync_judge): ticks a frame, 0 for frame_rate's */
static int sync_keep;       /* after a stall, the frames kept on the display's refreshes */
#ifdef MVC2_SDL3
static void sync_snap(void);
#endif
static double pace_slow;    /* netplay: each frame this much longer (or shorter), to keep in step with the other side */
static int pace_skip;       /* a frame run outside the schedule: no wait, not shown */
static double rate_scale = 1.0;    /* GGPO's time sync (ggpo_glue.c): the timer's rate times this, 0.90 to 1.10 */

void pace_set_rate_scale(double scale) {
    if (scale < 0.90) {
        scale = 0.90;
    }
    if (scale > 1.10) {
        scale = 1.10;
    }
    rate_scale = scale;
}

#ifdef MVC2_NETPLAY
/* tests: MVC2_NET_FIXED=1 keeps in step as a front at a fixed rate must (the MiSTer's), with frames left out or run
   extra; MVC2_NET_FIXED=2 as the 3DS does, only leaving frames out and never catching up; MVC2_NET_STALL=every,ms stalls every so many frames, as a busy PC does */
static int net_fixed, net_held, net_extra, stall_every, stall_ms, net_frames;
static double net_debt;
static int net_ui;          /* started by the netplay page (--host or --join, not a test): its end goes back to the game */
#endif

#ifdef MVC2_NETPLAY
void net_set_rate(double hz) {
    if (frame_rate > 0) {
        frame_rate = hz;    /* a test run stays unpaced */
        snd_set_rate(frame_rate);
    }
}
#endif

static int netting(void) {
#ifdef MVC2_NETPLAY
    return net_on();
#else
    return 0;
#endif
}

static int holds_only(void) {
#ifdef MVC2_NETPLAY
    return net_fixed == 2;
#else
    return 0;
#endif
}

/* after mvc2.cfg is read: its rate, and each frame's sound as long */
static void pace_init(void) {
    /* a test run (MVC2_FRAMES, or a headless one) is unpaced unless MVC2_FPS asks */
    frame_rate = (test_run || getenv("MVC2_FRAMES") != NULL) && getenv("MVC2_FPS") == NULL ? 0 : config_rate();
    snd_set_rate(frame_rate);
}

/* sleep most of the way, then spin the last 2 ms; 1 when the frame is a whole frame late (behind after a stall) */
static int pace(void) {
    double freq = (double)SDL_GetPerformanceFrequency(), step, now;
    int late;
    snd_set_rate(frame_rate);   /* again after a restart, which puts the sound's statics back */
    if (pace_skip) {
        return 1;
    }
    if (frame_rate <= 0) {
        return 0;
    }
    if (netting()) {
        /* netplay keeps the timer's steps, a little longer or shorter to keep in step with the other side */
        step = freq / frame_rate * (1.0 + pace_slow);
        now = (double)SDL_GetPerformanceCounter();
        if (next_at == 0 || now > next_at + step * (holds_only() ? 1 : 30)) {
            next_at = now;  /* after a stall, don't catch up (up to half a second, unless it holds only) */
        }
    } else {
        /* GGPO's time sync (rate_scale) runs off the timer, not the display's refreshes */
        step = sync_step > 0 && rate_scale == 1.0 ? sync_step : freq / (frame_rate * rate_scale);
        now = (double)SDL_GetPerformanceCounter();
        if (next_at == 0 || (now > next_at + step * 4 && !sync_keep)) {
            next_at = now;  /* after a stall, don't catch up */
        } else if (now > next_at + step * 4) {
            next_at += floor((now - next_at) / step) * step;
        }
#ifdef MVC2_SDL3
        sync_snap();
#endif
    }
    while (now < next_at) {
        double left_ms = (next_at - now) * 1000 / freq;
#ifdef MVC2_NETPLAY
        if (netting()) {
            static double polled;
            if (now - polled > freq / 2000) {
                net_poll();     /* the other side's packets as they come, half a ms apart */
                polled = now;
            }
            left_ms = left_ms > 3 ? 3 : left_ms;
        }
#endif
        if (left_ms > 2) {
            SDL_Delay((Uint32)(left_ms - 2));
        }
        now = (double)SDL_GetPerformanceCounter();
    }
    late = now >= next_at + step;
    next_at += step;
    return late;
}

static int scaling;     /* 0 aspect, 1 integer, 2 stretch */

#ifdef MVC2_SDL3
/* The timer paces every renderer; vsync only times each present to a refresh. A display slower than the game's
   rate (a 50 Hz TV, or 60 Hz for rate = 61) would hold it back, so there vsync is off: from the display's mode, or measured, when the
   frames come late with it on and in time without (a GL driver waits in the next frame's drawing, not the present) */
enum { VSYNC_TRUSTED, VSYNC_TRIED_OFF, VSYNC_KEPT_OFF, VSYNC_NOT_THE_CAUSE };
static int vsync_on = -1, vsync_trial;
static Uint64 watch_last, watch_with;
static Uint64 watch_gaps[120];
static int watch_frames;

/* Exclusive full screen at the board's rate, with vsync. A display with variable refresh (VRR: G-Sync, FreeSync) on
   follows the timer's 59.94 Hz, each frame shown as it comes. One without shows each frame for a whole number N of
   its refreshes, and against the timer one frame in every few hundred for one more (at 240 Hz, every 3 s): there the
   frames are locked to N refreshes (60.02 Hz at 240.08, 60.00 at 60), each present 2 ms before its refresh by the
   compositor's clock, the sound stretched to match (sdl_audio.c). Locked frames on a VRR display come unevenly (the
   clock means nothing there), so they are only for a display known to be without. Which: mvc2.cfg's vrr = on or off,
   else NVIDIA's driver, asked after a second of frames (it says so only for a program presenting), else not known,
   and the timer stays. At another rate the timer paces whichever, and the log says which. The presents themselves
   can't tell: SDL's swapchains queue them, not waiting a refresh each */
enum { SYNC_TIMER, SYNC_ASKING, SYNC_VRR, SYNC_LOCKED };
static int sync_mode, sync_n, sync_frames;
static float sync_hz;
static double sync_lead;    /* ticks before the refresh */

static int vrr_wanted(void) {
    return config_on("vrr");
}

/* the last refresh's time and the period, in performance counter ticks */
static int sync_clock(Uint64* last, Uint64* period) {
#ifdef _WIN32
    return display_vblank(last, period);
#else
    (void)last, (void)period;
    return 0;
#endif
}

static void sync_say(const char* text) {
    static char said[320];
    if (strcmp(said, text) != 0) {
        snprintf(said, sizeof said, "%s", text);
        host_log("%s", text);
    }
}

/* vrr: 1 on, 0 off, -1 not known; how: who says */
static void sync_set(int vrr, const char* how) {
    double freq = (double)SDL_GetPerformanceFrequency();
    char text[320];
    Uint64 last, period;
    sync_mode = SYNC_TIMER, sync_step = 0, sync_keep = 0;
    if (vrr == 1) {
        sync_mode = SYNC_VRR;
        snprintf(text, sizeof text, "pacing: VRR on (%s): the timer at %.2f Hz, the display (%.2f Hz at most) following",
                 how, frame_rate, sync_hz);
    } else if (vrr < 0) {
        snprintf(text, sizeof text, "pacing: VRR not known (%s): the timer at %.2f Hz%s", how, frame_rate,
                 fabs(frame_rate - BOARD_RATE) > 0.001 ? ""
                 : " (vrr = off locks the frames to the refreshes, for a display without)");
    } else if (fabs(frame_rate - BOARD_RATE) > 0.001) {
        snprintf(text, sizeof text, "pacing: no VRR (%s): the timer at %.2f Hz, each frame shown at the refresh after "
                 "it (locked to the refreshes only at the default rate)", how, frame_rate);
    } else if (!sync_clock(&last, &period) || fabs(period * sync_hz / freq - 1) > 0.005) {
        snprintf(text, sizeof text, "pacing: no VRR (%s), and no clock of the refreshes: the timer at %.2f Hz", how,
                 frame_rate);
    } else {
        double now = (double)SDL_GetPerformanceCounter();
        sync_mode = SYNC_LOCKED, sync_keep = 1;
        sync_step = sync_n * (double)period;
        sync_lead = freq * 0.002 < period / 2.0 ? freq * 0.002 : period / 2.0;
        next_at = (double)last + ceil((now - (double)last) / (double)period) * (double)period - sync_lead;
        snprintf(text, sizeof text, "pacing: no VRR (%s): locked to %d refreshes of %.2f Hz a frame, %.3f Hz, each "
                 "present %.1f ms before its refresh; the sound stretched to match", how, sync_n,
                 freq / (double)period, freq / sync_step, sync_lead * 1000 / freq);
    }
    sync_say(text);
}

static void sync_judge(void) {
    const SDL_DisplayMode* m = window != NULL ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window)) : NULL;
    int vrr = vrr_wanted();
    sync_hz = m != NULL ? m->refresh_rate : 0;
    sync_mode = SYNC_TIMER, sync_step = 0, sync_keep = 0, sync_frames = 0;
    if (frame_rate <= 0 || vsync_on != 1 || renderer == NULL || fullscreen_kind() != FULL_EXCLUSIVE || sync_hz <= 0 ||
        (sync_n = (int)(sync_hz / BOARD_RATE + 0.5)) < 1) {
        char text[100];
        snprintf(text, sizeof text, "pacing: the timer at %.2f Hz", frame_rate);
        sync_say(text);
        return;
    }
    if (vrr >= 0) {
        sync_set(vrr, "mvc2.cfg's vrr");
        return;
    }
    sync_mode = SYNC_ASKING;    /* the timer meanwhile */
    sync_frames = 0;
}

/* after each present: NVIDIA's driver asked, a second into exclusive full screen, and if it didn't say yes, once more
   ten seconds in (a mode just switched to may not have its variable refresh yet); the log has its bits. Its "on" is
   for presents it sees as the program's own, Direct3D's: with Vulkan's or OpenGL's it said off on a display whose
   own readout showed its refresh following the game. So there its "off" is not known (the timer, unlocked), unless
   the display is in VRR mode, which in exclusive full screen only this program's presents can have made it */
static void sync_presented(void) {
    if (sync_mode == SYNC_ASKING ? ++sync_frames < 60 : sync_frames <= 0 || ++sync_frames != 600) {
        return;
    }
#ifdef _WIN32
    {
        const char* api = gpu != NULL ? SDL_GetGPUDeviceDriver(gpu) : glr ? "opengl" : "";
        int seen = api != NULL && strcmp(api, "direct3d12") == 0;
        unsigned bits = 0;
        int vrr = display_vrr(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER,
                                                     NULL), &bits);
        int asked = vrr >= 0;
        char how[240];
        snprintf(how, sizeof how, "NVIDIA's driver: on %s, possible %s, requested %s, indicator %s, display in VRR %s%s%s%s",
                 bits & 1 ? "yes" : "no", bits & 2 ? "yes" : "no", bits & 4 ? "yes" : "no", bits & 8 ? "yes" : "no",
                 bits & 16 ? "yes" : "no", vrr == 0 && !(bits & 16) && !seen ? "; it may not see " : "",
                 vrr == 0 && !(bits & 16) && !seen ? api : "",
                 vrr == 0 && !(bits & 16) && !seen ? "'s presents: the display's own refresh readout tells" : "");
        if (vrr == 0 && (bits & 16)) {
            vrr = 1;
        } else if (vrr == 0 && !seen) {
            vrr = -1;
        }
        if (vrr == 1 && sync_mode == SYNC_VRR) {
            return;
        }
        sync_set(vrr, asked ? how : "no NVIDIA driver to ask");
        sync_frames = asked && vrr != 1 && sync_frames < 600 ? sync_frames : 0;
    }
#else
    sync_set(-1, "nothing to ask");
    sync_frames = 0;
#endif
}

/* the frame's time on the refreshes' clock: the refresh nearest it, less the lead */
static void sync_snap(void) {
    Uint64 last, period;
    if (sync_mode == SYNC_LOCKED && sync_clock(&last, &period)) {
        double k = floor((next_at + sync_lead - (double)last) / (double)period + 0.5);
        next_at = (double)last + k * (double)period - sync_lead;
    }
}

static void set_vsync(void) {
    const SDL_DisplayMode* m = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    float hz = m != NULL ? m->refresh_rate : 0;
    int off = vsync_trial == VSYNC_TRIED_OFF || vsync_trial == VSYNC_KEPT_OFF;
    int on = config_on("vsync") >= 0 ? config_on("vsync") : !off && !(frame_rate > 0 && hz > 0 && hz < frame_rate - 0.05);
    if (on != vsync_on) {
        if (!SDL_SetRenderVSync(renderer, on)) {
            host_log("pacing: vsync not set (%s)", SDL_GetError());
        }
        vsync_on = on;
        watch_frames = 0, watch_last = 0;
        host_log("pacing: a timer at %.2f Hz, vsync %s (the display at %.2f Hz%s)", frame_rate, on ? "on" : "off", hz,
                 vsync_trial == VSYNC_TRIED_OFF   ? "; frames late with it on: tried off"
                 : vsync_trial == VSYNC_KEPT_OFF  ? "; in time only with it off"
                 : vsync_trial == VSYNC_NOT_THE_CAUSE ? "; as late with it off" : "");
    }
    sync_judge();
}

static int by_size(const void* a, const void* b) {
    Uint64 x = *(const Uint64*)a, y = *(const Uint64*)b;
    return x < y ? -1 : x > y;
}

/* each frame: the middle interval of 120, late by 3% with vsync on, tries it off for 120 more; kept off when that
   is in time, and on again, not tried again, when not. Frames made while the window is minimized or hidden, and the
   120 after it is back, are not measured (Windows makes a window in the background late, whatever vsync does): the
   collection starts again after them, and they count for no present of sync_presented */
static void watch_vsync(void) {
    static int away;    /* frames still left out after the window is back */
    Uint64 now = SDL_GetPerformanceCounter(), step, mid;
    if (window != NULL && (SDL_GetWindowFlags(window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN)) != 0) {
        away = 120;
        watch_frames = 0, watch_last = 0;
        return;
    }
    if (away > 0) {
        away--;
        watch_frames = 0, watch_last = 0;
        return;
    }
    sync_presented();
    if (frame_rate <= 0 || vsync_trial == VSYNC_KEPT_OFF || vsync_trial == VSYNC_NOT_THE_CAUSE ||
        sync_mode == SYNC_LOCKED || config_on("vsync") >= 0) {
        watch_frames = 0, watch_last = 0;
        return;
    }
    if (watch_last != 0) {
        watch_gaps[watch_frames++] = now - watch_last;
    }
    watch_last = now;
    if (watch_frames < 120) {
        return;
    }
    watch_frames = 0;
    qsort(watch_gaps, 120, sizeof *watch_gaps, by_size);
    mid = watch_gaps[60];
    step = (Uint64)(SDL_GetPerformanceFrequency() / frame_rate);
    if (vsync_trial == VSYNC_TRUSTED && vsync_on == 1 && mid > step * 103 / 100) {
        watch_with = mid;
        vsync_trial = VSYNC_TRIED_OFF;
        set_vsync();
    } else if (vsync_trial == VSYNC_TRIED_OFF) {
        vsync_trial = mid < watch_with * 97 / 100 ? VSYNC_KEPT_OFF : VSYNC_NOT_THE_CAUSE;
        if (vsync_trial == VSYNC_KEPT_OFF) {
            host_log("pacing: vsync kept off, the frames in time without it");
        }
        set_vsync();
    }
}
#endif

static int scaling;     /* 0 aspect, 1 integer, 2 stretch */
static int scale_given; /* by mvc2.cfg or F10, else set_scaling's choice */
static void set_scaling(void);

#ifdef MVC2_SDL3
static SDL_GPUTexture* gpu_wrapped;     /* gpu_screen's */
static int gpu_wrapped_w, gpu_wrapped_h;
static int gpu_one_to_one;  /* the frame shown pixel for pixel, in the middle of the window */

/* the GPU's picture settings from mvc2.cfg (overridden by MVC2_* env vars) */
static float view_res;
static int view_aa = 1, view_sprites = RD_SPRITES_SHARP, view_hud = RD_HUD_ARCADE, view_grid;
static int view_aspect = RD_ASPECT_4_3, view_tex_filter = RD_FILTER_OFF;
static int view_filter_target = RD_FTARGET_ALL, view_filter_scale = 2, view_aniso = 1;
static const char* const sprite_names[] = { "arcade", "sharp", "pixel", "smooth", "texel" };
static const char* const hud_names[] = { "sharp", "smooth", "arcade" };
static const char* const aspect_names[] = { "4:3", "16:9" };
static const char* const filter_names[] = { "off", "bilinear", "cubic", "xbr", "nnedi3", "artcnn" };
static const char* const ftarget_names[] = { "all", "sprites", "3d" };

static const char* cfg_or_env(const char* env, const char* key) {
    const char* e = env != NULL ? getenv(env) : NULL;
    return (e != NULL && e[0] != 0) ? e : config_get(key);
}

static void set_scaling(void);

void view_settings(void) {
    const char* r = cfg_or_env("MVC2_RESOLUTION", "resolution");
    const char* a = cfg_or_env("MVC2_AA", "aa");
    const char* sp = cfg_or_env("MVC2_SPRITES", "sprites");
    const char* hud = cfg_or_env("MVC2_HUD", "hud");
    const char* grid = cfg_or_env("MVC2_TEXEL_GRID", "texel_grid");
    const char* asp = cfg_or_env("MVC2_ASPECT", "aspect");
    const char* fil = cfg_or_env("MVC2_TEX_FILTER", "tex_filter");
    const char* ftg = cfg_or_env("MVC2_FILTER_TARGET", "filter_target");
    const char* fsc = cfg_or_env("MVC2_FILTER_SCALE", "filter_scale");
    const char* ani = cfg_or_env("MVC2_ANISO", "aniso");
    int i;
    view_res = r != NULL && atof(r) >= 1 ? (float)atof(r) : 0;
    view_aa = a != NULL && atoi(a) > 0 ? atoi(a) : 1;
    view_aa = view_aa > 4 ? 4 : view_aa;
    view_sprites = RD_SPRITES_SHARP;
    for (i = 0; i < (int)(sizeof sprite_names / sizeof sprite_names[0]); i++) {
        if (sp != NULL && strcmp(sp, sprite_names[i]) == 0) {
            view_sprites = i;
        }
    }
    view_grid = grid == NULL || strcmp(grid, "object") != 0;
    view_hud = RD_HUD_ARCADE;
    for (i = 0; i < (int)(sizeof hud_names / sizeof hud_names[0]); i++) {
        if (hud != NULL && strcmp(hud, hud_names[i]) == 0) {
            view_hud = i;
        }
    }
    view_aspect = RD_ASPECT_4_3;
    for (i = 0; i < (int)(sizeof aspect_names / sizeof aspect_names[0]); i++) {
        if (asp != NULL && strcmp(asp, aspect_names[i]) == 0) {
            view_aspect = i;
        }
    }
    view_tex_filter = RD_FILTER_OFF;
    for (i = 0; i < (int)(sizeof filter_names / sizeof filter_names[0]); i++) {
        if (fil != NULL && strcmp(fil, filter_names[i]) == 0) {
            view_tex_filter = i;
        }
    }
    view_filter_target = RD_FTARGET_ALL;
    for (i = 0; i < (int)(sizeof ftarget_names / sizeof ftarget_names[0]); i++) {
        if (ftg != NULL && strcmp(ftg, ftarget_names[i]) == 0) {
            view_filter_target = i;
        }
    }
    view_filter_scale = (fsc != NULL && atoi(fsc) >= 4) ? 4 : 2;
    view_aniso = ani == NULL || (strcmp(ani, "off") != 0 && strcmp(ani, "0") != 0);
    if (renderer != NULL) {
        set_scaling();
    }
}

/* the game's picture's size in the window, in pixels */
static void view_size(int* w, int* h) {
    SDL_FRect r;
    *w = *h = 0;
    if (SDL_GetRenderLogicalPresentationRect(renderer, &r) && r.w >= 1 && r.h >= 1) {
        *w = (int)(r.w + 0.5f), *h = (int)(r.h + 0.5f);
    }
}

/* rd_gpu_view's resolution and aa, and the size the frame is shown at (w by h); 1 when shown pixel for pixel */
static int view_args(float* res, int* aa, int* w, int* h) {
    view_size(w, h);
    *res = view_res, *aa = view_aa;
    if (view_aspect == RD_ASPECT_4_3 && view_sprites == RD_SPRITES_TEXEL && scaling == 1) {
        /* texel sprites in whole pixels: 2688 by 2016 when it fits, 7 by 9 to a character's pixel, else the largest
           whole multiple of 640 by 480; each shown pixel for pixel */
        int ow, oh, fw, fh;
        SDL_GetRenderOutputSize(renderer, &ow, &oh);
        if (*res <= 0) {
            int k = oh / RD_HEIGHT < ow / RD_WIDTH ? oh / RD_HEIGHT : ow / RD_WIDTH;
            *res = ow >= 2688 && oh >= 2016 ? 4.2f : k < 1 ? 1 : (float)k;
        }
        fh = 3 * (int)(RD_HEIGHT * *res / 3 + 0.5f), fw = fh / 3 * 4;
        *res *= view_aa < 1 ? 1 : view_aa, *aa = 1;
        if (fw <= ow && fh <= oh) {
            *w = fw, *h = fh;
            return 1;
        }
    }
    return 0;
}

/* the OpenGL renderer's: resolution times the game's 640 by 480, or (auto) enough for h; no aa */
static void gl_size(int h, int* fw, int* fh) {
    float k = view_res > 0 ? view_res : h <= 0 ? 1 : (float)((h + RD_HEIGHT - 1) / RD_HEIGHT);
    k = k < 1 ? 1 : k > RD_GPU_MAX_SCALE ? RD_GPU_MAX_SCALE : k;
    *fh = 3 * (int)(RD_HEIGHT * k / 3 + 0.5f), *fw = *fh / 3 * 4;
}

void view_drawn(int* fw, int* fh) {
    float res;
    int aa, w, h;
    if (glr) {
        view_size(&w, &h);
        gl_size(h, fw, fh);
        return;
    }
    view_args(&res, &aa, &w, &h);
    rd_gpu_view_size(res, aa, h, view_sprites, fw, fh);
}

/* the frame drawn by OpenGL, shown nearest when at the picture's size and filtered when not */
static SDL_Texture* gl_picture(void) {
    SDL_Texture* t;
    int w, h, fw, fh;
    view_size(&w, &h);
    gl_size(h, &fw, &fh);
    t = gl_frame(renderer, fw, fh);
    if (t == NULL) {
        return screen;
    }
    SDL_SetTextureScaleMode(t, fh == h || h <= 0 ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
    return t;
}

static SDL_GPUCommandBuffer* gpu_cmd;    /* the frame gpu_frame recorded, not yet submitted */

static SDL_Texture* gpu_frame(unsigned number) {
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(gpu);
    SDL_GPUTexture* t;
    float res;
    int aa, w, h;
    if (cmd == NULL) {
        return gpu_screen;
    }
    gpu_one_to_one = view_args(&res, &aa, &w, &h);
    rd_gpu_view(res, aa, w, h, view_sprites);
    rd_gpu_hud(view_hud);
    rd_gpu_texel_grid(view_grid);
    rd_gpu_aspect(view_aspect);
    rd_gpu_filter(view_tex_filter, view_filter_target, view_filter_scale);
    rd_gpu_aniso(view_aniso);
    rd_gpu_stats_frame(number);
    t = rd_gpu_end_frame(cmd);
    gpu_cmd = cmd;      /* submitted by gpu_frame_submit, once the HUD is drawn */
    rd_gpu_frame_size(&w, &h);
    if (gpu_screen != NULL && (t != gpu_wrapped || w != gpu_wrapped_w || h != gpu_wrapped_h)) {
        SDL_DestroyTexture(gpu_screen);
        gpu_screen = NULL;
    }
    if (gpu_screen == NULL && t != NULL) {
        SDL_PropertiesID props = SDL_CreateProperties();
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_ABGR8888);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_STATIC);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, w);
        SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, h);
        SDL_SetPointerProperty(props, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, t);
        gpu_screen = SDL_CreateTextureWithProperties(renderer, props);
        SDL_DestroyProperties(props);
        if (gpu_screen != NULL) {
            SDL_SetTextureScaleMode(gpu_screen, SDL_SCALEMODE_NEAREST);
            SDL_SetTextureBlendMode(gpu_screen, SDL_BLENDMODE_NONE);    /* the frame's alpha isn't shown */
        }
        gpu_wrapped = t, gpu_wrapped_w = w, gpu_wrapped_h = h;
    }
    return gpu_screen;
}
#endif

/* 1 while the window is minimized and no shot is asked of it this frame: then it is shown no frame. Nothing is
   drawn or uploaded to SDL's 2D renderer, which on the GPU device keeps every such call in one command buffer
   until a present; a present of a minimized window on Vulkan waits for the GPU to finish and tries to make the
   swapchain again. A hidden window is drawn as a shown one: a test run's stands in for a visible window. */
static int window_dark(void) {
#ifdef MVC2_SDL3
    return window != NULL && (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) != 0 && window_shot[0] == 0;
#else
    return 0;
#endif
}

static int skip_minimized_draw(void) {
#ifndef _WIN32
    if (test_run) {    /* starts minimized even when the test expects every draw */
        return 0;
    }
#endif
    return window_dark();
}

/* the game's picture, RD_WIDTH by RD_HEIGHT, into screen, unless the window is shown no frame */
static void screen_upload(const void* pixels) {
    if (!window_dark()) {
        SDL_UpdateTexture(screen, NULL, pixels, RD_WIDTH * 4);
    }
}

/* F3: the game's and the drawing's time a frame, and the frame rate, averaged over half a second */
enum { TIMES_W = 240, TIMES_H = 12 };
static int times_on;
static SDL_Texture* times_tex;
static SDL_Texture* hud_tex;
static uint32_t hud_buf[RD_WIDTH * RD_HEIGHT];
static uint32_t hud_shown[RD_WIDTH * RD_HEIGHT];    /* hud_tex's pixels, valid when hud_shown_ok */
static int hud_shown_ok;

/* the rows in which hud_buf differs from shown, the texture's pixels (all of them when !*ok), as first and last
   (first > last when none differ); shown takes hud_buf's rows */
static void hud_changed_rows(uint32_t* shown, int* ok, int* first, int* last) {
    int y0 = 0, y1 = RD_HEIGHT - 1;
    if (*ok) {
        while (y0 < RD_HEIGHT && memcmp(&hud_buf[y0 * RD_WIDTH], &shown[y0 * RD_WIDTH], RD_WIDTH * 4) == 0) {
            y0++;
        }
        while (y1 > y0 && memcmp(&hud_buf[y1 * RD_WIDTH], &shown[y1 * RD_WIDTH], RD_WIDTH * 4) == 0) {
            y1--;
        }
    }
    if (y0 <= y1) {
        memcpy(&shown[y0 * RD_WIDTH], &hud_buf[y0 * RD_WIDTH], (size_t)(y1 - y0 + 1) * RD_WIDTH * 4);
    }
    *ok = 1, *first = y0, *last = y1;
}

/* hud_buf into the streaming texture t, whose pixels shown keeps: only the band of rows that changed, nothing when
   none did (each SDL_UpdateTexture of SDL's GPU renderer makes and frees a transfer buffer its size) */
static void hud_update(SDL_Texture* t, uint32_t* shown, int* ok) {
    int y0, y1;
    hud_changed_rows(shown, ok, &y0, &y1);
    if (y0 <= y1) {
        SDL_Rect r = { 0, y0, RD_WIDTH, y1 - y0 + 1 };
        SDL_UpdateTexture(t, &r, &hud_buf[y0 * RD_WIDTH], RD_WIDTH * 4);
    }
}

/* the HUDs over the picture (the netplay one, the training ones) drawn into hud_buf; 0, with hud_buf untouched,
   when none is shown */
static int hud_compose(void) {
    int net_hud = net_ui_has_hud() && !net_ui_is_open();
    int tr_hud = (training_has_hud() || training_dummy_has_hud() ||
                  vs_names_has_hud() || training_displays_has_hud() || training_movelist_has_hud()) &&
                 !menu_active() && !net_ui_is_open();
    if (!net_hud && !tr_hud) {
        return 0;
    }
    memset(hud_buf, 0, sizeof hud_buf);
    if (net_hud) {
        net_ui_draw_hud(hud_buf, RD_WIDTH, RD_HEIGHT);
    }
    if (tr_hud) {
        draw_hud_layers(hud_buf);
    }
    return 1;
}

#ifdef MVC2_SDL3
/* The GPU renderer's HUD: a static texture whose rows that changed are copied in by the frame's own command buffer
   from a transfer buffer kept for it (cycled by SDL while a frame in flight still reads it), so a frame makes no
   buffer and no memory block for the HUD and adds no submit. hud_frame: gpu_frame_submit drew the HUD for this
   frame's show(), into hud_gtex when hud_frame_on. */
static SDL_Texture* hud_gtex;
static SDL_GPUTexture* hud_gtex_gpu;
static SDL_GPUTransferBuffer* hud_tb;
static uint32_t hud_gshown[RD_WIDTH * RD_HEIGHT];    /* hud_gtex's pixels, valid when hud_gshown_ok */
static int hud_gshown_ok, hud_frame, hud_frame_on;

static void hud_gpu_upload(SDL_GPUCommandBuffer* cmd) {
    int y0, y1;
    uint8_t* p;
    hud_frame = 1;
    hud_frame_on = hud_compose();
    if (!hud_frame_on) {
        return;
    }
    if (hud_gtex == NULL) {
        hud_gtex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, RD_WIDTH, RD_HEIGHT);
        if (hud_gtex != NULL) {
            SDL_SetTextureBlendMode(hud_gtex, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(hud_gtex, SDL_SCALEMODE_NEAREST);
        }
        hud_gshown_ok = 0;
    }
    if (hud_gtex != NULL && hud_gtex_gpu == NULL) {    /* again after a device reset */
        hud_gtex_gpu = SDL_GetPointerProperty(SDL_GetTextureProperties(hud_gtex), SDL_PROP_TEXTURE_GPU_TEXTURE_POINTER, NULL);
    }
    if (hud_tb == NULL) {
        SDL_GPUTransferBufferCreateInfo ti = { SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, sizeof hud_buf, 0 };
        hud_tb = SDL_CreateGPUTransferBuffer(gpu, &ti);
    }
    if (hud_gtex_gpu == NULL || hud_tb == NULL) {
        hud_frame = 0;      /* show() draws it the 2D renderer's way */
        return;
    }
    hud_changed_rows(hud_gshown, &hud_gshown_ok, &y0, &y1);
    if (y0 > y1) {
        return;
    }
    p = SDL_MapGPUTransferBuffer(gpu, hud_tb, true);
    if (p == NULL) {
        hud_gshown_ok = 0;
        hud_frame = 0;
        return;
    }
    memcpy(p, &hud_buf[y0 * RD_WIDTH], (size_t)(y1 - y0 + 1) * RD_WIDTH * 4);
    SDL_UnmapGPUTransferBuffer(gpu, hud_tb);
    {
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureTransferInfo src = { hud_tb, 0, RD_WIDTH, (Uint32)(y1 - y0 + 1) };
        SDL_GPUTextureRegion dst = { hud_gtex_gpu, 0, 0, 0, (Uint32)y0, 0, RD_WIDTH, (Uint32)(y1 - y0 + 1), 1 };
        SDL_UploadToGPUTexture(copy, &src, &dst, false);
        SDL_EndGPUCopyPass(copy);
    }
}

/* the frame gpu_frame recorded, with the HUD's upload, submitted */
static int gpu_frame_submit(int with_hud) {
    if (gpu_cmd == NULL) {
        return 0;
    }
    if (with_hud && !window_dark()) {
        hud_gpu_upload(gpu_cmd);
    }
    rd_gpu_submit(gpu_cmd);
    gpu_cmd = NULL;
    return 1;
}
#endif
static Uint64 game_ticks, draw_ticks, present_ticks, times_start;
static unsigned times_frames;

static void times_update(void) {
    static uint32_t text[TIMES_W * TIMES_H];
    char line[64];
    double freq = (double)SDL_GetPerformanceFrequency();
    Uint64 now = SDL_GetPerformanceCounter();
    int i;
    if (times_start == 0) {
        game_ticks = draw_ticks = 0, times_frames = 0, times_start = now;
        return;
    }
    if (now - times_start < freq / 2) {
        return;
    }
    snprintf(line, sizeof line, "GAME %5.1f MS  DRAW %5.1f MS  %5.1f FPS", game_ticks * 1000.0 / freq / times_frames,
             draw_ticks * 1000.0 / freq / times_frames, times_frames * freq / (now - times_start));
    game_ticks = draw_ticks = 0, times_frames = 0, times_start = now;
    if (times_tex == NULL) {
        times_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, TIMES_W, TIMES_H);
        if (times_tex == NULL) {
            return;
        }
        SDL_SetTextureBlendMode(times_tex, SDL_BLENDMODE_BLEND);
#ifdef MVC2_SDL3
        SDL_SetTextureScaleMode(times_tex, SDL_SCALEMODE_NEAREST);
#endif
    }
    for (i = 0; i < TIMES_W * TIMES_H; i++) {
        text[i] = 0xA0000000u;
    }
    menu_text(text, TIMES_W, TIMES_H, 3, 2, line, 0xFFFFFFFFu, 1);
    if (!window_dark()) {
        SDL_UpdateTexture(times_tex, NULL, text, TIMES_W * 4);
    }
}

#ifdef MVC2_SDL3
/* the game's picture as the window shows it, at r in the window's pixels, each of the 640 by 480 the average of the
   window's pixels whose centres are in it, saved as window_shot */
static void shot_window(const SDL_FRect* r) {
    static uint32_t shot[RD_WIDTH * RD_HEIGHT];
    SDL_Surface *s, *c = NULL;
    double sx = r->w / RD_WIDTH, sy = r->h / RD_HEIGHT;
    int x, y, i, j;
    SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    s = SDL_RenderReadPixels(renderer, NULL);
    set_scaling();
    if (s != NULL) {
        c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888);
        SDL_DestroySurface(s);
    }
    if (c == NULL) {
        host_log("shot %s: %s", window_shot, SDL_GetError());
        return;
    }
    for (y = 0; y < RD_HEIGHT; y++) {
        int y0 = (int)ceil(r->y + y * sy - 0.5), y1 = (int)ceil(r->y + (y + 1) * sy - 0.5);
        y0 = y0 < 0 ? 0 : y0, y1 = y1 > c->h ? c->h : y1;
        for (x = 0; x < RD_WIDTH; x++) {
            int x0 = (int)ceil(r->x + x * sx - 0.5), x1 = (int)ceil(r->x + (x + 1) * sx - 0.5);
            uint32_t sum[3] = { 0, 0, 0 }, n;
            x0 = x0 < 0 ? 0 : x0, x1 = x1 > c->w ? c->w : x1;
            n = (uint32_t)((x1 - x0) * (y1 - y0));
            for (j = y0; j < y1; j++) {
                const uint32_t* p = (const uint32_t*)((const uint8_t*)c->pixels + (size_t)j * c->pitch);
                for (i = x0; i < x1; i++) {
                    sum[0] += p[i] >> 16 & 255, sum[1] += p[i] >> 8 & 255, sum[2] += p[i] & 255;
                }
            }
            /* the window shows no alpha */
            shot[y * RD_WIDTH + x] = n == 0 ? 0xFF000000u : 0xFF000000u | (sum[0] + n / 2) / n << 16 |
                                                                (sum[1] + n / 2) / n << 8 | (sum[2] + n / 2) / n;
        }
    }
    SDL_DestroySurface(c);
    save_bmp(window_shot, shot, RD_WIDTH, RD_HEIGHT);
}
#endif

/* MVC2_FRAMELOG's present_ms and present_cpu_ms: the wall time and this thread's CPU time inside SDL_RenderPresent
   (0 when a frame is not presented). The CPU time is QueryThreadCycleTime's cycles turned into ms by the cycle rate,
   measured as the time stamp counter's ticks against SDL_GetPerformanceCounter's since the first present (the thread
   cycle counter counts at the time stamp counter's rate); 0 off Windows. */
static double fl_present_ms, fl_present_cpu_ms;

static void present_timed(void) {
    Uint64 t0 = SDL_GetPerformanceCounter(), t1;
#ifdef _WIN32
    static Uint64 cal_pc;
    static unsigned long long cal_tsc;
    ULONG64 c0 = 0, c1 = 0;
    unsigned long long tsc;
    QueryThreadCycleTime(GetCurrentThread(), &c0);
#endif
    SDL_RenderPresent(renderer);
    t1 = SDL_GetPerformanceCounter();
    fl_present_ms = (double)(t1 - t0) * 1000.0 / (double)SDL_GetPerformanceFrequency();
    fl_present_cpu_ms = 0.0;
#ifdef _WIN32
    QueryThreadCycleTime(GetCurrentThread(), &c1);
    tsc = __rdtsc();
    if (cal_pc == 0) {
        cal_pc = t1, cal_tsc = tsc;
    } else if (t1 > cal_pc && tsc > cal_tsc) {
        double hz = (double)(tsc - cal_tsc) * (double)SDL_GetPerformanceFrequency() / (double)(t1 - cal_pc);
        fl_present_cpu_ms = (double)(c1 - c0) * 1000.0 / hz;
    }
#endif
}

#ifdef MVC2_SDL3
static int dark_frames;    /* frames shown no picture since the last present */
#endif

static void show_dark(int gpu_work) {
#ifdef MVC2_SDL3
    /* One present in 60 hands SDL's 2D renderer whatever waits in it. When a shot or hash still draws, wait for its
       GPU work so finished buffers can be freed between presents. The window shows nothing, so there is no refresh
       to meet. */
    hud_frame = 0;
    if (++dark_frames >= 60) {
        dark_frames = 0;
        present_timed();
    } else if (gpu_work) {
        SDL_WaitForGPUIdle(gpu);
    }
#else
    (void)gpu_work;
#endif
    pace();
#ifdef MVC2_SDL3
    watch_vsync();
#endif
}

static void show(SDL_Texture* t, int gpu_work) {
#ifdef MVC2_SDL3
    SDL_FRect r = { 0, 0, 0, 0 };
#endif
    if (window_dark()) {
        show_dark(gpu_work);
        return;
    }
#ifdef MVC2_SDL3
    dark_frames = 0;
#endif
    SDL_RenderClear(renderer);
#ifdef MVC2_SDL3
    /* the GPU's frame drawn at the window's size, pixel for pixel; the 640 by 480 screens (the test menu) scaled as
       ever */
    if (gpu && gpu_one_to_one && t != NULL && t != screen) {
        int ow, oh;
        SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
        SDL_GetRenderOutputSize(renderer, &ow, &oh);
        r.w = (float)t->w, r.h = (float)t->h, r.x = (float)((ow - t->w) / 2), r.y = (float)((oh - t->h) / 2);
        SDL_RenderTexture(renderer, t, NULL, &r);
        set_scaling();
    } else if (gpu && view_aspect == RD_ASPECT_16_9 && t == screen) {
        r.x = 120.0f, r.y = 0.0f, r.w = 720.0f, r.h = 540.0f;
        SDL_RenderTexture(renderer, t, NULL, &r);
    } else {
        SDL_GetRenderLogicalPresentationRect(renderer, &r);
        SDL_RenderTexture(renderer, t, NULL, NULL);
    }
#else
    SDL_RenderTexture(renderer, t, NULL, NULL);
#endif
    {
        SDL_Texture* ht = NULL;
        if (!menu_active() && !net_ui_is_open()) {
            training_displays_draw_boxes_sdl(renderer, rd_wide_cull);
        }
#ifdef MVC2_SDL3
        if (hud_frame) {    /* drawn and uploaded by gpu_frame_submit */
            ht = hud_frame_on ? hud_gtex : NULL;
            hud_frame = 0;
        } else
#endif
        if (hud_compose()) {
            if (hud_tex == NULL) {
                hud_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, RD_WIDTH, RD_HEIGHT);
                hud_shown_ok = 0;
                if (hud_tex != NULL) {
                    SDL_SetTextureBlendMode(hud_tex, SDL_BLENDMODE_BLEND);
#ifdef MVC2_SDL3
                    SDL_SetTextureScaleMode(hud_tex, SDL_SCALEMODE_NEAREST);
#endif
                }
            }
            if (hud_tex != NULL) {
                hud_update(hud_tex, hud_shown, &hud_shown_ok);
                ht = hud_tex;
            }
        }
        if (ht != NULL) {
#ifdef MVC2_SDL3
            if (gpu && view_aspect == RD_ASPECT_16_9) {
                render_at(renderer, ht, 120, 0, 720, 540);
            } else
#endif
            render_at(renderer, ht, 0, 0, RD_WIDTH, RD_HEIGHT);
        }
    }
    if (times_on && times_tex != NULL) {
        render_at(renderer, times_tex, 4, 4, TIMES_W, TIMES_H);
    }
#ifdef MVC2_SDL3
    if (window_shot[0] != 0) {
        shot_window(&r);
        window_shot[0] = 0;
    }
#endif
    /* in netplay a late frame isn't shown, so that it doesn't wait for the vsync: the time a stall cost is made
       up, and the side that fell behind catches up */
    if (!pace() || !netting() || holds_only()) {
        present_timed();
    }
#ifdef MVC2_SDL3
    watch_vsync();
#endif
}

static Uint64 fl_draw;     /* MVC2_FRAMELOG */
static uint32_t fl_hash;
static const char* frame_log_path;
static int frame_log_hashes;

/* MVC2_PRESS's n:soft and n:gpu: a test run changes its renderer once frame n is shown, as the settings menu does
   between two frames (here and not in pressed(), which a measuring run never reaches); n:minimize and n:restore
   minimize the window and bring it back, as a player does. On a test run's hidden window SDL only notes the two,
   which is all window_dark() asks: nothing comes on screen. On a window shown by MVC2_SHOW_TEST_WINDOW a restore
   puts it on screen. */
static void renderer_press(void) {
    static int any = -1;    /* MVC2_PRESS has such a press: looked for once */
    const char* p;
    if (any == 0) {
        return;
    }
    p = getenv("MVC2_PRESS");
    if (any < 0) {
        any = p != NULL && (strstr(p, ":soft") != NULL || strstr(p, ":gpu") != NULL ||
                            strstr(p, ":minimize") != NULL || strstr(p, ":restore") != NULL);
    }
    while (any && p != NULL && *p != 0) {
        unsigned at;
        char key[12];
        if (sscanf(p, "%u:%11[^,]", &at, key) == 2 && at == presented) {
            if (strcmp(key, "soft") == 0) {
                renderer_set(RENDERER_SOFT);
            } else if (strcmp(key, "gpu") == 0) {
                renderer_set(RENDERER_GPU);
            } else if (strcmp(key, "minimize") == 0) {
                SDL_MinimizeWindow(window);
                host_log("window: minimized (MVC2_PRESS)");
            } else if (strcmp(key, "restore") == 0) {
                SDL_RestoreWindow(window);
                host_log("window: restored (MVC2_PRESS)");
            }
        }
        p = strchr(p, ',');
        p = p != NULL ? p + 1 : NULL;
    }
}

static SDL_Texture* draw_picture(unsigned number) {
    SDL_Texture* t = screen;
#ifdef MVC2_SDL3
    if (gpu) {
        t = gpu_frame(number);
        frame_read = FRAME_UNREAD;
    } else if (glr) {
        t = gl_picture();
        frame_read = FRAME_UNREAD;
    } else
#else
    (void)number;
#endif
    {
        rd_end_frame(frame, RD_WIDTH);
    }
    return t;
}

static void invalidate_picture(int load) {
    if (picture_pending || load) {
        picture_pending = 0;
        rd_begin_frame();
    }
    if (load) {
        picture_stale = 1;
        training_invalidate_still();
    }
}

/* A menu, still or screenshot can ask for the latest game picture before the next board tick. */
static int draw_pending_picture(void) {
    int invert = rd_invert;
    if (!picture_pending) {
        return 0;
    }
    rd_invert = pending_invert;
    draw_picture(picture_pending);
    invalidate_picture(0);
    rd_invert = invert;
#ifdef MVC2_SDL3
    return gpu_frame_submit(0);
#else
    return 0;
#endif
}

static const uint32_t* capture_training_slot(void) {
    int gpu_work = read_frame();
#ifdef MVC2_SDL3
    if (gpu_work && window_dark()) {
        SDL_WaitForGPUIdle(gpu);
    }
#else
    (void)gpu_work;
#endif
    return frame;
}

static void load_training_picture(const uint32_t* pixels) {
    memcpy(frame, pixels, sizeof frame);
    picture_stale = 0;
#ifdef MVC2_SDL3
    frame_read = FRAME_CPU_ONLY;
#endif
}

void host_present(void) {
    SDL_Texture* t = screen;
    Uint64 start;
    int draw, gpu_work = 0;
    if (rd_discard) {
        rd_begin_frame();
        return;
    }
    start = SDL_GetPerformanceCounter();
    diag_at(DIAG_PRESENT);
    draw = !skip_minimized_draw() || frame_log_hashes || shot_due(presented + 1);
    picture_stale = 0;
    if (draw) {
        t = draw_picture(presented + 1);
        rd_begin_frame();
    } else {
        picture_pending = presented + 1;
        pending_invert = rd_invert;
        rd_invert = 0;     /* begin-frame state as seen by the savestate checksum */
    }
    presented++;
    training_displays_tick();
    training_movelist_tick();
    if (draw) {
#ifdef MVC2_SDL3
        gpu_work = gpu_frame_submit(1);
#endif
        screenshot();
        if (!gpu && !glr) {
            screen_upload(frame);
        }
    }
    if (frame_log_hashes) {
        uint32_t h = 2166136261u;
        int i;
        for (i = 0; i < RD_WIDTH * RD_HEIGHT; i += 7) {
            h = (h ^ frame[i]) * 16777619u;
        }
        fl_hash = h;
    }
    draw_ticks += SDL_GetPerformanceCounter() - start;
    fl_draw = SDL_GetPerformanceCounter() - start;
    times_frames++;
    if (times_on) {
        times_update();
    }
    if (test_run) {
        /* MVC2_LATE=<ms>: a test run waits that long in every frame before it is shown, so that its frames come late */
        static int late_ms = -1;
        if (late_ms < 0) {
            late_ms = getenv("MVC2_LATE") != NULL ? atoi(getenv("MVC2_LATE")) : 0;
            late_ms = late_ms < 0 ? 0 : late_ms;
        }
        if (late_ms > 0) {
            SDL_Delay((Uint32)late_ms);
        }
    }
    {
        Uint64 drawn = SDL_GetPerformanceCounter();
        double ms = 1000.0 / (double)SDL_GetPerformanceFrequency();
        if (draw) {
            show(t, gpu_work);
        } else {
            show_dark(0);
        }
        present_ticks += SDL_GetPerformanceCounter() - start;
        diag_shown(frame_rate, (double)(drawn - start) * ms, (double)(SDL_GetPerformanceCounter() - drawn) * ms);
    }
    if (test_run) {
        renderer_press();
    }
    diag_at(DIAG_GAME);
}

#ifdef MVC2_SDL3
#define FULLSCREEN SDL_WINDOW_FULLSCREEN    /* at the desktop's size */
#else
#define FULLSCREEN SDL_WINDOW_FULLSCREEN_DESKTOP
#endif

static const char* const scalings[] = { "aspect", "integer", "stretch" };
static int keep_settings;

static void set_scaling(void) {
    int w, h, small;
#ifdef MVC2_SDL3
    static const SDL_RendererLogicalPresentation mode[] = { SDL_LOGICAL_PRESENTATION_LETTERBOX,
                                                           SDL_LOGICAL_PRESENTATION_INTEGER_SCALE,
                                                           SDL_LOGICAL_PRESENTATION_STRETCH };
    int wide = gpu != NULL && view_aspect == RD_ASPECT_16_9;
    int lw = wide ? 960 : RD_WIDTH;
    int lh = wide ? 540 : RD_HEIGHT;
    rd_wide_cull = wide;
    SDL_GetCurrentRenderOutputSize(renderer, &w, &h);
    if (!scale_given) {
        /* texel sprites full screen: 2688 by 2016 shown pixel for pixel where it fits */
        scaling = view_sprites == RD_SPRITES_TEXEL && (SDL_GetWindowFlags(window) & FULLSCREEN) && w >= 2688 && h >= 2016;
    }
    small = w < lw || h < lh;
    SDL_SetRenderLogicalPresentation(renderer, lw, lh, mode[scaling == 1 && small ? 0 : scaling]);
#else
    SDL_GetRendererOutputSize(renderer, &w, &h);
    small = w < RD_WIDTH || h < RD_HEIGHT;
    SDL_RenderSetLogicalSize(renderer, scaling == 2 ? 0 : RD_WIDTH, scaling == 2 ? 0 : RD_HEIGHT);
    SDL_RenderSetIntegerScale(renderer, scaling == 1 && !small);
#endif
}

/* the largest whole multiple of 640 by 480 (or 16:9 preset) in nine tenths of the desktop */
static void first_size(int* w, int* h) {
    SDL_Rect r;
    int k = 2;
#ifdef MVC2_SDL3
    if (view_aspect == RD_ASPECT_16_9 && SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &r)) {
        int max_w = r.w * 9 / 10, max_h = r.h * 9 / 10;
        if (1920 <= max_w && 1080 <= max_h) {
            *w = 1920, *h = 1080;
            return;
        }
        if (1280 <= max_w && 720 <= max_h) {
            *w = 1280, *h = 720;
            return;
        }
        *w = 960, *h = 540;
        return;
    }
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &r)) {
#else
    if (SDL_GetDisplayUsableBounds(0, &r) == 0) {
#endif
        k = r.w * 9 / 10 / RD_WIDTH < r.h * 9 / 10 / RD_HEIGHT ? r.w * 9 / 10 / RD_WIDTH : r.h * 9 / 10 / RD_HEIGHT;
        k = k < 1 ? 1 : k;
    }
    *w = RD_WIDTH * k, *h = RD_HEIGHT * k;
}

#ifdef MVC2_SDL3
/* SDL_GPU's renderer; when a step fails, nothing is kept */
static int open_gpu(void) {
    /* Vulkan first: Direct3D 12 makes each new texture and buffer on its own, and a hyper combo's can stall a
       frame by 20 ms or more, enough to run the sound dry */
    const char* env_drv = getenv("SDL_GPU_DRIVER");
    const char* drivers[2] = { "vulkan", NULL };
    int i;
    if (env_drv != NULL && env_drv[0] != 0) {
        drivers[0] = NULL;      /* SDL_GPU_DRIVER, when it is set, first (SDL reads it) */
        drivers[1] = "vulkan";
    }
    for (i = 0; i < 2; i++) {
        gpu = SDL_CreateGPUDevice(RD_GPU_SHADER_FORMATS | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_SPIRV |
                                      SDL_GPU_SHADERFORMAT_MSL, false, drivers[i]);
        if (gpu != NULL) {
            if (rd_gpu_init(gpu)) {
                renderer = SDL_CreateGPURenderer(gpu, window);
                if (renderer != NULL) {
                    host_log("renderer: gpu (%s, %s)", SDL_GetGPUDeviceDriver(gpu), SDL_GetCurrentVideoDriver());
                    return 1;
                }
            }
            rd_gpu_quit();
            SDL_DestroyGPUDevice(gpu);
            gpu = NULL;
        }
    }
    host_log("renderer: no gpu (%s)", SDL_GetError());
    return 0;
}

/* the OpenGL renderer (gl_sdl.c) */
static int open_gl(void) {
    renderer = gl_open(window);
    glr = renderer != NULL;
    if (glr) {
        host_log("renderer: gl (%s, %s)", gl_name(), SDL_GetCurrentVideoDriver());
    } else {
        host_log("renderer: no gl (%s)", SDL_GetError());
    }
    return glr;
}

/* rd_gpu.c's state starts again with the other program */
static void gpu_restart(int stop) {
    if (!gpu) {
        return;
    }
    if (stop) {
        SDL_DestroyTexture(gpu_screen);
        gpu_screen = NULL;
        rd_gpu_quit();
    } else if (!rd_gpu_init(gpu)) {
        host_log("rd_gpu: could not start again");
    }
}
#else
#define gpu_restart(stop)
#endif

static void sdl_restart_hook(int after) {
    if (!after) {
        invalidate_picture(1);
        gpu_restart(1);
    } else {
        gpu_restart(0);
        set_scaling();
        rd_quality(config_get("render"));
    }
}

/* want: RENDERER_GPU tries SDL_GPU, then OpenGL; RENDERER_GL OpenGL; and where those fail, or RENDERER_SOFT, rd_soft
   draws, shown by SDL's own renderer */
static int make_renderer(int want) {
#ifdef MVC2_SDL3
    int up = want == RENDERER_GPU && open_gpu();
    up = up || (want != RENDERER_SOFT && open_gl());
    if (!up) {
        host_log("renderer: soft%s", want == RENDERER_SOFT ? " (as asked)" : "");
    }
    if (renderer == NULL) {
        renderer = SDL_CreateRenderer(window, NULL);
    }
    if (renderer == NULL) {
        return 0;
    }
    vsync_on = -1;
    set_vsync();
#else
    (void)want;
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (renderer == NULL) {
        return 0;
    }
#endif
    screen = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, RD_WIDTH, RD_HEIGHT);
    SDL_SetTextureBlendMode(screen, SDL_BLENDMODE_NONE);
#ifdef MVC2_SDL3
    SDL_SetTextureScaleMode(screen, SDL_SCALEMODE_NEAREST);     /* SDL3's default is linear */
#endif
    set_scaling();
    return screen != NULL;
}

int renderer_gpu(void) {
    return gpu != 0;
}

int renderer_kind(void) {
    return gpu ? RENDERER_GPU : glr ? RENDERER_GL : RENDERER_SOFT;
}

/* the renderer closed, with what it holds */
static void close_renderer(void) {
#ifdef MVC2_SDL3
    SDL_Texture** own[] = { &times_tex, &hud_tex, &hud_gtex, &screen, &gpu_screen };
    size_t i;
    for (i = 0; i < sizeof own / sizeof own[0]; i++) {
        if (*own[i] != NULL) {
            SDL_DestroyTexture(*own[i]);
            *own[i] = NULL;
        }
    }
    hud_gtex_gpu = NULL, hud_frame = 0;     /* hud_gtex's GPU texture went with it */
    if (gpu != NULL && hud_tb != NULL) {
        SDL_ReleaseGPUTransferBuffer(gpu, hud_tb);
    }
    hud_tb = NULL;
    if (glr) {
        gl_close(renderer);
        glr = 0;
    }
    SDL_DestroyRenderer(renderer);
    renderer = NULL;
    if (gpu != NULL) {
        rd_gpu_quit();
        SDL_DestroyGPUDevice(gpu);
        gpu = NULL;
    }
#endif
}

#ifdef MVC2_SDL3
/* MVC2_SHOW_TEST_WINDOW=front: a test run's window comes up on screen, in front, and may take focus (Windows) */
static int test_window_front(void) {
    const char* v = getenv("MVC2_SHOW_TEST_WINDOW");
    return v != NULL && strcmp(v, "front") == 0;
}
#endif

#if defined(MVC2_SDL3) && defined(_WIN32)
/* A test run's window, once its renderer exists: hidden unless MVC2_SHOW_TEST_WINDOW asks (shots and checks read
   the frame buffer); front puts it on screen; any other value shows it minimized, without taking focus. For that,
   SDL is told first that the window is minimized, which on a hidden window is only noted, and then Windows shows
   it: SDL answers a show by restoring and activating a window that has no minimized state noted, which put the
   window in front of the user's work. The renderer must exist by then, as it does when a player minimizes the game:
   a swapchain asked for a window that starts minimized ended the game inside the Vulkan driver. */
static void test_window_show(void) {
    HWND hwnd;
    if (getenv("MVC2_SHOW_TEST_WINDOW") == NULL) {
        return;
    }
    if (test_window_front()) {
        /* restored too: the program that started the game may have asked for a minimized window (start /min),
           and Windows gives the first window a program shows that state */
        SDL_ShowWindow(window);
        SDL_RestoreWindow(window);
        SDL_RaiseWindow(window);
        return;
    }
    hwnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
    if (hwnd != NULL && SDL_MinimizeWindow(window)) {
        ShowWindow(hwnd, SW_SHOWMINNOACTIVE);
    }
}

/* Windows gives Vulkan and Direct3D no swapchain in a window that OpenGL has drawn in after one of theirs (access
   denied), so the renderer after OpenGL gets a new window, as SDL gives OpenGL itself: the same place, size and
   full screen. A test run's new window is shown as its first was, by test_window_show once the renderer exists. */
static void window_again(void) {
    SDL_Window* old = window;
    SDL_Window* made;
    int kind = fullscreen_kind(), x, y, w, h;
    if (kind != FULL_OFF) {
        SDL_SetWindowFullscreen(old, false);
        SDL_SyncWindow(old);
    }
    SDL_GetWindowPosition(old, &x, &y);
    SDL_GetWindowSize(old, &w, &h);
    made = SDL_CreateWindow(SDL_GetWindowTitle(old), w, h, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN |
                                                               (SDL_GetWindowFlags(old) & SDL_WINDOW_MAXIMIZED));
    if (made != NULL) {
        SDL_SetWindowMinimumSize(made, RD_WIDTH / 2, RD_HEIGHT / 2);
        SDL_SetWindowPosition(made, x, y);
        SDL_DestroyWindow(old);
        window = made;
    }
    if (kind != FULL_OFF) {
        fullscreen_set(kind);
    }
    if (!test_run || kind != FULL_OFF) {    /* as open_window shows it */
        SDL_ShowWindow(window);
        SDL_SyncWindow(window);
    }
}
#else
#define window_again()
#define test_window_show()
#endif

int renderer_set(int want) {
#ifdef MVC2_SDL3
    int was_gl = glr;
    if (want == renderer_kind()) {
        return want;
    }
    read_frame();
    close_renderer();
    if (was_gl) {
        window_again();
    }
    if (!make_renderer(want)) {
        host_log("no renderer: %s", SDL_GetError());
    }
    if (was_gl && test_run) {
        test_window_show();
    }
    frame_read = FRAME_READ;     /* frame holds the last picture */
    return renderer_kind();
#else
    (void)want;
    return RENDERER_SOFT;
#endif
}

/* full screen: FULL_DESKTOP a window over the whole display at the desktop's mode, FULL_EXCLUSIVE a display mode of
   its own (SDL3's; SDL restores the desktop's when the window goes, loses the focus or is minimized); full_kind is
   the one Alt+Enter goes to */
static int full_kind = FULL_DESKTOP;

static int full_named(const char* v) {
    return v == NULL                                                       ? -1
           : strcmp(v, "off") == 0 || strcmp(v, "no") == 0                 ? FULL_OFF
           : strcmp(v, "desktop") == 0 || strcmp(v, "yes") == 0            ? FULL_DESKTOP
           : strcmp(v, "exclusive") == 0                                   ? FULL_EXCLUSIVE
                                                                           : -1;
}

int fullscreen_kind(void) {
    return !(SDL_GetWindowFlags(window) & FULLSCREEN) ? FULL_OFF
#ifdef MVC2_SDL3
           : SDL_GetWindowFullscreenMode(window) != NULL ? FULL_EXCLUSIVE
#endif
                                                         : FULL_DESKTOP;
}

#ifdef MVC2_SDL3
/* the exclusive mode: the desktop's size, at the most refreshes a frame of the game's 59.94 Hz that a whole number
   divides (240 or 120 Hz, nearest a multiple: 59.94 before 60), or at 60 alone with mvc2.cfg's refresh = 60; the
   desktop's own mode when none is */
static int exclusive_mode(SDL_DisplayMode* out) {
    SDL_DisplayID d = SDL_GetDisplayForWindow(window);
    const SDL_DisplayMode* desk = SDL_GetDesktopDisplayMode(d);
    const char* r = config_get("refresh");
    int only60 = r != NULL && strcmp(r, "60") == 0, n = 0, i, best_k = 0;
    float best_off = 1;
    SDL_DisplayMode** modes;
    if (desk == NULL) {
        return 0;
    }
    *out = *desk;
    modes = SDL_GetFullscreenDisplayModes(d, &n);
    for (i = 0; modes != NULL && i < n; i++) {
        const SDL_DisplayMode* m = modes[i];
        float k = m->refresh_rate / (float)(27000000.0 / (858.0 * 525.0));
        int whole = (int)(k + 0.5f);
        float off = fabsf(k - (float)whole) / (float)(whole > 0 ? whole : 1);
        if (m->w != desk->w || m->h != desk->h || whole < 1 || off > 0.005f || (only60 && whole != 1)) {
            continue;
        }
        if (whole > best_k || (whole == best_k && off < best_off)) {
            *out = *m, best_k = whole, best_off = off;
        }
    }
    SDL_free(modes);
    return 1;
}
#endif

static const char* const full_names[] = { "off", "desktop", "exclusive" };

/* kind (FULL_OFF, _DESKTOP or _EXCLUSIVE), kept in mvc2.cfg unless a test run's: fullscreen the state, and
   fullscreen_kind the kind last asked for, which Alt+Enter goes to from a window, at the next start too */
void fullscreen_set(int kind) {
    int asked = kind;
#ifdef MVC2_SDL3
    SDL_DisplayMode m;
    if (kind == FULL_EXCLUSIVE && strcmp(SDL_GetCurrentVideoDriver(), "wayland") == 0) {
        host_log("fullscreen: Wayland has no exclusive mode; the desktop's");
        kind = FULL_DESKTOP;
    }
    if (kind == FULL_EXCLUSIVE && exclusive_mode(&m)) {
        if (!SDL_SetWindowFullscreenMode(window, &m)) {
            host_log("fullscreen: no exclusive mode (%s); the desktop's", SDL_GetError());
            kind = FULL_DESKTOP;
        } else {
            host_log("fullscreen: exclusive, %d by %d at %.2f Hz", m.w, m.h, m.refresh_rate);
        }
    }
    if (kind != FULL_EXCLUSIVE) {
        SDL_SetWindowFullscreenMode(window, NULL);
    }
    SDL_SetWindowFullscreen(window, kind != FULL_OFF);
#else
    SDL_SetWindowFullscreen(window, kind != FULL_OFF ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
#endif
    full_kind = asked != FULL_OFF ? asked : full_kind;
#ifdef MVC2_SDL3
    sync_judge();
#endif
    if (keep_settings) {
        const char* was = config_get("fullscreen_kind");
        config_set("fullscreen", full_names[asked]);     /* as asked: exclusive again where it can be */
        if (asked != FULL_OFF && (was == NULL || strcmp(was, full_names[asked]) != 0)) {
            config_set("fullscreen_kind", full_names[asked]);
        }
    }
}

/* the desktop's mode back however the game ends: at exit, and (where the system doesn't, as X11) on a crash */
static void full_restore(void) {
    if (window != NULL && SDL_WasInit(SDL_INIT_VIDEO) && (SDL_GetWindowFlags(window) & FULLSCREEN)) {
        SDL_SetWindowFullscreen(window, 0);
    }
}

#ifndef _WIN32
#include <signal.h>
static void full_crash(int sig) {
    diag_fatal(sig);
    full_restore();
    signal(sig, SIG_DFL);
    raise(sig);
}
#endif

/* SDL's own messages, into the log */
static void sdl_said(void* data, int category, SDL_LogPriority priority, const char* message) {
    (void)data, (void)category, (void)priority;
    host_log("SDL: %s", message);
}

/* sizes in pixels, so a whole multiple stays sharp at any display scaling */
/* the game's title and the mod's version */
static const char* window_title(void) {
    static char title[128];
    snprintf(title, sizeof title, "%s - UMvSC2 %s", game_title(), mvc2_mod_version);
    return title;
}

static int open_window(void) {
    const char* size = config_get("window");
    const char* full = config_get("fullscreen");
    const char* scale = config_get("scale");
    const char* r;
    int w, h, i, kind;
    keep_settings = !test_run;
    if (!keep_settings) {
        full = NULL;
    } else if (full == NULL && getenv("GAMESCOPE_WAYLAND_DISPLAY") != NULL) {
        /* Steam's Game Mode scales a window up to the screen: full screen unless mvc2.cfg says */
        full = "desktop";
    }
    full = getenv("MVC2_FULLSCREEN") != NULL ? getenv("MVC2_FULLSCREEN") : full;
    kind = full_named(full) < 0 ? FULL_OFF : full_named(full);
    full_kind = full_named(config_get("fullscreen_kind")) > FULL_OFF ? full_named(config_get("fullscreen_kind"))
                                                                     : full_kind;
    if (size == NULL || sscanf(size, "%dx%d", &w, &h) != 2) {
        first_size(&w, &h);
    }
    w = w < RD_WIDTH / 2 ? RD_WIDTH / 2 : w;
    h = h < RD_HEIGHT / 2 ? RD_HEIGHT / 2 : h;
    host_log("UMvSC2 %s", mvc2_mod_version);
#ifdef MVC2_SDL3
    /* hidden until full screen is set, so a window doesn't show first; a test run's stays hidden (minimized off
       Windows) */
    window = SDL_CreateWindow(
        window_title(), w, h,
#ifdef _WIN32
        SDL_WINDOW_RESIZABLE | (test_run ? SDL_WINDOW_HIDDEN : 0) |
#else
        SDL_WINDOW_RESIZABLE | (test_run ? SDL_WINDOW_MINIMIZED : 0) |
#endif
            (kind != FULL_OFF ? SDL_WINDOW_HIDDEN : 0));
    if (window == NULL) {
        return 0;
    }
    SDL_SetWindowMinimumSize(window, RD_WIDTH / 2, RD_HEIGHT / 2);
    if (kind != FULL_OFF) {
        fullscreen_set(kind);
        SDL_ShowWindow(window);
        SDL_SyncWindow(window);
    }
#else
    window = SDL_CreateWindow(window_title(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h,
                              SDL_WINDOW_RESIZABLE | (test_run ? SDL_WINDOW_MINIMIZED : 0) |
                                  (kind != FULL_OFF ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if (window == NULL) {
        return 0;
    }
    SDL_SetWindowMinimumSize(window, RD_WIDTH / 2, RD_HEIGHT / 2);
#endif
    full_kind = kind != FULL_OFF ? kind : full_kind;
    atexit(full_restore);
#ifndef _WIN32
    signal(SIGSEGV, full_crash);
    signal(SIGABRT, full_crash);
    signal(SIGBUS, full_crash);     /* not SIGFPE: that is host_divzero_install's, a division by zero giving 0 */
#endif
    for (i = 0; i < 3; i++) {
        if (scale != NULL && strcmp(scale, scalings[i]) == 0) {
            scaling = i, scale_given = 1;
        }
    }
    /* the GPU (or OpenGL) unless mvc2.cfg or MVC2_RENDERER says soft or gl; a test run draws by rd_soft.c's rules
       unless told gpu or gl */
    r = cfg_or_env("MVC2_RENDERER", "renderer");
    i = make_renderer(r == NULL ? (test_run ? RENDERER_SOFT : RENDERER_GPU)
                      : strcmp(r, "soft") == 0 ? RENDERER_SOFT
                      : strcmp(r, "gl") == 0   ? RENDERER_GL
                                               : RENDERER_GPU);
    if (test_run) {
        test_window_show();     /* hidden, minimized or in front: MVC2_SHOW_TEST_WINDOW */
    }
    /* the training settings are saved in mvc2.cfg and loaded from it, but a test run keeps its own unless it asks */
    training_displays_set_persist(keep_settings || getenv("MVC2_TRAINING_PERSIST") != NULL);
    training_displays_init();
    training_movelist_init();
    training_dummy_set_persist(keep_settings || getenv("MVC2_TRAINING_PERSIST") != NULL);
    training_dummy_init();
    training_persist_init();
    return i;
}

/* 1 when the window took the event */
static int window_key(const SDL_Event* e) {
    if (window_resized(e)) {
        set_scaling();
#ifdef MVC2_SDL3
        if (e->type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN || e->type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN) {
            sync_judge();
        }
#endif
        return 0;
    }
#ifdef MVC2_SDL3
    if (e->type == SDL_EVENT_WINDOW_DISPLAY_CHANGED || e->type == SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED) {
        vsync_trial = VSYNC_TRUSTED;   /* another display, or another mode: judged again */
        set_vsync();
        return 0;
    }
#endif
    if (e->type != SDL_EVENT_KEY_DOWN || e->key.repeat) {
        return 0;
    }
    if (key_sym(e) == SDLK_F11 || (key_sym(e) == SDLK_RETURN && key_alt(e))) {
        fullscreen_set(fullscreen_kind() == FULL_OFF ? full_kind : FULL_OFF);
        return 1;
    }
    if (key_sym(e) == SDLK_F3) {
        times_on = !times_on;
        times_start = 0;
        return 1;
    }
    if (key_sym(e) == SDLK_F10) {
        scaling = (scaling + 1) % 3, scale_given = 1;
        set_scaling();
        if (keep_settings) {
            config_set("scale", scalings[scaling]);
        }
        return 1;
    }
    if (replay_session_is_active()) {
        if (key_sym(e) == SDLK_F5 || key_sym(e) == SDLK_F6) {
            int side = key_sym(e) == SDLK_F5 ? 0 : 1;
            if (pb_takeover() == side) {
                replay_session_exit_takeover();     /* the same key again leaves it */
            } else {
                replay_session_enter_takeover(side);
            }
            return 1;
        }
        if (key_sym(e) == SDLK_F7) {
            replay_session_reset_takeover();
            return 1;
        }
        if (pb_takeover() >= 0) {
            return 0;       /* the playback's keys wait until the takeover is left: they are the game's */
        }
        if (key_sym(e) == SDLK_SPACE || key_sym(e) == SDLK_P) {
            replay_session_toggle_pause();
            return 1;
        }
        if (key_sym(e) == SDLK_PERIOD) {
            replay_session_step_once();
            return 1;
        }
    }
    return 0;
}

static void save_window(void) {
    char size[32];
    const char* was = config_get("window");
    int w, h;
    if (!keep_settings || (SDL_GetWindowFlags(window) & (FULLSCREEN | SDL_WINDOW_MAXIMIZED))) {
        return;
    }
    SDL_GetWindowSize(window, &w, &h);
    snprintf(size, sizeof size, "%dx%d", w, h);
    if (was == NULL || strcmp(was, size) != 0) {
        config_set("window", size);
    }
}

/* the arcade's test menu (F2, the arcade only): its 40 by 30 characters, 16 pixels each, on black */
static int test_open, restart_req;

static int test_key(const SDL_Event* e) {
    static int axis[2];
    if (e->type == SDL_EVENT_KEY_DOWN) {
        SDL_Scancode k = key_scancode(e);
        int first = !e->key.repeat;
        return k == SDL_SCANCODE_UP ? TM_UP : k == SDL_SCANCODE_DOWN ? TM_DOWN : k == SDL_SCANCODE_LEFT ? TM_LEFT
               : k == SDL_SCANCODE_RIGHT ? TM_RIGHT
               : (k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_KP_ENTER) && first ? TM_OK
               : (k == SDL_SCANCODE_ESCAPE || k == SDL_SCANCODE_F2) && first ? TM_BACK : 0;
    }
    if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        int b = e->gbutton.button;
        return b == SDL_GAMEPAD_BUTTON_DPAD_UP ? TM_UP : b == SDL_GAMEPAD_BUTTON_DPAD_DOWN ? TM_DOWN
               : b == SDL_GAMEPAD_BUTTON_DPAD_LEFT ? TM_LEFT : b == SDL_GAMEPAD_BUTTON_DPAD_RIGHT ? TM_RIGHT
               : b == SDL_GAMEPAD_BUTTON_SOUTH ? TM_OK : b == SDL_GAMEPAD_BUTTON_EAST ? TM_BACK : 0;
    }
    if (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION &&
        (e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX || e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY)) {
        int y = e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY, way = e->gaxis.value > 24000 ? 1 : e->gaxis.value < -24000 ? -1 : 0;
        int moved = way != 0 && way != axis[y];
        axis[y] = way;
        return !moved ? 0 : y ? (way < 0 ? TM_UP : TM_DOWN) : (way < 0 ? TM_LEFT : TM_RIGHT);
    }
    return 0;
}

static void present_test(void) {
    static uint32_t shown[RD_WIDTH * RD_HEIGHT];
    const TEST_SCREEN* s = test_mode_screen();
    int i, x, y;
    for (i = 0; i < RD_WIDTH * RD_HEIGHT; i++) {
        shown[i] = 0xFF000000u;
    }
    for (y = 0; y < TM_ROWS; y++) {
        for (x = 0; x < TM_COLS; x++) {
            char c[2] = { s->ch[y][x], 0 };
            if (c[0] != ' ') {
                menu_text(shown, RD_WIDTH, RD_HEIGHT, x * 16 + 3, y * 16 + 1, c, 0xFF000000u | s->color[y][x], 2);
            }
        }
    }
    screen_upload(shown);
    show(screen, 0);
}

static int skip_overlay_picture(void) {
    if (!skip_minimized_draw() || shot_due(presented + 1)) {
        return 0;
    }
    presented++;
    fl_draw = 0;
    show_dark(0);
    return 1;
}

/* F1's screen or the pause's (draw), over the frame the game stopped on, read back at 640 by 480 (upstream's layer
   over the GPU's own frame is not used: this picture is the one a test's shot saves, and the one the 16:9 view
   places) */
static void present_over(void (*draw)(uint32_t* frame, int w, int h)) {
    static uint32_t shown[RD_WIDTH * RD_HEIGHT];
    int gpu_work;
    if (skip_overlay_picture()) {
        return;
    }
    gpu_work = read_frame();
    memcpy(shown, frame, sizeof shown);
    draw(shown, RD_WIDTH, RD_HEIGHT);
    presented++;
    screenshot_buf(shown);
    screen_upload(shown);
    show(screen, gpu_work);
}

static void present_still(void) {
    static uint32_t shown[RD_WIDTH * RD_HEIGHT];
    const uint32_t* still;
    int gpu_work = 0;
    if (skip_overlay_picture()) {
        return;
    }
    diag_idle();
    still = training_still();
    if (still != NULL) {
        memcpy(shown, still, sizeof shown);
    } else {
        gpu_work = read_frame();
        memcpy(shown, frame, sizeof shown);
    }
    presented++;
    if (still == NULL) {
        gpu_work |= gpu && shot_due(presented);
        screenshot();
    } else if (shot_due(presented)) {
        static uint32_t shot_buf[RD_WIDTH * RD_HEIGHT];
        memcpy(shot_buf, still, sizeof shot_buf);
        training_displays_draw_boxes_argb(shot_buf, RD_WIDTH, RD_HEIGHT);
        draw_hud_layers(shot_buf);
        screenshot_buf(shot_buf);
    }
    screen_upload(shown);
    show(screen, gpu_work);
}

/* shown in a long seek of a replay (a jump past what has been played): the window stays alive and says how far along it is */
static void play_progress(uint32_t done, uint32_t total) {
    static uint32_t shown[RD_WIDTH * RD_HEIGHT];
    char line[48];

    if (host_is_headless()) {
        return;
    }
    SDL_PumpEvents();       /* the events stay queued for the main loop */
    diag_turn();            /* and the log's watchdog knows the game is alive */
    diag_idle();
    memset(shown, 0, sizeof shown);
    snprintf(line, sizeof line, "LOADING %u%%", total > 0 ? (unsigned)((uint64_t)done * 100u / total) : 100u);
    menu_text(shown, RD_WIDTH, RD_HEIGHT, (RD_WIDTH - menu_text_width(line, 2)) / 2, RD_HEIGHT / 2 - 8, line,
              0xFFFFFFFFu, 2);
    screen_upload(shown);
    show(screen, 0);
}

static void present_net_ui(void) {
    static uint32_t shown[RD_WIDTH * RD_HEIGHT];
    int gpu_work;
    if (skip_overlay_picture()) {
        return;
    }
    diag_idle();
    gpu_work = read_frame();
    memcpy(shown, frame, sizeof shown);
    net_ui_draw_overlay(shown, RD_WIDTH, RD_HEIGHT);
    presented++;
    screenshot_buf(shown);
    screen_upload(shown);
    show(screen, gpu_work);
}

static void present_menu(void) {
    present_over(menu_draw);
}

static void present_paused(void) {
    present_over(menu_paused);
}

/* broken at spaces into lines of cols characters; the y below it */
static int draw_wrapped(int x, int y, int cols, const char* text, uint32_t color) {
    char line[128];
    while (*text != 0) {
        int n = (int)strcspn(text, "\n"), cut = n;
        if (n > cols) {
            for (cut = cols; cut > 0 && text[cut] != ' '; cut--) {
            }
            cut = cut > 0 ? cut : cols;
        }
        snprintf(line, sizeof line, "%.*s", cut, text);
        menu_text(frame, RD_WIDTH, RD_HEIGHT, x, y, line, color, 1);
        y += 12;
        text += cut;
        text += *text == ' ' || *text == '\n';
    }
    return y;
}

/* a front end's own screen (netplay's), at the game's size */
void page_show(const uint32_t* pixels) {
    screen_upload(pixels);
    show(screen, 0);
}

int page_window_event(const SDL_Event* e) {
    return window_key(e);
}

/* what data is missing, until Enter finds it (1) or Escape quits (0) */
static int missing_screen(int argc, char** argv) {
    if (pick_message()[0] == 0 || getenv("MVC2_FRAMES") != NULL) {
        return 0;
    }
    if (!open_window()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Marvel vs. Capcom 2", pick_message(), NULL);
        return 0;
    }
    SDL_SetWindowTitle(window, "Marvel vs. Capcom 2");
    for (;;) {
        SDL_Event e;
        int i, y;
        for (i = 0; i < RD_WIDTH * RD_HEIGHT; i++) {
            frame[i] = 0xFF101830u;
        }
        y = draw_wrapped(16, 16, 100, "MARVEL VS. CAPCOM 2", 0xFFFFE040u);
        y = draw_wrapped(16, y + 12, 100, pick_message(), 0xFFFFFFFFu);
        draw_wrapped(16, y + 12, 100, "ENTER: LOOK AGAIN    ESCAPE: QUIT", 0xFFA0A0A0u);
        screen_upload(frame);
        show(screen, 0);
        diag_turn();
        while (SDL_PollEvent(&e)) {
            input_event(&e);
            if (window_key(&e)) {
                continue;
            }
            if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_DOWN && key_sym(&e) == SDLK_ESCAPE)) {
                return 0;
            }
            if (e.type == SDL_EVENT_KEY_DOWN && (key_sym(&e) == SDLK_RETURN || key_sym(&e) == SDLK_KP_ENTER)) {
                if (pick_game(argc, argv)) {
                    SDL_SetWindowTitle(window, window_title());
                    return 1;
                }
                if (pick_message()[0] == 0) {
                    return 0;
                }
            }
        }
    }
}

void* host_try_malloc(size_t bytes) {
    return malloc(bytes);
}

void* host_try_calloc(size_t n, size_t size) {
    return calloc(n, size);
}

/* why the game stops: on stderr, and in a box where nobody would read that */
static void stop_box(const char* text) {
    host_log("%s", text);
    if (!console_read && !test_run) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Marvel vs. Capcom 2", text, window);
    }
}

/* a start that failed, unless the player was already told why */
static void not_started(void) {
    if (pick_why() == PICK_BAD_DISC) {
        return;
    }
    stop_box(console_read || test_run ? "The game could not start."
                                      : "The game could not start. With console = yes in mvc2.cfg, the console says why.");
}

void host_out_of_memory(const char* what, size_t bytes) {
    char text[200];
    snprintf(text, sizeof text, "Out of memory: %s of %lu bytes failed.", what, (unsigned long)bytes);
    host_log("stopped: %s", text);
    sdl_save_flush();
    if (getenv("MVC2_FRAMES") == NULL) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Marvel vs. Capcom 2", text, NULL);
    }
    exit(1);
}

static int has_arg(int argc, char** argv, const char* flag) {
    int i;
    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], flag) == 0) {
            return 1;
        }
    }
    return 0;
}

#ifdef MVC2_NETPLAY
/* --join names the mod's own link (umvc2:// or umvsc2://), not upstream's PEER */
static int mod_join_arg(int argc, char** argv) {
    int i;
    for (i = 1; i < argc; i++) {
        const char* v = strncmp(argv[i], "--join=", 7) == 0 ? argv[i] + 7
                        : strcmp(argv[i], "--join") == 0 && i + 1 < argc ? argv[i + 1]
                                                                          : NULL;
        if (v != NULL && (strncmp(v, "umvc2://", 8) == 0 || strncmp(v, "umvsc2://", 9) == 0)) {
            return 1;
        }
    }
    return 0;
}
#endif

/* a command line holds an option starting with the prefix (--name or --name=value) */
static int has_arg_prefix(int argc, char** argv, const char* prefix) {
    int i;
    for (i = 1; i < argc; i++) {
        if (strncmp(argv[i], prefix, strlen(prefix)) == 0) {
            return 1;
        }
    }
    return 0;
}

static void shutdown_front(void) {
    game_stop_reading();
    training_dummy_shutdown();
    net_ui_shutdown();
    save_window();
    sdl_save_flush();
    snd_close();
    sdl_audio_close();
    host_stub_report();
    if (gpu || glr) {
        close_renderer();
    }
    SDL_Quit();
}

int main(int argc, char** argv) {
    int quit = 0;
    int exit_rc = 0;
    long frames_left = getenv("MVC2_FRAMES") ? atol(getenv("MVC2_FRAMES")) : -1;

    /* the fork's mvc2.log (and mvc2.old.log, the one before it) is opened by the first line of any run, a test run's
       too: host_log in naomi_board.c. log = off is read before that line: no file, and the old ones left as they are */
    config_read();
    if (config_log_off()) {
        host_log_off();
    }
    if (uri_ipc_try_forward_cli(argc, argv)) {
        return 0;
    }

    if (frames_left < 0 && (has_arg(argc, argv, "--synctest") || getenv("MVC2_SYNCTEST") != NULL)) {
        frames_left = 1500;
    }

    test_run = frames_left >= 0 || getenv("MVC2_HEADLESS") != NULL || has_arg(argc, argv, "--headless") ||
               has_arg(argc, argv, "--savestate-check") || has_arg(argc, argv, "--patch-check") ||
               has_arg(argc, argv, "--training-check") || has_arg(argc, argv, "--dummy-check") ||
               has_arg_prefix(argc, argv, "--measure-movelist") ||
               has_arg(argc, argv, "--movelist-check") || has_arg(argc, argv, "--display-check") ||
               has_arg(argc, argv, "--input-check") ||
               has_arg(argc, argv, "--replay-verify") || has_arg(argc, argv, "--takeover-test") ||
               has_arg(argc, argv, "--ui-smoke-test") ||
               has_arg(argc, argv, "--synctest") || getenv("MVC2_SYNCTEST") != NULL;
#ifdef MVC2_NETPLAY
    /* upstream's netplay takes --host, --join PEER, --net off and mvc2://join/CODE out of argv; a --join that names
       the mod's own link (umvc2:// or umvsc2://, GGPO's) stays in argv for uri_ipc.c and net_ui.c */
    if (!mod_join_arg(argc, argv)) {
        net_ui = net_args(&argc, argv) && frames_left < 0;
    }
    net_fixed = getenv("MVC2_NET_FIXED") != NULL ? atoi(getenv("MVC2_NET_FIXED")) : 0;
    if (getenv("MVC2_NET_STALL") != NULL) {
        sscanf(getenv("MVC2_NET_STALL"), "%d,%d", &stall_every, &stall_ms);
    }
#endif
#ifdef _WIN32
    console_read = console_start();
#endif
    {
        time_t now = time(NULL);
        char when[40];
        strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", localtime(&now));
        host_log("log: %s started %s", argv[0], when);
    }
    diag_start(!test_run);      /* a test run's own loops make no turns: no watchdog for them */
    hunting = test_run && hunt_init(0);

    if (!naomi_map_ram()) {
        char text[100];
        snprintf(text, sizeof text, "Could not map the game's main RAM at %08X.", NAOMI_RAM_BASE);
        stop_box(text);
        return 1;
    }
    host_divzero_install();
    SDL_SetLogOutputFunction(sdl_said, NULL);
#ifdef MVC2_SDL3
    if (test_run && !test_window_front()) {     /* a test run's window never takes focus, unless asked in front */
        SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, "0");
        SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_RAISED, "0");
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | (test_run ? 0 : SDL_INIT_GAMEPAD))) {
#else
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | (test_run ? 0 : SDL_INIT_GAMECONTROLLER)) != 0) {
#endif
        char text[300];
        snprintf(text, sizeof text, "SDL_Init: %s", SDL_GetError());
        stop_box(text);
        return 1;
    }
#ifdef _WIN32
    if (config_get("console") != NULL && strcmp(config_get("console"), "yes") == 0) {
        console_open();     /* closed with the game: a stop still shows its box */
    }
#endif
    if (!pick_game(argc, argv) && !missing_screen(argc, argv)) {
        return 1;
    }
    rd_quality(config_get("render"));   /* MVC2_RDQUALITY overrides it */
    pace_init();
#ifdef MVC2_SDL3
    view_settings();
#endif
    input_init();
    if (window == NULL && !open_window()) {
        char text[300];
        snprintf(text, sizeof text, "No window: %s", SDL_GetError());
        stop_box(text);
        return 1;
    }
    if (!test_run || getenv("MVC2_FL_AUDIO")) {
        sdl_audio_open();
    }
    host_keep_start();
    frame_log_path = getenv("MVC2_FRAMELOG");
    {
        const char* nohash = getenv("MVC2_FRAMELOG_NOHASH");
        frame_log_hashes = frame_log_path != NULL && (nohash == NULL || atoi(nohash) == 0);
    }
    host_picture_invalidate = invalidate_picture;
    host_restart_hook = sdl_restart_hook;
    training_set_slot_picture_hooks(capture_training_slot, load_training_picture);
    if (!test_run || has_arg(argc, argv, "--register-uri")) {
        uri_ipc_register_protocol();
    }
    uri_ipc_listen_start();
    net_ui_init();
    rd_begin_frame();
    if (test_run) {
        renderer_press();
    }
    if (cli_get_opt("patch") != NULL) {
        if (!patch_dll_activate(cli_get_opt("patch"))) {
            uri_ipc_listen_stop();
            shutdown_front();
            return 1;
        }
    }
    state_test_on();
#ifdef MVC2_NETPLAY
    if (!net_connect(window, net_ui)) {
        if (!net_ui || net_quit_asked()) {
            return 1;
        }
        net_relaunch(NULL, NULL);   /* given up, or refused: back to the game */
        if (gpu || glr) {
            close_renderer();
        }
        SDL_Quit();
        net_relaunch_go(argv);
        return 0;
    }
#endif
    if (!start_game()) {
        not_started();
        uri_ipc_listen_stop();
        shutdown_front();
        return 1;
    }
    if (cli_get_opt("training-char") != NULL || cli_has_flag("training-char")) {
        training_start_on_char(cli_get_opt("training-char"));  /* --training's boot, then the teams picked: XX on point */
    } else if (cli_has_flag("training")) {
        const HOST_PROGRAM* prog = board_program();
        if (prog == NULL || prog->training == NULL) {
            host_log("training: direct launch failed");
        } else if (!training_boot_direct()) {
            host_log("training: direct launch failed");
        }
    }
    if (cli_has_flag("savestate-check") || getenv("MVC2_SAVESTATE_TEST") != NULL) {
        int test_rc = savestate_run_self_test();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("patch-check")) {
        int test_rc = patch_dll_run_self_test();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("training-check")) {
        int test_rc = training_run_check_cli();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("dummy-check")) {
        int test_rc = training_dummy_run_check_cli();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_get_opt("measure-movelist") != NULL) {
        /* both --measure-movelist <jobs> <out> and --measure-movelist=<jobs> --measure-out=<out> */
        const char* out_path = cli_get_opt("measure-out") != NULL ? cli_get_opt("measure-out") : cli_get_opt_n("measure-movelist", 1);
        int test_rc = training_measure_run_cli(cli_get_opt("measure-movelist"), out_path);
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("vs-names-check")) {
        int test_rc = vs_names_run_check_cli();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("versus-rec-check")) {
        int test_rc = versus_rec_run_check_cli();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("netplay-match-check")) {
        int test_rc = net_match_check_cli();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("replay-chapter-check")) {
        int test_rc = replay_run_chapter_check_cli();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("text-check")) {
        int test_rc = menu_text_run_check_cli();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("display-check")) {
        int test_rc = training_displays_run_check_cli();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("movelist-check")) {
        int test_rc = training_movelist_run_check_cli();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("replay-store-check")) {
        int test_rc = replay_store_run_check_cli();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("replay-sets-check")) {
        int test_rc = replay_run_sets_check_cli();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("input-check")) {
        int test_rc = input_run_check_cli();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_get_opt("replay-verify") != NULL) {
        int test_rc = replay_run_verify_cli(cli_get_opt("replay-verify"));
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_get_opt("takeover-test") != NULL) {
        int test_rc = replay_run_takeover_test_cli(cli_get_opt("takeover-test"));
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    if (cli_has_flag("ui-smoke-test")) {
        int test_rc = net_ui_run_smoke_test();
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    {
        int gg_rc = ggpo_glue_init_from_cli();
        if (gg_rc < 0) {
            uri_ipc_listen_stop();
            shutdown_front();
            return 1;
        }
    }
    if (!ggpo_glue_is_active() && cli_get_opt("host-p2p") != NULL) {
        const char* hp = cli_get_opt("host-p2p");
        const char* seed_opt = cli_get_opt("match-seed");
        const char* delay_opt = cli_get_opt("delay");
        uint16_t port = hp[0] ? (uint16_t)atoi(hp) : 27111u;
        uint32_t seed = seed_opt ? (uint32_t)strtoul(seed_opt, NULL, 0) : 0u;
        int delay = delay_opt ? atoi(delay_opt) : 1;
        if (!net_ui_start_serverless_p2p_host(port, seed, delay)) {
            uri_ipc_listen_stop();
            shutdown_front();
            return 1;
        }
    }
    if (!ggpo_glue_is_active() && cli_get_opt("record") != NULL && test_run) {
        const char* seed_opt = cli_get_opt("seed");
        uint32_t seed = seed_opt ? (uint32_t)strtoul(seed_opt, NULL, 0) : 0x12345678u;
        int test_rc = replay_run_record_cli(cli_get_opt("record"), frames_left > 0 ? (int)frames_left : 900, seed);
        uri_ipc_listen_stop();
        shutdown_front();
        return test_rc;
    }
    pb_set_progress(play_progress);
    if (!ggpo_glue_is_active() && cli_get_opt("replay") != NULL) {
        if (!replay_session_open(cli_get_opt("replay"))) {
            uri_ipc_listen_stop();
            shutdown_front();
            return 1;
        }
    }
#ifdef MVC2_NETPLAY
    if (net_link()[0] != 0 && !test_run) {
        menu_open_join(net_link());     /* a mvc2://join/CODE link: the player chooses to join */
    }
#endif
#ifdef MVC2_OSC
    osc_init();
#endif
    while (!quit) {
        SDL_Event e;
        char uri_buf[1024];
        diag_turn();
        diag_at(DIAG_EVENTS);
        if (diag_turns == 600 && getenv("MVC2_DIAG_TEST") != NULL) {
            /* the log's crash and stall notes, tried: crash or stall */
            if (strcmp(getenv("MVC2_DIAG_TEST"), "crash") == 0) {
                volatile int* volatile nowhere = NULL;
                *nowhere = 1;
            } else {
                SDL_Delay(7000);
            }
        }
        net_ui_tick();
        if (uri_ipc_poll(uri_buf, sizeof uri_buf)) {
            host_log("URI_IPC RECEIVED uri=%s", uri_buf);
            net_ui_handle_join_uri(uri_buf);
        }
        reload_poll(test_open);
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_RENDER_DEVICE_RESET || e.type == SDL_EVENT_RENDER_TARGETS_RESET) {
                hud_shown_ok = 0;     /* the HUD textures' pixels may be lost: the next HUD is uploaded whole */
#ifdef MVC2_SDL3
                hud_gshown_ok = 0, hud_gtex_gpu = NULL;
#endif
            }
            if (test_run) {
                quit |= e.type == SDL_EVENT_QUIT;
                continue;
            }
            sdl_audio_event(&e);
            input_event(&e);
            if (window_key(&e)) {
                continue;
            }
            if (test_open && e.type != SDL_EVENT_QUIT) {
                int r = test_mode_keys(test_key(&e));
                if (r != TM_OPEN) {
                    test_open = 0;
                    restart_req = r == TM_RESTART;
                }
                continue;
            }
#ifdef MVC2_NETPLAY
            /* netplay: no menus, test mode or switch, which would stop this side's game */
            if (net_on() && e.type == SDL_EVENT_KEY_DOWN && (key_sym(&e) == SDLK_F2 || key_sym(&e) == SDLK_F9)) {
                continue;
            }
#endif
            if (!menu_active() && pause_key(&e)) {
                pause_ask();
                continue;
            }
            if (vs_names_wants_text() && !menu_active() && !net_ui_is_open()) {
                /* a name box: the text typed, ENTER keeps, ESC closes unchanged, BACKSPACE deletes */
                SDL_Keycode k = e.type == SDL_EVENT_KEY_DOWN ? key_sym(&e) : 0;
                if (e.type == SDL_EVENT_TEXT_INPUT) {
                    vs_names_text(e.text.text);
                    continue;
                }
                if ((k == SDLK_RETURN || k == SDLK_KP_ENTER) && !e.key.repeat) {
                    vs_names_key(VS_NAMES_KEY_OK);
                    continue;
                }
                if (k == SDLK_ESCAPE && !e.key.repeat) {
                    vs_names_key(VS_NAMES_KEY_CANCEL);
                    continue;
                }
                if (k == SDLK_BACKSPACE) {
                    vs_names_key(VS_NAMES_KEY_DEL);
                    continue;
                }
            }
            if (!menu_active() && !net_ui_is_open() && e.type == SDL_EVENT_KEY_DOWN &&
                training_movelist_key(key_scancode(&e), key_ctrl(&e), e.key.repeat)) {
                continue;
            }
            if (!menu_active() && !net_ui_is_open() && e.type == SDL_EVENT_KEY_DOWN &&
                training_displays_key(key_scancode(&e), key_ctrl(&e), e.key.repeat)) {
                continue;
            }
            if (!replay_session_is_active() && !netplay_session_active() &&
                !menu_active() && !net_ui_is_open() && e.type == SDL_EVENT_KEY_DOWN &&
                training_dummy_key(key_scancode(&e), key_ctrl(&e), e.key.repeat)) {
                continue;
            }
            if (!menu_active() && !net_ui_is_open() && e.type == SDL_EVENT_KEY_DOWN &&
                !key_ctrl(&e) && (!e.key.repeat || key_scancode(&e) == SDL_SCANCODE_PERIOD)) {
                int tk = training_key(key_scancode(&e), input.player[0]);
                if (tk != TR_KEY_NONE) {
                    continue;
                }
            }
            if (e.type == SDL_EVENT_KEY_DOWN && key_scancode(&e) == SDL_SCANCODE_F2 && !e.key.repeat &&
                !menu_active() && strstr(game_title(), "Dreamcast") == NULL) {
                test_mode_open("ENTER", "ESC");
                test_open = 1;
                continue;
            }
            if (menu_active() && menu_event(&e)) {
                continue;
            }
#ifdef MVC2_NETPLAY
            /* upstream's netplay: no menu while it plays, which would stop this side's game */
            if (net_ui_event(&e) || (!net_on() && menu_event(&e))) {
#else
            if (net_ui_event(&e) || menu_event(&e)) {
#endif
                continue;
            }
            if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_DOWN && key_sym(&e) == SDLK_ESCAPE)) {
#ifdef MVC2_NETPLAY
                if (e.type != SDL_EVENT_QUIT && net_ui && net_play()) {
                    net_relaunch(NULL, NULL);   /* leaves the session for the game */
                }
#endif
                quit = 1;
            }
            if (e.type == SDL_EVENT_KEY_DOWN && key_sym(&e) == SDLK_F9 && !e.key.repeat) {
                switch_req = 1;
            }
        }
        {
            /* the text fields take typed text (and the IME's) while one is open */
            static int text_on;
            int want = !menu_active() && (net_ui_wants_text() || (!net_ui_is_open() && vs_names_wants_text()));
            if (want != text_on) {
                text_on = want;
                if (want) {
                    SDL_StartTextInput(window);
                } else {
                    SDL_StopTextInput(window);
                }
            }
        }
        if (test_run && menu_active()) {
            training_inject_keys(presented);
        }
        switch (menu_take_ask()) {
        case MENU_ASK_TEST:
            test_mode_open("ENTER", "ESC");
            test_open = 1;
            break;
        case MENU_ASK_RESTART:
            restart_req = 1;
            paused = 0;
            break;
        }
        if (test_open) {
            diag_idle();
            present_test();
            continue;
        }
        if (pause_req) {
            pause_req = 0;
            pause_ask();
        }
        if (paused && test_run && ++pause_turns > (getenv("MVC2_PAUSE_TURNS") ? atoi(getenv("MVC2_PAUSE_TURNS")) : 60)) {
            pause_ask();
        }
        sdl_audio_turn(menu_active() || paused);
        if (menu_active() || paused) {
            diag_idle();
        }
        if (menu_active()) {
            present_menu();
            if (frames_left > 0 && --frames_left == 0) {
                quit = 1;
            }
            continue;
        }
        if (net_ui_is_open()) {
            present_net_ui();
            if (frames_left > 0 && --frames_left == 0) {
                quit = 1;
            }
            continue;
        }
        if (paused) {
            present_paused();
            if (frames_left > 0 && --frames_left == 0) {
                quit = 1;
            }
            continue;
        }
        training_tick();
        if (test_run) {
            training_inject_keys(presented);
        }
        read_input();
        training_filter_input(&input);
        if (switch_req || restart_req) {
            int other = switch_req;
            switch_req = restart_req = 0;
            versus_rec_stop();
            sdl_save_flush();       /* the GPU stops and starts again in sdl_restart_hook, through host_restart */
            if (other ? !switch_game() : (host_restart(), !start_game())) {
                not_started();
                quit = 1;
                continue;
            }
            diag_idle();
            SDL_SetWindowTitle(window, window_title());
            rd_begin_frame();
        }
#ifdef MVC2_NETPLAY
        if (net_on()) {
            int shown;
            diag_at(DIAG_NETPLAY);
            if (net_fixed) {
                double s = net_step();
                s = holds_only() && s < 0 ? 0 : s;
                net_debt = s != 0 ? net_debt + s : 0;
            }
            if (net_fixed && net_debt >= 1) {
                net_debt -= 1;
                net_held++;
                pace();     /* a frame left out, as a front at a fixed rate does */
                net_keep_presses(&input);
                continue;
            }
            if (net_fixed && net_debt <= -1) {
                net_debt += 1;
                net_extra++;
                pace_skip = 1;  /* and one more run, not shown */
                if (net_frame(&input, test_run)) {
                    sdl_audio_frame();
                }
                pace_skip = 0;
            }
            if (stall_every > 0 && ++net_frames % stall_every == 0) {
                SDL_Delay((Uint32)stall_ms);
            }
            shown = net_frame(&input, test_run);
            if (shown) {
                sdl_audio_frame();
            } else {
                /* waiting on the other side: the schedule stays, so that the frames the wait cost are made up,
                   unless the wait is a held frame */
                if (holds_only() || net_wait_holds()) {
                    pace();
                } else {
                    net_poll();
                    SDL_Delay(1);
                }
            }
            pace_slow = net_fixed ? 0 : net_pace();
            if (net_over()) {
                if (!test_run) {
                    net_said(net_over_text(), net_ui);
                    if (net_ui && !net_quit_asked()) {
                        net_relaunch(NULL, NULL);
                    }
                }
                quit = 1;
            }
            if (!shown) {
                continue;
            }
        } else
#endif
        {
            Uint64 start = SDL_GetPerformanceCounter(), presenting = present_ticks;
            diag_at(DIAG_GAME);
            if (ggpo_glue_is_active()) {
                if (!ggpo_glue_step_frame(input.player[0], input.player[1])) {
                    quit = 1;
                } else {
                    char net_msg[96];
                    if (ggpo_glue_take_menu_return(net_msg, sizeof net_msg)) {
                        /* a netplay series from the netplay screen ended: the game starts again normally and the
                           screen opens, with why */
                        replay_boot_normal_menu();
                        net_ui_return_from_match(net_msg);
                    }
                }
            } else if (replay_session_is_active()) {
                /* headless, the step already ran the sound silently */
                pb_hold_pad(input.player[0] | input.player[1]);     /* Left or Right held: rewind or forward */
                replay_session_step_frame(net_pack_input(input.player[0]), net_pack_input(input.player[1]));
                if (!pb_ran()) {
                    present_still();        /* paused, or a slow tick: the frame again, at the display's pace */
                } else {
                    if (!host_is_headless() && !pb_sound_done()) {
                        sdl_audio_frame();
                    }
                }
            } else {
                training_run_pending_reset();
                if (training_gate_frame()) {
                    training_dummy_tick();
                    training_dummy_apply_p2_input(&input);
                    versus_rec_before_frame();      /* a local versus match from the menu: one replay per match */
                    state_test_before(&input, hunt_poked);
                    hunt_poked = 0;
                    naomi_run_frame();
                    state_test_after(&input);
                    versus_rec_after_frame();
                    diag_at(DIAG_SOUND);
                    if (host_is_headless() || training_slow()) {
                        sdl_audio_step_silent();
                    } else {
                        sdl_audio_frame();
                    }
                } else {
                    present_still();
                }
            }
            game_ticks += SDL_GetPerformanceCounter() - start - (present_ticks - presenting);
            if (frame_log_path != NULL) {
                static FILE* f;
                static uint32_t last_hash;
                double ms = 1000.0 / (double)SDL_GetPerformanceFrequency();
                if (f == NULL) {
                    f = fopen(frame_log_path, "w");
                    fprintf(f, "frame game_ms draw_ms gd_ms gd_kb sync req open tex_calls conv conv_ms same hash wall_ms gl_up gl_kb present_ms present_cpu_ms open_ms\n");
                }
                fprintf(f, "%u %.3f %.3f %.3f %u %u %u %u %u %u %.3f %d %08X %.3f %d %u %.3f %.3f %.3f\n", presented,
                        (double)(SDL_GetPerformanceCounter() - start - (present_ticks - presenting)) * ms,
                        (double)fl_draw * ms, fl.gd_ns / 1e6, fl.gd_bytes >> 10, fl.gd_sync, fl.gd_req, fl.gd_open,
                        fl.tex_calls, fl.tex_conv, fl.conv_ns / 1e6, frame_log_hashes && fl_hash == last_hash, fl_hash,
                        (double)SDL_GetPerformanceCounter() * ms,
                        gl_uploads(), gl_upload_kb(), fl_present_ms, fl_present_cpu_ms, fl.open_ns / 1e6);
                fl_present_ms = fl_present_cpu_ms = 0.0;
                last_hash = fl_hash;
                memset(&fl, 0, sizeof fl);
            }
        }
#ifdef MVC2_OSC
        osc_update();
#endif
        {
            static uint32_t p2p_wait_start = 0;
            if (frames_left > 0 && net_ui_is_p2p_hosting()) {
                if (p2p_wait_start == 0) {
                    p2p_wait_start = (uint32_t)SDL_GetTicks();
                } else if ((uint32_t)SDL_GetTicks() - p2p_wait_start > 20000u) {
                    host_log("serverless p2p host wait timed out after 20s");
                    quit = 1;
                    exit_rc = 1;
                }
            } else {
                p2p_wait_start = 0;
                if (frames_left > 0 && (!ggpo_glue_is_active() || ggpo_glue_is_synchronized()) && --frames_left == 0) {
                    quit = 1;
                }
            }
            if (hunt_done) {
                quit = 1;
            }
        }
    }
#ifdef MVC2_OSC
    osc_close();
#endif
#ifdef MVC2_NETPLAY
    net_report();
    if (net_fixed) {
        host_log("netplay: %d frames left out and %d run extra to keep in step (MVC2_NET_FIXED)", net_held, net_extra);
    }
#endif
    diag_at(DIAG_EXIT);
    host_log("exit: asked for, after %u frames shown", presented);
    diag_stop();
    if (nl_tex_collisions > 5) {
        host_log("tex: %u sources with one hash in all, told apart by their bytes", nl_tex_collisions);
    }
    state_test_report();
    if (ggpo_glue_is_active()) {
        ggpo_glue_finish_and_log();
        exit_rc = ggpo_glue_exit_code();
    }
    versus_rec_stop();
    replay_session_close();
    uri_ipc_listen_stop();
    shutdown_front();
#ifdef MVC2_NETPLAY
    net_relaunch_go(argv);
#endif
    return exit_rc;
}
