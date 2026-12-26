/* Tests of gen_build_timing (lib/gen_build_timing.c and lib/gen_build_timing2.c).
 *
 * Ports the timing-half unit tests of tools/test_movelists.py (lines 211-1326 of tools/gen_movelists.py):
 *   - disp_name and code_defence_prop
 *   - BusyTimerExtraTests (all 7 tests)
 *   - BusyTimerCallSiteTests (fill_timing + validate_busy_timer/validate_busy_timers)
 *   - LoopsTests (apply_loops + fill_timing + validate_loops/validate_busy_timers)
 *   - MarkHitRowTests (all 3 tests: mark_hit_row and move_hit_row)
 *   - SuperFreezeTicksTests (BusyTimerRowTests.test_the_super_freeze_is_read_from_the_source)
 *   - EndEnteredTests (all 3 tests on repo data)
 *   - SpawnHintTests (no-source refusal, bad end_entered refusal, real repo spawn/init/flash/effect/shot readers)
 *   - RuleA / RuleB tests (_hit_value, leave_kind, stop_gain_rule, run_timed_advantage, Sabretooth sp_berserk/sp_clawx)
 *   - Override validation across all 59 char_*.json files (validate_busy_timers) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "calc_core.h"
#include "code_timing.h"
#include "csrc.h"
#include "frame_data.h"
#include "gen_build_timing.h"
#include "gen_page.h"
#include "move_catalog.h"
#include "pyjson.h"
#include "routine_run.h"
#include "test.h"
#include "util.h"

void suite_gen_build_timing(void);

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

/* ---- synthetic data builders ---- */

static CGFrame mk_frame(int64_t ctr, int64_t box, int64_t flag1)
{
    CGFrame f;
    memset(&f, 0, sizeof f);
    f.ctr = ctr;
    f.box = box;
    f.flag1 = flag1;
    return f;
}

static void add_anim(FdPlDatCharData *d, int64_t g, int64_t a, const CGFrame *fr, size_t n)
{
    FdAnim an;
    memset(&an, 0, sizeof an);
    an.group = g;
    an.anim = a;
    for (size_t i = 0; i < n; i++) VEC_PUSH(&an.frames, fr[i]);
    frame_data_map_set(&d->anims.index, frame_data_ga_key(g, a), (int64_t)d->anims.v.n);
    VEC_PUSH(&d->anims.v, an);
}

static void add_box(FdPlDatCharData *d, int64_t atck_box)
{
    FrameBox fb;
    memset(&fb, 0, sizeof fb);
    fb.atck_box = atck_box;
    VEC_PUSH(&d->frame_boxes, fb);
}

static void add_hit(FdPlDatCharData *d, int64_t damage)
{
    HitData h;
    memset(&h, 0, sizeof h);
    h.damage = damage;
    h.comment = util_xstrdup("");
    VEC_PUSH(&d->hit_data, h);
}

static PyJson *jloads(const char *s)
{
    char *err = NULL;
    PyJson *j = pyjson_loads(s, strlen(s), &err);
    if (!j) util_die("test jloads failed on %s: %s", s, err ? err : "");
    return j;
}

static bool strlist_contains_sub(const StrList *l, const char *sub)
{
    for (size_t i = 0; i < l->n; i++)
        if (strstr(l->v[i], sub)) return true;
    return false;
}

/* ---- disp_name and code_defence_prop ---- */

static void test_disp_name_and_code_defence_prop(void)
{
    GenRow r1 = gen_row_new("SPEC", "Hadouken (LP)", "236+LP");
    GenRow r2 = gen_row_new("SPEC", "Wall Punch", "[Wall] P");
    char *s1, *s2;
    StrList props = {0};

    r2.child = true;
    s1 = gen_build_disp_name(&r1);
    s2 = gen_build_disp_name(&r2);
    CHECK_STR_EQ(s1, "Hadouken (LP)");
    CHECK_STR_EQ(s2, "  > Wall Punch");
    free(s1);
    free(s2);
    gen_row_free(&r1);
    gen_row_free(&r2);

    CHECK_STR_EQ(gen_build_code_defence_prop("Armor", NULL), "Armor");
    CHECK_STR_EQ(gen_build_code_defence_prop("NoHurt", NULL), "Invuln");
    CHECK_STR_EQ(gen_build_code_defence_prop("", NULL), "");
    CHECK_STR_EQ(gen_build_code_defence_prop(NULL, NULL), "");

    strlist_push(&props, "Armor");
    CHECK_STR_EQ(gen_build_code_defence_prop("Armor", &props), "Armor");
    CHECK_STR_EQ(gen_build_code_defence_prop("NoHurt", &props), "Invuln");
    strlist_push(&props, "Invuln:1-10F");
    CHECK_STR_EQ(gen_build_code_defence_prop("NoHurt", &props), "");
    strlist_free(&props);
}

/* ---- BusyTimerExtraTests (7 tests) ---- */

static void make_bt_extra_data(FdPlDatCharData *d)
{
    CGFrame f1[] = {mk_frame(10, 0, 0)};
    CGFrame f2[] = {mk_frame(7, 0, 0)};
    memset(d, 0, sizeof *d);
    d->source = "binary";
    add_box(d, 0);
    add_anim(d, 21, 1, f1, N_OF(f1));
    add_anim(d, 21, 2, f2, N_OF(f2));
}

