/* test_routine_run_effects: FX-stage tests ported from tools/move_editor/test_routine_run_effects.py
 * (DhalsimFlameTests, ProtonCannonTests, NoneTests, AnchoredTests, ListTests) plus the FX-stage tests
 * left by RR2 (GuardedPassTests.test_a_re_arm_after_the_guard_makes_hit_flag_not_known, SHL37_02_LW
 * in shl37_02.lw_macros, and Magneto 26:sp_field LP/HP shot_box_tick/shot_box_pending). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "code_timing.h"
#include "frame_data.h"
#include "move_catalog_src.h"
#include "routine_run.h"
#include "routine_run_effects.h"
#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "test.h"
#include "util.h"

void suite_routine_run_effects(void);

#include "routine_run_effects_cases.inc"

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

static FdPlDatCharData *fx_cached_data[256];

static const FdPlDatCharData *fx_get_data(int cid)
{
    if (!fx_cached_data[cid]) {
        char *err = NULL;
        fx_cached_data[cid] = util_xcalloc(1, sizeof *fx_cached_data[cid]);
        if (frame_data_load_char_binary(test_root(), cid, NULL, fx_cached_data[cid], &err) != FD_OK) {
            util_die("load_char_binary %02x: %s", cid, err ? err : "?");
        }
    }
    return fx_cached_data[cid];
}

static StrMap fx_build_consts(int cid, const McSrc *src)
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

static McSrc *fx_load_src(int cid)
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

static bool fx_run_char(int cid, const char *entry, int level, bool use_main, bool has_facing, int facing, int8_t airborne,
                        RrRoutineRun *out)
{
    McSrc *src = fx_load_src(cid);
    StrMap consts = fx_build_consts(cid, src);
    StrMap fdefs = routine_run_file_defines(src->stripped);
    const FdPlDatCharData *data = fx_get_data(cid);
    RrRunOpts opts = routine_run_opts_default();
    char main_buf[32];
    bool ok = false;
    RrStatus st;

    opts.has_level = true;
    opts.level = level;
    opts.int_tables = &src->int_tables;
    opts.airborne = airborne;
    if (has_facing) {
        opts.has_facing = true;
        opts.facing = facing;
    }
    if (use_main) {
        snprintf(main_buf, sizeof main_buf, "pl%02x_main", cid);
        opts.main = main_buf;
    }
    opts.file_defs = &fdefs;

    st = routine_run_run(&src->funcs, &src->tables, &consts, data, entry, &opts, &ok, out);
    CHECK_INT_EQ(st, RS_OK);
    routine_run_defines_free(&fdefs);
    smap_free(&consts);
    code_timing_reader_caches_clear();
    move_catalog_src_free(src);
    return ok;
}

static bool fx_log_has_text(const char *sub)
{
    for (size_t i = 0; i < code_timing_unknown_log.n; i++) {
        if (strstr(code_timing_unknown_log.v[i].text, sub)) return true;
    }
    return false;
}

static bool fx_log_has_name(const char *name)
{
    for (size_t i = 0; i < code_timing_unknown_log.n; i++) {
        if (!strcmp(code_timing_unknown_log.v[i].name, name)) return true;
    }
    return false;
}

/* ---- DhalsimFlameTests + ProtonCannonTests + 26:sp_field ---- */

