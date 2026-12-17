/* Tests of rearm (lib/rearm.c and lib/rearm_hit.c).
 *
 * They port the cases of tools/move_editor/test_rearm.py that need only the reader, normal_prm_clear and last_hit:
 * ReaderSyntheticTests, PrmClearTests, SourceReaderTests and LastHitTests, with the Python's values. The mock of
 * normal_rearm in test_a_clear_before_the_step_keeps_the_gain is rearm_prm_clear_of on what rearms_in gives, the mock of
 * _jatk_defines is rearm_set_no_jatk. The other classes test what this part does not port: compute_advantage alone
 * (OtherHitsTests, frame_data's) and the page rows and the routine run (RearmRowTests, RunHitsTests, RunMotionTests,
 * RunPushTests, RunAdvantageRowTests). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "code_timing.h"
#include "csrc.h"
#include "fixtures/src_pin.h"
#include "rearm.h"
#include "test.h"
#include "util.h"

void suite_rearm(void);

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

#define SET "static void a_set( PLAYER_WORK *pl_w )\n{\n\tpl_w->atck_no = 1 ;\n}\n\n"
#define ATCK_HEAD "static void a_atck( PLAYER_WORK *pl_w )\n{\n"
#define MOVE "\tif( pl_char_move( pl_w ) < 0 ){\n\t\tpl_stand_ret( pl_w ) ;\n\t\treturn ;\n\t}\n"
#define ATCK(body) SET ATCK_HEAD body "}\n"

/* _read: rearms_in on the text, STAND_HP (7, 2, 0). False for None. */
static bool read_src(const char *src, bool prm_clears, RearmList *out)
{
    StrMap funcs = csrc_parse_functions(src);
    bool ok;
    rearm_log_clear();
    ok = rearm_rearms_in(&funcs, NULL, NULL, "a_set", "a_atck", 7, 2, 0, prm_clears, out);
    code_timing_reader_caches_clear();
    csrc_funcs_free(&funcs);
    return ok;
}

static CGFrame frame(int64_t ctr, int64_t ftype, int64_t flag1)
{
    CGFrame f;
    memset(&f, 0, sizeof f);
    f.ctr = ctr;
    f.ftype = ftype;
    f.flag1 = flag1;
    return f;
}

/* ---- ReaderSyntheticTests ---- */

static void test_mark_after_the_step(void)
{
    RearmList r;
    bool ok = read_src(ATCK(MOVE "\tif( pl_w->cg_type ){\n\t\tpl_w->cg_type = 0 ;\n\t\tpl_w->atck_no = 2 ;\n"
                                 "\t\tHIT_RESET( pl_w ) ;\n\t}\n"),
                       false, &r);
    CHECK(ok);
    if (!ok) return;
    CHECK_INT_EQ(r.n, 1);
    if (r.n == 1) {
        CHECK_STR_EQ(rearm_signal_name(r.v[0].signal), "type");
        CHECK_INT_EQ(r.v[0].mask, 0xFF);
        CHECK_INT_EQ(r.v[0].atck_kind, REARM_ATCK_NO);
        CHECK_INT_EQ(r.v[0].atck, 2);
        CHECK_INT_EQ(r.v[0].late, 0);
        CHECK(!r.v[0].has_values);
    }
    rearm_list_free(&r);
}

static void test_mark_before_the_step_is_late(void)
{
    RearmList r;
    bool ok = read_src(ATCK("\tif( pl_w->cg_type ){\n\t\tpl_w->cg_type = 0 ;\n\t\tHIT_RESET( pl_w ) ;\n\t}\n" MOVE), false, &r);
    CHECK(ok);
    if (!ok) return;
    CHECK_INT_EQ(r.n, 1);
    if (r.n == 1) {
        CHECK_INT_EQ(r.v[0].late, 1);
        CHECK_INT_EQ(r.v[0].atck_kind, REARM_ATCK_NONE);
    }
    rearm_list_free(&r);
}