static int64_t run_bt_extra(const FdPlDatCharData *d, const GenState *st, size_t nst, const char *json, bool summed)
{
    PyJson *bt = json ? jloads(json) : NULL;
    int64_t r = gen_build_busy_timer_extra(d, st, nst, bt, summed);
    pyjson_free(bt);
    return r;
}

static void test_busy_timer_extra(void)
{
    FdPlDatCharData d;
    const GenState states[2] = {{21, 1, false}, {21, 2, false}};
    const GenState one_state[1] = {{21, 1, false}};
    const GenState eff_state[1] = {{21, 1, true}};

    make_bt_extra_data(&d);

    /* no_field_adds_nothing */
    CHECK_INT_EQ(run_bt_extra(&d, states, 2, NULL, false), 0);
    CHECK_INT_EQ(run_bt_extra(&d, states, 2, "{}", false), 0);

    /* a_timer_that_starts_when_the_states_end_adds_all_its_ticks */
    CHECK_INT_EQ(run_bt_extra(&d, states, 2, "{\"ticks\":21}", false), 21);

    /* a_timer_started_by_a_mark_overlaps_the_rest_of_the_animation */
    CHECK_INT_EQ(run_bt_extra(&d, states, 2, "{\"ticks\":20,\"state\":\"21:1\",\"from\":4}", false), 14);
    CHECK_INT_EQ(run_bt_extra(&d, states, 2, "{\"ticks\":20,\"state\":\"21:1\"}", false), 20);

    /* a_timer_that_ends_before_the_animation_shortens_the_move */
    CHECK_INT_EQ(run_bt_extra(&d, states, 2, "{\"ticks\":3,\"state\":\"21:1\",\"from\":0}", false), -7);

    /* a_state_that_is_not_in_the_move_overlaps_nothing */
    CHECK_INT_EQ(run_bt_extra(&d, one_state, 1, "{\"ticks\":20,\"state\":\"21:2\",\"from\":0}", false), 20);

    /* then_adds_the_end_states_only_when_the_move_is_not_summed */
    CHECK_INT_EQ(run_bt_extra(&d, states, 2, "{\"ticks\":20,\"state\":\"21:1\",\"from\":4,\"then\":[\"21:2\"]}", false), 21);
    CHECK_INT_EQ(run_bt_extra(&d, states, 2, "{\"ticks\":20,\"state\":\"21:1\",\"from\":4,\"then\":[\"21:2\"]}", true), 14);

    /* an_effect_state_is_not_counted_as_overlap */
    CHECK_INT_EQ(run_bt_extra(&d, eff_state, 1, "{\"ticks\":20,\"state\":\"21:1\",\"from\":4}", false), 20);

    frame_data_free(&d);
}

/* ---- BusyTimerCallSiteTests (fill_timing + validation) ---- */

static void make_bt_callsite_data(FdPlDatCharData *d)
{
    CGFrame a21_1[] = {mk_frame(5, 0, 0), mk_frame(3, 1, 0), mk_frame(2, 0, 0)};
    CGFrame a21_2[] = {mk_frame(7, 0, 0)};
    CGFrame a21_3[] = {mk_frame(5, 0, 0), mk_frame(3, 1, 0)};
    CGFrame a22_1[] = {mk_frame(10, 0, 0)};
    CGFrame a22_2[] = {mk_frame(7, 0, 0)};
    memset(d, 0, sizeof *d);
    d->char_id = 0;
    d->source = "binary";
    add_box(d, 0);
    add_box(d, 1);
    add_hit(d, 10);
    add_anim(d, 21, 1, a21_1, N_OF(a21_1));
    add_anim(d, 21, 2, a21_2, N_OF(a21_2));
    add_anim(d, 21, 3, a21_3, N_OF(a21_3));
    add_anim(d, 22, 1, a22_1, N_OF(a22_1));
    add_anim(d, 22, 2, a22_2, N_OF(a22_2));
}

static GenRow fill_synth(const FdPlDatCharData *d, const GenState *st, size_t nst, GenOptionalInt atck_no,
                         const char *bt_json, int64_t freeze, const char *loops_json)
{
    GenRow row = gen_row_new("SPEC", "Test", "236P");
    GenFillOpts opts = gen_build_fill_opts_default();
    FdI64Map ref = {0};
    PyJson *bt = bt_json ? jloads(bt_json) : NULL;
    PyJson *lp = loops_json ? jloads(loops_json) : NULL;
    char *err = NULL;
    bool ok;

    opts.busy_timer = bt;
    opts.freeze = freeze;
    opts.loops = lp;
    ok = gen_build_fill_timing(&row, d, st, nst, atck_no, false, &ref, NULL, 0, &opts, &err);
    CHECK(ok);
    free(err);
    pyjson_free(bt);
    pyjson_free(lp);
    return row;
}

