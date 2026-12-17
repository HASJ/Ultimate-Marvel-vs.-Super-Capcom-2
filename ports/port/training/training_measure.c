/*
 * training_measure.c  Part 5 headless frame-data measurement (--measure-movelist <jobs.txt> <out.txt>)
 *
 * Per character: boot canonical training once (P1 = character under test, P2 = Ryu, the reference defender), then for
 * every job run a hit pass (dummy guard off) and, for blockable moves, a block pass, reading startup / active /
 * recovery and the advantage from the Part 3 frame meter (frame_meter.c). The scripted dummy supplies P2's guard. The
 * team pick at the select is training_pick_teams (training_pick.c), which --training-char shares.
 *
 * Input:  MVC2MJOB 1   CHAR <hex> <name>  /  JOB <move_id> <sec> <input> <guard> <setup>
 * Output: MVC2MRES 1   RES <char> <move_id> <status> <st> <act> <act_hits> <rec> <hit> <blk> <note>
 * (tab separated; see tools/c/lib/gen_page.h)
 */

#include <ctype.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frame_meter.h"
#include "naomi_host.h"
#include "naomi_input.h"
#include "patch_dll.h"
#include "rd.h"
#include "replay.h"
#include "savestate.h"
#include "sdl_front.h"
#include "training.h"
#include "training_dummy.h"
#include "training_measure.h"
#include "training_pick.h"

extern void sdl_audio_step_silent(void);
extern void sdl_audio_notify_rollback(void);
extern void host_present_count_reset(void); /* ports/port/sdl/main_sdl.c: the next frame drawn is number 1 again */

/* The room of a job's input and setup fields (tm_parse_jobs refuses a longer one: JOBERR <id> field too long) and of a line of
   the job file (TM_LINE; a longer line is refused the same way). A recording's input is a long chain of tokens (20 `h:2:3:LK,w:12`
   pairs are 260 characters, a 30-press string with air dashes more) and its setup carries every p2at / onhit token. */
#define TM_FIELD 2048
#define TM_LINE 8192
/* the move id: a name, not a chain of tokens, so a job takes 112 for it as it always did (a longer one is refused as well) */
#define TM_ID_FIELD 112
/* A setup the harness itself builds from a job's setup (tm_air_job's air:<n> token, the p2:8 of the air passes) has this much room
   past the longest setup the parser takes, so a derived job always fits and the buffers that copy a setup (TM_SETUP) lose no tail. */
#define TM_SETUP_EXTRA 32
#define TM_SETUP (TM_FIELD + TM_SETUP_EXTRA)
#define TM_KEYS 64 /* a p2at / onhit / p2pbgc key string (LP+HP, 2LK, none), cut by neither the buffer nor the %<n>[ scan set */
#define TM_PASS_FRAMES 300
#define TM_PASS_FRAMES_BUSY 600
#define TM_PASS_FRAMES_HYPER (TM_PASS_FRAMES + TM_PASS_FRAMES_BUSY)
#define TM_TAIL_MAX 3600 /* the longest tail:<n> a probe takes; the other passes keep TM_PASS_FRAMES_HYPER */
#define TM_ACCEPT_FRAMES 45
#define TM_CHARGE_FRAMES 50
#define TM_AIR_DY 4.0f      /* P1 is in the air when it is this far above P2, who stands on the floor (stage units) */
static int g_air_dummy; /* tm_air_dummy_chain is running (2: its second try, where the chained normal need not touch P2): P2 is held up in the air, so "P1 is in the air" is its own height above the floor, not its height above P2 */
#define TM_P1_DY(p1, p2) (g_air_dummy ? (p1)->y : (p1)->y - (p2)->y)
/* The pass of the outcome against an airborne opponent (tm_air_outcome): P2 jumps (the setup token p2:8) and is held this
   far above the floor (MVC2_CS_HOLD_AIR, after every tick) until something hits him. Low enough that an attack that reaches a
   standing P2's body reaches him, high enough that he is in the air for the game (STANCE_AIR, in his jump). */
#define TM_HOVER_Y 8
static int g_hover;      /* the height P2 is held at; 0 when the pass holds no one */
static int g_hover_held; /* the last tick's hold took: P2 hangs in the air */
static int g_hover_done; /* P2 was hit or caught in this pass: no more holding, the reaction runs free */
/* The pass of the outcome against an opponent lying down (tm_down_outcome): P2 is laid down (MVC2_CS_LIE_DOWN, after every tick)
   in the lying step of a knockdown, where a hit still reaches him, until something takes him out of it. */
static int g_lie;      /* the pass lays P2 down */
static int g_lie_held; /* the last tick's call found him lying untouched */
static int g_lie_done; /* something took him out of it in this pass: no more laying down */
#define TM_ACT_GUARD 18     /* N_GUARD: routine_2 3 is the advancing guard's push on the ground (src/pl_main.c act_guard_back) */
#define TM_ACT_AIR_GUARD 19 /* N_AIR_GUARD: routine_2 2 is the push in the air (act_air_guard_back) */
#define TM_ACT_GET_UP 17    /* N_GET_UP: getting up off the floor, or rolling up */
#define TM_ACT_DOWN 23      /* N_DOWN: lying on the floor, or knocked out */
#define TM_ACT_DAMAGE 32    /* N_DAMAGE: hit, in the damage routine (routine_1 3); a thrown fighter stays N_CAUGHT (31) in it */
#define TM_ACT_SUPER 29    /* N_SUPER (include/pl_def.h): every hyper's routine is entered through act_st_set(pl_w, N_SUPER) (src/pl_main.c:1739) */
#define TM_EARLY_DELAY 8    /* the proof pass of a box that was still on when P1 landed: the air attack pressed this many frames after the jump */

typedef struct TM_JOB {
    int  char_id;
    char move_id[TM_ID_FIELD];
    char sec[12];
    char input[TM_FIELD];
    char guard[12];
    char setup[TM_SETUP];
    const char* err; /* the job file's line for this job did not fit (tm_parse_jobs): "field too long" or "line too long"; the job is not run */
    char errmsg[192]; /* the text err points at when the job's setup has a token tm_f5_check refuses */
} TM_JOB;

typedef struct TM_RESULT {
    const char* status;
    int  st, act, hits, rec;
    char hit[16];
    char blk[16];
    char note[112];
    char air[16]; /* the outcome against an airborne P2 (tm_air_outcome): a reaction name, "-" when the move did not touch him, "" when not tried */
    char down[16]; /* the same against a P2 lying down (tm_down_outcome) */
} TM_RESULT;

/* The setup tokens sweep:, until:, untilwin: and sweepall (tm_sweep_parse), the passes of a sweep (tm_sweep_job) and the win test
   a pass makes each tick (tm_until_tick). A condition is `<item><op><value>`, the item in the field watch's syntax. */
enum { TM_OP_EQ, TM_OP_NE, TM_OP_GE, TM_OP_LE, TM_OP_GT, TM_OP_LT };
#define TM_COND_MAX 8       /* conditions joined by + in one until: */
#define TM_SWEEP_NAMES 2    /* sweep: tokens in one job */
#define TM_SWEEP_PASSES 1000
#define TM_SWEEP_NAME 16
typedef struct TM_COND {
    char   item[32]; /* as MVC2_TR_READ takes it (the watch's 31 characters) */
    int    op;
    double value;
} TM_COND;
typedef struct TM_SWEEP {
    int    n;                                /* sweep: tokens, 1 or 2; the first is the outer loop */
    char   name[TM_SWEEP_NAMES][TM_SWEEP_NAME];
    long   from[TM_SWEEP_NAMES], to[TM_SWEEP_NAMES], step[TM_SWEEP_NAMES], count[TM_SWEEP_NAMES];
    int    all;                              /* sweepall: every pass runs */
    int    ncond;
    TM_COND cond[TM_COND_MAX];
    int    ticks;                            /* the conditions hold on this many consecutive ticks (until:...:<ticks>, 1 by default) */
    int    win_from, win_to;                 /* untilwin:<from>:<to>: only these ticks of the pass count; 0, 0 for all of them */
    long   passes;
} TM_SWEEP;

/* ---- per-run state ---- */
static const MVC2_TRAINING_API* g_api;
static MVC2_TRAINING_SNAPSHOT   g_snap;
static MVC2_TR_DUMMY_INFO       g_di;
static FM_STATE                 g_fm;
static int                      g_have_snap;
static int                      g_p1_wn, g_p2_wn;
static int                      g_boot_ok;
static SAVESTATE*               g_clean; /* the game's whole state as tm_boot left it, before the run's first reset: every job starts from it (tm_job_clean) */
static int                      g_trace; /* the job being measured is traced: one line per frame (see tm_trace_job) */
static int                      g_sweep_quiet; /* a sweep's search pass is running (tm_sweep_job): no trace and no shots, only the win test */
static const TM_SWEEP*          g_until_sw;    /* the sweep whose until: conditions tm_until_tick tests; NULL when no job is a sweep */
static int                      g_until_run;   /* the ticks in a row all the conditions have held, up to this one */
static int                      g_until_run_k; /* the trace tick (k) the run began on */
static int                      g_until_win_k; /* the first tick of the run that reached the sweep's ticks; 0 while there is none in this pass */
static int                      g_trace_want; /* MVC2_MEASURE_TRACE is set */
static FILE*                    g_trace_f;    /* MVC2_MEASURE_TRACE=<path>: the trace goes to that file (appended) instead of stderr, which
                                                 measure_movelists (tools/c/lib/measure.c) keeps only the last line of */
static const char*              g_trace_jobs; /* MVC2_MEASURE_JOB=<id>[,<id>...]: trace only the jobs whose move id contains one of these */
static int                      g_control_phase = -1;
static int                      g_control_entry; /* control_entry: the phase's handler reads input on its entry tick */
static int                      g_control_r2 = -1; /* P1's routine_2 on the last snapshot, for the trace */

static FILE* tm_trace_out(void) {
    return g_trace_f != NULL ? g_trace_f : stderr;
}

/* The field watch (MVC2_MEASURE_WATCH=<who>.<field>,...): the list is parsed by the patch (src/dc/training_api.c tr_watch_set, which
   owns the table of the player work's fields), so the harness hands it over as text. The patch may be loaded again at a character's
   boot, so the list is handed over at the start of every job; a bad item is reported once per run, as a WATCHERR line in the results
   file and in mvc2.log, and the good ones still print. */
static const char* g_watch_spec;   /* MVC2_MEASURE_WATCH, NULL or empty when no watch is asked for */
static int         g_watch_on;     /* the patch took at least one item of the list for the job being measured */
static int         g_watch_errs_done; /* the list's errors are reported */
static FILE*       g_out_f;        /* the results file (--measure-out), for the WATCHERR lines */

static void tm_watch_arm(void) {
    char err[MVC2_TR_WATCH_ERR];
    int n;

    g_watch_on = 0;
    if (g_watch_spec == NULL || g_watch_spec[0] == 0 || g_api == NULL || g_api->set_char_state == NULL) {
        return;
    }
    err[0] = 0;
    n = g_api->set_char_state(0, MVC2_CS_WATCH_SET, (int)(intptr_t)g_watch_spec, (int)(intptr_t)err);
    g_watch_on = n > 0;
    if (!g_watch_errs_done) {
        char* line = err;
        g_watch_errs_done = 1;
        while (*line != 0) {
            char* nl = strchr(line, '\n');
            if (nl != NULL) {
                *nl = 0;
            }
            if (g_out_f != NULL) {
                fprintf(g_out_f, "WATCHERR %s\n", line);
                fflush(g_out_f);
            }
            host_log("WATCHERR %s", line);
            if (nl == NULL) {
                break;
            }
            line = nl + 1;
        }
    }
}

/* the " <who>.<field>=<value>" items of the watch for this tick, "" when there is no watch */
static const char* tm_watch_text(void) {
    static char buf[MVC2_TR_WATCH_LINE];
    int a, b;

    buf[0] = 0;
    if (!g_watch_on || g_api == NULL || g_api->get_char_state == NULL) {
        return buf;
    }
    a = (int)(intptr_t)buf; /* in: the buffer and its size; the patch writes the items into it */
    b = (int)sizeof buf;
    if (!g_api->get_char_state(0, MVC2_CS_WATCH_LINE, &a, &b)) {
        buf[0] = 0;
    }
    return buf;
}

/* The effect trace (MVC2_MEASURE_EF=<ef_no hex>,...|all): like the watch, the list is parsed by the patch (src/dc/training_api.c
   tr_ef_set), which reads the game's pool; an item that is not an ef_no is an EFERR line once per run. Each probe tick prints one
   "E k=<tick> <fields>" line for each live work of the list's effects, and "E k=<tick> more=<n>" for those past 32. */
static const char* g_ef_spec;         /* MVC2_MEASURE_EF, NULL or empty when no effect trace is asked for */
static int         g_ef_on;           /* the patch took at least one item of the list for the job being measured */
static int         g_ef_errs_done;    /* the list's errors are reported */
static int         g_wf_poll;         /* MVC2_WORK_TRACE is set: the patch keeps the work allocation failures, which a tick prints as WORKFAIL */

static void tm_ef_arm(void) {
    char err[MVC2_TR_WATCH_ERR];
    int n;

    g_ef_on = 0;
    if (g_ef_spec == NULL || g_ef_spec[0] == 0 || g_api == NULL || g_api->set_char_state == NULL) {
        return;
    }
    err[0] = 0;
    n = g_api->set_char_state(0, MVC2_CS_EF_SET, (int)(intptr_t)g_ef_spec, (int)(intptr_t)err);
    g_ef_on = n > 0;
    if (!g_ef_errs_done) {
        char* line = err;
        g_ef_errs_done = 1;
        while (*line != 0) {
            char* nl = strchr(line, '\n');
            if (nl != NULL) {
                *nl = 0;
            }
            if (g_out_f != NULL) {
                fprintf(g_out_f, "EFERR %s\n", line);
                fflush(g_out_f);
            }
            host_log("EFERR %s", line);
            if (nl == NULL) {
                break;
            }
            line = nl + 1;
        }
    }
}

static int g_probe_k; /* defined below, with its comment */

/* prints the patch's text (lines cut by "\n", from get_char_state kind) each as "<head> k=<tick> <line>" */
static void tm_print_lines(const char* head, int kind) {
    static char buf[MVC2_TR_EF_LINES];
    int a, b;
    char* line;

    buf[0] = 0;
    a = (int)(intptr_t)buf;
    b = (int)sizeof buf;
    if (g_api == NULL || g_api->get_char_state == NULL || !g_api->get_char_state(0, kind, &a, &b)) {
        return;
    }
    for (line = buf; *line != 0;) {
        char* nl = strchr(line, '\n');
        if (nl != NULL) {
            *nl = 0;
        }
        fprintf(tm_trace_out(), "%s k=%d %s\n", head, g_probe_k, line);
        if (nl == NULL) {
            break;
        }
        line = nl + 1;
    }
}

typedef struct TM_TRACK {
    int      p1_attacked;
    int      control_reached;
    int      control_seen;   /* the control phase was seen on an earlier snapshot */
    int      p2_stun;
    int      p2_air_hit; /* P2 hung in the air (g_hover_held) on the tick before his first hit stun */
    int      p2_down_hit; /* P2 was hit while he lay (g_lie): the reaction he was in on the first tick after, + 1; 0 when nothing hit him there */
    int      p2_block;
    int      saw_air;
    int      saw_down;
    unsigned long long dm_mask;
    int      atck_first;
    int      chain_ok;   /* the attack number changed after the first one (a MP / MK came out) */
    int      chain_contact; /* the last attack-number segment with an attack box is a chained one (not the first press's) and touched P2
                               (hitstop in that segment): a hit or a block. The frame meter starts a new move at every attack-number
                               change, so its advantage is the last such segment's; a 3-hit chain (Silver Samurai's 5MP) whose last hit
                               whiffs on block reads a wrong advantage even though an earlier hit was blocked. */
    int      seg_no;        /* count of attack-number changes in this pass: the number of the segment P1 is in */
    int      seg_prev_ano;  /* atck_no on the previous attacking frame */
    int      box_seg;       /* seg_no of the last frame with an attack box (-1 = none yet) */
    int      idle_run;
    int      atk_frames;     /* frames P1 was attacking in this pass */
    int      first_box_idx;  /* the attack frame (1-based) of the first attack box, hitstop or not; 0 = none */
    int      first_box_st;   /* the first box's attack frame without the hitstop and super-freeze frames before it: its startup on the move's own clock */
    int      stop_frames;    /* attack frames spent in hitstop or a super freeze so far */
    int      first_box_hs;   /* the first attack box came out on a hitstop frame (the contact was on its first frame): the frame meter cannot see it */
    int      p1_hitstop;     /* P1 itself was in hitstop on an attacking frame: its own attack touched P2 (a shot that hits does not do this) */
    int      move_frames;    /* attacking frames outside hitstop and a super freeze (the move's own clock) */
    int      move_first_box; /* move_frames at the first attack box; 0 = none */
    int      move_last_box;  /* move_frames at the last attack box (a multi-part move: its last hit) */
    int      box_frames;     /* attacking frames with a box on them, outside hitstop and a freeze */
    int      anim_air;       /* the current animation (the last one that began) began in the air: P1 above P2, who stands on the floor */
    int      land_seen;      /* P1 reached N_LAND after that animation began (a landing before the animation began does not count) */
    int      land_air;       /* ...and that animation began in the air (a ground move that takes off, Web Swing, lands too, but it proves nothing about a box) */
    int      land_prev_atk;  /* ...from an attacking frame: the landing cut the attack off */
    int      land_prev_box;  /* ...from a frame with an attack box: the box lasted until the landing */
    int      prev_atk, prev_box;
    int      busy_frames;    /* frames P1 was not actionable from the first such frame (a move with no hitbox) */
    int      busy_started;
    int      busy_done;      /* P1 was actionable again after being busy */
    /* The chained move's own timeline. The frame meter skips hitstop frames, so a chained normal whose first attack box comes
       out on the frame the contact starts its hitstop (Felicia's 5MK) is never seen as active, and its startup reads as the
       light normal's. An animation change (anim_no) tells a chained normal apart from a later atck_no change inside one
       animation (Juggernaut's 2MP), so the chained move is the animation that follows the light normal's. */
    unsigned short anim_prev;    /* anim_no on the previous attacking frame */
    int      anim_seg;           /* count of animation changes while attacking: 0 = the first press's animation (the light normal) */
    int      light_box;          /* the first animation had an attack box */
    int      light_contact;      /* ...and a hitstop frame at or after it: the light normal touched P2 */
    int      cur_clock;          /* the current animation's own clock: attacking frames outside hitstop and a super freeze */
    int      cur_box;            /* its clock at its first attack box, counting a box on a hitstop frame as one past the clock; 0 = none */
    int      cur_contact;        /* a hitstop frame at or after that box */
    int      chain_box;          /* cur_box of the last animation after the first one that had a box */
    int      chain_anim_contact; /* ...and its contact */
    int      chain_air;          /* ...and that animation began in the air (anim_air) */
    int      air_job;            /* the job jumps first (air: / air_fwd:): a chained normal counts only if it began in the air */
    /* The range proof (range:near / range:far): the animation P1 played on its first attacking frame and how far P2 was then. */
    unsigned short anim_first;
    float    gap_first;          /* |P1.x - P2.x| on that frame, stage units */
    float    dy_first;           /* P1.y - P2.y on that frame */
    int      act_first;          /* P1's act_st on that frame (N_NML_ATCK for a normal, N_SPECIAL for a special: include/pl_def.h) */
    /* The chain's stop test (tm_chain_out) met a move that is not a normal attack: a special the second press started */
    int      chain_special;
    int      chain_special_act;  /* ...its act_st */
    unsigned short chain_special_anim; /* ...and its animation */
    int      saw_super;          /* P1 was in N_SUPER or a super freeze was on after the setup: the hyper the input asked for started */
} TM_TRACK;
static TM_TRACK g_tr;
static int      g_in_input; /* tm_run_input is still feeding tokens: a short busy run between two of them is not the move */

static void tm_log_fail(const char* what, const char* why) {
    host_log("MEASURE_MOVELIST FAIL %s: %s", what, why);
    fprintf(stderr, "MEASURE_MOVELIST FAIL %s: %s\n", what, why);
    fflush(stderr);
}

/* ---------------------------------------------------------------- stepping */

static void tm_observe(void) {
    MVC2_TR_FIGHTER* p1;
    const MVC2_TR_FIGHTER* p2;
    const MVC2_TR_DUMMY_FIGHTER* d2;
    int have_dummy_info;

    g_have_snap = g_api->get_snapshot(&g_snap);
    if (!g_have_snap) {
        return;
    }
    g_p1_wn = g_snap.sides[0].point_work_no < 6 ? g_snap.sides[0].point_work_no : 0;
    g_p2_wn = g_snap.sides[1].point_work_no < 6 ? g_snap.sides[1].point_work_no : 1;
    memset(&g_di, 0, sizeof g_di);
    have_dummy_info = g_api->get_dummy_info(&g_di);
    p1 = &g_snap.fighters[g_p1_wn];
    p2 = &g_snap.fighters[g_p2_wn];
    d2 = &g_di.fighters[g_p2_wn];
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
    g_control_r2 = have_dummy_info ? (int)g_di.fighters[g_p1_wn].routine_2 : -1;
    if (g_control_phase > 0 && have_dummy_info && p1->act_st == TM_ACT_SUPER) {
        int in_phase = g_tr.control_seen || g_di.fighters[g_p1_wn].routine_2 == g_control_phase;
        if (in_phase && !g_snap.hyper_stop && !p1->in_hitstop && !p1->in_hitstun && !p1->in_blockstun &&
            (g_tr.control_reached || g_tr.control_seen || g_control_entry)) {
            p1->actionable = 1;
            p1->is_attacking = 0;
            g_tr.control_reached = 1;
        }
        if (in_phase) {
            g_tr.control_seen = 1;
        }
    }
    fm_step(&g_fm, &g_snap);

    if (p1->act_st == TM_ACT_SUPER || g_snap.hyper_stop) {
        g_tr.saw_super = 1;
    }
    if (!p1->actionable && !g_tr.busy_done) {
        g_tr.busy_started = 1;
        g_tr.busy_frames++;
    } else if (g_tr.busy_started && g_tr.busy_frames >= 2 && !g_in_input) {
        g_tr.busy_done = 1;
    } else {
        g_tr.busy_started = 0;
        g_tr.busy_frames = 0;
    }
    if (p1->act_st == 4 && g_tr.p1_attacked && !g_tr.land_seen) {
        g_tr.land_seen = 1;
        g_tr.land_air = g_tr.anim_air;
        g_tr.land_prev_atk = g_tr.prev_atk;
        g_tr.land_prev_box = g_tr.prev_box;
    }
    g_tr.prev_atk = p1->is_attacking;
    g_tr.prev_box = p1->has_atck_box;
    if (p1->is_attacking) {
        if (p1->in_hitstop) {
            g_tr.p1_hitstop = 1;
        }
        if (!g_tr.p1_attacked || p1->anim_no != g_tr.anim_prev) {
            /* an animation begins (the move, or a chained normal): the landing is the one that ends it, and it must have begun in the air */
            g_tr.anim_air = TM_P1_DY(p1, p2) > TM_AIR_DY;
            g_tr.land_seen = g_tr.land_air = g_tr.land_prev_atk = g_tr.land_prev_box = 0;
        }
        if (!g_tr.p1_attacked) {
            g_tr.atck_first = p1->atck_no;
            g_tr.anim_first = p1->anim_no;
            g_tr.gap_first = p1->x > p2->x ? p1->x - p2->x : p2->x - p1->x;
            g_tr.dy_first = TM_P1_DY(p1, p2);
            g_tr.act_first = p1->act_st;
        }
        g_tr.p1_attacked = 1;
        g_tr.atk_frames++;
        if (p1->has_atck_box && g_tr.first_box_idx == 0) {
            g_tr.first_box_idx = g_tr.atk_frames;
            g_tr.first_box_hs = p1->in_hitstop && !g_snap.hyper_stop;
            g_tr.first_box_st = g_tr.atk_frames - g_tr.stop_frames;
        }
        if (p1->in_hitstop || g_snap.hyper_stop) {
            g_tr.stop_frames++;
        }
        if (!p1->in_hitstop && !g_snap.hyper_stop) {
            g_tr.move_frames++;
            if (p1->has_atck_box) {
                if (g_tr.move_first_box == 0) {
                    g_tr.move_first_box = g_tr.move_frames;
                }
                g_tr.move_last_box = g_tr.move_frames;
                g_tr.box_frames++;
            }
        }
        if (g_tr.atk_frames > 1 && p1->anim_no != g_tr.anim_prev) {
            g_tr.anim_seg++;
            g_tr.cur_clock = 0;
            g_tr.cur_box = 0;
            g_tr.cur_contact = 0;
        }
        g_tr.anim_prev = p1->anim_no;
        if (!p1->in_hitstop && !g_snap.hyper_stop) {
            g_tr.cur_clock++;
        }
        if (p1->has_atck_box && g_tr.cur_box == 0) {
            g_tr.cur_box = g_tr.cur_clock + ((p1->in_hitstop || g_snap.hyper_stop) ? 1 : 0);
        }
        if (p1->in_hitstop && g_tr.cur_box > 0) {
            g_tr.cur_contact = 1;
        }
        if (g_tr.anim_seg == 0) {
            g_tr.light_box = g_tr.cur_box > 0;
            g_tr.light_contact = g_tr.cur_contact;
        } else if (g_tr.cur_box > 0) {
            g_tr.chain_box = g_tr.cur_box;
            g_tr.chain_anim_contact = g_tr.cur_contact;
            g_tr.chain_air = g_tr.anim_air;
        }
        if (p1->atck_no != g_tr.atck_first) {
            g_tr.chain_ok = 1;
        }
        if (g_tr.atk_frames > 1 && p1->atck_no != g_tr.seg_prev_ano) {
            g_tr.seg_no++;
        }
        g_tr.seg_prev_ano = p1->atck_no;
        if (p1->has_atck_box) {
            if (g_tr.box_seg != g_tr.seg_no) {
                g_tr.box_seg = g_tr.seg_no;
                g_tr.chain_contact = 0;
            }
        }
        if ((p1->in_hitstop || (g_air_dummy == 2 && p1->has_atck_box)) && g_tr.box_seg == g_tr.seg_no && g_tr.seg_no > 0 && g_tr.anim_seg > 0 && (!g_tr.air_job || g_tr.anim_air)) {
            /* an air job's chained press that came out on the ground (the light normal whiffed, P1 landed, the second press is a
               standing normal) is not a contact of the measured move. Nor is a later hit of the light normal itself: an attack
               number that changes inside the first press's animation (anim_seg == 0) is still the light normal, as in
               tm_chain_startup */
            g_tr.chain_contact = 1;
        }
    }
    if (p2->in_hitstun) {
        /* The dummy snapshot preserves the landed no-ukemi reaction in reserved[0]. */
        unsigned reaction = d2->reserved[0] ? d2->reserved[0] : d2->dm_no;
        if (!g_tr.p2_stun) {
            g_tr.p2_air_hit = g_hover_held;
        }
        g_tr.p2_stun = 1;
        if (reaction < 64) {
            g_tr.dm_mask |= 1ull << reaction;
        }
    }
    if (p2->in_blockstun) {
        g_tr.p2_block = 1;
    }
    if (g_tr.p2_stun) {
        if (d2->pl_stance == 2) {
            g_tr.saw_air = 1;
        }
        if (d2->down_timer > 0) {
            g_tr.saw_down = 1;
        }
    }
}

