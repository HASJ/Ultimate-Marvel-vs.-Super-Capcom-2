/* Spider-Man's hyper Maximum Spider (character 0x0c, sp_maximum, src/s_pl0c.c:1984-2493): the previewed connecting
 * route (routine_run_maximum.c), the UP-held miss alternate and the scope guards.
 *
 * The row is previewed with neutral input at round-opening positions against a standing Ryu: the homing dashes strike
 * him five times (hit data 69, 84, 79, 84, 93), the last sends him off the screen, and pl_stage_end_ck stands
 * Spider-Man up.
 *
 * Checked against the game on 2026-11-30 (ports/port/training/training_measure.c, job `sp_maximum:*`, its far pass
 * with MVC2_MEASURE_TRACE): the move starts on trace row 75 and he stands on row 278 (203 frames, 45 of them the
 * flash's freeze); the hits register on rows 173, 197, 217, 230 and 249. The run below gives the same frames and,
 * on the rows listed in GAME, the same positions of both fighters. */
#include "move_preview.h"
#include "editor_data.h"
#include "calc_core.h"
#include "engine_values.h"
#include "gen_build_timing.h"
#include "routine_run_maximum.h"
#include "test.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void suite_preview_maximum(void);

typedef struct {
    CharSourceData cd;
    McCatalog *cat;
    EdMoves moves;
    FdPlDatCharData data;
} MaxRows;

static bool rows_open(MaxRows *g)
{
    char *err = NULL;
    memset(g, 0, sizeof *g);
    calc_root_set(test_root());
    bool loaded = c_data_load_character(test_root(), 0x0c, &g->cd, &err);
    CHECK(loaded);
    free(err);
    err = NULL;
    if (!loaded) return false;
    char *od = move_catalog_override_dir(test_root());
    g->cat = move_catalog_build_catalog(test_root(), 0x0c, NULL, true, NULL, od, &err);
    free(od);
    CHECK(g->cat != NULL);
    free(err);
    err = NULL;
    if (!g->cat) { c_data_free(&g->cd); return false; }
    bool built = editor_data_build_editor_moves(test_root(), 0x0c, &g->cd, g->cat, NULL, NULL, &g->moves, &err);
    CHECK(built);
    free(err);
    frame_data_from_char_data(0x0c, &g->cd, &g->data);
    return built;
}

static void rows_close(MaxRows *g)
{
    frame_data_free(&g->data);
    editor_data_moves_free(&g->moves);
    if (g->cat) move_catalog_catalog_free(g->cat);
    c_data_free(&g->cd);
}

static const EdMove *rows_find(const MaxRows *g, const char *category, const char *label)
{
    for (size_t i = 0; i < g->moves.n; i++)
        if (!strcmp(g->moves.v[i].category, category) && !strcmp(g->moves.v[i].label, label)) return &g->moves.v[i];
    return NULL;
}

static MovePreviewStatus build_row(const FdPlDatCharData *data, const EdMove *m, MovePreview *p)
{
    char *reason = NULL;
    MovePreviewStatus st = move_preview_build_editor_status(test_root(), test_root(), data, m, p, &reason);
    if (reason) fprintf(stderr, "maximum: %s\n", reason);
    free(reason);
    return st;
}

static bool close_to(float a, double b) { return fabs((double)a - b) < 0.01; }

typedef struct { int tick; double fx, fy, rx, ry; } GameFrame;

/* Frames of the game's own run (see the header): the tick is the trace row minus 74 up to the flash and minus 119 after
 * it (45 frozen frames); positions are the trace's, which prints whole dots. */
