/*
 * training_measure_setup.c  The setup tokens of a job: what the harness does before the job's input
 *
 * tm_reset_and_setup resets the fight and reads the job's setup (training_measure_fmt.h names the tokens): the placement
 * (mid, left, swap, range:, gap:), the form, the gauge, the jump and the charge, the opponent's pad, the prelude (pre:).
 * tm_setup_has and tm_setup_int are how the harness asks a setup for a token. Split out of training_measure.c (the state is
 * TM_CTX, training_measure_int.h).
 */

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
#include "sdl_front.h"
#include "training.h"
#include "training_dummy.h"
#include "training_measure_fmt.h"
#include "training_measure_int.h"
#include "training_persist.h"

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
    char input[TM_FIELD];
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

int tm_reset_and_setup(const TM_JOB* job, int far) {
    const char* setup = job->setup;
    int range = tm_range_tag(setup);
    /* the whiff pass (far) puts P2 out of reach at the center, which is a far gap: a near job keeps the wall placement and backs
       off to the edge of the near range instead */
    int place = ((far && range != TM_RANGE_NEAR) || tm_setup_has(setup, TM_TOK_MID)) ? MVC2_TRAINING_PLACE_CENTER :
                tm_setup_has(setup, TM_TOK_LEFT) ? MVC2_TRAINING_PLACE_LEFT : MVC2_TRAINING_PLACE_RIGHT;
    int f, n;

    tm_auto_gauge(!tm_setup_has(setup, TM_TOK_GAUGE_OFF));
    g_tm.dash_at = 0;
    g_tm.dash_cnt = 0;
    g_tm.dash_wait = 0;
    g_tm.dash_gap = 0;
    g_tm.p2_bits = 0u;
    g_tm.hover_held = 0;
    g_tm.hover_done = 0;
    g_tm.lie_held = 0;
    g_tm.lie_done = 0;
    g_tm.api->request_reset(place, tm_setup_has(setup, TM_TOK_SWAP) ? 1 : 0); /* swap: the two change places, so at a wall P1 is the one with his back to it */
    training_run_pending_reset();
    memset(&g_tm.tr, 0, sizeof g_tm.tr);
    for (f = 0; f < 10; f++) {
        tm_tick(0u);
    }
    if (g_tm.api->state() != MVC2_TRAINING_FIGHT || !g_tm.have_snap) {
        return 0;
    }
    tm_enter_form(setup);
    n = tm_setup_int(setup, TM_TOK_GAUGE, 0);
    for (f = 0; n > 0 && f < 240 && g_tm.snap.sides[0].gauge_level < n; f++) {
        tm_tick(0u);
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

