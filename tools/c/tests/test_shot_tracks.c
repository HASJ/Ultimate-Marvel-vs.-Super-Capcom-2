/* Shot tracks (stage 1 of the projectiles view): the preview model of a move holds one track per shot it spawns, on the
 * preview's tick clock, and the fighter's position after each pass. Ryu's Shinkuu Hadouken (a hyper with a flash in the
 * middle) has shots; his first modeled normal has none. Shots that outlive the move go on in the tail; Hyper Grav,
 * which has its own tail, does not get the general one. With the fighter at its round-start x, the
 * Shinkuu Hadouken beam has a horizontal position on every tick. Cyclops's beams (Super Optic Blast, Optic Sweep,
 * Mega Optic Blast) and Morrigan's Finishing Shower each have a shot followed to its free with its animation rows, and
 * none of their shots is lost for a reason the runner now models. So do Gambit's Kinetic Card (its copy macro, and a
 * Sint8 local that wraps), Sonic Boom of character 21 (a loop on a Sint8 local) and Stand MP of character 35
 * (SHL35_04_LW over EF_WK( w )->work). Iron Man's Smart Bomb (shl33_02: a struct view over spd and acc, an inert
 * burst_set) has every one of its works followed to its free. M. Bison's Psycho Explosion has one shl26_00 track whose
 * ticks hold the scale 1.25 the file sets (src/shl26_00.c:549-550), its turn 0 and turn centre, with the fighter at
 * disp_dir 1 on every tick. */
#include "move_preview.h"
#include "routine_run_effects.h"
#include "routine_run_victim.h"
#include "editor_data.h"
#include "calc_core.h"
#include "test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

void suite_shot_tracks(void);

typedef struct {
    CharSourceData cd;
    McCatalog *cat;
    EdMoves moves;
    FdPlDatCharData data;
    bool skipped;  /* another part of the suite runs this test */
    bool borrowed; /* backed by st_cache: rows_close must not free */
} StRows;

#define ST_MAX_CHARS 64
static StRows st_cache[ST_MAX_CHARS];
static bool st_cached[ST_MAX_CHARS];

static void st_cache_free(void)
{
    for (int i = 0; i < ST_MAX_CHARS; i++) {
        if (!st_cached[i]) continue;
        frame_data_free(&st_cache[i].data);
        editor_data_moves_free(&st_cache[i].moves);
        if (st_cache[i].cat) move_catalog_catalog_free(st_cache[i].cat);
        c_data_free(&st_cache[i].cd);
        memset(&st_cache[i], 0, sizeof st_cache[i]);
        st_cached[i] = false;
    }
}

static bool rows_open(StRows *g, int id)
{
    char *err = NULL;
    memset(g, 0, sizeof *g);
    if (id >= 0 && id < ST_MAX_CHARS && st_cached[id]) {
        *g = st_cache[id];
        g->skipped = false;
        g->borrowed = true;
        return true;
    }
    calc_root_set(test_root());
    bool loaded = c_data_load_character(test_root(), id, &g->cd, &err);
    CHECK(loaded);
    free(err);
    err = NULL;
    if (!loaded) return false;
    char *od = move_catalog_override_dir(test_root());
    g->cat = move_catalog_build_catalog(test_root(), id, NULL, true, NULL, od, &err);
    free(od);
    CHECK(g->cat != NULL);
    free(err);
    err = NULL;
    if (!g->cat) { c_data_free(&g->cd); return false; }
    bool built = editor_data_build_editor_moves(test_root(), id, &g->cd, g->cat, NULL, NULL, &g->moves, &err);
    CHECK(built);
    free(err);
    frame_data_from_char_data(id, &g->cd, &g->data);
    if (built && id >= 0 && id < ST_MAX_CHARS) {
        st_cache[id] = *g;
        st_cached[id] = true;
        g->borrowed = true;
    }
    return built;
}

static void rows_close(StRows *g)
{
    if (g->skipped || g->borrowed) {
        memset(g, 0, sizeof *g);
        return;
    }
    frame_data_free(&g->data);
    editor_data_moves_free(&g->moves);
    if (g->cat) move_catalog_catalog_free(g->cat);
    c_data_free(&g->cd);
}

/* In three parts (test.h): the suite's own steps in turn, each rows_mine or st_mine of suite_shot_tracks counting one (the
 * rows_open calls inside a test count nothing, so every part numbers the steps alike). */
TEST_SUITE_PARTS(3)

static size_t st_item;

static bool st_mine(void)
{
    return test_part_has(st_item++);
}

/* rows_open for a step of this part; for a step of another part, false, with nothing for rows_close to free */
static bool rows_mine(StRows *g, int id)
{
    if (st_mine()) return rows_open(g, id);
    memset(g, 0, sizeof *g);
    g->skipped = true;
    return false;
}

static const EdMove *rows_find(const StRows *g, const char *category, const char *label_prefix)
{
    for (size_t i = 0; i < g->moves.n; i++)
        if (!strcmp(g->moves.v[i].category, category) &&
            !strncmp(g->moves.v[i].label, label_prefix, strlen(label_prefix))) return &g->moves.v[i];
    return NULL;
}

static MovePreviewStatus build_row(const StRows *g, const EdMove *m, MovePreview *p)
{
    char *reason = NULL;
    MovePreviewStatus st = move_preview_build_editor_status(test_root(), test_root(), &g->data, m, p, &reason);
    if (reason && st != MOVE_PREVIEW_MODELED) fprintf(stderr, "shot_tracks: %s %s: %s\n", m->category, m->label, reason);
    free(reason);
    return st;
}

/* (a) and (c): Shinkuu Hadouken is modeled, has shots, and every track is well formed and closed. */
static void test_shinkuu(const StRows *g)
{
    const EdMove *m = rows_find(g, "Hypers", "Shinkuu Hadouken");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    MovePreviewStatus status = build_row(g, m, &p);
    CHECK_INT_EQ(status, MOVE_PREVIEW_MODELED);
    CHECK(p.shots.n >= 1);
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        /* Ryu's own files: the beam (shl00_01) and its pls00_01 effect, which the plan's PLS lists also track. */
        CHECK(s->stem && (!strncmp(s->stem, "shl00_", 6) || !strncmp(s->stem, "pls00_", 6)));
        CHECK(s->ticks.n >= 1);
        if (!s->ticks.n) continue;
        CHECK(s->first_tick >= 0 && s->first_tick < p.total + p.tail);
        CHECK(s->first_tick == s->ticks.v[0].tick);
        CHECK(s->last_tick == s->ticks.v[s->ticks.n - 1].tick);
        for (size_t k = 1; k < s->ticks.n; k++) CHECK(s->ticks.v[k].tick > s->ticks.v[k - 1].tick);
        CHECK((s->end == RR_SHOT_LOST) == (s->why != NULL && s->why[0] != 0));
    }
    CHECK(p.fighter_pos.n >= 1 && p.fighter_pos.n <= (size_t)p.total);
    for (size_t k = 1; k < p.fighter_pos.n; k++) CHECK(p.fighter_pos.v[k].tick > p.fighter_pos.v[k - 1].tick);
    /* (c) the tail: no track is left open, and a track that outlives the move is in the tail. */
    for (size_t i = 0; i < p.shots.n; i++) {
        CHECK(p.shots.v[i].end != RR_SHOT_OPEN);
        CHECK(p.shots.v[i].last_tick < p.total + RRX_TAIL_LIMIT);
        if (p.shots.v[i].end == RR_SHOT_CUT) CHECK_INT_EQ(p.shots.v[i].last_tick, p.total + RRX_TAIL_LIMIT - 1);
    }
    CHECK(p.tail >= 0 && p.tail <= RRX_TAIL_LIMIT);
    move_preview_free(&p);
}

/* (e) the anchored shots run: Shinkuu Hadouken's shots are placed from a fighter at its round-start x, the fighter's
 * first position is that x (pl_data_tbl.c:150-152), and a projectile followed to its end has x on every tick. */
static void test_anchor(const StRows *g)
{
    const EdMove *m = rows_find(g, "Hypers", "Shinkuu Hadouken");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    if (p.shots_anchor != MOVE_PREVIEW_SHOTS_ANCHORED)
        fprintf(stderr, "shot_tracks: Shinkuu Hadouken anchor %d: %s\n", p.shots_anchor,
                p.shots_anchor_why ? p.shots_anchor_why : "-");
    CHECK_INT_EQ(p.shots_anchor, MOVE_PREVIEW_SHOTS_ANCHORED);
    CHECK(p.fighter_pos.n >= 1);
    if (p.fighter_pos.n) {
        CHECK(p.fighter_pos.v[0].x_known);
        CHECK(fabsf(fabsf(p.fighter_pos.v[0].x) - 128.0f * 1.6666666f) <= 0.01f);
    }
    bool whole = false;
    for (size_t i = 0; i < p.shots.n && !whole; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strncmp(s->stem, "shl00_", 6) || s->end == RR_SHOT_LOST || !s->ticks.n) continue;
        bool all = true;
        for (size_t k = 0; k < s->ticks.n; k++) all = all && s->ticks.v[k].x_known;
        whole = all;
    }
    CHECK(whole);
    move_preview_free(&p);
}

/* (d) Magneto's Hyper Grav has its own tail, so the general one must not run: no track carries its mark. */
static void test_grav(const StRows *g)
{
    const EdMove *m = rows_find(g, "Specials", "Hyper Grav");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview q = {0};
    CHECK_INT_EQ(build_row(g, m, &q), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(q.grav.present, 1);
    for (size_t i = 0; i < q.shots.n; i++) CHECK(q.shots.v[i].end != RR_SHOT_CUT);
    move_preview_free(&q);
}

/* (b) the first modeled move of category "Normals": no shot at all. */
static void test_normal(const StRows *g)
{
    bool found = false;
    for (size_t i = 0; i < g->moves.n && !found; i++) {
        const EdMove *m = &g->moves.v[i];
        if (strcmp(m->category, "Normals")) continue;
        MovePreview q = {0};
        char *reason = NULL;
        MovePreviewStatus st = move_preview_build_editor_status(test_root(), test_root(), &g->data, m, &q, &reason);
        free(reason);
        if (st == MOVE_PREVIEW_MODELED) {
            found = true;
            CHECK_INT_EQ(q.shots.n, 0);
            CHECK_INT_EQ(q.tail, 0);
        }
        move_preview_free(&q);
    }
    CHECK(found);
}

/* A move's tracks of the files stem_prefix names: at least one reaches want_end with an animation row on every tick,
 * and none is lost for any of the reasons in gone (substrings, NULL-terminated), which the run now models. */
static void test_followed_end(const StRows *g, const char *category, const char *label, const char *stem_prefix,
                              RrShotEnd want_end, const char *const *gone)
{
    const EdMove *m = rows_find(g, category, label);
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    bool reached = false;
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strncmp(s->stem, stem_prefix, strlen(stem_prefix))) continue;
        for (const char *const *r = gone; *r; r++)
            if (s->why && strstr(s->why, *r)) {
                fprintf(stderr, "shot_tracks: %s %s: %s lost: %s\n", category, label, s->stem, s->why);
                CHECK(false);
            }
        if (s->end != want_end || !s->ticks.n) continue;
        bool rows = true;
        for (size_t k = 0; k < s->ticks.n; k++) rows = rows && s->ticks.v[k].row >= 0;
        reached = reached || rows;
    }
    if (!reached) fprintf(stderr, "shot_tracks: %s %s: no %s track reached end %d with its rows\n",
                          category, label, stem_prefix, (int)want_end);
    CHECK(reached);
    move_preview_free(&p);
}

static void test_followed(const StRows *g, const char *category, const char *label, const char *stem_prefix,
                          const char *const *gone)
{
    test_followed_end(g, category, label, stem_prefix, RR_SHOT_FREED, gone);
}

/* Cyclops's beams (shl06_01, whose set2 routine is in pls06_01.c, and shl06_02) and Morrigan's Finishing Shower
 * (shl03_01): the losses the runner models now do not come back. */
static void test_cyclops(const StRows *g)
{
    static const char *const beam[] = {"beam_st", "a dereference the run does not read", "SHL06_01_LW",
                                       "argument the run does not hold: row", "scr_in_x_ck", "get_2d_pos", NULL};
    test_followed(g, "Hypers", "Super Optic Blast", "shl06_01", beam);
    test_followed(g, "Specials", "Optic Sweep", "shl06_01", beam);
    /* shl06_02: head and pieces all follow through scr_in_x_ck to their free. */
    static const char *const mega[] = {"a dereference the run does not read", "SHL06_01_LW",
                                       "argument the run does not hold: row", "scr_in_x_ck", "too many statements", NULL};
    test_followed(g, "Hypers", "Mega Optic Blast", "shl06_02", mega);
    /* Optic Blast: the row carries sp_type 0 (com_catch's 0x000d no longer makes it ambiguous, src/s_pl06.c:61,200-209),
     * so shl06_01_pos_set (src/shl06_01.c:477) places the head; the first trail work reads its cleared alt_flag
     * (src/hit_work.c:92, src/shl06_01.c:398); the ground and cut marks of pls06_01 read the beam's own area through
     * PLS06_01_TRAIL (src/pls06_01.c:11-18,421,441). Every work of the beam is followed to its free. */
    static const char *const blast[] = {"pl_sp_type", "alt_flag", "PLS06_01_TRAIL", "pos_a", "pos_b",
                                        "a field of a pointer the run does not hold", NULL};
    /* Optic Sweep's ground mark reads pos_a, the beam's Float ground_x and ground_y (src/shl06_01.c:27-28,361-362); the
     * mark is hidden (no row) until the beam reaches the ground (src/pls06_01.c:418-423). */
    static const char *const labels[] = {"Optic Blast (LP)", "Optic Blast (HP)", "Optic Sweep"};
    for (size_t k = 0; k < 3; k++) {
        test_followed(g, "Specials", labels[k], "shl06_01", blast);
        const EdMove *mv = rows_find(g, "Specials", labels[k]);
        if (!mv) continue;
        MovePreview p = {0};
        CHECK_INT_EQ(build_row(g, mv, &p), MOVE_PREVIEW_MODELED);
        size_t n = 0, freed = 0, marks = 0;
        for (size_t i = 0; i < p.shots.n; i++) {
            const MovePreviewShot *s = &p.shots.v[i];
            if (!s->stem || (strncmp(s->stem, "shl06_01", 8) && strncmp(s->stem, "pls06_01", 8))) continue;
            n++;
            if (!strncmp(s->stem, "pls06_01", 8)) marks++;
            if (s->end == RR_SHOT_FREED) freed++;
            else fprintf(stderr, "shot_tracks: %s: a work of %s ends %d: %s\n", labels[k], s->stem, (int)s->end,
                         s->why ? s->why : "-");
        }
        CHECK(n >= 4);
        CHECK(marks >= 1);
        CHECK_INT_EQ((long long)freed, (long long)n);
        move_preview_free(&p);
    }
}

static void test_morrigan(const StRows *g)
{
    static const char *const shower[] = {"BODY_SIZE_SET", "ef_char_set", "scr_in_x_ck", NULL};
    test_followed(g, "Hypers", "Finishing Shower", "shl03_01", shower);
}

/* Step 3: ordinary fight camera and screen checks (scr_in_x_ck, scr_in_ck, scr_in_y_ck). */
static void test_iron_man(const StRows *g)
{
    static const char *const screen[] = {"scr_in_x_ck", "scr_in_ck", "scr_in_y_ck", NULL};
    test_followed(g, "Specials", "Unibeam (LP)", "shl33_00", screen);
    test_followed(g, "Hypers", "Proton Cannon", "shl33_04", screen);
}

static void test_war_machine(const StRows *g)
{
    static const char *const screen[] = {"scr_in_x_ck", "scr_in_ck", "scr_in_y_ck", NULL};
    test_followed_end(g, "Specials", "Shoulder Cannon (LP)", "shl2e_05", RR_SHOT_LEFT_SCREEN, screen);
    test_followed(g, "Hypers", "Proton Cannon", "shl2e_06", screen);
}

static void test_sabretooth(const StRows *g)
{
    static const char *const screen[] = {"scr_in_x_ck", "scr_in_ck", "scr_in_y_ck", NULL};
    test_followed(g, "Hypers", "Hyper Birdie", "shl2b_01", screen);
    /* pls2b_00 is spawned into CHAIN_PLS by shl2b_01 (CHAIN_SHL), so its first CHAIN_PLS tick is the tick after spawn
     * (src/all_move.c:29-31, src/pls2b_00.c:24,90,101). Verify it reaches RR_SHOT_FREED with no screen-check loss. */
    const EdMove *m = rows_find(g, "Hypers", "Hyper Birdie");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    bool freed = false;
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strncmp(s->stem, "pls2b_00", 8)) continue;
        for (const char *const *r = screen; *r; r++)
            CHECK(!(s->why && strstr(s->why, *r)));
        if (s->end != RR_SHOT_FREED || s->ticks.n < 2) continue;
        bool rows = true;
        for (size_t k = 1; k < s->ticks.n; k++) rows = rows && s->ticks.v[k].row >= 0;
        freed = freed || rows;
    }
    CHECK(freed);
    move_preview_free(&p);
}

