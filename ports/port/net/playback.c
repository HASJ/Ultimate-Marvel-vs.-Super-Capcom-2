/*
 * playback.c  The playback engine of the match replay viewer
 *
 * The log is a PB_LOG: per-frame input words and hash checks. A step runs a frame and takes the recorder's periodic
 * check if one falls on the new frame. A keyframe remembers the next check, so a seek
 * loads the keyframe before the target and runs the frames in between with drawing off. The keyframes are taken as the
 * frames first run, whether played, held forward or sought past, so a seek ahead of the furthest one runs from it.
 *
 * The rate plays slow motion: one frame every few ticks. A held direction plays forward or rewinds at 1x to 5x, running
 * several frames a tick (drawing only the last); away from 1x forward the sound is stepped silently. A rewind seeks
 * back each tick; the frames it lands on come from the dense snapshots: when it enters a
 * keyframe interval, the run from its keyframe to the target saves one every few frames, and the later targets, all
 * before that one, start from the nearest of them.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

#include "playback.h"
#include "naomi_host.h"
#include "naomi_input.h"
#include "rd.h"
#include "savestate.h"
#include "sdl_front.h"

extern void sdl_audio_notify_rollback(void);
extern void sdl_audio_step_silent(void);

typedef struct KEY {
    SAVESTATE* st;
    uint32_t chk_next;      /* the checks compared */
} KEY;

static struct {
    int active;
    const PB_SOURCE* src;
    PB_LOG log;
    KEY* keys;
    uint32_t key_count;
    uint32_t interval;
    uint32_t cur, chk_next;
    uint32_t mismatches;
    int paused, step_once;
    int take_on, take_slot;
    int32_t take_mark;      /* -1 until a takeover saves its checkpoint */
    SAVESTATE* take_cp;
    double last_seek_ms;
    int rate, accum;        /* percent of normal speed (10 to 100); the ticks' share of a frame, in percent */
    int hold_dir, hold_rate;    /* a held direction: -1 rewinds, 1 plays forward, at hold_rate percent */
    int sound_done, ran;
} E;

/* the dense snapshots of one keyframe interval, in frame order */
static struct {
    SAVESTATE* st[PB_DENSE_MAX];
    KEY at[PB_DENSE_MAX];       /* the checks when each was taken (.st unused) */
    uint32_t frame[PB_DENSE_MAX];
    uint32_t n;
    int32_t block;              /* the keyframe they start from, or -1 */
} D = { .block = -1 };

static const int rates[] = { 10, 25, 50, 100 };
#define RATE_N ((int)(sizeof rates / sizeof rates[0]))

static uint32_t max_keys = PB_MAX_KEYFRAMES;
static PB_PROGRESS seek_progress;

void pb_set_progress(PB_PROGRESS progress) {
    seek_progress = progress;
}

