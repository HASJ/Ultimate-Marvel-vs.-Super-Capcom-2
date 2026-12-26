/* Tests of csrc (the part of tools/move_editor/csrc.py before the walker). Two kinds of check:
 *   - Table-driven cases (csrc_cases.inc): the expected text of each came from running the Python on the same input, but for
 *     the expressions with a negative right operand, which are worked out by hand (the Python raised on them). The C
 *     side writes its result in the same text format and compares the strings.
 *   - Hand-written cases: the Python tests of tools/move_editor/test_catalog_forms.py that need only this part, with their
 *     expected values, and the limits the C port adds (depth, the `__tables__` name).
 * The text formats: a string is `"..."` with `\\`, `\"`, `\n`, `\r`, `\t` and `\xNN` escapes; a list of strings is `["a" "b"]`;
 * c_eval is `= <int>`, `unknown "<message>"` or `error <ExceptionName>`. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csrc.h"
#include "test.h"
#include "util.h"

void suite_csrc(void);

typedef struct {
    const char *a, *b;
} Case2;
typedef struct {
    const char *a, *b, *want;
} Case3;

#include "csrc_cases.inc"

#define COUNT(x) (sizeof(x) / sizeof((x)[0]))

/* ---- helpers ---- */

static jmp_buf die_jmp;

static void on_die(const char *msg)
{
    (void)msg;
    longjmp(die_jmp, 1);
}

#define DIES(expr)                                             \
    do {                                                       \
        volatile int died_ = 0;                                \
        util_die_hook = on_die;                                \
        if (setjmp(die_jmp) == 0) {                            \
            (void)(expr);                                      \
        } else {                                               \
            died_ = 1;                                         \
        }                                                      \
        util_die_hook = NULL;                                  \
        test_check(__FILE__, __LINE__, died_, "dies: " #expr); \
    } while (0)

static void put_esc(StrBuf *sb, const char *s)
{
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '\\') sb_puts(sb, "\\\\");
        else if (c == '"') sb_puts(sb, "\\\"");
        else if (c == '\n') sb_puts(sb, "\\n");
        else if (c == '\r') sb_puts(sb, "\\r");
        else if (c == '\t') sb_puts(sb, "\\t");
        else if (c >= 0x20 && c <= 0x7E) sb_putc(sb, (char)c);
        else sb_printf(sb, "\\x%02x", c);
    }
}

static void put_q(StrBuf *sb, const char *s)
{
    sb_putc(sb, '"');
    put_esc(sb, s);
    sb_putc(sb, '"');
}

static void put_qlist(StrBuf *sb, const StrList *l)
{
    sb_putc(sb, '[');
    for (size_t i = 0; i < l->n; i++) {
        if (i) sb_putc(sb, ' ');
        put_q(sb, l->v[i]);
    }
    sb_putc(sb, ']');
}

static void put_item(StrBuf *sb, const CItem *it)
{
    if (it->text) {
        put_q(sb, it->text);
        return;
    }
    sb_putc(sb, '[');
    for (size_t i = 0; i < it->n; i++) {
        if (i) sb_putc(sb, ' ');
        put_item(sb, &it->items[i]);
    }
    sb_putc(sb, ']');
}

static const char *tri(int v)
{
    return v < 0 ? "none" : (v ? "T" : "F");
}

/* Compare a result with its expectation; on a mismatch name the input first. Frees got. */
static void check_case(int line, const char *input, char *got, const char *want)
{
    if (strcmp(got, want) != 0) printf("  input: \"%s\"\n", input);
    test_check_str(__FILE__, line, got, want, "result", "expected");
    free(got);
}
#define CHECK_CASE(input, got, want) check_case(__LINE__, (input), (got), (want))

/* A function as csrc.py's tests build it: the body inside a one-parameter function, found by parse_functions. */
typedef struct {
    char *stripped;
    StrMap funcs;
    const CFunc *fn;
} PlainFn;

static void plain_fn(PlainFn *p, const char *body, const char *name)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "static Uint8 %s( PLAYER_WORK *pl_w )\n{\n%s\n}\n", name, body);
    char *text = sb_take(&sb);
    p->stripped = csrc_strip_comments(text);
    free(text);
    p->funcs = csrc_parse_functions(p->stripped);
    p->fn = csrc_func_get(&p->funcs, name);
}

static void plain_fn_free(PlainFn *p)
{
    csrc_funcs_free(&p->funcs);
    free(p->stripped);
}

