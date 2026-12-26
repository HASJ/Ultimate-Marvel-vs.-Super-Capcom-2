/* test_code_timing: the answers half of code_timing (CT2) against the values of code_timing.py.
 *
 * Every expected value is in ct_cases.inc. handoff/py/ct_cases.py, a scratch script outside the repo, wrote it from
 * tools/move_editor/code_timing.py and test_code_timing.py while it ran move_editor.test_code_timing once; both Python
 * files were removed in commit 272a326 (v0.6.25.0.0), so ct_cases.inc is now kept by hand. It holds each distinct call
 * of init_step, handover_by_end, bumps_on_end, effect_init_step or spawn_flag that the Python tests made, with the
 * result line and the unknown_log lines lib/dump_ct.c prints for it (the printer the sweep and the replay compare). A
 * case's routines come from the test's own text (csrc_parse_functions) or from a file of the repo
 * (move_catalog_src_load). After the replay come the cases that read the reader's helpers of code_timing_priv.h
 * (_RepoIndex, _repo_touches, _work_entries), the cases that read the interpreter (it.steps of
 * HandoverSyntheticTests.test_an_expression_without_a_call_does_not_fork, the index of hand-given definitions of
 * RepoIndexAliasTests.test_an_alias_or_a_cast_of_the_parameter_counts, and the three RefineTests) and the sweep of
 * EveryInitTests, with the Python's literals.
 *
 * Some answers say where in a source a thing is (`line=N`, `name:N`). In a case on a file of src/ those numbers are
 * relative, `line=@7` and `name:@7`: the offset from the first line of the function named by `func="..."` or `name`,
 * so an edit above the function moves nothing; a line outside its function, and every case on text inside the case,
 * stay absolute. The test compares a row that holds an `@` with the relative form of the engine's answer, and a row
 * that does not with the absolute one. When a case fails and only its numbers differ, the test says so: CT_REPIN=1
 * rewrites, in ct_cases.inc, the numbers of every such case; then build and run again (the compiled array still holds
 * the old numbers). CT_RELATIVIZE=1 does the same for a row of a file of src/ that still holds absolute numbers, which
 * it writes as relative ones. Both are in fixtures/line_pins.c, with the tests of the helpers (test_line_numbers,
 * test_relative_numbers) below; test_flash_call.c uses them for fc_cases.inc. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "code_timing.h"
#include "code_timing_priv.h"
#include "csrc.h"
#include "fixtures/dump_ct.h"
#include "fixtures/line_pins.h"
#include "move_catalog_src.h"
#include "test.h"
#include "util.h"

void suite_code_timing(void);

typedef struct {
    const char *path;              /* a file under the repo root, or NULL */
    const char *const *text;       /* else the routines' text, in pieces ended by NULL */
} CtSrcCase;

typedef struct {
    const char *name; /* NULL ends a set */
    long long value;
} CtConst;

typedef struct {
    int f; /* 0 init_step, 1 handover_by_end, 2 bumps_on_end, 3 effect_init_step, 4 spawn_flag */
    int src;
    const char *name;
    int has_state;
    long long group, anim;
    int tables; /* 1: the source's tables, 0: None */
    int consts; /* an index of CT_CONSTS, -1: None */
    const char *const *want;
} CtAnswerCase;

#include "ct_cases.inc"

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

static char *join(const char *const *parts)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; parts[i]; i++) sb_puts(&sb, parts[i]);
    return sb_take(&sb);
}

typedef struct {
    McSrc *file;    /* a file's source */
    StrMap funcs;   /* or the text's routines */
    bool loaded;
} LoadedSrc;

