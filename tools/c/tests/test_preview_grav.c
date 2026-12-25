/* Magneto's Hyper Grav (character 0x2c, sp_grav and its assist entry): the previewed capture through the real magnets
 * (src/shl2c_03.c), the tested level-0 miss alternate and the scope guards.
 *
 * The special row is previewed as the HK version (atck_level 1, src/pl_act.c:216-217; the magnets fly at 900,
 * src/shl2c_03.c:135) at round-opening separation, so the first magnet pass that overlaps Ryu captures him. The LK version
 * (level 0, 400) is the alternate: it must be evaluated as a miss, not assumed.
 *
 * Checked against the game on 2026-11-30 (ports/port/training/training_measure.c, job `sp_grav:* SPEC 63214+HK`, its far
 * pass with MVC2_MEASURE_TRACE): the move lasts 48 frames (mvf=48), Ryu's stun starts on the move's frame 47, he is
 * dragged for 66 frames from frame 49 and flies off from frame 115; the blocked pass lasts 70 frames (mvf=70), the
 * total of a run with no capture. The run below gives the same hit (47), capture (48), release (114) and totals. */
#include "move_preview.h"
#include "editor_data.h"
#include "calc_core.h"
#include "gen_build_timing.h"
#include "routine_run_grav.h"
#include "test.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void suite_preview_grav(void);

typedef struct {
    CharSourceData cd;
    McCatalog *cat;
    EdMoves moves;
    FdPlDatCharData data;
    bool ok;
} GravRows;

static bool rows_open(GravRows *g)
{
    char *err = NULL;
    memset(g, 0, sizeof *g);
    calc_root_set(test_root());
    bool loaded = c_data_load_character(test_root(), 0x2c, &g->cd, &err);
    CHECK(loaded);
    free(err);
    err = NULL;
    if (!loaded) return false;
    char *od = move_catalog_override_dir(test_root());
    g->cat = move_catalog_build_catalog(test_root(), 0x2c, NULL, true, NULL, od, &err);
    free(od);
    CHECK(g->cat != NULL);
    free(err);
    err = NULL;
    if (!g->cat) { c_data_free(&g->cd); return false; }
    bool built = editor_data_build_editor_moves(test_root(), 0x2c, &g->cd, g->cat, NULL, NULL, &g->moves, &err);
    CHECK(built);
    free(err);
    frame_data_from_char_data(0x2c, &g->cd, &g->data);
    g->ok = built;
    return built;
}

static void rows_close(GravRows *g)
{
    frame_data_free(&g->data);
    editor_data_moves_free(&g->moves);
    if (g->cat) move_catalog_catalog_free(g->cat);
    c_data_free(&g->cd);
}

static const EdMove *rows_find(const GravRows *g, const char *category, const char *label)
{
    for (size_t i = 0; i < g->moves.n; i++)
        if (!strcmp(g->moves.v[i].category, category) && !strcmp(g->moves.v[i].label, label)) return &g->moves.v[i];
    return NULL;
}

static bool close_to(float a, double b) { return fabs((double)a - b) < 0.01; }

/* The editor's own path: the row as the preview builds it. */
static MovePreviewStatus build_row(const FdPlDatCharData *data, const EdMove *m, MovePreview *p)
{
    char *reason = NULL;
    MovePreviewStatus st = move_preview_build_editor_status(test_root(), test_root(), data, m, p, &reason);
    free(reason);
    return st;
}

/* Level 0 (LK) of the special, bypassing the editor's level-1 scenario input: the options are the recipe's (facing 1,
 * special 1, act_st 21, routine_2 0) with the strength given. */
static bool build_special_at_level(const GravRows *g, const EdMove *m, int level, MovePreview *p)
{
    GenRunOpts o = gen_build_run_opts_default();
    o.level = (GenOptionalInt){true, level};
    o.facing = (GenOptionalInt){true, 1};
    o.sp_type = (GenOptionalInt){true, 1};
    o.act_st = (GenOptionalInt){true, 21};
    o.routine_2 = (GenOptionalInt){true, 0};
    o.preview = true;
    o.preview_fresh_entry = true;
    RrRoutineRun run = {0};
    bool ok = gen_build_routine_run_of(&g->data, m->row->states.v, m->row->states.n, m->row->routines, &o, &run);
    if (ok) ok = move_preview_from_run(&g->data, &run, 0, p);
    routine_run_result_free(&run);
    return ok;
}

