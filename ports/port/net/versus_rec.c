/*
 * versus_rec.c  Recording of local versus matches started from the game's own menu (see versus_rec.h)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define MKDIR(p) mkdir(p, 0777)
#define RMDIR(p) rmdir(p)
#endif

#include "versus_rec.h"
#include "match_rec.h"
#include "match_bot.h"
#include "replay.h"
#include "replay_store.h"
#include "playback.h"
#include "ggpo_glue.h"
#include "mvc2_match_api.h"
#include "../env/host_env.h"
#include "naomi_host.h"
#include "naomi_input.h"
#include "patch_dll.h"
#include "rd.h"
#include "savestate.h"
#include "vs_names.h"

#define HOME_VERSUS_MODE MATCH_HOME_VERSUS
#define TASK_GAME MATCH_TASK_GAME

static struct {
    int on;                 /* a match is being recorded */
    int disabled;           /* the canonical boot failed once: leave the menu's versus alone */
    int forced;             /* the check runs it in a headless run */
    int seen_fight;
    uint32_t frame;
    uint16_t p1, p2;        /* this frame's input, as the game reads it */
    char path[600];
    MATCH_KIT kit;          /* the canonical boot's state before the match starts, kept for the session's later matches */
    int menu_boot;          /* a versus session has ended: a normal start to the mode menu before the next frame */
    int menu_boots;         /* done, for the check */
} V;

/* the versus session is over. Left for the menus (QUIT, another mode), the game starts again normally next frame:
   the canonical boot read no memory card, forced the unlocks and fixed the clock, and a normal start gives the card,
   the unlocks and saving back (match_rec.h) */
static void end_session(int to_menu) {
    if (match_kit_end_session(&V.kit, to_menu)) {
        V.menu_boot = 1;
    }
}

int versus_rec_active(void) {
    return V.on;
}

static int get_info(MVC2_MATCH_INFO* mi) {
    return match_rec_info(mi);
}

static int allowed(void) {
    if (V.disabled || ggpo_glue_is_active() || pb_active()) {
        return 0;
    }
    return V.forced || !host_is_headless() || host_env_str("MVC2_RECORD_LOCAL") != NULL;
}

static void start(void) {
    char dir[512], stamp[40], id[32];
    time_t now = time(NULL);
    struct tm when;     /* copied now: the boot's clock reuses localtime's buffer */
    uint32_t seed = (uint32_t)now * 2654435761u;
    struct tm* tm = localtime(&now);
    uint8_t carry[MVC2R_CARRY_MAX];
    uint32_t carry_len;

    snprintf(id, sizeof id, "%s", patch_dll_active_id());
    if (tm != NULL) {
        when = *tm;
    } else {
        memset(&when, 0, sizeof when);
    }
    /* the options and the versus record, from the game as it is, before the canonical start forgets them */
    carry_len = replay_carry_get(carry, sizeof carry);
    if (!match_rec_start_state(&V.kit, id, seed, carry, carry_len)) {
        host_log("versus: the canonical boot failed; local versus matches are not recorded");
        V.disabled = 1;
        return;
    }
    snprintf(dir, sizeof dir, "%s", replay_store_root());    /* written here, then filed in its set's folder */
    MKDIR(dir);
    strftime(stamp, sizeof stamp, "%Y-%m-%d_%H%M%S", &when);
    snprintf(V.path, sizeof V.path, "%s/local_%s.mvc2r", dir, stamp);
    replay_rec_begin(V.path, id, seed, MATCH_CANON_TIME, MVC2R_START_CHAR_SELECT, 0, "LOCAL-P1", "LOCAL-P2", "P1", "P2",
                     0, 0);
    replay_rec_set_carry(carry, carry_len);
    V.on = 1;
    V.seen_fight = 0;
    V.frame = 0;
    host_log("versus: recording %s", V.path);
}

static void finish(void) {
    if (!V.on) {
        return;
    }
    V.on = 0;
    {
        char id[2][16], name[2][32];
        int side;
        for (side = 0; side < 2; side++) {     /* entered at this match's select, or before */
            vs_names_for_replay(side, id[side], sizeof id[side], name[side], sizeof name[side]);
        }
        if (!match_rec_save(V.seen_fight, (const char (*)[16])id, (const char (*)[32])name, 1, V.path, sizeof V.path) &&
            !V.seen_fight) {
            host_log("versus: no fight in %s; not kept", V.path);
        }
    }
}

