/* The cases of tools/move_editor/test_keyboard2.py and test_polish14.py that need no window, for lib/session, as the
 * suite session. Each case names its Python method and class; the literals are the Python tests'. The files they write
 * are under test_tmp(). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "pyjson.h"
#include "session.h"
#include "test.h"
#include "util.h"

void suite_session(void);

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

static PyJson *json(const char *text)
{
    char *err = NULL;
    PyJson *v = pyjson_loads(text, strlen(text), &err);
    if (!v) util_die("test_session: %s in %s", err ? err : "bad JSON", text);
    return v;
}

/* a == b for a loaded value and a JSON literal */
static void check_json(const PyJson *got, const char *want_text)
{
    PyJson *want = json(want_text);
    bool same = pyjson_equal(got, want);
    if (!same) {
        char *text = pyjson_dumps(got, -1, true, true);
        printf("  got %s, want %s\n", text, want_text);
        free(text);
    }
    CHECK(same);
    pyjson_free(want);
}

static void check_clean(const char *raw_text, const char *want_text)
{
    PyJson *raw = json(raw_text);
    PyJson *got = session_clean_state(raw);
    check_json(got, want_text);
    pyjson_free(got);
    pyjson_free(raw);
}

/* the temp file session_save_state of this process writes for path, malloc'ed */
static char *temp_name(const char *path)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s.%lu.tmp", path, (unsigned long)GetCurrentProcessId());
    return sb_take(&sb);
}

/* a path in the folder of this suite, with no file left there by a run before */
static char *fresh_path(const char *name)
{
    char *dir = util_path_join(test_tmp(), "session");
    if (!util_mkdirs(dir)) util_die("cannot create %s", dir);
    char *path = util_path_join(dir, name);
    char *tmp = temp_name(path);
    remove(path);
    remove(tmp);
    free(tmp);
    free(dir);
    return path;
}

/* SessionTests.test_state_round_trip */
static void test_state_round_trip(void)
{
    const char *text = "{\"window\": {\"w\": 1400, \"h\": 900, \"x\": 10, \"y\": 20, \"zoomed\": true},"
                       " \"workspace\": \"Character\", \"inspector\": \"Knockback & Bounce\", \"char\": 5,"
                       " \"theme\": \"dark\", \"tree_search\": \"fireball\","
                       " \"sashes\": {\"tree\": 300, \"inspector\": 1000, \"dock\": 600}}";
    PyJson *state = json(text);
    char *path = fresh_path("state.json");
    CHECK(session_save_state(path, state));
    PyJson *back = session_load_state(path);
    check_json(back, text);
    char *written = util_read_text(path);
    CHECK(written != NULL);
    if (written) {
        PyJson *raw = json(written);
        PyJson *version = pyjson_obj_get(raw, "version");
        CHECK(version && pyjson_type(version) == PYJSON_INT && pyjson_get_int(version) == SESSION_STATE_VERSION);
        pyjson_free(raw);
    }
    char *tmp = temp_name(path);
    CHECK(!util_file_exists(tmp)); /* no temp file is left behind */
    free(tmp);
    free(written);
    pyjson_free(back);
    pyjson_free(state);
    free(path);
}

static void check_loads_nothing(const char *path)
{
    PyJson *got = session_load_state(path);
    check_json(got, "{}");
    pyjson_free(got);
}

/* SessionTests.test_missing_damaged_and_foreign_files_read_as_nothing_remembered */
static void test_missing_damaged_and_foreign_files_read_as_nothing_remembered(void)
{
    static const char *const texts[] = {"", "not json", "[1, 2]", "null", "{\"version\": 99, \"char\": 3}",
                                        "{\"char\": 3}"};
    char *path = fresh_path("s.json");
    check_loads_nothing(path);
    check_loads_nothing(NULL);
    for (size_t i = 0; i < N_OF(texts); i++) {
        CHECK(util_write_text(path, texts[i]));
        check_loads_nothing(path);
    }
    free(path);
}