static void check_flags_cleared_and_freed(const RrGravFacts *f, int32_t flags_clear, const int32_t end[4], const int32_t freed[4])
{
    CHECK_INT_EQ(f->flags_clear_tick, flags_clear);
    for (int k = 0; k < 4; k++) {
        CHECK_INT_EQ(f->end_tick[k], end[k]);
        CHECK_INT_EQ(f->free_tick[k], freed[k]);
        CHECK_INT_EQ(f->spawn_tick[k], 10);
    }
    CHECK(f->eye_ok);
}

static void test_special_capture(const GravRows *g)
{
    const EdMove *m = rows_find(g, "Specials", "Hyper Grav");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(&g->data, m, &p), MOVE_PREVIEW_MODELED);
    CHECK(p.fresh_entry && !p.assist_attack);
    /* The fighter's move ends the tick after the capture (grav_end: hold_flag set), so it is busy 48 ticks. */
    CHECK_INT_EQ(p.total, 48);
    CHECK_INT_EQ(p.spans.n, 25);
    if (!p.spans.n) {
        move_preview_free(&p);
        return;
    }
    CHECK_INT_EQ(p.spans.v[0].group, 21);
    CHECK_INT_EQ(p.spans.v[0].anim, 1);
    CHECK(move_preview_at(&p, p.total - 1) != NULL);
    CHECK(!move_preview_at(&p, p.total));
    const RrGravFacts *f = &p.grav;
    CHECK(f->present && !f->assist);
    CHECK_INT_EQ(f->level, 1); /* the scenario input: HK, src/pl_act.c:216-217 */
    CHECK_INT_EQ(f->fighter_end, 49);
    /* Registration: each magnet enters the hit list every fourth pass, magnet k starting at 26 + k. */
    static const int32_t n_reg[4] = {6, 6, 6, 5};
    for (int k = 0; k < 4; k++) {
        CHECK_INT_EQ(f->reg_n[k], n_reg[k]);
        for (int j = 0; j < f->reg_n[k] && j < RR_GRAV_REG_MAX; j++) CHECK_INT_EQ(f->reg_tick[k][j], 26 + k + 4 * j);
    }
    /* Every registered pass checks the contact; the 22nd (magnet 1 at tick 47) is the first overlap. */
    CHECK_INT_EQ(f->check_n, 22);
    for (int i = 0; i < f->check_n && i < RR_GRAV_CHECK_MAX; i++) {
        CHECK_INT_EQ(f->check[i].tick, 26 + i);
        CHECK_INT_EQ(f->check[i].magnet, i % 4);
        CHECK_INT_EQ(f->check[i].hit, i == 21);
        if (i < 21) CHECK(f->check[i].clearance > 0.0f);
    }
    CHECK(f->check[21].y_overlap && f->check[21].clearance < 0.0f);
    CHECK_INT_EQ(f->hit_tick, 47);
    CHECK_INT_EQ(f->hit_magnet, 1);
    CHECK_INT_EQ(f->capture_tick, 48);
    CHECK_INT_EQ(f->capture_magnet, 1);
    /* The hold re-aims every fifth pass, 13 times, and the opponent is dragged toward Magneto. */
    CHECK_INT_EQ(f->refresh_n, 13);
    for (int i = 0; i < f->refresh_n && i < RR_GRAV_REFRESH_MAX; i++) CHECK_INT_EQ(f->refresh_tick[i], 49 + 5 * i);
    CHECK_INT_EQ(f->release_tick, 114);
    CHECK(close_to(f->rival_x0, 213.3333));
    CHECK(f->rival_x1 < 0.0f && f->rival_x1 != f->rival_x0);
    static const int32_t end[4] = {48, 114, 49, 49}, freed[4] = {59, 125, 60, 60};
    check_flags_cleared_and_freed(f, 114, end, freed);
    CHECK_INT_EQ(f->last_tick, 125);
    move_preview_free(&p);
}

