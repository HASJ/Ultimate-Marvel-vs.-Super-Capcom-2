/* test_app_try: Try This Move (app_try.c, with app_jobs.c) on a scratch game root with a fake measurer.
 *
 * game_root points at a scratch root holding a dummy mvc2dc.exe, a copy of PL00_DAT.BIN, the repository's jobs file of
 * pl00 and a file in each of tools/movelist_measured, docs/movelists and ports/port/dist/movelists. The measurer's tool
 * hook (editor_data_set_tool_argv) runs this test program again as a hidden child: "move_editor_tests.exe app_try
 * --try-helper argsout=F dat=D orig=O seen=S [wait=W] [norows] exit=N" followed by measure_movelists' own arguments. It
 * writes its arguments to F, writes "published" to S when D differs from O (the unsaved data is in the game folder
 * while it runs), waits for W when given (ending with CANCELLED and exit code 3 when --cancel-file appears, as
 * measure_movelists does), writes one row per --moves key into --out-dir's char_00.txt unless norows, and exits with N.
 * Nothing runs the game, and only files under test_tmp() are written. */
#include "app_test.h"

#include <stdarg.h>

#include "session.h"

void suite_app_try(void);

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

/* ---- the helper child ---- */

static const char *arg_value(int argc, char **argv, const char *key)
{
    size_t n = strlen(key);
    for (int i = 1; i < argc; i++)
        if (!strncmp(argv[i], key, n)) return argv[i] + n;
    return NULL;
}

static const char *option(int argc, char **argv, const char *name)
{
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], name)) return argv[i + 1];
    return NULL;
}

static bool flag(int argc, char **argv, const char *name)
{
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], name)) return true;
    return false;
}

static bool same_file(const char *a, const char *b)
{
    size_t na = 0, nb = 0;
    unsigned char *x = util_read_bytes(a, &na), *y = util_read_bytes(b, &nb);
    bool same = x && y && na == nb && !memcmp(x, y, na);
    free(x);
    free(y);
    return same;
}

static void try_helper(int argc, char **argv)
{
    const char *args_out = arg_value(argc, argv, "argsout="), *dat = arg_value(argc, argv, "dat=");
    const char *orig = arg_value(argc, argv, "orig="), *seen = arg_value(argc, argv, "seen=");
    const char *wait = arg_value(argc, argv, "wait="), *code = arg_value(argc, argv, "exit=");
    const char *cancel = option(argc, argv, "--cancel-file"), *out_dir = option(argc, argv, "--out-dir");
    const char *moves = option(argc, argv, "--moves");
    if (args_out) {
        StrBuf sb;
        sb_init(&sb);
        for (int i = 1; i < argc; i++) sb_printf(&sb, "%s%s", i > 1 ? " " : "", argv[i]);
        util_write_text(args_out, sb.s);
        sb_free(&sb);
    }
    if (seen && dat && orig) util_write_text(seen, same_file(dat, orig) ? "same\n" : "published\n");
    if (wait) {
        ULONGLONG t0 = GetTickCount64();
        while (!util_file_exists(wait) && GetTickCount64() - t0 < 60000) {
            if (cancel && util_file_exists(cancel)) {
                fputs("CANCELLED\n", stdout);
                fflush(stdout);
                ExitProcess(3);
            }
            Sleep(10);
        }
    }
    if (out_dir && moves && !flag(argc, argv, "norows")) {
        StrBuf sb;
        sb_init(&sb);
        sb_puts(&sb, "MVC2MRES 1\n");
        StrList keys = util_py_split(moves, ",");
        for (size_t i = 0; i < keys.n; i++) {
            const char *colon = strchr(keys.v[i], ':');
            sb_printf(&sb, "RES\t00\t%s\tOK\t7\t3\t3\t18\t+2\t-4\t\n", colon ? colon + 1 : keys.v[i]);
        }
        strlist_free(&keys);
        char *path = fmt("%s\\char_00.txt", out_dir);
        util_write_text(path, sb.s);
        free(path);
        sb_free(&sb);
    }
    fputs("measured 1 jobs\n", stdout);
    fflush(stdout);
    ExitProcess(code ? (UINT)atoi(code) : 0);
}

