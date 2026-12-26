/* Cammy's Killer Bee Assault (character 0x24, sp_killerbee): the previewed hit route against a living Ryu
 * (tools/c/lib/routine_run_bee.c), its replay of a measured pass of the game, both move-list parities and the scope
 * guards.
 *
 * Checked against the game on 2026-11-30 (ports/port/training/training_measure.c, job `sp_killerbee:* HYPER 214+PP`,
 * its far pass with MVC2_MEASURE_TRACE, the dummy Ryu at round-opening distance): the move lasts 265 frames (46 of the
 * hyper flash, 30 of hit stop, 189 others); the dives hit on the frames that are ticks 52, 63, 74, 95 and 111 of the
 * run, the capture is tick 112, the slam tick 188 and the last busy tick 220. The game draws four random numbers in
 * killerbee_dir_ck (src/s_pl24.c:2345) on that pass; with those four given, the run below follows the measured
 * positions of both characters on every frame. The row itself uses the preview's fixed Rnd() (1). */
#include "move_preview.h"
#include "editor_data.h"
#include "calc_core.h"
#include "engine_values.h"
#include "gen_build_timing.h"
#include "routine_run_bee.h"
#include "test.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void suite_preview_bee(void);

typedef struct {
    CharSourceData cd;
    McCatalog *cat;
    EdMoves moves;
    FdPlDatCharData data;
} BeeRows;

static bool rows_open(BeeRows *g)
{
    char *err = NULL;
    memset(g, 0, sizeof *g);
    calc_root_set(test_root());
    bool loaded = c_data_load_character(test_root(), 0x24, &g->cd, &err);
    CHECK(loaded);
    free(err);
    err = NULL;
    if (!loaded) return false;
    char *od = move_catalog_override_dir(test_root());
    g->cat = move_catalog_build_catalog(test_root(), 0x24, NULL, true, NULL, od, &err);
    free(od);
    CHECK(g->cat != NULL);
    free(err);
    err = NULL;
    if (!g->cat) { c_data_free(&g->cd); return false; }
    bool built = editor_data_build_editor_moves(test_root(), 0x24, &g->cd, g->cat, NULL, NULL, &g->moves, &err);
    CHECK(built);
    free(err);
    frame_data_from_char_data(0x24, &g->cd, &g->data);
    return built;
}

static void rows_close(BeeRows *g)
{
    frame_data_free(&g->data);
    editor_data_moves_free(&g->moves);
    if (g->cat) move_catalog_catalog_free(g->cat);
    c_data_free(&g->cd);
}

static const EdMove *bee_row(const BeeRows *g)
{
    for (size_t i = 0; i < g->moves.n; i++)
        if (!strcmp(g->moves.v[i].category, "Hypers") && !strcmp(g->moves.v[i].label, "Killer Bee Assault"))
            return &g->moves.v[i];
    return NULL;
}

static MovePreviewStatus build_row(const FdPlDatCharData *data, const EdMove *m, MovePreview *p)
{
    char *reason = NULL;
    MovePreviewStatus st = move_preview_build_editor_status(test_root(), test_root(), data, m, p, &reason);
    free(reason);
    return st;
}

static void check_events(const RrBeeFacts *f, const int32_t hits[5], int32_t catch_tick, int32_t slam, int32_t end)
{
    CHECK(f->present);
    CHECK_INT_EQ(f->flash_tick, 41); /* killerbee_jump calls pl_hyper_start on its 32nd pass */
    CHECK_INT_EQ(f->hit_n, 5);
    for (int i = 0; i < 5; i++) CHECK_INT_EQ(f->hit_tick[i], hits[i]);
    /* the first dive and the last carry their own attack numbers (pl24_at_killerbee_dive, _last) */
    CHECK_INT_EQ(f->hit_atck[0], 0x5c);
    CHECK_INT_EQ(f->hit_atck[4], 0x5d);
    CHECK_INT_EQ(f->catch_tick, catch_tick); /* killerbee_dive on the pass after the fifth hit */
    CHECK_INT_EQ(f->slam_tick, slam);
    CHECK_INT_EQ(f->fighter_end, end);
}

