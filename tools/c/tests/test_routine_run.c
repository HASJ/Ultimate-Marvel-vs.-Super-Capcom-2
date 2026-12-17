/* test_routine_run: RR2 core-stage tests ported from tools/move_editor/test_routine_run.py.
 * Covers GammaChargeTests, GravityFieldTests, CodeTimerFormsTests, NoneTests, EntryTests, TimingFromRunTests,
 * MainRoutineTests, ShotWriteTests (machine part), Task43dShapeTests (11 core tests), MainPathTests, Round9RunTests
 * (the 3 full core tests and the core-stage moves of the multi-move tests) and GuardedPassTests (4 full + core variant).
 * Tests requiring routine_run_float or routine_run_effects are listed in the RR2 report for FL and FX. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "code_timing.h"
#include "fixtures/src_pin.h"
#include "frame_data.h"
#include "move_catalog_src.h"
#include "routine_run.h"
#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "test.h"
#include "util.h"

void suite_routine_run(void);

#include "routine_run_cases.inc"

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

static FdPlDatCharData *cached_data[256];

static const FdPlDatCharData *get_data(int cid)
{
    if (!cached_data[cid]) {
        char *err = NULL;
        cached_data[cid] = util_xcalloc(1, sizeof *cached_data[cid]);
        if (frame_data_load_char_binary(test_root(), cid, NULL, cached_data[cid], &err) != FD_OK) {
            util_die("load_char_binary %02x: %s", cid, err ? err : "?");
        }
    }
    return cached_data[cid];
}

static StrMap build_consts(int cid, const McSrc *src)
{
    McDefs *defs = move_catalog_src_parse_defs(test_root(), cid);
    StrMap file_d = code_timing_parse_defines(src->stripped);
    StrMap out;
    size_t it = 0;
    const char *k;
    SmapVal v;
    smap_init(&out);
    while (smap_next(&defs->values, &it, &k, &v)) smap_set(&out, k, v);
    it = 0;
    while (smap_next(&file_d, &it, &k, &v)) smap_set(&out, k, v);
    smap_free(&file_d);
    move_catalog_src_defs_free(defs);
    return out;
}

static McSrc *load_char_src(int cid)
{
    char rel[32];
    char *path;
    McSrc *src;
    snprintf(rel, sizeof rel, "src/s_pl%02x.c", cid);
    path = util_path_join(test_root(), rel);
    src = move_catalog_src_load(path);
    free(path);
    return src;
}

static bool log_contains(const char *sub)
{
    for (size_t i = 0; i < code_timing_unknown_log.n; i++) {
        if (strstr(code_timing_unknown_log.v[i].text, sub)) return true;
    }
    return false;
}

static bool log_contains_both(const char *a, const char *b)
{
    for (size_t i = 0; i < code_timing_unknown_log.n; i++) {
        const char *t = code_timing_unknown_log.v[i].text;
        if (strstr(t, a) && strstr(t, b)) return true;
    }
    return false;
}

static bool run_synth(int cid, const char *code, const char *entry, const RrRunOpts *opts_in, RrRoutineRun *out)
{
    McSrc *src = move_catalog_src_from_text(code, NULL);
    StrMap consts = build_consts(cid, src);
    RrRunOpts opts = opts_in ? *opts_in : routine_run_opts_default();
    bool ok = false;
    RrStatus st;
    if (!opts.int_tables) opts.int_tables = &src->int_tables;
    st = routine_run_run(&src->funcs, &src->tables, &consts, get_data(cid), entry, &opts, &ok, out);
    CHECK_INT_EQ(st, RS_OK);
    smap_free(&consts);
    code_timing_reader_caches_clear();
    move_catalog_src_free(src);
    return ok;
}

static char *make_shape_src(const char *init, const char *wait, const char *extra)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb,
              "static void sp_a( PLAYER_WORK *pl_w )\n"
              "{\n"
              "\tstatic void ( *a_jmp[])( PLAYER_WORK *pl_w ) = { a_init, a_wait, } ;\n"
              "\ta_jmp[pl_w->routine_2]( pl_w ) ;\n"
              "}\n"
              "static void a_init( PLAYER_WORK *pl_w )\n"
              "{\n"
              "\tpl_w->routine_2 ++ ;\n"
              "\tpl_char_set( pl_w, Char_Special, 0 ) ;\n"
              "%s\n"
              "}\n"
              "static void a_wait( PLAYER_WORK *pl_w )\n"
              "{\n"
              "\tpl_char_move( pl_w ) ;\n"
              "%s\n"
              "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;\n"
              "}\n%s",
              init, wait, extra ? extra : "");
    return sb_take(&sb);
}

/* ---- GammaChargeTests (3) ---- */

static void test_countdowns(void)
{
    McSrc *src = load_char_src(0x0d);
    StrMap consts = build_consts(0x0d, src);
    const FdPlDatCharData *data = get_data(0x0d);
    /* the lines the countdowns are said to be set and end on: by statement, found in the source */
    const int64_t timer0_set = src_pin_line(test_root(), "s_pl0d.c", "charge_g_start", "->timer0 = charge_time"),
                  timer1_set = src_pin_line(test_root(), "s_pl0d.c", "charge_g_start", "->timer1 = 8"),
                  timer0_end = src_pin_line(test_root(), "s_pl0d.c", "charge_g_move", "!-- pl_w->timer0");
    for (int level = 0; level <= 1; level++) {
        RrRunOpts opts = routine_run_opts_default();
        opts.has_level = true;
        opts.level = level;
        opts.int_tables = &src->int_tables;
        RrRoutineRun run = {0};
        bool ok = false;
        CHECK_INT_EQ(routine_run_run(&src->funcs, &src->tables, &consts, data, "charge_ground", &opts, &ok, &run), RS_OK);
        CHECK(ok);
        const RrCountdown *timer0 = NULL, *timer1 = NULL;
        for (size_t i = 0; i < run.countdowns.n; i++) {
            const RrCountdown *c = &run.countdowns.v[i];
            if (strcmp(c->set_func, "charge_g_start")) continue;
            if (!strcmp(c->field, "timer0")) timer0 = c;
            if (!strcmp(c->field, "timer1")) timer1 = c;
        }
        CHECK(timer0 != NULL);
        CHECK(timer1 != NULL);
        if (timer0) {
            CHECK_STR_EQ(timer0->file, "s_pl0d.c");
            CHECK_INT_EQ(timer0->value, level == 0 ? 16 : 36);
            CHECK_INT_EQ(timer0->steps, timer0->value);
            CHECK_INT_EQ(timer0->set_line, timer0_set);
            CHECK_STR_EQ(timer0->end_func, "charge_g_move");
            CHECK_INT_EQ(timer0->end_line, timer0_end);
            CHECK(timer0->ends_routine);
            CHECK(run.states.n >= 2);
            if (run.states.n >= 2) CHECK_INT_EQ(timer0->end_tick, run.states.v[1].tick);
        }
        if (timer1) {
            CHECK_INT_EQ(timer1->value, 8);
            CHECK_INT_EQ(timer1->set_line, timer1_set);
            CHECK(!timer1->ends_routine);
        }
        routine_run_result_free(&run);
    }
    smap_free(&consts);

    char *code = make_shape_src("\tpl_w->timer0 = 20 ;", "", NULL);
    RrRunOpts opts = routine_run_opts_default();
    opts.preview = true;
    RrRoutineRun run = {0};
    CHECK(run_synth(0x0d, code, "sp_a", &opts, &run));
    CHECK_INT_EQ(run.countdowns.n, 1);
    if (run.countdowns.n == 1) {
        const RrCountdown *c = &run.countdowns.v[0];
        CHECK_STR_EQ(c->field, "timer0");
        CHECK_STR_EQ(c->set_func, "a_init");
        CHECK_STR_EQ(c->end_func, "a_wait");
        CHECK_INT_EQ(c->value, 20);
        CHECK_INT_EQ(c->steps, 20);
    }
    routine_run_result_free(&run);
    free(code);
}

