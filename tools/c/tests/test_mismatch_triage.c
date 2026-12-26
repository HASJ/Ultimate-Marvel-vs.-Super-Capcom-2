/* Tests for mismatch_triage: the ten tests of the former tools/test_mismatch_triage.py (deleted after bd9d7e3), one C test each, with the same entries, then fixed
 * cases for the Python facts the port copies (expected values from Python 3.15.2). */
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

#include "mismatch_triage.h"
#include "pyjson.h"
#include "test.h"
#include "util.h"

void suite_mismatch_triage(void);

/* ---- the entries ---- */

static PyJson *json(const char *text)
{
    char *err = NULL;
    PyJson *v = pyjson_loads(text, strlen(text), &err);
    if (!v) util_die("test json: %s: %s", err, text);
    return v;
}

/* entry() of the Python test: the defaults, with the keys of the JSON object `over` put in their place. */
static PyJson *entry(const char *over)
{
    PyJson *e = json("{\"char\": \"00\", \"move_id\": \"sp_x:LP\", \"kind\": \"SPEC\", \"air\": false, \"status\": \"OK\", \"note\": \"\","
                     " \"computed\": {\"st\": \"7\", \"act\": \"3\", \"rec\": \"10\", \"hit\": \"+1\", \"blk\": \"-2\"},"
                     " \"measured\": {}, \"deltas\": {}, \"code_timers\": []}");
    PyJson *o = json(over);
    for (size_t i = 0; i < pyjson_obj_len(o); i++) pyjson_obj_set(e, pyjson_obj_key(o, i), pyjson_copy(pyjson_obj_val(o, i)));
    pyjson_free(o);
    return e;
}

/* A list that takes the entries given, ended by NULL. */
static PyJson *list(PyJson *first, ...)
{
    PyJson *arr = pyjson_new_array();
    va_list ap;
    va_start(ap, first);
    for (PyJson *e = first; e; e = va_arg(ap, PyJson *)) pyjson_arr_append(arr, e);
    va_end(ap);
    return arr;
}

static StrList strs(const char *a, const char *b)
{
    StrList l = {0};
    if (a) strlist_push(&l, a);
    if (b) strlist_push(&l, b);
    return l;
}

static size_t gate_count(PyJson *base, PyJson *new_, const StrList *allow)
{
    StrList out = mismatch_triage_gate(base, new_, allow);
    size_t n = out.n;
    strlist_free(&out);
    pyjson_free(base);
    pyjson_free(new_);
    return n;
}

/* The one line of a gate, or "" when there is none, or "(n lines)". */
static char gate_line[512];
static const char *gate1(PyJson *base, PyJson *new_)
{
    StrList out = mismatch_triage_gate(base, new_, NULL);
    if (out.n == 0) snprintf(gate_line, sizeof gate_line, "%s", "");
    else if (out.n == 1) snprintf(gate_line, sizeof gate_line, "%s", out.v[0]);
    else snprintf(gate_line, sizeof gate_line, "(%zu lines)", out.n);
    strlist_free(&out);
    pyjson_free(base);
    pyjson_free(new_);
    return gate_line;
}

/* ---- exceptions ---- */

static jmp_buf raise_jmp;
static char raised[512];

static void on_raise(const char *line)
{
    snprintf(raised, sizeof raised, "%s", line);
    longjmp(raise_jmp, 1);
}

static const char *check_causes_line(const char *causes)
{
    PyJson *c = json(causes);
    raised[0] = '\0';
    mismatch_triage_raise_hook = on_raise;
    if (setjmp(raise_jmp) == 0) mismatch_triage_check_causes(c);
    mismatch_triage_raise_hook = NULL;
    pyjson_free(c);
    return raised[0] ? raised : "ok";
}

