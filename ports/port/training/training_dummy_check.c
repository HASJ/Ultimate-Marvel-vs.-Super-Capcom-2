/*
 * training_dummy_check.c  Headless CLI self-test for Milestone 4 (--dummy-check):
 *   - Menu layout & render bounds (Page 0 + Page 3 sub-pages A/B/C)
 *   - Recordings & reversals (all 8 slots, .mvc2d tmpdir export/import, ON_TECH, plus the suite in training_dummy_rec_check.c)
 *   - Scripted dummy controller (Guard modes + crossup, Pushblock, Air Tech, Ground Tech, Incoming, V-Counter, Assists)
 *   - All 10 MVC2_CS_* character states in live fights across selected teams
 *   - Hotkeys, MVC2_TRAINING_KEYS, HUD indicator, and strict playback/non-fight isolation
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define DC_MKDIR(p) _mkdir(p)
#define DC_RMDIR(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define DC_MKDIR(p) mkdir((p), 0755)
#define DC_RMDIR(p) rmdir(p)
#endif

#include "training.h"
#include "training_dummy.h"
#include "training_dummy_rec.h"
#include "menu_sdl.h"
#include "naomi_host.h"
#include "naomi_input.h"
#include "patch_dll.h"
#include "rd.h"
#include "replay.h"
#include "savestate.h"
#include "sdl_front.h"

extern void sdl_audio_step_silent(void);

#define DC_TMP_DIR "dummy_check_tmp"
#define DC_TMP_REP "dummy_check_tmp.mvc2r"

/* Dreamcast home character select grid (src/ef05_card.c: ef05_home_grid_tbl) */
static const int dc_home_grid[8][8] = {
    { -1, 0x20, 0x1c, 0x38, 0x07, 0x2d, 0x36, -1 },
    { -1, 0x23, 0x02, 0x15, 0x06, 0x39, 0x2e, -1 },
    { 0x27, 0x1f, 0x00, 0x14, 0x16, 0x08, 0x2f, 0x2b },
    { 0x21, 0x1e, 0x01, 0x13, 0x17, 0x09, 0x28, 0x35 },
    { 0x25, 0x37, 0x04, 0x12, 0x0b, 0x0c, 0x29, 0x31 },
    { 0x26, 0x03, 0x22, 0x10, 0x0f, 0x0e, 0x2c, 0x32 },
    { -1, 0x24, 0x05, 0x11, 0x0a, 0x0d, 0x33, -1 },
    { -1, 0x3a, 0x1d, 0x1b, 0x30, 0x2a, 0x34, -1 },
};

static int dc_fail(const char* name, const char* why) {
    host_log("DUMMY_CHECK FAIL %s: %s", name, why);
    return 1;
}

static void step_raw(uint32_t p1, uint32_t p2) {
    HOST_INPUT in;
    memset(&in, 0, sizeof in);
    in.player[0] = p1;
    in.player[1] = p2;
    host_set_input(&in);
    naomi_run_frame();
    sdl_audio_step_silent();
}

static void step_dummy(uint32_t p1, uint32_t p2, HOST_INPUT* out_in) {
    HOST_INPUT in;
    memset(&in, 0, sizeof in);
    in.player[0] = p1;
    in.player[1] = p2;
    training_tick();
    training_dummy_tick();
    training_dummy_apply_p2_input(&in);
    host_set_input(&in);
    naomi_run_frame();
    sdl_audio_step_silent();
    if (out_in != NULL) {
        *out_in = in;
    }
}

static int reset_place(const MVC2_TRAINING_API* api, int place, int swap) {
    int f;
    api->request_reset(place, swap);
    training_run_pending_reset();
    for (f = 0; f < 300; f++) {
        step_dummy(0u, 0u, NULL);
        if (f >= 9 && api->state() == MVC2_TRAINING_FIGHT && !api->reset_pending()) {
            return 1;
        }
    }
    host_log("DUMMY_CHECK reset timeout state=%d pending=%d", api->state(), api->reset_pending());
    return 0;
}

static int find_grid_pos(int char_id, int* out_r, int* out_c) {
    int r, c;
    for (r = 0; r < 8; r++) {
        for (c = 0; c < 8; c++) {
            if (dc_home_grid[r][c] == char_id) {
                *out_r = r;
                *out_c = c;
                return 1;
            }
        }
    }
    return 0;
}

/* Boot canonically into training select and choose exact 3v3 teams via real inputs. */
int dummy_check_boot_teams(const int p1_team[3], const int p2_team[3]) {
    const HOST_PROGRAM* prog;
    const MVC2_TRAINING_API* api;
    MVC2_MATCH_INFO mi;
    int f, side, slot;

    if (!replay_boot_canonical_match(patch_dll_active_id(), 1u, 946684800LL, MVC2R_START_FIGHT)) {
        return dc_fail("boot_select", "canonical boot failed");
    }
    prog = board_program();
    if (prog == NULL || prog->match == NULL || prog->training == NULL) {
        return dc_fail("boot_select", "missing match or training API");
    }
    api = prog->training;
    rd_discard = 1;
    training_clear_slots();
    training_dummy_set_defaults();
    training_dummy_reset_runtime(1);

    for (f = 0; f < 400; f++) {
        memset(&mi, 0, sizeof mi);
        prog->match->get_info(&mi);
        if (mi.in_select) {
            break;
        }
        step_raw(0u, 0u);
    }
    if (!mi.in_select) {
        return dc_fail("boot_select", "did not reach character select");
    }

    for (side = 0; side < 2; side++) {
        const int* team = (side == 0) ? p1_team : p2_team;
        for (slot = 0; slot < 3; slot++) {
            int tr = 0, tc = 0, ready = 0, steps = 0, moves = 0;
            uint8_t prev_ch;
            if (!find_grid_pos(team[slot], &tr, &tc)) {
                return dc_fail("boot_select", "unknown char id");
            }
            /* Wait until sel_pl_pick_char responds to P1 directional input (P1 picks both teams in training) */
            prog->match->get_info(&mi);
            prev_ch = (side == 0) ? mi.p1_char[slot] : mi.p2_char[slot];
            for (f = 0; f < 600; f++) {
                uint32_t dir = (f % 4 == 0) ? JVS_RIGHT : 0u;
                uint8_t cur;
                step_raw(dir, 0u);
                prog->match->get_info(&mi);
                cur = (side == 0) ? mi.p1_char[slot] : mi.p2_char[slot];
                if (cur != prev_ch) {
                    prev_ch = cur;
                    moves++;
                    if (moves >= 2) {
                        ready = 1;
                        break;
                    }
                }
            }
            if (!ready) {
                host_log("DUMMY_CHECK boot_select timeout side=%d slot=%d r0=%u r1=%u",
                         side, slot, mi.routine_0, mi.routine_1);
                return dc_fail("boot_select", "cursor did not become responsive");
            }

            /* Navigate cursor to (tr, tc) */
            while (steps++ < 40) {
                int cr = 0, cc = 0;
                uint8_t cur;
                uint32_t move = 0u;
                prog->match->get_info(&mi);
                cur = (side == 0) ? mi.p1_char[slot] : mi.p2_char[slot];
                if ((int)cur == team[slot]) {
                    break;
                }
                if (!find_grid_pos((int)cur, &cr, &cc)) {
                    return dc_fail("boot_select", "cursor landed on unmapped char");
                }
                if (cc != tc && tc >= 1 && tc <= 6) {
                    move = (cc < tc) ? JVS_RIGHT : JVS_LEFT;
                } else if (cr != tr) {
                    move = (cr < tr) ? JVS_DOWN : JVS_UP;
                } else if (cc != tc) {
                    move = (cc < tc) ? JVS_RIGHT : JVS_LEFT;
                }
                step_raw(move, 0u);
                step_raw(0u, 0u);
            }
            prog->match->get_info(&mi);
            if ((int)((side == 0) ? mi.p1_char[slot] : mi.p2_char[slot]) != team[slot]) {
                host_log("DUMMY_CHECK select mismatch side=%d slot=%d got=0x%02x want=0x%02x",
                         side, slot, (unsigned)((side == 0) ? mi.p1_char[slot] : mi.p2_char[slot]),
                         (unsigned)team[slot]);
                return dc_fail("boot_select", "failed to reach target character");
            }
            /* Confirm character, wait for assist selection, confirm Alpha assist */
            step_raw(JVS_B1, 0u);
            for (f = 0; f < 30; f++) {
                step_raw(0u, 0u);
            }
            step_raw(JVS_B1, 0u);
            for (f = 0; f < 24; f++) {
                step_raw(0u, 0u);
            }
        }
    }

    for (f = 0; f < 1200 && api->state() != MVC2_TRAINING_FIGHT; f++) {
        step_raw(0u, 0u);
    }
    if (api->state() != MVC2_TRAINING_FIGHT) {
        return dc_fail("boot_select", "did not reach MVC2_TRAINING_FIGHT after selection");
    }
    training_tick();
    return 0;
}