static void test_real_fx_runs(void)
{
    for (size_t i = 0; i < N_OF(RRX_REAL_CASES); i++) {
        const RrxRealCase *c = &RRX_REAL_CASES[i];
        RrRoutineRun res;
        bool ok = fx_run_char(c->char_id, c->entry, c->level, c->use_main != 0, c->has_facing != 0, c->facing, c->airborne, &res);
        CHECK(ok);
        if (!ok) continue;
        CHECK_INT_EQ(res.total, c->want_total);
        CHECK_INT_EQ(res.spawns.n, c->want_nspawns);
        for (size_t j = 0; j < c->want_nspawns && j < res.spawns.n; j++) {
            CHECK_INT_EQ(res.spawns.v[j].tick, c->want_spawns[j]);
        }
        CHECK_INT_EQ(res.shot_box_tick.known ? 1 : 0, c->want_has_shot_box);
        if (c->want_has_shot_box) CHECK_INT_EQ(res.shot_box_tick.v, c->want_shot_box);
        CHECK_INT_EQ(res.shot_box_pending ? 1 : 0, c->want_pending);
        CHECK_INT_EQ(res.resets.n, c->want_nresets);
        CHECK_INT_EQ(res.has_shot_hits ? 1 : 0, c->want_has_shot_hits);
        if (c->want_has_shot_hits) {
            CHECK_INT_EQ(res.shot_hits.n, c->want_nshot_hits);
            if (res.shot_hits.n > 0) {
                CHECK_INT_EQ(res.shot_hits.v[0].tick, c->want_hit0_tick);
                CHECK(res.shot_hits.v[0].atck_no.known);
                CHECK_INT_EQ(res.shot_hits.v[0].atck_no.v, c->want_hit0_atck);
            }
        }
        if (c->check_timing) {
            RrTimingPatch p;
            CHECK(routine_run_timing_from_run(&res, fx_get_data(c->char_id), true, true, 1, &p));
            CHECK_INT_EQ(p.startup, c->want_st);
            CHECK_INT_EQ(p.recovery, c->want_rec);
        }
        routine_run_result_free(&res);
    }
}

static void test_dhalsim_details(void)
{
    RrRoutineRun res;
    bool ok = fx_run_char(0x25, "sp_frei", 0, true, true, 1, 0, &res);
    CHECK(ok);
    if (!ok) return;

    /* test_the_flame_is_not_a_state_of_the_move */
    CHECK_INT_EQ(res.states.n, 1);
    if (res.states.n == 1) {
        CHECK_INT_EQ(res.states.v[0].group, 21);
        CHECK_INT_EQ(res.states.v[0].anim, 1);
    }

    /* test_the_flame_reads_hit_box_no_as_zero_and_the_trace_says_so */
    {
        size_t nreads = 0;
        int32_t first_tick = -1;
        bool all_shl = true;
        for (size_t i = 0; i < res.trace.n; i++) {
            if (!strcmp(res.trace.v[i].field, "hit_box_no")) {
                if (first_tick < 0) first_tick = res.trace.v[i].tick;
                if (!util_startswith(res.trace.v[i].func, "shl25_01")) all_shl = false;
                nreads++;
            }
        }
        CHECK(nreads > 0);
        CHECK_INT_EQ(first_tick, 25);
        CHECK(all_shl);
    }
    routine_run_result_free(&res);
}

/* ---- ProtonCannonTests helpers + AnchoredTests + SHL37_02_LW ---- */

static void test_helpers_and_anchored(void)
{
    /* test_a_given_up_file_keeps_a_constant_it_already_wrote */
    const IntVec *cw_ready = routine_run_effects_const_writes("shl2e_03", "ready_flag");
    const IntVec *cw_r1 = routine_run_effects_const_writes("shl2e_03", "routine_1");
    CHECK(cw_ready != NULL);
    if (cw_ready) {
        CHECK_INT_EQ(cw_ready->n, 1);
        if (cw_ready->n == 1) CHECK_INT_EQ(cw_ready->v[0], 1);
    }
    CHECK(cw_r1 == NULL);

    /* test_the_address_of_tlocal_0_is_the_local_work + test_not_of_a_held_pointer_is_0 */
    {
        StrMap empty;
        RrRunOpts opts = routine_run_opts_default();
        RrMachine *m;
        CalcMap *vars;
        CalcVal out = calc_none();
        smap_init(&empty);
        m = rr_machine_new(&empty, &empty, &empty, fx_get_data(0x2E), &opts, routine_run_hooks());
        vars = calc_map_new();
        calc_map_set(vars, calc_sym("pl_w"), routine_run_val_work(m->fighter));
        CHECK_INT_EQ(routine_run_ev_text(m, "( PL2E_LOCAL_W * )&pl_w->tlocal[0]", vars, NULL, &out), RS_OK);
        CHECK_INT_EQ(out.kind, CV_LOCAL);
        if (out.kind == CV_LOCAL) CHECK(out.u.local->work == m->fighter);

        calc_map_set(vars, calc_sym("ew"), routine_run_val_work(routine_run_work_new(m->arena, calc_sym("ew"), NULL)));
        CHECK_INT_EQ(routine_run_ev_text(m, "!ew", vars, NULL, &out), RS_OK);
        CHECK_INT_EQ(out.kind, CV_INT);
        CHECK_INT_EQ(out.u.i, 0);

        calc_map_free(vars);
        rr_machine_free(m);
        smap_free(&empty);
    }

    /* AnchoredTests */
    {
        const RrxFile *f1 = routine_run_effects_file("shl25_01");
        const RrxFile *f3 = routine_run_effects_file("shl25_03");
        CHECK(f1 != NULL && f1->anchored);
        CHECK(f3 != NULL && f3->anchored);
    }
    for (size_t i = 0; i < N_OF(RRX_ANCHOR_CASES); i++) {
        CHECK_INT_EQ(routine_run_effects_anchored(RRX_ANCHOR_CASES[i].text) ? 1 : 0, RRX_ANCHOR_CASES[i].want);
    }

    /* Round9RunTests.test_item6 (FX portion: SHL37_02_LW macro discovered from include/pl37_def.h / src/shl37_02.c) */
    {
        const RrxFile *f37 = routine_run_effects_file("shl37_02");
        CHECK(f37 != NULL);
        if (f37) CHECK(calc_set_has(f37->lw_macros, calc_sym("SHL37_02_LW")));
    }
}

