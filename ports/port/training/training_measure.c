/*
 * training_measure.c  Part 5 headless frame-data measurement (--measure-movelist <jobs.txt> <out.txt>)
 *
 * Per character: boot canonical training once (P1 = character under test, P2 = Ryu, the reference defender), then for
 * every job run a hit pass (dummy guard off) and, for blockable moves, a block pass, reading startup / active /
 * recovery and the advantage from the Part 3 frame meter (frame_meter.c). The scripted dummy supplies P2's guard. The
 * team pick at the select is training_pick_teams (training_pick.c), which --training-char shares.
 *
 * Input:  MVC2MJOB 1   CHAR <hex> <name>  /  JOB <move_id> <sec> <input> <guard> <setup>
 * Output: MVC2MRES 1   RES <char> <move_id> <status> <st> <act> <act_hits> <rec> <hit> <blk> <note> <air> <down>
 * (tab separated; the magic lines, the field order, the setup tokens and the status of a refused setup are named in
 * training_measure_fmt.h, which tools/c/lib shares)
 *
 * The harness is four files over one state (TM_CTX, training_measure_int.h): this one holds the frame step, the observation and
 * the passes; training_measure_input.c the input tokens; training_measure_setup.c the setup tokens; training_measure_io.c the
 * job and results files.
 */

#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frame_meter.h"
#include "../env/host_env.h"
#include "naomi_host.h"
#include "naomi_input.h"
#include "patch_dll.h"
#include "rd.h"
#include "replay.h"
#include "sdl_front.h"
#include "training.h"
#include "training_dummy.h"
#include "training_measure.h"
#include "training_measure_fmt.h"
#include "training_measure_int.h"
#include "training_persist.h"
#include "training_pick.h"

extern void sdl_audio_step_silent(void);
extern void sdl_audio_notify_rollback(void);
extern void host_present_count_reset(void); /* ports/port/sdl/main_sdl.c: the next frame drawn is number 1 again */

/* One run's state (training_measure_int.h): the harness runs once per process, and its files share this. */
TM_CTX g_tm = TM_CTX_INIT;

FILE* tm_trace_out(void) {
    return g_tm.trace_f != NULL ? g_tm.trace_f : stderr;
}

void tm_log_fail(const char* what, const char* why) {
    host_log("MEASURE_MOVELIST FAIL %s: %s", what, why);
    fprintf(stderr, "MEASURE_MOVELIST FAIL %s: %s\n", what, why);
    fflush(stderr);
}

/* A list the patch parses (the watch's, the effect trace's): handed over as text at the start of every job (the patch may be loaded
   again at a character's boot); the items it refuses come back as lines, one WATCHERR / EFERR line each in the results file and in
   mvc2.log, once per run. Returns how many items the patch took. */
static int tm_list_arm(const char* spec, int kind, int* errs_done, const char* tag) {
    char err[MVC2_TR_WATCH_ERR];
    int n;

    if (spec == NULL || spec[0] == 0 || g_tm.api == NULL || g_tm.api->set_char_state == NULL) {
        return 0;
    }
    err[0] = 0;
    n = g_tm.api->set_char_state(0, kind, (int)(intptr_t)spec, (int)(intptr_t)err);
    if (!*errs_done) {
        char* line = err;
        *errs_done = 1;
        while (*line != 0) {
            char* nl = strchr(line, '\n');
            if (nl != NULL) {
                *nl = 0;
            }
            if (g_tm.out_f != NULL) {
                fprintf(g_tm.out_f, "%s %s\n", tag, line);
                fflush(g_tm.out_f);
            }
            host_log("%s %s", tag, line);
            if (nl == NULL) {
                break;
            }
            line = nl + 1;
        }
    }
    return n;
}

static void tm_watch_arm(void) {
    g_tm.watch_on = tm_list_arm(g_tm.watch_spec, MVC2_CS_WATCH_SET, &g_tm.watch_errs_done, "WATCHERR") > 0;
}

/* the " <who>.<field>=<value>" items of the watch for this tick, "" when there is no watch */
static const char* tm_watch_text(void) {
    static char buf[MVC2_TR_WATCH_LINE];
    int a, b;

    buf[0] = 0;
    if (!g_tm.watch_on || g_tm.api == NULL || g_tm.api->get_char_state == NULL) {
        return buf;
    }
    a = (int)(intptr_t)buf; /* in: the buffer and its size; the patch writes the items into it */
    b = (int)sizeof buf;
    if (!g_tm.api->get_char_state(0, MVC2_CS_WATCH_LINE, &a, &b)) {
        buf[0] = 0;
    }
    return buf;
}

/* MVC2_MEASURE_EF: each probe tick prints one "E k=<tick> <fields>" line for each live work of the list's effects, and
   "E k=<tick> more=<n>" for those past 32. */
static void tm_ef_arm(void) {
    g_tm.ef_on = tm_list_arm(g_tm.ef_spec, MVC2_CS_EF_SET, &g_tm.ef_errs_done, "EFERR") > 0;
}

/* The k of this tick's trace lines (P1, P2, W, E), -1 when there are none: in a probe the ticks since its input began (probe_k, already
   counted for this tick, so its first line says 1), in a measuring pass the ticks it has run since its setup (pass_k, counted after the
   lines, so its first says 0). tm_tick reads it once and the lines it prints, tm_print_lines too, all say the same k. */
static int tm_trace_k(void) {
    return g_tm.probe_k >= 0 ? g_tm.probe_k : g_tm.pass_k;
}

/* prints the patch's text (lines cut by "\n", from get_char_state kind) each as "<head> k=<tick> <line>" */
static void tm_print_lines(const char* head, int kind) {
    static char buf[MVC2_TR_EF_LINES];
    int a, b;
    char* line;

    buf[0] = 0;
    a = (int)(intptr_t)buf;
    b = (int)sizeof buf;
    if (g_tm.api == NULL || g_tm.api->get_char_state == NULL || !g_tm.api->get_char_state(0, kind, &a, &b)) {
        return;
    }
    for (line = buf; *line != 0;) {
        char* nl = strchr(line, '\n');
        if (nl != NULL) {
            *nl = 0;
        }
        fprintf(tm_trace_out(), "%s k=%d %s\n", head, tm_trace_k(), line);
        if (nl == NULL) {
            break;
        }
        line = nl + 1;
    }
}

/* ---------------------------------------------------------------- stepping */

static void tm_observe(void) {
    MVC2_TR_FIGHTER* p1;
    const MVC2_TR_FIGHTER* p2;
    const MVC2_TR_DUMMY_FIGHTER* d2;
    int have_dummy_info;

    /* NULL on a patch whose snapshot is not the host's layout (patch_dll_activate) */
    g_tm.have_snap = g_tm.api->get_snapshot != NULL && g_tm.api->get_dummy_info != NULL && g_tm.api->get_snapshot(&g_tm.snap);
    if (!g_tm.have_snap) {
        return;
    }
    g_tm.p1_wn = g_tm.snap.sides[0].point_work_no < 6 ? g_tm.snap.sides[0].point_work_no : 0;
    g_tm.p2_wn = g_tm.snap.sides[1].point_work_no < 6 ? g_tm.snap.sides[1].point_work_no : 1;
    memset(&g_tm.di, 0, sizeof g_tm.di);
    have_dummy_info = g_tm.api->get_dummy_info(&g_tm.di);
    p1 = &g_tm.snap.fighters[g_tm.p1_wn];
    p2 = &g_tm.snap.fighters[g_tm.p2_wn];
    d2 = &g_tm.di.fighters[g_tm.p2_wn];
    /* A job can identify the hyper phase where the game's idle routine accepts fresh input
       while act_st is still N_SUPER. Measure the release in this private snapshot.
       An ordinary release is a tick on which that tick's presses already act (pl_stand_ret,
       src/pl_act.c:47-85). A handler that sets the phase and returns reads input from the next
       tick (enou_grow_end, src/s_pl14.c:2235-2249; drill_charge, src/s_pl1c.c:2547-2572), so the
       release falls on the first snapshot after the one on which the phase is first seen. The
       setup token control_entry marks a handler that runs the phase's routine in its entry tick
       (king_next, src/s_pl3a.c:1045-1050): the release then falls on the entry snapshot. Without
       the token, the game's own attack flag counts a shot that first appears on the entry snapshot
       as active. With the token the release clears the attack flag on the entry snapshot itself,
       so a box on that snapshot would not count. */
    g_tm.control_r2 = have_dummy_info ? (int)g_tm.di.fighters[g_tm.p1_wn].routine_2 : -1;
    if (g_tm.control_phase > 0 && have_dummy_info && p1->act_st == TM_ACT_SUPER) {
        int in_phase = g_tm.tr.control_seen || g_tm.di.fighters[g_tm.p1_wn].routine_2 == g_tm.control_phase;
        if (in_phase && !g_tm.snap.hyper_stop && !p1->in_hitstop && !p1->in_hitstun && !p1->in_blockstun &&
            (g_tm.tr.control_reached || g_tm.tr.control_seen || g_tm.control_entry)) {
            p1->actionable = 1;
            p1->is_attacking = 0;
            g_tm.tr.control_reached = 1;
        }
        if (in_phase) {
            g_tm.tr.control_seen = 1;
        }
    }
    fm_step(&g_tm.fm, &g_tm.snap);

    if (p1->act_st == TM_ACT_SUPER || g_tm.snap.hyper_stop) {
        g_tm.tr.saw_super = 1;
    }
    if (!p1->actionable && !g_tm.tr.busy_done) {
        g_tm.tr.busy_started = 1;
        g_tm.tr.busy_frames++;
    } else if (g_tm.tr.busy_started && g_tm.tr.busy_frames >= 2 && !g_tm.in_input) {
        g_tm.tr.busy_done = 1;
    } else {
        g_tm.tr.busy_started = 0;
        g_tm.tr.busy_frames = 0;
    }
    if (p1->act_st == 4 && g_tm.tr.p1_attacked && !g_tm.tr.land_seen) {
        g_tm.tr.land_seen = 1;
        g_tm.tr.land_air = g_tm.tr.anim_air;
        g_tm.tr.land_prev_atk = g_tm.tr.prev_atk;
        g_tm.tr.land_prev_box = g_tm.tr.prev_box;
    }
    g_tm.tr.prev_atk = p1->is_attacking;
    g_tm.tr.prev_box = p1->has_atck_box;
    if (p1->is_attacking) {
        if (p1->in_hitstop) {
            g_tm.tr.p1_hitstop = 1;
        }
        if (!g_tm.tr.p1_attacked || p1->anim_no != g_tm.tr.anim_prev) {
            /* an animation begins (the move, or a chained normal): the landing is the one that ends it, and it must have begun in the air */
            g_tm.tr.anim_air = TM_P1_DY(p1, p2) > TM_AIR_DY;
            g_tm.tr.land_seen = g_tm.tr.land_air = g_tm.tr.land_prev_atk = g_tm.tr.land_prev_box = 0;
        }
        if (!g_tm.tr.p1_attacked) {
            g_tm.tr.atck_first = p1->atck_no;
            g_tm.tr.anim_first = p1->anim_no;
            g_tm.tr.gap_first = p1->x > p2->x ? p1->x - p2->x : p2->x - p1->x;
            g_tm.tr.dy_first = TM_P1_DY(p1, p2);
            g_tm.tr.act_first = p1->act_st;
        }
        g_tm.tr.p1_attacked = 1;
        g_tm.tr.atk_frames++;
        if (p1->has_atck_box && g_tm.tr.first_box_idx == 0) {
            g_tm.tr.first_box_idx = g_tm.tr.atk_frames;
            g_tm.tr.first_box_hs = p1->in_hitstop && !g_tm.snap.hyper_stop;
            g_tm.tr.first_box_st = g_tm.tr.atk_frames - g_tm.tr.stop_frames;
        }
        if (p1->in_hitstop || g_tm.snap.hyper_stop) {
            g_tm.tr.stop_frames++;
        }
        if (!p1->in_hitstop && !g_tm.snap.hyper_stop) {
            g_tm.tr.move_frames++;
            if (p1->has_atck_box) {
                if (g_tm.tr.move_first_box == 0) {
                    g_tm.tr.move_first_box = g_tm.tr.move_frames;
                }
                g_tm.tr.move_last_box = g_tm.tr.move_frames;
                g_tm.tr.box_frames++;
            }
        }
        if (g_tm.tr.atk_frames > 1 && p1->anim_no != g_tm.tr.anim_prev) {
            g_tm.tr.anim_seg++;
            g_tm.tr.cur_clock = 0;
            g_tm.tr.cur_box = 0;
            g_tm.tr.cur_contact = 0;
        }
        g_tm.tr.anim_prev = p1->anim_no;
        if (!p1->in_hitstop && !g_tm.snap.hyper_stop) {
            g_tm.tr.cur_clock++;
        }
        if (p1->has_atck_box && g_tm.tr.cur_box == 0) {
            g_tm.tr.cur_box = g_tm.tr.cur_clock + ((p1->in_hitstop || g_tm.snap.hyper_stop) ? 1 : 0);
        }
        if (p1->in_hitstop && g_tm.tr.cur_box > 0) {
            g_tm.tr.cur_contact = 1;
        }
        if (g_tm.tr.anim_seg == 0) {
            g_tm.tr.light_box = g_tm.tr.cur_box > 0;
            g_tm.tr.light_contact = g_tm.tr.cur_contact;
        } else if (g_tm.tr.cur_box > 0) {
            g_tm.tr.chain_box = g_tm.tr.cur_box;
            g_tm.tr.chain_anim_contact = g_tm.tr.cur_contact;
            g_tm.tr.chain_air = g_tm.tr.anim_air;
        }
        if (p1->atck_no != g_tm.tr.atck_first) {
            g_tm.tr.chain_ok = 1;
        }
        if (g_tm.tr.atk_frames > 1 && p1->atck_no != g_tm.tr.seg_prev_ano) {
            g_tm.tr.seg_no++;
        }
        g_tm.tr.seg_prev_ano = p1->atck_no;
        if (p1->has_atck_box) {
            if (g_tm.tr.box_seg != g_tm.tr.seg_no) {
                g_tm.tr.box_seg = g_tm.tr.seg_no;
                g_tm.tr.chain_contact = 0;
            }
        }
        if ((p1->in_hitstop || (g_tm.air_dummy == 2 && p1->has_atck_box)) && g_tm.tr.box_seg == g_tm.tr.seg_no && g_tm.tr.seg_no > 0 && g_tm.tr.anim_seg > 0 && (!g_tm.tr.air_job || g_tm.tr.anim_air)) {
            /* an air job's chained press that came out on the ground (the light normal whiffed, P1 landed, the second press is a
               standing normal) is not a contact of the measured move. Nor is a later hit of the light normal itself: an attack
               number that changes inside the first press's animation (anim_seg == 0) is still the light normal, as in
               tm_chain_startup */
            g_tm.tr.chain_contact = 1;
        }
    }
    if (p2->in_hitstun) {
        /* The dummy snapshot preserves the landed no-ukemi reaction in reserved[0]. */
        unsigned reaction = d2->reserved[0] ? d2->reserved[0] : d2->dm_no;
        if (!g_tm.tr.p2_stun) {
            g_tm.tr.p2_air_hit = g_tm.hover_held;
        }
        g_tm.tr.p2_stun = 1;
        if (reaction < 64) {
            g_tm.tr.dm_mask |= 1ull << reaction;
        }
    }
    if (p2->in_blockstun) {
        g_tm.tr.p2_block = 1;
    }
    if (g_tm.tr.p2_stun) {
        if (d2->pl_stance == 2) {
            g_tm.tr.saw_air = 1;
        }
        if (d2->down_timer > 0) {
            g_tm.tr.saw_down = 1;
        }
    }
}

static void tm_shot_init(void) {
    const char* v = host_env_str("MVC2_MEASURE_SHOT");
    g_tm.shot_every = v != NULL ? atoi(v) : 0;
    if (v != NULL && strchr(v, ',') != NULL && atoi(strchr(v, ',') + 1) > 0) {
        g_tm.shot_limit = atoi(strchr(v, ',') + 1);
    }
    g_tm.shot_env_every = g_tm.shot_every;
    g_tm.shot_cap = g_tm.shot_limit;
    g_tm.shot_start = 0;
    g_tm.shot_count = g_tm.shot_next = g_tm.shot_in = g_tm.shot_exec = g_tm.shot_k = 0;
}

/* The shots of the job about to run (tm_measure_job): the setup's shot:<every>:<limit>[:<start>] or else the environment's
   (MVC2_MEASURE_SHOT=n[,limit]: every nth tick, at most `limit` in each job). A job's own: every nth tick, at most `limit` frames
   in this job, from the start tick on (a probe's tick, counted from the input's first as the SHOT lines count it; a special's tick in a
   job that is not a probe). Every job's frames are numbered from 1 (shot_count and the front end's count of frames drawn start again,
   host_present_count_reset): the game's screenshot (main_sdl.c shot_due) names a file by that count, so a job's shots are shot_1.bmp on
   whatever the jobs before it drew and write over their files of the same numbers; a warm-up job no longer needs shot:1:1 to leave the
   numbers to the next one. tm_f5_check has already refused a malformed token. A job's own shots need MVC2_SHOT to list their numbers,
   or they are drawn and not saved: that is an F5ERR line, not a silence. rd_discard goes back to 1 so that a job without shots draws
   nothing, whatever the job before left it at. */
