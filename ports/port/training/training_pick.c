/*
 * training_pick.c  Picks the teams at training's character select with real inputs, and --training-char
 *
 * training_pick_teams moves each side's cursor on the Dreamcast home grid and presses LP twice per slot (the character,
 * then the assist type), as the measurement's boot (training_measure.c) and --dummy-check do, and runs the game on to the
 * training fight. training_start_on_char is --training-char=XX: the --training boot (training_boot_direct, which carries
 * the options, the button config and the training settings), then this pick with nothing drawn and no sound, so the
 * player lands in the fight on character XX.
 */

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "naomi_host.h"
#include "naomi_input.h"
#include "rd.h"
#include "select_choice.h"
#include "sdl_front.h"
#include "training.h"
#include "training_pick.h"

extern void sdl_audio_step_silent(void);

/* Dreamcast home character select grid (src/ef05_card.c: ef05_home_grid_tbl). The three Abyss fighters are not on it. */
static const int tp_grid[8][8] = {
    { -1, 0x20, 0x1c, 0x38, 0x07, 0x2d, 0x36, -1 },
    { -1, 0x23, 0x02, 0x15, 0x06, 0x39, 0x2e, -1 },
    { 0x27, 0x1f, 0x00, 0x14, 0x16, 0x08, 0x2f, 0x2b },
    { 0x21, 0x1e, 0x01, 0x13, 0x17, 0x09, 0x28, 0x35 },
    { 0x25, 0x37, 0x04, 0x12, 0x0b, 0x0c, 0x29, 0x31 },
    { 0x26, 0x03, 0x22, 0x10, 0x0f, 0x0e, 0x2c, 0x32 },
    { -1, 0x24, 0x05, 0x11, 0x0a, 0x0d, 0x33, -1 },
    { -1, 0x3a, 0x1d, 0x1b, 0x30, 0x2a, 0x34, -1 },
};

int training_grid_find(int char_id, int* out_r, int* out_c) {
    int r, c;
    for (r = 0; r < 8; r++) {
        for (c = 0; c < 8; c++) {
            if (tp_grid[r][c] == char_id) {
                if (out_r != NULL) {
                    *out_r = r;
                }
                if (out_c != NULL) {
                    *out_c = c;
                }
                return 1;
            }
        }
    }
    return 0;
}

static void tp_step(uint32_t p1) {
    HOST_INPUT in;
    memset(&in, 0, sizeof in);
    in.player[0] = p1;
    host_set_input(&in);
    naomi_run_frame();
    sdl_audio_step_silent();
}