/* Step 4: general effect struct/float tables, dir_spd_move, CHAR_NO local union aliasing, and no phantom
 * join_unknown spawns. */
static void test_silver_samurai(const StRows *g)
{
    static const char *const shape[] = {"SHL2F_02_SHAPE", NULL};
    test_followed(g, "Hypers", "Raimeiken", "shl2f_02", shape);
}

static void test_iceman(const StRows *g)
{
    static const char *const ice[] = {"shl09_01_spd", "pls09_01_ofs_tbl", NULL};
    /* shl09_01_part_set inserts child pieces at LIST_TOP of CHAIN_SHL (src/shl09_01.c:48) ahead of the walking
     * spawner, so their shl09_01_init sets the animation row on the tick after spawn (ticks 1..N-1). */
    const EdMove *m = rows_find(g, "Hypers", "Arctic Attack");
    CHECK(m != NULL);
    if (m) {
        MovePreview p = {0};
        CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
        bool freed = false;
        for (size_t i = 0; i < p.shots.n; i++) {
            const MovePreviewShot *s = &p.shots.v[i];
            if (!s->stem || strncmp(s->stem, "shl09_01", 8)) continue;
            for (const char *const *r = ice; *r; r++)
                CHECK(!(s->why && strstr(s->why, *r)));
            if (s->end != RR_SHOT_FREED || s->ticks.n < 2) continue;
            bool rows = true;
            for (size_t k = 1; k < s->ticks.n; k++) rows = rows && s->ticks.v[k].row >= 0;
            freed = freed || rows;
        }
        CHECK(freed);
        move_preview_free(&p);
    }
    /* Stand LK must not leak speculative pl09_main pls09_01 works. */
    m = rows_find(g, "Normals", "Stand LK");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(p.shots.n, 0);
    move_preview_free(&p);
}

static void test_doom(const StRows *g)
{
    static const char *const photon[] = {"dir_spd_move", NULL};
    static const char *const shield[] = {"char_no.b.grp", NULL};
    test_followed(g, "Hypers", "Photon Array", "shl0f_02", photon);
    test_followed(g, "Specials", "Molecular Shield", "shl0f_05", shield);
}

static void test_megaman(const StRows *g)
{
    static const char *const buster[] = {"PLS1C_00_DATA", "PL1C_SHOT_DATA", "ef_char_set", NULL};
    test_followed(g, "Specials", "Mega Buster (charged)", "pls1c_00", buster);
    test_followed(g, "Specials", "Mega Buster (charged)", "shl1c_01", buster);
}

static void test_jin(const StRows *g)
{
    static const char *const dyn[] = {"shl37_00_spark_tbl", NULL};
    test_followed(g, "Specials", "Saotome Dynamite (LP)", "shl37_00", dyn);
}

static void test_psylocke(const StRows *g)
{
    static const char *const kocho[] = {"a float member of a pointer", "dir_spd_move", NULL};
    test_followed(g, "Hypers", "Kocho-Gakure", "shl08_01", kocho);
}

/* Step 2: a file's copy macros, the Sint8 locals of effect code and the EF_WK( w )->work accessor. */
static void test_gambit(const StRows *g)
{
    static const char *const card[] = {"_COPY", "too many statements", NULL};
    test_followed(g, "Specials", "Kinetic Card (LP)", "shl28_00", card);
}

static void test_sonic(const StRows *g)
{
    static const char *const boom[] = {"a loop that does not end", NULL};
    test_followed(g, "Specials", "Sonic Boom", "shl21_00", boom);
}

static void test_ef_wk_lw(const StRows *g)
{
    static const char *const lw[] = {"SHL35_04_LW", NULL};
    test_followed(g, "Normals", "Stand MP", "shl35_04", lw);
}

/* Iron Man's Smart Bomb (shl33_02): both bombs and their trail images are followed to their free. The trail keeps its
 * last four places as Sint16 x[4] and y[4] over the work's spd and acc (a struct view), and burst_set is inert. */
static void test_smart_bomb(const StRows *g)
{
    static const char *const gone[] = {"burst_set", "SHL33_02_TRAIL", "an assignment target the run does not read",
                                       "a field view of a float", "a float that is not a finite number", NULL};
    test_followed(g, "Command Normals", "Smart Bomb", "shl33_02", gone);
    const EdMove *m = rows_find(g, "Command Normals", "Smart Bomb");
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    size_t n = 0, freed = 0;
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strncmp(s->stem, "shl33_02", 8)) continue;
        n++;
        if (s->end == RR_SHOT_FREED) freed++;
        else fprintf(stderr, "shot_tracks: Smart Bomb: a work of %s ends %d: %s\n", s->stem, (int)s->end, s->why ? s->why : "-");
    }
    CHECK(n >= 4);
    CHECK_INT_EQ((long long)freed, (long long)n);
    move_preview_free(&p);
}

/* M. Bison's Psycho Explosion (26): shl26_00.c:549-550 sets the work's scale.x and scale.y to 1.25f, and its track
 * carries that on every tick, with rot[2] 0 (it is never written: Pull_work zeroed it, hit_work.c:93) and the turn
 * centre known; the fighter's disp_dir, 1 for the preview, is on every one of his ticks. */
static void test_psycho_explosion_scale(const StRows *g)
{
    const EdMove *m = rows_find(g, "Hypers", "Psycho Explosion");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    size_t tracks = 0, ticks = 0, at_125 = 0;
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strcmp(s->stem, "shl26_00")) continue;
        tracks++;
        for (size_t k = 0; k < s->ticks.n; k++) {
            const MovePreviewShotTick *q = &s->ticks.v[k];
            ticks++;
            at_125 += q->scale_x_known && q->scale_y_known && q->scale_x == 1.25f && q->scale_y == 1.25f &&
                      q->rot_known && q->rot == 0 && q->rot_ofs_known;
        }
    }
    fprintf(stderr, "shot_tracks: Psycho Explosion: %zu shl26_00 tracks, %zu ticks, %zu at scale 1.25\n", tracks, ticks,
            at_125);
    CHECK_INT_EQ(tracks, 1);
    CHECK(ticks >= 1);
    CHECK_INT_EQ(at_125, ticks);
    CHECK(p.fighter_pos.n >= 1);
    for (size_t k = 0; k < p.fighter_pos.n; k++) CHECK_INT_EQ(p.fighter_pos.v[k].dir, 1);
    move_preview_free(&p);
}

static void test_all_freed(const StRows *g, const char *category, const char *label, const char *stem_prefix,
                           size_t min_n);

/* Iron Man's flight (pls2e_00) is followed through the N_FLY the move's end call starts (src/pl_act.c:54-57) to its
 * free when his flight's timer runs out (routine_run_tail.c, flight_end; test_brook_flight_2e); War Destroyer's column
 * is in test_tail_ground_2e. The flight picture's own state is a struct over spd (src/pls2e_00.c:10-14,298). */
static void test_war_destroyer(const StRows *g)
{
    test_all_freed(g, "Specials", "Flight", "pls2e_00", 2);
    static const char *const anim[] = {"struct_view->anim_no", NULL};
    test_followed(g, "Normals", "Crouch HP", "pls2e_00", anim);
}

/* A shot file's own function-like macros expand as the preprocessor does (SHL22_00_FLY src/shl22_00.c:28-32,
 * PLS10_00_POS src/pls10_00.c:24-27, DEG_ANG src/shl13_00.c:8), dir_move of an effect (src/o_sub1.c:223-232),
 * nlArcTan (src/lib/libnaomi/nlmath.c:86-104) and a struct of the file over another work's own area. */
static void test_file_macros_22(const StRows *g)
{
    static const char *const fly[] = {"SHL22_00_FLY", NULL};
    test_followed(g, "Hypers", "Shinkuu Hadouken", "shl22_00", fly);
}
static void test_file_macros_10(const StRows *g)
{
    static const char *const pos[] = {"PLS10_00_POS", NULL};
    test_followed(g, "Specials", "Beacon Bomb (LP)", "pls10_00", pos);
}
static void test_file_macros_13(const StRows *g)
{
    static const char *const deg[] = {"DEG_ANG", NULL};
    test_followed(g, "Hypers", "Mille Fantomes", "shl13_00", deg);
}
static void test_dir_move_36(const StRows *g)
{
    static const char *const dm[] = {"dir_move", NULL};
    test_followed(g, "Hypers", "Power Gem", "pls36_03", dm);
}
static void test_viper_beam(const StRows *g)
{
    static const char *const cv[] = {"nlArcTan", "k0", "own_view", NULL};
    test_followed(g, "Hypers", "Hyper Viper Beam", "shl17_03", cv);
    static const char *const cv0[] = {"nlArcTan", "own_view", NULL};
    test_followed(g, "Specials", "Viper Beam (LP)", "shl17_00", cv0);
}

/* No track of the stem is lost on why_part. */
static void test_not_lost_on(const StRows *g, const char *category, const char *label, const char *stem_prefix,
                             const char *why_part)
{
    const EdMove *m = rows_find(g, category, label);
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strncmp(s->stem, stem_prefix, strlen(stem_prefix))) continue;
        if (s->end == RR_SHOT_LOST && s->why && strstr(s->why, why_part)) {
            fprintf(stderr, "shot_tracks: %s %s: %s lost: %s\n", category, label, s->stem, s->why);
            CHECK(false);
        }
    }
    move_preview_free(&p);
}

/* Part 3: a shot reads its fighter's opponent, the still one where the round starts it (src/pls36_01.c:133-135,
 * src/pl_data_tbl.c:150-152); the fighter's hyper_stop_flag once the run's freeze is over (src/pl_sub.c:1568-1598);
 * ground_ck of a shot (src/o_sub1.c:171-178, src/scr.c:364); y camera modes 3 and 4 that follow the fighter itself
 * (src/scr.c:281,970-1006). */
static void test_still_rival_36(const StRows *g)
{
    static const char *const em[] = {"ew->obj_flag > ew->pos.y", NULL};
    test_followed(g, "Hypers", "Gauntlet Space", "shl36_02", em);
}
static void test_stop_over_35(const StRows *g)
{
    test_not_lost_on(g, "Hypers", "Judgement Day", "shl35_04", "hyper_stop_flag");
    /* the frame counter that picks the attack number (src/shl35_04.c:1318-1324) is test_gale_clock_35's */
}
static void test_ground_ck_31(const StRows *g)
{
    static const char *const gc[] = {"ground_ck", NULL};
    test_followed(g, "Hypers", "Stampede Sword", "shl31_01", gc);
    test_followed(g, "Assists", "Dancing Sword (L)", "shl31_00", gc);
}
static void test_cam_y_own_1d(const StRows *g)
{
    static const char *const cy[] = {"camera y", NULL};
    test_followed(g, "Hypers", "Hyper Roll", "shl1d_06", cy);
}

/* Part 4: every track of the stem in the move is freed, and there are at least min_n. */
static void test_all_freed(const StRows *g, const char *category, const char *label, const char *stem_prefix,
                           size_t min_n)
{
    const EdMove *m = rows_find(g, category, label);
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    size_t n = 0, freed = 0;
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strncmp(s->stem, stem_prefix, strlen(stem_prefix))) continue;
        n++;
        if (s->end == RR_SHOT_FREED) freed++;
        else fprintf(stderr, "shot_tracks: %s %s: %s ends %d: %s\n", category, label, s->stem, (int)s->end,
                     s->why ? s->why : "-");
    }
    CHECK(n >= min_n);
    CHECK_INT_EQ((long long)freed, (long long)n);
    move_preview_free(&p);
}

/* Part 4: the fighter's own routines that read Sys->game_timer0 only to pick the look are run on the preview's clock
 * (tick - 1) & 15: the fighter's dir of Hyper Mega Man and Hyper Roll that picks disp_flag (src/s_pl1c.c:3892,
 * src/s_pl1d.c:3794, src/pls1c_00.c:294-303). A shot's code reads the preview's frame counter (rrx_preview_clock, the
 * preview's chosen version, user ruling 2026-12-03): the head and part rows of shl1c_05 (src/shl1c_05.c:193-210), a
 * palette (src/pls26_00.c:467-489), a blink (src/shl38_00.c, Hoover's, not checked until bead mvc2-naomi-dc-o63), a drawing place (src/pls1f_00.c:478-485) and an
 * attack number (src/shl2c_01.c:89-95). */
static void test_clock_look_1c(const StRows *g)
{
    test_all_freed(g, "Hypers", "Hyper Mega Man", "shl1c_05", 60);
    test_all_freed(g, "Hypers", "Hyper Mega Man", "pls1c_00", 48);
}
static void test_clock_look_1d(const StRows *g)
{
    test_all_freed(g, "Hypers", "Hyper Roll", "pls1c_00", 64);
}
static void test_clock_look_26(const StRows *g)
{
    static const char *const ck[] = {"game_timer0", NULL};
    test_followed(g, "Specials", "Psycho Shot (LP)", "pls26_00", ck);
}
/* Hoover's blink (src/shl38_00.c) came from the stock Commando Strike. Since the move calls its helper like an assist
 * (it ends on its first frame and pl38_main sends the helper later), the routine model, which runs no character's main,
 * cannot preview it: the check waits for that model (bead mvc2-naomi-dc-o63). */
static void test_clock_look_38(const StRows *g)
{
    (void)g;
}
static void test_clock_look_1f(const StRows *g)
{
    static const char *const ck[] = {"game_timer0", NULL};
    test_followed(g, "Hypers", "Cool Hunting", "pls1f_00", ck);
}
static void test_clock_attack_2c(const StRows *g)
{
    /* every spark leaves the screen (src/shl2c_01.c:89-95 picks its attack on the preview's counter) */
    static const char *const ck[] = {"game_timer0", NULL};
    test_followed_end(g, "Hypers", "Magnetic Tempest", "shl2c_01", RR_SHOT_LEFT_SCREEN, ck);
}


/* Rowan, group 1: a branch the run cannot take on an operand of || or && names that operand's own text, as the other
 * branch reasons name their condition (src/pls04_00.c:219 `pl_w->routine_0 == 2 || pl_w->routine_1`). */
static void test_lost_names(const StRows *g, const char *category, const char *label, const char *stem_prefix,
                            const char *why_part)
{
    const EdMove *m = rows_find(g, category, label);
    bool seen = false;
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strncmp(s->stem, stem_prefix, strlen(stem_prefix))) continue;
        if (s->end == RR_SHOT_LOST && s->why && strstr(s->why, why_part)) seen = true;
    }
    if (!seen) fprintf(stderr, "shot_tracks: %s %s: no %s lost on %s\n", category, label, stem_prefix, why_part);
    CHECK(seen);
    move_preview_free(&p);
}
static void test_logic_operand_04(const StRows *g)
{
    test_not_lost_on(g, "Specials", "Royal Judgement (air) (LK)", "pls04_00", "left of");
    test_not_lost_on(g, "Specials", "Royal Judgement (air) (LK)", "pls04_00", "right of");
    /* Was lost on pl_w->routine_0 == 2: that routine_0 is the shl04_01 shot's (src/pls04_00.c:219,72,
     * src/s_pl04.c:1304), which the jump's peak (Lark, test_lark_peak_04) lets the run follow now. */
    test_not_lost_on(g, "Specials", "Royal Judgement (air) (LK)", "pls04_00", "pl_w->routine_0 == 2");
}
/* Larch 1: a VEC3 copied whole into a member of the file's own struct (src/shl16_01.c:110-111) or into a VEC3 local
 * (src/shl36_00.c:279-281, src/shl35_02.c:357-361), caldir_pos_256 between two VEC3s (src/o_sub1.c:198-201 over
 * ports/port/nl/nl_matha.c:30-58), and land_dust_set( &pos, -1 ), which only makes dust (src/land_dust.c:230-238). */
static void test_vec3_16(const StRows *g)
{
    static const char *const v[] = {"the address of a float", "caldir_pos_256", NULL};
    test_followed(g, "Hypers", "Bone Burst", "shl16_01", v);
}
static void test_vec3_35_36_38(void)
{
    StRows r;
    if (rows_open(&r, 0x35)) test_not_lost_on(&r, "Hypers", "Armageddon", "shl35_02", "the address of a float");
    rows_close(&r);
    if (rows_open(&r, 0x36)) test_not_lost_on(&r, "Hypers", "Power Gem", "shl36_00", "the address of a float");
    rows_close(&r);
    if (rows_open(&r, 0x38)) {
        static const char *const d[] = {"the address of a float", "land_dust_set", NULL};
        test_followed(&r, "Hypers", "Captain Sword", "shl38_00", d);
    }
    rows_close(&r);
}
static void test_land_dust_09(const StRows *g)
{
    static const char *const d[] = {"land_dust_set", NULL};
    test_followed(g, "Specials", "Ice Avalanche (LK)", "shl09_02", d);
}

/* A coffin's landing shakes the screen (src/shl04_00.c:131-132, src/scr.c:1136-1179); the ordinary camera plays the
 * quake, so the next coffin's start at scr_top and every coffin's leave are held. */
static void test_quake_04(void)
{
    StRows r;
    if (rows_open(&r, 0x04)) {
        static const char *const q[] = {"scr_top", "ground_y", NULL};
        test_followed(&r, "Specials", "Coffin Dance (L)", "shl04_00", q);
        test_followed(&r, "Hypers", "Coffin Fall", "shl04_00", q);
    }
    rows_close(&r);
}

