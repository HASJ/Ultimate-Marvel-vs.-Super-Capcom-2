/* test_routine_run_float: the float stage (FL) against the values of routine_run_float.py.
 *
 * Ports the 12 tests of tools/move_editor/test_routine_run_float.py (Float32Tests and ExemplarTests) and the parts of
 * test_routine_run.py's Round9RunTests that RR2 left to FL (24:sp_shaft and 27:sp_shinryuu unmashed,
 * 20:sp_delta LK/HK, 12:sp_rasetsu, 30:sp_jdestroyer, 08:sp_leap, 11:sp_rocket, 26:sp_nightmare, 38:sp_storm and
 * 13:sp_flammeile). The runs use the float stage's hooks (RR_STAGE_FLOAT). The expected values are the test files'
 * literals; the cases are in routine_run_float_cases.inc. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "code_timing.h"
#include "frame_data.h"
#include "move_catalog_src.h"
#include "routine_run.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"
#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "test.h"
#include "util.h"

void suite_routine_run_float(void);

#include "routine_run_float_cases.inc"

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

static FdPlDatCharData *cached_data[256];

static const FdPlDatCharData *get_data(int cid)
{
    if (!cached_data[cid]) {
        char *err = NULL;
        cached_data[cid] = util_xcalloc(1, sizeof *cached_data[cid]);
        if (frame_data_load_char_binary(test_root(), cid, NULL, cached_data[cid], &err) != FD_OK)
            util_die("load_char_binary %02x: %s", cid, err ? err : "?");
    }
    return cached_data[cid];
}

/* gm._consts_for(cid, src): the defines of the character's headers, then the file's own */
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
    for (size_t i = 0; i < code_timing_unknown_log.n; i++)
        if (strstr(code_timing_unknown_log.v[i].text, sub)) return true;
    return false;
}

/* _run(char_id, entry, level, source=...): a made-up source has main None */
static bool run_src(int cid, McSrc *src, const char *entry, const RrRunOpts *opts_in, RrRoutineRun *out)
{
    StrMap consts = build_consts(cid, src);
    RrRunOpts opts = *opts_in;
    bool ok = false;
    code_timing_log_clear();
    if (!opts.int_tables) opts.int_tables = &src->int_tables;
    CHECK_INT_EQ(routine_run_run(&src->funcs, &src->tables, &consts, get_data(cid), entry, &opts, &ok, out), RS_OK);
    smap_free(&consts);
    return ok;
}

static RrRunOpts float_opts(int64_t level)
{
    RrRunOpts o = routine_run_opts_default();
    o.has_level = true;
    o.level = level;
    o.has_facing = true;
    o.facing = 1;
    o.airborne = 0;
    return o;
}

/* ---- Float32Tests ---- */

static void test_every_operation_rounds_to_float32(void)
{
    float a = 0, p1 = 0;
    CalcVal r = calc_none();
    /* rf.arith("+", rf.f32(16777216.0), 1.0) == 16777216.0: 2**24 + 1 has no float32 */
    CHECK_INT_EQ(rrf_f32(16777216.0, &a), RS_OK);
    CHECK_INT_EQ(rrf_arith("+", calc_f32(a), calc_f32(1.0f), &r), RS_OK);
    CHECK_INT_EQ(r.kind, CV_F32);
    CHECK(r.u.f == 16777216.0f);
    /* rf.f32(0.1) == struct.unpack("<f", struct.pack("<f", 0.1))[0], and != 0.1 */
    CHECK_INT_EQ(rrf_f32(0.1, &p1), RS_OK);
    CHECK(p1 == (float)0.1);
    CHECK((double)p1 != 0.1);
}