static void test_gamma_charge(void)
{
    McSrc *src = load_char_src(0x0D);
    StrMap consts = build_consts(0x0D, src);
    const FdPlDatCharData *data = get_data(0x0D);
    for (int lvl = 0; lvl <= 1; lvl++) {
        RrRunOpts opts = routine_run_opts_default();
        RrRoutineRun res;
        bool ok = false;
        int32_t first_act = -1, last_act = -1;
        opts.has_level = true;
        opts.level = lvl;
        opts.int_tables = &src->int_tables;
        CHECK_INT_EQ(routine_run_run(&src->funcs, &src->tables, &consts, data, "charge_ground", &opts, &ok, &res), RS_OK);
        CHECK(ok);
        if (ok) {
            for (size_t i = 0; i < res.ticks.n; i++) {
                const RrRunTick *rt = &res.ticks.v[i];
                if (frame_data_frame_is_active(&data->rows.v[rt->row], data->frame_boxes.v, data->frame_boxes.n, false)) {
                    if (first_act < 0) first_act = rt->tick;
                    last_act = rt->tick;
                }
            }
            CHECK_INT_EQ(res.states.n, 2);
            CHECK_INT_EQ(res.states.v[0].tick, 1);
            CHECK_INT_EQ(res.states.v[0].group, 21);
            CHECK_INT_EQ(res.states.v[0].anim, lvl == 0 ? 0 : 1);
            CHECK_INT_EQ(res.states.v[1].tick, lvl == 0 ? 26 : 46);
            CHECK_INT_EQ(res.states.v[1].group, 21);
            CHECK_INT_EQ(res.states.v[1].anim, lvl == 0 ? 2 : 3);
            CHECK_INT_EQ(first_act, 11);
            CHECK_INT_EQ(last_act, lvl == 0 ? 25 : 45);
            CHECK_INT_EQ(res.total, lvl == 0 ? 55 : 87);
            if (lvl == 0) {
                /* test_each_tick_has_its_row_and_box */
                CHECK_INT_EQ(res.ticks.n, (size_t)res.total);
                CHECK_INT_EQ(res.box_ticks.n, (size_t)res.total);
                for (size_t i = 0; i < res.ticks.n; i++) {
                    CHECK_INT_EQ(res.ticks.v[i].tick, (int32_t)(i + 1));
                    CHECK_INT_EQ(res.box_ticks.v[i].tick, res.ticks.v[i].tick);
                    CHECK_INT_EQ(res.box_ticks.v[i].box_no, res.ticks.v[i].box_no);
                }
                CHECK_INT_EQ(res.uncounted.n, 0);
            }
            routine_run_result_free(&res);
        }
    }
    smap_free(&consts);
    code_timing_reader_caches_clear();
    move_catalog_src_free(src);
}

/* ---- CodeTimerFormsTests (2, 5 subcases) ---- */

static void test_code_timer_forms(void)
{
    for (size_t i = 0; i < N_OF(RR_TIMER_FORMS); i++) {
        StrBuf sb;
        RrRunOpts opts = routine_run_opts_default();
        RrRoutineRun res;
        bool ok;
        sb_init(&sb);
        sb_printf(&sb,
                  "static void sp_a( PLAYER_WORK *pl_w )\n"
                  "{\n"
                  "\tstatic void ( *a_jmp[])( PLAYER_WORK *pl_w ) = { a_init, a_wait, } ;\n"
                  "\ta_jmp[pl_w->routine_2]( pl_w ) ;\n"
                  "}\n"
                  "static void a_init( PLAYER_WORK *pl_w )\n"
                  "{\n"
                  "\tpl_w->routine_2 ++ ;\n"
                  "\tpl_w->timer0 = 5 ;\n"
                  "\tpl_char_set( pl_w, Char_Special, 0 ) ;\n"
                  "}\n"
                  "static void a_wait( PLAYER_WORK *pl_w )\n"
                  "{\n"
                  "\tpl_char_move( pl_w ) ;\n"
                  "\tif( %s ) pl_stand_ret( pl_w ) ;\n"
                  "}\n",
                  RR_TIMER_FORMS[i].cond);
        opts.has_level = true;
        opts.level = 0;
        ok = run_synth(0x0D, sb.s, "sp_a", &opts, &res);
        CHECK(ok);
        if (ok) {
            CHECK_INT_EQ(res.total, RR_TIMER_FORMS[i].want_total);
            routine_run_result_free(&res);
        }
        sb_free(&sb);
    }
}

/* ---- NoneTests (synthetic cases) ---- */

static void test_synth_none(void)
{
    for (size_t i = 0; i < N_OF(RR_SYNTH_NONE); i++) {
        RrRunOpts opts = routine_run_opts_default();
        RrRoutineRun res;
        code_timing_log_clear();
        opts.has_level = true;
        opts.level = 0;
        CHECK(!run_synth(0x0D, RR_SYNTH_NONE[i].src, RR_SYNTH_NONE[i].entry, &opts, &res));
        if (RR_SYNTH_NONE[i].want_log_sub) CHECK(log_contains(RR_SYNTH_NONE[i].want_log_sub));
    }
}

/* ---- EntryTests (2) ---- */

static void test_entry_for(void)
{
    McSrc *src = load_char_src(0x0D);
    const char *s1[] = {"charge_g_start"};
    const char *s2[] = {"charge_a_start"};
    const char *s3[] = {"no_such_routine"};
    CalcSym e1 = routine_run_entry_for(&src->funcs, s1, 1);
    CalcSym e2 = routine_run_entry_for(&src->funcs, s2, 1);
    CalcSym e3 = routine_run_entry_for(&src->funcs, s3, 1);
    CHECK(e1 != NULL);
    if (e1) CHECK_STR_EQ(e1, "charge_ground");
    CHECK(e2 != NULL);
    if (e2) CHECK_STR_EQ(e2, "charge_air");
    CHECK(e3 == NULL);
    code_timing_reader_caches_clear();
    move_catalog_src_free(src);
}

/* ---- TimingFromRunTests (5) ---- */

static RrRoutineRun make_dummy_run(int32_t total, int32_t quiet_row, const int32_t *unc, size_t nunc, const char *spawn_fn,
                                   int32_t spawn_tick, bool has_shot, int64_t shot_tick)
{
    RrRoutineRun r;
    memset(&r, 0, sizeof r);
    r.total = total;
    for (int32_t t = 1; t <= total; t++) {
        RrRunTick rt = {t, 21, 0, quiet_row, 0};
        VEC_PUSH(&r.ticks, rt);
    }
    for (size_t i = 0; i < nunc; i++) VEC_PUSH(&r.uncounted, unc[i]);
    if (spawn_fn) {
        RrSpawn sp = {spawn_tick, calc_sym(spawn_fn)};
        VEC_PUSH(&r.spawns, sp);
    }
    r.shot_box_tick.known = has_shot;
    r.shot_box_tick.v = shot_tick;
    return r;
}