const char* training_pick_teams_typed(const int p1_team[3], const int p2_team[3], const int p1_type[3], const int p2_type[3]) {
    const HOST_PROGRAM* prog = board_program();
    MVC2_MATCH_INFO mi;
    int f, side, slot;

    if (prog == NULL || prog->match == NULL || prog->training == NULL) {
        return "missing match or training API";
    }
    for (f = 0; f < 400; f++) {
        memset(&mi, 0, sizeof mi);
        prog->match->get_info(&mi);
        if (mi.in_select) {
            break;
        }
        tp_step(0u);
    }
    if (!mi.in_select) {
        return "did not reach character select";
    }

    for (side = 0; side < 2; side++) {
        const int* team = side == 0 ? p1_team : p2_team;
        for (slot = 0; slot < 3; slot++) {
            int tr = 0, tc = 0, ready = 0, steps = 0, moves = 0;
            uint8_t prev;
            if (!training_grid_find(team[slot], &tr, &tc)) {
                return "unknown char id";
            }
            prog->match->get_info(&mi);
            prev = side == 0 ? mi.p1_char[slot] : mi.p2_char[slot];
            for (f = 0; f < 600; f++) {
                uint8_t cur;
                tp_step((f % 4 == 0) ? JVS_RIGHT : 0u);
                prog->match->get_info(&mi);
                cur = side == 0 ? mi.p1_char[slot] : mi.p2_char[slot];
                if (cur != prev) {
                    prev = cur;
                    if (++moves >= 2) {
                        ready = 1;
                        break;
                    }
                }
            }
            if (!ready) {
                return "cursor did not become responsive";
            }
            while (steps++ < 40) {
                int cr = 0, cc = 0;
                uint8_t cur;
                uint32_t move = 0u;
                prog->match->get_info(&mi);
                cur = side == 0 ? mi.p1_char[slot] : mi.p2_char[slot];
                if ((int)cur == team[slot]) {
                    break;
                }
                if (!training_grid_find((int)cur, &cr, &cc)) {
                    return "cursor landed on unmapped char";
                }
                if (cc != tc && tc >= 1 && tc <= 6) {
                    move = cc < tc ? JVS_RIGHT : JVS_LEFT;
                } else if (cr != tr) {
                    move = cr < tr ? JVS_DOWN : JVS_UP;
                } else if (cc != tc) {
                    move = cc < tc ? JVS_RIGHT : JVS_LEFT;
                }
                tp_step(move);
                tp_step(0u);
            }
            prog->match->get_info(&mi);
            if ((int)(side == 0 ? mi.p1_char[slot] : mi.p2_char[slot]) != team[slot]) {
                return "failed to reach target character";
            }
            tp_step(JVS_B1);
            for (f = 0; f < 30; f++) {
                tp_step(0u);
            }
            {
                /* the assist type (src/select.c sel_pl_pick_type): the plates lie in a row, alpha first, and right walks it; any
                   button decides on the one the cursor is on */
                const int* types = side == 0 ? p1_type : p2_type;
                int t = types != NULL ? types[slot] : 0;
                for (; t > 0; t--) {
                    tp_step(JVS_RIGHT);
                    tp_step(0u);
                }
            }
            tp_step(JVS_B1);
            for (f = 0; f < 24; f++) {
                tp_step(0u);
            }
        }
    }
    for (f = 0; f < 1200 && prog->training->state() != MVC2_TRAINING_FIGHT; f++) {
        tp_step(0u);
    }
    if (prog->training->state() != MVC2_TRAINING_FIGHT) {
        return "did not reach MVC2_TRAINING_FIGHT";
    }
    return NULL;
}

const char* training_pick_teams(const int p1_team[3], const int p2_team[3]) {
    return training_pick_teams_typed(p1_team, p2_team, NULL, NULL);
}

static int start_on_char(const char* arg) {
    int p1_team[3], p2_team[3] = { 0x00, 0x05, 0x27 };
    int id = -1, saved_discard;
    uint64_t t0 = (uint64_t)SDL_GetTicks();
    const char* why;
    const HOST_PROGRAM* prog = board_program();

    if (prog == NULL || prog->training == NULL || !training_boot_direct()) {
        host_log("training: direct launch failed");
        return 0;
    }
    if (arg != NULL && isxdigit((unsigned char)arg[0])) {
        char* end = NULL;
        long v = strtol(arg, &end, 16);
        if (end != NULL && *end == 0 && v >= 0 && v <= 0x3a) {
            id = (int)v;
        }
    }
    if (id < 0) {
        host_log("training: --training-char=%s is not a character id (hex, 00 to 3a); left at the character select",
                 arg != NULL ? arg : "");
        return 0;
    }
    if (!training_grid_find(id, NULL, NULL)) {
        host_log("training: character %02x is not on the select grid; left at the character select", id);
        return 0;
    }
    /* the measurement's default partners (training_measure_run_cli) */
    p1_team[0] = id;
    p1_team[1] = id == 0x00 ? 0x05 : 0x00;
    p1_team[2] = id == 0x27 ? 0x06 : 0x27;
    saved_discard = rd_discard;
    rd_discard = 1;
    why = training_pick_teams(p1_team, p2_team);
    rd_discard = saved_discard;
    if (why != NULL) {
        host_log("training: could not pick character %02x (%s); the game is left where the pick stopped", id, why);
        return 0;
    }
    host_log("training: started on character %02x (%u ms)", id, (unsigned)((uint64_t)SDL_GetTicks() - t0));
    return 1;
}

int training_start_on_char(const char* arg) {
    int ok;
    select_choice_steer(1);     /* the pick walks tp_grid, whatever screen is chosen */
    ok = start_on_char(arg);
    select_choice_steer(0);
    return ok;
}
