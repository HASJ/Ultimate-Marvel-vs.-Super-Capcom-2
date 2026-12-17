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
    if (g_tm.rec != NULL) {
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
                g_tm.buttons_bad = 1; /* a letter that is no button: tm_hold_parse refuses it, the input language elsewhere has always skipped it */
            }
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
    if (g_tm.rec != NULL) {
        /* tm_on_expand: no move is out to watch, so the second press is the one the live code makes when the light normal has been
           attacking 6 ticks (`since`): released for 6 ticks, pressed for 2, released for 1 */
        tm_hold(digit, 0u, 6);
        tm_hold(digit, btn, 2);
        tm_tick(tm_dir_bits(digit));
        return;
    }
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
        g_tm.buttons_bad = 0;
        *btn = tm_buttons(names, hyper, &chain);
        if (*names == 0 || *btn == 0u || g_tm.buttons_bad) {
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
static void tm_input_err(const char* tok, const char* why) {
    if (g_tm.rec != NULL) {
        snprintf(g_tm.chain_why, sizeof g_tm.chain_why, "%s", why);
        return;
    }
    if (g_tm.out_f != NULL) {
        fprintf(g_tm.out_f, "INPUTERR %.40s %s\n", tok, why);
        fflush(g_tm.out_f);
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

void tm_run_input(const char* input, int hyper, int charge_in_setup) {
    char buf[TM_SETUP]; /* the input of a job, or a pre: input out of a setup (tm_prelude) */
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

/* A token of the setup field written in the input field: the input language reads it as no input, so the job would run without it (an
   `on:flashend:...` there ran with no DHC). The setup tokens are the table of training_measure_fmt.h (training_measure_setup_tokens),
   so a token added there is refused here too: a name that ends in ':' is a prefix of its token, any other is the whole token. */
static int tm_is_setup_token(const char* tok) {
    size_t n, i;
    const TM_SETUP_TOKEN* tokens = training_measure_setup_tokens(&n);

    for (i = 0; i < n; i++) {
        size_t tl = strlen(tokens[i].name);
        if (tokens[i].name[tl - 1] == ':' ? strncmp(tok, tokens[i].name, tl) == 0 : strcmp(tok, tokens[i].name) == 0) {
            return 1;
        }
    }
    return 0;
}

/* 1 when every `h:` token of a job's input is well formed (tm_hold_parse) and no token is one of the setup field's (tm_is_setup_token);
   else 0 with "input <token>: <the form>" in err, and the job is refused whole, as a malformed setup token refuses it. The other tokens
   of the input language are not checked. */
int tm_input_check(const char* input, char* err, size_t errsize) {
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

/* ------------------------------------------------------- inputs timed to events */

/* Setup tokens on:<event>:<delay>:<chain> (P1's pad) and p2on:<event>:<delay>:<chain> (P2's), probe jobs only. <chain> is the input
   language of a job's input with `|` for the comma (the setup field splits on commas). tm_on_expand runs it through tm_run_token
   once, before the pass, with tm_tick recording the pad of each tick instead of running a frame (g_tm.rec), so a chain gives the
   ticks the same text gives as a job's input; the direction keys are kept as "forward" / "back" (TM_REL_*) and resolved on the tick
   they are played, against the owner's facing. tm_tick then watches for the events (tm_on_detect, on the snapshot the last tick
   left) and plays the chains that fired (tm_on_play), ORed onto P1's pad or, for P2, in place of it. */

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
void tm_on_detect(void) {
    const MVC2_TR_FIGHTER* fi[2];
    int f, i, hy = g_tm.snap.hyper_stop != 0;
    int late[2] = { 0, 0 }; /* a release counted one snapshot after its tick (the leave into a fresh hit, confirmed) */

    fi[0] = &g_tm.snap.fighters[g_tm.p1_wn];
    fi[1] = &g_tm.snap.fighters[g_tm.p2_wn];
    if (!g_tm.on_prev.init) {
        for (f = 0; f < 2; f++) {
            g_tm.on_prev.rel_pend[f] = 0;
            g_tm.on_prev.r1[f] = 0; /* a fighter already hit at the pass's start counts, as onhit has it */
            g_tm.on_prev.act[f] = fi[f]->act_st;
            g_tm.on_prev.cc[f] = g_tm.snap.sides[f].combo_count;
            g_tm.on_prev.down[f] = 0;
            g_tm.on_prev.y[f] = fi[f]->y;
        }
        g_tm.on_prev.hy = hy;
        g_tm.on_prev.init = 1;
    }
    for (f = 0; f < 2; f++) {
        int r1 = fi[f]->routine_1, act = fi[f]->act_st, a = 1 - f;
        int dcc = g_tm.snap.sides[a].combo_count - g_tm.on_prev.cc[a];
        int rose = r1 != 0 && g_tm.on_prev.r1[f] == 0;
        int was_guard = g_tm.on_prev.act[f] == TM_ACT_GUARD || g_tm.on_prev.act[f] == TM_ACT_AIR_GUARD;

        g_tm.on_cnt[TM_EV_HIT][f] += dcc > 0 ? dcc : rose ? 1 : 0;
        if ((act == TM_ACT_GUARD || act == TM_ACT_AIR_GUARD) && !was_guard) {
            g_tm.on_cnt[TM_EV_GUARD][f]++;
        }
        if (g_tm.on_prev.rel_pend[f]) { /* the leave into a fresh hit of the last snapshot: counted if he is not caught again */
            g_tm.on_prev.rel_pend[f] = 0;
            if (r1 != 2) {
                g_tm.on_cnt[TM_EV_RELEASE][f]++;
                late[f] = 1;
            }
        }
        if (g_tm.on_prev.r1[f] == 2 && r1 != 2) { /* PL_CAUGHT */
            if (r1 == 3 && act == TM_ACT_DAMAGE) {
                g_tm.on_prev.rel_pend[f] = 1; /* a hit while held: the catcher may only have changed (a second catch) */
            } else {
                g_tm.on_cnt[TM_EV_RELEASE][f]++;
            }
        }
        if (r1 == 2 || act == TM_ACT_DOWN || act == TM_ACT_GET_UP) {
            g_tm.on_prev.down[f] = 1;
        }
        if (g_tm.on_prev.down[f] && fi[f]->actionable) {
            g_tm.on_cnt[TM_EV_WAKE][f]++;
            g_tm.on_prev.down[f] = 0;
        }
        if (g_tm.on_prev.y[f] > 0.5f && fi[f]->y <= 0.5f) {
            g_tm.on_cnt[TM_EV_LAND][f]++;
        }
        g_tm.on_prev.r1[f] = r1;
        g_tm.on_prev.act[f] = act;
        g_tm.on_prev.y[f] = fi[f]->y;
    }
    for (f = 0; f < 2; f++) {
        g_tm.on_prev.cc[f] = g_tm.snap.sides[f].combo_count;
    }
    if (g_tm.on_prev.hy && !hy) {
        g_tm.on_cnt[TM_EV_FLASHEND][0]++;
    }
    g_tm.on_prev.hy = hy;
    for (i = 0; i < g_tm.on_n; i++) {
        TM_ON* c = &g_tm.on[i];
        int came, lt;
        if (c->fired) {
            continue;
        }
        came = c->ev == TM_EV_PREV ? (i > 0 && g_tm.on[i - 1].fin_k >= 0)
                                   : g_tm.on_cnt[c->ev][c->ev == TM_EV_FLASHEND ? 0 : c->fighter] >= c->occ;
        if (came) {
            c->fired = c->playing = 1;
            lt = c->ev == TM_EV_RELEASE && c->fighter >= 0 && late[c->fighter];
            c->ev_k = g_tm.probe_k - lt; /* the k of the last tick's lines, the ones that show the event */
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
        fwd = g_tm.snap.fighters[g_tm.p1_wn].dir != 0 ? JVS_RIGHT : JVS_LEFT;
    } else {
        fwd = g_tm.snap.fighters[g_tm.p2_wn].x > g_tm.snap.fighters[g_tm.p1_wn].x ? JVS_LEFT : JVS_RIGHT;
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
void tm_on_play(uint32_t* p1, uint32_t* p2, int* p2_on) {
    int i;
    for (i = 0; i < g_tm.on_n; i++) {
        TM_ON* c = &g_tm.on[i];
        uint32_t raw, bits;
        if (!c->playing) {
            continue;
        }
        if (c->wait > 0) {
            c->wait--;
            continue;
        }
        if (c->owner == 2) { /* a seton: write: due on this tick, made by tm_set_apply just before the game runs it */
            g_tm.on_due[g_tm.on_due_n] = i;
            g_tm.on_due_first[g_tm.on_due_n] = c->pos == 0;
            g_tm.on_due_last[g_tm.on_due_n] = c->set.len > 0 && c->pos == c->n - 1;
            g_tm.on_due_n++;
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
        if (g_tm.trace) {
            if (c->pos == c->first_nz) {
                fprintf(tm_trace_out(), "ON %d %s k=%d press k=%d\n", c->owner + 1, c->text, c->ev_k, g_tm.probe_k + 1);
            }
            if (raw != 0u) {
                fprintf(tm_trace_out(), "ONPAD %d k=%d bits=%05x\n", c->owner + 1, g_tm.probe_k + 1, (unsigned)bits);
            }
        }
        if (c->pos == c->last_nz) {
            c->fin_k = g_tm.probe_k + 1;
        }
        if (++c->pos >= c->n) {
            c->playing = 0;
        }
    }
}

/* One write of a set: / seton: token, made now (before the game runs the tick: tm_tick calls this just before host_set_input), on
   the field the patch names (MVC2_CS_WATCH_WRITE). The trace gets `SET k=<probe tick> <item>=<value>` on the first tick of the
   token's writes and on the last (the same line when len is 1; a len 0 hold has only the first), and a seton: write's first one
   is led by `ON set <event> k=<the event's tick> write k=<this tick>`. k is g_tm.probe_k as the trace's P1 / P2 / W lines have it
   after the tick before: the write comes after the lines of k and before the game's tick k+1, so the lines of k+1 are the first
   that show it. A write the game refuses is a SETERR line in the results and in mvc2.log, once for the job, and in the trace. */
static void tm_set_write(const TM_SET* s, int first, int last, const char* evtext, int ev_k) {
    MVC2_TR_WRITE rq;
    int ok = 0;

    memset(&rq, 0, sizeof rq);
    snprintf(rq.item, sizeof rq.item, "%s", s->item);
    snprintf(rq.value, sizeof rq.value, "%s", s->value);
    if (g_tm.api != NULL && g_tm.api->set_char_state != NULL) {
        ok = g_tm.api->set_char_state(0, MVC2_CS_WATCH_WRITE, (int)(intptr_t)&rq, 0);
    }
    if (ok) {
        if (g_tm.trace && (first || last)) {
            if (first && evtext != NULL) {
                fprintf(tm_trace_out(), "ON set %s k=%d write k=%d\n", evtext, ev_k, g_tm.probe_k);
            }
            fprintf(tm_trace_out(), "SET k=%d %s=%s\n", g_tm.probe_k, s->item, s->value);
        }
        return;
    }
    if (g_tm.trace) {
        fprintf(tm_trace_out(), "SETERR k=%d %s=%s %s\n", g_tm.probe_k, s->item, s->value, rq.err[0] ? rq.err : "the patch has no field write");
    }
    if (!g_tm.set_err_done) {
        g_tm.set_err_done = 1;
        if (g_tm.out_f != NULL) {
            fprintf(g_tm.out_f, "SETERR %s k=%d %s=%s %s\n", g_tm.set_job, g_tm.probe_k, s->item, s->value, rq.err[0] ? rq.err : "the patch has no field write");
            fflush(g_tm.out_f);
        }
        host_log("SETERR %s k=%d %s=%s %s", g_tm.set_job, g_tm.probe_k, s->item, s->value, rq.err[0] ? rq.err : "the patch has no field write");
    }
}

/* the writes of this tick: the set: tokens whose ticks include g_tm.probe_k, and the seton: writes tm_on_play has due */
void tm_set_apply(void) {
    int i;

    if (g_tm.probe_k < 0 || !g_tm.have_snap) {
        return;
    }
    for (i = 0; i < g_tm.set_n; i++) {
        const TM_SET* s = &g_tm.set[i];
        if (g_tm.probe_k >= s->at && (s->len == 0 || g_tm.probe_k < s->at + s->len)) {
            tm_set_write(s, g_tm.probe_k == s->at, s->len > 0 && g_tm.probe_k == s->at + s->len - 1, NULL, 0);
        }
    }
    for (i = 0; i < g_tm.on_due_n; i++) {
        const TM_ON* c = &g_tm.on[g_tm.on_due[i]];
        tm_set_write(&c->set, g_tm.on_due_first[i], g_tm.on_due_last[i], c->text, c->ev_k);
    }
    g_tm.on_due_n = 0;
}

/* The pass must go on: a chain is playing, or one still waits for its event (the pass is cut at TM_PASS_FRAMES_HYPER ticks after
   the input then, and the chains that never fired print `ON <owner> <event> never`). A seton: write that plays on without end (len 0)
   does not hold the pass: only an event it still waits for does. */
int tm_on_live(int f) {
    int i, pending = 0;
    for (i = 0; i < g_tm.on_n; i++) {
        if (g_tm.on[i].playing && (g_tm.on[i].owner != 2 || g_tm.on[i].set.len > 0)) {
            return 1;
        }
        pending |= !g_tm.on[i].fired;
    }
    return pending && f < TM_PASS_FRAMES_HYPER;
}

/* Writes a chain's pad down, a tick at a time (g_tm.rec_buf, g_tm.rec_n ticks), by running its tokens through tm_run_token with tm_tick
   recording (g_tm.rec): the same ticks the text gives as a job's input, but for a second press of a MP / MK (tm_chain_press). `|`
   stands for the comma. Returns 0 with the reason in err when a step is empty or not an input, or the chain is longer than
   TM_ON_TICKS. */
static int tm_on_expand(const char* chain, char* err, size_t errsize) {
    char buf[TM_SETUP];
    char* tok;
    char* save = buf;
    int ok = 1;

    snprintf(buf, sizeof buf, "%s", chain);
    g_tm.rec = g_tm.rec_buf;
    g_tm.rec_n = 0;
    g_tm.rec_over = 0;
    g_tm.in_input = 1;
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
        g_tm.chain_why[0] = 0;
        if (!tm_run_token(tok, 0, 0)) {
            snprintf(err, errsize, "the step '%.20s' is not an input%s%s", tok, g_tm.chain_why[0] ? ": " : "", g_tm.chain_why);
            ok = 0;
        }
    }
    g_tm.in_input = 0;
    g_tm.rec = NULL;
    if (ok && g_tm.rec_over) {
        snprintf(err, errsize, "the chain is longer than %d ticks", TM_ON_TICKS);
        ok = 0;
    }
    return ok;
}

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
int tm_on_parse(const char* tok, TM_ON* c, char* err, size_t errsize) {
    int owner = tok[0] == 'p', ev = -1, fighter = -1, occ = 1, i, delay;
    const char* evtext = tok + (owner ? sizeof TM_TOK_P2ON - 1 : sizeof TM_TOK_ON - 1);
    const char* c1 = strchr(evtext, ':');
    const char* c2 = c1 != NULL ? strchr(c1 + 1, ':') : NULL;
    char evbuf[24], dly[12], reason[96];
    size_t evlen, dlen;

    if (c2 == NULL) {
        snprintf(err, errsize, "setup %.40s: %s<event>:<delay>:<chain>", tok, owner ? TM_TOK_P2ON : TM_TOK_ON);
        return 0;
    }
    evlen = (size_t)(c1 - evtext);
    dlen = (size_t)(c2 - c1 - 1);
    if (evlen == 0 || evlen >= sizeof evbuf || dlen == 0 || dlen >= sizeof dly) {
        snprintf(err, errsize, "setup %.40s: %s<event>:<delay>:<chain>", tok, owner ? TM_TOK_P2ON : TM_TOK_ON);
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
        for (i = 0; i < g_tm.rec_n; i++) {
            if (g_tm.rec_buf[i] != 0u) {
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
            memcpy(c->bits, g_tm.rec_buf, (size_t)c->n * sizeof c->bits[0]);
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
int tm_set_parse(const char* tok, TM_SET* s, TM_ON* c, char* err, size_t errsize) {
    int isev = strncmp(tok, TM_TOK_SETON, sizeof TM_TOK_SETON - 1) == 0, ev = -1, fighter = -1, occ = 1;
    const char* form = isev ? TM_TOK_SETON "<event>:<delay 0 to 3600>:<item>:<value>[:<len 0 to 3600>]" : TM_TOK_SET "<tick 0 to 9999>:<item>:<value>[:<len 0 to 3600>]";
    const char* p = tok + (isev ? sizeof TM_TOK_SETON - 1 : sizeof TM_TOK_SET - 1);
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