static void test_atck_from_the_mark(void)
{
    RearmList r;
    bool ok = read_src(ATCK(MOVE "\tif( pl_w->cg_type ){\n\t\tpl_w->atck_no = pl_w->cg_type ;\n\t\tpl_w->cg_type = 0 ;\n"
                                 "\t\tHIT_RESET( pl_w ) ;\n\t}\n"),
                       false, &r);
    CHECK(ok && r.n >= 1);
    if (!ok || !r.n) return;
    CHECK_INT_EQ(r.v[0].atck_kind, REARM_ATCK_SIGNAL);
    rearm_list_free(&r);
}

static void test_mask_and_a_clear_of_its_bits(void)
{
    RearmList r;
    CGFrame on = frame(1, 0, 0x0C), off = frame(1, 0, 0x04);
    bool ok = read_src(ATCK(MOVE "\tif( pl_w->cg_flag1 & 0x08 ){\n\t\tpl_w->cg_flag1 &= 0xf7 ;\n\t\tpl_w->hit_flag = 0 ;\n\t}\n"),
                       false, &r);
    CHECK(ok && r.n >= 1);
    if (!ok || !r.n) return;
    CHECK_STR_EQ(rearm_signal_name(r.v[0].signal), "flag1");
    CHECK_INT_EQ(r.v[0].mask, 0x08);
    CHECK(rearm_fires(&r.v[0], &on));
    CHECK(!rearm_fires(&r.v[0], &off));
    rearm_list_free(&r);
}

static void test_switch_case(void)
{
    RearmList r;
    CGFrame on = frame(1, 1, 0), off = frame(1, 2, 0);
    bool ok = read_src(ATCK(MOVE "\tswitch( pl_w->cg_type ){\n\tcase 1:\n\t\tpl_w->cg_type = 0 ;\n\t\tpl_w->atck_no = 3 ;\n"
                                 "\t\tHIT_RESET( pl_w ) ;\n\t\tbreak ;\n\t}\n"),
                       false, &r);
    CHECK(ok && r.n >= 1);
    if (!ok || !r.n) return;
    CHECK(r.v[0].has_values);
    CHECK_INT_EQ(r.v[0].n_values, 1);
    if (r.v[0].n_values == 1) CHECK_INT_EQ(r.v[0].values[0], 1);
    CHECK_INT_EQ(r.v[0].atck_kind, REARM_ATCK_NO);
    CHECK_INT_EQ(r.v[0].atck, 3);
    CHECK(rearm_fires(&r.v[0], &on));
    CHECK(!rearm_fires(&r.v[0], &off));
    rearm_list_free(&r);
}

static void test_no_mark_returns_first(void)
{
    RearmList r;
    bool ok = read_src(ATCK(MOVE "\tif( !pl_w->cg_type ) return ;\n\tpl_w->cg_type = 0 ;\n\tHIT_RESET( pl_w ) ;\n"), false, &r);
    CHECK(ok && r.n >= 1);
    if (!ok || !r.n) return;
    CHECK_STR_EQ(rearm_signal_name(r.v[0].signal), "type");
    CHECK_INT_EQ(r.v[0].late, 0);
    rearm_list_free(&r);
}

static void test_reset_under_a_test_it_does_not_read_is_none(void)
{
    RearmList r;
    CHECK(!read_src(ATCK(MOVE "\tif( pl_w->kind_of_waza ){\n\t\tHIT_RESET( pl_w ) ;\n\t}\n"), false, &r));
    CHECK(rearm_unknown_log.n > 0);
}

static void test_mark_with_an_undecided_term_is_none(void)
{
    RearmList r;
    CHECK(!read_src(ATCK(MOVE "\tif( pl_w->cg_type && pl_w->kind_of_waza ){\n\t\tpl_w->cg_type = 0 ;\n"
                              "\t\tHIT_RESET( pl_w ) ;\n\t}\n"),
                    false, &r));
}

static void test_rearm_reached_after_a_mark_changed_the_state_is_none(void)
{
    RearmList r;
    CHECK(!read_src("static void a_set( PLAYER_WORK *pl_w )\n{\n\tpl_w->atck_no = 1 ;\n\tpl_w->routine_2 = 1 ;\n}\n\n" ATCK_HEAD
                    "\tif( !pl_w->routine_2 ){\n"
                    "\t\tif( pl_w->cg_type ){\n\t\t\tpl_w->cg_type = 0 ;\n\t\t\tHIT_RESET( pl_w ) ;\n\t\t}\n"
                    "\t\tif( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;\n"
                    "\t} else {\n"
                    "\t\tpl_char_move( pl_w ) ;\n"
                    "\t\tif( !pl_w->cg_type ) pl_w->routine_2 = 0 ;\n"
                    "\t}\n}\n",
                    false, &r));
}