/* Beam Throw: the camera follows both points in a ground throw (src/scr.c:842-890), so the beam's screen check is
 * held and its tracks reach the end of the move. Shienbu: pl14_main's scale.x = 1.0f on every path
 * (src/s_pl14.c:383-387) is held, so the shot's scale copy is known. */
static void test_screen_06_14(void)
{
    StRows r;
    if (rows_open(&r, 0x06)) {
        static const char *const b[] = {"scr_in_x_ck", NULL};
        test_followed_end(&r, "Throws", "Beam Throw", "shl06_01", RR_SHOT_OPEN, b);
    }
    rows_close(&r);
    if (rows_open(&r, 0x14)) {
        static const char *const s[] = {"horizontal size or scale", NULL};
        test_followed(&r, "Specials", "Shienbu", "shl14_00", s);
    }
    rows_close(&r);
}

/* Float calls and values: nlPow by squaring for a whole power (src/lib/libnaomi/nlmath.c:321-349,
 * src/pls03_00.c:285); pl03_aim's own table (include/pl03_def.h:70-78, src/shl03_00.c:212); alpha copied with the
 * drawing block (include/pl_work.h:644, round-start 1 at src/pl_sub.c:401); a row pointer moved into the table's
 * later rows (src/shl22_00.c:139,169-170); *xp of `Float *xp = &shl35_01_x` (src/shl35_01.c:81,96-98). */
static void test_floats_g4(void)
{
    StRows r;
    if (rows_open(&r, 0x03)) {
        static const char *const pw[] = {"nlPow", NULL};
        test_followed(&r, "Hypers", "Finishing Shower", "pls03_00", pw);
        test_not_lost_on(&r, "Specials", "Diagonal Soul Fist (LP)", "shl03_00", "pl03_aim");
    }
    rows_close(&r);
    static const char *const alpha[] = {"alpha", NULL};
    if (rows_open(&r, 0x3a)) test_followed(&r, "Normals", "Crouch LP", "shl3a_03", alpha);
    rows_close(&r);
    if (rows_open(&r, 0x12)) test_followed(&r, "Hypers", "Engetsu", "shl12_00", alpha);
    rows_close(&r);
    if (rows_open(&r, 0x13)) test_followed(&r, "Specials", "Sublimation", "pls13_00", alpha);
    rows_close(&r);
    if (rows_open(&r, 0x16)) test_followed(&r, "Hypers", "Stinger Bones", "pls16_04", alpha);
    rows_close(&r);
    if (rows_open(&r, 0x22)) {
        static const char *const b[] = {"float pointer outside its array bounds", NULL};
        test_followed(&r, "Specials", "Dark Hadouken (HP)", "shl22_00", b);
        test_not_lost_on(&r, "Specials", "Dark Air Hadouken (LP)", "shl22_00", "float pointer outside");
    }
    rows_close(&r);
    if (rows_open(&r, 0x35)) {
        static const char *const x[] = {"a float stored where the run does not read", NULL};
        test_followed(&r, "Specials", "Dark Thunder (LP)", "shl35_01", x);
    }
    rows_close(&r);
}

/* Rowan, group 2: integer pointers and arrays. A field view kept in a pointer of its type (src/pls0d_00.c:8,38-39); a
 * pointer walking the rows of an [A][B] table (src/pls0e_00.c:14-20,117-120); an automatic VEC2 whose address a
 * routine takes (src/pls10_07.c:56-58,77-84); a pointer kept in a work field (src/shl1c_06.c:16,342,424-429); a Float
 * pointer to a member of an effect's own area (src/pls00_01.c:13,51,62-64,87-88); a Float argument of pl_char_set
 * (src/shl20_00.c:377-379, src/shl35_04.c:1026,1052); a character header a file of another character includes
 * (src/pls1c_04.c:6,83). */
static void test_int_pointers_0d(const StRows *g)
{
    static const char *const ip[] = {"integer pointer", NULL};
    test_followed(g, "Specials", "Gamma Charge (LK)", "pls0d_00", ip);
}
static void test_int_pointers_0e(const StRows *g)
{
    test_not_lost_on(g, "Specials", "Venom Fang (LP)", "pls0e_00", "moved outside its array");
}
static void test_int_pointers_10(const StRows *g)
{
    /* the shot draws nothing (no animation row), so it is checked by its end reasons */
    test_not_lost_on(g, "Normals", "Stand HK", "pls10_07", "VEC2");
    test_not_lost_on(g, "Normals", "Stand HK", "pls10_07", "trailing tokens");
}
static void test_int_pointers_1c(const StRows *g)
{
    static const char *const seq[] = {"assignment target", "SHL1C_06_SEQ", NULL};
    test_followed(g, "Hypers", "Hyper Mega Man", "shl1c_06", seq);
}
static void test_int_pointers_00(const StRows *g)
{
    static const char *const ofs[] = {"assignment target", "not a number", NULL};
    test_followed(g, "Hypers", "Shinkuu Hadouken", "pls00_01", ofs);
}
static void test_float_anim_20(const StRows *g)
{
    static const char *const an[] = {"animation", NULL};
    test_followed(g, "Specials", "Sand Splash (LK)", "shl20_00", an);
    test_followed_end(g, "Hypers", "Super Sand Splash", "shl20_00", RR_SHOT_LEFT_SCREEN, an);
}
static void test_float_anim_35(const StRows *g)
{
    test_not_lost_on(g, "Normals", "Jump HK", "shl35_04", "an argument the run does not hold: animation");
}
static void test_other_header_1d(const StRows *g)
{
    /* Special Weapon Change is a row per command since the override `command_versions` (test_sedge_rows_1d) */
    test_not_lost_on(g, "Specials", "Special Weapon Change: Rock Ball (LK)", "pls1c_04", "a name the run does not know");
}
/* The frame past pl17_grp27_17's three (data/char_17.c:2510-2514) no longer stops the track: it is the file's next
 * rows (test_heath_viper_beam_17). The file
 * static shl12_00_time is no longer one of them: its only write is its initializer, and its address is kept only in a
 * pointer the file reads through (src/shl12_00.c:7,165,177-178), so earlier play cannot change it (test_alder_12). */
static void test_stays_lost_17(const StRows *g)
{
    test_not_lost_on(g, "Specials", "Viper Beam (LP)", "pls17_00", "a frame past the end of animation");
}
static void test_stays_lost_12(const StRows *g)
{
    test_not_lost_on(g, "Hypers", "Plasma Field", "shl12_00", "shl12_00_time");
}

/* Rowan, group 3: records over a work's own area. Shuma-Gorath's after-images keep four SHL2D_02_REC in obj_mtx and
 * walk them with rec ++ (src/shl2d_02.c:8-14,126-137); the record's whole char_no.w now sets the animation
 * pl_char_set2 reads (test_heath_mystic_smash_2d), so no frame past 21:6's one row is asked for. */
static void test_records_2d(const StRows *g)
{
    test_not_lost_on(g, "Specials", "Mystic Smash (LK)", "shl2d_02", "a write through a pointer the run does not hold");
    test_not_lost_on(g, "Specials", "Mystic Smash (LK)", "shl2d_02", "a frame past the end of animation");
}
/* The round start (routine_run_round.c): the fighter's own state a first action of the round reads. PL35_LOCAL_W.shot_no
 * is 0 (src/pl_sub.c:408,433-436; src/shl35_04.c:1887), speed_up_flag is 0 (src/pl_sub.c:354, src/pl_main.c:285-288;
 * src/shl09_00.c:188) and PL13_LOCAL_W.mille_shot_flag is 0 (src/shl13_00.c:646,790). */
static void test_round_start_35(const StRows *g)
{
    static const char *const sn[] = {"pl_lw->shot_no != lw->shot_no", NULL};
    test_followed(g, "Normals", "Stand HK", "shl35_04", sn);
    test_not_lost_on(g, "Normals", "Stand HP", "shl35_04", "shot_no");
}
static void test_round_start_09(const StRows *g)
{
    static const char *const su[] = {"speed_up_flag", NULL};
    test_followed(g, "Normals", "Crouch HP", "shl09_00", su);
}
static void test_round_start_13(const StRows *g)
{
    test_not_lost_on(g, "Specials", "Fantome (LK)", "shl13_00", "mille_shot_flag");
}
/* The fighter is on point and in the fight: team_no 0 (src/pl_sub.c:127-133, src/shl1f_03.c:298) and be_flag 1
 * (src/pl_sub.c:171, src/pls0a_02.c:98); Rogue has taken no power, so pl0a_main runs (src/s_pl0a.c:344-400) and
 * glow_timer is held (src/pls0a_02.c:121). */
static void test_round_start_1f(const StRows *g)
{
    static const char *const tn[] = {"shl1f_03_scrap_move:299", NULL};
    test_followed(g, "Hypers", "Apple for You", "shl1f_03", tn);
}
static void test_round_start_0a(const StRows *g)
{
    /* The copies are followed; the hidden work that puts them out lives to the move's end tick, where it reads be_flag,
     * which the player's next input decides (a tag, src/pl_com.c:607), and is lost there. */
    static const char *const be[] = {"glow_timer", NULL};
    test_followed(g, "Specials", "Dive Punch (HK)", "pls0a_02", be);
}
/* A whole CHAR_NO copied into a shot's own struct (src/shl38_00.c:47) is the fighter's animation halfword. */
static void test_char_no_copy_38(const StRows *g)
{
    static const char *const cn[] = {"shl38_00_fire_main:125", NULL};
    test_followed(g, "Specials", "Captain Fire (HP)", "shl38_00", cn);
}

/* The fighter is shown (disp_flag 1 by pl_init, src/pl_sub.c:171,178): Blodia's rider and its show read it
 * (src/shl37_01.c:246,1096) and are followed to their frees. */
static void test_round_start_37(const StRows *g)
{
    static const char *const df[] = {"shl37_01_0_ride:246", "shl37_01_9_show:1096", NULL};
    test_followed(g, "Hypers", "Blodia Vulcan", "shl37_01", df);
}

/* An assist's partner keeps its round-start tlocal (src/pl_sub.c:168-181,408): the Viper Beam's level is 0
 * (src/s_pl17.c:1811-1813), so the head's lv_y index is read (src/shl17_00.c:281) and its parts follow it. */
static void test_round_start_assist_17(const StRows *g)
{
    static const char *const lv[] = {"shl17_00_curve:281", "shl17_00_curve:318", NULL};
    test_followed(g, "Assists", "Viper Beam (L)", "shl17_00", lv);
}
/* Alder: calls, pointers and arrays. abs of an int (src/lib/sh4nlfzn/abs.c:3-8) turns the bats of Finishing Shower to
 * their place (src/pls03_00.c:164); every bat is followed to its free. */
static void test_alder_03(const StRows *g)
{
    test_all_freed(g, "Hypers", "Finishing Shower", "pls03_00", 17);
}
/* ( T * )&ew->obj_flag of the file's own struct is the work's own area, kept in a file static (src/shl11_01.c:23,86,
 * src/shl25_04.c:28,42,63): the zombies of Zombie Escape (HK) and the flames of Yoga Inferno are followed to their free. */
static void test_alder_11(const StRows *g)
{
    test_all_freed(g, "Specials", "Zombie Escape (HK)", "shl11_01", 3);
    test_not_lost_on(g, "Specials", "Zombie Escape (LK)", "shl11_01", "shl11_01_ew_w");
    test_all_freed(g, "Hypers", "Tyrant Escape", "shl11_03", 2);
}
static void test_alder_25(const StRows *g)
{
    test_all_freed(g, "Hypers", "Yoga Inferno", "shl25_04", 24);
}
/* A one-dimensional automatic Float array the routine only reads (src/shl2f_00.c:59,87 spd_tbl): the shuriken flies. */
static void test_alder_2f(const StRows *g)
{
    static const char *const x[] = {"scr_in_x_ck", NULL};
    test_followed(g, "Specials", "Shuriken", "shl2f_00", x);
    test_followed(g, "Assists", "Shuriken (H)", "shl2f_00", x);
    /* EF_WK( ew )->work[k] = v writes the work's own area (include/effect.h:13-16, src/pls2f_04.c:120,122) */
    test_not_lost_on(g, "Hypers", "Toki-Rai / Toki-Hyo / Toki-En (P / LK / HK)", "pls2f_04", "EF_WK");
}
/* A shot's constructor called from an effect's code with Float arguments runs (src/shl36_01.c:117-118,
 * src/pls36_00.c:19-37): Gauntlet Reality's lightning and its sparks are followed to their free. */
static void test_alder_36(const StRows *g)
{
    test_all_freed(g, "Hypers", "Gauntlet Reality", "shl36_01", 2);
    test_all_freed(g, "Hypers", "Gauntlet Reality", "pls36_00", 100);
}
/* A file static whose only write is its initializer holds it (src/shl12_00.c:7,177-178 shl12_00_time = 20, read
 * through *tp): the Plasma Field and its parts are followed to their free. */
static void test_alder_12(const StRows *g)
{
    test_all_freed(g, "Hypers", "Plasma Field", "shl12_00", 15);
}
/* An integer pointer member of the own struct keeps the table pointer stored in it (src/shl28_01.c:14,311,327-330
 * lw->step_p): Cajun Explosion's kind 3 walks its steps. */
static void test_alder_28(const StRows *g)
{
    test_not_lost_on(g, "Hypers", "Cajun Explosion", "shl28_01", "a dereference the run does not read");
}

/* The fighter after a ground end call (routine_run_tail.c): pl_stand_ret's N_STAND or N_STAND_UP (src/pl_act.c:47-85),
 * routine_1..3 0 and the pose act_stand or act_stand_up sets (src/pl_act.c:1291-1345,1425-1433), on the end call's
 * frame and, with the fighter standing still and nothing pressed, on the frames after. The shots that read them are
 * followed: Fantome (src/shl13_00.c), Captain Sword (src/shl38_01.c:244), Power Gem and Death Sphere (src/shl36_00.c,
 * src/shl36_03.c), Power Drain (src/pls0a_02.c), Blackheart's Stand HP; War Destroyer's column ends on the stand pose's
 * group (src/pls2e_00.c:415-424), and B.B. Hood's missile on it (src/shl1f_01.c:122), whose marks follow it
 * (src/pls1f_00.c:364-380). */
static const char *const tail_gone[] = {"(after the end call:", NULL};
static void test_tail_ground_13(const StRows *g)
{
    test_followed(g, "Specials", "Fantome (LK)", "shl13_00", tail_gone);
}
static void test_tail_ground_38(const StRows *g)
{
    test_followed(g, "Hypers", "Captain Sword", "shl38_01", tail_gone);
}
static void test_tail_ground_36(const StRows *g)
{
    test_all_freed(g, "Hypers", "Power Gem", "shl36_00", 6);
    test_followed_end(g, "Specials", "Death Sphere (LK)", "shl36_03", RR_SHOT_LEFT_SCREEN, tail_gone);
}
static void test_tail_ground_0a(const StRows *g)
{
    test_all_freed(g, "Specials", "Power Drain (LK)", "pls0a_02", 10);
}
static void test_tail_ground_2e(const StRows *g)
{
    test_all_freed(g, "Hypers", "War Destroyer", "pls2e_00", 10);
}
static void test_tail_ground_1f(const StRows *g)
{
    test_all_freed(g, "Specials", "Smile & Missile (LP)", "shl1f_01", 1);
    test_all_freed(g, "Specials", "Smile & Missile (LP)", "pls1f_00", 16);
}
/* N_STAND_UP holds its fields until its animation (Char_Crouch 2 in the character's data) passes its end, then
 * starts N_STAND (src/pl_main.c:637-655): Blackheart's Crouch HP marks read routine_1 (src/shl35_04.c:1884). */
static void test_tail_stand_up_35(const StRows *g)
{
    test_followed(g, "Normals", "Stand HP", "shl35_04", tail_gone);
    test_all_freed(g, "Normals", "Crouch HP", "shl35_04", 6);
}
/* A move started on the ground whose own code never writes the stance ends in N_STAND, since the preview's fighter
 * stands when the move begins (start_stance, routine_run_tail.c; src/pl_act.c:84): Special Weapon Change's picture,
 * which reads act_st (src/pls1c_04.c:82), is followed. */
static void test_tail_either_1c(const StRows *g)
{
    /* Special Weapon Change is a row per command since the override `command_versions` (test_sedge_rows_1c) */
    test_all_freed(g, "Specials", "Special Weapon Change: Rock Ball (LK)", "pls1c_04", 1);
}
/* The fighter after an air end call (routine_run_tail.c): pl_jump_ret2's N_JUMP_AIR with jump_ret_set's pose Char_Jump
 * 9, 10 or 11 (src/pl_act.c:99-137), then the fall of pl_jump_move until pl_land_ck lands it (src/pl_sub.c:896-897,
 * src/pl_act.c:1043-1064), pl_land_set's N_LAND (src/pl_act.c:1100-1121) and act_land's N_STAND (src/pl_main.c:582).
 * The jump normals' shots that read the pose are followed: Iceman's (src/shl09_00.c:221), SonSon's
 * (src/pls14_02.c:296), Iron Man's (src/shl33_05.c:118) and Blackheart's (src/shl35_04.c:1222). */