/* mismatch_triage_iter_len on the JSON text: "ok n" or the exception's line. */
static char iter_out[512];
static const char *iter_len_line(const char *text)
{
    PyJson *v = json(text);
    raised[0] = '\0';
    mismatch_triage_raise_hook = on_raise;
    if (setjmp(raise_jmp) == 0) {
        size_t n = mismatch_triage_iter_len(v);
        snprintf(iter_out, sizeof iter_out, "ok %zu", n);
    } else {
        snprintf(iter_out, sizeof iter_out, "%s", raised);
    }
    mismatch_triage_raise_hook = NULL;
    pyjson_free(v);
    return iter_out;
}

/* ---- the ten Python tests ---- */

static void test_only_numeric_ok_rows_outside_abyss_are_real(void)
{
    PyJson *rows = list(entry("{\"deltas\": {\"rec\": 5}}"), entry("{\"deltas\": {\"act\": null}}"),
                        entry("{\"status\": \"SKIP\", \"deltas\": {\"rec\": 5}}"), entry("{\"char\": \"19\", \"deltas\": {\"rec\": 5}}"),
                        entry("{\"deltas\": {}}"), NULL);
    MismatchTriageRows r = mismatch_triage_real_rows(rows);
    CHECK_INT_EQ(r.n, 1);
    VEC_FREE(&r);
    pyjson_free(rows);
}

static void test_each_bucket(void)
{
#define DASH "{\"st\": \"7\", \"act\": \"-\", \"rec\": \"10\", \"hit\": \"-4\", \"blk\": \"-9\"}"
#define OPEN "{\"st\": \"7\", \"act\": \"3\", \"rec\": \"-\", \"hit\": \"KD\", \"blk\": \"-\"}"
    static const char *const cases[][2] = {
        {"chain", "{\"kind\": \"NORM\", \"note\": \"st_from_hit,keep_act,chain\", \"deltas\": {\"hit\": 10, \"blk\": 10}}"},
        {"busy", "{\"note\": \"non_attack\", \"deltas\": {\"rec\": -28}}"},
        {"adv-proj", "{\"computed\": " DASH ", \"deltas\": {\"hit\": 7, \"blk\": 7}}"},
        {"adv-normal", "{\"kind\": \"CMD\", \"deltas\": {\"blk\": 4}}"},
        {"adv-special", "{\"deltas\": {\"blk\": 7}}"},
        {"proj-spawn", "{\"computed\": " DASH ", \"deltas\": {\"st\": 6, \"rec\": -6}}"},
        {"proj-hyper", "{\"kind\": \"HYPER\", \"computed\": " DASH ", \"deltas\": {\"st\": -1, \"rec\": 77, \"blk\": 1}}"},
        {"proj-special", "{\"computed\": " DASH ", \"deltas\": {\"rec\": -55, \"hit\": 66}}"},
        {"open-hyper", "{\"kind\": \"HYPER\", \"computed\": " OPEN ", \"deltas\": {\"st\": 3, \"act\": 96}}"},
        {"open-special", "{\"computed\": " OPEN ", \"deltas\": {\"act\": 12}}"},
        {"startup", "{\"deltas\": {\"st\": -1}}"},
        {"startup", "{\"deltas\": {\"st\": -2, \"blk\": 73}}"},
        {"recovery", "{\"deltas\": {\"rec\": 15, \"blk\": -15}}"},
        {"mixed", "{\"deltas\": {\"st\": -1, \"rec\": 16, \"blk\": -16}}"},
    };
#undef DASH
#undef OPEN
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        PyJson *e = entry(cases[i][1]);
        CHECK_STR_EQ(mismatch_triage_bucket_of(e), cases[i][0]);
        pyjson_free(e);
    }
}

static void test_tags(void)
{
    PyJson *e = entry("{\"air\": true, \"deltas\": {\"st\": -1}, \"code_timers\": [\"f:1 timer0 {}\"]}");
    CHECK_INT_EQ(mismatch_triage_tags_of(e), MISMATCH_TRIAGE_TAG_ST1 | MISMATCH_TRIAGE_TAG_AIR | MISMATCH_TRIAGE_TAG_TIMERS);
    pyjson_free(e);
}

