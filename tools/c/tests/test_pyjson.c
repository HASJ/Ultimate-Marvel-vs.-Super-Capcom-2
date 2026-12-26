/* Tests of pyjson. The fixed cases in pyjson_cases.inc hold what Python 3.15.2's json module returns (handoff/py/json_gen_tests.py
 * wrote them); the rest are builder, getter and limit checks. The whole-corpus comparison with Python is the replay program
 * described in the report of Task 7, not a test. */
#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

#include "pyjson.h"
#include "test.h"
#include "util.h"

void suite_pyjson(void);

#include "pyjson_cases.inc"

static jmp_buf die_jmp;

static void on_die(const char *msg)
{
    (void)msg;
    longjmp(die_jmp, 1);
}

/* Evaluate expr and check that it calls util_die. */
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

/* Load text, which must be valid; the caller frees the value. */
static PyJson *load_ok(const char *text, size_t len)
{
    char *err = NULL;
    PyJson *v = pyjson_loads(text, len, &err);
    if (!v) {
        printf("unexpected loads error: %s, for \"%.60s\"\n", err, text);
        CHECK(v != NULL);
        util_die("test_pyjson: cannot continue");
    }
    return v;
}

/* The error text of a failing load, malloc'ed ("" when the load succeeded). */
static char *load_err(const char *text, size_t len)
{
    char *err = NULL;
    PyJson *v = pyjson_loads(text, len, &err);
    if (v) {
        pyjson_free(v);
        return util_xstrdup("");
    }
    return err;
}

static void check_err(const char *text, size_t len, const char *want)
{
    char *got = load_err(text, len);
    CHECK_STR_EQ(got, want);
    free(got);
}

#define ERR(lit, want) check_err((lit), sizeof(lit) - 1, (want))

static void check_err_prefix(const char *text, size_t len, const char *prefix)
{
    char *got = load_err(text, len);
    CHECK(strncmp(got, prefix, strlen(prefix)) == 0);
    if (strncmp(got, prefix, strlen(prefix)) != 0) printf("    got: %s\n", got);
    free(got);
}

static double bits_to_double(uint64_t bits)
{
    double d;
    memcpy(&d, &bits, sizeof d);
    return d;
}

/* ---- the fixed cases ---- */

static void test_round_trip_cases(void)
{
    static const int indents[4] = {-1, -1, 2, 2};
    static const bool sorts[4] = {false, true, false, true};
    static const bool asciis[4] = {true, false, false, true};
    for (size_t c = 0; c < sizeof round_cases / sizeof round_cases[0]; c++) {
        PyJson *v = load_ok(round_cases[c].in, round_cases[c].inlen);
        for (int k = 0; k < 4; k++) {
            char *got = pyjson_dumps(v, indents[k], sorts[k], asciis[k]);
            CHECK_STR_EQ(got, round_cases[c].out[k]);
            free(got);
        }
        /* loads(dumps(x)) == x, and the value equals a second load of the text */
        char *text = pyjson_dumps(v, -1, false, true);
        PyJson *w = load_ok(text, strlen(text));
        CHECK(pyjson_equal(w, v) == (pyjson_type(v) != PYJSON_FLOAT || !isnan(pyjson_get_float(v))));
        PyJson *again = load_ok(round_cases[c].in, round_cases[c].inlen);
        CHECK(pyjson_equal(v, again) == (pyjson_type(v) != PYJSON_FLOAT || !isnan(pyjson_get_float(v))));
        PyJson *copy = pyjson_copy(v);
        CHECK(pyjson_equal(copy, v) == (pyjson_type(v) != PYJSON_FLOAT || !isnan(pyjson_get_float(v))));
        pyjson_free(copy);
        pyjson_free(again);
        pyjson_free(w);
        free(text);
        pyjson_free(v);
    }
}

static void test_error_cases(void)
{
    for (size_t c = 0; c < sizeof error_cases / sizeof error_cases[0]; c++) check_err(error_cases[c].in, error_cases[c].inlen, error_cases[c].msg);
}

static void test_float_cases(void)
{
    for (size_t c = 0; c < sizeof float_cases / sizeof float_cases[0]; c++) {
        double d = bits_to_double(float_cases[c].bits);
        PyJson *v = pyjson_new_float(d);
        char *got = pyjson_dumps(v, -1, false, true);
        CHECK_STR_EQ(got, float_cases[c].repr);
        free(got);
        pyjson_free(v);
        PyJson *w = load_ok(float_cases[c].repr, strlen(float_cases[c].repr));
        double r = pyjson_get_float(w);
        CHECK(memcmp(&r, &d, sizeof d) == 0);
        pyjson_free(w);
    }
}