static void test_synthetic_routines(void)
{
    for (size_t i = 0; i < N_OF(RRF_SYNTH); i++) {
        const RrfSynthCase *c = &RRF_SYNTH[i];
        StrBuf sb;
        McSrc *src;
        RrRunOpts opts = float_opts(0);
        RrRoutineRun res;
        bool ok;
        sb_init(&sb);
        sb_printf(&sb, RRF_SRC_FMT, "sp_f", c->init, c->wait);
        src = move_catalog_src_from_text(sb.s, NULL);
        ok = run_src(0x0D, src, "sp_f", &opts, &res);
        if ((ok ? 1 : 0) != c->want_ok) fprintf(stderr, "  synthetic case %s: ok %d\n", c->name, ok);
        CHECK_INT_EQ(ok ? 1 : 0, c->want_ok);
        if (ok) {
            CHECK_INT_EQ(res.total, c->want_total);
            routine_run_result_free(&res);
        }
        if (c->want_log_sub) CHECK(log_contains(c->want_log_sub));
        code_timing_reader_caches_clear();
        move_catalog_src_free(src);
        sb_free(&sb);
    }
}

static void test_preview_array_and_camera(void)
{
    static const struct { const char *init; bool ok; int ticks; } cases[] = {
        {"Float speed[2][2] = {{3.0f, 4.0f}, {5.0f, 6.0f}} ; pl_w->timer0 = (Sint32)speed[1][0] ;", true, 5},
        {"Float speed[2][2] = {{3.0f, 4.0f}, {5.0f, 6.0f}} ; pl_w->timer0 = (Sint32)speed[0][2] ;", false, 0},
        {"Float speed[2][2] = {{3.0f, 4.0f}, {5.0f, 6.0f}} ; speed[0][0] = 7.0f ; pl_w->timer0 = 5 ;", false, 0},
        {"Float speed[2][2] = {{3.0f, 4.0f}, {5.0f, 6.0f}} ; Float *p = speed[0] ; pl_w->timer0 = (Sint32)*p ;", false, 0},
        {"static Float speed[2][2] = {{3.0f, 4.0f}, {5.0f, 6.0f}} ; Float *p = speed[0] ; p += 2 ; p -- ; pl_w->timer0 = (Sint32)*p ;", true, 4},
        /* a pointer to a row of a static table moves over the whole table (rrf_decay), into the next row or the one before */
        {"static Float speed[2][2] = {{3.0f, 4.0f}, {5.0f, 6.0f}} ; Float *p = speed[0] ; pl_w->timer0 = (Sint32)p[2] ;", true, 5},
        {"static Float speed[2][2] = {{3.0f, 4.0f}, {5.0f, 6.0f}} ; Float *p = speed[1] ; pl_w->timer0 = (Sint32)p[-1] ;", true, 4},
        /* past the table stays unknown */
        {"static Float speed[2][2] = {{3.0f, 4.0f}, {5.0f, 6.0f}} ; Float *p = speed[1] ; pl_w->timer0 = (Sint32)p[2] ;", false, 0},
        {"pl_w->pos.x = scr_work.eye[0].x + 10.0f ; pl_w->timer0 = 5 ;", true, 5},
        {"pl_w->pos.x = scr_work.eye[0].x + 10.0f ; if( pl_w->pos.x > 0.0f ) pl_w->timer0 = 5 ; else pl_w->timer0 = 6 ;", false, 0},
        {"if( nlCos(0) > 0.99f && nlSin(0x4000) > 0.99f && nlCos(0x8000) < -0.99f && nlSin(0xc000) < -0.99f ) pl_w->timer0 = 5 ; else pl_w->timer0 = 6 ;", true, 5},
        {"if( nlCos(pl_w->wall_flag) > 0.0f ) pl_w->timer0 = 5 ; else pl_w->timer0 = 6 ;", false, 0},
        {"if( nlSin(0.5f) > 0.0f ) pl_w->timer0 = 5 ; else pl_w->timer0 = 6 ;", false, 0},
    };
    for (size_t i = 0; i < N_OF(cases); i++) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, RRF_SRC_FMT, "sp_f", cases[i].init, "if( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;");
        McSrc *src = move_catalog_src_from_text(sb.s, NULL);
        RrRunOpts opts = float_opts(0);
        RrRoutineRun res;
        opts.preview = true;
        bool ok = run_src(0x0d, src, "sp_f", &opts, &res);
        if (ok != cases[i].ok) fprintf(stderr, "preview float case %zu: expected %d, got %d\n", i, cases[i].ok, ok);
        CHECK_INT_EQ(ok, cases[i].ok);
        if (ok) {
            CHECK_INT_EQ(res.total, cases[i].ticks);
            routine_run_result_free(&res);
        }
        code_timing_reader_caches_clear();
        move_catalog_src_free(src);
        sb_free(&sb);
    }
}