/* ---- Suite 1: Menu layout & render ---- */
static int check_menu_layout_and_render(void) {
    size_t sz = (size_t)RD_WIDTH * (size_t)RD_HEIGHT;
    uint32_t* buf = (uint32_t*)malloc(sz * sizeof(uint32_t));
    int p, s;

    if (buf == NULL) {
        return dc_fail("menu_layout", "out of memory");
    }
    if (!menu_check_layout()) {
        free(buf);
        return dc_fail("menu_layout", "menu_check_layout() failed");
    }
    for (p = 0; p <= 2; p++) {
        int b = menu_test_bottom(p);
        if (b <= 0 || b > RD_HEIGHT) {
            free(buf);
            return dc_fail("menu_layout", "page 0..2 bottom > 480");
        }
    }
    for (s = 0; s < 3; s++) {
        int b = menu_dummy_bottom(s);
        size_t i;
        int has_text = 0;
        if (b <= 0 || b > RD_HEIGHT) {
            free(buf);
            return dc_fail("menu_layout", "page 3 subpage bottom > 480");
        }
        memset(buf, 0, sz * sizeof(uint32_t));
        menu_dummy_test_render(s, buf);
        for (i = 0; i < sz; i++) {
            if (buf[i] == 0xFFFFFFFFu || buf[i] == 0xFFFFE040u) {
                has_text = 1;
                break;
            }
        }
        if (!has_text) {
            free(buf);
            return dc_fail("menu_layout", "page 3 subpage rendered no text");
        }
    }
    free(buf);
    host_log("DUMMY_CHECK PASS menu_layout (p0=%d subA=%d subB=%d subC=%d)",
             menu_test_bottom(0), menu_dummy_bottom(0), menu_dummy_bottom(1), menu_dummy_bottom(2));
    return 0;
}

/* ---- Suite 2: 8-slot .mvc2d tmpdir roundtrip + ON_TECH reversal ---- */
static int check_rec_8slots_and_ontech(void) {
    const MVC2_TRAINING_API* api = training_api();
    MVC2_TRAINING_SNAPSHOT snap;
    MVC2_TR_DUMMY_INFO info;
    int s, f, saw_tech = 0, saw_rev = 0;
    char path[128];

    if (DC_MKDIR(DC_TMP_DIR) != 0) {
        /* If stale dir existed from a crashed run, proceed and clean it */
    }
    for (s = 0; s < TDREC_SLOTS; s++) {
        uint32_t seq[4];
        seq[0] = (uint32_t)(JVS_DOWN | (s & 1 ? JVS_LEFT : JVS_RIGHT));
        seq[1] = JVS_B1 << (s % 4);
        seq[2] = HOST_DASH;
        seq[3] = 0u;
        if (!training_dummy_rec_slot_set(s, seq, 4)) {
            return dc_fail("rec_8slots", "slot_set failed");
        }
        if (!training_dummy_rec_slot_path(s, DC_TMP_DIR, path, sizeof path)) {
            return dc_fail("rec_8slots", "slot_path failed");
        }
        if (!training_dummy_rec_export_to(s, path)) {
            return dc_fail("rec_8slots", "export_to failed");
        }
        training_dummy_rec_slot_clear(s);
        if (!training_dummy_rec_slot_empty(s)) {
            return dc_fail("rec_8slots", "slot not empty after clear");
        }
        if (!training_dummy_rec_import_from(s, path) || training_dummy_rec_slot_frames(s) != 4 ||
            training_dummy_rec_slot_frame(s, 0) != seq[0] || training_dummy_rec_slot_frame(s, 1) != seq[1]) {
            remove(path);
            return dc_fail("rec_8slots", "import_from mismatch");
        }
        remove(path);
        training_dummy_rec_slot_clear(s);
    }
    DC_RMDIR(DC_TMP_DIR);

    /* ON_TECH reversal test */
    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) {
        return dc_fail("rec_ontech", "reset failed");
    }
    {
        uint32_t lp[2] = { JVS_B1, 0u };
        training_dummy_rec_slot_set(0, lp, 2);
        training_dummy_rec_set_opt(TDREC_OPT_SLOT, 0);
        training_dummy_rec_set_opt(TDREC_OPT_MODE, TDREC_MODE_ONCE);
        training_dummy_rec_set_opt(TDREC_OPT_TIMING, TDREC_TIMING_INSTANT);
        training_dummy_rec_set_opt(TDREC_OPT_TRIGGER, TDREC_TRIG_ON_TECH);
        training_dummy_set_opt(TDUMMY_OPT_GROUND_TECH, TDUMMY_GROUND_TECH_ROLL);
    }
    for (f = 0; f < 260; f++) {
        uint32_t p1 = 0u;
        int dwn;
        const MVC2_TR_FIGHTER* df;
        const MVC2_TR_DUMMY_FIGHTER* ex;
        api->get_snapshot(&snap);
        api->get_dummy_info(&info);
        dwn = snap.sides[info.dummy_side].point_work_no;
        df = &snap.fighters[dwn];
        ex = &info.fighters[dwn];
        if (df->routine_1 == 0 && df->act_st == 17 && ex->routine_2 == 2) {
            saw_tech = 1;
        }
        if (saw_tech && (training_dummy_rec_state() == TDREC_PLAYING || df->act_st == 20)) {
            saw_rev = 1;
            break;
        }
        if (!saw_tech) {
            const MVC2_TR_FIGHTER* pf = &snap.fighters[snap.sides[info.player_side].point_work_no];
            float dist = fabsf(pf->x - df->x);
            if (dist > 95.0f) {
                p1 = (pf->x < df->x) ? JVS_RIGHT : JVS_LEFT;
            } else if ((f % 6) == 0) {
                p1 = JVS_DOWN | JVS_B5; /* sweep */
            }
        }
        step_dummy(p1, 0u, NULL);
    }
    training_dummy_rec_cancel();
    training_dummy_rec_slot_clear(0);
    training_dummy_rec_set_opt(TDREC_OPT_TRIGGER, TDREC_TRIG_MANUAL);
    training_dummy_set_defaults();
    if (!saw_tech || !saw_rev) {
        host_log("DUMMY_CHECK ontech: saw_tech=%d saw_rev=%d", saw_tech, saw_rev);
        return dc_fail("rec_ontech", "ON_TECH reversal did not trigger");
    }
    host_log("DUMMY_CHECK PASS rec_8slots_and_ontech");
    return 0;
}

/* ---- Suite 3: Scripted controller ---- */
static int walk_close_and_attack(const MVC2_TRAINING_API* api, uint32_t atk_bits, int max_frames,
                                 int* out_block, int* out_hit) {
    MVC2_TRAINING_SNAPSHOT snap;
    MVC2_TR_DUMMY_INFO info;
    int f, blocked = 0, hit = 0;

    for (f = 0; f < max_frames; f++) {
        uint32_t p1 = 0u;
        int dwn, pwn;
        const MVC2_TR_FIGHTER *df, *pf;
        api->get_snapshot(&snap);
        api->get_dummy_info(&info);
        dwn = snap.sides[info.dummy_side].point_work_no;
        pwn = snap.sides[info.player_side].point_work_no;
        df = &snap.fighters[dwn];
        pf = &snap.fighters[pwn];
        if (df->in_blockstun) {
            blocked = 1;
            break;
        }
        if (df->in_hitstun) {
            hit = 1;
            break;
        }
        if (fabsf(pf->x - df->x) > 95.0f) {
            p1 = (pf->x < df->x) ? JVS_RIGHT : JVS_LEFT;
        } else if ((f % 4) == 0) {
            p1 = atk_bits;
        }
        step_dummy(p1, 0u, NULL);
    }
    *out_block = blocked;
    *out_hit = hit;
    if (!blocked && !hit) {
        api->get_snapshot(&snap);
        api->get_dummy_info(&info);
        host_log("DUMMY_CHECK walk_close timeout atk=0x%x dist=%.2f p_act=%d d_act=%d",
                 atk_bits,
                 fabsf(snap.fighters[snap.sides[info.player_side].point_work_no].x -
                       snap.fighters[snap.sides[info.dummy_side].point_work_no].x),
                 snap.fighters[snap.sides[info.player_side].point_work_no].act_st,
                 snap.fighters[snap.sides[info.dummy_side].point_work_no].act_st);
    }
    return blocked || hit;
}