static void test_answers(void)
{
    LoadedSrc *srcs = calloc(N_OF(CT_SRCS), sizeof *srcs);
    StrMap consts[N_OF(CT_CONSTS)];
    StrBuf sb;
    LinePinsRepin repin;
    LinePinsStats lp_stats = {0};
    bool relativize_on = line_pins_env("CT_RELATIVIZE"), repin_flag = line_pins_env("CT_REPIN"),
         repin_asked = relativize_on || repin_flag, repin_on = repin_asked;
    calc_root_set(test_root());
    if (repin_on)
        repin_on = line_pins_repin_open(&repin, "code_timing", test_root(), "tools/c/tests/ct_cases.inc",
                                        "CT_ANSWER_CASES[] = {", N_OF(CT_ANSWER_CASES));
    for (size_t i = 0; i < N_OF(CT_CONSTS); i++) {
        smap_init(&consts[i]);
        for (const CtConst *c = CT_CONSTS[i]; c->name; c++) {
            SmapVal v;
            v.i = c->value;
            smap_set(&consts[i], c->name, v);
        }
    }
    sb_init(&sb);
    for (size_t i = 0; i < N_OF(CT_ANSWER_CASES); i++) {
        const CtAnswerCase *c = &CT_ANSWER_CASES[i];
        LoadedSrc *s = &srcs[c->src];
        const StrMap *funcs, *tables = NULL, *cm = c->consts >= 0 ? &consts[c->consts] : NULL;
        CtAnim st = {c->group, c->anim};
        const CtAnim *sp = c->has_state ? &st : NULL;
        char *want = join(c->want);
        char *rel;
        const char *got;
        if (!s->loaded) {
            s->loaded = true;
            if (CT_SRCS[c->src].path) {
                char *path = util_path_join(test_root(), CT_SRCS[c->src].path);
                s->file = move_catalog_src_load(path);
                if (!s->file) util_die("cannot read %s", path);
                free(path);
            } else {
                char *text = join(CT_SRCS[c->src].text);
                s->funcs = csrc_parse_functions(text);
                free(text);
            }
        }
        funcs = s->file ? &s->file->funcs : &s->funcs;
        if (c->tables) tables = &s->file->tables;
        code_timing_log_clear();
        sb_clear(&sb);
        if (c->f == 0 || c->f == 3) {
            CtInitStep *is = c->f == 0 ? code_timing_init_step(funcs, c->name, sp, tables, cm)
                                       : code_timing_effect_init_step(funcs, sp, tables, cm);
            dump_ct_init_step(&sb, is);
            code_timing_init_step_free(is);
        } else if (c->f == 1) {
            dump_ct_handover(&sb, code_timing_handover_by_end(funcs, c->name, sp, tables, cm));
        } else if (c->f == 2) {
            dump_ct_bumps(&sb, code_timing_bumps_on_end(funcs, c->name));
        } else {
            CtSpawnFlag *f;
            CtStatus r = code_timing_spawn_flag(funcs, c->name, tables, cm, &f);
            dump_ct_spawn(&sb, r, f);
            code_timing_spawn_flag_free(f);
        }
        dump_ct_log(&sb, 0);
        /* a row of a case on a file of src/ that holds relative numbers is compared in that form; the rest stay absolute */
        rel = CT_SRCS[c->src].path ? line_pins_relativize(sb.s, funcs, &lp_stats) : NULL;
        got = rel && line_pins_has_relative(want) ? rel : sb.s;
        if (repin_on) {
            if (relativize_on && rel && !strcmp(sb.s, want)) line_pins_repin_note(&repin, i, rel, want);
            else if (repin_flag) line_pins_repin_note(&repin, i, got, want);
        }
        if (strcmp(got, want)) {
            fprintf(stderr, "code_timing answer %zu (%s) differs (src %d %s)\n", i, c->name ? c->name : "(effect)",
                    c->src, CT_SRCS[c->src].path ? CT_SRCS[c->src].path : "text");
            if (line_pins_same_but_lines(got, want))
                fprintf(stderr, "  only line numbers differ: CT_REPIN=1, rebuild, run again\n");
        }
        CHECK_STR_EQ(got, want);
        free(rel);
        free(want);
    }
    if (repin_asked) line_pins_repin_finish(&repin);
    if (relativize_on)
        fprintf(stderr,
                "code_timing: CT_RELATIVIZE: %zu numbers are relative now; left absolute: %zu outside their function, "
                "%zu with no function of the file before them\n",
                lp_stats.made, lp_stats.outside, lp_stats.other);
    code_timing_log_clear();
    code_timing_reader_caches_clear();
    for (size_t i = 0; i < N_OF(CT_SRCS); i++) {
        if (srcs[i].file) move_catalog_src_free(srcs[i].file);
        else if (srcs[i].loaded) csrc_funcs_free(&srcs[i].funcs);
    }
    for (size_t i = 0; i < N_OF(CT_CONSTS); i++) smap_free(&consts[i]);
    free(srcs);
    sb_free(&sb);
}