static char *skips_text(bool ok, const CSkips *s)
{
    StrBuf sb;
    sb_init(&sb);
    if (!ok) {
        sb_puts(&sb, "none");
    } else {
        sb_puts(&sb, "skip [");
        for (size_t i = 0; i < s->skip.n; i++) sb_printf(&sb, "%s%lld", i ? " " : "", (long long)s->skip.v[i]);
        sb_puts(&sb, "] stop ");
        if (s->has_stop) sb_printf(&sb, "%lld", (long long)s->stop);
        else sb_puts(&sb, "none");
    }
    return sb_take(&sb);
}

/* ---- c_eval ---- */

static char *eval_text(const char *expr, const CEnv *env)
{
    CEvalResult r = csrc_c_eval(expr, env);
    StrBuf sb;
    sb_init(&sb);
    if (r.status == CEVAL_OK) {
        sb_printf(&sb, "= %lld", (long long)r.value);
    } else if (r.status == CEVAL_UNKNOWN) {
        sb_puts(&sb, "unknown ");
        put_q(&sb, r.msg);
    } else {
        sb_printf(&sb, "error %s", r.err);
    }
    csrc_eval_free(&r);
    return sb_take(&sb);
}

static const char TABLES_SRC[] =
    "static Uint8 t[] = { 1, 2, 3 + 4 } ;\nstatic Uint8 u[][2] = { { 5, 6 }, { 7, 8 } } ;\n"
    "static Sint16 v[] = { a, a + b, f( 1 ), 1.5f, t[1], u[1][1] } ;\nstatic Uint8 e[] = {} ;\n";

static void test_eval_cases(void)
{
    char *stripped = csrc_strip_comments(TABLES_SRC);
    StrMap tables = csrc_parse_int_tables(stripped);
    StrMap vars;
    smap_init(&vars);
    smap_set(&vars, "a", smap_val_i(3));
    smap_set(&vars, "b", smap_val_i(-2));
    smap_set(&vars, "c", smap_val_i(0));
    smap_set(&vars, "d", smap_val_i(7));
    smap_set(&vars, "n", smap_val_i(-1));
    smap_set(&vars, "k", smap_val_i(5));
    smap_set(&vars, "big", smap_val_i(2147483647));
    smap_set(&vars, "char_no_b_no", smap_val_i(4));
    CEnv env = {&vars, &tables};
    for (size_t i = 0; i < COUNT(EVAL_CASES); i++) CHECK_CASE(EVAL_CASES[i].a, eval_text(EVAL_CASES[i].a, &env), EVAL_CASES[i].want);
    CEnv none = {NULL, NULL};
    for (size_t i = 0; i < COUNT(EVAL_EMPTY_CASES); i++)
        CHECK_CASE(EVAL_EMPTY_CASES[i].a, eval_text(EVAL_EMPTY_CASES[i].a, &none), EVAL_EMPTY_CASES[i].want);
    smap_free(&vars);
    csrc_int_tables_free(&tables);
    free(stripped);
}

static void test_eval_limits(void)
{
    /* the C-only limits and the `__tables__` name (the Python keeps its tables in the env under that key) */
    char *stripped = csrc_strip_comments("static Uint8 t[] = { 1 } ;\n");
    StrMap tables = csrc_parse_int_tables(stripped);
    StrMap vars;
    smap_init(&vars);
    CEnv with_tables = {&vars, &tables};
    CHECK_CASE("__tables__ + 1", eval_text("__tables__ + 1", &with_tables), "error TypeError");
    CEnv no_tables = {&vars, NULL};
    CHECK_CASE("__tables__", eval_text("__tables__", &no_tables), "unknown \"__tables__\"");
    smap_set(&vars, "__tables__", smap_val_i(4));
    CHECK_CASE("__tables__ + 1", eval_text("__tables__ + 1", &no_tables), "= 5");
    smap_free(&vars);
    csrc_int_tables_free(&tables);
    free(stripped);

    /* an expression nested past CSRC_MAX_DEPTH stops the program, where Python raises RecursionError */
    char deep[2048];
    size_t n = CSRC_MAX_DEPTH + 50;
    memset(deep, '(', n);
    deep[n] = '1';
    memset(deep + n + 1, ')', n);
    deep[2 * n + 1] = '\0';
    CEnv e = {NULL, NULL};
    DIES(csrc_c_eval(deep, &e));
    /* a depth well inside the limit evaluates */
    char ok[64];
    memset(ok, '(', 20);
    ok[20] = '1';
    memset(ok + 21, ')', 20);
    ok[41] = '\0';
    CHECK_CASE(ok, eval_text(ok, &e), "= 1");
    /* int64 overflow stops the program */
    DIES(csrc_c_eval("0x7fffffffffffffff + 1", &e));
    DIES(csrc_c_eval("0x7fffffffffffffff * 2", &e));
}

