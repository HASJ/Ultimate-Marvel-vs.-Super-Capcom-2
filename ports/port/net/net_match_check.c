/*
 * net_match_check.c  --netplay-match-check: netplay's one-replay-per-match, in one process
 *
 * The bot plays three matches in a GGPO synctest session per match (rollbacks and re-simulations happen across each
 * match's end, so its detection is under test), recorded as a netplay series is: both players REMATCH, then P1 answers
 * CHARACTER SELECT and P2 REMATCH, then P1 QUITs. Each file has to be filed in one set, carry the options and the
 * record, have the derived seed, KO chapters and Host and Guest for names, and re-simulate alone from a fresh boot.
 * Then a series closed in the middle of a fight must leave a file marked early (that re-simulates too), and one closed
 * at the select must leave none.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define RMDIR(p) _rmdir(p)
#else
#include <unistd.h>
#define RMDIR(p) rmdir(p)
#endif

#include "match_bot.h"
#include "match_rec.h"
#include "ggpo_glue.h"
#include "replay.h"
#include "replay_store.h"
#include "playback.h"
#include "savestate.h"
#include "naomi_host.h"

extern int rd_discard;

#define SEED 0xC0FFEE11u

static int run_series(const GGPO_GLUE_OPTS* o, int max_frames, int* out_frames) {
    int f;
    rd_discard = 1;
    if (!ggpo_glue_start_synctest_series(3, o, SEED)) {
        host_log("NETMATCH_CHECK FAIL: the series did not start");
        return 0;
    }
    for (f = 0; f < max_frames; f++) {
        if (!ggpo_glue_step_frame(0, 0)) break;
    }
    *out_frames = f;
    return 1;
}

/* the first match's file does not play back: the replay and the series are each run again to the first check that failed,
   and the words of the game's state they differ in are logged (STATE_DIFF lines) */
static void log_difference(const char* path, uint32_t frame) {
    SAVESTATE *replayed = NULL, *played = NULL;
    GGPO_GLUE_OPTS o;
    GGPO_GLUE_STATUS st;

    if (frame == 0) return;
    if (replay_session_open(path)) {
        while (pb_cur() < frame && pb_step(0, 0)) {
        }
        replayed = savestate_alloc();
        if (replayed != NULL && (pb_cur() != frame || !savestate_save(replayed))) {
            savestate_free(replayed);
            replayed = NULL;
        }
        replay_session_close();
    }
    ggpo_glue_opts_default(&o);
    o.bot = 1;
    o.record = 0;
    rd_discard = 1;
    if (replayed != NULL && ggpo_glue_start_synctest_series(3, &o, SEED)) {
        do {
            ggpo_glue_get_status(&st);
        } while ((uint32_t)st.frames_run < frame && ggpo_glue_step_frame(0, 0));
        played = savestate_alloc();
        if (played != NULL && (uint32_t)st.frames_run == frame && savestate_save(played)) {
            host_log("NETMATCH_CHECK: frame %u, the replay's state against the series' own:", frame);
            savestate_diff_log(replayed, played, "netmatch", 40);
        }
        ggpo_glue_stop();
    }
    savestate_free(replayed);
    savestate_free(played);
}

static int check_early(const char* root) {
    GGPO_GLUE_OPTS o;
    char path[600], file[600];
    MVC2R_HEADER h;
    uint32_t kos, clen;
    uint8_t carry[MVC2R_CARRY_MAX];
    int frames;

    /* closed in the middle of a fight: kept, early, without a winner, and it plays back */
    ggpo_glue_opts_default(&o);
    o.bot = 1;
    snprintf(path, sizeof path, "%s/early.mvc2r", root);
    snprintf(o.record_path, sizeof o.record_path, "%s", path);
    if (!run_series(&o, 1700, &frames)) return 0;
    ggpo_glue_stop();
    if (!match_check_load_hdr(path, &h)) {
        host_log("NETMATCH_CHECK FAIL: a series closed in the middle of a fight left no file");
        return 0;
    }
    if (h.rules[MVC2R_RULES_END_FLAGS] != MVC2R_END_EARLY || h.winner_side != -1 || h.duration_frames == 0) {
        host_log("NETMATCH_CHECK FAIL: the early file has flags %u, winner %d, %u frames (want 1, -1, >0)",
                 h.rules[MVC2R_RULES_END_FLAGS], h.winner_side, h.duration_frames);
        return 0;
    }
    if (!match_check_resim("NETMATCH_CHECK", path, &kos, carry, &clen)) return 0;
    host_log("NETMATCH_CHECK: closed mid-fight: kept as early, no winner, %u frames, re-simulates", h.duration_frames);
    remove(path);

    /* closed at the select, no fight: nothing worth keeping */
    snprintf(file, sizeof file, "%s/nofight.mvc2r", root);
    snprintf(o.record_path, sizeof o.record_path, "%s", file);
    if (!run_series(&o, 300, &frames)) return 0;
    ggpo_glue_stop();
    if (match_check_load_hdr(file, &h)) {
        host_log("NETMATCH_CHECK FAIL: a series closed at the select left a file");
        remove(file);
        return 0;
    }
    host_log("NETMATCH_CHECK: closed at the select: nothing kept");
    return 1;
}