static const GameFrame GAME[] = {
    {33, -285, 161, 213, 0},  /* row 107: the first wall */
    {54, 21, -7, 213, 0},     /* row 173: hit 1 */
    {72, 280, 51, 210, 314},  /* row 191: the edge work (dm00_05) pins him 40 inside the right edge */
    {73, 280, 51, 210, 331},  /* row 192 */
    {78, 263, 139, 210, 392}, /* row 197: hit 2 */
    {98, 162, 520, 245, 484}, /* row 217: hit 3 */
    {111, 280, 379, 245, 608}, /* row 230: hit 4 */
    {130, 187, 736, 277, 706}, /* row 249: hit 5, hit data 93 */
    {147, 187, 736, 309, 701}, /* row 266: the opponent leaves at 31.67 a frame */
    {158, 162, 848, 657, 548}, /* row 277: the last frame of the move */
};

static void check_connecting(const MovePreview *p, int parity)
{
    const RrMaximumFacts *f = &p->maximum;
    CHECK(p->fresh_entry && !p->corner_whiff && !p->assist_attack);
    /* 158 ticks of the move plus the flash's 45 frozen frames: the game's row 75 (start) to row 278 (standing). */
    CHECK_INT_EQ(p->total, 203);
    CHECK_INT_EQ(p->spans.n, 34);
    CHECK(move_preview_at(p, p->total - 1) != NULL);
    CHECK(!move_preview_at(p, p->total));
    CHECK(f->present);
    CHECK_INT_EQ(f->parity, parity);
    CHECK_INT_EQ(f->flash_tick, 45);
    static const int32_t tick[5] = {54, 78, 98, 111, 130}, atck[5] = {69, 84, 79, 84, 93}, stop[5] = {6, 4, 4, 4, 16};
    CHECK_INT_EQ(f->hit_n, 5);
    for (int i = 0; i < 5 && i < f->hit_n; i++) {
        CHECK_INT_EQ(f->hit_tick[i], tick[i]);
        CHECK_INT_EQ(f->hit_atck[i], atck[i]);
        CHECK_INT_EQ(f->hit_stop[i], stop[i]);
    }
    CHECK_INT_EQ(f->stop_ticks, 34);
    CHECK_INT_EQ(f->fly_tick, 130);
    /* The move does not end by its animation: pl_stage_end_ck stands him 12 frames after the last hit stop. */
    CHECK(f->end_by_stage_end);
    CHECK_INT_EQ(f->end_tick, 159);
    CHECK_INT_EQ(f->vital, ENGINE_VITAL_MAX - 53);
    CHECK_INT_EQ(f->track_n, 158);
    if (f->track_n != 158) return;
    /* The key state path: the group-22 poses of the rise, the dashes and the edges, in order. */
    static const int anims[34] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 10, 10, 17, 5, 5, 15, 11, 11, 12, 6, 6, 18, 10, 10,
                                  12, 6, 6, 18, 3, 3, 3};
    for (size_t i = 0; i < 34 && i < p->spans.n; i++) {
        CHECK_INT_EQ(p->spans.v[i].group, 22);
        CHECK_INT_EQ(p->spans.v[i].anim, anims[i]);
    }
    for (size_t i = 0; i < sizeof GAME / sizeof *GAME; i++) {
        int k = GAME[i].tick - 1;
        CHECK(fabs((double)f->fx[k] - GAME[i].fx) <= 0.5);
        CHECK(fabs((double)f->fy[k] - GAME[i].fy) <= 0.5);
        CHECK(fabs((double)f->rx[k] - GAME[i].rx) <= 0.5);
        CHECK(fabs((double)f->ry[k] - GAME[i].ry) <= 0.5);
    }
    /* The camera stands (x mode 1) until the last hit stop ends, then follows the opponent by halves: the game's
     * boxes shift 138 dots on row 265 (tick 146). */
    for (int t = 1; t <= 145; t++) CHECK(close_to(f->eye_x[t - 1], 0.0));
    CHECK(close_to(f->eye_x[145], 138.60));
    CHECK(close_to(f->eye_x[157], 625.50)); /* minus 445 is the 181 the game stands him at on row 278 */
    /* The opponent's shake in the first stop (trace rows 174-179: 212, 210, 212, 213, 212, 210). */
    static const double shake[6] = {211.67, 210.0, 211.67, 213.33, 211.67, 210.0};
    for (int i = 0; i < 6; i++) CHECK(close_to(f->rx[54 + i], shake[i]));
}

