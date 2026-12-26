/*
 * training_measure_setup.c  The setup tokens of a job: what the harness does before the job's input
 *
 * tm_reset_and_setup resets the fight and reads the job's setup (training_measure_fmt.h names the tokens): the placement
 * (mid, left, swap, range:, gap:), the form, the gauge, the jump and the charge, the opponent's pad, the prelude (pre:).
 * tm_setup_has and tm_setup_int are how the harness asks a setup for a token. Split out of training_measure.c (the state is
 * TM_CTX, training_measure_int.h).
 */

#include <ctype.h>
#include <limits.h>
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
#include "training_measure_fmt.h"
#include "training_measure_int.h"
#include "training_persist.h"

extern void sdl_audio_notify_rollback(void);

/* ------------------------------------------------------------------ setup */

/* A setup token, whole: a key that ends in ':' (air:, gauge:) is a prefix of its token and its value follows it, any other key
   must be followed by the end of the setup or a ',' (so `no_idle` does not match a future `no_idle_hit`). */
int tm_setup_has(const char* setup, const char* key) {
    size_t n = strlen(key);
    const char* p;
    for (p = strstr(setup, key); p != NULL; p = strstr(p + 1, key)) {
        if ((p == setup || p[-1] == ',') && (key[n - 1] == ':' || p[n] == '\0' || p[n] == ',')) {
            return 1;
        }
    }
    return 0;
}