/* SessionTests.test_values_of_the_wrong_type_are_dropped_not_trusted */
static void test_values_of_the_wrong_type_are_dropped_not_trusted(void)
{
    check_clean("{\"window\": {\"w\": \"wide\", \"h\": 900}, \"workspace\": 3, \"char\": 999, \"theme\": \"pink\","
                " \"tree_search\": 5, \"sashes\": {\"tree\": -4, \"dock\": \"x\"}, \"extra\": 1}",
                "{}");
    /* a state file of an editor that still had Try This Move holds its "Against" choice: it loads, without the key */
    check_clean("{\"group_edit\": true, \"try_against\": 42}", "{\"group_edit\": true}");
    char x500[501];
    memset(x500, 'x', 500);
    x500[500] = '\0';
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "{\"window\": {\"w\": 1000, \"h\": 800, \"x\": \"left\"}, \"char\": true, \"tree_search\": \"%s\"}",
              x500);
    PyJson *raw = json(sb.s);
    PyJson *ok = session_clean_state(raw);
    PyJson *window = pyjson_obj_get(ok, "window");
    CHECK(window != NULL);
    if (window) check_json(window, "{\"w\": 1000, \"h\": 800}");
    CHECK(pyjson_obj_get(ok, "char") == NULL); /* a bool is not a character id */
    PyJson *search = pyjson_obj_get(ok, "tree_search");
    CHECK(search && pyjson_get_strlen(search) == 200);
    pyjson_free(ok);
    pyjson_free(raw);
    sb_free(&sb);
}

/* SessionTests.test_save_to_a_read_only_place_fails_quietly */
static void test_save_to_a_read_only_place_fails_quietly(void)
{
    PyJson *state = json("{\"char\": 1}");
    char *path = util_path_join(test_tmp(), "session/no/such/dir/s.json");
    CHECK(!session_save_state(path, state));
    CHECK(!session_save_state(NULL, state));
    free(path);
    pyjson_free(state);
}

/* SessionTests.test_default_path_is_next_to_the_editor_and_ignored_by_git */
static void test_default_path_is_next_to_the_editor_and_ignored_by_git(void)
{
    char *got = session_default_path(test_root());
    char *want = util_path_join(test_root(), "tools/move_editor/" SESSION_STATE_NAME);
    CHECK_STR_EQ(got, want);
    char *ignore_path = util_path_join(test_root(), ".gitignore");
    char *ignore = util_read_text(ignore_path);
    CHECK(ignore && strstr(ignore, "tools/move_editor/" SESSION_STATE_NAME) != NULL);
    free(ignore);
    free(ignore_path);
    free(want);
    free(got);
}

/* the fake DPI calls: what each one answers, how often it was asked and with what */
static struct {
    long hresult;
    bool shcore_raises;
    int aware_result;
    int shcore_calls, shcore_value, user32_calls;
} dpi;

static bool fake_awareness(int value, long *hresult)
{
    dpi.shcore_calls++;
    dpi.shcore_value = value;
    if (dpi.shcore_raises) return false;
    *hresult = dpi.hresult;
    return true;
}

static bool fake_aware(int *result)
{
    dpi.user32_calls++;
    *result = dpi.aware_result;
    return true;
}

/* SessionTests.test_dpi_awareness_asks_windows_before_tk_and_degrades (its "linux" line has no C form) */
static void test_dpi_awareness_asks_windows_before_tk_and_degrades(void)
{
    const SessionDpiApi api = {fake_awareness, fake_aware};
    memset(&dpi, 0, sizeof dpi);
    CHECK_STR_EQ(session_enable_dpi_awareness(&api), "system");
    CHECK_INT_EQ(dpi.shcore_calls, 1);
    CHECK_INT_EQ(dpi.shcore_value, 1); /* system aware, as IDLE: Tk does not rescale per monitor */
    dpi.shcore_raises = true;
    dpi.aware_result = 1;
    CHECK_STR_EQ(session_enable_dpi_awareness(&api), "system");
    dpi.aware_result = 0;
    CHECK_STR_EQ(session_enable_dpi_awareness(&api), "none");
}

/* assertAlmostEqual: equal to seven places */
static bool almost(double a, double b)
{
    return fabs(a - b) < 5e-8;
}

/* SessionTests.test_scaling_stays_sane */
static void test_scaling_stays_sane(void)
{
    CHECK(almost(session_sane_scaling_d(1.3333), 1.3333));
    CHECK(session_sane_scaling_d(0.2) == SESSION_SCALING_MIN);
    CHECK(session_sane_scaling_d(40) == SESSION_SCALING_MAX);
    CHECK(session_sane_scaling(NULL) == SESSION_SCALING_DEFAULT);
    CHECK(session_sane_scaling("abc") == SESSION_SCALING_DEFAULT);
    CHECK(session_sane_scaling_d(NAN) == SESSION_SCALING_DEFAULT);
    CHECK(session_sane_scaling_d(INFINITY) == SESSION_SCALING_DEFAULT);
    CHECK(session_sane_scaling_d(-INFINITY) == SESSION_SCALING_DEFAULT);
    CHECK(session_dpi_factor(96.0 / 72.0) == 1.0);
    CHECK(session_dpi_factor(0.5) == 1.0); /* never shrink the layout below its 96 dpi size */
    CHECK(almost(session_dpi_factor(2 * 96.0 / 72.0), 2.0));
}

