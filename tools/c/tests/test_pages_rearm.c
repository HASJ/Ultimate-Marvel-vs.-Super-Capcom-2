/* Rearm row and routine-run tests from tools/move_editor/test_rearm.py, as the suite pages_rearm.
 *
 * Ports the classes not in tests/test_rearm.c:
 *   - OtherHitsTests (1 test)
 *   - RunMotionTests (5 tests)
 *   - RunPushTests (3 tests)
 *   - RearmRowTests and RunAdvantageRowTests: test_reader_none_keeps_todays_numbers and
 *     test_reader_error_keeps_todays_numbers, as one case per class on one move each
 *
 * The rows of the MEASURED tables of RearmRowTests and RunAdvantageRowTests (test_rows_match_the_measured_advantage)
 * pin real page rows and are not ported: the suite pages_generated compares every generated file with the tracked
 * one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "frame_data.h"
#include "gen_build.h"
#include "gen_build_timing.h"
#include "gen_page.h"
#include "pages_shared.h"
#include "pyjson.h"
#include "rearm.h"
#include "routine_run.h"
#include "test.h"
#include "util.h"

void suite_pages_rearm(void);

/* ---- OtherHitsTests ---- */

static void test_other_hits(const FdI64Map *ref_damage)
{
    FdPlDatCharData d1;
    char *err = NULL;
    const HitData *first, *last;
    FdTiming timing;
    FdRow r0 = {48, 0, 0};
    FdAdvantage alone, both;
    const HitData *others[1];

    if (frame_data_load_char_binary(test_root(), 1, NULL, &d1, &err) != FD_OK) {
        free(err);
        CHECK(false);
        return;
    }
    first = frame_data_hit(&d1, 0x05);
    last = frame_data_hit(&d1, 0x19);
    CHECK(first != NULL && last != NULL);
    if (first && last) {
        char buf1[24], buf2[24];
        const char *t1 = frame_data_reaction_tag(first, buf1);
        const char *t2 = frame_data_reaction_tag(last, buf2);
        CHECK(t1 && !strcmp(t1, "Launch"));
        CHECK(!t2 || !t2[0]);
        memset(&timing, 0, sizeof timing);
        timing.has_startup = true;
        timing.startup = 5;
        timing.total = 48;
        timing.hit_tick = 13;
        timing.hit_row = 0;
        timing.chain_note = util_xstrdup("");
        timing.flash_cite = util_xstrdup("");
        VEC_PUSH(&timing.rows, r0);

        frame_data_compute_advantage(&timing, last, ref_damage, 13, true, 0, NULL, 0, NULL, true, &alone);
        others[0] = first;
        frame_data_compute_advantage(&timing, last, ref_damage, 13, true, 0, others, 1, NULL, true, &both);
        CHECK(strcmp(alone.on_hit, "Launch") != 0);
        CHECK_STR_EQ(both.on_hit, "Launch");
        CHECK_STR_EQ(both.on_block, alone.on_block);
        frame_data_timing_free(&timing);
    }
    frame_data_free(&d1);
}

/* ---- RunMotionTests ---- */

static void test_run_motion(void)
{
    RrMovedVec m = {0};

    VEC_PUSH(&m, ((RrMoved){12, calc_sym("speed")}));
    CHECK(rearm_run_moves(&m, 10, 20));
    m.n = 0;

    VEC_PUSH(&m, ((RrMoved){10, calc_sym("speed")}));
    CHECK(!rearm_run_moves(&m, 10, 20));
    m.n = 0;

    VEC_PUSH(&m, ((RrMoved){12, calc_sym("speed0")}));
    VEC_PUSH(&m, ((RrMoved){13, calc_sym("const")}));
    CHECK(!rearm_run_moves(&m, 10, 20));
    m.n = 0;

    VEC_PUSH(&m, ((RrMoved){21, calc_sym("set")}));
    CHECK(!rearm_run_moves(&m, 10, 20));
    m.n = 0;

    VEC_PUSH(&m, ((RrMoved){0, calc_sym("main")}));
    CHECK(rearm_run_moves(&m, 10, 20));
    VEC_FREE(&m);
}

/* ---- RunPushTests ---- */