/* MVC2_MEASURE_SHOT=n[,limit]: a measurement draws no frames (rd_discard), so a picture of a special move needs this. During the
   first special P1 performs in each job, every nth tick is drawn: with MVC2_SHOT=1,2,3,... those frames are shot_1.bmp, shot_2.bmp
   and so on, in order (the count of frames drawn, not of ticks); at most `limit` (default 40) in each job. The trace says which
   tick each one is.
   The setup token shot:<every>:<limit>[:<start tick>] gives a job its own (tm_shot_job): every nth tick, at most `limit` frames in
   this job, from the start tick on (a probe's tick, counted from the input's first as the SHOT lines count it; a special's tick
   in a job that is not a probe). Every job's frames are numbered from 1 (tm_shot_job: g_shot_count and the front end's count of
   frames drawn start again, host_present_count_reset): the front end's screenshot (main_sdl.c shot_due) names a file by that
   count, so a job's shots are shot_1.bmp on whatever the jobs before it drew and write over their files of the same numbers.
   A job without the token has the environment's shots, numbered the same way. */
static int g_shot_every;    /* n; 0 off */
static int g_shot_limit = 40;   /* the environment's limit, for the whole run */
static int g_shot_env_every;    /* the environment's n */
static int g_shot_cap;          /* the job stops drawing when g_shot_count reaches this: the run's limit, or the job's own on top of the count it began at */
static int g_shot_start;        /* the first tick of the every-nth ticks drawn (a shot: token: its start tick, 1 by default); 0 for the environment's shots, which draw a probe's first tick and then every nth from its second, a special's first and then every nth */
static const char* g_shot_job = ""; /* the move id of the job, for the SHOT lines */
static int g_shot_count;    /* frames drawn so far */
static int g_shot_next;     /* the coming tick is drawn */
static int g_shot_in;       /* P1 was in a special on the last tick */
static int g_shot_exec;     /* the specials seen in this job */
static int g_shot_k;        /* ticks into the current special */
static int g_probe_k = -1;  /* a throw probe (tm_run_probe) is running: the ticks since its input began; every nth is drawn, special or not */
static uint32_t g_p2_bits; /* P2 holds these keys (setup token p2:<digit>, see tm_reset_and_setup); on top of what the scripted dummy presses */
static int g_p2tag_at = -1; /* probe token p2tag:<n>:<len>: P2 presses the counter tag (back + LP+LK, the buttons every other tick) from n ticks after it is first caught or hit, for len ticks; -1 when off */
static int g_p2tag_len;
static int g_p2tag_k = -1; /* the ticks since P2 was first caught or hit in the pass, -1 before */
static int g_p2mash_at = -1; /* probe token p2mash:<n>:<len>: P2 mashes (all six buttons every other tick, down tapped every fourth) from n ticks after it is first caught or hit, for len ticks; -1 when off */
static int g_p2mash_len;
static int g_pbgc_delay = -1; /* probe token p2pbgc:<delay>:<len>:<keys>: P2's pad is nothing from the tick after its advancing guard push
                                 is first seen (back let go, so the push's end does not guard again) until delay ticks after the push
                                 ends, then keys for len ticks; -1 when off */
static int g_pbgc_len;
static uint32_t g_pbgc_keys;
static int g_pbgc_k = -1;    /* the ticks since P2's push ended, -1 before */
static int g_pbgc_push;      /* P2 was in its push on the last snapshot */
/* probe token p2at:<tick>:<keys>:<len>, any number of them: P2 holds keys from probe tick <tick> (counted from the job's input,
   as g_probe_k) for <len> ticks. <keys> is a direction digit (1..9, forward toward P1, read each tick), buttons as in an input
   (LP, PP, LP+HP, A1), or a digit then buttons (2LK); several tokens give a motion (p2at:40:2:2,p2at:42:3:2,p2at:44:6PP:3). The
   tokens take P2's pad from the dummy for the whole pass. Made for the recordings of docs/known-bugs (a victim's own move). */
#define TM_P2AT_MAX 48
static struct {
    int at, len, dir;
    uint32_t btn;
} g_p2at[TM_P2AT_MAX];
static int g_p2at_n;
/* probe token onhit:<keys>:<delay>: P1 presses keys (buttons, a direction digit then buttons, A1, TAG1 ...) on the tick <delay> ticks
   after P2 is first seen hit or caught in the pass (tick 0: the first tick after the frame that put P2 in the state), for 3 ticks */
static int g_onhit_at = -1;      /* <delay>; -1 when off */
static int g_onhit_dir;
static uint32_t g_onhit_btn;
static int g_onhit_k = -1;       /* the ticks since P2 was first seen hit or caught, -1 before */
static int g_dash_at;  /* setup token dash_at:N: P1 presses the dash button (HOST_DASH) so that the game reads it while P1's special is on its frame N (the frame the pose shows); 0 for none */
static int g_dash_cnt; /* the ticks P1's special (act_st 21) has been seen on since the setup: tick 1 is the one the move starts in */
static int g_dash_wait; /* setup token dash_again:K: ticks left until a second press, K after the first (the first one clears g_dash_at) */
static int g_dash_gap;

/* Inputs timed to events, setup tokens on:<event>:<delay>:<chain> (P1's pad) and p2on:<event>:<delay>:<chain> (P2's), probe jobs only.
   <chain> is the input language of a job's input with `|` for the comma (the setup field splits on commas). tm_on_expand runs it
   through tm_run_token once, before the pass, with tm_tick recording the pad of each tick instead of running a frame (g_rec), so a
   chain gives the ticks the same text gives as a job's input; the direction keys are kept as "forward" / "back" (TM_REL_*) and
   resolved on the tick they are played, against the owner's facing. tm_tick then watches for the events (tm_on_detect, on the
   snapshot the last tick left) and plays the chains that fired (tm_on_play), ORed onto P1's pad or, for P2, in place of it. */
#define TM_ON_MAX 16     /* chains in one setup (the seton: tokens count among them) */
#define TM_ON_TICKS 4096 /* ticks in one chain (a [HP] hold alone is 100) */
#define TM_REL_FWD  0x01000000u
#define TM_REL_BACK 0x02000000u
enum { TM_EV_HIT, TM_EV_GUARD, TM_EV_RELEASE, TM_EV_WAKE, TM_EV_LAND, TM_EV_FLASHEND, TM_EV_PREV, TM_EV_N };
/* setup tokens set:<tick>:<item>:<value>[:<len>] and seton:<event>:<delay>:<item>:<value>[:<len>], probe jobs only: a write into a
   field of a fighter (<item> as the field watch names it, <who>.<field> or the raw <who>.w+<hex>:<1|2|4>; the patch's
   MVC2_CS_WATCH_WRITE does it), made on probe tick <tick>, or <delay> ticks after the event, and again each tick for <len> ticks
   (0: to the pass's end). A seton: is a TM_ON of owner 2 that plays no pad: tm_on_detect fires it as it fires a chain. */
#define TM_SET_MAX 32
#define TM_SET_LEN_MAX 3600
typedef struct TM_SET {
    int  at, len;              /* the probe tick (set: only); the ticks written (0: to the pass's end) */
    char item[32], value[32];  /* as MVC2_TR_WRITE */
    char text[40];             /* the token's head, for the trace */
} TM_SET;
typedef struct TM_ON {
    int      owner;            /* 0: P1's pad, 1: P2's, 2: a seton: write (set) */
    TM_SET   set;              /* owner 2: what is written */
    int      ev, fighter, occ; /* the event; the side it is read on (0 P1, 1 P2; -1 for flashend and prev); the nth time it happens */
    int      delay;            /* ticks after the event the chain's first tick is played (0: the very next tick) */
    char     text[24];         /* the event as written (hit#2, land2, guard1), for the trace */
    int      n, first_nz, last_nz; /* the chain is n ticks; the first and the last with a key down (n = last_nz + 1) */
    int      fired, playing;
    int      ev_k, pos, wait;
    int      fin_k;            /* the trace tick (k) of the chain's last tick with a key down, -1 before: the event `prev` of the chain after it */
    uint32_t bits[TM_ON_TICKS];
} TM_ON;
static TM_ON g_on[TM_ON_MAX];
static int   g_on_n;
static TM_SET g_set[TM_SET_MAX]; /* the set: tokens of the job being measured */
static int   g_set_n;
static int   g_on_due[TM_ON_MAX]; /* the seton: writes tm_on_play has due on this tick (an index into g_on), with whether it is the first and the last */
static int   g_on_due_first[TM_ON_MAX], g_on_due_last[TM_ON_MAX];
static int   g_on_due_n;
static int   g_set_err_done;      /* a write the game refused is reported once for the job (SETERR) */
static int   g_on_bypass;     /* a p2on chain took P2's pad from the dummy on this tick (set_dummy_bypass), given back after it */
static int   g_on_cnt[TM_EV_N][2]; /* how often each event has happened, per side, since the pass's first tick */
static struct {
    int   init;
    int   r1[2], act[2], cc[2], down[2], hy;
    int   rel_pend[2];         /* the fighter left PL_CAUGHT into a fresh hit on the last snapshot: a release only if he is not caught again */
    float y[2];
} g_on_prev;                   /* what the last detection saw, for the edges */
static uint32_t* g_rec;        /* tm_on_expand is running: tm_tick appends the pad to this instead of running a frame */
static int       g_rec_n, g_rec_over;
static uint32_t  g_rec_buf[TM_ON_TICKS];

static void tm_shot_init(void) {
    const char* v = getenv("MVC2_MEASURE_SHOT");
    g_shot_every = v != NULL ? atoi(v) : 0;
    if (v != NULL && strchr(v, ',') != NULL && atoi(strchr(v, ',') + 1) > 0) {
        g_shot_limit = atoi(strchr(v, ',') + 1);
    }
    g_shot_env_every = g_shot_every;
    g_shot_cap = g_shot_limit;
    g_shot_start = 0;
    g_shot_count = g_shot_next = g_shot_in = g_shot_exec = g_shot_k = 0;
}

/* The shots of the job about to run (tm_measure_job): the setup's shot:<every>:<limit>[:<start>] or else the environment's,
   counted from 1 whatever the jobs before drew (a warm-up job no longer needs shot:1:1 to leave the numbers to the next one).
   tm_f5_check has already refused a malformed token. A job's own shots need MVC2_SHOT to list their numbers, or they are drawn
   and not saved: that is an F5ERR line, not a silence. rd_discard goes back to 1 so that a job without shots draws nothing,
   whatever the job before left it at. */
static int tm_setup_has(const char* setup, const char* key);
static void tm_f5_err(const TM_JOB* job, const char* what);
static void tm_shot_job(const TM_JOB* job) {
    const char* p = tm_setup_has(job->setup, "shot:") ? strstr(job->setup, "shot:") : NULL;
    int every = 0, limit = 0, start = 0;

    g_shot_job = job->move_id;
    g_shot_every = g_shot_env_every;
    g_shot_cap = g_shot_limit;
    g_shot_start = 0;
    g_shot_count = 0; /* a job's frames are numbered from 1: the front end's count of frames drawn (the file's number) starts again with it */
    host_present_count_reset();
    if (g_sweep_quiet) {
        g_shot_every = 0; /* a sweep's search pass draws nothing: the winning pass is run again with the job's shots (tm_sweep_job) */
        g_shot_next = 0;
        rd_discard = 1;
        return;
    }
    while (p != NULL && p != job->setup && p[-1] != ',') {
        p = strstr(p + 1, "shot:");
    }
    if (p != NULL && sscanf(p, "shot:%d:%d:%d", &every, &limit, &start) >= 2) {
        g_shot_every = every;
        g_shot_cap = g_shot_count + limit;
        g_shot_start = start > 0 ? start : 1; /* the job's own shots count from its first tick: 1, 1 + n, 1 + 2n ... */
        if (getenv("MVC2_SHOT") == NULL) {
            tm_f5_err(job, "shot: MVC2_SHOT is not set, the frames are drawn and not saved");
        }
    }
    g_shot_next = 0;
    rd_discard = 1;
}

/* A probe's first input tick, drawn or not: the one tick tm_shot_observe does not decide, since it decides the tick after the one
   that ran. Before, this tick was drawn without being counted, so each probe job's files ran one past its SHOT lines. */
static void tm_shot_probe_first(void) {
    g_shot_next = g_shot_every > 0 && (g_shot_start == 0 || g_shot_start == 1) && g_shot_count < g_shot_cap;
    if (g_shot_next) {
        g_shot_count++;
        fprintf(tm_trace_out(), "SHOT %d probe_tick=1 job=%s\n", g_shot_count, g_shot_job);
    }
}

static void tm_shot_observe(void) {
    const MVC2_TR_FIGHTER* p1;
    if (g_shot_every <= 0 || !g_have_snap) {
        return;
    }
    p1 = &g_snap.fighters[g_p1_wn];
    if (g_probe_k >= 0) {
        /* the tick after the one that ran is tick k + 2 (the tick numbers of the SHOT lines count from the input's first, 1) */
        g_shot_next = (g_shot_start > 0 ? g_probe_k + 2 >= g_shot_start && (g_probe_k + 2 - g_shot_start) % g_shot_every == 0
                                        : g_probe_k % g_shot_every == 0) && g_shot_count < g_shot_cap;
        if (g_shot_next) {
            g_shot_count++;
            fprintf(tm_trace_out(), "SHOT %d probe_tick=%d job=%s\n", g_shot_count, g_probe_k + 2, g_shot_job);
        }
        g_probe_k++;
        return;
    }
    if (p1->act_st == 21) { /* N_SPECIAL */
        if (!g_shot_in) {
            g_shot_in = 1;
            g_shot_exec++;
            g_shot_k = 0;
        } else {
            g_shot_k++;
        }
        g_shot_next = g_shot_exec == 1 && (g_shot_start > 0 ? g_shot_k + 1 >= g_shot_start && (g_shot_k + 1 - g_shot_start) % g_shot_every == 0
                                                             : g_shot_k % g_shot_every == 0) && g_shot_count < g_shot_cap;
        if (g_shot_next) {
            g_shot_count++;
            fprintf(tm_trace_out(), "SHOT %d special_tick=%d anim=%04x ano=%02x x=%.0f/%.0f y=%.0f job=%s\n", g_shot_count, g_shot_k + 1,
                    (unsigned)p1->anim_no, (unsigned)p1->atck_no, p1->x, g_snap.fighters[g_p2_wn].x, p1->y, g_shot_job);
        }
    } else {
        g_shot_in = 0;
        g_shot_next = 0;
    }
}

static uint32_t tm_dir_bits(int digit);

/* the game's random state (MVC2_CS_RANDOM_SEED, read), for the trace */
static unsigned tm_rnd_state(void) {
    int a = 0, b = 0;
    if (g_api != NULL && g_api->get_char_state != NULL) {
        g_api->get_char_state(0, MVC2_CS_RANDOM_SEED, &a, &b);
    }
    return (unsigned)a & 0xffffu;
}

/* The events of on: / p2on:, read on the snapshot the last tick left (as onhit reads it) and counted per side since the pass began.
   A chain fires on the tick its event's count reaches its occurrence; its first input is `delay` ticks after the event's own tick.
     hit      the side's fighter is hit or caught: its own combo-giver's combo count (sides[].combo_count) goes up, or its routine_1
              leaves 0 (the first hit and a throw, as onhit sees them); every hit of a combo counts, a multi-hit move each hit
     guard    the fighter enters N_GUARD / N_AIR_GUARD (a new guard after a tick out of it; a block string is one)
     release  the fighter's routine_1 leaves PL_CAUGHT and the catcher has let go of him: into the free state (routine_1 0, as the end of
              Omega Red's coil, and of a Web hold) or into the thrown flight (routine_1 3 still in N_CAUGHT, catch_type set: Magneto's
              throw). Into N_DAMAGE (a fresh hit) it is no release when he is caught again on the next snapshot: that is a second catcher
              taking him (Venom's Web hit by the Alpha coil: routine_1 2, 3, 2, `catch_w` changes hands), so such a leave waits one
              snapshot and, if he is out of PL_CAUGHT still, counts at its own tick (the chain's delay is one shorter then)
     wake     the fighter, after N_DOWN / N_GET_UP or after being caught (PL_CAUGHT: a sweep, a throw's slam, Omega Red's coil, which
              leaves him in the air in N_AIR_RECOVER and never in N_DOWN), is actionable again (MVC2_TR_FIGHTER.actionable, the game's
              own free-to-act test: for the coil's victim N_SJUMP_AIR, a few ticks after the release)
     land     the fighter's height goes from above the floor to the floor
     flashend the hyper freeze (hyper_stop) ends
   `prev` is no state of the game: it fires on the tick after the chain before it played its last key (fin_k). */
static void tm_on_detect(void) {
    const MVC2_TR_FIGHTER* fi[2];
    int f, i, hy = g_snap.hyper_stop != 0;
    int late[2] = { 0, 0 }; /* a release counted one snapshot after its tick (the leave into a fresh hit, confirmed) */

    fi[0] = &g_snap.fighters[g_p1_wn];
    fi[1] = &g_snap.fighters[g_p2_wn];
    if (!g_on_prev.init) {
        for (f = 0; f < 2; f++) {
            g_on_prev.rel_pend[f] = 0;
            g_on_prev.r1[f] = 0; /* a fighter already hit at the pass's start counts, as onhit has it */
            g_on_prev.act[f] = fi[f]->act_st;
            g_on_prev.cc[f] = g_snap.sides[f].combo_count;
            g_on_prev.down[f] = 0;
            g_on_prev.y[f] = fi[f]->y;
        }
        g_on_prev.hy = hy;
        g_on_prev.init = 1;
    }
    for (f = 0; f < 2; f++) {
        int r1 = fi[f]->routine_1, act = fi[f]->act_st, a = 1 - f;
        int dcc = g_snap.sides[a].combo_count - g_on_prev.cc[a];
        int rose = r1 != 0 && g_on_prev.r1[f] == 0;
        int was_guard = g_on_prev.act[f] == TM_ACT_GUARD || g_on_prev.act[f] == TM_ACT_AIR_GUARD;

        g_on_cnt[TM_EV_HIT][f] += dcc > 0 ? dcc : rose ? 1 : 0;
        if ((act == TM_ACT_GUARD || act == TM_ACT_AIR_GUARD) && !was_guard) {
            g_on_cnt[TM_EV_GUARD][f]++;
        }
        if (g_on_prev.rel_pend[f]) { /* the leave into a fresh hit of the last snapshot: counted if he is not caught again */
            g_on_prev.rel_pend[f] = 0;
            if (r1 != 2) {
                g_on_cnt[TM_EV_RELEASE][f]++;
                late[f] = 1;
            }
        }
        if (g_on_prev.r1[f] == 2 && r1 != 2) { /* PL_CAUGHT */
            if (r1 == 3 && act == TM_ACT_DAMAGE) {
                g_on_prev.rel_pend[f] = 1; /* a hit while held: the catcher may only have changed (a second catch) */
            } else {
                g_on_cnt[TM_EV_RELEASE][f]++;
            }
        }
        if (r1 == 2 || act == TM_ACT_DOWN || act == TM_ACT_GET_UP) {
            g_on_prev.down[f] = 1;
        }
        if (g_on_prev.down[f] && fi[f]->actionable) {
            g_on_cnt[TM_EV_WAKE][f]++;
            g_on_prev.down[f] = 0;
        }
        if (g_on_prev.y[f] > 0.5f && fi[f]->y <= 0.5f) {
            g_on_cnt[TM_EV_LAND][f]++;
        }
        g_on_prev.r1[f] = r1;
        g_on_prev.act[f] = act;
        g_on_prev.y[f] = fi[f]->y;
    }
    for (f = 0; f < 2; f++) {
        g_on_prev.cc[f] = g_snap.sides[f].combo_count;
    }
    if (g_on_prev.hy && !hy) {
        g_on_cnt[TM_EV_FLASHEND][0]++;
    }
    g_on_prev.hy = hy;
    for (i = 0; i < g_on_n; i++) {
        TM_ON* c = &g_on[i];
        int came, lt;
        if (c->fired) {
            continue;
        }
        came = c->ev == TM_EV_PREV ? (i > 0 && g_on[i - 1].fin_k >= 0)
                                   : g_on_cnt[c->ev][c->ev == TM_EV_FLASHEND ? 0 : c->fighter] >= c->occ;
        if (came) {
            c->fired = c->playing = 1;
            lt = c->ev == TM_EV_RELEASE && c->fighter >= 0 && late[c->fighter];
            c->ev_k = g_probe_k - lt; /* the k of the last tick's lines, the ones that show the event */
            c->wait = c->delay > lt ? c->delay - lt : 0;
            c->pos = 0;
        }
    }
}

/* A chain's pad bits with forward and back turned into keys, against the owner's facing: P1's own (tm_dir_bits), P2's as p2at's
   keys are (forward is toward P1) */
static uint32_t tm_on_resolve(uint32_t raw, int owner) {
    uint32_t fwd, bits = raw & ~(TM_REL_FWD | TM_REL_BACK);
    if (owner == 0) {
        fwd = g_snap.fighters[g_p1_wn].dir != 0 ? JVS_RIGHT : JVS_LEFT;
    } else {
        fwd = g_snap.fighters[g_p2_wn].x > g_snap.fighters[g_p1_wn].x ? JVS_LEFT : JVS_RIGHT;
    }
    if (raw & TM_REL_FWD) {
        bits |= fwd;
    }
    if (raw & TM_REL_BACK) {
        bits |= fwd == JVS_RIGHT ? JVS_LEFT : JVS_RIGHT;
    }
    return bits;
}

/* Plays one tick of every chain that has fired: P1's chains are ORed into *p1, P2's into *p2 (*p2_on says one played a tick). The
   first key down prints `ON <owner> <event> k=<the event's tick> press k=<this tick>`, and every tick with a key down an `ONPAD`
   line with the keys, so a trace shows the pad as the game got it. */
static void tm_on_play(uint32_t* p1, uint32_t* p2, int* p2_on) {
    int i;
    for (i = 0; i < g_on_n; i++) {
        TM_ON* c = &g_on[i];
        uint32_t raw, bits;
        if (!c->playing) {
            continue;
        }
        if (c->wait > 0) {
            c->wait--;
            continue;
        }
        if (c->owner == 2) { /* a seton: write: due on this tick, made by tm_set_apply just before the game runs it */
            g_on_due[g_on_due_n] = i;
            g_on_due_first[g_on_due_n] = c->pos == 0;
            g_on_due_last[g_on_due_n] = c->set.len > 0 && c->pos == c->n - 1;
            g_on_due_n++;
            if (++c->pos >= c->n) {
                c->playing = 0;
            }
            continue;
        }
        raw = c->bits[c->pos];
        bits = tm_on_resolve(raw, c->owner);
        if (c->owner == 0) {
            *p1 |= bits;
        } else {
            *p2 |= bits;
            *p2_on = 1;
        }
        if (g_trace) {
            if (c->pos == c->first_nz) {
                fprintf(tm_trace_out(), "ON %d %s k=%d press k=%d\n", c->owner + 1, c->text, c->ev_k, g_probe_k + 1);
            }
            if (raw != 0u) {
                fprintf(tm_trace_out(), "ONPAD %d k=%d bits=%05x\n", c->owner + 1, g_probe_k + 1, (unsigned)bits);
            }
        }
        if (c->pos == c->last_nz) {
            c->fin_k = g_probe_k + 1;
        }
        if (++c->pos >= c->n) {
            c->playing = 0;
        }
    }
}

/* One write of a set: / seton: token, made now (before the game runs the tick: tm_tick calls this just before host_set_input), on
   the field the patch names (MVC2_CS_WATCH_WRITE). The trace gets `SET k=<probe tick> <item>=<value>` on the first tick of the
   token's writes and on the last (the same line when len is 1; a len 0 hold has only the first), and a seton: write's first one
   is led by `ON set <event> k=<the event's tick> write k=<this tick>`. k is g_probe_k as the trace's P1 / P2 / W lines have it
   after the tick before: the write comes after the lines of k and before the game's tick k+1, so the lines of k+1 are the first
   that show it. A write the game refuses is a SETERR line in the results and in mvc2.log, once for the job, and in the trace. */
static const char* g_set_job = "";
static void tm_set_write(const TM_SET* s, int first, int last, const char* evtext, int ev_k) {
    MVC2_TR_WRITE rq;
    int ok = 0;

    memset(&rq, 0, sizeof rq);
    snprintf(rq.item, sizeof rq.item, "%s", s->item);
    snprintf(rq.value, sizeof rq.value, "%s", s->value);
    if (g_api != NULL && g_api->set_char_state != NULL) {
        ok = g_api->set_char_state(0, MVC2_CS_WATCH_WRITE, (int)(intptr_t)&rq, 0);
    }
    if (ok) {
        if (g_trace && (first || last)) {
            if (first && evtext != NULL) {
                fprintf(tm_trace_out(), "ON set %s k=%d write k=%d\n", evtext, ev_k, g_probe_k);
            }
            fprintf(tm_trace_out(), "SET k=%d %s=%s\n", g_probe_k, s->item, s->value);
        }
        return;
    }
    if (g_trace) {
        fprintf(tm_trace_out(), "SETERR k=%d %s=%s %s\n", g_probe_k, s->item, s->value, rq.err[0] ? rq.err : "the patch has no field write");
    }
    if (!g_set_err_done) {
        g_set_err_done = 1;
        if (g_out_f != NULL) {
            fprintf(g_out_f, "SETERR %s k=%d %s=%s %s\n", g_set_job, g_probe_k, s->item, s->value, rq.err[0] ? rq.err : "the patch has no field write");
            fflush(g_out_f);
        }
        host_log("SETERR %s k=%d %s=%s %s", g_set_job, g_probe_k, s->item, s->value, rq.err[0] ? rq.err : "the patch has no field write");
    }
}

/* the writes of this tick: the set: tokens whose ticks include g_probe_k, and the seton: writes tm_on_play has due */
static void tm_set_apply(void) {
    int i;

    if (g_probe_k < 0 || !g_have_snap) {
        return;
    }
    for (i = 0; i < g_set_n; i++) {
        const TM_SET* s = &g_set[i];
        if (g_probe_k >= s->at && (s->len == 0 || g_probe_k < s->at + s->len)) {
            tm_set_write(s, g_probe_k == s->at, s->len > 0 && g_probe_k == s->at + s->len - 1, NULL, 0);
        }
    }
    for (i = 0; i < g_on_due_n; i++) {
        const TM_ON* c = &g_on[g_on_due[i]];
        tm_set_write(&c->set, g_on_due_first[i], g_on_due_last[i], c->text, c->ev_k);
    }
    g_on_due_n = 0;
}

/* The pass must go on: a chain is playing, or one still waits for its event (the pass is cut at TM_PASS_FRAMES_HYPER ticks after
   the input then, and the chains that never fired print `ON <owner> <event> never`). A seton: write that plays on without end (len 0)
   does not hold the pass: only an event it still waits for does. */
static int tm_on_live(int f) {
    int i, pending = 0;
    for (i = 0; i < g_on_n; i++) {
        if (g_on[i].playing && (g_on[i].owner != 2 || g_on[i].set.len > 0)) {
            return 1;
        }
        pending |= !g_on[i].fired;
    }
    return pending && f < TM_PASS_FRAMES_HYPER;
}

/* One until: condition on the state the last tick left: the item is read through the patch (MVC2_CS_WATCH_READ, src/dc/training_api.c
   tr_watch_read), whatever the watch's list holds. A field that cannot be read now (no fight, no fighter in that team slot) does not hold. */