static void test_mark_not_cleared_is_none(void)
{
    RearmList r;
    CHECK(!read_src(ATCK(MOVE "\tif( pl_w->cg_type ){\n\t\tHIT_RESET( pl_w ) ;\n\t}\n"), false, &r));
}

static void test_no_reset_is_empty(void)
{
    RearmList r;
    bool ok = read_src(ATCK(MOVE "\tpl_w->atck_no = 2 ;\n"), false, &r);
    CHECK(ok);
    if (!ok) return;
    CHECK_INT_EQ(r.n, 0);
    rearm_list_free(&r);
}

static void test_missing_routine_is_none(void)
{
    RearmList r;
    CHECK(!read_src(SET, false, &r));
}

static void test_missing_source_is_none(void)
{
    RearmList r;
    char *tmp = util_path_join(test_tmp(), "rearm_no_source");
    CHECK(util_mkdirs(tmp));
    CHECK(!rearm_normal_rearm(0, 7, 2, 0, tmp, false, &r));
    free(tmp);
}

#define FORK_SET(r3)                                                                                                   \
    "static void a_set( PLAYER_WORK *pl_w )\n{\n\tpl_w->atck_no = 1 ;\n"                                               \
    "\tif( pl_w->kind_of_waza ) pl_w->routine_3 = " r3 " ;\n}\n\n"
#define FORK_ATCK                                                                                                      \
    ATCK_HEAD MOVE "\tif( pl_w->routine_3 == 0 && pl_w->cg_type ){\n\t\tpl_w->cg_type = 0 ;\n\t\tHIT_RESET( pl_w ) ;\n\t}\n}\n"

static void test_set_paths_that_disagree_are_none(void)
{
    RearmList r;
    bool disagree = false;
    CHECK(!read_src(FORK_SET("1") FORK_ATCK, false, &r));
    for (size_t i = 0; i < rearm_unknown_log.n; i++)
        if (strstr(rearm_unknown_log.v[i].text, "disagree")) disagree = true;
    CHECK(disagree);
}

static void test_set_paths_that_agree_keep_the_rearm(void)
{
    RearmList r;
    bool ok = read_src(FORK_SET("0") FORK_ATCK, false, &r);
    CHECK(ok);
    if (!ok) return;
    CHECK_INT_EQ(r.n, 1);
    if (r.n == 1) CHECK_STR_EQ(rearm_signal_name(r.v[0].signal), "type");
    rearm_list_free(&r);
}

/* ---- PrmClearTests ---- */

static void test_captain_commandos_5hp_clears_the_prm(void)
{
    CHECK(rearm_normal_prm_clear(0x38, 7, 2, 0, NULL));
}

static void test_a_routine_that_keeps_the_prm(void)
{
    CHECK(!rearm_normal_prm_clear(0x00, 8, 1, 0, NULL));
    CHECK(!rearm_normal_prm_clear(0x0A, 7, 2, 0, NULL));
}

static void test_a_clear_before_the_step_keeps_the_gain(void)
{
#define CLEAR "\tif( pl_w->cg_prm ){\n\t\tpl_w->cg_prm = 0 ;\n\t}\n"
    RearmList r;
    bool ok = read_src(ATCK(CLEAR MOVE), true, &r);
    CHECK(ok);
    if (ok) {
        CHECK_INT_EQ(r.n, 1);
        if (r.n == 1) CHECK_INT_EQ(r.v[0].late, 1);
        CHECK(!rearm_prm_clear_of(&r));
        rearm_list_free(&r);
    }
    ok = read_src(ATCK(MOVE CLEAR), true, &r);
    CHECK(ok);
    if (ok) {
        CHECK_INT_EQ(r.n, 1);
        if (r.n == 1) CHECK_INT_EQ(r.v[0].late, 0);
        CHECK(rearm_prm_clear_of(&r));
        rearm_list_free(&r);
    }
#undef CLEAR
}