static void test_tail_air_09(const StRows *g)
{
    test_all_freed(g, "Normals", "Jump LP", "shl09_00", 1);
}
static void test_tail_air_14(const StRows *g)
{
    test_all_freed(g, "Normals", "Jump LP", "pls14_02", 1);
}
static void test_tail_air_33(const StRows *g)
{
    test_all_freed(g, "Normals", "Jump MP", "shl33_05", 1);
}
static void test_tail_air_35(const StRows *g)
{
    test_all_freed(g, "Normals", "Jump MP", "shl35_04", 1);
}
/* Moonsault Slash ends in pl_jump_ret2, whose jump_ret_set picks the pose by jump_dir (src/pl_act.c:131-133): the
 * round-start -1 (routine_run_round.c), which the preview's neutral jump writes too (src/pl_act.c:1381), gives
 * Char_Jump 9, and the shot that compares the pose (src/shl21_00.c:192) is followed. (Beat Plane and Guile's air
 * Somersault Kick: test_briar_*.) */
static void test_tail_air_lost_21(const StRows *g)
{
    test_not_lost_on(g, "Specials", "Moonsault Slash (HK)", "shl21_00", "jump_dir");
}

/* Briar: the fighter after an air end call. At least min_n tracks of the stem end with want_end, and none is lost on
 * why_part. */
static void test_briar_ends(const StRows *g, const char *category, const char *label, const char *stem_prefix,
                            RrShotEnd want_end, size_t min_n, const char *why_part)
{
    const EdMove *m = rows_find(g, category, label);
    size_t n = 0;
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strncmp(s->stem, stem_prefix, strlen(stem_prefix))) continue;
        if (s->end == want_end) n++;
        if (s->end == RR_SHOT_LOST && s->why && strstr(s->why, why_part)) {
            fprintf(stderr, "shot_tracks: %s %s: %s lost: %s\n", category, label, s->stem, s->why);
            CHECK(false);
        }
    }
    if (n < min_n) fprintf(stderr, "shot_tracks: %s %s: %zu %s tracks end %d, want %zu\n", category, label, n,
                           stem_prefix, (int)want_end, min_n);
    CHECK(n >= min_n);
    move_preview_free(&p);
}

/* Armageddon's pl_air_set from the ground clears sjump_flag (src/pl_act.c:1199-1209), so its pl_jump_ret2 goes to
 * N_JUMP_AIR (src/pl_act.c:103-107) and the side shots, which wait for the fighter to leave N_SUPER
 * (src/shl35_02.c:336), are followed until they are freed. */
static void test_briar_air_set_35(const StRows *g)
{
    test_briar_ends(g, "Hypers", "Armageddon", "shl35_02", RR_SHOT_FREED, 2, "sjump_flag is unknown");
}
/* The fall's sideways drift (pl_jump_move, src/pl_sub.c:910-918) and pl_wall_ck (src/pl_sub.c:1089-1120) give the
 * fighter's pos.x, which the camera follows (scr_x_normal, src/scr.c:842-867): Guile's air Somersault Kick's
 * scr_in_x_ck (src/shl02_06.c:99) is answered until the shot is freed. */
static void test_briar_drift_02(const StRows *g)
{
    test_briar_ends(g, "Specials", "Somersault Kick (air) (HK)", "shl02_06", RR_SHOT_FREED, 1, "camera");
    test_briar_ends(g, "Specials", "Somersault Kick (air) (LK)", "shl02_06", RR_SHOT_FREED, 1, "camera");
}
/* Hail Storm: Storm's EX0 (pl2a_float, src/pl_main.c:556, src/s_pl2a.c:1617-1640) slows the fall, the drift moves
 * pos.x to the landing, and after it pos.x stays through the hovering stand (src/pl_main.c:385-397): every hail
 * stone leaves the screen (src/shl2a_03.c:94). */
static void test_briar_hail_2a(const StRows *g)
{
    test_briar_ends(g, "Hypers", "Hail Storm", "shl2a_03", RR_SHOT_LEFT_SCREEN, 64, "pos.x");
}
/* Mega Man's main moves pos.x only in hit stop (src/s_pl1c.c:706-709), which is 0 in the tail: Beat Plane's Beat
 * (src/pls1c_07.c:135) and the Jump HP shot (src/shl1c_00.c:111) are followed until they are freed. */
static void test_briar_hit_stop_1c(const StRows *g)
{
    test_briar_ends(g, "Hypers", "Beat Plane", "pls1c_07", RR_SHOT_FREED, 1, "pos.x");
    test_briar_ends(g, "Normals", "Jump HP", "shl1c_00", RR_SHOT_FREED, 1, "pos.x");
}
/* Elm 1: ef_char_set over an animation of full CHAR_DATA rows reads the first eight bytes of its first row and clears
 * the three words after them (src/pl_char.c:17-40): Cable's after-images set pl17_effect_03 and _08 (src/pls17_00.c:71,
 * src/pls17_01.c:74, data/char_17.c:1772-1782) and step them with pl_char_move, and are followed to their free. */
static void test_elm_full_rows_17(const StRows *g)
{
    static const char *const ef[] = {"no short effect row", NULL};
    test_followed(g, "Specials", "Viper Beam (LP)", "pls17_00", ef);
    test_followed(g, "Specials", "Viper Beam (HP)", "pls17_00", ef);
    test_followed(g, "Hypers", "Hyper Viper Beam", "pls17_01", ef);
}
/* Elm 2: p->part[0] of a Sint8 part[2][4] member is the member's address, not a read (src/shl0b_01.c:213,
 * include/pl0b_def.h:69); where the skipped shl0b_00_frame_set leaves the shield's disp_flag unknown
 * (src/shl0b_00.c:1062-1077, src/shl0b_01.c:122) the parts now go on by their end check (Onyx, test_onyx_shield_0b). */
static void test_elm_member_array_0b(const StRows *g)
{
    test_not_lost_on(g, "Specials", "Shield Slash (LP)", "shl0b_01", "a field of a pointer the run does not hold: part");
    test_not_lost_on(g, "Specials", "Shield Slash (LP)", "shl0b_01", "!sw->disp_flag");
}
/* Elm 3: CHAR_ANIM_COPY copies cg_prm to cg_rival (include/pl_work.h:646-650): Zombie Escape's stand-in for the
 * zombie's hit boxes (src/shl11_01.c:609) shows the zombie's frame until the zombie is lost. */
static void test_elm_anim_copy_11(const StRows *g)
{
    test_not_lost_on(g, "Specials", "Zombie Escape (LK)", "shl11_01", "CHAR_ANIM_COPY");
}

/* Cedar. Berserker Barrage X runs at the corner (preview_corner_whiff), a fresh entry that now gets the round-start
 * state too: pl_w->type is 0 (src/pl_sub.c:297), the hyper never writes it (src/s_pl07.c:2340-2469,
 * src/s_pl39.c:2306-2435), and every shot that carries the attack box (shl07_00_init, src/shl07_00.c:62-69) is
 * followed until it is freed, with the hits and the trails. */
static void test_cedar_barrage_x(const StRows *g)
{
    test_all_freed(g, "Hypers", "Berserker Barrage X", "shl07_00", 34);
}
/* Cedar. The frame's cg_flag2 is copied with the rest of the frame (src/pl_char.c:105,121); Taiyou no Megumi's hold
 * reads it (pls15_02_hold, src/pls15_02.c:81). */
static void test_cedar_cg_flag2_15(const StRows *g)
{
    test_all_freed(g, "Hypers", "Taiyou no Megumi", "pls15_02", 1);
}
/* Cedar. `x & 0` is 0: pl17_main's `sw_hold[0] &= pl_new_lvbt` (src/s_pl17.c:301) clears the switch once nothing is
 * pressed after the command, so Electrap's trap reads it (shl17_01_move, src/shl17_01.c:144,147) and bursts when its
 * timer runs out. Its sparks then draw nlRand (shl17_01_spark_init, src/shl17_01.c:421), which waits for the user. */
static void test_cedar_electrap_17(const StRows *g)
{
    test_not_lost_on(g, "Specials", "Electrap", "shl17_01", "sw_hold");
    test_not_lost_on(g, "Assists", "Electrap (L)", "shl17_01", "sw_hold");
}
/* Cedar. Tron's throw_cnt is 0 at round start (tlocal_clear, src/pl_sub.c:408,433-436); the Servbot counts it and
 * takes it back when it lands (src/shl10_01.c:35,210). */
static void test_cedar_throw_cnt_10(const StRows *g)
{
    test_all_freed(g, "Specials", "Kobun Launch", "shl10_01", 1);
}
/* Cedar. An assist's partner that has not acted on point keeps its round-start tlocal (pl_change_set's
 * pl_tlocal_init is the only other writer, src/pl_sub.c:415-420): Morrigan's shot_gen (src/shl03_00.c:85) and Rogue's
 * glow_timer (src/pls0a_02.c:121) are 0. */
static void test_cedar_assist_03(const StRows *g)
{
    test_not_lost_on(g, "Assists", "Soul Fist (H)", "shl03_00", "shot_gen");
}
static void test_cedar_assist_0a(const StRows *g)
{
    test_not_lost_on(g, "Assists", "Power Drain (H)", "pls0a_02", "glow_timer");
}

/* Gale: a shot's code reads the frame counter Sys->game_timer0 (src/sys_task.c:239-243) as the preview's chosen
 * version (user ruling, 2026-12-03), 0 on the move's first frame and one more each frame of the game; nothing else ties
 * it to the move. Magnetic Tempest's sparks pick their attack on it (src/shl2c_01.c:89-95), Judgement Day's spirits
 * theirs (src/shl35_04.c:1318-1324), Armageddon's drop drops a bat every 8 frames (src/shl35_02.c:299), Paper Planes
 * turns on it (src/shl3a_02.c:99), Sentinel's arm parts set their hit every other frame (src/shl34_03.c:197) and
 * Sublimation's rise makes a bubble every 14 frames (src/shl13_00.c:1059, ef_sublimation_rise). */
static void test_gale_clock_2c(const StRows *g)
{
    test_briar_ends(g, "Hypers", "Magnetic Tempest", "shl2c_01", RR_SHOT_LEFT_SCREEN, 47, "game_timer0");
}
static void test_gale_clock_35(const StRows *g)
{
    test_briar_ends(g, "Hypers", "Judgement Day", "shl35_04", RR_SHOT_FREED, 24, "game_timer0");
    test_not_lost_on(g, "Hypers", "Armageddon", "shl35_02", "game_timer0");
}
static void test_gale_clock_3a(const StRows *g)
{
    test_briar_ends(g, "Specials", "Paper Planes (L)", "shl3a_02", RR_SHOT_FREED, 1, "game_timer0");
}
static void test_gale_clock_34(const StRows *g)
{
    test_briar_ends(g, "Normals", "Stand HP", "shl34_03", RR_SHOT_FREED, 12, "game_timer0");
    test_briar_ends(g, "Normals", "Crouch HP", "shl34_03", RR_SHOT_FREED, 12, "game_timer0");
}
static void test_gale_clock_13(const StRows *g)
{
    test_briar_ends(g, "Specials", "Sublimation", "shl13_00", RR_SHOT_FREED, 2, "game_timer0");
}
/* Gale: a shot's nlRand and nlRandom come from the library's generator (src/lib/libnaomi/nlmath.c:352-362) started at
 * its start value 1 (nlmath.c:18) on the move's first frame, as the preview's chosen version (user ruling,
 * 2026-12-03). Legion's soldiers draw their fall (src/shl05_02.c:154,182), Cajun Explosion's blasts their row
 * (src/shl28_01.c:245), Psy-Blast its spark timer (src/shl08_00.c:105,143,171) and each spark its look
 * (src/pls08_01.c:57-61). */