/* ---- the table-driven families ---- */

static void test_strip_cases(void)
{
    for (size_t i = 0; i < COUNT(STRIP_CASES); i++) {
        char *s = csrc_strip_comments(STRIP_CASES[i].a);
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%d:", (int)strlen(s));
        put_esc(&sb, s);
        free(s);
        CHECK_CASE(STRIP_CASES[i].a, sb_take(&sb), STRIP_CASES[i].b);
    }
}

static void test_function_cases(void)
{
    for (size_t i = 0; i < COUNT(FUNC_CASES); i++) {
        char *stripped = csrc_strip_comments(FUNC_CASES[i].a);
        StrMap funcs = csrc_parse_functions(stripped);
        StrBuf sb;
        sb_init(&sb);
        size_t it = 0, k = 0;
        const char *key;
        SmapVal val;
        while (smap_next(&funcs, &it, &key, &val)) {
            const CFunc *fn = val.p;
            if (k++) sb_puts(&sb, " | ");
            sb_printf(&sb, "%s start=%lld lines=%d head=", key, (long long)fn->line_start, (int)fn->lines.n);
            put_q(&sb, fn->head);
            sb_puts(&sb, " [");
            for (size_t j = 0; j < fn->lines.n; j++) {
                if (j) sb_putc(&sb, ' ');
                sb_printf(&sb, "%lld:", (long long)fn->lines.v[j].line);
                put_q(&sb, fn->lines.v[j].text);
            }
            sb_putc(&sb, ']');
        }
        csrc_funcs_free(&funcs);
        free(stripped);
        CHECK_CASE(FUNC_CASES[i].a, sb_take(&sb), FUNC_CASES[i].b);
    }
}

static void put_comment_rows(StrBuf *sb, const CTable *t)
{
    for (size_t r = 0; r < t->entry_comments.n; r++) {
        if (r) sb_putc(sb, ' ');
        put_qlist(sb, &t->entry_comments.v[r]);
    }
}

static void test_table_cases(void)
{
    for (size_t i = 0; i < COUNT(TABLE_CASES); i++) {
        const char *raw = TABLE_CASES[i].a;
        char *stripped = csrc_strip_comments(raw);
        StrMap tabs = csrc_parse_tables(stripped, raw);
        StrBuf sb;
        sb_init(&sb);
        size_t it = 0;
        const char *key;
        SmapVal val;
        while (smap_next(&tabs, &it, &key, &val)) {
            const CTable *t = val.p;
            sb_printf(&sb, "%s pos=%lld end=%lld rows=[", key, (long long)t->pos, (long long)t->end);
            for (size_t r = 0; r < t->rows.n; r++) {
                if (r) sb_putc(&sb, ' ');
                put_qlist(&sb, &t->rows.v[r]);
            }
            sb_puts(&sb, "] cmts=[");
            put_comment_rows(&sb, t);
            sb_puts(&sb, "] | ");
        }
        csrc_tables_free(&tabs);
        StrMap noraw = csrc_parse_tables(stripped, NULL);
        sb_puts(&sb, "noraw:");
        it = 0;
        size_t k = 0;
        while (smap_next(&noraw, &it, &key, &val)) {
            if (k++) sb_putc(&sb, ' ');
            sb_printf(&sb, "%s=", key);
            put_comment_rows(&sb, val.p);
        }
        csrc_tables_free(&noraw);
        free(stripped);
        CHECK_CASE(raw, sb_take(&sb), TABLE_CASES[i].b);
    }
}

static void test_inttable_cases(void)
{
    for (size_t i = 0; i < COUNT(INTTABLE_CASES); i++) {
        char *stripped = csrc_strip_comments(INTTABLE_CASES[i].a);
        StrMap tabs = csrc_parse_int_tables(stripped);
        StrBuf sb;
        sb_init(&sb);
        size_t it = 0, k = 0;
        const char *key;
        SmapVal val;
        while (smap_next(&tabs, &it, &key, &val)) {
            if (k++) sb_puts(&sb, " | ");
            sb_printf(&sb, "%s ", key);
            put_item(&sb, val.p);
        }
        csrc_int_tables_free(&tabs);
        free(stripped);
        CHECK_CASE(INTTABLE_CASES[i].a, sb_take(&sb), INTTABLE_CASES[i].b);
    }
}