/* ---- SourceReaderTests ---- */

static void test_sibling_version_without_a_rearm_is_empty(void)
{
    RearmList r;
    CHECK(rearm_normal_rearm(0x00, 8, 0, 0, NULL, false, &r) && r.n == 0);
    rearm_list_free(&r);
    CHECK(rearm_normal_rearm(0x00, 8, 1, 0, NULL, false, &r) && r.n == 1);
    if (r.n == 1) CHECK_INT_EQ(r.v[0].line, src_pin_line(test_root(), "s_pl00.c", "stand_kick_move", "if( pl_w->cg_type ){"));
    rearm_list_free(&r);
    CHECK(rearm_normal_rearm(0x34, 10, 0, 0x1000, NULL, false, &r) && r.n == 0);
    rearm_list_free(&r);
}

static void test_jumping_kick_runs_the_kick_routine(void)
{
    RearmList r;
    CHECK(rearm_normal_rearm(0x00, 12, 1, 0, NULL, false, &r) && r.n == 0);
    rearm_list_free(&r);
    CHECK(rearm_normal_rearm(0x0e, 12, 2, 0, NULL, false, &r) && r.n == 1);
    if (r.n == 1) CHECK_STR_EQ(r.v[0].func, "jump_kick_move");
    rearm_list_free(&r);
}

static void test_air_normals_without_a_rearm_are_empty(void)
{
    static const int64_t CASES[][3] = {{0x1F, 12, 2}, {0x20, 12, 1}, {0x30, 12, 2}, {0x07, 12, 1},
                                       {0x14, 12, 2}, {0x39, 11, 1}, {0x39, 12, 1}};
    for (size_t i = 0; i < N_OF(CASES); i++) {
        RearmList r;
        rearm_log_clear();
        CHECK(rearm_normal_rearm(CASES[i][0], CASES[i][1], CASES[i][2], 0, NULL, false, &r) && r.n == 0);
        rearm_list_free(&r);
    }
}

static void test_known_false_operand_stops_the_dive_of_jins_jumping_hk(void)
{
    const int64_t dive_line = src_pin_line(test_root(), "s_pl37.c", "jump_hk_move", "cg_type & 8");
    static const char *const KEYS[3] = {NULL, "KEY_BACK", "KEY_FORWARD"};
    RearmList r;
    StrList down = {0};
    for (size_t i = 0; i < 3; i++) {
        StrList keys = {0};
        bool ok;
        if (KEYS[i]) strlist_push(&keys, KEYS[i]);
        rearm_log_clear();
        ok = rearm_normal_rearm(0x37, 12, 2, rearm_lever_of(12, &keys), NULL, false, &r);
        CHECK(ok);
        if (ok) {
            CHECK_INT_EQ(r.n, 1);
            if (r.n == 1) {
                CHECK_STR_EQ(r.v[0].func, "jump_hk_move");
                CHECK_INT_EQ(r.v[0].line, dive_line);
                CHECK_STR_EQ(rearm_signal_name(r.v[0].signal), "type");
                CHECK_INT_EQ(r.v[0].mask, 8);
            }
            rearm_list_free(&r);
        }
        strlist_free(&keys);
    }
    strlist_push(&down, "KEY_DOWN");
    rearm_log_clear();
    CHECK(!rearm_normal_rearm(0x37, 12, 2, rearm_lever_of(12, &down), NULL, false, &r));
    strlist_free(&down);
}

static void test_missing_jump_header_gives_none_for_a_jump_normal(void)
{
    RearmList r;
    rearm_src_cache_clear();
    rearm_set_no_jatk(true);
    rearm_log_clear();
    CHECK(!rearm_normal_rearm(0x00, 11, 1, 0, NULL, false, &r));
    CHECK(rearm_unknown_log.n > 0);
    rearm_set_no_jatk(false);
    rearm_src_cache_clear();
    CHECK(rearm_normal_rearm(0x00, 11, 1, 0, NULL, false, &r) && r.n == 1);
    if (r.n == 1) CHECK_INT_EQ(r.v[0].line, src_pin_line(test_root(), "s_pl00.c", "jump_punch_move", "if( pl_w->cg_type ){"));
    rearm_list_free(&r);
}