static void test_busy_timer_call_sites(void)
{
    FdPlDatCharData d;
    GenOptionalInt none = {false, 0}, zero = {true, 0};
    make_bt_callsite_data(&d);

    /* a_hitbox_without_a_hit_row_counts_its_then_states_once */
    {
        const GenState st[2] = {{21, 1, false}, {21, 2, false}};
        GenRow row = fill_synth(&d, st, 2, none,
                                "{\"ticks\":20,\"state\":\"21:1\",\"then\":[\"21:2\"],\"from\":4,\"source\":\"s_pl00.c:1\"}",
                                0, NULL);
        CHECK(row.non_attack);
        CHECK_STR_EQ(row.rec, "31");
        gen_row_free(&row);
    }

    /* a_timer_that_ends_in_the_recovery_shortens_it */
    {
        const GenState st[1] = {{21, 1, false}};
        GenRow base = fill_synth(&d, st, 1, zero, NULL, 0, NULL);
        GenRow cut = fill_synth(&d, st, 1, zero,
                                "{\"ticks\":9,\"state\":\"21:1\",\"from\":0,\"source\":\"s_pl00.c:1\"}", 0, NULL);
        CHECK_STR_EQ(base.st, "6");
        CHECK_STR_EQ(base.act, "3");
        CHECK_STR_EQ(base.rec, "2");
        CHECK_STR_EQ(cut.rec, "1");
        gen_row_free(&base);
        gen_row_free(&cut);
    }

    /* a_timer_that_ends_inside_the_active_frames_leaves_no_negative_recovery */
    {
        const GenState st[1] = {{21, 1, false}};
        GenRow row = fill_synth(&d, st, 1, zero,
                                "{\"ticks\":3,\"state\":\"21:1\",\"from\":0,\"source\":\"s_pl00.c:1\"}", 0, NULL);
        CHECK_STR_EQ(row.rec, "0");
        CHECK_INT_EQ((int64_t)row.adv_dash.n, 0);
        CHECK(!strlist_contains_sub(&row.notes, "later state"));
        CHECK(strcmp(row.blk, "-") != 0);
        gen_row_free(&row);
    }

    /* an_animation_that_ends_on_an_active_frame_still_continues_in_a_later_state */
    {
        const GenState st[1] = {{21, 3, false}};
        GenRow row = fill_synth(&d, st, 1, zero, NULL, 0, NULL);
        CHECK_STR_EQ(row.rec, "-");
        CHECK_INT_EQ((int64_t)row.adv_dash.n, 1);
        if (row.adv_dash.n == 1) CHECK_STR_EQ(row.adv_dash.v[0], "rec");
        CHECK(strlist_contains_sub(&row.notes, "later state"));
        gen_row_free(&row);
    }

    /* the_freeze_is_added_to_a_move_with_no_hitbox */
    {
        const GenState st[2] = {{22, 1, false}, {22, 2, false}};
        GenRow r0 = fill_synth(&d, st, 2, none, NULL, 0, NULL);
        GenRow r1 = fill_synth(&d, st, 2, none, NULL, 45, NULL);
        GenRow r2 = fill_synth(&d, st, 2, none, "{\"ticks\":5,\"source\":\"s_pl00.c:1\"}", 45, NULL);
        CHECK_STR_EQ(r0.rec, "17");
        CHECK_STR_EQ(r1.rec, "62");
        CHECK_STR_EQ(r2.rec, "67");
        gen_row_free(&r0);
        gen_row_free(&r1);
        gen_row_free(&r2);
    }

    /* the_freeze_is_not_added_to_an_attack */
    {
        const GenState st[1] = {{21, 1, false}};
        GenRow r0 = fill_synth(&d, st, 1, zero, NULL, 0, NULL);
        GenRow r1 = fill_synth(&d, st, 1, zero, NULL, 45, NULL);
        CHECK_STR_EQ(r1.rec, r0.rec);
        gen_row_free(&r0);
        gen_row_free(&r1);
    }

    /* a_malformed_timer_names_the_file_and_the_move */
    {
        static const char *const bad_bts[] = {
            "{\"ticks\":21,\"state\":21,\"from\":13,\"then\":[\"21:3\"],\"source\":\"s_pl00.c:1\"}",
            "{\"ticks\":21,\"state\":\"21\",\"from\":13,\"then\":[\"21:3\"],\"source\":\"s_pl00.c:1\"}",
            "{\"ticks\":21,\"state\":\"21:9\",\"from\":13,\"then\":\"21:3\",\"source\":\"s_pl00.c:1\"}",
            "{\"ticks\":21,\"state\":\"21:9\",\"from\":13,\"then\":[\"21:3\",4],\"source\":\"s_pl00.c:1\"}",
            "{\"ticks\":21,\"state\":\"21:9\",\"from\":null,\"then\":[\"21:3\"],\"source\":\"s_pl00.c:1\"}",
            "{\"ticks\":21,\"state\":\"21:9\",\"from\":-2,\"then\":[\"21:3\"],\"source\":\"s_pl00.c:1\"}",
            "{\"ticks\":21,\"from\":3,\"source\":\"s_pl00.c:1\"}",
            "{\"ticks\":\"21\",\"state\":\"21:9\",\"from\":13,\"then\":[\"21:3\"],\"source\":\"s_pl00.c:1\"}",
            "{\"ticks\":true,\"state\":\"21:9\",\"from\":13,\"then\":[\"21:3\"],\"source\":\"s_pl00.c:1\"}",
            "{\"source\":\"s_pl00.c:1\"}",
            "{\"ticks\":-1,\"state\":\"21:9\",\"from\":13,\"then\":[\"21:3\"],\"source\":\"s_pl00.c:1\"}",
            "{\"ticks\":21,\"tick\":21,\"state\":\"21:9\",\"from\":13,\"then\":[\"21:3\"],\"source\":\"s_pl00.c:1\"}",
            "{\"ticks\":21}",
            "{\"ticks\":21,\"state\":\"21:9\",\"from\":13,\"then\":[\"21:3\"],\"source\":\" \"}",
            "[21]",
        };
        PyJson *good = jloads("{\"ticks\":21,\"state\":\"21:9\",\"from\":13,\"then\":[\"21:3\"],\"source\":\"s_pl00.c:1\"}");
        char *err = NULL;
        CHECK(gen_build_validate_busy_timer(good, "char_36.json", &err));
        free(err);
        for (size_t i = 0; i < N_OF(bad_bts); i++) {
            StrBuf sb;
            PyJson *over;
            err = NULL;
            sb_init(&sb);
            sb_printf(&sb, "{\"moves\":{\"sp_reality\":{\"measure\":{\"*\":{\"busy_timer\":%s}}}}}", bad_bts[i]);
            over = jloads(sb.s);
            sb_free(&sb);
            CHECK(!gen_build_validate_busy_timers(over, 0x36, &err));
            CHECK(err && strstr(err, "char_36.json") != NULL);
            CHECK(err && strstr(err, "sp_reality") != NULL);
            free(err);
            pyjson_free(over);
        }
        {
            PyJson *good_over = jloads(
                "{\"moves\":{\"sp_reality\":{\"measure\":{\"*\":{\"busy_timer\":"
                "{\"ticks\":21,\"state\":\"21:9\",\"from\":13,\"then\":[\"21:3\"],\"source\":\"s_pl00.c:1\"}}}}}}");
            err = NULL;
            CHECK(gen_build_validate_busy_timers(good_over, 0x36, &err));
            free(err);
            pyjson_free(good_over);
        }
        pyjson_free(good);
    }

    frame_data_free(&d);
}