static void tm_shot_job(const TM_JOB* job) {
    const char* p = tm_setup_has(job->setup, TM_TOK_SHOT) ? strstr(job->setup, TM_TOK_SHOT) : NULL;
    int every = 0, limit = 0, start = 0;

    g_tm.shot_job = job->move_id;
    g_tm.shot_every = g_tm.shot_env_every;
    g_tm.shot_cap = g_tm.shot_limit;
    g_tm.shot_start = 0;
    g_tm.shot_count = 0; /* a job's frames are numbered from 1: the front end's count of frames drawn (the file's number) starts again with it */
    host_present_count_reset();
    if (g_tm.sweep_quiet) {
        g_tm.shot_every = 0; /* a sweep's search pass draws nothing: the winning pass is run again with the job's shots (tm_sweep_job) */
        g_tm.shot_next = 0;
        rd_discard = 1;
        return;
    }
    while (p != NULL && p != job->setup && p[-1] != ',') {
        p = strstr(p + 1, TM_TOK_SHOT);
    }
    if (p != NULL && sscanf(p, TM_TOK_SHOT "%d:%d:%d", &every, &limit, &start) >= 2) {
        g_tm.shot_every = every;
        g_tm.shot_cap = g_tm.shot_count + limit;
        g_tm.shot_start = start > 0 ? start : 1; /* the job's own shots count from its first tick: 1, 1 + n, 1 + 2n ... */
        if (host_env_str("MVC2_SHOT") == NULL) {
            tm_f5_err(job, "shot: MVC2_SHOT is not set, the frames are drawn and not saved");
        }
    }
    g_tm.shot_next = 0;
    rd_discard = 1;
}

/* A probe's first input tick, drawn or not: the one tick tm_shot_observe does not decide, since it decides the tick after the one
   that ran. Before, this tick was drawn without being counted, so each probe job's files ran one past its SHOT lines. */
static void tm_shot_probe_first(void) {
    g_tm.shot_next = g_tm.shot_every > 0 && (g_tm.shot_start == 0 || g_tm.shot_start == 1) && g_tm.shot_count < g_tm.shot_cap;
    if (g_tm.shot_next) {
        g_tm.shot_count++;
        fprintf(tm_trace_out(), "SHOT %d probe_tick=1 job=%s\n", g_tm.shot_count, g_tm.shot_job);
    }
}

static void tm_shot_observe(void) {
    const MVC2_TR_FIGHTER* p1;
    if (g_tm.shot_every <= 0 || !g_tm.have_snap) {
        return;
    }
    p1 = &g_tm.snap.fighters[g_tm.p1_wn];
    if (g_tm.probe_k >= 0) {
        /* the tick after the one that ran is tick k + 2 (the tick numbers of the SHOT lines count from the input's first, 1) */
        g_tm.shot_next = (g_tm.shot_start > 0 ? g_tm.probe_k + 2 >= g_tm.shot_start && (g_tm.probe_k + 2 - g_tm.shot_start) % g_tm.shot_every == 0
                                              : g_tm.probe_k % g_tm.shot_every == 0) && g_tm.shot_count < g_tm.shot_cap;
        if (g_tm.shot_next) {
            g_tm.shot_count++;
            fprintf(tm_trace_out(), "SHOT %d probe_tick=%d job=%s\n", g_tm.shot_count, g_tm.probe_k + 2, g_tm.shot_job);
        }
        g_tm.probe_k++;
        return;
    }
    if (p1->act_st == 21) { /* N_SPECIAL */
        if (!g_tm.shot_in) {
            g_tm.shot_in = 1;
            g_tm.shot_exec++;
            g_tm.shot_k = 0;
        } else {
            g_tm.shot_k++;
        }
        g_tm.shot_next = g_tm.shot_exec == 1 && (g_tm.shot_start > 0 ? g_tm.shot_k + 1 >= g_tm.shot_start && (g_tm.shot_k + 1 - g_tm.shot_start) % g_tm.shot_every == 0
                                                                     : g_tm.shot_k % g_tm.shot_every == 0) && g_tm.shot_count < g_tm.shot_cap;
        if (g_tm.shot_next) {
            g_tm.shot_count++;
            fprintf(tm_trace_out(), "SHOT %d special_tick=%d anim=%04x ano=%02x x=%.0f/%.0f y=%.0f job=%s\n", g_tm.shot_count, g_tm.shot_k + 1,
                    (unsigned)p1->anim_no, (unsigned)p1->atck_no, p1->x, g_tm.snap.fighters[g_tm.p2_wn].x, p1->y, g_tm.shot_job);
        }
    } else {
        g_tm.shot_in = 0;
        g_tm.shot_next = 0;
    }
}

/* the game's random state (MVC2_CS_RANDOM_SEED, read), for the trace */
static unsigned tm_rnd_state(void) {
    int a = 0, b = 0;
    if (g_tm.api != NULL && g_tm.api->get_char_state != NULL) {
        g_tm.api->get_char_state(0, MVC2_CS_RANDOM_SEED, &a, &b);
    }
    return (unsigned)a & 0xffffu;
}

/* One until: condition on the state the last tick left: the item is read through the patch (MVC2_CS_WATCH_READ, src/dc/training_api.c
   tr_watch_read), whatever the watch's list holds. A field that cannot be read now (no fight, no fighter in that team slot) does not hold. */
static int tm_cond_hold(const TM_COND* c) {
    MVC2_TR_READ rq;
    int a, b = 0;

    if (g_tm.api == NULL || g_tm.api->get_char_state == NULL) {
        return 0;
    }
    memset(&rq, 0, sizeof rq);
    snprintf(rq.item, sizeof rq.item, "%s", c->item);
    a = (int)(intptr_t)&rq;
    if (!g_tm.api->get_char_state(0, MVC2_CS_WATCH_READ, &a, &b) || !rq.ok) {
        return 0;
    }
    switch (c->op) {
    case TM_OP_EQ: return rq.value == c->value;
    case TM_OP_NE: return rq.value != c->value;
    case TM_OP_GE: return rq.value >= c->value;
    case TM_OP_LE: return rq.value <= c->value;
    case TM_OP_GT: return rq.value > c->value;
    default:       return rq.value < c->value;
    }
}

/* The win test of a sweep's pass, after each tick the pass runs from its input's first (g_tm.probe_k is the trace's k by then): every
   condition holds on this tick, and so for the sweep's `ticks` ticks in a row, all inside untilwin: if there is one. The first such
   run wins, its first tick is g_tm.until_win_k, and the pass goes on to its own end as a pass without the test does. */
static void tm_until_tick(void) {
    const TM_SWEEP* sw = g_tm.until_sw;
    int ci, k = g_tm.probe_k, hold = 1;

    if (sw == NULL || g_tm.until_win_k > 0 || k < 1) {
        return;
    }
    if (!g_tm.have_snap || (sw->win_to > 0 && (k < sw->win_from || k > sw->win_to))) {
        g_tm.until_run = 0;
        return;
    }
    for (ci = 0; ci < sw->ncond && hold; ci++) {
        hold = tm_cond_hold(&sw->cond[ci]);
    }
    if (!hold) {
        g_tm.until_run = 0;
        return;
    }
    if (++g_tm.until_run == 1) {
        g_tm.until_run_k = k;
    }
    if (g_tm.until_run >= sw->ticks) {
        g_tm.until_win_k = g_tm.until_run_k;
    }
}

void tm_tick(uint32_t p1_bits) {
    HOST_INPUT in;
    uint32_t on_p2 = 0u;
    int on_p2_play = 0;
    if (g_tm.rec != NULL) {
        /* tm_on_expand: the tick is only written down */
        if (g_tm.rec_n < TM_ON_TICKS) {
            g_tm.rec[g_tm.rec_n++] = p1_bits;
        } else {
            g_tm.rec_over = 1;
        }
        return;
    }
    memset(&in, 0, sizeof in);
    if (g_tm.dash_at > 0 && g_tm.dash_cnt == g_tm.dash_at) {
        p1_bits |= HOST_DASH; /* read in the tick after frame g_tm.dash_at */
        g_tm.dash_at = 0;
        g_tm.dash_wait = g_tm.dash_gap;
    } else if (g_tm.dash_wait > 0 && --g_tm.dash_wait == 0) {
        p1_bits |= HOST_DASH;
    }
    if (g_tm.onhit_at >= 0 && g_tm.have_snap) {
        if (g_tm.onhit_k < 0 && g_tm.snap.fighters[g_tm.p2_wn].routine_1 != 0) {
            g_tm.onhit_k = 0;
        }
        if (g_tm.onhit_k >= 0) {
            if (g_tm.onhit_k >= g_tm.onhit_at && g_tm.onhit_k < g_tm.onhit_at + 3) {
                p1_bits |= tm_dir_bits(g_tm.onhit_dir) | g_tm.onhit_btn;
                if (g_tm.trace && g_tm.onhit_k == g_tm.onhit_at) {
                    fprintf(tm_trace_out(), "ONHIT press tick=%d keys=%05x\n", g_tm.probe_k, (unsigned)(tm_dir_bits(g_tm.onhit_dir) | g_tm.onhit_btn));
                }
            }
            g_tm.onhit_k++;
        }
    }
    g_tm.on_due_n = 0;
    if (g_tm.on_n > 0 && g_tm.probe_k >= 0 && g_tm.have_snap) {
        uint32_t on_p1 = 0u;
        tm_on_detect();
        tm_on_play(&on_p1, &on_p2, &on_p2_play);
        p1_bits |= on_p1;
    }
    in.player[0] = p1_bits;
    training_tick();
    training_dummy_tick();
    training_dummy_apply_p2_input(&in);
    if (g_tm.p2_bits != 0u && g_tm.have_snap && g_tm.snap.fighters[g_tm.p2_wn].routine_1 != 0) {
        g_tm.p2_bits = 0u; /* caught or hit: P2 lets go of the stick */
    }
    in.player[1] |= g_tm.p2_bits;
    if ((g_tm.p2tag_at >= 0 || g_tm.p2mash_at >= 0) && g_tm.have_snap) {
        if (g_tm.p2tag_k < 0 && g_tm.snap.fighters[g_tm.p2_wn].routine_1 != 0) {
            g_tm.p2tag_k = 0;
        }
        if (g_tm.p2mash_at >= 0 && g_tm.p2tag_k >= g_tm.p2mash_at && g_tm.p2tag_k < g_tm.p2mash_at + g_tm.p2mash_len) {
            if (((g_tm.p2tag_k - g_tm.p2mash_at) & 1) == 0) {
                in.player[1] |= JVS_B1 | JVS_B2 | JVS_B3 | JVS_B4 | JVS_B5 | JVS_B6;
            }
            if (((g_tm.p2tag_k - g_tm.p2mash_at) & 3) == 0) {
                in.player[1] |= JVS_DOWN; /* down, never back: no counter tag */
            }
        }
        if (g_tm.p2tag_at >= 0 && g_tm.p2tag_k >= g_tm.p2tag_at && g_tm.p2tag_k < g_tm.p2tag_at + g_tm.p2tag_len) {
            /* back is away from P1, as pl_counter_tag_back_bit reads it; the buttons go down on every other tick, each a fresh press */
            in.player[1] |= g_tm.snap.fighters[g_tm.p2_wn].x > g_tm.snap.fighters[g_tm.p1_wn].x ? JVS_RIGHT : JVS_LEFT;
            if (((g_tm.p2tag_k - g_tm.p2tag_at) & 1) == 0) {
                in.player[1] |= JVS_B1 | JVS_B4;
            }
        }
        if (g_tm.p2tag_k >= 0) {
            g_tm.p2tag_k++;
        }
    }
    if (g_tm.pbgc_delay >= 0 && g_tm.have_snap) {
        const MVC2_TR_FIGHTER* f2 = &g_tm.snap.fighters[g_tm.p2_wn];
        int r2 = g_tm.di.fighters[g_tm.p2_wn].routine_2;
        int push = (f2->act_st == TM_ACT_GUARD && r2 == 3) || (f2->act_st == TM_ACT_AIR_GUARD && r2 == 2);
        if (g_tm.pbgc_k < 0 && g_tm.pbgc_push && !push) {
            g_tm.pbgc_k = 0;
            if (g_tm.trace) {
                fprintf(tm_trace_out(), "P2PBGC end tick=%d act=%d r2=%d\n", g_tm.probe_k, f2->act_st, r2);
            }
        }
        g_tm.pbgc_push = push;
        if (push && g_tm.pbgc_k < 0) {
            in.player[1] = 0u; /* back held at the push's end would guard again, the stun left kept (pl_stand_ret, act_guard) */
        }
        if (g_tm.pbgc_k >= 0 && g_tm.pbgc_k < g_tm.pbgc_delay + g_tm.pbgc_len) {
            in.player[1] = g_tm.pbgc_k >= g_tm.pbgc_delay ? g_tm.pbgc_keys : 0u;
            if (g_tm.trace && g_tm.pbgc_k == g_tm.pbgc_delay) {
                fprintf(tm_trace_out(), "P2PBGC press tick=%d keys=%05x\n", g_tm.probe_k, (unsigned)g_tm.pbgc_keys);
            }
            g_tm.pbgc_k++;
        }
    }
    if (g_tm.p2at_n > 0 && g_tm.probe_k >= 0 && g_tm.have_snap) {
        int pi;
        uint32_t fwd = g_tm.snap.fighters[g_tm.p2_wn].x > g_tm.snap.fighters[g_tm.p1_wn].x ? JVS_LEFT : JVS_RIGHT;
        uint32_t back = fwd == JVS_LEFT ? JVS_RIGHT : JVS_LEFT;
        for (pi = 0; pi < g_tm.p2at_n; pi++) {
            int d = g_tm.p2at[pi].dir;
            if (g_tm.probe_k < g_tm.p2at[pi].at || g_tm.probe_k >= g_tm.p2at[pi].at + g_tm.p2at[pi].len) {
                continue;
            }
            in.player[1] |= g_tm.p2at[pi].btn;
            in.player[1] |= d == 1 || d == 2 || d == 3 ? JVS_DOWN : d == 7 || d == 8 || d == 9 ? JVS_UP : 0u;
            in.player[1] |= d == 1 || d == 4 || d == 7 ? back : d == 3 || d == 6 || d == 9 ? fwd : 0u;
        }
    }
    if (on_p2_play) {
        /* a p2on chain is P2's whole pad on this tick: the dummy's guard and options and the other P2 tokens do not fight it. The game
           reads P2's pad from the host input only while the dummy bypass is on (as p2at: has it), so it is on for these ticks */
        in.player[1] = on_p2;
        if (g_tm.api != NULL && g_tm.api->set_dummy_bypass != NULL) {
            g_tm.api->set_dummy_bypass(1);
        }
        g_tm.on_bypass = 1;
    } else if (g_tm.on_bypass) {
        g_tm.on_bypass = 0;
        if (g_tm.api != NULL && g_tm.api->set_dummy_bypass != NULL) {
            g_tm.api->set_dummy_bypass(g_tm.p2at_n > 0 || training_dummy_bypass_active()); /* as it was without the token */
        }
    }
    tm_set_apply(); /* the set: / seton: writes: after everything above, just before the game runs the tick */
    host_set_input(&in);
    if (g_tm.api != NULL && g_tm.api->set_turbo_bypass != NULL) {
        g_tm.api->set_turbo_bypass(1); /* one displayed frame is one game tick (no speed-rate catch-up) */
        g_tm.turbo = 1;
    }
    if (g_tm.shot_every > 0) {
        rd_discard = !g_tm.shot_next;
    }
    naomi_run_frame();
    g_tm.f_tick++;
    sdl_audio_step_silent();
    tm_observe();
    tm_shot_observe();
    if (g_tm.hover > 0 && g_tm.have_snap && g_tm.api->set_char_state != NULL) {
        if (g_tm.snap.fighters[g_tm.p2_wn].routine_1 != 0) {
            g_tm.hover_done = 1;
        }
        g_tm.hover_held = !g_tm.hover_done && g_tm.api->set_char_state(1, MVC2_CS_HOLD_AIR, g_tm.hover, 0);
        if (g_tm.hover_held) {
            g_tm.p2_bits = 0u; /* he hangs: the stick that made him jump is let go */
        }
    }
    if (g_tm.lie && !g_tm.lie_done && g_tm.have_snap && g_tm.api->set_char_state != NULL) {
        int held = g_tm.api->set_char_state(1, MVC2_CS_LIE_DOWN, 0, 0);
        if (g_tm.lie_held && !held) {
            g_tm.lie_done = 1; /* out of the lying step: a hit (he is in a reaction of his own now) or anything else */
            if (g_tm.snap.fighters[g_tm.p2_wn].routine_1 != 0) {
                g_tm.tr.p2_down_hit = (int)g_tm.di.fighters[g_tm.p2_wn].dm_no + 1;
            }
        }
        g_tm.lie_held = held;
    }
    if (g_tm.have_snap && g_tm.snap.fighters[g_tm.p1_wn].act_st == 21 && g_tm.dash_cnt < 1000) {
        g_tm.dash_cnt++;
    }
    if (g_tm.probe_k >= 0 && g_tm.shot_every <= 0) {
        g_tm.probe_k++; /* a probe counts its ticks without shots too */
    }
    if (g_tm.probe_k >= 0 && g_tm.until_sw != NULL) {
        tm_until_tick(); /* a sweep's win test, on the tick the trace's W line below reads */
    }
    if (g_tm.trace && g_tm.have_snap) {
        const MVC2_TR_FIGHTER* p1 = &g_tm.snap.fighters[g_tm.p1_wn];
        const FM_SLOT* sl = &g_tm.fm.slots[g_tm.p1_wn];
        fprintf(tm_trace_out(), "T in=%05x st=%d atk=%d box=%d hs=%d act=%d ano=%02x anim=%04x | mv=%d sa=%d hmd=%d su=%d | seg=%d clk=%d cbox=%d p2hs=%d p2st=%d p2bl=%d hy=%d x=%.0f/%.0f y=%.0f\n",
                (unsigned)p1_bits, p1->act_st, p1->is_attacking, p1->has_atck_box, p1->in_hitstop, p1->actionable, p1->atck_no,
                (unsigned)p1->anim_no, sl->in_move, sl->saw_active, sl->has_move_data, sl->last_startup, g_tm.tr.anim_seg, g_tm.tr.cur_clock,
                g_tm.tr.cur_box, g_tm.snap.fighters[g_tm.p2_wn].in_hitstop, g_tm.snap.fighters[g_tm.p2_wn].in_hitstun,
                g_tm.snap.fighters[g_tm.p2_wn].in_blockstun, g_tm.snap.hyper_stop, p1->x, g_tm.snap.fighters[g_tm.p2_wn].x, p1->y);
        const int tk = tm_trace_k();
        if (tk >= 0) {
            /* a probe, or a measuring pass (tm_run_pass): P2's state each tick (routine_1 2 = caught, 3 = hit; dm_no; routine_2; stance;
               vitality; position; the bounces the combo has spent) */
            const MVC2_TR_FIGHTER* p2 = &g_tm.snap.fighters[g_tm.p2_wn];
            const MVC2_TR_DUMMY_FIGHTER* d2 = &g_tm.di.fighters[g_tm.p2_wn];
            /* P1 to two decimals: the T line rounds to whole units; cc is the combo P1 is making (its side's combo total), sd the
               dash cancels out of her shot moves that Morrigan has made in it (0 for any other character). The fields after rnd
               are the newer ones (a recording of docs/known-bugs reads the lines by name, so a new field goes at a line's end):
               P1's animation, and both fighters' x and y at the snapshot's own precision (fx, fy; the P2 line's x and y keep one decimal) */
            fprintf(tm_trace_out(), "P1 k=%d act=%d x=%.2f y=%.2f cc=%d sd=%d ch=%02x rnd=%04x anim=%04x fx=%.4f fy=%.4f\n", tk, p1->act_st, p1->x, p1->y,
                    g_tm.snap.sides[0].combo_count, p1->shot_dash_cnt, (unsigned)p1->char_no, tm_rnd_state(), (unsigned)p1->anim_no, p1->x, p1->y);
            fprintf(tm_trace_out(), "P2 k=%d r1=%d r2=%d dm=%d st=%d act=%d vit=%d x=%.1f y=%.1f anim=%04x gb=%d wb=%d hs=%d at=%d gt=%d g1=%d fx=%.4f fy=%.4f\n", tk, p2->routine_1,
                    d2->routine_2, d2->dm_no, d2->pl_stance, p2->act_st, p2->vital, p2->x, p2->y, (unsigned)p2->anim_no, p2->gb_used, p2->wb_used,
                    p2->in_hitstop, d2->can_air_tech, d2->can_ground_tech, g_tm.snap.sides[0].gauge_level * 144 + g_tm.snap.sides[0].gauge, p2->x, p2->y);
            if (g_tm.api->get_punish_info != NULL) {
                /* the punish info (ABI 15): each point's phase, recovery frames (elapsed+left of total), risk and invincibility (frames left), and
                   the punishes and counter hits of each side */
                MVC2_TR_PUNISH_INFO pi;
                if (g_tm.api->get_punish_info(&pi, (int)sizeof pi)) {
                    const MVC2_TR_PUNISH_FIGHTER* a = &pi.fighters[g_tm.p1_wn];
                    const MVC2_TR_PUNISH_FIGHTER* b = &pi.fighters[g_tm.p2_wn];
                    fprintf(tm_trace_out(),
                            "PUN k=%d p1[ph=%d rec=%d+%d/%d risky=%d inv=%d/%d] p2[ph=%d rec=%d+%d/%d risky=%d inv=%d/%d] punish=%d/%d counter=%d/%d\n",
                            tk, a->phase, a->recovery_elapsed, a->recovery_left, a->recovery_total, a->risky, a->invincible,
                            a->invuln_left, b->phase, b->recovery_elapsed, b->recovery_left, b->recovery_total, b->risky, b->invincible,
                            b->invuln_left, pi.sides[0].punish_count, pi.sides[1].punish_count, pi.sides[0].counter_hit_count,
                            pi.sides[1].counter_hit_count);
                    /* the PBGC's window (updates left / until it opens), the flight left, the power-ups and what is used of the jump */
                    fprintf(tm_trace_out(), "PT k=%d p1[pbgc=%d/%d fly=%d buffs=%02x air=%02x] p2[pbgc=%d/%d fly=%d buffs=%02x air=%02x]\n",
                            g_tm.probe_k, a->pbgc_left, a->pbgc_wait, pi.sides[0].point_fly_left, pi.sides[0].point_buffs,
                            g_tm.snap.sides[0].point_air_used, b->pbgc_left, b->pbgc_wait, pi.sides[1].point_fly_left,
                            pi.sides[1].point_buffs, g_tm.snap.sides[1].point_air_used);
                }
            }
            if (g_tm.watch_on) {
                /* MVC2_MEASURE_WATCH: the chosen fields of the works and the globals, read now, one line after the P2 line */
                fprintf(tm_trace_out(), "W k=%d%s\n", tk, tm_watch_text());
            }
            if (g_tm.ef_on) {
                /* MVC2_MEASURE_EF: the live works of the chosen effects, after the W line (or the P2 line) */
                tm_print_lines("E", MVC2_CS_EF_LINES);
            }
        }
        if (g_tm.wf_poll) {
            /* MVC2_WORK_TRACE: the work allocations that failed since the last tick (src/hit_work.c work_fail_take) */
            tm_print_lines("WORKFAIL", MVC2_CS_WORK_FAIL);
        }
        if (g_tm.control_phase > 0) {
            /* the control_phase release: P1's phase, whether the phase was seen and whether P1 is released */
            fprintf(tm_trace_out(), "CTRL r2=%d want=%d entry=%d seen=%d rel=%d\n", g_tm.control_r2, g_tm.control_phase, g_tm.control_entry,
                    g_tm.tr.control_seen, g_tm.tr.control_reached);
        }
        if (p1->has_atck_box) {
            /* the screen boxes of this frame: P1's attack boxes (A) and P2's hurt boxes (H), x0 y0 x1 y1 */
            int bi;
            for (bi = 0; bi < g_tm.snap.box_count && bi < MVC2_TR_MAX_BOXES; bi++) {
                const MVC2_TR_BOX* b = &g_tm.snap.boxes[bi];
                if ((b->kind == MVC2_TR_BOX_ATCK && b->side == 0 && b->active) || (b->kind == MVC2_TR_BOX_HURT && b->side == 1)) {
                    fprintf(tm_trace_out(), "B %c %.0f %.0f %.0f %.0f live=%d fl=%x own=%d\n", b->kind == MVC2_TR_BOX_ATCK ? 'A' : 'H', b->x0, b->y0, b->x1, b->y1,
                            b->active, (unsigned)b->flags, (int)b->work_no);
                }
            }
        }
    }
    if (g_tm.pass_k >= 0) {
        g_tm.pass_k++; /* after the lines: the pass's first tick says k=0 */
    }
}