/* ---- LastHitTests ---- */

static Rearm mark(int64_t late)
{
    Rearm m;
    memset(&m, 0, sizeof m);
    m.signal = REARM_TYPE;
    m.mask = 0xFF;
    m.atck_kind = REARM_ATCK_NONE;
    m.late = late;
    m.line = 1;
    m.func = calc_sym("a_atck");
    return m;
}

static void test_last_rearm_an_attack_box_follows(void)
{
    CGFrame frs[4];
    static const bool ATTACKS[4] = {false, true, true, false};
    static const int64_t STARTS[4] = {1, 3, 5, 7}, TICKS[4] = {2, 2, 2, 3};
    Rearm m = mark(0);
    RearmLastHit h;
    frs[0] = frame(2, 0, 0);
    frs[1] = frame(2, 0, 0);
    frs[2] = frame(2, 1, 0);
    frs[3] = frame(3, 1, 0);
    CHECK(rearm_last_hit(frs, 4, ATTACKS, 4, STARTS, 4, TICKS, 4, &m, 1, 5, &h));
    CHECK_INT_EQ(h.tick, 5);
    CHECK_INT_EQ(h.row, 2);
    CHECK_INT_EQ(h.atck, 5);
    CHECK_INT_EQ(h.n_atcks, 2);
    if (h.n_atcks == 2) {
        CHECK_INT_EQ(h.atcks[0], 5);
        CHECK_INT_EQ(h.atcks[1], 5);
    }
    rearm_last_hit_free(&h);
}

static void test_no_rearm_hit_is_none(void)
{
    CGFrame frs[3];
    static const bool ATTACKS[3] = {false, true, false};
    static const int64_t STARTS[3] = {1, 3, 5}, TICKS[3] = {2, 2, 3};
    Rearm m = mark(0);
    RearmLastHit h;
    frs[0] = frame(2, 0, 0);
    frs[1] = frame(2, 0, 0);
    frs[2] = frame(3, 1, 0);
    CHECK(!rearm_last_hit(frs, 3, ATTACKS, 3, STARTS, 3, TICKS, 3, &m, 1, 5, &h));
}

static void test_late_rearm_hits_a_tick_later(void)
{
    CGFrame frs[3];
    static const bool ATTACKS[3] = {false, true, true};
    static const int64_t STARTS[3] = {1, 3, 5}, TICKS[3] = {2, 2, 3};
    Rearm m = mark(1);
    RearmLastHit h;
    bool ok;
    frs[0] = frame(2, 0, 0);
    frs[1] = frame(2, 0, 0);
    frs[2] = frame(3, 1, 0);
    ok = rearm_last_hit(frs, 3, ATTACKS, 3, STARTS, 3, TICKS, 3, &m, 1, 5, &h);
    CHECK(ok);
    if (!ok) return;
    CHECK_INT_EQ(h.tick, 6);
    CHECK_INT_EQ(h.row, 2);
    rearm_last_hit_free(&h);
}

/* RunHitsTests: one contact per reset, in reset order. */
#define RUN_VECTOR(a) {a, sizeof a / sizeof *a, sizeof a / sizeof *a}

static void check_fighter_hits(const RrIntVec *active, const RrHitRecVec *resets, bool found,
                               const RrHitRecVec *expected)
{
    RrHitRecVec got;
    CHECK_INT_EQ(rearm_run_fighter_hits(active, resets, (RrOptInt){true, 3}, &got), found);
    CHECK_INT_EQ(got.n, expected->n);
    for (size_t i = 0; i < got.n && i < expected->n; i++) {
        CHECK_INT_EQ(got.v[i].tick, expected->v[i].tick);
        CHECK_INT_EQ(got.v[i].atck_no.known, expected->v[i].atck_no.known);
        CHECK_INT_EQ(got.v[i].atck_no.v, expected->v[i].atck_no.v);
    }
    VEC_FREE(&got);
}