static int check_scripted_controller(void) {
    const MVC2_TRAINING_API* api = training_api();
    MVC2_TRAINING_SNAPSHOT snap;
    MVC2_TR_DUMMY_INFO info;
    int f, blk = 0, hit = 0;

    /* 1. Guard: STAND blocks standing LP */
    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) return dc_fail("guard_stand", "reset");
    training_dummy_set_defaults();
    training_dummy_set_opt(TDUMMY_OPT_GUARD, TDUMMY_GUARD_STAND);
    if (!walk_close_and_attack(api, JVS_B1, 120, &blk, &hit) || !blk || hit) {
        return dc_fail("guard_stand", "standing guard did not block LP");
    }

    /* 2. Guard: CROUCH blocks cr.LK */
    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) return dc_fail("guard_crouch", "reset");
    training_dummy_set_opt(TDUMMY_OPT_GUARD, TDUMMY_GUARD_CROUCH);
    if (!walk_close_and_attack(api, JVS_DOWN | JVS_B4, 120, &blk, &hit) || !blk || hit) {
        return dc_fail("guard_crouch", "crouch guard did not block cr.LK");
    }

    /* 3. Guard: AUTO blocks low (cr.LK) AND overhead jump-in (j.LK) */
    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) return dc_fail("guard_auto_low", "reset");
    training_dummy_set_opt(TDUMMY_OPT_GUARD, TDUMMY_GUARD_AUTO);
    if (!walk_close_and_attack(api, JVS_DOWN | JVS_B4, 120, &blk, &hit) || !blk || hit) {
        return dc_fail("guard_auto_low", "auto guard did not block cr.LK");
    }
    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) return dc_fail("guard_auto_air", "reset");
    blk = 0; hit = 0;
    {
        float max_y = 0.0f;
        int atk_sent = 0;
        for (f = 0; f < 120; f++) {
            uint32_t p1 = 0u;
            api->get_snapshot(&snap);
            api->get_dummy_info(&info);
            {
                const MVC2_TR_FIGHTER* df = &snap.fighters[snap.sides[info.dummy_side].point_work_no];
                const MVC2_TR_FIGHTER* pf = &snap.fighters[snap.sides[info.player_side].point_work_no];
                if (df->in_blockstun) { blk = 1; break; }
                if (df->in_hitstun) { hit = 1; break; }
                if (pf->y > max_y) max_y = pf->y;
                if (f < 2) {
                    p1 = JVS_UP | JVS_RIGHT;
                } else if (!atk_sent && pf->y > 20.0f && max_y > 60.0f && pf->y < max_y - 10.0f) {
                    p1 = JVS_B5; /* j.HK on descent */
                    atk_sent = 1;
                } else if (f > 45 && pf->y <= 0.5f && (f % 4) == 0) {
                    /* fallback check if j.HK already whiffed: shouldn't happen, but keep clean */
                }
            }
            step_dummy(p1, 0u, NULL);
        }
    }
    if (!blk || hit) {
        host_log("DUMMY_CHECK guard_auto_air: blk=%d hit=%d", blk, hit);
        return dc_fail("guard_auto_air", "auto guard did not block airborne jump-in");
    }

    /* 4. Guard: AFTER_FIRST_STAND & AFTER_FIRST_CROUCH */
    {
        int mode_idx;
        int modes[2] = { TDUMMY_GUARD_AFTER_FIRST_STAND, TDUMMY_GUARD_AFTER_FIRST_CROUCH };
        for (mode_idx = 0; mode_idx < 2; mode_idx++) {
            uint32_t atk = (mode_idx == 0) ? JVS_B1 : (JVS_DOWN | JVS_B4);
            if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) return dc_fail("guard_after_hit", "reset");
            training_dummy_set_opt(TDUMMY_OPT_GUARD, modes[mode_idx]);
            if (!walk_close_and_attack(api, atk, 120, &blk, &hit) || !hit || blk) {
                return dc_fail("guard_after_hit", "first hit was not unblocked");
            }
            /* Wait for hitstun end without reaching reset threshold, then attack again -> must block */
            for (f = 0; f < 40; f++) {
                api->get_snapshot(&snap);
                if (!snap.fighters[snap.sides[1].point_work_no].in_hitstun &&
                    snap.fighters[snap.sides[1].point_work_no].actionable) {
                    break;
                }
                step_dummy(0u, 0u, NULL);
            }
            if (!walk_close_and_attack(api, atk, 80, &blk, &hit) || !blk || hit) {
                host_log("DUMMY_CHECK guard_after_hit mode=%d blk=%d hit=%d", modes[mode_idx], blk, hit);
                return dc_fail("guard_after_hit", "did not guard after first hit");
            }
            /* Wait >= 55 neutral frames so after_hit resets, then attack must hit again */
            for (f = 0; f < 75; f++) step_dummy(0u, 0u, NULL);
            if (!walk_close_and_attack(api, atk, 80, &blk, &hit) || !hit || blk) {
                return dc_fail("guard_after_hit", "did not reset to unguarded after neutral window");
            }
        }
    }

    /* 5. Dynamic facing crossup */
    if (!reset_place(api, MVC2_TRAINING_PLACE_CENTER, 0)) return dc_fail("guard_crossup", "reset");
    training_dummy_set_opt(TDUMMY_OPT_GUARD, TDUMMY_GUARD_STAND);
    {
        int crossed = 0, cross_blk = 0, jump_frames = 0;
        for (f = 0; f < 240; f++) {
            HOST_INPUT in;
            uint32_t p1 = 0u;
            const MVC2_TR_FIGHTER *df, *pf;
            api->get_snapshot(&snap);
            api->get_dummy_info(&info);
            df = &snap.fighters[snap.sides[info.dummy_side].point_work_no];
            pf = &snap.fighters[snap.sides[info.player_side].point_work_no];
            if (!crossed) {
                if (pf->y <= 0.5f && fabsf(pf->x - df->x) > 120.0f && pf->x < df->x) {
                    p1 = JVS_RIGHT;
                } else if (jump_frames < 2 || (pf->y > 0.5f && pf->x <= df->x + 35.0f)) {
                    p1 = JVS_UP | JVS_RIGHT;
                    jump_frames++;
                } else if (pf->x > df->x + 25.0f) {
                    crossed = 1;
                }
            } else {
                if (df->in_blockstun) {
                    cross_blk = 1;
                    break;
                }
                if (pf->y <= 0.5f) {
                    if (fabsf(pf->x - df->x) > 95.0f) {
                        p1 = (pf->x > df->x) ? JVS_LEFT : JVS_RIGHT;
                    } else if ((f % 4) == 0) {
                        p1 = JVS_B1;
                    }
                }
            }
            step_dummy(p1, 0u, &in);
            if (crossed && pf->x > df->x + 30.0f && df->y <= 0.5f && (in.player[info.dummy_side] & (JVS_LEFT | JVS_RIGHT)) != 0u) {
                /* Once P1 is on the right of P2, dummy's guard back must be JVS_LEFT (away from P1) */
                if ((in.player[info.dummy_side] & JVS_LEFT) == 0u) {
                    return dc_fail("guard_crossup", "dummy held wrong guard dir after crossup");
                }
            }
        }
        if (!crossed || !cross_blk) {
            host_log("DUMMY_CHECK crossup: crossed=%d cross_blk=%d", crossed, cross_blk);
            return dc_fail("guard_crossup", "crossup block did not occur");
        }
    }

    /* 6. Pushblock (INSTANT and LATE) */
    {
        int pb_mode;
        int pb_modes[2] = { TDUMMY_PB_INSTANT, TDUMMY_PB_LATE };
        for (pb_mode = 0; pb_mode < 2; pb_mode++) {
            int saw_pb_btn = 0, pb_delay_frames = 0, can_pb_started = 0;
            if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) return dc_fail("pushblock", "reset");
            training_dummy_set_defaults();
            training_dummy_set_opt(TDUMMY_OPT_GUARD, TDUMMY_GUARD_STAND);
            training_dummy_set_opt(TDUMMY_OPT_PUSHBLOCK, pb_modes[pb_mode]);
            for (f = 0; f < 140; f++) {
                HOST_INPUT in;
                uint32_t p1 = 0u;
                int dwn, pwn;
                api->get_snapshot(&snap);
                api->get_dummy_info(&info);
                dwn = snap.sides[info.dummy_side].point_work_no;
                pwn = snap.sides[info.player_side].point_work_no;
                if (info.fighters[dwn].can_pushblock && !can_pb_started) {
                    can_pb_started = 1;
                    pb_delay_frames = 0;
                }
                if (!can_pb_started) {
                    if (fabsf(snap.fighters[pwn].x - snap.fighters[dwn].x) > 95.0f) {
                        p1 = JVS_RIGHT;
                    } else if ((f % 4) == 0) {
                        p1 = JVS_B2; /* HP for longer blockstun so LATE has room */
                    }
                }
                step_dummy(p1, 0u, &in);
                if (can_pb_started) {
                    if ((in.player[info.dummy_side] & (JVS_B1 | JVS_B2)) == (uint32_t)(JVS_B1 | JVS_B2)) {
                        saw_pb_btn = 1;
                        break;
                    }
                    pb_delay_frames++;
                }
            }
            if (!saw_pb_btn || (pb_mode == 0 && pb_delay_frames != 0) || (pb_mode == 1 && pb_delay_frames < 2)) {
                host_log("DUMMY_CHECK pb mode=%d saw=%d delay=%d", pb_mode, saw_pb_btn, pb_delay_frames);
                return dc_fail("pushblock", "pushblock did not trigger with expected timing");
            }
        }
    }

    /* 7. Air Tech (FORWARD & BACK) */
    {
        int at_mode;
        int at_modes[2] = { TDUMMY_AIR_TECH_FORWARD, TDUMMY_AIR_TECH_BACK };
        for (at_mode = 0; at_mode < 2; at_mode++) {
            int saw_can = 0, saw_dir = 0, saw_recov = 0;
            if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) return dc_fail("air_tech", "reset");
            training_dummy_set_defaults();
            training_dummy_set_opt(TDUMMY_OPT_AIR_TECH, at_modes[at_mode]);
            for (f = 0; f < 160; f++) {
                HOST_INPUT in;
                uint32_t p1 = 0u;
                int dwn, pwn;
                api->get_snapshot(&snap);
                api->get_dummy_info(&info);
                dwn = snap.sides[info.dummy_side].point_work_no;
                pwn = snap.sides[info.player_side].point_work_no;
                if (info.fighters[dwn].can_air_tech) saw_can = 1;
                if (snap.fighters[dwn].routine_1 == 0 && snap.fighters[dwn].act_st == 15) {
                    saw_recov = 1;
                    break;
                }
                if (fabsf(snap.fighters[pwn].x - snap.fighters[dwn].x) > 95.0f) {
                    p1 = JVS_RIGHT;
                } else if (!saw_can && (f % 10) < 3) {
                    p1 = JVS_DOWN | JVS_B2; /* launcher */
                }
                step_dummy(p1, 0u, &in);
                if (info.fighters[dwn].can_air_tech) {
                    uint32_t want_dir = (snap.fighters[dwn].dir != 0)
                                            ? (at_mode == 0 ? JVS_RIGHT : JVS_LEFT)
                                            : (at_mode == 0 ? JVS_LEFT : JVS_RIGHT);
                    if ((in.player[info.dummy_side] & want_dir) == want_dir) {
                        saw_dir = 1;
                    }
                }
            }
            if (!saw_can || !saw_dir || !saw_recov) {
                host_log("DUMMY_CHECK air_tech mode=%d can=%d dir=%d recov=%d", at_mode, saw_can, saw_dir, saw_recov);
                return dc_fail("air_tech", "air tech failed");
            }
        }
    }

    /* 8. Ground Tech (ROLL) */
    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) return dc_fail("ground_tech", "reset");
    training_dummy_set_defaults();
    training_dummy_set_opt(TDUMMY_OPT_GROUND_TECH, TDUMMY_GROUND_TECH_ROLL);
    {
        int saw_roll = 0;
        for (f = 0; f < 160; f++) {
            uint32_t p1 = 0u;
            int dwn, pwn;
            api->get_snapshot(&snap);
            api->get_dummy_info(&info);
            dwn = snap.sides[info.dummy_side].point_work_no;
            pwn = snap.sides[info.player_side].point_work_no;
            if (snap.fighters[dwn].routine_1 == 0 && snap.fighters[dwn].act_st == 17 &&
                info.fighters[dwn].routine_2 == 2) {
                saw_roll = 1;
                break;
            }
            if (fabsf(snap.fighters[pwn].x - snap.fighters[dwn].x) > 95.0f) {
                p1 = JVS_RIGHT;
            } else if ((f % 6) == 0) {
                p1 = JVS_DOWN | JVS_B5;
            }
            step_dummy(p1, 0u, NULL);
        }
        if (!saw_roll) {
            return dc_fail("ground_tech", "ground tech roll did not occur");
        }
    }

    /* 9. Variable Counter (build 1 meter bar on P2 guard, then trigger TDUMMY_VC_A1) */
    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) return dc_fail("vcounter", "reset");
    training_dummy_set_defaults();
    training_dummy_set_opt(TDUMMY_OPT_GUARD, TDUMMY_GUARD_STAND);
    {
        int vc_done = 0, initial_p2_wn;
        api->get_snapshot(&snap);
        initial_p2_wn = snap.sides[1].point_work_no;
        for (f = 0; f < 450; f++) {
            uint32_t p1 = 0u;
            api->get_snapshot(&snap);
            api->get_dummy_info(&info);
            if (snap.sides[info.dummy_side].gauge_level >= 1 &&
                tdummy_cfg.vcounter == TDUMMY_VC_OFF) {
                training_dummy_set_opt(TDUMMY_OPT_VCOUNTER, TDUMMY_VC_A1);
            }
            if (tdummy_cfg.vcounter == TDUMMY_VC_A1 && snap.sides[info.dummy_side].point_work_no != initial_p2_wn) {
                vc_done = 1;
                break;
            }
            if (fabsf(snap.fighters[snap.sides[info.player_side].point_work_no].x -
                      snap.fighters[snap.sides[info.dummy_side].point_work_no].x) > 95.0f) {
                p1 = JVS_RIGHT;
            } else if ((f % 6) == 0) {
                p1 = JVS_B2; /* heavy punch builds meter on guard */
            }
            step_dummy(p1, 0u, NULL);
        }
        if (!vc_done) {
            return dc_fail("vcounter", "variable counter did not tag in");
        }
    }

    /* 10. Assist Calls (Alpha / Beta / Gamma) */
    {
        int atype;
        for (atype = TDUMMY_ATYPE_ALPHA; atype <= TDUMMY_ATYPE_GAMMA; atype++) {
            int saw_assist = 0;
            if (!reset_place(api, MVC2_TRAINING_PLACE_CENTER, 0)) return dc_fail("assist_call", "reset");
            training_dummy_set_defaults();
            training_dummy_set_opt(TDUMMY_OPT_ASSIST_SLOT, TDUMMY_ASSIST_A1);
            training_dummy_set_opt(TDUMMY_OPT_ASSIST_TYPE, atype);
            training_dummy_set_opt(TDUMMY_OPT_ASSIST_TRIG, TDUMMY_ATRIG_ALWAYS);
            for (f = 0; f < 40; f++) {
                int a1wn;
                step_dummy(0u, 0u, NULL);
                api->get_snapshot(&snap);
                a1wn = snap.sides[1].assist1_work_no;
                if (a1wn < 6 && snap.fighters[a1wn].active_slot && snap.fighters[a1wn].team_type == 8) {
                    saw_assist = 1;
                    break;
                }
            }
            if (!saw_assist) {
                host_log("DUMMY_CHECK assist atype=%d failed", atype);
                return dc_fail("assist_call", "assist did not come out");
            }
        }
    }

    /* 11. Incoming (Snapback P2 point char out, verify TDUMMY_INC_BLOCK on incoming partner) */
    if (!reset_place(api, MVC2_TRAINING_PLACE_CENTER, 0)) return dc_fail("incoming", "reset");
    training_dummy_set_defaults();
    training_dummy_set_opt(TDUMMY_OPT_INCOMING, TDUMMY_INC_BLOCK);
    {
        int saw_inc = 0, saw_inc_guard = 0, initial_p2_wn, snap_step = 0;
        api->get_snapshot(&snap);
        initial_p2_wn = snap.sides[1].point_work_no;
        for (f = 0; f < 500; f++) {
            HOST_INPUT in;
            uint32_t p1 = 0u;
            int dwn, pwn;
            float dist;
            api->get_snapshot(&snap);
            api->get_dummy_info(&info);
            dwn = snap.sides[info.dummy_side].point_work_no;
            pwn = snap.sides[info.player_side].point_work_no;
            dist = fabsf(snap.fighters[pwn].x - snap.fighters[dwn].x);
            if (dwn != initial_p2_wn && info.fighters[dwn].incoming) {
                saw_inc = 1;
            }
            if (!saw_inc) {
                if (snap_step == 1) {
                    p1 = JVS_DOWN | JVS_RIGHT;
                    snap_step = 2;
                } else if (snap_step == 2) {
                    p1 = JVS_RIGHT | JVS_B3;
                    snap_step = 0;
                } else if (dist > 95.0f) {
                    p1 = (snap.fighters[pwn].x < snap.fighters[dwn].x) ? JVS_RIGHT : JVS_LEFT;
                } else if (snap.sides[info.player_side].gauge_level >= 1 &&
                           snap.fighters[pwn].actionable &&
                           !snap.fighters[dwn].in_hitstun &&
                           !snap.fighters[dwn].in_blockstun) {
                    p1 = JVS_DOWN;
                    snap_step = 1;
                } else if ((f % 4) == 0) {
                    p1 = JVS_B2;
                }
            }
            step_dummy(p1, 0u, &in);
            if (saw_inc && (in.player[info.dummy_side] & (JVS_LEFT | JVS_RIGHT)) != 0u) {
                saw_inc_guard = 1;
                break;
            }
        }
        if (!saw_inc || !saw_inc_guard) {
            host_log("DUMMY_CHECK incoming: saw_inc=%d saw_guard=%d", saw_inc, saw_inc_guard);
            return dc_fail("incoming", "incoming dummy block did not fire");
        }
    }

    training_dummy_set_defaults();
    training_dummy_reset_runtime(0);
    host_log("DUMMY_CHECK PASS scripted_controller");
    return 0;
}