static void test_row(const MaxRows *g, const EdMove *m)
{
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(&g->data, m, &p), MOVE_PREVIEW_MODELED);
    check_connecting(&p, 0);
    int32_t idle0 = p.maximum.rrow[44];
    move_preview_free(&p);
    /* The other player order (odd game_timer0: the opponent's side is listed first). Same totals, spans, hits and
     * positions; only the opponent's idle animation is one step ahead from the flash to the first hit. */
    rr_maximum_parity = 1;
    CHECK_INT_EQ(build_row(&g->data, m, &p), MOVE_PREVIEW_MODELED);
    rr_maximum_parity = 0;
    check_connecting(&p, 1);
    CHECK(p.maximum.rrow[44] != idle0);
    move_preview_free(&p);
}

/* The alternate, never the row: UP held after activation steers the first dash over the opponent at the stage end. */
static void test_up_alternate(const MaxRows *g, const EdMove *m)
{
    MovePreview p = {0};
    rr_maximum_up_alternate = true;
    CHECK_INT_EQ(build_row(&g->data, m, &p), MOVE_PREVIEW_MODELED);
    rr_maximum_up_alternate = false;
    CHECK(!p.maximum.present && p.corner_whiff && p.fresh_entry);
    CHECK_INT_EQ(p.total, 185);
    CHECK_INT_EQ(p.spans.n, 36);
    move_preview_free(&p);
}

/* Outside the scope the model refuses; it never falls back to a whiff. */
static void test_scope(MaxRows *g, const EdMove *m)
{
    MovePreview p = {0};
    HitData save = g->data.hit_data.v[93];
    /* A last hit that would knock the opponent out. */
    g->data.hit_data.v[93].damage = 200;
    CHECK(build_row(&g->data, m, &p) != MOVE_PREVIEW_MODELED);
    move_preview_free(&p);
    /* A last hit that is not the knock-away. */
    g->data.hit_data.v[93] = save;
    g->data.hit_data.v[93].damage_type = 0x21;
    CHECK(build_row(&g->data, m, &p) != MOVE_PREVIEW_MODELED);
    move_preview_free(&p);
    g->data.hit_data.v[93] = save;
    /* Dashes with no attack box never hit: the first dash passes through him and the bodies would push apart, which
     * the model refuses (it never turns a miss into a result). */
    size_t n = g->data.frame_boxes.n;
    FrameBox *copy = malloc(n * sizeof *copy);
    if (!copy) return;
    memcpy(copy, g->data.frame_boxes.v, n * sizeof *copy);
    for (size_t i = 0; i < n; i++) g->data.frame_boxes.v[i].atck_box = g->data.frame_boxes.v[i].atck_box2 = 0;
    CHECK(build_row(&g->data, m, &p) != MOVE_PREVIEW_MODELED);
    move_preview_free(&p);
    memcpy(g->data.frame_boxes.v, copy, n * sizeof *copy);
    free(copy);
    /* The model is only this row's: Spider-Man's other hyper does not get it. */
    const EdMove *other = rows_find(g, "Hypers", "Crawler Assault");
    CHECK(other != NULL);
    if (other) {
        build_row(&g->data, other, &p);
        CHECK(!p.maximum.present);
        move_preview_free(&p);
    }
}

void suite_preview_maximum(void)
{
    MaxRows g;
    if (!rows_open(&g)) return;
    const EdMove *m = rows_find(&g, "Hypers", "Maximum Spider");
    CHECK(m != NULL);
    if (m) {
        test_row(&g, m);
        test_up_alternate(&g, m);
        test_scope(&g, m);
    }
    rows_close(&g);
}