/* The opponent's vitality floor: 200 less the hit data's damage of the five hits and of the slam (0x26). */
static int32_t vital_floor(const BeeRows *g, const RrBeeFacts *f)
{
    int32_t v = ENGINE_VITAL_MAX;
    for (int i = 0; i < 5; i++) {
        const HitData *hd = frame_data_hit(&g->data, f->hit_atck[i] & 0x7f);
        if (hd) v -= (int32_t)hd->damage;
    }
    const HitData *slam = frame_data_hit(&g->data, 0x26);
    if (slam) v -= (int32_t)slam->damage;
    return v;
}

/* The row as the editor builds it: list parity 0, Rnd() fixed at 1. */
static void test_row(const BeeRows *g, const EdMove *m)
{
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(&g->data, m, &p), MOVE_PREVIEW_MODELED);
    CHECK(p.fresh_entry && !p.assist_attack);
    CHECK_INT_EQ(p.total, 259); /* 214 passes and the flash's 45 stopped frames */
    static const int32_t hits[5] = {52, 63, 76, 90, 105};
    check_events(&p.bee, hits, 106, 182, 215);
    CHECK_INT_EQ(p.bee.parity, 0);
    CHECK_INT_EQ(p.bee.vital, vital_floor(g, &p.bee));
    CHECK(p.bee.vital > 0 && p.bee.vital < ENGINE_VITAL_MAX);
    CHECK_INT_EQ(p.bee.track_n, 214);
    CHECK(move_preview_at(&p, p.total - 1) != NULL);
    CHECK(!move_preview_at(&p, p.total));
    move_preview_free(&p);
}

/* The measured pass: frame row of the game's table = 118 + tick after the flash. Each line: tick, the fighter's x and
 * y, the opponent's x, as the game's trace printed them (whole world units). */
static void test_measured_pass(const BeeRows *g, const EdMove *m)
{
    static const int rnd[4] = {3, 3, 2, 3};
    static const struct { int tick, fx, fy, rx; } at[] = {
        {42, -252, 308, 213},  /* the first dive leaves the left wall */
        {52, 81, 79, 213},     /* hit 1: he still stands */
        {63, 214, 0, 213},     /* hit 2, from the floor */
        {74, 285, 159, 194},   /* hit 3, from the right wall */
        {95, 285, 600, 146},   /* hit 4, under the ceiling */
        {111, 107, 425, 79},   /* hit 5 */
        {112, 107, 425, 122},  /* caught: the first grip */
        {130, 107, 425, 97},   /* the second grip */
        {156, 146, 597, 136},  /* the top of the rise */
        {174, 206, 0, 221},    /* down */
        {178, 192, 0, 285},    /* the grip holds him against the screen edge and pushes her back */
        {188, 192, 0, 270},    /* the slam */
        {202, 125, 50, 404},   /* she hops away, he flies off with the camera */
        {214, 45, 3, 521},
        {220, 38, 0, 550},     /* the last busy pass */
    };
    rr_bee_parity_set(0);
    rr_bee_rnd_set(rnd, 4);
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(&g->data, m, &p), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(p.total, 265);
    static const int32_t hits[5] = {52, 63, 74, 95, 111};
    check_events(&p.bee, hits, 112, 188, 221);
    static const int32_t atck[5] = {0x5c, 0x55, 0x53, 0x50, 0x5d}; /* the trace's atck_no on each hit frame */
    for (int i = 0; i < 5; i++) CHECK_INT_EQ(p.bee.hit_atck[i], atck[i]);
    CHECK_INT_EQ(p.bee.track_n, 220);
    for (size_t i = 0; i < sizeof at / sizeof *at; i++) {
        int k = at[i].tick - 1;
        if (k >= p.bee.track_n) { CHECK(k < p.bee.track_n); break; }
        CHECK(fabs((double)p.bee.fx[k] - at[i].fx) < 0.75);
        CHECK(fabs((double)p.bee.fy[k] - at[i].fy) < 0.75);
        CHECK(fabs((double)p.bee.rx[k] - at[i].rx) < 0.75);
    }
    move_preview_free(&p);
    /* the test inputs apply to one run: the next build is the row again */
    MovePreview q = {0};
    CHECK_INT_EQ(build_row(&g->data, m, &q), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(q.total, 259);
    move_preview_free(&q);
}

/* The other move-list order (the opponent's side first on the move's first pass) also runs the whole route. */
static void test_other_parity(const BeeRows *g, const EdMove *m)
{
    rr_bee_parity_set(1);
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(&g->data, m, &p), MOVE_PREVIEW_MODELED);
    CHECK(p.bee.present);
    CHECK_INT_EQ(p.bee.parity, 1);
    CHECK_INT_EQ(p.bee.hit_n, 5);
    CHECK_INT_EQ(p.bee.hit_tick[0], 52);
    CHECK_INT_EQ(p.bee.hit_tick[1], 63);
    CHECK_INT_EQ(p.bee.catch_tick, p.bee.hit_tick[4] + 1);
    CHECK(p.bee.slam_tick > p.bee.catch_tick && p.bee.fighter_end > p.bee.slam_tick);
    CHECK_INT_EQ(p.bee.vital, vital_floor(g, &p.bee));
    move_preview_free(&p);
}