/* ---- Suite 4: All 10 MVC2_CS_* Character States ---- */
static int tag_to_char(const MVC2_TRAINING_API* api, int side, int target_char) {
    MVC2_TRAINING_SNAPSHOT snap;
    int f, slot = -1;
    uint32_t tag_btn = 0u;

    api->get_snapshot(&snap);
    if ((int)snap.fighters[snap.sides[side].point_work_no].char_no == target_char) {
        return 1;
    }
    if (snap.sides[side].assist1_work_no < 6 &&
        (int)snap.fighters[snap.sides[side].assist1_work_no].char_no == target_char) {
        slot = 1;
        tag_btn = JVS_B1 | JVS_B4;
    } else if (snap.sides[side].assist2_work_no < 6 &&
               (int)snap.fighters[snap.sides[side].assist2_work_no].char_no == target_char) {
        slot = 2;
        tag_btn = JVS_B2 | JVS_B5;
    }
    if (slot < 0) {
        return 0;
    }
    /* Ensure P2 hardware input reaches dummy during tag when side == 1 */
    if (side == 1) {
        api->set_dummy_bypass(1);
    }
    for (f = 0; f < 160; f++) {
        uint32_t p1 = (side == 0 && f < 4) ? tag_btn : 0u;
        uint32_t p2 = (side == 1 && f < 4) ? tag_btn : 0u;
        step_raw(p1, p2);
        api->get_snapshot(&snap);
        {
            int pwn = snap.sides[side].point_work_no;
            if ((int)snap.fighters[pwn].char_no == target_char && snap.fighters[pwn].actionable) {
                if (side == 1) {
                    api->set_dummy_bypass(0);
                }
                return 1;
            }
        }
    }
    if (side == 1) {
        api->set_dummy_bypass(0);
    }
    return 0;
}

static int check_gauge_points(const MVC2_TRAINING_SNAPSHOT* snap, int side) {
    return snap->sides[side].gauge_level * 144 + snap->sides[side].gauge;
}