/* Run a made-up source: prefix (helper routines), then the synthetic routine of RRF_SRC_FMT with the init and wait text. */
static bool run_prefixed(int cid, bool preview, const char *prefix, const char *init, const char *wait, int32_t *total)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s", prefix);
    sb_printf(&sb, RRF_SRC_FMT, "sp_f", init, wait);
    McSrc *src = move_catalog_src_from_text(sb.s, NULL);
    RrRunOpts opts = float_opts(0);
    RrRoutineRun res;
    opts.preview = preview;
    bool ok = run_src(cid, src, "sp_f", &opts, &res);
    if (ok) {
        if (total) *total = res.total;
        routine_run_result_free(&res);
    }
    code_timing_reader_caches_clear();
    move_catalog_src_free(src);
    sb_free(&sb);
    return ok;
}

/* Rogue's nml_move_steps (src/s_pl0a.c:672-686) indexes its five-entry step_tbl with a frame type that can be 8 or 16.
 * Only that routine, that table, that character and an overrun of at most 63 entries leave the step unheld in a preview. */
static void test_preview_step_table_overrun(void)
{
    #define STEP_FN(name, tbl) \
        "static void " name "( PLAYER_WORK *pl_w )\n{\n\tstatic Float " tbl "[] = { 0.0f, -4.0f, -4.0f, -8.0f, -80.0f } ;\n" \
        "\tFloat spd ;\n\tspd = pl_w->cg_type ;\n\tspd = " tbl "[( int )spd] ;\n\tpl_w->pos.x += spd ;\n}\n"
    static const struct { int cid; bool preview; const char *prefix, *init, *wait; bool ok; int ticks; const char *what; } cases[] = {
        {0x0a, true, STEP_FN("nml_move_steps","step_tbl"), "\tpl_w->timer0 = 3 ; pl_w->cg_type = 8 ; nml_move_steps( pl_w ) ;", "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;", true, 3, "Rogue, type 8"},
        {0x0a, true, STEP_FN("nml_move_steps","step_tbl"), "\tpl_w->timer0 = 3 ; pl_w->cg_type = 16 ; nml_move_steps( pl_w ) ;", "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;", true, 3, "Rogue, type 16"},
        {0x0a, true, STEP_FN("nml_move_steps","step_tbl"), "\tpl_w->timer0 = 3 ; pl_w->cg_type = 4 ; nml_move_steps( pl_w ) ;", "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;", true, 3, "Rogue, inside the table"},
        {0x0a, true, STEP_FN("nml_move_steps","step_tbl"), "\tpl_w->timer0 = 3 ; pl_w->cg_type = 64 ; nml_move_steps( pl_w ) ;", "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;", false, 0, "overrun of 64 or more"},
        {0x0a, true, STEP_FN("nml_move_steps","step_tbl"), "\tpl_w->timer0 = 3 ; pl_w->cg_type = -1 ; nml_move_steps( pl_w ) ;", "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;", false, 0, "negative index"},
        {0x0a, false, STEP_FN("nml_move_steps","step_tbl"), "\tpl_w->timer0 = 3 ; pl_w->cg_type = 8 ; nml_move_steps( pl_w ) ;", "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;", false, 0, "preview off"},
        {0x0b, true, STEP_FN("nml_move_steps","step_tbl"), "\tpl_w->timer0 = 3 ; pl_w->cg_type = 8 ; nml_move_steps( pl_w ) ;", "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;", false, 0, "another character"},
        {0x0a, true, STEP_FN("nml_move_other","step_tbl"), "\tpl_w->timer0 = 3 ; pl_w->cg_type = 8 ; nml_move_other( pl_w ) ;", "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;", false, 0, "another routine"},
        {0x0a, true, STEP_FN("nml_move_steps","other_tbl"), "\tpl_w->timer0 = 3 ; pl_w->cg_type = 8 ; nml_move_steps( pl_w ) ;", "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;", false, 0, "another table"},
        {0x0a, true, STEP_FN("nml_move_steps","step_tbl"), "\tpl_w->timer0 = 3 ; pl_w->cg_type = 8 ; nml_move_steps( pl_w ) ;", "\tif( pl_w->pos.x > 0.0f ) pl_w->timer0 = 9 ;\n\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;", false, 0, "branch on the unheld step"},
    };
    for (size_t i = 0; i < N_OF(cases); i++) {
        int32_t total = 0;
        bool ok = run_prefixed(cases[i].cid, cases[i].preview, cases[i].prefix, cases[i].init, cases[i].wait, &total);
        if (ok != cases[i].ok) fprintf(stderr, "step table case %zu (%s): expected %d, got %d\n", i, cases[i].what, cases[i].ok, ok);
        CHECK_INT_EQ(ok, cases[i].ok);
        if (ok) CHECK_INT_EQ(total, cases[i].ticks);
    }
    #undef STEP_FN
}