static void test_gale_rand_05(const StRows *g)
{
    test_not_lost_on(g, "Hypers", "Legion", "shl05_02", "nlRand");
}
static void test_gale_rand_28(const StRows *g)
{
    test_briar_ends(g, "Hypers", "Cajun Explosion", "shl28_01", RR_SHOT_FREED, 12, "nlRand");
}
static void test_gale_rand_08(const StRows *g)
{
    test_briar_ends(g, "Specials", "Psy-Blast (LP)", "shl08_00", RR_SHOT_FREED, 1, "nlRand");
    test_briar_ends(g, "Specials", "Psy-Blast (LP)", "pls08_01", RR_SHOT_FREED, 9, "nlRand");
    /* the version seed 1 gives: the first draw, 16838, sets the spark timer to (16838 & 7) + 1 = 7 in the shot's
     * init, which counts it down from its own pass on; the next draws (& 3, + 1) space the others */
    static const int32_t want[] = {13, 16, 20, 24, 28, 31, 35, 36, 40};
    const EdMove *m = rows_find(g, "Specials", "Psy-Blast (LP)");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    size_t k = 0;
    bool same = true;
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strcmp(s->stem, "pls08_01")) continue;
        same = same && k < sizeof want / sizeof want[0] && s->first_tick == want[k];
        k++;
    }
    if (!same || k != sizeof want / sizeof want[0])
        fprintf(stderr, "shot_tracks: Psy-Blast (LP): the sparks are not the seed-1 version (%zu sparks)\n", k);
    CHECK(same && k == sizeof want / sizeof want[0]);
    move_preview_free(&p);
}
/* Two runs of the same move give equal tracks: the counter (and the generator's fixed seed) start over each run. */
static void test_gale_same_twice(const StRows *g, const char *category, const char *label)
{
    const EdMove *m = rows_find(g, category, label);
    CHECK(m != NULL);
    if (!m) return;
    MovePreview a = {0}, b = {0};
    CHECK_INT_EQ(build_row(g, m, &a), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(build_row(g, m, &b), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ((long long)a.shots.n, (long long)b.shots.n);
    bool same = a.shots.n == b.shots.n && a.shots.n > 0;
    for (size_t i = 0; same && i < a.shots.n; i++) {
        const MovePreviewShot *s = &a.shots.v[i], *t = &b.shots.v[i];
        same = s->stem == t->stem && s->why == t->why && s->end == t->end && s->first_tick == t->first_tick &&
               s->last_tick == t->last_tick && s->ticks.n == t->ticks.n;
        for (size_t k = 0; same && k < s->ticks.n; k++) {
            const MovePreviewShotTick *u = &s->ticks.v[k], *v = &t->ticks.v[k];
            same = u->tick == v->tick && u->row == v->row && u->box_no == v->box_no && u->x_known == v->x_known &&
                   u->y_known == v->y_known && (!u->x_known || u->x == v->x) && (!u->y_known || u->y == v->y) &&
                   u->dir == v->dir;
        }
    }
    if (!same) fprintf(stderr, "shot_tracks: %s %s: two runs give different tracks\n", category, label);
    CHECK(same);
    move_preview_free(&a);
    move_preview_free(&b);
}

/* Fern: pl_stand_ret's pl_turn_ck past the still opponent starts N_TURN (src/pl_act.c:59,553-565,1436-1445) and
 * pl_dir_set flips pl_dir and disp_dir (:570-579); act_turn then starts N_STAND when Char_Turn 0 ends
 * (src/pl_main.c:658-666). The shots that read the fighter's action or facing are followed: Captain Storm's
 * (src/shl38_01.c), Venom Fang's (src/pls0e_00.c), Berserker Claw's (src/pls2b_02.c) and Dive Punch's
 * (src/pls0a_02.c). */
static const char *const fern_turn_gone[] = {"turns the fighter", NULL};
static void test_fern_turn_38(const StRows *g)
{
    test_briar_ends(g, "Hypers", "Captain Storm", "shl38_01", RR_SHOT_FREED, 3, "turns the fighter");
}
static void test_fern_turn_0e(const StRows *g)
{
    test_briar_ends(g, "Specials", "Venom Fang (HP)", "pls0e_00", RR_SHOT_FREED, 3, "turns the fighter");
}
static void test_fern_turn_2b(const StRows *g)
{
    test_briar_ends(g, "Specials", "Berserker Claw (HP)", "pls2b_02", RR_SHOT_FREED, 2, "turns the fighter");
    test_briar_ends(g, "Hypers", "Berserker Claw X", "pls2b_02", RR_SHOT_FREED, 2, "turns the fighter");
}
static void test_fern_turn_0a(const StRows *g)
{
    test_followed(g, "Specials", "Dive Punch (LK)", "pls0a_02", fern_turn_gone);
    test_followed(g, "Specials", "Dive Punch (HK)", "pls0a_02", fern_turn_gone);
}
/* The character's main may write a field only on a line that may run in the tail: a line under a hit test, under
 * hit_stop held at 0, under fly_flag held at 0 or under vital_new < N with vital_new held at N or more runs never, nor
 * do the routines called only from such lines, and pl_color_set writes only the palette (routine_run_tail.c,
 * main_scan). Kobun's pls3a_02_set needs vital_new < 32 (src/s_pl3a.c, pl3a_main): his standing normals' Kobun
 * (src/shl3a_03.c:89) is freed; Hsien-Ko's sword_ck and glow_ck change no action (src/s_pl31.c): the swords stay
 * beside her to the tail's limit (src/shl31_00.c:171-200); M. Bison's pl_char_set needs a hit and his fly_end a flight
 * (src/s_pl26.c:380-397): Psycho Field and Knee Press Nightmare are freed. */
static const char *const fern_main_gone[] = {"the character's main may change it", NULL};
static void test_fern_main_3a(const StRows *g)
{
    test_followed(g, "Normals", "Stand LP", "shl3a_03", fern_main_gone);
    test_followed(g, "Normals", "Stand HK", "shl3a_03", fern_main_gone);
}
static void test_fern_main_31(const StRows *g)
{
    test_briar_ends(g, "Specials", "Dancing Sword: the swords come out", "shl31_00", RR_SHOT_CUT, 6,
                    "the character's main may change it");
}
static void test_fern_main_26(const StRows *g)
{
    test_followed(g, "Specials", "Psycho Field", "shl26_00", fern_main_gone);
    test_followed(g, "Hypers", "Knee Press Nightmare", "shl26_01", fern_main_gone);
}
/* A jump normal ends at pl_land_set (c_land_set, routine_run_float_eval.c): the tail gives N_LAND (src/pl_act.c:
 * 1100-1121) and act_land's N_STAND (src/pl_main.c:569-583). Blackheart's Jump HP and Jump HK marks read routine_1
 * (src/shl35_04.c:1884) and are freed. */
static void test_fern_land_35(const StRows *g)
{
    test_briar_ends(g, "Normals", "Jump HP", "shl35_04", RR_SHOT_FREED, 3, "did not end in a ground or air end call");
    test_briar_ends(g, "Normals", "Jump HK", "shl35_04", RR_SHOT_FREED, 2, "did not end in a ground or air end call");
}
/* An assist leaves the fight by itself after pl_stand_ret: team_end_ck starts N_CHANGE (src/pl_team.c:1108-1121),
 * act_change_assist_end stands 40 frames (src/pl_main.c:1772-1797), act_change_out hops off the screen and ends with
 * be_flag and disp_flag 0 (src/pl_main.c:1381-1511). The tail steps it there, so the shots that read the assist's
 * act_st, routine_1, char_no or be_flag are followed to their own end; an empty reason part fails on any loss. */
static void test_fern_assist_0e(const StRows *g)
{
    test_briar_ends(g, "Assists", "Venom Fang (L)", "pls0e_00", RR_SHOT_FREED, 5, "");
}
static void test_fern_assist_0b(const StRows *g)
{
    test_briar_ends(g, "Assists", "Charging Star (H)", "pls0b_00", RR_SHOT_FREED, 4, "");
}
static void test_fern_assist_1f(const StRows *g)
{
    test_briar_ends(g, "Assists", "Smile & Missile (H)", "shl1f_01", RR_SHOT_FREED, 1, "");
    test_briar_ends(g, "Assists", "Smile & Missile (H)", "pls1f_00", RR_SHOT_FREED, 17, "");
}
static void test_fern_assist_26(const StRows *g)
{
    test_briar_ends(g, "Assists", "Psycho Field (H)", "shl26_00", RR_SHOT_FREED, 3, "");
}
static void test_fern_assist_2b(const StRows *g)
{
    test_briar_ends(g, "Assists", "Berserker Claw (H)", "pls2b_02", RR_SHOT_FREED, 2, "");
    test_briar_ends(g, "Assists", "Birdie (L)", "shl2b_00", RR_SHOT_FREED, 1, "");
}
static void test_fern_assist_33(const StRows *g)
{
    test_briar_ends(g, "Assists", "Repulsor Blast (H)", "shl33_01", RR_SHOT_FREED, 4, "");
}
/* Death Sphere's shot reads routine_1 (src/shl36_03.c:111) and goes on until its screen check fails. */
static void test_fern_assist_36(const StRows *g)
{
    test_briar_ends(g, "Assists", "Death Sphere (L)", "shl36_03", RR_SHOT_LEFT_SCREEN, 1, "");
}
/* Rowan. Strider's life is 144 from round start (pl_restart_set, src/pl_sub.c:214) and only the opponent's hit lowers
 * it: Ouroboros's orbs (src/shl05_00.c:143) and Formation B's robot (src/shl05_02.c:660) read it as not 0. */
static void test_rowan_vital_05(const StRows *g)
{
    test_briar_ends(g, "Hypers", "Ouroboros", "shl05_00", RR_SHOT_LEFT_SCREEN, 2, "vital_new");
    test_not_lost_on(g, "Specials", "Formation B (Robot) (LP)", "shl05_02", "vital_new");
}
/* Each of Dancing Sword's swords writes only its own sword_flag[ew->sub_type] (src/shl31_00.c:150,184,207,214): one
 * lost sword leaves the others' elements known (src/shl31_00.c:176). */
static void test_rowan_sword_31(const StRows *g)
{
    test_not_lost_on(g, "Specials", "Dancing Sword: the swords come out", "shl31_00", "sword_flag");
}
/* Silver Samurai's main fails in the run (Rnd, src/s_pl2f.c:404) but only ever writes elem = 0
 * (src/s_pl2f.c:373-376), its round-start value: Cho-Shuriken's stars (src/shl2f_00.c:90) are followed. */
static void test_rowan_main_const_2f(const StRows *g)
{
    test_briar_ends(g, "Hypers", "Cho-Shuriken", "shl2f_00", RR_SHOT_FREED, 3, "elem");
}
/* A table a routine declares in its own body lies in memory row after row too: Cajun Explosion's parts take
 * ofs = shl28_01_ofs_tbl[0], ofs += 2 for the part after a part (src/shl28_01.c:105,161-166), which reads row 1. All
 * 37 shl28_01 tracks of the move are freed. */
static void test_ivy_local_rows_28(const StRows *g)
{
    test_all_freed(g, "Hypers", "Cajun Explosion", "shl28_01", 37);
}
/* The still opponent's hit_stop (rrx_still_rival_hit_stop): 0 from round start, 10 at the flash's end, counted down
 * by its own moves (src/hyper_ef.c:84-89, src/pl_main.c:261-262), so the bats that read it from frame 65 after the
 * flash on (src/shl35_02.c:456) read 0 and fly on until they are freed. */
static void test_ivy_still_rival_hit_stop_35(const StRows *g)
{
    test_not_lost_on(g, "Hypers", "Armageddon", "shl35_02", "em_w->hit_stop");
    test_all_freed(g, "Hypers", "Armageddon", "shl35_02", 17);
}
/* Moss. The preview's fighter stands when the move begins (start_stance, routine_run_tail.c: round start's act_stand,
 * src/pl_main.c:211, src/pl_act.c:1327): pl_stand_ret goes to N_STAND (src/pl_act.c:84) and pl_turn_ck to N_TURN
 * (:562). Charging Star's shots compare the pose (src/pls0b_00.c:499,598), Hyper Roll's read act_st
 * (src/pls1c_07.c:135,279,427). */
static void test_moss_stance_0b(const StRows *g)
{
    test_briar_ends(g, "Specials", "Charging Star (LK)", "pls0b_00", RR_SHOT_FREED, 4, "");
    test_briar_ends(g, "Specials", "Charging Star (HK)", "pls0b_00", RR_SHOT_FREED, 4, "");
}
static void test_moss_stance_1d(const StRows *g)
{
    test_briar_ends(g, "Hypers", "Hyper Roll", "pls1c_07", RR_SHOT_FREED, 3, "");
}
/* Captain Commando's act_stand pose is char_rnd_tbl_3[cg_type != 0][Rnd() & 3] (src/s_pl38.c:2180-2190): with the
 * preview's fixed Rnd() it is Char_Stand 16 or 19, and Captain Corridor's mark, which frees itself when the pose
 * changes (src/shl38_00.c:332), is freed. */
static void test_moss_rnd_pose_38(const StRows *g)
{
    test_briar_ends(g, "Specials", "Captain Corridor (LP)", "shl38_00", RR_SHOT_FREED, 1, "Rnd()");
    test_briar_ends(g, "Assists", "Captain Corridor (H)", "shl38_00", RR_SHOT_FREED, 1, "Rnd()");
}
/* jump_dir is -1 from round start's act_stand (src/pl_act.c:1328; routine_run_round.c): Smile & Missile's landing
 * pose (pl_land_set, src/pl_act.c:1116-1119) is Char_Jump 3, its shl1f_01 (src/shl1f_01.c:122) and the pls1f_00 that
 * waits on it (src/pls1f_00.c:368) are followed. */
static void test_moss_jump_dir_1f(const StRows *g)
{
    test_briar_ends(g, "Specials", "Smile & Missile (HP)", "shl1f_01", RR_SHOT_FREED, 1, "");
    test_not_lost_on(g, "Specials", "Smile & Missile (HP)", "pls1f_00", "routine_0 < 2");
}
/* Jill's charge_flag is 0 from round start and only her Stars command sets it (src/s_pl11.c:221-222;
 * routine_run_round.c), so pl11_main returns at once (src/s_pl11.c:365) and writes no routine_1: both of Zombie
 * Escape (LK)'s tracks (src/shl11_01.c:164,604) are freed. */
static void test_moss_charge_flag_11(const StRows *g)
{
    test_all_freed(g, "Specials", "Zombie Escape (LK)", "shl11_01", 2);
}
/* Wren. An assist's partner has put out no Flowers yet, so PL1D_LOCAL_W.shot_cnt is 0 when the assist starts
 * (tlocal_clear, src/pl_sub.c:408,433-436): shl1d_00_set counts it to 1 (src/shl1d_00.c:36) and shl1d_00_end takes it back
 * (src/shl1d_00.c:184), so the assist's Flowers are followed to their free. */
static void test_wren_shot_cnt_1d(const StRows *g)
{
    test_all_freed(g, "Assists", "Flowers (H)", "shl1d_00", 1);
    /* On point the round-start entry keeps the 0 that flower_ck saw (src/s_pl1d.c:488) to the Flowers' end. */
    test_all_freed(g, "Specials", "Flowers", "shl1d_00", 1);
}
/* An assist's partner holds its slot as team_no, the first partner's 1 in a preview; Bite's body copies it into id
 * (src/shl15_00.c:19,37) and only compares the two (src/shl15_00.c:131,209,283), so its three parts are followed to
 * their free. */
static void test_wren_team_no_15(const StRows *g)
{
    test_all_freed(g, "Assists", "Bite (H)", "shl15_00", 3);
}
/* Iceman's main fails in the run (Rnd, src/s_pl09.c:251), but its one write of arm_flag runs only while arm_flag &&
 * !arm_hit_cnt (src/s_pl09.c:246); Ice Fist sets arm_hit_cnt = 3 and arm_flag = 1 (src/s_pl09.c:1253-1254), so the buff
 * (src/pls09_02.c:113) is followed. With nothing pressed the arm stays on, and the run stops at its limit. */
static void test_wren_main_guard_09(const StRows *g)
{
    test_briar_ends(g, "Specials", "Ice Fist (buff) (LP)", "pls09_02", RR_SHOT_CUT, 1, "arm_flag");
    test_not_lost_on(g, "Specials", "Ice Fist (buff) (HP)", "pls09_02", "arm_flag");
}
/* Onyx, Legion: a new shl05_02 work's pos.y is the 0 Pull_work leaves (src/hit_work.c:93), to which types 1 and 2 add
 * their height (src/shl05_02.c:156,184). The animals are no longer lost at the landing test (:403), so the run no
 * longer takes their file as able to write Strider's place (shl05_02_carry, :741-745) and keeps the camera. */
static void test_onyx_legion_05(const StRows *g)
{
    test_not_lost_on(g, "Hypers", "Legion", "shl05_02", "ew->pos.y < ew->master_w->ground_y");
    test_not_lost_on(g, "Hypers", "Legion", "shl05_02", "camera x");
    test_all_freed(g, "Hypers", "Legion", "shl05_02", 16);
}
/* Onyx, Cajun Explosion: in the corner scenario the tail holds the camera at the stage end and the still opponent on
 * its wall (src/scr.c:842-866, src/pl_sub.c:1109-1119), so pl_jump_ret's pl_dir_set gives the turn; what is left is
 * jump_ret_set's jump_dir (src/pl_act.c:131-133). */
static void test_onyx_cajun_28(const StRows *g)
{
    test_not_lost_on(g, "Hypers", "Cajun Explosion", "shl28_00", "pl_dir_set needs");
    test_all_freed(g, "Hypers", "Cajun Explosion", "shl28_00", 1); /* with jump_dir at its round-start -1 (Moss) */
}
/* Onyx, Air Beam Throw: the air throw holds the opponent through the Beam Throw's hold_hit (s_pl06.c:2779-2799) and
 * keeps the camera the paired jumps leave (src/scr.c:842-890), so the beam's screen checks are held. */
static void test_onyx_air_throw_06(const StRows *g)
{
    test_not_lost_on(g, "Throws", "Air Beam Throw", "shl06_01", "scr_in_x_ck");
    test_not_lost_on(g, "Throws", "Air Beam Throw", "shl06_01", "get_2d_pos");
    test_all_freed(g, "Throws", "Air Beam Throw", "shl06_01", 7);
}
/* Onyx, Shield Slash: the shield's parts live by shl0b_01_move's end check alone (src/shl0b_01.c:110-133), and the
 * shield's wait_ck after the end call reads the turn the corner tail gives. */
static void test_onyx_shield_0b(const StRows *g)
{
    test_not_lost_on(g, "Specials", "Shield Slash (LP)", "shl0b_01", "!sw->disp_flag");
    test_not_lost_on(g, "Specials", "Shield Slash (HP)", "shl0b_01", "!sw->disp_flag");
    test_not_lost_on(g, "Assists", "Shield Slash (L)", "shl0b_01", "!sw->disp_flag");
    test_not_lost_on(g, "Specials", "Shield Slash (LP)", "shl0b_00", "pl_w->act_st == N_CHANGE");
    test_not_lost_on(g, "Specials", "Shield Slash (HP)", "shl0b_00", "pl_w->act_st == N_CHANGE");
}
/* Dune. Hyper Mystic Smash: each eye's body check walks the opponent's team through pl_work (src/shl2d_01.c:192-215).
 * The point is the still opponent, Ryu by the user's ruling of 2026-12-03 (its size_top and size_bottom,
 * src/chrdef.c:49); the two partners have be_flag 0 (src/pl_sub.c:171). The ten eyes are followed to their free. */
static void test_dune_eye_body_2d(const StRows *g)
{
    test_not_lost_on(g, "Hypers", "Hyper Mystic Smash", "shl2d_01", "pl_work");
    test_all_freed(g, "Hypers", "Hyper Mystic Smash", "shl2d_01", 10);
}

/* Lark: an air special's preview is a neutral normal jump from the round-start place, the fight camera started as for
 * a ground move, and the move's command on the jump's top frame (RR_PREVIEW_JUMP_PEAK, rrf_preview_jump_to_peak; the
 * user's ruling "jump's peak"). The row says so, with no forward hold and no first-airborne-tick or directional jump. */
static void test_lark_scenario(const StRows *g, const char *category, const char *label)
{
    const EdMove *m = rows_find(g, category, label);
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    CHECK(p.peak_jump && !p.neutral_jump && !p.high_jump && !p.directional_jump && !p.forward);
    move_preview_free(&p);
}
/* The shot's camera x is held from the jump's own camera: Ryu's Air Hadouken (src/shl00_00.c:107) and Morrigan's
 * Soul Fist and Soul Drain (src/shl03_00.c:334) fly until they are freed. */
static void test_lark_peak_00(const StRows *g)
{
    static const char *const cam[] = {"camera x", NULL};
    test_lark_scenario(g, "Specials", "Air Hadouken (LP)");
    test_followed(g, "Specials", "Air Hadouken (LP)", "shl00_00", cam);
    test_followed(g, "Specials", "Air Hadouken (HP)", "shl00_00", cam);
}
static void test_lark_peak_03(const StRows *g)
{
    static const char *const cam[] = {"camera x", NULL};
    test_lark_scenario(g, "Specials", "Horizontal Aerial Soul Fist (LP)");
    test_followed(g, "Specials", "Horizontal Aerial Soul Fist (LP)", "shl03_00", cam);
    test_followed(g, "Specials", "Horizontal Aerial Soul Fist (HP)", "shl03_00", cam);
    test_followed(g, "Specials", "Aerial Soul Drain (HK)", "shl03_00", cam);
    /* the LK drain reaches the floor and reads the gauge (src/shl03_00.c:39): not the camera any more */
    test_not_lost_on(g, "Specials", "Aerial Soul Drain (LK)", "shl03_00", "camera x");
}
/* The fighter's height is held: the shots' floor tests against pl_w->ground_y (src/shl22_00.c:350,526,
 * src/shl1e_02.c:178, src/shl04_01.c:166) are decided, and Doom's rings, which wait on their shot's routine_0
 * (src/pls04_00.c:219, ef_w set to the shl04_01 shot by src/s_pl04.c:1304 and src/pls04_00.c:72), follow it. */
static void test_lark_peak_22(const StRows *g)
{
    static const char *const fl[] = {"ground_y", NULL};
    test_lark_scenario(g, "Specials", "Air Hadouken (LP)");
    test_followed(g, "Specials", "Air Hadouken (LP)", "shl22_00", fl);
    test_followed(g, "Specials", "Air Hadouken (HP)", "shl22_00", fl);
    test_followed(g, "Specials", "Dark Air Hadouken (LP)", "shl22_00", fl);
    test_followed(g, "Specials", "Dark Air Hadouken (HP)", "shl22_00", fl);
}
static void test_lark_peak_1e(const StRows *g)
{
    test_lark_scenario(g, "Hypers", "Tenma Gou Zankuu");
    test_all_freed(g, "Hypers", "Tenma Gou Zankuu", "shl1e_02", 38);
}
static void test_lark_peak_04(const StRows *g)
{
    test_lark_scenario(g, "Specials", "Royal Judgement (air) (LK)");
    test_all_freed(g, "Specials", "Royal Judgement (air) (LK)", "shl04_01", 1);
    test_all_freed(g, "Specials", "Royal Judgement (air) (LK)", "pls04_00", 4);
    test_all_freed(g, "Specials", "Royal Judgement (air) (HK)", "shl04_01", 1);
    test_all_freed(g, "Specials", "Royal Judgement (air) (HK)", "pls04_00", 4);
}
/* The neutral jump before the move sets jump_dir -1 (src/pl_act.c:1380-1383), so the pose jump_ret_set picks after
 * Moonsault Slash's end call is known (src/pl_act.c:131-133) and the follower shot is freed. */
static void test_lark_peak_21(const StRows *g)
{
    static const char *const jd[] = {"jump_dir", NULL};
    test_lark_scenario(g, "Specials", "Moonsault Slash (LK)");
    test_followed(g, "Specials", "Moonsault Slash (LK)", "shl21_00", jd);
    test_followed(g, "Specials", "Moonsault Slash (HK)", "shl21_00", jd);
}

/* The farthest x a shl35_03_start track of the row reaches (its first one: the fiend that gathers last). */
static bool pike_gather_x(const StRows *g, const char *label, float *out)
{
    const EdMove *m = rows_find(g, "Specials", label);
    bool found = false;
    CHECK(m != NULL && !strcmp(m->label, label));
    if (!m) return false;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    for (size_t i = 0; i < p.shots.n && !found; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strcmp(s->stem, "shl35_03") || !s->set_func || strcmp(s->set_func, "shl35_03_start")) continue;
        for (size_t t = 0; t < s->ticks.n; t++)
            if (s->ticks.v[t].x_known && (!found || s->ticks.v[t].x > *out)) {
                *out = s->ticks.v[t].x;
                found = true;
            }
    }
    move_preview_free(&p);
    return found;
}
/* Blackheart's Inferno is two moves: com_sw_set gives atck_level 0 for a light punch and 1 for a heavy one
 * (src/pl_com.c:1478-1479), and the four fiends of shl35_03_start gather 160 px ahead of him for LP and at the target's
 * x for HP (src/shl35_03.c:147-155). Only the shot reads the strength, so the override `strength_versions`
 * (tools/move_editor/move_overrides/char_35.json) gives the move its (LP) and (HP) rows, each run with its own
 * atck_level; the fiends are no longer lost at shl35_03_base_init and are followed to their free. The still opponent
 * stands at its round-start place, 2 * DOT_X(128) ahead (src/pl_data_tbl.c:150-152, include/player.h:53), so the HP
 * fiends gather further ahead than the LP ones. */
static void test_pike_inferno_35(const StRows *g)
{
    float lp = 0.0f, hp = 0.0f;
    test_all_freed(g, "Specials", "Inferno (LP)", "shl35_03", 4);
    test_all_freed(g, "Specials", "Inferno (HP)", "shl35_03", 4);
    test_not_lost_on(g, "Specials", "Inferno (LP)", "shl35_03", "shl35_03_base_init");
    test_not_lost_on(g, "Specials", "Inferno (HP)", "shl35_03", "shl35_03_base_init");
    CHECK(rows_find(g, "Specials", "Inferno (") != NULL);
    for (size_t i = 0; i < g->moves.n; i++)
        CHECK(strcmp(g->moves.v[i].category, "Specials") || strcmp(g->moves.v[i].label, "Inferno"));
    CHECK(pike_gather_x(g, "Inferno (LP)", &lp));
    CHECK(pike_gather_x(g, "Inferno (HP)", &hp));
    if (!(hp - lp > 100.0f)) fprintf(stderr, "shot_tracks: Inferno gathers at %g (LP) and %g (HP)\n", lp, hp);
    CHECK(hp - lp > 100.0f);
}

/* Reed, Shield Slash: the shield (shl0b_00) and its two parts (shl0b_01) are followed until the shield is his again
 * (shl0b_00_back with type 0, his shield_st 0, src/shl0b_00.c:1205-1213): their tracks stop there, open ("alive
 * when the run stopped"), on one tick, and the tail is that long, not the 600-pass limit. The (L) assist's shield is
 * caught the same way: the tail's corner rule holds the still opponent on its wall for the assist too, so
 * pl_stand_ret's turn gives its disp_dir to shl0b_00_dm_ck (src/shl0b_00.c:1129-1141). */
static void test_reed_shield_end_0b(const StRows *g)
{
    static const struct { const char *cat, *label; int32_t tail; } rows[] = {
        {"Specials", "Shield Slash (LP)", 25}, {"Specials", "Shield Slash (HP)", 37}, {"Assists", "Shield Slash (L)", 25}};
    for (size_t r = 0; r < sizeof rows / sizeof *rows; r++) {
        const EdMove *m = rows_find(g, rows[r].cat, rows[r].label);
        CHECK(m != NULL);
        if (!m) continue;
        MovePreview p = {0};
        CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
        CHECK_INT_EQ(p.tail, rows[r].tail);
        size_t n00 = 0, n01 = 0;
        int32_t last = -1;
        for (size_t i = 0; i < p.shots.n; i++) {
            const MovePreviewShot *s = &p.shots.v[i];
            bool shield = s->stem && !strcmp(s->stem, "shl0b_00");
            if (!s->stem || (!shield && strcmp(s->stem, "shl0b_01"))) continue;
            n00 += shield;
            n01 += !shield;
            CHECK_INT_EQ(s->end, RR_SHOT_OPEN);
            if (last < 0) last = s->last_tick;
            CHECK_INT_EQ(s->last_tick, last);
            CHECK_INT_EQ(s->last_tick, p.total + p.tail - 1);
        }
        CHECK_INT_EQ(n00, 1);
        CHECK_INT_EQ(n01, 2);
        move_preview_free(&p);
    }
    test_not_lost_on(g, "Assists", "Shield Slash (L)", "shl0b_00", "shield catch requires");
    test_not_lost_on(g, "Assists", "Shield Slash (L)", "shl0b_01", "lw->shield_st");
}

/* Reed, Shield Slash: while he holds the shield its place is his frame table's (ef_pos_tbl, PL0B_DAT block 4,
 * src/shl0b_00.c:1052-1090), and thrown it is its flight's: the shield has x, y and facing on every tick. */
static void test_reed_shield_place_0b(const StRows *g)
{
    static const struct { const char *cat, *label; } rows[] = {
        {"Specials", "Shield Slash (LP)"}, {"Specials", "Shield Slash (HP)"}, {"Assists", "Shield Slash (L)"}};
    for (size_t r = 0; r < sizeof rows / sizeof *rows; r++) {
        const EdMove *m = rows_find(g, rows[r].cat, rows[r].label);
        CHECK(m != NULL);
        if (!m) continue;
        MovePreview p = {0};
        CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
        for (size_t i = 0; i < p.shots.n; i++) {
            const MovePreviewShot *s = &p.shots.v[i];
            if (!s->stem || strcmp(s->stem, "shl0b_00")) continue;
            CHECK(s->ticks.n >= 1);
            for (size_t k = 0; k < s->ticks.n; k++)
                CHECK(s->ticks.v[k].x_known && s->ticks.v[k].y_known && s->ticks.v[k].dir >= 0);
        }
        move_preview_free(&p);
    }
}
/* Magneto's main writes spd.x, spd.y and acc.y only in fly_end, under fly_flag (src/s_pl2c.c:296-298,1027-1033),
 * which stays 0 after a jump's Magnetic Blast: the camera follows his fall and the blast is followed until it is
 * freed. */
static void test_vale_fly_flag_2c(const StRows *g)
{
    test_all_freed(g, "Specials", "Magnetic Blast", "shl2c_00", 1);
}
/* The fighter's gauge pointers are set by pl_init (src/pl_sub.c:181,313-314): the LK drain goes through
 * shl03_00_drain's no-hit way (src/shl03_00.c:38-47) and is followed until it is freed. */
static void test_vale_gauge_ptr_03(const StRows *g)
{
    test_all_freed(g, "Specials", "Aerial Soul Drain (LK)", "shl03_00", 1);
}
/* Sedge: Special Weapon Change is three commands, and each command's `_ck` routine picks its own item for a player:
 * item_sel_ball_ck (236+K, item_sel 0), item_sel_tornado_ck (623+K, 1) and item_sel_shield_ck (214+K, 2)
 * (src/s_pl1c.c:60-62,586-634; src/s_pl1d.c:60-62,586-634). The override `command_versions` (char_1c.json, char_1d.json;
 * build_command_versions in gen_build_rows.c) gives the move a row per command and strength (the user's ruling,
 * 2026-12-03: "Split"), each run with its own item_sel (routine_run_machine.c, preview_local_name). The item's shot
 * pls1c_05 is no longer lost on its dispatch table (src/pls1c_05.c:55), and it shows the picked item: the animation
 * 27:pls1c_05_no[item] (11, 12, 10; src/pls1c_05.c:42,112-117). */
static void sedge_weapon_rows(const StRows *g)
{
    static const struct {
        const char *label, *input, *move_id;
        int64_t anim;
    } rows[] = {
        {"Special Weapon Change: Rock Ball (LK)", "236+LK", "sp_item_sel.ball:LK", 11},
        {"Special Weapon Change: Rock Ball (HK)", "236+HK", "sp_item_sel.ball:HK", 11},
        {"Special Weapon Change: Tornado Hold (LK)", "623+LK", "sp_item_sel.tornado:LK", 12},
        {"Special Weapon Change: Tornado Hold (HK)", "623+HK", "sp_item_sel.tornado:HK", 12},
        {"Special Weapon Change: Leaf Shield (LK)", "214+LK", "sp_item_sel.shield:LK", 10},
        {"Special Weapon Change: Leaf Shield (HK)", "214+HK", "sp_item_sel.shield:HK", 10},
    };
    size_t n = 0;
    for (size_t i = 0; i < g->moves.n; i++)
        if (!strcmp(g->moves.v[i].category, "Specials") && !strncmp(g->moves.v[i].label, "Special Weapon Change", 21)) n++;
    CHECK_INT_EQ((long long)n, 6);
    for (size_t r = 0; r < sizeof rows / sizeof *rows; r++) {
        const EdMove *m = rows_find(g, "Specials", rows[r].label);
        CHECK(m != NULL);
        if (!m) continue;
        CHECK_STR_EQ(m->input, rows[r].input);
        CHECK_STR_EQ(m->move_id, rows[r].move_id);
        CHECK_STR_EQ(m->catalog_key, "sp_item_sel");
        test_not_lost_on(g, "Specials", rows[r].label, "pls1c_05", "a table index the run does not hold");
        /* the Leaf Shield's shield_flag at its round-start 0 (rr_round_table): the item's pickup check runs on */
        test_not_lost_on(g, "Specials", rows[r].label, "pls1c_05", "shield_flag");
        CHECK(frame_data_map_has(&g->data.start, frame_data_ga_key(27, rows[r].anim)));
        MovePreview p = {0};
        CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
        size_t items = 0;
        for (size_t i = 0; i < p.shots.n; i++) {
            const MovePreviewShot *s = &p.shots.v[i];
            if (!s->stem || strncmp(s->stem, "pls1c_05", 8) || !s->set_func || strcmp(s->set_func, "pls1c_05_set")) continue;
            items++;
            int32_t row = -1;
            for (size_t k = 0; k < s->ticks.n && row < 0; k++) row = s->ticks.v[k].row;
            /* the animation whose first row is the last one at or before the item's first row on screen */
            int64_t best = -1, at = -1;
            for (size_t k = 0; k < g->data.start.n; k++)
                if (g->data.start.ent[k].val <= row && g->data.start.ent[k].val > at) {
                    at = g->data.start.ent[k].val;
                    best = g->data.start.ent[k].key;
                }
            if (best != frame_data_ga_key(27, rows[r].anim))
                fprintf(stderr, "shot_tracks: %s: the item shows row %d, not one of 27:%lld\n", rows[r].label, (int)row,
                        (long long)rows[r].anim);
            CHECK(row >= 0 && best == frame_data_ga_key(27, rows[r].anim));
        }
        CHECK_INT_EQ((long long)items, 1);
        move_preview_free(&p);
    }
}
static void test_sedge_rows_1c(const StRows *g)
{
    sedge_weapon_rows(g);
}
static void test_sedge_rows_1d(const StRows *g)
{
    sedge_weapon_rows(g);
}
/* pls1c_05_box_ck (src/pls1c_05.c:405-425) restated: is a point at (ix, iy) inside hit box h of a fighter at (px, py)
 * with disp_dir dir? */
static bool tarn_in_catch_box(const HitBox *h, float ix, float iy, float px, float py, int dir)
{
    float bx = (float)(int16_t)h->x * 1.6666666f, bw = (float)(int16_t)h->w * 1.6666666f;
    float by = (float)(int16_t)h->y * 2.142857f, bh = (float)(int16_t)h->h * 2.142857f;
    if (dir) bx = -bx;
    float x = fabsf(ix - (bx + px)), y = fabsf(iy - (-by + py));
    return bw != 0.0f && bw > x && bh != 0.0f && bh > y;
}
/* Tarn: the Special Weapon Change item (pls1c_05) asks pls1c_05_box_ck whether it is inside the catch box of the
 * fighter's current frame (src/pls1c_05.c:376-425). After the move's end call the fighter stands (Char_Stand 0, the
 * tail), and the run answers from the stand pose's frame rows (rrx_item_catch_ck); the still opponent is Ryu (pl_type 0,
 * still_rival), so the opponent's half is skipped (:389). The item falls into the fighter's catch box and is picked up:
 * pls1c_05_hit ends it and starts the worn picture pls1c_00 (:359-369). Each row: the item and its two parts are freed,
 * the item well before its 300-frame timer (:80), the parts on the item's last tick (pls1c_05_b_move, :277-286), and one
 * pls1c_00 starts on a tick the item's place is inside the stand pose's catch box, after a tick it was not. */
static void tarn_item_pickup(const StRows *g)
{
    static const char *const labels[] = {
        "Special Weapon Change: Rock Ball (LK)",    "Special Weapon Change: Rock Ball (HK)",
        "Special Weapon Change: Tornado Hold (LK)", "Special Weapon Change: Tornado Hold (HK)",
        "Special Weapon Change: Leaf Shield (LK)",  "Special Weapon Change: Leaf Shield (HK)",
    };
    int64_t stand = -1;
    CHECK(frame_data_map_get(&g->data.start, frame_data_ga_key(0, 0), &stand));
    while (stand >= 0 && (size_t)stand < g->data.rows.n && !(g->data.rows.v[stand].ctr & 255)) stand++;
    CHECK(stand >= 0 && (size_t)stand < g->data.rows.n);
    if (stand < 0 || (size_t)stand >= g->data.rows.n) return;
    int64_t fb = g->data.rows.v[stand].box;
    CHECK(fb >= 0 && (size_t)fb < g->data.frame_boxes.n);
    if (fb < 0 || (size_t)fb >= g->data.frame_boxes.n) return;
    int64_t cb = g->data.frame_boxes.v[fb].catch_box & 0xffff;
    CHECK(cb > 0 && (size_t)cb < g->data.hit_boxes.n);
    if (cb <= 0 || (size_t)cb >= g->data.hit_boxes.n) return;
    const HitBox *h = &g->data.hit_boxes.v[cb];
    for (size_t r = 0; r < sizeof labels / sizeof *labels; r++) {
        test_all_freed(g, "Specials", labels[r], "pls1c_05", 3);
        test_all_freed(g, "Specials", labels[r], "pls1c_00", 1);
        const EdMove *m = rows_find(g, "Specials", labels[r]);
        CHECK(m != NULL);
        if (!m) continue;
        MovePreview p = {0};
        CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
        const MovePreviewShot *item = NULL, *pic = NULL;
        size_t n_pic = 0, n_part = 0;
        for (size_t i = 0; i < p.shots.n; i++) {
            const MovePreviewShot *s = &p.shots.v[i];
            if (!s->stem) continue;
            if (!strcmp(s->stem, "pls1c_05") && s->set_func && !strcmp(s->set_func, "pls1c_05_set")) item = s;
            if (!strcmp(s->stem, "pls1c_00")) pic = s, n_pic++;
        }
        CHECK(item != NULL && pic != NULL);
        CHECK_INT_EQ((long long)n_pic, 1);
        CHECK(p.fighter_pos.n >= 1);
        if (!item || !pic || !p.fighter_pos.n) {
            move_preview_free(&p);
            continue;
        }
        for (size_t i = 0; i < p.shots.n; i++) {
            const MovePreviewShot *s = &p.shots.v[i];
            if (s == item || !s->stem || strcmp(s->stem, "pls1c_05")) continue;
            n_part++;
            CHECK_INT_EQ(s->last_tick, item->last_tick);
        }
        CHECK_INT_EQ((long long)n_part, 2);
        CHECK(item->last_tick < item->first_tick + 299);
        CHECK(pic->first_tick > item->first_tick + 24 && pic->first_tick <= item->last_tick);
        /* the fighter stands where the move left him (the tail moves him not) */
        const MovePreviewPos *fp = &p.fighter_pos.v[p.fighter_pos.n - 1];
        CHECK(fp->x_known && fp->y_known && (fp->dir == 0 || fp->dir == 1));
        const MovePreviewShotTick *at = NULL, *before = NULL;
        for (size_t k = 0; k < item->ticks.n; k++) {
            if (item->ticks.v[k].tick == pic->first_tick) at = &item->ticks.v[k];
            if (item->ticks.v[k].tick == pic->first_tick - 1) before = &item->ticks.v[k];
        }
        CHECK(at != NULL && before != NULL);
        if (at && before && fp->x_known && fp->y_known) {
            CHECK(at->x_known && at->y_known && before->x_known && before->y_known);
            CHECK(tarn_in_catch_box(h, at->x, at->y, fp->x, fp->y, fp->dir));
            CHECK(!tarn_in_catch_box(h, before->x, before->y, fp->x, fp->y, fp->dir));
        }
        move_preview_free(&p);
    }
}
static void test_tarn_item_pickup_1c(const StRows *g)
{
    tarn_item_pickup(g);
}
static void test_tarn_item_pickup_1d(const StRows *g)
{
    tarn_item_pickup(g);
}
/* Brook: Iron Man's Flight ends in pl_stand_ret with fly_flag set, which starts N_FLY (src/pl_act.c:54-57); with
 * nothing pressed he hovers where the move left him (pl_fly, src/pl_fly.c:53-73) until his main's fly_timer, 480 from
 * fly_init on the move's first tick (src/s_pl2e.c:288-290,1829-1830), ends the flight (fly_end, :1858-1867). The move
 * keeps its 13 frames; its two flames (pls2e_00_fly and pls2e_00_fly_ground, src/pls2e_00.c:290-320,479-498) start on
 * the end call's tick and follow his x on every tick, and are freed when they see fly_flag 0: the flame hides on the
 * flight's last tick 480 and the ground flame one tick later. */
static void test_brook_flight_2e(const StRows *g)
{
    const EdMove *m = rows_find(g, "Specials", "Flight");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(p.total, 13);
    CHECK(p.fighter_pos.n >= 1);
    const MovePreviewPos *fp = p.fighter_pos.n ? &p.fighter_pos.v[p.fighter_pos.n - 1] : NULL;
    size_t n = 0;
    int32_t lo = -1, hi = -1;
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strcmp(s->stem, "pls2e_00")) continue;
        n++;
        if (s->end != RR_SHOT_FREED)
            fprintf(stderr, "shot_tracks: Flight: pls2e_00 ends %d: %s\n", (int)s->end, s->why ? s->why : "-");
        CHECK_INT_EQ(s->end, RR_SHOT_FREED);
        CHECK_INT_EQ(s->first_tick, 13);
        if (lo < 0 || s->last_tick < lo) lo = s->last_tick;
        if (s->last_tick > hi) hi = s->last_tick;
        CHECK_INT_EQ((long long)s->ticks.n, (long long)(s->last_tick - s->first_tick + 1));
        for (size_t k = 0; k < s->ticks.n; k++) {
            CHECK(s->ticks.v[k].x_known);
            if (fp && fp->x_known && s->ticks.v[k].x_known) CHECK(fabsf(s->ticks.v[k].x - fp->x) <= 0.001f);
        }
    }
    CHECK_INT_EQ((long long)n, 2);
    CHECK_INT_EQ(lo, 480);
    CHECK_INT_EQ(hi, 481);
    CHECK(p.tail >= hi - p.total + 1);
    move_preview_free(&p);
}

