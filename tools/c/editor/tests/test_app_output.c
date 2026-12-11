/* test_app_output: the Output pane (app_output.c) on the suite's one withdrawn editor: it starts folded below the
 * workspaces, every status line lands in it with its time, an error report marks its line, sets the status and opens
 * the pane, the oldest lines go past the cap, the error colour follows the theme, and the day's log file gets every
 * line once a folder is named (a folder under test_tmp(): the tests never write into the repository). */
#include "app_test.h"

#include "fold_group.h"

void suite_app_output(void);

/* "HH:MM:SS  " at the start of line */
static bool has_time(const char *line)
{
    for (int i = 0; i < 8; i++) {
        bool colon = i == 2 || i == 5;
        if (colon ? line[i] != ':' : (line[i] < '0' || line[i] > '9')) return false;
    }
    return line[8] == ' ' && line[9] == ' ';
}

/* the pane's lines, split */
static StrList pane_lines(App *app)
{
    char *text = app_output_text(app);
    StrList lines = {0};
    char *start = text;
    for (char *p = text; *p; p++) {
        if (*p != '\n') continue;
        *p = 0;
        strlist_push(&lines, start);
        start = p + 1;
    }
    if (*start) strlist_push(&lines, start);
    free(text);
    return lines;
}

static const char *last_line(const StrList *lines)
{
    return lines->n ? lines->v[lines->n - 1] : "";
}

/* the text of the last range of tag in the pane's text, "" for none; malloc'ed */
static char *last_tagged(App *app, const char *tag)
{
    Tkc *tk = app->tk;
    if (!TKC_TRY(tk, app->output_text, "tag", "prevrange", tag, "end")) return util_xstrdup("");
    StrList range = tkc_result_list(tk);
    char *out = NULL;
    if (range.n == 2 && TKC_TRY(tk, app->output_text, "get", range.v[0], range.v[1])) out = util_xstrdup(tkc_result(tk));
    strlist_free(&range);
    return out ? out : util_xstrdup("");
}

static void fold_back(App *app)
{
    fold_group_set_folded(app->output_fold, true, true);
}

static void test_pane_exists_and_starts_folded(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    CHECK(app->output_fold != NULL && app->output_text != NULL && app->output_notebook != NULL);
    CHECK(app_output_folded(app));
    CHECK(!smap_get(&app->folded_groups, APP_OUTPUT_OPEN_NAME, NULL));
    /* packed at the bottom of the root, between the status bar (packed before it) and the workspaces (after it) */
    TKC(tk, "pack", "slaves", ".");
    StrList slaves = tkc_result_list(tk);
    size_t pane = slaves.n, ws = slaves.n;
    for (size_t i = 0; i < slaves.n; i++) {
        if (!strcmp(slaves.v[i], fold_group_path(app->output_fold))) pane = i;
        if (!strcmp(slaves.v[i], app->workspaces)) ws = i;
    }
    CHECK(pane < ws && ws < slaves.n);
    strlist_free(&slaves);
    TKC(tk, app->output_notebook, "tabs");
    StrList tabs = tkc_result_list(tk);
    CHECK_INT_EQ(tabs.n, 2); /* Output, then Changes (app_changes.c) */
    if (tabs.n == 2) {
        TKC(tk, app->output_notebook, "tab", tabs.v[0], "-text");
        CHECK_STR_EQ(tkc_result(tk), "Output");
        TKC(tk, app->output_notebook, "tab", tabs.v[1], "-text");
        CHECK(util_startswith(tkc_result(tk), "Changes"));
    }
    strlist_free(&tabs);
    TKC(tk, app->output_text, "cget", "-state");
    CHECK_STR_EQ(tkc_result(tk), "disabled");
    CHECK(tooltip_has(app->tips, fold_group_header(app->output_fold)));
    /* the start-up's load left its status line in the pane */
    StrList lines = pane_lines(app);
    CHECK(lines.n >= 1);
    for (size_t i = 0; i < lines.n; i++) {
        if (lines.v[i][0] != ' ') CHECK(has_time(lines.v[i]));
    }
    strlist_free(&lines);
    app_test_shared_end();
}