/* ---- LoopsTests (apply_loops + fill_timing + validation) ---- */

static void make_loops_data(FdPlDatCharData *d)
{
    CGFrame a21_1[] = {mk_frame(2, 0, 0), mk_frame(2, 1, 0), mk_frame(3, 0, 0), mk_frame(3, 0, 0)};
    CGFrame a21_2[] = {mk_frame(2, 1, 0), mk_frame(3, 0, 0), mk_frame(4, 0, 0)};
    CGFrame a21_3[] = {mk_frame(12, 0, 0)};
    CGFrame a22_1[] = {mk_frame(10, 0, 0)};
    memset(d, 0, sizeof *d);
    d->char_id = 0;
    d->source = "binary";
    add_box(d, 0);
    add_box(d, 1);
    add_hit(d, 10);
    add_anim(d, 21, 1, a21_1, N_OF(a21_1));
    add_anim(d, 21, 2, a21_2, N_OF(a21_2));
    add_anim(d, 21, 3, a21_3, N_OF(a21_3));
    add_anim(d, 22, 1, a22_1, N_OF(a22_1));
}

static void test_loops(void)
{
    FdPlDatCharData d;
    const GenState st3[3] = {{21, 1, false}, {21, 2, false}, {21, 3, false}};
    const GenState st_nohit[1] = {{22, 1, false}};
    GenOptionalInt zero = {true, 0}, none = {false, 0};

    make_loops_data(&d);

    /* without_loops_the_primary_state_alone_is_timed */
    {
        GenRow r = fill_synth(&d, st3, 3, zero, NULL, 0, NULL);
        CHECK_STR_EQ(r.st, "3");
        CHECK_STR_EQ(r.act, "2");
        CHECK_STR_EQ(r.rec, "6");
        gen_row_free(&r);
    }

    /* the_spin_is_played_count_times */
    {
        GenRow r2 = fill_synth(
            &d, st3, 3, zero, NULL, 0,
            "{\"state\":\"21:2\",\"count\":2,\"enter\":9,\"then\":\"21:3\",\"source\":\"s_pl1e.c:1421\"}");
        GenRow r4 = fill_synth(
            &d, st3, 3, zero, NULL, 0,
            "{\"state\":\"21:2\",\"count\":4,\"enter\":9,\"then\":\"21:3\",\"source\":\"s_pl1e.c:1421\"}");
        CHECK_STR_EQ(r2.st, "3");
        CHECK_STR_EQ(r2.act, "18(6)");
        CHECK_STR_EQ(r2.rec, "19");
        CHECK_STR_EQ(r4.st, "3");
        CHECK_STR_EQ(r4.act, "36(10)");
        CHECK_STR_EQ(r4.rec, "19");
        gen_row_free(&r2);
        gen_row_free(&r4);
    }

    /* a_loop_of_one_pass_and_no_then */
    {
        GenRow r = fill_synth(&d, st3, 3, zero, NULL, 0,
                              "{\"state\":\"21:2\",\"count\":1,\"enter\":9,\"source\":\"s_pl1e.c:1421\"}");
        CHECK_STR_EQ(r.act, "9(4)");
        CHECK_STR_EQ(r.rec, "7");
        gen_row_free(&r);
    }

    /* a_state_that_is_not_part_of_the_move_changes_nothing */
    {
        GenRow base = fill_synth(&d, st3, 3, zero, NULL, 0, NULL);
        GenRow r1 = fill_synth(
            &d, st3, 3, zero, NULL, 0,
            "{\"state\":\"22:1\",\"count\":2,\"enter\":9,\"then\":\"21:3\",\"source\":\"s_pl1e.c:1421\"}");
        GenRow r2 = fill_synth(
            &d, st3, 3, zero, NULL, 0,
            "{\"state\":\"21:9\",\"count\":2,\"enter\":9,\"then\":\"21:3\",\"source\":\"s_pl1e.c:1421\"}");
        CHECK(pyjson_equal(r1.computed, base.computed));
        CHECK(pyjson_equal(r2.computed, base.computed));
        gen_row_free(&base);
        gen_row_free(&r1);
        gen_row_free(&r2);
    }

    /* a_then_that_is_not_part_of_the_move_adds_nothing */
    {
        GenRow no_then = fill_synth(&d, st3, 3, zero, NULL, 0,
                                    "{\"state\":\"21:2\",\"count\":2,\"enter\":9,\"source\":\"s_pl1e.c:1421\"}");
        GenRow r1 = fill_synth(
            &d, st3, 3, zero, NULL, 0,
            "{\"state\":\"21:2\",\"count\":2,\"enter\":9,\"then\":\"22:1\",\"source\":\"s_pl1e.c:1421\"}");
        GenRow r2 = fill_synth(
            &d, st3, 3, zero, NULL, 0,
            "{\"state\":\"21:2\",\"count\":2,\"enter\":9,\"then\":\"21:9\",\"source\":\"s_pl1e.c:1421\"}");
        GenRow ok_then = fill_synth(
            &d, st3, 3, zero, NULL, 0,
            "{\"state\":\"21:2\",\"count\":2,\"enter\":9,\"then\":\"21:3\",\"source\":\"s_pl1e.c:1421\"}");
        CHECK(pyjson_equal(r1.computed, no_then.computed));
        CHECK(pyjson_equal(r2.computed, no_then.computed));
        CHECK(!pyjson_equal(ok_then.computed, no_then.computed));
        gen_row_free(&no_then);
        gen_row_free(&r1);
        gen_row_free(&r2);
        gen_row_free(&ok_then);
    }

    /* a_move_with_no_hitbox_ignores_loops */
    {
        GenRow r = fill_synth(
            &d, st_nohit, 1, none, NULL, 0,
            "{\"state\":\"21:2\",\"count\":2,\"enter\":9,\"then\":\"21:3\",\"source\":\"s_pl1e.c:1421\"}");
        CHECK(r.non_attack);
        CHECK_STR_EQ(r.rec, "10");
        gen_row_free(&r);
    }

    /* a_malformed_loop_names_the_file_and_the_move */
    {
        static const char *const bad_lps[] = {
            "{\"count\":2,\"enter\":9,\"then\":\"21:3\",\"source\":\"s_pl1e.c:1421\"}",
            "{\"state\":\"21\",\"count\":2,\"enter\":9,\"then\":\"21:3\",\"source\":\"s_pl1e.c:1421\"}",
            "{\"state\":\"21:2\",\"count\":0,\"enter\":9,\"then\":\"21:3\",\"source\":\"s_pl1e.c:1421\"}",
            "{\"state\":\"21:2\",\"count\":\"2\",\"enter\":9,\"then\":\"21:3\",\"source\":\"s_pl1e.c:1421\"}",
            "{\"state\":\"21:2\",\"count\":2,\"enter\":-1,\"then\":\"21:3\",\"source\":\"s_pl1e.c:1421\"}",
            "{\"state\":\"21:2\",\"count\":2,\"enter\":9,\"then\":[\"21:3\"],\"source\":\"s_pl1e.c:1421\"}",
            "{\"state\":\"21:2\",\"count\":2,\"enter\":9,\"then\":\"21:3\",\"times\":2,\"source\":\"s_pl1e.c:1421\"}",
            "{\"state\":\"21:2\",\"count\":2,\"enter\":9,\"then\":\"21:3\"}",
            "[2]",
        };
        PyJson *good = jloads("{\"state\":\"21:2\",\"count\":2,\"enter\":9,\"then\":\"21:3\",\"source\":\"s_pl1e.c:1421\"}");
        char *err = NULL;
        CHECK(gen_build_validate_loops(good, "char_1e.json", &err));
        free(err);
        for (size_t i = 0; i < N_OF(bad_lps); i++) {
            StrBuf sb;
            PyJson *over;
            err = NULL;
            sb_init(&sb);
            sb_printf(&sb, "{\"moves\":{\"sp_tatsumaki\":{\"measure\":{\"LK\":{\"loops\":%s}}}}}", bad_lps[i]);
            over = jloads(sb.s);
            sb_free(&sb);
            CHECK(!gen_build_validate_busy_timers(over, 0x1E, &err));
            CHECK(err && strstr(err, "char_1e.json") != NULL);
            CHECK(err && strstr(err, "sp_tatsumaki") != NULL);
            free(err);
            pyjson_free(over);
        }
        pyjson_free(good);
    }

    frame_data_free(&d);
}