/* ---- the scratch root ---- */

static char root[MAX_PATH], self_exe[MAX_PATH], release[MAX_PATH * 2], args_file[MAX_PATH * 2];
static char seen_file[MAX_PATH * 2], dat_file[MAX_PATH * 2], orig_file[MAX_PATH * 2], page_file[MAX_PATH * 2];
static char jobs_file[MAX_PATH * 2];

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

static bool setup_root(void)
{
    char *rel = fmt("%s\\try_root", test_tmp());
    GetFullPathNameA(rel, (DWORD)sizeof root, root, NULL);
    free(rel);
    GetModuleFileNameA(NULL, self_exe, (DWORD)sizeof self_exe);
    snprintf(release, sizeof release, "%s\\release.flag", root);
    snprintf(args_file, sizeof args_file, "%s\\measure_args.txt", root);
    snprintf(seen_file, sizeof seen_file, "%s\\seen.txt", root);
    snprintf(dat_file, sizeof dat_file, "%s\\ports\\build-dist\\disc\\PL00_DAT.BIN", root);
    snprintf(orig_file, sizeof orig_file, "%s\\PL00_DAT.orig", root);
    snprintf(page_file, sizeof page_file, "%s\\ports\\build-dist\\movelists\\char_00.ml", root);
    snprintf(jobs_file, sizeof jobs_file, "%s\\tools\\movelist_measure_jobs\\char_00.txt", root);
    char *p = fmt("%s\\ports\\build-dist\\mvc2dc.exe", root);
    put_file(p, "dummy exe\n");
    free(p);
    const char *tracked[3] = {"tools\\movelist_measured\\char_00.txt", "docs\\movelists\\char_00.md",
                              "ports\\port\\dist\\movelists\\char_00.ml"};
    for (int i = 0; i < 3; i++) {
        p = fmt("%s\\%s", root, tracked[i]);
        put_file(p, "tracked file\n");
        free(p);
    }
    char *real = fmt("%s\\ports\\build-dist\\disc\\PL00_DAT.BIN", test_root());
    size_t n = 0;
    unsigned char *b = util_read_bytes(real, &n);
    free(real);
    if (!b) {
        fprintf(stderr, "app_try: PL00_DAT.BIN is not installed in the work folder\n");
        return false;
    }
    put_file(dat_file, "");
    CHECK(util_write_bytes(dat_file, b, n));
    CHECK(util_write_bytes(orig_file, b, n));
    free(b);
    return true;
}

/* the repository's jobs file of pl00, without the JOB line of drop (NULL: whole) */
static void put_jobs(const char *drop)
{
    char *real = fmt("%s\\tools\\movelist_measure_jobs\\char_00.txt", test_root());
    char *text = read_all(real);
    free(real);
    CHECK(text != NULL);
    StrBuf sb;
    sb_init(&sb);
    StrList lines = util_py_splitlines(text ? text : "", true);
    for (size_t i = 0; i < lines.n; i++) {
        char *want = drop ? fmt("JOB\t%s\t", drop) : NULL;
        if (!want || !util_startswith(lines.v[i], want)) sb_puts(&sb, lines.v[i]);
        free(want);
    }
    strlist_free(&lines);
    free(text);
    put_file(jobs_file, sb.s ? sb.s : "");
    sb_free(&sb);
}