/* The automatic integer matrix of src/s_pl24.c:2326 ("Uint8 dir_tbl[32][4] = {...}"): exact extents, plain literals that fit
 * the type, read only and in preview; nothing is padded, truncated or guessed. */
static void test_preview_integer_matrix(void)
{
    static const struct { bool preview; const char *init; bool ok; int ticks; } cases[] = {
        {true, "Uint8 m[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } } ; pl_w->timer0 = m[1][2] ;", true, 6},
        {true, "Uint8 m[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } } ; pl_w->timer0 = m[0][0] ;", true, 1},
        {true, "Uint8 m[2][3] = { { 0x0c, 0x00, 0x1f }, { 4, 5, 6 } } ; pl_w->timer0 = m[0][2] ;", true, 31},
        {true, "Sint8 m[1][2] = { { -3, 4 } } ; pl_w->timer0 = m[0][1] ;", true, 4},
        {true, "Uint8 m[2][2][2] = { { { 1, 2 }, { 3, 4 } }, { { 5, 6 }, { 7, 8 } } } ; pl_w->timer0 = m[1][0][1] ;", true, 6},
        {true, "Uint8 m[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } } ; pl_w->timer0 = m[2][0] ;", false, 0},
        {true, "Uint8 m[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } } ; pl_w->timer0 = m[0][3] ;", false, 0},
        {true, "Uint8 m[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } } ; pl_w->timer0 = m[-1][0] ;", false, 0},
        {true, "Uint8 m[2][3] = { { 1, 2 }, { 4, 5, 6 } } ; pl_w->timer0 = 3 ;", false, 0},
        {true, "Uint8 m[2][3] = { { 1, 2, 3 }, { 4, 5, 6 }, { 7, 8, 9 } } ; pl_w->timer0 = 3 ;", false, 0},
        {true, "Uint8 m[3][3] = { { 1, 2, 3 }, { 4, 5, 6 } } ; pl_w->timer0 = 3 ;", false, 0},
        {true, "Uint8 m[2][3] = { 1, 2, 3, 4, 5, 6 } ; pl_w->timer0 = 3 ;", false, 0},
        {true, "Uint8 m[2][3] = { { 1, 2, 3 }, { 4, 5, 256 } } ; pl_w->timer0 = 3 ;", false, 0},
        {true, "Uint8 m[2][3] = { { 1, 2, 3 }, { 4, 5, -1 } } ; pl_w->timer0 = 3 ;", false, 0},
        {true, "Sint8 m[1][2] = { { -3, 128 } } ; pl_w->timer0 = 3 ;", false, 0},
        {true, "Uint8 m[2][2] = { { 1, 2 }, { 3, 2 + 2 } } ; pl_w->timer0 = 3 ;", false, 0},
        {true, "Uint8 m[2][2] = { { 1, 2 }, { 3, pl_w->timer1 } } ; pl_w->timer0 = 3 ;", false, 0},
        {true, "Uint8 m[2][2] = { { 1, 2 }, { 3, 4 } } ; m[0][0] = 7 ; pl_w->timer0 = 3 ;", false, 0},
        {true, "Uint8 *q = 0 ; Uint8 m[2][2] ; pl_w->timer0 = 3 ;", false, 0},
        {false, "Uint8 m[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } } ; pl_w->timer0 = m[1][2] ;", false, 0},
    };
    for (size_t i = 0; i < N_OF(cases); i++) {
        int32_t total = 0;
        bool ok = run_prefixed(0x0d, cases[i].preview, "", cases[i].init, "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;", &total);
        if (ok != cases[i].ok) fprintf(stderr, "integer matrix case %zu: expected %d, got %d\n", i, cases[i].ok, ok);
        CHECK_INT_EQ(ok, cases[i].ok);
        if (ok) CHECK_INT_EQ(total, cases[i].ticks);
    }
}