static void test_run_fighter_hits(void)
{
    int32_t active1[] = {5, 6, 7, 8, 9, 12, 13, 14};
    RrHitRec resets1[] = {{1, {true, 3}}, {7, {true, 4}}, {12, {true, 5}}};
    RrHitRec expected1[] = {{5, {true, 3}}, {7, {true, 4}}, {12, {true, 5}}};
    check_fighter_hits(&(RrIntVec)RUN_VECTOR(active1), &(RrHitRecVec)RUN_VECTOR(resets1), true,
                       &(RrHitRecVec)RUN_VECTOR(expected1));

    int32_t active2[] = {5, 6, 12};
    RrHitRec resets2[] = {{1, {true, 3}}, {10, {true, 4}}, {12, {true, 5}}};
    RrHitRec expected2[] = {{5, {true, 3}}, {12, {true, 5}}};
    check_fighter_hits(&(RrIntVec)RUN_VECTOR(active2), &(RrHitRecVec)RUN_VECTOR(resets2), true,
                       &(RrHitRecVec)RUN_VECTOR(expected2));

    int32_t active3[] = {2, 3, 9};
    RrHitRec resets3[] = {{8, {true, 6}}};
    RrHitRec expected3[] = {{2, {true, 3}}, {9, {true, 6}}};
    check_fighter_hits(&(RrIntVec)RUN_VECTOR(active3), &(RrHitRecVec)RUN_VECTOR(resets3), true,
                       &(RrHitRecVec)RUN_VECTOR(expected3));

    RrHitRec resets4[] = {{1, {true, 3}}};
    check_fighter_hits(&(RrIntVec){0}, &(RrHitRecVec)RUN_VECTOR(resets4), false, &(RrHitRecVec){0});
}

static void test_run_motion(void)
{
    RrMoved speed[] = {{12, "speed"}}, first[] = {{10, "speed"}};
    RrMoved ignored[] = {{12, "speed0"}, {13, "const"}};
    RrMoved late[] = {{21, "set"}}, main_move[] = {{0, "main"}};
    CHECK(rearm_run_moves(&(RrMovedVec)RUN_VECTOR(speed), 10, 20));
    CHECK(!rearm_run_moves(&(RrMovedVec)RUN_VECTOR(first), 10, 20));
    CHECK(!rearm_run_moves(&(RrMovedVec)RUN_VECTOR(ignored), 10, 20));
    CHECK(!rearm_run_moves(&(RrMovedVec)RUN_VECTOR(late), 10, 20));
    CHECK(rearm_run_moves(&(RrMovedVec)RUN_VECTOR(main_move), 10, 20));
}

static void test_run_pushes(void)
{
    RrHitRec tatsu_hits[] = {{29, {true, 1}}, {40, {true, 2}}};
    RrHitRec tatsu_resets[] = {{1, {true, 1}}, {40, {true, 2}}, {127, {true, 0x83}}};
    RrOptInt tatsu_attrs[] = {{true, 0x10}, {true, 0x10}, {true, 0}};
    CHECK(rearm_run_pushes_by_place(&(RrHitRecVec)RUN_VECTOR(tatsu_hits),
                                    &(RrHitRecVec)RUN_VECTOR(tatsu_resets),
                                    &(RrOptIntVec)RUN_VECTOR(tatsu_attrs)));
    RrHitRec spine_hits[] = {{16, {true, 0x31}}, {20, {true, 0x32}}};
    RrHitRec spine_resets[] = {{1, {true, 0x31}}, {20, {true, 0x32}}, {28, {true, 0x33}}};
    RrOptInt cleared[] = {{true, 0}, {true, 0}, {true, 0}};
    CHECK(!rearm_run_pushes_by_place(&(RrHitRecVec)RUN_VECTOR(spine_hits),
                                     &(RrHitRecVec)RUN_VECTOR(spine_resets),
                                     &(RrOptIntVec)RUN_VECTOR(cleared)));
    RrHitRec hit[] = {{16, {true, 1}}}, reset[] = {{1, {true, 1}}}, early[] = {{0, {true, 1}}};
    RrOptInt unknown[] = {{false, 0}}, known[] = {{true, 0x10}};
    CHECK(!rearm_run_pushes_by_place(&(RrHitRecVec)RUN_VECTOR(hit), &(RrHitRecVec)RUN_VECTOR(reset),
                                     &(RrOptIntVec)RUN_VECTOR(unknown)));
    CHECK(!rearm_run_pushes_by_place(&(RrHitRecVec)RUN_VECTOR(hit), &(RrHitRecVec)RUN_VECTOR(reset),
                                     &(RrOptIntVec){0}));
    CHECK(!rearm_run_pushes_by_place(&(RrHitRecVec)RUN_VECTOR(early), &(RrHitRecVec)RUN_VECTOR(reset),
                                     &(RrOptIntVec)RUN_VECTOR(known)));
}
#undef RUN_VECTOR