static int check_counter_tag_combo(const MVC2_TRAINING_API* api, int must_tag, int gauge_mode, int mode,
                                   int expected_cost) {
    MVC2_TRAINING_SNAPSHOT snap;
    MVC2_TR_DUMMY_INFO info;
    const uint32_t expected_buttons = JVS_B1 | JVS_B4;
    const uint32_t expected_vertical = mode == TDUMMY_CT_GROUND ? JVS_DOWN :
                                       mode == TDUMMY_CT_SUPERJUMP ? JVS_UP : 0u;
    uint32_t second_hit = 0, fired_frame = 0;
    float height = 0.0f;
    int p2_point, partner, saw_second = 0, sent = 0, swapped = 0, spent = 0;
    int f, punches = 0, max_hits = 0;
    uint32_t prior_input = 0u;
    int control_step = 0;

    if (!api->get_snapshot(&snap)) {
        return dc_fail("counter_tag", "fight snapshot unavailable");
    }
    p2_point = snap.sides[1].point_work_no;
    partner = snap.sides[1].assist1_work_no;

    /* Ryu's toward+HP is an uncancellable two-hit normal. */
    for (f = 0; f < 200; f++) {
        uint32_t input = 0u;
        HOST_INPUT out;
        const MVC2_TR_FIGHTER* p1;
        const MVC2_TR_FIGHTER* p2;
        int before_gauge = check_gauge_points(&snap, 1);
        p1 = &snap.fighters[snap.sides[0].point_work_no];
        p2 = &snap.fighters[p2_point];
        if (!saw_second && p1->actionable) {
            uint32_t toward = p1->x < p2->x ? JVS_RIGHT : JVS_LEFT;
            input = toward;
            if (fabsf(p1->x - p2->x) <= 95.0f && !p2->in_hitstun && !(prior_input & JVS_B2)) {
                input |= JVS_B2;
                punches++;
            }
        }
        if (snap.sides[0].combo_count > max_hits) {
            max_hits = snap.sides[0].combo_count;
        }
        prior_input = input;
        if (!saw_second && p2->in_hitstun && snap.sides[0].combo_count >= 2) {
            second_hit = snap.frame_counter;
            saw_second = 1;
        }
        step_dummy(input, 0u, &out);
        if (!sent && (out.player[1] & expected_buttons) == expected_buttons) {
            sent = 1;
            fired_frame = snap.frame_counter;
            if (!must_tag || !saw_second || fired_frame - second_hit != 3u ||
                (out.player[1] & (JVS_UP | JVS_DOWN)) != expected_vertical) {
                return dc_fail("counter_tag", "command did not match eligible second hit + 3 and entry direction");
            }
        }
        api->get_snapshot(&snap);
        if (snap.sides[1].point_work_no != p2_point) {
            api->get_dummy_info(&info);
            if (!must_tag || !sent || snap.sides[1].point_work_no != partner ||
                info.fighters[partner].change_type != 12 || !snap.fighters[partner].counter_tag_used) {
                return dc_fail("counter_tag", "input did not swap point with the selected counter-tag partner");
            }
            spent = before_gauge - check_gauge_points(&snap, 1);
            swapped = 1;
            break;
        }
        if (saw_second && !p2->in_hitstun) {
            break;
        }
    }
    if (!saw_second || swapped != must_tag) {
        const MVC2_TR_FIGHTER* p1 = &snap.fighters[snap.sides[0].point_work_no];
        const MVC2_TR_FIGHTER* p2 = &snap.fighters[p2_point];
        host_log("DUMMY_CHECK counter_tag mode=%d hit2=%d swapped=%d input=%d max_hits=%d punches=%d "
                 "state=%d chars=%d,%d actions=%d,%d gap=%.1f",
                 mode, saw_second, swapped, sent, max_hits, punches, api->state(),
                 p1->char_no, p2->char_no, p1->act_st, p2->act_st, fabsf(p1->x - p2->x));
        return dc_fail("counter_tag", "expected a two-hit combo and configured swap outcome");
    }
    if (must_tag) {
        int fill_allowance = gauge_mode == TR_GAUGE_REFILL ? 8 : 0;
        int after_spend = check_gauge_points(&snap, 1);
        /* The partner is away, then walks in without full control (act N_CHANGE, 28): the entry height is read on the frame
           it gets control (50 game frames after the activation, which took about 40 steps of this loop when measured:
           a step is not always one game frame). */
        for (f = 0; f < 100; f++) {
            step_dummy(0u, 0u, NULL);
            api->get_snapshot(&snap);
            if (snap.fighters[partner].act_st != 28) {
                control_step = f + 1;
                break;
            }
        }
        if (control_step == 0) {
            return dc_fail("counter_tag", "partner never got control");
        }
        height = snap.fighters[partner].y - snap.fighters[snap.sides[0].point_work_no].y;
        if ((mode == TDUMMY_CT_GROUND && height >= 130.0f) ||
            (mode == TDUMMY_CT_INCOMING && (height < 250.0f || height >= 550.0f)) ||
            (mode == TDUMMY_CT_SUPERJUMP && height < 550.0f)) {
            return dc_fail("counter_tag", "partner appeared at the wrong height for this entry");
        }
        if (spent > expected_cost || spent < expected_cost - fill_allowance) {
            host_log("DUMMY_CHECK counter_tag expected_spend=%d actual_spend=%d gauge_before=%d gauge_after=%d",
                     expected_cost, spent, after_spend + spent, after_spend);
            return dc_fail("counter_tag", "team gauge changed by an unexpected amount");
        }
        for (f = 0; f < 100; f++) {
            step_dummy(0u, 0u, NULL);
        }
        api->get_snapshot(&snap);
        if (check_gauge_points(&snap, 1) != (gauge_mode == TR_GAUGE_NORMAL ? after_spend : 720) ||
            (gauge_mode != TR_GAUGE_NORMAL && check_gauge_points(&snap, 0) != 720)) {
            return dc_fail("counter_tag", "gauge did not behave as configured after payment");
        }
        host_log("DUMMY_CHECK PASS counter_tag mode=%d delay=%u height=%.1f control_step=%d spent=%d gauge_before=%d gauge_after=%d final_gauge=%d,%d",
                 mode, (unsigned)(fired_frame - second_hit), height, control_step, spent,
                 after_spend + spent, after_spend,
                 check_gauge_points(&snap, 0), check_gauge_points(&snap, 1));
    } else {
        for (f = 0; f < 90; f++) {
            step_dummy(0u, 0u, NULL);
        }
    }
    return 0;
}

static void counter_tag_wait_out_opening(void) {
    int f;
    for (f = 0; f < 600; f++) {
        step_dummy(0u, 0u, NULL);
    }
}

static int check_counter_tags(void) {
    static const int p1[3] = { 0x00, 0x05, 0x27 };
    static const int p2[3] = { 0x00, 0x05, 0x27 };
    const MVC2_TRAINING_API* api;
    int mode;

    if (dummy_check_boot_teams(p1, p2) != 0) {
        return 1;
    }
    api = training_api();
    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) {
        return dc_fail("counter_tag", "could not place the dummy after selecting teams");
    }

    training_dummy_set_opt(TDUMMY_OPT_COUNTER_TAG, TDUMMY_CT_GROUND);
    training_dummy_set_opt(TDUMMY_OPT_CT_PARTNER, 1);
    training_dummy_set_opt(TDUMMY_OPT_CT_HIT, 1);
    training_dummy_set_opt(TDUMMY_OPT_CT_DELAY, 3);
    training_fight_set_gauge(TR_GAUGE_NORMAL);
    training_fight_set_limitless(0);
    counter_tag_wait_out_opening();
    if (check_counter_tag_combo(api, 0, TR_GAUGE_NORMAL, TDUMMY_CT_GROUND, 0) != 0) {
        return 1;
    }
    host_log("DUMMY_CHECK PASS counter_tag cost threshold");

    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) {
        return dc_fail("counter_tag", "could not reset placement for the early counter-tag");
    }
    training_fight_set_gauge(TR_GAUGE_INFINITE);
    step_dummy(0u, 0u, NULL);
    training_fight_set_gauge(TR_GAUGE_NORMAL);
    if (check_counter_tag_combo(api, 1, TR_GAUGE_NORMAL, TDUMMY_CT_GROUND, 144) != 0) {
        return 1;
    }
    host_log("DUMMY_CHECK PASS counter_tag opening-window cost");

    for (mode = TDUMMY_CT_GROUND; mode <= TDUMMY_CT_SUPERJUMP; mode++) {
        int gauge_mode = mode - TDUMMY_CT_GROUND;
        int expected_cost = gauge_mode == TR_GAUGE_NORMAL ? 360 : gauge_mode == TR_GAUGE_REFILL ? 144 : 0;
        if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) {
            return dc_fail("counter_tag", "could not reset placement and team");
        }
        training_dummy_set_opt(TDUMMY_OPT_COUNTER_TAG, mode);
        training_fight_set_gauge(TR_GAUGE_INFINITE);
        step_dummy(0u, 0u, NULL);
        training_fight_set_gauge(gauge_mode);
        if (gauge_mode == TR_GAUGE_NORMAL) {
            counter_tag_wait_out_opening();
        }
        if (check_counter_tag_combo(api, 1, gauge_mode, mode, expected_cost) != 0) {
            return 1;
        }
        if (gauge_mode == TR_GAUGE_NORMAL) {
            host_log("DUMMY_CHECK PASS counter_tag cost after 600 idle fight frames");
        }
    }

    /* The normal tag back to the original point keeps A1's counter-tag marked spent. */
    if (!tag_to_char(api, 1, p2[0])) {
        return dc_fail("counter_tag", "could not tag back to the original dummy point");
    }
    training_dummy_reset_runtime(0); /* The manual tag changed the game's dummy bypass. */
    if (check_counter_tag_combo(api, 0, TR_GAUGE_INFINITE, TDUMMY_CT_SUPERJUMP, 0) != 0) {
        return 1;
    }
    training_fight_set_limitless(1);
    if (check_counter_tag_combo(api, 1, TR_GAUGE_INFINITE, TDUMMY_CT_SUPERJUMP, 0) != 0) {
        return 1;
    }
    host_log("DUMMY_CHECK PASS counter_tag used partner blocked with limit and accepted with limitless");
    training_fight_set_gauge(TR_GAUGE_NORMAL);
    training_dummy_set_defaults();
    training_dummy_reset_runtime(0);
    return 0;
}

static int sat_start_shinkuu(const MVC2_TRAINING_API* api, uint32_t fwd, MVC2_TRAINING_SNAPSHOT* out_snap) {
    MVC2_TRAINING_SNAPSHOT snap;
    const uint32_t seq[8] = {
        JVS_DOWN,
        JVS_DOWN,
        JVS_DOWN | fwd,
        JVS_DOWN | fwd,
        fwd,
        fwd | JVS_B1 | JVS_B2,
        fwd | JVS_B1 | JVS_B2,
        0u
    };
    int f, p1_wn, saw_flash = 0;

    for (f = 0; f < 8; f++) {
        step_dummy(seq[f], 0u, NULL);
    }
    for (f = 0; f < 160; f++) {
        step_dummy(0u, 0u, NULL);
        api->get_snapshot(&snap);
        p1_wn = snap.sides[0].point_work_no;
        if (snap.fighters[p1_wn].act_st == 29 && snap.hyper_stop) {
            saw_flash = 1;
        }
        if (saw_flash && snap.fighters[p1_wn].act_st == 29 && !snap.hyper_stop) {
            if (out_snap != NULL) {
                *out_snap = snap;
            }
            return 1;
        }
    }
    return 0;
}