void versus_rec_before_frame(void) {
    MVC2_MATCH_INFO mi;
    const HOST_INPUT* in;

    if (V.menu_boot) {
        V.menu_boot = 0;
        V.menu_boots++;
        replay_boot_normal_menu();
        return;
    }
    if (!V.on) {
        if (!get_info(&mi)) {
            return;
        }
        if (!allowed() || !mi.has_home_mode || mi.home_mode != HOME_VERSUS_MODE || !mi.in_select) {
            return;
        }
        host_log("versus: a versus select (mode=%u r0=%u r1=%u vs=%u ready=%u)", mi.home_mode, mi.routine_0, mi.routine_1,
                 mi.vs_st, mi.ready);
        start();
        if (!V.on) {
            return;
        }
    }
    in = host_input();
    V.p1 = net_pack_input(in->player[0]);
    V.p2 = net_pack_input(in->player[1]);
}

void versus_rec_after_frame(void) {
    MVC2_MATCH_INFO mi;

    if (!V.on) {
        return;
    }
    replay_rec_push_frame(V.p1, V.p2, 0);
    V.frame++;
    replay_rec_note_live(V.frame);
    if (!get_info(&mi)) {
        finish();
        return;
    }
    if (mi.in_fight) {
        V.seen_fight = 1;
    }
    /* back at the select after a fight (character select or a rematch), or out of versus: this match is over */
    switch (match_rec_end_kind(&mi, V.seen_fight)) {
    case MATCH_END_SELECT:
        finish();
        break;
    case MATCH_END_LEFT:
        finish();
        end_session(1);     /* the next versus boots again */
        break;
    default:
        break;
    }
}

void versus_rec_stop(void) {
    finish();
    end_session(0);
}

/* ---- check ---- */

static void run_frame(uint16_t p1, uint16_t p2) {
    HOST_INPUT in;
    memset(&in, 0, sizeof in);
    in.player[0] = net_unpack_input(p1);
    in.player[1] = net_unpack_input(p2);
    host_set_input(&in);
    versus_rec_before_frame();      /* the main loop's order (main_sdl.c) */
    naomi_run_frame();
    versus_rec_after_frame();
}

/* one match from the select (or a rematch's skipped select): the select's scripted picks, the attack, then each
   player's prompt answered with their choice (-1: no answer), until the recorder has closed the file; 0 if it never
   did */
static int play_match(int choice1, int choice2, int vary_p2, char* out_path, size_t cap, int* out_fought) {
    int f;
    MATCH_BOT bot;
    MVC2_MATCH_INFO mi;
    match_bot_init(&bot);
    for (f = 0; f < 12000; f++) {
        uint16_t p1 = 0, p2 = 0;
        int was_on, have = get_info(&mi);
        match_bot_inputs(&bot, have ? &mi : NULL, choice1, choice2, vary_p2, &p1, &p2);
        was_on = V.on;
        run_frame(p1, p2);
        if (f == 0 && !V.on) {
            host_log("VERSUS_REC FAIL: the recorder did not start at the versus select");
            return 0;
        }
        if (was_on && V.on && f > 0) {
            snprintf(out_path, cap, "%s", V.path);
        }
        if (was_on && !V.on) {
            snprintf(out_path, cap, "%s", V.path);      /* where it was filed */
            *out_fought = bot.fight_t >= 0;
            host_log("VERSUS_REC: a match ended after %d frames (fight %d frames, prompt %d frames)", f + 1, bot.fight_t,
                     bot.prompt_t);
            return 1;
        }
    }
    host_log("VERSUS_REC FAIL: the match did not end in %d frames", f);
    return 0;
}

/* a versus select reached without the canonical boot (as from the menu), with options and a record already set. The
   recorder boots canonically once and records three matches: the first; then both players answer REMATCH (no
   select, the same teams and stage); then P1 answers CHARACTER SELECT and P2 REMATCH (a select where P2 keeps their
   characters and colours); then P1 answers QUIT, which ends the session and starts the game normally to the mode
   menu. The round time and the record carry into every file, KOs are captured, and each file re-simulates with no
   mismatch */
static int run_check(void);

/* the check's replays are filed under a folder of its own, removed when it passes */
int versus_rec_run_check_cli(void) {
    char root[600], set_dir[600], pair_dir[600];
    int rc;
    snprintf(root, sizeof root, "%s", host_config_path("versus_rec_check"));
    replay_store_set_root(root);
    rc = run_check();
    replay_store_set_root(NULL);
    if (rc == 0) {
        match_check_dir_of(V.path, set_dir, sizeof set_dir);      /* the last match's, the set's */
        match_check_dir_of(set_dir, pair_dir, sizeof pair_dir);
        RMDIR(set_dir);
        RMDIR(pair_dir);
        RMDIR(root);
    }
    return rc;
}