/* line_pins_same_but_lines and line_pins_repin_row, on literals */
static void test_line_numbers(void)
{
    static const char ONE[] = "= init steps=F line=3 func=\"a_step\" why=\"calls a_step (a_step:3)\"\n";
    static const char ROW[] =
        "    {0, 1, \"a_init\", 1, 21LL, 5LL, 0, 0, (const char *const[]){\"= init steps=F line=999 func=\\\"a_step\\\" "
        "why=\\\"calls a_step (s_pl27.c:998)\\\"\n\", NULL}},";
    static const char OLD[] = "= init steps=F line=999 func=\"a_step\" why=\"calls a_step (s_pl27.c:998)\"\n";
    static const char NEW[] = "= init steps=F line=1000 func=\"a_step\" why=\"calls a_step (s_pl27.c:1001)\"\n";
    char *r;

    /* the same but for the numbers */
    CHECK(line_pins_same_but_lines(ONE, ONE));
    CHECK(line_pins_same_but_lines(ONE, "= init steps=F line=17 func=\"a_step\" why=\"calls a_step (a_step:204)\"\n"));
    CHECK(line_pins_same_but_lines("line=999 s_pl27.c:2918", "line=1000 s_pl27.c:2919")); /* 999 to 1000 */
    CHECK(line_pins_same_but_lines("line=1000", "line=999"));
    CHECK(line_pins_same_but_lines("a.h:5 b.c:6 c_9:7", "a.h:50 b.c:60 c_9:70"));
    CHECK(line_pins_same_but_lines("", ""));
    /* a difference that is not a number */
    CHECK(!line_pins_same_but_lines(ONE, "= init steps=T line=3 func=\"a_step\" why=\"calls a_step (a_step:3)\"\n"));
    CHECK(!line_pins_same_but_lines("line=3 x", "line=3 y"));
    CHECK(!line_pins_same_but_lines("line=3", "line=3 "));
    CHECK(!line_pins_same_but_lines("a_step:3", "b_step:3"));
    CHECK(!line_pins_same_but_lines("mask=3", "mask=4"));       /* not a line number */
    CHECK(!line_pins_same_but_lines("foo :3", "foo :4"));       /* no identifier before the colon */
    CHECK(!line_pins_same_but_lines("line=", "line=5"));        /* no digits, so no number */
    CHECK(!line_pins_same_but_lines("steps=3 line=1", "steps=4 line=1"));
    CHECK(!line_pins_same_but_lines("a\n:5", "a\n:6"));
    /* not the same count of numbers, or not in the same places */
    CHECK(!line_pins_same_but_lines("line=3", "line=3 (a:3)"));
    CHECK(!line_pins_same_but_lines("line=3 (a:3)", "line=3"));
    CHECK(!line_pins_same_but_lines("line=3 a:1", "line=3 a=1"));
    CHECK(!line_pins_same_but_lines("a:1 line=2", "line=1 a:2"));
    /* a `name:N` and a `line=N` in one answer: both move, nothing else */
    CHECK(line_pins_same_but_lines("line=3 (a_step:3)", "line=8 (a_step:9)"));
    CHECK(line_pins_same_but_lines("line=3 (a_step:3)", "line=3 (a_step:3)"));

    /* line_pins_repin_row: both numbers replaced, the rest of the row kept; the digits grow */
    r = line_pins_repin_row(ROW, OLD, NEW);
    CHECK(r != NULL);
    if (r) {
        CHECK_STR_EQ(r,
                     "    {0, 1, \"a_init\", 1, 21LL, 5LL, 0, 0, (const char *const[]){\"= init steps=F line=1000 "
                     "func=\\\"a_step\\\" why=\\\"calls a_step (s_pl27.c:1001)\\\"\n\", NULL}},");
        free(r);
    }
    r = line_pins_repin_row(ROW, OLD, OLD); /* nothing to change: the row comes back */
    CHECK(r != NULL);
    if (r) {
        CHECK_STR_EQ(r, ROW);
        free(r);
    }
    r = line_pins_repin_row(ROW, NEW, OLD); /* the row does not hold the old answer's numbers */
    CHECK(r == NULL);
    free(r);
    r = line_pins_repin_row(ROW, OLD, "= init steps=T line=1000 func=\"a_step\" why=\"calls a_step (s_pl27.c:1001)\"\n");
    CHECK(r == NULL); /* the answers differ in more than the numbers */
    free(r);
    r = line_pins_repin_row(ROW, OLD, "= init steps=F line=1000 func=\"a_step\" why=\"calls a_step\"\n");
    CHECK(r == NULL); /* not the same count of numbers */
    free(r);
    r = line_pins_repin_row("    {0, 1, \"a_init\", 1, 21LL, 5LL, 0, 0, (const char *const[]){\"= none\n\", NULL}},", "= none\n",
                     "= none\n"); /* no numbers at all */
    CHECK(r != NULL);
    free(r);
    r = line_pins_repin_row("    {0, 1, \"a_init\", 1, 21LL, 5LL, 0, 0, NULL},", OLD, NEW); /* not a row with a want */
    CHECK(r == NULL);
    free(r);
    /* the row's want in two pieces, a number split between them: not found, so nothing is written */
    r = line_pins_repin_row("    {0, 1, \"a\", 1, 0LL, 0LL, 0, 0, (const char *const[]){\"= init line=9\", \"9 x\n\", NULL}},",
                     "= init line=99 x\n", "= init line=98 x\n");
    CHECK(r == NULL);
    free(r);
    /* a \n escape before a colon is not an identifier */
    r = line_pins_repin_row("    {0, 1, \"a\", 1, 0LL, 0LL, 0, 0, (const char *const[]){\"q\nr:5 line=2\n\", NULL}},",
                     "q\nr:5 line=2\n", "q\nr:6 line=3\n");
    CHECK(r != NULL);
    if (r) {
        CHECK(strstr(r, "q\nr:6 line=3\n\", NULL}},") != NULL);
        free(r);
    }
}