int tm_setup_int(const char* setup, const char* key, int dflt) {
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

int tm_range_tag(const char* setup) {
    const char* p = strstr(setup, TM_TOK_RANGE);
    if (p == NULL || (p != setup && p[-1] != ',')) {
        return TM_RANGE_NONE;
    }
    if (strncmp(p + sizeof TM_TOK_RANGE - 1, TM_RANGE_WORD_NEAR, sizeof TM_RANGE_WORD_NEAR - 1) == 0) {
        return TM_RANGE_NEAR;
    }
    if (strncmp(p + sizeof TM_TOK_RANGE - 1, TM_RANGE_WORD_FAR, sizeof TM_RANGE_WORD_FAR - 1) == 0) {
        return TM_RANGE_FAR;
    }
    return TM_RANGE_NONE;
}

/* The animation (anim_no) a job's range tag must produce, as tools/move_editor/frame_data.range_normal_variants lists it: the
   normal's group 7..12 (5P 7, 5K 8, 2P 9, 2K 10, j.P 11, j.K 12) and level 0..2 (L, M, H) give near = level and far = level + 3
   (stand / crouch) or + 6 (jump). -1 = no tag or an input that is not a plain normal. */
int tm_range_expect(const TM_JOB* job) {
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
    const char* p = strstr(setup, TM_TOK_PRE);
    char input[TM_SETUP];
    char wait[24];
    const char* bar;
    const char* end;
    size_t n, i;
    int frames;

    if (p == NULL || (p != setup && p[-1] != ',')) {
        return;
    }
    p += sizeof TM_TOK_PRE - 1;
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
    if (strcmp(wait, TM_PRE_WAIT_ACT) == 0) {
        int was_busy = 0;
        for (frames = 0; frames < 90 && g_tm.have_snap; frames++) {
            const MVC2_TR_FIGHTER* p1 = &g_tm.snap.fighters[g_tm.p1_wn];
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
        { TM_FORM_DARK, "421+LK", 3 },
    };
    const char* p = strstr(setup, TM_TOK_FORM);
    size_t i, n;
    int f;

    if (p == NULL || (p != setup && p[-1] != ',')) {
        return;
    }
    p += sizeof TM_TOK_FORM - 1;
    n = strcspn(p, ",");
    for (i = 0; i < sizeof forms / sizeof forms[0]; i++) {
        if (strlen(forms[i].id) == n && strncmp(p, forms[i].id, n) == 0) {
            char pre[48];
            for (f = 0; f < 240 && g_tm.snap.sides[0].gauge_level < forms[i].gauge; f++) {
                tm_tick(0u);
            }
            snprintf(pre, sizeof pre, TM_TOK_PRE "%s|" TM_PRE_WAIT_ACT, forms[i].enter);
            tm_prelude(pre);
            return;
        }
    }
}

/* Walks P1 backwards until the gap to P2 reaches `goal` stage units, then lets the walk end. */
static void tm_range_walk_back(float goal) {
    int f;
    for (f = 0; f < 90 && g_tm.have_snap; f++) {
        float gap = g_tm.snap.fighters[g_tm.p1_wn].x - g_tm.snap.fighters[g_tm.p2_wn].x;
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
    for (f = 0; f < 120 && g_tm.have_snap; f++) {
        float gap = g_tm.snap.fighters[g_tm.p1_wn].x - g_tm.snap.fighters[g_tm.p2_wn].x;
        if (gap < 0.0f) {
            gap = -gap;
        }
        if (gap >= goal && gap < goal + 1.0f) {
            break;
        }
        if (gap > goal) {
            tm_tick(tm_dir_bits(6));
            if (g_tm.have_snap) {
                float g2 = g_tm.snap.fighters[g_tm.p1_wn].x - g_tm.snap.fighters[g_tm.p2_wn].x;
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

/* Walks P1 backwards until the gap to P2 reaches `goal` stage units, or stops growing (the walk is held up), then lets the walk end. */
static void tm_walk_apart(float goal) {
    float prev = -1.0f;
    int f, still = 0;
    for (f = 0; f < 200 && g_tm.have_snap; f++) {
        float gap = g_tm.snap.fighters[g_tm.p1_wn].x - g_tm.snap.fighters[g_tm.p2_wn].x;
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

static void tm_auto_gauge(int on) {
    unsigned char sb[256];
    int slen;
    if (on == g_tm.auto_gauge || g_tm.api->get_settings == NULL) {
        return;
    }
    slen = g_tm.api->get_settings(sb, (int)sizeof sb);
    if (slen >= MVC2_TR_BLOB_MIN && sb[0] == MVC2_TR_BLOB_VERSION) {
        sb[training_persist_gauge_index(g_tm.api, slen)] = (unsigned char)(on != 0);
        g_tm.api->set_settings(sb, slen);
        g_tm.auto_gauge = on != 0;
    }
}

void tm_resets_drop(void) {
    int i;
    for (i = 0; i < TM_RESETS; i++) {
        savestate_free(g_tm.resets[i].st);
    }
    memset(g_tm.resets, 0, sizeof g_tm.resets);
}

/* the reset as the game does it: some 330 to 400 frames of the round's restart */
static void tm_reset_run(int place, int swap, int gauge) {
    tm_auto_gauge(gauge);
    g_tm.api->request_reset(place, swap);
    g_tm.f_reset += (unsigned long)training_run_pending_reset();
}

/* The reset of a pass. The restart is most of a measurement's frames and always ends in the same few states, so each is run once:
   the first reset of a kind loads the state kept at the boot (g_tm.clean), runs the restart and keeps the state it leaves; the later
   ones load that. The kind (the key) is everything that reaches the game before the restart and decides what it leaves: the
   placement, the swap, the auto gauge, and whether the turbo bypass is on, as it is after any tick (the first pass of a job, off, goes
   on from the boot's random numbers and frame counter; the later ones start from the reseeded ones, training_host_frame in
   src/dc/training_api.c). What the port does around the game (the dummy's options, the pads) is not in the state. With
   MVC2_MEASURE_FULL_RESET, with no state of the boot, or when a load fails, the restart runs from where the game is. */
static void tm_reset_fight(int place, int swap, int gauge) {
    TM_RESET* r = NULL;
    TM_RESET* old = &g_tm.resets[0];
    const char* way = "full";
    int turbo = g_tm.turbo, i;

    if (!g_tm.reset_full && g_tm.clean != NULL) {
        for (i = 0; i < TM_RESETS; i++) {
            TM_RESET* e = &g_tm.resets[i];
            if (e->st != NULL && e->place == place && e->swap == swap && e->gauge == gauge && e->turbo == turbo) {
                r = e;
            }
            if (e->used < old->used) {
                old = e;
            }
        }
        if (r != NULL && savestate_load(r->st)) {
            g_tm.auto_gauge = r->auto_gauge;
            r->used = ++g_tm.reset_clock;
            tm_traces_arm(0);
            sdl_audio_notify_rollback(); /* as training_run_pending_reset ends */
            training_dummy_reset_runtime(0);
            way = "cached";
        } else if (savestate_load(g_tm.clean)) {
            size_t pages = savestate_pool_bytes();
            if (r == NULL) {
                r = old;
            }
            g_tm.auto_gauge = 1; /* as the boot left it */
            if (turbo && g_tm.api->set_turbo_bypass != NULL) {
                g_tm.api->set_turbo_bypass(1);
            }
            tm_traces_arm(1);
            tm_reset_run(place, swap, gauge);
            if (r->st == NULL) {
                r->st = savestate_alloc();
            }
            if (r->st != NULL && g_tm.api->state() == MVC2_TRAINING_FIGHT && savestate_save(r->st)) {
                r->place = place;
                r->swap = swap;
                r->gauge = gauge;
                r->turbo = turbo;
                r->auto_gauge = g_tm.auto_gauge;
                r->used = ++g_tm.reset_clock;
                way = "filled";
                host_log("MEASURE_MOVELIST reset kept place=%d swap=%d gauge=%d turbo=%d: %lu KB of pages more, %lu KB in all", place, swap, gauge, turbo,
                         (unsigned long)((savestate_pool_bytes() - pages) / 1024u), (unsigned long)(savestate_pool_bytes() / 1024u));
            } else {
                savestate_free(r->st); /* not kept: the next reset of this kind runs the restart again */
                memset(r, 0, sizeof *r);
                host_log("MEASURE_MOVELIST reset not kept place=%d swap=%d gauge=%d turbo=%d", place, swap, gauge, turbo);
            }
        } else {
            tm_reset_run(place, swap, gauge);
        }
    } else {
        tm_reset_run(place, swap, gauge);
    }
    if (way[0] == 'c') {
        g_tm.n_cached++;
    } else if (way[1] == 'i') {
        g_tm.n_filled++;
    } else {
        g_tm.n_full++;
    }
    if (g_tm.trace) {
        fprintf(tm_trace_out(), "RESET key=place:%d,swap:%d,gauge:%d,turbo:%d %s\n", place, swap, gauge, turbo, way);
    }
}

int tm_reset_and_setup(const TM_JOB* job, int far) {
    const char* setup = job->setup;
    int range = tm_range_tag(setup);
    /* the whiff pass (far) puts P2 out of reach at the center, which is a far gap: a near job keeps the wall placement and backs
       off to the edge of the near range instead */
    int place = ((far && range != TM_RANGE_NEAR) || tm_setup_has(setup, TM_TOK_MID)) ? MVC2_TRAINING_PLACE_CENTER :
                tm_setup_has(setup, TM_TOK_LEFT) ? MVC2_TRAINING_PLACE_LEFT : MVC2_TRAINING_PLACE_RIGHT;
    int f, n;

    g_tm.dash_at = 0;
    g_tm.dash_cnt = 0;
    g_tm.dash_wait = 0;
    g_tm.dash_gap = 0;
    g_tm.p2_bits = 0u;
    g_tm.hover_held = 0;
    g_tm.hover_done = 0;
    g_tm.lie_held = 0;
    g_tm.lie_done = 0;
    /* swap: the two change places, so at a wall P1 is the one with his back to it */
    tm_reset_fight(place, tm_setup_has(setup, TM_TOK_SWAP), !tm_setup_has(setup, TM_TOK_GAUGE_OFF));
    memset(&g_tm.tr, 0, sizeof g_tm.tr);
    for (f = 0; f < 10; f++) {
        tm_tick(0u);
    }
    if (g_tm.api->state() != MVC2_TRAINING_FIGHT || !g_tm.have_snap) {
        /* A pass that knocked out the last fighter (ko: with a hit that kills, with noheal) ends the round, and the game's round end
           steps go on from there (src/s_play.c play_end, then the select); the reset above brings the fight back from the end
           steps (dc_training_round_over, src/dc/training_api.c), and only from them. This is the case where the game had moved
           on already, or the fight did not start for any other reason: the job is not run and says so. */
        char what[192];
        snprintf(what, sizeof what, "the fight is not running after the reset (training state %d): a round end (a knock-out) before this job cannot be undone",
                 (int)g_tm.api->state());
        tm_f5_err(job, what);
        return 0;
    }
    tm_enter_form(setup);
    n = tm_setup_int(setup, TM_TOK_GAUGE, 0);
    if (n > 0 && !g_tm.auto_gauge) {
        /* with the training's auto gauge off (gauge_off) nothing fills the gauge, so waiting for the level would run 240 ticks and leave the
           reset's level 1; the level is set as gauge2: sets P2's (MVC2_CS_GAUGE: level n, 0 points within it) */
        if (!g_tm.api->set_char_state(0, MVC2_CS_GAUGE, n, 0)) {
            tm_f5_err(job, "gauge: the game refused the gauge");
        }
        tm_tick(0u);
    } else {
        for (f = 0; n > 0 && f < 240 && g_tm.snap.sides[0].gauge_level < n; f++) {
            tm_tick(0u);
        }
    }
    if (tm_setup_has(setup, TM_TOK_CS)) {
        int kind = 0, a = 0, b = 0;
        const char* p = strstr(setup, TM_TOK_CS);
        if (sscanf(p, TM_TOK_CS "%d:%d:%d", &kind, &a, &b) >= 2) {
            g_tm.api->set_char_state(0, kind, a, b);
            tm_tick(0u);
            tm_tick(0u);
            if (g_tm.trace && g_tm.api->get_char_state != NULL && g_tm.api->get_char_state(0, kind, &a, &b)) {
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
    g_tm.dash_at = tm_setup_int(setup, TM_TOK_DASH_AT, 0); /* the dash press, see g_tm.dash_at */
    g_tm.dash_gap = tm_setup_int(setup, TM_TOK_DASH_AGAIN, 0);
    g_tm.dash_cnt = 0;
    if (tm_setup_has(setup, TM_TOK_P2)) {
        /* P2 holds a direction (1..9, as P1's own, forward being toward P1) from here to the end of the pass: 2 crouches him (a crouching
           fighter's push and catch boxes are narrower, which a throw's short reach needs), 6 walks him into P1 */
        int digit = tm_setup_int(setup, TM_TOK_P2, 5);
        int p2_right = g_tm.have_snap ? (g_tm.snap.fighters[g_tm.p2_wn].dir != 0) : 0;
        uint32_t fwd = p2_right ? JVS_RIGHT : JVS_LEFT;
        uint32_t back = p2_right ? JVS_LEFT : JVS_RIGHT;
        g_tm.p2_bits = digit == 1 ? (JVS_DOWN | back) : digit == 2 ? JVS_DOWN : digit == 3 ? (JVS_DOWN | fwd) : digit == 4 ? back : digit == 6 ? fwd : digit == 7 ? (JVS_UP | back) : digit == 8 ? JVS_UP : digit == 9 ? (JVS_UP | fwd) : 0u;
        if (g_tm.api->set_dummy_bypass != NULL) {
            g_tm.api->set_dummy_bypass(1); /* the game reads P2's pad from the host input only while the dummy bypass is on */
        }
        for (f = 0; f < 12; f++) {
            tm_tick(0u);
        }
        if (g_tm.trace && g_tm.have_snap) {
            fprintf(tm_trace_out(), "P2HOLD digit=%d bits=%05x p2 r1=%d act=%d dir=%d\n", digit, (unsigned)g_tm.p2_bits, g_tm.snap.fighters[g_tm.p2_wn].routine_1, g_tm.snap.fighters[g_tm.p2_wn].act_st, g_tm.snap.fighters[g_tm.p2_wn].dir);
        }
    }
    if (tm_setup_has(setup, TM_TOK_CLOSE_IN)) {
        tm_close_in(); /* P1 walks forward until the two are pushed together (a throw's reach, wherever the placement put them) */
    }
    if (g_tm.air_close && tm_job_is_air(job) && range != TM_RANGE_FAR) {
        /* the last retry of an air chain stands the fighters together before the jump: a chained normal can draw P1 back as it
           comes out (Chun-Li's j.MK moves her 15 units away in its first frames) and its box ends short of P2's body from the
           training reset's 120 gap, which a jump from the pushed-together stand reaches. A range:far row keeps its distance */
        tm_close_in();
    }
    n = tm_setup_int(setup, TM_TOK_GAP, 0);
    if (n > 0) {
        tm_range_walk_to((float)n); /* P1 walks until the two are n units apart (forward from a wider gap, back from a narrower): a normal's tip */
    }
    n = tm_setup_int(setup, TM_TOK_CHARGE_BACK, 0);
    if (n > 0) {
        tm_hold(4, 0, n);
    }
    n = tm_setup_int(setup, TM_TOK_CHARGE_DOWN, 0);
    if (n > 0) {
        tm_hold(1, 0, n);
    }
    n = tm_setup_int(setup, TM_TOK_AIR, 0);
    if (n > 0) {
        tm_hold(8, 0, 3);
        tm_hold(5, 0, n > 3 ? n - 3 : 1);
    } else {
        n = tm_setup_int(setup, TM_TOK_AIR_FWD, 0);
        if (n > 0) {
            tm_hold(9, 0, 3);
            tm_hold(5, 0, n > 3 ? n - 3 : 1);
        }
    }
    tm_prelude(setup);
    return 1;
}

/* ---------------------------------------------------- the probe's state tokens */

/* The setup tokens of round 3 (ko:, gauge2:, vit1b: vit1c: vit2b: vit2c:, pos:, fillworks:, tail:, shot:, on: / p2on:) are read with
   tm_f5_int and tm_f5_num, which take the whole of a number, never a prefix of it, and tm_f5_check refuses a job whose token is
   malformed or out of range: "JOBERR <id> setup <token>: <what is wrong>" in the results, the job not run, as for a field that does
   not fit. The limits are the game's: a side 1 or 2 and 0 to 2 partners; 0 to 5 gauge levels; vitality 1 to the full 200 (VITAL_MAX); a
   fighter between the stage's ends, which the patch keeps at stage_left + 35 and stage_right - 35 (scr_work, src/scr.c:
   +-1280, so x from -1245 to 1245) with the two at most 570 apart (the camera shows 2 * 285, pl_stage_end_ck); P2's height up
   to 300 (the top of the highest jump in a hold is reached or the pass says so, tm_pos_apply); a free pool of 0 to 246 works
   (WORK_MAX 256 less the WORK_KEEP 10 that only Pull_work can take); a tail of 0 to TM_TAIL_MAX ticks. */
#define TM_STAGE_EDGE 1245.0 /* a fighter's x limit: stage_right - 35 */
#define TM_POS_SPAN 570.0    /* the farthest the two points can stand apart and both stay on screen */
#define TM_POS_Y_MAX 300
#define TM_POOL_FREE_MAX 246

/* whether the token starts with the macro's text (a name that ends in ':' takes a value after it) */
#define TM_TOK_IS(tok, name) (strncmp((tok), (name), sizeof(name) - 1) == 0)

int tm_f5_int(const char* s, long lo, long hi, long* out) {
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

/* rule:<n>:<v> and tropt:<name>:<v> (probe jobs): the versus home rule n (0 to 15, the order of net_rule_set, src/pl_sw.c;
   rule 13 is armor_all, 12 delay_hyper_free) and a training-menu option (delay_hyper_free, damage_level, game_speed, damage_disp:
   MVC2_TR_NF_*) put at v for the pass, after the reset (the reset runs training_rule_set, which would put the options back from
   the training's work), and given back at the pass's end (tm_rule_restore) with the value they had. The game's own tables are
   the patch's: MVC2_CS_RULE and MVC2_CS_TROPT (src/dc/training_api.c, training_option_host in src/pl_sw.c); tm_set_check_job
   asks it, before the job runs, whether the rule and the value exist (a refusal is the job's JOBERR). The trace gets
   `F5 rule:<n>=<v>` / `F5 tropt:<name>=<v>` with the value read back when the pass starts and `F5 rule:<n> end=<v>` when it ends. */
static const struct { const char* name; int id; } tm_tropt_names[] = {
    { "delay_hyper_free", MVC2_TR_NF_DELAY_HYPER }, { "damage_level", MVC2_TR_NF_DAMAGE_LEVEL },
    { "game_speed", MVC2_TR_NF_GAME_SPEED }, { "damage_disp", MVC2_TR_NF_DAMAGE_DISP },
};
typedef char tm_tropt_count_is_TM_TROPTS[(sizeof tm_tropt_names / sizeof tm_tropt_names[0] == TM_TROPTS) ? 1 : -1]; /* TM_TROPTS (training_measure_int.h) is the table's size */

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

/* 1 when every round 3 token of the setup is well formed; else 0 with the reason in err */
int tm_f5_check(const char* setup, char* err, size_t errsize) {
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
        if (TM_TOK_IS(tok, TM_TOK_KO)) {
            np = tm_f5_split(tok + sizeof TM_TOK_KO - 1, part, 2);
            if (np != 2 || !tm_f5_int(part[0], 1, 2, &iv) || !tm_f5_int(part[1], 0, 2, &iv2)) {
                snprintf(err, errsize, "setup %.40s: ko:<side 1 or 2>:<partners knocked out 0 to 2>", tok);
                return 0;
            }
        } else if (TM_TOK_IS(tok, TM_TOK_GAUGE2)) {
            if (!tm_f5_int(tok + sizeof TM_TOK_GAUGE2 - 1, 0, 5, &iv)) {
                snprintf(err, errsize, "setup %.40s: gauge2:<levels 0 to 5>", tok);
                return 0;
            }
        } else if (TM_TOK_IS(tok, TM_TOK_VIT1B) || TM_TOK_IS(tok, TM_TOK_VIT1C) || TM_TOK_IS(tok, TM_TOK_VIT2B) || TM_TOK_IS(tok, TM_TOK_VIT2C)) {
            if (!tm_f5_int(tok + sizeof TM_TOK_VIT1B - 1, 1, 200, &iv)) {
                snprintf(err, errsize, "setup %.40s: the partner's vitality is 1 to 200", tok);
                return 0;
            }
        } else if (TM_TOK_IS(tok, TM_TOK_POS)) {
            np = tm_f5_split(tok + sizeof TM_TOK_POS - 1, part, 3);
            if (np < 2 || !tm_f5_num(part[0], -TM_STAGE_EDGE, TM_STAGE_EDGE, &d1) || !tm_f5_num(part[1], -TM_STAGE_EDGE, TM_STAGE_EDGE, &d2) ||
                (np == 3 && !tm_f5_num(part[2], 1.0, (double)TM_POS_Y_MAX, &d3))) {
                snprintf(err, errsize, "setup %.40s: pos:<p1 x>:<p2 x>[:<p2 height 1 to %d>], x from -1245 to 1245", tok, TM_POS_Y_MAX);
                return 0;
            }
            if (d1 - d2 > TM_POS_SPAN || d2 - d1 > TM_POS_SPAN) {
                snprintf(err, errsize, "setup %.40s: the two points at most 570 apart", tok);
                return 0;
            }
        } else if (TM_TOK_IS(tok, TM_TOK_FILLWORKS)) {
            if (!tm_f5_int(tok + sizeof TM_TOK_FILLWORKS - 1, 0, TM_POOL_FREE_MAX, &iv)) {
                snprintf(err, errsize, "setup %.40s: fillworks:<free works left 0 to %d>", tok, TM_POOL_FREE_MAX);
                return 0;
            }
        } else if (TM_TOK_IS(tok, TM_TOK_TAIL)) {
            if (!tm_f5_int(tok + sizeof TM_TOK_TAIL - 1, 0, TM_TAIL_MAX, &iv)) {
                snprintf(err, errsize, "setup %.40s: tail:<ticks 0 to %d>", tok, TM_TAIL_MAX);
                return 0;
            }
        } else if (TM_TOK_IS(tok, TM_TOK_SHOT)) {
            np = tm_f5_split(tok + sizeof TM_TOK_SHOT - 1, part, 3);
            if (np < 2 || !tm_f5_int(part[0], 1, 3600, &iv) || !tm_f5_int(part[1], 1, 9999, &iv2) || (np == 3 && !tm_f5_int(part[2], 1, 3600, &iv))) {
                snprintf(err, errsize, "setup %.40s: shot:<every 1 to 3600>:<limit 1 to 9999>[:<start tick 1 to 3600>]", tok);
                return 0;
            }
        } else if (strcmp(tok, "shot") == 0) {
            snprintf(err, errsize, "setup %.40s: shot:<every>:<limit>[:<start tick>]", tok);
            return 0;
        } else if (strcmp(tok, "ko") == 0) {
            snprintf(err, errsize, "setup %.40s: ko:<side 1 or 2>:<partners knocked out 0 to 2>", tok);
            return 0;
        } else if (TM_TOK_IS(tok, TM_TOK_ON) || TM_TOK_IS(tok, TM_TOK_P2ON)) {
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
        } else if (TM_TOK_IS(tok, TM_TOK_SET) || TM_TOK_IS(tok, TM_TOK_SETON)) {
            TM_SET sv;
            if (TM_TOK_IS(tok, TM_TOK_SETON)) {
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
        } else if (TM_TOK_IS(tok, TM_TOK_RULE) || TM_TOK_IS(tok, TM_TOK_TROPT) || strcmp(tok, "rule") == 0 || strcmp(tok, "tropt") == 0) {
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
    if (nrt > 0 && !tm_setup_has(setup, TM_TOK_PROBE)) {
        snprintf(err, errsize, "setup: rule: / tropt: need the probe token (only a probe pass writes them)");
        return 0;
    }
    if (nsets > 0 && !tm_setup_has(setup, TM_TOK_PROBE)) {
        snprintf(err, errsize, "setup: set: / seton: need the probe token (only a probe pass reads them)");
        return 0;
    }
    if (nchains > 0 && !tm_setup_has(setup, TM_TOK_PROBE)) {
        snprintf(err, errsize, "setup: on: / p2on: need the probe token (only a probe pass reads them)");
        return 0;
    }
    return 1;
}

/* The set: / seton: items and values, asked of the patch (MVC2_CS_WATCH_WRITE with check), which owns the table of fields: tm_f5_check
   only knows the token's shape and the patch is not loaded when the jobs are read, so the job's first run asks, before it starts.
   A refusal is the job's err ("setup <token>: unknown field 'p2.nosuchfield'"), the JOBERR line of the run loop; the next job runs. */
int tm_has_patch_tokens(const char* setup) {
    return strstr(setup, "set") != NULL || strstr(setup, TM_TOK_RULE) != NULL || strstr(setup, TM_TOK_TROPT) != NULL;
}

void tm_set_check_job(TM_JOB* job) {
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
        if (TM_TOK_IS(tok, TM_TOK_RULE) || TM_TOK_IS(tok, TM_TOK_TROPT)) {
            /* the rule and the option are the patch's tables: side 1 only tests them (MVC2_CS_RULE / MVC2_CS_TROPT) */
            int idx, val, isrule = tok[0] == 'r';
            if (!tm_rt_parse(tok, &idx, &val, perr, sizeof perr)) {
                continue; /* tm_f5_check has refused it already */
            }
            if (g_tm.api == NULL || g_tm.api->set_char_state == NULL ||
                !g_tm.api->set_char_state(1, isrule ? MVC2_CS_RULE : MVC2_CS_TROPT, isrule ? idx : tm_tropt_names[idx].id, val)) {
                snprintf(job->errmsg, sizeof job->errmsg, "setup %.40s: the game has no such %s", tok, isrule ? "value for that rule" : "value for that option");
                job->err = job->errmsg;
                return;
            }
            continue;
        }
        if (!(TM_TOK_IS(tok, TM_TOK_SET) || TM_TOK_IS(tok, TM_TOK_SETON)) || !tm_set_parse(tok, &s, NULL, perr, sizeof perr)) {
            continue; /* not one, or tm_f5_check has refused it already */
        }
        memset(&rq, 0, sizeof rq);
        snprintf(rq.item, sizeof rq.item, "%s", s.item);
        snprintf(rq.value, sizeof rq.value, "%s", s.value);
        rq.check = 1;
        if (g_tm.api == NULL || g_tm.api->set_char_state == NULL || !g_tm.api->set_char_state(0, MVC2_CS_WATCH_WRITE, (int)(intptr_t)&rq, 0)) {
            snprintf(job->errmsg, sizeof job->errmsg, "setup %.40s: %.120s", tok, rq.err[0] ? rq.err : "the patch cannot write a field");
            job->err = job->errmsg;
            return;
        }
    }
}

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
void tm_f5_err(const TM_JOB* job, const char* what) {
    if (g_tm.trace) {
        fprintf(tm_trace_out(), "F5ERR %s\n", what);
    }
    if (g_tm.out_f != NULL) {
        fprintf(g_tm.out_f, "F5ERR %s %s\n", job->move_id, what);
        fflush(g_tm.out_f);
    }
    host_log("F5ERR %s %s", job->move_id, what);
}

static void tm_pos_apply(const TM_JOB* job, const char* setup) {
    const char* p = strstr(setup, TM_TOK_POS);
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
        np = tm_f5_split(text + sizeof TM_TOK_POS - 1, part, 3);
    }
    if (np < 2) {
        return;
    }
    x1 = atof(part[0]);
    x2 = atof(part[1]);
    y2 = np == 3 ? atof(part[2]) : 0.0;
    if (!g_tm.api->set_char_state(0, MVC2_CS_POS, (int)(x1 * 100.0 + (x1 < 0 ? -0.5 : 0.5)), 0) ||
        !g_tm.api->set_char_state(1, MVC2_CS_POS, (int)(x2 * 100.0 + (x2 < 0 ? -0.5 : 0.5)), 0)) {
        tm_f5_err(job, "pos: the game refused the placement");
        return;
    }
    if (y2 > 0.0) {
        g_tm.hover = (int)y2;
        g_tm.hover_held = 0;
        g_tm.hover_done = 0;
        g_tm.p2_bits = JVS_UP;
        if (g_tm.api->set_dummy_bypass != NULL) {
            g_tm.api->set_dummy_bypass(1); /* the game reads P2's pad from the host input only while the dummy bypass is on */
        }
        for (f = 0; f < 150 && !g_tm.hover_held; f++) {
            tm_tick(0u);
            g_tm.api->set_char_state(0, MVC2_CS_POS, (int)(x1 * 100.0 + (x1 < 0 ? -0.5 : 0.5)), 0);
            if (!g_tm.hover_held) {
                g_tm.api->set_char_state(1, MVC2_CS_POS, (int)(x2 * 100.0 + (x2 < 0 ? -0.5 : 0.5)), 0);
            }
        }
        held = g_tm.hover_held;
        if (!held) {
            tm_f5_err(job, "pos: P2 did not reach the height in 150 ticks");
        }
    } else {
        tm_tick(0u);
        tm_tick(0u); /* the game turns each to face the other */
    }
    if (g_tm.trace && g_tm.have_snap) {
        fprintf(tm_trace_out(), "F5 pos x=%.2f/%.2f y2=%.2f held=%d dir=%d/%d\n", g_tm.snap.fighters[g_tm.p1_wn].x, g_tm.snap.fighters[g_tm.p2_wn].x,
                g_tm.snap.fighters[g_tm.p2_wn].y, held, g_tm.snap.fighters[g_tm.p1_wn].dir, g_tm.snap.fighters[g_tm.p2_wn].dir);
    }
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
        isrule = TM_TOK_IS(tok, TM_TOK_RULE);
        if ((!isrule && strncmp(tok, TM_TOK_TROPT, sizeof TM_TOK_TROPT - 1) != 0) || !tm_rt_parse(tok, &idx, &val, err, sizeof err)) {
            continue;
        }
        {
            int kind = isrule ? MVC2_CS_RULE : MVC2_CS_TROPT, id = isrule ? idx : tm_tropt_names[idx].id;
            a = id;
            old = g_tm.api->get_char_state != NULL && g_tm.api->get_char_state(0, kind, &a, &b) ? a : -1;
            ok = old >= 0 && g_tm.api->set_char_state(0, kind, id, val);
            a = id;
            if (!ok || !g_tm.api->get_char_state(0, kind, &a, &b)) {
                snprintf(err, sizeof err, "%.60s: the game refused it", tok);
                tm_f5_err(job, err);
                continue;
            }
            if (isrule) {
                g_tm.rule_held[idx] = 1;
                g_tm.rule_old[idx] = old;
            } else {
                g_tm.tropt_held[idx] = 1;
                g_tm.tropt_old[idx] = old;
            }
            if (g_tm.trace) {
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
void tm_rule_restore(void) {
    int i;

    if (g_tm.api->set_char_state == NULL || g_tm.api->get_char_state == NULL) {
        return;
    }
    for (i = 0; i < TM_RULES; i++) {
        if (g_tm.rule_held[i]) {
            int a = i, b = 0;
            g_tm.api->set_char_state(0, MVC2_CS_RULE, i, g_tm.rule_old[i]);
            g_tm.rule_held[i] = 0;
            if (g_tm.trace && g_tm.api->get_char_state(0, MVC2_CS_RULE, &a, &b)) {
                fprintf(tm_trace_out(), "F5 rule:%d end=%d\n", i, a);
            }
        }
    }
    for (i = 0; i < TM_TROPTS; i++) {
        if (g_tm.tropt_held[i]) {
            int a = tm_tropt_names[i].id, b = 0;
            g_tm.api->set_char_state(0, MVC2_CS_TROPT, a, g_tm.tropt_old[i]);
            g_tm.tropt_held[i] = 0;
            if (g_tm.trace && g_tm.api->get_char_state(0, MVC2_CS_TROPT, &a, &b)) {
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
void tm_probe_state_apply(const TM_JOB* job, int* noheal) {
    const char* setup = job->setup;
    static const char* const partner_keys[4] = { TM_TOK_VIT1B, TM_TOK_VIT1C, TM_TOK_VIT2B, TM_TOK_VIT2C };
    int i;

    if (g_tm.api->set_char_state == NULL) {
        return;
    }
    tm_rule_apply(job);
    if (tm_setup_has(setup, TM_TOK_VIT1)) {
        g_tm.api->set_char_state(0, MVC2_CS_VITAL, tm_setup_int(setup, TM_TOK_VIT1, 0), 0);
    }
    if (tm_setup_has(setup, TM_TOK_VIT2)) {
        g_tm.api->set_char_state(1, MVC2_CS_VITAL, tm_setup_int(setup, TM_TOK_VIT2, 0), 0);
    }
    for (i = 0; i < 4; i++) {
        if (tm_setup_has(setup, partner_keys[i])) {
            int want = tm_setup_int(setup, partner_keys[i], 0), side = i / 2, slot = i % 2 + 1, a = 0, b = slot;
            if (!g_tm.api->set_char_state(side, MVC2_CS_VITAL, want, slot)) {
                tm_f5_err(job, partner_keys[i]);
            } else if (g_tm.trace && g_tm.api->get_char_state != NULL && g_tm.api->get_char_state(side, MVC2_CS_VITAL, &a, &b)) {
                fprintf(tm_trace_out(), "F5 %s%d vital=%d\n", partner_keys[i], want, a); /* read back */
            }
        }
    }
    if (tm_setup_has(setup, TM_TOK_GAUGE2)) {
        int want = tm_setup_int(setup, TM_TOK_GAUGE2, 0), a = 0, b = 0;
        if (!g_tm.api->set_char_state(1, MVC2_CS_GAUGE, want, 0)) {
            tm_f5_err(job, "gauge2: the game refused the gauge");
        } else if (g_tm.trace && g_tm.api->get_char_state != NULL && g_tm.api->get_char_state(1, MVC2_CS_GAUGE, &a, &b)) {
            fprintf(tm_trace_out(), "F5 gauge2:%d level=%d\n", want, a);
        }
    }
    if (tm_setup_has(setup, TM_TOK_KO)) {
        int side = 0, n = 0, a = 0, b = 0;
        if (sscanf(strstr(setup, TM_TOK_KO), TM_TOK_KO "%d:%d", &side, &n) == 2 && g_tm.api->set_char_state(side - 1, MVC2_CS_KO, n, 0)) {
            if (g_tm.trace && g_tm.api->get_char_state != NULL && g_tm.api->get_char_state(side - 1, MVC2_CS_KO, &a, &b)) {
                fprintf(tm_trace_out(), "F5 ko:%d:%d ko_cnt=%d\n", side, n, a);
            }
        } else {
            tm_f5_err(job, "ko: the game refused the knock-out");
        }
    }
    if (tm_setup_has(setup, TM_TOK_NOHEAL)) {
        *noheal = g_tm.api->set_char_state(0, MVC2_CS_TRAINING_KO, 1, 0);
    }
    if (tm_setup_has(setup, TM_TOK_SEED)) {
        g_tm.api->set_char_state(0, MVC2_CS_RANDOM_SEED, tm_setup_int(setup, TM_TOK_SEED, 1), 0);
    }
    tm_pos_apply(job, setup);
    if (tm_setup_has(setup, TM_TOK_FILLWORKS)) {
        /* last: the works the jump of pos: stirs up are free again when it takes them, and the pass starts with exactly n free */
        int want = tm_setup_int(setup, TM_TOK_FILLWORKS, 0), a = 0, b = 0;
        int ok = g_tm.api->set_char_state(0, MVC2_CS_FILL_WORKS, want, 0);
        g_tm.fill_held = 1;
        if (g_tm.api->get_char_state != NULL) {
            g_tm.api->get_char_state(0, MVC2_CS_FILL_WORKS, &a, &b);
        }
        if (g_tm.trace) {
            fprintf(tm_trace_out(), "F5 fillworks:%d held=%d work_rest_cnt=%d\n", want, a, b);
        }
        if (!ok) {
            char what[64];
            snprintf(what, sizeof what, "fillworks: %d free works left, %d wanted", b, want);
            tm_f5_err(job, what);
        }
    }
}

/* ---------------------------------------------------------------- sweeps
   Setup tokens of a probe job: sweep:<name>:<from>:<to>[:<step>] (at most two; the first is the outer loop), until:<cond>[+<cond>...][:<ticks>],
   untilwin:<from>:<to> and sweepall. The job's input and its other setup tokens hold {<name>}; tm_sweep_job runs one pass for each
   value (each from the run's boot state, tm_job_clean) and tests the until: conditions on every tick (tm_until_tick). The tokens
   are checked when the job file is read: every pass's expansion goes through the checks a job of its own would (tm_f5_check,
   tm_input_check), and what only the patch can judge (the until: items, the set: items) when the job is about to run (tm_sweep_check_job). */

int tm_job_is_sweep(const TM_JOB* job) {
    return tm_setup_has(job->setup, TM_TOK_SWEEP) || tm_setup_has(job->setup, TM_TOK_UNTIL) || tm_setup_has(job->setup, TM_TOK_UNTILWIN) ||
           tm_setup_has(job->setup, TM_TOK_SWEEPALL);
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
int tm_sweep_parse(const char* setup, TM_SWEEP* sw, char* err, size_t errsize) {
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
        if (TM_TOK_IS(tok, TM_TOK_SWEEP)) {
            int np = tm_f5_split(tok + sizeof TM_TOK_SWEEP - 1, part, 4);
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
        } else if (TM_TOK_IS(tok, TM_TOK_UNTIL)) {
            if (seen_until || !tm_until_parse(tok + sizeof TM_TOK_UNTIL - 1, sw)) {
                snprintf(err, errsize, seen_until ? "setup %.40s: one until: in a job (join conditions with +)"
                                                  : "setup %.40s: until:<item><op><value>[+<item><op><value>...][:<ticks 1 to 3600>], op = != >= <= > <",
                         tok);
                return 0;
            }
            seen_until = 1;
        } else if (TM_TOK_IS(tok, TM_TOK_UNTILWIN)) {
            int np = tm_f5_split(tok + sizeof TM_TOK_UNTILWIN - 1, part, 2);
            if (seen_win || np != 2 || !tm_f5_int(part[0], 1, 99999, &a) || !tm_f5_int(part[1], 1, 99999, &b) || a > b) {
                snprintf(err, errsize, "setup %.40s: untilwin:<first tick>:<last tick> (once, 1 to 99999, first at most last)", tok);
                return 0;
            }
            seen_win = 1;
            sw->win_from = (int)a;
            sw->win_to = (int)b;
        } else if (strcmp(tok, TM_TOK_SWEEPALL) == 0) {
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
    if (!tm_setup_has(setup, TM_TOK_PROBE)) {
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
void tm_sweep_values(const TM_SWEEP* sw, long p, long v[TM_SWEEP_NAMES]) {
    long i0 = sw->n == 2 ? p / sw->count[1] : p;
    long i1 = sw->n == 2 ? p % sw->count[1] : 0;

    v[0] = sw->from[0] + i0 * sw->step[0];
    v[1] = sw->n == 2 ? sw->from[1] + i1 * sw->step[1] : 0;
}

/* "S=5" or "S=5 T=8" */
void tm_sweep_text(const TM_SWEEP* sw, const long v[TM_SWEEP_NAMES], char sep, char* dst, size_t cap) {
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
int tm_sweep_expand(const TM_JOB* base, const TM_SWEEP* sw, const long v[TM_SWEEP_NAMES], int used[TM_SWEEP_NAMES], TM_JOB* out, char* why,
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
        if (TM_TOK_IS(tok, TM_TOK_SWEEP) || TM_TOK_IS(tok, TM_TOK_UNTIL) || TM_TOK_IS(tok, TM_TOK_UNTILWIN) || strcmp(tok, TM_TOK_SWEEPALL) == 0 ||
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
int tm_sweep_validate(TM_JOB* job) {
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
void tm_sweep_check_job(TM_JOB* job) {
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
        if (g_tm.api == NULL || g_tm.api->get_char_state == NULL || !g_tm.api->get_char_state(0, MVC2_CS_WATCH_READ, &a, &b)) {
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