static void test_scenario_scope(const BeeRows *g)
{
    RrRunOpts o = {0};
    o.preview = true;
    o.preview_fresh_entry = true;
    o.has_facing = true;
    o.facing = 1;
    CHECK(rr_bee_scenario(&o, &g->data, "sp_killerbee"));
    o.facing = 0;
    CHECK(rr_bee_scenario(&o, &g->data, "sp_killerbee"));
    o.facing = 1;
    /* another move, no move */
    CHECK(!rr_bee_scenario(&o, &g->data, "sp_atck"));
    CHECK(!rr_bee_scenario(&o, &g->data, NULL));
    /* airborne, unknown facing, not a preview, not a fresh round-opening entry */
    o.airborne = 1;
    CHECK(!rr_bee_scenario(&o, &g->data, "sp_killerbee"));
    o.airborne = 0;
    o.has_facing = false;
    CHECK(!rr_bee_scenario(&o, &g->data, "sp_killerbee"));
    o.has_facing = true;
    o.preview = false;
    CHECK(!rr_bee_scenario(&o, &g->data, "sp_killerbee"));
    o.preview = true;
    o.preview_fresh_entry = false;
    CHECK(!rr_bee_scenario(&o, &g->data, "sp_killerbee"));
    o.preview_fresh_entry = true;
    /* the corner scenario, an assist, a throw opponent */
    o.preview_corner_whiff = true;
    CHECK(!rr_bee_scenario(&o, &g->data, "sp_killerbee"));
    o.preview_corner_whiff = false;
    o.assist_init = "pl24_sp_assist";
    CHECK(!rr_bee_scenario(&o, &g->data, "sp_killerbee"));
    o.assist_init = NULL;
    o.preview_throw_opponent = &g->data;
    CHECK(!rr_bee_scenario(&o, &g->data, "sp_killerbee"));
    o.preview_throw_opponent = NULL;
    /* another character */
    FdPlDatCharData other = g->data;
    other.char_id = 0x25;
    CHECK(!rr_bee_scenario(&o, &other, "sp_killerbee"));
    CHECK(!rr_bee_scenario(&o, NULL, "sp_killerbee"));
}

/* Built from another character's data the row stays unmodeled, and no other Cammy row carries the facts. */
static void test_row_scope(const BeeRows *g, const EdMove *m)
{
    FdPlDatCharData other = g->data;
    other.char_id = 0x25;
    MovePreview p = {0};
    CHECK(build_row(&other, m, &p) != MOVE_PREVIEW_MODELED);
    CHECK(!p.bee.present);
    move_preview_free(&p);
    int others = 0;
    for (size_t i = 0; i < g->moves.n && others < 6; i++) {
        const EdMove *o = &g->moves.v[i];
        if (o == m) continue;
        MovePreview q = {0};
        if (build_row(&g->data, o, &q) == MOVE_PREVIEW_MODELED) {
            CHECK(!q.bee.present);
            others++;
        }
        move_preview_free(&q);
    }
    CHECK(others > 0);
}

void suite_preview_bee(void)
{
    if (!test_disc()) return;
    BeeRows g;
    if (!rows_open(&g)) return;
    const EdMove *m = bee_row(&g);
    CHECK(m != NULL);
    if (m) {
        test_row(&g, m);
        test_measured_pass(&g, m);
        test_other_parity(&g, m);
        test_scenario_scope(&g);
        test_row_scope(&g, m);
    }
    rows_close(&g);
}