/* ---- MarkHitRowTests (3 tests) ---- */

static void test_mark_hit_row(void)
{
    FdPlDatCharData d;
    CGFrame a21_1[] = {mk_frame(1, 0, 0), mk_frame(1, 0, 60), mk_frame(1, 0, 0), mk_frame(1, 0, 61)};
    CGFrame a21_2[] = {mk_frame(1, 0, 0), mk_frame(1, 0, 62)};
    CGFrame a22_1[] = {mk_frame(1, 0, 99)};
    CGFrame azero[] = {mk_frame(1, 0, 0)};
    GenOptionalInt r;

    memset(&d, 0, sizeof d);
    d.source = "binary";
    add_anim(&d, 21, 1, a21_1, N_OF(a21_1));
    add_anim(&d, 21, 2, a21_2, N_OF(a21_2));
    add_anim(&d, 22, 1, a22_1, N_OF(a22_1));
    add_anim(&d, 1, 1, azero, N_OF(azero));

    /* the_last_mark_wins_and_effects_are_skipped */
    {
        const GenState s1[] = {{21, 1, false}};
        const GenState s2[] = {{21, 1, false}, {21, 2, false}};
        const GenState s3[] = {{21, 1, false}, {22, 1, true}};
        r = gen_build_mark_hit_row(&d, s1, N_OF(s1));
        CHECK(r.present && r.value == 61);
        r = gen_build_mark_hit_row(&d, s2, N_OF(s2));
        CHECK(r.present && r.value == 62);
        r = gen_build_mark_hit_row(&d, s3, N_OF(s3));
        CHECK(r.present && r.value == 61);
    }

    /* no_mark_means_no_row */
    {
        const GenState sz[] = {{1, 1, false}};
        const GenState sm[] = {{21, 9, false}};
        CHECK(!gen_build_mark_hit_row(&d, sz, N_OF(sz)).present);
        CHECK(!gen_build_mark_hit_row(&d, sm, N_OF(sm)).present);
        CHECK(!gen_build_mark_hit_row(&d, NULL, 0).present);
    }

    /* a_move_with_a_constant_row_keeps_it */
    {
        McMove *m = move_catalog_move_new("sp_test", "Test");
        McHit *h = move_catalog_hit_new(7);
        const GenState s1[] = {{21, 1, false}};
        move_catalog_strset_add(&h->versions, "LK");
        VEC_PUSH(&m->hits, h);
        m->hit_from_mark = true;

        r = gen_build_move_hit_row(m, "LK", &d, s1, N_OF(s1), MC_NONE);
        CHECK(r.present && r.value == 7);

        move_catalog_hit_free(m->hits.v[0]);
        m->hits.n = 0;
        r = gen_build_move_hit_row(m, "LK", &d, s1, N_OF(s1), MC_NONE);
        CHECK(r.present && r.value == 61);

        m->hit_from_mark = false;
        r = gen_build_move_hit_row(m, "LK", &d, s1, N_OF(s1), MC_NONE);
        CHECK(!r.present);
        move_catalog_move_free(m);
    }

    frame_data_free(&d);
}