/* shl14_02.c:17-18: a one-parameter statement macro is expanded where it is called, nothing else is touched. */
static void test_statement_macro_expansion(void)
{
    static const struct { const char *in, *out, *has; } cases[] = {
        {"#define M( w )\t{ ( w )->a += ( w )->b ; \\\n\t\t  ( w )->c += 1 ; }\nvoid f( void ){ M( ew ) ; x ; }\n",
         NULL, "void f( void ){ { ( ew )->a += ( ew )->b ;"},
        /* no define: unchanged */
        {"void f( void ){ M( ew ) ; }\n", "void f( void ){ M( ew ) ; }\n"},
        /* the body is not one braced statement */
        {"#define M( w ) ( w )->a += 1\nvoid f( void ){ M( ew ) ; }\n", "#define M( w ) ( w )->a += 1\nvoid f( void ){ M( ew ) ; }\n"},
        /* two parameters */
        {"#define M( w, v ) { ( w )->a = v ; }\nvoid f( void ){ M( ew, 1 ) ; }\n", "#define M( w, v ) { ( w )->a = v ; }\nvoid f( void ){ M( ew, 1 ) ; }\n"},
        /* an argument that is not a plain identifier stays a call */
        {"#define M( w ) { ( w )->a = 1 ; }\nvoid f( void ){ M( ew->x ) ; }\n", NULL, "M( ew->x )"},
        /* another macro with the same prefix is not the macro */
        {"#define MM( w ) { ( w )->a = 1 ; }\nvoid f( void ){ MM( ew ) ; }\n", "#define MM( w ) { ( w )->a = 1 ; }\nvoid f( void ){ MM( ew ) ; }\n"},
        /* a longer name that ends like the macro is not a call */
        {"#define M( w ) { ( w )->a = 1 ; }\nvoid f( void ){ XM( ew ) ; }\n", "                                 \nvoid f( void ){ XM( ew ) ; }\n"},
    };
    for (size_t i = 0; i < N_OF(cases); i++) {
        char *got = routine_run_expand_stmt_macro(util_xstrdup(cases[i].in), "M");
        if (cases[i].out) {
            if (strcmp(got, cases[i].out)) fprintf(stderr, "macro case %zu: got [%s]\n", i, got);
            CHECK(!strcmp(got, cases[i].out));
        } else {
            CHECK(strstr(got, cases[i].has) != NULL);
            if (i == 0) CHECK(strstr(got, "#define") == NULL && strstr(got, "->c += 1 ; } x ;") != NULL);
        }
        size_t nin = 0, nout = 0;
        for (const char *p = cases[i].in; *p; p++) nin += *p == '\n';
        for (const char *p = got; *p; p++) nout += *p == '\n';
        CHECK_INT_EQ(nin, nout);
        free(got);
    }
}