/* every file under the folder (recursively), with its size and bytes' sum: the before/after picture of a folder */
static void list_tree(StrBuf *sb, const char *dir)
{
    char *pattern = fmt("%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    free(pattern);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        char *p = fmt("%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            list_tree(sb, p);
        } else {
            size_t n = 0;
            unsigned char *b = util_read_bytes(p, &n);
            unsigned long sum = 0;
            for (size_t i = 0; b && i < n; i++) sum = sum * 31 + b[i];
            free(b);
            sb_printf(sb, "%s %zu %lu\n", p, n, sum);
        }
        free(p);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

/* the three movelist folders of the scratch root and of the repository */
static char *tracked_picture(void)
{
    StrBuf sb;
    sb_init(&sb);
    const char *roots[2] = {root, test_root()};
    const char *dirs[3] = {"tools\\movelist_measured", "docs\\movelists", "ports\\port\\dist\\movelists"};
    for (int r = 0; r < 2; r++)
        for (int d = 0; d < 3; d++) {
            char *p = fmt("%s\\%s", roots[r], dirs[d]);
            list_tree(&sb, p);
            free(p);
        }
    return sb_take(&sb);
}

/* ---- the fake measurer ---- */

static struct {
    volatile LONG calls;
    bool wait, norows;
    int code;
} fake;

static void fake_reset(void)
{
    fake.calls = 0;
    fake.wait = fake.norows = false;
    fake.code = 0;
    DeleteFileA(release);
    DeleteFileA(args_file);
    DeleteFileA(seen_file);
}

static bool fake_tool(void *ctx, const char *repo_root, const char *name, StrList *argv)
{
    (void)ctx;
    (void)repo_root;
    InterlockedIncrement(&fake.calls);
    strlist_push(argv, self_exe);
    strlist_push(argv, "app_try");
    strlist_push(argv, "--try-helper");
    if (strcmp(name, "measure_movelists") != 0) return true; /* Try runs nothing else: calls counts it */
    char *a = fmt("argsout=%s", args_file);
    strlist_push(argv, a);
    free(a);
    a = fmt("dat=%s", dat_file);
    strlist_push(argv, a);
    free(a);
    a = fmt("orig=%s", orig_file);
    strlist_push(argv, a);
    free(a);
    a = fmt("seen=%s", seen_file);
    strlist_push(argv, a);
    free(a);
    if (fake.wait) {
        a = fmt("wait=%s", release);
        strlist_push(argv, a);
        free(a);
    }
    if (fake.norows) strlist_push(argv, "norows");
    a = fmt("exit=%d", fake.code);
    strlist_push(argv, a);
    free(a);
    return true;
}

static bool wait_workers(unsigned ms)
{
    ULONGLONG t0 = GetTickCount64();
    while (app_jobs_live_workers() != 0 && GetTickCount64() - t0 < ms) Sleep(5);
    return app_jobs_live_workers() == 0;
}

/* ---- the editor ---- */

static int msg_count;

static TkcMsgResult count_msg(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *msg)
{
    (void)ctx;
    (void)parent;
    (void)title;
    (void)msg;
    msg_count++;
    return kind == TKC_MSG_YESNOCANCEL ? TKC_MSG_CANCEL : kind == TKC_MSG_YESNO ? TKC_MSG_NO : TKC_MSG_OK;
}

static App *open_app(void)
{
    App *app = app_test_shared_get(0x00);
    if (!app) return NULL;
    msg_count = 0;
    tkc_set_msg_hook(app->tk, count_msg, NULL);
    editor_data_set_tool_argv(fake_tool, NULL);
    app->game_root = root;
    app_test_clock_set(100.0);
    put_jobs(NULL);
    App scratch = {0};
    scratch.repo_root = root;
    CHECK(app_clear_rebuild_needed(&scratch));
    return app;
}

static void end_app(App *app)
{
    if (app && app->char_data && app->char_data->hit_data.n) app_recompute_dirty(app);
    CHECK(wait_workers(20000));
    app_test_shared_end();
}

static const char *status(App *app)
{
    return tkc_var_get(app->tk, app->var_status);
}

static bool not_measuring(App *app)
{
    return !app_measure_running(app);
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

static const EdMove *move_by_id(App *app, const char *move_id)
{
    for (size_t i = 0; i < app->editor_moves.n; i++)
        if (app->editor_moves.v[i].move_id && !strcmp(app->editor_moves.v[i].move_id, move_id))
            return &app->editor_moves.v[i];
    return NULL;
}

static void select_move_workspace(App *app)
{
    if (app->workspaces && app->ws_move) TKC(app->tk, app->workspaces, "select", app->ws_move);
    tkc_update(app->tk);
}

/* picks pl00's 5HK on the Move workspace; NULL when it is missing */
static const EdMove *pick_5hk(App *app)
{
    const EdMove *hk = move_by_id(app, "norm_5hk");
    CHECK(hk != NULL);
    if (!hk) return NULL;
    select_move_workspace(app);
    app_pick_editor_move(app, hk);
    CHECK(app->current_editor_move == hk);
    return hk;
}

static bool dat_is_orig(void)
{
    return same_file(dat_file, orig_file);
}

static bool no_journal(void)
{
    char *p = fmt("%s\\backups\\move_editor\\test_pending", root);
    bool none = !util_file_exists(p) && GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES;
    free(p);
    return none;
}

/* the run folders left under backups\move_editor\try */
static int run_dirs(void)
{
    char *pattern = fmt("%s\\backups\\move_editor\\try\\run_*", root);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    free(pattern);
    int n = 0;
    if (h != INVALID_HANDLE_VALUE) {
        do n++;
        while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    return n;
}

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

/* runs Try This Move on the selection with an unsaved edit of the first attack row, and waits for it to end */
static bool try_and_wait(App *app)
{
    if (app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage += 5;
    app_try_this_move(app);
    bool ran = app_measure_running(app);
    if (ran) {
        CHECK(app->try_running);
        CHECK(spin_until(app, not_measuring, 20000));
        CHECK(wait_workers(20000));
    }
    if (app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage -= 5;
    return ran;
}

/* ---- step 1: the run ---- */

/* The run publishes the unsaved data, measures the move into its own folder with the measurer's arguments, puts the
 * published files back, writes nothing in the three movelist folders, and reports one line. */
static void test_try_measures_the_unsaved_data_and_restores(void)
{
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    if (!pick_5hk(app)) {
        end_app(app);
        return;
    }
    char *before = tracked_picture();
    size_t mark = pane_len(app);
    CHECK(try_and_wait(app));
    CHECK_INT_EQ(fake.calls, 1); /* measure_movelists alone: no gen_movelists */
    char *args = read_all(args_file);
    CHECK(args != NULL);
    if (args) {
        CHECK(strstr(args, " --moves 00:norm_5hk --no-gen --out-dir ") != NULL);
        char *dir = fmt(" --out-dir %s\\backups\\move_editor\\try\\run_", root);
        CHECK(strstr(args, dir) != NULL);
        free(dir);
        char *rr = fmt(" --repo-root %s", root);
        CHECK(strstr(args, rr) != NULL);
        free(rr);
        CHECK(strstr(args, " --cancel-file ") != NULL);
        CHECK(strstr(args, "--p2") == NULL); /* the default victim */
        CHECK(strstr(args, "--chars") == NULL);
    }
    free(args);
    char *seen = read_all(seen_file);
    CHECK(seen && util_startswith(seen, "published")); /* the unsaved data was in the game folder during the run */
    free(seen);
    CHECK(dat_is_orig());                 /* and is gone after it */
    CHECK(!util_file_exists(page_file));  /* the published page too (there was none) */
    CHECK(no_journal());
    CHECK(!app_mutation_busy(app));
    CHECK_INT_EQ(run_dirs(), 0);          /* the run folder is removed */
    char *after = tracked_picture();
    CHECK_STR_EQ(after, before);          /* nothing under the three movelist folders changed */
    free(after);
    free(before);
    const char *want = "against Ryu: startup 7, active 3, recovery 18, on hit +2, on block -4 (unsaved data, ";
    CHECK(util_startswith(status(app), "Try "));
    CHECK(strstr(status(app), want) != NULL);
    CHECK(util_endswith(status(app), ")."));
    char *since = pane_since(app, mark);
    CHECK(strstr(since, want) != NULL);
    CHECK(strstr(since, "Trying pl00 ") != NULL);
    free(since);
    CHECK_INT_EQ(msg_count, 0);
    end_app(app);
}

/* A measurer that fails still restores the published files; the failure is reported. */
static void test_a_failed_try_still_restores(void)
{
    fake_reset();
    fake.code = 5;
    fake.norows = true;
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    if (!pick_5hk(app)) {
        end_app(app);
        return;
    }
    char *before = tracked_picture();
    CHECK(try_and_wait(app));
    char *seen = read_all(seen_file);
    CHECK(seen && util_startswith(seen, "published"));
    free(seen);
    CHECK(dat_is_orig());
    CHECK(no_journal());
    CHECK(!app_mutation_busy(app));
    CHECK_INT_EQ(run_dirs(), 0);
    CHECK(strstr(status(app), "failed") != NULL);
    CHECK(strstr(status(app), "exit code 5") != NULL);
    char *after = tracked_picture();
    CHECK_STR_EQ(after, before);
    free(after);
    free(before);
    end_app(app);
}

static bool seen_written(App *app)
{
    (void)app;
    return util_file_exists(seen_file);
}

/* Cancel stops the measurer; the published files are restored and nothing is shown. */
static void test_cancel_restores(void)
{
    fake_reset();
    fake.wait = true;
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    if (!pick_5hk(app)) {
        end_app(app);
        return;
    }
    app_try_forget(app); /* the rows of an earlier case */
    if (app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage += 5;
    app_try_this_move(app);
    CHECK(app_measure_running(app) && app->try_running);
    CHECK(spin_until(app, seen_written, 20000));
    CHECK(!dat_is_orig()); /* published while it runs */
    app_jobs_cancel(app);
    CHECK(spin_until(app, not_measuring, 20000));
    CHECK(wait_workers(20000));
    if (app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage -= 5;
    CHECK(!app->try_running);
    CHECK(dat_is_orig());
    CHECK(no_journal());
    CHECK(!app_mutation_busy(app));
    CHECK_INT_EQ(run_dirs(), 0);
    CHECK(strstr(status(app), "cancelled") != NULL);
    CHECK(app->try_key == NULL); /* a cancelled run shows no rows */
    end_app(app);
}

/* ---- step 2: what Try refuses ---- */

static const char *way_label(App *app)
{
    if (!app_cannot_offered(app) || !app->cannot_btn) return "";
    TKC(app->tk, app->cannot_btn, "cget", "-text");
    return tkc_result(app->tk);
}

/* nothing ran, nothing was published */
static void check_nothing_ran(App *app)
{
    CHECK_INT_EQ(fake.calls, 0);
    CHECK(!app_measure_running(app) && !app->try_running);
    CHECK(dat_is_orig());
    CHECK(no_journal());
    CHECK(!app_mutation_busy(app));
    CHECK_INT_EQ(run_dirs(), 0);
}

/* Unsaved source edits, or a rebuild due, are refused: the game that runs would not have them; the way is the chain. */
static void test_source_edits_are_refused(void)
{
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    if (!pick_5hk(app)) {
        end_app(app);
        return;
    }
    app->dirty_src_c = true; /* what any staged source operation or rule table edit sets */
    app_try_this_move(app);
    check_nothing_ran(app);
    CHECK(strstr(status(app), "does not have the unsaved source edits") != NULL);
    CHECK(strstr(status(app), "Save, Rebuild & Measure") != NULL);
    CHECK_STR_EQ(way_label(app), "Save, Rebuild & Measure");
    app_cannot_clear(app);
    app_recompute_dirty(app);
    CHECK(!app->dirty_src_c);

    CHECK(app_mark_rebuild_needed(app)); /* saved source edits not built yet */
    app_try_this_move(app);
    check_nothing_ran(app);
    CHECK(strstr(status(app), "Rebuild EXE is due") != NULL);
    CHECK_STR_EQ(way_label(app), "Save, Rebuild & Measure");
    app_cannot_clear(app);
    CHECK(app_clear_rebuild_needed(app));
    CHECK_INT_EQ(msg_count, 0);
    end_app(app);
}

/* A move with no JOB line cannot be tried: the status says why and offers Measure Whole Character, which refreshes
 * the jobs. Nothing selected says so, with no way. */
static void test_a_move_without_a_job_cannot_be_tried(void)
{
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    if (!pick_5hk(app)) {
        end_app(app);
        return;
    }
    put_jobs("norm_5hk");
    app_try_this_move(app);
    check_nothing_ran(app);
    CHECK(strstr(status(app), "has no JOB line in tools/movelist_measure_jobs/char_00.txt") != NULL);
    CHECK(strstr(status(app), "Measure Whole Character refreshes the jobs") != NULL);
    CHECK_STR_EQ(way_label(app), "Measure Whole Character");
    app_cannot_clear(app);
    put_jobs(NULL);

    const EdMove *keep = app->current_editor_move;
    const ActionEntry *keep_act = app->current_action;
    app->current_editor_move = NULL;
    app->current_action = NULL;
    app_try_this_move(app);
    check_nothing_ran(app);
    CHECK_STR_EQ(status(app), "No move is selected.");
    CHECK(!app_cannot_offered(app));
    app->current_editor_move = keep;
    app->current_action = keep_act;
    CHECK_INT_EQ(msg_count, 0);
    end_app(app);
}

static bool try_idle(App *app)
{
    return !app_measure_running(app);
}

/* A running Measure, Rebuild, Test in Game's build or chain blocks Try with their sentences; a running Try blocks
 * them, Test in Game and Save. */
static void test_jobs_and_try_block_each_other(void)
{
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    if (!pick_5hk(app)) {
        end_app(app);
        return;
    }
    /* a Measure runs */
    fake.wait = true;
    app_start_measure(app, app->char_id);
    CHECK(app_measure_running(app) && !app->try_running);
    CHECK(spin_until(app, seen_written, 20000)); /* its measure_movelists is waiting */
    LONG calls = fake.calls;
    app_try_this_move(app);
    CHECK_STR_EQ(status(app), "A measurement is already running.");
    CHECK(!app->try_running);
    CHECK_INT_EQ(fake.calls, calls);
    put_file(release, "go\n");
    CHECK(spin_until(app, try_idle, 20000));
    CHECK(wait_workers(20000));
    DeleteFileA(page_file); /* the Measure installed its page */

    /* the chain, a rebuild and Test in Game's build */
    app->chain_step = 1;
    app_try_this_move(app);
    CHECK_STR_EQ(status(app), "Save, Rebuild & Measure is already running.");
    app->chain_step = 0;
    msg_count = 0;
    app->rebuild_pending = true;
    app_try_this_move(app);
    CHECK_INT_EQ(msg_count, 1); /* "A rebuild is replacing mvc2dc.exe. ..." */
    app->rebuild_pending = false;
    app->test_preparing = true;
    app_try_this_move(app);
    CHECK_INT_EQ(msg_count, 2); /* "Test in Game is building a temporary mvc2dc.exe ..." */
    app->test_preparing = false;
    CHECK(!app->try_running && no_journal() && dat_is_orig());

    /* a Try runs */
    fake_reset();
    fake.wait = true;
    msg_count = 0;
    app_try_this_move(app);
    CHECK(app->try_running);
    CHECK(spin_until(app, seen_written, 20000));
    app_measure_movelist(app);
    CHECK_STR_EQ(status(app), "Try This Move is measuring the unsaved data. Wait for it to finish, or cancel it.");
    app_save_rebuild_measure(app);
    CHECK_STR_EQ(status(app), "Try This Move is measuring the unsaved data. Wait for it to finish, or cancel it.");
    app_try_this_move(app);
    CHECK_STR_EQ(status(app), "Try This Move is measuring the unsaved data. Wait for it to finish, or cancel it.");
    app_test_in_game(app);
    CHECK(strstr(status(app), "Try This Move is measuring the unsaved data in the game folder") != NULL);
    CHECK(!no_journal()); /* Test in Game left the published files alone */
    app_on_rebuild_exe(app);
    CHECK_INT_EQ(msg_count, 1); /* "A measurement is using mvc2dc.exe. ..." */
    CHECK(!app_save_all(app));  /* "A measurement is running in the game folder. ..." */
    CHECK_INT_EQ(msg_count, 2);
    CHECK_INT_EQ(fake.calls, 1);
    put_file(release, "go\n");
    CHECK(spin_until(app, try_idle, 20000));
    CHECK(wait_workers(20000));
    CHECK(!app->try_running && no_journal() && dat_is_orig());
    CHECK(strstr(status(app), " against Ryu: startup 7, ") != NULL);
    end_app(app);
}

/* ---- step 3: the Live grid's tried row ---- */

static const char *cell(App *app, int row, int col)
{
    TKC(app->tk, app->live_cells[row][col], "cget", "-text");
    return tkc_result(app->tk);
}

static const char *m_label(App *app)
{
    TKC(app->tk, app->live_m_label, "cget", "-text");
    return tkc_result(app->tk);
}

static const char *m_label_fg(App *app)
{
    TKC(app->tk, app->live_m_label, "cget", "-foreground");
    return tkc_result(app->tk);
}

/* the grid shows the tried row of 5HK, marked */
static void check_tried(App *app)
{
    CHECK(app->try_key != NULL);
    CHECK_STR_EQ(m_label(app), "[M] unsaved data");
    CHECK_STR_EQ(m_label_fg(app), theme_c(app->theme, "accent"));
    CHECK_STR_EQ(cell(app, 1, 0), "7");
    CHECK_STR_EQ(cell(app, 1, 2), "18");
    CHECK_STR_EQ(cell(app, 1, 3), "+2");
    CHECK_STR_EQ(cell(app, 1, 4), "-4");
    CHECK(util_startswith(tkc_var_get(app->tk, app->var_live_measured), "[M] unsaved data: OK"));
}

/* the grid shows the stored measured row again */
static void check_stored(App *app, const char *stored_st)
{
    app_flush_live_readout(app);
    CHECK(app->try_key == NULL);
    CHECK_STR_EQ(m_label(app), "[M]");
    CHECK_STR_EQ(cell(app, 1, 0), stored_st);
    CHECK(!util_startswith(tkc_var_get(app->tk, app->var_live_measured), "[M] unsaved data"));
}

/* The rows of a Try are shown in the Live grid's [M] row as tried, and stay until an edit, another move, a Save or a
 * Measure; a run during which the data changed shows its line but not its rows. The stored measured rows are never
 * written. */
static void test_the_live_grid_shows_the_tried_row(void)
{
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app || !app->live_m_label) {
        if (app) end_app(app);
        return;
    }
    const EdMove *hk = pick_5hk(app);
    const EdMove *lp = move_by_id(app, "norm_5lp");
    CHECK(lp != NULL);
    if (!hk || !lp) {
        end_app(app);
        return;
    }
    app_try_forget(app);
    app_flush_live_readout(app);
    char *stored_st = util_xstrdup(cell(app, 1, 0)); /* the stored measured startup of 5HK */
    CHECK(strcmp(stored_st, "7") != 0);              /* the fake's row differs from it */
    char *before = tracked_picture();

    /* an edit */
    CHECK(try_and_wait(app));
    check_tried(app);
    app_flush_live_readout(app); /* a refresh keeps it */
    check_tried(app);
    app_push_undo(app, "test edit");
    check_stored(app, stored_st);

    /* another move */
    CHECK(try_and_wait(app));
    check_tried(app);
    app_pick_editor_move(app, lp);
    app_flush_live_readout(app);
    CHECK(app->try_key == NULL);
    CHECK_STR_EQ(m_label(app), "[M]");
    app_pick_editor_move(app, hk);
    check_stored(app, stored_st); /* back on 5HK: the tried row is gone */

    /* a Save (its new baseline) */
    CHECK(try_and_wait(app));
    check_tried(app);
    app_capture_baseline(app);
    check_stored(app, stored_st);

    /* a Measure */
    CHECK(try_and_wait(app));
    check_tried(app);
    fake_reset();
    app_measure_movelist(app);
    CHECK(app_measure_running(app));
    CHECK(spin_until(app, try_idle, 20000));
    CHECK(wait_workers(20000));
    DeleteFileA(page_file);
    check_stored(app, stored_st);
    char *after = tracked_picture();
    CHECK_STR_EQ(after, before); /* the tried rows reached no measured file (the Measure's fake wrote none) */
    free(after);
    free(before);

    /* an edit during the run */
    fake_reset();
    fake.wait = true;
    app_try_this_move(app);
    CHECK(app->try_running);
    CHECK(spin_until(app, seen_written, 20000));
    app_push_undo(app, "edit during the run");
    put_file(release, "go\n");
    CHECK(spin_until(app, try_idle, 20000));
    CHECK(wait_workers(20000));
    CHECK(strstr(status(app), "the data changed during the run") != NULL);
    check_stored(app, stored_st);
    free(stored_st);
    end_app(app);
}

/* ---- step 4: "Against" ---- */

static void choose_victim(App *app, int id)
{
    char *label = app_char_label(id);
    tkc_var_set(app->tk, app->var_try_against, label);
    free(label);
    TKC(app->tk, "event", "generate", app->cb_try_against, "<<ComboboxSelected>>");
    tkc_update(app->tk);
}

/* "Against" lists the character box's names without Abyss, defaults to Ryu (no --p2), becomes --p2 with the victim on
 * point, names the victim in the result line, and is kept in the state file. */
static void test_against_picks_the_victim(void)
{
    fake_reset();
    App *app = open_app();
    CHECK(app != NULL);
    if (!app || !app->cb_try_against) {
        if (app) end_app(app);
        return;
    }
    if (!pick_5hk(app)) {
        end_app(app);
        return;
    }
    CHECK(app->btn_try != NULL);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_try_against), "00: Ryu");
    CHECK_INT_EQ(app->try_victim, 0);
    TKC(app->tk, app->cb_try_against, "cget", "-values");
    char *values = util_xstrdup(tkc_result(app->tk));
    CHECK(strstr(values, "Abyss") == NULL);
    CHECK(strstr(values, "{34: Sentinel}") != NULL);
    CHECK(strstr(values, "{3A: Servbot}") != NULL);
    TKC(app->tk, "llength", values);
    CHECK_STR_EQ(tkc_result(app->tk), "56");
    free(values);

    const struct {
        int id;
        const char *p2, *name;
    } cases[3] = {{0x34, " --p2 34,05,27 ", "against Sentinel: "},
                  {0x05, " --p2 05,00,27 ", "against Strider Hiryu: "},
                  {0x27, " --p2 27,05,06 ", "against "}};
    for (int i = 0; i < 3; i++) {
        choose_victim(app, cases[i].id);
        CHECK_INT_EQ(app->try_victim, cases[i].id);
        fake_reset();
        CHECK(try_and_wait(app));
        char *args = read_all(args_file);
        CHECK(args && strstr(args, cases[i].p2) != NULL);
        free(args);
        CHECK(strstr(status(app), cases[i].name) != NULL);
    }
    choose_victim(app, 0x00);
    CHECK_INT_EQ(app->try_victim, 0);
    fake_reset();
    CHECK(try_and_wait(app));
    char *args = read_all(args_file);
    CHECK(args && !strstr(args, "--p2"));
    free(args);

    /* the state file */
    choose_victim(app, 0x3a);
    PyJson *st = pyjson_new_object();
    app_try_state_save(app, st);
    const PyJson *v = pyjson_obj_get(st, "try_against");
    CHECK(v && pyjson_type(v) == PYJSON_INT && pyjson_get_int(v) == 0x3a);
    PyJson *clean = session_clean_state(st); /* what the state file keeps of it */
    v = pyjson_obj_get(clean, "try_against");
    CHECK(v && pyjson_type(v) == PYJSON_INT && pyjson_get_int(v) == 0x3a);
    choose_victim(app, 0x00);
    app_try_state_load(app, clean);
    CHECK_INT_EQ(app->try_victim, 0x3a);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_try_against), "3A: Servbot");
    pyjson_free(clean);
    pyjson_free(st);
    st = pyjson_new_object();
    pyjson_obj_set(st, "try_against", pyjson_new_int(0x19)); /* Abyss: the default instead */
    app_try_state_load(app, st);
    CHECK_INT_EQ(app->try_victim, 0);
    pyjson_free(st);
    end_app(app);
}

void suite_app_try(void)
{
    if (flag(__argc, __argv, "--try-helper")) try_helper(__argc, __argv);
    if (!setup_root()) {
        CHECK(false);
        return;
    }
    test_try_measures_the_unsaved_data_and_restores();
    test_a_failed_try_still_restores();
    test_cancel_restores();
    test_source_edits_are_refused();
    test_a_move_without_a_job_cannot_be_tried();
    test_jobs_and_try_block_each_other();
    test_the_live_grid_shows_the_tried_row();
    test_against_picks_the_victim();
    app_test_shared_close();
    CHECK(wait_workers(30000));
    editor_data_set_tool_argv(NULL, NULL);
}
