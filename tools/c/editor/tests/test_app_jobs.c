/* test_app_jobs: Measure & Update Movelist and Rebuild EXE (app_jobs.c) on a scratch game root, with a fake measurer
 * and a fake cmake. Ports test_editor.py MoveEditorVerificationTests (test_27, test_27b, test_28) and test_keyboard2.py
 * BackgroundCommandTests, and adds the close and final-copy gate checks of the stage 6 plan's review focus 2 and 3.
 *
 * The fakes are this test program run again as a hidden child: "move_editor_tests.exe app_jobs --jobs-helper lines=F
 * wait=F done=F exit=N" prints the file F, waits until the file F exists, writes the file F and exits with N (each part
 * optional; the runner selects this suite by "app_jobs", and no other part is a suite name). Given --cancel-file F (the
 * measurer passes it), the wait ends when F exists: it prints CANCELLED and exits with 3, as measure_movelists does. The measurer's tool hook
 * (editor_data_set_tool_argv) gives that command for gen_movelists and measure_movelists; the fake cmake is a .cmd file
 * that runs it for --build and exits 0 for --install. Nothing runs the game, a real build or a real measurement, and
 * only files under test_tmp() are written. */
#include "app_test.h"

#include <stdarg.h>

void suite_app_jobs(void);

/* ---- the helper child ---- */

static const char *arg_value(int argc, char **argv, const char *key)
{
    size_t n = strlen(key);
    for (int i = 1; i < argc; i++)
        if (!strncmp(argv[i], key, n)) return argv[i] + n;
    return NULL;
}

static bool is_helper(int argc, char **argv)
{
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--jobs-helper")) return true;
    return false;
}

static void jobs_helper(int argc, char **argv)
{
    const char *lines = arg_value(argc, argv, "lines="), *wait = arg_value(argc, argv, "wait=");
    const char *done = arg_value(argc, argv, "done="), *code = arg_value(argc, argv, "exit=");
    const char *cancel = NULL; /* measure_movelists' --cancel-file PATH, which the measurer adds */
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--cancel-file")) cancel = argv[i + 1];
    const char *args_out = arg_value(argc, argv, "argsout="); /* the measurer's arguments, one line */
    if (args_out) {
        StrBuf sb;
        sb_init(&sb);
        for (int i = 1; i < argc; i++) sb_printf(&sb, "%s%s", i > 1 ? " " : "", argv[i]);
        util_write_text(args_out, sb.s);
        sb_free(&sb);
    }
    if (lines) {
        size_t n = 0;
        unsigned char *b = util_read_bytes(lines, &n);
        if (b) fwrite(b, 1, n, stdout);
        free(b);
        fflush(stdout);
    }
    if (wait) {
        ULONGLONG t0 = GetTickCount64();
        while (!util_file_exists(wait) && GetTickCount64() - t0 < 60000) {
            if (cancel && util_file_exists(cancel)) { /* as measure_movelists does: nothing written, exit code 3 */
                fputs("CANCELLED\n", stdout);
                fflush(stdout);
                ExitProcess(3);
            }
            Sleep(10);
        }
    }
    if (done) util_write_text(done, "done\n");
    fflush(stdout);
    ExitProcess(code ? (UINT)atoi(code) : 0);
}

/* ---- the scratch root and the files ---- */

static char *fmt(const char *f, ...) UTIL_PRINTF(1, 2);
static char *fmt(const char *f, ...)
{
    StrBuf sb;
    sb_init(&sb);
    va_list ap;
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    return sb_take(&sb);
}

static char root[MAX_PATH];          /* the scratch game root */
static char self_exe[MAX_PATH];      /* this program */
static char release[MAX_PATH * 2];   /* the fakes wait for it */
static char done_flag[MAX_PATH * 2]; /* a fake writes it when it ends */
static char page_out[MAX_PATH * 2];  /* the installed page the measurement copies to */
static char calls_file[MAX_PATH * 2];
static char args_file[MAX_PATH * 2]; /* the fake measurer writes its arguments there */

static void put_file(const char *path, const char *text)
{
    char *dir = util_xstrdup(path);
    char *slash = strrchr(dir, '\\');
    if (slash) {
        *slash = 0;
        util_mkdirs(dir);
    }
    free(dir);
    CHECK(util_write_bytes(path, text, strlen(text)));
}

static char *read_all(const char *path)
{
    size_t n = 0;
    unsigned char *b = util_read_bytes(path, &n);
    if (!b) return NULL;
    char *s = util_xstrndup((const char *)b, n);
    free(b);
    return s;
}

static int count_lines(const char *path)
{
    char *s = read_all(path);
    int n = 0;
    for (const char *p = s; p && *p; p++) n += *p == '\n';
    free(s);
    return n;
}

static void setup_root(void)
{
    snprintf(root, sizeof root, "%s\\jobs_root", test_tmp());
    GetModuleFileNameA(NULL, self_exe, (DWORD)sizeof self_exe);
    snprintf(release, sizeof release, "%s\\release.flag", root);
    snprintf(done_flag, sizeof done_flag, "%s\\done.flag", root);
    snprintf(page_out, sizeof page_out, "%s\\ports\\build-dist\\movelists\\char_00.ml", root);
    snprintf(calls_file, sizeof calls_file, "%s\\calls.txt", root);
    snprintf(args_file, sizeof args_file, "%s\\measure_args.txt", root);
    char *p = fmt("%s\\ports\\build-dist\\mvc2dc.exe", root);
    put_file(p, "dummy exe\n");
    free(p);
    p = fmt("%s\\ports\\port\\dist\\movelists\\char_00.ml", root);
    put_file(p, "measured page\n");
    free(p);
}

/* a fresh start: nothing released, no done flag, no installed page, no calls */
static void reset_files(void)
{
    App scratch = {0};
    scratch.repo_root = root;
    CHECK(app_clear_rebuild_needed(&scratch));
    DeleteFileA(release);
    DeleteFileA(done_flag);
    DeleteFileA(page_out);
    DeleteFileA(calls_file);
    DeleteFileA(args_file);
}

static void do_release(void)
{
    put_file(release, "go\n");
}

static bool wait_workers(unsigned ms)
{
    ULONGLONG t0 = GetTickCount64();
    while (app_jobs_live_workers() != 0 && GetTickCount64() - t0 < ms) Sleep(5);
    return app_jobs_live_workers() == 0;
}

/* ---- the fake measurer (editor_data_set_tool_argv) ---- */

static struct {
    volatile LONG calls;      /* measurements started (gen_movelists asked for) */
    volatile DWORD thread;    /* the thread that asked */
    volatile LONG die;        /* util_die in the hook */
    char lines[MAX_PATH * 2]; /* "" : print nothing */
    bool wait, done;
    int code;
} fake;

static void fake_reset(void)
{
    fake.calls = 0;
    fake.thread = 0;
    fake.die = 0;
    fake.lines[0] = 0;
    fake.wait = fake.done = false;
    fake.code = 0;
}

static void fake_lines(const char *text)
{
    snprintf(fake.lines, sizeof fake.lines, "%s\\lines.txt", root);
    put_file(fake.lines, text);
}

static bool fake_tool(void *ctx, const char *repo_root, const char *name, StrList *argv)
{
    (void)ctx;
    (void)repo_root;
    strlist_push(argv, self_exe);
    strlist_push(argv, "app_jobs");
    strlist_push(argv, "--jobs-helper");
    if (!strcmp(name, "gen_movelists")) {
        InterlockedIncrement(&fake.calls);
        fake.thread = GetCurrentThreadId();
        if (fake.die) util_die("RuntimeError: no python");
        return true;
    }
    char *a = fmt("argsout=%s", args_file);
    strlist_push(argv, a);
    free(a);
    if (fake.lines[0]) {
        a = fmt("lines=%s", fake.lines);
        strlist_push(argv, a);
        free(a);
    }
    if (fake.wait) {
        a = fmt("wait=%s", release);
        strlist_push(argv, a);
        free(a);
    }
    if (fake.done) {
        a = fmt("done=%s", done_flag);
        strlist_push(argv, a);
        free(a);
    }
    a = fmt("exit=%d", fake.code);
    strlist_push(argv, a);
    free(a);
    return true;
}