static void test_text_cases(void)
{
    for (size_t i = 0; i < COUNT(NORM_CASES); i++) {
        char *s = csrc_normalize_expr(NORM_CASES[i].a);
        StrBuf sb;
        sb_init(&sb);
        put_esc(&sb, s);
        free(s);
        CHECK_CASE(NORM_CASES[i].a, sb_take(&sb), NORM_CASES[i].want);
    }
    for (size_t i = 0; i < COUNT(SPLIT_CASES); i++) {
        StrList l = csrc_split_top_level(SPLIT_CASES[i].a, SPLIT_CASES[i].b[0]);
        StrBuf sb;
        sb_init(&sb);
        put_qlist(&sb, &l);
        strlist_free(&l);
        CHECK_CASE(SPLIT_CASES[i].a, sb_take(&sb), SPLIT_CASES[i].want);
    }
    for (size_t i = 0; i < COUNT(TERN_CASES); i++) {
        CTernary t;
        StrBuf sb;
        sb_init(&sb);
        if (csrc_ternary_branches(TERN_CASES[i].a, &t)) {
            put_q(&sb, t.cond);
            sb_putc(&sb, ' ');
            put_q(&sb, t.a);
            sb_putc(&sb, ' ');
            put_q(&sb, t.b);
            csrc_ternary_free(&t);
        } else {
            sb_puts(&sb, "none");
        }
        CHECK_CASE(TERN_CASES[i].a, sb_take(&sb), TERN_CASES[i].want);
    }
    for (size_t i = 0; i < COUNT(BAL_CASES); i++) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%lld", (long long)csrc_balanced_paren(BAL_CASES[i].a, atoi(BAL_CASES[i].b)));
        CHECK_CASE(BAL_CASES[i].a, sb_take(&sb), BAL_CASES[i].want);
    }
    for (size_t i = 0; i < COUNT(SPAWN_CASES); i++) {
        CSpawn sp;
        StrBuf sb;
        sb_init(&sb);
        if (csrc_cond_spawn(SPAWN_CASES[i].a, &sp)) {
            put_q(&sb, sp.prefix);
            sb_putc(&sb, ' ');
            put_q(&sb, sp.mid);
            sb_putc(&sb, ' ');
            put_q(&sb, sp.args);
            csrc_spawn_free(&sp);
        } else {
            sb_puts(&sb, "none");
        }
        CHECK_CASE(SPAWN_CASES[i].a, sb_take(&sb), SPAWN_CASES[i].want);
    }
    for (size_t i = 0; i < COUNT(TEST_CASES); i++) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "vc=%s stance=%s", tri(csrc_vc_test(TEST_CASES[i].a)), tri(csrc_stance_test(TEST_CASES[i].a)));
        CHECK_CASE(TEST_CASES[i].a, sb_take(&sb), TEST_CASES[i].want);
    }
    for (size_t i = 0; i < COUNT(HEADER_CASES); i++) {
        StrBuf sb;
        sb_init(&sb);
        sb_putc(&sb, csrc_is_control_header(HEADER_CASES[i].a) ? '1' : '0');
        CHECK_CASE(HEADER_CASES[i].a, sb_take(&sb), HEADER_CASES[i].want);
    }
}

static void put_guards(StrBuf *sb, const CGuards *g)
{
    sb_putc(sb, '[');
    for (size_t i = 0; i < g->n; i++) {
        if (i) sb_putc(sb, ' ');
        sb_putc(sb, '(');
        put_q(sb, g->v[i].cond);
        sb_printf(sb, " %d)", g->v[i].truth ? 1 : 0);
    }
    sb_putc(sb, ']');
}