/* the relative form: `line=@N` and `name:@N`, and line_pins_relativize, on literals */
static void test_relative_numbers(void)
{
    static const char TEXT[] = "static void a_step( PLAYER_WORK *pl_w )\n{\n\tpl_char_move( pl_w ) ;\n}\n"
                               "static void b_step( PLAYER_WORK *pl_w )\n{\n\tpl_char_move( pl_w ) ;\n}\n";
    StrMap funcs = csrc_parse_functions(TEXT); /* a_step: lines 1 to 4, b_step: lines 5 to 8 */
    LinePinsStats st = {0};
    LinePinsNum num[4];
    char *r;
    /* an `@` and the digits are one number */
    CHECK_INT_EQ((long long)line_pins_numbers("line=@3 a:@12 b:4", 17, false, NULL, 0), 3);
    CHECK_INT_EQ((long long)line_pins_numbers("line=@3 a:@12 b:4", 17, false, num, 4), 3);
    CHECK_INT_EQ((long long)num[0].start, 5);
    CHECK_INT_EQ((long long)num[0].len, 2); /* `@3` */
    CHECK_INT_EQ((long long)num[1].start, 10);
    CHECK_INT_EQ((long long)num[1].len, 3); /* `@12` */
    CHECK_INT_EQ((long long)line_pins_numbers("line=@ a:@x", 11, false, NULL, 0), 0); /* an `@` alone is no number */
    CHECK(line_pins_same_but_lines("line=@3 a:@2", "line=@9 a:@40"));
    CHECK(line_pins_same_but_lines("line=999 a:998", "line=@3 a:@2")); /* absolute against relative: a number each */
    CHECK(!line_pins_same_but_lines("line=@3", "line=@3 a:@2"));
    CHECK(line_pins_has_relative("x line=@3"));
    CHECK(line_pins_has_relative("line=3 a:@2"));
    CHECK(!line_pins_has_relative("line=3 a:4 mask=@3"));
    /* the first call: both forms, the function beside `line=` (after it in code_timing's answers, before it in
     * flash_call's) or before the colon */
    r = line_pins_relativize("= init steps=F line=3 func=\"a_step\" why=\"calls a_step (a_step:3)\"\n", &funcs, &st);
    CHECK_STR_EQ(r, "= init steps=F line=@2 func=\"a_step\" why=\"calls a_step (a_step:@2)\"\n");
    free(r);
    r = line_pins_relativize("= flash func=\"b_step\" line=7 trigger=\"type\" state=22:0\n", &funcs, &st);
    CHECK_STR_EQ(r, "= flash func=\"b_step\" line=@2 trigger=\"type\" state=22:0\n"); /* 22:0 is no function's */
    free(r);
    CHECK_INT_EQ((long long)st.made, 3);
    CHECK_INT_EQ((long long)st.other, 1);
    CHECK_INT_EQ((long long)st.outside, 0);
    /* the head line is offset 0; the line after the function, a file name, an unknown function and a relative number
     * stay as they are */
    r = line_pins_relativize("line=1 func=\"a_step\" line=9 func=\"a_step\" s_pl27.c:3 zz:3 b_step:@1 a_step:4", &funcs,
                             &st);
    CHECK_STR_EQ(r, "line=@0 func=\"a_step\" line=9 func=\"a_step\" s_pl27.c:3 zz:3 b_step:@1 a_step:@3");
    free(r);
    CHECK_INT_EQ((long long)st.made, 5);
    CHECK_INT_EQ((long long)st.outside, 1);
    CHECK_INT_EQ((long long)st.other, 3);
    r = line_pins_relativize("ev atck fn=\"b_step\" line=7 ver=0,0\n", &funcs, &st); /* the move catalog's form */
    CHECK_STR_EQ(r, "ev atck fn=\"b_step\" line=@2 ver=0,0\n");
    free(r);
    r = line_pins_relativize("= none\n", &funcs, NULL); /* no numbers, no stats */
    CHECK_STR_EQ(r, "= none\n");
    free(r);
    /* a row rewritten from the absolute form to the relative one keeps everything else */
    r = line_pins_repin_row("    {0, 1, \"a_init\", 1, 21LL, 5LL, 0, 0, (const char *const[]){\"= init line=999 func=\\\"a_step\\\" "
                            "why=\\\"a_step:998\\\"\n\", NULL}},",
                            "= init line=999 func=\"a_step\" why=\"a_step:998\"\n",
                            "= init line=@5 func=\"a_step\" why=\"a_step:@4\"\n");
    CHECK(r != NULL);
    if (r) {
        CHECK_STR_EQ(r, "    {0, 1, \"a_init\", 1, 21LL, 5LL, 0, 0, (const char *const[]){\"= init line=@5 func=\\\"a_step\\\" "
                        "why=\\\"a_step:@4\\\"\n\", NULL}},");
        free(r);
    }
    /* and back, the digits of a relative number found in the row */
    r = line_pins_repin_row("    {0, 1, \"a\", 1, 0LL, 0LL, 0, 0, (const char *const[]){\"line=@5 a:@4\n\", NULL}},", "line=@5 a:@4\n",
                            "line=@6 a:@4\n");
    CHECK(r != NULL);
    if (r) {
        CHECK(strstr(r, "\"line=@6 a:@4\n\", NULL}},") != NULL);
        free(r);
    }
    csrc_funcs_free(&funcs);
}