/* ---- NoneTests (3) ---- */

static void test_none_cases(void)
{
    /* test_an_effect_whose_position_decides_gives_none_and_a_reason */
    {
        RrxFile *f = (RrxFile *)routine_run_effects_file("shl25_01");
        bool saved = f->anchored;
        RrRoutineRun res;
        f->anchored = false;
        code_timing_log_clear();
        CHECK(!fx_run_char(0x25, "sp_frei", 0, true, true, 1, 0, &res));
        CHECK(fx_log_has_text("scr_in_x_ck"));
        CHECK(fx_log_has_text("ef_end_flag"));
        f->anchored = saved;
    }

    /* test_an_unreadable_effect_routine_gives_none */
    {
        RrxFile *f = (RrxFile *)routine_run_effects_file("shl25_03");
        const StrMap *saved = f->funcs;
        StrMap reduced;
        RrRoutineRun res;
        smap_copy(&reduced, saved);
        smap_del(&reduced, "shl25_03_move");
        f->funcs = &reduced;
        code_timing_log_clear();
        CHECK(!fx_run_char(0x25, "sp_brast", 0, true, true, 1, 0, &res));
        CHECK(fx_log_has_name("shl25_03"));
        f->funcs = saved;
        smap_free(&reduced);
    }

    /* test_without_the_effect_run_the_wait_reads_none_as_in_stage_4_3a */
    {
        RrHooks *prev = routine_run_hooks();
        RrHooks core_only;
        RrRoutineRun res;
        routine_run_hooks_init(&core_only, RR_STAGE_CORE);
        routine_run_set_hooks(&core_only);
        CHECK(!fx_run_char(0x25, "sp_frei", 0, true, true, 1, 0, &res));
        routine_run_set_hooks(prev);
        routine_run_hooks_free(&core_only);
    }
}

/* ---- ListTests ---- */

static void test_list_ops(void)
{
    StrMap empty;
    RrRunOpts opts = routine_run_opts_default();
    RrMachine *m;
    RrxFx *fx;
    const RrxFile *f = routine_run_effects_file("shl25_01");
    RrWork *w[5];
    RrxWorkVec alive = {0};

    smap_init(&empty);
    m = rr_machine_new(&empty, &empty, &empty, fx_get_data(0x25), &opts, routine_run_hooks());
    fx = rrx_fx(m);
    for (int i = 0; i < 5; i++) {
        char buf[8];
        snprintf(buf, sizeof buf, "w%d", i);
        w[i] = rrx_work_new(m, calc_sym(buf), f, RRX_W_SHL);
    }

    CHECK_INT_EQ(rrx_link(fx, w[0], NULL, RRX_LIST_TOP), RS_OK);
    CHECK_INT_EQ(rrx_link(fx, w[1], NULL, RRX_LIST_TOP), RS_OK);     /* w1 w0 */
    CHECK_INT_EQ(rrx_link(fx, w[2], w[1], RRX_LIST_BEHIND), RS_OK);  /* w1 w2 w0 */
    CHECK_INT_EQ(rrx_link(fx, w[3], w[0], RRX_LIST_BEFORE), RS_OK);  /* w1 w2 w3 w0 */
    rrx_alive(fx, &alive);
    CHECK_INT_EQ(alive.n, 4);
    CHECK_STR_EQ(alive.v[0]->name, "w1");
    CHECK_STR_EQ(alive.v[1]->name, "w2");
    CHECK_STR_EQ(alive.v[2]->name, "w3");
    CHECK_STR_EQ(alive.v[3]->name, "w0");

    rrx_unlink(fx, w[2]);
    rrx_alive(fx, &alive);
    CHECK_INT_EQ(alive.n, 3);
    CHECK_STR_EQ(alive.v[0]->name, "w1");
    CHECK_STR_EQ(alive.v[1]->name, "w3");
    CHECK_STR_EQ(alive.v[2]->name, "w0");
    /* Push_work keeps work_next: a walk that freed c goes on to d */
    CHECK(w[2]->fx->behind == w[3]);

    CHECK_INT_EQ(rrx_link(fx, w[4], NULL, RRX_LIST_END), RS_OK);
    rrx_alive(fx, &alive);
    CHECK_INT_EQ(alive.n, 4);
    CHECK_STR_EQ(alive.v[3]->name, "w4");

    VEC_FREE(&alive);
    rr_machine_free(m);
    smap_free(&empty);
}