static void test_equal_cases(void)
{
    for (size_t c = 0; c < sizeof equal_cases / sizeof equal_cases[0]; c++) {
        PyJson *a = load_ok(equal_cases[c].a, strlen(equal_cases[c].a));
        PyJson *b = load_ok(equal_cases[c].b, strlen(equal_cases[c].b));
        CHECK_INT_EQ(pyjson_equal(a, b) ? 1 : 0, equal_cases[c].equal);
        pyjson_free(a);
        pyjson_free(b);
    }
}

static void test_indent_cases(void)
{
    for (size_t c = 0; c < sizeof indent_cases / sizeof indent_cases[0]; c++) {
        PyJson *v = load_ok(indent_cases[c].in, strlen(indent_cases[c].in));
        char *got = pyjson_dumps(v, indent_cases[c].indent, false, false);
        CHECK_STR_EQ(got, indent_cases[c].out);
        free(got);
        pyjson_free(v);
    }
}

/* ---- builders and getters ---- */

static void test_builders(void)
{
    PyJson *o = pyjson_new_object();
    pyjson_obj_set(o, "b", pyjson_new_int(1));
    pyjson_obj_set(o, "a", pyjson_new_cstr("x"));
    pyjson_obj_set(o, "b", pyjson_new_float(2.5)); /* keeps its place, takes the new value */
    CHECK_INT_EQ(pyjson_obj_len(o), 2);
    CHECK_STR_EQ(pyjson_obj_key(o, 0), "b");
    CHECK_STR_EQ(pyjson_obj_key(o, 1), "a");
    CHECK_INT_EQ(pyjson_obj_keylen(o, 1), 1);
    CHECK(pyjson_type(pyjson_obj_val(o, 0)) == PYJSON_FLOAT);
    CHECK(pyjson_obj_get(o, "a") != NULL);
    CHECK(pyjson_obj_get(o, "zz") == NULL);
    char *s = pyjson_dumps(o, -1, false, true);
    CHECK_STR_EQ(s, "{\"b\": 2.5, \"a\": \"x\"}");
    free(s);
    CHECK(pyjson_obj_del(o, "b"));
    CHECK(!pyjson_obj_del(o, "b"));
    pyjson_obj_set(o, "b", pyjson_new_bool(true)); /* a deleted and re-added key goes to the end */
    s = pyjson_dumps(o, -1, false, true);
    CHECK_STR_EQ(s, "{\"a\": \"x\", \"b\": true}");
    free(s);

    PyJson *arr = pyjson_new_array();
    pyjson_arr_append(arr, pyjson_new_null());
    pyjson_arr_append(arr, o);
    CHECK_INT_EQ(pyjson_arr_len(arr), 2);
    CHECK(pyjson_arr_get(arr, 1) == o);
    PyJson *copy = pyjson_copy(arr);
    CHECK(pyjson_equal(copy, arr));
    pyjson_obj_set(pyjson_arr_get(copy, 1), "c", pyjson_new_int(3)); /* the copy is deep */
    CHECK(!pyjson_equal(copy, arr));
    CHECK_INT_EQ(pyjson_obj_len(o), 2);
    DIES(pyjson_arr_get(arr, 2));
    DIES(pyjson_obj_key(o, 2));
    pyjson_free(copy);
    pyjson_free(arr);
    pyjson_free(NULL);
}

static void test_getters(void)
{
    PyJson *v = pyjson_new_string("a\0b", 3);
    CHECK_INT_EQ(pyjson_get_strlen(v), 3);
    CHECK_MEM_EQ(pyjson_get_str(v), "a\0b", 4);
    char *s = pyjson_dumps(v, -1, false, false);
    CHECK_STR_EQ(s, "\"a\\u0000b\"");
    free(s);
    DIES(pyjson_get_int(v));
    DIES(pyjson_get_bool(v));
    DIES(pyjson_get_float(v));
    DIES(pyjson_arr_len(v));
    DIES(pyjson_obj_len(v));
    pyjson_free(v);
    v = pyjson_new_int(-7);
    CHECK_INT_EQ(pyjson_get_int(v), -7);
    DIES(pyjson_get_str(v));
    pyjson_free(v);
    v = pyjson_new_bool(true);
    CHECK(pyjson_get_bool(v));
    pyjson_free(v);
    v = pyjson_new_float(0.5);
    CHECK(pyjson_get_float(v) == 0.5);
    pyjson_free(v);
    /* a key with a NUL is a distinct key */
    PyJson *o = pyjson_new_object();
    pyjson_obj_set_n(o, "a\0b", 3, pyjson_new_int(1));
    pyjson_obj_set_n(o, "a", 1, pyjson_new_int(2));
    CHECK_INT_EQ(pyjson_obj_len(o), 2);
    CHECK_INT_EQ(pyjson_get_int(pyjson_obj_get_n(o, "a\0b", 3)), 1);
    CHECK_INT_EQ(pyjson_get_int(pyjson_obj_get(o, "a")), 2);
    pyjson_free(o);
}