/* the fake cmake: --install exits 0; --build counts the call, then runs the helper (blocked when wait) */
static char *fake_cmake(int build_exit, bool wait, bool done)
{
    char *path = fmt("%s\\fake_cmake.cmd", root);
    char *text = fmt("@echo off\r\nif \"%%~1\"==\"--install\" exit /b 0\r\necho x>>\"%s\"\r\n"
                     "\"%s\" app_jobs --jobs-helper %s%s%s%s%s%s exit=%d\r\nexit /b %%errorlevel%%\r\n",
                     calls_file, self_exe, wait ? "\"wait=" : "", wait ? release : "", wait ? "\"" : "",
                     done ? " \"done=" : "", done ? done_flag : "", done ? "\"" : "", build_exit);
    put_file(path, text);
    free(text);
    return path;
}

/* the fake cmake of the Output pane tests: --build prints the file lines (then waits when wait) and exits build_exit */
static char *fake_cmake_lines(int build_exit, const char *lines, bool wait)
{
    char *path = fmt("%s\\fake_cmake_lines.cmd", root);
    char *text = fmt("@echo off\r\nif \"%%~1\"==\"--install\" exit /b 0\r\necho x>>\"%s\"\r\n"
                     "\"%s\" app_jobs --jobs-helper \"lines=%s\" %s%s%s exit=%d\r\nexit /b %%errorlevel%%\r\n",
                     calls_file, self_exe, lines, wait ? "\"wait=" : "", wait ? release : "", wait ? "\"" : "",
                     build_exit);
    put_file(path, text);
    free(text);
    return path;
}

/* the fake cmake of the Cancel tests whose --build exits 0 at once and whose --install waits for the release */
static char *fake_cmake_install_waits(void)
{
    char *path = fmt("%s\\fake_cmake_install.cmd", root);
    char *text = fmt("@echo off\r\nif \"%%~1\"==\"--install\" goto install\r\necho x>>\"%s\"\r\nexit /b 0\r\n"
                     ":install\r\n\"%s\" app_jobs --jobs-helper \"wait=%s\"\r\nexit /b 0\r\n",
                     calls_file, self_exe, release);
    put_file(path, text);
    free(text);
    return path;
}

/* the file the fakes print: "<stem> 1" to "<stem> n", one a line; its path is malloc'ed */
static char *numbered_lines(const char *stem, int n)
{
    char *path = fmt("%s\\%s.txt", root, stem);
    StrBuf sb;
    sb_init(&sb);
    for (int i = 1; i <= n; i++) sb_printf(&sb, "%s %d\r\n", stem, i);
    put_file(path, sb.s);
    sb_free(&sb);
    return path;
}

/* the pane's text after the first len characters (what a test appended since it took len); malloc'ed */
static char *pane_since(App *app, size_t len)
{
    char *text = app_output_text(app);
    char *out = util_xstrdup(strlen(text) >= len ? text + len : "");
    free(text);
    return out;
}

static size_t pane_len(App *app)
{
    char *text = app_output_text(app);
    size_t n = strlen(text);
    free(text);
    return n;
}

static size_t count_of(const char *hay, const char *needle)
{
    size_t n = 0;
    for (const char *p = strstr(hay, needle); p; p = strstr(p + 1, needle)) n++;
    return n;
}

/* "<stem> 1" to "<stem> n" appear in text as job lines ("  <stem> i\n" after the time), in this order */
static bool lines_in_order(const char *text, const char *stem, int n)
{
    const char *at = text;
    for (int i = 1; i <= n; i++) {
        char want[64];
        snprintf(want, sizeof want, "  %s %d\n", stem, i);
        const char *p = strstr(at, want);
        if (!p) return false;
        at = p + strlen(want);
    }
    return true;
}

static size_t pane_mark;
static const char *pane_want;

static bool pane_has_want(App *app)
{
    char *since = pane_since(app, pane_mark);
    bool has = strstr(since, pane_want) != NULL;
    free(since);
    return has;
}

/* folds the Output pane again (a failed job opens it), as the suite's other tests expect it */
static void fold_pane(App *app)
{
    fold_group_set_folded(app->output_fold, true, true);
    CHECK(app_output_folded(app));
}

/* ---- the message boxes ---- */

typedef struct {
    int count;
    TkcMsgKind kind[16];
    char title[16][128];
    char msg[16][2048];
    TkcMsgResult yesno, ync; /* the answers of a yes/no box and of a yes/no/cancel box */
} Msgs;

static Msgs msgs;

/* every reach for a real tool the fail-closed seams turned away (a refused launch, a rebuild of the test root with no
 * fake cmake); the suite's last check wants none */
static int refused;

static bool refuse_spawn(const char *const *argv, size_t argc, const ProcSpawnOptions *opt, ProcChild *child, char **err,
                         unsigned long *winerr)
{
    (void)argv;
    (void)argc;
    (void)opt;
    (void)child;
    (void)winerr;
    refused++;
    *err = util_xstrdup("refused: this suite starts no game");
    return false;
}

static TkcMsgResult record_msg(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *msg)
{
    (void)ctx;
    (void)parent;
    if (msg && strstr(msg, "is a test root")) refused++;
    if (msgs.count < 16) {
        msgs.kind[msgs.count] = kind;
        snprintf(msgs.title[msgs.count], sizeof msgs.title[0], "%s", title ? title : "");
        snprintf(msgs.msg[msgs.count], sizeof msgs.msg[0], "%s", msg ? msg : "");
    }
    msgs.count++;
    return kind == TKC_MSG_YESNO ? msgs.yesno : kind == TKC_MSG_YESNOCANCEL ? msgs.ync : TKC_MSG_OK;
}

/* what every test of this suite sets on its editor; app_test_shared_end puts the tool hook, game_root, test_spawn and
 * the clock back, so each test sets them again */
static void setup_app(App *app)
{
    memset(&msgs, 0, sizeof msgs);
    msgs.yesno = TKC_MSG_NO;
    msgs.ync = TKC_MSG_CANCEL;
    tkc_set_msg_hook(app->tk, record_msg, NULL);
    editor_data_set_tool_argv(fake_tool, NULL);
    app->game_root = root;          /* with it, a rebuild with no rebuild_cmake fails closed */
    app->test_spawn = refuse_spawn; /* and Test in Game starts nothing */
    app_test_clock_set(100.0);
    /* the jobs file Measure reads to know which moves the harness can measure: the repository's own */
    char *jobs = fmt("%s\\tools\\movelist_measure_jobs\\char_00.txt", app->repo_root);
    char *dir = fmt("%s\\tools\\movelist_measure_jobs", root);
    util_mkdirs(dir);
    char *copy = fmt("%s\\char_00.txt", dir);
    CHECK(CopyFileA(jobs, copy, FALSE));
    free(copy);
    free(dir);
    free(jobs);
}

/* The suite's one editor, on pl00 (app_new has loaded it). */
static App *open_app(void)
{
    App *app = app_test_shared_get(0x00);
    if (app) setup_app(app);
    return app;
}

/* A private editor, for the tests that close it or destroy its window. */
static App *open_private(int *errors)
{
    App *app = app_test_open(errors);
    if (app) setup_app(app);
    return app;
}

/* The end of a shared test: every fake worker has returned (the shared end removes the tool hook they call), and the
 * editor goes back to the loaded state. */
static void end_app(void)
{
    CHECK(wait_workers(20000));
    app_test_shared_end();
}

static const char *status(App *app)
{
    return tkc_var_get(app->tk, app->var_status);
}

static bool spin_until(App *app, bool (*cond)(App *), unsigned ms)
{
    ULONGLONG t0 = GetTickCount64();
    while (GetTickCount64() - t0 < ms) {
        tkc_update(app->tk);
        if (cond(app)) return true;
        Sleep(5);
    }
    return cond(app);
}

static bool has_msg(App *app)
{
    (void)app;
    return msgs.count > 0;
}

static bool not_measuring(App *app)
{
    return !app_measure_running(app);
}

static bool not_rebuilding(App *app)
{
    return !app_rebuild_running(app);
}

static const char *menu_state(App *app, const char *name)
{
    const char *menu = NULL;
    int index = 0;
    if (!app_menu_entry(app, name, &menu, &index)) return "?";
    char num[16];
    snprintf(num, sizeof num, "%d", index);
    TKC(app->tk, menu, "entrycget", num, "-state");
    return tkc_result(app->tk);
}