/* ----------------------------------------------------------------- passes */

/* A job whose input has a MP / MK is a chain: the medium normal is the light button pressed again (tm_buttons, tm_chain_press).
   The one decision tm_run_pass (the range proof) and tm_measure_job (the pass logic) both go by.
   A chain job is never run as a whiff and so never gets the until_land proof (tm_early_pass): the game gives the second press its
   medium normal only after the light normal touched P2, so a whiff pass has no chained normal to time (a trace of Ryu's j.MP, Cyclops's
   j.2MK: the press during a whiffed light normal does nothing and the one after the landing is a standing normal), and a pass that
   does chain has the contact's hitstop in the chained box. Dhalsim's medium Drill Kick (25 cmd_j_2mk) is a chain like the others
   (pl25_at_jdown_mk, s_pl25.c, is reached from the light kick), but the job's input holds down from the first press, so that press
   is the light Drill Kick (pl25_at_jdown_lk) and the second one does nothing during it: the row cannot be measured as the manifest
   has it. */
static int tm_job_is_chain(const TM_JOB* job) {
    return strstr(job->input, "MP") != NULL || strstr(job->input, "MK") != NULL;
}

/* A job done in a jump: both setups that put P1 in the air. Every rule about an air job goes by this one test. */
int tm_job_is_air(const TM_JOB* job) {
    return tm_setup_has(job->setup, TM_TOK_AIR) || tm_setup_has(job->setup, TM_TOK_AIR_FWD);
}

typedef struct TM_PASS {
    int started;      /* the frame meter recorded a move */
    int p1_attacked;
    int p2_stun, p2_block, saw_air, saw_down;
    int p2_air_hit;   /* see TM_TRACK */
    int p2_down_hit;
    unsigned long long dm_mask;
    int st, act, hits, rec;
    int has_adv, adv;
    int timed_out;
    int chain_ok, chain_contact;
    int first_box_idx, move_frames, move_first_box, move_last_box, box_frames;
    int p1_hitstop, first_box_hs, first_box_st;
    int busy_started, busy_done, busy_frames;
    int land_seen, land_air, land_prev_atk, land_prev_box; /* see TM_TRACK */
    int chain_st; /* the chained move's own startup, from its animation's first attack box; 0 = not proven (see tm_chain_startup) */
    /* the range proof: the animation the job's tag expects (-1 = no tag) against the one P1 played; for a chain job (MP / MK) the
       chained animation, which is the last one. anim_seen = -1: nothing to compare (P1 never attacked, or the chain never came out) */
    int range_exp, anim_seen, range_bad, anim_first;
    float gap_first, dy_first;
    int act_first; /* see TM_TRACK */
    int chain_special, chain_special_act, chain_special_anim; /* see TM_TRACK */
    int saw_super; /* see TM_TRACK */
} TM_PASS;

/* A far pass in which P2 was hit, but not by P1's own attack: P1 never entered hitstop, and its melee box came out first and
   unobstructed. A shot the move fires after its melee part (Cable's 5HP, Tron's 5HK) crosses the whole stage and stuns P2, which
   says nothing against the melee part having whiffed, so the pass still times the move. A pass where P1 was in hitstop (its body
   touched P2: Jin's 5HK travels 245 units) or where the move has no melee box (a plain fireball) does not qualify. */
static int tm_whiff_stunned_by_shot(const TM_PASS* w) {
    return w->p2_stun && !w->p1_hitstop && w->first_box_idx > 0 && w->move_first_box == w->first_box_idx;
}

/* The chained move's startup is the clock of its animation's first attack box (a box on a contact-hitstop frame counts), and
   only when the whole chain is proven: the light normal touched P2 (its box and a hitstop frame), a new animation followed it,
   and that animation had a box and touched P2 too. Without that the pass proves nothing about the chained move, and the frame
   meter's startup belongs to whichever normal it last saw (the light one). */
static int tm_chain_startup(const TM_TRACK* t) {
    if (t->light_box && t->light_contact && t->anim_seg > 0 && t->chain_box > 0 && (t->chain_anim_contact || g_tm.air_dummy == 2) && (!t->air_job || t->chain_air)) {
        return t->chain_box;
    }
    return 0;
}

static int tm_p2_neutral(void) {
    const MVC2_TR_FIGHTER* p2 = &g_tm.snap.fighters[g_tm.p2_wn];
    if (g_tm.lie && g_tm.lie_held) {
        return 1; /* he lies there untouched for as long as the pass lasts: nothing to wait for */
    }
    return !p2->in_hitstun && !p2->in_blockstun && !p2->in_hitstop && p2->actionable &&
           g_tm.di.fighters[g_tm.p2_wn].down_timer == 0;
}

/* Walks P1 forward until the two push boxes touch (the gap stops shrinking), then lets the walk end. The training reset puts P2
   at the wall with P1 TR_CLOSE_GAP (120) in front, so this is the closest the two can stand. */
void tm_close_in(void) {
    float prev = -1.0f;
    int f, still = 0;
    for (f = 0; f < 60 && g_tm.have_snap; f++) {
        float gap = g_tm.snap.fighters[g_tm.p1_wn].x - g_tm.snap.fighters[g_tm.p2_wn].x;
        if (gap < 0.0f) {
            gap = -gap;
        }
        if (prev >= 0.0f && gap >= prev - 0.01f) {
            if (++still >= 2) {
                break;
            }
        } else {
            still = 0;
        }
        prev = gap;
        tm_tick(tm_dir_bits(6));
    }
    for (f = 0; f < 4; f++) {
        tm_tick(0u);
    }
}

static void tm_run_pass(const TM_JOB* job, int guard, int far, TM_PASS* out) {
    int hyper = strcmp(job->sec, "HYPER") == 0;
    int charge_in_setup = tm_setup_has(job->setup, TM_TOK_CHARGE_BACK) || tm_setup_has(job->setup, TM_TOK_CHARGE_DOWN);
    int f, calm = 0, since_input = 0;
    int non_attack = tm_setup_has(job->setup, TM_TOK_NON_ATTACK);
    /* A hyper can spend 600 ticks in its install before its exit animation, in addition to startup and freeze
       (src/s_pl3a.c:1035-1064). Ordinary attacks still use the shorter watchdog. */
    int limit = hyper ? TM_PASS_FRAMES_HYPER : non_attack ? TM_PASS_FRAMES_BUSY : TM_PASS_FRAMES;
    const FM_SLOT* slot;

    memset(out, 0, sizeof *out);
    if (g_tm.trace) {
        fprintf(tm_trace_out(), "PASS %s guard=%d far=%d lead=%d tight=%d setup=%s\n", job->move_id, guard, far, g_tm.lead_ticks, g_tm.chain_tight,
                job->setup);
    }
    training_dummy_set_opt(TDUMMY_OPT_GUARD, guard);
    training_dummy_reset_runtime(0);
    if (!tm_reset_and_setup(job, far)) {
        out->timed_out = 1;
        return;
    }
    if (g_tm.trace && g_tm.api->get_char_state != NULL) {
        int mech = 0, unused = 0;
        if (g_tm.api->get_char_state(0, MVC2_CS_ZANGIEF_MECH, &mech, &unused)) {
            fprintf(tm_trace_out(), "FORM zangief_mech=%d\n", mech); /* proves a mecha setup (Zangief's pre:421+LK|wait_act): the setup's own Iron Body took */
        }
    }
    if (g_tm.chain_tight && !tm_setup_has(job->setup, TM_TOK_AIR) && !tm_setup_has(job->setup, TM_TOK_AIR_FWD)) {
        tm_close_in();
    }
    fm_init(&g_tm.fm);
    memset(&g_tm.tr, 0, sizeof g_tm.tr);
    g_tm.tr.air_job = tm_job_is_air(job);
    g_tm.control_phase = hyper ? tm_setup_int(job->setup, TM_TOK_CONTROL_PHASE, -1) : -1;
    g_tm.control_entry = g_tm.control_phase > 0 && tm_setup_has(job->setup, TM_TOK_CONTROL_ENTRY);
    g_tm.pass_k = 0; /* the pass's ticks begin here, with the frame meter: the trace's k (tm_trace_k) counts from the first of them */
    for (f = 0; f < g_tm.lead_ticks; f++) {
        tm_tick(0u);
    }
    tm_run_input(job->input, hyper, charge_in_setup);

    for (f = 0; f < limit && g_tm.have_snap; f++) {
        const MVC2_TR_FIGHTER* p1 = &g_tm.snap.fighters[g_tm.p1_wn];
        slot = &g_tm.fm.slots[g_tm.p1_wn];
        since_input++;
        if (slot->has_move_data && !slot->in_move && p1->actionable && tm_p2_neutral()) {
            break;
        }
        if (non_attack && g_tm.tr.busy_done) {
            break;
        }
        if (!g_tm.tr.p1_attacked && !g_tm.tr.busy_started && since_input > TM_ACCEPT_FRAMES) {
            break;
        }
        if (g_tm.tr.p1_attacked && !slot->has_move_data && p1->actionable && !slot->in_move) {
            if (++calm >= 20) {
                break;
            }
        } else {
            calm = 0;
        }
        tm_tick(0u);
    }
    g_tm.pass_k = -1;
    g_tm.control_phase = -1;
    g_tm.control_entry = 0;
    out->timed_out = (f >= limit);
    slot = &g_tm.fm.slots[g_tm.p1_wn];
    out->started = slot->has_move_data;
    out->st = slot->last_startup;
    out->act = slot->last_active;
    out->hits = slot->last_active_hits;
    out->rec = slot->last_recovery;
    out->p1_attacked = g_tm.tr.p1_attacked;
    out->p2_stun = g_tm.tr.p2_stun;
    out->p2_air_hit = g_tm.tr.p2_air_hit;
    out->p2_down_hit = g_tm.tr.p2_down_hit;
    out->p2_block = g_tm.tr.p2_block;
    out->saw_air = g_tm.tr.saw_air;
    out->saw_down = g_tm.tr.saw_down;
    out->dm_mask = g_tm.tr.dm_mask;
    out->chain_ok = g_tm.tr.chain_ok;
    out->chain_contact = g_tm.tr.chain_contact;
    out->first_box_idx = g_tm.tr.first_box_idx;
    out->p1_hitstop = g_tm.tr.p1_hitstop;
    out->first_box_hs = g_tm.tr.first_box_hs;
    out->first_box_st = g_tm.tr.first_box_st;
    out->move_frames = g_tm.tr.move_frames;
    out->move_first_box = g_tm.tr.move_first_box;
    out->move_last_box = g_tm.tr.move_last_box;
    out->box_frames = g_tm.tr.box_frames;
    out->busy_started = g_tm.tr.busy_started;
    out->busy_done = g_tm.tr.busy_done;
    out->busy_frames = g_tm.tr.busy_frames;
    out->land_seen = g_tm.tr.land_seen;
    out->land_air = g_tm.tr.land_air;
    out->land_prev_atk = g_tm.tr.land_prev_atk;
    out->land_prev_box = g_tm.tr.land_prev_box;
    out->chain_st = tm_chain_startup(&g_tm.tr);
    out->range_exp = tm_range_expect(job);
    out->anim_seen = -1;
    out->gap_first = g_tm.tr.gap_first;
    out->anim_first = g_tm.tr.anim_first;
    out->dy_first = g_tm.tr.dy_first;
    out->act_first = g_tm.tr.act_first;
    out->chain_special = g_tm.tr.chain_special;
    out->chain_special_act = g_tm.tr.chain_special_act;
    out->chain_special_anim = g_tm.tr.chain_special_anim;
    out->saw_super = g_tm.tr.saw_super;
    if (out->range_exp >= 0 && g_tm.tr.p1_attacked) {
        if (!tm_job_is_chain(job)) {
            out->anim_seen = g_tm.tr.anim_first;
        } else if (g_tm.tr.anim_seg > 0) {
            /* a chain came out only if the last animation is a medium normal of the expected group: a press after landing is
               a standing normal, and a second light press is no chain (neither says anything about the chained variant) */
            int last = g_tm.tr.anim_prev;
            int lvl = last & 0xff;
            if ((last >> 8) == (out->range_exp >> 8) && (lvl == 1 || lvl == (out->range_exp & 0xff))) {
                out->anim_seen = last;
            }
        }
        out->range_bad = out->anim_seen >= 0 && out->anim_seen != out->range_exp;
    }
    if (g_tm.trace && out->range_exp >= 0) {
        fprintf(tm_trace_out(), "RANGE %s exp=%04x seen=%04x first=%04x gap=%.1f dy=%.1f bad=%d\n", job->move_id, (unsigned)out->range_exp,
                (unsigned)(out->anim_seen < 0 ? 0 : out->anim_seen), (unsigned)g_tm.tr.anim_first, out->gap_first, out->dy_first,
                out->range_bad);
    }
    if (g_tm.trace) {
        /* the P1 row of the frame meter at the end of the pass, one letter per frame (see FM_CLASS; L = landing) */
        static const char kinds[] = ".iSAGRhbFfL";
        char row[FM_HISTORY + 1];
        const FM_SLOT* sl = &g_tm.fm.slots[g_tm.p1_wn];
        int n = sl->count < FM_HISTORY ? sl->count : FM_HISTORY, i;
        for (i = 0; i < n; i++) {
            int c = (int)fm_slot_cell_at(sl, n, i);
            row[i] = c >= 0 && c < (int)sizeof kinds - 1 ? kinds[c] : '?';
        }
        row[n] = 0;
        fprintf(tm_trace_out(), "METER %s guard=%d far=%d %s\n", job->move_id, guard, far, row);
    }
    if (g_tm.trace) {
        fprintf(tm_trace_out(), "PASSEND %s guard=%d far=%d started=%d st=%d act=%d hits=%d rec=%d p2stun=%d p2blk=%d box1=%d mv1=%d mvlast=%d mvf=%d boxf=%d land=%d/%d/%d dy=%.1f ast=%d chc=%d\n",
                job->move_id, guard, far, out->started, out->st, out->act, out->hits, out->rec, out->p2_stun, out->p2_block,
                out->first_box_idx, out->move_first_box, out->move_last_box, out->move_frames, out->box_frames, out->land_seen,
                out->land_prev_atk, out->land_prev_box, out->dy_first, out->act_first, out->chain_contact);
    }
    out->has_adv = g_tm.fm.has_advantage[0];
    out->adv = g_tm.fm.last_advantage[0];
}