static void test_scan_cases(void)
{
    for (size_t i = 0; i < COUNT(SCAN_CASES); i++) {
        PlainFn p;
        plain_fn(&p, SCAN_CASES[i].a, "chk");
        StrBuf sb;
        sb_init(&sb);
        /* each line of the function, then line 0 and a line past the end */
        size_t total = p.fn->lines.n + 2;
        for (size_t j = 0; j < total; j++) {
            int64_t ln = j < p.fn->lines.n ? p.fn->lines.v[j].line : (j == p.fn->lines.n ? 0 : (int64_t)p.fn->lines.n + 5);
            if (j) sb_putc(&sb, '\n');
            CGuards g = csrc_enclosing_guards(p.fn, ln);
            StrList blocks = csrc_enclosing_blocks(p.fn, ln);
            sb_printf(&sb, "%lld g=", (long long)ln);
            put_guards(&sb, &g);
            sb_puts(&sb, " b=");
            put_qlist(&sb, &blocks);
            if (j < p.fn->lines.n) {
                char *bh = csrc_braceless_header_before(p.fn, ln);
                sb_puts(&sb, " h=");
                if (bh) put_q(&sb, bh);
                else sb_puts(&sb, "none");
                free(bh);
            }
            csrc_guards_free(&g);
            strlist_free(&blocks);
        }
        CHECK_CASE(SCAN_CASES[i].a, sb_take(&sb), SCAN_CASES[i].b);
        plain_fn_free(&p);
    }
}

static void test_stance_cases(void)
{
    for (size_t i = 0; i < COUNT(STANCE_CASES); i++) {
        PlainFn p;
        plain_fn(&p, STANCE_CASES[i].a, "g_init");
        CSkips s;
        memset(&s, 0, sizeof s);
        bool ok = csrc_stance_switch_skips(p.fn, STANCE_CASES[i].b, &s);
        char *got = skips_text(ok, &s);
        if (ok) csrc_skips_free(&s);
        if (strcmp(got, STANCE_CASES[i].want) != 0) printf("  stance %s\n", STANCE_CASES[i].b);
        CHECK_CASE(STANCE_CASES[i].a, got, STANCE_CASES[i].want);
        plain_fn_free(&p);
    }
}

static const struct {
    const char *name;
    int64_t value;
} VALUE_DEFS[] = {{"type", 1}, {"A", 1}, {"B", 2}, {"C", 3}, {"ew_type", 2}, {"x", 0}, {"w", -1}, {"sub", 5}};

static bool value_of(void *ctx, const char *expr, int64_t *value)
{
    CEvalResult r = csrc_c_eval(expr, ctx);
    bool ok = r.status == CEVAL_OK;
    if (ok) *value = r.value;
    csrc_eval_free(&r);
    return ok;
}

static void test_value_cases(void)
{
    StrMap defs;
    smap_init(&defs);
    for (size_t i = 0; i < COUNT(VALUE_DEFS); i++) smap_set(&defs, VALUE_DEFS[i].name, smap_val_i(VALUE_DEFS[i].value));
    CEnv env = {&defs, NULL};
    for (size_t i = 0; i < COUNT(VALUE_CASES); i++) {
        PlainFn p;
        plain_fn(&p, VALUE_CASES[i].a, "g_init");
        CSkips s;
        memset(&s, 0, sizeof s);
        const char *err = NULL;
        bool ok = csrc_value_switch_skips(p.fn, value_of, &env, &env, &s, &err);
        char *got;
        if (!ok) {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "error %s", err ? err : "?");
            got = sb_take(&sb);
        } else {
            got = skips_text(true, &s);
            csrc_skips_free(&s);
        }
        CHECK_CASE(VALUE_CASES[i].a, got, VALUE_CASES[i].want);
        plain_fn_free(&p);
    }
    smap_free(&defs);
}

/* ---- the Python tests of test_catalog_forms.py that need only this part ---- */