/* ---- the cases of test_code_timing.py that read the reader's helpers (code_timing_priv.h) ----
 * OpaqueCallTests.test_a_macro_with_a_return_is_unknown and
 * test_a_routine_that_passes_the_fighter_on_to_pl_char_set_is_found, RepoIndexAliasTests.
 * test_the_real_routines_that_alias_the_fighter_touch, EffectEntryTests.test_a_cast_work_func_is_found
 * and test_the_effects_of_a_pls_file_are_read (their _work_entries asserts; their effect_init_step calls are in
 * ct_cases.inc), and EveryInitTests.test_no_routine_raises. */

/* _fn(name, *lines): a routine with one statement per line */
static char *fn_text(const char *name, const char *const *lines)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "static void %s( PLAYER_WORK *pl_w )\n{\n", name);
    for (size_t i = 0; lines[i]; i++) sb_printf(&sb, "\t%s\n", lines[i]);
    sb_puts(&sb, "}\n");
    return sb_take(&sb);
}

static void test_repo_index(void)
{
    CtReach r;
    CtRepoIndex *idx;

    /* test_a_macro_with_a_return_is_unknown */
    CHECK(!ct_repo_touches("RETURN_IF_OTHER_MACRO_THAT_DOES_NOT_EXIST", &r));
    idx = ct_repo_index_empty();
    ct_repo_index_macros(idx, "#define LEAVE_IF(x) if( x ) return\n#define PLAIN(x) ( x + 1 )\n");
    CHECK(ct_repo_index_touches(idx, "LEAVE_IF", &r) && r.neg);
    CHECK(ct_repo_index_touches(idx, "PLAIN", &r) && !r.neg);
    ct_repo_index_free(idx);

    /* test_a_routine_that_passes_the_fighter_on_to_pl_char_set_is_found: touches("SET_IT") == frozenset({0}) */
    idx = ct_repo_index_empty();
    ct_repo_index_macros(idx, "#define SET_IT(w, n) pl_char_set( w, Char_Special, n )\n");
    CHECK(ct_repo_index_touches(idx, "SET_IT", &r) && !r.neg && r.bits == 1);
    ct_repo_index_free(idx);

    /* test_the_real_routines_that_alias_the_fighter_touch: the source is in the repo, so no case is skipped */
    static const char *const real[] = {"sp_catch_hit_set", "change_counter_tag", "shl0e_01_catch",
                                       "shl34_00_trail_move"};
    for (size_t i = 0; i < N_OF(real); i++) {
        bool found = ct_repo_touches(real[i], &r);
        CHECK(found);
        if (found) CHECK(r.neg || r.bits);
    }
}