/* ---- GuardedPassTests.test_a_re_arm_after_the_guard_makes_hit_flag_not_known (left by RR2 to FX) ---- */

static void test_guarded_rearm_hit_reset(void)
{
    static const char *const src_text =
        "static void sp_a( PLAYER_WORK *pl_w )\n"
        "{\n"
        "\tstatic void ( *a_jmp[])( PLAYER_WORK *pl_w ) = { a_init, a_wait, } ;\n"
        "\ta_jmp[pl_w->routine_2]( pl_w ) ;\n"
        "}\n"
        "static void a_init( PLAYER_WORK *pl_w )\n"
        "{\n"
        "\tpl_w->routine_2 ++ ;\n"
        "\tpl_char_set( pl_w, Char_Special, 0 ) ;\n"
        "\tpl_w->timer0 = 20 ;\n"
        "}\n"
        "static void a_wait( PLAYER_WORK *pl_w )\n"
        "{\n"
        "\tpl_char_move( pl_w ) ;\n"
        "\tif( pl_w->hit_flag ){ HIT_RESET( pl_w ) ; }\n"
        "\tif( pl_w->timer0 == 10 && pl_w->hit_flag ) pl_w->timer0 = 1 ;\n"
        "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;\n"
        "}\n";
    McSrc *src = move_catalog_src_from_text(src_text, NULL);
    StrMap consts = fx_build_consts(0x0D, src);
    const FdPlDatCharData *data = fx_get_data(0x0D);
    RrRunOpts opts = routine_run_opts_default();
    RrRoutineRun whiff, guarded;
    bool ok = false;

    opts.has_level = true;
    opts.level = 0;
    opts.int_tables = &src->int_tables;

    CHECK_INT_EQ(routine_run_run(&src->funcs, &src->tables, &consts, data, "sp_a", &opts, &ok, &whiff), RS_OK);
    CHECK(ok);
    if (ok) {
        CHECK_INT_EQ(whiff.total, 20);
        routine_run_result_free(&whiff);
    }

    opts.has_guard = true;
    opts.guard_tick = 5;
    opts.guard_stop = 3;
    CHECK_INT_EQ(routine_run_run(&src->funcs, &src->tables, &consts, data, "sp_a", &opts, &ok, &guarded), RS_OK);
    CHECK(!ok);

    smap_free(&consts);
    code_timing_reader_caches_clear();
    move_catalog_src_free(src);
}

void suite_routine_run_effects(void)
{
    RrHooks fx_hooks;
    calc_root_set(test_root());
    routine_run_hooks_init(&fx_hooks, RR_STAGE_CORE);
    routine_run_effects_install(&fx_hooks);
    routine_run_set_hooks(&fx_hooks);

    test_real_fx_runs();
    test_dhalsim_details();
    test_helpers_and_anchored();
    test_none_cases();
    test_list_ops();
    test_guarded_rearm_hit_reset();

    routine_run_set_hooks(NULL);
    routine_run_hooks_free(&fx_hooks);
    for (int i = 0; i < 256; i++) {
        if (fx_cached_data[i]) {
            frame_data_free(fx_cached_data[i]);
            free(fx_cached_data[i]);
            fx_cached_data[i] = NULL;
        }
    }
}