/* A jump-in must reach P2: for an air job the hit and block passes try forward jumps, attacking late in the jump (the
   normal lands on P2) and early, until one connects. The whiff pass keeps the job's own (neutral) jump. */
static void tm_air_job(const TM_JOB* in, int delay, int fwd, TM_JOB* out) {
    char tmp[TM_SETUP];
    char* tok;
    char* save = NULL;
    size_t n = 0;

    *out = *in;
    snprintf(tmp, sizeof tmp, "%s", in->setup);
    out->setup[0] = 0;
    for (tok = tmp; tok != NULL; tok = save) {
        char* comma = strchr(tok, ',');
        if (comma != NULL) {
            *comma = 0;
            save = comma + 1;
        } else {
            save = NULL;
        }
        if (strncmp(tok, TM_TOK_AIR, sizeof TM_TOK_AIR - 1) == 0 || strncmp(tok, TM_TOK_AIR_FWD, sizeof TM_TOK_AIR_FWD - 1) == 0) {
            continue;
        }
        n = strlen(out->setup);
        snprintf(out->setup + n, sizeof out->setup - n, "%s%s", n ? "," : "", tok);
    }
    n = strlen(out->setup);
    snprintf(out->setup + n, sizeof out->setup - n, "%s%s%d", n ? "," : "", fwd ? TM_TOK_AIR_FWD : TM_TOK_AIR, delay);
}

/* The proof that a box does not end by itself in the air: a box that was still on the frame before P1 landed may be a finite box
   the floor cut (an ordinary air normal pressed late in the jump) or one that lasts until the landing (a dive kick, a drill).
   The same attack is pressed earlier in the jump, from a whiff pass (the earliest delay first: TM_EARLY_DELAY, then a few later
   ones, all earlier than the job's own press). If the box is still on when P1 lands from that, the box lasts until the landing; if
   it is gone, the box was finite and this pass, which the floor did not cut, is the measurement. The pass counts only if it is the
   same move: it came out in the air with the animation and the startup of `base`, the pass it is checked against (a dive kick
   pressed too low is another, shorter kick). Returns 0 when no delay gives such a pass (the job has no neutral air press to move, or
   no earlier press plays the same move): the box is then neither proven to last nor proven finite. */
static int tm_early_pass(const TM_JOB* job, const TM_PASS* base, TM_PASS* out) {
    static const int delays[] = { TM_EARLY_DELAY, 12, 16, 20, 24 };
    int own = tm_setup_int(job->setup, TM_TOK_AIR, 0);
    size_t i;
    if (!tm_setup_has(job->setup, TM_TOK_AIR)) {
        return 0;
    }
    for (i = 0; i < sizeof delays / sizeof delays[0] && delays[i] < own; i++) {
        TM_JOB ej;
        tm_air_job(job, delays[i], 0, &ej);
        tm_run_pass(&ej, TDUMMY_GUARD_OFF, 1, out);
        if (out->started && out->p1_attacked && out->dy_first > TM_AIR_DY && !out->range_bad && !out->p2_stun &&
            out->anim_first == base->anim_first && out->st == base->st) {
            return 1;
        }
    }
    return 0;
}

/* An air job's contact pass played the air move only if P1 was still in the air when its attack began and attacked in the state the
   job's own jump did (g_tm.air_act). A press the jump's arc brings down to the floor comes out as a ground move: Storm's air 214+HP
   pressed 46 frames into a forward jump lands first and is her standing HP (N_NML_ATCK at height 0, the 11/12/12/10 of her 5HP),
   whose block advantage (-4) is not the sphere's. A motion the game did not read in the air gives the button's air normal, in
   N_NML_ATCK instead of the special's N_SPECIAL. */
static int tm_air_attack(const TM_PASS* p) {
    return p->p1_attacked && p->dy_first > TM_AIR_DY && (g_tm.air_act < 0 || p->act_first == g_tm.air_act);
}

/* The contact an air job's contact pass looks for: P2 hit (guard off) or blocked, in the variant the range tag asked for. A chain job
   needs the chained normal to come out in the air and touch P2 (chain_contact; for a tagged job it is also the expected variant,
   anim_seen): a light normal that connected but was not followed (Dhalsim's far j.LP from high above P2), a chained normal that
   whiffed, or one that came out on the ground after the light normal whiffed, proves nothing about the air move. */
static int tm_air_contact(const TM_JOB* job, int guard, const TM_PASS* p) {
    return (guard == TDUMMY_GUARD_OFF ? p->p2_stun : p->p2_block) && !p->range_bad &&
           (!tm_job_is_chain(job) || (p->chain_contact && (tm_range_tag(job->setup) == TM_RANGE_NONE || p->anim_seen >= 0)));
}

static void tm_run_contact_pass(const TM_JOB* job, int guard, TM_PASS* out) {
    static const int delays[] = { 30, 4, 36, 24 };
    /* a range-tagged job also tries straight-up jumps, which keep the gap the tag set: a forward jump crosses P2 and the normal
       is then played from far above it (the vertical test of Dhalsim's far j.LP / j.HP), and one that attacks at once is still
       on the ground; delays in game frames after the jump press, the attack comes at the height the delay gives (the last four
       are on the way down, where a near normal can reach P2 from below the vertical limit) */
    static const int up_delays[] = { 12, 8, 16, 40, 44, 48, 52 };
    /* a chain job needs the light normal to touch P2 in the air and the second press to follow it in the air and touch as well, which
       takes a narrower window of the jump than a single normal: more forward and neutral jumps are tried before the row is given up */
    static const int chain_delays[] = { 20, 28, 32, 16, 12, 8, 40 };
    static const int chain_up_delays[] = { 24, 28, 32, 36, 20, 4 };
    int tagged = tm_range_tag(job->setup) != TM_RANGE_NONE;
    int chain = tm_job_is_chain(job);
    size_t nf = sizeof delays / sizeof delays[0] + (chain ? sizeof chain_delays / sizeof chain_delays[0] : 0);
    size_t nu = (tagged || chain ? sizeof up_delays / sizeof up_delays[0] : 0) + (chain ? sizeof chain_up_delays / sizeof chain_up_delays[0] : 0);
    size_t i;
    TM_PASS ok, air;
    int have_ok = 0, have_air = 0;

    if (!tm_setup_has(job->setup, TM_TOK_AIR) && !tm_setup_has(job->setup, TM_TOK_AIR_FWD)) {
        tm_run_pass(job, guard, 0, out);
        if (guard != TDUMMY_GUARD_OFF && out->started && !out->p2_block && !out->p2_stun) {
            /* the move came out and touched nothing: at marginal range the contact depends on the timer parity of the
               press (see g_tm.lead_ticks), so press one frame later and keep that pass if it is blocked */
            TM_PASS again;
            g_tm.lead_ticks = 1;
            tm_run_pass(job, guard, 0, &again);
            g_tm.lead_ticks = 0;
            if (again.p2_block && !again.range_bad) {
                *out = again;
            }
        }
        return;
    }
    for (i = 0; i < nf + nu; i++) {
        TM_JOB aj;
        int fwd = i < nf;
        size_t ui = i - nf;
        int delay = fwd ? (i < sizeof delays / sizeof delays[0] ? delays[i] : chain_delays[i - sizeof delays / sizeof delays[0]])
                        : (ui < sizeof up_delays / sizeof up_delays[0] ? up_delays[ui] : chain_up_delays[ui - sizeof up_delays / sizeof up_delays[0]]);
        tm_air_job(job, delay, fwd, &aj);
        tm_run_pass(&aj, guard, 0, out);
        if (out->p1_attacked && !tm_air_attack(out)) {
            g_tm.not_air |= tm_air_contact(job, guard, out); /* the attack began on the floor or was another move: what it touched proves nothing */
            continue;
        }
        if (out->p1_attacked) {
            air = *out;
            have_air = 1;
        }
        if (!out->range_bad) {
            ok = *out; /* a pass that played the variant the range tag asked for */
            have_ok = 1;
        }
        if (tm_air_contact(job, guard, out)) {
            return;
        }
    }
    if (!chain && !tagged) {
        /* No jump above touched P2: an air attack that holds P1's height (a dash, a straight dive) can pass over a standing P2's head
           from the lowest of those jumps (the attack is pressed in the first frames of the rise, about 94 units up, or higher in
           the arc). A trace of Guile's Crossfire Assault from that jump (src/hit.c:226 hit_box_ck on the boxes of the frame) has the dash box
           above the torso box and beside the head box, never inside either. The attack can be pressed once more on the way down,
           where P1 is still in the air but low enough for the box to meet the body. The pass counts only if it touches P2 with the
           air move (tm_air_attack: the last of these jumps can land before the press); otherwise the result is the last pass above,
           or the last air one when that pass was not the air move (below). */
        static const int low_delays[] = { 40, 42, 44, 46 };
        TM_PASS last = *out;
        for (i = 0; i < sizeof low_delays / sizeof low_delays[0]; i++) {
            TM_JOB aj;
            tm_air_job(job, low_delays[i], 1, &aj);
            tm_run_pass(&aj, guard, 0, out);
            if (out->p1_attacked && !tm_air_attack(out)) {
                g_tm.not_air |= tm_air_contact(job, guard, out);
                continue;
            }
            if (out->p1_attacked) {
                air = *out;
                have_air = 1;
            }
            if (tm_air_contact(job, guard, out)) {
                g_tm.air_low = 1;
                return;
            }
        }
        *out = last;
    }
    if (out->p1_attacked && !tm_air_attack(out)) {
        /* the pass left as the result attacked with something other than the air move: the last pass that played the air move (it
           touched nothing, or it would have been taken) stands in for it; with none, the result is a pass in which nothing was
           played, so no number is read from another move. The row is marked only when the other move touched P2 in a way the
           stand-in does not (a ground normal blocked, or hitting through the guard as "unblocked"); a chain job's air light
           normal that touched P2 as the ground one did changes nothing the row shows. */
        TM_PASS put = *out;
        if (have_air) {
            *out = air;
        } else {
            memset(out, 0, sizeof *out);
            out->range_exp = tm_range_expect(job);
            out->anim_seen = -1;
        }
        g_tm.not_air |= (put.p2_stun && !out->p2_stun) || (put.p2_block && !out->p2_block);
    }
    if (out->range_bad && have_ok) {
        *out = ok; /* the jump arc left the range for the last tries: keep the last pass that was in range (no contact) */
    }
}

/* A chain job's contact pass: the chained MP / MK has to touch P2 (chain_contact), otherwise its advantage is the whiffed move's
   and means nothing. Retry with the second press made in the light normal's hitstop (g_tm.chain_tight): a ground chain with the
   fighters pressed together, on both timer parities (g_tm.lead_ticks); an air chain on the first parity with every jump of the contact
   pass, then (except a range:far row) with the same jumps from the pushed-together stand. Returns whether the chained attack touched P2. */
static int tm_run_chain_contact_pass(const TM_JOB* job, int guard, TM_PASS* out) {
    int lead;

    tm_run_contact_pass(job, guard, out);
    if (out->chain_contact && !out->range_bad) {
        return 1;
    }
    g_tm.chain_tight = 1;
    for (lead = 0; lead < (tm_job_is_air(job) ? 1 : 2); lead++) {
        TM_PASS again;
        g_tm.lead_ticks = lead;
        if (tm_job_is_air(job)) {
            /* an air chain: the press in hitstop takes the chain on the first tick the game allows, which leaves the chained normal
               the most air, so every jump of the contact pass is tried with it, not only the job's own */
            tm_run_contact_pass(job, guard, &again);
        } else {
            tm_run_pass(job, guard, 0, &again);
        }
        if (again.chain_contact && !again.range_bad) {
            *out = again;
            break;
        }
    }
    g_tm.lead_ticks = 0;
    g_tm.chain_tight = 0;
    if (!out->chain_contact && tm_job_is_air(job) && tm_range_tag(job->setup) != TM_RANGE_FAR) {
        /* nothing above had the chained press touch P2: the same jumps from the pushed-together stand with tight timing */
        TM_PASS again;
        g_tm.air_close = 1;
        g_tm.chain_tight = 1;
        tm_run_contact_pass(job, guard, &again);
        g_tm.chain_tight = 0;
        g_tm.air_close = 0;
        if (again.chain_contact && !again.range_bad) {
            *out = again;
            g_tm.air_close_used = 1;
        }
    }
    return out->chain_contact;
}

static void tm_signed(char* dst, size_t n, int v) {
    snprintf(dst, n, "%s%d", v >= 0 ? "+" : "", v);
}

/* dm_no classification of the hit pass, in the order of the plan */
static const char* tm_reaction(const TM_PASS* p) {
    unsigned long long m = p->dm_mask;
#define DM(n) ((m >> (n)) & 1ull)
    if (DM(21)) return "HKD";
    if (DM(12)) return "Snap";
    if (DM(3) || DM(16)) return "Dizzy";
    if (DM(9)) return "Freeze";
    if (DM(2) || DM(4) || DM(8) || DM(17) || DM(18) || p->saw_down) return "KD";
    if (DM(1) || DM(7) || p->saw_air) return "Launch";
#undef DM
    return NULL;
}

/* A range-tagged job is a result only if every pass that attacked played the animation its tag expects (tm_range_expect): a pass
   in the wrong variant (the other one, or a different gap than the tag asked for) fails the whole job. Returns 1 and sets the
   failed status when one did. */
static int tm_range_fail(const TM_JOB* job, const TM_PASS* const* passes, int n, TM_RESULT* res) {
    int i;
    (void)job;
    for (i = 0; i < n; i++) {
        const TM_PASS* p = passes[i];
        if (i == 0 && p->p1_attacked && p->anim_seen < 0 && p->range_exp >= 0) {
            /* the pass that gives the numbers never played a move the tag can be checked on (a chain job whose chained normal did not
               come out: an air chain, or a press after landing): its numbers are some other move's, not a result */
            res->status = "RANGE_UNPROVEN";
            snprintf(res->note, sizeof res->note, "no_chained_anim,first=%04x,want=%04x,gap=%.0f", (unsigned)p->anim_first, (unsigned)p->range_exp,
                     p->gap_first);
            return 1;
        }
        if (p->range_bad) {
            res->status = "RANGE_MISMATCH";
            snprintf(res->note, sizeof res->note, "anim=%04x,want=%04x,gap=%.0f,dy=%.0f", (unsigned)p->anim_seen, (unsigned)p->range_exp,
                     p->gap_first, p->dy_first);
            return 1;
        }
    }
    return 0;
}

/* the proof of a range-tagged result: the animation every pass played (they all equal the expected one) */
static void tm_range_note(TM_RESULT* res, const TM_PASS* const* passes, int n) {
    int i;
    for (i = 0; i < n; i++) {
        if (passes[i]->anim_seen >= 0) {
            size_t len = strlen(res->note);
            snprintf(res->note + len, sizeof res->note - len, "%sanim=%04x", len ? "," : "", (unsigned)passes[i]->anim_seen);
            return;
        }
    }
}

/* A chain job's pass in which the second press started a move that is not a normal attack (tm_chain_out): the pass's numbers
   are that move's, so nothing in the row belongs to the chained normal. Returns 1 and sets the failed row when `p` is such a
   pass. tm_measure_job_passes tests each contact pass as soon as it has run, before any other result can return, so this
   result wins over all of them. */