static void test_assist_capture(const GravRows *g)
{
    const EdMove *m = rows_find(g, "Assists", "Hyper Grav (H)");
    CHECK(m != NULL);
    if (!m) return;
    MovePreview p = {0};
    CHECK_INT_EQ(build_row(&g->data, m, &p), MOVE_PREVIEW_MODELED);
    CHECK(p.fresh_entry && p.assist_attack);
    CHECK_INT_EQ(p.total, 28);
    CHECK_INT_EQ(p.spans.n, 15);
    CHECK(move_preview_at(&p, p.total - 1) != NULL);
    CHECK(!move_preview_at(&p, p.total));
    const RrGravFacts *f = &p.grav;
    CHECK(f->present && f->assist);
    CHECK_INT_EQ(f->level, 1); /* the assist selection is level 1 */
    CHECK_INT_EQ(f->fighter_end, 29);
    /* The assist rival stands 80 dots on the far side of the point partner (Heal's geometry, accepted checkpoint): magnet
     * 0 misses at tick 26 and magnet 1 overlaps at tick 27, which captures at 28. Magnets 0 to 2 registered once; the
     * fourth magnet's registration (tick 29) was never reached because the capture ended the throw. */
    static const int32_t n_reg[4] = {1, 1, 1, 0};
    for (int k = 0; k < 4; k++) {
        CHECK_INT_EQ(f->reg_n[k], n_reg[k]);
        if (f->reg_n[k]) CHECK_INT_EQ(f->reg_tick[k][0], 26 + k);
    }
    CHECK_INT_EQ(f->check_n, 2);
    CHECK_INT_EQ(f->check[0].tick, 26);
    CHECK_INT_EQ(f->check[0].hit, 0);
    CHECK_INT_EQ(f->check[1].tick, 27);
    CHECK_INT_EQ(f->check[1].hit, 1);
    CHECK_INT_EQ(f->hit_tick, 27);
    CHECK_INT_EQ(f->hit_magnet, 1);
    CHECK_INT_EQ(f->capture_tick, 28);
    CHECK_INT_EQ(f->capture_magnet, 1);
    CHECK_INT_EQ(f->refresh_n, 13);
    for (int i = 0; i < f->refresh_n && i < RR_GRAV_REFRESH_MAX; i++) CHECK_INT_EQ(f->refresh_tick[i], 29 + 5 * i);
    CHECK_INT_EQ(f->release_tick, 94);
    CHECK(close_to(f->rival_x0, 80.0));
    CHECK(f->rival_x1 < f->rival_x0);
    static const int32_t end[4] = {28, 94, 29, 29}, freed[4] = {39, 105, 40, 40};
    check_flags_cleared_and_freed(f, 94, end, freed);
    move_preview_free(&p);
}

/* The level-0 (LK) alternate. At round-opening separation the 400 magnets never reach Ryu: the run evaluates every
 * registered pass and finds a miss, so the fighter stays busy until grav_end's own timer ends the move (70 ticks). */