static void check_fit(const char *win_text, int screen_w, int screen_h, const char *want)
{
    PyJson *win = json(win_text);
    char *got = session_fit_geometry(win, screen_w, screen_h);
    CHECK_STR_EQ(got, want);
    free(got);
    pyjson_free(win);
}

/* SessionTests.test_a_remembered_window_is_kept_on_the_screen */
static void test_a_remembered_window_is_kept_on_the_screen(void)
{
    check_fit("{\"w\": 1500, \"h\": 900, \"x\": 40, \"y\": 30}", 1920, 1080, "1500x900+40+30");
    check_fit("{\"w\": 9000, \"h\": 9000}", 1920, 1080, "1920x1080");
    check_fit("{\"w\": 300, \"h\": 300}", 1920, 1080, "1200x740");
    check_fit("{\"w\": 1500, \"h\": 900, \"x\": 5000, \"y\": 5000}", 1920, 1080, "1500x900+1720+980");
    check_fit("{\"w\": 1500, \"h\": 900, \"x\": -9000, \"y\": -50}", 1920, 1080, "1500x900+-1300+0");
    check_fit("{\"w\": 1500, \"h\": 900}", 1000, 700, "1000x700"); /* a screen smaller than the minimum wins */
}

/* Polish14Tests.test_clean_state_drops_bad_folded_values */
static void test_clean_state_drops_bad_folded_values(void)
{
    check_clean("{\"folded\": \"Timing\"}", "{}");
    check_clean("{\"folded\": [\"Timing\", 3, \"\", \"Timing\"]}", "{\"folded\": [\"Timing\"]}");
    char x80[81];
    memset(x80, 'x', 80);
    x80[80] = '\0';
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "{\"folded\": [\"%s\"]}", x80);
    PyJson *raw = json(sb.s);
    PyJson *got = session_clean_state(raw);
    PyJson *folded = pyjson_obj_get(got, "folded");
    for (size_t i = 0; folded && i < pyjson_arr_len(folded); i++) {
        CHECK(pyjson_get_strlen(pyjson_arr_get(folded, i)) <= 40);
    }
    pyjson_free(got);
    pyjson_free(raw);
    sb_free(&sb);
}

/* Polish14Tests.test_old_inspector_tab_names_map_to_the_merged_tabs, its clean_state lines; the rest needs the
 * window */
static void test_old_inspector_tab_names_map_to_the_merged_tabs(void)
{
    static const char *const want[][2] = {
        {"Hit", "Hit, Guard & Stun"},        {"Guard & Stun", "Hit, Guard & Stun"},
        {"Knockback", "Knockback & Bounce"}, {"Bounce", "Knockback & Bounce"},
        {"Gauge", "Gauge, Cancels & Other"}, {"Cancels", "Gauge, Cancels & Other"},
        {"Other", "Gauge, Cancels & Other"}, {"Knockback & Bounce", "Knockback & Bounce"}};
    for (size_t i = 0; i < N_OF(want); i++) {
        StrBuf raw, clean;
        sb_init(&raw);
        sb_init(&clean);
        sb_printf(&raw, "{\"inspector\": \"%s\"}", want[i][0]);
        sb_printf(&clean, "{\"inspector\": \"%s\"}", want[i][1]);
        check_clean(raw.s, clean.s);
        sb_free(&raw);
        sb_free(&clean);
    }
}

void suite_session(void)
{
    test_state_round_trip();
    test_missing_damaged_and_foreign_files_read_as_nothing_remembered();
    test_values_of_the_wrong_type_are_dropped_not_trusted();
    test_save_to_a_read_only_place_fails_quietly();
    test_default_path_is_next_to_the_editor_and_ignored_by_git();
    test_dpi_awareness_asks_windows_before_tk_and_degrades();
    test_scaling_stays_sane();
    test_a_remembered_window_is_kept_on_the_screen();
    test_clean_state_drops_bad_folded_values();
    test_old_inspector_tab_names_map_to_the_merged_tabs();
}