static void test_run_push(void)
{
    RrHitRecVec hits = {0}, resets = {0};
    RrOptIntVec attrs = {0};

    /* test_back_pos_after_each_reset */
    VEC_PUSH(&hits, ((RrHitRec){29, {true, 1}}));
    VEC_PUSH(&hits, ((RrHitRec){40, {true, 2}}));
    VEC_PUSH(&resets, ((RrHitRec){1, {true, 1}}));
    VEC_PUSH(&resets, ((RrHitRec){40, {true, 2}}));
    VEC_PUSH(&resets, ((RrHitRec){127, {true, 0x83}}));
    VEC_PUSH(&attrs, ((RrOptInt){true, 0x10}));
    VEC_PUSH(&attrs, ((RrOptInt){true, 0x10}));
    VEC_PUSH(&attrs, ((RrOptInt){true, 0}));
    CHECK(rearm_run_pushes_by_place(&hits, &resets, &attrs));
    hits.n = resets.n = attrs.n = 0;

    /* test_cleared_attr_declines */
    VEC_PUSH(&hits, ((RrHitRec){16, {true, 0x31}}));
    VEC_PUSH(&hits, ((RrHitRec){20, {true, 0x32}}));
    VEC_PUSH(&resets, ((RrHitRec){1, {true, 0x31}}));
    VEC_PUSH(&resets, ((RrHitRec){20, {true, 0x32}}));
    VEC_PUSH(&resets, ((RrHitRec){28, {true, 0x33}}));
    VEC_PUSH(&attrs, ((RrOptInt){true, 0}));
    VEC_PUSH(&attrs, ((RrOptInt){true, 0}));
    VEC_PUSH(&attrs, ((RrOptInt){true, 0}));
    CHECK(!rearm_run_pushes_by_place(&hits, &resets, &attrs));
    hits.n = resets.n = attrs.n = 0;

    /* test_unknown_or_missing_declines */
    VEC_PUSH(&hits, ((RrHitRec){16, {true, 1}}));
    VEC_PUSH(&resets, ((RrHitRec){1, {true, 1}}));
    VEC_PUSH(&attrs, ((RrOptInt){false, 0}));
    CHECK(!rearm_run_pushes_by_place(&hits, &resets, &attrs));
    attrs.n = 0;
    CHECK(!rearm_run_pushes_by_place(&hits, &resets, &attrs));
    hits.v[0].tick = 0;
    VEC_PUSH(&attrs, ((RrOptInt){true, 0x10}));
    CHECK(!rearm_run_pushes_by_place(&hits, &resets, &attrs));

    VEC_FREE(&hits);
    VEC_FREE(&resets);
    VEC_FREE(&attrs);
}

/* ---- RearmRowTests and RunAdvantageRowTests: test_reader_none_keeps_todays_numbers and
 * test_reader_error_keeps_todays_numbers ----
 * The Python mocks the reader with return_value None or side_effect ValueError. Its callers catch the error and
 * give None (advantage, run_advantage) or False / () (normal_prm_clear, run_other_hits); the C readers return false
 * for both, so the None case and the error case of a reader are one override that returns false (or nothing). Each
 * check builds the page anew with the override set and the caches cleared before and after, and reads one row of
 * the class's BEFORE table: what the row computed at 3f59faf, before the rule. */

static bool mock_normal_rearm_none(int64_t char_id, int64_t nml_group, int64_t nml_no, int64_t lever, const char *root,
                                   bool prm_clears, RearmList *out)
{
    (void)char_id, (void)nml_group, (void)nml_no, (void)lever, (void)root, (void)prm_clears;
    memset(out, 0, sizeof *out);
    return false;
}

static bool mock_run_advantage_none(const FdPlDatCharData *data, const RrRoutineRun *run, const FdTiming *timing,
                                    RrOptInt atck_no, const FdI64Map *ref_damage, const ShotHit *shot, FdAdvantage *out)
{
    (void)data, (void)run, (void)timing, (void)atck_no, (void)ref_damage, (void)shot, (void)out;
    return false;
}

static RearmHitRows mock_run_other_hits_empty(const FdPlDatCharData *data, const RrRoutineRun *run,
                                              const FdTiming *timing, RrOptInt atck_no)
{
    (void)data, (void)run, (void)timing, (void)atck_no;
    return (RearmHitRows){0};
}

static bool mock_run_fighter_hits_error(const RrIntVec *active, const RrHitRecVec *resets, RrOptInt first_atck,
                                        RrHitRecVec *out)
{
    (void)active, (void)resets, (void)first_atck;
    *out = (RrHitRecVec){0};
    return false;
}

static void test_rearm_reader_none_or_error(void)
{
    /* normal_rearm gives None, or raises ValueError("edited data") */
    rearm_set_normal_rearm_override(mock_normal_rearm_none);
    pages_shared_check_fresh_row(0x00, "norm_5mk", "-15", "-20");
    rearm_set_normal_rearm_override(NULL);
}

static void test_run_advantage_reader_none_or_error(void)
{
    /* test_reader_none_keeps_todays_numbers: run_advantage gives None, run_other_hits () */
    rearm_set_run_advantage_override(mock_run_advantage_none);
    rearm_set_run_other_hits_override(mock_run_other_hits_empty);
    pages_shared_check_fresh_row(0x00, "sp_shinkuu_tatsu:*", "-100", "-101");
    rearm_set_run_advantage_override(NULL);
    rearm_set_run_other_hits_override(NULL);
    /* test_reader_error_keeps_todays_numbers: run_fighter_hits raises ValueError("edited data") */
    rearm_set_run_fighter_hits_override(mock_run_fighter_hits_error);
    pages_shared_check_fresh_row(0x00, "sp_shinkuu_tatsu:*", "-100", "-101");
    rearm_set_run_fighter_hits_override(NULL);
}

void suite_pages_rearm(void)
{
    const GenBuildOptions *opts;

    calc_root_set(test_root());
    gen_build_set_src_root(test_root());
    gen_build_set_routine_run(true);

    opts = pages_shared_options();
    if (opts) test_other_hits(opts->ref_damage);
    test_run_motion();
    test_run_push();
    test_rearm_reader_none_or_error();
    test_run_advantage_reader_none_or_error();
    pages_shared_clear_caches();
}