static int check_super_active_tag(void) {
    const int p1[3] = { 0x00, 0x27, 0x06 }; /* Ryu, Ken, Cyclops */
    const int p2[3] = { 0x00, 0x27, 0x06 };
    const MVC2_TRAINING_API* api;
    MVC2_TRAINING_SNAPSHOT snap;
    MVC2_TR_DUMMY_INFO info;
    int f, ryu_wn, ken_wn, cyc_wn, before_gauge, after_gauge, ok;

    if (dummy_check_boot_teams(p1, p2) != 0) {
        return 1;
    }
    api = training_api();

    /* 1. Basic Super Active Tag during active super: costs 144, change_type == 13, Ryu finishes super then leaves. */
    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) {
        return dc_fail("super_active_tag", "reset failed for basic test");
    }
    training_fight_set_gauge(TR_GAUGE_INFINITE);
    step_dummy(0u, 0u, NULL);
    training_fight_set_gauge(TR_GAUGE_NORMAL);
    api->get_snapshot(&snap);
    ryu_wn = snap.sides[0].point_work_no;
    ken_wn = snap.sides[0].assist1_work_no;
    cyc_wn = snap.sides[0].assist2_work_no;
    if (!sat_start_shinkuu(api, JVS_RIGHT, &snap)) {
        return dc_fail("super_active_tag", "Ryu did not reach post-flash N_SUPER");
    }
    before_gauge = check_gauge_points(&snap, 0);
    step_dummy(JVS_B3, 0u, NULL);
    api->get_snapshot(&snap);
    api->get_dummy_info(&info);
    after_gauge = check_gauge_points(&snap, 0);
    if (snap.sides[0].point_work_no != ken_wn ||
        info.fighters[ken_wn].change_type != 13 ||
        snap.fighters[ken_wn].act_st != 28 ||
        before_gauge - after_gauge != 144 ||
        snap.hyper_stop != 0 ||
        !snap.fighters[ryu_wn].active_slot ||
        snap.fighters[ryu_wn].act_st != 29 ||
        snap.fighters[ryu_wn].team_type != 8) {
        host_log("DUMMY_CHECK super_active_tag basic pt=%d ct=%d ken_act=%d spent=%d hstop=%d ryu_slot=%d ryu_act=%d ryu_tt=%d",
                 snap.sides[0].point_work_no, info.fighters[ken_wn].change_type, snap.fighters[ken_wn].act_st,
                 before_gauge - after_gauge, snap.hyper_stop, snap.fighters[ryu_wn].active_slot,
                 snap.fighters[ryu_wn].act_st, snap.fighters[ryu_wn].team_type);
        return dc_fail("super_active_tag", "basic Super Active Tag state mismatch");
    }
    ok = 0;
    {
        int saw_combo = 0;
        for (f = 0; f < 40; f++) {
            step_dummy(0u, 0u, NULL);
            api->get_snapshot(&snap);
            if (snap.sides[0].combo_count > 0) {
                saw_combo = 1;
            }
            if (snap.fighters[ken_wn].actionable) {
                ok = 1;
                break;
            }
        }
        if (!ok) {
            return dc_fail("super_active_tag", "tagged-in partner never landed actionable");
        }
        for (f = 0; f < 240; f++) {
            step_dummy(0u, 0u, NULL);
            api->get_snapshot(&snap);
            if (snap.sides[0].combo_count > 0) {
                saw_combo = 1;
            }
            if (!snap.fighters[ryu_wn].active_slot) {
                break;
            }
        }
        if (!saw_combo || snap.fighters[ryu_wn].active_slot || snap.fighters[ryu_wn].vital_red_wait <= 0) {
            host_log("DUMMY_CHECK super_active_tag exit combo=%d ryu_slot=%d wait=%d",
                     saw_combo, snap.fighters[ryu_wn].active_slot, snap.fighters[ryu_wn].vital_red_wait);
            return dc_fail("super_active_tag", "previous character did not continue super or leave with lockout");
        }
    }
    host_log("DUMMY_CHECK PASS super_active_tag basic");

    /* 2. Insufficient meter (<144): refused cleanly without spending meter. */
    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) {
        return dc_fail("super_active_tag", "reset failed for meter test");
    }
    training_fight_set_gauge(TR_GAUGE_REFILL);
    for (f = 0; f < 100; f++) {
        step_dummy(0u, 0u, NULL);
        api->get_snapshot(&snap);
        if (check_gauge_points(&snap, 0) >= 160) {
            break;
        }
    }
    training_fight_set_gauge(TR_GAUGE_NORMAL);
    api->get_snapshot(&snap);
    if (check_gauge_points(&snap, 0) < 144 || check_gauge_points(&snap, 0) >= 288) {
        return dc_fail("super_active_tag", "failed to prepare 1-bar meter window");
    }
    if (!sat_start_shinkuu(api, JVS_RIGHT, &snap)) {
        return dc_fail("super_active_tag", "Ryu did not start super in low-meter test");
    }
    before_gauge = check_gauge_points(&snap, 0);
    if (before_gauge >= 144) {
        return dc_fail("super_active_tag", "remaining meter was not below 144");
    }
    step_dummy(JVS_B3, 0u, NULL);
    step_dummy(0u, 0u, NULL);
    api->get_snapshot(&snap);
    if (snap.sides[0].point_work_no != ryu_wn || check_gauge_points(&snap, 0) != before_gauge) {
        return dc_fail("super_active_tag", "low-meter Super Active Tag was not refused");
    }
    host_log("DUMMY_CHECK PASS super_active_tag insufficient_meter");

    /* 3. Recovery frames (after DHC window closes): Char_Super anim 5 still allows Super Active Tag. */
    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) {
        return dc_fail("super_active_tag", "reset failed for recovery test");
    }
    training_fight_set_gauge(TR_GAUGE_INFINITE);
    step_dummy(0u, 0u, NULL);
    training_fight_set_gauge(TR_GAUGE_NORMAL);
    if (!sat_start_shinkuu(api, JVS_RIGHT, &snap)) {
        return dc_fail("super_active_tag", "Ryu did not start super in recovery test");
    }
    ok = 0;
    for (f = 0; f < 160; f++) {
        step_dummy(0u, 0u, NULL);
        api->get_snapshot(&snap);
        if (snap.fighters[ryu_wn].act_st == 29 && snap.fighters[ryu_wn].anim_no == ((22u << 8) | 5u)) {
            ok = 1;
            break;
        }
    }
    if (!ok) {
        return dc_fail("super_active_tag", "never saw Shinkuu Hadouken recovery anim");
    }
    before_gauge = check_gauge_points(&snap, 0);
    step_dummy(JVS_B3, 0u, NULL);
    api->get_snapshot(&snap);
    api->get_dummy_info(&info);
    if (snap.sides[0].point_work_no != ken_wn ||
        info.fighters[ken_wn].change_type != 13 ||
        before_gauge - check_gauge_points(&snap, 0) != 144) {
        return dc_fail("super_active_tag", "recovery-frame Super Active Tag did not fire");
    }
    ok = 0;
    for (f = 0; f < 40; f++) {
        step_dummy(0u, 0u, NULL);
        api->get_snapshot(&snap);
        if (snap.fighters[ken_wn].actionable) {
            ok = 1;
            break;
        }
    }
    if (!ok) {
        return dc_fail("super_active_tag", "recovery-frame tagged partner never became actionable");
    }
    host_log("DUMMY_CHECK PASS super_active_tag recovery_frames");

    /* 4. Combo-assist constraint: Ken used as assist in combo is refused after leaving; Cyclops still works. */
    if (!reset_place(api, MVC2_TRAINING_PLACE_CENTER, 0)) {
        return dc_fail("super_active_tag", "reset failed for combo-assist constraint test");
    }
    training_fight_set_gauge(TR_GAUGE_INFINITE);
    step_dummy(0u, 0u, NULL);
    training_fight_set_gauge(TR_GAUGE_NORMAL);
    for (f = 0; f < 220; f++) {
        api->get_snapshot(&snap);
        if (fabsf(snap.fighters[ryu_wn].x - snap.fighters[snap.sides[1].point_work_no].x) <= 75.0f) {
            break;
        }
        step_dummy(JVS_RIGHT, 0u, NULL);
    }
    step_dummy(JVS_B1, 0u, NULL);
    ok = 0;
    for (f = 0; f < 20; f++) {
        step_dummy(0u, 0u, NULL);
        api->get_snapshot(&snap);
        if (snap.sides[0].combo_count > 0) {
            ok = 1;
            break;
        }
    }
    if (!ok) {
        return dc_fail("super_active_tag", "5LP did not start combo");
    }
    step_dummy(JVS_B3, 0u, NULL); /* Call Ken assist during combo */
    ok = 0;
    for (f = 0; f < 30; f++) {
        step_dummy(0u, 0u, NULL);
        api->get_snapshot(&snap);
        if (snap.fighters[ken_wn].active_slot && snap.fighters[ken_wn].team_type == 8) {
            ok = 1;
            break;
        }
    }
    if (!ok) {
        return dc_fail("super_active_tag", "Ken assist did not appear in combo");
    }
    for (f = 0; f < 90; f++) {
        step_dummy(0u, 0u, NULL);
        api->get_snapshot(&snap);
        api->get_dummy_info(&info);
        if (info.fighters[ken_wn].change_type == 11) {
            break;
        }
    }
    if (!sat_start_shinkuu(api, JVS_RIGHT, &snap)) {
        return dc_fail("super_active_tag", "Ryu did not start super after Ken assist");
    }
    ok = 0;
    for (f = 0; f < 120; f++) {
        api->get_snapshot(&snap);
        if (!snap.fighters[ken_wn].active_slot) {
            ok = 1;
            break;
        }
        step_dummy(0u, 0u, NULL);
    }
    if (!ok || snap.fighters[ryu_wn].act_st != 29 || snap.sides[0].combo_count <= 0) {
        api->get_dummy_info(&info);
        host_log("DUMMY_CHECK super_active_tag assist_left ok=%d ryu_act=%d ken_slot=%d ken_ct=%d combo=%d",
                 ok, snap.fighters[ryu_wn].act_st, snap.fighters[ken_wn].active_slot,
                 info.fighters[ken_wn].change_type, snap.sides[0].combo_count);
        return dc_fail("super_active_tag", "Ken did not leave during active super combo");
    }
    before_gauge = check_gauge_points(&snap, 0);
    step_dummy(JVS_B3, 0u, NULL); /* Ken was used as assist in combo: must be refused */
    api->get_snapshot(&snap);
    if (snap.sides[0].point_work_no != ryu_wn || check_gauge_points(&snap, 0) != before_gauge) {
        return dc_fail("super_active_tag", "partner used as assist in combo was not refused");
    }
    step_dummy(JVS_B6, 0u, NULL); /* Cyclops was NOT used as assist in combo: must succeed */
    api->get_snapshot(&snap);
    api->get_dummy_info(&info);
    if (snap.sides[0].point_work_no != cyc_wn ||
        info.fighters[cyc_wn].change_type != 13 ||
        before_gauge - check_gauge_points(&snap, 0) != 144 ||
        snap.fighters[ryu_wn].act_st != 29) {
        return dc_fail("super_active_tag", "unused second partner did not Super Active Tag");
    }
    host_log("DUMMY_CHECK PASS super_active_tag combo_assist_constraint");

    /* 5. Already-on-screen assist keeps 50% (72-point) Active Tag during a super. */
    if (!reset_place(api, MVC2_TRAINING_PLACE_RIGHT, 0)) {
        return dc_fail("super_active_tag", "reset failed for on-screen assist test");
    }
    training_fight_set_gauge(TR_GAUGE_INFINITE);
    step_dummy(0u, 0u, NULL);
    training_fight_set_gauge(TR_GAUGE_NORMAL);
    step_dummy(JVS_B3, 0u, NULL);
    ok = 0;
    for (f = 0; f < 30; f++) {
        step_dummy(0u, 0u, NULL);
        api->get_snapshot(&snap);
        if (snap.fighters[ken_wn].active_slot && snap.fighters[ken_wn].team_type == 8 &&
            snap.fighters[ken_wn].y <= snap.fighters[ryu_wn].y + 2.0f) {
            ok = 1;
            break;
        }
    }
    if (!ok) {
        return dc_fail("super_active_tag", "Ken assist did not land for on-screen test");
    }
    if (!sat_start_shinkuu(api, JVS_RIGHT, &snap)) {
        return dc_fail("super_active_tag", "Ryu did not finish flash with Ken on screen");
    }
    api->get_dummy_info(&info);
    if (!snap.fighters[ken_wn].active_slot || snap.fighters[ken_wn].team_type != 8 || info.fighters[ken_wn].change_type == 2) {
        return dc_fail("super_active_tag", "Ken was not still active on screen after flash");
    }
    before_gauge = check_gauge_points(&snap, 0);
    step_dummy(JVS_B3, 0u, NULL);
    api->get_snapshot(&snap);
    api->get_dummy_info(&info);
    if (snap.sides[0].point_work_no != ken_wn ||
        before_gauge - check_gauge_points(&snap, 0) != 72 ||
        info.fighters[ken_wn].change_type == 13 ||
        snap.fighters[ken_wn].act_st == 28) {
        host_log("DUMMY_CHECK super_active_tag onscreen pt=%d spent=%d ct=%d act_st=%d",
                 snap.sides[0].point_work_no, before_gauge - check_gauge_points(&snap, 0),
                 info.fighters[ken_wn].change_type, snap.fighters[ken_wn].act_st);
        return dc_fail("super_active_tag", "on-screen assist did not keep 50% Active Tag");
    }
    ok = 0;
    for (f = 0; f < 15; f++) {
        if (snap.fighters[ken_wn].actionable) {
            ok = 1;
            break;
        }
        step_dummy(0u, 0u, NULL);
        api->get_snapshot(&snap);
    }
    if (!ok) {
        host_log("DUMMY_CHECK super_active_tag onscreen_act act_st=%d hitstop=%d",
                 snap.fighters[ken_wn].act_st, snap.fighters[ken_wn].in_hitstop);
        return dc_fail("super_active_tag", "on-screen active-tagged partner did not become actionable");
    }
    host_log("DUMMY_CHECK PASS super_active_tag onscreen_assist_50pct");
    training_fight_set_gauge(TR_GAUGE_NORMAL);
    training_dummy_set_defaults();
    training_dummy_reset_runtime(0);
    return 0;
}