static void test_preview_ground_ck(void)
{
    StrMap empty;
    smap_init(&empty);
    RrRunOpts opts = float_opts(0);
    opts.preview = true;
    opts.airborne = 1;
    RrMachine *m = rr_machine_new(&empty, &empty, &empty, get_data(0x2a), &opts, routine_run_hooks());
    CHECK_INT_EQ(rrf_preview_jump_start(m, test_root(), 0), RS_OK);
    CalcVal arg = routine_run_val_work(m->fighter), result = calc_none();
    CHECK(routine_run_val_eq(routine_run_work_get(m->fighter, calc_sym("size_bottom")), calc_int(0)));
    CHECK_INT_EQ(routine_run_call_named(m, calc_sym("ground_ck"), &arg, 1, &result), RS_OK);
    CHECK(routine_run_val_eq(result, calc_int(1)));
    CHECK_INT_EQ(rrf_fset(m, m->fighter, "pos.y", calc_f32(1400.0f)), RS_OK);
    CHECK_INT_EQ(routine_run_call_named(m, calc_sym("ground_ck"), &arg, 1, &result), RS_OK);
    CHECK(routine_run_val_eq(result, calc_int(0)));
    CHECK_INT_EQ(rrf_fset(m, m->fighter, "pos.y", calc_f32(1250.0f)), RS_OK);
    CHECK_INT_EQ(routine_run_call_named(m, calc_sym("ground_ck"), &arg, 1, &result), RS_OK);
    CHECK(routine_run_val_eq(result, calc_int(1)));
    CHECK_INT_EQ(routine_run_work_set(m, m->fighter, calc_sym("size_bottom"), calc_int(16)), RS_OK);
    CHECK_INT_EQ(routine_run_call_named(m, calc_sym("ground_ck"), &arg, 1, &result), RS_OK);
    CHECK(routine_run_val_eq(result, calc_int(0)));
    calc_set_add(m->fighter->poisoned, calc_sym("size_bottom"));
    CHECK_INT_EQ(routine_run_call_named(m, calc_sym("ground_ck"), &arg, 1, &result), RS_UNKNOWN);
    routine_run_err_clear();
    calc_set_discard(m->fighter->poisoned, calc_sym("size_bottom"));
    CHECK_INT_EQ(rrf_fset(m, m->fighter, "scale.y", calc_none()), RS_OK);
    CHECK_INT_EQ(routine_run_call_named(m, calc_sym("ground_ck"), &arg, 1, &result), RS_UNKNOWN);
    routine_run_err_clear();
    m->preview_jump = false;
    CHECK_INT_EQ(routine_run_call_named(m, calc_sym("ground_ck"), &arg, 1, &result), RS_UNKNOWN);
    routine_run_err_clear();
    rr_machine_free(m);
    smap_free(&empty);
}