static void test_earlier_hit_reaction(void)
{
    char *disc = frame_data_default_disc_dir(test_root());
    char *archive = frame_data_pl_dat_path(1, disc);
    bool has_disc = util_file_exists(archive);
    free(archive);
    free(disc);
    if (!has_disc) return;

    FdPlDatCharData ryu = {0}, zangief = {0};
    char *error = NULL;
    FdStatus st = frame_data_load_char_binary(test_root(), 1, NULL, &zangief, &error);
    CHECK_INT_EQ(st, FD_OK);
    free(error);
    if (st != FD_OK) return;
    error = NULL;
    st = frame_data_load_char_binary(test_root(), 0, NULL, &ryu, &error);
    CHECK_INT_EQ(st, FD_OK);
    free(error);
    if (st == FD_OK) {
        const HitData *first = frame_data_hit(&zangief, 0x05), *last = frame_data_hit(&zangief, 0x19);
        CHECK(first && last);
        if (first && last) {
            char tag[24];
            CHECK_STR_EQ(frame_data_reaction_tag(first, tag), "Launch");
            CHECK(frame_data_reaction_tag(last, tag) == NULL);
            FdI64Map ref = {0};
            frame_data_damage_durations(&ryu, &ref);
            FdTiming timing;
            frame_data_timing_init(&timing);
            timing.has_startup = true;
            timing.startup = 5;
            timing.total = 48;
            timing.hit_tick = 13;
            timing.hit_row = 0;
            VEC_PUSH(&timing.rows, ((FdRow){48, 0, 0}));
            FdAdvantage alone, both;
            const HitData *others[] = {first};
            frame_data_compute_advantage(&timing, last, &ref, 13, true, 0, NULL, 0, NULL, true, &alone);
            frame_data_compute_advantage(&timing, last, &ref, 13, true, 0, others, 1, NULL, true, &both);
            CHECK(strcmp(alone.on_hit, "Launch") != 0);
            CHECK_STR_EQ(both.on_hit, "Launch");
            CHECK_STR_EQ(both.on_block, alone.on_block);
            frame_data_timing_free(&timing);
            frame_data_map_free(&ref);
        }
        frame_data_free(&ryu);
    }
    frame_data_free(&zangief);
}

void suite_rearm(void)
{
    calc_root_set(test_root());
    test_mark_after_the_step();
    test_mark_before_the_step_is_late();
    test_atck_from_the_mark();
    test_mask_and_a_clear_of_its_bits();
    test_switch_case();
    test_no_mark_returns_first();
    test_reset_under_a_test_it_does_not_read_is_none();
    test_mark_with_an_undecided_term_is_none();
    test_rearm_reached_after_a_mark_changed_the_state_is_none();
    test_mark_not_cleared_is_none();
    test_no_reset_is_empty();
    test_missing_routine_is_none();
    test_missing_source_is_none();
    test_set_paths_that_disagree_are_none();
    test_set_paths_that_agree_keep_the_rearm();
    test_captain_commandos_5hp_clears_the_prm();
    test_a_routine_that_keeps_the_prm();
    test_a_clear_before_the_step_keeps_the_gain();
    test_sibling_version_without_a_rearm_is_empty();
    test_jumping_kick_runs_the_kick_routine();
    test_air_normals_without_a_rearm_are_empty();
    test_known_false_operand_stops_the_dive_of_jins_jumping_hk();
    test_missing_jump_header_gives_none_for_a_jump_normal();
    test_last_rearm_an_attack_box_follows();
    test_no_rearm_hit_is_none();
    test_late_rearm_hits_a_tick_later();
    test_run_fighter_hits();
    test_run_motion();
    test_run_pushes();
    test_earlier_hit_reaction();
    rearm_log_clear();
    code_timing_log_clear();
}