/* entry -> setters of two _work_entries results are the same */
static bool same_work_entries(const StrMap *a, const StrMap *b)
{
    size_t it = 0;
    const char *key;
    SmapVal va, vb;
    if (smap_len(a) != smap_len(b)) return false;
    while (smap_next(a, &it, &key, &va)) {
        const StrList *la = va.p, *lb;
        if (!smap_get(b, key, &vb)) return false;
        lb = vb.p;
        if (la->n != lb->n) return false;
        for (size_t i = 0; i < la->n; i++)
            if (strcmp(la->v[i], lb->v[i])) return false;
    }
    return true;
}

static void test_work_entries(void)
{
    static const char MAIN_A[] =
        "static void a_main( PLAYER_WORK *ew )\n{\n\tif( ew->timer0 ){\n\t\tpl_char_set( ew, Char_Special, 5 ) ;\n"
        "\t\treturn ;\n\t}\n"
        "\tpl_char_set( ew, Char_Special, 5 ) ;\n\tpl_char_move( ew ) ;\n}\n\n";
    static const char *const set_plain[] = {"ew = work_get( 0, CHAIN_SHL_ST, LIST_TOP ) ;", "ew->jmp_addr = a_main ;",
                                            NULL};
    static const char *const set_cast[] = {"ew = work_get( 0, CHAIN_SHL_ST, LIST_TOP ) ;",
                                           "ew->jmp_addr = ( void * )a_main ;", NULL};
    char *path = util_path_join(test_root(), "src/shl38_01.c");
    McSrc *src = move_catalog_src_load(path);
    StrMap got, plain_e, cast_e;
    SmapVal v;
    free(path);

    /* test_a_cast_work_func_is_found: src/shl38_01.c:53 `ew->jmp_addr = ( void * )shl38_01_main ;` */
    CHECK(src != NULL);
    if (src) {
        CHECK(ct_work_entries(&src->funcs, &got) == CT_OK);
        CHECK_INT_EQ(smap_len(&got), 1);
        CHECK(smap_get(&got, "shl38_01_main", &v));
        if (smap_get(&got, "shl38_01_main", &v)) {
            const StrList *setters = v.p;
            CHECK_INT_EQ(setters->n, 1);
            if (setters->n == 1) CHECK_STR_EQ(setters->v[0], "Shl38_01_set");
        }
        ct_work_entries_free(&got);
    }
    {
        char *a = fn_text("a_set", set_plain), *b = fn_text("a_set", set_cast);
        char *ta = util_xmalloc(strlen(MAIN_A) + strlen(a) + 1), *tb = util_xmalloc(strlen(MAIN_A) + strlen(b) + 1);
        StrMap fa, fb;
        strcpy(ta, MAIN_A);
        strcat(ta, a);
        strcpy(tb, MAIN_A);
        strcat(tb, b);
        fa = csrc_parse_functions(ta);
        fb = csrc_parse_functions(tb);
        CHECK(ct_work_entries(&fa, &plain_e) == CT_OK);
        CHECK(ct_work_entries(&fb, &cast_e) == CT_OK);
        CHECK(same_work_entries(&plain_e, &cast_e));
        CHECK(smap_len(&plain_e) > 0);
        ct_work_entries_free(&plain_e);
        ct_work_entries_free(&cast_e);
        code_timing_reader_caches_clear();
        csrc_funcs_free(&fa);
        csrc_funcs_free(&fb);
        free(a);
        free(b);
        free(ta);
        free(tb);
    }

    /* test_the_effects_of_a_pls_file_are_read: _work_entries answers or refuses (Unsupported) on every src/pls*.c, and
     * at least one file places an entry */
    {
        char *dir = util_path_join(test_root(), "src");
        StrList names = util_list_dir(dir, "pls*.c");
        size_t placed = 0;
        CHECK(names.n > 0);
        for (size_t i = 0; i < names.n; i++) {
            char *p = util_path_join(dir, names.v[i]);
            McSrc *s = move_catalog_src_load(p);
            free(p);
            if (!s) continue;
            CtStatus st = ct_work_entries(&s->funcs, &got);
            CHECK(st == CT_OK || st == CT_UNSUPPORTED);
            if (st == CT_OK && smap_len(&got)) placed++;
            ct_work_entries_free(&got);
            code_timing_reader_caches_clear();
            move_catalog_src_free(s);
        }
        CHECK(placed > 0);
        strlist_free(&names);
        free(dir);
    }
    code_timing_reader_caches_clear();
    if (src) move_catalog_src_free(src);
}