/* ---- SuperFreezeTicksTests ---- */

static void test_super_freeze_ticks(void)
{
    int64_t ticks = 0;
    char *err = NULL;
    char *tmp1 = util_path_join(test_tmp(), "gm2a_sf1");
    char *tmp2 = util_path_join(test_tmp(), "gm2a_sf2");
    char *src1 = util_path_join(tmp1, "src");
    char *src2 = util_path_join(tmp2, "src");
    char *f1 = util_path_join(src1, "hyper_ef.c");
    char *f2 = util_path_join(src2, "hyper_ef.c");

    CHECK(gen_build_super_freeze_ticks(test_root(), &ticks, &err));
    CHECK_INT_EQ(ticks, 45);
    free(err);

    util_mkdirs(src1);
    util_write_text(f1, "static void hyper_ef_nml_init( PLAYER_WORK *ew )\n{\n\tew->timer0 = 9 ;\n}\n");
    err = NULL;
    CHECK(gen_build_super_freeze_ticks(tmp1, &ticks, &err));
    CHECK_INT_EQ(ticks, 10);
    free(err);

    util_mkdirs(src2);
    util_write_text(f2, "void other( void ){}\n");
    err = NULL;
    CHECK(!gen_build_super_freeze_ticks(tmp2, &ticks, &err));
    CHECK(err && strstr(err, "timer0 = N") != NULL);
    free(err);

    free(tmp1);
    free(tmp2);
    free(src1);
    free(src2);
    free(f1);
    free(f2);
}

/* ---- EndEnteredTests and SpawnHintTests ---- */

static void test_end_entered_and_spawn_hint(void)
{
    FdPlDatCharData d0b, d26, d1b;
    char *ferr = NULL;
    FdGAVec ee = {0};
    GenSpawnHint sh;
    char *err = NULL;

    /* nothing_is_entered_without_the_character_data */
    gen_build_end_entered_of(NULL, NULL, 0, NULL, &ee);
    CHECK_INT_EQ((int64_t)ee.n, 0);

    /* a_spawn_override_without_a_source_is_refused */
    {
        PyJson *ov = jloads("{\"signal\":\"end\"}");
        err = NULL;
        CHECK(!gen_build_spawn_hint_for(NULL, NULL, 0, NULL, ov, &sh, &err));
        CHECK(err && strstr(err, "source") != NULL);
        free(err);
        pyjson_free(ov);
    }

    /* bad end_entered ref is refused */
    {
        PyJson *ov = jloads("{\"end_entered\":[\"bad\"],\"source\":\"s_pl0b.c:1\"}");
        err = NULL;
        CHECK(!gen_build_spawn_hint_for(NULL, NULL, 0, NULL, ov, &sh, &err));
        CHECK(err && err[0] != '\0');
        free(err);
        pyjson_free(ov);
    }

    /* Captain America 0x0B */
    if (frame_data_load_char_binary(test_root(), 0x0B, NULL, &d0b, &ferr) == FD_OK) {
        const GenState st[] = {{22, 12, false}, {22, 9, false}};
        PyJson *r = jloads("{\"22:12\":[\"hcharge_init\"],\"22:9\":[\"hcharge_start\"]}");
        PyJson *ov = jloads("{\"end_entered\":[\"22:9\"],\"source\":\"s_pl0b.c:2688\"}");
        gen_build_end_entered_of(&d0b, st, N_OF(st), r, &ee);
        CHECK_INT_EQ((int64_t)ee.n, 0);
        err = NULL;
        CHECK(gen_build_spawn_hint_for(&d0b, st, N_OF(st), r, ov, &sh, &err));
        CHECK_INT_EQ((int64_t)sh.hint.n_end_entered, 1);
        if (sh.hint.n_end_entered == 1) {
            CHECK_INT_EQ(sh.hint.end_entered[0].group, 22);
            CHECK_INT_EQ(sh.hint.end_entered[0].anim, 9);
        }
        gen_build_spawn_hint_free(&sh);
        free(err);
        pyjson_free(r);
        pyjson_free(ov);
        frame_data_free(&d0b);
    } else {
        free(ferr);
    }

    /* Bison 0x26 head_press */
    ferr = NULL;
    if (frame_data_load_char_binary(test_root(), 0x26, NULL, &d26, &ferr) == FD_OK) {
        const GenState st[] = {{21, 7, false}, {21, 8, false}};
        PyJson *r = jloads("{\"21:7\":[\"head_init\"],\"21:8\":[\"head_rise\"]}");
        gen_build_end_entered_of(&d26, st, N_OF(st), r, &ee);
        CHECK_INT_EQ((int64_t)ee.n, 0);
        pyjson_free(r);
        frame_data_free(&d26);
    } else {
        free(ferr);
    }

    /* Chun-Li 0x1B kikouken spawn_hint flagged */
    ferr = NULL;
    if (frame_data_load_char_binary(test_root(), 0x1B, NULL, &d1b, &ferr) == FD_OK) {
        const GenState st[] = {{21, 0, false}};
        PyJson *r = jloads("{\"21:0\":[\"kikou_init\",\"kikou_move\"]}");
        err = NULL;
        CHECK(gen_build_spawn_hint_for(&d1b, st, N_OF(st), r, NULL, &sh, &err));
        CHECK(sh.hint.flagged);
        gen_build_spawn_hint_free(&sh);
        free(err);
        pyjson_free(r);
        frame_data_free(&d1b);
    } else {
        free(ferr);
    }

    VEC_FREE(&ee);
}