static int run_check(void) {
    const HOST_PROGRAM* prog = board_program();
    MVC2_MATCH_INFO mi;
    int f, m, ok = 1, fought[3] = { 0, 0, 0 };
    /* each player's answer after each match: both rematch; P1 character select and P2 rematch; P1 quit */
    static const int choice[3][2] = { { 0, 0 }, { 1, 0 }, { 2, -1 } };
    uint8_t live[MVC2R_CARRY_MAX], c[3][MVC2R_CARRY_MAX];
    uint32_t live_len, c_len[3] = { 0, 0, 0 }, kos[3] = { 0, 0, 0 }, after_len = 0;
    uint8_t after[MVC2R_CARRY_MAX];
    char path[3][600] = { "", "", "" };
    MVC2R_HEADER h[3];

    if (prog == NULL || prog->match == NULL) {
        host_log("VERSUS_REC FAIL: no match bridge (run the Dreamcast version)");
        return 1;
    }
    for (f = 0; f < 900 && !prog->match->is_ready(); f++) {     /* the game as it starts, not canonical */
        run_frame(0, 0);
    }
    prog->match->start_versus(0x5EEDu);
    for (f = 0; f < 120; f++) {
        HOST_INPUT in;
        memset(&in, 0, sizeof in);
        host_set_input(&in);
        naomi_run_frame();
    }
    if (!get_info(&mi) || !mi.has_home_mode || mi.home_mode != HOME_VERSUS_MODE || !mi.in_select || !mi.has_carry) {
        host_log("VERSUS_REC FAIL: not at a versus select (mode=%u select=%u carry=%u)", mi.home_mode, mi.in_select,
                 mi.has_carry);
        return 1;
    }
    /* as a player might have them: a 30-second round, and a record of 2 wins and 1 loss for side 0 */
    live_len = replay_carry_get(live, sizeof live);
    if (live_len < 1 + 64 + 10) {
        host_log("VERSUS_REC FAIL: the game gives no carried state (%u bytes)", live_len);
        return 1;
    }
    live[1 + 1] = 0;                    /* option_w.round_time: 30 seconds */
    CARRY_REC(live, 0, 0) = 2;
    CARRY_REC(live, 0, 1) = 1;
    CARRY_REC(live, 1, 0) = 1;
    CARRY_REC(live, 1, 1) = 2;
    replay_carry_apply(live, live_len);

    V.forced = 1;
    V.kit.boots = 0;
    V.menu_boots = 0;
    rd_discard = 1;
    for (m = 0; m < 3 && ok; m++) {
        ok = play_match(choice[m][0], choice[m][1], m == 2, path[m], sizeof path[m], &fought[m]);
    }
    after_len = replay_carry_get(after, sizeof after);     /* the last select's result, kept by the game */
    if (ok) {
        for (f = 0; f < 5; f++) {       /* QUIT's way out, then the normal start to the mode menu */
            run_frame(0, 0);
        }
    }
    get_info(&mi);
    if (ok && (V.on || V.kit.ready != NULL || V.menu_boots != 1 || mi.r_no_0 != 3 || dc_vmu_is_netplay_locked() ||
               host_is_netplay_canonical())) {
        host_log("VERSUS_REC FAIL: QUIT did not end the session with a normal start to the menu (recording %d, "
                 "snapshot %d, menu starts %d, task %u, card locked %d, canonical %d)", V.on, V.kit.ready != NULL,
                 V.menu_boots, mi.r_no_0, dc_vmu_is_netplay_locked(), host_is_netplay_canonical());
        ok = 0;
    }
    versus_rec_stop();
    V.forced = 0;
    if (!ok) {
        return 1;
    }
    if (!fought[0] || !fought[1] || !fought[2]) {
        host_log("VERSUS_REC FAIL: a match never reached the fight (%d %d %d)", fought[0], fought[1], fought[2]);
        return 1;
    }
    if (V.kit.boots != 1) {
        host_log("VERSUS_REC FAIL: %d canonical boots for three matches (want 1)", V.kit.boots);
        return 1;
    }
    for (m = 0; m < 3; m++) {
        if (!match_check_load_hdr(path[m], &h[m]) || !match_check_resim("VERSUS_REC", path[m], &kos[m], c[m], &c_len[m])) {
            return 1;
        }
        if (c_len[m] != live_len || c[m][2] != 0 || CARRY_GAMES(c[m], 0) != 3 + m || CARRY_GAMES(c[m], 1) != 3 + m) {
            host_log("VERSUS_REC FAIL: file %d does not carry the round time and the record (len=%u time=%u games "
                     "%u/%u, want %d)", m + 1, c_len[m], c_len[m] > 2 ? c[m][2] : 0, CARRY_GAMES(c[m], 0),
                     CARRY_GAMES(c[m], 1), 3 + m);
            return 1;
        }
    }
    if (CARRY_REC(c[0], 0, 0) != 2 || CARRY_REC(c[0], 0, 1) != 1) {
        host_log("VERSUS_REC FAIL: the first file's record is not the one set (%u-%u)", CARRY_REC(c[0], 0, 0),
                 CARRY_REC(c[0], 0, 1));
        return 1;
    }
    if (!match_check_same_teams(&h[0], &h[1])) {
        host_log("VERSUS_REC FAIL: the rematch's teams or stage differ (P1 %u/%u/%u vs %u/%u/%u, stage %u vs %u)",
                 h[0].teams[0][0].char_id, h[0].teams[0][1].char_id, h[0].teams[0][2].char_id,
                 h[1].teams[0][0].char_id, h[1].teams[0][1].char_id, h[1].teams[0][2].char_id, h[0].stage_no,
                 h[1].stage_no);
        return 1;
    }
    for (m = 0; m < 3; m++) {
        if (h[2].teams[1][m].char_id != h[1].teams[1][m].char_id || h[2].teams[1][m].color != h[1].teams[1][m].color) {
            host_log("VERSUS_REC FAIL: P2 answered REMATCH but their member %d changed (%u/%u to %u/%u)", m,
                     h[1].teams[1][m].char_id, h[1].teams[1][m].color, h[2].teams[1][m].char_id,
                     h[2].teams[1][m].color);
            return 1;
        }
    }
    /* the rematch section: kept, pending, two locks, then per player work six bytes, the handicap last */
    if (after_len != live_len || after[REMATCH_HANDICAP(1)] != c[2][REMATCH_HANDICAP(1)]) {
        host_log("VERSUS_REC FAIL: P2 answered REMATCH but their handicap changed (%u to %u)",
                 c[2][REMATCH_HANDICAP(1)], after_len ? after[REMATCH_HANDICAP(1)] : 0);
        return 1;
    }
    if (h[1].duration_frames >= h[0].duration_frames) {
        host_log("VERSUS_REC FAIL: the rematch (%u frames) is not shorter than the match with a select (%u)",
                 h[1].duration_frames, h[0].duration_frames);
        return 1;
    }
    for (m = 0; m < 3; m++) {
        host_log("VERSUS_REC: match %d P1 %u/%u/%u P2 %u/%u/%u colours %u/%u/%u", m + 1, h[m].teams[0][0].char_id,
                 h[m].teams[0][1].char_id, h[m].teams[0][2].char_id, h[m].teams[1][0].char_id,
                 h[m].teams[1][1].char_id, h[m].teams[1][2].char_id, h[m].teams[1][0].color, h[m].teams[1][1].color,
                 h[m].teams[1][2].color);
    }
    host_log("VERSUS_REC: P2 at the third: %u/%u/%u colours %u/%u/%u assists %u/%u/%u (at the second %u/%u/%u)",
             h[2].teams[1][0].char_id, h[2].teams[1][1].char_id, h[2].teams[1][2].char_id, h[2].teams[1][0].color,
             h[2].teams[1][1].color, h[2].teams[1][2].color, h[2].teams[1][0].assist_type,
             h[2].teams[1][1].assist_type, h[2].teams[1][2].assist_type, h[1].teams[1][0].assist_type,
             h[1].teams[1][1].assist_type, h[1].teams[1][2].assist_type);
    host_log("VERSUS_REC: P2's handicap %u before the locked select and %u after", c[2][REMATCH_HANDICAP(1)],
             after[REMATCH_HANDICAP(1)]);
    host_log("VERSUS_REC: KO chapters %u, %u, %u; frames %u, %u (rematch), %u; P1 record at the third %u-%u-%u",
             kos[0], kos[1], kos[2], h[0].duration_frames, h[1].duration_frames, h[2].duration_frames,
             CARRY_REC(c[2], 0, 0), CARRY_REC(c[2], 0, 1), CARRY_REC(c[2], 0, 2));
    if (kos[0] + kos[1] + kos[2] == 0) {
        host_log("VERSUS_REC FAIL: no KO was captured");
        return 1;
    }
    {
        char d0[600], d[600];
        match_check_dir_of(path[0], d0, sizeof d0);
        for (m = 1; m < 3; m++) {
            match_check_dir_of(path[m], d, sizeof d);
            if (strcmp(d, d0) != 0) {
                host_log("VERSUS_REC FAIL: match %d is filed in %s, not with the first in %s", m + 1, d, d0);
                return 1;
            }
        }
        match_check_dir_of(d0, d, sizeof d);
        if (strstr(d, " vs ") == NULL || strncmp(d0, replay_store_root(), strlen(replay_store_root())) != 0) {
            host_log("VERSUS_REC FAIL: the set's folder %s is not in a pair's folder of %s", d0, replay_store_root());
            return 1;
        }
        host_log("VERSUS_REC: the three matches are one set, filed in %s", d0);
    }
    for (m = 0; m < 3; m++) {
        remove(path[m]);
    }
    host_log("VERSUS_REC PASS (one boot for three matches: both rematch, one rematch with the other at the select, "
             "quit; options and record carried; KOs captured; all re-simulate)");
    return 0;
}