static void test_level0_alternate(const GravRows *g)
{
    const EdMove *m = rows_find(g, "Specials", "Hyper Grav");
    CHECK(m != NULL);
    if (!m || !m->row) return;
    MovePreview p = {0};
    CHECK(build_special_at_level(g, m, 0, &p));
    CHECK_INT_EQ(p.total, 70); /* the fighter's busy total at level 0; level 1 is 48 */
    CHECK_INT_EQ(p.spans.n, 36);
    const RrGravFacts *f = &p.grav;
    CHECK(f->present && !f->assist);
    CHECK_INT_EQ(f->level, 0);
    CHECK_INT_EQ(f->fighter_end, 71);
    /* The miss is evaluated: all four magnets register eight times (every fourth pass from 26 + k) and each registered
     * pass is checked against Ryu's body boxes, 32 checks in all, none a contact. */
    for (int k = 0; k < 4; k++) {
        CHECK_INT_EQ(f->reg_n[k], 8);
        for (int j = 0; j < f->reg_n[k] && j < RR_GRAV_REG_MAX; j++) CHECK_INT_EQ(f->reg_tick[k][j], 26 + k + 4 * j);
    }
    CHECK_INT_EQ(f->check_n, 32);
    for (int i = 0; i < f->check_n && i < RR_GRAV_CHECK_MAX; i++) {
        CHECK_INT_EQ(f->check[i].tick, 26 + i);
        CHECK_INT_EQ(f->check[i].magnet, i % 4);
        CHECK_INT_EQ(f->check[i].hit, 0);
        CHECK(f->check[i].clearance > 0.0f);
    }
    CHECK_INT_EQ(f->hit_tick, -1);
    CHECK_INT_EQ(f->capture_tick, -1);
    CHECK_INT_EQ(f->release_tick, -1);
    CHECK_INT_EQ(f->refresh_n, 0);
    CHECK(close_to(f->rival_x1, f->rival_x0)); /* Ryu never moved */
    static const int32_t end[4] = {58, 58, 58, 58}, freed[4] = {69, 69, 69, 69};
    check_flags_cleared_and_freed(f, 58, end, freed);
    if (f->check_n != 32 || f->check_n > RR_GRAV_CHECK_MAX) { move_preview_free(&p); return; }
    /* The exact shortfall. dir_spd_move(work1) moves a magnet work1/60 dots per fly pass (400 -> 6.6667), and a magnet is
     * registered every fourth pass, so consecutive checks of one magnet are 4 * 400/60 = 26.6667 dots apart
     * (level 1: 4 * 900/60 = 60). Magnet 3's eight checks start at x = -133.3333 (tick 29) and the last is tick 57. */
    const RrGravCheck *first = &f->check[3], *last = &f->check[31];
    CHECK_INT_EQ(last->magnet, 3);
    CHECK_INT_EQ(last->tick, 57);
    CHECK(close_to(first->x_magnet, -133.3333));
    CHECK(close_to(last->x_magnet - first->x_magnet, 7.0 * 4.0 * 400.0 / 60.0));
    CHECK(close_to(last->x_magnet, 53.3333));
    /* Contact needs |dx| < the box sum. dx = 213.3333 - 53.3333 = 160.0000 and the nearest pair's width sum is
     * 71.6667 (Ryu's body box and the magnet's attack box, both x1.6666666), so the last magnet stops 88.3333 dots
     * short at its last check; the magnet ends on the next tick (end_tick 58) with no later check. */
    double dx = (double)f->rival_x0 - (double)last->x_magnet;
    CHECK(close_to((float)dx, 160.0));
    CHECK(close_to(last->clearance, 88.3333));
    CHECK(close_to((float)(dx - last->clearance), 71.6667));
    /* The nearest magnet in the rival's own height band (magnet 1, y 137.14) misses by 101.6667 at tick 55. */
    CHECK_INT_EQ(f->check[29].magnet, 1);
    CHECK(close_to(f->check[29].clearance, 101.6667));
    move_preview_free(&p);
}

/* The same level-1 run through the same options reproduces the editor's capture (the override is the only difference). */
static void test_level1_direct_equals_editor(const GravRows *g)
{
    const EdMove *m = rows_find(g, "Specials", "Hyper Grav");
    if (!m || !m->row) return;
    MovePreview a = {0}, b = {0};
    CHECK_INT_EQ(build_row(&g->data, m, &a), MOVE_PREVIEW_MODELED);
    CHECK(build_special_at_level(g, m, 1, &b));
    CHECK_INT_EQ(a.total, b.total);
    CHECK_INT_EQ(a.spans.n, b.spans.n);
    CHECK_INT_EQ(a.grav.capture_tick, b.grav.capture_tick);
    CHECK_INT_EQ(a.grav.release_tick, b.grav.release_tick);
    CHECK_INT_EQ(a.grav.check_n, b.grav.check_n);
    move_preview_free(&a);
    move_preview_free(&b);
}