static void test_preview_effect_table_cache(void)
{
    const RrxFile *real = routine_run_effects_file("shl1f_00");
    SmapVal fn, a, b;
    CHECK(real && smap_get(real->funcs, "shl1f_00_spark_main", &fn));
    if (!real || !smap_get(real->funcs, "shl1f_00_spark_main", &fn)) return;
    RrxFile first = *real, second = *real;
    first.stripped = "static Float shl1f_00_pos_ofs[4] = {1.0f,2.0f,3.0f,4.0f};";
    second.stripped = "static Float shl1f_00_pos_ofs[4] = {9.0f,2.0f,3.0f,4.0f};";
    RrxFx fx = {0};
    RrMachine m = {0};
    m.data = get_data(0x1f);
    m.preview = true;
    m.fx = &fx;
    fx.cur_file = &first;
    const StrMap *one = rrf_float_tables(&m, fn.p);
    fx.cur_file = &second;
    const StrMap *two = rrf_float_tables(&m, fn.p);
    CHECK(one != two);
    bool got_a = smap_get(one, "shl1f_00_pos_ofs", &a);
    bool got_b = smap_get(two, "shl1f_00_pos_ofs", &b);
    CHECK(got_a && got_b);
    if (got_a && got_b) {
        CHECK(a.p != b.p);
        const RrfTable *ta = a.p, *tb = b.p;
        CHECK(ta->items.n == 4 && tb->items.n == 4);
        if (ta->items.n && tb->items.n) CHECK(strcmp(ta->items.v[0], tb->items.v[0]) != 0);
    }
    fx.cur_file = &first;
    CHECK(rrf_float_tables(&m, fn.p) == one);
    m.preview = false;
    CHECK(!smap_get(rrf_float_tables(&m, fn.p), "shl1f_00_pos_ofs", &a));
}

static void test_a_fused_sum_gives_none(void)
{
    McSrc *src = move_catalog_src_from_text(RRF_FUSED_SRC, NULL);
    RrRunOpts opts = float_opts(0);
    RrRoutineRun res;
    CHECK(calc_set_has(rrf_fmac_routines("s_pl04"), calc_sym("fly_move")));
    CHECK(!run_src(0x04, src, "fly_move", &opts, &res));
    CHECK(log_contains("FMAC"));
    code_timing_reader_caches_clear();
    move_catalog_src_free(src);
}

static void test_preview_effect_integer_struct(void)
{
    const struct { const char *stem, *fn, *table; int id, bits, count, sample, value; } cases[] = {
        {"shl03_02","shl03_02_init","shl03_02_tbl",0x03,16,20,3,-0x200},
        {"shl34_00","shl34_00_punch_init","fist_tbl",0x34,32,24,0,0x690000}
    };
    for (size_t i = 0; i < N_OF(cases); i++) {
        const RrxFile *f = routine_run_effects_file(cases[i].stem);
        SmapVal fn,t;
        CHECK(f && smap_get(f->funcs,cases[i].fn,&fn));
        if (!f || !smap_get(f->funcs,cases[i].fn,&fn)) continue;
        RrxFx fx = {0};
        RrMachine m = {0};
        m.data = get_data(cases[i].id);
        m.preview = true;
        m.fx = &fx;
        fx.cur_file = f;
        const StrMap *tables = rrf_float_tables(&m,fn.p);
        CHECK(smap_get(tables,cases[i].table,&t));
        if (smap_get(tables,cases[i].table,&t)) {
            RrfTable *table = t.p;
            /* every member is typed from the struct's declaration as a signed integer of the table's width */
            const RrfMemberType want_mt = cases[i].bits == 16 ? RRF_MT_S16 : RRF_MT_S32;
            CHECK(table->member_types != NULL);
            for (size_t k = 0; table->member_types && k < table->members.n; k++)
                CHECK_INT_EQ(table->member_types[k],want_mt);
            CHECK_INT_EQ(table->items.n,cases[i].count);
            CHECK_INT_EQ(table->members.n,4);
            CalcVal got = calc_none();
            CHECK_INT_EQ(rrf_table_value(&m,table,cases[i].sample,&got),RS_OK);
            CHECK(routine_run_val_eq(got,calc_int(cases[i].value)));
        }
        m.preview = false;
        CHECK(!smap_get(rrf_float_tables(&m,fn.p),cases[i].table,&t));
    }
}

/* ---- ExemplarTests and the Round9RunTests left to FL ---- */

static void active_range(const RrRoutineRun *res, const FdPlDatCharData *data, int32_t *first, int32_t *last)
{
    *first = *last = -1;
    for (size_t i = 0; i < res->ticks.n; i++) {
        const RrRunTick *t = &res->ticks.v[i];
        if (frame_data_frame_is_active(&data->rows.v[t->row], data->frame_boxes.v, data->frame_boxes.n, false)) {
            if (*first < 0) *first = t->tick;
            *last = t->tick;
        }
    }
}