/* ---- init_step_of, flash_call_of, effect_steps_of on real repo ---- */

static void test_code_readers_on_repo(void)
{
    FdPlDatCharData d;
    char *ferr = NULL;

    /* 0x09 fist_init steps (Char_Special = 21, anim 5) */
    if (frame_data_load_char_binary(test_root(), 0x09, NULL, &d, &ferr) == FD_OK) {
        const GenState st[] = {{21, 5, false}};
        PyJson *r = jloads("{\"21:5\":[\"fist_init\"]}");
        CtInitStep *step = gen_build_init_step_of(&d, st, N_OF(st), r);
        CHECK(step != NULL && step->steps);
        code_timing_init_step_free(step);
        pyjson_free(r);
        frame_data_free(&d);
    } else {
        free(ferr);
    }

    /* 0x00 Shinkuu Hadouken flash_call_of */
    ferr = NULL;
    if (frame_data_load_char_binary(test_root(), 0x00, NULL, &d, &ferr) == FD_OK) {
        const GenState st[] = {{22, 4, false}, {22, 5, false}};
        PyJson *r = jloads("{\"22:4\":[\"shinkuu_init\"],\"22:5\":[\"shinkuu_beam\"]}");
        FcCall *fc = gen_build_flash_call_of(&d, st, N_OF(st), r);
        CHECK(fc != NULL);
        if (fc) CHECK(fc->line > 0 && fc->func[0] != '\0');
        flash_call_free(fc);
        pyjson_free(r);
        frame_data_free(&d);
    } else {
        free(ferr);
    }

    /* 0x13 Ruby Heart sublimation effect_steps_of */
    ferr = NULL;
    if (frame_data_load_char_binary(test_root(), 0x13, NULL, &d, &ferr) == FD_OK) {
        const GenState st[] = {{21, 20, true}};
        GenEffSteps effs = {0};
        gen_build_effect_steps_of(&d, st, N_OF(st), NULL, &effs);
        VEC_FREE(&effs);
        frame_data_free(&d);
    } else {
        free(ferr);
    }
}

/* ---- Rule A / Rule B: _hit_value, leave_kind, stop_gain_rule, Sabretooth block column ---- */