static const char *bar_manager(App *app)
{
    TKC(app->tk, "winfo", "manager", app->progress_bar);
    return tkc_result(app->tk);
}

static const char *cancel_manager(App *app)
{
    TKC(app->tk, "winfo", "manager", app->btn_job_cancel);
    return tkc_result(app->tk);
}

static const char *cancel_state(App *app)
{
    TKC(app->tk, app->btn_job_cancel, "cget", "-state");
    return tkc_result(app->tk);
}

static bool cancel_disabled(App *app)
{
    return !strcmp(cancel_state(app), "disabled");
}

/* Fail a real Tk call after the mutation guard and queue have been acquired,
 * but before the worker starts. Both start paths must unwind completely. */
static void test_job_start_unwinds_on_widget_failure(void)
{
    reset_files();
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    const char *bar = app->progress_bar;
    app->progress_bar = ".missing_stage9_progress_bar";
    app_start_measure(app, app->char_id);
    CHECK(!app_mutation_busy(app));
    CHECK(!app->repo_lock);
    CHECK(!app_measure_running(app));
    CHECK(!app->measure_queue && !app->measure_thread && !app->measure_after_id);
    CHECK_INT_EQ(app_jobs_live_workers(), 0);
    CHECK_INT_EQ(fake.calls, 0);
    CHECK_STR_EQ(menu_state(app, "measure"), "normal");
    CHECK_INT_EQ(msgs.count, 1);
    app_on_rebuild_exe(app);
    CHECK(!app_mutation_busy(app));
    CHECK(!app->repo_lock);
    CHECK(!app_rebuild_running(app));
    CHECK(!app->rebuild_queue && !app->rebuild_thread && !app->rebuild_after_id);
    CHECK_INT_EQ(app_jobs_live_workers(), 0);
    CHECK_STR_EQ(menu_state(app, "rebuild"), "normal");
    CHECK_INT_EQ(msgs.count, 2);
    CHECK(app_rebuild_needed(app)); /* conservative marker remains */
    CHECK(app_clear_rebuild_needed(app));
    app->progress_bar = bar;
    App other = {0};
    other.repo_root = root;
    CHECK(app_repository_lock(&other));
    app_repository_unlock(&other);
    app_start_measure(app, app->char_id);
    CHECK(app_measure_running(app));
    CHECK(spin_until(app, not_measuring, 20000));
    CHECK(wait_workers(20000));
    CHECK_INT_EQ(fake.calls, 1);
    end_app();
}

/* ---- Measure ---- */

/* test_editor.py MoveEditorVerificationTests.test_27_measure_button_runs_on_a_worker_thread_and_refreshes */
static void test_27_measure_button_runs_on_a_worker_thread_and_refreshes(void)
{
    reset_files();
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    fake_lines("measured 9 jobs\r\n\r\n   running job 3/9   \r\n");
    fake.wait = true;

    app_measure_whole_character(app);
    CHECK(app_measure_running(app));
    CHECK_STR_EQ(menu_state(app, "measure"), "disabled");
    CHECK_STR_EQ(bar_manager(app), "pack");
    if (app->btn_measure) {
        TKC(app->tk, app->btn_measure, "cget", "-state");
        CHECK_STR_EQ(tkc_result(app->tk), "disabled");
    }
    CHECK_STR_EQ(status(app), "Measuring pl00 in the game (takes minutes; the game window stays minimized)...");
    ULONGLONG t0 = GetTickCount64();
    while (!strstr(status(app), "running job 3/9") && GetTickCount64() - t0 < 10000) {
        tkc_update(app->tk);
        Sleep(5);
    }
    /* the newest line, stripped; a blank line before it changed nothing */
    CHECK_STR_EQ(status(app), "Measuring pl00 (0:00): running job 3/9");
    CHECK_INT_EQ(fake.calls, 1);
    CHECK(fake.thread != 0 && fake.thread != GetCurrentThreadId()); /* not the Tk thread */

    app_measure_whole_character(app); /* already running: no second thread */
    CHECK_STR_EQ(status(app), "A measurement is already running.");
    CHECK_INT_EQ(fake.calls, 1);
    CHECK(!app_save_all(app)); /* Save refuses too (app.py:4962) */
    app_test_in_game(app);
    app_on_rebuild_exe(app);
    CHECK_INT_EQ(msgs.count, 3);
    CHECK_STR_EQ(msgs.title[0], "Save");
    CHECK_STR_EQ(msgs.msg[0], "A measurement is running in the game folder. Wait for it to finish, then save.");
    CHECK_STR_EQ(msgs.title[1], "Test in Game");
    CHECK_STR_EQ(msgs.msg[1], "A measurement is running in the game folder. Wait for it to finish, then test.");
    CHECK_STR_EQ(msgs.title[2], "Rebuild EXE");
    CHECK_STR_EQ(msgs.msg[2], "A measurement is using mvc2dc.exe. Wait for it to finish, then rebuild.");
    CHECK(!app_rebuild_running(app));
    CHECK(app->test_proc == NULL);

    msgs.count = 0;
    do_release();
    CHECK(spin_until(app, has_msg, 20000));
    CHECK(!app_measure_running(app));
    tkc_update(app->tk);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_INFO);
    CHECK_STR_EQ(msgs.title[0], "Measure & Update Movelist");
    char *dst_dir = editor_data_dist_movelist_dir(root);
    char *want = fmt("measured 9 jobs; char_00.ml copied to %s", dst_dir);
    char *want_msg = fmt("pl00 whole character: %s", want), *want_status = fmt("pl00 movelist updated: %s", want);
    CHECK_STR_EQ(msgs.msg[0], want_msg);
    CHECK_STR_EQ(status(app), want_status);
    free(dst_dir);
    free(want);
    free(want_msg);
    free(want_status);
    char *page = read_all(page_out);
    CHECK(page && !strcmp(page, "measured page\n"));
    free(page);
    CHECK_STR_EQ(menu_state(app, "measure"), "normal");
    CHECK_STR_EQ(bar_manager(app), "");
    if (app->btn_measure) {
        TKC(app->tk, app->btn_measure, "cget", "-text");
        CHECK_STR_EQ(tkc_result(app->tk), "Measure & Update Movelist");
    }
    CHECK(app->measure_after_id == NULL);
    CHECK(app->measure_thread == NULL && app->measure_queue == NULL);
    end_app();
}

/* test_editor.py MoveEditorVerificationTests.test_27b_a_finished_measurement_still_counts_as_running_until_its_result_
 * is_shown */
static void test_27b_a_finished_measurement_still_counts_as_running_until_its_result_is_shown(void)
{
    reset_files();
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    fake_lines("measured 9 jobs\r\n");

    app_start_measure(app, 0x00);
    CHECK(wait_workers(20000)); /* the worker is done; the Tk poll has not run */
    CHECK(app_measure_running(app));
    app_start_measure(app, 0x00); /* refused: still running until its result is shown */
    app_measure_whole_character(app);
    CHECK_STR_EQ(status(app), "A measurement is already running.");
    CHECK_INT_EQ(fake.calls, 1);
    CHECK_INT_EQ(msgs.count, 0);

    CHECK(spin_until(app, has_msg, 5000));
    CHECK(!app_measure_running(app));
    CHECK_STR_EQ(menu_state(app, "measure"), "normal");
    CHECK_INT_EQ(fake.calls, 1);
    end_app();
}

/* test_editor.py MoveEditorVerificationTests.test_28_measure_failure_is_shown_and_unsaved_edits_are_confirmed, with the
 * guards before it in their order and a util_die of the worker */