static void test_real_runs(void)
{
    for (size_t i = 0; i < N_OF(RRF_RUNS); i++) {
        const RrfRunCase *c = &RRF_RUNS[i];
        McSrc *src = load_char_src(c->char_id);
        StrMap fdefs = routine_run_file_defines(src->stripped);
        const FdPlDatCharData *data = get_data(c->char_id);
        RrRunOpts opts = float_opts(c->level);
        RrRoutineRun res;
        char main_fn[16];
        bool ok;
        snprintf(main_fn, sizeof main_fn, "pl%02x_main", c->char_id);
        opts.airborne = c->airborne;
        opts.main = main_fn;
        opts.has_freeze = c->freeze >= 0;
        opts.freeze = c->freeze >= 0 ? c->freeze : 0;
        opts.has_sp_type = c->sp_type >= 0;
        opts.sp_type = c->sp_type >= 0 ? c->sp_type : 0;
        opts.has_act_st = c->act_st >= 0;
        opts.act_st = c->act_st >= 0 ? c->act_st : 0;
        opts.has_routine_2 = c->routine_2 >= 0;
        opts.routine_2 = c->routine_2 >= 0 ? c->routine_2 : 0;
        opts.presses = c->presses != 0;
        opts.file_defs = &fdefs;
        ok = run_src(c->char_id, src, c->entry, &opts, &res);
        if ((ok ? 1 : 0) != c->want_ok) fprintf(stderr, "  run %s: ok %d\n", c->what, ok);
        CHECK_INT_EQ(ok ? 1 : 0, c->want_ok);
        if (ok) {
            if (c->want_total >= 0) {
                if (res.total != c->want_total) fprintf(stderr, "  run %s: total %ld\n", c->what, (long)res.total);
                CHECK_INT_EQ(res.total, c->want_total);
            }
            if (c->want_first_act >= 0) {
                int32_t first, last;
                active_range(&res, data, &first, &last);
                CHECK_INT_EQ(first, c->want_first_act);
                CHECK_INT_EQ(last, c->want_last_act);
            }
            if (c->want_st >= 0) {
                RrTimingPatch p;
                CHECK(routine_run_timing_from_run(&res, data, true, false, 0, &p));
                if (p.startup != c->want_st) fprintf(stderr, "  run %s: startup %ld\n", c->what, (long)p.startup);
                CHECK_INT_EQ(p.startup, c->want_st);
                if (c->want_act >= 0) CHECK_INT_EQ(p.active, c->want_act);
                if (c->want_hits >= 0) CHECK_INT_EQ(p.active_hits, c->want_hits);
                if (c->want_rec >= 0) CHECK_INT_EQ(p.recovery, c->want_rec);
            }
            routine_run_result_free(&res);
        }
        routine_run_defines_free(&fdefs);
        code_timing_reader_caches_clear();
        move_catalog_src_free(src);
    }
}

void suite_routine_run_float(void)
{
    RrHooks hooks;
    calc_root_set(test_root());
    test_every_operation_rounds_to_float32();
    routine_run_hooks_init(&hooks, RR_STAGE_FLOAT);
    routine_run_set_hooks(&hooks);
    test_synthetic_routines();
    test_preview_array_and_camera();
    test_preview_step_table_overrun();
    test_preview_integer_matrix();
    test_statement_macro_expansion();
    test_preview_ground_ck();
    test_preview_effect_table_cache();
    test_preview_effect_integer_struct();
    test_a_fused_sum_gives_none();
    test_real_runs();
    routine_run_set_hooks(NULL);
    routine_run_hooks_free(&hooks);
    for (int i = 0; i < 256; i++) {
        if (cached_data[i]) {
            frame_data_free(cached_data[i]);
            free(cached_data[i]);
            cached_data[i] = NULL;
        }
    }
}