static void test_gate_is_clean_when_rows_leave_or_shrink(void)
{
    PyJson *base = list(entry("{\"deltas\": {\"rec\": 15}}"), entry("{\"move_id\": \"sp_y:LP\", \"deltas\": {\"st\": 2}}"), NULL);
    CHECK_INT_EQ(gate_count(base, list(entry("{\"deltas\": {\"rec\": 3}}"), NULL), NULL), 0);
}

static void test_gate_reports_a_new_column(void)
{
    CHECK_INT_EQ(gate_count(list(entry("{\"deltas\": {\"rec\": 5}}"), NULL), list(entry("{\"deltas\": {\"rec\": 5, \"st\": 1}}"), NULL), NULL), 1);
}

static void test_gate_reports_a_number_further_away(void)
{
    CHECK_INT_EQ(gate_count(list(entry("{\"deltas\": {\"rec\": 5}}"), NULL), list(entry("{\"deltas\": {\"rec\": -6}}"), NULL), NULL), 1);
}

static void test_gate_reports_a_column_that_went_blank(void)
{
    StrList allow = strs("00:sp_x:LP", NULL);
    CHECK_INT_EQ(gate_count(list(entry("{\"deltas\": {\"rec\": 5, \"st\": 1}}"), NULL), list(entry("{\"deltas\": {\"rec\": null}}"), NULL), NULL), 1);
    CHECK_INT_EQ(gate_count(list(entry("{\"deltas\": {\"rec\": 5, \"st\": 1}}"), NULL), list(entry("{\"deltas\": {\"rec\": null}}"), NULL), &allow), 0);
    strlist_free(&allow);
}

static void test_gate_skips_allowed_keys_and_rows_that_are_not_real(void)
{
    StrList allow = strs("00:sp_x:LP", NULL);
    CHECK_INT_EQ(gate_count(list(NULL), list(entry("{\"deltas\": {\"rec\": 1}}"), NULL), &allow), 0);
    CHECK_INT_EQ(gate_count(list(NULL), list(entry("{\"deltas\": {\"act\": null}}"), NULL), NULL), 0);
    strlist_free(&allow);
}

static void test_ledger_counts_explained_rows(void)
{
    PyJson *rows = list(entry("{\"deltas\": {\"rec\": 15}}"), entry("{\"move_id\": \"sp_y:LP\", \"deltas\": {\"rec\": 9}}"), NULL);
    PyJson *causes = json("{\"00:sp_x:LP\": {\"cause\": \"timer\", \"source\": \"s_pl00.c:1\"}}");
    MismatchTriageFiles files = mismatch_triage_ledger(rows, causes);
    CHECK_STR_EQ(files.names.v[0], "INDEX.md");
    CHECK(strstr(files.texts.v[0], "| recovery | 2 | 1 | 1 |") != NULL);
    mismatch_triage_files_free(&files);
    pyjson_free(rows);
    pyjson_free(causes);
}

/* ---- the Python facts, with values from Python 3.15.2 ---- */

static void test_numbers(void)
{
    /* an int against a float, exactly; f"{d:+g}" of an int and a float */
    CHECK_STR_EQ(gate1(list(entry("{\"deltas\": {\"rec\": 5}}"), NULL), list(entry("{\"deltas\": {\"rec\": -5.5}}"), NULL)),
                 "00:sp_x:LP: rec moved further from the measurement (+5 to -5.5)");
    CHECK_STR_EQ(gate1(list(entry("{\"deltas\": {\"rec\": 9007199254740993}}"), NULL), list(entry("{\"deltas\": {\"rec\": 9007199254740992.0}}"), NULL)), "");
    CHECK_STR_EQ(gate1(list(entry("{\"deltas\": {\"rec\": 9007199254740992.0}}"), NULL), list(entry("{\"deltas\": {\"rec\": 9007199254740993}}"), NULL)),
                 "00:sp_x:LP: rec moved further from the measurement (+9.0072e+15 to +9.0072e+15)");
    /* NaN is a number other than 0; -0.0, true and 0 are not; unknown columns go last */
    CHECK_STR_EQ(gate1(list(NULL), list(entry("{\"deltas\": {\"rec\": 1234567, \"st\": NaN, \"zz\": 1e16, \"Ab\": -0.0, \"act\": true}}"), NULL)),
                 "00:sp_x:LP: entered the report (st +nan, rec +1.23457e+06, zz +1e+16)");
    {
        PyJson *e = entry("{\"deltas\": {\"rec\": 1, \"st\": NaN, \"hit\": -0.0, \"blk\": true, \"act\": 0}}");
        StrList cols = mismatch_triage_number_columns(e);
        CHECK_INT_EQ(cols.n, 2);
        CHECK_STR_EQ(cols.n > 1 ? cols.v[0] : "", "rec");
        CHECK_STR_EQ(cols.n > 1 ? cols.v[1] : "", "st");
        strlist_free(&cols);
        pyjson_free(e);
    }
    /* st == -rec with an int and a float */
    {
        PyJson *e = entry("{\"kind\": \"HYPER\", \"computed\": {\"act\": \"-\"}, \"deltas\": {\"st\": 6, \"rec\": -6.0}}");
        CHECK_STR_EQ(mismatch_triage_bucket_of(e), "proj-spawn");
        pyjson_free(e);
    }
}