static void test_28_measure_failure_is_shown_and_unsaved_edits_are_confirmed(void)
{
    reset_files();
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    CharSourceData *loaded = app->char_data; /* pl00 is loaded: hide it for the no-character case */
    app->char_data = NULL;
    app_measure_whole_character(app); /* no character: nothing */
    app->char_data = loaded;
    CHECK_INT_EQ(msgs.count, 0);
    CHECK(!app_measure_running(app));
    CHECK_INT_EQ(fake.calls, 0);

    /* no installed EXE */
    char *bare = fmt("%s\\bare_root", root);
    util_mkdirs(bare);
    app->game_root = bare;
    app_measure_whole_character(app);
    app->game_root = root;
    free(bare);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Measure & Update Movelist");
    CHECK_STR_EQ(msgs.msg[0], "Could not find ports/build-dist/mvc2dc.exe.\nBuild and install the PC port first.");

    /* unsaved edits, declined */
    msgs.count = 0;
    app->dirty_data = true;
    app_measure_whole_character(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_YESNOCANCEL);
    CHECK_STR_EQ(msgs.title[0], "Unsaved changes");
    CHECK_STR_EQ(msgs.msg[0], "Unsaved: character data.\n\nThe measurement runs the installed game, which has none of "
                              "these edits.\n\nYes: Save, Rebuild & Measure (save, rebuild the EXE when needed, then "
                              "measure).\nNo: measure the installed game as it is.\nCancel: do nothing.");
    CHECK(!app_measure_running(app));
    CHECK_INT_EQ(fake.calls, 0);
    CHECK_STR_EQ(menu_state(app, "measure"), "normal");

    /* No: the installed game as it is; the measurer fails */
    msgs.count = 0;
    msgs.ync = TKC_MSG_NO;
    fake_lines("measured 2 jobs\r\nmvc2dc.exe exited with code 3\r\n");
    fake.code = 3;
    app_measure_whole_character(app);
    CHECK(spin_until(app, not_measuring, 20000));
    CHECK_INT_EQ(msgs.count, 2);
    CHECK_STR_EQ(msgs.title[1], "Measure & Update Movelist");
    CHECK(msgs.kind[1] == TKC_MSG_ERROR);
    CHECK_STR_EQ(msgs.msg[1], "pl00 whole character: measure_movelists.exe failed (exit code 3): mvc2dc.exe exited with code 3");
    CHECK_STR_EQ(status(app), "pl00 movelist NOT updated: measure_movelists.exe failed (exit code 3): "
                              "mvc2dc.exe exited with code 3");
    CHECK(!util_file_exists(page_out));
    CHECK_STR_EQ(menu_state(app, "measure"), "normal");

    /* the worker dies: its text is the result, and only the result dialog shows it */
    msgs.count = 0;
    fake.code = 0;
    fake.die = 1;
    app_measure_whole_character(app);
    CHECK(spin_until(app, not_measuring, 20000));
    CHECK_INT_EQ(msgs.count, 2);
    CHECK(msgs.kind[1] == TKC_MSG_ERROR);
    CHECK_STR_EQ(msgs.msg[1], "pl00 whole character: RuntimeError: no python");
    CHECK_STR_EQ(status(app), "pl00 movelist NOT updated: RuntimeError: no python");
    CHECK_INT_EQ(app_test_shared_state()->errors, 0); /* not the callback error handler */
    CHECK_STR_EQ(bar_manager(app), "");
    app->dirty_data = false;
    end_app();
}

/* test_keyboard2.py BackgroundCommandTests.test_measure_shows_progress_and_elapsed_time_in_the_status_bar, and the cut
 * of a long line to 140 characters */
static void test_measure_shows_progress_and_elapsed_time_in_the_status_bar(void)
{
    reset_files();
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    fake_lines("frame 120 of 600\r\n");
    fake.wait = true;
    app_test_clock_set(1000.0);
    app_start_measure(app, 0);
    CHECK_STR_EQ(bar_manager(app), "pack");
    if (app->btn_measure) {
        TKC(app->tk, app->btn_measure, "cget", "-text");
        CHECK_STR_EQ(tkc_result(app->tk), "Measuring...");
    }
    app_test_clock_set(1075.5);
    ULONGLONG t0 = GetTickCount64();
    while (!strstr(status(app), "frame 120") && GetTickCount64() - t0 < 10000) {
        tkc_update(app->tk);
        Sleep(5);
    }
    CHECK_STR_EQ(status(app), "Measuring pl00 (1:15): frame 120 of 600");
    do_release();
    CHECK(spin_until(app, has_msg, 20000));
    CHECK_STR_EQ(bar_manager(app), "");

    /* 150 e-acute (U+00E9) and an x: 140 code points stay */
    reset_files();
    msgs.count = 0;
    StrBuf sb;
    sb_init(&sb);
    for (int i = 0; i < 150; i++) sb_printf(&sb, "\xc3\xa9"); /* U+00E9 */
    sb_printf(&sb, "x\r\n");
    char *long_line = sb_take(&sb);
    fake_lines(long_line);
    free(long_line);
    app_start_measure(app, 0);
    t0 = GetTickCount64();
    while ((!app->measure_last || !app->measure_last[0]) && GetTickCount64() - t0 < 10000) {
        tkc_update(app->tk);
        Sleep(5);
    }
    CHECK(app->measure_last != NULL);
    if (app->measure_last) {
        CHECK_INT_EQ(strlen(app->measure_last), 280);
        CHECK(util_endswith(status(app), app->measure_last));
    }
    do_release();
    CHECK(spin_until(app, has_msg, 20000));
    end_app();
}

/* ---- Rebuild ---- */

/* test_keyboard2.py BackgroundCommandTests.test_rebuild_runs_in_the_background_and_the_window_stays_live */
static void test_rebuild_runs_in_the_background_and_the_window_stays_live(void)
{
    reset_files();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    int64_t old_zoom = 0;
    CHECK(tkc_var_get_int(app->tk, app->var_zoom, &old_zoom));
    char *cmake = fake_cmake(0, true, false);
    app->rebuild_cmake = cmake;
    app->dirty_src_c = true;
    app_note_sources_saved(app);
    ULONGLONG t0 = GetTickCount64();
    CHECK(app_press_key(app, "Control-b", NULL, 0));
    CHECK(GetTickCount64() - t0 < 1000); /* the key returns at once */
    CHECK(app_rebuild_running(app));
    CHECK(strstr(status(app), "Rebuilding") != NULL);
    CHECK_STR_EQ(status(app), "Rebuilding mvc2dc.exe (0:00)...");
    CHECK_STR_EQ(menu_state(app, "rebuild"), "disabled");
    CHECK_STR_EQ(bar_manager(app), "pack");
    tkc_update(app->tk); /* the UI is live: events are handled while the build runs */
    tkc_var_set_int(app->tk, app->var_zoom, 4);
    int64_t zoom = 0;
    CHECK(tkc_var_get_int(app->tk, app->var_zoom, &zoom));
    CHECK_INT_EQ(zoom, 4);
    t0 = GetTickCount64();
    while (count_lines(calls_file) < 1 && GetTickCount64() - t0 < 10000) Sleep(5);
    app_press_key(app, "Control-b", NULL, 0);
    CHECK(strstr(status(app), "already running") != NULL);
    CHECK_INT_EQ(count_lines(calls_file), 1); /* a second press does not start a second build */
    do_release();
    CHECK(spin_until(app, has_msg, 20000));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_INFO);
    CHECK_STR_EQ(msgs.title[0], "Build Complete");
    CHECK_STR_EQ(msgs.msg[0], "Rebuilt and installed mvc2dc.exe (the Dreamcast version) to ports/build-dist/.");
    CHECK(app->dirty_src_c); /* a build does not save the editor's model */
    CHECK_INT_EQ(app->source_generation, app->built_generation);
    CHECK_STR_EQ(menu_state(app, "rebuild"), "normal");
    CHECK_STR_EQ(bar_manager(app), "");
    CHECK_STR_EQ(status(app), "Rebuilt and installed mvc2dc.exe (the Dreamcast version) to ports/build-dist/.");
    CHECK(app->rebuild_after_id == NULL && app->rebuild_thread == NULL && app->rebuild_queue == NULL);
    app->dirty_src_c = false;
    tkc_var_set_int(app->tk, app->var_zoom, old_zoom); /* the zoom the test set goes back */
    end_app();
    free(cmake);
}