/* one bad carry: the game has to refuse it whole (check and apply), and the state it keeps has to be the same bytes as
   before (nothing written to option_w, the records or the rematch) */
typedef struct BAD_CARRY {
    const char* what;
    uint32_t off;           /* the byte (or the first of the bytes) to set */
    uint8_t val[4];
    int n;                  /* bytes to set (0: the length or the version is what is wrong) */
} BAD_CARRY;

#define OPT 1u                          /* option_w's offset in the carry */
#define REC (1u + 64u)                  /* the records */
#define RM (1u + 64u + 10u)             /* the rematch: kept, pending, lock[2], then 6 x (type, pl_type, personal, color, order, handicap) */
#define RMX(i, f) (RM + 4u + (i) * 6u + (f))

static int check_bad_carries(void) {
    static const BAD_CARRY bad[] = {
        { "difficulty 8", OPT + 0, { 8 }, 1 },
        { "difficulty -1", OPT + 0, { 0xFF }, 1 },
        { "round time 4", OPT + 1, { 4 }, 1 },
        { "damage level 4", OPT + 2, { 4 }, 1 },
        { "speed 3", OPT + 3, { 3 }, 1 },
        { "stereo 2", OPT + 4, { 2 }, 1 },
        { "vibration 4", OPT + 6, { 4 }, 1 },
        { "command time 2", OPT + 8, { 2 }, 1 },
        { "adjust x is NaN", OPT + 0x10, { 0, 0, 0xC0, 0x7F }, 4 },
        { "adjust y is 1e9", OPT + 0x14, { 0x6B, 0x28, 0x6E, 0x4E }, 4 },
        { "adjust size 6", OPT + 0x18, { 6 }, 1 },
        { "adjust size -1", OPT + 0x18, { 0xFF, 0xFF, 0xFF, 0xFF }, 4 },
        { "a key does function 12", OPT + 0x20, { 12 }, 1 },
        { "a wins count 100", REC + 0, { 100 }, 1 },
        { "a draws count 200", REC + 7, { 200 }, 1 },
        { "win_max 100", REC + 9, { 100 }, 1 },
        { "kept 2", RM + 0, { 2 }, 1 },
        { "lock 9", RM + 3, { 9 }, 1 },
        { "character 0x3B", RMX(0, 0), { 0x3B }, 1 },
        { "character -1", RMX(2, 0), { 0xFF }, 1 },
        { "pl_type 0x80", RMX(5, 1), { 0x80 }, 1 },
        { "character 0x18 (Abyss)", RMX(1, 0), { 0x18 }, 1 },
        { "pl_type 0x1A (Abyss)", RMX(4, 1), { 0x1A }, 1 },
        { "assist type 3", RMX(1, 2), { 3 }, 1 },
        { "colour 6", RMX(3, 3), { 6 }, 1 },
        { "team place 3", RMX(4, 4), { 3 }, 1 },
        { "handicap 5", RMX(0, 5), { 5 }, 1 },
        { "stage 17", RM + 4u + 36u, { 17 }, 1 },
        { "stage 255", RM + 4u + 36u, { 255 }, 1 },
        { "player 1's select layout 5", RM + 4u + 36u + 1u, { 5 }, 1 },
        { "player 2's select layout 255", RM + 4u + 36u + 2u, { 255 }, 1 },
        { "a wrong version", 0, { 9 }, 1 },
        { "one byte short", 0, { 0 }, 0 },
        { "one byte too long", 0, { 0 }, -1 },
    };
    uint8_t good[MVC2R_CARRY_MAX], t[MVC2R_CARRY_MAX], before[MVC2R_CARRY_MAX], after[MVC2R_CARRY_MAX];
    uint32_t len, blen, alen, i;
    int k;

    len = replay_carry_get(good, sizeof good);
    if (len < RM + 4u + 37u) {
        host_log("NETMATCH_CHECK FAIL: bad carries: the game gives no carried state (%u bytes)", len);
        return 0;
    }
    if (!replay_carry_check(good, len)) {
        host_log("NETMATCH_CHECK FAIL: bad carries: the game's own carried state is refused");
        return 0;
    }
    blen = replay_carry_get(before, sizeof before);
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        uint32_t tl = len;
        memcpy(t, good, len);
        if (bad[i].n > 0) {
            for (k = 0; k < bad[i].n; k++) t[bad[i].off + (uint32_t)k] = bad[i].val[k];
        } else if (bad[i].n == 0) {
            tl = len - 1u;
        } else {
            t[len] = 0;
            tl = len + 1u;
        }
        if (replay_carry_check(t, tl)) {
            host_log("NETMATCH_CHECK FAIL: bad carries: \"%s\" is accepted by the check", bad[i].what);
            return 0;
        }
        if (replay_carry_apply(t, tl)) {
            host_log("NETMATCH_CHECK FAIL: bad carries: \"%s\" was applied", bad[i].what);
            return 0;
        }
        alen = replay_carry_get(after, sizeof after);
        if (alen != blen || memcmp(before, after, blen) != 0) {
            host_log("NETMATCH_CHECK FAIL: bad carries: \"%s\" was refused, but the game's state changed", bad[i].what);
            return 0;
        }
    }
    /* and the good one is applied, so the refusals above are not a game that cannot take one */
    if (!replay_carry_apply(good, len)) {
        host_log("NETMATCH_CHECK FAIL: bad carries: the game's own carried state is not applied");
        return 0;
    }
    host_log("NETMATCH_CHECK: %u bad carried states are refused whole and nothing of them is written; a sound one is applied",
             (unsigned)(sizeof bad / sizeof bad[0]));
    return 1;
}