static void test_status_lines_go_to_the_pane_with_their_time(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    app_set_status(app, "Output test: first status.");
    StrList lines = pane_lines(app);
    CHECK(has_time(last_line(&lines)));
    CHECK_STR_EQ(last_line(&lines) + 10, "Output test: first status.");
    size_t n = lines.n;
    strlist_free(&lines);
    char *tagged = last_tagged(app, "status");
    CHECK(util_endswith(tagged, "Output test: first status.\n"));
    free(tagged);

    app_set_status(app, "Output test: first status."); /* the same text again: no second line */
    lines = pane_lines(app);
    CHECK_INT_EQ(lines.n, n);
    strlist_free(&lines);

    app_set_status_quiet(app, "Output test: a clock (0:01)."); /* the status changes, the pane does not */
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), "Output test: a clock (0:01).");
    lines = pane_lines(app);
    CHECK_INT_EQ(lines.n, n);
    strlist_free(&lines);

    app_set_status(app, "Output test: two\nlines."); /* the second line is indented to the text */
    lines = pane_lines(app);
    CHECK_INT_EQ(lines.n, n + 2);
    if (lines.n == n + 2) {
        CHECK_STR_EQ(lines.v[n] + 10, "Output test: two");
        CHECK_STR_EQ(lines.v[n + 1], "          lines.");
    }
    strlist_free(&lines);
    CHECK(app_output_folded(app)); /* a status line leaves the pane as it was */
    app_test_shared_end();
}

static void test_an_error_report_marks_its_line_sets_the_status_and_opens_the_pane(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    CHECK(app_output_folded(app));
    app_report_error(app, "Output test: %d boxes could not be read", 3);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), "Output test: 3 boxes could not be read");
    CHECK(!app_output_folded(app));
    CHECK(smap_get(&app->folded_groups, APP_OUTPUT_OPEN_NAME, NULL));
    StrList lines = pane_lines(app);
    CHECK(has_time(last_line(&lines)));
    CHECK_STR_EQ(last_line(&lines) + 10, "Output test: 3 boxes could not be read");
    size_t n = lines.n;
    strlist_free(&lines);
    char *tagged = last_tagged(app, "error");
    CHECK(has_time(tagged));
    CHECK_STR_EQ(tagged + 10, "Output test: 3 boxes could not be read\n");
    free(tagged);
    /* the status the report set is not logged a second time */
    app_set_status(app, "Output test: 3 boxes could not be read");
    lines = pane_lines(app);
    CHECK_INT_EQ(lines.n, n);
    strlist_free(&lines);
    fold_back(app);
    CHECK(!smap_get(&app->folded_groups, APP_OUTPUT_OPEN_NAME, NULL));
    app_test_shared_end();
}

static void test_the_error_colour_follows_the_theme(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    const char *mode = theme_mode(app->theme); /* static */
    app_set_theme(app, "light");
    TKC(tk, app->output_text, "tag", "cget", "error", "-foreground");
    CHECK_STR_EQ(tkc_result(tk), theme_light("warn"));
    TKC(tk, app->output_text, "cget", "-background");
    CHECK_STR_EQ(tkc_result(tk), theme_light("field_bg"));
    app_set_theme(app, "dark");
    TKC(tk, app->output_text, "tag", "cget", "error", "-foreground");
    CHECK_STR_EQ(tkc_result(tk), theme_dark("warn"));
    TKC(tk, app->output_text, "cget", "-background");
    CHECK_STR_EQ(tkc_result(tk), theme_dark("field_bg"));
    app_set_theme(app, mode);
    app_test_shared_end();
}

static void test_the_oldest_lines_go_past_the_cap(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    app->output_max_lines = 5;
    for (int i = 1; i <= 8; i++) {
        char text[32];
        snprintf(text, sizeof text, "cap line %d", i);
        app_output_append(app, APP_OUT_JOB, text);
    }
    StrList lines = pane_lines(app);
    CHECK_INT_EQ(lines.n, 5);
    for (size_t i = 0; i < lines.n && i < 5; i++) {
        char want[32];
        snprintf(want, sizeof want, "cap line %zu", i + 4);
        CHECK_STR_EQ(lines.v[i] + 10, want);
    }
    strlist_free(&lines);
    char *tagged = last_tagged(app, "job");
    CHECK(util_endswith(tagged, "cap line 7\n") == false && util_endswith(tagged, "cap line 8\n"));
    free(tagged);
    app->output_max_lines = 0;
    app_test_shared_end();
}