/* test_keyboard2.py BackgroundCommandTests.test_a_finished_rebuild_still_counts_as_running_until_its_result_is_shown */
static void test_a_finished_rebuild_still_counts_as_running_until_its_result_is_shown(void)
{
    reset_files();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    char *cmake = fake_cmake(0, false, false);
    app->rebuild_cmake = cmake;
    CHECK(app_press_key(app, "Control-b", NULL, 0));
    CHECK(wait_workers(20000)); /* the worker is done; nothing has polled its result yet */
    CHECK(app_rebuild_running(app));
    app_press_key(app, "Control-b", NULL, 0);
    CHECK(strstr(status(app), "already running") != NULL);
    CHECK_INT_EQ(count_lines(calls_file), 1);
    CHECK(spin_until(app, has_msg, 5000));
    CHECK(spin_until(app, not_rebuilding, 5000));
    CHECK_INT_EQ(count_lines(calls_file), 1);
    end_app();
    free(cmake);
}

/* Not ported: the fail-closed seam. With game_root set and no rebuild_cmake, Rebuild fails without running anything. */
static void test_a_test_root_never_runs_the_real_cmake(void)
{
    reset_files();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    CHECK(app->rebuild_cmake == NULL);
    app->dirty_src_c = true;
    app_on_rebuild_exe(app);
    CHECK(spin_until(app, has_msg, 20000));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Build Failed");
    CHECK_STR_EQ(msgs.msg[0], "RuntimeError: game_root is a test root and rebuild_cmake is not set; cmake was not run."
                              "\n\nThe whole output is in the Output pane.");
    CHECK(app->dirty_src_c);
    CHECK_INT_EQ(count_lines(calls_file), 0);
    CHECK(spin_until(app, not_rebuilding, 5000));
    refused--; /* the one refusal this test asked for */
    fold_pane(app);
    app->dirty_src_c = false;
    end_app();
}

/* test_keyboard2.py BackgroundCommandTests.test_a_failed_or_crashed_rebuild_reports_the_error: a build that fails and a
 * cmake that cannot start */
static void test_a_failed_or_crashed_rebuild_reports_the_error(void)
{
    reset_files();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    char *cmake = fake_cmake(2, false, false);
    char *missing = fmt("%s\\no_such_cmake.exe", root);
    const char *programs[2] = {cmake, missing};
    for (int i = 0; i < 2; i++) {
        msgs.count = 0;
        app->dirty_src_c = true;
        app->rebuild_cmake = programs[i];
        app_on_rebuild_exe(app);
        CHECK(spin_until(app, has_msg, 20000));
        CHECK_INT_EQ(msgs.count, 1);
        CHECK(msgs.kind[0] == TKC_MSG_ERROR);
        CHECK_STR_EQ(msgs.title[0], "Build Failed");
        if (i == 0) CHECK(util_startswith(msgs.msg[0], "cmake --build failed."));
        else CHECK(strstr(msgs.msg[0], "could not be started") != NULL);
        CHECK(util_endswith(msgs.msg[0], "\n\nThe whole output is in the Output pane."));
        CHECK_STR_EQ(status(app), "Build failed (see error dialog).");
        CHECK(app->dirty_src_c); /* a failure leaves the edits unbuilt */
        CHECK_STR_EQ(menu_state(app, "rebuild"), "normal");
        CHECK(spin_until(app, not_rebuilding, 5000));
    }
    CHECK_INT_EQ(app_test_shared_state()->errors, 0);
    CHECK(!app_output_folded(app)); /* a failed build opens the Output pane */
    fold_pane(app);
    app->dirty_src_c = false;
    end_app();
    free(cmake);
    free(missing);
}

/* ---- the Output pane ---- */

/* A rebuild streams cmake's lines into the pane while it runs, in order, as job lines; the running clock stays out of
 * it; the result is one line. */
static void test_rebuild_streams_its_lines_into_the_output_pane(void)
{
    reset_files();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    app_test_clock_step(1.0); /* every poll's clock reads a second later */
    char *lines = numbered_lines("build line", 5);
    char *cmake = fake_cmake_lines(0, lines, true);
    app->rebuild_cmake = cmake;
    pane_mark = pane_len(app);
    app_on_rebuild_exe(app);
    CHECK(app_rebuild_running(app));
    pane_want = "  build line 5\n";
    CHECK(spin_until(app, pane_has_want, 10000)); /* in the pane while cmake still runs */
    CHECK(app_rebuild_running(app));
    app_test_pump(app->tk, 600); /* a few polls with their clock */
    do_release();
    CHECK(spin_until(app, has_msg, 20000));
    CHECK_STR_EQ(msgs.title[0], "Build Complete");
    char *since = pane_since(app, pane_mark);
    CHECK(lines_in_order(since, "build line", 5));
    CHECK_INT_EQ(count_of(since, "Rebuilding mvc2dc.exe ("), 1); /* the start's line, no clock line */
    CHECK_INT_EQ(count_of(since, "Rebuild EXE finished: ok.\n"), 1);
    CHECK(strstr(since, "  Rebuilt and installed mvc2dc.exe") != NULL); /* the status of the result */
    free(since);
    CHECK(app_output_folded(app)); /* a build that works leaves the pane folded */
    end_app();
    free(cmake);
    free(lines);
}

/* A failed build's box shows the first line and the last 15 of cmake's output; the pane has all of them. */
static void test_a_failed_build_shows_its_last_lines_and_the_pane_has_them_all(void)
{
    reset_files();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    char *lines = numbered_lines("fail line", 20);
    char *cmake = fake_cmake_lines(2, lines, false);
    app->rebuild_cmake = cmake;
    app->dirty_src_c = true;
    pane_mark = pane_len(app);
    app_on_rebuild_exe(app);
    CHECK(spin_until(app, has_msg, 20000));
    CHECK(spin_until(app, not_rebuilding, 5000));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_ERROR);
    StrBuf want;
    sb_init(&want);
    sb_printf(&want, "cmake --build failed.\n\nThe last 15 lines of its output:\n");
    for (int i = 6; i <= 20; i++) sb_printf(&want, "fail line %d%s", i, i < 20 ? "\n" : "");
    sb_printf(&want, "\n\nThe whole output is in the Output pane.");
    CHECK_STR_EQ(msgs.msg[0], want.s);
    sb_free(&want);
    char *since = pane_since(app, pane_mark);
    CHECK(lines_in_order(since, "fail line", 20));
    CHECK_INT_EQ(count_of(since, "Rebuild EXE finished: failed.\n"), 1);
    free(since);
    char *tagged = NULL;
    if (TKC_TRY(app->tk, app->output_text, "tag", "prevrange", "error", "end")) {
        StrList range = tkc_result_list(app->tk);
        if (range.n == 2 && TKC_TRY(app->tk, app->output_text, "get", range.v[0], range.v[1]))
            tagged = util_xstrdup(tkc_result(app->tk));
        strlist_free(&range);
    }
    CHECK(tagged && util_endswith(tagged, "Rebuild EXE finished: failed.\n"));
    free(tagged);
    CHECK(!app_output_folded(app));
    fold_pane(app);
    app->dirty_src_c = false;
    end_app();
    free(cmake);
    free(lines);
}

/* The measurement's lines reach the pane while it runs, in order; the clock lines of its status stay out. */
static void test_measure_lines_go_to_the_output_pane(void)
{
    reset_files();
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    app_test_clock_step(1.0);
    fake_lines("measure line 1\r\nmeasure line 2\r\n\r\nmeasure line 3\r\nmeasure line 4\r\nmeasured 4 jobs\r\n");
    fake.wait = true;
    pane_mark = pane_len(app);
    app_start_measure(app, 0);
    pane_want = "  measured 4 jobs\n";
    CHECK(spin_until(app, pane_has_want, 10000));
    CHECK(app_measure_running(app));
    app_test_pump(app->tk, 600);
    CHECK(util_startswith(status(app), "Measuring pl00 (0:"));
    do_release();
    CHECK(spin_until(app, has_msg, 20000));
    char *since = pane_since(app, pane_mark);
    CHECK(lines_in_order(since, "measure line", 4));
    CHECK_INT_EQ(count_of(since, "Measuring pl00 ("), 0);
    CHECK_INT_EQ(count_of(since, "  Measuring pl00 in the game"), 1);
    CHECK_INT_EQ(count_of(since, "Measure & Update Movelist pl00 whole character finished: ok.\n"), 1);
    CHECK(strstr(since, "  pl00 movelist updated: measured 4 jobs;") != NULL);
    free(since);
    end_app();
}