static void test_python_expression_tests(void)
{
    /* ExpressionTests.test_table_subscripts */
    char *stripped = csrc_strip_comments("static Uint8 t[] = { 1, 2, 3 + 4 } ;\nstatic Uint8 u[][2] = { { 5, 6 }, { 7, 8 } } ;\n");
    StrMap tables = csrc_parse_int_tables(stripped);
    StrMap vars;
    smap_init(&vars);
    smap_set(&vars, "i", smap_val_i(1));
    CEnv env = {&vars, &tables};
    char *r = eval_text("t[i]", &env);
    CHECK_STR_EQ(r, "= 2");
    free(r);
    r = eval_text("t[2]", &env);
    CHECK_STR_EQ(r, "= 7");
    free(r);
    r = eval_text("u[i][0]", &env);
    CHECK_STR_EQ(r, "= 7");
    free(r);
    const char *bad[] = {"t[3]", "u[0]", "missing[0]"};
    for (size_t i = 0; i < COUNT(bad); i++) {
        CEvalResult res = csrc_c_eval(bad[i], &env);
        CHECK_INT_EQ(res.status, CEVAL_UNKNOWN);
        csrc_eval_free(&res);
    }
    smap_free(&vars);
    csrc_int_tables_free(&tables);
    free(stripped);

    /* test_parse_int_tables */
    stripped = csrc_strip_comments("static Uint8 a[] = { 0x44, 0x46 } ;\nstatic Uint8 b[][2] = { { 1, 2 }, { 3, 4 } } ;\nstatic int c = 5 ;");
    StrMap tbl = csrc_parse_int_tables(stripped);
    SmapVal v;
    CHECK(smap_get(&tbl, "a", &v));
    {
        StrBuf sb;
        sb_init(&sb);
        put_item(&sb, v.p);
        CHECK_STR_EQ(sb.s, "[\"0x44\" \"0x46\"]");
        sb_free(&sb);
    }
    CHECK(smap_get(&tbl, "b", &v));
    {
        StrBuf sb;
        sb_init(&sb);
        put_item(&sb, v.p);
        CHECK_STR_EQ(sb.s, "[[\"1\" \"2\"] [\"3\" \"4\"]]");
        sb_free(&sb);
    }
    CHECK(!smap_get(&tbl, "c", NULL));
    csrc_int_tables_free(&tbl);
    free(stripped);

    /* test_known_operand_decides_logic */
    StrMap flag0, flag1;
    smap_init(&flag0);
    smap_init(&flag1);
    smap_set(&flag0, "obj_flag", smap_val_i(0));
    smap_set(&flag1, "obj_flag", smap_val_i(1));
    CEnv e0 = {&flag0, NULL}, e1 = {&flag1, NULL};
    r = eval_text("obj_flag && com_seq_ck( pl_w, com_x, &pl_w->w ) && *pl_w->g >= 3", &e0);
    CHECK_STR_EQ(r, "= 0");
    free(r);
    r = eval_text("f( x ) || obj_flag", &e1);
    CHECK_STR_EQ(r, "= 1");
    free(r);
    CEvalResult res = csrc_c_eval("obj_flag && f( x )", &e1);
    CHECK_INT_EQ(res.status, CEVAL_UNKNOWN);
    csrc_eval_free(&res);
    smap_free(&flag0);
    smap_free(&flag1);

    /* the c_eval cases of the walker tests (lines 1195-1197) */
    StrMap a0, a1;
    smap_init(&a0);
    smap_init(&a1);
    smap_set(&a0, "a", smap_val_i(0));
    smap_set(&a1, "a", smap_val_i(1));
    CEnv ea0 = {&a0, NULL}, ea1 = {&a1, NULL}, empty = {NULL, NULL};
    r = eval_text("a ? 1U : 0U", &ea1);
    CHECK_STR_EQ(r, "= 1");
    free(r);
    r = eval_text("a ? 1U : 0U", &ea0);
    CHECK_STR_EQ(r, "= 0");
    free(r);
    r = eval_text("0x10UL + 2l", &empty);
    CHECK_STR_EQ(r, "= 18");
    free(r);
    smap_free(&a0);
    smap_free(&a1);
}

static void test_python_condition_tests(void)
{
    /* test_the_spawn_an_if_condition_runs */
    static const struct {
        const char *cond, *name;
    } spawn[] = {
        {"shl03_00_set( pl_w, 0, 0 )", "shl03_00"},
        {"!shl0f_00_set( pl_w, 0, 0 )", "shl0f_00"},
        {"!( pl_w->ef_w = shl15_02_set( pl_w, 0 ) )", "shl15_02"},
        {"( pl_w->ef_w = shl14_02_set( pl_w, pl_w->type ) ) == 0", "shl14_02"},
        {"ew = shl04_00_set( pl_w, 0 )", "shl04_00"},
        {"vs_sys_work.vs_end_flag && pls24_00_set( pl_w, 1 )", NULL},
        {"shl03_00_set( pl_w, 0, 0 ) + f( x )", NULL},
    };
    for (size_t i = 0; i < COUNT(spawn); i++) {
        CSpawn sp;
        bool ok = csrc_cond_spawn(spawn[i].cond, &sp);
        if (spawn[i].name) {
            CHECK(ok);
            if (ok) {
                CHECK_STR_EQ(sp.prefix, spawn[i].name);
                csrc_spawn_free(&sp);
            }
        } else {
            CHECK(!ok);
            if (ok) csrc_spawn_free(&sp);
        }
    }
    /* VariableCounterRowTests.test_the_test_of_team_type_3_is_read_either_way: 1 True, 0 False, -1 None */
    static const struct {
        const char *cond;
        int want;
    } vc[] = {
        {"pl_w->team_type == 3", 1},
        {"( pl_w->team_type != 3 )", 0},
        {"3 == pl_w->team_type", 1},
        {"ew->master_w->team_type == 3", 1},
        {"3 != ew->master_w->team_type", 0},
        {"mw->team_type == 3", -1},
        {"pl_w->team_type == 8", -1},
        {"pl_w->team_type == 3 || pl_w->team_type == 8", -1},
    };
    for (size_t i = 0; i < COUNT(vc); i++) {
        if (csrc_vc_test(vc[i].cond) != vc[i].want) printf("  cond: %s\n", vc[i].cond);
        CHECK_INT_EQ(csrc_vc_test(vc[i].cond), vc[i].want);
    }
}