/* Iron Man's Flight: the fighter's height through the take-off and the first flame's on every tick of the hover.
 * fly_init sets spd.y DOT_Y( 6 ) and acc.y -DOT_Y( 0.125 ) and calls fly_move, which each frame adds spd.y to pos.y and
 * acc.y to spd.y (src/s_pl2e.c:1819-1855); after the action pl_wall_ck (src/pl_main.c:299, src/pl_sub.c:1097-1107)
 * raises a flier by half its depth below ground_y + DOT_Y( 16 ) and lowers it above the still opponent's pos.y (0) +
 * DOT_Y( 128 ). From the floor that gives 23.571 after the first frame, and fly_move's last call (the end call's frame,
 * the flames' first tick) leaves 166.339, which the hover keeps (spd.y and acc.y 0, and pl_wall_ck leaves a height
 * between DOT_Y( 16 ) and DOT_Y( 128 )). The first flame copies pos.y each frame (pls2e_00_fly_move, src/pls2e_00.c:312);
 * the second stands on ground_y (pls2e_00_fly_ground_init, :488), which is 0. */
static void test_cove_flight_height_2e(const StRows *g)
{
    const EdMove *m = rows_find(g, "Specials", "Flight");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(p.total, 13);
    float h[16], y = 0.0f, v = 6.0f * 2.142857f, a = -(0.125f * 2.142857f);
    for (int k = 0; k < 14; k++) {
        y += v;
        v += a;
        float d = 0.0f - y + 128.0f * 2.142857f;
        if (d < 0.0f) y += d / 8.0f;
        else if ((d = y - 0.0f - 16.0f * 2.142857f) < 0.0f) y -= d / 2.0f;
        h[k] = y;
    }
    CHECK(fabsf(h[0] - 23.571428f) <= 0.001f);
    CHECK(fabsf(h[13] - 166.339285f) <= 0.001f);
    size_t known = 0;
    for (size_t i = 0; i < p.fighter_pos.n; i++) {
        const MovePreviewPos *fp = &p.fighter_pos.v[i];
        if (fp->tick < 0 || fp->tick > 13) continue;
        CHECK(fp->y_known);
        if (fp->y_known && fabsf(fp->y - h[fp->tick]) > 0.001f)
            fprintf(stderr, "shot_tracks: Flight: fighter tick %d y %g, the game's %g\n", (int)fp->tick, fp->y, h[fp->tick]);
        if (fp->y_known) CHECK(fabsf(fp->y - h[fp->tick]) <= 0.001f);
        known++;
    }
    CHECK(known >= 13);
    size_t air = 0, ground = 0;
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strcmp(s->stem, "pls2e_00") || !s->ticks.n) continue;
        bool up = s->ticks.v[0].y_known && s->ticks.v[0].y > 1.0f;
        air += up;
        ground += !up;
        CHECK_INT_EQ(s->first_tick, 13);
        for (size_t k = 0; k < s->ticks.n; k++) {
            CHECK(s->ticks.v[k].y_known);
            if (s->ticks.v[k].y_known) CHECK(fabsf(s->ticks.v[k].y - (up ? h[13] : 0.0f)) <= 0.001f);
        }
    }
    CHECK_INT_EQ((long long)air, 1);
    CHECK_INT_EQ((long long)ground, 1);
    move_preview_free(&p);
}