static void test_text_and_truth(void)
{
    PyJson *a = json("{\"char\": 1.5, \"move_id\": true}"), *b = json("{\"char\": null, \"move_id\": 1000000000000000000}");
    char *ka = mismatch_triage_row_key(a), *kb = mismatch_triage_row_key(b);
    CHECK_STR_EQ(ka, "1.5:True");
    CHECK_STR_EQ(kb, "None:1000000000000000000");
    free(ka);
    free(kb);
    pyjson_free(a);
    pyjson_free(b);
    {
        StrList in = {0}, out;
        const char *want[] = {"st", "rec", "Ab", "zz", "\xc3\xa9"};
        strlist_push(&in, "zz");
        strlist_push(&in, "Ab");
        strlist_push(&in, "rec");
        strlist_push(&in, "\xc3\xa9");
        strlist_push(&in, "st");
        out = mismatch_triage_ordered(&in);
        CHECK_INT_EQ(out.n, 5);
        for (size_t i = 0; i < 5 && i < out.n; i++) CHECK_STR_EQ(out.v[i], want[i]);
        strlist_free(&in);
        strlist_free(&out);
    }
    {
        PyJson *e1 = entry("{\"kind\": \"NORM\", \"note\": [\"chain\"], \"deltas\": {\"rec\": 3}}");
        PyJson *e2 = entry("{\"kind\": \"NORM\", \"note\": {\"non_attack\": 1}, \"deltas\": {\"rec\": 3}}");
        PyJson *t1 = entry("{\"air\": \"x\", \"deltas\": {\"st\": -1.0}, \"code_timers\": []}");
        PyJson *t2 = entry("{\"air\": 0.0, \"deltas\": {\"st\": -1}, \"code_timers\": [0]}");
        CHECK_STR_EQ(mismatch_triage_bucket_of(e1), "chain");
        CHECK_STR_EQ(mismatch_triage_bucket_of(e2), "busy");
        CHECK_INT_EQ(mismatch_triage_tags_of(t1), MISMATCH_TRIAGE_TAG_ST1 | MISMATCH_TRIAGE_TAG_AIR);
        CHECK_INT_EQ(mismatch_triage_tags_of(t2), MISMATCH_TRIAGE_TAG_ST1 | MISMATCH_TRIAGE_TAG_TIMERS);
        pyjson_free(e1);
        pyjson_free(e2);
        pyjson_free(t1);
        pyjson_free(t2);
    }
    {
        PyJson *v = json("{\"st\": \"1\", \"blk\": \"x\"}");
        char *f0 = mismatch_triage_fmt_values(NULL), *f1 = mismatch_triage_fmt_values(v), *c = mismatch_triage_cell("a|b||");
        CHECK_STR_EQ(f0, "-/-/-/-/-");
        CHECK_STR_EQ(f1, "1/-/-/-/x");
        CHECK_STR_EQ(c, "a\\|b\\|\\|");
        free(f0);
        free(f1);
        free(c);
        pyjson_free(v);
    }
}