static int tm_chain_special_fail(const TM_JOB* job, const TM_PASS* p, TM_RESULT* res) {
    if (!p->chain_special) {
        return 0;
    }
    res->status = "RANGE_UNPROVEN";
    snprintf(res->note, sizeof res->note, "chain_special,act=%d,anim=%04x", p->chain_special_act, (unsigned)p->chain_special_anim);
    host_log("MEASURE_MOVELIST chain_special %02x %s %s", job->char_id, job->move_id, res->note);
    res->st = res->act = res->hits = res->rec = 0;
    strcpy(res->hit, "-");
    strcpy(res->blk, "-");
    return 1;
}

/* The setup token `probe`: one pass that only shows what P2 goes through (a throw's victim), for the trace (MVC2_MEASURE_TRACE) and the
   shots (MVC2_MEASURE_SHOT): no frame data is read. P2 stands unguarded; P1 puts the job's input in, and the pass runs until P2 has been
   in the caught or hit state and has been out of it for 10 ticks, or 300 ticks. Every tick prints a `P2` line (see tm_tick); with
   MVC2_MEASURE_SHOT=n[,limit] every nth tick from the input's first is drawn. The row's status is OK, its note `probe`. */
static void tm_run_probe(const TM_JOB* job, TM_RESULT* res) {
    int f, was_stunned = 0, calm = 0, tail, noheal = 0;

    if (strstr(job->setup, TM_TOK_DUMMY) != NULL) {
        training_dummy_set_defaults(); /* the dummy:<opt>:<val> tokens below start from the default dummy */
    }
    training_dummy_set_opt(TDUMMY_OPT_GUARD, tm_setup_int(job->setup, TM_TOK_GUARD, TDUMMY_GUARD_OFF)); /* a probe leaves P2 unguarded unless the setup says guard:<n> (1 stand, 2 crouch, 3 auto) */
    {
        /* dummy:<opt>:<val>, any number of them: sets a dummy option (TDUMMY_OPT_*, in training_dummy.h order: 4 incoming, 10 assist slot,
           11 assist type, 12 assist trigger) for the pass, as the training menu would */
        const char* p;
        for (p = strstr(job->setup, TM_TOK_DUMMY); p != NULL; p = strstr(p + sizeof TM_TOK_DUMMY - 1, TM_TOK_DUMMY)) {
            int opt, val;
            if ((p == job->setup || p[-1] == ',') && sscanf(p, TM_TOK_DUMMY "%d:%d", &opt, &val) == 2) {
                training_dummy_set_opt(opt, val);
            }
        }
    }
    training_dummy_reset_runtime(0);
    if (!tm_reset_and_setup(job, 0)) {
        res->status = "NO_FIGHT"; /* the F5ERR line before it says why; not a timeout: nothing ran */
        snprintf(res->note, sizeof res->note, "reset_failed");
        return;
    }
    tm_probe_state_apply(job, &noheal);
    fm_init(&g_tm.fm);
    memset(&g_tm.tr, 0, sizeof g_tm.tr);
    if (g_tm.trace && g_tm.have_snap) {
        fprintf(tm_trace_out(), "PROBE %s start x=%.1f/%.1f vit2=%d p2: dm_flag=%d act=%d r1=%d p1: act=%d dir=%d\n", job->move_id, g_tm.snap.fighters[g_tm.p1_wn].x,
                g_tm.snap.fighters[g_tm.p2_wn].x, g_tm.snap.fighters[g_tm.p2_wn].vital, g_tm.snap.fighters[g_tm.p2_wn].dm_flag, g_tm.snap.fighters[g_tm.p2_wn].act_st,
                g_tm.snap.fighters[g_tm.p2_wn].routine_1, g_tm.snap.fighters[g_tm.p1_wn].act_st, g_tm.snap.fighters[g_tm.p1_wn].dir);
        fprintf(tm_trace_out(), "GAUGE p1=%d:%d p2=%d:%d\n", g_tm.snap.sides[0].gauge_level, g_tm.snap.sides[0].gauge, g_tm.snap.sides[1].gauge_level,
                g_tm.snap.sides[1].gauge); /* level:points at the pass's start (the gauge: token, the training's auto gauge) */
    }
    if (g_tm.trace && g_tm.have_snap) {
        int bi; /* P1's throw box and P2's catch boxes at the start: whether a throw is in reach */
        for (bi = 0; bi < g_tm.snap.box_count && bi < MVC2_TR_MAX_BOXES; bi++) {
            const MVC2_TR_BOX* b = &g_tm.snap.boxes[bi];
            if (b->kind == MVC2_TR_BOX_THROW || b->kind == MVC2_TR_BOX_CATCH) {
                fprintf(tm_trace_out(), "PROBE box %s side=%d %.0f %.0f %.0f %.0f live=%d\n", b->kind == MVC2_TR_BOX_THROW ? "throw" : "catch", b->side,
                        b->x0, b->y0, b->x1, b->y1, b->active);
            }
        }
    }
    g_tm.p2tag_at = -1;
    g_tm.p2tag_k = -1;
    if (sscanf(strstr(job->setup, TM_TOK_P2TAG) ? strstr(job->setup, TM_TOK_P2TAG) : "", TM_TOK_P2TAG "%d:%d", &g_tm.p2tag_at, &g_tm.p2tag_len) != 2) {
        g_tm.p2tag_at = -1;
    } else if (g_tm.api->set_dummy_bypass != NULL) {
        g_tm.api->set_dummy_bypass(1); /* the game reads P2's pad from the host input only while the dummy bypass is on */
    }
    g_tm.p2mash_at = -1;
    if (sscanf(strstr(job->setup, TM_TOK_P2MASH) ? strstr(job->setup, TM_TOK_P2MASH) : "", TM_TOK_P2MASH "%d:%d", &g_tm.p2mash_at, &g_tm.p2mash_len) != 2) {
        g_tm.p2mash_at = -1;
    } else if (g_tm.api->set_dummy_bypass != NULL) {
        g_tm.api->set_dummy_bypass(1);
    }
    {
        char keys[TM_KEYS] = "";
        g_tm.pbgc_delay = -1;
        g_tm.pbgc_k = -1;
        g_tm.pbgc_push = 0;
        if (sscanf(strstr(job->setup, TM_TOK_P2PBGC) ? strstr(job->setup, TM_TOK_P2PBGC) : "", TM_TOK_P2PBGC "%d:%d:%63[^,]", &g_tm.pbgc_delay, &g_tm.pbgc_len, keys) != 3) {
            g_tm.pbgc_delay = -1;
        } else {
            int chain;
            /* keys: none, a direction digit (8 jumps), buttons as in an input (LP, PP, LP+HP), or a digit then buttons (2LK) */
            const char* k = keys;
            g_tm.pbgc_keys = 0u;
            if (*k >= '1' && *k <= '9') {
                g_tm.pbgc_keys |= *k == '8' ? JVS_UP : *k == '2' ? JVS_DOWN : *k == '7' || *k == '9' ? JVS_UP : *k == '1' || *k == '3' ? JVS_DOWN : 0u;
                k++;
            }
            if (strcmp(k, "none") != 0) {
                g_tm.pbgc_keys |= tm_buttons(k, 0, &chain);
            }
        }
    }
    g_tm.p2at_n = 0;
    {
        const char* p;
        for (p = strstr(job->setup, TM_TOK_P2AT); p != NULL && g_tm.p2at_n < TM_P2AT_MAX; p = strstr(p + sizeof TM_TOK_P2AT - 1, TM_TOK_P2AT)) {
            int at, len, chain;
            char keys[TM_KEYS];
            const char* k = keys;
            if ((p != job->setup && p[-1] != ',') || sscanf(p, TM_TOK_P2AT "%d:%63[^:]:%d", &at, keys, &len) != 3) {
                continue;
            }
            g_tm.p2at[g_tm.p2at_n].at = at;
            g_tm.p2at[g_tm.p2at_n].len = len;
            g_tm.p2at[g_tm.p2at_n].dir = 0;
            if (*k >= '1' && *k <= '9') {
                g_tm.p2at[g_tm.p2at_n].dir = *k - '0';
                k++;
            }
            g_tm.p2at[g_tm.p2at_n].btn = *k != 0 && strcmp(k, "none") != 0 ? tm_buttons(k, 0, &chain) : 0u;
            g_tm.p2at_n++;
        }
        if (g_tm.p2at_n > 0 && g_tm.api->set_dummy_bypass != NULL) {
            g_tm.api->set_dummy_bypass(1); /* the game reads P2's pad from the host input only while the dummy bypass is on */
        }
    }
    g_tm.onhit_at = -1;
    g_tm.onhit_k = -1;
    {
        const char* p;
        for (p = strstr(job->setup, TM_TOK_ONHIT); p != NULL; p = strstr(p + sizeof TM_TOK_ONHIT - 1, TM_TOK_ONHIT)) {
            char keys[TM_KEYS];
            int delay, chain;
            const char* k = keys;
            if ((p != job->setup && p[-1] != ',') || sscanf(p, TM_TOK_ONHIT "%63[^:]:%d", keys, &delay) != 2) {
                continue;
            }
            g_tm.onhit_at = delay;
            g_tm.onhit_dir = 0;
            if (*k >= '1' && *k <= '9') {
                g_tm.onhit_dir = *k - '0';
                k++;
            }
            g_tm.onhit_btn = *k != 0 && strcmp(k, "none") != 0 ? tm_buttons(k, 0, &chain) : 0u;
            break;
        }
    }
    g_tm.on_n = 0;
    g_tm.set_n = 0;
    g_tm.on_due_n = 0;
    g_tm.set_err_done = 0;
    g_tm.set_job = job->move_id;
    memset(&g_tm.on_prev, 0, sizeof g_tm.on_prev);
    memset(g_tm.on_cnt, 0, sizeof g_tm.on_cnt);
    {
        /* on: / p2on: / seton:, set:, in the order the setup has them (`prev` is the chain before); tm_f5_check has refused a bad one */
        char text[TM_SETUP];
        char* tok;
        char* save = text;
        char err[192];
        snprintf(text, sizeof text, "%s", job->setup);
        while (save != NULL) {
            tok = save;
            save = strchr(tok, ',');
            if (save != NULL) {
                *save++ = 0;
            }
            if ((strncmp(tok, TM_TOK_ON, sizeof TM_TOK_ON - 1) == 0 || strncmp(tok, TM_TOK_P2ON, sizeof TM_TOK_P2ON - 1) == 0) && g_tm.on_n < TM_ON_MAX &&
                tm_on_parse(tok, &g_tm.on[g_tm.on_n], err, sizeof err)) {
                g_tm.on_n++;
            } else if (strncmp(tok, TM_TOK_SETON, sizeof TM_TOK_SETON - 1) == 0 && g_tm.on_n < TM_ON_MAX) {
                TM_SET sv;
                if (tm_set_parse(tok, &sv, &g_tm.on[g_tm.on_n], err, sizeof err)) {
                    g_tm.on_n++;
                }
            } else if (strncmp(tok, TM_TOK_SET, sizeof TM_TOK_SET - 1) == 0 && g_tm.set_n < TM_SET_MAX) {
                if (tm_set_parse(tok, &g_tm.set[g_tm.set_n], NULL, err, sizeof err)) {
                    g_tm.set_n++;
                }
            }
        }
    }
    g_tm.probe_k = 0;
    tm_shot_probe_first();
    tm_run_input(job->input, 0, 0);
    /* tail:<n> keeps the pass going until n ticks from the input's first (at most TM_TAIL_MAX; tm_f5_check refuses a longer one, so
       it is never cut here), calm or not: a glitch that shows after the hits (a ball left on a fighter, a fighter lost off
       screen) stays in the shots. Only a probe's tail goes past TM_PASS_FRAMES_HYPER; every other pass keeps its limit. */
    tail = tm_setup_int(job->setup, TM_TOK_TAIL, 0);
    for (f = 0; (f < TM_PASS_FRAMES || g_tm.probe_k < tail || tm_on_live(f)) && g_tm.have_snap; f++) {
        if (g_tm.snap.fighters[g_tm.p2_wn].in_hitstun) {
            was_stunned = 1;
            calm = 0;
        } else if (g_tm.probe_k < tail) {
            calm = 0;
        } else if (was_stunned && ++calm >= 10 && !tm_on_live(f) && ((g_tm.p2tag_at < 0 && g_tm.p2mash_at < 0) || g_tm.p2tag_k >= 200)) {
            /* with p2tag or p2mash the pass runs at least 200 ticks after P2 is first caught or hit: the counter tag's
               freeze and a tagged-out fighter's hold read as calm, though the hold goes on */
            break;
        }
        tm_tick(0u);
    }
    if (g_tm.trace && g_tm.have_snap) {
        int oi;
        for (oi = 0; oi < g_tm.on_n; oi++) {
            if (!g_tm.on[oi].fired) {
                if (g_tm.on[oi].owner == 2) {
                    fprintf(tm_trace_out(), "ON set %s never\n", g_tm.on[oi].text);
                } else {
                    fprintf(tm_trace_out(), "ON %d %s never\n", g_tm.on[oi].owner + 1, g_tm.on[oi].text);
                }
            }
        }
        fprintf(tm_trace_out(), "PROBE %s end ticks=%d vit2=%d\n", job->move_id, g_tm.probe_k, g_tm.snap.fighters[g_tm.p2_wn].vital);
    } else if (g_tm.trace && !g_tm.have_snap) {
        /* the fight is over (a knock-out ended the round): no snapshot any more; the next job's reset brings the fight back */
        fprintf(tm_trace_out(), "PROBE %s end round_over ticks=%d\n", job->move_id, g_tm.probe_k);
    }
    g_tm.probe_k = -1;
    g_tm.on_n = 0;
    g_tm.set_n = 0;
    g_tm.on_due_n = 0;
    if (g_tm.on_bypass) {
        g_tm.on_bypass = 0; /* the dummy bypass is given back just below */
    }
    if (noheal && g_tm.api->set_char_state != NULL) {
        g_tm.api->set_char_state(0, MVC2_CS_TRAINING_KO, 0, 0); /* the training's no-knock-out rule back on for the next job */
    }
    tm_rule_restore(); /* rule: / tropt: back to what the game held before the pass */
    if (g_tm.fill_held) {
        int a = 0, b = 0;
        g_tm.api->set_char_state(0, MVC2_CS_FILL_WORKS, -1, 0); /* the works fillworks: took go back to the pool */
        g_tm.fill_held = 0;
        if (g_tm.trace && g_tm.api->get_char_state != NULL && g_tm.api->get_char_state(0, MVC2_CS_FILL_WORKS, &a, &b)) {
            fprintf(tm_trace_out(), "F5 fillworks end held=%d work_rest_cnt=%d\n", a, b);
        }
    }
    g_tm.hover = 0; /* pos: with a height held P2 in the air */
    g_tm.hover_held = 0;
    g_tm.hover_done = 0;
    g_tm.p2_bits = 0u;
    g_tm.p2tag_at = -1;
    g_tm.p2mash_at = -1;
    g_tm.pbgc_delay = -1;
    g_tm.pbgc_k = -1;
    g_tm.p2at_n = 0;
    g_tm.onhit_at = -1;
    g_tm.onhit_k = -1;
    if (g_tm.api->set_dummy_bypass != NULL) {
        g_tm.api->set_dummy_bypass(0); /* the probe's p2: token took P2's pad: give it back */
    }
    g_tm.shot_next = 0;
    res->status = was_stunned ? "OK" : "NO_ATTACK";
    res->st = res->act = res->hits = res->rec = -1;
    snprintf(res->note, sizeof res->note, "probe");
}

/* The fallback of an air chain row whose every pass against a standing P2 failed (chain_not_air): the light air normal reaches a standing
   Ryu only on the last frame of the fall, with its box still on at the landing (Zangief's j.LP touches his torso at y = -2, clk 9 of a
   box that lasts clk 7..10), so P1 has landed before the second press and the chained normal comes out on the floor. The same jumps are
   tried against an airborne P2 (the setup token p2:8 holds him up on the pad: his hurtboxes are then in the light normal's reach
   while P1 is still high). P2's contact in the air says nothing about hit or block advantage (a juggle, no block), so those stay "-"
   and the active frames and recovery stay the generator's; what the pass proves is the chained animation's own startup
   (tm_chain_startup: the light normal, a new air animation, and its box all touched P2). Returns 1 and fills `res` when it did. */
static int tm_air_dummy_chain(const TM_JOB* job, TM_RESULT* res) {
    TM_JOB aj = *job;
    TM_PASS up;
    size_t n = strlen(aj.setup);
    int try;

    if (tm_setup_has(job->setup, TM_TOK_P2) || tm_range_tag(job->setup) != TM_RANGE_NONE) {
        return 0;
    }
    snprintf(aj.setup + n, sizeof aj.setup - n, "%s" TM_TOK_P2 "8", n ? "," : "");
    /* Try 1 needs the chained normal to touch the airborne P2 too. Try 2 (g_tm.air_dummy == 2), for a row whose chained box finds nothing
       (the light normal's hit has knocked P2 out of its reach), takes the chained animation's first box without a contact: it began in
       the air after a light normal that touched, so it is the chain's own animation, and its startup does not depend on a hit. */
    for (try = 1; try <= 2; try++) {
        g_tm.air_dummy = try;
        tm_run_chain_contact_pass(&aj, TDUMMY_GUARD_OFF, &up);
        g_tm.air_dummy = 0;
        g_tm.p2_bits = 0u;
        if (g_tm.api->set_dummy_bypass != NULL) {
            g_tm.api->set_dummy_bypass(0); /* the p2: token took P2's pad (tm_reset_and_setup): give it back, as the probe does, or the next job's P2 stays on the host pad */
        }
        g_tm.not_air = 0; /* contacts put aside on the way (a press from the floor that touched the airborne P2) say nothing about the row, whose note says air_dummy */
        if (up.chain_contact && !up.range_bad && !up.chain_special && up.chain_st > 0) {
            break;
        }
    }
    if (try > 2) {
        return 0;
    }
    memset(res, 0, sizeof *res);
    res->status = "OK";
    res->st = up.chain_st;
    strcpy(res->hit, "-");
    strcpy(res->blk, "-");
    snprintf(res->note, sizeof res->note, "st_from_hit,keep_act,keep_rec,chain,air_dummy%s", try == 2 ? ",chain_whiffed" : "");
    return 1;
}