static void test_hit_value_and_leave_kind(void)
{
    int64_t v = 0;

    /* _hit_value */
    CHECK(gen_build_hit_value("pl_w->hit_flag & HR_GUARD", "pl_w", ROUTINE_RUN_HIT_GUARDED, &v) && v != 0);
    CHECK(gen_build_hit_value("pl_w->hit_flag & HR_GUARD", "pl_w", GEN_BUILD_HIT_ON_HIT, &v) && v == 0);
    CHECK(gen_build_hit_value("pl_w->hit_flag & HR_HIT", "pl_w", GEN_BUILD_HIT_ON_HIT, &v) && v != 0);
    CHECK(gen_build_hit_value("pl_w->hit_flag == 0", "pl_w", 0, &v) && v == 1);
    CHECK(gen_build_hit_value("pl_w->hit_flag == 0", "pl_w", GEN_BUILD_HIT_ON_HIT, &v) && v == 0);
    CHECK(gen_build_hit_value("(pl_w->hit_flag & HR_GUARD) || pl_w->unknown_f", "pl_w", ROUTINE_RUN_HIT_GUARDED, &v) &&
          v == 1);
    CHECK(gen_build_hit_value("(pl_w->hit_flag & HR_GUARD) && pl_w->unknown_f", "pl_w", GEN_BUILD_HIT_ON_HIT, &v) &&
          v == 0);
    CHECK(!gen_build_hit_value("pl_w->unknown_f", "pl_w", GEN_BUILD_HIT_ON_HIT, &v));

    /* leave_kind on synthetic routines */
    {
        const char *src =
            "static void f_end( PLAYER_WORK *pl_w )\n"
            "{\n"
            "\tif( pl_char_move( pl_w ) < 0 ){\n"
            "\t\tpl_stand_ret( pl_w ) ;\n"
            "\t}\n"
            "}\n"
            "static void f_counter( PLAYER_WORK *pl_w )\n"
            "{\n"
            "\tpl_char_move( pl_w ) ;\n"
            "\tif( --pl_w->timer0 == 0 ){\n"
            "\t\tpl_w->routine_3++ ;\n"
            "\t}\n"
            "}\n"
            "static void f_type_keep( PLAYER_WORK *pl_w )\n"
            "{\n"
            "\tpl_char_move( pl_w ) ;\n"
            "\tif( pl_w->cg_type ){\n"
            "\t\tpl_w->routine_3++ ;\n"
            "\t}\n"
            "}\n"
            "static void f_type_set( PLAYER_WORK *pl_w )\n"
            "{\n"
            "\tpl_char_move( pl_w ) ;\n"
            "\tif( pl_w->cg_type ){\n"
            "\t\tpl_char_set( pl_w, 21, 2 ) ;\n"
            "\t\tpl_w->routine_3++ ;\n"
            "\t}\n"
            "}\n"
            "static void f_branch_hit( PLAYER_WORK *pl_w )\n"
            "{\n"
            "\tpl_char_move( pl_w ) ;\n"
            "\tif( pl_w->hit_flag & HR_GUARD ){\n"
            "\t\tif( --pl_w->timer0 == 0 ) pl_w->routine_3++ ;\n"
            "\t} else {\n"
            "\t\tif( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;\n"
            "\t}\n"
            "}\n";
        StrMap funcs = csrc_parse_functions(src);
        bool keeps = false;
        const char *k;

        k = gen_build_leave_kind(&funcs, "f_end", GEN_BUILD_HIT_ON_HIT, &keeps);
        CHECK(k && !strcmp(k, "end"));

        k = gen_build_leave_kind(&funcs, "f_counter", GEN_BUILD_HIT_ON_HIT, &keeps);
        CHECK(k && !strcmp(k, "counter"));

        k = gen_build_leave_kind(&funcs, "f_type_keep", GEN_BUILD_HIT_ON_HIT, &keeps);
        CHECK(k && !strcmp(k, "type") && keeps);

        k = gen_build_leave_kind(&funcs, "f_type_set", GEN_BUILD_HIT_ON_HIT, &keeps);
        CHECK(k && !strcmp(k, "type") && !keeps);

        k = gen_build_leave_kind(&funcs, "f_branch_hit", ROUTINE_RUN_HIT_GUARDED, &keeps);
        CHECK(k && !strcmp(k, "counter"));

        k = gen_build_leave_kind(&funcs, "f_branch_hit", GEN_BUILD_HIT_ON_HIT, &keeps);
        CHECK(k && !strcmp(k, "end"));

        CHECK(gen_build_leave_kind(&funcs, "missing_fn", GEN_BUILD_HIT_ON_HIT, &keeps) == NULL);

        code_timing_reader_caches_clear();
        csrc_funcs_free(&funcs);
    }

    /* Sabretooth 0x2B real repo: berserk_move and clawx_rush leave on counter */
    {
        char *path = util_path_join(test_root(), "src/s_pl2b.c");
        const McSrc *s = gen_build_load_src(path);
        bool keeps = false;
        free(path);
        CHECK(s != NULL);
        if (s) {
            const char *k1 = gen_build_leave_kind(&s->funcs, "berserk_move", ROUTINE_RUN_HIT_GUARDED, &keeps);
            const char *k2 = gen_build_leave_kind(&s->funcs, "clawx_rush", ROUTINE_RUN_HIT_GUARDED, &keeps);
            CHECK(k1 && !strcmp(k1, "counter"));
            CHECK(k2 && !strcmp(k2, "counter"));
        }
    }
}

/* ---- validate_busy_timers on all 59 repo override files ---- */

static void test_all_repo_overrides_valid(void)
{
    int checked = 0;
    for (int cid = 0; cid < GEN_ALL_CHARS; cid++) {
        char rel[64];
        char *path, *text;
        PyJson *over;
        char *err = NULL;
        snprintf(rel, sizeof rel, "tools/move_editor/move_overrides/char_%02x.json", (unsigned)cid);
        path = util_path_join(test_root(), rel);
        text = util_read_text(path);
        free(path);
        if (!text) continue;
        over = pyjson_loads(text, strlen(text), NULL);
        free(text);
        CHECK(over != NULL);
        if (over) {
            CHECK(gen_build_validate_busy_timers(over, cid, &err));
            free(err);
            pyjson_free(over);
            checked++;
        }
    }
    CHECK(checked >= 56);
}

void suite_gen_build_timing(void)
{
    calc_root_set(test_root());
    gen_build_set_src_root(test_root());
    gen_build_set_routine_run(true);

    test_disp_name_and_code_defence_prop();
    test_busy_timer_extra();
    test_busy_timer_call_sites();
    test_loops();
    test_mark_hit_row();
    test_super_freeze_ticks();
    test_end_entered_and_spawn_hint();
    test_code_readers_on_repo();
    test_hit_value_and_leave_kind();
    test_all_repo_overrides_valid();

    gen_build_timing_clear_caches();
}