static void test_check_causes(void)
{
    CHECK_STR_EQ(check_causes_line("{\"a'b\\n\": {\"cause\": \"x\"}}"), "ValueError: mismatch cause \"a'b\\n\" has no source");
    CHECK_STR_EQ(check_causes_line("{\"k\": {\"source\": \"s\", \"kind\": 5}}"),
                 "ValueError: mismatch cause 'k' has kind 5, not one of situational, residual");
    CHECK_STR_EQ(check_causes_line("{\"k\": {\"source\": \"s\", \"kind\": null}}"),
                 "ValueError: mismatch cause 'k' has kind None, not one of situational, residual");
    CHECK_STR_EQ(check_causes_line("{\"k\\\"'\": {\"source\": \"s\", \"kind\": \"bad'\"}}"),
                 "ValueError: mismatch cause 'k\"\\'' has kind \"bad'\", not one of situational, residual");
    CHECK_STR_EQ(check_causes_line("{\"k\": []}"), "ValueError: mismatch cause 'k' has no source");
    CHECK_STR_EQ(check_causes_line("{\"k\": {\"source\": 0}}"), "ValueError: mismatch cause 'k' has no source");
    CHECK_STR_EQ(check_causes_line("{\"k\": {\"source\": \"s\", \"kind\": \"residual\"}}"), "ok");
    CHECK_STR_EQ(check_causes_line("[]"), "AttributeError: 'list' object has no attribute 'items'");
}

static void test_gate_repeated_keys_and_blanks(void)
{
    /* before keeps the last entry of a repeated key; a column that went blank */
    PyJson *base = list(entry("{\"deltas\": {\"rec\": 5}}"), entry("{\"deltas\": {\"rec\": 9}}"), entry("{\"move_id\": \"b\", \"deltas\": {\"st\": 1}}"), NULL);
    PyJson *new_ = list(entry("{\"deltas\": {\"rec\": 8}}"), entry("{\"move_id\": \"b\", \"deltas\": {\"st\": null}}"), NULL);
    CHECK_STR_EQ(gate1(base, new_), "00:b: st lost its number (+1 to a blank)");
}

