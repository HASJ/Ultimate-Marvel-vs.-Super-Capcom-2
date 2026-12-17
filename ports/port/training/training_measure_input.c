/*
 * training_measure_input.c  The input tokens of a job (the harness's input language: "236+LP", "w:70", "h:4:40", "[4]6+LP" ...)
 *
 * tm_run_input runs a job's input text token by token (tm_run_token) through tm_tick; tm_buttons turns button names into
 * pad bits, tm_chain_press presses the second button of a chain, tm_hold holds a direction. Part of training_measure.c, split
 * out of it (the state is TM_CTX, training_measure_int.h).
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

uint32_t tm_dir_bits(int digit) {
    int right = g_tm.have_snap ? (g_tm.snap.fighters[g_tm.p1_wn].dir != 0) : 1;
    uint32_t fwd = right ? JVS_RIGHT : JVS_LEFT;
    uint32_t back = right ? JVS_LEFT : JVS_RIGHT;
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

void tm_hold(int digit, uint32_t btn, int frames) {
    int i;
    for (i = 0; i < frames; i++) {
        tm_tick(tm_dir_bits(digit) | btn);
    }
}

/* ----------------------------------------------------------------- inputs */

/* Parses "LP", "PP", "LP+HP", "any", "MP", "A1" ... into bits. *chain is set to 1 (MP) or 2 (MK): MvC2 has four attack buttons,
   so a medium normal is the light button pressed again during the light normal. A1 and A2 are the assist buttons: 236+A1 is
   the snapback (LP+LK and HP+HK tag, pl_change_ck). */
uint32_t tm_buttons(const char* s, int hyper, int* chain) {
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
            s++;
        }
    }
    return b;
}

#define TM_N_NML_ATCK 20 /* act_st of a normal attack: N_NML_ATCK, include/pl_def.h:88, set by nml_atck_set (pl_act.c:1032) */

/* The mash specials. com_renda_ck (src/pl_com.c:1023-1074) counts the press edges of one button kind (pl_sw_now, an edge:
   pl_sub.c:767), each within com[1] ticks of the one before, and starts the special at the com[0]th. The command check that
   calls it runs on every tick, hitstop included (pl_wait_com_ck at pl_main.c:225, before the hitstop test at :259). Three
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
    if (!g_tm.have_snap) {
        return 0;
    }
    for (i = 0; i < sizeof tm_mash_tbl / sizeof tm_mash_tbl[0]; i++) {
        if (tm_mash_tbl[i].char_id == g_tm.snap.fighters[g_tm.p1_wn].char_no && (tm_mash_tbl[i].kind & btn) != 0u) {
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
    const MVC2_TR_FIGHTER* p1 = &g_tm.snap.fighters[g_tm.p1_wn];
    if (p1->is_attacking && p1->atck_no != g_tm.tr.atck_first && g_tm.tr.anim_seg > 0) {
        if (p1->act_st != TM_N_NML_ATCK && !g_tm.tr.chain_special) {
            g_tm.tr.chain_special = 1;
            g_tm.tr.chain_special_act = p1->act_st;
            g_tm.tr.chain_special_anim = p1->anim_no;
        }
        return 1;
    }
    return 0;
}

/* The second press of a MP / MK chain: press again until the chained normal is out (tm_chain_out), starting once the light
   normal's attack box is live (or 6 frames into it). g_tm.chain_tight instead lets go at once, waits until the light normal touches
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
    if (g_tm.chain_tight) {
        /* the game takes the chain (pl_act.c pl_nml_atck_ck) only on a new press: pl_now_lvbt is the press's first tick
           (pl_sub.c:767), and pl_stop_now keeps one made during hitstop (pl_main.c:238). So release the button for a tick, wait for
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
            const MVC2_TR_FIGHTER* p1 = &g_tm.snap.fighters[g_tm.p1_wn];
            if (!g_tm.have_snap || (g_tm.tr.p1_attacked && !p1->is_attacking)) {
                return;
            }
            if (p1->in_hitstop || g_tm.tr.light_contact) {
                break;
            }
            tm_tick(tm_dir_bits(digit));
            tick++;
        }
        for (i = 0; i < 60; i++) {
            const MVC2_TR_FIGHTER* p1 = &g_tm.snap.fighters[g_tm.p1_wn];
            if (!g_tm.have_snap || (g_tm.tr.p1_attacked && !p1->is_attacking)) {
                return;
            }
            if (p1->in_hitstop) {
                if (!buffered) {
                    if (mash && run >= TM_MASH_PRESSES - 1 && tick - last_edge < TM_MASH_WINDOW) {
                        g_tm.mash_waits++;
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
                    g_tm.mash_waits++;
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
        const MVC2_TR_FIGHTER* p1 = &g_tm.snap.fighters[g_tm.p1_wn];
        if (g_tm.tr.p1_attacked) {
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
                g_tm.mash_waits++;
                while (tick - last_edge <= TM_MASH_WINDOW) {
                    tm_tick(tm_dir_bits(digit));
                    tick++;
                    /* a press buffered in the light normal's hitstop (pl_stop_now, pl_main.c:238) starts the chained normal on the
                       first tick after it (act_nml_atck, pl_pbgc.c:100): no press follows a chained move that is out */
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

/* One token of an input spec: [charge]motion[+buttons], optional "air " / "j." prefix. Returns 0 if it is empty. */
static int tm_run_token(const char* tok, int hyper, int charge_in_setup) {
    char buf[TM_FIELD], digits[16];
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
    if (strncmp(p, "h:", 2) == 0 && p[2] >= '1' && p[2] <= '9' && p[3] == ':') {
        /* "h:D:N" holds the direction D (1..9, as in a motion) for N frames with no button: a direction that must still be held
           when a move it started takes its input (Morrigan's air dash reads the stick when the dash itself begins, a few frames
           after the two punches that started it) */
        /* "h:D:N:BTN" holds the buttons BTN (PP, LP, ...) down as well: two punches kept down through a dash, to see that a held
           button does not start the next one */
        const char* colon = strchr(p + 4, ':');
        int held_chain = 0;
        tm_hold(p[2] - '0', colon ? tm_buttons(colon + 1, hyper, &held_chain) : 0u, atoi(p + 4));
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

void tm_run_input(const char* input, int hyper, int charge_in_setup) {
    char buf[TM_FIELD];
    char* save = NULL;
    char* tok;
    snprintf(buf, sizeof buf, "%s", input);
    g_tm.in_input = 1;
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
    g_tm.in_input = 0;
}