/* EveryInitTests.test_no_routine_raises: init_step, spawn_flag, bumps_on_end and handover_by_end over every *_init of
 * src/s_pl*.c; no answer raises and unknown_log holds no internal error */
static void test_every_init(void)
{
    char *dir = util_path_join(test_root(), "src");
    StrList names = util_list_dir(dir, "s_pl*.c");
    StrMap empty;
    CtAnim stand = {21, 0};
    size_t total = 0, internal = 0;
    smap_init(&empty);
    code_timing_log_clear();
    for (size_t i = 0; i < names.n; i++) {
        char *p = util_path_join(dir, names.v[i]);
        McSrc *s = move_catalog_src_load(p);
        size_t it = 0;
        const char *name;
        SmapVal fv;
        free(p);
        if (!s) continue;
        while (smap_next(&s->funcs, &it, &name, &fv)) {
            size_t n = strlen(name);
            CtSpawnFlag *flag = NULL;
            if (n < 5 || strcmp(name + n - 5, "_init")) continue;
            total++;
            code_timing_init_step_free(code_timing_init_step(&s->funcs, name, NULL, &s->tables, &empty));
            CHECK(code_timing_spawn_flag(&s->funcs, name, &s->tables, &empty, &flag) == CT_OK);
            code_timing_spawn_flag_free(flag);
            (void)code_timing_bumps_on_end(&s->funcs, name);
            (void)code_timing_handover_by_end(&s->funcs, name, &stand, &s->tables, &empty);
        }
        code_timing_reader_caches_clear();
        move_catalog_src_free(s);
    }
    CHECK(total > 0);
    for (size_t i = 0; i < code_timing_unknown_log.n; i++)
        if (!strncmp(code_timing_unknown_log.v[i].text, "internal", 8)) {
            fprintf(stderr, "code_timing: %s: %s\n", code_timing_unknown_log.v[i].name,
                    code_timing_unknown_log.v[i].text);
            internal++;
        }
    CHECK_INT_EQ(internal, 0);
    code_timing_log_clear();
    smap_free(&empty);
    strlist_free(&names);
    free(dir);
}

/* ---- the cases that read the interpreter (code_timing_priv.h) ---- */

/* HandoverSyntheticTests.test_an_expression_without_a_call_does_not_fork */
static void test_an_expression_without_a_call_does_not_fork(void)
{
    StrBuf sb;
    StrMap funcs, consts;
    CtAnim target = {21, 6};
    CtInterp *it;
    CtStates out = {0};
    CtStatus st;
    sb_init(&sb);
    sb_puts(&sb, "static void a_init( PLAYER_WORK *pl_w )\n{\n");
    for (int i = 0; i < 14; i++) sb_printf(&sb, "\tpl_w->v%d = pl_w->a%d ? 1 : 2 ;\n", i, i);
    sb_puts(&sb, "\tpl_char_set( pl_w, Char_Special, 6 ) ;\n}\n");
    funcs = csrc_parse_functions(sb.s);
    smap_init(&consts);
    smap_set(&consts, "Char_Special", smap_val_i(21)); /* SPECIAL21 */
    it = ct_interp_new(&funcs, NULL, &consts, &target, false, NULL, NULL);
    st = ct_interp_run_entry(it, "a_init", NULL, &out);
    CHECK_INT_EQ((int64_t)st, (int64_t)CT_OK);
    if (st == CT_OK) {
        CHECK_INT_EQ((int64_t)out.n, 1); /* 2**14 paths if each ternary forked */
        ct_states_free(it, &out);
    }
    CHECK(ct_interp_steps(it) < 100);
    ct_interp_free(it);
    code_timing_reader_caches_clear();
    smap_free(&consts);
    csrc_funcs_free(&funcs);
    sb_free(&sb);
}