/* The setup token `contact_move`: the move runs until it reaches P2 (Juggernaut's Headcrush charges until it has hit 3 to 7
   times, src/s_pl29.c headcrush_rush; only a wall before the first hit or 80 ticks stop it sooner), so it touches P2 from every
   gap and no pass whiffs it (contact_cut). The contact pass, from the job's own gap, is then the move as it is used: its own clock
   (hitstop and a super freeze do not count) gives the startup, the active span from the first box to the last box (the charge's
   travel and the finishing hit, so it holds for that gap and the fewest hits) and the recovery after the last box. The recovery is
   taken only when the move's clock reads the same one in the first whiff pass, the widest-gap pass and the contact pass: the gap
   changes the travel, never what follows the last box. Returns 0 (the generator keeps its computed active and recovery) when the
   token is absent or the three disagree. */
static int tm_contact_move(const TM_JOB* job, const TM_PASS* whiff, const TM_PASS* hit, int apart_rec) {
    int rec;
    if (!tm_setup_has(job->setup, TM_TOK_CONTACT_MOVE) || hit->move_first_box <= 0 || !hit->chain_ok || whiff->move_first_box <= 0 || apart_rec < 0) {
        return 0;
    }
    rec = hit->move_frames - hit->move_last_box;
    return rec > 0 && whiff->move_frames - whiff->move_last_box == rec && apart_rec == rec;
}

static void tm_measure_job_passes(const TM_JOB* job, TM_RESULT* res) {
    TM_PASS whiff, hit, blk;
    const TM_PASS* src;
    const char* tag;
    int do_block, chain, use_whiff, any_started, chain_whiffed = 0;
    int far_whiff = 0, far_clock = 0, contact_cut = 0, pass_timeout;
    int apart_rec = -1; /* the widest-gap pass's recovery on the move's own clock (tm_contact_move), -1 when that pass was not run */
    int hyper = strcmp(job->sec, "HYPER") == 0;
    const TM_PASS* checked[3]; /* the passes whose range proof stands for this job (tm_range_fail) */
    int nchecked = 0;
    TM_PASS early;
    int until_land = 0; /* the box lasts until the landing (see tm_early_pass) */

    memset(res, 0, sizeof *res);
    strcpy(res->hit, "-");
    strcpy(res->blk, "-");
    if (tm_setup_has(job->setup, TM_TOK_SKIP)) {
        res->status = "SKIP";
        return;
    }
    if (tm_setup_has(job->setup, TM_TOK_PROBE)) {
        tm_run_probe(job, res);
        return;
    }
    if (tm_setup_has(job->setup, TM_TOK_CONTROL_PHASE)) {
        int phase = tm_setup_int(job->setup, TM_TOK_CONTROL_PHASE, -1);
        if (!hyper || phase <= 0 || phase > UCHAR_MAX) {
            res->status = "SKIP";
            snprintf(res->note, sizeof res->note, "invalid_control_phase");
            return;
        }
    }
    if (tm_setup_has(job->setup, TM_TOK_CONTROL_ENTRY) && !tm_setup_has(job->setup, TM_TOK_CONTROL_PHASE)) {
        /* control_entry moves the control_phase release to the entry snapshot: alone it names no phase */
        res->status = "SKIP";
        snprintf(res->note, sizeof res->note, "invalid_control_entry");
        return;
    }
    if (tm_setup_has(job->setup, TM_TOK_NON_ATTACK)) {
        /* no hitbox (a warp, a buff, a teleport): the time from the first frame P1 cannot act until it can again */
        TM_PASS np;
        tm_run_pass(job, TDUMMY_GUARD_OFF, 0, &np);
        if (strcmp(job->sec, "HYPER") == 0 && !np.saw_super) {
            /* the hyper never started: the busy time is that of the normals its presses came out as (Sakura's Shun Goku Satsu, whose
               command table the game never completes with four presses: com_shungoku, src/s_pl22.c:78, read by com_seq_sw one word past
               its end), not of the move */
            res->status = "NO_ATTACK";
            snprintf(res->note, sizeof res->note, "non_attack,hyper_not_started");
            return;
        }
        if (np.busy_done) {
            res->status = "OK";
            res->st = res->act = res->hits = -1;
            res->rec = np.busy_frames;
            snprintf(res->note, sizeof res->note, "non_attack");
        } else if (np.busy_started || np.timed_out) {
            res->status = "TIMEOUT";
            snprintf(res->note, sizeof res->note, "non_attack,timeout");
        } else {
            res->status = "NO_ATTACK";
            snprintf(res->note, sizeof res->note, "non_attack,input_not_accepted");
        }
        return;
    }
    chain = tm_job_is_chain(job);

    /* The frame meter drops the first active frame when the move connects (hitstop wins over the box check),
       so startup, active, hits and recovery come from a pass where P2 is out of reach. */
    tm_run_pass(job, TDUMMY_GUARD_OFF, 1, &whiff);
    if (!chain && tm_range_tag(job->setup) == TM_RANGE_NONE && whiff.started && whiff.p2_stun && whiff.p1_hitstop) {
        /* P1 itself went into hitstop in the whiff pass: the move's own body reached P2 from the 427 gap (a shot that hits does not
           stop P1, see TM_TRACK.p1_hitstop), so the pass timed a hit (the frame meter drops the
           contact's frames, and a move that changes after a hit, Servbot's Bull Charge, runs its hit recovery): measure again from
           the widest gap the screen allows. A pass that still touches P2 is read from the move's own clock when that clock agrees with
           the first whiff pass's (far_clock); when it does not, or the pass is not the move, the row is read from the contact pass
           with its active and recovery frames marked as cut (contact_cut). */
        TM_PASS apart;
        int same;
        tm_run_pass(job, TDUMMY_GUARD_OFF, TM_FAR_APART, &apart);
        if (apart.move_first_box > 0) {
            apart_rec = apart.move_frames - apart.move_last_box;
        }
        /* The pass counts only if it played the move: its first attacking animation is the one of the 427 pass, the test
           tm_early_pass makes of its own extra pass. From the widest gap a motion command can come out as the plain normal of its
           button (Magneto's Disruptor read as the 3/3/3/9 of his 5LP); one way the game drops a motion there is lever_clear
           (src/pl_sub.c:1164, 1235), which wipes the lever of a fighter held at the camera's edge. */
        same = apart.started && apart.p1_attacked && apart.anim_first == whiff.anim_first;
        if (same && (!apart.p2_stun || tm_whiff_stunned_by_shot(&apart))) {
            whiff = apart;
            far_whiff = 1;
        } else if (same && apart.move_first_box > 0 && apart.move_first_box == whiff.move_first_box &&
                   apart.move_last_box == whiff.move_last_box && apart.move_frames == whiff.move_frames && apart.box_frames == whiff.box_frames) {
            /* P2 is touched from the widest gap too, but the move's own clock (hitstop and a super freeze do not count) reads the same
               boxes and the same length from both gaps: the contact, which came at another point of the move each time, does not
               change it (a dash that carries on through P2). That clock is the move, read as a multi-part move is (far_clock) */
            whiff = apart;
            far_clock = 1;
        } else {
            contact_cut = 1;
        }
    }
    /* the whiff pass is the job's own jump: the state it attacked in is the air move's, which every contact pass must play */
    g_tm.air_act = tm_job_is_air(job) && whiff.p1_attacked && whiff.dy_first > TM_AIR_DY ? whiff.act_first : -1;
    if (chain) {
        tm_run_chain_contact_pass(job, TDUMMY_GUARD_OFF, &hit);
    } else {
        tm_run_contact_pass(job, TDUMMY_GUARD_OFF, &hit);
    }
    if (hyper && !whiff.saw_super && !hit.saw_super) {
        /* neither pass saw a super freeze or N_SUPER after the setup: the input did not start the hyper, so every number the passes
           read belongs to the normals it came out as */
        res->status = "NO_ATTACK";
        snprintf(res->note, sizeof res->note, "hyper_not_started");
        return;
    }
    if (chain && tm_chain_special_fail(job, &hit, res)) {
        return;
    }
    if (!chain) {
        checked[nchecked++] = &whiff;
    }
    checked[nchecked++] = &hit;
    if (tm_range_fail(job, checked, nchecked, res)) {
        return;
    }
    any_started = whiff.started || hit.started;
    if (!any_started && (whiff.first_box_idx > 0 || hit.first_box_idx > 0)) {
        /* the move connects on its first attack frame, so hitstop hides it from the frame meter (Strider's Gram dashes
           into P2 from any distance): the startup is the attack frame of the first box, the rest is not observed */
        const TM_PASS* sp = whiff.first_box_idx > 0 ? &whiff : &hit;
        res->status = "OK";
        res->st = sp->first_box_idx;
        snprintf(res->note, sizeof res->note, "st_only,keep_act,keep_rec");
        tm_range_note(res, checked, nchecked);
        if (hit.p2_stun && tm_reaction(&hit) != NULL) {
            snprintf(res->hit, sizeof res->hit, "%s", tm_reaction(&hit));
        }
        return;
    }
    if (!any_started) {
        if (!hit.p1_attacked && !whiff.p1_attacked) {
            res->status = "NO_ATTACK";
            snprintf(res->note, sizeof res->note, "input_not_accepted");
        } else if (hit.timed_out || whiff.timed_out) {
            res->status = "TIMEOUT";
            snprintf(res->note, sizeof res->note, "timeout");
        } else {
            res->status = "NO_ATTACK";
            snprintf(res->note, sizeof res->note, "no_hitbox");
        }
        return;
    }
    /* a chain needs a hit: on a whiff the second press just starts another plain attack, whose number differs from the
       first, so whiff.chain_ok proves nothing. A chain job always reads the hit pass. */
    use_whiff = whiff.started && (!whiff.p2_stun || tm_whiff_stunned_by_shot(&whiff) || far_clock) && !chain;
    src = use_whiff ? &whiff : &hit;
    if (!chain && use_whiff && src->land_seen && src->land_air && src->land_prev_atk && src->land_prev_box && tm_early_pass(job, src, &early)) {
        if (early.land_seen && early.land_air && early.land_prev_atk && early.land_prev_box) {
            until_land = 1; /* still on at the floor although pressed early: it does not end by itself */
        } else {
            src = &early; /* a finite box the floor cut in the first pass: the early pass has all of it */
        }
    }
    res->status = "OK";
    pass_timeout = (whiff.started && whiff.timed_out) ||
                   (hit.started && hit.timed_out) || (src->started && src->timed_out);
    res->st = src->st;
    res->act = src->act;
    res->hits = src->hits;
    res->rec = src->rec;
    if (!chain && (src->chain_ok || far_clock) && src->move_first_box > 0) {
        /* a multi-part move (Shoryuken, an overhead with a second hit): the frame meter starts a new move whenever the
           attack number changes, so its last hit overwrites the startup. Read the whole move from the move's own clock
           (hitstop and a super freeze do not count), first box to last box. */
        res->st = src->move_first_box;
        res->act = src->move_last_box - src->move_first_box + 1;
        res->hits = src->box_frames;
        if (!far_clock) {
            res->rec = src->move_frames - src->move_last_box;
        }
    }
    if (!use_whiff && !chain && strcmp(job->sec, "HYPER") != 0 && src == &hit && hit.first_box_st > 0 && hit.first_box_hs && res->st != hit.first_box_st) {
        /* the contact came on the first box's first frame and no box frame followed it: hitstop hid the whole first part from
           the frame meter, which timed a later box or shot (Amingo's 2HP has two sets of boxes, Cable's 5HP a shot after the
           gun butt). The first box's frame on the move's own clock (hitstop and a super freeze before it do not count) is the
           startup, the same reading as st_only; the active frames it cannot see are left to the generator. A move whose meter
           startup already equals it is left alone, and so is a hyper: its super freeze makes the meter's and the move clock's
           startups differ for a reason that has nothing to do with hitstop hiding a box. */
        res->st = hit.first_box_st;
        res->hits = res->act = 0;
    }
    if (tm_setup_has(job->setup, TM_TOK_POINT_BLANK) && use_whiff && hit.first_box_idx > 0 && hit.first_box_idx < res->st) {
        /* a move that runs up to P2 (Cable's Crackdown dash stops within 90 units, s_pl17.c crackdown_dash): the whiff pass from far
           away is the longest it can be and the contact pass ends the dash at once. The page lists the point-blank startup, from
           the contact pass's first attack frame; the rest is the same in both and is read from the whiff pass, which hitstop does
           not cut */
        res->st = hit.first_box_idx;
        strncat(res->note, res->note[0] ? ",point_blank" : "point_blank", sizeof res->note - strlen(res->note) - 1);
    }
    if (chain) {
        /* the frame meter's startup is the last normal it saw, and it never sees a chained box that comes out in the contact's
           hitstop: the light normal's startup would stand in for the chained one. Report the chained animation's own startup
           when the chain is proven, otherwise none (the generator keeps its computed one). */
        res->st = src->chain_st;
    }
    if (!use_whiff) {
        /* from the hit pass the contact ends the active frames (hitstop), and a move cut short can read 0 recovery:
           the generator keeps its computed value for a field flagged keep_<field> */
        snprintf(res->note, sizeof res->note, "st_from_hit");
        if (chain) {
            strncat(res->note, ",keep_act", sizeof res->note - strlen(res->note) - 1);
        }
        if (src->rec == 0) {
            strncat(res->note, ",keep_rec", sizeof res->note - strlen(res->note) - 1);
        }
        if (contact_cut && tm_contact_move(job, &whiff, &hit, apart_rec)) {
            /* a move that runs until it reaches P2 has no whiff to time: the contact pass's own clock is the move (tm_contact_move) */
            strncat(res->note, ",contact_cut,contact_move", sizeof res->note - strlen(res->note) - 1);
        } else if (contact_cut) {
            /* the move's body touched P2 from the widest gap too: the contact's hitstop cut the active frames, and the recovery may be a hit
               branch's, so neither is the whiffed move's (the generator keeps its computed values) */
            strncat(res->note, ",contact_cut", sizeof res->note - strlen(res->note) - 1);
            if (!strstr(res->note, "keep_act")) {
                strncat(res->note, ",keep_act", sizeof res->note - strlen(res->note) - 1);
            }
            if (!strstr(res->note, "keep_rec")) {
                strncat(res->note, ",keep_rec", sizeof res->note - strlen(res->note) - 1);
            }
        }
    } else if (far_whiff || far_clock) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%s%s", n ? "," : "", far_clock ? "far_clock" : "far_whiff");
        if (far_clock && !strstr(res->note, "keep_rec")) {
            /* the move's clock counts attacking frames only, so it cannot time a recovery made of idle frames: the meter's recovery
               stands as read and the generator keeps its computed one */
            n = strlen(res->note);
            snprintf(res->note + n, sizeof res->note - n, ",keep_rec");
        }
    }
    if (src->land_seen && src->land_prev_atk) {
        /* P1 landed from an attacking frame: the jump's arc, not the move, ended the last part it timed, so its recovery is the
           generator's. A box that was still on at the landing leaves active frames to the generator too (until_land) only when the
           early pass proved it does not end by itself; otherwise the measured active frames stand as they were */
        size_t n = strlen(res->note);
        if (until_land) {
            if (!strstr(res->note, "keep_act")) {
                snprintf(res->note + n, sizeof res->note - n, "%skeep_act", n ? "," : "");
                n = strlen(res->note);
            }
            snprintf(res->note + n, sizeof res->note - n, "%suntil_land", n ? "," : "");
            n = strlen(res->note);
        }
        if (!strstr(res->note, "keep_rec")) {
            snprintf(res->note + n, sizeof res->note - n, "%skeep_rec", n ? "," : "");
        }
    }
    if (res->st <= 0) {
        /* the frame meter never saw a startup (a chain normal that comes out already attacking): keep the computed one */
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%skeep_st", n ? "," : "");
    }
    if (res->act <= 0 && !strstr(res->note, "keep_act")) {
        /* no active frame was seen (a shot that spawns on the last frame of its startup, Cable's Crackdown LK): keep the computed one */
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%skeep_act", n ? "," : "");
    }
    tag = hit.p2_stun ? tm_reaction(&hit) : NULL;
    if (!hit.p2_stun) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%swhiffed", n ? "," : "");
    } else if (chain && !hit.chain_contact) {
        chain_whiffed = 1; /* only the light normal connected: its reaction and advantage are not the MP / MK's, so the hit stays "-" */
    } else if (tag != NULL) {
        snprintf(res->hit, sizeof res->hit, "%s", tag);
    } else if (hit.has_adv) {
        tm_signed(res->hit, sizeof res->hit, hit.adv);
    }
    if (chain) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%schain", n ? "," : "");
    }

    do_block = strcmp(job->guard, "none") != 0;
    if (do_block) {
        int g = strcmp(job->guard, "stand") == 0   ? TDUMMY_GUARD_STAND
                : strcmp(job->guard, "crouch") == 0 ? TDUMMY_GUARD_CROUCH
                                                    : TDUMMY_GUARD_AUTO;
        if (chain) {
            tm_run_chain_contact_pass(job, g, &blk);
            if (tm_chain_special_fail(job, &blk, res)) {
                return;
            }
        } else {
            tm_run_contact_pass(job, g, &blk);
        }
        if (chain && blk.p2_block && !blk.chain_contact) {
            chain_whiffed = 1; /* the light normal was blocked but the chained attack never touched P2, even close and pressed early: no block advantage to read */
        } else if (blk.p2_block && blk.has_adv) {
            tm_signed(res->blk, sizeof res->blk, blk.adv);
        } else if (blk.started && !blk.p2_block) {
            size_t n = strlen(res->note);
            snprintf(res->note + n, sizeof res->note - n, "%sunblocked", n ? "," : "");
        }
        pass_timeout |= blk.started && blk.timed_out;
    }
    if (pass_timeout) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%spass_timeout", n ? "," : "");
    }
    if (tm_setup_has(job->setup, TM_TOK_NO_IDLE)) {
        /* P1 stays in a form routine that never reports actionable (the giant monkey, 240 frames): the meter's recovery runs on to
           the end of the form and every advantage is counted from there, so none of them says anything about the move. The
           generator keeps its computed recovery and advantages; a reaction name (KD) is the dummy's own and stays. */
        if (!strstr(res->note, "keep_rec")) {
            size_t n = strlen(res->note);
            snprintf(res->note + n, sizeof res->note - n, "%skeep_rec", n ? "," : "");
        }
        if (tag == NULL) {
            strcpy(res->hit, "-");
        }
        strcpy(res->blk, "-");
    }
    if (chain_whiffed) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%schain_whiffed", n ? "," : "");
    }
    if (chain && !hit.chain_contact) {
        /* a chain whose hit pass never had the chained press touch P2 (an air chain: the light normal whiffed and the press came out
           on the ground, or it whiffed; a ground chain: the light normal whiffed, Cammy's 5LK over a standing Ryu, and the pass timed
           the light normal alone): the pass's recovery and active frames are not the chained move's, so they are not reported (the
           generator keeps its computed ones); a block pass that did prove the move still gives its advantage */
        size_t n = strlen(res->note);
        res->act = res->hits = res->rec = 0;
        if (!strstr(res->note, "keep_rec")) {
            snprintf(res->note + n, sizeof res->note - n, "%skeep_rec", n ? "," : "");
            n = strlen(res->note);
        }
        if (!strstr(res->note, "keep_act")) {
            snprintf(res->note + n, sizeof res->note - n, "%skeep_act", n ? "," : "");
        }
    }
    if (tm_range_expect(job) >= 0) {
        if (do_block) {
            checked[nchecked++] = &blk;
        }
        if (tm_range_fail(job, checked, nchecked, res)) {
            res->st = res->act = res->hits = res->rec = 0;
            strcpy(res->hit, "-");
            strcpy(res->blk, "-");
            return;
        }
        tm_range_note(res, checked, nchecked);
    }
    if (chain && tm_job_is_air(job) && !hit.chain_contact && !(do_block && blk.chain_contact)) {
        /* no pass had the chained press come out in the air and touch P2: a press that came out on the ground after the light normal
           whiffed is a standing normal, so nothing in this row belongs to the air move. Last resort: the same jumps against an
           airborne P2 (tm_air_dummy_chain), which only a row that failed every standing attempt reaches */
        unsigned first = (unsigned)(whiff.p1_attacked ? whiff.anim_first : hit.anim_first);
        if (tm_air_dummy_chain(job, res)) {
            return;
        }
        res->status = "RANGE_UNPROVEN";
        snprintf(res->note, sizeof res->note, "chain_not_air,first=%04x", first);
        res->st = res->act = res->hits = res->rec = 0;
        strcpy(res->hit, "-");
        strcpy(res->blk, "-");
    } else if (chain && res->st <= 0 && strcmp(res->hit, "-") == 0 && strcmp(res->blk, "-") == 0) {
        /* the chained normal never touched P2 in any contact pass: no startup (chain_st), no hit or block advantage. What is left (the
           light normal's recovery, a whiffed pass's active frames) says nothing about the chained move, so this is not a result:
           the generator keeps its row as computed */
        res->status = "RANGE_UNPROVEN";
        snprintf(res->note, sizeof res->note, "chain_not_touched,first=%04x", (unsigned)hit.anim_first);
        res->st = res->act = res->hits = res->rec = 0;
    }
}