static void test_timing_from_run(void)
{
    const FdPlDatCharData *data = get_data(0x0D);
    int32_t quiet = -1;
    int32_t u7[] = {7};
    RrTimingPatch p;
    for (size_t i = 0; i < data->rows.n; i++) {
        if (!frame_data_frame_is_active(&data->rows.v[i], data->frame_boxes.v, data->frame_boxes.n, false)) {
            quiet = (int32_t)i;
            break;
        }
    }
    CHECK(quiet >= 0);

    /* shot_box_tick sets startup */
    {
        RrRoutineRun r = make_dummy_run(40, quiet, u7, 1, "shl0d_00_set", 10, true, 15);
        CHECK(routine_run_timing_from_run(&r, data, true, true, 1, &p));
        CHECK_INT_EQ(p.startup, 14);
        CHECK_INT_EQ(p.total, 39);
        CHECK_INT_EQ(p.recovery, 25);
        routine_run_result_free(&r);
    }
    /* without shot_box_tick, spawn tick + eff_start - 1 */
    {
        RrRoutineRun r = make_dummy_run(40, quiet, u7, 1, "shl0d_00_set", 10, false, 0);
        CHECK(routine_run_timing_from_run(&r, data, true, true, 3, &p));
        CHECK_INT_EQ(p.startup, 11);
        CHECK_INT_EQ(p.recovery, 28);
        routine_run_result_free(&r);
    }
    /* shot move whose shot was not seen -> None */
    {
        RrRoutineRun r = make_dummy_run(40, quiet, u7, 1, NULL, 0, false, 0);
        CHECK(!routine_run_timing_from_run(&r, data, true, true, 1, &p));
        routine_run_result_free(&r);
    }
    /* non-attack base -> None */
    {
        RrRoutineRun r = make_dummy_run(40, quiet, u7, 1, NULL, 0, true, 15);
        CHECK(!routine_run_timing_from_run(&r, data, false, false, 0, &p));
        routine_run_result_free(&r);
    }
    /* busy_from_run adds freeze only for 1 uncounted tick */
    {
        int32_t u46[46];
        RrRoutineRun r1, r2, r3;
        for (int i = 0; i < 46; i++) u46[i] = 7 + i;
        r1 = make_dummy_run(60, quiet, u7, 1, NULL, 0, false, 0);
        r2 = make_dummy_run(60, quiet, u46, 46, NULL, 0, false, 0);
        r3 = make_dummy_run(60, quiet, NULL, 0, NULL, 0, false, 0);
        CHECK_INT_EQ(routine_run_busy_from_run(&r1, 45), 105);
        CHECK_INT_EQ(routine_run_busy_from_run(&r2, 45), 60);
        CHECK_INT_EQ(routine_run_busy_from_run(&r3, 45), 60);
        routine_run_result_free(&r1);
        routine_run_result_free(&r2);
        routine_run_result_free(&r3);
    }
}

/* ---- MainRoutineTests (6) + MainPathTests (4) ---- */

static void test_main_routines(void)
{
    for (size_t i = 0; i < N_OF(RR_MAIN_CASES); i++) {
        const RrMainCase *c = &RR_MAIN_CASES[i];
        StrBuf sb;
        RrRunOpts opts = routine_run_opts_default();
        RrRoutineRun res;
        bool ok;
        code_timing_log_clear();
        sb_init(&sb);
        sb_printf(&sb,
                  "static void sp_m( PLAYER_WORK *pl_w )\n"
                  "{\n"
                  "\tstatic void ( *m_jmp[])( PLAYER_WORK *pl_w ) = { m_init, m_wait, } ;\n"
                  "\tm_jmp[pl_w->routine_2]( pl_w ) ;\n"
                  "}\n"
                  "static void m_init( PLAYER_WORK *pl_w )\n"
                  "{\n"
                  "\tpl_w->routine_2 ++ ;\n"
                  "\tpl_w->id = 1 ;\n"
                  "\tpl_w->timer0 = 5 ;\n"
                  "\tpl_char_set( pl_w, Char_Special, 0 ) ;\n"
                  "}\n"
                  "static void m_wait( PLAYER_WORK *pl_w )\n"
                  "{\n"
                  "\tpl_char_move( pl_w ) ;\n"
                  "\tif( !pl_w->id ) pl_stand_ret( pl_w ) ;\n"
                  "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;\n"
                  "}\n"
                  "void pl0d_main( PLAYER_WORK *pl_w )\n"
                  "{\n%s\n}\n",
                  c->main_body);
        opts.has_level = true;
        opts.level = 0;
        if (c->has_main) opts.main = "pl0d_main";
        ok = run_synth(0x0D, sb.s, "sp_m", &opts, &res);
        CHECK_INT_EQ(ok ? 1 : 0, c->want_ok);
        if (ok) {
            CHECK_INT_EQ(res.total, c->want_total);
            routine_run_result_free(&res);
        }
        if (c->want_log_sub) CHECK(log_contains(c->want_log_sub));
        sb_free(&sb);
    }

    /* test_hulk_charge_lever_ck_keeps_the_charge_numbers */
    {
        McSrc *src = load_char_src(0x0D);
        StrMap consts = build_consts(0x0D, src);
        const FdPlDatCharData *data = get_data(0x0D);
        for (int lvl = 0; lvl <= 1; lvl++) {
            RrRunOpts opts = routine_run_opts_default();
            RrRoutineRun res;
            bool ok = false;
            opts.has_level = true;
            opts.level = lvl;
            opts.int_tables = &src->int_tables;
            opts.main = "pl0d_main";
            opts.has_sp_type = true;
            opts.sp_type = 0;
            CHECK_INT_EQ(routine_run_run(&src->funcs, &src->tables, &consts, data, "charge_ground", &opts, &ok, &res), RS_OK);
            CHECK(ok);
            if (ok) {
                CHECK_INT_EQ(res.total, lvl == 0 ? 55 : 87);
                routine_run_result_free(&res);
            }
        }
        {
            RrRunOpts opts = routine_run_opts_default();
            RrRoutineRun res;
            bool ok = false;
            bool saw_sw = false;
            opts.has_level = true;
            opts.level = 0;
            opts.int_tables = &src->int_tables;
            opts.main = "pl0d_main";
            CHECK_INT_EQ(routine_run_run(&src->funcs, &src->tables, &consts, data, "charge_ground", &opts, &ok, &res), RS_OK);
            CHECK(ok);
            if (ok) {
                CHECK_INT_EQ(res.total, 55);
                for (size_t i = 0; i < res.trace.n; i++)
                    if (!strcmp(res.trace.v[i].field, "pl_sw_now")) saw_sw = true;
                CHECK(saw_sw);
                routine_run_result_free(&res);
            }
        }
        smap_free(&consts);
        code_timing_reader_caches_clear();
        move_catalog_src_free(src);
    }
}

/* ---- Task43dShapeTests + Round9RunTests synthetic shapes ---- */