static double now_ms(void) {
    return (double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency();
}

/* address space in use, in MB: the snapshot pool does not count the buffers every snapshot also allocates */
static double used_mb(void) {
#ifdef _WIN32
    MEMORYSTATUSEX m;
    memset(&m, 0, sizeof m);
    m.dwLength = sizeof m;
    if (GlobalMemoryStatusEx(&m)) {
        return (double)(m.ullTotalVirtual - m.ullAvailVirtual) / 1048576.0;
    }
#endif
    return 0.0;
}

void pb_log_free(PB_LOG* log) {
    if (log == NULL) {
        return;
    }
    free(log->p1);
    free(log->p2);
    free(log->checks);
    memset(log, 0, sizeof *log);
}

void pb_set_max_keyframes(uint32_t n) {
    max_keys = n != 0 ? n : PB_MAX_KEYFRAMES;
}

uint32_t pb_interval_for(uint32_t frames, uint32_t min_interval) {
    uint32_t iv = (frames + max_keys - 1u) / max_keys;
    if (min_interval == 0) {
        min_interval = 1;
    }
    return iv > min_interval ? iv : min_interval;
}

static void verify(uint32_t frame) {
    const PB_CHECK* c;
    uint64_t h;

    if (E.chk_next >= E.log.check_count) {
        return;
    }
    c = &E.log.checks[E.chk_next];
    h = E.src->hash();
    if (c->frame != frame || c->hash != h) {
        if (E.mismatches++ == 0) {
            if (E.src->on_desync != NULL) {
                E.src->on_desync(frame);
            }
        }
        host_log("%s DESYNC at frame=%u: got %016llX != expected %016llX (check for frame %u)", E.src->tag, frame,
                 (unsigned long long)h, (unsigned long long)c->hash, c->frame);
    }
    if (c->frame == frame) {
        E.chk_next++;
    }
}

static void ensure_key(uint32_t idx) {
    if (idx >= E.key_count || E.keys[idx].st != NULL) {
        return;
    }
    E.keys[idx].st = savestate_alloc();
    if (E.keys[idx].st == NULL || !savestate_save(E.keys[idx].st)) {
        savestate_free(E.keys[idx].st);
        E.keys[idx].st = NULL;
        return;
    }
    E.keys[idx].chk_next = E.chk_next;
}

static void step_frame(int silent_audio) {
    HOST_INPUT in;
    memset(&in, 0, sizeof in);
    in.player[0] = E.log.p1[E.cur];
    in.player[1] = E.log.p2[E.cur];
    host_set_input(&in);
    naomi_run_frame();
    if (silent_audio) {
        sdl_audio_step_silent();
    }
    E.cur++;
    if (E.src->check_interval > 0 && (E.cur % E.src->check_interval) == 0) {
        verify(E.cur);
    }
    if ((E.cur % E.interval) == 0) {
        ensure_key(E.cur / E.interval);
    }
}

/* a frame with one side on the pad: no checks, no keyframes */
static void step_taken(uint32_t live_p1, uint32_t live_p2) {
    HOST_INPUT in;
    int logged = E.cur < E.log.frame_count;

    memset(&in, 0, sizeof in);
    in.player[0] = E.take_slot == 0 ? live_p1 : (logged ? E.log.p1[E.cur] : 0u);
    in.player[1] = E.take_slot == 1 ? live_p2 : (logged ? E.log.p2[E.cur] : 0u);
    host_set_input(&in);
    naomi_run_frame();
    if (host_is_headless()) {
        sdl_audio_step_silent();
    }
    E.cur++;
}

void pb_close(void) {
    uint32_t i;
    const PB_SOURCE* src = E.src;
    int was = E.active;

    for (i = 0; i < PB_DENSE_MAX; i++) {
        savestate_free(D.st[i]);
        D.st[i] = NULL;
    }
    D.n = 0;
    D.block = -1;
    if (E.keys != NULL) {
        for (i = 0; i < E.key_count; i++) {
            savestate_free(E.keys[i].st);
        }
    }
    free(E.keys);
    savestate_free(E.take_cp);
    pb_log_free(&E.log);
    memset(&E, 0, sizeof E);
    E.take_mark = -1;
    if (was && src != NULL && src->on_close != NULL) {
        src->on_close();
    }
}

int pb_open(PB_LOG* log, const PB_SOURCE* src) {
    int saved_discard = rd_discard;
    double t0 = now_ms(), used0 = used_mb();
    size_t pool0 = savestate_pool_bytes();

    pb_close();
    if (log == NULL || src == NULL || src->hash == NULL) {
        return 0;
    }
    E.log = *log;
    memset(log, 0, sizeof *log);    /* the engine owns it now */
    E.src = src;
    E.active = 1;
    E.take_mark = -1;
    E.rate = 100;
    E.interval = pb_interval_for(E.log.frame_count, src->min_interval);
    E.key_count = E.log.frame_count / E.interval + 1u;
    E.keys = (KEY*)calloc(E.key_count, sizeof(KEY));
    if (E.keys == NULL) {
        pb_close();
        return 0;
    }
    rd_discard = 1;
    ensure_key(0);
    rd_discard = saved_discard;
    if (pb_start() > 0) {
        int ok;
        rd_lead_in = 1;
        ok = pb_seek(pb_start());       /* opens at the fight */
        rd_lead_in = 0;
        if (!ok) {
            pb_close();
            return 0;
        }
    }
    E.last_seek_ms = 0.0;
    host_log("%s opened (frames=%u keyframes=%u every %u frames, %.0f ms, %.1f MB in the snapshot pool, %.1f "
             "MB of address space more than before)", src->tag, E.log.frame_count, pb_keyframes(),
             E.interval, now_ms() - t0, (double)(savestate_pool_bytes() - pool0) / 1048576.0, used_mb() - used0);
    return 1;
}

int pb_active(void) {
    return E.active;
}

const PB_SOURCE* pb_source(void) {
    return E.active ? E.src : NULL;
}

/* frames between dense snapshots: about PB_DENSE_MAX of them over an interval */
static uint32_t dense_spacing(void) {
    uint32_t sp = (E.interval + PB_DENSE_MAX) / (PB_DENSE_MAX + 1u);
    return sp > 0 ? sp : 1u;
}

static void dense_save(uint32_t base) {
    if (D.n >= PB_DENSE_MAX || (E.cur - base) % dense_spacing() != 0 || (D.n > 0 && D.frame[D.n - 1u] >= E.cur)) {
        return;
    }
    if (D.st[D.n] == NULL) {
        D.st[D.n] = savestate_alloc();
    }
    if (D.st[D.n] == NULL || !savestate_save(D.st[D.n])) {
        return;
    }
    D.frame[D.n] = E.cur;
    D.at[D.n].chk_next = E.chk_next;
    D.n++;
}

/* to target: from the keyframe before it, or from the nearest dense snapshot before it when they are of that
   keyframe's interval. With dense, the run saves that interval's dense snapshots on the way (starting them over when
   it is another interval's) */
static int seek_to(uint32_t target, int dense) {
    uint32_t k, base, j, from;
    int saved_discard = rd_discard, from_dense = 0, report;
    double t0;

    if (!E.active) {
        return 0;
    }
    if (target > E.log.frame_count) {
        target = E.log.frame_count;
    }
    E.take_on = 0;
    t0 = now_ms();
    k = target > 0 ? (target - 1u) / E.interval : 0u;
    while (k > 0 && E.keys[k].st == NULL) {
        k--;
    }
    if (E.keys[k].st == NULL) {
        return 0;
    }
    base = k * E.interval;
    if (D.block == (int32_t)k) {
        for (j = D.n; j-- > 0;) {
            if (D.frame[j] < target) {
                if (!savestate_load(D.st[j])) {
                    return 0;
                }
                E.cur = D.frame[j];
                E.chk_next = D.at[j].chk_next;
                from_dense = 1;
                break;
            }
        }
    } else if (dense) {
        D.block = (int32_t)k;
        D.n = 0;
    }
    if (!from_dense) {
        if (!savestate_load(E.keys[k].st)) {
            return 0;
        }
        E.cur = base;
        E.chk_next = E.keys[k].chk_next;
    }
    from = E.cur;
    report = seek_progress != NULL && target - from >= PB_PROGRESS_MIN;
    while (E.cur < target) {
        rd_discard = (E.cur + 1u == target) ? saved_discard : 1;
        step_frame(1);
        if (dense && E.cur < target) {
            dense_save(base);
        }
        if (report && (E.cur - from) % 300u == 0) {
            seek_progress(E.cur - from, target - from);
        }
    }
    rd_discard = saved_discard;
    sdl_audio_notify_rollback();
    E.last_seek_ms = now_ms() - t0;
    if (E.last_seek_ms > 1000.0) {
        host_log("%s slow seek to frame %u from keyframe %u: %.0f ms", E.src->tag, target, k, E.last_seek_ms);
    }
    return 1;
}

int pb_seek(uint32_t target) {
    return seek_to(target, 0);
}

/* frames forward at a rate other than 100%: every one silent, only the last drawn */
static void run_forward(uint32_t n) {
    int saved_discard = rd_discard;
    uint32_t i;

    for (i = 0; i < n && E.cur < E.log.frame_count; i++) {
        rd_discard = (i + 1u < n && E.cur + 1u < E.log.frame_count) ? 1 : saved_discard;
        step_frame(1);
    }
    rd_discard = saved_discard;
}

static int step(uint32_t live_p1, uint32_t live_p2);

int pb_step(uint32_t live_p1, uint32_t live_p2) {
    E.ran = step(live_p1, live_p2);
    return E.ran;
}

int pb_ran(void) {
    return E.ran;
}

const char* pb_state_label(void) {
    static char s[24];
    int r = E.hold_rate;

    if (E.active && E.hold_dir != 0) {
        snprintf(s, sizeof s, "%s %d%sX", E.hold_dir < 0 ? "REWIND" : "FORWARD", r / 100, r % 100 != 0 ? ".5" : "");
    } else if (!E.active || E.rate == 100) {
        snprintf(s, sizeof s, "%s", E.paused ? "PAUSED" : "PLAYING");
    } else {
        snprintf(s, sizeof s, "%s %d%%", E.paused ? "PAUSED" : "PLAYING", E.rate);
    }
    return s;
}

/* frames due this tick at a rate */
static uint32_t due(int rate) {
    uint32_t n;
    E.accum += rate;
    n = (uint32_t)(E.accum / 100);
    E.accum %= 100;
    return n;
}

static int step(uint32_t live_p1, uint32_t live_p2) {
    uint32_t n, start = pb_start();

    E.sound_done = 0;
    if (!E.active) {
        return 0;
    }
    if (E.take_on) {
        if (E.paused && !E.step_once) {
            return 0;
        }
        E.step_once = 0;
        step_taken(live_p1, live_p2);
        E.sound_done = host_is_headless();
        return 1;
    }
    if (E.hold_dir < 0) {       /* held back: a rewind, paused or not, that stops at the fight's start */
        n = due(E.hold_rate);
        if (n == 0 || E.cur <= start || !seek_to(E.cur > start + n ? E.cur - n : start, 1)) {
            return 0;
        }
        E.sound_done = 1;
        return 1;
    }
    if (E.hold_dir > 0) {       /* held forward: plays, paused or not, to the end */
        n = due(E.hold_rate);
        if (n == 0 || E.cur >= E.log.frame_count) {
            return 0;
        }
    } else {
        if (E.paused && !E.step_once) {
            return 0;
        }
        if (E.cur >= E.log.frame_count) {
            E.step_once = 0;
            E.paused = 1;
            return 0;
        }
        if (E.step_once) {      /* a frame step goes one frame forward, whatever the rate */
            E.step_once = 0;
            step_frame(host_is_headless());
            E.sound_done = host_is_headless();
            return 1;
        }
        if ((n = due(E.rate)) == 0) {
            return 0;
        }
    }
    if (n == 1 && (E.hold_dir > 0 ? E.hold_rate : E.rate) == 100) {
        step_frame(host_is_headless());     /* 1x forward: with its sound */
        E.sound_done = host_is_headless();
        return 1;
    }
    run_forward(n);
    E.sound_done = 1;
    return 1;
}

int pb_sound_done(void) {
    return E.sound_done;
}

void pb_set_rate(int pct) {
    E.rate = pct < rates[0] ? rates[0] : (pct > rates[RATE_N - 1] ? rates[RATE_N - 1] : pct);
    E.accum = 0;
}

int pb_rate(void) {
    return E.active ? E.rate : 100;
}

void pb_rate_step(int dir) {
    int i;

    if (dir > 0) {
        for (i = 0; i < RATE_N && rates[i] <= E.rate; i++) {
        }
        pb_set_rate(i < RATE_N ? rates[i] : rates[RATE_N - 1]);
    } else {
        for (i = RATE_N - 1; i >= 0 && rates[i] >= E.rate; i--) {
        }
        pb_set_rate(i >= 0 ? rates[i] : rates[0]);
    }
}

void pb_hold_pad(uint32_t pad) {
    int dir = 0, rate = 100;

    if (!E.active || E.take_on) {
        dir = 0;
    } else if ((pad & (JVS_LEFT | JVS_RIGHT)) == JVS_LEFT) {
        dir = -1;
    } else if ((pad & (JVS_LEFT | JVS_RIGHT)) == JVS_RIGHT) {
        dir = 1;
    }
    if (dir != 0) {
        switch (pad & (JVS_B1 | JVS_B2)) {
        case JVS_B1:
            rate = 150;
            break;
        case JVS_B2:
            rate = 300;
            break;
        case JVS_B1 | JVS_B2:
            rate = 500;
            break;
        default:
            break;
        }
    }
    if (dir != E.hold_dir || (dir != 0 && rate != E.hold_rate)) {
        E.hold_dir = dir;
        E.hold_rate = dir != 0 ? rate : 0;
        E.accum = 0;
    }
}

int pb_rewinding(void) {
    return E.active && E.hold_dir < 0;
}

int pb_step_back(void) {
    if (!E.active || E.cur <= pb_start()) {
        return 0;
    }
    E.paused = 1;
    return seek_to(E.cur - 1u, 1);
}

void pb_toggle_pause(void) {
    if (E.active) {
        E.paused = !E.paused;
    }
}

void pb_step_once(void) {
    if (E.active) {
        E.paused = 1;
        E.step_once = 1;
    }
}

int pb_paused(void) {
    return E.paused;
}

int pb_enter_takeover(int slot) {
    if (!E.active || (slot != 0 && slot != 1)) {
        return 0;
    }
    if (E.take_cp == NULL) {
        E.take_cp = savestate_alloc();
    }
    if (E.take_cp == NULL || !savestate_save(E.take_cp)) {
        return 0;
    }
    E.take_mark = (int32_t)E.cur;
    E.take_slot = slot;
    E.take_on = 1;
    E.paused = 0;
    host_log("%s takeover P%d at frame %u", E.src->tag, slot + 1, E.cur);
    return 1;
}

int pb_reset_takeover(void) {
    if (!E.active || E.take_mark < 0 || !savestate_load(E.take_cp)) {
        return 0;
    }
    sdl_audio_notify_rollback();
    E.cur = (uint32_t)E.take_mark;
    E.take_on = 1;
    E.paused = 0;
    return 1;
}

void pb_exit_takeover(void) {
    if (E.active && E.take_on) {
        pb_seek((uint32_t)E.take_mark);     /* the game is not where the log was: back to where it began */
    }
}

int pb_takeover(void) {
    return E.active && E.take_on ? E.take_slot : -1;
}

int32_t pb_takeover_mark(void) {
    return E.active ? E.take_mark : -1;
}

uint32_t pb_start(void) {
    if (!E.active) {
        return 0;
    }
    return E.log.lead_in < E.log.frame_count ? E.log.lead_in : E.log.frame_count;
}

int pb_seek_shown(uint32_t frame) {
    return pb_seek(frame > pb_start() ? frame : pb_start());
}

uint32_t pb_cur(void) {
    return E.cur;
}

uint32_t pb_frame_count(void) {
    return E.log.frame_count;
}

uint32_t pb_mismatches(void) {
    return E.mismatches;
}

uint32_t pb_keyframes(void) {
    uint32_t i, n = 0;
    for (i = 0; i < E.key_count; i++) {
        n += E.keys[i].st != NULL;
    }
    return n;
}

uint32_t pb_interval(void) {
    return E.interval;
}

double pb_last_seek_ms(void) {
    return E.last_seek_ms;
}