/* Whether MVC2_MEASURE_JOB (a list of move id fragments) names this job; with no list every job is traced. */
static int tm_trace_job(const TM_JOB* job) {
    const char* p = g_tm.trace_jobs;
    if (p == NULL || *p == 0) {
        return 1;
    }
    while (*p) {
        size_t n = strcspn(p, ",");
        char frag[TM_ID_FIELD]; /* a fragment of a move id: a longer one cannot be in it (a longer id is refused by tm_parse_jobs) */
        snprintf(frag, sizeof frag, "%.*s", (int)(n < sizeof frag - 1 ? n : sizeof frag - 1), p);
        if (frag[0] != 0 && strstr(job->move_id, frag) != NULL) {
            return 1;
        }
        p += n;
        if (*p == ',') {
            p++;
        }
    }
    return 0;
}

/* One job. A job in which tm_chain_press held a press back from a mash special carries mash_spaced in its note: its presses
   differ from the 3-tick ones every other chain job has. A wait in any pass of the job marks the row, the whiff pass included,
   although a chain job takes no number from that pass. */
/* MVC2_MEASURE_REFIRE=1: after a job's passes, P1 puts the job's motion in again (a 3-step motion + the job's button) to see whether the
   special can be thrown again: first as soon as P1 is free (a shot of its own may still be out), then once its projectile box has been
   gone for 5 ticks. The result goes to the trace (REFIRE lines); the job's own row is already made. */
static int tm_refire_try(const char* tag, uint32_t btn) {
    int started = 0, i;
    tm_hold(2, 0, 2);
    tm_hold(1, 0, 2);
    tm_hold(4, btn, 3);
    for (i = 0; i < 8 && !started; i++) {
        tm_tick(0u);
        started = g_tm.have_snap && g_tm.snap.fighters[g_tm.p1_wn].act_st == 21;
    }
    fprintf(tm_trace_out(), "REFIRE %s special_started=%d proj=%d\n", tag, started,
            g_tm.have_snap ? g_tm.snap.fighters[g_tm.p1_wn].has_proj_box : -1);
    return started;
}

static void tm_refire_wait_free(void) {
    int i;
    for (i = 0; i < 150; i++) {
        tm_tick(0u);
        if (g_tm.have_snap && g_tm.snap.fighters[g_tm.p1_wn].act_st != 21 && i > 3) {
            break;
        }
    }
}

static void tm_refire_probe(const TM_JOB* job) {
    const char* plus = strchr(job->input, '+');
    int chain = 0, i, gone = 0, waited = 0;
    uint32_t btn = tm_buttons(plus != NULL ? plus + 1 : "LP", 0, &chain);

    tm_refire_wait_free();
    fprintf(tm_trace_out(), "REFIRE %s free: proj=%d\n", job->move_id, g_tm.have_snap ? g_tm.snap.fighters[g_tm.p1_wn].has_proj_box : -1);
    if (tm_refire_try("A (as soon as P1 is free)", btn)) {
        tm_refire_wait_free();
    }
    for (i = 0; i < 400 && gone < 5; i++, waited++) {
        tm_tick(0u);
        gone = g_tm.have_snap && g_tm.snap.fighters[g_tm.p1_wn].has_proj_box ? 0 : gone + 1;
    }
    fprintf(tm_trace_out(), "REFIRE %s projectile box gone after %d more ticks\n", job->move_id, waited);
    tm_refire_try("B (5 ticks after the projectile box is gone)", btn);
    tm_refire_wait_free();
}

/* The outcome of the move against an opponent in the air, for the check of what the data says about it (air_hit_rules, a bounce
   that needs an airborne opponent, the reaction table's row for the air stance): one more contact pass with the guard off and P2
   hanging in his jump (g_tm.hover). The result is the reaction's name as the hit column gives it (HKD, KD, Launch ...), or "-" when the
   move did not touch him there (a low attack, a throw) or touched him before he hung. Only a job with a result is tried, and never a
   job that already moves P2's stick or has no attack. */
static void tm_air_outcome(const TM_JOB* job, TM_RESULT* res) {
    TM_JOB aj = *job;
    TM_PASS up;
    size_t n = strlen(aj.setup);
    int chain = tm_job_is_chain(job);
    int low = g_tm.air_low, not_air = g_tm.not_air, close_used = g_tm.air_close_used;

    if (res->status == NULL || strcmp(res->status, "OK") != 0 || host_env_str("MVC2_MEASURE_NO_AIR") != NULL || tm_setup_has(job->setup, TM_TOK_P2) ||
        tm_setup_has(job->setup, TM_TOK_PROBE) || tm_setup_has(job->setup, TM_TOK_NON_ATTACK) || tm_setup_has(job->setup, TM_TOK_CLOSE_IN)) {
        return;
    }
    snprintf(aj.setup + n, sizeof aj.setup - n, "%s" TM_TOK_P2 "8", n ? "," : "");
    g_tm.hover = TM_HOVER_Y;
    g_tm.air_dummy = 1;
    if (chain) {
        tm_run_chain_contact_pass(&aj, TDUMMY_GUARD_OFF, &up);
    } else {
        tm_run_contact_pass(&aj, TDUMMY_GUARD_OFF, &up);
    }
    g_tm.hover = 0;
    g_tm.hover_held = 0;
    g_tm.air_dummy = 0;
    g_tm.p2_bits = 0u;
    if (g_tm.api->set_dummy_bypass != NULL) {
        g_tm.api->set_dummy_bypass(0); /* the p2: token took P2's pad: give it back, as tm_air_dummy_chain does */
    }
    g_tm.air_low = low; /* what this pass found on its way says nothing about the row's own notes */
    g_tm.not_air = not_air;
    g_tm.air_close_used = close_used;
    strcpy(res->air, "-");
    if (up.p2_stun && up.p2_air_hit && (!chain || up.chain_contact)) {
        const char* tag = tm_reaction(&up);
        snprintf(res->air, sizeof res->air, "%s", tag != NULL ? tag : "Hit");
    }
    if (g_tm.trace) {
        fprintf(tm_trace_out(), "AIR %s stun=%d air_hit=%d chain=%d/%d mask=%llx down=%d -> %s\n", job->move_id, up.p2_stun, up.p2_air_hit, chain,
                up.chain_contact, up.dm_mask, up.saw_down, res->air);
    }
}

/* The outcome of the move against an opponent lying down: one more pass with P2 laid down (g_tm.lie), and the reaction he is in right
   after the move's first hit on him, named as the generator names it (OTG for the hit on a lying fighter, dm_air, which nearly every
   reaction is there: dm_tbl's fourth row, src/pl_dmg.c). "-" when the move did not touch him: most standing and air attacks pass over
   a lying body. An air job tries the jumps of its contact pass until one touches. Not tried for the jobs tm_air_outcome leaves out,
   nor for a chain job: the light normal's hit is the one a lying P2 takes, and after it nothing more hits him (down_hit_flag). */
static void tm_down_outcome(const TM_JOB* job, TM_RESULT* res) {
    static const int delays[] = { 30, 36, 40, 44, 24, 4 };
    TM_PASS up;
    size_t i;
    int air = tm_job_is_air(job);
    int low = g_tm.air_low, not_air = g_tm.not_air, close_used = g_tm.air_close_used;

    if (res->status == NULL || strcmp(res->status, "OK") != 0 || host_env_str("MVC2_MEASURE_NO_DOWN") != NULL || tm_setup_has(job->setup, TM_TOK_P2) ||
        tm_setup_has(job->setup, TM_TOK_PROBE) || tm_setup_has(job->setup, TM_TOK_NON_ATTACK) || tm_setup_has(job->setup, TM_TOK_CLOSE_IN) ||
        tm_job_is_chain(job)) {
        return;
    }
    g_tm.lie = 1;
    if (!air) {
        tm_run_pass(job, TDUMMY_GUARD_OFF, 0, &up);
    } else {
        for (i = 0; i < sizeof delays / sizeof delays[0]; i++) {
            TM_JOB aj;
            tm_air_job(job, delays[i], 1, &aj);
            tm_run_pass(&aj, TDUMMY_GUARD_OFF, 0, &up);
            if (up.p2_down_hit && tm_air_attack(&up)) {
                break;
            }
            up.p2_down_hit = 0; /* a press that came out on the floor is another move */
        }
    }
    g_tm.lie = 0;
    g_tm.lie_held = 0;
    g_tm.air_low = low;
    g_tm.not_air = not_air;
    g_tm.air_close_used = close_used;
    strcpy(res->down, "-");
    if (up.p2_down_hit) {
        int dm = up.p2_down_hit - 1;
        if (dm == 24) {
            strcpy(res->down, "OTG");
        } else if (dm == 12) {
            strcpy(res->down, "Snap");
        } else if (dm == 5 || dm == 6) {
            strcpy(res->down, "Hold");
        } else {
            snprintf(res->down, sizeof res->down, "DM%d", dm);
        }
    }
    if (g_tm.trace) {
        fprintf(tm_trace_out(), "DOWN %s hit=%d -> %s\n", job->move_id, up.p2_down_hit, res->down);
    }
}

/* Every job starts as clean as the run's first. What a pass leaves behind in the game is more than the fields a token wrote: the
   random numbers, the frame counters (Sys->game_timer0's parity decides which side the game handles first, src/pl_team.c:442),
   the computer's flag a `set:` handed P2 (cpu_flag), the training's options, the gauge. The run's first reset is also not the
   later ones: training_host_frame reseeds the random numbers and zeroes game_timer0 only once the harness has set the turbo
   bypass (src/dc/training_api.c), so a first job started from the boot's own state and the jobs after it from
   the reseeded one (the p2at back press that guarded in the first job and not in the second, bead 0cra.41 and the first-job
   parts of 0cra.40). So the game's whole state (savestate_save, the one the training's slots keep) is taken at the end of
   tm_boot, before the first reset, and each job, the first too, loads it back, the way the training's own state load does
   (training_slot_load): the game starts every job where the first one started. The port's side follows: the dummy's options and
   its runtime go back to the defaults, the harness's per-pass variables to their start values, and the front end's count of
   frames drawn to 0 (a job's shots are numbered from 1, tm_shot_job). Returns 1 when the job starts clean, else 0 with an F5ERR
   line (no state was saved, or the load was refused) and the job runs from where the jobs before it left the game.
   A sweep's pass calls this too (tm_measure_job): one function is what "a fresh job" means. The trace gets `CLEAN game_hash=<hex>`
   (savestate_game_hash, the game's RAM and data after the load), the same at every job's start. */
static int tm_job_clean(const TM_JOB* job) {
    int ok = 0;

    if (g_tm.clean == NULL) {
        tm_f5_err(job, "clean: no game state was kept at the boot, the job starts from where the jobs before it left the game");
    } else if (!savestate_load(g_tm.clean)) {
        tm_f5_err(job, "clean: the game refused the state kept at the boot, the job starts from where the jobs before it left the game");
    } else {
        sdl_audio_notify_rollback();
        g_tm.turbo = 0; /* it was off at the boot */
        ok = 1;
    }
    training_dummy_set_defaults();
    training_dummy_set_persist(0); /* the dummy's runtime and its random numbers back to the run's start */
    g_tm.have_snap = 0;
    g_tm.air_dummy = 0;
    g_tm.hover = g_tm.hover_held = g_tm.hover_done = 0;
    g_tm.lie = g_tm.lie_held = g_tm.lie_done = 0;
    g_tm.p2_bits = 0u;
    g_tm.p2tag_at = g_tm.p2mash_at = g_tm.pbgc_delay = g_tm.onhit_at = -1;
    g_tm.p2tag_k = g_tm.pbgc_k = g_tm.onhit_k = -1;
    g_tm.pbgc_push = 0;
    g_tm.p2at_n = 0;
    g_tm.dash_at = g_tm.dash_cnt = g_tm.dash_wait = g_tm.dash_gap = 0;
    g_tm.on_n = g_tm.set_n = g_tm.on_due_n = 0;
    g_tm.on_bypass = 0;
    g_tm.set_err_done = 0;
    g_tm.probe_k = -1;
    g_tm.rec = NULL;
    g_tm.control_phase = -1;
    g_tm.control_entry = 0;
    g_tm.fill_held = 0;
    memset(g_tm.rule_held, 0, sizeof g_tm.rule_held); /* the state loaded above holds the rules as the boot left them: nothing to give back */
    memset(g_tm.tropt_held, 0, sizeof g_tm.tropt_held);
    g_tm.auto_gauge = 1; /* the state kept at the boot has the auto gauge on */
    g_tm.air_close = 0;
    g_tm.chain_tight = 0;
    g_tm.lead_ticks = 0;
    memset(&g_tm.tr, 0, sizeof g_tm.tr);
    if (ok && g_tm.trace) {
        fprintf(tm_trace_out(), "CLEAN game_hash=%016llx\n", (unsigned long long)savestate_game_hash());
    }
    return ok;
}

void tm_traces_arm(int drain) {
    tm_watch_arm();
    tm_ef_arm();
    if (drain && g_tm.wf_poll) {
        char lines[MVC2_TR_EF_LINES];
        int da = (int)(intptr_t)lines, db = (int)sizeof lines;
        lines[0] = 0;
        if (g_tm.api != NULL && g_tm.api->get_char_state != NULL) {
            g_tm.api->get_char_state(0, MVC2_CS_WORK_FAIL, &da, &db);
        }
    }
}