static void test_shapes_and_round9_synth(void)
{
    RrRunOpts base_opts = routine_run_opts_default();
    base_opts.has_level = true;
    base_opts.level = 0;

    /* HI_BYTE / LO_BYTE */
    {
        char *code = make_shape_src("\tpl_w->cg_rival = 0x03FF ;\n\tpl_w->timer0 = HI_BYTE( pl_w->cg_rival ) * 4 + "
                                    "LO_BYTE( pl_w->cg_rival ) ;",
                                    "", NULL);
        RrRoutineRun res;
        CHECK(run_synth(0x0D, code, "sp_a", &base_opts, &res));
        CHECK_INT_EQ(res.total, 11);
        routine_run_result_free(&res);
        free(code);
    }
    /* HI_BYTE of unknown (hit_flag is 8-bit -> refused) */
    {
        char *code = make_shape_src("\tpl_w->timer0 = 5 ;", "\tif( HI_BYTE( pl_w->hit_flag ) ) pl_stand_ret( pl_w ) ;", NULL);
        RrRoutineRun res;
        CHECK(!run_synth(0x0D, code, "sp_a", &base_opts, &res));
        free(code);
    }
    /* cg_rival row load on char 0x1B */
    {
        const FdPlDatCharData *d1b = get_data(0x1B);
        StrMap empty;
        RrMachine *m;
        RrWork *w;
        int32_t idx = -1;
        CalcVal v;
        smap_init(&empty);
        m = rr_machine_new(&empty, &empty, &empty, d1b, &base_opts, routine_run_hooks());
        for (size_t i = 0; i < d1b->rows.n; i++) {
            if (d1b->rows.v[i].rival & 0x8000) {
                idx = (int32_t)i;
                break;
            }
        }
        CHECK(idx >= 0);
        w = routine_run_work_new(m->arena, calc_sym("work"), NULL);
        CHECK_INT_EQ(rr_load_row(m, w, idx), RS_OK);
        v = routine_run_work_get(w, calc_sym("cg_rival"));
        CHECK_INT_EQ(v.kind, CV_INT);
        CHECK_INT_EQ(v.u.i, (d1b->rows.v[idx].rival & 0xFFFF) - 0x10000);
        rr_machine_free(m);
        smap_free(&empty);
    }
    /* vs_sys_w->atck_cnt write/read */
    {
        char *c1 = make_shape_src("\tpl_w->timer0 = 5 ;\n\tvs_sys_w->atck_cnt[pl_w->pl_no] ++ ;", "", NULL);
        char *c2 = make_shape_src("\tpl_w->timer0 = 5 ;\n\tvs_sys_w->atck_cnt[pl_w->pl_no] ++ ;",
                                  "\tif( vs_sys_w->atck_cnt[0] ) pl_stand_ret( pl_w ) ;", NULL);
        RrRoutineRun res;
        CHECK(run_synth(0x0D, c1, "sp_a", &base_opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        CHECK(!run_synth(0x0D, c2, "sp_a", &base_opts, &res));
        free(c1);
        free(c2);
    }
    /* scr_work write/read */
    {
        char *c1 = make_shape_src("\tpl_w->timer0 = 5 ;\n\tscr_work.quake_level = 1 ;\n\tscr_work.quake_flag = 1 ;", "", NULL);
        char *c2 = make_shape_src("\tpl_w->timer0 = 5 ;\n\tscr_work.quake_level = 1 ;\n\tscr_work.quake_flag = 1 ;",
                                  "\tif( scr_work.quake_flag ) pl_stand_ret( pl_w ) ;", NULL);
        RrRoutineRun res;
        CHECK(run_synth(0x0D, c1, "sp_a", &base_opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        CHECK(!run_synth(0x0D, c2, "sp_a", &base_opts, &res));
        free(c1);
        free(c2);
    }
    /* file_defs macro expansion */
    {
        char *code = make_shape_src("\tpl_w->timer0 = T5 ;", "", NULL);
        StrMap fdefs;
        RrRunOpts opts = base_opts;
        RrRoutineRun res;
        smap_init(&fdefs);
        smap_set(&fdefs, "T5", smap_val_p("( 2 + 3 )"));
        opts.file_defs = &fdefs;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        CHECK(!run_synth(0x0D, code, "sp_a", &base_opts, &res));
        smap_free(&fdefs);
        free(code);
    }
    /* button read with presses=true */
    {
        char *code = make_shape_src("\tpl_w->timer0 = 5 ;", "\tif( pl_w->pl_sw_now & KEY_KICK ) pl_w->timer0 = 9 ;", NULL);
        RrRunOpts opts = base_opts;
        RrRoutineRun res;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        code_timing_log_clear();
        opts.presses = true;
        CHECK(!run_synth(0x0D, code, "sp_a", &opts, &res));
        CHECK(log_contains("presses buttons"));
        free(code);
    }
    /* act_st tested by main routine */
    {
        const char *main_s = "void pl0d_main( PLAYER_WORK *pl_w )\n{\n\tif( pl_w->act_st != N_SPECIAL ) pl_w->timer0 = 1 ;\n}\n";
        char *code = make_shape_src("\tpl_w->timer0 = 5 ;", "", main_s);
        RrRunOpts opts = base_opts;
        RrRoutineRun res;
        opts.main = "pl0d_main";
        opts.has_act_st = true;
        opts.act_st = 21;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        opts.act_st = 29;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, 1);
        routine_run_result_free(&res);
        opts.has_act_st = false;
        CHECK(!run_synth(0x0D, code, "sp_a", &opts, &res));
        free(code);
    }
    /* hit_stop set by main routine */
    {
        const char *main_s = "void pl0d_main( PLAYER_WORK *pl_w )\n{\n\tif( pl_w->routine_2 ) pl_w->hit_stop = 3 ;\n}\n";
        char *code = make_shape_src("\tpl_w->timer0 = 5 ;", "", main_s);
        RrRunOpts opts = base_opts;
        RrRoutineRun res;
        code_timing_log_clear();
        opts.main = "pl0d_main";
        CHECK(!run_synth(0x0D, code, "sp_a", &opts, &res));
        CHECK(log_contains("hit stop"));
        free(code);
    }
    /* Round9RunTests: press edge vs held button vs sw_renda_ck */
    {
        const char *init = "\tpl_w->timer0 = 5 ;";
        const char *edge = "\tif( pl_w->pl_sw_now & KEY_PUNCH ) pl_w->timer0 = 9 ;";
        const char *held4 = "\tif( pl_w->timer0 == 4 && ( pl_w->pl_sw_new & KEY_PUNCH ) ) pl_w->timer0 = 9 ;";
        const char *held3 = "\tif( pl_w->timer0 == 3 && ( pl_w->pl_sw_new & KEY_PUNCH ) ) pl_w->timer0 = 9 ;";
        const char *renda = "\tif( sw_renda_ck( pl_w ) ) pl_w->timer0 = 9 ;";
        char *c_edge1 = make_shape_src("\tpl_w->timer0 = 5 ;\n\tif( pl_w->pl_sw_now & KEY_PUNCH ) pl_w->timer0 = 9 ;", "", NULL);
        char *c_edge2 = make_shape_src(init, edge, NULL);
        char *c_held4 = make_shape_src(init, held4, NULL);
        char *c_held3 = make_shape_src(init, held3, NULL);
        char *c_renda1 = make_shape_src("\tpl_w->timer0 = 5 ;\n\tif( sw_renda_ck( pl_w ) ) pl_w->timer0 = 9 ;", "", NULL);
        char *c_renda2 = make_shape_src(init, renda, NULL);
        RrRoutineRun res;
        CHECK(!run_synth(0x0D, c_edge1, "sp_a", &base_opts, &res));
        CHECK(run_synth(0x0D, c_edge2, "sp_a", &base_opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        CHECK(!run_synth(0x0D, c_held4, "sp_a", &base_opts, &res));
        CHECK(run_synth(0x0D, c_held3, "sp_a", &base_opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        CHECK(!run_synth(0x0D, c_renda1, "sp_a", &base_opts, &res));
        CHECK(run_synth(0x0D, c_renda2, "sp_a", &base_opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        free(c_edge1);
        free(c_edge2);
        free(c_held4);
        free(c_held3);
        free(c_renda1);
        free(c_renda2);
    }
    /* Round9RunTests: sp_ok_ck with custom special cancel row */
    {
        const char *wait = "\tif( sp_ok_ck( pl_w ) ) pl_w->timer0 = 9 ;";
        char *c1 = make_shape_src("\tpl_w->timer0 = 5 ;", wait, NULL);
        char *c2 = make_shape_src("\tpl_w->timer0 = 5 ;\n\tpl_w->cancel_timer = 16 ;", wait, NULL);
        RrRunOpts opts = base_opts;
        int64_t ov[] = {0x0D};
        RrRoutineRun res;
        opts.has_act_st = true;
        opts.act_st = 21;
        CHECK(run_synth(0x0D, c1, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        routine_run_set_custom_sp_types_override(ov, 1, true);
        CHECK(run_synth(0x0D, c1, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        CHECK(!run_synth(0x0D, c2, "sp_a", &opts, &res));
        routine_run_set_custom_sp_types_override(NULL, 0, false);
        CHECK(run_synth(0x0D, c2, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        free(c1);
        free(c2);
    }
}

/* ---- Real-character runs under core hooks ---- */

static void test_real_runs(void)
{
    for (size_t i = 0; i < N_OF(RR_REAL_RUNS); i++) {
        const RrRealRunCase *c = &RR_REAL_RUNS[i];
        McSrc *src = load_char_src(c->char_id);
        StrMap consts = build_consts(c->char_id, src);
        StrMap fdefs = routine_run_file_defines(src->stripped);
        const FdPlDatCharData *data = get_data(c->char_id);
        RrRunOpts opts = routine_run_opts_default();
        RrRoutineRun res;
        bool ok = false;
        code_timing_log_clear();
        opts.has_level = c->has_level != 0;
        opts.level = c->level;
        opts.int_tables = &src->int_tables;
        opts.airborne = c->airborne;
        opts.has_freeze = c->has_freeze != 0;
        opts.freeze = c->freeze;
        opts.has_facing = c->has_facing != 0;
        opts.facing = c->facing;
        opts.main = c->main_fn;
        opts.has_sp_type = c->has_sp_type != 0;
        opts.sp_type = c->sp_type;
        opts.presses = c->presses != 0;
        opts.has_act_st = c->has_act_st != 0;
        opts.act_st = c->act_st;
        opts.file_defs = &fdefs;
        opts.has_routine_2 = c->has_r2 != 0;
        opts.routine_2 = c->r2;

        CHECK_INT_EQ(routine_run_run(&src->funcs, &src->tables, &consts, data, c->entry, &opts, &ok, &res), RS_OK);
        CHECK_INT_EQ(ok ? 1 : 0, c->want_ok);
        if (ok) {
            CHECK_INT_EQ(res.total, c->want_total);
            if (c->check_timing) {
                RrTimingPatch p;
                CHECK(routine_run_timing_from_run(&res, data, true, false, 0, &p));
                CHECK_INT_EQ(p.startup, c->want_st);
                CHECK_INT_EQ(p.active, c->want_act);
                CHECK_INT_EQ(p.active_hits, c->want_hits);
                CHECK_INT_EQ(p.recovery, c->want_rec);
            }
            routine_run_result_free(&res);
        }
        if (c->want_log_sub) {
            /* the refusal at grav_end's `hold_flag || -- timer1 < 0` names the operand the run does not hold */
            if (!strcmp(c->want_log_sub, "grav_end")) CHECK(log_contains_both("grav_end", "->hold_flag"));
            else CHECK(log_contains(c->want_log_sub));
        }
        if (c->forbid_log_sub) CHECK(!log_contains(c->forbid_log_sub));

        routine_run_defines_free(&fdefs);
        smap_free(&consts);
        code_timing_reader_caches_clear();
        move_catalog_src_free(src);
    }
}

/* ---- GuardedPassTests (4 full + direct hit_flag clear variant; HIT_RESET macro test is FX's) ---- */

static void test_guarded_pass(void)
{
    RrRunOpts base_opts = routine_run_opts_default();
    base_opts.has_level = true;
    base_opts.level = 0;

    CHECK_INT_EQ(ROUTINE_RUN_HIT_GUARDED, -127);

    /* guard test cuts timer */
    {
        char *code = make_shape_src("\tpl_w->timer0 = 20 ;", "\tif( pl_w->hit_flag & HR_GUARD ) pl_w->timer0 = 1 ;", NULL);
        RrRunOpts opts = base_opts;
        RrRoutineRun whiff, g5, g9;
        bool has_read_gt5 = false;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &whiff));
        CHECK_INT_EQ(whiff.total, 20);
        for (size_t i = 0; i < whiff.hit_reads.n; i++)
            if (whiff.hit_reads.v[i] > 5) has_read_gt5 = true;
        CHECK(has_read_gt5);
        routine_run_result_free(&whiff);

        opts.has_guard = true;
        opts.guard_tick = 5;
        opts.guard_stop = 3;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &g5));
        CHECK_INT_EQ(g5.total, 5);
        routine_run_result_free(&g5);

        opts.guard_tick = 9;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &g9));
        CHECK_INT_EQ(g9.total, 9);
        routine_run_result_free(&g9);
        free(code);
    }
    /* HR_HIT bit alone */
    {
        char *code = make_shape_src("\tpl_w->timer0 = 20 ;", "\tif( pl_w->hit_flag & HR_HIT ) pl_w->timer0 = 1 ;", NULL);
        RrRunOpts opts = base_opts;
        RrRoutineRun res;
        opts.has_guard = true;
        opts.guard_tick = 5;
        opts.guard_stop = 3;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        free(code);
    }
    /* without hit_flag test */
    {
        char *code = make_shape_src("\tpl_w->timer0 = 20 ;", "", NULL);
        RrRunOpts opts = base_opts;
        RrRoutineRun whiff, g5;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &whiff));
        CHECK_INT_EQ(whiff.hit_reads.n, 0);
        opts.has_guard = true;
        opts.guard_tick = 5;
        opts.guard_stop = 3;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &g5));
        CHECK_INT_EQ(g5.total, whiff.total);
        routine_run_result_free(&whiff);
        routine_run_result_free(&g5);
        free(code);
    }
    /* direct clear of hit_flag after guard poisons hit_flag (HIT_RESET macro re-arm belongs to FX) */
    {
        char *code = make_shape_src("\tpl_w->timer0 = 20 ;",
                                    "\tif( pl_w->hit_flag ){ pl_w->hit_flag = 0 ; }\n"
                                    "\tif( pl_w->timer0 == 10 && pl_w->hit_flag ) pl_w->timer0 = 1 ;",
                                    NULL);
        RrRunOpts opts = base_opts;
        RrRoutineRun whiff, g5;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &whiff));
        CHECK_INT_EQ(whiff.total, 20);
        routine_run_result_free(&whiff);
        opts.has_guard = true;
        opts.guard_tick = 5;
        opts.guard_stop = 3;
        CHECK(!run_synth(0x0D, code, "sp_a", &opts, &g5));
        free(code);
    }
    /* rr_c_hit_reset smoke check (never installed in core, Part 8) */
    {
        CalcVal out = calc_int(7);
        CHECK_INT_EQ(rr_c_hit_reset(NULL, NULL, NULL, NULL, 0, &out), RS_OK);
        CHECK_INT_EQ(out.kind, CV_NONE);
    }
}

static void test_void_pointer_locals(void)
{
    char *code = make_shape_src("\tpl_w->timer0 = 4 ;",
                                "\tvoid *unused, *alias = pl_w ;\n"
                                "\tunused = alias ;\n"
                                "\tif( unused == 0 ) pl_w->timer0 = 1 ;", NULL);
    RrRoutineRun res;
    CHECK(run_synth(0x0D, code, "sp_a", NULL, &res));
    CHECK_INT_EQ(res.total, 4);
    routine_run_result_free(&res);
    free(code);
}

static void test_explicit_held_switch(void)
{
    char *code = make_shape_src("\tpl_w->timer0 = 20 ;",
                                "\tif( pl_w->timer0 == 2 && ( pl_w->pl_sw_new & 0x0800 ) ) pl_w->timer0 = 1 ;", NULL);
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun res;
    CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 20);
    routine_run_result_free(&res);
    opts.has_held_switch = true;
    opts.held_switch = 0x0800;
    CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 19);
    routine_run_result_free(&res);
    free(code);
}

static void test_preview_whiff_helpers(void)
{
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun res;
    const char *cases[] = {
        "PLAYER_WORK *em = pl_catch_ck( pl_w ); if( em ) pl_w->timer0 = 1 ;",
        "PLAYER_WORK *em = pl_catch_ck2( pl_w ); if( em != 0 ) pl_w->timer0 = 1 ;",
        "armor_set( pl_w, 10, 30, 60 ); if( pl_w->armor_timer != 10 || pl_w->armor_hit_flag || pl_w->armor_cnt || pl_w->armor_time != 30 || pl_w->armor_max != 60 ) pl_w->timer0 = 1 ;",
        "Timer_Gauge_Set( pl_w, &pl_w->timer0, 0 ); scr_excep_clr();",
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        char *code = make_shape_src("pl_w->timer0 = 4 ;", cases[i], NULL);
        opts.preview = false;
        CHECK(!run_synth(0x0D, code, "sp_a", &opts, &res));
        routine_run_result_free(&res);
        opts.preview = true;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, 4);
        routine_run_result_free(&res);
        free(code);
    }
    char *code = make_shape_src("pl_w->timer0 = 4 ;", "armor_set( pl_w, 10, 0, 0 ); if(pl_w->armor_time != 50 || pl_w->armor_max != 60) pl_w->timer0 = 1;", NULL);
    opts.preview_source_root = test_root();
    CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 4);
    routine_run_result_free(&res);
    opts.preview_source_root = "nonexistent-test-root";
    CHECK(!run_synth(0x0D, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
}

static void test_preview_direct_flash(void)
{
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun res;
    const char *calls[] = {"pl_hyper_flash( pl_w, 0, 1 );", "pl_hyper_flash3( pl_w, 0 );"};
    opts.has_freeze = true;
    opts.freeze = 5;
    for (size_t i = 0; i < sizeof calls / sizeof *calls; i++) {
        StrBuf init;
        sb_init(&init);
        sb_printf(&init, "pl_w->timer0 = 4 ; %s", calls[i]);
        char *code = make_shape_src(init.s, "if( pl_w->hyper_bg != 1 || pl_w->hyper_bg_tm != 16 ) pl_w->timer0 = 1 ;", NULL);
        opts.preview = false;
        CHECK(!run_synth(0x0D, code, "sp_a", &opts, &res));
        routine_run_result_free(&res);
        opts.preview = true;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, 4);
        CHECK_INT_EQ(res.freeze_ticks.n, 5);
        routine_run_result_free(&res);
        free(code);
        sb_free(&init);
    }
}