static const char SWITCH_FMT_HEAD[] = "\tswitch( pl_w->pl_stance ){\n\tcase STANCE_AIR :\n\t\t";
static const char SWITCH_FMT_TAIL[] = "\n\tcase STANCE_STAND :\n\t\tpl_char_set( pl_w, Char_Special, 0 ) ;\n\t\tbreak ;\n\t}\n";

/* The StanceSwitchReaderTests helper: the switch with `air` in its STANCE_AIR arm, after `pre`. */
static bool stance_skips(const char *pre, const char *air, const char *stance, CSkips *out)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, pre);
    sb_puts(&sb, SWITCH_FMT_HEAD);
    sb_puts(&sb, air);
    sb_puts(&sb, SWITCH_FMT_TAIL);
    char *body = sb_take(&sb);
    PlainFn p;
    plain_fn(&p, body, "g_init");
    free(body);
    bool ok = csrc_stance_switch_skips(p.fn, stance, out);
    plain_fn_free(&p);
    return ok;
}

static void test_python_stance_switch_tests(void)
{
    const char *air = "pl_char_set( pl_w, Char_Special, 2 ) ;\n\t\treturn ;";
    CSkips s;
    memset(&s, 0, sizeof s);
    /* test_a_switch_after_a_braceless_header_or_a_stance_assignment_is_not_decided */
    CHECK(!stance_skips("\tif( pl_w->timer0 )\n", air, "air", &s));
    CHECK(!stance_skips("\tpl_w->pl_stance = STANCE_AIR ;\n", air, "air", &s));
    CHECK(stance_skips("", air, "air", &s));
    CHECK(s.has_stop); /* the same switch at the top level of the function is decided */
    csrc_skips_free(&s);
    /* the switch inside a block (test_a_switch_inside_a_block_is_not_decided, reader part) */
    memset(&s, 0, sizeof s);
    {
        PlainFn p;
        plain_fn(&p,
                 "\tif( pl_w->timer0 ){\n\tswitch( pl_w->pl_stance ){\n\tcase STANCE_AIR :\n\t\tpl_char_set( pl_w, Char_Special, 2 ) ;\n"
                 "\t\treturn ;\n\tcase STANCE_STAND :\n\t\tpl_char_set( pl_w, Char_Special, 0 ) ;\n\t\tbreak ;\n\t}\n\t}\n"
                 "\tpl_char_set( pl_w, Char_Special, 0 ) ;",
                 "g_init");
        CHECK(!csrc_stance_switch_skips(p.fn, "air", &s));
        plain_fn_free(&p);
    }
    /* test_a_break_that_is_not_a_line_of_its_own_is_not_decided */
    CHECK(!stance_skips("", "pl_char_set( pl_w, Char_Special, 1 ) ; break ;", "air", &s));
    CHECK(!stance_skips("", "goto done ;", "air", &s));
    CHECK(!stance_skips("", "pl_w->timer0 = 1 ; if( pl_w->timer1 ) return ;", "air", &s));
}

/* ---- small API checks ---- */