/* test_keyboard2.py BackgroundCommandTests.test_measure_and_rebuild_do_not_run_together */
static void test_measure_and_rebuild_do_not_run_together(void)
{
    reset_files();
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    char *cmake = fake_cmake(0, true, false);
    app->rebuild_cmake = cmake;
    app_on_rebuild_exe(app);
    app_measure_movelist(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Measure & Update Movelist");
    CHECK_STR_EQ(msgs.msg[0], "A rebuild is replacing mvc2dc.exe. Wait for it to finish, then measure.");
    CHECK_INT_EQ(fake.calls, 0);
    do_release();
    CHECK(spin_until(app, not_rebuilding, 20000));
    CHECK(wait_workers(5000));

    reset_files();
    msgs.count = 0;
    fake.wait = true;
    app_start_measure(app, 0);
    app_on_rebuild_exe(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Rebuild EXE");
    CHECK_STR_EQ(msgs.msg[0], "A measurement is using mvc2dc.exe. Wait for it to finish, then rebuild.");
    CHECK(!app_rebuild_running(app));
    do_release();
    CHECK(spin_until(app, not_measuring, 20000));
    CHECK_INT_EQ(count_lines(calls_file), 0); /* no build ran */
    end_app();
    free(cmake);
}

/* ---- Cancel ---- */

/* A rebuild cancelled while cmake --build runs: its process tree is gone, the status and the pane say cancelled, no
 * box is asked for, the rebuild-needed marker stays set; a second rebuild then runs to the end and clears it. */
static void test_a_cancelled_rebuild_stops_cmake_and_keeps_the_marker(void)
{
    reset_files();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    CHECK_STR_EQ(cancel_manager(app), ""); /* no job, no Cancel */
    char *cmake = fake_cmake(0, true, true);
    app->rebuild_cmake = cmake;
    app_on_rebuild_exe(app);
    CHECK(app_rebuild_running(app));
    CHECK_STR_EQ(cancel_manager(app), "pack");
    CHECK_STR_EQ(cancel_state(app), "normal");
    ULONGLONG t0 = GetTickCount64();
    while (count_lines(calls_file) < 1 && GetTickCount64() - t0 < 10000) Sleep(5);
    Sleep(200); /* the helper child of cmake --build runs */
    size_t mark = pane_len(app);
    app_jobs_cancel(app);
    CHECK_STR_EQ(status(app), "Cancelling...");
    CHECK_STR_EQ(cancel_state(app), "disabled");
    CHECK(spin_until(app, not_rebuilding, 20000));
    CHECK_INT_EQ(msgs.count, 0);
    CHECK_STR_EQ(status(app), "Rebuild cancelled.");
    char *since = pane_since(app, mark);
    CHECK(strstr(since, "Rebuild EXE finished: cancelled.\n") != NULL);
    CHECK(strstr(since, "Rebuild cancelled.\n") != NULL);
    free(since);
    CHECK(app_rebuild_needed(app));
    CHECK_STR_EQ(menu_state(app, "rebuild"), "normal");
    CHECK_STR_EQ(bar_manager(app), "");
    CHECK_STR_EQ(cancel_manager(app), "");
    CHECK(!app_mutation_busy(app));
    CHECK(wait_workers(10000));
    do_release();
    Sleep(300);
    CHECK(!util_file_exists(done_flag)); /* the build's child was ended, not left waiting */

    reset_files();
    App scratch = {0};
    scratch.repo_root = root;
    CHECK(app_mark_rebuild_needed(&scratch)); /* reset_files cleared it; the cancelled build had left it set */
    char *quick = fake_cmake(0, false, false);
    app->rebuild_cmake = quick;
    app_on_rebuild_exe(app);
    CHECK(spin_until(app, has_msg, 20000));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Build Complete");
    CHECK(spin_until(app, not_rebuilding, 5000));
    CHECK(!app_rebuild_needed(app));
    CHECK_STR_EQ(cancel_manager(app), "");
    app->rebuild_cmake = NULL;
    end_app();
    free(quick);
    free(cmake);
}

/* Cancel is disabled while cmake installs, and a press then changes nothing: the install finishes. */
static void test_cancel_is_disabled_while_the_build_installs(void)
{
    reset_files();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    char *cmake = fake_cmake_install_waits();
    app->rebuild_cmake = cmake;
    app_on_rebuild_exe(app);
    CHECK(spin_until(app, cancel_disabled, 20000)); /* a poll saw the install phase */
    CHECK(app_rebuild_running(app));
    CHECK_STR_EQ(cancel_manager(app), "pack");
    app_jobs_cancel(app);
    CHECK(strcmp(status(app), "Cancelling...") != 0);
    do_release();
    CHECK(spin_until(app, has_msg, 20000));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Build Complete");
    CHECK(spin_until(app, not_rebuilding, 5000));
    CHECK_STR_EQ(cancel_manager(app), "");
    app->rebuild_cmake = NULL;
    end_app();
    free(cmake);
}

/* A measurement cancelled while its tool waits: the tool sees the cancel file and stops, no page is copied, no box;
 * one whose tool has printed its "measured " line can no longer be cancelled, and finishes with its copy. */
static void test_a_cancelled_measurement_copies_nothing(void)
{
    reset_files();
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    fake_lines("measure line 1\r\n");
    fake.wait = true;
    size_t mark = pane_len(app);
    app_start_measure(app, 0);
    CHECK(app_measure_running(app));
    CHECK_STR_EQ(cancel_manager(app), "pack");
    pane_mark = mark;
    pane_want = "  measure line 1\n";
    CHECK(spin_until(app, pane_has_want, 10000)); /* the measurer runs and waits */
    app_jobs_cancel(app);
    CHECK(app->measure_cancel_file != NULL); /* the file itself may be gone already: the worker deletes it when the tool stops */
    CHECK(spin_until(app, not_measuring, 20000));
    CHECK_INT_EQ(msgs.count, 0);
    CHECK(!util_file_exists(page_out));
    CHECK_STR_EQ(status(app), "pl00 movelist NOT updated: cancelled");
    char *since = pane_since(app, mark);
    CHECK(strstr(since, "Measure & Update Movelist pl00 whole character finished: cancelled.\n") != NULL);
    free(since);
    CHECK(app->measure_cancel_file == NULL);
    CHECK(!app_mutation_busy(app));
    CHECK_STR_EQ(cancel_manager(app), "");
    CHECK(wait_workers(10000));

    reset_files();
    fake_reset();
    msgs.count = 0;
    fake_lines("measured 9 jobs\r\n");
    fake.wait = true;
    mark = pane_len(app);
    app_start_measure(app, 0);
    CHECK_STR_EQ(cancel_state(app), "normal");
    pane_mark = mark;
    pane_want = "  measured 9 jobs\n";
    CHECK(spin_until(app, pane_has_want, 10000));
    CHECK_STR_EQ(cancel_state(app), "disabled"); /* the results are being written */
    char *flag = util_xstrdup(app->measure_cancel_file ? app->measure_cancel_file : "");
    app_jobs_cancel(app);
    CHECK(!util_file_exists(flag));
    do_release();
    CHECK(spin_until(app, not_measuring, 20000));
    CHECK(util_file_exists(page_out));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_INFO);
    free(flag);
    end_app();
}

/* ---- what Measure measures ---- */

static const EdMove *move_by_id(App *app, const char *move_id)
{
    for (size_t i = 0; i < app->editor_moves.n; i++)
        if (app->editor_moves.v[i].move_id && !strcmp(app->editor_moves.v[i].move_id, move_id))
            return &app->editor_moves.v[i];
    return NULL;
}

static const EdMove *first_assist(App *app)
{
    for (size_t i = 0; i < app->editor_moves.n; i++)
        if (app->editor_moves.v[i].assist) return &app->editor_moves.v[i];
    return NULL;
}

/* the fake measurer's arguments after the helper's own; "(none)" when it did not run */
static char *measured_args(void)
{
    char *s = read_all(args_file);
    if (!s) return util_xstrdup("(none)");
    return s;
}

/* runs the command and waits for its result box; true when a measurement ran */
static bool measure_and_wait(App *app, void (*command)(App *))
{
    reset_files();
    fake_reset();
    fake_lines("measured 2 jobs\r\n");
    msgs.count = 0;
    command(app);
    bool ran = app_measure_running(app);
    if (ran) {
        CHECK(spin_until(app, not_measuring, 20000));
        CHECK(wait_workers(20000));
    }
    return ran;
}

static void select_workspace(App *app, const char *page)
{
    if (app->workspaces && page) TKC(app->tk, app->workspaces, "select", page);
    tkc_update(app->tk);
}

/* Measure & Update Movelist measures the selected move: the Move workspace's with all its versions, the Movelist
 * workspace's row alone; Measure Whole Character runs --chars; a selection the harness cannot measure asks, and only a
 * yes measures the whole character. The result line and box name what was measured. */
static void test_measure_measures_the_selected_move(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    const EdMove *lp = move_by_id(app, "sp_hadou:LP"), *hp = move_by_id(app, "sp_hadou:HP");
    CHECK(lp != NULL && hp != NULL);
    if (!lp || !hp) {
        end_app();
        return;
    }
    const EdMove *before = app->current_editor_move;

    /* the Move workspace: the move with both versions */
    select_workspace(app, app->ws_move);
    app_pick_editor_move(app, lp);
    CHECK(app->current_editor_move == lp);
    size_t mark = pane_len(app);
    CHECK(measure_and_wait(app, app_measure_movelist));
    char *args = measured_args();
    CHECK(strstr(args, " --moves 00:sp_hadou:LP,00:sp_hadou:HP ") != NULL);
    CHECK(strstr(args, "--chars") == NULL);
    free(args);
    CHECK(app->measure_what && strcmp(app->measure_what, "whole character") != 0);
    CHECK(app->measure_what && !strstr(app->measure_what, "(LP)")); /* both versions: the move's own name */
    char *name = util_xstrdup(app->measure_what ? app->measure_what : "?");
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_INFO);
    char *want = fmt("pl00 %s: measured 2 jobs; char_00.ml copied to ", name);
    CHECK(util_startswith(msgs.msg[0], want));
    free(want);
    char *since = pane_since(app, mark);
    want = fmt("Measure & Update Movelist pl00 %s finished: ok.\n", name);
    CHECK(strstr(since, want) != NULL);
    free(want);
    want = fmt("Measuring pl00 %s in the game", name);
    CHECK(strstr(since, want) != NULL);
    free(want);
    free(since);
    free(name);

    /* the Movelist workspace: the selected row alone */
    if (app->ml_table && app->ws_movelist) {
        select_workspace(app, app->ws_movelist);
        char *key = app_editor_move_key(hp);
        movelist_table_select_key(app->ml_table, key, false);
        CHECK_STR_EQ(movelist_table_selected_key(app->ml_table) ? movelist_table_selected_key(app->ml_table) : "",
                     key);
        free(key);
        CHECK(measure_and_wait(app, app_measure_movelist));
        args = measured_args();
        CHECK(strstr(args, " --moves 00:sp_hadou:HP ") != NULL);
        free(args);
        CHECK_STR_EQ(app->measure_what ? app->measure_what : "", hp->label);
        select_workspace(app, app->ws_move);
    } else {
        printf("  (the shared editor has no Movelist workspace: its row case is not run)\n");
    }

    /* Measure Whole Character */
    CHECK(measure_and_wait(app, app_measure_whole_character));
    args = measured_args();
    CHECK(strstr(args, " --chars 00 ") != NULL);
    CHECK(strstr(args, "--moves") == NULL);
    free(args);
    CHECK(util_startswith(msgs.msg[0], "pl00 whole character: measured 2 jobs"));

    /* nothing selected: the question; no runs nothing, yes runs the whole character */
    const EdMove *keep = app->current_editor_move;
    const ActionEntry *keep_act = app->current_action;
    app->current_editor_move = NULL;
    app->current_action = NULL;
    msgs.yesno = TKC_MSG_NO;
    CHECK(!measure_and_wait(app, app_measure_movelist));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_YESNO);
    CHECK_STR_EQ(msgs.msg[0], "No move is selected. Measure the whole character instead?");
    CHECK_INT_EQ(fake.calls, 0);
    msgs.yesno = TKC_MSG_YES;
    CHECK(measure_and_wait(app, app_measure_movelist));
    args = measured_args();
    CHECK(strstr(args, " --chars 00 ") != NULL);
    free(args);
    app->current_editor_move = keep;
    app->current_action = keep_act;

    /* an assist entry has no JOB line */
    const EdMove *assist = first_assist(app);
    if (assist) {
        app_pick_editor_move(app, assist);
        msgs.yesno = TKC_MSG_NO;
        CHECK(!measure_and_wait(app, app_measure_movelist));
        CHECK_INT_EQ(msgs.count, 1);
        CHECK(strstr(msgs.msg[0], "has no JOB line in tools/movelist_measure_jobs/char_00.txt, so the harness cannot "
                                  "measure it. Measure the whole character instead?") != NULL);
        CHECK_INT_EQ(fake.calls, 0);
    }
    msgs.yesno = TKC_MSG_NO;
    if (before) app_pick_editor_move(app, before);
    end_app();
}