static void test_many_keys(void)
{
    PyJson *o = pyjson_new_object();
    char key[32];
    for (int k = 0; k < 5000; k++) {
        snprintf(key, sizeof key, "key%d", k);
        pyjson_obj_set(o, key, pyjson_new_int(k));
    }
    for (int k = 0; k < 5000; k += 2) {
        snprintf(key, sizeof key, "key%d", k);
        pyjson_obj_set(o, key, pyjson_new_int(-k)); /* replaces in place */
    }
    CHECK_INT_EQ(pyjson_obj_len(o), 5000);
    for (int k = 0; k < 5000; k++) {
        snprintf(key, sizeof key, "key%d", k);
        PyJson *v = pyjson_obj_get(o, key);
        CHECK(v != NULL && pyjson_get_int(v) == ((k % 2) ? k : -k));
    }
    for (int k = 0; k < 5000; k += 3) {
        snprintf(key, sizeof key, "key%d", k);
        CHECK(pyjson_obj_del(o, key));
    }
    CHECK_INT_EQ(pyjson_obj_len(o), 5000 - 1667);
    CHECK(pyjson_obj_get(o, "key3") == NULL);
    CHECK(pyjson_obj_get(o, "key4") != NULL);
    pyjson_free(o);
}

/* ---- rules that the fixed cases do not show ---- */

static void test_float_rules(void)
{
    PyJson *v;
    char *s;
    /* the numbers around the switch between fixed and exponent notation */
    static const struct {
        const char *text, *repr;
    } sw[] = {{"1e15", "1000000000000000.0"},      {"1e16", "1e+16"},        {"9999999999999998.0", "9999999999999998.0"},
              {"1e-4", "0.0001"},                  {"1e-5", "1e-05"},        {"0.00012345", "0.00012345"},
              {"0.000012345", "1.2345e-05"},       {"123456789012345678.0", "1.2345678901234568e+17"},
              {"1e22", "1e+22"},                   {"5e-324", "5e-324"},     {"1.5e-300", "1.5e-300"},
              {"100.0", "100.0"},                  {"-1e16", "-1e+16"},      {"-0.0", "-0.0"}};
    for (size_t k = 0; k < sizeof sw / sizeof sw[0]; k++) {
        v = load_ok(sw[k].text, strlen(sw[k].text));
        s = pyjson_dumps(v, -1, false, true);
        CHECK_STR_EQ(s, sw[k].repr);
        free(s);
        pyjson_free(v);
    }
    /* a number with an exponent is a float even without a point; 1e400 reads as infinity */
    v = load_ok("1e2", 3);
    CHECK(pyjson_type(v) == PYJSON_FLOAT);
    pyjson_free(v);
    v = load_ok("1e400", 5);
    CHECK(pyjson_get_float(v) == INFINITY);
    pyjson_free(v);
    v = load_ok("-0", 2);
    CHECK(pyjson_type(v) == PYJSON_INT && pyjson_get_int(v) == 0);
    pyjson_free(v);
}

static void test_dumps_strings(void)
{
    /* ensure_ascii escapes everything above 0x7e (DEL included) and writes astral characters as a surrogate pair */
    PyJson *v = pyjson_new_cstr("\x7f \xc3\xa9 \xf0\x9f\x98\x80 \xef\xbf\xbf");
    char *s = pyjson_dumps(v, -1, false, true);
    CHECK_STR_EQ(s, "\"\\u007f \\u00e9 \\ud83d\\ude00 \\uffff\"");
    free(s);
    s = pyjson_dumps(v, -1, false, false);
    CHECK_STR_EQ(s, "\"\x7f \xc3\xa9 \xf0\x9f\x98\x80 \xef\xbf\xbf\"");
    free(s);
    pyjson_free(v);
    v = pyjson_new_cstr("\xff");
    DIES(pyjson_dumps(v, -1, false, true)); /* not UTF-8 */
    pyjson_free(v);
}

