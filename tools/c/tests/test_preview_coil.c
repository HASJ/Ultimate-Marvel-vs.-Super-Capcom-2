/* Omega Red's Carbonadium Coil capture scenario (move_preview_coil.c,
 * routine_run_coil.c): the live head strikes Ryu at the round-opening
 * separation (pl_data_tbl.c:150-152), captures him (shl30_01_hit), drains
 * on the scenario's presses (coil_hold, s_pl30.c:1259/1473) and releases
 * him on the hold's timeout (shl30_01.c:755-798). The whiff rows of the
 * same entries stay as test_preview_fresh_main.c pins them. */
#include "move_preview.h"
#include "editor_data.h"
#include "calc_core.h"
#include "engine_values.h"
#include "routine_run_coil.h"
#include "routine_run_coil_jump.h"
#include "char_props.h"
#include "src_stage.h"
#include "test.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK_FLT_NEAR(a, b, eps) CHECK(fabsf((a) - (b)) <= (eps))

void suite_preview_coil(void);

typedef struct {
    CharSourceData cd;
    McCatalog *cat;
    EdMoves moves;
    FdPlDatCharData data;
    bool ok;
} CoilChar;

static bool coil_char_load(int id, CoilChar *c)
{
    memset(c, 0, sizeof *c);
    char *err = NULL;
    bool loaded = c_data_load_character(test_root(), id, &c->cd, &err);
    CHECK(loaded); free(err); err = NULL;
    if (!loaded) return false;
    char *od = move_catalog_override_dir(test_root());
    c->cat = move_catalog_build_catalog(test_root(), id, NULL, true, NULL, od, &err);
    free(od); CHECK(c->cat != NULL); free(err); err = NULL;
    if (!c->cat) { c_data_free(&c->cd); return false; }
    bool built = editor_data_build_editor_moves(test_root(), id, &c->cd, c->cat, NULL, NULL, &c->moves, &err);
    CHECK(built); free(err);
    frame_data_from_char_data(id, &c->cd, &c->data);
    c->ok = built;
    return built;
}

static void coil_char_free(CoilChar *c)
{
    frame_data_free(&c->data);
    editor_data_moves_free(&c->moves);
    if (c->cat) move_catalog_catalog_free(c->cat);
    c_data_free(&c->cd);
}

static const EdMove *coil_row(const CoilChar *c, const char *category, const char *label)
{
    const EdMove *hit = NULL;
    int found = 0;
    for (size_t i = 0; i < c->moves.n; i++)
        if (!strcmp(c->moves.v[i].category, category) && !strcmp(c->moves.v[i].label, label)) { hit = &c->moves.v[i]; found++; }
    CHECK_INT_EQ(found, 1);
    return found == 1 ? hit : NULL;
}

/* Builds the capture of one row; the trace is valid on MODELED only. */
static MovePreviewStatus coil_build(CoilChar *c, const EdMove *row, RrCoilScenario sc, MovePreview *p,
                                    RrCoilTrace *tr, char **reason)
{
    memset(tr, 0, sizeof *tr);
    sc.trace = tr;
    *reason = NULL;
    return move_preview_build_coil(test_root(), test_root(), &c->data, row, &sc, p, reason);
}

typedef struct {
    const char *label;
    int jump, jump_at;
    int punch_at, kick_at;
    int ticks, spans;
    int group, first_anim, last_anim, last_first; /* the recovery animation and its first tick */
    int contact, capture, drain, release;
    int hp_events, meter_events;
    int64_t omega_gauge, victim_damage, victim_red_loss, victim_gauge;
} CoilCase;

static void check_case(CoilChar *c, const CoilCase *k)
{
    const EdMove *row = coil_row(c, "Specials", k->label);
    if (!row) return;
    RrCoilScenario sc = rr_coil_scenario_default();
    sc.victim_jump = k->jump;
    sc.victim_jump_at = k->jump_at;
    sc.punch_at = k->punch_at;
    sc.kick_at = k->kick_at;
    MovePreview p = {0};
    RrCoilTrace tr;
    char *reason = NULL;
    MovePreviewStatus st = coil_build(c, row, sc, &p, &tr, &reason);
    if (st != MOVE_PREVIEW_MODELED) fprintf(stderr, "coil %s: %s\n", k->label, reason ? reason : "unknown");
    CHECK_INT_EQ(st, MOVE_PREVIEW_MODELED);
    if (st == MOVE_PREVIEW_MODELED) {
        CHECK(p.coil_capture);
        CHECK(p.fresh_entry && !p.forward && !p.assist_attack);
        CHECK(p.neutral_jump == (strstr(k->label, "Kuuchuu") != NULL));
        CHECK_INT_EQ(p.total, k->ticks);
        CHECK_INT_EQ(p.spans.n, k->spans);
        if (p.spans.n) {
            CHECK_INT_EQ(p.spans.v[0].group, k->group);
            CHECK_INT_EQ(p.spans.v[0].anim, k->first_anim);
            CHECK_INT_EQ(p.spans.v[0].first_tick, 0);
            size_t first_last = p.spans.n;
            for (size_t i = 0; i < p.spans.n; i++)
                if (p.spans.v[i].anim == k->last_anim) { first_last = i; break; }
            CHECK(first_last < p.spans.n);
            if (first_last < p.spans.n) CHECK_INT_EQ(p.spans.v[first_last].first_tick, k->last_first);
            for (size_t i = first_last; i < p.spans.n; i++) CHECK_INT_EQ(p.spans.v[i].anim, k->last_anim);
        }
        CHECK(move_preview_at(&p, p.total - 1) != NULL);
        CHECK(!move_preview_at(&p, p.total));
        CHECK_INT_EQ(tr.contact_tick, k->contact);
        CHECK_INT_EQ(tr.capture_tick, k->capture);
        CHECK_INT_EQ(tr.drain_tick, k->drain);
        CHECK_INT_EQ(tr.throw_tick, -1);
        CHECK_INT_EQ(tr.release_tick, k->release);
        CHECK_INT_EQ(tr.release_type, 7); /* head_hold's timeout, shl30_01.c:794-797 */
        CHECK_INT_EQ(tr.damage, 4);
        CHECK_INT_EQ(tr.hit_stop, 12);
        CHECK_INT_EQ(tr.hp_events, k->hp_events);
        CHECK_INT_EQ(tr.meter_events, k->meter_events);
        CHECK_INT_EQ(tr.omega_vital, ENGINE_VITAL_MAX);
        CHECK_INT_EQ(tr.omega_red, ENGINE_VITAL_MAX);
        CHECK_INT_EQ(tr.omega_gauge, k->omega_gauge);
        CHECK_INT_EQ(ENGINE_VITAL_MAX - tr.victim_vital, k->victim_damage);
        CHECK_INT_EQ(ENGINE_VITAL_MAX - tr.victim_red, k->victim_red_loss);
        CHECK_INT_EQ(tr.victim_gauge, k->victim_gauge);
    }
    move_preview_free(&p);
    free(reason);
}