/* ---- closing: review focus 2 ---- */

/* An abandoned job: the worker and its child finish, but the installed page, the dialogs and the App get nothing.
 * Private editors: every part closes the App or destroys its window, which the shared editor must not see. */
/* The warning before a measurement names every kind of unsaved edit as the status bar does, and says that source
 * edits also need Rebuild EXE; Cancel does nothing and No measures the installed game. With nothing unsaved but a
 * rebuild needed, the box offers the chain or nothing. (Yes runs Save, Rebuild & Measure: test_app_save.c.) */
static void test_the_unsaved_warning_names_every_kind(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    static const struct {
        size_t field; /* offsetof the flag in App */
        const char *name;
        bool source;
    } kinds[] = {
        {offsetof(App, dirty_data), "character data", false}, {offsetof(App, dirty_src_c), "source", true},
        {offsetof(App, bounce_dirty), "bounces", true},       {offsetof(App, cancel_dirty), "cancels", true},
        {offsetof(App, rbeat_dirty), "reverse beat", true},   {offsetof(App, chain_dirty), "chains", true},
        {offsetof(App, from_dirty), "from limits", true},     {offsetof(App, pds_dirty), "PDS", true},
        {offsetof(App, normal_whiff_dirty), "gauge", true},
    };
    for (size_t k = 0; k < sizeof kinds / sizeof *kinds; k++) {
        bool *flag = (bool *)((char *)app + kinds[k].field);
        *flag = true;
        if (kinds[k].source && k != 1) app->dirty_src_c = true; /* app_recompute_dirty sets both */
        msgs.ync = TKC_MSG_CANCEL;
        CHECK(!measure_and_wait(app, app_measure_whole_character));
        CHECK_INT_EQ(msgs.count, 1);
        CHECK(msgs.kind[0] == TKC_MSG_YESNOCANCEL);
        CHECK_STR_EQ(msgs.title[0], "Unsaved changes");
        char *head = k == 0 || k == 1 ? fmt("Unsaved: %s.\n\n", kinds[k].name)
                                      : fmt("Unsaved: source, %s.\n\n", kinds[k].name);
        CHECK(util_startswith(msgs.msg[0], head));
        if (!util_startswith(msgs.msg[0], head)) printf("  got: %s\n", msgs.msg[0]);
        free(head);
        CHECK((strstr(msgs.msg[0], "the source edits also need Rebuild EXE") != NULL) == kinds[k].source);
        CHECK_INT_EQ(fake.calls, 0); /* Cancel: nothing */
        *flag = false;
        app->dirty_src_c = false;
    }
    /* the movelist page's overrides */
    if (app->overrides) {
        PyJson *traits = pyjson_new_array();
        pyjson_arr_append(traits, pyjson_new_cstr("Changed in memory"));
        pyjson_obj_set(app->overrides, "traits", traits);
        CHECK(!measure_and_wait(app, app_measure_whole_character));
        CHECK_INT_EQ(msgs.count, 1);
        CHECK(util_startswith(msgs.msg[0], "Unsaved: movelist page.\n\n"));
        pyjson_free(app->overrides);
        app->overrides = pyjson_copy(app->overrides_saved);
    }
    /* No: the installed game, as it is */
    app->dirty_data = true;
    msgs.ync = TKC_MSG_NO;
    CHECK(measure_and_wait(app, app_measure_whole_character));
    CHECK_INT_EQ(fake.calls, 1);
    char *args = measured_args();
    CHECK(strstr(args, " --chars 00 ") != NULL);
    free(args);
    CHECK(app->dirty_data); /* nothing was saved */
    app->dirty_data = false;
    msgs.ync = TKC_MSG_CANCEL;

    /* nothing unsaved, a rebuild needed: the chain or nothing */
    reset_files();
    fake_reset();
    CHECK(app_mark_rebuild_needed(app)); /* after reset_files, which clears it */
    msgs.yesno = TKC_MSG_NO;
    msgs.count = 0;
    app_measure_whole_character(app);
    CHECK(!app_measure_running(app));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_YESNO);
    CHECK_STR_EQ(msgs.title[0], "Rebuild needed");
    CHECK(strstr(msgs.msg[0], "Yes: Save, Rebuild & Measure") != NULL);
    CHECK_INT_EQ(fake.calls, 0);
    CHECK(!app_chain_running(app));
    CHECK(app_clear_rebuild_needed(app));
    end_app();
}