/* The scope guards of the scenario: pure option tests. */
static void test_scenario_scope(const GravRows *g)
{
    RrRunOpts o = routine_run_opts_default();
    o.preview = true;
    o.preview_fresh_entry = true;
    o.airborne = 0;
    o.has_facing = true;
    o.facing = 1;
    o.has_sp_type = true;
    o.sp_type = 1;
    o.has_level = true;
    o.level = 1;
    CHECK(rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.level = 0;
    CHECK(rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.level = 1;
    o.facing = 0;
    CHECK(rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.facing = 1;
    /* strength outside LK/HK, no strength */
    o.level = 2;
    CHECK(!rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.level = -1;
    CHECK(!rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.level = 1;
    o.has_level = false;
    CHECK(!rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.has_level = true;
    /* another move, another special type, no special type */
    CHECK(!rr_grav_scenario(&o, &g->data, "sp_atck"));
    CHECK(!rr_grav_scenario(&o, &g->data, NULL));
    o.sp_type = 2;
    CHECK(!rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.sp_type = 1;
    o.has_sp_type = false;
    CHECK(!rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.has_sp_type = true;
    /* airborne, unknown facing, not a preview, not a fresh round-opening entry */
    o.airborne = 1;
    CHECK(!rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.airborne = 0;
    o.has_facing = false;
    CHECK(!rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.has_facing = true;
    o.preview = false;
    CHECK(!rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.preview = true;
    o.preview_fresh_entry = false;
    CHECK(!rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.preview_fresh_entry = true;
    /* another character */
    FdPlDatCharData other = g->data;
    other.char_id = 0x2d;
    CHECK(!rr_grav_scenario(&o, &other, "sp_grav"));
    CHECK(!rr_grav_scenario(&o, NULL, "sp_grav"));
    /* the assist entry: only the pl2c_sp_assist selection, personal 1, special 1, entry pl2c_sp_atck */
    o.assist_init = "pl2c_sp_assist";
    o.assist_personal = 1;
    o.assist_sp_type = 1;
    CHECK(rr_grav_scenario(&o, &g->data, "pl2c_sp_atck"));
    CHECK(!rr_grav_scenario(&o, &g->data, "sp_grav"));
    o.assist_personal = 0;
    CHECK(!rr_grav_scenario(&o, &g->data, "pl2c_sp_atck"));
    o.assist_personal = 1;
    o.assist_sp_type = 2;
    CHECK(!rr_grav_scenario(&o, &g->data, "pl2c_sp_atck"));
    o.assist_sp_type = 1;
    o.assist_init = "pl2c_sp_other";
    CHECK(!rr_grav_scenario(&o, &g->data, "pl2c_sp_atck"));
}

/* Rows built from another character's data, from a level the scenario does not support, or without the animation they
 * need stay unmodeled; no other Magneto row carries the facts. */
static void test_row_scope(const GravRows *g)
{
    const EdMove *sp = rows_find(g, "Specials", "Hyper Grav");
    const EdMove *as = rows_find(g, "Assists", "Hyper Grav (H)");
    CHECK(sp != NULL && as != NULL);
    if (!sp || !as || !sp->row) return;
    const EdMove *rows[2] = {sp, as};
    for (int i = 0; i < 2; i++) {
        FdPlDatCharData other = g->data;
        other.char_id = 0x2d;
        MovePreview p = {0};
        CHECK(build_row(&other, rows[i], &p) != MOVE_PREVIEW_MODELED);
        CHECK(!p.grav.present);
        move_preview_free(&p);
    }
    MovePreview p = {0};
    CHECK(!build_special_at_level(g, sp, 2, &p)); /* neither LK nor HK */
    CHECK(!p.grav.present);
    move_preview_free(&p);
    /* missing animation data: the move's own throw animation (group 21, anim 1) */
    FdPlDatCharData broken = g->data;
    frame_data_map_set(&broken.start, frame_data_ga_key(21, 1), -1);
    for (int i = 0; i < 2; i++) {
        MovePreview q = {0};
        CHECK(build_row(&broken, rows[i], &q) != MOVE_PREVIEW_MODELED);
        move_preview_free(&q);
    }
    /* no other Magneto row carries the Hyper Grav facts */
    int others = 0;
    for (size_t i = 0; i < g->moves.n && others < 6; i++) {
        const EdMove *m = &g->moves.v[i];
        if (m == sp || m == as) continue;
        MovePreview q = {0};
        if (build_row(&g->data, m, &q) == MOVE_PREVIEW_MODELED) {
            CHECK(!q.grav.present);
            others++;
        }
        move_preview_free(&q);
    }
    CHECK(others > 0);
}

void suite_preview_grav(void)
{
    if (!test_disc()) return;
    GravRows g;
    if (!rows_open(&g)) return;
    test_special_capture(&g);
    test_assist_capture(&g);
    test_level0_alternate(&g);
    test_level1_direct_equals_editor(&g);
    test_scenario_scope(&g);
    test_row_scope(&g);
    rows_close(&g);
}