/* LP (ground) and HK (air) against standing Ryu, and HP (ground) and LK
 * (air) against vertically jumping Ryu (victim_jump = 1, victim_jump_at = 0)
 * at the round-opening separation: no input, the punch drain (victim HP 2,
 * red 1 per event) and the kick drain (victim meter 2, Omega 1 per event),
 * each pressed on the first coil_hold tick. */
static void test_coil_captures(CoilChar *c)
{
    static const CoilCase cases[] = {
        {"Carbonadium Coil (LP)", 0, 0, -1, -1, 106, 20, 21, 4, 5, 79, 30, 31, -1, 76, 0, 0, 13, 4, 3, 8},
        {"Carbonadium Coil (LP)", 0, 0, 0, -1, 134, 27, 21, 4, 5, 107, 30, 31, 46, 104, 7, 0, 13, 18, 10, 8},
        {"Carbonadium Coil (LP)", 0, 0, -1, 0, 134, 27, 21, 4, 5, 107, 30, 31, 46, 104, 0, 7, 20, 4, 3, 0},
        {"Carbonadium Coil (HP)", 1, 0, -1, -1, 115, 22, 21, 2, 3, 88, 34, 35, -1, 80, 0, 0, 13, 4, 3, 8},
        {"Carbonadium Coil (HP)", 1, 0, 0, -1, 143, 29, 21, 2, 3, 116, 34, 35, 50, 108, 7, 0, 13, 18, 10, 8},
        {"Carbonadium Coil (HP)", 1, 0, -1, 0, 143, 29, 21, 2, 3, 116, 34, 35, 50, 108, 0, 7, 20, 4, 3, 0},
        {"Kuuchuu Carbonadium Coil (LK)", 1, 0, -1, -1, 101, 21, 21, 24, 25, 90, 36, 37, -1, 82, 0, 0, 13, 4, 3, 8},
        {"Kuuchuu Carbonadium Coil (LK)", 1, 0, 0, -1, 129, 28, 21, 24, 25, 118, 36, 37, 52, 110, 7, 0, 13, 18, 10, 8},
        {"Kuuchuu Carbonadium Coil (LK)", 1, 0, -1, 0, 129, 28, 21, 24, 25, 118, 36, 37, 52, 110, 0, 7, 20, 4, 3, 0},
        {"Kuuchuu Carbonadium Coil (HK)", 0, 0, -1, -1, 89, 18, 21, 26, 27, 78, 26, 27, -1, 72, 0, 0, 13, 4, 3, 8},
        {"Kuuchuu Carbonadium Coil (HK)", 0, 0, 0, -1, 117, 25, 21, 26, 27, 106, 26, 27, 42, 100, 7, 0, 13, 18, 10, 8},
        {"Kuuchuu Carbonadium Coil (HK)", 0, 0, -1, 0, 117, 25, 21, 26, 27, 106, 26, 27, 42, 100, 0, 7, 20, 4, 3, 0},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) check_case(c, &cases[i]);
}

/* The five whiff rows of the same entries are untouched by the capture path. */
static void test_coil_whiff_rows_unchanged(CoilChar *c)
{
    static const struct { const char *category, *label; int ticks, spans; } rows[] = {
        {"Specials", "Carbonadium Coil (LP)", 97, 20},
        {"Specials", "Carbonadium Coil (HP)", 98, 20},
        {"Specials", "Kuuchuu Carbonadium Coil (LK)", 74, 17},
        {"Specials", "Kuuchuu Carbonadium Coil (HK)", 49, 11},
        {"Assists", "Carbonadium Coil", 97, 20},
    };
    for (size_t i = 0; i < sizeof rows / sizeof *rows; i++) {
        const EdMove *row = coil_row(c, rows[i].category, rows[i].label);
        if (!row) continue;
        MovePreview p = {0};
        char *reason = NULL;
        CHECK_INT_EQ(move_preview_build_editor_status(test_root(), test_root(), &c->data, row, &p, &reason), MOVE_PREVIEW_MODELED);
        CHECK(!p.coil_capture);
        CHECK_INT_EQ(p.total, rows[i].ticks);
        CHECK_INT_EQ(p.spans.n, rows[i].spans);
        CHECK(move_preview_coil_request == NULL);
        move_preview_free(&p);
        free(reason);
    }
}

/* Scope: other characters, Omega's other rows and values outside a fight
 * are refused, never run as a capture. */