static void test_job_close_abandons_pending_copy_and_dialog(void)
{
    /* 1. closed while the measurer is blocked before publication */
    reset_files();
    fake_reset();
    int errors = 0;
    App *app = open_private(&errors);
    CHECK(app != NULL);
    if (!app) return;
    fake_lines("measured 9 jobs\r\n");
    fake.wait = fake.done = true;
    app_start_measure(app, 0);
    ULONGLONG t0 = GetTickCount64();
    while (fake.calls < 1 && GetTickCount64() - t0 < 10000) Sleep(5);
    Sleep(200); /* the measurer child runs */
    app_test_close(app, &errors);
    CHECK_INT_EQ(app_jobs_live_workers(), 1); /* not joined, not ended */
    do_release();
    CHECK(wait_workers(20000));
    CHECK(util_file_exists(done_flag)); /* the child was not terminated */
    CHECK(!util_file_exists(page_out)); /* the gate skipped the copy */
    CHECK_INT_EQ(msgs.count, 0);

    /* 2. the worker completes before the poll; then two frees */
    reset_files();
    fake_reset();
    app = open_private(&errors);
    CHECK(app != NULL);
    if (!app) return;
    fake_lines("measured 9 jobs\r\n");
    app_start_measure(app, 0);
    CHECK(wait_workers(20000));
    CHECK(util_file_exists(page_out)); /* a gate passed before close may finish its copy */
    app_jobs_free(app);
    CHECK(!app_measure_running(app));
    CHECK(app->measure_after_id == NULL && app->measure_queue == NULL && app->measure_thread == NULL);
    app_jobs_free(app);
    app_test_pump(app->tk, 400);
    CHECK_INT_EQ(msgs.count, 0);
    app_test_close(app, &errors);

    /* 3. the root window is destroyed while the measurer is blocked */
    reset_files();
    fake_reset();
    app = open_private(&errors);
    CHECK(app != NULL);
    if (!app) return;
    fake_lines("measured 9 jobs\r\n");
    fake.wait = true;
    app_start_measure(app, 0);
    /* the started progress bar's own Tcl timer (ttk::progressbar::Autoincrement) calls winfo on the destroyed root,
     * which Tk reports as a background error: the bar is stopped first, so that only the jobs' poll runs after it */
    TKC(app->tk, app->progress_bar, "stop");
    tkc_destroy(app->tk, ".");
    CHECK_INT_EQ(errors, 0);
    app_test_pump(app->tk, 400); /* the poll finds no root and drops the job */
    CHECK_INT_EQ(errors, 0);
    CHECK(app->measure_queue == NULL && app->measure_after_id == NULL);
    CHECK(!app_measure_running(app));
    do_release();
    CHECK(wait_workers(20000));
    app_test_pump(app->tk, 300);
    CHECK(!util_file_exists(page_out));
    CHECK_INT_EQ(msgs.count, 0);
    app_test_close(app, &errors);

    /* 4. a rebuild blocked across close: its child is not terminated and nothing is reported */
    reset_files();
    app = open_private(&errors);
    CHECK(app != NULL);
    if (!app) return;
    char *cmake = fake_cmake(0, true, true);
    app->rebuild_cmake = cmake;
    app_on_rebuild_exe(app);
    t0 = GetTickCount64();
    while (count_lines(calls_file) < 1 && GetTickCount64() - t0 < 10000) Sleep(5);
    app_test_close(app, &errors);
    do_release();
    CHECK(wait_workers(20000));
    CHECK(util_file_exists(done_flag));
    CHECK_INT_EQ(msgs.count, 0);
    free(cmake);
}

/* editor_data_measure_and_sync_gated: a gate that says false skips the copy and gives false with no message; the old
 * entry point (no gate) copies */
static int gate_calls;
static bool gate_no(void *ctx)
{
    (void)ctx;
    gate_calls++;
    return false;
}

static void test_measure_gate_skips_the_final_copy(void)
{
    editor_data_set_tool_argv(fake_tool, NULL); /* the shared editor's end of the test before cleared the hook */
    reset_files();
    fake_reset();
    fake_lines("measured 1 job\r\n");
    char *msg = (char *)"unset";
    gate_calls = 0;
    CHECK(!editor_data_measure_and_sync_gated(root, 0, NULL, NULL, NULL, 60000, gate_no, NULL, NULL, NULL, &msg));
    CHECK_INT_EQ(gate_calls, 1);
    CHECK(msg == NULL);
    CHECK(!util_file_exists(page_out));

    msg = NULL;
    CHECK(editor_data_measure_and_sync(root, 0, NULL, NULL, NULL, 60000, &msg));
    CHECK(msg != NULL && util_startswith(msg, "measured 1 job; char_00.ml copied to "));
    free(msg);
    char *page = read_all(page_out);
    CHECK(page && !strcmp(page, "measured page\n"));
    free(page);
}

void suite_app_jobs(void)
{
    if (is_helper(__argc, __argv)) jobs_helper(__argc, __argv);
    setup_root();
    /* Two editor sessions (including differently spelled roots) cannot hold
       the same repository writer lock at once. */
    App first = {0}, second = {0};
    first.repo_root = root;
    char *alias = util_path_join(root, ".");
    second.repo_root = alias;
    CHECK(app_repository_lock(&first));
    CHECK(!app_repository_lock(&second));
    CHECK(app_mark_rebuild_needed(&first));
    CHECK(app_rebuild_needed(&second)); /* a new session with zeroed counters still sees the marker */
    app_repository_unlock(&first);
    CHECK(app_repository_lock(&second));
    CHECK(app_clear_rebuild_needed(&second));
    CHECK(!app_rebuild_needed(&second));
    app_repository_unlock(&second);
    free(alias);
    editor_data_set_tool_argv(fake_tool, NULL);
    test_job_start_unwinds_on_widget_failure();
    test_measure_gate_skips_the_final_copy();
    test_27_measure_button_runs_on_a_worker_thread_and_refreshes();
    test_27b_a_finished_measurement_still_counts_as_running_until_its_result_is_shown();
    test_28_measure_failure_is_shown_and_unsaved_edits_are_confirmed();
    test_measure_shows_progress_and_elapsed_time_in_the_status_bar();
    test_rebuild_runs_in_the_background_and_the_window_stays_live();
    test_a_finished_rebuild_still_counts_as_running_until_its_result_is_shown();
    test_a_failed_or_crashed_rebuild_reports_the_error();
    test_a_test_root_never_runs_the_real_cmake();
    test_measure_and_rebuild_do_not_run_together();
    test_rebuild_streams_its_lines_into_the_output_pane();
    test_a_failed_build_shows_its_last_lines_and_the_pane_has_them_all();
    test_measure_lines_go_to_the_output_pane();
    test_a_cancelled_rebuild_stops_cmake_and_keeps_the_marker();
    test_cancel_is_disabled_while_the_build_installs();
    test_a_cancelled_measurement_copies_nothing();
    test_measure_measures_the_selected_move();
    test_the_unsaved_warning_names_every_kind();
    app_test_shared_close();
    test_job_close_abandons_pending_copy_and_dialog();
    do_release();
    CHECK(wait_workers(30000)); /* the tool hook stays until every fake worker has returned */
    editor_data_set_tool_argv(NULL, NULL);
    CHECK_INT_EQ(refused, 0); /* no test reached for the real cmake or the game */
}