/* An open pane is remembered as the name APP_OUTPUT_OPEN_NAME among the folded groups; a state that does not name it
 * (an older file) leaves the pane folded. */
static void test_the_open_pane_is_remembered_with_the_folded_groups(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    app_output_show(app);
    PyJson *st = app_state_snapshot(app);
    const PyJson *folded = pyjson_obj_get(st, "folded");
    bool named = false;
    for (size_t i = 0; folded && i < pyjson_arr_len(folded); i++)
        named |= !strcmp(pyjson_get_str(pyjson_arr_get(folded, i)), APP_OUTPUT_OPEN_NAME);
    CHECK(named);
    pyjson_free(st);
    StrList names = {0};
    app_set_folded_groups(app, &names);
    CHECK(app_output_folded(app));
    strlist_push(&names, APP_OUTPUT_OPEN_NAME);
    app_set_folded_groups(app, &names);
    strlist_free(&names);
    CHECK(!app_output_folded(app));
    fold_back(app);
    CHECK(app_output_folded(app));
    CHECK_INT_EQ(smap_len(&app->folded_groups), 0);
    app_test_shared_end();
}

static char *read_file(const char *path)
{
    size_t n = 0;
    unsigned char *b = util_read_bytes(path, &n);
    if (!b) return NULL;
    char *s = util_xstrndup((const char *)b, n);
    free(b);
    return s;
}

/* The day's log file: nothing is logged until a folder is named (the editor of the tests names none, so they never write
 * into the repository); then the pane's text so far and every new line land in <folder>/YYYY-MM-DD.log; a folder that
 * cannot be made is reported once in the pane and ends the logging. */
static void test_the_pane_lines_go_to_the_day_s_log_file(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    CHECK(app->output_log_dir == NULL);
    char dir[MAX_PATH * 2], path[MAX_PATH * 2 + 32];
    snprintf(dir, sizeof dir, "%s\\output_logs", test_tmp());
    SYSTEMTIME st;
    GetLocalTime(&st);
    snprintf(path, sizeof path, "%s\\%04u-%02u-%02u.log", dir, (unsigned)st.wYear, (unsigned)st.wMonth, (unsigned)st.wDay);
    DeleteFileA(path);
    app_set_status(app, "Log test: before the folder.");
    char *before = app_output_text(app);
    app_output_set_log_dir(app, dir);
    char *text = read_file(path);
    CHECK(text != NULL);
    if (text) CHECK_STR_EQ(text, before); /* the pane so far, at once */
    free(text);
    free(before);
    app_set_status(app, "Log test: one line.");
    app_report_error(app, "Log test: an error.");
    text = read_file(path);
    CHECK(text && strstr(text, "  Log test: one line.\n") && util_endswith(text, "  Log test: an error.\n"));
    char *pane = app_output_text(app);
    CHECK(text && !strcmp(text, pane)); /* the file holds what the pane holds, line for line */
    free(pane);
    free(text);
    fold_back(app);

    /* a folder under a file cannot be made: one error line, no more logging */
    char blocker[MAX_PATH * 2 + 16], bad[MAX_PATH * 2 + 32];
    snprintf(blocker, sizeof blocker, "%s\\a_file", dir);
    CHECK(util_write_text(blocker, "not a folder\n"));
    snprintf(bad, sizeof bad, "%s\\logs", blocker);
    app_output_set_log_dir(app, bad);
    CHECK(app->output_log_dir == NULL);
    char *said = app_output_text(app);
    CHECK_INT_EQ(util_endswith(said, "; this session is no longer logged to a file.\n"), 1);
    free(said);
    app_set_status(app, "Log test: after the failure.");
    said = app_output_text(app);
    CHECK(util_endswith(said, "  Log test: after the failure.\n"));
    free(said);
    app_output_set_log_dir(app, NULL);
    app_test_shared_end();
}

void suite_app_output(void)
{
    test_pane_exists_and_starts_folded();
    test_the_open_pane_is_remembered_with_the_folded_groups();
    test_status_lines_go_to_the_pane_with_their_time();
    test_an_error_report_marks_its_line_sets_the_status_and_opens_the_pane();
    test_the_error_colour_follows_the_theme();
    test_the_oldest_lines_go_past_the_cap();
    test_the_pane_lines_go_to_the_day_s_log_file();
    app_test_shared_close();
}