static void test_limits(void)
{
    /* int64 */
    PyJson *v = load_ok("9223372036854775807", 19);
    CHECK_INT_EQ(pyjson_get_int(v), INT64_MAX);
    pyjson_free(v);
    v = load_ok("-9223372036854775808", 20);
    CHECK(pyjson_get_int(v) == INT64_MIN);
    pyjson_free(v);
    ERR("9223372036854775808", "Number out of int64 range: line 1 column 1 (char 0)");
    ERR("-9223372036854775809", "Number out of int64 range: line 1 column 1 (char 0)");
    ERR("[1, 123456789012345678901234567890]", "Number out of int64 range: line 1 column 5 (char 4)");
    /* an overflow or a lone surrogate gives way to a syntax error that Python would report */
    ERR("[99999999999999999999,]", "Illegal trailing comma before end of array: line 1 column 22 (char 21)");
    /* lone surrogates are an error in C, where Python keeps them */
    ERR("\"\\ud800\"", "Lone surrogate escape is not supported: line 1 column 2 (char 1)");
    ERR("\"\\udc00\"", "Lone surrogate escape is not supported: line 1 column 2 (char 1)");
    ERR("\"\\ud83d\\u0041\"", "Lone surrogate escape is not supported: line 1 column 2 (char 1)");
    ERR("\"\\ud83dx\"", "Lone surrogate escape is not supported: line 1 column 2 (char 1)");
    ERR("\"a\\ud83d\\ude00\\ude00\"", "Lone surrogate escape is not supported: line 1 column 15 (char 14)");
    v = load_ok("\"\\ud83d\\ude00\"", 14);
    CHECK_STR_EQ(pyjson_get_str(v), "\xf0\x9f\x98\x80");
    pyjson_free(v);
    /* text that is not UTF-8 */
    ERR("\xff", "Invalid UTF-8 at byte 0");
    ERR("[\"\xc0\x80\"]", "Invalid UTF-8 at byte 2");
    ERR("\"\xed\xa0\x80\"", "Invalid UTF-8 at byte 1");
    ERR("\"\xe4\xb8\"", "Invalid UTF-8 at byte 1");
    ERR("\"\xf4\x90\x80\x80\"", "Invalid UTF-8 at byte 1");
    /* nesting */
    StrBuf sb;
    sb_init(&sb);
    for (int k = 0; k < 100; k++) sb_putc(&sb, '[');
    for (int k = 0; k < 100; k++) sb_putc(&sb, ']');
    v = load_ok(sb.s, sb.len);
    char *flat = pyjson_dumps(v, -1, false, true);
    CHECK_STR_EQ(flat, sb.s);
    free(flat);
    pyjson_free(v);
    sb_clear(&sb);
    for (int k = 0; k < 5000; k++) sb_puts(&sb, "{\"a\":");
    check_err_prefix(sb.s, sb.len, "maximum recursion depth exceeded while decoding a JSON object");
    sb_clear(&sb);
    for (int k = 0; k < 5000; k++) sb_putc(&sb, '[');
    check_err_prefix(sb.s, sb.len, "maximum recursion depth exceeded while decoding a JSON array");
    sb_free(&sb);
    /* the error position counts code points */
    ERR("[\"\xc3\xa9\xf0\x9f\x98\x80\", ]", "Illegal trailing comma before end of array: line 1 column 6 (char 5)");
    /* a NUL after the text is data, not the end */
    ERR("1\0", "Extra data: line 1 column 2 (char 1)");
    /* err may be NULL */
    CHECK(pyjson_loads("[", 1, NULL) == NULL);
    PyJson *ok = pyjson_loads("[]", 2, NULL);
    CHECK(ok != NULL);
    pyjson_free(ok);
}

static void test_nan_identity(void)
{
    /* NaN literals are Python's one NaN object: equal inside containers, unequal bare */
    PyJson *a = load_ok("[NaN]", 5), *b = load_ok("[NaN]", 5);
    CHECK(pyjson_equal(a, b));
    CHECK(pyjson_equal(a, a));
    pyjson_free(a);
    pyjson_free(b);
    a = load_ok("NaN", 3);
    b = load_ok("NaN", 3);
    CHECK(!pyjson_equal(a, b));
    CHECK(!pyjson_equal(a, a));
    pyjson_free(a);
    pyjson_free(b);
    /* NaNs made by the builder are separate objects */
    a = pyjson_new_array();
    b = pyjson_new_array();
    pyjson_arr_append(a, pyjson_new_float(NAN));
    pyjson_arr_append(b, pyjson_new_float(NAN));
    CHECK(!pyjson_equal(a, b));
    pyjson_free(a);
    pyjson_free(b);
}

void suite_pyjson(void)
{
    test_round_trip_cases();
    test_error_cases();
    test_float_cases();
    test_equal_cases();
    test_indent_cases();
    test_builders();
    test_getters();
    test_many_keys();
    test_float_rules();
    test_dumps_strings();
    test_limits();
    test_nan_identity();
}