/* The files of mismatch_triage.ledger, the values from handoff/py/msplit_ledger_expect.py (Python 3.15.2). */
static void test_ledger_text(void)
{
    PyJson *rows = list(entry("{\"deltas\": {\"rec\": 15}}"), entry("{\"move_id\": \"m|x\", \"deltas\": {\"hit\": 2}}"),
                        entry("{\"char\": \"19\", \"deltas\": {\"rec\": 1}}"), NULL);
    PyJson *causes = json("{\"00:sp_x:LP\": {\"cause\": \"a|b\", \"source\": \"s.c:1\", \"kind\": \"residual\"}, \"zz\": {\"source\": 3},"
                          " \"aa\": {\"source\": \"x\"}}");
    MismatchTriageFiles files = mismatch_triage_ledger(rows, causes);
    PyJson *rows2, *causes2;
    CHECK_INT_EQ(files.names.n, 2);
    CHECK_STR_EQ(files.names.v[0], "INDEX.md");
    CHECK_STR_EQ(files.texts.v[0],
                 "# Mismatch triage\n\n2 real disagreement(s) in `mismatches/`: status OK, Abyss left out, and a column where both sides "
                 "hold a different number. Written by `tools/c/build/mismatch_triage ledger`; the causes come from "
                 "`mismatch_causes/`.\n\n| Bucket | Rows | Explained | Open |\n|--------|-----:|----------:|-----:|\n"
                 "| adv-special | 1 | 0 | 1 |\n| recovery | 1 | 1 | 0 |\n| total | 2 | 1 | 1 |\n\n| Tag | Rows |\n|-----|-----:|\n"
                 "| st-1 | 0 |\n| air | 0 |\n| timers | 0 |\n\n## Characters\n\n| Character | Rows | Explained | Open |\n"
                 "|-----------|-----:|----------:|-----:|\n| [ (00)](char_00.md) | 2 | 1 | 1 |\n\n## Causes without a real row\n\n"
                 "- `aa`\n- `zz`\n");
    CHECK_STR_EQ(files.names.v[1], "char_00.md");
    CHECK_STR_EQ(files.texts.v[1],
                 "# Mismatch triage:  (00)\n\n## adv-special (1)\n\n| Row | Move | Deltas | Tags | Cause |\n"
                 "|-----|------|--------|------|-------|\n| `00:m|x` |  | hit +2 |  |  |\n\n## recovery (1)\n\n"
                 "| Row | Move | Deltas | Tags | Cause |\n|-----|------|--------|------|-------|\n"
                 "| `00:sp_x:LP` |  | rec +15 |  | a\\|b (residual, `s.c:1`) |\n");
    mismatch_triage_files_free(&files);
    pyjson_free(rows);
    pyjson_free(causes);
    /* two characters: one file each, in id order, named after the first row's name */
    rows2 = list(entry("{\"deltas\": {\"rec\": 15}, \"name\": \"Ryu\"}"), entry("{\"char\": \"0a\", \"name\": \"Rogue\", \"deltas\": {\"hit\": 2}}"),
                 entry("{\"move_id\": \"sp_y:LP\", \"deltas\": {\"rec\": 9}}"), NULL);
    causes2 = json("{\"00:sp_x:LP\": {\"cause\": \"timer\", \"source\": \"s_pl00.c:1\"}}");
    files = mismatch_triage_ledger(rows2, causes2);
    CHECK_INT_EQ(files.names.n, 3);
    CHECK(strstr(files.texts.v[0], "| [Ryu (00)](char_00.md) | 2 | 1 | 1 |\n| [Rogue (0a)](char_0a.md) | 1 | 0 | 1 |\n") != NULL);
    CHECK_STR_EQ(files.names.v[1], "char_00.md");
    CHECK_STR_EQ(files.texts.v[1],
                 "# Mismatch triage: Ryu (00)\n\n## recovery (2)\n\n| Row | Move | Deltas | Tags | Cause |\n|-----|------|--------|------|-------|\n"
                 "| `00:sp_x:LP` | Ryu:  | rec +15 |  | timer (`s_pl00.c:1`) |\n| `00:sp_y:LP` |  | rec +9 |  |  |\n");
    CHECK_STR_EQ(files.names.v[2], "char_0a.md");
    CHECK_STR_EQ(files.texts.v[2],
                 "# Mismatch triage: Rogue (0a)\n\n## adv-special (1)\n\n| Row | Move | Deltas | Tags | Cause |\n"
                 "|-----|------|--------|------|-------|\n| `0a:sp_x:LP` | Rogue:  | hit +2 |  |  |\n");
    mismatch_triage_files_free(&files);
    pyjson_free(rows2);
    pyjson_free(causes2);
}

/* ---- Task 12b: the review's gaps, with values from Python 3.15.2 (handoff/py/triage_12b_expect.py) ---- */