static void test_preview_fabs(void)
{
    RrHooks hooks, *saved = routine_run_hooks();
    routine_run_hooks_init(&hooks, RR_STAGE_FLOAT);
    routine_run_set_hooks(&hooks);
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun res;
    char *code = make_shape_src("pl_w->timer0 = 4 ; pl_w->spd.x = -2.5f ;",
                                "if( fabs( pl_w->spd.x ) != 2.5 ) pl_w->timer0 = 1 ;", NULL);
    CHECK(!run_synth(0x0D, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    opts.preview = true;
    CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 4);
    routine_run_result_free(&res);
    free(code);
    routine_run_set_hooks(saved);
    routine_run_hooks_free(&hooks);
}

static void test_preview_chain_pointer_tables(void)
{
    const char *tables = "static Sint8 lp_tbl[4] = { 1, 2, 0, 2 };\n"
                         "static Sint8 hp_tbl[4] = { -1, -1, -1, 2 };\n"
                         "static Sint8 *atck_tbl[2] = { lp_tbl, hp_tbl };\n"
                         "static Sint8 *nml_tbl[2] = { lp_tbl, missing };\n"
                         "static Sint8 *jump_tbl[2] = { lp_tbl, hp_tbl };\n"
                         "static Sint8 *nml_atck_tbl[2] = { lp_tbl, hp_tbl };\n"
                         "static Sint8 *jump_atck_tbl[2] = { hp_tbl, lp_tbl };\n";
    StrMap nums = csrc_parse_int_tables(tables);
    StrMap pointers = csrc_parse_chain_ptr_tables(tables, &nums);
    SmapVal value;
    CHECK(!smap_get(&nums, "atck_tbl", NULL));
    CHECK(smap_get(&pointers, "atck_tbl", &value));
    CHECK(!smap_get(&pointers, "nml_tbl", NULL));
    CHECK(smap_get(&pointers, "jump_tbl", NULL));
    CHECK(smap_get(&pointers, "nml_atck_tbl", NULL));
    CHECK(smap_get(&pointers, "jump_atck_tbl", NULL));
    if (smap_get(&pointers, "atck_tbl", &value)) {
        smap_set(&nums, "atck_tbl", value);
        RrRunOpts opts = routine_run_opts_default();
        RrRoutineRun res;
        opts.preview = true;
        opts.int_tables = &nums;
        char *code = make_shape_src("pl_w->timer0 = 4 ;",
            "pl_w->chain_tbl = atck_tbl[1]; if( atck_tbl[1][0] != -1 ) pl_w->timer0 = 1 ;", NULL);
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, 4);
        routine_run_result_free(&res);
        free(code);
        smap_del(&nums, "atck_tbl");
    }
    csrc_int_tables_free(&pointers);
    csrc_int_tables_free(&nums);
}