/* RepoIndexAliasTests.test_an_alias_or_a_cast_of_the_parameter_counts, on an index of hand-given definitions */
static void test_an_alias_or_a_cast_of_the_parameter_counts(void)
{
    static const struct {
        const char *name, *params[2], *body;
        uint64_t touches; /* bit i: parameter i */
    } defs[] = {
        {"by_alias", {"pl_w", "n"}, "{ PLAYER_WORK *p = pl_w ;\n pl_char_set( p, Char_Special, n ) ; }", 3},
        {"by_cast", {"pl_w", NULL}, "{ pl_char_move( ( PLAYER_WORK * )pl_w ) ; }", 1},
        {"by_field", {"pl_w", NULL}, "{ pl_char_set( pl_w->target_w, Char_Stand, 0 ) ; }", 1},
        {"direct", {"a", "pl_w"}, "{ pl_char_set( pl_w, Char_Stand, 0 ) ; }", 2}, /* an exact parameter is told apart */
        {"none", {"pl_w", NULL}, "{ pl_w->x = 1 ; }", 0},
    };
    CtRepoIndex *idx = ct_repo_index_empty();
    for (size_t i = 0; i < N_OF(defs); i++) {
        StrList params = {0};
        for (size_t k = 0; k < 2 && defs[i].params[k]; k++) strlist_push(&params, defs[i].params[k]);
        ct_repo_index_add(idx, defs[i].name, &params, defs[i].body, false);
        strlist_free(&params);
    }
    for (size_t i = 0; i < N_OF(defs); i++) {
        CtReach r;
        bool found = ct_repo_index_touches(idx, defs[i].name, &r);
        CHECK(found);
        if (found) {
            CHECK(!r.neg);
            CHECK_INT_EQ((int64_t)r.bits, (int64_t)defs[i].touches);
        }
    }
    ct_repo_index_free(idx);
}

typedef struct {
    const char *key;
    int64_t val;
} RefineEnt;

/* RefineTests._refine: refine(text, st, fr, truth) on a state with env and the frame ("f", None, {"pl_w": _OBJ}, 0,
 * (), {}); st.env must be want. */
static void check_refine(const char *text, bool truth, const RefineEnt *env, size_t nenv, const RefineEnt *want,
                         size_t nwant)
{
    StrMap funcs, bind, tables;
    CtInterp *it;
    CtState *st;
    CtFrame fr;
    smap_init(&funcs);
    smap_init(&bind);
    smap_init(&tables);
    smap_set(&bind, "pl_w", smap_val_p((void *)calc_sym(CT_OBJ)));
    it = ct_interp_new(&funcs, NULL, NULL, NULL, false, NULL, NULL);
    st = ct_state_new(it);
    for (size_t i = 0; i < nenv; i++) ct_state_set(st, calc_sym(env[i].key), true, env[i].val);
    fr.name = calc_sym("f");
    fr.fn = NULL;
    fr.bind = &bind;
    fr.depth = 0;
    fr.stack = NULL;
    fr.tables = &tables;
    CHECK_INT_EQ((int64_t)ct_interp_refine(it, text, st, &fr, truth), (int64_t)CT_OK);
    CHECK_INT_EQ((int64_t)st->env.n, (int64_t)nwant);
    for (size_t i = 0; i < nwant; i++) {
        bool known = false;
        int64_t v = 0;
        CHECK(ct_state_get(st, calc_sym(want[i].key), &known, &v) && known);
        CHECK_INT_EQ(v, want[i].val);
    }
    ct_interp_free(it);
    smap_free(&tables);
    smap_free(&bind);
    smap_free(&funcs);
}

static void test_refine(void)
{
    static const RefineEnt timer[] = {{"O.timer0", 2}}, both[] = {{"O.routine_2", 1}, {"O.timer0", 2}};
    /* test_a_true_or_records_nothing */
    check_refine("pl_w->routine_2 == 1 || pl_w->timer0 == 2", true, NULL, 0, NULL, 0);
    /* test_a_false_and_records_only_what_it_does_not_overwrite */
    check_refine("pl_w->routine_2 != 1 && pl_w->timer0 == 2", false, timer, N_OF(timer), timer, N_OF(timer));
    /* test_a_true_and_records_both_terms */
    check_refine("pl_w->routine_2 == 1 && pl_w->timer0 == 2", true, NULL, 0, both, N_OF(both));
}

void suite_code_timing(void)
{
    test_answers();
    test_line_numbers();
    test_relative_numbers();
    calc_root_set(test_root());
    test_repo_index();
    test_work_entries();
    test_an_expression_without_a_call_does_not_fork();
    test_an_alias_or_a_cast_of_the_parameter_counts();
    test_refine();
    test_every_init();
}