static void test_fmt_deltas(void)
{
    static const char *const cases[][2] = {
        {"{\"deltas\": {\"rec\": 15, \"st\": -1, \"zz\": 2.5, \"Ab\": 0}}", "st -1, rec +15, zz +2.5"},
        {"{}", ""},
        {"{\"deltas\": null}", ""},
        {"{\"deltas\": {\"hit\": 1e16, \"blk\": -0.5, \"act\": NaN, \"\xc3\xa9\": 7, \"st\": true}}", "act +nan, hit +1e+16, blk -0.5, \xc3\xa9 +7"},
        {"{\"deltas\": {\"rec\": 9007199254740993}}", "rec +9.0072e+15"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        PyJson *e = json(cases[i][0]);
        char *s = mismatch_triage_fmt_deltas(e);
        CHECK_STR_EQ(s, cases[i][1]);
        free(s);
        pyjson_free(e);
    }
}

static void test_check_causes_unicode(void)
{
    /* repr() of printable non-ASCII (e, u with diaeresis, an emoji), of non-printable ones (\x85, ​, ͸, \xa0, \xad,
     * \U000e0001,  ), of control characters, quotes and backslashes */
    CHECK_STR_EQ(check_causes_line("{\"\xc3\xa9\xc2\x85\xe2\x80\x8b\xf0\x9f\x98\x80x\": {\"cause\": \"c\"}}"),
                 "ValueError: mismatch cause '\xc3\xa9\\x85\\u200b\xf0\x9f\x98\x80x' has no source");
    CHECK_STR_EQ(check_causes_line("{\"k\xc3\xbc\": {\"source\": \"s\", \"kind\": \"\xc3\xbc'\\\\\\u0007\xcd\xb8\xc2\xa0\"}}"),
                 "ValueError: mismatch cause 'k\xc3\xbc' has kind \"\xc3\xbc'\\\\\\x07\\u0378\\xa0\", not one of situational, residual");
    CHECK_STR_EQ(check_causes_line("{\"'\\\\\\\"\": {\"source\": \"s\", \"kind\": \"\xf3\xa0\x80\x81\xe2\x80\xa8\"}}"),
                 "ValueError: mismatch cause '\\'\\\\\"' has kind '\\U000e0001\\u2028', not one of situational, residual");
    CHECK_STR_EQ(check_causes_line("{\"\x7f\\u001f\xc2\x85\xc2\xad\": {\"source\": \"s\", \"kind\": \"\\\"'\"}}"),
                 "ValueError: mismatch cause '\\x7f\\x1f\\x85\\xad' has kind '\"\\'', not one of situational, residual");
}

static void test_iter_len(void)
{
    CHECK_STR_EQ(iter_len_line("{}"), "ok 0");
    CHECK_STR_EQ(iter_len_line("{\"a\": 1}"), "AttributeError: 'str' object has no attribute 'get'");
    CHECK_STR_EQ(iter_len_line("\"\""), "ok 0");
    CHECK_STR_EQ(iter_len_line("\"ab\""), "AttributeError: 'str' object has no attribute 'get'");
    CHECK_STR_EQ(iter_len_line("5"), "TypeError: 'int' object is not iterable");
    CHECK_STR_EQ(iter_len_line("null"), "TypeError: 'NoneType' object is not iterable");
    CHECK_STR_EQ(iter_len_line("true"), "TypeError: 'bool' object is not iterable");
    CHECK_STR_EQ(iter_len_line("1.5"), "TypeError: 'float' object is not iterable");
    CHECK_STR_EQ(iter_len_line("[]"), "ok 0");
    CHECK_STR_EQ(iter_len_line("[1, 2]"), "ok 2");
}

static void test_ordered_repeats(void)
{
    /* the Python's _ordered takes a set: {"st", "zz", "Ab"} gives ['st', 'Ab', 'zz'] */
    StrList in = {0}, out;
    const char *want[] = {"st", "Ab", "zz"};
    strlist_push(&in, "st");
    strlist_push(&in, "st");
    strlist_push(&in, "zz");
    strlist_push(&in, "zz");
    strlist_push(&in, "Ab");
    out = mismatch_triage_ordered(&in);
    CHECK_INT_EQ(out.n, 3);
    for (size_t i = 0; i < 3 && i < out.n; i++) CHECK_STR_EQ(out.v[i], want[i]);
    strlist_free(&in);
    strlist_free(&out);
}

void suite_mismatch_triage(void)
{
    test_only_numeric_ok_rows_outside_abyss_are_real();
    test_each_bucket();
    test_tags();
    test_gate_is_clean_when_rows_leave_or_shrink();
    test_gate_reports_a_new_column();
    test_gate_reports_a_number_further_away();
    test_gate_reports_a_column_that_went_blank();
    test_gate_skips_allowed_keys_and_rows_that_are_not_real();
    test_ledger_counts_explained_rows();
    test_numbers();
    test_text_and_truth();
    test_check_causes();
    test_gate_repeated_keys_and_blanks();
    test_ledger_text();
    test_fmt_deltas();
    test_check_causes_unicode();
    test_iter_len();
    test_ordered_repeats();
}