static void test_api_extras(void)
{
    /* the stance names */
    CHECK_STR_EQ(csrc_stance_of("STANCE_STAND"), "ground");
    CHECK_STR_EQ(csrc_stance_of("STANCE_CROUCH"), "crouch");
    CHECK_STR_EQ(csrc_stance_of("STANCE_AIR"), "air");
    CHECK(csrc_stance_of("STANCE_X") == NULL);
    CHECK_STR_EQ(csrc_stance_label("ground"), "STANCE_STAND");
    CHECK_STR_EQ(csrc_stance_label("crouch"), "STANCE_CROUCH");
    CHECK_STR_EQ(csrc_stance_label("air"), "STANCE_AIR");
    CHECK(csrc_stance_label("up") == NULL);
    /* version names */
    CHECK(csrc_uses_version("pl_w->atck_level + 0x31"));
    CHECK(csrc_uses_version("pl_w->atck_pk"));
    CHECK(!csrc_uses_version("pl_w->atck_no"));
    CHECK(csrc_uses_version("xatck_levelx")); /* a substring test, as in the Python */
    /* the event defaults */
    CEvent ev;
    CVer ver = {1, 0};
    csrc_event_init(&ev, "atck", "f", 7, ver);
    CHECK_STR_EQ(ev.kind, "atck");
    CHECK_STR_EQ(ev.func, "f");
    CHECK_INT_EQ(ev.line, 7);
    CHECK_INT_EQ(ev.ver.level, 1);
    CHECK_INT_EQ(ev.value, 0);
    CHECK_INT_EQ(ev.group, -1);
    CHECK_STR_EQ(ev.name, "");
    CHECK_INT_EQ(ev.args.n, 0);
    CHECK_INT_EQ(ev.tag.n, 0);
    csrc_event_free(&ev);
    /* the line sets */
    CLineSet a, b;
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    csrc_lineset_add(&a, 5);
    csrc_lineset_add(&a, 2);
    csrc_lineset_add(&a, 5);
    csrc_lineset_add(&b, 9);
    csrc_lineset_add(&b, 2);
    csrc_lineset_union(&a, &b);
    CHECK_INT_EQ(a.n, 3);
    CHECK_INT_EQ(a.v[0], 2);
    CHECK_INT_EQ(a.v[1], 5);
    CHECK_INT_EQ(a.v[2], 9);
    CHECK(csrc_lineset_has(&a, 9));
    CHECK(!csrc_lineset_has(&a, 3));
    VEC_FREE(&a);
    VEC_FREE(&b);
    /* csrc_func_new numbers the lines from 1 */
    CFunc *fn = csrc_func_new("g", "a\nb\nc");
    CHECK_INT_EQ(fn->lines.n, 3);
    CHECK_INT_EQ(fn->lines.v[2].line, 3);
    char *text = csrc_func_text(fn);
    CHECK_STR_EQ(text, "a\nb\nc");
    free(text);
    csrc_func_free(fn);
    /* tokenize: an Unknown message, then a token list */
    StrList toks;
    memset(&toks, 0, sizeof toks);
    char *msg = NULL;
    CHECK(csrc_tokenize("1 + a", &toks, &msg));
    CHECK_INT_EQ(toks.n, 3);
    strlist_free(&toks);
    memset(&toks, 0, sizeof toks);
    CHECK(!csrc_tokenize("1 @ a", &toks, &msg));
    CHECK(msg != NULL);
    free(msg);
    strlist_free(&toks);
    /* split_logic */
    StrList parts = csrc_split_logic("a && f( b && c ) && d", "&&");
    StrBuf sb;
    sb_init(&sb);
    put_qlist(&sb, &parts);
    CHECK_STR_EQ(sb.s, "[\"a\" \"f( b && c )\" \"d\"]");
    sb_free(&sb);
    strlist_free(&parts);
    /* the pattern table the dump uses */
    const char *name, *pattern;
    int flags;
    size_t n = 0;
    while (csrc_pattern_info(n, &name, &pattern, &flags)) n++;
    CHECK_INT_EQ(n, 25);
    CHECK(csrc_res()->block != NULL);
    CHECK(csrc_re_match("a+", 0, "aab"));
    CHECK(!csrc_re_match("b", 0, "ab"));
    CHECK(csrc_re_search("b", 0, "ab"));
    CHECK(csrc_re_fullmatch("a+b", 0, "aab"));
    CHECK(!csrc_re_fullmatch("a", 0, "ab"));
}

void suite_csrc(void)
{
    test_strip_cases();
    test_function_cases();
    test_table_cases();
    test_inttable_cases();
    test_eval_cases();
    test_eval_limits();
    test_text_cases();
    test_scan_cases();
    test_stance_cases();
    test_value_cases();
    test_python_expression_tests();
    test_python_condition_tests();
    test_python_stance_switch_tests();
    test_api_extras();
}