static int tm_cond_hold(const TM_COND* c) {
    MVC2_TR_READ rq;
    int a, b = 0;

    if (g_api == NULL || g_api->get_char_state == NULL) {
        return 0;
    }
    memset(&rq, 0, sizeof rq);
    snprintf(rq.item, sizeof rq.item, "%s", c->item);
    a = (int)(intptr_t)&rq;
    if (!g_api->get_char_state(0, MVC2_CS_WATCH_READ, &a, &b) || !rq.ok) {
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

/* The win test of a sweep's pass, after each tick the pass runs from its input's first (g_probe_k is the trace's k by then): every
   condition holds on this tick, and so for the sweep's `ticks` ticks in a row, all inside untilwin: if there is one. The first such
   run wins, its first tick is g_until_win_k, and the pass goes on to its own end as a pass without the test does. */
static void tm_until_tick(void) {
    const TM_SWEEP* sw = g_until_sw;
    int ci, k = g_probe_k, hold = 1;

    if (sw == NULL || g_until_win_k > 0 || k < 1) {
        return;
    }
    if (!g_have_snap || (sw->win_to > 0 && (k < sw->win_from || k > sw->win_to))) {
        g_until_run = 0;
        return;
    }
    for (ci = 0; ci < sw->ncond && hold; ci++) {
        hold = tm_cond_hold(&sw->cond[ci]);
    }
    if (!hold) {
        g_until_run = 0;
        return;
    }
    if (++g_until_run == 1) {
        g_until_run_k = k;
    }
    if (g_until_run >= sw->ticks) {
        g_until_win_k = g_until_run_k;
    }
}

static void tm_tick(uint32_t p1_bits) {
    HOST_INPUT in;
    uint32_t on_p2 = 0u;
    int on_p2_play = 0;
    if (g_rec != NULL) {
        /* tm_on_expand: the tick is only written down */
        if (g_rec_n < TM_ON_TICKS) {
            g_rec[g_rec_n++] = p1_bits;
        } else {
            g_rec_over = 1;
        }
        return;
    }
    memset(&in, 0, sizeof in);
    if (g_dash_at > 0 && g_dash_cnt == g_dash_at) {
        p1_bits |= HOST_DASH; /* read in the tick after frame g_dash_at */
        g_dash_at = 0;
        g_dash_wait = g_dash_gap;
    } else if (g_dash_wait > 0 && --g_dash_wait == 0) {
        p1_bits |= HOST_DASH;
    }
    if (g_onhit_at >= 0 && g_have_snap) {
        if (g_onhit_k < 0 && g_snap.fighters[g_p2_wn].routine_1 != 0) {
            g_onhit_k = 0;
        }
        if (g_onhit_k >= 0) {
            if (g_onhit_k >= g_onhit_at && g_onhit_k < g_onhit_at + 3) {
                p1_bits |= tm_dir_bits(g_onhit_dir) | g_onhit_btn;
                if (g_trace && g_onhit_k == g_onhit_at) {
                    fprintf(tm_trace_out(), "ONHIT press tick=%d keys=%05x\n", g_probe_k, (unsigned)(tm_dir_bits(g_onhit_dir) | g_onhit_btn));
                }
            }
            g_onhit_k++;
        }
    }
    g_on_due_n = 0;
    if (g_on_n > 0 && g_probe_k >= 0 && g_have_snap) {
        uint32_t on_p1 = 0u;
        tm_on_detect();
        tm_on_play(&on_p1, &on_p2, &on_p2_play);
        p1_bits |= on_p1;
    }
    in.player[0] = p1_bits;
    training_tick();
    training_dummy_tick();
    training_dummy_apply_p2_input(&in);
    if (g_p2_bits != 0u && g_have_snap && g_snap.fighters[g_p2_wn].routine_1 != 0) {
        g_p2_bits = 0u; /* caught or hit: P2 lets go of the stick */
    }
    in.player[1] |= g_p2_bits;
    if ((g_p2tag_at >= 0 || g_p2mash_at >= 0) && g_have_snap) {
        if (g_p2tag_k < 0 && g_snap.fighters[g_p2_wn].routine_1 != 0) {
            g_p2tag_k = 0;
        }
        if (g_p2mash_at >= 0 && g_p2tag_k >= g_p2mash_at && g_p2tag_k < g_p2mash_at + g_p2mash_len) {
            if (((g_p2tag_k - g_p2mash_at) & 1) == 0) {
                in.player[1] |= JVS_B1 | JVS_B2 | JVS_B3 | JVS_B4 | JVS_B5 | JVS_B6;
            }
            if (((g_p2tag_k - g_p2mash_at) & 3) == 0) {
                in.player[1] |= JVS_DOWN; /* down, never back: no counter tag */
            }
        }
        if (g_p2tag_at >= 0 && g_p2tag_k >= g_p2tag_at && g_p2tag_k < g_p2tag_at + g_p2tag_len) {
            /* back is away from P1, as pl_counter_tag_back_bit reads it; the buttons go down on every other tick, each a fresh press */
            in.player[1] |= g_snap.fighters[g_p2_wn].x > g_snap.fighters[g_p1_wn].x ? JVS_RIGHT : JVS_LEFT;
            if (((g_p2tag_k - g_p2tag_at) & 1) == 0) {
                in.player[1] |= JVS_B1 | JVS_B4;
            }
        }
        if (g_p2tag_k >= 0) {
            g_p2tag_k++;
        }
    }
    if (g_pbgc_delay >= 0 && g_have_snap) {
        const MVC2_TR_FIGHTER* f2 = &g_snap.fighters[g_p2_wn];
        int r2 = g_di.fighters[g_p2_wn].routine_2;
        int push = (f2->act_st == TM_ACT_GUARD && r2 == 3) || (f2->act_st == TM_ACT_AIR_GUARD && r2 == 2);
        if (g_pbgc_k < 0 && g_pbgc_push && !push) {
            g_pbgc_k = 0;
            if (g_trace) {
                fprintf(tm_trace_out(), "P2PBGC end tick=%d act=%d r2=%d\n", g_probe_k, f2->act_st, r2);
            }
        }
        g_pbgc_push = push;
        if (push && g_pbgc_k < 0) {
            in.player[1] = 0u; /* back held at the push's end would guard again, the stun left kept (pl_stand_ret, act_guard) */
        }
        if (g_pbgc_k >= 0 && g_pbgc_k < g_pbgc_delay + g_pbgc_len) {
            in.player[1] = g_pbgc_k >= g_pbgc_delay ? g_pbgc_keys : 0u;
            if (g_trace && g_pbgc_k == g_pbgc_delay) {
                fprintf(tm_trace_out(), "P2PBGC press tick=%d keys=%05x\n", g_probe_k, (unsigned)g_pbgc_keys);
            }
            g_pbgc_k++;
        }
    }
    if (g_p2at_n > 0 && g_probe_k >= 0 && g_have_snap) {
        int pi;
        uint32_t fwd = g_snap.fighters[g_p2_wn].x > g_snap.fighters[g_p1_wn].x ? JVS_LEFT : JVS_RIGHT;
        uint32_t back = fwd == JVS_LEFT ? JVS_RIGHT : JVS_LEFT;
        for (pi = 0; pi < g_p2at_n; pi++) {
            int d = g_p2at[pi].dir;
            if (g_probe_k < g_p2at[pi].at || g_probe_k >= g_p2at[pi].at + g_p2at[pi].len) {
                continue;
            }
            in.player[1] |= g_p2at[pi].btn;
            in.player[1] |= d == 1 || d == 2 || d == 3 ? JVS_DOWN : d == 7 || d == 8 || d == 9 ? JVS_UP : 0u;
            in.player[1] |= d == 1 || d == 4 || d == 7 ? back : d == 3 || d == 6 || d == 9 ? fwd : 0u;
        }
    }
    if (on_p2_play) {
        /* a p2on chain is P2's whole pad on this tick: the dummy's guard and options and the other P2 tokens do not fight it. The game
           reads P2's pad from the host input only while the dummy bypass is on (as p2at: has it), so it is on for these ticks */
        in.player[1] = on_p2;
        if (g_api != NULL && g_api->set_dummy_bypass != NULL) {
            g_api->set_dummy_bypass(1);
        }
        g_on_bypass = 1;
    } else if (g_on_bypass) {
        g_on_bypass = 0;
        if (g_api != NULL && g_api->set_dummy_bypass != NULL) {
            g_api->set_dummy_bypass(g_p2at_n > 0 || training_dummy_bypass_active()); /* as it was without the token */
        }
    }
    tm_set_apply(); /* the set: / seton: writes: after everything above, just before the game runs the tick */
    host_set_input(&in);
    if (g_api != NULL && g_api->set_turbo_bypass != NULL) {
        g_api->set_turbo_bypass(1); /* one displayed frame is one game tick (no speed-rate catch-up) */
    }
    if (g_shot_every > 0) {
        rd_discard = !g_shot_next;
    }
    naomi_run_frame();
    sdl_audio_step_silent();
    tm_observe();
    tm_shot_observe();
    if (g_hover > 0 && g_have_snap && g_api->set_char_state != NULL) {
        if (g_snap.fighters[g_p2_wn].routine_1 != 0) {
            g_hover_done = 1;
        }
        g_hover_held = !g_hover_done && g_api->set_char_state(1, MVC2_CS_HOLD_AIR, g_hover, 0);
        if (g_hover_held) {
            g_p2_bits = 0u; /* he hangs: the stick that made him jump is let go */
        }
    }
    if (g_lie && !g_lie_done && g_have_snap && g_api->set_char_state != NULL) {
        int held = g_api->set_char_state(1, MVC2_CS_LIE_DOWN, 0, 0);
        if (g_lie_held && !held) {
            g_lie_done = 1; /* out of the lying step: a hit (he is in a reaction of his own now) or anything else */
            if (g_snap.fighters[g_p2_wn].routine_1 != 0) {
                g_tr.p2_down_hit = (int)g_di.fighters[g_p2_wn].dm_no + 1;
            }
        }
        g_lie_held = held;
    }
    if (g_have_snap && g_snap.fighters[g_p1_wn].act_st == 21 && g_dash_cnt < 1000) {
        g_dash_cnt++;
    }
    if (g_probe_k >= 0 && g_shot_every <= 0) {
        g_probe_k++; /* a probe counts its ticks without shots too */
    }
    if (g_probe_k >= 0 && g_until_sw != NULL) {
        tm_until_tick(); /* a sweep's win test, on the tick the trace's W line below reads */
    }
    if (g_trace && g_have_snap) {
        const MVC2_TR_FIGHTER* p1 = &g_snap.fighters[g_p1_wn];
        const FM_SLOT* sl = &g_fm.slots[g_p1_wn];
        fprintf(tm_trace_out(), "T in=%05x st=%d atk=%d box=%d hs=%d act=%d ano=%02x anim=%04x | mv=%d sa=%d hmd=%d su=%d | seg=%d clk=%d cbox=%d p2hs=%d p2st=%d p2bl=%d hy=%d x=%.0f/%.0f y=%.0f\n",
                (unsigned)p1_bits, p1->act_st, p1->is_attacking, p1->has_atck_box, p1->in_hitstop, p1->actionable, p1->atck_no,
                (unsigned)p1->anim_no, sl->in_move, sl->saw_active, sl->has_move_data, sl->last_startup, g_tr.anim_seg, g_tr.cur_clock,
                g_tr.cur_box, g_snap.fighters[g_p2_wn].in_hitstop, g_snap.fighters[g_p2_wn].in_hitstun,
                g_snap.fighters[g_p2_wn].in_blockstun, g_snap.hyper_stop, p1->x, g_snap.fighters[g_p2_wn].x, p1->y);
        if (g_probe_k >= 0) {
            /* a throw probe: P2's state each tick (routine_1 2 = caught, 3 = hit; dm_no; routine_2; stance; vitality; position;
               the bounces the combo has spent) */
            const MVC2_TR_FIGHTER* p2 = &g_snap.fighters[g_p2_wn];
            const MVC2_TR_DUMMY_FIGHTER* d2 = &g_di.fighters[g_p2_wn];
            /* P1 to two decimals: the T line rounds to whole units; cc is the combo P1 is making (its side's combo total), sd the
               dash cancels out of her shot moves that Morrigan has made in it (0 for any other character) */
            fprintf(tm_trace_out(), "P1 k=%d act=%d x=%.2f y=%.2f cc=%d sd=%d ch=%02x rnd=%04x\n", g_probe_k, p1->act_st, p1->x, p1->y, g_snap.sides[0].combo_count,
                    p1->shot_dash_cnt, (unsigned)p1->char_no, tm_rnd_state());
            fprintf(tm_trace_out(), "P2 k=%d r1=%d r2=%d dm=%d st=%d act=%d vit=%d x=%.1f y=%.1f anim=%04x gb=%d wb=%d hs=%d at=%d gt=%d g1=%d\n", g_probe_k, p2->routine_1,
                    d2->routine_2, d2->dm_no, d2->pl_stance, p2->act_st, p2->vital, p2->x, p2->y, (unsigned)p2->anim_no, p2->gb_used, p2->wb_used,
                    p2->in_hitstop, d2->can_air_tech, d2->can_ground_tech, g_snap.sides[0].gauge_level * 144 + g_snap.sides[0].gauge);
            if (g_watch_on) {
                /* MVC2_MEASURE_WATCH: the chosen fields of the works and the globals, read now, one line after the P2 line */
                fprintf(tm_trace_out(), "W k=%d%s\n", g_probe_k, tm_watch_text());
            }
            if (g_ef_on) {
                /* MVC2_MEASURE_EF: the live works of the chosen effects, after the W line (or the P2 line) */
                tm_print_lines("E", MVC2_CS_EF_LINES);
            }
        }
        if (g_wf_poll) {
            /* MVC2_WORK_TRACE: the work allocations that failed since the last tick (src/hit_work.c work_fail_take) */
            tm_print_lines("WORKFAIL", MVC2_CS_WORK_FAIL);
        }
        if (g_control_phase > 0) {
            /* the control_phase release: P1's phase, whether the phase was seen and whether P1 is released */
            fprintf(tm_trace_out(), "CTRL r2=%d want=%d entry=%d seen=%d rel=%d\n", g_control_r2, g_control_phase, g_control_entry,
                    g_tr.control_seen, g_tr.control_reached);
        }
        if (p1->has_atck_box) {
            /* the screen boxes of this frame: P1's attack boxes (A) and P2's hurt boxes (H), x0 y0 x1 y1 */
            int bi;
            for (bi = 0; bi < g_snap.box_count && bi < MVC2_TR_MAX_BOXES; bi++) {
                const MVC2_TR_BOX* b = &g_snap.boxes[bi];
                if ((b->kind == MVC2_TR_BOX_ATCK && b->side == 0 && b->active) || (b->kind == MVC2_TR_BOX_HURT && b->side == 1)) {
                    fprintf(tm_trace_out(), "B %c %.0f %.0f %.0f %.0f live=%d fl=%x\n", b->kind == MVC2_TR_BOX_ATCK ? 'A' : 'H', b->x0, b->y0, b->x1, b->y1,
                            b->active, (unsigned)b->flags);
                }
            }
        }
    }
}

static uint32_t tm_dir_bits(int digit) {
    int right = g_have_snap ? (g_snap.fighters[g_p1_wn].dir != 0) : 1;
    uint32_t fwd = right ? JVS_RIGHT : JVS_LEFT;
    uint32_t back = right ? JVS_LEFT : JVS_RIGHT;
    if (g_rec != NULL) {
        fwd = TM_REL_FWD; /* tm_on_expand: forward and back are turned into keys when the tick is played (tm_on_resolve) */
        back = TM_REL_BACK;
    }
    switch (digit) {
    case 1: return JVS_DOWN | back;
    case 2: return JVS_DOWN;
    case 3: return JVS_DOWN | fwd;
    case 4: return back;
    case 6: return fwd;
    case 7: return JVS_UP | back;
    case 8: return JVS_UP;
    case 9: return JVS_UP | fwd;
    default: return 0u;
    }
}

static void tm_hold(int digit, uint32_t btn, int frames) {
    int i;
    for (i = 0; i < frames; i++) {
        tm_tick(tm_dir_bits(digit) | btn);
    }
}

/* ----------------------------------------------------------------- inputs */

/* Parses "LP", "PP", "LP+HP", "any", "MP", "A1" ... into bits. *chain is set to 1 (MP) or 2 (MK): MvC2 has four attack buttons,
   so a medium normal is the light button pressed again during the light normal. A1 and A2 are the assist buttons: 236+A1 is
   the snapback (LP+LK and HP+HK tag, pl_change_ck). */
static int g_buttons_bad; /* tm_buttons met a character that is not a button name */
static uint32_t tm_buttons(const char* s, int hyper, int* chain) {
    uint32_t b = 0u;
    *chain = 0;
    while (*s) {
        if (*s == '+') {
            s++;
        } else if (strncmp(s, "A1", 2) == 0) {
            b |= JVS_B3;
            s += 2;
        } else if (strncmp(s, "A2", 2) == 0) {
            b |= JVS_B6;
            s += 2;
        } else if (strncmp(s, "LP", 2) == 0) {
            b |= JVS_B1;
            s += 2;
        } else if (strncmp(s, "HP", 2) == 0) {
            b |= JVS_B2;
            s += 2;
        } else if (strncmp(s, "LK", 2) == 0) {
            b |= JVS_B4;
            s += 2;
        } else if (strncmp(s, "HK", 2) == 0) {
            b |= JVS_B5;
            s += 2;
        } else if (strncmp(s, "MP", 2) == 0) {
            b |= JVS_B1;
            *chain = 1;
            s += 2;
        } else if (strncmp(s, "MK", 2) == 0) {
            b |= JVS_B4;
            *chain = 2;
            s += 2;
        } else if (strncmp(s, "PP", 2) == 0) {
            b |= JVS_B1 | JVS_B2;
            s += 2;
        } else if (strncmp(s, "KK", 2) == 0) {
            b |= JVS_B4 | JVS_B5;
            s += 2;
        } else if (strncmp(s, "TAG1", 4) == 0) {
            b |= JVS_B1 | JVS_B4; /* the tag-in of the first partner: LP+LK (pl_change_ck, src/pl_com.c: tag_buttons_ck on KEY_LIGHT) */
            s += 4;
        } else if (strncmp(s, "TAG2", 4) == 0) {
            b |= JVS_B2 | JVS_B5; /* the second partner: HP+HK (KEY_HEAVY) */
            s += 4;
        } else if (strncmp(s, "START", 5) == 0) {
            /* Start alone (the game's pause key, src/pl_sw.c pause_sw_ck, unless LK is down). The measurement's ticks go to the game as
               they are set, past the training filter (training_filter_input is in the player's input path only), so this is Start and
               nothing else; "Start" below keeps the taunt chord */
            b |= JVS_START;
            s += 5;
        } else if (strncmp(s, "Start", 5) == 0) {
            /* the taunt, the last key of Dan's and Servbot's taunt-motion moves. The training filter keeps a bare Start for its own
               reset chord (Start + a direction repositions the dummy), so Start goes with LK, the port's taunt chord (input_extra.c) */
            b |= JVS_START | JVS_B4;
            s += 5;
        } else if (strncmp(s, "any", 3) == 0) {
            b |= hyper ? (JVS_B1 | JVS_B2) : JVS_B1;
            s += 3;
        } else if (*s == 'P') {
            b |= hyper ? (JVS_B1 | JVS_B2) : JVS_B1;
            s++;
        } else if (*s == 'K') {
            b |= hyper ? (JVS_B4 | JVS_B5) : JVS_B4;
            s++;
        } else {
            if (*s != ' ') {
                g_buttons_bad = 1; /* a letter that is no button: tm_hold_parse refuses it, the input language elsewhere has always skipped it */
            }
            s++;
        }
    }
    return b;
}

static int g_chain_tight; /* the chain retry: a ground job's fighters pressed together (tm_close_in) and the second press made in hitstop */
static int g_air_close;   /* an air chain's contact pass starts from the pushed-together stand (tm_run_chain_contact_pass); g_air_close_used: it was the one that touched */
static int g_air_close_used;
static int g_air_low;     /* a contact pass of this job touched P2 only from the late, low jumps of tm_run_contact_pass (note token air_low) */
static int g_air_act;     /* an air job: the act_st its own jump attacked in (the whiff pass), which a contact pass must match; -1 = not known */
static int g_not_air;     /* a contact pass of this job put aside a contact made by an attack that was not the air move (tm_air_attack): one it would have taken, or one its result would have shown (note token not_air) */
static int g_mash_waits;  /* the presses of this job that tm_chain_press held back from a mash special (see tm_mash) */

#define TM_N_NML_ATCK 20 /* act_st of a normal attack: N_NML_ATCK, include/pl_def.h:88, set by nml_atck_set (pl_act.c:1032) */

/* The mash specials. com_renda_ck (src/pl_com.c:1034-1085) counts the press edges of one button kind (pl_sw_now, an edge:
   pl_sub.c:767), each within com[1] ticks of the one before, and starts the special at the com[0]th. The command check that
   calls it runs on every tick, hitstop included (pl_wait_com_ck at pl_main.c:249, before the hitstop test at :259). Three
   characters call it, all with 4 presses within 10 ticks, and a chain's second press is that button kind for them: */
#define TM_MASH_PRESSES 4 /* com[0] */
#define TM_MASH_WINDOW 10 /* com[1]: a press counts when it comes fewer ticks than this after the one before */
static const struct {
    unsigned char char_id;
    uint32_t      kind;
} tm_mash_tbl[] = {
    { 0x14, JVS_B1 | JVS_B2 }, /* Son Son: com_fuusetsu, KEY_PUNCH (s_pl14.c:63, checked at :171) */
    { 0x1b, JVS_B4 | JVS_B5 }, /* Chun-Li: com_hyakuretsu, KEY_KICK (s_pl1b.c:62, checked at :215) */
    { 0x2f, JVS_B1 | JVS_B2 }, /* Silver Samurai: com_rapid_rapid, KEY_PUNCH (s_pl2f.c:77, checked at :284) */
};

/* Whether P1 has a mash special on the button kind of `btn`. */
static int tm_mash(uint32_t btn) {
    size_t i;
    if (!g_have_snap) {
        return 0;
    }
    for (i = 0; i < sizeof tm_mash_tbl / sizeof tm_mash_tbl[0]; i++) {
        if (tm_mash_tbl[i].char_id == g_snap.fighters[g_p1_wn].char_no && (tm_mash_tbl[i].kind & btn) != 0u) {
            return 1;
        }
    }
    return 0;
}

/* The stop test of the second press: the chained move is out when the attack number changed and a new animation began (a light
   normal that hits twice, Morrigan's 2LP, changes its attack number inside its own animation). The move it reached must be a
   normal attack; anything else (a special the press started) is recorded, and the job gives no numbers (chain_special).
   Only this test sets chain_special (tm_observe does not), so a move it never sees on one of its ticks is not recorded. */
static int tm_chain_out(void) {
    const MVC2_TR_FIGHTER* p1 = &g_snap.fighters[g_p1_wn];
    if (p1->is_attacking && p1->atck_no != g_tr.atck_first && g_tr.anim_seg > 0) {
        if (p1->act_st != TM_N_NML_ATCK && !g_tr.chain_special) {
            g_tr.chain_special = 1;
            g_tr.chain_special_act = p1->act_st;
            g_tr.chain_special_anim = p1->anim_no;
        }
        return 1;
    }
    return 0;
}

/* The second press of a MP / MK chain: press again until the chained normal is out (tm_chain_out), starting once the light
   normal's attack box is live (or 6 frames into it). g_chain_tight instead lets go at once, waits until the light normal touches
   P2 (at most 40 ticks), then presses once inside its hitstop, or every other tick outside it.
   The presses come every 3 ticks. For a character with a mash special on the button kind (tm_mash), the press that would be the
   special's last in a count waits until the count has lapsed instead: com_renda_count clears the count on the tick its timer runs
   out, TM_MASH_WINDOW ticks after the last press, and a press on that tick is not counted, so a press one tick later starts a new
   count. Every other job presses as before, tick for tick. */
static void tm_chain_press(int digit, uint32_t btn) {
    int i, since = 0;
    /* the press edges the mash count sees, on ticks counted from the first press's edge: tm_run_token held that press for the 2
       ticks before this call, from a released button */
    int mash = tm_mash(btn), tick = 2, last_edge = 0, run = 1, down = 1;
    if (g_rec != NULL) {
        /* tm_on_expand: no move is out to watch, so the second press is the one the live code makes when the light normal has been
           attacking 6 ticks (`since`): released for 6 ticks, pressed for 2, released for 1 */
        tm_hold(digit, 0u, 6);
        tm_hold(digit, btn, 2);
        tm_tick(tm_dir_bits(digit));
        return;
    }
    if (g_chain_tight) {
        /* the game takes the chain (pl_act.c pl_nml_atck_ck) only on a new press: pl_now_lvbt is the press's first tick
           (pl_sub.c:767), and pl_stop_now keeps one made during hitstop (pl_main.c:262). So release the button for a tick, wait for
           the hitstop, and press once inside it: the chain starts on the first tick after the hitstop, and one press costs the mash
           count only one edge */
        int buffered = 0;
        tm_tick(tm_dir_bits(digit));
        tick++;
        down = 0;
        if (tm_chain_out()) {
            return;
        }
        for (i = 0; i < 40; i++) {
            const MVC2_TR_FIGHTER* p1 = &g_snap.fighters[g_p1_wn];
            if (!g_have_snap || (g_tr.p1_attacked && !p1->is_attacking)) {
                return;
            }
            if (p1->in_hitstop || g_tr.light_contact) {
                break;
            }
            tm_tick(tm_dir_bits(digit));
            tick++;
        }
        for (i = 0; i < 60; i++) {
            const MVC2_TR_FIGHTER* p1 = &g_snap.fighters[g_p1_wn];
            if (!g_have_snap || (g_tr.p1_attacked && !p1->is_attacking)) {
                return;
            }
            if (p1->in_hitstop) {
                if (!buffered) {
                    if (mash && run >= TM_MASH_PRESSES - 1 && tick - last_edge < TM_MASH_WINDOW) {
                        g_mash_waits++;
                        while (tick - last_edge <= TM_MASH_WINDOW) {
                            tm_tick(tm_dir_bits(digit));
                            tick++;
                            if (tm_chain_out()) {
                                return;
                            }
                        }
                    }
                    run = tick - last_edge < TM_MASH_WINDOW ? run + 1 : 1;
                    last_edge = tick;
                    tm_tick(tm_dir_bits(digit) | btn);
                    tick++;
                    buffered = 1;
                    if (tm_chain_out()) {
                        return;
                    }
                } else {
                    tm_tick(tm_dir_bits(digit));
                    tick++;
                    if (tm_chain_out()) {
                        return;
                    }
                }
            } else {
                buffered = 0;
                if (mash && run >= TM_MASH_PRESSES - 1 && tick - last_edge < TM_MASH_WINDOW) {
                    g_mash_waits++;
                    while (tick - last_edge <= TM_MASH_WINDOW) {
                        tm_tick(tm_dir_bits(digit));
                        tick++;
                        if (tm_chain_out()) {
                            return;
                        }
                    }
                }
                run = tick - last_edge < TM_MASH_WINDOW ? run + 1 : 1;
                last_edge = tick;
                tm_tick(tm_dir_bits(digit) | btn);
                tick++;
                if (tm_chain_out()) {
                    return;
                }
                tm_tick(tm_dir_bits(digit));
                tick++;
                if (tm_chain_out()) {
                    return;
                }
            }
        }
        return;
    }
    for (i = 0; i < 40; i++) {
        const MVC2_TR_FIGHTER* p1 = &g_snap.fighters[g_p1_wn];
        if (g_tr.p1_attacked) {
            since++;
        }
        if (p1->has_atck_box || since >= 6) {
            break;
        }
        tm_tick(tm_dir_bits(digit));
        tick++;
        down = 0;
    }
    for (i = 0; i < 24; i++) {
        if (!down) {
            if (mash && run >= TM_MASH_PRESSES - 1 && tick - last_edge < TM_MASH_WINDOW) {
                g_mash_waits++;
                while (tick - last_edge <= TM_MASH_WINDOW) {
                    tm_tick(tm_dir_bits(digit));
                    tick++;
                    /* a press buffered in the light normal's hitstop (pl_stop_now, pl_main.c:262) starts the chained normal on the
                       first tick after it (act_nml_atck, pl_main.c:1160): no press follows a chained move that is out */
                    if (tm_chain_out()) {
                        return;
                    }
                }
            }
            run = tick - last_edge < TM_MASH_WINDOW ? run + 1 : 1;
            last_edge = tick;
        }
        tm_hold(digit, btn, 2);
        tm_tick(tm_dir_bits(digit));
        tick += 3;
        down = 0;
        if (tm_chain_out()) {
            break;
        }
    }
}

/* The token `h:<D>:<N>[:<buttons>]` of the input language (p starts with "h:"): the direction D (1 to 9, as in a motion) for N ticks
   (1 to 3600), with the buttons down as well when they are given (`h:6:40:LP`: walk forward 40 ticks with LP held; tm_buttons'
   names, `+` between them: `h:6:40:LP+LK`). Fills the direction, the ticks and the pad's buttons and returns 1; or returns 0 with the
   reason in why: the form is not that, N is not a whole number in range, the buttons are empty or have a name that is none. */
static int tm_hold_parse(const char* p, int hyper, int* digit, int* frames, uint32_t* btn, char* why, size_t whysize) {
    char* end;
    long n;
    int chain = 0;

    *btn = 0u;
    if (p[2] < '1' || p[2] > '9' || p[3] != ':') {
        snprintf(why, whysize, "h:<direction 1 to 9>:<ticks 1 to 3600>[:<buttons>]");
        return 0;
    }
    n = strtol(p + 4, &end, 10);
    if (end == p + 4 || n < 1 || n > 3600 || (*end != 0 && *end != ':' && *end != ' ')) {
        snprintf(why, whysize, "h:%c:<ticks 1 to 3600, a whole number>[:<buttons>]", p[2]);
        return 0;
    }
    while (*end == ' ') {
        end++;
    }
    if (*end == ':') {
        const char* names = end + 1;
        g_buttons_bad = 0;
        *btn = tm_buttons(names, hyper, &chain);
        if (*names == 0 || *btn == 0u || g_buttons_bad) {
            snprintf(why, whysize, "h:%c:%ld:<buttons: LP HP LK HK PP KK MP MK A1 A2 TAG1 TAG2 START Start, joined by +>", p[2], n);
            return 0;
        }
    } else if (*end != 0) {
        snprintf(why, whysize, "h:%c:%ld has something after the ticks that is not :<buttons>", p[2], n);
        return 0;
    }
    *digit = p[2] - '0';
    *frames = (int)n;
    return 1;
}

/* An input token the harness refuses while it plays it (an on: / p2on: chain is refused when the job is read, with the reason in its
   JOBERR line, and is not played again): an INPUTERR line in the results and in mvc2.log, and the pass goes on without it */
static char g_chain_why[96]; /* the reason of the last token refused while an on: / p2on: chain was expanded (tm_on_expand adds it to its error) */
static void tm_input_err(const char* tok, const char* why) {
    if (g_rec != NULL) {
        snprintf(g_chain_why, sizeof g_chain_why, "%s", why);
        return;
    }
    if (g_out_f != NULL) {
        fprintf(g_out_f, "INPUTERR %.40s %s\n", tok, why);
        fflush(g_out_f);
    }
    host_log("INPUTERR %.40s %s", tok, why);
}

/* One token of an input spec: [charge]motion[+buttons], optional "air " / "j." prefix. Returns 0 if it is empty. */
static int tm_run_token(const char* tok, int hyper, int charge_in_setup) {
    char buf[TM_SETUP], digits[16];
    const char* p;
    int nd = 0, chain = 0, i, back_charge = 0;
    uint32_t btn;

    snprintf(buf, sizeof buf, "%s", tok);
    p = buf;
    while (*p == ' ') {
        p++;
    }
    if (strncmp(p, "w:", 2) == 0) {
        /* "w:N" idles N frames inside an input: a follow-up button that must come while the move is in flight
           (Bison's Somersault Skull Diver, Gambit's Cajun Escape: the dive starts on a second punch in the air) */
        for (i = atoi(p + 2); i > 0; i--) {
            tm_tick(0u);
        }
        return 1;
    }
    if (strncmp(p, "h:", 2) == 0) {
        /* "h:D:N" holds the direction D (1..9, as in a motion) for N frames with no button: a direction that must still be held
           when a move it started takes its input (Morrigan's air dash reads the stick when the dash itself begins, a few frames
           after the two punches that started it) */
        /* "h:D:N:BTN" holds the buttons BTN (PP, LP, ...) down as well: two punches kept down through a dash, to see that a held
           button does not start the next one, or a walk with a button held (`h:6:40:LP`; the first of the N frames is the press,
           so on the ground the normal it starts runs first and the walk goes on after it). A form that is not one of these is
           refused, not cut (tm_hold_parse). */
        char why[96];
        int digit = 0, frames = 0;
        uint32_t held = 0u;
        if (!tm_hold_parse(p, hyper, &digit, &frames, &held, why, sizeof why)) {
            tm_input_err(tok, why);
            return 0;
        }
        tm_hold(digit, held, frames);
        return 1;
    }
    if (strncmp(p, "m:", 2) == 0 && p[2] >= '1' && p[2] <= '9' && p[3] == ':') {
        /* "m:D:BTN:N" mashes: BTN with the direction D down for one tick and up for two, N times; a cancel whose window
           is not known to the tick (a reverse-beat string: each press is refused until the normal before it has hit) */
        const char* colon = strchr(p + 4, ':');
        char bs[16];
        int held_chain = 0, n = colon ? atoi(colon + 1) : 1;
        uint32_t mb;
        snprintf(bs, sizeof bs, "%.*s", colon ? (int)(colon - (p + 4)) : (int)strlen(p + 4), p + 4);
        mb = tm_buttons(bs, hyper, &held_chain);
        for (; n > 0; n--) {
            tm_hold(p[2] - '0', mb, 1);
            tm_hold(p[2] - '0', 0u, 2);
        }
        return 1;
    }
    if (strncmp(p, "air ", 4) == 0) {
        p += 4;
    }
    if (strncmp(p, "j.", 2) == 0) {
        p += 2;
    }
    if (*p >= '3' && *p <= '9' && p[1] >= '0' && p[1] <= '9' && p[2] == '0' && (p[3] == '+' || p[3] == 0)) {
        /* a rotation (360, 720): the four ways in turning order, the buttons with the last */
        static const int rot[4] = { 6, 2, 4, 8 };
        int steps = atoi(p) / 90, n;
        p += 3;
        if (*p == '+') {
            p++;
        }
        btn = tm_buttons(p, hyper, &chain);
        for (n = 0; n < steps; n++) {
            tm_hold(rot[n & 3], n == steps - 1 ? btn : 0u, n == steps - 1 ? 3 : 2);
        }
        tm_tick(0u);
        return 1;
    }
    if (*p == '[' && p[1] && p[1] != '2' && p[1] != '4' && p[1] != '1' && p[1] != '8' && p[1] != '6' && p[1] != '3' && p[1] != '9' && strchr(p, ']') != NULL) {
        /* a button held and let go: "[HP]" */
        const char* close = strchr(p, ']');
        char name[8];
        size_t len = (size_t)(close - p - 1);
        snprintf(name, sizeof name, "%.*s", (int)(len < sizeof name - 1 ? len : sizeof name - 1), p + 1);
        btn = tm_buttons(name, hyper, &chain);
        tm_hold(5, btn, 100);
        tm_tick(0u);
        return 1;
    }
    if (*p == '[' && p[1] && p[2] == ']') {
        int cd = p[1] - '0';
        back_charge = cd == 4;
        if (!charge_in_setup) {
            tm_hold(cd == 2 ? 1 : cd, 0, TM_CHARGE_FRAMES);
        }
        p += 3;
    }
    while (*p >= '1' && *p <= '9' && nd < (int)sizeof digits - 1) {
        digits[nd++] = *p++;
    }
    digits[nd] = 0;
    btn = tm_buttons(p, hyper, &chain);
    if (nd == 0 && btn == 0u) {
        return 0;
    }
    for (i = 0; i + 1 < nd; i++) {
        tm_hold(digits[i] - '0', 0, 2);
        if (digits[i] == digits[i + 1]) {
            /* the same direction twice (22+KK): com_nml_ck wants the stick back at neutral between the two taps (0x0000
               in B.B. Hood's com_tellme), or it reads one held press */
            tm_hold(5, 0u, 2);
        }
    }
    if (nd > 0 && btn == 0u) {
        tm_hold(digits[nd - 1] - '0', 0, 2);
    } else {
        int last = nd > 0 ? digits[nd - 1] - '0' : 5;
        if (back_charge && nd == 1 && last == 6) {
            /* a back-forward charge: the game's lever step takes forward only when it is the only key down (com_tame_lever),
               so forward comes a frame before the button (a real player's press); Sonic Boom came out as a normal without it */
            tm_hold(6, 0u, 2);
        }
        tm_hold(last, btn, chain ? 2 : 3);
        if (chain) {
            tm_chain_press(last, btn);
        }
    }
    tm_tick(0u);
    return 1;
}

static void tm_run_input(const char* input, int hyper, int charge_in_setup) {
    char buf[TM_SETUP]; /* the input of a job, or a pre: input out of a setup (tm_prelude) */
    char* save = NULL;
    char* tok;
    snprintf(buf, sizeof buf, "%s", input);
    g_in_input = 1;
    for (tok = buf; tok != NULL; tok = save) {
        char* comma = strchr(tok, ',');
        if (comma != NULL) {
            *comma = 0;
            save = comma + 1;
        } else {
            save = NULL;
        }
        tm_run_token(tok, hyper, charge_in_setup);
    }
    g_in_input = 0;
}

/* Writes a chain's pad down, a tick at a time (g_rec_buf, g_rec_n ticks), by running its tokens through tm_run_token with tm_tick
   recording (g_rec): the same ticks the text gives as a job's input, but for a second press of a MP / MK (tm_chain_press). `|`
   stands for the comma. Returns 0 with the reason in err when a step is empty or not an input, or the chain is longer than
   TM_ON_TICKS. */
static int tm_on_expand(const char* chain, char* err, size_t errsize) {
    char buf[TM_SETUP];
    char* tok;
    char* save = buf;
    int ok = 1;

    snprintf(buf, sizeof buf, "%s", chain);
    g_rec = g_rec_buf;
    g_rec_n = 0;
    g_rec_over = 0;
    g_in_input = 1;
    while (save != NULL && ok) {
        char* bar;
        tok = save;
        bar = strchr(tok, '|');
        if (bar != NULL) {
            *bar = 0;
            save = bar + 1;
        } else {
            save = NULL;
        }
        g_chain_why[0] = 0;
        if (!tm_run_token(tok, 0, 0)) {
            snprintf(err, errsize, "the step '%.20s' is not an input%s%s", tok, g_chain_why[0] ? ": " : "", g_chain_why);
            ok = 0;
        }
    }
    g_in_input = 0;
    g_rec = NULL;
    if (ok && g_rec_over) {
        snprintf(err, errsize, "the chain is longer than %d ticks", TM_ON_TICKS);
        ok = 0;
    }
    return ok;
}

static int tm_f5_int(const char* s, long lo, long hi, long* out); /* below, with the token checks */
/* an event's text (hit, guard2, release#2, land1#3, flashend, prev) into the event, the fighter it is read on (-1: none given) and
   the occurrence; 0 when it is none of them. Shared by on: / p2on: and seton:. */
static int tm_on_event(const char* evbuf, int* ev_out, int* fighter_out, int* occ_out) {
    static const struct {
        const char* name;
        int         ev;
    } names[] = { { "hit", TM_EV_HIT }, { "guard", TM_EV_GUARD }, { "release", TM_EV_RELEASE }, { "wake", TM_EV_WAKE },
                  { "land", TM_EV_LAND }, { "flashend", TM_EV_FLASHEND }, { "prev", TM_EV_PREV } };
    int ev = -1, fighter = -1, occ = 1, i;
    const char* p = NULL;

    for (i = 0; i < (int)(sizeof names / sizeof names[0]); i++) {
        size_t nl = strlen(names[i].name);
        if (strncmp(evbuf, names[i].name, nl) == 0) {
            ev = names[i].ev;
            p = evbuf + nl;
            if (ev != TM_EV_FLASHEND && ev != TM_EV_PREV && (*p == '1' || *p == '2')) {
                fighter = *p - '1';
                p++;
            }
            if (*p == '#') {
                char* end;
                long n = strtol(p + 1, &end, 10);
                if (ev == TM_EV_PREV || end == p + 1 || *end != 0 || n < 1 || n > 99) {
                    ev = -1;
                } else {
                    occ = (int)n;
                    p = end;
                }
            }
            if (*p != 0) {
                ev = -1;
            }
            break;
        }
    }
    if (ev >= 0) {
        *ev_out = ev;
        *fighter_out = fighter;
        *occ_out = occ;
    }
    return ev >= 0;
}

/* One on: / p2on: token (tok starts with "on:" or "p2on:"): fills *c when it is not NULL, which the check of a setup does not.
   Returns 0 with the reason in err when the token is not on:<event>:<delay>:<chain>, the event is not one of hit, guard, release,
   wake, land, flashend, prev (hit, guard, release, wake, land take a fighter 1 or 2 and #<n>, the nth time, after the name), the
   delay is not 0 to 3600, or the chain does not expand (tm_on_expand) into at least one tick with a key down. */
static int tm_on_parse(const char* tok, TM_ON* c, char* err, size_t errsize) {
    int owner = tok[0] == 'p', ev = -1, fighter = -1, occ = 1, i, delay;
    const char* evtext = tok + (owner ? 5 : 3);
    const char* c1 = strchr(evtext, ':');
    const char* c2 = c1 != NULL ? strchr(c1 + 1, ':') : NULL;
    char evbuf[24], dly[12], reason[96];
    size_t evlen, dlen;

    if (c2 == NULL) {
        snprintf(err, errsize, "setup %.40s: %s:<event>:<delay>:<chain>", tok, owner ? "p2on" : "on");
        return 0;
    }
    evlen = (size_t)(c1 - evtext);
    dlen = (size_t)(c2 - c1 - 1);
    if (evlen == 0 || evlen >= sizeof evbuf || dlen == 0 || dlen >= sizeof dly) {
        snprintf(err, errsize, "setup %.40s: %s:<event>:<delay>:<chain>", tok, owner ? "p2on" : "on");
        return 0;
    }
    memcpy(evbuf, evtext, evlen);
    evbuf[evlen] = 0;
    memcpy(dly, c1 + 1, dlen);
    dly[dlen] = 0;
    if (!tm_on_event(evbuf, &ev, &fighter, &occ)) {
        snprintf(err, errsize, "setup %.40s: the event '%.20s' is hit, guard, release, wake, land (+ fighter 1 or 2, + #n), flashend or prev", tok, evbuf);
        return 0;
    }
    {
        long dv;
        if (!tm_f5_int(dly, 0, 3600, &dv)) {
            snprintf(err, errsize, "setup %.40s: the delay is 0 to 3600 ticks", tok);
            return 0;
        }
        delay = (int)dv;
    }
    if (!tm_on_expand(c2 + 1, reason, sizeof reason)) {
        snprintf(err, errsize, "setup %.40s: %s", tok, reason);
        return 0;
    }
    {
        int first = -1, last = -1;
        for (i = 0; i < g_rec_n; i++) {
            if (g_rec_buf[i] != 0u) {
                if (first < 0) {
                    first = i;
                }
                last = i;
            }
        }
        if (first < 0) {
            snprintf(err, errsize, "setup %.40s: the chain presses no key", tok);
            return 0;
        }
        if (c != NULL) {
            memset(c, 0, sizeof *c);
            c->owner = owner;
            c->ev = ev;
            c->fighter = fighter >= 0 ? fighter : ev == TM_EV_FLASHEND || ev == TM_EV_PREV ? -1 : ev == TM_EV_LAND ? owner : 1; /* hit, guard, release, wake: P2, the fighter the recordings watch, whoever's chain it is */
            c->occ = occ;
            c->delay = delay;
            snprintf(c->text, sizeof c->text, "%s", evbuf);
            c->first_nz = first;
            c->last_nz = last;
            c->n = last + 1; /* what follows the last key down is never played */
            c->fin_k = -1;
            memcpy(c->bits, g_rec_buf, (size_t)c->n * sizeof c->bits[0]);
        }
    }
    return 1;
}

/* One set: / seton: token (tok starts with "set:" or "seton:"), into *s, and for a seton: into *c too when it is not NULL (owner 2,
   the event as on: has it: tm_on_event; `prev` is refused, and `land` with no fighter is P2's, as hit and guard are). <item> is the
   watch's: <who>.<field>, or the raw <who>.w+<hex>:<1|2|4> / lw+ whose size is after a colon of its own, so a raw item holds two
   colons. 0 with the reason in err when the token is not set:<tick 0 to 9999>:<item>:<value>[:<len 0 to 3600>] (seton:<event>:
   <delay 0 to 3600>:...), the event is none, or a part is empty or does not fit. Whether the item names a field and the value
   fits it is the patch's to say (tm_set_check_job). */
static int tm_set_parse(const char* tok, TM_SET* s, TM_ON* c, char* err, size_t errsize) {
    int isev = strncmp(tok, "seton:", 6) == 0, ev = -1, fighter = -1, occ = 1;
    const char* form = isev ? "seton:<event>:<delay 0 to 3600>:<item>:<value>[:<len 0 to 3600>]" : "set:<tick 0 to 9999>:<item>:<value>[:<len 0 to 3600>]";
    const char* p = tok + (isev ? 6 : 4);
    const char* q;
    const char* item_end;
    const char* dot;
    char evbuf[24] = "", num[12];
    long at = 0, len = 1;
    size_t n;

    if (isev) {
        q = strchr(p, ':');
        if (q == NULL || q == p || (size_t)(q - p) >= sizeof evbuf) {
            snprintf(err, errsize, "setup %.40s: %s", tok, form);
            return 0;
        }
        memcpy(evbuf, p, (size_t)(q - p));
        evbuf[q - p] = 0;
        p = q + 1;
        if (!tm_on_event(evbuf, &ev, &fighter, &occ) || ev == TM_EV_PREV) {
            snprintf(err, errsize, "setup %.40s: the event '%.20s' is hit, guard, release, wake, land (+ fighter 1 or 2, + #n) or flashend", tok, evbuf);
            return 0;
        }
    }
    q = strchr(p, ':');
    if (q == NULL || q == p || (size_t)(q - p) >= sizeof num) {
        snprintf(err, errsize, "setup %.40s: %s", tok, form);
        return 0;
    }
    memcpy(num, p, (size_t)(q - p));
    num[q - p] = 0;
    if (!tm_f5_int(num, 0, isev ? 3600 : 9999, &at)) {
        snprintf(err, errsize, "setup %.40s: the %s is 0 to %d%s", tok, isev ? "delay" : "tick", isev ? 3600 : 9999, isev ? " ticks" : "");
        return 0;
    }
    p = q + 1;
    item_end = strchr(p, ':');
    dot = strchr(p, '.');
    if (item_end != NULL && dot != NULL && dot < item_end && (strncmp(dot + 1, "w+", 2) == 0 || strncmp(dot + 1, "lw+", 3) == 0)) {
        item_end = strchr(item_end + 1, ':'); /* the raw item's size is after its own colon */
    }
    if (item_end == NULL || item_end == p) {
        snprintf(err, errsize, "setup %.40s: %s", tok, form);
        return 0;
    }
    n = (size_t)(item_end - p);
    if (n >= sizeof s->item) {
        snprintf(err, errsize, "setup %.40s: the item is at most %d characters", tok, (int)sizeof s->item - 1);
        return 0;
    }
    memset(s, 0, sizeof *s);
    memcpy(s->item, p, n);
    p = item_end + 1;
    q = strchr(p, ':');
    n = q != NULL ? (size_t)(q - p) : strlen(p);
    if (n == 0 || n >= sizeof s->value) {
        snprintf(err, errsize, "setup %.40s: the value is 1 to %d characters, decimal or 0x hex", tok, (int)sizeof s->value - 1);
        return 0;
    }
    memcpy(s->value, p, n);
    if (q != NULL && !tm_f5_int(q + 1, 0, TM_SET_LEN_MAX, &len)) {
        snprintf(err, errsize, "setup %.40s: the len is 0 to %d ticks (0: to the pass's end)", tok, TM_SET_LEN_MAX);
        return 0;
    }
    s->at = (int)at;
    s->len = (int)len;
    snprintf(s->text, sizeof s->text, "%.39s", tok);
    if (isev && c != NULL) {
        memset(c, 0, sizeof *c);
        c->owner = 2;
        c->ev = ev;
        c->fighter = fighter >= 0 ? fighter : ev == TM_EV_FLASHEND ? -1 : 1;
        c->occ = occ;
        c->delay = (int)at;
        snprintf(c->text, sizeof c->text, "%s", evbuf);
        c->n = len > 0 ? (int)len : 0x7fffffff;
        c->fin_k = -1;
        c->set = *s;
    }
    return 1;
}

/* ------------------------------------------------------------------ setup */

/* A setup token, whole: a key that ends in ':' (air:, gauge:) is a prefix of its token and its value follows it, any other key
   must be followed by the end of the setup or a ',' (so `no_idle` does not match a future `no_idle_hit`). */
static int tm_setup_has(const char* setup, const char* key) {
    size_t n = strlen(key);
    const char* p;
    for (p = strstr(setup, key); p != NULL; p = strstr(p + 1, key)) {
        if ((p == setup || p[-1] == ',') && (key[n - 1] == ':' || p[n] == '\0' || p[n] == ',')) {
            return 1;
        }
    }
    return 0;
}

static int tm_setup_int(const char* setup, const char* key, int dflt) {
    const char* p = strstr(setup, key);
    if (p == NULL || (p != setup && p[-1] != ',')) {
        return dflt;
    }
    return atoi(p + strlen(key));
}

/* range:near / range:far (Dhalsim's close and far normals). The game picks the variant when the attack is set: pl_far_ck and
   pl_far_xy_ck (src/pl_sub.c) answer "far" once P2 is more than near_range[] away sideways (src/s_pl25.c: DOT_X(112) = 186.67
   stage units, every normal), and for j.LP / j.HP also when P1 is more than DOT_Y(80) / DOT_Y(96) above P2. So "far" is a gap
   beyond 186.67 and "near" a gap inside it with P1 not too high. The harness places the fighters by gap only and PROVES the
   variant from the animation P1 played (anim_no, group << 8 | number): see tm_range_expect. */
#define TM_RANGE_NONE 0
#define TM_RANGE_NEAR 1
#define TM_RANGE_FAR  2
#define TM_RANGE_FAR_GAP   188.5f /* a contact pass: just beyond the 186.67 limit (the walk goes 1.6 units a frame and stops at the first gap >= this; 188.5 ends at 190.1). A chained far normal is pressed a few frames after the light one, and the gap shrinks by then: at 186.9 it came out near */
#define TM_RANGE_NEAR_GAP  176.0f /* a whiff pass: just inside the limit, as far from P2 as the near variant can stand */

static int tm_range_tag(const char* setup) {
    const char* p = strstr(setup, "range:");
    if (p == NULL || (p != setup && p[-1] != ',')) {
        return TM_RANGE_NONE;
    }
    if (strncmp(p + 6, "near", 4) == 0) {
        return TM_RANGE_NEAR;
    }
    if (strncmp(p + 6, "far", 3) == 0) {
        return TM_RANGE_FAR;
    }
    return TM_RANGE_NONE;
}

/* The animation (anim_no) a job's range tag must produce, as tools/move_editor/frame_data.range_normal_variants lists it: the
   normal's group 7..12 (5P 7, 5K 8, 2P 9, 2K 10, j.P 11, j.K 12) and level 0..2 (L, M, H) give near = level and far = level + 3
   (stand / crouch) or + 6 (jump). -1 = no tag or an input that is not a plain normal. */
static int tm_range_expect(const TM_JOB* job) {
    const char* in = job->input;
    int tag = tm_range_tag(job->setup);
    int group, level, pk;

    if (tag == TM_RANGE_NONE) {
        return -1;
    }
    if (strncmp(in, "j.", 2) == 0) {
        group = 11;
        in += 2;
    } else if (in[0] == '5' || in[0] == '2') {
        group = in[0] == '5' ? 7 : 9;
        in += 1;
    } else {
        return -1;
    }
    level = in[0] == 'L' ? 0 : in[0] == 'M' ? 1 : in[0] == 'H' ? 2 : -1;
    pk = in[1] == 'P' ? 0 : in[1] == 'K' ? 1 : -1;
    if (level < 0 || pk < 0 || in[2] != 0) {
        return -1;
    }
    group += pk; /* 7 -> 8, 9 -> 10, 11 -> 12 */
    return (group << 8) | (tag == TM_RANGE_NEAR ? level : level + (group >= 11 ? 6 : 3));
}

/* pre:<input>|<wait> runs an input and settles P1 before the measured input: <wait> is a number of neutral frames or
   wait_act (until P1 is actionable again, at most 90 frames). ';' stands for ',' inside <input>. A stance move uses it
   to get P1 into the stance (Strider's Kabe Hari Tsuki) before its follow-ups are measured. */
static void tm_prelude(const char* setup) {
    const char* p = strstr(setup, "pre:");
    char input[TM_SETUP];
    char wait[24];
    const char* bar;
    const char* end;
    size_t n, i;
    int frames;

    if (p == NULL || (p != setup && p[-1] != ',')) {
        return;
    }
    p += 4;
    end = strchr(p, ',');
    if (end == NULL) {
        end = p + strlen(p);
    }
    bar = memchr(p, '|', (size_t)(end - p));
    if (bar == NULL) {
        return;
    }
    n = (size_t)(bar - p);
    if (n >= sizeof input) {
        n = sizeof input - 1;
    }
    memcpy(input, p, n);
    input[n] = 0;
    for (i = 0; i < n; i++) {
        if (input[i] == ';') {
            input[i] = ',';
        }
    }
    snprintf(wait, sizeof wait, "%.*s", (int)(end - bar - 1), bar + 1);
    tm_run_input(input, 0, 0);
    if (strcmp(wait, "wait_act") == 0) {
        int was_busy = 0;
        for (frames = 0; frames < 90 && g_have_snap; frames++) {
            const MVC2_TR_FIGHTER* p1 = &g_snap.fighters[g_p1_wn];
            if (!p1->actionable) {
                was_busy = 1;
            } else if (was_busy) {
                break;
            }
            tm_tick(0u);
        }
        tm_tick(0u);
    } else {
        for (frames = atoi(wait); frames > 0; frames--) {
            tm_tick(0u);
        }
    }
}

/* form:<id> puts P1 in one of the character's forms before the rest of the setup (a pass starts in the form the
   character spawns in, so every pass of a form's move enters it again). Only Sakura has forms: "dark" is the
   421+LK level-3 change, which needs three gauge levels (the job's own gauge:N is filled after it). The form token can
   stand anywhere in the setup list. */
static void tm_enter_form(const char* setup) {
    static const struct { const char* id; const char* enter; int gauge; } forms[] = {
        { "dark", "421+LK", 3 },
    };
    const char* p = strstr(setup, "form:");
    size_t i, n;
    int f;

    if (p == NULL || (p != setup && p[-1] != ',')) {
        return;
    }
    p += 5;
    n = strcspn(p, ",");
    for (i = 0; i < sizeof forms / sizeof forms[0]; i++) {
        if (strlen(forms[i].id) == n && strncmp(p, forms[i].id, n) == 0) {
            char pre[48];
            for (f = 0; f < 240 && g_snap.sides[0].gauge_level < forms[i].gauge; f++) {
                tm_tick(0u);
            }
            snprintf(pre, sizeof pre, "pre:%s|wait_act", forms[i].enter);
            tm_prelude(pre);
            return;
        }
    }
}

/* Walks P1 backwards until the gap to P2 reaches `goal` stage units, then lets the walk end. */
static void tm_range_walk_back(float goal) {
    int f;
    for (f = 0; f < 90 && g_have_snap; f++) {
        float gap = g_snap.fighters[g_p1_wn].x - g_snap.fighters[g_p2_wn].x;
        if (gap < 0.0f) {
            gap = -gap;
        }
        if (gap >= goal) {
            break;
        }
        tm_tick(tm_dir_bits(4));
    }
    for (f = 0; f < 6; f++) {
        tm_tick(0u);
    }
}

/* Walks P1 toward P2 while the gap is wider than `goal` and away while it is narrower, so it ends within one step of `goal`
   (a step is about 4 units). Setup token `gap:N`. */
static void tm_range_walk_to(float goal) {
    int f;
    for (f = 0; f < 120 && g_have_snap; f++) {
        float gap = g_snap.fighters[g_p1_wn].x - g_snap.fighters[g_p2_wn].x;
        if (gap < 0.0f) {
            gap = -gap;
        }
        if (gap >= goal && gap < goal + 1.0f) {
            break;
        }
        if (gap > goal) {
            tm_tick(tm_dir_bits(6));
            if (g_have_snap) {
                float g2 = g_snap.fighters[g_p1_wn].x - g_snap.fighters[g_p2_wn].x;
                if (g2 < 0.0f) {
                    g2 = -g2;
                }
                if (g2 <= goal) {
                    break;
                }
            }
        } else {
            tm_tick(tm_dir_bits(4));
        }
    }
    for (f = 0; f < 6; f++) {
        tm_tick(0u);
    }
}

/* far = 1 is the whiff pass (the center placement, a 427 gap); TM_FAR_APART is the same with P1 then walked back to the widest gap
   the screen allows, for a move whose body reaches P2 from 427 (see tm_measure_job_passes) */
#define TM_FAR_APART 2
/* the widest gap a pass walks to: the screen keeps each fighter within 285 stage units of its center (src/pl_sub.c:1158,1167), so
   two fighters stand at most 570 apart, and one that outruns the camera is put into a dash (stage_end_l, src/pl_sub.c:1206), so the
   walk stops a little short of it */
#define TM_APART_GAP 540.0f

static int tm_job_is_air(const TM_JOB* job);
static void tm_close_in(void);

/* Walks P1 backwards until the gap to P2 reaches `goal` stage units, or stops growing (the walk is held up), then lets the walk end. */
static void tm_walk_apart(float goal) {
    float prev = -1.0f;
    int f, still = 0;
    for (f = 0; f < 200 && g_have_snap; f++) {
        float gap = g_snap.fighters[g_p1_wn].x - g_snap.fighters[g_p2_wn].x;
        if (gap < 0.0f) {
            gap = -gap;
        }
        if (gap >= goal) {
            break;
        }
        if (prev >= 0.0f && gap <= prev + 0.01f) {
            if (++still >= 6) {
                break;
            }
        } else {
            still = 0;
        }
        prev = gap;
        tm_tick(tm_dir_bits(4));
    }
    for (f = 0; f < 6; f++) {
        tm_tick(0u);
    }
}

static int g_auto_gauge = 1; /* the training option "auto gauge" as tm_boot left it (on); a job with the setup token gauge_off turns it off for itself */

static void tm_auto_gauge(int on) {
    unsigned char sb[256];
    int slen;
    if (on == g_auto_gauge || g_api->get_settings == NULL) {
        return;
    }
    slen = g_api->get_settings(sb, (int)sizeof sb);
    if (slen >= 13) {
        sb[slen - 2] = (unsigned char)(on != 0);
        g_api->set_settings(sb, slen);
        g_auto_gauge = on != 0;
    }
}

static int tm_reset_and_setup(const TM_JOB* job, int far) {
    const char* setup = job->setup;
    int range = tm_range_tag(setup);
    /* the whiff pass (far) puts P2 out of reach at the center, which is a far gap: a near job keeps the wall placement and backs
       off to the edge of the near range instead */
    int place = ((far && range != TM_RANGE_NEAR) || tm_setup_has(setup, "mid")) ? MVC2_TRAINING_PLACE_CENTER :
                tm_setup_has(setup, "left") ? MVC2_TRAINING_PLACE_LEFT : MVC2_TRAINING_PLACE_RIGHT;
    int f, n;

    tm_auto_gauge(!tm_setup_has(setup, "gauge_off"));
    g_dash_at = 0;
    g_dash_cnt = 0;
    g_dash_wait = 0;
    g_dash_gap = 0;
    g_p2_bits = 0u;
    g_hover_held = 0;
    g_hover_done = 0;
    g_lie_held = 0;
    g_lie_done = 0;
    g_api->request_reset(place, tm_setup_has(setup, "swap") ? 1 : 0); /* swap: the two change places, so at a wall P1 is the one with his back to it */
    training_run_pending_reset();
    memset(&g_tr, 0, sizeof g_tr);
    for (f = 0; f < 10; f++) {
        tm_tick(0u);
    }
    if (g_api->state() != MVC2_TRAINING_FIGHT || !g_have_snap) {
        /* A pass that knocked out the last fighter (ko: with a hit that kills, with noheal) ends the round, and the game's round end
           steps go on from there (src/s_play.c play_end, then the select); the reset above brings the fight back from the end
           steps (dc_training_round_over, src/dc/training_api.c), and only from them. This is the case where the game had moved
           on already, or the fight did not start for any other reason: the job is not run and says so. */
        char what[192];
        snprintf(what, sizeof what, "the fight is not running after the reset (training state %d): a round end (a knock-out) before this job cannot be undone",
                 (int)g_api->state());
        tm_f5_err(job, what);
        return 0;
    }
    tm_enter_form(setup);
    n = tm_setup_int(setup, "gauge:", 0);
    if (n > 0 && !g_auto_gauge) {
        /* with the training's auto gauge off (gauge_off) nothing fills the gauge, so waiting for the level would run 240 ticks and leave the
           reset's level 1; the level is set as gauge2: sets P2's (MVC2_CS_GAUGE: level n, 0 points within it) */
        if (!g_api->set_char_state(0, MVC2_CS_GAUGE, n, 0)) {
            tm_f5_err(job, "gauge: the game refused the gauge");
        }
        tm_tick(0u);
    } else {
        for (f = 0; n > 0 && f < 240 && g_snap.sides[0].gauge_level < n; f++) {
            tm_tick(0u);
        }
    }
    if (tm_setup_has(setup, "cs:")) {
        int kind = 0, a = 0, b = 0;
        const char* p = strstr(setup, "cs:");
        if (sscanf(p, "cs:%d:%d:%d", &kind, &a, &b) >= 2) {
            g_api->set_char_state(0, kind, a, b);
            tm_tick(0u);
            tm_tick(0u);
            if (g_trace && g_api->get_char_state != NULL && g_api->get_char_state(0, kind, &a, &b)) {
                fprintf(tm_trace_out(), "FORM cs=%d a=%d b=%d\n", kind, a, b); /* the state, read back */
            }
        }
    }
    if (range == TM_RANGE_FAR && !far) {
        tm_range_walk_back(TM_RANGE_FAR_GAP);
    } else if (range == TM_RANGE_NEAR && far) {
        tm_range_walk_back(TM_RANGE_NEAR_GAP);
    }
    if (far == TM_FAR_APART) {
        tm_walk_apart(TM_APART_GAP);
    }
    g_dash_at = tm_setup_int(setup, "dash_at:", 0); /* the dash press, see g_dash_at */
    g_dash_gap = tm_setup_int(setup, "dash_again:", 0);
    g_dash_cnt = 0;
    if (tm_setup_has(setup, "p2:")) {
        /* P2 holds a direction (1..9, as P1's own, forward being toward P1) from here to the end of the pass: 2 crouches him (a crouching
           fighter's push and catch boxes are narrower, which a throw's short reach needs), 6 walks him into P1 */
        int digit = tm_setup_int(setup, "p2:", 5);
        int p2_right = g_have_snap ? (g_snap.fighters[g_p2_wn].dir != 0) : 0;
        uint32_t fwd = p2_right ? JVS_RIGHT : JVS_LEFT;
        uint32_t back = p2_right ? JVS_LEFT : JVS_RIGHT;
        g_p2_bits = digit == 1 ? (JVS_DOWN | back) : digit == 2 ? JVS_DOWN : digit == 3 ? (JVS_DOWN | fwd) : digit == 4 ? back : digit == 6 ? fwd : digit == 7 ? (JVS_UP | back) : digit == 8 ? JVS_UP : digit == 9 ? (JVS_UP | fwd) : 0u;
        if (g_api->set_dummy_bypass != NULL) {
            g_api->set_dummy_bypass(1); /* the game reads P2's pad from the host input only while the dummy bypass is on */
        }
        for (f = 0; f < 12; f++) {
            tm_tick(0u);
        }
        if (g_trace && g_have_snap) {
            fprintf(tm_trace_out(), "P2HOLD digit=%d bits=%05x p2 r1=%d act=%d dir=%d\n", digit, (unsigned)g_p2_bits, g_snap.fighters[g_p2_wn].routine_1, g_snap.fighters[g_p2_wn].act_st, g_snap.fighters[g_p2_wn].dir);
        }
    }
    if (tm_setup_has(setup, "close_in")) {
        tm_close_in(); /* P1 walks forward until the two are pushed together (a throw's reach, wherever the placement put them) */
    }
    if (g_air_close && tm_job_is_air(job) && range != TM_RANGE_FAR) {
        /* the last retry of an air chain stands the fighters together before the jump: a chained normal can draw P1 back as it
           comes out (Chun-Li's j.MK moves her 15 units away in its first frames) and its box ends short of P2's body from the
           training reset's 120 gap, which a jump from the pushed-together stand reaches. A range:far row keeps its distance */
        tm_close_in();
    }
    n = tm_setup_int(setup, "gap:", 0);
    if (n > 0) {
        tm_range_walk_to((float)n); /* P1 walks until the two are n units apart (forward from a wider gap, back from a narrower): a normal's tip */
    }
    n = tm_setup_int(setup, "charge_back:", 0);
    if (n > 0) {
        tm_hold(4, 0, n);
    }
    n = tm_setup_int(setup, "charge_down:", 0);
    if (n > 0) {
        tm_hold(1, 0, n);
    }
    n = tm_setup_int(setup, "air:", 0);
    if (n > 0) {
        tm_hold(8, 0, 3);
        tm_hold(5, 0, n > 3 ? n - 3 : 1);
    } else {
        n = tm_setup_int(setup, "air_fwd:", 0);
        if (n > 0) {
            tm_hold(9, 0, 3);
            tm_hold(5, 0, n > 3 ? n - 3 : 1);
        }
    }
    tm_prelude(setup);
    return 1;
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
static int tm_job_is_air(const TM_JOB* job) {
    return tm_setup_has(job->setup, "air:") || tm_setup_has(job->setup, "air_fwd:");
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
    if (t->light_box && t->light_contact && t->anim_seg > 0 && t->chain_box > 0 && (t->chain_anim_contact || g_air_dummy == 2) && (!t->air_job || t->chain_air)) {
        return t->chain_box;
    }
    return 0;
}

static int tm_p2_neutral(void) {
    const MVC2_TR_FIGHTER* p2 = &g_snap.fighters[g_p2_wn];
    if (g_lie && g_lie_held) {
        return 1; /* he lies there untouched for as long as the pass lasts: nothing to wait for */
    }
    return !p2->in_hitstun && !p2->in_blockstun && !p2->in_hitstop && p2->actionable &&
           g_di.fighters[g_p2_wn].down_timer == 0;
}

/* Idle frames before the input. The training reset pins Sys->game_timer0 to 0, and the game's processing order (pl_team.c)
   follows its parity, so a move whose first hit lands only at marginal range connects or whiffs by the parity of the frame
   it is pressed on. One idle frame flips it. */
static int g_lead_ticks;

/* Walks P1 forward until the two push boxes touch (the gap stops shrinking), then lets the walk end. The training reset puts P2
   at the wall with P1 TR_CLOSE_GAP (120) in front, so this is the closest the two can stand. */
static void tm_close_in(void) {
    float prev = -1.0f;
    int f, still = 0;
    for (f = 0; f < 60 && g_have_snap; f++) {
        float gap = g_snap.fighters[g_p1_wn].x - g_snap.fighters[g_p2_wn].x;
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
    int charge_in_setup = tm_setup_has(job->setup, "charge_back:") || tm_setup_has(job->setup, "charge_down:");
    int f, calm = 0, since_input = 0;
    int non_attack = tm_setup_has(job->setup, "non_attack");
    /* A hyper can spend 600 ticks in its install before its exit animation, in addition to startup and freeze
       (src/s_pl3a.c:1035-1064). Ordinary attacks still use the shorter watchdog. */
    int limit = hyper ? TM_PASS_FRAMES_HYPER : non_attack ? TM_PASS_FRAMES_BUSY : TM_PASS_FRAMES;
    const FM_SLOT* slot;

    memset(out, 0, sizeof *out);
    if (g_trace) {
        fprintf(tm_trace_out(), "PASS %s guard=%d far=%d lead=%d tight=%d setup=%s\n", job->move_id, guard, far, g_lead_ticks, g_chain_tight,
                job->setup);
    }
    training_dummy_set_opt(TDUMMY_OPT_GUARD, guard);
    training_dummy_reset_runtime(0);
    if (!tm_reset_and_setup(job, far)) {
        out->timed_out = 1;
        return;
    }
    if (g_trace && g_api->get_char_state != NULL) {
        int mech = 0, unused = 0;
        if (g_api->get_char_state(0, MVC2_CS_ZANGIEF_MECH, &mech, &unused)) {
            fprintf(tm_trace_out(), "FORM zangief_mech=%d\n", mech); /* proves a form:mecha setup: the setup's own Iron Body took */
        }
    }
    if (g_chain_tight && !tm_setup_has(job->setup, "air:") && !tm_setup_has(job->setup, "air_fwd:")) {
        tm_close_in();
    }
    fm_init(&g_fm);
    memset(&g_tr, 0, sizeof g_tr);
    g_tr.air_job = tm_job_is_air(job);
    g_control_phase = hyper ? tm_setup_int(job->setup, "control_phase:", -1) : -1;
    g_control_entry = g_control_phase > 0 && tm_setup_has(job->setup, "control_entry");
    for (f = 0; f < g_lead_ticks; f++) {
        tm_tick(0u);
    }
    tm_run_input(job->input, hyper, charge_in_setup);

    for (f = 0; f < limit && g_have_snap; f++) {
        const MVC2_TR_FIGHTER* p1 = &g_snap.fighters[g_p1_wn];
        slot = &g_fm.slots[g_p1_wn];
        since_input++;
        if (slot->has_move_data && !slot->in_move && p1->actionable && tm_p2_neutral()) {
            break;
        }
        if (non_attack && g_tr.busy_done) {
            break;
        }
        if (!g_tr.p1_attacked && !g_tr.busy_started && since_input > TM_ACCEPT_FRAMES) {
            break;
        }
        if (g_tr.p1_attacked && !slot->has_move_data && p1->actionable && !slot->in_move) {
            if (++calm >= 20) {
                break;
            }
        } else {
            calm = 0;
        }
        tm_tick(0u);
    }
    g_control_phase = -1;
    g_control_entry = 0;
    out->timed_out = (f >= limit);
    slot = &g_fm.slots[g_p1_wn];
    out->started = slot->has_move_data;
    out->st = slot->last_startup;
    out->act = slot->last_active;
    out->hits = slot->last_active_hits;
    out->rec = slot->last_recovery;
    out->p1_attacked = g_tr.p1_attacked;
    out->p2_stun = g_tr.p2_stun;
    out->p2_air_hit = g_tr.p2_air_hit;
    out->p2_down_hit = g_tr.p2_down_hit;
    out->p2_block = g_tr.p2_block;
    out->saw_air = g_tr.saw_air;
    out->saw_down = g_tr.saw_down;
    out->dm_mask = g_tr.dm_mask;
    out->chain_ok = g_tr.chain_ok;
    out->chain_contact = g_tr.chain_contact;
    out->first_box_idx = g_tr.first_box_idx;
    out->p1_hitstop = g_tr.p1_hitstop;
    out->first_box_hs = g_tr.first_box_hs;
    out->first_box_st = g_tr.first_box_st;
    out->move_frames = g_tr.move_frames;
    out->move_first_box = g_tr.move_first_box;
    out->move_last_box = g_tr.move_last_box;
    out->box_frames = g_tr.box_frames;
    out->busy_started = g_tr.busy_started;
    out->busy_done = g_tr.busy_done;
    out->busy_frames = g_tr.busy_frames;
    out->land_seen = g_tr.land_seen;
    out->land_air = g_tr.land_air;
    out->land_prev_atk = g_tr.land_prev_atk;
    out->land_prev_box = g_tr.land_prev_box;
    out->chain_st = tm_chain_startup(&g_tr);
    out->range_exp = tm_range_expect(job);
    out->anim_seen = -1;
    out->gap_first = g_tr.gap_first;
    out->anim_first = g_tr.anim_first;
    out->dy_first = g_tr.dy_first;
    out->act_first = g_tr.act_first;
    out->chain_special = g_tr.chain_special;
    out->chain_special_act = g_tr.chain_special_act;
    out->chain_special_anim = g_tr.chain_special_anim;
    out->saw_super = g_tr.saw_super;
    if (out->range_exp >= 0 && g_tr.p1_attacked) {
        if (!tm_job_is_chain(job)) {
            out->anim_seen = g_tr.anim_first;
        } else if (g_tr.anim_seg > 0) {
            /* a chain came out only if the last animation is a medium normal of the expected group: a press after landing is
               a standing normal, and a second light press is no chain (neither says anything about the chained variant) */
            int last = g_tr.anim_prev;
            int lvl = last & 0xff;
            if ((last >> 8) == (out->range_exp >> 8) && (lvl == 1 || lvl == (out->range_exp & 0xff))) {
                out->anim_seen = last;
            }
        }
        out->range_bad = out->anim_seen >= 0 && out->anim_seen != out->range_exp;
    }
    if (g_trace && out->range_exp >= 0) {
        fprintf(tm_trace_out(), "RANGE %s exp=%04x seen=%04x first=%04x gap=%.1f dy=%.1f bad=%d\n", job->move_id, (unsigned)out->range_exp,
                (unsigned)(out->anim_seen < 0 ? 0 : out->anim_seen), (unsigned)g_tr.anim_first, out->gap_first, out->dy_first,
                out->range_bad);
    }
    if (g_trace) {
        /* the P1 row of the frame meter at the end of the pass, one letter per frame (see FM_CLASS; L = landing) */
        static const char kinds[] = ".iSAGRhbFfL";
        char row[FM_HISTORY + 1];
        const FM_SLOT* sl = &g_fm.slots[g_p1_wn];
        int n = sl->count < FM_HISTORY ? sl->count : FM_HISTORY, i;
        for (i = 0; i < n; i++) {
            int c = (int)fm_slot_cell_at(sl, n, i);
            row[i] = c >= 0 && c < (int)sizeof kinds - 1 ? kinds[c] : '?';
        }
        row[n] = 0;
        fprintf(tm_trace_out(), "METER %s guard=%d far=%d %s\n", job->move_id, guard, far, row);
    }
    if (g_trace) {
        fprintf(tm_trace_out(), "PASSEND %s guard=%d far=%d started=%d st=%d act=%d hits=%d rec=%d p2stun=%d p2blk=%d box1=%d mv1=%d mvlast=%d mvf=%d boxf=%d land=%d/%d/%d dy=%.1f ast=%d chc=%d\n",
                job->move_id, guard, far, out->started, out->st, out->act, out->hits, out->rec, out->p2_stun, out->p2_block,
                out->first_box_idx, out->move_first_box, out->move_last_box, out->move_frames, out->box_frames, out->land_seen,
                out->land_prev_atk, out->land_prev_box, out->dy_first, out->act_first, out->chain_contact);
    }
    out->has_adv = g_fm.has_advantage[0];
    out->adv = g_fm.last_advantage[0];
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
        if (strncmp(tok, "air:", 4) == 0 || strncmp(tok, "air_fwd:", 8) == 0) {
            continue;
        }
        n = strlen(out->setup);
        snprintf(out->setup + n, sizeof out->setup - n, "%s%s", n ? "," : "", tok);
    }
    n = strlen(out->setup);
    snprintf(out->setup + n, sizeof out->setup - n, "%s%s:%d", n ? "," : "", fwd ? "air_fwd" : "air", delay);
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
    int own = tm_setup_int(job->setup, "air:", 0);
    size_t i;
    if (!tm_setup_has(job->setup, "air:")) {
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
   job's own jump did (g_air_act). A press the jump's arc brings down to the floor comes out as a ground move: Storm's air 214+HP
   pressed 46 frames into a forward jump lands first and is her standing HP (N_NML_ATCK at height 0, the 11/12/12/10 of her 5HP),
   whose block advantage (-4) is not the sphere's. A motion the game did not read in the air gives the button's air normal, in
   N_NML_ATCK instead of the special's N_SPECIAL. */
static int tm_air_attack(const TM_PASS* p) {
    return p->p1_attacked && p->dy_first > TM_AIR_DY && (g_air_act < 0 || p->act_first == g_air_act);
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

    if (!tm_setup_has(job->setup, "air:") && !tm_setup_has(job->setup, "air_fwd:")) {
        tm_run_pass(job, guard, 0, out);
        if (guard != TDUMMY_GUARD_OFF && out->started && !out->p2_block && !out->p2_stun) {
            /* the move came out and touched nothing: at marginal range the contact depends on the timer parity of the
               press (see g_lead_ticks), so press one frame later and keep that pass if it is blocked */
            TM_PASS again;
            g_lead_ticks = 1;
            tm_run_pass(job, guard, 0, &again);
            g_lead_ticks = 0;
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
            g_not_air |= tm_air_contact(job, guard, out); /* the attack began on the floor or was another move: what it touched proves nothing */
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
                g_not_air |= tm_air_contact(job, guard, out);
                continue;
            }
            if (out->p1_attacked) {
                air = *out;
                have_air = 1;
            }
            if (tm_air_contact(job, guard, out)) {
                g_air_low = 1;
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
        g_not_air |= (put.p2_stun && !out->p2_stun) || (put.p2_block && !out->p2_block);
    }
    if (out->range_bad && have_ok) {
        *out = ok; /* the jump arc left the range for the last tries: keep the last pass that was in range (no contact) */
    }
}

/* A chain job's contact pass: the chained MP / MK has to touch P2 (chain_contact), otherwise its advantage is the whiffed move's
   and means nothing. Retry with the second press made in the light normal's hitstop (g_chain_tight): a ground chain with the
   fighters pressed together, on both timer parities (g_lead_ticks); an air chain on the first parity with every jump of the contact
   pass, then (except a range:far row) with the same jumps from the pushed-together stand. Returns whether the chained attack touched P2. */
static int tm_run_chain_contact_pass(const TM_JOB* job, int guard, TM_PASS* out) {
    int lead;

    tm_run_contact_pass(job, guard, out);
    if (out->chain_contact && !out->range_bad) {
        return 1;
    }
    g_chain_tight = 1;
    for (lead = 0; lead < (tm_job_is_air(job) ? 1 : 2); lead++) {
        TM_PASS again;
        g_lead_ticks = lead;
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
    g_lead_ticks = 0;
    g_chain_tight = 0;
    if (!out->chain_contact && tm_job_is_air(job) && tm_range_tag(job->setup) != TM_RANGE_FAR) {
        /* nothing above had the chained press touch P2: the same jumps from the pushed-together stand with tight timing */
        TM_PASS again;
        g_air_close = 1;
        g_chain_tight = 1;
        tm_run_contact_pass(job, guard, &again);
        g_chain_tight = 0;
        g_air_close = 0;
        if (again.chain_contact && !again.range_bad) {
            *out = again;
            g_air_close_used = 1;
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

static int tm_f5_split(const char* text, char part[][24], int n); /* below, with the token checks */
static int g_fill_held; /* the pass took works from the pool (fillworks:), to give back at its end */

/* The tokens of round 3 (tm_f5_check has refused a malformed one before the job runs). One line of the trace for each, "F5 <token>
   <what the game now holds>", read back through get_char_state, so the proof is in the trace itself; a call the game refused
   (outside a fight, a work pool that already has fewer free works than asked) is an "F5ERR" line there and in mvc2.log.
     gauge2:<n>   P2's hyper gauge at n levels (MVC2_CS_GAUGE; the training's auto gauge adds to it each frame as to P1's,
                  unless the setup says gauge_off)
     vit1b: vit1c: vit2b: vit2c:<n>   the vitality of the first and the second partner (team order) of P1 and of P2
                  (MVC2_CS_VITAL with the team slot in b), set before ko: so a partner that is knocked out stays so
     ko:<side>:<n>   side 1 (P1) or 2 (P2): its last n partners knocked out, ko_cnt = n (MVC2_CS_KO)
     pos:<p1x>:<p2x>[:<p2y>]   both points at the x (MVC2_CS_POS); with p2y, P2 jumps (the pad's up, as the p2:8 token) and is
                  held p2y above the floor (MVC2_CS_HOLD_AIR, every tick, until he is hit or caught: tm_tick) before the pass's
                  first tick, the x of both set again on each of those ticks, so the two never push each other off it on the
                  ground. A height he does not reach in 150 ticks is an F5ERR line. */
static void tm_f5_err(const TM_JOB* job, const char* what) {
    if (g_trace) {
        fprintf(tm_trace_out(), "F5ERR %s\n", what);
    }
    if (g_out_f != NULL) {
        fprintf(g_out_f, "F5ERR %s %s\n", job->move_id, what);
        fflush(g_out_f);
    }
    host_log("F5ERR %s %s", job->move_id, what);
}

static void tm_pos_apply(const TM_JOB* job, const char* setup) {
    const char* p = strstr(setup, "pos:");
    double x1 = 0.0, x2 = 0.0, y2 = 0.0;
    char part[3][24];
    int np, f, held = 0;
    if (p == NULL || (p != setup && p[-1] != ',')) {
        return;
    }
    {
        char text[80];
        const char* e = strchr(p, ',');
        size_t len = e != NULL ? (size_t)(e - p) : strlen(p);
        if (len >= sizeof text) {
            return;
        }
        memcpy(text, p, len);
        text[len] = 0;
        np = tm_f5_split(text + 4, part, 3);
    }
    if (np < 2) {
        return;
    }
    x1 = atof(part[0]);
    x2 = atof(part[1]);
    y2 = np == 3 ? atof(part[2]) : 0.0;
    if (!g_api->set_char_state(0, MVC2_CS_POS, (int)(x1 * 100.0 + (x1 < 0 ? -0.5 : 0.5)), 0) ||
        !g_api->set_char_state(1, MVC2_CS_POS, (int)(x2 * 100.0 + (x2 < 0 ? -0.5 : 0.5)), 0)) {
        tm_f5_err(job, "pos: the game refused the placement");
        return;
    }
    if (y2 > 0.0) {
        g_hover = (int)y2;
        g_hover_held = 0;
        g_hover_done = 0;
        g_p2_bits = JVS_UP;
        if (g_api->set_dummy_bypass != NULL) {
            g_api->set_dummy_bypass(1); /* the game reads P2's pad from the host input only while the dummy bypass is on */
        }
        for (f = 0; f < 150 && !g_hover_held; f++) {
            tm_tick(0u);
            g_api->set_char_state(0, MVC2_CS_POS, (int)(x1 * 100.0 + (x1 < 0 ? -0.5 : 0.5)), 0);
            if (!g_hover_held) {
                g_api->set_char_state(1, MVC2_CS_POS, (int)(x2 * 100.0 + (x2 < 0 ? -0.5 : 0.5)), 0);
            }
        }
        held = g_hover_held;
        if (!held) {
            tm_f5_err(job, "pos: P2 did not reach the height in 150 ticks");
        }
    } else {
        tm_tick(0u);
        tm_tick(0u); /* the game turns each to face the other */
    }
    if (g_trace && g_have_snap) {
        fprintf(tm_trace_out(), "F5 pos x=%.2f/%.2f y2=%.2f held=%d dir=%d/%d\n", g_snap.fighters[g_p1_wn].x, g_snap.fighters[g_p2_wn].x,
                g_snap.fighters[g_p2_wn].y, held, g_snap.fighters[g_p1_wn].dir, g_snap.fighters[g_p2_wn].dir);
    }
}

/* rule:<n>:<v> and tropt:<name>:<v> (round 6, probe jobs): the versus home rule n (0 to 15, the order of net_rule_set, src/pl_sw.c;
   rule 13 is armor_all, 12 delay_hyper_free) and a training-menu option (delay_hyper_free, damage_level, game_speed, damage_disp:
   MVC2_TR_NF_*) put at v for the pass, after the reset (the reset runs training_rule_set, which would put the options back from
   the training's work), and given back at the pass's end (tm_rule_restore) with the value they had. The game's own tables are
   the patch's: MVC2_CS_RULE and MVC2_CS_TROPT (src/dc/training_api.c, training_option_host in src/pl_sw.c); tm_set_check_job
   asks it, before the job runs, whether the rule and the value exist (a refusal is the job's JOBERR). The trace gets
   `F5 rule:<n>=<v>` / `F5 tropt:<name>=<v>` with the value read back when the pass starts and `F5 rule:<n> end=<v>` when it ends. */
#define TM_RULES 16
static const struct { const char* name; int id; } tm_tropt_names[] = {
    { "delay_hyper_free", MVC2_TR_NF_DELAY_HYPER }, { "damage_level", MVC2_TR_NF_DAMAGE_LEVEL },
    { "game_speed", MVC2_TR_NF_GAME_SPEED }, { "damage_disp", MVC2_TR_NF_DAMAGE_DISP },
};
#define TM_TROPTS ((int)(sizeof tm_tropt_names / sizeof tm_tropt_names[0]))
static int g_rule_held[TM_RULES]; /* the pass wrote rule n: its value before, to put back */
static int g_rule_old[TM_RULES];
static int g_tropt_held[TM_TROPTS];
static int g_tropt_old[TM_TROPTS];
static int tm_f5_int(const char* s, long lo, long hi, long* out);

/* one rule: / tropt: token (tok starts with its key) into the number of the rule or the index in tm_tropt_names, and the value; the
   shape only (the largest value of each is the patch's). 0 with the reason in err when it is not rule:<n 0 to 15>:<v 0 to 127> or
   tropt:<name>:<v 0 to 127>. */
static int tm_rt_parse(const char* tok, int* idx, int* val, char* err, size_t errsize) {
    int isrule = tok[0] == 'r';
    char part[2][24];
    long n = 0, v = 0;
    const char* colon = strchr(tok, ':');
    int i, np = colon != NULL ? tm_f5_split(colon + 1, part, 2) : -1;

    if (np != 2 || !tm_f5_int(part[1], 0, 127, &v)) {
        snprintf(err, errsize, isrule ? "setup %.40s: rule:<rule 0 to 15>:<value 0 to 127>" : "setup %.40s: tropt:<name>:<value 0 to 127>", tok);
        return 0;
    }
    if (isrule) {
        if (!tm_f5_int(part[0], 0, TM_RULES - 1, &n)) {
            snprintf(err, errsize, "setup %.40s: rule:<rule 0 to 15>:<value 0 to 127>", tok);
            return 0;
        }
    } else {
        n = -1;
        for (i = 0; i < TM_TROPTS; i++) {
            if (strcmp(part[0], tm_tropt_names[i].name) == 0) {
                n = i;
            }
        }
        if (n < 0) {
            snprintf(err, errsize, "setup %.40s: tropt: has delay_hyper_free, damage_level, game_speed and damage_disp", tok);
            return 0;
        }
    }
    *idx = (int)n;
    *val = (int)v;
    return 1;
}

/* the pass's start: every rule: and tropt: token of the setup written, each read back */
static void tm_rule_apply(const TM_JOB* job) {
    char text[TM_SETUP];
    char* tok;
    char* save = text;

    snprintf(text, sizeof text, "%s", job->setup);
    while (save != NULL) {
        int idx, val, old, a, b = 0, ok;
        char err[160];
        int isrule;
        tok = save;
        save = strchr(tok, ',');
        if (save != NULL) {
            *save++ = 0;
        }
        isrule = strncmp(tok, "rule:", 5) == 0;
        if ((!isrule && strncmp(tok, "tropt:", 6) != 0) || !tm_rt_parse(tok, &idx, &val, err, sizeof err)) {
            continue;
        }
        {
            int kind = isrule ? MVC2_CS_RULE : MVC2_CS_TROPT, id = isrule ? idx : tm_tropt_names[idx].id;
            a = id;
            old = g_api->get_char_state != NULL && g_api->get_char_state(0, kind, &a, &b) ? a : -1;
            ok = old >= 0 && g_api->set_char_state(0, kind, id, val);
            a = id;
            if (!ok || !g_api->get_char_state(0, kind, &a, &b)) {
                snprintf(err, sizeof err, "%.60s: the game refused it", tok);
                tm_f5_err(job, err);
                continue;
            }
            if (isrule) {
                g_rule_held[idx] = 1;
                g_rule_old[idx] = old;
            } else {
                g_tropt_held[idx] = 1;
                g_tropt_old[idx] = old;
            }
            if (g_trace) {
                if (isrule) {
                    fprintf(tm_trace_out(), "F5 rule:%d=%d\n", idx, a);
                } else {
                    fprintf(tm_trace_out(), "F5 tropt:%s=%d\n", tm_tropt_names[idx].name, a);
                }
            }
        }
    }
}

/* the pass's end: what tm_rule_apply wrote, back to what the game held before it */
static void tm_rule_restore(void) {
    int i;

    if (g_api->set_char_state == NULL || g_api->get_char_state == NULL) {
        return;
    }
    for (i = 0; i < TM_RULES; i++) {
        if (g_rule_held[i]) {
            int a = i, b = 0;
            g_api->set_char_state(0, MVC2_CS_RULE, i, g_rule_old[i]);
            g_rule_held[i] = 0;
            if (g_trace && g_api->get_char_state(0, MVC2_CS_RULE, &a, &b)) {
                fprintf(tm_trace_out(), "F5 rule:%d end=%d\n", i, a);
            }
        }
    }
    for (i = 0; i < TM_TROPTS; i++) {
        if (g_tropt_held[i]) {
            int a = tm_tropt_names[i].id, b = 0;
            g_api->set_char_state(0, MVC2_CS_TROPT, a, g_tropt_old[i]);
            g_tropt_held[i] = 0;
            if (g_trace && g_api->get_char_state(0, MVC2_CS_TROPT, &a, &b)) {
                fprintf(tm_trace_out(), "F5 tropt:%s end=%d\n", tm_tropt_names[i].name, a);
            }
        }
    }
}

/* The probe tokens that set the game's state at the pass's start, after the reset and the setup (the recordings of docs/known-bugs):
   vit1:<n> / vit2:<n> put the point fighter's vital of P1 / P2 at n (the game's 200 scale, MVC2_CS_VITAL); noheal turns the
   training's no-knock-out rule off for the pass (MVC2_CS_TRAINING_KO: no refill of vital after a hit, a fighter at 0 is
   knocked out) and sets *noheal so the pass puts the rule back; seed:<n> starts the game's random numbers from n
   (MVC2_CS_RANDOM_SEED); then the tokens of round 3 above. A job without them is not touched. */
static void tm_probe_state_apply(const TM_JOB* job, int* noheal) {
    const char* setup = job->setup;
    static const char* const partner_keys[4] = { "vit1b:", "vit1c:", "vit2b:", "vit2c:" };
    int i;

    if (g_api->set_char_state == NULL) {
        return;
    }
    tm_rule_apply(job);
    if (tm_setup_has(setup, "vit1:")) {
        g_api->set_char_state(0, MVC2_CS_VITAL, tm_setup_int(setup, "vit1:", 0), 0);
    }
    if (tm_setup_has(setup, "vit2:")) {
        g_api->set_char_state(1, MVC2_CS_VITAL, tm_setup_int(setup, "vit2:", 0), 0);
    }
    for (i = 0; i < 4; i++) {
        if (tm_setup_has(setup, partner_keys[i])) {
            int want = tm_setup_int(setup, partner_keys[i], 0), side = i / 2, slot = i % 2 + 1, a = 0, b = slot;
            if (!g_api->set_char_state(side, MVC2_CS_VITAL, want, slot)) {
                tm_f5_err(job, partner_keys[i]);
            } else if (g_trace && g_api->get_char_state != NULL && g_api->get_char_state(side, MVC2_CS_VITAL, &a, &b)) {
                fprintf(tm_trace_out(), "F5 %s%d vital=%d\n", partner_keys[i], want, a); /* read back */
            }
        }
    }
    if (tm_setup_has(setup, "gauge2:")) {
        int want = tm_setup_int(setup, "gauge2:", 0), a = 0, b = 0;
        if (!g_api->set_char_state(1, MVC2_CS_GAUGE, want, 0)) {
            tm_f5_err(job, "gauge2: the game refused the gauge");
        } else if (g_trace && g_api->get_char_state != NULL && g_api->get_char_state(1, MVC2_CS_GAUGE, &a, &b)) {
            fprintf(tm_trace_out(), "F5 gauge2:%d level=%d\n", want, a);
        }
    }
    if (tm_setup_has(setup, "ko:")) {
        int side = 0, n = 0, a = 0, b = 0;
        if (sscanf(strstr(setup, "ko:"), "ko:%d:%d", &side, &n) == 2 && g_api->set_char_state(side - 1, MVC2_CS_KO, n, 0)) {
            if (g_trace && g_api->get_char_state != NULL && g_api->get_char_state(side - 1, MVC2_CS_KO, &a, &b)) {
                fprintf(tm_trace_out(), "F5 ko:%d:%d ko_cnt=%d\n", side, n, a);
            }
        } else {
            tm_f5_err(job, "ko: the game refused the knock-out");
        }
    }
    if (tm_setup_has(setup, "noheal")) {
        *noheal = g_api->set_char_state(0, MVC2_CS_TRAINING_KO, 1, 0);
    }
    if (tm_setup_has(setup, "seed:")) {
        g_api->set_char_state(0, MVC2_CS_RANDOM_SEED, tm_setup_int(setup, "seed:", 1), 0);
    }
    tm_pos_apply(job, setup);
    if (tm_setup_has(setup, "fillworks:")) {
        /* last: the works the jump of pos: stirs up are free again when it takes them, and the pass starts with exactly n free */
        int want = tm_setup_int(setup, "fillworks:", 0), a = 0, b = 0;
        int ok = g_api->set_char_state(0, MVC2_CS_FILL_WORKS, want, 0);
        g_fill_held = 1;
        if (g_api->get_char_state != NULL) {
            g_api->get_char_state(0, MVC2_CS_FILL_WORKS, &a, &b);
        }
        if (g_trace) {
            fprintf(tm_trace_out(), "F5 fillworks:%d held=%d work_rest_cnt=%d\n", want, a, b);
        }
        if (!ok) {
            char what[64];
            snprintf(what, sizeof what, "fillworks: %d free works left, %d wanted", b, want);
            tm_f5_err(job, what);
        }
    }
}

/* The setup token `probe`: one pass that only shows what P2 goes through (a throw's victim), for the trace (MVC2_MEASURE_TRACE) and the
   shots (MVC2_MEASURE_SHOT): no frame data is read. P2 stands unguarded; P1 puts the job's input in, and the pass runs until P2 has been
   in the caught or hit state and has been out of it for 10 ticks, or 300 ticks. Every tick prints a `P2` line (see tm_tick); with
   MVC2_MEASURE_SHOT=n[,limit] every nth tick from the input's first is drawn. The row's status is OK, its note `probe`. */
static void tm_run_probe(const TM_JOB* job, TM_RESULT* res) {
    int f, was_stunned = 0, calm = 0, tail, noheal = 0;

    if (strstr(job->setup, "dummy:") != NULL) {
        training_dummy_set_defaults(); /* the dummy:<opt>:<val> tokens below start from the default dummy */
    }
    training_dummy_set_opt(TDUMMY_OPT_GUARD, tm_setup_int(job->setup, "guard:", TDUMMY_GUARD_OFF)); /* a probe leaves P2 unguarded unless the setup says guard:<n> (1 stand, 2 crouch, 3 auto) */
    {
        /* dummy:<opt>:<val>, any number of them: sets a dummy option (TDUMMY_OPT_*, in training_dummy.h order: 4 incoming, 10 assist slot,
           11 assist type, 12 assist trigger) for the pass, as the training menu would */
        const char* p;
        for (p = strstr(job->setup, "dummy:"); p != NULL; p = strstr(p + 6, "dummy:")) {
            int opt, val;
            if ((p == job->setup || p[-1] == ',') && sscanf(p, "dummy:%d:%d", &opt, &val) == 2) {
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
    fm_init(&g_fm);
    memset(&g_tr, 0, sizeof g_tr);
    if (g_trace && g_have_snap) {
        fprintf(tm_trace_out(), "PROBE %s start x=%.1f/%.1f vit2=%d p2: dm_flag=%d act=%d r1=%d p1: act=%d dir=%d\n", job->move_id, g_snap.fighters[g_p1_wn].x,
                g_snap.fighters[g_p2_wn].x, g_snap.fighters[g_p2_wn].vital, g_snap.fighters[g_p2_wn].dm_flag, g_snap.fighters[g_p2_wn].act_st,
                g_snap.fighters[g_p2_wn].routine_1, g_snap.fighters[g_p1_wn].act_st, g_snap.fighters[g_p1_wn].dir);
        fprintf(tm_trace_out(), "GAUGE p1=%d:%d p2=%d:%d\n", g_snap.sides[0].gauge_level, g_snap.sides[0].gauge, g_snap.sides[1].gauge_level, g_snap.sides[1].gauge); /* level:points at the pass's start (the gauge: token, the training's auto gauge) */
    }
    if (g_trace && g_have_snap) {
        int bi; /* P1's throw box and P2's catch boxes at the start: whether a throw is in reach */
        for (bi = 0; bi < g_snap.box_count && bi < MVC2_TR_MAX_BOXES; bi++) {
            const MVC2_TR_BOX* b = &g_snap.boxes[bi];
            if (b->kind == MVC2_TR_BOX_THROW || b->kind == MVC2_TR_BOX_CATCH) {
                fprintf(tm_trace_out(), "PROBE box %s side=%d %.0f %.0f %.0f %.0f live=%d\n", b->kind == MVC2_TR_BOX_THROW ? "throw" : "catch", b->side,
                        b->x0, b->y0, b->x1, b->y1, b->active);
            }
        }
    }
    g_p2tag_at = -1;
    g_p2tag_k = -1;
    if (sscanf(strstr(job->setup, "p2tag:") ? strstr(job->setup, "p2tag:") : "", "p2tag:%d:%d", &g_p2tag_at, &g_p2tag_len) != 2) {
        g_p2tag_at = -1;
    } else if (g_api->set_dummy_bypass != NULL) {
        g_api->set_dummy_bypass(1); /* the game reads P2's pad from the host input only while the dummy bypass is on */
    }
    g_p2mash_at = -1;
    if (sscanf(strstr(job->setup, "p2mash:") ? strstr(job->setup, "p2mash:") : "", "p2mash:%d:%d", &g_p2mash_at, &g_p2mash_len) != 2) {
        g_p2mash_at = -1;
    } else if (g_api->set_dummy_bypass != NULL) {
        g_api->set_dummy_bypass(1);
    }
    {
        char keys[TM_KEYS] = "";
        g_pbgc_delay = -1;
        g_pbgc_k = -1;
        g_pbgc_push = 0;
        if (sscanf(strstr(job->setup, "p2pbgc:") ? strstr(job->setup, "p2pbgc:") : "", "p2pbgc:%d:%d:%63[^,]", &g_pbgc_delay, &g_pbgc_len, keys) != 3) {
            g_pbgc_delay = -1;
        } else {
            int chain;
            /* keys: none, a direction digit (8 jumps), buttons as in an input (LP, PP, LP+HP), or a digit then buttons (2LK) */
            const char* k = keys;
            g_pbgc_keys = 0u;
            if (*k >= '1' && *k <= '9') {
                g_pbgc_keys |= *k == '8' ? JVS_UP : *k == '2' ? JVS_DOWN : *k == '7' || *k == '9' ? JVS_UP : *k == '1' || *k == '3' ? JVS_DOWN : 0u;
                k++;
            }
            if (strcmp(k, "none") != 0) {
                g_pbgc_keys |= tm_buttons(k, 0, &chain);
            }
        }
    }
    g_p2at_n = 0;
    {
        const char* p;
        for (p = strstr(job->setup, "p2at:"); p != NULL && g_p2at_n < TM_P2AT_MAX; p = strstr(p + 5, "p2at:")) {
            int at, len, chain;
            char keys[TM_KEYS];
            const char* k = keys;
            if ((p != job->setup && p[-1] != ',') || sscanf(p, "p2at:%d:%63[^:]:%d", &at, keys, &len) != 3) {
                continue;
            }
            g_p2at[g_p2at_n].at = at;
            g_p2at[g_p2at_n].len = len;
            g_p2at[g_p2at_n].dir = 0;
            if (*k >= '1' && *k <= '9') {
                g_p2at[g_p2at_n].dir = *k - '0';
                k++;
            }
            g_p2at[g_p2at_n].btn = *k != 0 && strcmp(k, "none") != 0 ? tm_buttons(k, 0, &chain) : 0u;
            g_p2at_n++;
        }
        if (g_p2at_n > 0 && g_api->set_dummy_bypass != NULL) {
            g_api->set_dummy_bypass(1); /* the game reads P2's pad from the host input only while the dummy bypass is on */
        }
    }
    g_onhit_at = -1;
    g_onhit_k = -1;
    {
        const char* p;
        for (p = strstr(job->setup, "onhit:"); p != NULL; p = strstr(p + 6, "onhit:")) {
            char keys[TM_KEYS];
            int delay, chain;
            const char* k = keys;
            if ((p != job->setup && p[-1] != ',') || sscanf(p, "onhit:%63[^:]:%d", keys, &delay) != 2) {
                continue;
            }
            g_onhit_at = delay;
            g_onhit_dir = 0;
            if (*k >= '1' && *k <= '9') {
                g_onhit_dir = *k - '0';
                k++;
            }
            g_onhit_btn = *k != 0 && strcmp(k, "none") != 0 ? tm_buttons(k, 0, &chain) : 0u;
            break;
        }
    }
    g_on_n = 0;
    g_set_n = 0;
    g_on_due_n = 0;
    g_set_err_done = 0;
    g_set_job = job->move_id;
    memset(&g_on_prev, 0, sizeof g_on_prev);
    memset(g_on_cnt, 0, sizeof g_on_cnt);
    {
        /* on: / p2on:, in the order the setup has them (`prev` is the chain before); tm_f5_check has refused a bad one */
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
            if ((strncmp(tok, "on:", 3) == 0 || strncmp(tok, "p2on:", 5) == 0) && g_on_n < TM_ON_MAX &&
                tm_on_parse(tok, &g_on[g_on_n], err, sizeof err)) {
                g_on_n++;
            } else if (strncmp(tok, "seton:", 6) == 0 && g_on_n < TM_ON_MAX) {
                TM_SET sv;
                if (tm_set_parse(tok, &sv, &g_on[g_on_n], err, sizeof err)) {
                    g_on_n++;
                }
            } else if (strncmp(tok, "set:", 4) == 0 && g_set_n < TM_SET_MAX) {
                if (tm_set_parse(tok, &g_set[g_set_n], NULL, err, sizeof err)) {
                    g_set_n++;
                }
            }
        }
    }
    g_probe_k = 0;
    tm_shot_probe_first();
    tm_run_input(job->input, 0, 0);
    /* tail:<n> keeps the pass going until n ticks from the input's first (at most TM_TAIL_MAX; tm_f5_check refuses a longer one, so
       it is never cut here), calm or not: a glitch that shows after the hits (a ball left on a fighter, a fighter lost off
       screen) stays in the shots. Only a probe's tail goes past TM_PASS_FRAMES_HYPER; every other pass keeps its limit. */
    tail = tm_setup_int(job->setup, "tail:", 0);
    for (f = 0; (f < TM_PASS_FRAMES || g_probe_k < tail || tm_on_live(f)) && g_have_snap; f++) {
        if (g_snap.fighters[g_p2_wn].in_hitstun) {
            was_stunned = 1;
            calm = 0;
        } else if (g_probe_k < tail) {
            calm = 0;
        } else if (was_stunned && ++calm >= 10 && !tm_on_live(f) && ((g_p2tag_at < 0 && g_p2mash_at < 0) || g_p2tag_k >= 200)) {
            /* with p2tag or p2mash the pass runs at least 200 ticks after P2 is first caught or hit: the counter tag's
               freeze and a tagged-out fighter's hold read as calm, though the hold goes on */
            break;
        }
        tm_tick(0u);
    }
    if (g_trace && g_have_snap) {
        int oi;
        for (oi = 0; oi < g_on_n; oi++) {
            if (!g_on[oi].fired) {
                if (g_on[oi].owner == 2) {
                    fprintf(tm_trace_out(), "ON set %s never\n", g_on[oi].text);
                } else {
                    fprintf(tm_trace_out(), "ON %d %s never\n", g_on[oi].owner + 1, g_on[oi].text);
                }
            }
        }
        fprintf(tm_trace_out(), "PROBE %s end ticks=%d vit2=%d\n", job->move_id, g_probe_k, g_snap.fighters[g_p2_wn].vital);
    } else if (g_trace && !g_have_snap) {
        /* the fight is over (a knock-out ended the round): no snapshot any more; the next job's reset brings the fight back */
        fprintf(tm_trace_out(), "PROBE %s end round_over ticks=%d\n", job->move_id, g_probe_k);
    }
    g_probe_k = -1;
    g_on_n = 0;
    g_set_n = 0;
    g_on_due_n = 0;
    if (g_on_bypass) {
        g_on_bypass = 0; /* the dummy bypass is given back just below */
    }
    if (noheal && g_api->set_char_state != NULL) {
        g_api->set_char_state(0, MVC2_CS_TRAINING_KO, 0, 0); /* the training's no-knock-out rule back on for the next job */
    }
    tm_rule_restore(); /* rule: / tropt: back to what the game held before the pass */
    if (g_fill_held) {
        int a = 0, b = 0;
        g_api->set_char_state(0, MVC2_CS_FILL_WORKS, -1, 0); /* the works fillworks: took go back to the pool */
        g_fill_held = 0;
        if (g_trace && g_api->get_char_state != NULL && g_api->get_char_state(0, MVC2_CS_FILL_WORKS, &a, &b)) {
            fprintf(tm_trace_out(), "F5 fillworks end held=%d work_rest_cnt=%d\n", a, b);
        }
    }
    g_hover = 0; /* pos: with a height held P2 in the air */
    g_hover_held = 0;
    g_hover_done = 0;
    g_p2_bits = 0u;
    g_p2tag_at = -1;
    g_p2mash_at = -1;
    g_pbgc_delay = -1;
    g_pbgc_k = -1;
    g_p2at_n = 0;
    g_onhit_at = -1;
    g_onhit_k = -1;
    if (g_api->set_dummy_bypass != NULL) {
        g_api->set_dummy_bypass(0); /* the probe's p2: token took P2's pad: give it back */
    }
    g_shot_next = 0;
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

    if (tm_setup_has(job->setup, "p2:") || tm_range_tag(job->setup) != TM_RANGE_NONE) {
        return 0;
    }
    snprintf(aj.setup + n, sizeof aj.setup - n, "%sp2:8", n ? "," : "");
    /* Try 1 needs the chained normal to touch the airborne P2 too. Try 2 (g_air_dummy == 2), for a row whose chained box finds nothing
       (the light normal's hit has knocked P2 out of its reach), takes the chained animation's first box without a contact: it began in
       the air after a light normal that touched, so it is the chain's own animation, and its startup does not depend on a hit. */
    for (try = 1; try <= 2; try++) {
        g_air_dummy = try;
        tm_run_chain_contact_pass(&aj, TDUMMY_GUARD_OFF, &up);
        g_air_dummy = 0;
        g_p2_bits = 0u;
        if (g_api->set_dummy_bypass != NULL) {
            g_api->set_dummy_bypass(0); /* the p2: token took P2's pad (tm_reset_and_setup): give it back, as the probe does, or the next job's P2 stays on the host pad */
        }
        g_not_air = 0; /* contacts put aside on the way (a press from the floor that touched the airborne P2) say nothing about the row, whose note says air_dummy */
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
    if (!tm_setup_has(job->setup, "contact_move") || hit->move_first_box <= 0 || !hit->chain_ok || whiff->move_first_box <= 0 || apart_rec < 0) {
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
    if (tm_setup_has(job->setup, "skip")) {
        res->status = "SKIP";
        return;
    }
    if (tm_setup_has(job->setup, "probe")) {
        tm_run_probe(job, res);
        return;
    }
    if (tm_setup_has(job->setup, "control_phase:")) {
        int phase = tm_setup_int(job->setup, "control_phase:", -1);
        if (!hyper || phase <= 0 || phase > UCHAR_MAX) {
            res->status = "SKIP";
            snprintf(res->note, sizeof res->note, "invalid_control_phase");
            return;
        }
    }
    if (tm_setup_has(job->setup, "control_entry") && !tm_setup_has(job->setup, "control_phase:")) {
        /* control_entry moves the control_phase release to the entry snapshot: alone it names no phase */
        res->status = "SKIP";
        snprintf(res->note, sizeof res->note, "invalid_control_entry");
        return;
    }
    if (tm_setup_has(job->setup, "non_attack")) {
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
    g_air_act = tm_job_is_air(job) && whiff.p1_attacked && whiff.dy_first > TM_AIR_DY ? whiff.act_first : -1;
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
    if (tm_setup_has(job->setup, "point_blank") && use_whiff && hit.first_box_idx > 0 && hit.first_box_idx < res->st) {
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
    if (tm_setup_has(job->setup, "no_idle")) {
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
    const char* p = g_trace_jobs;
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
        started = g_have_snap && g_snap.fighters[g_p1_wn].act_st == 21;
    }
    fprintf(tm_trace_out(), "REFIRE %s special_started=%d proj=%d\n", tag, started,
            g_have_snap ? g_snap.fighters[g_p1_wn].has_proj_box : -1);
    return started;
}

static void tm_refire_wait_free(void) {
    int i;
    for (i = 0; i < 150; i++) {
        tm_tick(0u);
        if (g_have_snap && g_snap.fighters[g_p1_wn].act_st != 21 && i > 3) {
            break;
        }
    }
}

static void tm_refire_probe(const TM_JOB* job) {
    const char* plus = strchr(job->input, '+');
    int chain = 0, i, gone = 0, waited = 0;
    uint32_t btn = tm_buttons(plus != NULL ? plus + 1 : "LP", 0, &chain);

    tm_refire_wait_free();
    fprintf(tm_trace_out(), "REFIRE %s free: proj=%d\n", job->move_id, g_have_snap ? g_snap.fighters[g_p1_wn].has_proj_box : -1);
    if (tm_refire_try("A (as soon as P1 is free)", btn)) {
        tm_refire_wait_free();
    }
    for (i = 0; i < 400 && gone < 5; i++, waited++) {
        tm_tick(0u);
        gone = g_have_snap && g_snap.fighters[g_p1_wn].has_proj_box ? 0 : gone + 1;
    }
    fprintf(tm_trace_out(), "REFIRE %s projectile box gone after %d more ticks\n", job->move_id, waited);
    tm_refire_try("B (5 ticks after the projectile box is gone)", btn);
    tm_refire_wait_free();
}

/* The outcome of the move against an opponent in the air, for the check of what the data says about it (air_hit_rules, a bounce
   that needs an airborne opponent, the reaction table's row for the air stance): one more contact pass with the guard off and P2
   hanging in his jump (g_hover). The result is the reaction's name as the hit column gives it (HKD, KD, Launch ...), or "-" when the
   move did not touch him there (a low attack, a throw) or touched him before he hung. Only a job with a result is tried, and never a
   job that already moves P2's stick or has no attack. */
static void tm_air_outcome(const TM_JOB* job, TM_RESULT* res) {
    TM_JOB aj = *job;
    TM_PASS up;
    size_t n = strlen(aj.setup);
    int chain = tm_job_is_chain(job);
    int low = g_air_low, not_air = g_not_air, close_used = g_air_close_used;

    if (res->status == NULL || strcmp(res->status, "OK") != 0 || getenv("MVC2_MEASURE_NO_AIR") != NULL || tm_setup_has(job->setup, "p2:") ||
        tm_setup_has(job->setup, "probe") || tm_setup_has(job->setup, "non_attack") || tm_setup_has(job->setup, "close_in")) {
        return;
    }
    snprintf(aj.setup + n, sizeof aj.setup - n, "%sp2:8", n ? "," : "");
    g_hover = TM_HOVER_Y;
    g_air_dummy = 1;
    if (chain) {
        tm_run_chain_contact_pass(&aj, TDUMMY_GUARD_OFF, &up);
    } else {
        tm_run_contact_pass(&aj, TDUMMY_GUARD_OFF, &up);
    }
    g_hover = 0;
    g_hover_held = 0;
    g_air_dummy = 0;
    g_p2_bits = 0u;
    if (g_api->set_dummy_bypass != NULL) {
        g_api->set_dummy_bypass(0); /* the p2: token took P2's pad: give it back, as tm_air_dummy_chain does */
    }
    g_air_low = low; /* what this pass found on its way says nothing about the row's own notes */
    g_not_air = not_air;
    g_air_close_used = close_used;
    strcpy(res->air, "-");
    if (up.p2_stun && up.p2_air_hit && (!chain || up.chain_contact)) {
        const char* tag = tm_reaction(&up);
        snprintf(res->air, sizeof res->air, "%s", tag != NULL ? tag : "Hit");
    }
    if (g_trace) {
        fprintf(tm_trace_out(), "AIR %s stun=%d air_hit=%d chain=%d/%d mask=%llx down=%d -> %s\n", job->move_id, up.p2_stun, up.p2_air_hit, chain,
                up.chain_contact, up.dm_mask, up.saw_down, res->air);
    }
}

/* The outcome of the move against an opponent lying down: one more pass with P2 laid down (g_lie), and the reaction he is in right
   after the move's first hit on him, named as the generator names it (OTG for the hit on a lying fighter, dm_air, which nearly every
   reaction is there: dm_tbl's fourth row, src/pl_dmg.c). "-" when the move did not touch him: most standing and air attacks pass over
   a lying body. An air job tries the jumps of its contact pass until one touches. Not tried for the jobs tm_air_outcome leaves out,
   nor for a chain job: the light normal's hit is the one a lying P2 takes, and after it nothing more hits him (down_hit_flag). */
static void tm_down_outcome(const TM_JOB* job, TM_RESULT* res) {
    static const int delays[] = { 30, 36, 40, 44, 24, 4 };
    TM_PASS up;
    size_t i;
    int air = tm_job_is_air(job);
    int low = g_air_low, not_air = g_not_air, close_used = g_air_close_used;

    if (res->status == NULL || strcmp(res->status, "OK") != 0 || getenv("MVC2_MEASURE_NO_DOWN") != NULL || tm_setup_has(job->setup, "p2:") ||
        tm_setup_has(job->setup, "probe") || tm_setup_has(job->setup, "non_attack") || tm_setup_has(job->setup, "close_in") ||
        tm_job_is_chain(job)) {
        return;
    }
    g_lie = 1;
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
    g_lie = 0;
    g_lie_held = 0;
    g_air_low = low;
    g_not_air = not_air;
    g_air_close_used = close_used;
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
    if (g_trace) {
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
   A sweep's pass (a later feature) calls this too: one function is what "a fresh job" means. The trace gets `CLEAN game_hash=<hex>`
   (savestate_game_hash, the game's RAM and data after the load), the same at every job's start. */
static int tm_job_clean(const TM_JOB* job) {
    int ok = 0;

    if (g_clean == NULL) {
        tm_f5_err(job, "clean: no game state was kept at the boot, the job starts from where the jobs before it left the game");
    } else if (!savestate_load(g_clean)) {
        tm_f5_err(job, "clean: the game refused the state kept at the boot, the job starts from where the jobs before it left the game");
    } else {
        sdl_audio_notify_rollback();
        ok = 1;
    }
    training_dummy_set_defaults();
    training_dummy_set_persist(0); /* the dummy's runtime and its random numbers back to the run's start */
    g_have_snap = 0;
    g_air_dummy = 0;
    g_hover = g_hover_held = g_hover_done = 0;
    g_lie = g_lie_held = g_lie_done = 0;
    g_p2_bits = 0u;
    g_p2tag_at = g_p2mash_at = g_pbgc_delay = g_onhit_at = -1;
    g_p2tag_k = g_pbgc_k = g_onhit_k = -1;
    g_pbgc_push = 0;
    g_p2at_n = 0;
    g_dash_at = g_dash_cnt = g_dash_wait = g_dash_gap = 0;
    g_on_n = g_set_n = g_on_due_n = 0;
    g_on_bypass = 0;
    g_set_err_done = 0;
    g_probe_k = -1;
    g_rec = NULL;
    g_control_phase = -1;
    g_control_entry = 0;
    g_fill_held = 0;
    memset(g_rule_held, 0, sizeof g_rule_held); /* the state loaded above holds the rules as the boot left them: nothing to give back */
    memset(g_tropt_held, 0, sizeof g_tropt_held);
    g_auto_gauge = 1; /* the state kept at the boot has the auto gauge on */
    g_air_close = 0;
    g_chain_tight = 0;
    g_lead_ticks = 0;
    memset(&g_tr, 0, sizeof g_tr);
    if (ok && g_trace) {
        fprintf(tm_trace_out(), "CLEAN game_hash=%016llx\n", (unsigned long long)savestate_game_hash());
    }
    return ok;
}

static void tm_measure_job(const TM_JOB* job, TM_RESULT* res) {
    g_trace = !g_sweep_quiet && g_trace_want && tm_trace_job(job);
    g_until_run = 0;
    g_until_run_k = 0;
    g_until_win_k = 0; /* the win test of a sweep's pass starts with the pass (g_until_sw is the sweep's, or NULL) */
    if (g_trace) {
        fprintf(tm_trace_out(), "JOB %02x %s input=%s guard=%s setup=%s\n", job->char_id, job->move_id, job->input, job->guard, job->setup);
    }
    tm_job_clean(job); /* before the watch and the effect trace are handed over: the load puts back the patch's own, which has neither */
    tm_watch_arm();
    tm_ef_arm();
    if (g_wf_poll) {
        char drop[MVC2_TR_EF_LINES];
        int da = (int)(intptr_t)drop, db = (int)sizeof drop;
        drop[0] = 0;
        if (g_api != NULL && g_api->get_char_state != NULL) {
            g_api->get_char_state(0, MVC2_CS_WORK_FAIL, &da, &db); /* the failures of the job before are not this job's */
        }
    }
    g_shot_exec = 0;
    g_shot_in = 0;
    tm_shot_job(job);
    g_mash_waits = 0;
    g_air_low = 0;
    g_air_act = -1;
    g_not_air = 0;
    g_air_close_used = 0;
    tm_measure_job_passes(job, res);
    tm_air_outcome(job, res);
    tm_down_outcome(job, res);
    if (getenv("MVC2_MEASURE_REFIRE") != NULL) {
        tm_refire_probe(job);
    }
    g_air_act = -1;
    if (g_air_close_used && res->status != NULL && strcmp(res->status, "OK") == 0) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%sair_close", n ? "," : "");
    }
    if (g_air_low && res->status != NULL && strcmp(res->status, "OK") == 0) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%sair_low", n ? "," : "");
    }
    if (g_not_air && res->status != NULL && strcmp(res->status, "OK") == 0) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%snot_air", n ? "," : "");
    }
    if (g_mash_waits > 0) {
        size_t n = strlen(res->note);
        snprintf(res->note + n, sizeof res->note - n, "%smash_spaced", n ? "," : "");
        host_log("MEASURE_MOVELIST mash_spaced %02x %s waits=%d", job->char_id, job->move_id, g_mash_waits);
    }
}

/* -------------------------------------------------------------------- boot */

/* The assist types of a team (picked at the team select, at boot): the setup token `type1:a,b,c` / `type2:a,b,c` of the job
   (0 alpha, 1 beta, 2 gamma, point fighter first), else the environment variable env (the same "a,b,c"), else all alpha. A job whose
   types differ from the previous job's of the same character starts a new run (tm_measure_movelist boots again for it). */
static void tm_types_read(const char* setup, const char* key, const char* env, int out[3]) {
    const char* v = NULL;
    int a, b, c;
    if (tm_setup_has(setup, key)) {
        v = strstr(setup, key) + strlen(key);
    } else {
        v = getenv(env);
    }
    if (v != NULL && sscanf(v, "%d,%d,%d", &a, &b, &c) == 3) {
        out[0] = a < 0 || a > 2 ? 0 : a;
        out[1] = b < 0 || b > 2 ? 0 : b;
        out[2] = c < 0 || c > 2 ? 0 : c;
    }
}

/* The assist types a job asks for: its type1: / type2: tokens, else the environment variables, else all alpha (types_read keeps the
   values it is given when neither is there, so out starts as all alpha). */
static void tm_job_types(const TM_JOB* job, int p1[3], int p2[3]) {
    tm_types_read(job->setup, "type1:", "MVC2_MEASURE_P1_TYPES", p1);
    tm_types_read(job->setup, "type2:", "MVC2_MEASURE_P2_TYPES", p2);
}

/* Boots canonical training and picks the two 3v3 teams with real inputs (training_pick_teams, the same sequence as --dummy-check). */
static int tm_boot(const int p1_team[3], const int p2_team[3], const int p1_type[3], const int p2_type[3]) {
    const HOST_PROGRAM* prog;
    const char* why;

    if (!replay_boot_canonical_match(patch_dll_active_id(), 1u, 946684800LL, MVC2R_START_FIGHT)) {
        tm_log_fail("boot", "canonical boot failed");
        return 0;
    }
    prog = board_program();
    if (prog == NULL || prog->match == NULL || prog->training == NULL) {
        tm_log_fail("boot", "missing match or training API");
        return 0;
    }
    g_api = prog->training;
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
        int slen = g_api->get_settings != NULL ? g_api->get_settings(sb, (int)sizeof sb) : 0;
        if (slen >= 13) {
            sb[1] |= 1u;
            sb[slen - 2] = 1;
            g_api->set_settings(sb, slen);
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
    if (g_clean == NULL) {
        g_clean = savestate_alloc();
    }
    if (g_clean == NULL || !savestate_save(g_clean)) {
        tm_log_fail("boot", "the game state could not be kept: the jobs do not start clean");
        if (g_clean != NULL) {
            savestate_free(g_clean);
            g_clean = NULL;
        }
    }
    g_boot_ok = 1;
    return 1;
}

/* ------------------------------------------------------------------- files */

/* The setup tokens of round 3 (ko:, gauge2:, vit1b: vit1c: vit2b: vit2c:, pos:, fillworks:, tail:) are read with tm_f5_int and
   tm_f5_num, which take the whole of a number, never a prefix of it, and tm_f5_check refuses a job whose token is malformed or out
   of range: "JOBERR <id> setup <token>: <what is wrong>" in the results, the job not run, as for a field that does not fit. The
   limits are the game's: a side 1 or 2 and 0 to 2 partners; 0 to 5 gauge levels; vitality 1 to the full 200 (VITAL_MAX); a
   fighter between the stage's ends, which the patch keeps at stage_left + 35 and stage_right - 35 (scr_work, src/scr.c:
   +-1280, so x from -1245 to 1245) with the two at most 570 apart (the camera shows 2 * 285, pl_stage_end_ck); P2's height up
   to 300 (the top of the highest jump in a hold is reached or the pass says so, tm_pos_apply); a free pool of 0 to 246 works
   (WORK_MAX 256 less the WORK_KEEP 10 that only Pull_work can take); a tail of 0 to TM_TAIL_MAX ticks. */
#define TM_STAGE_EDGE 1245.0 /* a fighter's x limit: stage_right - 35 */
#define TM_POS_SPAN 570.0    /* the farthest the two points can stand apart and both stay on screen */
#define TM_POS_Y_MAX 300
#define TM_POOL_FREE_MAX 246

static int tm_f5_int(const char* s, long lo, long hi, long* out) {
    char* end;
    long v;
    if (*s == 0) {
        return 0;
    }
    v = strtol(s, &end, 10);
    if (*end != 0 || v < lo || v > hi) {
        return 0;
    }
    *out = v;
    return 1;
}

/* a decimal number, the whole of the text */
static int tm_f5_num(const char* s, double lo, double hi, double* out) {
    char* end;
    double v;
    if (*s == 0) {
        return 0;
    }
    v = strtod(s, &end);
    if (*end != 0 || v < lo || v > hi) {
        return 0;
    }
    *out = v;
    return 1;
}

/* the colon-separated parts of text in `part` (up to n of them, each cut), the count; -1 when there are more or a part is too long */
static int tm_f5_split(const char* text, char part[][24], int n) {
    int cnt = 0;
    const char* p = text;
    for (;;) {
        const char* c = strchr(p, ':');
        size_t len = c != NULL ? (size_t)(c - p) : strlen(p);
        if (cnt >= n || len >= 24) {
            return -1;
        }
        memcpy(part[cnt], p, len);
        part[cnt][len] = 0;
        cnt++;
        if (c == NULL) {
            return cnt;
        }
        p = c + 1;
    }
}

/* 1 when every round 3 token of the setup is well formed; else 0 with the reason in err */
static int tm_f5_check(const char* setup, char* err, size_t errsize) {
    char buf[TM_SETUP];
    char* tok;
    char* save = buf;
    int nchains = 0, nsets = 0, nrt = 0;
    int rule_seen[TM_RULES] = { 0 }, tropt_seen[TM_TROPTS] = { 0 };

    snprintf(buf, sizeof buf, "%s", setup);
    while (save != NULL) {
        char part[3][24];
        long iv, iv2;
        double d1, d2, d3;
        int np;
        tok = save;
        save = strchr(tok, ',');
        if (save != NULL) {
            *save++ = 0;
        }
        if (strncmp(tok, "ko:", 3) == 0) {
            np = tm_f5_split(tok + 3, part, 2);
            if (np != 2 || !tm_f5_int(part[0], 1, 2, &iv) || !tm_f5_int(part[1], 0, 2, &iv2)) {
                snprintf(err, errsize, "setup %.40s: ko:<side 1 or 2>:<partners knocked out 0 to 2>", tok);
                return 0;
            }
        } else if (strncmp(tok, "gauge2:", 7) == 0) {
            if (!tm_f5_int(tok + 7, 0, 5, &iv)) {
                snprintf(err, errsize, "setup %.40s: gauge2:<levels 0 to 5>", tok);
                return 0;
            }
        } else if (strncmp(tok, "vit1b:", 6) == 0 || strncmp(tok, "vit1c:", 6) == 0 || strncmp(tok, "vit2b:", 6) == 0 || strncmp(tok, "vit2c:", 6) == 0) {
            if (!tm_f5_int(tok + 6, 1, 200, &iv)) {
                snprintf(err, errsize, "setup %.40s: the partner's vitality is 1 to 200", tok);
                return 0;
            }
        } else if (strncmp(tok, "pos:", 4) == 0) {
            np = tm_f5_split(tok + 4, part, 3);
            if (np < 2 || !tm_f5_num(part[0], -TM_STAGE_EDGE, TM_STAGE_EDGE, &d1) || !tm_f5_num(part[1], -TM_STAGE_EDGE, TM_STAGE_EDGE, &d2) ||
                (np == 3 && !tm_f5_num(part[2], 1.0, (double)TM_POS_Y_MAX, &d3))) {
                snprintf(err, errsize, "setup %.40s: pos:<p1 x>:<p2 x>[:<p2 height 1 to %d>], x from -1245 to 1245", tok, TM_POS_Y_MAX);
                return 0;
            }
            if (d1 - d2 > TM_POS_SPAN || d2 - d1 > TM_POS_SPAN) {
                snprintf(err, errsize, "setup %.40s: the two points at most 570 apart", tok);
                return 0;
            }
        } else if (strncmp(tok, "fillworks:", 10) == 0) {
            if (!tm_f5_int(tok + 10, 0, TM_POOL_FREE_MAX, &iv)) {
                snprintf(err, errsize, "setup %.40s: fillworks:<free works left 0 to %d>", tok, TM_POOL_FREE_MAX);
                return 0;
            }
        } else if (strncmp(tok, "tail:", 5) == 0) {
            if (!tm_f5_int(tok + 5, 0, TM_TAIL_MAX, &iv)) {
                snprintf(err, errsize, "setup %.40s: tail:<ticks 0 to %d>", tok, TM_TAIL_MAX);
                return 0;
            }
        } else if (strncmp(tok, "shot:", 5) == 0) {
            np = tm_f5_split(tok + 5, part, 3);
            if (np < 2 || !tm_f5_int(part[0], 1, 3600, &iv) || !tm_f5_int(part[1], 1, 9999, &iv2) || (np == 3 && !tm_f5_int(part[2], 1, 3600, &iv))) {
                snprintf(err, errsize, "setup %.40s: shot:<every 1 to 3600>:<limit 1 to 9999>[:<start tick 1 to 3600>]", tok);
                return 0;
            }
        } else if (strcmp(tok, "shot") == 0) {
            snprintf(err, errsize, "setup %.40s: shot:<every>:<limit>[:<start tick>]", tok);
            return 0;
        } else if (strncmp(tok, "ko", 2) == 0 && (tok[2] == 0 || tok[2] == ':')) {
            snprintf(err, errsize, "setup %.40s: ko:<side 1 or 2>:<partners knocked out 0 to 2>", tok);
            return 0;
        } else if (strncmp(tok, "on:", 3) == 0 || strncmp(tok, "p2on:", 5) == 0) {
            if (++nchains > TM_ON_MAX) {
                snprintf(err, errsize, "setup %.40s: at most %d on: / p2on: chains in a job", tok, TM_ON_MAX);
                return 0;
            }
            if (!tm_on_parse(tok, NULL, err, errsize)) {
                return 0;
            }
        } else if (strcmp(tok, "on") == 0 || strcmp(tok, "p2on") == 0) {
            snprintf(err, errsize, "setup %.40s: on:<event>:<delay>:<chain> (p2on: for P2)", tok);
            return 0;
        } else if (strncmp(tok, "set:", 4) == 0 || strncmp(tok, "seton:", 6) == 0) {
            TM_SET sv;
            if (tok[3] == 'o') {
                if (++nchains > TM_ON_MAX) {
                    snprintf(err, errsize, "setup %.40s: at most %d on: / p2on: / seton: chains in a job", tok, TM_ON_MAX);
                    return 0;
                }
            } else if (++nsets > TM_SET_MAX) {
                snprintf(err, errsize, "setup %.40s: at most %d set: tokens in a job", tok, TM_SET_MAX);
                return 0;
            }
            if (!tm_set_parse(tok, &sv, NULL, err, errsize)) {
                return 0;
            }
        } else if (strcmp(tok, "set") == 0 || strcmp(tok, "seton") == 0) {
            snprintf(err, errsize, "setup %.40s: set:<tick>:<item>:<value>[:<len>] or seton:<event>:<delay>:<item>:<value>[:<len>]", tok);
            return 0;
        } else if (strncmp(tok, "rule:", 5) == 0 || strncmp(tok, "tropt:", 6) == 0 || strcmp(tok, "rule") == 0 || strcmp(tok, "tropt") == 0) {
            int idx = 0, val = 0, isrule = tok[0] == 'r';
            if (!tm_rt_parse(tok, &idx, &val, err, errsize)) {
                return 0;
            }
            if (isrule ? rule_seen[idx]++ : tropt_seen[idx]++) {
                snprintf(err, errsize, "setup %.40s: the same %s twice in a job", tok, isrule ? "rule" : "option");
                return 0;
            }
            nrt++;
        }
    }
    if (nrt > 0 && !tm_setup_has(setup, "probe")) {
        snprintf(err, errsize, "setup: rule: / tropt: need the probe token (only a probe pass writes them)");
        return 0;
    }
    if (nsets > 0 && !tm_setup_has(setup, "probe")) {
        snprintf(err, errsize, "setup: set: / seton: need the probe token (only a probe pass reads them)");
        return 0;
    }
    if (nchains > 0 && !tm_setup_has(setup, "probe")) {
        snprintf(err, errsize, "setup: on: / p2on: need the probe token (only a probe pass reads them)");
        return 0;
    }
    return 1;
}

/* The set: / seton: items and values, asked of the patch (MVC2_CS_WATCH_WRITE with check), which owns the table of fields: tm_f5_check
   only knows the token's shape and the patch is not loaded when the jobs are read, so the job's first run asks, before it starts.
   A refusal is the job's err ("setup <token>: unknown field 'p2.nosuchfield'"), the JOBERR line of the run loop; the next job runs. */
static int tm_has_patch_tokens(const char* setup) {
    return strstr(setup, "set") != NULL || strstr(setup, "rule:") != NULL || strstr(setup, "tropt:") != NULL;
}

static void tm_set_check_job(TM_JOB* job) {
    char buf[TM_SETUP];
    char* tok;
    char* save = buf;

    snprintf(buf, sizeof buf, "%s", job->setup);
    while (save != NULL) {
        TM_SET s;
        MVC2_TR_WRITE rq;
        char perr[192];
        tok = save;
        save = strchr(tok, ',');
        if (save != NULL) {
            *save++ = 0;
        }
        if (strncmp(tok, "rule:", 5) == 0 || strncmp(tok, "tropt:", 6) == 0) {
            /* the rule and the option are the patch's tables: side 1 only tests them (MVC2_CS_RULE / MVC2_CS_TROPT) */
            int idx, val, isrule = tok[0] == 'r';
            if (!tm_rt_parse(tok, &idx, &val, perr, sizeof perr)) {
                continue; /* tm_f5_check has refused it already */
            }
            if (g_api == NULL || g_api->set_char_state == NULL ||
                !g_api->set_char_state(1, isrule ? MVC2_CS_RULE : MVC2_CS_TROPT, isrule ? idx : tm_tropt_names[idx].id, val)) {
                snprintf(job->errmsg, sizeof job->errmsg, "setup %.40s: the game has no such %s", tok, isrule ? "value for that rule" : "value for that option");
                job->err = job->errmsg;
                return;
            }
            continue;
        }
        if ((strncmp(tok, "set:", 4) != 0 && strncmp(tok, "seton:", 6) != 0) || !tm_set_parse(tok, &s, NULL, perr, sizeof perr)) {
            continue; /* not one, or tm_f5_check has refused it already */
        }
        memset(&rq, 0, sizeof rq);
        snprintf(rq.item, sizeof rq.item, "%s", s.item);
        snprintf(rq.value, sizeof rq.value, "%s", s.value);
        rq.check = 1;
        if (g_api == NULL || g_api->set_char_state == NULL || !g_api->set_char_state(0, MVC2_CS_WATCH_WRITE, (int)(intptr_t)&rq, 0)) {
            snprintf(job->errmsg, sizeof job->errmsg, "setup %.40s: %.120s", tok, rq.err[0] ? rq.err : "the patch cannot write a field");
            job->err = job->errmsg;
            return;
        }
    }
}

/* A token of the setup field written in the input field: the input language reads it as no input, so the job would run without it (an
   `on:flashend:...` there ran with no DHC). The keys of the setup language, the ones with a colon (a token starts with it) and the
   bare words (a token is it). */
static int tm_is_setup_token(const char* tok) {
    static const char* const keys[] = { "on:", "p2on:", "set:", "seton:", "sweep:", "until:", "untilwin:", "rule:", "tropt:", "type1:", "type2:",
        "pos:", "gap:", "gauge:", "gauge2:", "tail:", "seed:", "shot:", "p2at:", "p2mash:", "dummy:", "cs:", "ko:", "p2:", "vit1:", "vit2:",
        "vit1b:", "vit1c:", "vit2b:", "vit2c:", "fillworks:", "air:", "air_fwd:", "charge_back:", "charge_down:", "control_phase:", "range:" };
    static const char* const words[] = { "probe", "mid", "close_in", "left", "swap", "noheal", "gauge_off", "sweepall", "skip", "non_attack",
        "no_idle", "point_blank", "contact_move", "control_entry" };
    size_t i;
    for (i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        if (strncmp(tok, keys[i], strlen(keys[i])) == 0) {
            return 1;
        }
    }
    for (i = 0; i < sizeof words / sizeof words[0]; i++) {
        if (strcmp(tok, words[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

/* 1 when every `h:` token of a job's input is well formed (tm_hold_parse) and no token is one of the setup field's (tm_is_setup_token);
   else 0 with "input <token>: <the form>" in err, and the job is refused whole, as a malformed setup token refuses it. The other tokens
   of the input language are not checked. */
static int tm_input_check(const char* input, char* err, size_t errsize) {
    char buf[TM_SETUP];
    char* tok;
    char* save = buf;

    snprintf(buf, sizeof buf, "%s", input);
    while (save != NULL) {
        char why[96];
        int digit, frames;
        uint32_t held;
        tok = save;
        save = strchr(tok, ',');
        if (save != NULL) {
            *save++ = 0;
        }
        while (*tok == ' ') {
            tok++;
        }
        if (tm_is_setup_token(tok)) {
            snprintf(err, errsize, "input %.40s: a setup token, it belongs in the setup field (the input field would ignore it)", tok);
            return 0;
        }
        if (strncmp(tok, "h:", 2) == 0 && !tm_hold_parse(tok, 0, &digit, &frames, &held, why, sizeof why)) {
            snprintf(err, errsize, "input %.40s: %s", tok, why);
            return 0;
        }
    }
    return 1;
}

/* ---------------------------------------------------------------- sweeps
   Setup tokens of a probe job (round 6): sweep:<name>:<from>:<to>[:<step>] (at most two; the first is the outer loop), until:<cond>[+<cond>...][:<ticks>],
   untilwin:<from>:<to> and sweepall. The job's input and its other setup tokens hold {<name>}; tm_sweep_job runs one pass for each
   value (each from the run's boot state, tm_job_clean) and tests the until: conditions on every tick (tm_until_tick). The tokens
   are checked when the job file is read: every pass's expansion goes through the checks a job of its own would (tm_f5_check,
   tm_input_check), and what only the patch can judge (the until: items, the set: items) when the job is about to run (tm_sweep_check_job). */

static int tm_job_is_sweep(const TM_JOB* job) {
    return tm_setup_has(job->setup, "sweep:") || tm_setup_has(job->setup, "until:") || tm_setup_has(job->setup, "untilwin:") ||
           tm_setup_has(job->setup, "sweepall");
}

/* one cond `<item><op><value>`; the item is the watch's, up to 31 characters, never holding = ! < > */
static int tm_cond_parse(const char* s, TM_COND* c) {
    const char* op = strpbrk(s, "=!<>");
    const char* val;
    char* end;
    size_t len;

    if (op == NULL || op == s) {
        return 0;
    }
    len = (size_t)(op - s);
    if (len >= sizeof c->item) {
        return 0;
    }
    memcpy(c->item, s, len);
    c->item[len] = 0;
    if (op[0] == '!' && op[1] == '=') {
        c->op = TM_OP_NE;
        val = op + 2;
    } else if (op[0] == '>' && op[1] == '=') {
        c->op = TM_OP_GE;
        val = op + 2;
    } else if (op[0] == '<' && op[1] == '=') {
        c->op = TM_OP_LE;
        val = op + 2;
    } else if (op[0] == '=') {
        c->op = TM_OP_EQ;
        val = op + 1;
    } else if (op[0] == '>') {
        c->op = TM_OP_GT;
        val = op + 1;
    } else if (op[0] == '<') {
        c->op = TM_OP_LT;
        val = op + 1;
    } else {
        return 0; /* a lone ! */
    }
    if (!((*val >= '0' && *val <= '9') || *val == '-' || *val == '.')) {
        return 0; /* a number: no sign but -, no inf, no nan */
    }
    c->value = strtod(val, &end);
    return *end == 0;
}

/* the text after `until:` into the sweep's conditions and ticks: the ticks are a last `:<digits>`, the conditions are cut at a `+` that
   comes after an operator (before it, a `+` is the one of a raw read `p1a.w+34a:2`) */
static int tm_until_parse(const char* text, TM_SWEEP* sw) {
    char buf[256];
    char* colon;
    char* p;
    char* start;
    int seen_op = 0;

    if (strlen(text) >= sizeof buf) {
        return 0;
    }
    snprintf(buf, sizeof buf, "%s", text);
    sw->ticks = 1;
    colon = strrchr(buf, ':');
    if (colon != NULL && colon[1] != 0 && strspn(colon + 1, "0123456789") == strlen(colon + 1)) {
        long t = strtol(colon + 1, NULL, 10);
        if (strlen(colon + 1) > 4 || t < 1 || t > 3600) {
            return 0;
        }
        sw->ticks = (int)t;
        *colon = 0;
    }
    sw->ncond = 0;
    for (p = start = buf;; p++) {
        if (*p == '=' || *p == '<' || *p == '>' || *p == '!') {
            seen_op = 1;
        }
        if ((*p == '+' && seen_op) || *p == 0) {
            int last = *p == 0;
            *p = 0;
            if (sw->ncond >= TM_COND_MAX || !tm_cond_parse(start, &sw->cond[sw->ncond])) {
                return 0;
            }
            sw->ncond++;
            if (last) {
                break;
            }
            start = p + 1;
            seen_op = 0;
        }
    }
    return 1;
}

static int tm_sweep_name_ok(const char* s) {
    size_t n = strlen(s), i;
    if (n < 1 || n >= TM_SWEEP_NAME) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        if (!isalnum((unsigned char)s[i]) && s[i] != '_') {
            return 0;
        }
    }
    return 1;
}

/* the sweep tokens of a setup into sw; 1 when they are well formed and complete, else 0 with the reason in err */
static int tm_sweep_parse(const char* setup, TM_SWEEP* sw, char* err, size_t errsize) {
    char buf[TM_SETUP];
    char* tok;
    char* save = buf;
    int seen_until = 0, seen_win = 0, i;

    memset(sw, 0, sizeof *sw);
    snprintf(buf, sizeof buf, "%s", setup);
    while (save != NULL) {
        char part[4][24];
        long a = 0, b = 0, st = 1;
        tok = save;
        save = strchr(tok, ',');
        if (save != NULL) {
            *save++ = 0;
        }
        if (strncmp(tok, "sweep:", 6) == 0) {
            int np = tm_f5_split(tok + 6, part, 4);
            if (np < 3 || !tm_sweep_name_ok(part[0]) || !tm_f5_int(part[1], -100000, 100000, &a) || !tm_f5_int(part[2], -100000, 100000, &b) ||
                (np == 4 && !tm_f5_int(part[3], 1, 100000, &st)) || a > b) {
                snprintf(err, errsize, "setup %.40s: sweep:<name>:<from>:<to>[:<step>], whole numbers, from at most to, step at least 1", tok);
                return 0;
            }
            if (sw->n >= TM_SWEEP_NAMES) {
                snprintf(err, errsize, "setup %.40s: at most %d sweep: tokens in a job", tok, TM_SWEEP_NAMES);
                return 0;
            }
            for (i = 0; i < sw->n; i++) {
                if (strcmp(sw->name[i], part[0]) == 0) {
                    snprintf(err, errsize, "setup %.40s: the name %.16s is swept twice", tok, part[0]);
                    return 0;
                }
            }
            snprintf(sw->name[sw->n], sizeof sw->name[sw->n], "%s", part[0]);
            sw->from[sw->n] = a;
            sw->to[sw->n] = b;
            sw->step[sw->n] = np == 4 ? st : 1;
            sw->count[sw->n] = (b - a) / sw->step[sw->n] + 1;
            sw->n++;
        } else if (strncmp(tok, "until:", 6) == 0) {
            if (seen_until || !tm_until_parse(tok + 6, sw)) {
                snprintf(err, errsize, seen_until ? "setup %.40s: one until: in a job (join conditions with +)"
                                                  : "setup %.40s: until:<item><op><value>[+<item><op><value>...][:<ticks 1 to 3600>], op = != >= <= > <",
                         tok);
                return 0;
            }
            seen_until = 1;
        } else if (strncmp(tok, "untilwin:", 9) == 0) {
            int np = tm_f5_split(tok + 9, part, 2);
            if (seen_win || np != 2 || !tm_f5_int(part[0], 1, 99999, &a) || !tm_f5_int(part[1], 1, 99999, &b) || a > b) {
                snprintf(err, errsize, "setup %.40s: untilwin:<first tick>:<last tick> (once, 1 to 99999, first at most last)", tok);
                return 0;
            }
            seen_win = 1;
            sw->win_from = (int)a;
            sw->win_to = (int)b;
        } else if (strcmp(tok, "sweepall") == 0) {
            sw->all = 1;
        } else if (strcmp(tok, "sweep") == 0 || strcmp(tok, "until") == 0 || strcmp(tok, "untilwin") == 0) {
            snprintf(err, errsize, "setup %.40s: sweep:<name>:<from>:<to>[:<step>], until:<cond>[:<ticks>], untilwin:<from>:<to>", tok);
            return 0;
        }
    }
    if (sw->n == 0) {
        snprintf(err, errsize, "setup: until: / untilwin: / sweepall need a sweep: token");
        return 0;
    }
    if (!seen_until) {
        snprintf(err, errsize, "setup: sweep: needs until:<cond> (the pass that wins is the one it finds)");
        return 0;
    }
    if (!tm_setup_has(setup, "probe")) {
        snprintf(err, errsize, "setup: sweep: needs the probe token (only a probe pass reads until:)");
        return 0;
    }
    sw->passes = sw->count[0] * (sw->n == 2 ? sw->count[1] : 1);
    if (sw->passes > TM_SWEEP_PASSES) {
        snprintf(err, errsize, "setup: the sweep is %ld passes, at most %d", sw->passes, TM_SWEEP_PASSES);
        return 0;
    }
    return 1;
}

/* the values of pass p (0 to passes - 1): the first name is the outer loop */
static void tm_sweep_values(const TM_SWEEP* sw, long p, long v[TM_SWEEP_NAMES]) {
    long i0 = sw->n == 2 ? p / sw->count[1] : p;
    long i1 = sw->n == 2 ? p % sw->count[1] : 0;

    v[0] = sw->from[0] + i0 * sw->step[0];
    v[1] = sw->n == 2 ? sw->from[1] + i1 * sw->step[1] : 0;
}

/* "S=5" or "S=5 T=8" */
static void tm_sweep_text(const TM_SWEEP* sw, const long v[TM_SWEEP_NAMES], char sep, char* dst, size_t cap) {
    int i;
    size_t n = 0;

    dst[0] = 0;
    for (i = 0; i < sw->n && n + 1 < cap; i++) {
        if (i > 0) {
            dst[n++] = sep;
            dst[n] = 0;
        }
        n += (size_t)snprintf(dst + n, cap - n, "%s=%ld", sw->name[i], v[i]);
        if (n >= cap) {
            n = cap - 1;
        }
    }
}

/* src with each {name} written out as the pass's value into dst; `used` marks the names it met. 0 with the reason in why when a
   brace is not a {sweep name} or the result does not fit */
static int tm_sweep_subst(const char* src, const TM_SWEEP* sw, const long v[TM_SWEEP_NAMES], char* dst, size_t cap, int used[TM_SWEEP_NAMES],
                          char* why, size_t whysize) {
    size_t n = 0;

    while (*src != 0) {
        if (*src == '{') {
            const char* e = strchr(src, '}');
            char name[TM_SWEEP_NAME];
            char num[24];
            size_t len = e != NULL ? (size_t)(e - src - 1) : 0;
            int i, found = -1;

            if (e == NULL || len < 1 || len >= TM_SWEEP_NAME) {
                snprintf(why, whysize, "a '{' that is not {<name>}");
                return 0;
            }
            memcpy(name, src + 1, len);
            name[len] = 0;
            for (i = 0; i < sw->n; i++) {
                if (strcmp(sw->name[i], name) == 0) {
                    found = i;
                }
            }
            if (found < 0) {
                snprintf(why, whysize, "{%s} is not a name of a sweep: token", name);
                return 0;
            }
            used[found] = 1;
            snprintf(num, sizeof num, "%ld", v[found]);
            if (n + strlen(num) + 1 > cap) {
                snprintf(why, whysize, "too long once the values are written in");
                return 0;
            }
            memcpy(dst + n, num, strlen(num));
            n += strlen(num);
            src = e + 1;
        } else if (*src == '}') {
            snprintf(why, whysize, "a '}' without its '{'");
            return 0;
        } else {
            if (n + 2 > cap) {
                snprintf(why, whysize, "too long once the values are written in");
                return 0;
            }
            dst[n++] = *src++;
        }
    }
    dst[n] = 0;
    return 1;
}

/* The job of one pass: the job with its id `<id>@<name>=<v>[,<name2>=<v2>]`, the sweep tokens (sweep: until: untilwin: sweepall) taken
   out of its setup and every {name} of the input and the setup written out. 0 with the reason in why when it cannot be made. */
static int tm_sweep_expand(const TM_JOB* base, const TM_SWEEP* sw, const long v[TM_SWEEP_NAMES], int used[TM_SWEEP_NAMES], TM_JOB* out, char* why,
                           size_t whysize) {
    char tmp[TM_SETUP];
    char vals[96];
    char* tok;
    char* save = tmp;
    size_t n = 0;

    *out = *base;
    out->err = NULL;
    out->errmsg[0] = 0;
    tm_sweep_text(sw, v, ',', vals, sizeof vals);
    if ((size_t)snprintf(out->move_id, sizeof out->move_id, "%s@%s", base->move_id, vals) >= sizeof out->move_id) {
        snprintf(why, whysize, "the job id is too long with the pass's values after it");
        return 0;
    }
    snprintf(tmp, sizeof tmp, "%s", base->setup);
    while (save != NULL) {
        tok = save;
        save = strchr(tok, ',');
        if (save != NULL) {
            *save++ = 0;
        }
        if (strncmp(tok, "sweep:", 6) == 0 || strncmp(tok, "until:", 6) == 0 || strncmp(tok, "untilwin:", 9) == 0 || strcmp(tok, "sweepall") == 0 ||
            *tok == 0) {
            continue;
        }
        n += (size_t)snprintf(out->setup + n, sizeof out->setup - n, "%s%s", n ? "," : "", tok);
        if (n >= sizeof out->setup) {
            snprintf(why, whysize, "the setup is too long");
            return 0;
        }
    }
    out->setup[n] = 0;
    snprintf(tmp, sizeof tmp, "%s", out->setup);
    return tm_sweep_subst(tmp, sw, v, out->setup, sizeof out->setup, used, why, whysize) &&
           tm_sweep_subst(base->input, sw, v, out->input, sizeof out->input, used, why, whysize);
}

/* the checks of the job file's reading, for a job that holds a sweep: the tokens, then every pass as a job of its own, then every name used.
   The reason is in job->errmsg; 1 when the job is good */
static int tm_sweep_validate(TM_JOB* job) {
    TM_SWEEP sw;
    TM_JOB pj;
    char why[160];
    long p, v[TM_SWEEP_NAMES];
    int used[TM_SWEEP_NAMES] = { 0, 0 }, i;

    if (strchr(job->move_id, '{') != NULL) {
        snprintf(job->errmsg, sizeof job->errmsg, "the job id has a '{': a sweep writes its values after the id, not into it");
        return 0;
    }
    if (!tm_sweep_parse(job->setup, &sw, job->errmsg, sizeof job->errmsg)) {
        return 0;
    }
    for (p = 0; p < sw.passes; p++) {
        char vt[96];
        tm_sweep_values(&sw, p, v);
        tm_sweep_text(&sw, v, ' ', vt, sizeof vt);
        if (!tm_sweep_expand(job, &sw, v, used, &pj, why, sizeof why) || !tm_f5_check(pj.setup, why, sizeof why) ||
            !tm_input_check(pj.input, why, sizeof why)) {
            snprintf(job->errmsg, sizeof job->errmsg, "sweep pass %.50s: %.110s", vt, why);
            return 0;
        }
    }
    for (i = 0; i < sw.n; i++) {
        if (!used[i]) {
            snprintf(job->errmsg, sizeof job->errmsg, "setup: the sweep name %.16s is not used as {%.16s} in the input or the setup", sw.name[i], sw.name[i]);
            return 0;
        }
    }
    return 1;
}

/* What only the patch can judge, when the job's character is booted: the until: items (MVC2_CS_WATCH_READ) and the set: / seton: items
   and values of every pass. A refusal is the job's err. */
static void tm_sweep_check_job(TM_JOB* job) {
    TM_SWEEP sw;
    TM_JOB pj;
    char why[160];
    long p, v[TM_SWEEP_NAMES];
    int used[TM_SWEEP_NAMES] = { 0, 0 }, ci;

    if (!tm_sweep_parse(job->setup, &sw, job->errmsg, sizeof job->errmsg)) {
        job->err = job->errmsg;
        return;
    }
    for (ci = 0; ci < sw.ncond; ci++) {
        MVC2_TR_READ rq;
        int a, b = 0;
        memset(&rq, 0, sizeof rq);
        snprintf(rq.item, sizeof rq.item, "%s", sw.cond[ci].item);
        a = (int)(intptr_t)&rq;
        if (g_api == NULL || g_api->get_char_state == NULL || !g_api->get_char_state(0, MVC2_CS_WATCH_READ, &a, &b)) {
            snprintf(job->errmsg, sizeof job->errmsg, "setup until:%.40s: %.100s", sw.cond[ci].item, rq.err[0] ? rq.err : "the patch cannot read a field");
            job->err = job->errmsg;
            return;
        }
    }
    for (p = 0; p < sw.passes; p++) {
        tm_sweep_values(&sw, p, v);
        if (!tm_has_patch_tokens(job->setup) || !tm_sweep_expand(job, &sw, v, used, &pj, why, sizeof why)) {
            break;
        }
        tm_set_check_job(&pj);
        if (pj.err != NULL) {
            char vt[96];
            tm_sweep_text(&sw, v, ' ', vt, sizeof vt);
            snprintf(job->errmsg, sizeof job->errmsg, "sweep pass %.50s: %.110s", vt, pj.err);
            job->err = job->errmsg;
            return;
        }
    }
}

/* The job file's lines are tab-separated. A field that does not fit its buffer (the move id TM_ID_FIELD, the input and the setup
   TM_FIELD) or a line longer than TM_LINE is never cut: the job is kept with its `err` set, training_measure_run_cli prints
   "JOBERR <id> field too long" (or "line too long") for it in the results file and does not run it. A cut field used to run
   as if it were the whole one (round 2's 16 presses that stopped after 7). */
static int tm_parse_jobs(const char* path, TM_JOB** out_jobs, int* out_n) {
    FILE* f = fopen(path, "rb");
    char line[TM_LINE];
    TM_JOB* jobs = NULL;
    int n = 0, cap = 0, cur = -1, first = 1;

    if (f == NULL) {
        return 0;
    }
    while (fgets(line, sizeof line, f) != NULL) {
        char* fld[8];
        int nf = 0, too_long = 0;
        char* p = line;
        size_t len = strlen(line);
        if (len + 1 == sizeof line && line[len - 1] != '\n') {
            /* the line fills the buffer and goes on: drop the rest of it (up to its newline), the job it belongs to is refused */
            int c;
            too_long = 1;
            while ((c = fgetc(f)) != EOF && c != '\n') {
            }
        }
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = 0;
        }
        if (first) {
            first = 0;
            if (strcmp(line, "MVC2MJOB 1") != 0) {
                fclose(f);
                return 0;
            }
            continue;
        }
        fld[nf++] = p;
        while (nf < 8 && (p = strchr(p, '\t')) != NULL) {
            *p++ = 0;
            fld[nf++] = p;
        }
        if (strcmp(fld[0], "CHAR") == 0 && nf >= 2) {
            cur = (int)strtol(fld[1], NULL, 16);
        } else if (strcmp(fld[0], "JOB") == 0 && (nf >= 6 || (too_long && nf >= 2)) && cur >= 0) {
            TM_JOB* j;
            if (n == cap) {
                cap = cap ? cap * 2 : 256;
                jobs = (TM_JOB*)realloc(jobs, (size_t)cap * sizeof *jobs);
                if (jobs == NULL) {
                    fclose(f);
                    return 0;
                }
            }
            j = &jobs[n++];
            memset(j, 0, sizeof *j);
            j->char_id = cur;
            snprintf(j->move_id, sizeof j->move_id, "%s", fld[1]);
            if (nf >= 6) { /* a line cut by the buffer may end before its sixth field */
                snprintf(j->sec, sizeof j->sec, "%s", fld[2]);
                snprintf(j->input, sizeof j->input, "%s", fld[3]);
                snprintf(j->guard, sizeof j->guard, "%s", fld[4]);
                snprintf(j->setup, sizeof j->setup, "%s", fld[5]);
            }
            if (too_long) {
                j->err = "line too long";
            } else if (strlen(fld[1]) >= sizeof j->move_id || (nf >= 6 && (strlen(fld[3]) >= sizeof j->input || strlen(fld[5]) >= TM_FIELD))) {
                /* the setup has TM_SETUP_EXTRA more room for the tokens the harness adds to it, but the file's own does not use it */
                j->err = "field too long";
            }
        }
    }
    fclose(f);
    {
        int ji;
        for (ji = 0; ji < n; ji++) {
            /* set here, not while reading: the array moves when it grows, and err points into the job's own errmsg */
            if (jobs[ji].err != NULL) {
                continue;
            }
            if (tm_job_is_sweep(&jobs[ji])) {
                /* each pass is checked as the job it will be (tm_sweep_validate) */
                if (!tm_sweep_validate(&jobs[ji])) {
                    jobs[ji].err = jobs[ji].errmsg;
                }
                continue;
            }
            if (strchr(jobs[ji].input, '{') != NULL || strchr(jobs[ji].setup, '{') != NULL) {
                snprintf(jobs[ji].errmsg, sizeof jobs[ji].errmsg, "a '{' in the input or the setup of a job with no sweep: token ({<name>} is a sweep's value)");
                jobs[ji].err = jobs[ji].errmsg;
                continue;
            }
            if (!tm_f5_check(jobs[ji].setup, jobs[ji].errmsg, sizeof jobs[ji].errmsg)) {
                jobs[ji].err = jobs[ji].errmsg;
            } else if (!tm_input_check(jobs[ji].input, jobs[ji].errmsg, sizeof jobs[ji].errmsg)) {
                jobs[ji].err = jobs[ji].errmsg;
            }
        }
    }
    *out_jobs = jobs;
    *out_n = n;
    return 1;
}

static void tm_write_result(FILE* out, const TM_JOB* job, const TM_RESULT* r) {
    char st[12] = "-", act[12] = "-", hits[12] = "-", rec[12] = "-";
    if (strcmp(r->status, "OK") == 0) {
        if (r->st >= 0) {
            snprintf(st, sizeof st, "%d", r->st);
            snprintf(act, sizeof act, "%d", r->act);
            snprintf(hits, sizeof hits, "%d", r->hits);
        }
        snprintf(rec, sizeof rec, "%d", r->rec);
    }
    /* the twelfth and thirteenth fields, the outcomes against an airborne P2 and a P2 lying down, are empty where they were not
       tried: a reader of the first eleven is not disturbed, and a file written before they existed reads as "not tried" */
    fprintf(out, "RES\t%02x\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n", job->char_id, job->move_id, r->status, st, act,
            hits, rec, r->hit, r->blk, r->note, r->air, r->down);


    fflush(out);
}

/* a SWEEP line: in the results file, and in the trace when there is one */
static void tm_sweep_say(const char* fmt, ...) {
    char line[320];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (g_out_f != NULL) {
        fprintf(g_out_f, "%s\n", line);
        fflush(g_out_f);
    }
    if (g_trace_want) {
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
    g_until_sw = &sw;
    for (p = 0; p < sw.passes; p++) {
        tm_sweep_values(&sw, p, v);
        tm_sweep_text(&sw, v, ' ', vt, sizeof vt);
        if (!tm_sweep_expand(job, &sw, v, used, &pj, why, sizeof why)) {
            tm_sweep_say("JOBERR %s sweep pass %s: %s", job->move_id, vt, why);
            continue;
        }
        g_sweep_quiet = 1;
        tm_measure_job(&pj, res);
        g_sweep_quiet = 0;
        if (g_until_win_k > 0) {
            tm_sweep_say("SWEEP %s %s win k=%d", job->move_id, vt, g_until_win_k);
        } else {
            tm_sweep_say("SWEEP %s %s miss", job->move_id, vt);
        }
        if (sw.all) {
            tm_write_result(g_out_f, &pj, res);
        }
        if (g_until_win_k > 0 && win_p < 0) {
            win_p = (int)p;
            win_k = g_until_win_k;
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
        g_until_sw = NULL;
        return;
    }
    tm_sweep_text(&sw, win_v, ' ', vt, sizeof vt);
    tm_sweep_say("SWEEP %s first_win %s", job->move_id, vt);
    tm_sweep_expand(job, &sw, win_v, used, shown, why, sizeof why);
    tm_measure_job(shown, res); /* the replay: not quiet, so the trace and the job's shots */
    if (g_until_win_k != win_k || strcmp(res->status, win_status) != 0) {
        tm_sweep_say("SWEEP %s replay_differs search k=%d %s, replay k=%d %s", job->move_id, win_k, win_status, g_until_win_k, res->status);
    }
    g_until_sw = NULL;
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
    fputs("MVC2MRES 1\n", out);
    g_out_f = out;
    g_watch_spec = getenv("MVC2_MEASURE_WATCH");
    g_watch_errs_done = 0;
    g_watch_on = 0;
    g_ef_spec = getenv("MVC2_MEASURE_EF");
    g_ef_errs_done = 0;
    g_ef_on = 0;
    g_wf_poll = getenv("MVC2_WORK_TRACE") != NULL && getenv("MVC2_WORK_TRACE")[0] != '0';
    training_dummy_set_persist(0);
    tm_shot_init();
    {
        const char* tv = getenv("MVC2_MEASURE_TRACE");
        g_trace_want = tv != NULL;
        g_trace_jobs = getenv("MVC2_MEASURE_JOB");
        if (tv != NULL && tv[0] != 0 && strcmp(tv, "1") != 0) {
            g_trace_f = fopen(tv, "ab");
        }
    }

    for (i = 0; i < n;) {
        int cid = jobs[i].char_id, j = i;
        int p1_team[3], p2_team[3] = { 0x00, 0x05, 0x27 };
        int p1_type[3] = { 0, 0, 0 }, p2_type[3] = { 0, 0, 0 }; /* the assist types picked: 0 alpha, 1 beta, 2 gamma */
        int on_grid = training_grid_find(cid, NULL, NULL);
        const char* p2v = getenv("MVC2_MEASURE_P2"); /* P2's team as three hex ids, "03,05,27": a mirror match */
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
        g_boot_ok = 0;
        if (on_grid) {
            p1_team[0] = cid;
            p1_team[1] = cid == 0x00 ? 0x05 : 0x00;
            p1_team[2] = cid == 0x27 ? 0x06 : 0x27;
            {
                const char* p1v = getenv("MVC2_MEASURE_P1_PARTNERS"); /* P1's two partners as hex ids, "39,1b": the assists A1 and A2 call */
                unsigned a, b;
                if (p1v != NULL && sscanf(p1v, "%x,%x", &a, &b) == 2) {
                    p1_team[1] = (int)a;
                    p1_team[2] = (int)b;
                }
            }
            tm_boot(p1_team, p2_team, p1_type, p2_type);
            host_log("MEASURE_MOVELIST boot char=%02x ok=%d", cid, g_boot_ok);
            fprintf(stderr, "boot %02x ok=%d\n", cid, g_boot_ok);
            fflush(stderr);
        }
        for (; i < j; i++) {
            TM_RESULT res;
            TM_JOB pass_job;                /* a sweep's winning pass: the job whose row is written */
            const TM_JOB* shown = &jobs[i];
            if (jobs[i].err == NULL && on_grid && g_boot_ok && tm_job_is_sweep(&jobs[i])) {
                tm_sweep_check_job(&jobs[i]); /* the until: items and the passes' set: items are the patch's to judge */
            } else if (jobs[i].err == NULL && on_grid && g_boot_ok && tm_has_patch_tokens(jobs[i].setup)) {
                tm_set_check_job(&jobs[i]); /* the items of set: / seton: and the rules of rule: / tropt: are the patch's to judge */
            }
            if (jobs[i].err != NULL) {
                /* a job whose line did not fit (tm_parse_jobs) is not run: a cut input or setup would measure something else */
                fprintf(out, "JOBERR %s %s\n", jobs[i].move_id, jobs[i].err);
                tm_log_fail(jobs[i].move_id, jobs[i].err);
                memset(&res, 0, sizeof res);
                res.status = "SKIP";
                strcpy(res.hit, "-");
                strcpy(res.blk, "-");
                snprintf(res.note, sizeof res.note, "job_error");
                fail++;
            } else if (!on_grid || !g_boot_ok) {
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
    g_out_f = NULL;
    if (g_clean != NULL) {
        savestate_free(g_clean);
        g_clean = NULL;
    }
    free(jobs);
    if (g_trace_f != NULL) {
        fclose(g_trace_f);
        g_trace_f = NULL;
    }
    if (g_api != NULL && g_api->set_turbo_bypass != NULL) {
        g_api->set_turbo_bypass(0);
    }
    host_log("MEASURE_MOVELIST PASS chars=%d jobs=%d ok=%d skip=%d fail=%d", chars, n, ok, skip, fail);
    fprintf(stderr, "MEASURE_MOVELIST PASS chars=%d jobs=%d ok=%d skip=%d fail=%d\n", chars, n, ok, skip, fail);
    return 0;
}