static void test_coil_scope(CoilChar *c)
{
    const EdMove *lp = coil_row(c, "Specials", "Carbonadium Coil (LP)");
    if (!lp) return;
    MovePreview p = {0};
    RrCoilTrace tr;
    char *reason = NULL;
    /* Another character's data under the same row. */
    FdPlDatCharData other = c->data;
    other.char_id = 0x00;
    RrCoilScenario sc = rr_coil_scenario_default();
    sc.trace = &tr;
    CHECK_INT_EQ(move_preview_build_coil(test_root(), test_root(), &other, lp, &sc, &p, &reason), MOVE_PREVIEW_MISSING_RECIPE);
    CHECK(reason && strstr(reason, "outside Omega Red's coil rows"));
    CHECK(!p.coil_capture);
    free(reason); reason = NULL; move_preview_free(&p);
    /* Omega's first Specials row that is not a coil runs its own preview,
       which never consumes the scenario. */
    const EdMove *strike = NULL;
    for (size_t i = 0; i < c->moves.n && !strike; i++)
        if (!strcmp(c->moves.v[i].category, "Specials") && !strstr(c->moves.v[i].label, "Coil")) strike = &c->moves.v[i];
    CHECK(strike != NULL);
    if (strike) {
        MovePreviewStatus st = coil_build(c, strike, rr_coil_scenario_default(), &p, &tr, &reason);
        CHECK(st != MOVE_PREVIEW_MODELED);
        CHECK(!p.coil_capture);
        CHECK_INT_EQ(p.total, 0);
        free(reason); reason = NULL; move_preview_free(&p);
    }
    /* Values outside a fight's range. */
    static const struct { int64_t ov, orr, vv, vr, og, vg; int dx; const char *why; } bad[] = {
        {0, 144, 144, 144, 0, 0, 0, "outside a fight's range"},
        {201, 201, 144, 144, 0, 0, 0, "outside a fight's range"},
        {144, 144, 100, 99, 0, 0, 0, "outside a fight's range"},
        {144, 144, 144, 144, -1, 0, 0, "outside a fight's range"},
        {144, 144, 144, 144, 0, 145, 0, "outside a fight's range"},
        {144, 144, 144, 144, 0, 0, 401, "Ryu's distance is outside the scenario"},
        {144, 144, 144, 144, 0, 0, -1, "Ryu's distance is outside the scenario"},
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        RrCoilScenario b = rr_coil_scenario_default();
        b.omega_vital = bad[i].ov; b.omega_red = bad[i].orr;
        b.victim_vital = bad[i].vv; b.victim_red = bad[i].vr;
        b.omega_gauge = bad[i].og; b.victim_gauge = bad[i].vg;
        b.victim_dx = bad[i].dx;
        CHECK_INT_EQ(coil_build(c, lp, b, &p, &tr, &reason), MOVE_PREVIEW_INTERPRETER_FAILED);
        CHECK(reason && strstr(reason, bad[i].why));
        CHECK(!p.coil_capture);
        free(reason); reason = NULL; move_preview_free(&p);
    }
    CHECK(move_preview_coil_request == NULL);
}

/* The throw chain after the capture: coil_hold's stick-and-button press
 * (s_pl30.c:1259-1270, 1473-1484) starts coil_act (1295-1308), the head
 * swings Ryu along shl30_01_dat (shl30_01_chase_0 for a punch, enter_1 and
 * chase_1 for a kick), a second press in the path's last records slams him
 * (shl30_01_catch_set, catch_hold, coil_turn) and the head lets go
 * (catch_type 1; 16 from a partner). */
typedef struct {
    const char *category, *label;
    int punch_at, throw_at;
    unsigned lever;
    bool kick;
    int chain_at;
    unsigned chain_lever;
    bool chain_kick;
    int dx, jump, jump_at;
    int ticks, spans;
    int first_anim, throw_anim, throw_first, end_anim, end_first; /* coil_act_tbl / coil_end_tbl and their first ticks */
    int contact, capture, drain, throw_tick, slam, release, type;
    int64_t slam_damage, omega_gauge, victim_damage, victim_red_loss, victim_gauge;
} ThrowCase;