static int exercise_char_state(const MVC2_TRAINING_API* api, int side, int char_id, int kind, int on_a, int on_b) {
    int a = -1, b = -1, f;
    MVC2_TRAINING_SNAPSHOT snap;

    if (!tag_to_char(api, side, char_id)) {
        host_log("DUMMY_CHECK FAIL char_state %s: could not tag to char 0x%02x on side %d",
                 training_dummy_char_state_name(kind), char_id, side);
        return 1;
    }
    if (!training_dummy_query_char_state(side, kind, &a, &b) || a != 0) {
        host_log("DUMMY_CHECK FAIL char_state %s: initial query failed (a=%d)",
                 training_dummy_char_state_name(kind), a);
        return 1;
    }
    if (!training_dummy_apply_char_state(side, kind, on_a, on_b)) {
        host_log("DUMMY_CHECK FAIL char_state %s: apply ON failed", training_dummy_char_state_name(kind));
        return 1;
    }
    for (f = 0; f < 18; f++) {
        step_raw(0u, 0u);
    }
    if (api->state() != MVC2_TRAINING_FIGHT) {
        host_log("DUMMY_CHECK FAIL char_state %s: left fight after ON", training_dummy_char_state_name(kind));
        return 1;
    }
    a = -1;
    if (!training_dummy_query_char_state(side, kind, &a, &b) || a != on_a) {
        host_log("DUMMY_CHECK FAIL char_state %s: not active after 18f (got a=%d want=%d)",
                 training_dummy_char_state_name(kind), a, on_a);
        return 1;
    }
    if (!training_dummy_apply_char_state(side, kind, 0, 0)) {
        host_log("DUMMY_CHECK FAIL char_state %s: apply OFF failed", training_dummy_char_state_name(kind));
        return 1;
    }
    for (f = 0; f < 5; f++) {
        step_raw(0u, 0u);
    }
    a = -1;
    if (!training_dummy_query_char_state(side, kind, &a, &b) || a != 0) {
        host_log("DUMMY_CHECK FAIL char_state %s: did not clear after OFF (a=%d)",
                 training_dummy_char_state_name(kind), a);
        return 1;
    }
    api->get_snapshot(&snap);
    host_log("DUMMY_CHECK PASS char_state %s (side=%d char=0x%02x)",
             training_dummy_char_state_name(kind), side, (unsigned)char_id);
    return 0;
}

static int check_all_char_states(void) {
    const MVC2_TRAINING_API* api;
    int a = 0, b = 0;
    /* Match 1: Ruby Heart (0x13), Sentinel (0x34), Rogue (0x0a) vs Strider (0x05), Wolverine (0x07), Juggernaut (0x29) */
    static const int m1_p1[3] = { 0x13, 0x34, 0x0a };
    static const int m1_p2[3] = { 0x05, 0x07, 0x29 };
    /* Match 2: Silver Samurai (0x2f), Zangief (0x01), Colossus (0x32) vs Spiral (0x31), Ruby Heart (0x13), Sentinel (0x34) */
    static const int m2_p1[3] = { 0x2f, 0x01, 0x32 };
    static const int m2_p2[3] = { 0x31, 0x13, 0x34 };

    if (dummy_check_boot_teams(m1_p1, m1_p2) != 0) {
        return 1;
    }
    api = training_api();
    /* Negative [N/A] check: Sentinel unfly must return 0 when Ruby Heart is point char */
    if (training_dummy_query_char_state(0, MVC2_CS_SENTINEL_UNFLY, &a, &b) != 0) {
        return dc_fail("char_state_na", "Sentinel unfly did not return N/A on Ruby Heart");
    }

    if (exercise_char_state(api, 0, 0x13, MVC2_CS_RUBY_BUFF, 1, 300) != 0 ||
        exercise_char_state(api, 0, 0x13, MVC2_CS_RUBY_BUFF, 4, 300) != 0 ||
        exercise_char_state(api, 0, 0x34, MVC2_CS_SENTINEL_UNFLY, 1, 0) != 0 ||
        exercise_char_state(api, 0, 0x0a, MVC2_CS_ROGUE_BUFF, 1, 600) != 0 ||
        exercise_char_state(api, 0, 0x0a, MVC2_CS_ROGUE_BUFF, 9, 600) != 0 ||
        exercise_char_state(api, 1, 0x05, MVC2_CS_STRIDER_OUROBOROS, 1, 0) != 0 ||
        exercise_char_state(api, 1, 0x07, MVC2_CS_WOLVERINE_CHARGE, 1, 480) != 0 ||
        exercise_char_state(api, 1, 0x29, MVC2_CS_JUGGERNAUT_POWERUP, 1, 0) != 0) {
        return 1;
    }

    if (dummy_check_boot_teams(m2_p1, m2_p2) != 0) {
        return 1;
    }
    api = training_api();
    if (exercise_char_state(api, 0, 0x2f, MVC2_CS_SILVER_SAMURAI_INSTALL, 1, 1) != 0 ||
        exercise_char_state(api, 0, 0x2f, MVC2_CS_SILVER_SAMURAI_INSTALL, 2, 1) != 0 ||
        exercise_char_state(api, 0, 0x2f, MVC2_CS_SILVER_SAMURAI_INSTALL, 3, 1) != 0 ||
        exercise_char_state(api, 0, 0x01, MVC2_CS_ZANGIEF_MECH, 1, 0) != 0 ||
        exercise_char_state(api, 0, 0x32, MVC2_CS_COLOSSUS_ARMOR, 1, 600) != 0 ||
        exercise_char_state(api, 1, 0x31, MVC2_CS_SPIRAL_INSTALL, 1, 600) != 0 ||
        exercise_char_state(api, 1, 0x31, MVC2_CS_SPIRAL_INSTALL, 2, 600) != 0 ||
        exercise_char_state(api, 1, 0x31, MVC2_CS_SPIRAL_INSTALL, 3, 420) != 0) {
        return 1;
    }
    host_log("DUMMY_CHECK PASS all_10_char_states");
    return 0;
}