static void test_preview_beat_pointer_tables(void)
{
    static const struct {const char *data; bool valid;} cases[] = {
        {"static Sint16 script[] = {0xff, 0x1c, 0x10, 0xff, 0x04, 0x7fff};",true},
        {"static Sint16 script[] = {0xff, 0x1c, 0x10};",false},
        {"static Sint16 script[] = {0xff, 0x7fff};",false},
        {"static Sint16 script[] = {0x100, 0x1c, 0x7fff};",false},
        {"static Sint16 script[] = {0xff, 32, 0x7fff};",false},
        {"static Sint16 script[] = {0xff, 0, 0, 0xff, 0, 0x7fff};",false},
        {"static Sint16 script[] = {0xff, 0, 0x7fff, 0xff, 0, 0x7fff};",false},
        {"static Uint16 script[] = {0xff, 0, 0x7fff};",false},
    };
    for(size_t i=0;i<sizeof cases/sizeof *cases;i++) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb,"%s\nstatic Sint16 *cpu_beat_tbl[4] = {script, script, script, script};",cases[i].data);
        StrMap nums=csrc_parse_int_tables(sb.s), ptrs=csrc_parse_chain_ptr_tables(sb.s,&nums);
        CHECK(smap_get(&ptrs,"cpu_beat_tbl",NULL)==cases[i].valid);
        csrc_int_tables_free(&ptrs);
        csrc_int_tables_free(&nums);
        sb_free(&sb);
    }
}