static void check_throw(CoilChar *c, const ThrowCase *k)
{
    const EdMove *row = coil_row(c, k->category, k->label);
    if (!row) return;
    RrCoilScenario sc = rr_coil_scenario_default();
    sc.punch_at = k->punch_at;
    sc.throw_at = k->throw_at;
    sc.throw_lever = (uint16_t)k->lever;
    sc.throw_kick = k->kick;
    sc.chain_at = k->chain_at;
    sc.chain_lever = (uint16_t)k->chain_lever;
    sc.chain_kick = k->chain_kick;
    sc.victim_dx = k->dx;
    sc.victim_jump = k->jump;
    sc.victim_jump_at = k->jump_at;
    MovePreview p = {0};
    RrCoilTrace tr;
    char *reason = NULL;
    MovePreviewStatus st = coil_build(c, row, sc, &p, &tr, &reason);
    if (st != MOVE_PREVIEW_MODELED)
        fprintf(stderr, "coil %s throw %d lever %x: %s\n", k->label, k->throw_at, k->lever, reason ? reason : "unknown");
    CHECK_INT_EQ(st, MOVE_PREVIEW_MODELED);
    if (st == MOVE_PREVIEW_MODELED) {
        CHECK(p.coil_capture);
        CHECK_INT_EQ(p.total, k->ticks);
        CHECK_INT_EQ(p.spans.n, k->spans);
        /* The animations in order: the coil, the throw (coil_act_tbl), the
           slam's second throw if any, and the end (coil_end_tbl) to the last
           tick. The move's last tick exists and nothing follows it: the head
           and its 14 links are freed (rr_coil_finish refuses a chain that
           outlives the move). */
        int throw_first = -1, end_first = -1;
        for (size_t i = 0; i < p.spans.n; i++) {
            CHECK_INT_EQ(p.spans.v[i].group, 21);
            if (throw_first < 0 && p.spans.v[i].anim == k->throw_anim) throw_first = p.spans.v[i].first_tick;
            if (end_first < 0 && p.spans.v[i].anim == k->end_anim) end_first = p.spans.v[i].first_tick;
        }
        if (p.spans.n) {
            CHECK_INT_EQ(p.spans.v[0].anim, k->first_anim);
            CHECK_INT_EQ(p.spans.v[p.spans.n - 1].anim, k->end_anim);
        }
        CHECK_INT_EQ(throw_first, k->throw_first);
        CHECK_INT_EQ(end_first, k->end_first);
        CHECK(move_preview_at(&p, p.total - 1) != NULL);
        CHECK(!move_preview_at(&p, p.total));
        CHECK_INT_EQ(tr.contact_tick, k->contact);
        CHECK_INT_EQ(tr.capture_tick, k->capture);
        CHECK_INT_EQ(tr.drain_tick, k->drain);
        CHECK_INT_EQ(tr.throw_tick, k->throw_tick);
        CHECK_INT_EQ(tr.slam_tick, k->slam);
        CHECK_INT_EQ(tr.release_tick, k->release);
        CHECK_INT_EQ(tr.release_type, k->type);
        CHECK_INT_EQ(tr.damage, 4);
        CHECK_INT_EQ(tr.hit_stop, 12);
        CHECK_INT_EQ(tr.slam_damage, k->slam_damage);
        CHECK_INT_EQ(tr.omega_vital, ENGINE_VITAL_MAX);
        CHECK_INT_EQ(tr.omega_gauge, k->omega_gauge);
        CHECK_INT_EQ(ENGINE_VITAL_MAX - tr.victim_vital, k->victim_damage);
        CHECK_INT_EQ(ENGINE_VITAL_MAX - tr.victim_red, k->victim_red_loss);
        CHECK_INT_EQ(tr.victim_gauge, k->victim_gauge);
    }
    move_preview_free(&p);
    free(reason);
}

#define LP "Carbonadium Coil (LP)"
#define HP "Carbonadium Coil (HP)"
#define LK "Kuuchuu Carbonadium Coil (LK)"
#define HK "Kuuchuu Carbonadium Coil (HK)"

static void test_coil_throws(CoilChar *c)
{
    static const ThrowCase cases[] = {
        /* punch throws, shl30_01_chase_0: the stick picks the path (coil_lever_tbl, s_pl30.c:1195) */
        {"Specials", LP, -1, 0, 0x0400, false, -1, 0, false, 0, 0, 0, 89, 17, 4, 12, 42, 13, 82, 30, 31, -1, 43, -1, 78, 1, 0, 13, 4, 3, 8},
        {"Specials", LP, -1, 0, 0x0800, false, -1, 0, false, 0, 0, 0, 89, 17, 4, 12, 42, 13, 82, 30, 31, -1, 43, -1, 78, 1, 0, 13, 4, 3, 8},
        {"Specials", LP, -1, 0, 0x1000, false, -1, 0, false, 0, 0, 0, 88, 17, 4, 14, 42, 15, 81, 30, 31, -1, 43, -1, 77, 1, 0, 13, 4, 3, 8},
        {"Specials", LP, -1, 0, 0x2000, false, -1, 0, false, 0, 0, 0, 90, 17, 4, 8, 42, 9, 83, 30, 31, -1, 43, -1, 79, 1, 0, 13, 4, 3, 8},
        {"Specials", LP, -1, 0, 0x1800, false, -1, 0, false, 0, 0, 0, 82, 16, 4, 18, 42, 19, 77, 30, 31, -1, 43, -1, 73, 1, 0, 13, 4, 3, 8},
        /* a later press, and a press after a punch drain has begun */
        {"Specials", LP, -1, 5, 0x0400, false, -1, 0, false, 0, 0, 0, 94, 19, 4, 12, 47, 13, 87, 30, 31, -1, 48, -1, 83, 1, 0, 13, 4, 3, 8},
        {"Specials", LP, 0, 20, 0x0400, false, -1, 0, false, 0, 0, 0, 108, 22, 4, 12, 62, 13, 101, 30, 31, 46, 63, -1, 97, 1, 0, 13, 10, 6, 8},
        /* kick throws, shl30_01_enter_1 and chase_1 */
        {"Specials", LP, -1, 0, 0x0400, true, -1, 0, false, 0, 0, 0, 92, 18, 4, 12, 42, 13, 85, 30, 31, -1, 43, -1, 81, 1, 0, 13, 4, 3, 8},
        {"Specials", LP, -1, 0, 0x2000, true, -1, 0, false, 0, 0, 0, 89, 17, 4, 8, 42, 9, 82, 30, 31, -1, 43, -1, 78, 1, 0, 13, 4, 3, 8},
        /* the slam: a second press while the down path's last records run
           (hold tick 30) brings Ryu to the ground, hurts him by
           pl30_at_coil_throw and throws him again by coil_turn */
        {"Specials", LP, -1, 0, 0x1000, false, 30, 0x0800, false, 0, 0, 0, 123, 25, 4, 14, 42, 13, 116, 30, 31, -1, 43, 76, 112, 1, 10, 21, 14, 10, 16},
        /* HP throws and slam against a vertically jumping Ryu (victim_jump = 1, victim_jump_at = 0) */
        {"Specials", HP, -1, 0, 0x0400, false, -1, 0, false, 0, 1, 0, 99, 19, 2, 12, 46, 13, 92, 34, 35, -1, 47, -1, 83, 1, 0, 13, 4, 3, 8},
        {"Specials", HP, -1, 0, 0x1000, false, -1, 0, false, 0, 1, 0, 98, 19, 2, 14, 46, 15, 91, 34, 35, -1, 47, -1, 82, 1, 0, 13, 4, 3, 8},
        {"Specials", HP, -1, 0, 0x0400, true, -1, 0, false, 0, 1, 0, 104, 19, 2, 12, 46, 13, 97, 34, 35, -1, 47, -1, 88, 1, 0, 13, 4, 3, 8},
        {"Specials", HP, -1, 0, 0x1000, false, 30, 0x0800, false, 0, 1, 0, 134, 27, 2, 14, 46, 13, 127, 34, 35, -1, 47, 81, 118, 1, 10, 21, 14, 10, 16},
        /* the air Coil's throws (jcoil_act, s_pl30.c:1503-1516): LK against jumping Ryu, HK against standing Ryu */
        {"Specials", LK, -1, 0, 0x0400, false, -1, 0, false, 0, 1, 0, 95, 19, 24, 34, 48, 35, 93, 36, 37, -1, 49, -1, 84, 1, 0, 13, 4, 3, 8},
        {"Specials", LK, -1, 0, 0x0400, true, -1, 0, false, 0, 1, 0, 100, 19, 24, 34, 48, 35, 98, 36, 37, -1, 49, -1, 89, 1, 0, 13, 4, 3, 8},
        {"Specials", HK, -1, 0, 0x0400, false, -1, 0, false, 0, 0, 0, 83, 16, 26, 34, 38, 35, 81, 26, 27, -1, 39, -1, 74, 1, 0, 13, 4, 3, 8},
        {"Specials", HK, -1, 0, 0x0400, true, -1, 0, false, 0, 0, 0, 87, 16, 26, 34, 38, 35, 85, 26, 27, -1, 39, -1, 78, 1, 0, 13, 4, 3, 8},
        /* the partner: coil_hold throws at once (team_type 8 -> coil_act(0)),
           and a partner's release is catch_type 16 (shl30_01.c:1131-1132) */
        {"Assists", "Carbonadium Coil", -1, -1, 0, false, -1, 0, false, 0, 0, 0, 88, 15, 4, 16, 42, 17, 81, 30, 31, -1, 43, -1, 77, 16, 0, 13, 4, 3, 8},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) check_throw(c, &cases[i]);
}