/* ---- Suite 5: Hotkeys, MVC2_TRAINING_KEYS, HUD & Strict Isolation ---- */
static int check_hud_pixels(void) {
    static uint32_t buf[RD_WIDTH * RD_HEIGHT];
    size_t i;
    memset(buf, 0, sizeof buf);
    training_dummy_draw_hud(buf, RD_WIDTH, RD_HEIGHT);
    for (i = 0; i < (size_t)RD_WIDTH * RD_HEIGHT; i++) {
        if (buf[i] != 0u) {
            return 1;
        }
    }
    return 0;
}

static int check_hotkeys_hud_isolation(void) {
    HOST_INPUT in;
    int saved_discard = rd_discard;

    training_dummy_set_defaults();
    training_dummy_rec_cancel();
    training_dummy_rec_set_opt(TDREC_OPT_SLOT, 0);
    training_dummy_rec_set_opt(TDREC_OPT_TRIGGER, TDREC_TRIG_MANUAL);
    training_dummy_reset_runtime(0);
    training_note_state(MVC2_TRAINING_FIGHT);

    /* Default state -> HUD off */
    if (training_dummy_has_hud()) {
        return dc_fail("hud", "has_hud non-zero when all defaults off");
    }

    /* Hotkey Ctrl+G toggles guard ON (STAND) and OFF */
    if (!training_dummy_key(SDL_SCANCODE_G, 1, 0) || tdummy_cfg.guard != TDUMMY_GUARD_STAND ||
        !training_dummy_has_hud() || !check_hud_pixels()) {
        return dc_fail("hotkeys", "Ctrl+G did not enable guard + HUD");
    }
    if (!training_dummy_key(SDL_SCANCODE_G, 1, 0) || tdummy_cfg.guard != TDUMMY_GUARD_OFF) {
        return dc_fail("hotkeys", "Ctrl+G did not disable guard");
    }

    /* Hotkey Ctrl+] / Ctrl+[ cycle slots */
    if (!training_dummy_key(SDL_SCANCODE_RIGHTBRACKET, 1, 0) || tdrec_cfg.active_slot != 1 ||
        !training_dummy_key(SDL_SCANCODE_LEFTBRACKET, 1, 0) || tdrec_cfg.active_slot != 0) {
        return dc_fail("hotkeys", "Ctrl+]/Ctrl+[ did not cycle slot");
    }

    /* Hotkey Ctrl+R records, Ctrl+P plays, and HUD renders for both */
    if (!training_dummy_key(SDL_SCANCODE_R, 1, 0) || training_dummy_rec_state() != TDREC_RECORDING ||
        !training_dummy_has_hud() || !check_hud_pixels()) {
        return dc_fail("hotkeys", "Ctrl+R did not start recording");
    }
    step_dummy(JVS_B1, 0u, &in);
    if (!training_dummy_key(SDL_SCANCODE_R, 1, 0) || training_dummy_rec_state() != TDREC_IDLE) {
        return dc_fail("hotkeys", "Ctrl+R did not stop recording");
    }
    if (!training_dummy_key(SDL_SCANCODE_P, 1, 0) || training_dummy_rec_state() != TDREC_PLAYING ||
        !training_dummy_has_hud() || !check_hud_pixels()) {
        return dc_fail("hotkeys", "Ctrl+P did not start playback");
    }
    if (!training_dummy_key(SDL_SCANCODE_P, 1, 0) || training_dummy_rec_state() != TDREC_IDLE) {
        return dc_fail("hotkeys", "Ctrl+P did not stop playback");
    }

    /* MVC2_TRAINING_KEYS actions */
    if (!training_dummy_action("dslot+") || tdrec_cfg.active_slot != 1 ||
        !training_dummy_action("dslot-") || tdrec_cfg.active_slot != 0 ||
        !training_dummy_action("dguard") || tdummy_cfg.guard != TDUMMY_GUARD_STAND ||
        !training_dummy_action("dguard") || tdummy_cfg.guard != TDUMMY_GUARD_OFF ||
        !training_dummy_action("drec") || training_dummy_rec_state() != TDREC_RECORDING ||
        !training_dummy_action("drec") || training_dummy_rec_state() != TDREC_IDLE ||
        !training_dummy_action("dplay")) {
        return dc_fail("training_keys", "MVC2_TRAINING_KEYS dummy actions failed");
    }
    training_dummy_rec_cancel();
    training_dummy_rec_slot_clear(0);

    /* Non-fight isolation: MVC2_TRAINING_MODE / OFF */
    training_dummy_set_opt(TDUMMY_OPT_GUARD, TDUMMY_GUARD_STAND);
    training_note_state(MVC2_TRAINING_MODE);
    if (training_dummy_has_hud() || training_dummy_key(SDL_SCANCODE_G, 1, 0)) {
        return dc_fail("isolation_mode", "dummy HUD/hotkey active in MVC2_TRAINING_MODE");
    }
    training_note_state(MVC2_TRAINING_OFF);
    if (training_dummy_has_hud() || training_dummy_key(SDL_SCANCODE_G, 1, 0)) {
        return dc_fail("isolation_off", "dummy HUD/hotkey active in MVC2_TRAINING_OFF");
    }

    /* .mvc2r replay playback isolation */
    if (replay_run_record_cli(DC_TMP_REP, 1400, 0x12345678u) != 0 || !replay_session_open(DC_TMP_REP)) {
        remove(DC_TMP_REP);
        return dc_fail("isolation_mvc2r", "replay record/open failed");
    }
    rd_discard = 1;
    training_dummy_set_opt(TDUMMY_OPT_GUARD, TDUMMY_GUARD_STAND);
    memset(&in, 0, sizeof in);
    in.player[1] = JVS_B4;
    training_dummy_tick();
    training_dummy_apply_p2_input(&in);
    if (training_dummy_has_hud() || training_dummy_key(SDL_SCANCODE_G, 1, 0) || in.player[1] != JVS_B4) {
        replay_session_close();
        remove(DC_TMP_REP);
        rd_discard = saved_discard;
        return dc_fail("isolation_mvc2r", "dummy active during .mvc2r playback");
    }
    replay_session_close();
    remove(DC_TMP_REP);
    rd_discard = saved_discard;

    training_dummy_set_defaults();
    training_dummy_reset_runtime(1);
    host_log("DUMMY_CHECK PASS hotkeys_hud_isolation");
    return 0;
}

int training_dummy_run_check_cli(void) {
    const HOST_PROGRAM* prog = board_program();
    const char* only = getenv("MVC2_DUMMY_CHECK_ONLY");
    if (prog == NULL || prog->training == NULL || prog->match == NULL) {
        return dc_fail("init", "no training bridge (run with Dreamcast version)");
    }

    if (check_menu_layout_and_render() != 0) {
        return 1;
    }

    if (only != NULL && strcmp(only, "super-active-tag") == 0) {
        return check_super_active_tag();
    }

    if (check_counter_tags() != 0) {
        return 1;
    }
    if (only != NULL && strcmp(only, "counter-tag") == 0) {
        return 0;
    }

    if (check_super_active_tag() != 0) {
        return 1;
    }

    /* Full Milestone 3 recording/mode/facing/reversal suite */
    if (training_dummy_rec_run_check_cli() != 0) {
        return dc_fail("rec_suite", "training_dummy_rec_run_check_cli failed");
    }

    /* Fresh canonical boot for Milestone 4 scripted controller + 8-slot + ON_TECH suites */
    if (!replay_boot_canonical_match(patch_dll_active_id(), 1u, 946684800LL, MVC2R_START_FIGHT)) {
        return dc_fail("boot", "canonical boot failed");
    }
    {
        const MVC2_TRAINING_API* api = training_api();
        int f;
        rd_discard = 1;
        training_clear_slots();
        for (f = 0; f < 3000 && api->state() != MVC2_TRAINING_FIGHT; f++) {
            step_raw((f % 30) < 2 ? JVS_B1 : 0u, 0u);
        }
        if (api->state() != MVC2_TRAINING_FIGHT) {
            return dc_fail("boot", "did not reach MVC2_TRAINING_FIGHT");
        }
        training_tick();
    }

    if (check_rec_8slots_and_ontech() != 0) {
        return 1;
    }
    if (check_scripted_controller() != 0) {
        return 1;
    }
    if (check_all_char_states() != 0) {
        return 1;
    }
    if (check_hotkeys_hud_isolation() != 0) {
        return 1;
    }

    host_log("DUMMY_CHECK PASS all");
    return 0;
}