static void test_preview_goto(void)
{
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun res;
    char *code = make_shape_src("pl_w->timer0 = 99; goto enter; if(0) { pl_w->timer0 = 88; enter: pl_w->timer0 = 3; }", "", NULL);
    CHECK(!run_synth(0x0D, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    opts.preview = true;
    CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 3);
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("pl_w->timer0 = 4;", "if(pl_w->timer0 >= 3) goto skip; pl_w->timer0 = 1; skip: ;", NULL);
    CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 3);
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("goto inner; while(0) { inner: pl_w->timer0 = 3; }", "", NULL);
    CHECK(!run_synth(0x0D, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
}

static void test_preview_integer_pointers(void)
{
    const char *tables = "static Sint32 rates[4] = { 7, 0xfffffffe, 5, 3 };\n"
                         "static Sint16 offsets[3] = { 9, 0xfffe, 4 };\n"
                         "static Sint8 chain[4] = { 4, 0xff, 6, 2 };\n"
                         "const Uint8 levels[4] = { 255, 4, 6, 2 };\n";
    const char *init = "Sint32 *p; Sint16 *q; Sint32 first; p = rates; p += 1; q = &offsets[1]; "
                       "first = *p++; pl_w->timer0 = first + *p + *q + q[1];";
    char *code = make_shape_src(init, "", tables);
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun res;
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    opts.preview = true;
    CHECK(run_synth(0x0d, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 5);
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("const Uint8 *p; p = &levels[0]; "
                          "if (*p++ == 255 && *p == 4) pl_w->timer0 = *p + p[1];", "", tables);
    CHECK(run_synth(0x0d, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 10);
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("Sint8 *p = levels; pl_w->timer0 = *p;", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("Uint8 *p = chain; pl_w->timer0 = *p;", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("Sint32 *p = &rates[4]; pl_w->timer0 = *p;", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("Sint32 *p = rates; p--; pl_w->timer0 = 3;", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("Sint16 *p = rates; pl_w->timer0 = *p;", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("Sint32 *p = &rates[pl_w->timer1]; pl_w->timer0 = *p;", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);

    code = make_shape_src("Sint8 *p; p = &chain[1]; pl_w->chain_tbl = p; "
                          "if(!pl_w->chain_tbl || pl_w->chain_tbl == NULL || pl_w->chain_tbl != p) return; "
                          "pl_w->timer0 = *pl_w->chain_tbl + pl_w->chain_tbl[1];", "", tables);
    CHECK(run_synth(0x0d, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 5);
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("Sint16 *p = chain; pl_w->timer0 = *p;", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("Sint8 *p = &chain[4]; pl_w->timer0 = *p;", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);

    code = make_shape_src("pl_w->chain_tbl = chain; pl_w->chain_tbl = NULL; "
                          "if(!pl_w->chain_tbl) pl_w->timer0 = 3;", "", tables);
    CHECK(run_synth(0x0d, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 3);
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("pl_w->chain_tbl = rates; pl_w->timer0 = 3;", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("pl_w->chain_tbl = chain; pl_w->chain_tbl[0] = 3; pl_w->timer0 = 3;", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("pl_w->chain_tbl = chain; pl_w->timer0 = pl_w->chain_tbl[4];", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("Sint8 *p = 1; pl_w->timer0 = 3;", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
    code = make_shape_src("pl_w->chain_tbl = chain; pl_w->chain_tbl = pl_w->timer1; "
                          "if(!pl_w->chain_tbl) pl_w->timer0 = 3;", "", tables);
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);

    const char *aliases = "static Sint32 a[8] = { 0,1,2,3,4,5,6,7 };\n"
                          "static Sint32 b[8] = { 7,6,5,4,3,2,1,0 };\n"
                          "static Sint32 *tornado_spd_tbl[2] = { a, b };\n"
                          "static Sint16 c[12] = { 0,1,2,3,4,5,6,7,8,9,10,11 };\n"
                          "static Sint32 *smash_spd_tbl[2] = { c, c };\n";
    StrMap nums = csrc_parse_int_tables(aliases);
    StrMap ptrs = csrc_parse_chain_ptr_tables(aliases, &nums);
    SmapVal v;
    CHECK(smap_get(&ptrs, "tornado_spd_tbl", &v));
    CHECK(!smap_get(&ptrs, "smash_spd_tbl", NULL));
    if (smap_get(&ptrs, "tornado_spd_tbl", &v)) {
        smap_set(&nums, "tornado_spd_tbl", v);
        opts.int_tables = &nums;
        code = make_shape_src("Sint32 *p = tornado_spd_tbl[1]; p += 2; pl_w->timer0 = *p;", "", NULL);
        CHECK(run_synth(0x0d, code, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, 5);
        routine_run_result_free(&res);
        free(code);
        smap_del(&nums, "tornado_spd_tbl");
    }
    csrc_int_tables_free(&ptrs);
    csrc_int_tables_free(&nums);
}

static void test_preview_nested_return(void)
{
    const char *helper = "static int inner( PLAYER_WORK *pl_w )\n{\n return 5;\n}\n"
                         "static int outer( PLAYER_WORK *pl_w )\n{\n return inner(pl_w);\n}\n";
    char *code = make_shape_src("pl_w->timer0 = outer(pl_w);", "", helper);
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun res;
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    opts.preview = true;
    CHECK(run_synth(0x0d, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 5);
    routine_run_result_free(&res);
    free(code);
}

static void test_preview_entry_range(void)
{
    RrHooks hooks, *saved = routine_run_hooks();
    routine_run_hooks_init(&hooks, RR_STAGE_FLOAT);
    routine_run_set_hooks(&hooks);
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun res;
    char *code = make_shape_src("pl_w->timer0 = 4 ; if( pl_far_ck( pl_w, 5.0f ) ) pl_w->timer0 = 7 ;", "", NULL);
    opts.normal_init = "a_init";
    opts.preview = true;
    CHECK(!run_synth(0x0D, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    for (unsigned range = 1; range <= 2; range++) {
        opts.preview_range = range;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, range == 1 ? 4 : 7);
        routine_run_result_free(&res);
    }
    free(code);
    code = make_shape_src("pl_w->timer0 = 4 ; if( pl_far_xy_ck( pl_w, 5.0f, 10.0f ) ) pl_w->timer0 = 7 ;", "", NULL);
    for (unsigned range = 1; range <= 2; range++) {
        opts.preview_range = range;
        CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
        CHECK_INT_EQ(res.total, range == 1 ? 4 : 7);
        routine_run_result_free(&res);
    }
    free(code);
    code = make_shape_src("pl_w->timer0 = 4 ;", "if( pl_far_ck( pl_w, 5.0f ) ) pl_w->timer0 = 1 ;", NULL);
    CHECK(!run_synth(0x0D, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
    routine_run_set_hooks(saved);
    routine_run_hooks_free(&hooks);
}

static void test_preview_jump_physics(void)
{
    RrHooks hooks, *saved = routine_run_hooks();
    routine_run_hooks_init(&hooks, RR_STAGE_FLOAT);
    routine_run_set_hooks(&hooks);
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun res;
    opts.preview = true;
    opts.preview_jump = true;
    opts.preview_source_root = test_root();
    opts.airborne = 1;
    opts.has_facing = true;
    opts.facing = 1;
    opts.has_act_st = true;
    opts.act_st = 20;
    /* Hulk's neutral row in chrmove.c: 2048 / -96. The two calls
     * must move only once, with position updated before velocity. */
    char *code = make_shape_src("pl_w->timer0 = 4 ;",
        "pl_jump_move( pl_w ); pl_jump_move( pl_w ); pl_sjump_top_ck( pl_w );"
        "if( pl_w->timer0 == 4 && ( pl_w->pos.y != 2048 * 2.142857f / 256.0f ||"
        "pl_w->spd.y != 2048 * 2.142857f / 256.0f + -96 * 2.142857f / 256.0f ) ) pl_w->timer0 = 1 ;", NULL);
    CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 4);
    routine_run_result_free(&res);
    free(code);
    /* y after nine steps is -44, crossing the normal whiff threshold
     * of -20 dots, whereas ground level was crossed on step five. */
    code = make_shape_src("pl_w->timer0 = 100 ; pl_w->pos.y = 10.0f ; pl_w->spd.y = -2.0f ; pl_w->acc.y = -1.0f ;",
        "pl_jump_move( pl_w ); pl_jump_move( pl_w ); if( pl_land_ck( pl_w ) ) pl_land_set( pl_w );", NULL);
    CHECK(run_synth(0x0D, code, "sp_a", &opts, &res));
    CHECK_INT_EQ(res.total, 9);
    routine_run_result_free(&res);
    opts.preview = false;
    CHECK(!run_synth(0x0D, code, "sp_a", &opts, &res));
    routine_run_result_free(&res);
    free(code);
    routine_run_set_hooks(saved);
    routine_run_hooks_free(&hooks);
}

static void test_preview_freeze(void)
{
    char *code = make_shape_src("\tpl_w->timer0 = 20 ;\n\tpl_hyper_start( pl_w ) ;", "", NULL);
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun ordinary, preview;
    opts.has_freeze = true;
    opts.freeze = 5;
    CHECK(run_synth(0x0D, code, "sp_a", &opts, &ordinary));
    opts.preview = true;
    CHECK(run_synth(0x0D, code, "sp_a", &opts, &preview));
    CHECK_INT_EQ(ordinary.freeze_ticks.n, 0);
    CHECK_INT_EQ(preview.freeze_ticks.n, 5);
    CHECK_INT_EQ(preview.total, ordinary.total);
    CHECK_INT_EQ(preview.ticks.n, ordinary.ticks.n);
    CHECK_INT_EQ(preview.uncounted.n, ordinary.uncounted.n);
    for (size_t i = 0; i < preview.freeze_ticks.n && preview.ticks.n; i++) {
        CHECK_INT_EQ(preview.freeze_ticks.v[i].tick, 1);
        CHECK_INT_EQ(preview.freeze_ticks.v[i].row, preview.ticks.v[0].row);
    }
    routine_run_result_free(&ordinary);
    routine_run_result_free(&preview);
    free(code);
}

static void test_preview_hold_row(void)
{
    const FdPlDatCharData *data = get_data(0x0d);
    int64_t row = -1;
    CHECK(frame_data_map_get(&data->start, frame_data_ga_key(21, 0), &row));
    CHECK(row >= 0 && (size_t)row < data->rows.n);
    if (row < 0 || (size_t)row >= data->rows.n) return;
    CGFrame *f = &cached_data[0x0d]->rows.v[row];
    int64_t saved = f->ctr;
    f->ctr = 255;
    char *code = make_shape_src("\tpl_w->timer0 = 20 ;", "", NULL);
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun run = {0};
    CHECK(!run_synth(0x0d, code, "sp_a", &opts, &run));
    routine_run_result_free(&run);
    opts.preview = true;
    CHECK(run_synth(0x0d, code, "sp_a", &opts, &run));
    CHECK_INT_EQ(run.total, 20);
    CHECK_INT_EQ(run.ticks.n, 20);
    for (size_t i = 0; i < run.ticks.n; i++) CHECK_INT_EQ(run.ticks.v[i].row, row);
    routine_run_result_free(&run);
    f->ctr = saved;
    free(code);
}

static void test_gamma_crush_preview(void)
{
    McSrc *src = load_char_src(0x0D);
    StrMap consts = build_consts(0x0D, src);
    StrMap defs = routine_run_file_defines(src->stripped);
    RrHooks full, *saved = routine_run_hooks();
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun res;
    bool ok = false;
    routine_run_hooks_init(&full, RR_STAGE_FULL);
    routine_run_set_hooks(&full);
    opts.preview = true;
    opts.has_freeze = true;
    opts.freeze = 45;
    opts.has_facing = true;
    opts.facing = 1;
    opts.airborne = 0;
    opts.main = "pl0d_main";
    opts.int_tables = &src->int_tables;
    opts.file_defs = &defs;
    CHECK_INT_EQ(routine_run_run(&src->funcs, &src->tables, &consts, get_data(0x0D), "sp_crush",
                                 &opts, &ok, &res), RS_OK);
    CHECK(!ok); /* neutral direction would require opponent position */
    routine_run_result_free(&res);
    opts.has_held_switch = true;
    opts.held_switch = 0x0800;
    CHECK_INT_EQ(routine_run_run(&src->funcs, &src->tables, &consts, get_data(0x0D), "sp_crush",
                                 &opts, &ok, &res), RS_OK);
    CHECK(ok);
    CHECK_INT_EQ(res.total, 149);
    CHECK_INT_EQ(res.ticks.n, 149);
    CHECK_INT_EQ(res.freeze_ticks.n, 45);
    CHECK_INT_EQ(res.states.n, 4);
    if (res.states.n == 4) {
        const int anims[] = {0, 1, 4, 5};
        const int ticks[] = {1, 50, 99, 134};
        for (size_t i = 0; i < 4; i++) {
            CHECK_INT_EQ(res.states.v[i].group, 22);
            CHECK_INT_EQ(res.states.v[i].anim, anims[i]);
            CHECK_INT_EQ(res.states.v[i].tick, ticks[i]);
        }
    }
    routine_run_result_free(&res);
    routine_run_set_hooks(saved);
    routine_run_hooks_free(&full);
    routine_run_defines_free(&defs);
    smap_free(&consts);
    code_timing_reader_caches_clear();
    move_catalog_src_free(src);
}

void suite_routine_run(void)
{
    RrHooks core_hooks;
    calc_root_set(test_root());
    routine_run_hooks_init(&core_hooks, RR_STAGE_CORE);
    routine_run_set_hooks(&core_hooks);

    test_gamma_charge();
    test_countdowns();
    test_code_timer_forms();
    test_synth_none();
    test_entry_for();
    test_timing_from_run();
    test_main_routines();
    test_shapes_and_round9_synth();
    test_real_runs();
    test_guarded_pass();
    test_void_pointer_locals();
    test_explicit_held_switch();
    test_preview_whiff_helpers();
    test_preview_direct_flash();
    test_preview_fabs();
    test_preview_chain_pointer_tables();
    test_preview_beat_pointer_tables();
    test_preview_goto();
    test_preview_integer_pointers();
    test_preview_nested_return();
    test_preview_entry_range();
    test_preview_jump_physics();
    test_preview_freeze();
    test_preview_hold_row();
    test_gamma_crush_preview();

    routine_run_set_hooks(NULL);
    routine_run_hooks_free(&core_hooks);
    for (int i = 0; i < 256; i++) {
        if (cached_data[i]) {
            frame_data_free(cached_data[i]);
            free(cached_data[i]);
            cached_data[i] = NULL;
        }
    }
}