/* Guards of the throw chain: each press that the source ignores leaves
 * the plain result, and what has no model is refused. */
static void test_coil_throw_guards(CoilChar *c)
{
    /* A second press before the path's last records (hold tick 2) is not
       read by shl30_01_catch_set: the plain down throw, no slam. */
    static const ThrowCase early = {"Specials", LP, -1, 0, 0x1000, false, 2, 0x0800, false, 0, 0, 0,
                                    88, 17, 4, 14, 42, 15, 81, 30, 31, -1, 43, -1, 77, 1, 0, 13, 4, 3, 8};
    check_throw(c, &early);
    const EdMove *lp = coil_row(c, "Specials", LP), *hp = coil_row(c, "Specials", HP);
    const EdMove *lk = coil_row(c, "Specials", LK);
    const EdMove *as = coil_row(c, "Assists", "Carbonadium Coil");
    if (!lp || !hp || !lk || !as) return;
    MovePreview p = {0};
    RrCoilTrace tr;
    char *reason = NULL;
    /* A throw press with no stick is a drain press, not a throw
       (coil_hold needs KEY_LEVER): no throw tick, the hold's timeout. */
    RrCoilScenario sc = rr_coil_scenario_default();
    sc.throw_at = 0; sc.throw_lever = 0;
    CHECK_INT_EQ(coil_build(c, lp, sc, &p, &tr, &reason), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(tr.throw_tick, -1);
    CHECK_INT_EQ(tr.slam_tick, -1);
    CHECK_INT_EQ(tr.release_type, 7);
    CHECK_INT_EQ(tr.drain_tick, 46);
    free(reason); reason = NULL; move_preview_free(&p);
    /* The partner reads no input: a scripted throw changes nothing. */
    sc = rr_coil_scenario_default();
    sc.throw_at = 3; sc.throw_lever = 0x2000;
    CHECK_INT_EQ(coil_build(c, as, sc, &p, &tr, &reason), MOVE_PREVIEW_MODELED);
    CHECK_INT_EQ(p.total, 88);
    CHECK_INT_EQ(tr.throw_tick, 43);
    CHECK_INT_EQ(tr.release_tick, 77);
    CHECK_INT_EQ(tr.release_type, 16);
    free(reason); reason = NULL; move_preview_free(&p);
    /* HP and LK pass over a standing Ryu at the round-opening separation:
       no capture is invented for them. */
    const EdMove *miss[] = {hp, lk};
    for (size_t i = 0; i < 2; i++) {
        CHECK_INT_EQ(coil_build(c, miss[i], rr_coil_scenario_default(), &p, &tr, &reason), MOVE_PREVIEW_INTERPRETER_FAILED);
        CHECK(reason && strstr(reason, "the head never reached Ryu"));
        CHECK(!p.coil_capture);
        CHECK_INT_EQ(p.total, 0);
        free(reason); reason = NULL; move_preview_free(&p);
    }
    /* Invalid jump scenario inputs are refused cleanly. */
    static const struct { int jump, at, dx; const char *why; } bad[] = {
        {-1, 0, 0, "Ryu's jump kind is outside the scenario"},
        {2, 0, 0, "Ryu's jump kind is outside the scenario"},
        {0, 4, 0, "Ryu's jump start tick requires a jump"},
        {1, -1, 0, "Ryu's jump start tick is outside the scenario"},
        {1, 601, 0, "Ryu's jump start tick is outside the scenario"},
        {1, 0, 100, "a jumping Ryu starts at the round-opening X"},
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        sc = rr_coil_scenario_default();
        sc.victim_jump = bad[i].jump;
        sc.victim_jump_at = bad[i].at;
        sc.victim_dx = bad[i].dx;
        CHECK_INT_EQ(coil_build(c, hp, sc, &p, &tr, &reason), MOVE_PREVIEW_INTERPRETER_FAILED);
        CHECK(reason && strstr(reason, bad[i].why));
        CHECK(!p.coil_capture);
        free(reason); reason = NULL; move_preview_free(&p);
    }
    CHECK(move_preview_coil_request == NULL);
}

/* Connecting windows for HP and air LK against vertically jumping Ryu:
 * HP connects for victim_jump_at 0..37 (0..18 on the outgoing head, 19..37
 * rising into the extended/retracting head) and misses at 38+.
 * Air LK connects for victim_jump_at 0..40 (0..9 falling onto the held head,
 * 10..19 meeting the outgoing head, 20..40 rising into the head) and misses
 * at 41+. */
static void test_coil_jump_windows(CoilChar *c)
{
    static const struct { const char *label; int at; bool hit; int ticks, spans, contact, capture, release; } checks[] = {
        {HP, 0, true, 115, 22, 34, 35, 80},
        {HP, 18, true, 115, 22, 34, 35, 80},
        {HP, 19, true, 118, 23, 37, 38, 83},
        {HP, 37, true, 141, 28, 59, 60, 105},
        {HP, 38, false, 0, 0, -1, -1, -1},
        {HP, 100, false, 0, 0, -1, -1, -1},
        {LK, 0, true, 101, 21, 36, 37, 82},
        {LK, 10, true, 85, 17, 24, 25, 70},
        {LK, 19, true, 85, 17, 24, 25, 70},
        {LK, 40, true, 111, 24, 45, 46, 91},
        {LK, 41, false, 0, 0, -1, -1, -1},
        {LK, 100, false, 0, 0, -1, -1, -1},
    };
    for (size_t i = 0; i < sizeof checks / sizeof *checks; i++) {
        const EdMove *row = coil_row(c, "Specials", checks[i].label);
        if (!row) continue;
        RrCoilScenario sc = rr_coil_scenario_default();
        sc.victim_jump = 1;
        sc.victim_jump_at = checks[i].at;
        MovePreview p = {0};
        RrCoilTrace tr;
        char *reason = NULL;
        MovePreviewStatus st = coil_build(c, row, sc, &p, &tr, &reason);
        if (checks[i].hit) {
            if (st != MOVE_PREVIEW_MODELED)
                fprintf(stderr, "coil %s jump_at=%d: %s\n", checks[i].label, checks[i].at, reason ? reason : "unknown");
            CHECK_INT_EQ(st, MOVE_PREVIEW_MODELED);
            if (st == MOVE_PREVIEW_MODELED) {
                CHECK(p.coil_capture);
                CHECK_INT_EQ(p.total, checks[i].ticks);
                CHECK_INT_EQ(p.spans.n, checks[i].spans);
                CHECK_INT_EQ(tr.contact_tick, checks[i].contact);
                CHECK_INT_EQ(tr.capture_tick, checks[i].capture);
                CHECK_INT_EQ(tr.release_tick, checks[i].release);
                CHECK_INT_EQ(tr.release_type, 7);
            }
        } else {
            CHECK_INT_EQ(st, MOVE_PREVIEW_INTERPRETER_FAILED);
            CHECK(reason && strstr(reason, "the head never reached Ryu"));
            CHECK(!p.coil_capture);
            CHECK_INT_EQ(p.total, 0);
        }
        move_preview_free(&p);
        free(reason);
    }
    CHECK(move_preview_coil_request == NULL);
}

/* The air Coil at 100 and 200 dots: the chain is short when it takes Ryu,
 * and shl30_01_head_wind winds it in by a do statement whose condition
 * counts (--cnt). With one part the wind must still reach that part
 * (shl30_01.c:670-715) before shl30_01_follow walks back to the head. */
static void test_coil_short_chain(CoilChar *c)
{
    static const struct { int dx, ticks, spans, contact, capture, release, end_first; } rows[] = {
        {100, 74, 14, 17, 18, 63, 63},
        {200, 83, 17, 22, 23, 68, 72},
    };
    const EdMove *hk = coil_row(c, "Specials", HK);
    if (!hk) return;
    for (size_t i = 0; i < sizeof rows / sizeof *rows; i++) {
        RrCoilScenario sc = rr_coil_scenario_default();
        sc.victim_dx = rows[i].dx;
        MovePreview p = {0};
        RrCoilTrace tr;
        char *reason = NULL;
        MovePreviewStatus st = coil_build(c, hk, sc, &p, &tr, &reason);
        if (st != MOVE_PREVIEW_MODELED) fprintf(stderr, "coil HK at %d: %s\n", rows[i].dx, reason ? reason : "unknown");
        CHECK_INT_EQ(st, MOVE_PREVIEW_MODELED);
        if (st == MOVE_PREVIEW_MODELED) {
            CHECK_INT_EQ(p.total, rows[i].ticks);
            CHECK_INT_EQ(p.spans.n, rows[i].spans);
            CHECK_INT_EQ(tr.contact_tick, rows[i].contact);
            CHECK_INT_EQ(tr.capture_tick, rows[i].capture);
            CHECK_INT_EQ(tr.throw_tick, -1);
            CHECK_INT_EQ(tr.release_tick, rows[i].release);
            CHECK_INT_EQ(tr.release_type, 7);
            int end_first = -1;
            for (size_t s = 0; s < p.spans.n && end_first < 0; s++)
                if (p.spans.v[s].anim == 27) end_first = p.spans.v[s].first_tick;
            CHECK_INT_EQ(end_first, rows[i].end_first);
        }
        move_preview_free(&p);
        free(reason);
    }
}

/* One drain run of the LP row: the scenario, the source root the amounts
 * are previewed from, and what the trace must hold. */
typedef struct {
    int punch_at, kick_at;
    int64_t omega_vital, omega_red, victim_vital, victim_red;
    bool no_ko;
    int hp_events, meter_events;
    int64_t want_omega_vital, want_omega_gauge, want_victim_vital, want_victim_gauge;
} DrainCase;

static void check_drain(CoilChar *c, const char *source_root, const DrainCase *k, const char *what)
{
    const EdMove *row = coil_row(c, "Specials", LP);
    if (!row) return;
    RrCoilScenario sc = rr_coil_scenario_default();
    RrCoilTrace tr;
    memset(&tr, 0, sizeof tr);
    sc.punch_at = k->punch_at;
    sc.kick_at = k->kick_at;
    sc.omega_vital = k->omega_vital; sc.omega_red = k->omega_red;
    sc.victim_vital = k->victim_vital; sc.victim_red = k->victim_red;
    sc.no_ko = k->no_ko;
    sc.trace = &tr;
    MovePreview p = {0};
    char *reason = NULL;
    MovePreviewStatus st = move_preview_build_coil(test_root(), source_root, &c->data, row, &sc, &p, &reason);
    if (st != MOVE_PREVIEW_MODELED) fprintf(stderr, "coil drain %s: %s\n", what, reason ? reason : "unknown");
    CHECK_INT_EQ(st, MOVE_PREVIEW_MODELED);
    if (st == MOVE_PREVIEW_MODELED) {
        /* The amounts change no timing: the default drain's 134 ticks and 27 spans. */
        CHECK_INT_EQ(p.total, 134);
        CHECK_INT_EQ(p.spans.n, 27);
        CHECK_INT_EQ(tr.drain_tick, 46);
        CHECK_INT_EQ(tr.release_tick, 104);
        CHECK_INT_EQ(tr.hp_events, k->hp_events);
        CHECK_INT_EQ(tr.meter_events, k->meter_events);
        CHECK_INT_EQ(tr.omega_vital, k->want_omega_vital);
        CHECK_INT_EQ(tr.omega_gauge, k->want_omega_gauge);
        CHECK_INT_EQ(tr.victim_vital, k->want_victim_vital);
        CHECK_INT_EQ(tr.victim_gauge, k->want_victim_gauge);
    }
    move_preview_free(&p);
    free(reason);
}

/* The editor's four drain controls (char_props coil:*, the amounts of
 * shl30_01_dm) staged in a mirror reach the run, and the saved source
 * still gives the default afterwards. The contact takes 4 (144 to 140)
 * and leaves the gauges at 13 and 8; seven drain events follow. */
static void test_coil_edited_drain(CoilChar *c)
{
    SrcStage stage = {0};
    SrcPatchErr e = {0};
    StrList written = {0};
    src_stage_set_temp_dir(test_tmp());
    bool opened = src_stage_open(&stage, test_root(), 0x30, &e);
    CHECK(opened);
    if (opened) {
        static const struct { const char *id; int v; } edits[] = {
            {"coil:health_gain", 4}, {"coil:health_loss", 5}, {"coil:meter_gain", 3}, {"coil:meter_loss", 1},
        };
        bool staged = true;
        for (size_t i = 0; i < sizeof edits / sizeof *edits; i++) {
            SrcOp op = SRC_OP("prop", edits[i].id);
            op.has_value = true;
            op.value = CHAR_PROPS_INT(edits[i].v);
            bool ok = src_stage_apply(&stage, &op, &written, &e);
            CHECK(ok);
            staged = staged && ok;
        }
        if (staged) {
            /* punch: Omega 100 of 144 recoverable gains 7 x 4; Ryu loses 7 x 5 */
            DrainCase punch = {0, -1, 100, 144, 144, 144, false, 7, 0, 128, 13, 140 - 7 * 5, 8};
            check_drain(c, stage.mirror, &punch, "edited punch");
            /* kick: Omega's gauge gains 7 x 3; Ryu's loses 7 x 1 */
            DrainCase kick = {-1, 0, 144, 144, 144, 144, false, 0, 7, 144, 13 + 7 * 3, 140, 8 - 7 * 1};
            check_drain(c, stage.mirror, &kick, "edited kick");
        }
        src_stage_close(&stage);
        /* the saved source: 1 gained and 2 lost a punch event */
        DrainCase saved = {0, -1, 100, 144, 144, 144, false, 7, 0, 107, 13, 126, 8};
        check_drain(c, test_root(), &saved, "saved punch");
    }
    strlist_free(&written);
    src_patch_err_free(&e);
    src_stage_set_temp_dir(NULL);
}

/* vital_add (pl_dmg.c) restores no more than the recoverable (red)
 * health: Omega at 140 of 142 stops at 142 though seven events give 7.
 * A drain that would take Ryu's last health leaves him 1 under no_ko. */
static void test_coil_drain_limits(CoilChar *c)
{
    DrainCase red = {0, -1, 140, 142, 144, 144, false, 7, 0, 142, 13, 126, 8};
    check_drain(c, test_root(), &red, "red recovery");
    DrainCase no_ko = {0, -1, 144, 144, 12, 12, true, 7, 0, 144, 13, 1, 8};
    check_drain(c, test_root(), &no_ko, "no KO");
}

/* Ryu's vertical jump alone (routine_run_coil_jump.c), the stick up on
 * frame 1 only. jump_spd_tbl[0..3] (src/chrmove.c:196) is 2432, -108, 0, 0:
 * spd.y 2432 * 2.142857 / 256 = 20.357141 and acc.y -108 * 2.142857 / 256
 * = -0.904018 (jump_spd_from, pl_sub.c:798-799). Char_Jump 0 opens with one
 * row of cg_type 1 and cg_ctr 4 (flat row 22): pl_act_set runs him twice on
 * frame 1 (pl_act.c:1307, pl_tag.c:196-199), so that row lasts frames 1 to
 * 3 on the ground (act_jump, pl_main.c:505-519) and frame 4 is the first in
 * the air. After n air frames y = n * spd + acc * n * (n - 1) / 2
 * (pl_jump_move, pl_sub.c:895-896), which first is not above the ground at
 * n = 47: frame 50 lands (pl_land_ck, pl_act.c:1043-1065). Char_Jump 3 is
 * one row of cg_ctr 6, so frame 55 is its last and frame 56 stands again
 * (act_land, pl_main.c:547-562). */
static void test_coil_victim_jump(void)
{
    CharSourceData cd = {0};
    char *err = NULL;
    bool loaded = c_data_load_character(test_root(), 0, &cd, &err);
    CHECK(loaded); free(err);
    if (!loaded) return;
    FdPlDatCharData ryu = {0};
    frame_data_from_char_data(0, &cd, &ryu);
    RrCoilJump j;
    const char *why = NULL;
    CHECK(rr_coil_jump_init(&j, &ryu, test_root(), &why));
    CHECK_FLT_NEAR(j.jump_spd, 20.357141f, 1e-5f);
    CHECK_FLT_NEAR(j.jump_acc, -0.904018f, 1e-6f);
    CHECK_INT_EQ(j.act, RR_CJ_STAND);
    CHECK_INT_EQ(j.cur, -1);
    static const struct { int frame, act, stance, row; float y; } want[] = {
        {1, RR_CJ_JUMP, RR_CJ_STANCE_STAND, 22, 0.0f},
        {3, RR_CJ_JUMP, RR_CJ_STANCE_STAND, 22, 0.0f},
        {4, RR_CJ_JUMP_AIR, RR_CJ_STANCE_AIR, 23, 20.357141f},
        {5, RR_CJ_JUMP_AIR, RR_CJ_STANCE_AIR, 23, 39.810265f},
        {10, RR_CJ_JUMP_AIR, RR_CJ_STANCE_AIR, 24, 123.515610f},
        {26, RR_CJ_JUMP_AIR, RR_CJ_STANCE_AIR, 26, 239.497757f},   /* the top: n = 23 */
        {27, RR_CJ_JUMP_AIR, RR_CJ_STANCE_AIR, 27, 239.062485f},
        {49, RR_CJ_JUMP_AIR, RR_CJ_STANCE_AIR, 29, 0.770088f},     /* n = 46; the row Char_Jump 0's END loops to */
        {50, RR_CJ_LAND, RR_CJ_STANCE_STAND, 51, 0.0f},
        {55, RR_CJ_LAND, RR_CJ_STANCE_STAND, 51, 0.0f},
        /* pl_act_set( N_STAND ) runs him twice too: the idle's first row
           (cg_ctr 3) is stepped once on frame 56 and ends with frame 57 */
        {56, RR_CJ_STAND, RR_CJ_STANCE_STAND, 0, 0.0f},
        {57, RR_CJ_STAND, RR_CJ_STANCE_STAND, 0, 0.0f},
        {58, RR_CJ_STAND, RR_CJ_STANCE_STAND, 1, 0.0f},
    };
    size_t k = 0;
    int air = 0;
    for (int f = 1; f <= 60; f++) {
        bool ok = rr_coil_jump_frame(&j, f == 1, &why);
        CHECK(ok);
        if (!ok) break;
        air += j.stance == RR_CJ_STANCE_AIR;
        if (k < sizeof want / sizeof *want && want[k].frame == f) {
            CHECK_INT_EQ(j.act, want[k].act);
            CHECK_INT_EQ(j.stance, want[k].stance);
            CHECK_INT_EQ(j.cur, want[k].row);
            CHECK_FLT_NEAR(j.y, want[k].y, 2e-3f);
            k++;
        }
    }
    CHECK_INT_EQ(k, sizeof want / sizeof *want);
    CHECK_INT_EQ(air, 46);         /* frames 4 to 49 */
    CHECK_INT_EQ(j.start, 1);
    CHECK_INT_EQ(j.land, 50);
    /* every jump row carries the one body record, the landing the idle's */
    for (int r = 22; r <= 29; r++) CHECK_INT_EQ(ryu.rows.v[r].box, 92);
    CHECK_INT_EQ(ryu.rows.v[51].box, 1);
    /* a model for Ryu only */
    FdPlDatCharData other = ryu;
    other.char_id = 0x30;
    CHECK(!rr_coil_jump_init(&j, &other, test_root(), &why));
    frame_data_free(&ryu);
    c_data_free(&cd);
}

void suite_preview_coil(void)
{
    if (!test_disc()) return;
    calc_root_set(test_root());
    test_coil_victim_jump();
    CoilChar omega;
    if (!coil_char_load(0x30, &omega)) return;
    test_coil_captures(&omega);
    test_coil_whiff_rows_unchanged(&omega);
    test_coil_scope(&omega);
    test_coil_throws(&omega);
    test_coil_throw_guards(&omega);
    test_coil_jump_windows(&omega);
    test_coil_short_chain(&omega);
    test_coil_edited_drain(&omega);
    test_coil_drain_limits(&omega);
    coil_char_free(&omega);
}