static void tm_measure_job(const TM_JOB* job, TM_RESULT* res) {
    g_tm.trace = !g_tm.sweep_quiet && g_tm.trace_want && tm_trace_job(job);
    g_tm.until_run = 0;
    g_tm.until_run_k = 0;
    g_tm.until_win_k = 0; /* the win test of a sweep's pass starts with the pass (until_sw is the sweep's, or NULL) */
    if (g_tm.trace) {
        fprintf(tm_trace_out(), "JOB %02x %s input=%s guard=%s setup=%s\n", job->char_id, job->move_id, job->input, job->guard, job->setup);
    }
    tm_job_clean(job); /* before the watch and the effect trace are handed over: the load puts back the patch's own, which has neither */
    tm_traces_arm(1); /* the failed work allocations of the job before are not this job's */
    g_tm.shot_exec = 0;
    g_tm.shot_in = 0;
    tm_shot_job(job);
    g_tm.mash_waits = 0;
    g_tm.air_low = 0;
    g_tm.air_act = -1;
    g_tm.not_air = 0;
    g_tm.air_close_used = 0;
    tm_measure_job_passes(job, res);
    tm_air_outcome(job, res);
    tm_down_outcome(job, res);
    if (host_env_str("MVC2_MEASURE_REFIRE") != NULL) {
        tm_refire_probe(job);
    }
    g_tm.air_act = -1;
    if (g_tm.air_close_used && res->status != NULL && strcmp(res->status, "OK") == 0) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%sair_close", n ? "," : "");
    }
    if (g_tm.air_low && res->status != NULL && strcmp(res->status, "OK") == 0) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%sair_low", n ? "," : "");
    }
    if (g_tm.not_air && res->status != NULL && strcmp(res->status, "OK") == 0) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%snot_air", n ? "," : "");
    }
    if (g_tm.mash_waits > 0) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%smash_spaced", n ? "," : "");
        host_log("MEASURE_MOVELIST mash_spaced %02x %s waits=%d", job->char_id, job->move_id, g_tm.mash_waits);
    }
}

/* -------------------------------------------------------------------- boot */

/* The assist types of a team (picked at the team select, at boot): the setup token `type1:a,b,c` / `type2:a,b,c` of the job
   (0 alpha, 1 beta, 2 gamma, point fighter first), else the environment variable env (the same "a,b,c"), else all alpha. A job whose
   types differ from the previous job's of the same character starts a new run (training_measure_run_cli boots again for it). */
static void tm_types_read(const char* setup, const char* key, const char* env, int out[3]) {
    const char* v = NULL;
    int a, b, c;
    if (tm_setup_has(setup, key)) {
        v = strstr(setup, key) + strlen(key);
    } else {
        v = host_env_str(env);
    }
    if (v != NULL && sscanf(v, "%d,%d,%d", &a, &b, &c) == 3) {
        out[0] = a < 0 || a > 2 ? 0 : a;
        out[1] = b < 0 || b > 2 ? 0 : b;
        out[2] = c < 0 || c > 2 ? 0 : c;
    }
}

/* The assist types a job asks for: its type1: / type2: tokens, else the environment variables, else all alpha (tm_types_read keeps the
   values it is given when neither is there, so out starts as all alpha). */
static void tm_job_types(const TM_JOB* job, int p1[3], int p2[3]) {
    tm_types_read(job->setup, TM_TOK_TYPE1, "MVC2_MEASURE_P1_TYPES", p1);
    tm_types_read(job->setup, TM_TOK_TYPE2, "MVC2_MEASURE_P2_TYPES", p2);
}

/* Boots canonical training and picks the two 3v3 teams with real inputs (training_pick_teams_typed, the same sequence as --dummy-check). */
static int tm_boot(const int p1_team[3], const int p2_team[3], const int p1_type[3], const int p2_type[3]) {
    const HOST_PROGRAM* prog;
    const char* why;

    tm_resets_drop(); /* they are of the boot before */
    if (!replay_boot_canonical_match(patch_dll_active_id(), 1u, 946684800LL, MVC2R_START_FIGHT)) {
        tm_log_fail("boot", "canonical boot failed");
        return 0;
    }
    prog = board_program();
    if (prog == NULL || prog->match == NULL || prog->training == NULL) {
        tm_log_fail("boot", "missing match or training API");
        return 0;
    }
    g_tm.api = prog->training;
    rd_discard = 1;
    training_clear_slots();
    training_dummy_set_defaults();
    training_dummy_set_persist(0); /* the dummy's runtime and random numbers as at the run's start (the character's first job is as clean as the run's) */
    training_dummy_reset_runtime(1);

    why = training_pick_teams_typed(p1_team, p2_team, p1_type, p2_type);
    if (why != NULL) {
        tm_log_fail("boot", why);
        return 0;
    }
    training_tick();

    /* the native training option "auto gauge" keeps the super meter filled for the hyper jobs (no ABI change) */
    {
        unsigned char sb[256];
        int slen = g_tm.api->get_settings != NULL ? g_tm.api->get_settings(sb, (int)sizeof sb) : 0;
        if (slen >= MVC2_TR_BLOB_MIN && sb[0] == MVC2_TR_BLOB_VERSION) {
            sb[1] |= MVC2_TR_BLOB_F_TAIL;
            sb[training_persist_gauge_index(g_tm.api, slen)] = 1;
            g_tm.api->set_settings(sb, slen);
        }
    }
    {
        MVC2_MATCH_INFO mi; /* the picked types, for the log: 0 alpha, 1 beta, 2 gamma */
        memset(&mi, 0, sizeof mi);
        prog->match->get_info(&mi);
        host_log("MEASURE_MOVELIST types p1=%d,%d,%d p2=%d,%d,%d", mi.p1_assist[0], mi.p1_assist[1], mi.p1_assist[2], mi.p2_assist[0],
                 mi.p2_assist[1], mi.p2_assist[2]);
    }
    /* the state every job of this character starts from (tm_job_clean): the fight as the boot leaves it, before the first reset */
    if (g_tm.clean == NULL) {
        g_tm.clean = savestate_alloc();
    }
    if (g_tm.clean == NULL || !savestate_save(g_tm.clean)) {
        tm_log_fail("boot", "the game state could not be kept: the jobs do not start clean");
        if (g_tm.clean != NULL) {
            savestate_free(g_tm.clean);
            g_tm.clean = NULL;
        }
    }
    g_tm.turbo = 0;
    g_tm.boot_ok = 1;
    return 1;
}

/* a SWEEP line: in the results file, and in the trace when there is one */
static void tm_sweep_say(const char* fmt, ...) {
    char line[320];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (g_tm.out_f != NULL) {
        fprintf(g_tm.out_f, "%s\n", line);
        fflush(g_tm.out_f);
    }
    if (g_tm.trace_want) {
        fprintf(tm_trace_out(), "%s\n", line);
    }
    host_log("%s", line);
}

/* A job with sweep: tokens. Each pass is the job with the values written in (tm_sweep_expand), run as a job of its own (tm_measure_job,
   which starts from the run's boot state) with no trace and no shots, and its until: conditions tested on each of its ticks
   (tm_until_tick). One line for each pass, "SWEEP <id> <name>=<v>[ <name2>=<v2>] win k=<first tick of the run that won>" or "miss". Without
   sweepall the first win ends the search; with it every pass runs and writes its result row (id `<id>@<name>=<v>`). Then
   "SWEEP <id> first_win <name>=<v>..." (or "SWEEP <id> none"), and the first winning pass is run once more as an ordinary job (its
   trace, watch lines and shots; the job's own shot: token on): its result row is the job's. A replay that does not win on the tick the
   search did, or ends in another status, is "SWEEP <id> replay_differs": the game did not do the same twice. With no win the job's row has
   the status NO_WIN. `shown` is the job whose id the row carries; `res` its result. */
static void tm_sweep_job(const TM_JOB* job, TM_JOB* shown, TM_RESULT* res) {
    TM_SWEEP sw;
    TM_JOB pj;
    char why[192], vt[96];
    long p, v[TM_SWEEP_NAMES], win_v[TM_SWEEP_NAMES] = { 0, 0 };
    int used[TM_SWEEP_NAMES] = { 0, 0 };
    int win_p = -1, win_k = 0;
    const char* win_status = NULL;

    *shown = *job;
    memset(res, 0, sizeof *res);
    strcpy(res->hit, "-");
    strcpy(res->blk, "-");
    if (!tm_sweep_parse(job->setup, &sw, why, sizeof why)) {
        res->status = "SKIP"; /* tm_sweep_validate has passed this job: not reached */
        snprintf(res->note, sizeof res->note, "sweep_error");
        return;
    }
    g_tm.until_sw = &sw;
    for (p = 0; p < sw.passes; p++) {
        tm_sweep_values(&sw, p, v);
        tm_sweep_text(&sw, v, ' ', vt, sizeof vt);
        if (!tm_sweep_expand(job, &sw, v, used, &pj, why, sizeof why)) {
            tm_sweep_say("JOBERR %s sweep pass %s: %s", job->move_id, vt, why);
            continue;
        }
        g_tm.sweep_quiet = 1;
        tm_measure_job(&pj, res);
        g_tm.sweep_quiet = 0;
        if (g_tm.until_win_k > 0) {
            tm_sweep_say("SWEEP %s %s win k=%d", job->move_id, vt, g_tm.until_win_k);
        } else {
            tm_sweep_say("SWEEP %s %s miss", job->move_id, vt);
        }
        if (sw.all) {
            tm_write_result(g_tm.out_f, &pj, res);
        }
        if (g_tm.until_win_k > 0 && win_p < 0) {
            win_p = (int)p;
            win_k = g_tm.until_win_k;
            win_status = res->status;
            win_v[0] = v[0];
            win_v[1] = v[1];
            if (!sw.all) {
                break;
            }
        }
    }
    if (win_p < 0) {
        tm_sweep_say("SWEEP %s none", job->move_id);
        memset(res, 0, sizeof *res);
        strcpy(res->hit, "-");
        strcpy(res->blk, "-");
        res->status = "NO_WIN";
        snprintf(res->note, sizeof res->note, "sweep_none");
        g_tm.until_sw = NULL;
        return;
    }
    tm_sweep_text(&sw, win_v, ' ', vt, sizeof vt);
    tm_sweep_say("SWEEP %s first_win %s", job->move_id, vt);
    tm_sweep_expand(job, &sw, win_v, used, shown, why, sizeof why);
    tm_measure_job(shown, res); /* the replay: not quiet, so the trace and the job's shots */
    if (g_tm.until_win_k != win_k || strcmp(res->status, win_status) != 0) {
        tm_sweep_say("SWEEP %s replay_differs search k=%d %s, replay k=%d %s", job->move_id, win_k, win_status, g_tm.until_win_k, res->status);
    }
    g_tm.until_sw = NULL;
}

int training_measure_run_cli(const char* jobs_path, const char* out_path) {
    TM_JOB* jobs = NULL;
    int n = 0, i, chars = 0, ok = 0, skip = 0, fail = 0;
    FILE* out;

    if (jobs_path == NULL || out_path == NULL || !tm_parse_jobs(jobs_path, &jobs, &n)) {
        tm_log_fail("jobs", "cannot read the job manifest");
        return 2;
    }
    out = fopen(out_path, "wb");
    if (out == NULL) {
        tm_log_fail("out", "cannot write the results file");
        free(jobs);
        return 2;
    }
    fputs(TM_MAGIC_RES "\n", out);
    /* the patch this run measured, for the tools' stamp of each row (measure.c, stamp_fresh_rows); every reader skips it */
    fprintf(out, "BUILD\t%s\n", patch_dll_active_id());
    g_tm.out_f = out;
    g_tm.watch_spec = host_env_str("MVC2_MEASURE_WATCH");
    g_tm.watch_errs_done = 0;
    g_tm.watch_on = 0;
    g_tm.ef_spec = host_env_str("MVC2_MEASURE_EF");
    g_tm.ef_errs_done = 0;
    g_tm.ef_on = 0;
    g_tm.wf_poll = host_env_on("MVC2_WORK_TRACE"); /* the game reads it the same way (src/hit_work.c) */
    g_tm.reset_full = host_env_on("MVC2_MEASURE_FULL_RESET");
    training_dummy_set_persist(0);
    tm_shot_init();
    {
        const char* tv = host_env_str("MVC2_MEASURE_TRACE");
        g_tm.trace_want = tv != NULL;
        g_tm.trace_jobs = host_env_str("MVC2_MEASURE_JOB");
        if (tv != NULL && tv[0] != 0 && strcmp(tv, "1") != 0) {
            g_tm.trace_f = fopen(tv, "ab");
        }
    }

    for (i = 0; i < n;) {
        int cid = jobs[i].char_id, j = i;
        int p1_team[3], p2_team[3] = { 0x00, 0x05, 0x27 };
        int p1_type[3] = { 0, 0, 0 }, p2_type[3] = { 0, 0, 0 }; /* the assist types picked: 0 alpha, 1 beta, 2 gamma */
        int on_grid = training_grid_find(cid, NULL, NULL);
        const char* p2v = host_env_str("MVC2_MEASURE_P2"); /* P2's team as three hex ids, "03,05,27": a mirror match */
        if (p2v != NULL) {
            unsigned a, b, d;
            if (sscanf(p2v, "%x,%x,%x", &a, &b, &d) == 3) {
                p2_team[0] = (int)a;
                p2_team[1] = (int)b;
                p2_team[2] = (int)d;
            }
        }
        tm_job_types(&jobs[i], p1_type, p2_type); /* the types the run's first job asks for */
        while (j < n && jobs[j].char_id == cid) {
            int q1[3] = { 0, 0, 0 }, q2[3] = { 0, 0, 0 };
            tm_job_types(&jobs[j], q1, q2);
            if (memcmp(q1, p1_type, sizeof q1) != 0 || memcmp(q2, p2_type, sizeof q2) != 0) {
                break; /* a job that asks for other assist types starts a run of its own: the types are picked at the team select, so it boots again */
            }
            j++;
        }
        chars++;
        g_tm.boot_ok = 0;
        if (on_grid) {
            p1_team[0] = cid;
            p1_team[1] = cid == 0x00 ? 0x05 : 0x00;
            p1_team[2] = cid == 0x27 ? 0x06 : 0x27;
            {
                const char* p1v = host_env_str("MVC2_MEASURE_P1_PARTNERS"); /* P1's two partners as hex ids, "39,1b": the assists A1 and A2 call */
                unsigned a, b;
                if (p1v != NULL && sscanf(p1v, "%x,%x", &a, &b) == 2) {
                    p1_team[1] = (int)a;
                    p1_team[2] = (int)b;
                }
            }
            tm_boot(p1_team, p2_team, p1_type, p2_type);
            host_log("MEASURE_MOVELIST boot char=%02x ok=%d", cid, g_tm.boot_ok);
            fprintf(stderr, "boot %02x ok=%d\n", cid, g_tm.boot_ok);
            fflush(stderr);
        }
        for (; i < j; i++) {
            TM_RESULT res;
            TM_JOB pass_job;                /* a sweep's winning pass: the job whose row is written */
            const TM_JOB* shown = &jobs[i];
            if (jobs[i].err == NULL && jobs[i].bad[0] == 0 && on_grid && g_tm.boot_ok && tm_job_is_sweep(&jobs[i])) {
                tm_sweep_check_job(&jobs[i]); /* the until: items and the passes' set: items are the patch's to judge */
            } else if (jobs[i].err == NULL && jobs[i].bad[0] == 0 && on_grid && g_tm.boot_ok && tm_has_patch_tokens(jobs[i].setup)) {
                tm_set_check_job(&jobs[i]); /* the items of set: / seton: and the rules of rule: / tropt: are the patch's to judge */
            }
            if (jobs[i].err != NULL) {
                /* a job whose line did not fit (tm_parse_jobs), or whose input or setup has a malformed token: not run, a cut input or
                   setup would measure something else */
                fprintf(out, "JOBERR %s %s\n", jobs[i].move_id, jobs[i].err);
                tm_log_fail(jobs[i].move_id, jobs[i].err);
                memset(&res, 0, sizeof res);
                res.status = "SKIP";
                strcpy(res.hit, "-");
                strcpy(res.blk, "-");
                snprintf(res.note, sizeof res.note, "job_error");
                fail++;
            } else if (jobs[i].bad[0] != 0) {
                /* a setup with a token the harness does not read: not measured, the row says why */
                memset(&res, 0, sizeof res);
                res.status = TM_STATUS_BAD_SETUP;
                strcpy(res.hit, "-");
                strcpy(res.blk, "-");
                snprintf(res.note, sizeof res.note, "%s", jobs[i].bad);
                host_log("MEASURE_MOVELIST job %02x %s %s", cid, jobs[i].move_id, res.status);
                fail++;
            } else if (!on_grid || !g_tm.boot_ok) {
                memset(&res, 0, sizeof res);
                res.status = "UNSELECTABLE";
                strcpy(res.hit, "-");
                strcpy(res.blk, "-");
                snprintf(res.note, sizeof res.note, "%s", on_grid ? "boot_failed" : "not_on_grid");
                fail++;
            } else {
                if (tm_job_is_sweep(&jobs[i])) {
                    tm_sweep_job(&jobs[i], &pass_job, &res);
                    shown = &pass_job;
                } else {
                    tm_measure_job(&jobs[i], &res);
                }
                host_log("MEASURE_MOVELIST job %02x %s %s", cid, shown->move_id, res.status);
                fprintf(stderr, "job %02x %s %s\n", cid, shown->move_id, res.status);
                fflush(stderr);
                if (strcmp(res.status, "OK") == 0) {
                    ok++;
                } else if (strcmp(res.status, "SKIP") == 0) {
                    skip++;
                } else {
                    fail++;
                }
            }
            tm_write_result(out, shown, &res);
        }
    }
    fclose(out);
    g_tm.out_f = NULL;
    tm_resets_drop();
    if (g_tm.clean != NULL) {
        savestate_free(g_tm.clean);
        g_tm.clean = NULL;
    }
    free(jobs);
    if (g_tm.trace_f != NULL) {
        fclose(g_tm.trace_f);
        g_tm.trace_f = NULL;
    }
    if (g_tm.api != NULL && g_tm.api->set_turbo_bypass != NULL) {
        g_tm.api->set_turbo_bypass(0);
    }
    host_log("MEASURE_MOVELIST frames after the boots=%lu: ticks=%lu restarts=%lu; resets cached=%lu filled=%lu full=%lu", g_tm.f_tick + g_tm.f_reset, g_tm.f_tick,
             g_tm.f_reset, g_tm.n_cached, g_tm.n_filled, g_tm.n_full);
    host_log("MEASURE_MOVELIST PASS chars=%d jobs=%d ok=%d skip=%d fail=%d", chars, n, ok, skip, fail);
    fprintf(stderr, "MEASURE_MOVELIST PASS chars=%d jobs=%d ok=%d skip=%d fail=%d\n", chars, n, ok, skip, fail);
    return 0;
}