/* Birch: reads past the end of a table that the original game's code made; the game's source now holds the values the
 * PC port's build read there, and the run reads the source as written. Iceman's Ice Avalanche: shl09_02_trail_set
 * gives the trail pieces sub_type 0..16 (src/shl09_02.c:32-36) and shl09_02_trail_init reads
 * shl09_02_trail_ofs[sub_type * 2] and [+ 1] (:180,:186); piece 16 reads [32] and [33], -30 and -10 (:70), the first
 * two of shl09_02_shard_ofs, which followed the table of 32 in the port's .data.
 * Each piece starts at the block's place plus its offset and moves an offset / 32 back each frame (:180-188,
 * :343-353), so at every tick piece 16's offset from piece 0 over piece 1's is (-30 + 64) / (-80 + 64) in x and
 * (-10 + 48) / (-40 + 48) in y. */
static void test_birch_trail_past_end_09(const StRows *g)
{
    test_all_freed(g, "Specials", "Ice Avalanche (LK)", "shl09_02", 18);
    test_all_freed(g, "Specials", "Ice Avalanche (HK)", "shl09_02", 18);
    test_all_freed(g, "Assists", "Ice Avalanche (L)", "shl09_02", 18);
    const EdMove *m = rows_find(g, "Specials", "Ice Avalanche (LK)");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    const MovePreviewShot *piece[17];
    size_t n = 0;
    for (size_t i = 0; i < p.shots.n && n < 17; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (s->stem && !strcmp(s->stem, "shl09_02") && !s->set_func && s->ticks.n == 16) piece[n++] = s;
    }
    CHECK_INT_EQ((long long)n, 17);
    size_t checked = 0;
    for (size_t k = 0; n == 17 && k < 16; k++) {
        const MovePreviewShotTick *a = &piece[0]->ticks.v[k], *b = &piece[1]->ticks.v[k], *c = &piece[16]->ticks.v[k];
        if (!a->x_known || !a->y_known || !b->x_known || !b->y_known || !c->x_known || !c->y_known) continue;
        CHECK(fabsf((c->x - a->x) - (b->x - a->x) * (34.0f / -16.0f)) <= 0.01f);
        CHECK(fabsf((c->y - a->y) - (b->y - a->y) * (38.0f / 8.0f)) <= 0.01f);
        checked++;
    }
    CHECK(checked >= 15);
    move_preview_free(&p);
}
/* Ruby Heart's Flammeile: ef_flammeile_fade sets kind 21's routine_1 to 1 when its animation ends (src/shl13_00.c:2572),
 * and while she still flies ef_flammeile_move calls ef_flammeile_jmp[1] (:2544-2553). The source now gives that table
 * ef_mille_jmp's three functions after its one (:2549), what the port's build read past it, so the work runs
 * ef_mille_start and then ef_mille_end (:2593-2648) until she leaves the super, when ef_flammeile_move ends it
 * (:2554-2557): both kind 21 works outlive the move's end and are freed. */
static void test_birch_flammeile_past_end_13(const StRows *g)
{
    test_not_lost_on(g, "Hypers", "Flammeile", "shl13_00", "table index out of range");
    test_all_freed(g, "Hypers", "Flammeile", "shl13_00", 6);
    const EdMove *m = rows_find(g, "Hypers", "Flammeile");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    size_t past = 0;
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (s->stem && !strcmp(s->stem, "shl13_00") && s->end == RR_SHOT_FREED && s->last_tick > p.total) past++;
    }
    CHECK_INT_EQ((long long)past, 2);
    move_preview_free(&p);
}
/* Hayato's Rasetsu Zan: ef05_init sets eight parts of kind 6 with id 0..7 (src/shl12_00.c:277), and ef06_init adds
 * shl12_00_pos[id] to pos.y (:284,:293). Part 7 reads the eighth entry the source now gives, 0.0f (:18), where the
 * port's build read past a table of seven a code address under 2.2e-19 as a Float, so it sits at the height of
 * part 0, whose entry is 0.0 too: of the eight parts exactly two share a height. */
static void test_birch_rasetsu_past_end_12(const StRows *g)
{
    test_all_freed(g, "Hypers", "Rasetsu Zan", "shl12_00", 9);
    const EdMove *m = rows_find(g, "Hypers", "Rasetsu Zan");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    float y[8];
    size_t n = 0;
    for (size_t i = 0; i < p.shots.n && n < 8; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strcmp(s->stem, "shl12_00") || s->set_func) continue;
        for (size_t k = 0; k < s->ticks.n; k++)
            if (s->ticks.v[k].y_known) {
                y[n++] = s->ticks.v[k].y;
                break;
            }
    }
    CHECK_INT_EQ((long long)n, 8);
    size_t same = 0;
    for (size_t i = 0; i < n; i++)
        for (size_t j = i + 1; j < n; j++) same += fabsf(y[i] - y[j]) <= 0.001f;
    CHECK_INT_EQ((long long)same, 1);
    move_preview_free(&p);
}

/* Heath: Shuma-Gorath's Mystic Smash after-images. shl2d_02_follow copies a record's whole halfword into the work,
 * ew->char_no.w = rec->char_no, then calls pl_char_set2( ew, ew->char_no.b.grp, ew->char_no.b.no, rec->cg_flag1 )
 * (src/shl2d_02.c:152-153); char_no is a union whose bytes are .b.no and .b.grp (include/pl_work.h:18-22), so the frame
 * is asked of the recorded animation, not of the work's last one (21:6, one row). The landing reads the fighter's type
 * (timer0 = 4 - type, src/shl2d_02.c:106), 0 at round start (routine_run_round.c). In (HK) the four after-images follow
 * to their free; in (LK) and the assist none stops at a frame past an animation's end or at the fighter's pos.x. */
static void test_heath_mystic_smash_2d(const StRows *g)
{
    test_all_freed(g, "Specials", "Mystic Smash (HK)", "shl2d_02", 4);
    test_not_lost_on(g, "Specials", "Mystic Smash (LK)", "shl2d_02", "a frame past the end of animation");
    test_not_lost_on(g, "Specials", "Mystic Smash (LK)", "shl2d_02",
                     "a float member of a pointer the run does not hold: pos.x");
    test_not_lost_on(g, "Assists", "Mystic Smash", "shl2d_02", "a frame past the end of animation");
    test_not_lost_on(g, "Assists", "Mystic Smash", "shl2d_02",
                     "a float member of a pointer the run does not hold: pos.x");
}

/* Heath: Cable's Viper Beam muzzle. pls17_00_move2 calls ef_char_set2( ew, 27, ew->char_no.b.no, HI_BYTE( cg_rival ) - 1 )
 * with the fighter's cg_rival (src/pls17_00.c:176-181), whose high byte is 4 to 8 on Viper Beam's rows
 * (data/char_17.c:1336-1366): frames 3 to 7 of 27:17, which has three rows. The game reads the bytes after 27:17's last
 * row in PL17_DAT.BIN Part 5, held whole (src/dc/am_load.c:896, src/tex_load.c:134): 27:18 at offset 23972, whose
 * first row is 00 00 01 00 a3 01 00 00 (sprite 0x1a3), then 27:19 at 23988. The track shows that row and is freed. */
static void test_heath_viper_beam_17(const StRows *g)
{
    static const char *const past[] = {"a frame past the end of animation", NULL};
    test_followed(g, "Specials", "Viper Beam (LP)", "pls17_00", past);
    test_followed(g, "Specials", "Viper Beam (HP)", "pls17_00", past);
    test_followed(g, "Assists", "Viper Beam (L)", "pls17_00", past);
    const EdMove *m = rows_find(g, "Specials", "Viper Beam (LP)");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    bool seen = false;
    for (size_t i = 0; i < p.shots.n; i++) {
        const MovePreviewShot *s = &p.shots.v[i];
        if (!s->stem || strcmp(s->stem, "pls17_00")) continue;
        for (size_t k = 0; k < s->ticks.n; k++) {
            int32_t r = s->ticks.v[k].row;
            if (r >= 0 && (size_t)r < g->data.rows.n && g->data.rows.v[r].is_ef && g->data.rows.v[r].spr == 0x1a3)
                seen = true;
        }
    }
    if (!seen) fprintf(stderr, "shot_tracks: Viper Beam (LP): no pls17_00 tick shows 27:18's first row\n");
    CHECK(seen);
    move_preview_free(&p);
}

/* Marsh: a shot's code that sets its fighter's own animation runs, as the game runs it after the fighter's own code
 * (src/all_move.c:18-25: pl_work_move, then the shot lists; rr_shot_anim_of_fighter). The preview's total follows. */
static void test_marsh_total(const StRows *g, const char *category, const char *label, int total)
{
    const EdMove *m = rows_find(g, category, label);
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(p.total, total);
    CHECK_INT_EQ(p.shots_anchor, MOVE_PREVIEW_SHOTS_ANCHORED);
    move_preview_free(&p);
}
/* Storm's Double Typhoon: shl2a_01_init cuts her hold to cg_ctr = (Rnd() & 3) + 1 (src/shl2a_01.c:114; the preview's
 * fixed Rnd() gives 2), and the two whirlwinds and the four works they set are followed to their free. Measured
 * sp_dtyphoon 73 1 1 13 is 86 frames, the preview's total; she stands hovering after it (src/pl_act.c:1319-1323). */
static void test_marsh_typhoon_2a(const StRows *g)
{
    test_all_freed(g, "Specials", "Double Typhoon", "shl2a_01", 6);
    test_all_freed(g, "Assists", "Double Typhoon (H)", "shl2a_01", 6);
    test_marsh_total(g, "Specials", "Double Typhoon", 86);
    test_marsh_total(g, "Assists", "Double Typhoon (H)", 86);
}
/* Gambit's Royal Flush: shl28_00_t9_stay cuts royal_end's 127-frame hold to cg_ctr 8 (src/shl28_00.c:926-928,
 * src/s_pl28.c:1672-1760). The run at the round-start x follows it, so the preview is that run's: 215 frames, 46 of
 * them the flash; measured sp_royal 5 1 1 164 is 169. */