int net_match_check_cli(void) {
    char root[500], set_dir[600], pair_dir[600], d[600], path[3][600];
    GGPO_GLUE_OPTS o;
    MVC2R_HEADER h[3];
    uint8_t c[3][MVC2R_CARRY_MAX];
    uint32_t c_len[3] = { 0, 0, 0 }, kos[3] = { 0, 0, 0 };
    int m, frames, ok = 0;
    const HOST_PROGRAM* prog = board_program();

    if (prog == NULL || prog->match == NULL) {
        host_log("NETMATCH_CHECK FAIL: no match bridge (run the Dreamcast version)");
        return 1;
    }
#ifdef _WIN32
    _putenv("MVC2_NET_TEST_ROUND30=1");
#endif
    snprintf(root, sizeof root, "%s", host_config_path("netplay_match_check"));
    replay_store_set_root(root);

    ggpo_glue_opts_default(&o);
    o.bot = 1;
    if (!run_series(&o, 40000, &frames)) goto done;
    if (!ggpo_glue_series_over() || ggpo_glue_series_saved_count() != 3) {
        host_log("NETMATCH_CHECK FAIL: after %d frames the series is %s with %d replays (want over, 3)", frames,
                 ggpo_glue_series_over() ? "over" : "still going", ggpo_glue_series_saved_count());
        ggpo_glue_stop();
        goto done;
    }
    for (m = 0; m < 3; m++) ggpo_glue_series_saved(m, path[m], sizeof path[m]);
    ggpo_glue_stop();       /* the canonical clock and unlocks off */

    for (m = 0; m < 3; m++) {
        if (!match_check_load_hdr(path[m], &h[m]) ||
            !match_check_resim("NETMATCH_CHECK", path[m], &kos[m], c[m], &c_len[m])) {
            if (m == 0) log_difference(path[0], match_check_first_mismatch());
            goto done;
        }
        if (h[m].match_seed != ggpo_glue_match_seed(SEED, m)) {
            host_log("NETMATCH_CHECK FAIL: file %d has seed %08X, not the derived %08X", m + 1, h[m].match_seed,
                     ggpo_glue_match_seed(SEED, m));
            goto done;
        }
        if (h[m].rules[MVC2R_RULES_END_FLAGS] != 0 || h[m].winner_side < 0 || h[m].winner_side > 1) {
            host_log("NETMATCH_CHECK FAIL: file %d has flags %u and winner %d (a match that ended: 0 and a winner)",
                     m + 1, h[m].rules[MVC2R_RULES_END_FLAGS], h[m].winner_side);
            goto done;
        }
        if (strcmp(h[m].p1_name, "Host") != 0 || strcmp(h[m].p2_name, "Guest") != 0 ||
            strcmp(h[m].p1_id, "NET-HOST") != 0 || strcmp(h[m].p2_id, "NET-GUEST") != 0) {
            host_log("NETMATCH_CHECK FAIL: file %d names %s/%s (%s/%s), want Host/Guest", m + 1, h[m].p1_name,
                     h[m].p2_name, h[m].p1_id, h[m].p2_id);
            goto done;
        }
        if (c_len[m] < 1 + 64 + 10 || c[m][2] != 0 || CARRY_GAMES(c[m], 0) != m || CARRY_GAMES(c[m], 1) != m) {
            host_log("NETMATCH_CHECK FAIL: file %d carries len=%u round time=%u games %u/%u (want 30 s and %d games)",
                     m + 1, c_len[m], c_len[m] > 2 ? c[m][2] : 0, CARRY_GAMES(c[m], 0), CARRY_GAMES(c[m], 1), m);
            goto done;
        }
    }
    if (!match_check_same_teams(&h[0], &h[1])) {
        host_log("NETMATCH_CHECK FAIL: the rematch's teams or stage differ");
        goto done;
    }
    for (m = 0; m < 3; m++) {
        if (h[2].teams[1][m].char_id != h[1].teams[1][m].char_id || h[2].teams[1][m].color != h[1].teams[1][m].color) {
            host_log("NETMATCH_CHECK FAIL: P2 answered REMATCH but their member %d changed", m);
            goto done;
        }
    }
    if (h[1].duration_frames >= h[0].duration_frames) {
        host_log("NETMATCH_CHECK FAIL: the rematch (%u frames) is not shorter than the match with a select (%u)",
                 h[1].duration_frames, h[0].duration_frames);
        goto done;
    }
    if (kos[0] == 0 || kos[1] == 0 || kos[2] == 0) {
        host_log("NETMATCH_CHECK FAIL: KO chapters %u, %u, %u (each match has some)", kos[0], kos[1], kos[2]);
        goto done;
    }
    match_check_dir_of(path[0], set_dir, sizeof set_dir);
    for (m = 1; m < 3; m++) {
        match_check_dir_of(path[m], d, sizeof d);
        if (strcmp(d, set_dir) != 0) {
            host_log("NETMATCH_CHECK FAIL: match %d is filed in %s, not with the first in %s", m + 1, d, set_dir);
            goto done;
        }
    }
    match_check_dir_of(set_dir, pair_dir, sizeof pair_dir);
    if (strstr(pair_dir, "Host vs Guest") == NULL || strncmp(set_dir, replay_store_root(), strlen(replay_store_root())) != 0) {
        host_log("NETMATCH_CHECK FAIL: the set's folder %s is not in the pair's folder Host vs Guest of %s", set_dir,
                 replay_store_root());
        goto done;
    }
    host_log("NETMATCH_CHECK: three files in %s: frames %u, %u (rematch), %u; KOs %u, %u, %u; seeds derived; winners %d %d %d",
             set_dir, h[0].duration_frames, h[1].duration_frames, h[2].duration_frames, kos[0], kos[1], kos[2],
             h[0].winner_side, h[1].winner_side, h[2].winner_side);
    for (m = 0; m < 3; m++) remove(path[m]);
    RMDIR(set_dir);
    RMDIR(pair_dir);

    if (!check_early(root)) goto done;
    if (!check_bad_carries()) goto done;
    ok = 1;
done:
    replay_store_set_root(NULL);
    RMDIR(root);
    if (ok) {
        host_log("NETMATCH_CHECK PASS (three matches, each its own session and file: rematch, character select, quit; "
                 "one set, Host and Guest, derived seeds, options and record carried, KOs; all re-simulate alone; a "
                 "match cut off mid-fight is kept as early, one with no fight is not; carried states the game cannot have are "
                 "refused whole)");
    }
    return ok ? 0 : 1;
}