static void test_marsh_royal_flush_28(const StRows *g)
{
    static const char *const gone[] = {"cg_ctr", NULL};
    test_followed(g, "Hypers", "Royal Flush", "shl28_00", gone);
    test_marsh_total(g, "Hypers", "Royal Flush", 215);
}
/* Shuma-Gorath's Chaos Dimension: pls2d_00_t5_move steps his animation with pl_char_move (src/pls2d_00.c:389), after
 * his own chaos_move (src/s_pl2d.c:1610-1637). 74 frames, 46 of them the flash; measured sp_chaos 8 13 13 8 is 28. */
static void test_marsh_chaos_2d(const StRows *g)
{
    test_all_freed(g, "Hypers", "Chaos Dimension", "pls2d_00", 1);
    test_marsh_total(g, "Hypers", "Chaos Dimension", 74);
}
/* Captain Commando's Captain Sword: the head sets his cg_ctr (src/shl38_02.c:258); at dir 0xff the chain works take
 * the values the source now gives in place of reading past their tables of 36 (src/shl38_02.c:45,103,350,363-383).
 * The head and its seven chain works are freed; 137 frames, 46 of them the flash; measured sp_sword 22 1 1 69 is 91. */
static void test_marsh_sword_38(const StRows *g)
{
    test_all_freed(g, "Hypers", "Captain Sword", "shl38_02", 8);
    test_marsh_total(g, "Hypers", "Captain Sword", 137);
}

/* Wold: Mystic Smash (LK) and the assist run the corner scenario with a wall target, the still Ryu on the outer wall at
 * eye.x + 285 (routine_run_run.c). Their end call is pl_stand_ret, whose pl_turn_ck reads target_w->pos.x
 * (src/pl_act.c:59,553-565); the tail now holds the corner camera for such a run (rrx_shot_tail): scr_x_normal keeps
 * the eye at the stage end (src/scr.c:842-866,1427-1436). The fighter (x 1143.33, and 1245 in the assist, pl_dir 1) has
 * not gone past the opponent, so N_STAND: routine_1 PL_NORM and the pose Char_Stand (src/pl_act.c:84,1300,1314-1345).
 * On the next frame shl2d_02_move finds char_no.b.grp != Char_Special and frees each after-image (src/shl2d_02.c:92-96). */
static void test_wold_mystic_smash_2d(const StRows *g)
{
    test_all_freed(g, "Specials", "Mystic Smash (LK)", "shl2d_02", 4);
    test_all_freed(g, "Assists", "Mystic Smash", "shl2d_02", 4);
    test_not_lost_on(g, "Specials", "Mystic Smash (LK)", "shl2d_02", "pl_turn_ck needs");
    test_not_lost_on(g, "Assists", "Mystic Smash", "shl2d_02", "pl_turn_ck needs");
}

/* pl_wall_ck's hold of the fighter's x in the ordinary preview (routine_run_float_eval.c, still_rival_wall_x). The
 * anchored run's camera is replayed from the recorded places over the move's first ticks, up to its first gap (a flash,
 * in which the camera steps without the fighter): scr_x_normal follows the fighter and the still opponent at -x0
 * (src/scr.c:842-866, rrv_cam_x_normal), and pl_wall_ck reads the eye of the frame before (src/all_move.c:18,34). On
 * each tick the recorded x is one that pl_wall_ck leaves as it is (src/pl_sub.c:1108-1119), and on at least min_edge
 * ticks it is the edge eye - 285 or eye + 285 itself. */
static void test_tor_edge(const StRows *g, const char *category, const char *label, int min_edge)
{
    const EdMove *m = rows_find(g, category, label);
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(p.shots_anchor, MOVE_PREVIEW_SHOTS_ANCHORED);
    CHECK(p.fighter_pos.n >= 2 && p.fighter_pos.v[0].x_known);
    if (p.fighter_pos.n < 2 || !p.fighter_pos.v[0].x_known) { move_preview_free(&p); return; }
    /* the opponent's round-start place, -x0 (src/pl_data_tbl.c:150-152, routine_run_run.c's round-start camera) */
    float eye = 0.0f, goal = 0.0f, rival = (p.fighter_pos.v[0].x < 0.0f ? 128.0f : -128.0f) * 1.6666666f;
    int edge = 0;
    for (size_t k = 0; k < p.fighter_pos.n; k++) {
        const MovePreviewPos *q = &p.fighter_pos.v[k];
        if (k && q->tick != p.fighter_pos.v[k - 1].tick + 1) break;
        CHECK(q->x_known);
        if (!q->x_known) break;
        float x = q->x;
        int flag = 0;
        rrv_wall_ck(eye, &x, &flag);
        if (x != q->x) fprintf(stderr, "shot_tracks: %s: tick %d x %f outside eye %f +- 285\n", label, q->tick, q->x, eye);
        CHECK(x == q->x);
        volatile float lo = eye - 285.0f, hi = eye + 285.0f;
        edge += q->x == lo || q->x == hi;
        rrv_cam_x_normal(q->x, rival, &goal, &eye);
    }
    CHECK(edge >= min_edge);
    move_preview_free(&p);
}

/* Storm's Hail Storm walks her back past the screen's left edge (eye - 285): held there, the camera follows her less
 * far, so the hail, placed from scr_left (src/shl2a_03.c:66) and freed off the screen (:94-112), leaves it 6 ticks
 * sooner than with her x unheld; every one of its 64 shl2a_03 works still leaves the screen. Sabretooth's Berserker
 * Claw (HP) and Storm's Lightning Attack reach the right edge the same way. */
static void test_tor_wall_2a(const StRows *g)
{
    test_tor_edge(g, "Hypers", "Hail Storm", 10);
    test_tor_edge(g, "Command Normals", "Lightning Attack", 1);
    const EdMove *m = rows_find(g, "Hypers", "Hail Storm");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    size_t left = 0;
    for (size_t i = 0; i < p.shots.n; i++)
        left += p.shots.v[i].stem && !strcmp(p.shots.v[i].stem, "shl2a_03") && p.shots.v[i].end == RR_SHOT_LEFT_SCREEN;
    CHECK_INT_EQ((long long)left, 64);
    CHECK_INT_EQ(p.tail, 67);
    move_preview_free(&p);
}

static void test_tor_wall_2b(const StRows *g)
{
    test_tor_edge(g, "Specials", "Berserker Claw (HP)", 1);
}

/* Captain Commando's Captain Storm holds the camera (scr_excep_set x mode 1, scr_x_stop, src/scr.c:895-903): its eye
 * stays at the round-start 0, so pl_wall_ck stops him at x 285 exactly, where he stays to the move's end. */
static void test_tor_wall_38(const StRows *g)
{
    const EdMove *m = rows_find(g, "Hypers", "Captain Storm");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(g, m, &p), MOVE_PREVIEW_MODELED);
    float most = -1.0e9f;
    for (size_t k = 0; k < p.fighter_pos.n; k++)
        if (p.fighter_pos.v[k].x_known && p.fighter_pos.v[k].x > most) most = p.fighter_pos.v[k].x;
    CHECK(most == 285.0f);
    CHECK(p.fighter_pos.n && p.fighter_pos.v[p.fighter_pos.n - 1].x_known &&
          p.fighter_pos.v[p.fighter_pos.n - 1].x == 285.0f);
    move_preview_free(&p);
}

void suite_shot_tracks(void)
{
    StRows p2;
    st_item = 0;
    if (rows_mine(&p2, 0x16)) test_vec3_16(&p2);
    rows_close(&p2);
    if (st_mine()) test_vec3_35_36_38();
    if (rows_mine(&p2, 0x0d)) test_int_pointers_0d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x0e)) test_int_pointers_0e(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x10)) test_int_pointers_10(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1c)) test_int_pointers_1c(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x00)) test_int_pointers_00(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x20)) test_float_anim_20(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x35)) test_float_anim_35(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1d)) test_other_header_1d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x17)) test_stays_lost_17(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x12)) test_stays_lost_12(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x04)) test_logic_operand_04(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1c)) test_clock_look_1c(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1d)) test_clock_look_1d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x26)) test_clock_look_26(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x38)) test_clock_look_38(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1f)) test_clock_look_1f(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2c)) test_clock_attack_2c(&p2);
    rows_close(&p2);
    if (st_mine()) test_quake_04();
    if (st_mine()) test_screen_06_14();
    if (st_mine()) test_floats_g4();
    if (rows_mine(&p2, 0x2d)) test_records_2d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x35)) test_round_start_35(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x09)) test_round_start_09(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x13)) test_round_start_13(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1f)) test_round_start_1f(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x0a)) test_round_start_0a(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x38)) test_char_no_copy_38(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x37)) test_round_start_37(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x17)) test_round_start_assist_17(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x36)) test_still_rival_36(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x35)) test_stop_over_35(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x31)) test_ground_ck_31(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1d)) test_cam_y_own_1d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2e)) test_war_destroyer(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x22)) test_file_macros_22(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x10)) test_file_macros_10(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x13)) test_file_macros_13(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x36)) test_dir_move_36(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x17)) test_viper_beam(&p2);
    rows_close(&p2);
    StRows bison;
    if (rows_mine(&bison, 0x26)) test_psycho_explosion_scale(&bison);
    rows_close(&bison);
    StRows gambit;
    if (rows_mine(&gambit, 0x28)) test_gambit(&gambit);
    rows_close(&gambit);
    StRows sonic;
    if (rows_mine(&sonic, 0x21)) test_sonic(&sonic);
    rows_close(&sonic);
    StRows c35;
    if (rows_mine(&c35, 0x35)) test_ef_wk_lw(&c35);
    rows_close(&c35);
    StRows ironman;
    if (rows_mine(&ironman, 0x33)) test_smart_bomb(&ironman);
    rows_close(&ironman);
    StRows cyclops;
    if (rows_mine(&cyclops, 0x06)) test_cyclops(&cyclops);
    rows_close(&cyclops);
    StRows morrigan;
    if (rows_mine(&morrigan, 0x03)) test_morrigan(&morrigan);
    rows_close(&morrigan);
    StRows iron_man;
    if (rows_mine(&iron_man, 0x33)) test_iron_man(&iron_man);
    rows_close(&iron_man);
    StRows war_machine;
    if (rows_mine(&war_machine, 0x2e)) test_war_machine(&war_machine);
    rows_close(&war_machine);
    StRows sabretooth;
    if (rows_mine(&sabretooth, 0x2b)) test_sabretooth(&sabretooth);
    rows_close(&sabretooth);
    StRows samurai;
    if (rows_mine(&samurai, 0x2f)) test_silver_samurai(&samurai);
    rows_close(&samurai);
    StRows iceman;
    if (rows_mine(&iceman, 0x09)) {
        test_iceman(&iceman);
        test_land_dust_09(&iceman);
    }
    rows_close(&iceman);
    StRows doom;
    if (rows_mine(&doom, 0x0f)) test_doom(&doom);
    rows_close(&doom);
    StRows megaman;
    if (rows_mine(&megaman, 0x1c)) test_megaman(&megaman);
    rows_close(&megaman);
    StRows jin;
    if (rows_mine(&jin, 0x37)) test_jin(&jin);
    rows_close(&jin);
    StRows psylocke;
    if (rows_mine(&psylocke, 0x08)) test_psylocke(&psylocke);
    rows_close(&psylocke);
    StRows ryu;
    if (rows_mine(&ryu, 0x00)) {
        test_shinkuu(&ryu);
        test_anchor(&ryu);
        test_normal(&ryu);
    }
    rows_close(&ryu);
    StRows magneto;
    if (rows_mine(&magneto, 0x2c)) test_grav(&magneto);
    rows_close(&magneto);
    StRows alder;
    if (rows_mine(&alder, 0x03)) test_alder_03(&alder);
    rows_close(&alder);
    if (rows_mine(&alder, 0x11)) test_alder_11(&alder);
    rows_close(&alder);
    if (rows_mine(&alder, 0x25)) test_alder_25(&alder);
    rows_close(&alder);
    if (rows_mine(&alder, 0x2f)) test_alder_2f(&alder);
    rows_close(&alder);
    if (rows_mine(&alder, 0x36)) test_alder_36(&alder);
    rows_close(&alder);
    if (rows_mine(&alder, 0x12)) test_alder_12(&alder);
    rows_close(&alder);
    if (rows_mine(&alder, 0x28)) test_alder_28(&alder);
    rows_close(&alder);
    if (rows_mine(&p2, 0x13)) test_tail_ground_13(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x38)) test_tail_ground_38(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x36)) test_tail_ground_36(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x0a)) test_tail_ground_0a(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2e)) test_tail_ground_2e(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1f)) test_tail_ground_1f(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x35)) test_tail_stand_up_35(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1c)) test_tail_either_1c(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x09)) test_tail_air_09(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x14)) test_tail_air_14(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x33)) test_tail_air_33(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x35)) test_tail_air_35(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x21)) test_tail_air_lost_21(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x35)) test_briar_air_set_35(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x02)) test_briar_drift_02(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2a)) test_briar_hail_2a(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1c)) test_briar_hit_stop_1c(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x17)) test_elm_full_rows_17(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x0b)) test_elm_member_array_0b(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x11)) test_elm_anim_copy_11(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x07)) test_cedar_barrage_x(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x39)) test_cedar_barrage_x(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x15)) test_cedar_cg_flag2_15(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x17)) test_cedar_electrap_17(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x10)) test_cedar_throw_cnt_10(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x03)) test_cedar_assist_03(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x0a)) test_cedar_assist_0a(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2c)) {
        test_gale_clock_2c(&p2);
        test_gale_same_twice(&p2, "Hypers", "Magnetic Tempest");
    }
    rows_close(&p2);
    if (rows_mine(&p2, 0x35)) test_gale_clock_35(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x3a)) test_gale_clock_3a(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x34)) test_gale_clock_34(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x13)) test_gale_clock_13(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x05)) {
        test_gale_rand_05(&p2);
        test_gale_same_twice(&p2, "Hypers", "Legion");
    }
    rows_close(&p2);
    if (rows_mine(&p2, 0x28)) test_gale_rand_28(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x08)) {
        test_gale_rand_08(&p2);
        test_gale_same_twice(&p2, "Specials", "Psy-Blast (HP)");
    }
    rows_close(&p2);
    if (rows_mine(&p2, 0x38)) test_fern_turn_38(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x0e)) test_fern_turn_0e(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2b)) test_fern_turn_2b(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x0a)) test_fern_turn_0a(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x3a)) test_fern_main_3a(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x31)) test_fern_main_31(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x26)) test_fern_main_26(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x35)) test_fern_land_35(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x0e)) test_fern_assist_0e(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x0b)) test_fern_assist_0b(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1f)) test_fern_assist_1f(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x26)) test_fern_assist_26(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2b)) test_fern_assist_2b(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x33)) test_fern_assist_33(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x36)) test_fern_assist_36(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x05)) test_rowan_vital_05(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x31)) test_rowan_sword_31(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2f)) test_rowan_main_const_2f(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x28)) test_ivy_local_rows_28(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x35)) test_ivy_still_rival_hit_stop_35(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x0b)) test_moss_stance_0b(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1d)) test_moss_stance_1d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x38)) test_moss_rnd_pose_38(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1f)) test_moss_jump_dir_1f(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x11)) test_moss_charge_flag_11(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1d)) test_wren_shot_cnt_1d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x15)) test_wren_team_no_15(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x09)) test_wren_main_guard_09(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x05)) test_onyx_legion_05(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x28)) test_onyx_cajun_28(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x06)) test_onyx_air_throw_06(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x0b)) test_onyx_shield_0b(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x00)) test_lark_peak_00(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x03)) test_lark_peak_03(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x22)) test_lark_peak_22(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1e)) test_lark_peak_1e(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x04)) test_lark_peak_04(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x21)) test_lark_peak_21(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x35)) test_pike_inferno_35(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2d)) test_dune_eye_body_2d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x0b)) {
        test_reed_shield_end_0b(&p2);
        test_reed_shield_place_0b(&p2);
    }
    rows_close(&p2);
    if (rows_mine(&p2, 0x2c)) test_vale_fly_flag_2c(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x03)) test_vale_gauge_ptr_03(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1c)) test_sedge_rows_1c(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1d)) test_sedge_rows_1d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1c)) test_tarn_item_pickup_1c(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x1d)) test_tarn_item_pickup_1d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2e)) test_brook_flight_2e(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2e)) test_cove_flight_height_2e(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x09)) test_birch_trail_past_end_09(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x13)) test_birch_flammeile_past_end_13(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x12)) test_birch_rasetsu_past_end_12(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2d)) test_heath_mystic_smash_2d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x17)) test_heath_viper_beam_17(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2a)) test_marsh_typhoon_2a(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x28)) test_marsh_royal_flush_28(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2d)) test_marsh_chaos_2d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x38)) test_marsh_sword_38(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2d)) test_wold_mystic_smash_2d(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2a)) test_tor_wall_2a(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x2b)) test_tor_wall_2b(&p2);
    rows_close(&p2);
    if (rows_mine(&p2, 0x38)) test_tor_wall_38(&p2);
    rows_close(&p2);
    st_cache_free();
}
