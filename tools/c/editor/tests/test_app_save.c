/* test_app_save: Save and the unsaved prompts (app_save.c) on a scratch game root. Ports test_editor.py
 * MoveEditorVerificationTests (test_26, test_29, test_32, test_33), test_char_workspace.py CharacterWorkspaceTests
 * (test_save_writes_the_right_line_of_a_scratch_copy, test_switching_character_asks_first_when_a_property_is_staged),
 * test_keyboard2.py FrameCommandKeyTests (the two Ctrl+R tests) and CloseTests, and adds the plan's
 * test_save_failure_boundaries, test_close_ignores_normal_save_refusal and a test of the write order.
 *
 * Every Save runs with game_root set to a scratch copy under test_tmp() (the data/ and src/ files of pl00 and pl07, the
 * stage files, include/, PL00_DAT.BIN, char_00.json), with a backup manager and a source stage opened on that copy, a
 * fake measurer (editor_data_set_tool_argv: this program run again hidden, "move_editor_tests.exe app_save
 * --save-helper wait=F exit=N") and a fake cmake (a .cmd file that runs the same helper), so that no test starts a real
 * measurement or build. The suite takes a fingerprint of the real files a Save could reach before its first test and
 * checks at its end that it is unchanged. */
#include "app_test.h"

#include <setjmp.h>
#include <stdarg.h>

#include "app_areas.h"
#include "session.h"
#include "sha256.h"
#include "src_regions.h"

void suite_app_save(void);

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
        if (!strcmp(argv[i], "--save-helper")) return true;
    return false;
}

static void save_helper(int argc, char **argv)
{
    const char *wait = arg_value(argc, argv, "wait="), *code = arg_value(argc, argv, "exit=");
    if (wait) {
        ULONGLONG t0 = GetTickCount64();
        while (!util_file_exists(wait) && GetTickCount64() - t0 < 60000) Sleep(10);
    }
    printf("measured 1 job\n");
    fflush(stdout);
    ExitProcess(code ? (UINT)atoi(code) : 0);
}

/* ---- paths and files ---- */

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

static char root[MAX_PATH];           /* the scratch game root */
/* the scratch root's src/shl00_00.c: one function that sets the speed with one literal */
static const char *const SHOT_FILE = "void shl00_00_quill( PLAYER_WORK *ew )\r\n{\r\n\tew->spd.x = 3.0f ;\r\n}\r\n";
static char self_exe[MAX_PATH];       /* this program */
static char release[MAX_PATH * 2];    /* the fakes wait for it */
static char cmake_path[MAX_PATH * 2]; /* the fake cmake */

static bool is_absolute(const char *p)
{
    return p[0] == '\\' || p[0] == '/' || (p[0] && p[1] == ':');
}

/* a path under the scratch root; an absolute input fails the check and gives a scratch path instead */
static char *in_root(const char *rel)
{
    if (is_absolute(rel)) {
        fprintf(stderr, "test_app_save: not under the scratch root: %s\n", rel);
        CHECK(0);
        rel = "rejected_absolute_path";
    }
    char *p = util_path_join(root, rel);
    for (char *s = p; *s; s++)
        if (*s == '/') *s = '\\';
    return p;
}

static char *in_repo(const char *rel)
{
    char *p = util_path_join(test_root(), rel);
    for (char *s = p; *s; s++)
        if (*s == '/') *s = '\\';
    return p;
}

static void mkparent(const char *path)
{
    char *dir = util_xstrdup(path);
    char *slash = strrchr(dir, '\\');
    if (slash) {
        *slash = 0;
        util_mkdirs(dir);
    }
    free(dir);
}

static void put_file(const char *path, const char *text)
{
    mkparent(path);
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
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

static bool same_bytes(const char *a, const char *b)
{
    size_t na = 0, nb = 0;
    unsigned char *x = util_read_bytes(a, &na), *y = util_read_bytes(b, &nb);
    bool same = x && y && na == nb && !memcmp(x, y, na);
    free(x);
    free(y);
    return same;
}

static uint64_t mtime_of(const char *path)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &d)) return 0;
    return ((uint64_t)d.ftLastWriteTime.dwHighDateTime << 32) | d.ftLastWriteTime.dwLowDateTime;
}

/* the repo-relative file rel, copied from the real repo into the scratch root (when it exists there) */
static void copy_in(const char *rel)
{
    char *src = in_repo(rel), *dst = in_root(rel);
    if (util_file_exists(src)) {
        mkparent(dst);
        SetFileAttributesA(dst, FILE_ATTRIBUTE_NORMAL);
        CHECK(CopyFileA(src, dst, FALSE));
    }
    free(src);
    free(dst);
}

static void copy_tree(const char *src, const char *dst)
{
    util_mkdirs(dst);
    char *pat = fmt("%s\\*", src);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        char *s = fmt("%s\\%s", src, fd.cFileName), *d = fmt("%s\\%s", dst, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { /* a junction or a link: never followed */
        } else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            copy_tree(s, d);
        } else {
            CHECK(CopyFileA(s, d, FALSE));
        }
        free(s);
        free(d);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

/* deletes a folder under test_tmp() and everything in it; a junction or a link (at any level, the folder itself too)
 * is removed as a link and never entered, so nothing outside the scratch folder is touched */
static void remove_tree(const char *dir)
{
    size_t n = strlen(test_tmp());
    if (_strnicmp(dir, test_tmp(), n) || (dir[n] != '\\' && dir[n] != '/')) {
        CHECK(0);
        return;
    }
    DWORD attr = GetFileAttributesA(dir);
    if (attr == INVALID_FILE_ATTRIBUTES) return;
    if (attr & FILE_ATTRIBUTE_REPARSE_POINT) {
        if (!RemoveDirectoryA(dir)) DeleteFileA(dir);
        return;
    }
    char *pat = fmt("%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            char *p = fmt("%s\\%s", dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) RemoveDirectoryA(p);
                else DeleteFileA(p);
            } else {
                SetFileAttributesA(p, FILE_ATTRIBUTE_NORMAL);
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) remove_tree(p);
                else DeleteFileA(p);
            }
            free(p);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

/* a fresh scratch root: the files Save reads, writes or backs up for pl00 and pl07 */
static void fresh_root(void)
{
    remove_tree(root);
    util_mkdirs(root);
    static const int ids[2] = {0x00, 0x07};
    for (int k = 0; k < 2; k++) {
        static const char *const data[4] = {"data/char_%02x.c", "data/frame_box%02x.c", "data/hit_%02x.c",
                                            "data/hit_dt%02x.c"};
        for (int i = 0; i < 4; i++) {
            char *rel = fmt(data[i], ids[k]);
            copy_in(rel);
            free(rel);
        }
        StrList files = src_stage_stage_files(ids[k]);
        for (size_t i = 0; i < files.n; i++) copy_in(files.v[i]);
        strlist_free(&files);
    }
    for (int f = 0; f < SRC_FILE_COUNT; f++) copy_in(src_files[f].slash); /* the game source files of the rule tables: engine files and row files (lib/src_regions.h) */
    char *shot = in_root("src/shl00_00.c"); /* a shot file of one literal speed (test_save_writes_a_staged_shot_speed) */
    put_file(shot, SHOT_FILE);
    free(shot);
    copy_in("ports/build-dist/disc/PL00_DAT.BIN");
    copy_in("tools/move_editor/move_overrides/char_00.json");
    copy_in("tools/movelist_measure_jobs/char_00.txt"); /* the moves Measure can measure */
    char *inc = in_repo("include"), *dinc = in_root("include");
    copy_tree(inc, dinc);
    free(inc);
    free(dinc);
    char *p = in_root("ports/build-dist/mvc2dc.exe");
    put_file(p, "dummy exe\n");
    free(p);
    p = in_root("ports/port/dist/movelists/char_00.ml");
    put_file(p, "measured page\n");
    free(p);
    snprintf(release, sizeof release, "%s\\release.flag", root);
    snprintf(cmake_path, sizeof cmake_path, "%s\\fake_cmake.cmd", root);
    char *text = fmt("@echo off\r\nif \"%%~1\"==\"--install\" exit /b 0\r\n"
                     "\"%s\" app_save --save-helper \"wait=%s\" exit=0\r\nexit /b %%errorlevel%%\r\n",
                     self_exe, release);
    put_file(cmake_path, text);
    free(text);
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

/* ---- the real files: a fingerprint ---- */

static void fnv(uint64_t *h, const void *data, size_t n)
{
    const unsigned char *p = data;
    for (size_t i = 0; i < n; i++) {
        *h ^= p[i];
        *h *= 1099511628211ULL;
    }
}

/* the names, sizes and times of a folder's files (and their bytes when content), in the folder's order */
static void fp_walk(uint64_t *h, const char *dir, bool recurse, bool content)
{
    char *pat = fmt("%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE f = FindFirstFileA(pat, &fd);
    free(pat);
    fnv(h, dir, strlen(dir));
    if (f == INVALID_HANDLE_VALUE) return;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        char *p = fmt("%s\\%s", dir, fd.cFileName);
        fnv(h, p, strlen(p));
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (recurse) fp_walk(h, p, recurse, content);
        } else {
            fnv(h, &fd.nFileSizeLow, sizeof fd.nFileSizeLow);
            fnv(h, &fd.nFileSizeHigh, sizeof fd.nFileSizeHigh);
            fnv(h, &fd.ftLastWriteTime, sizeof fd.ftLastWriteTime);
            if (content) {
                size_t n = 0;
                unsigned char *b = util_read_bytes(p, &n);
                if (b) fnv(h, b, n);
                free(b);
            }
        }
        free(p);
    } while (FindNextFileA(f, &fd));
    FindClose(f);
}

/* data/, src/, include/, the overrides, ports/build-dist (its files and disc/), the backups and the state file */
static uint64_t real_fingerprint(void)
{
    uint64_t h = 14695981039346656037ULL;
    static const struct {
        const char *rel;
        bool recurse, content;
    } dirs[] = {
        {"data", false, true},
        {"src", false, true},
        {"include", true, true},
        {"tools/move_editor/move_overrides", false, true},
        {"ports/build-dist", false, false},
        {"ports/build-dist/disc", false, false},
        {"ports/build-dist/movelists", false, false},
        {"backups", true, false},
    };
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
        char *p = in_repo(dirs[i].rel);
        fp_walk(&h, p, dirs[i].recurse, dirs[i].content);
        free(p);
    }
    char *st = session_default_path(test_root());
    size_t n = 0;
    unsigned char *b = util_read_bytes(st, &n);
    if (b) fnv(&h, b, n);
    else fnv(&h, "no state", 8);
    free(b);
    free(st);
    return h;
}

/* ---- the fake measurer (editor_data_set_tool_argv) ---- */

static struct {
    volatile LONG calls; /* measurements started (gen_movelists asked for) */
    bool wait;
} fake;

static bool fake_tool(void *ctx, const char *repo_root, const char *name, StrList *argv)
{
    (void)ctx;
    (void)repo_root;
    strlist_push(argv, self_exe);
    strlist_push(argv, "app_save");
    strlist_push(argv, "--save-helper");
    if (!strcmp(name, "gen_movelists")) {
        InterlockedIncrement(&fake.calls);
        return true;
    }
    if (fake.wait) {
        char *a = fmt("wait=%s", release);
        strlist_push(argv, a);
        free(a);
    }
    strlist_push(argv, "exit=0");
    return true;
}

/* ---- the message boxes ---- */

typedef struct {
    int count;
    TkcMsgKind kind[16];
    char title[16][128];
    char msg[16][2048];
    TkcMsgResult yesno, ync;
} Msgs;

static Msgs msgs;

static TkcMsgResult record_msg(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *msg)
{
    (void)ctx;
    (void)parent;
    if (msgs.count < 16) {
        msgs.kind[msgs.count] = kind;
        snprintf(msgs.title[msgs.count], sizeof msgs.title[0], "%s", title ? title : "");
        snprintf(msgs.msg[msgs.count], sizeof msgs.msg[0], "%s", msg ? msg : "");
    }
    msgs.count++;
    return kind == TKC_MSG_YESNO ? msgs.yesno : kind == TKC_MSG_YESNOCANCEL ? msgs.ync : TKC_MSG_OK;
}

static void msgs_reset(void)
{
    memset(&msgs, 0, sizeof msgs);
    msgs.yesno = TKC_MSG_NO;
    msgs.ync = TKC_MSG_CANCEL;
}

/* ---- the scratch app ---- */

static int clock_n;          /* the backup clock: one second a call */
static char *break_on_clock; /* a file the clock overwrites once (after preflight, before the writes) */
static bool break_readonly;  /* the clock makes that file read-only instead */

static void scratch_clock(struct tm *now, void *ctx)
{
    (void)ctx;
    memset(now, 0, sizeof *now);
    now->tm_year = 126;
    now->tm_mon = 10;
    now->tm_mday = 28;
    now->tm_hour = 12 + clock_n / 3600;
    now->tm_min = clock_n / 60 % 60;
    now->tm_sec = clock_n % 60;
    clock_n++;
    if (break_on_clock) {
        if (break_readonly) SetFileAttributesA(break_on_clock, FILE_ATTRIBUTE_READONLY);
        else put_file(break_on_clock, "/* no table here */\n");
        free(break_on_clock);
        break_on_clock = NULL;
        break_readonly = false;
    }
}

/* The stage the shared editor owns, put aside while a test runs on the scratch one (NULL for a private editor, which
 * has no use for it), and the scratch stage itself. */
static SrcStage *aside_stage, *scratch_stage;

/* a stage on the scratch root instead of the real one (no op staged yet); false when it cannot be opened. With aside,
 * the editor's own stage is kept there (end_app puts it back); without, it is closed. */
static bool use_scratch_stage(App *app, SrcStage **aside)
{
    SrcStage *st = util_xcalloc(1, sizeof *st);
    SrcPatchErr e = {0};
    bool ok = src_stage_open(st, root, app->char_id, &e);
    if (!ok) fprintf(stderr, "test_app_save: stage: %s\n", e.msg ? e.msg : "?");
    CHECK(ok);
    src_patch_err_free(&e);
    if (!ok) {
        free(st);
        return false;
    }
    if (app->src_stage) {
        CHECK_INT_EQ(app->src_stage->ops.n, 0);
        if (aside) {
            *aside = app->src_stage;
        } else {
            src_stage_close(app->src_stage);
            free(app->src_stage);
        }
    }
    app->src_stage = st;
    app_capture_baseline(app);
    return true;
}

static void use_scratch_backups(App *app)
{
    backup_git_manager_free(&app->backup_mgr);
    backup_git_manager_init(&app->backup_mgr, root);
    app->backup_mgr.clock = scratch_clock;
    app->backup_mgr.clock_ctx = NULL;
}

/* what every test sets on its editor; app_test_shared_end puts the tool hook, game_root, rebuild_cmake and the clock back */
static void setup_app(App *app)
{
    msgs_reset();
    fake.calls = 0;
    fake.wait = false;
    tkc_set_msg_hook(app->tk, record_msg, NULL);
    editor_data_set_tool_argv(fake_tool, NULL);
    app->game_root = root;
    app->rebuild_cmake = cmake_path;
    app_test_clock_set(100.0);
}

/* The suite's one editor, showing char_id, whose Save can only reach the scratch root: its backups and its source stage
 * are the scratch ones until end_app. NULL (after a failed CHECK) when it did not open or the stage did not open. */
static App *open_app(int char_id)
{
    fresh_root();
    App *app = app_test_shared_get(char_id);
    if (!app) return NULL;
    setup_app(app);
    /* a Save of an earlier test counted a source generation the runtime was never rebuilt for: a fresh editor starts even */
    app->built_generation = app->rebuilding_generation = app->source_generation;
    use_scratch_backups(app);
    if (!use_scratch_stage(app, &aside_stage)) { /* the fixture ends: no Save may run on another stage */
        app_test_shared_end();
        return NULL;
    }
    scratch_stage = app->src_stage;
    return app;
}

/* A private editor on char_id, for a test that closes it or destroys its window, with the same scratch root. */
static App *open_private(int *errors, int char_id)
{
    fresh_root();
    App *app = app_test_open(errors);
    if (!app) return NULL;
    setup_app(app);
    if (char_id != app->char_id || !app->char_data) app_test_load_char(app, char_id);
    use_scratch_backups(app);
    if (!use_scratch_stage(app, NULL)) { /* the fixture ends: no Save may run on another stage */
        app_test_close(app, errors);
        return NULL;
    }
    return app;
}

static char *aside_state_path; /* the editor's own state file, while set_state_path has pointed it at the scratch root */
static bool state_path_aside;

/* The end of a shared test. reusable: the test left nothing the shared end cannot see and put back (a Save that wrote,
 * a character switched, a baseline taken again by hand are not: the next test reloads the character). The editor gets
 * its own stage, backups and state file back; when it is reusable its baseline is taken again from its own stage. */
static void end_app(App *app, bool reusable)
{
    wait_workers(30000); /* the shared end removes the tool hook the fake workers call */
    app_stop_play(app);
    if (!reusable) app_test_shared_taint();
    if (tkc_var_get_bool(app->tk, app->var_update_ml)) tkc_var_set(app->tk, app->var_update_ml, "0");
    app_test_shared_end(); /* still on the scratch stage its baseline was taken from */
    if (app->src_stage == scratch_stage) {
        src_stage_close(scratch_stage);
        free(scratch_stage);
        app->src_stage = aside_stage;
        if (!app_test_shared_state()->tainted) app_capture_baseline(app);
    } else if (aside_stage) { /* a load replaced the scratch stage: the editor has a fresh one */
        src_stage_close(aside_stage);
        free(aside_stage);
    }
    aside_stage = scratch_stage = NULL;
    backup_git_manager_free(&app->backup_mgr);
    backup_git_manager_init(&app->backup_mgr, app->repo_root);
    if (state_path_aside) {
        free(app->state_path);
        app->state_path = aside_state_path;
        aside_state_path = NULL;
        state_path_aside = false;
    }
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

static bool not_measuring(App *app)
{
    return !app_measure_running(app);
}

static bool not_rebuilding(App *app)
{
    return !app_rebuild_running(app);
}

/* a running measurement that waits for do_release */
static void start_blocked_measure(App *app)
{
    DeleteFileA(release);
    fake.wait = true;
    app_start_measure(app, app->char_id);
    CHECK(app_measure_running(app));
}

static void finish_measure(App *app)
{
    do_release();
    CHECK(wait_workers(30000));
    if (app) spin_until(app, not_measuring, 10000);
    fake.wait = false;
}

/* _stage_op without the panels: apply op to the stage; dirty_src_c as the Python sets it */
static bool stage_op(App *app, SrcOp op)
{
    StrList written = {0};
    SrcPatchErr e = {0};
    bool ok = src_stage_apply(app->src_stage, &op, &written, &e);
    if (!ok) fprintf(stderr, "test_app_save: stage_op: %s\n", e.msg ? e.msg : "?");
    strlist_free(&written);
    src_patch_err_free(&e);
    if (ok) app->dirty_src_c = true;
    return ok;
}

static SrcOp prop_op(const char *ident, int64_t value)
{
    SrcOp op = SRC_OP("prop", ident);
    op.has_value = true;
    op.value = CHAR_PROPS_INT(value);
    return op;
}

/* the snapshots under the scratch backups */
static int count_snapshots(void)
{
    char *pat = fmt("%s\\backups\\move_editor\\snapshots\\*", root);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    int n = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if (strcmp(fd.cFileName, ".") && strcmp(fd.cFileName, "..") && (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            n++;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return n;
}

/* the snapshot name the status shows: "Backup (NAME)" or "backup 'NAME'" */
static char *status_snapshot(App *app)
{
    const char *s = status(app), *a = strstr(s, "Backup ("), *b = strstr(s, "backup '");
    if (a) {
        a += 8;
        const char *e = strchr(a, ')');
        return e ? util_xstrndup(a, (size_t)(e - a)) : NULL;
    }
    if (b) {
        b += 8;
        const char *e = strchr(b, '\'');
        return e ? util_xstrndup(b, (size_t)(e - b)) : NULL;
    }
    return NULL;
}

/* the "files" of the snapshot the status names, joined with "|" ("" when there is none) */
static char *snapshot_files(App *app)
{
    char *name = status_snapshot(app);
    if (!name) return util_xstrdup("");
    char *path = fmt("%s\\backups\\move_editor\\snapshots\\%s\\manifest.json", root, name);
    free(name);
    char *text = read_all(path);
    free(path);
    StrBuf sb;
    sb_init(&sb);
    char *err = NULL;
    PyJson *m = text ? pyjson_loads(text, strlen(text), &err) : NULL;
    free(err);
    const PyJson *files = m ? pyjson_obj_get(m, "files") : NULL;
    for (size_t i = 0; files && i < pyjson_arr_len(files); i++) {
        if (i) sb_puts(&sb, "|");
        sb_puts(&sb, pyjson_get_str(pyjson_arr_get(files, i)));
    }
    pyjson_free(m);
    free(text);
    return sb_take(&sb);
}

/* util_die out of app_save_all, as the Tk callback error path sees it */
static jmp_buf die_jump;
static char died[2048];
static void (*die_saved)(const char *);

static void die_hook(const char *msg)
{
    snprintf(died, sizeof died, "%s", msg);
    longjmp(die_jump, 1);
}

/* 1: Save returned true, 0: false, -1: it died (the text in died) */
static int save_caught(App *app)
{
    died[0] = 0;
    die_saved = util_die_hook;
    util_die_hook = die_hook;
    if (setjmp(die_jump)) {
        util_die_hook = die_saved;
        return -1;
    }
    bool ok = app_save_all(app);
    util_die_hook = die_saved;
    return ok ? 1 : 0;
}

static StrList split_lines(const char *s)
{
    StrList l = {0};
    const char *p = s;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        char *line = util_xstrndup(p, n);
        strlist_push(&l, line);
        free(line);
        p += n + (e ? 1 : 0);
    }
    return l;
}

/* the lines that differ between two files of the same length in lines */
static int changed_lines(const char *a_path, const char *b_path, int *n_a, int *n_b)
{
    char *a = read_all(a_path), *b = read_all(b_path);
    StrList la = split_lines(a ? a : ""), lb = split_lines(b ? b : "");
    *n_a = (int)la.n;
    *n_b = (int)lb.n;
    int changed = 0;
    for (size_t i = 0; i < la.n && i < lb.n; i++) changed += strcmp(la.v[i], lb.v[i]) != 0;
    strlist_free(&la);
    strlist_free(&lb);
    free(a);
    free(b);
    return changed;
}

static uint64_t scratch_hash(const StrList *rels)
{
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < rels->n; i++) {
        char *p = in_root(rels->v[i]);
        size_t n = 0;
        unsigned char *b = util_read_bytes(p, &n);
        if (b) fnv(&h, b, n);
        free(b);
        free(p);
    }
    return h;
}

static bool root_alive(Tkc *tk)
{
    return TKC_TRY(tk, "winfo", "exists", ".") && !strcmp(tkc_result(tk), "1");
}

static int64_t timer_frames(const SrcStage *st, const char *root_or_null, int char_id, const char *macro)
{
    FdTimers t = {0};
    if (root_or_null) frame_data_extract_timer_durations(root_or_null, char_id, &t);
    else src_stage_timers(st, &t);
    int64_t frames = -1;
    for (size_t i = 0; i < t.n; i++)
        if (t.v[i].macro && !strcmp(t.v[i].macro, macro)) frames = t.v[i].frames;
    frame_data_timers_free(&t);
    return frames;
}

static bool em_by_key_points_into_the_moves(App *app)
{
    bool ok = app->editor_moves.n > 0;
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        SgEditorMove sg;
        editor_data_sg_move(&app->editor_moves.v[i], &sg);
        char *k = state_groups_editor_key(&sg);
        state_groups_editor_move_free(&sg);
        SmapVal v;
        if (!smap_get(&app->em_by_key, k, &v)) ok = false;
        else {
            const EdMove *m = v.p;
            if (m < app->editor_moves.v || m >= app->editor_moves.v + app->editor_moves.n) ok = false;
        }
        free(k);
    }
    return ok;
}

static const char *const C_CODE_MSG =
    "Changes were written to src/*.c (bounce rules or whiff meter). Rebuild mvc2dc.exe now so the PC port uses them?";

/* ---- the panels ---- */

/* the Tk variable of the Assists workspace's timer spinbox of macro ("" when it has none) */
static const char *timer_var(App *app, const char *macro)
{
    SmapVal v;
    return smap_get(&app->timer_vars, macro, &v) ? v.p : "";
}

/* the Character workspace's field ident ("" when it has none) */
static const char *char_field_var(App *app, const char *ident)
{
    SmapVal v;
    return smap_get(&app->char_fields, ident, &v) ? ((const AppCharField *)v.p)->var : "";
}

/* test_char_workspace.py's _type: the field shows text, then Enter commits it */
static void type_char_field(App *app, const char *ident, const char *text)
{
    SmapVal v;
    bool found = smap_get(&app->char_fields, ident, &v);
    CHECK(found);
    if (!found) return;
    AppCharField *f = v.p;
    tkc_var_set(app->tk, f->var, text);
    app_field_commit(f->field, "enter"); /* a staged edit rebuilds the panel, which may free f */
    tkc_update(app->tk);
}

/* Saved source edits still require rebuilding, but are no longer unsaved. */
static void check_sb_dirty(App *app)
{
    const char *sb = tkc_var_get(app->tk, app->var_sb_dirty);
    const char *paren = strstr(sb, " (");
    char *head = paren ? util_xstrndup(sb, (size_t)(paren - sb)) : util_xstrdup(sb);
    CHECK_STR_EQ(head, app->dirty_src_c ? "Unsaved: 1" :
                 app->source_generation != app->built_generation ? "Saved sources need rebuild" : "No unsaved changes");
    free(head);
}

/* the Movelist table's rows whose name (ML_COLUMNS[0]) is name */
static int table_rows_named(App *app, const char *name)
{
    Tkc *tk = app->tk;
    const char *view = movelist_table_view(app->ml_table);
    TKC(tk, view, "children", "");
    StrList secs = tkc_result_list(tk);
    int n = 0;
    for (size_t i = 0; i < secs.n; i++) {
        const MlRow *r = movelist_table_row(app->ml_table, secs.v[i]);
        if (r) {
            n += r->values[0] && !strcmp(r->values[0], name);
            continue;
        }
        TKC(tk, view, "children", secs.v[i]);
        StrList kids = tkc_result_list(tk);
        for (size_t j = 0; j < kids.n; j++) {
            r = movelist_table_row(app->ml_table, kids.v[j]);
            n += r && r->values[0] && !strcmp(r->values[0], name);
        }
        strlist_free(&kids);
    }
    strlist_free(&secs);
    return n;
}

/* ---- the staged source ops ---- */

static char *prop_file(const char *ident, int char_id);

/* the replay fails at the second op; neither staged operation reaches the real files. Its own test, run first with
 * test_26, so that the shared editor loads pl07 once. */
static void test_save_failure_the_replay_fails_at_the_second_op(void)
{
    App *app = open_app(0x07);
    CHECK(app != NULL);
    if (!app) return;
    char *walk07 = prop_file("walk_fwd", 0x07);
    int64_t old = timer_frames(app->src_stage, NULL, 0x07, "pl07_sp_charge");
    CHECK(stage_op(app, prop_op("walk_fwd", 1100)));
    SrcOp timer = SRC_OP("timer", "pl07_sp_charge");
    timer.has_value = true;
    timer.value = CHAR_PROPS_INT(old + 30);
    CHECK(stage_op(app, timer));
    StrList timer_files = {0};
    frame_data_timer_source_files(0x07, &timer_files);
    CHECK(timer_files.n > 0);
    if (timer_files.n) {
        char *rel = fmt("src/%s", timer_files.v[0]);
        break_on_clock = in_root(rel);
        free(rel);
    }
    strlist_free(&timer_files);
    CHECK_INT_EQ(save_caught(app), 0);
    if (died[0]) fprintf(stderr, "test_app_save: replay died: %s\n", died);
    free(break_on_clock);
    break_on_clock = NULL;
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_ERROR);
    CHECK_STR_EQ(msgs.title[0], "Save failed");
    CHECK(util_endswith(msgs.msg[0], "Your edits remain unsaved."));
    CHECK_INT_EQ(app->src_stage->ops.n, 2);
    char *a = in_repo(walk07), *b = in_root(walk07);
    int na = 0, nb = 0;
    CHECK_INT_EQ(changed_lines(a, b, &na, &nb), 0);
    free(a);
    free(b);
    free(walk07);
    CHECK(!util_startswith(status(app), "Saved C"));
    app->dirty_src_c = false;
    end_app(app, true);
}

/* test_editor.py MoveEditorVerificationTests.test_26_app_writes_staged_ops_and_timer_spinbox_stages: the timer op is
 * staged through the Assists workspace's spinbox, and Save is the whole Save on the scratch root instead of
 * _write_src_stage alone; after it the spinbox and the status bar show the saved state */
static void test_26_app_writes_staged_ops_and_timer_spinbox_stages(void)
{
    App *app = open_app(0x07);
    CHECK(app != NULL);
    if (!app) return;
    int64_t old = timer_frames(app->src_stage, NULL, 0x07, "pl07_sp_charge");
    CHECK(old >= 0);
    StrList files = src_stage_stage_files(0x07);
    uint64_t before = scratch_hash(&files);
    int64_t shown = -1;
    CHECK(util_py_int(tkc_var_get(app->tk, timer_var(app, "pl07_sp_charge")), 10, &shown));
    CHECK_INT_EQ(shown, old);
    tkc_var_set_int(app->tk, timer_var(app, "pl07_sp_charge"), old + 30);
    app_timer_changed(app, "pl07_sp_charge");
    CHECK(app->dirty_src_c);
    CHECK_INT_EQ(timer_frames(app->src_stage, NULL, 0x07, "pl07_sp_charge"), old + 30);
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    if (app->src_stage->ops.n) CHECK_STR_EQ(app->src_stage->ops.v[0].op.kind, "timer");
    CHECK(scratch_hash(&files) == before); /* staged: nothing written yet */
    /* another text, not committed: after Save the spinbox must show the saved value again, rebuilt from the files */
    tkc_var_set_int(app->tk, timer_var(app, "pl07_sp_charge"), old + 7);

    /* a move picked before Save is picked again by (category, move_id, input) in the new moves */
    CHECK(app->editor_moves.n > 0);
    char *cat = NULL, *id = NULL, *input = NULL;
    if (app->editor_moves.n) {
        const EdMove *m = &app->editor_moves.v[app->editor_moves.n / 2];
        app_pick_editor_move(app, m);
        cat = util_xstrdup(m->category ? m->category : "");
        id = util_xstrdup(m->move_id ? m->move_id : "");
        input = util_xstrdup(m->input ? m->input : "");
    }
    CHECK_INT_EQ(save_caught(app), 1);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CHECK_INT_EQ(timer_frames(NULL, root, 0x07, "pl07_sp_charge"), old + 30);
    CHECK(scratch_hash(&files) != before);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_YESNO);
    CHECK_STR_EQ(msgs.title[0], "C Code Edited");
    CHECK_STR_EQ(msgs.msg[0], C_CODE_MSG);
    CHECK(!app->dirty_src_c);
    CHECK(app->source_generation != app->built_generation);
    CHECK(util_startswith(status(app), "Saved C sources and backup ("));
    CHECK(util_endswith(status(app), "); DAT not installed. Click 'Rebuild EXE' to compile src/*.c edits."));
    shown = -1;
    CHECK(util_py_int(tkc_var_get(app->tk, timer_var(app, "pl07_sp_charge")), 10, &shown));
    CHECK_INT_EQ(shown, old + 30); /* the spinbox, rebuilt from the saved files */
    check_sb_dirty(app);
    const EdMove *cur = app->current_editor_move;
    CHECK(cur != NULL);
    if (cur && cat) {
        CHECK(cur >= app->editor_moves.v && cur < app->editor_moves.v + app->editor_moves.n);
        CHECK_STR_EQ(cur->category ? cur->category : "", cat);
        CHECK_STR_EQ(cur->move_id ? cur->move_id : "", id);
        CHECK_STR_EQ(cur->input ? cur->input : "", input);
    }
    CHECK(em_by_key_points_into_the_moves(app));
    free(cat);
    free(id);
    free(input);
    strlist_free(&files);
    app_stop_play(app);
    app->dirty_src_c = false;
    end_app(app, false);
}

/* A staged shot speed (the scratch root's shl00_00.c is a small file of one literal, SHOT_FILE): Save writes the new
 * literal into that file through the stage, lists it among its destinations, marks the rebuild as needed and names
 * the file in its question about edited C code. */
static void test_save_writes_a_staged_shot_speed(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    char *key = src_stage_shot_key("shl00_00", "shl00_00_quill", 0, 0);
    SrcOp op = SRC_OP("shot", key);
    op.macro = "Hadouken (LP)";
    op.has_value = true;
    op.value = CHAR_PROPS_FLOAT(4.0);
    op.has_old = true;
    op.old = 3.0;
    CHECK(app_stage_op(app, &op));
    free(key);
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    StrList targets = app_save_targets(app, root);
    char *shot = in_root("src/shl00_00.c");
    bool listed = false;
    for (size_t i = 0; i < targets.n; i++) listed = listed || app_same_path(targets.v[i], shot);
    CHECK(listed);
    strlist_free(&targets);
    msgs_reset();
    CHECK_INT_EQ(save_caught(app), 1);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    char *text = read_all(shot);
    CHECK(text && strstr(text, "\tew->spd.x = 4.0f ;\r\n"));
    free(text);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "C Code Edited");
    CHECK(strstr(msgs.msg[0], "; the speed of a shot in src") && strstr(msgs.msg[0], "shl00_00.c). Rebuild"));
    CHECK(app->source_generation != app->built_generation); /* the rebuild is needed */
    free(shot);
    app->dirty_src_c = false;
    end_app(app, false);
}

/* test_char_workspace.py CharacterWorkspaceTests.test_save_writes_the_right_line_of_a_scratch_copy: the two properties
 * are typed into the Character workspace's fields; after Save the field and the status bar show the saved state */
static void test_save_writes_the_right_line_of_a_scratch_copy(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    type_char_field(app, "walk_fwd", "1100");
    type_char_field(app, "size_top", "100");
    CHECK_INT_EQ(app->src_stage->ops.n, 2);
    tkc_var_set(app->tk, char_field_var(app, "walk_fwd"), "1234"); /* not committed: Save must show the saved 1100 */
    CHECK_INT_EQ(save_caught(app), 1);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CHECK_STR_EQ(tkc_var_get(app->tk, char_field_var(app, "walk_fwd")), "1100");
    check_sb_dirty(app);
    CharProps cp = {0};
    SrcPatchErr e = {0};
    CHECK(char_props_read_character(root, 0x00, &cp, &e));
    src_patch_err_free(&e);
    const CharProp *walk = char_props_get(&cp, "walk_fwd"), *size = char_props_get(&cp, "size_top");
    CHECK(walk && walk->value == 1100);
    CHECK(size && size->value == 100);
    char_props_free(&cp);
    int changed = 0;
    static const char *const rels[2] = {"src/chrmove.c", "src/chrdef.c"};
    for (int i = 0; i < 2; i++) {
        char *a = in_repo(rels[i]), *b = in_root(rels[i]);
        int na = 0, nb = 0;
        changed += changed_lines(a, b, &na, &nb);
        CHECK_INT_EQ(na, nb);
        free(a);
        free(b);
    }
    CHECK_INT_EQ(changed, 2); /* one number in each table, no other line */
    app->dirty_src_c = false;
    end_app(app, false);
}

static char *prop_file(const char *ident, int char_id);

static int64_t staged_walk(App *app)
{
    CharProps props = {0};
    SrcPatchErr e = {0};
    bool ok = src_stage_properties(app->src_stage, &props, &e);
    CHECK(ok);
    const CharProp *p = ok ? char_props_get(&props, "walk_fwd") : NULL;
    CHECK(p != NULL);
    int64_t value = p ? p->value : -1;
    char_props_free(&props);
    src_patch_err_free(&e);
    return value;
}

/* History crosses the Save boundary: old source bytes must be replayed onto
 * the saved disk baseline, while undo/redo itself never publishes them. */
static void test_undo_redo_after_save(void)
{
    App *app = open_app(0x00);
    if (!app) return;
    int64_t before = staged_walk(app), changed = before == 1100 ? 1101 : 1100;
    char *value = fmt("%lld", (long long)changed);
    type_char_field(app, "walk_fwd", value);
    free(value);
    CHECK_INT_EQ(staged_walk(app), changed);
    CHECK(app->dirty_src_c);
    CHECK(app->undo_stack.n > 0);
    CHECK_INT_EQ(save_caught(app), 1);
    CHECK(!app->dirty_src_c);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CHECK_INT_EQ(staged_walk(app), changed);
    char *rel = prop_file("walk_fwd", 0x00), *file = in_root(rel);
    char saved_hash[65], actual[65];
    CHECK(sha256_file(file, saved_hash, NULL));
    uint64_t gen = app->source_generation;
    app_undo(app);
    CHECK_INT_EQ(staged_walk(app), before);
    CHECK(app->dirty_src_c);
    CHECK(app->src_stage->ops.n > 0);
    CHECK_INT_EQ(app->source_generation, gen);
    CHECK(sha256_file(file, actual, NULL));
    CHECK_STR_EQ(actual, saved_hash);
    app_redo(app);
    CHECK_INT_EQ(staged_walk(app), changed);
    CHECK(!app->dirty_src_c);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CHECK(sha256_file(file, actual, NULL));
    CHECK_STR_EQ(actual, saved_hash);
    free(rel); free(file);
    end_app(app, false);

    app = open_app(0x00);
    if (!app) return;
    CHECK(app_test_pick_state(app, 7, 0));
    HitData *hd = app_current_hit_data(app);
    CHECK(hd != NULL && !app->no_active_hit_data);
    if (hd && !app->no_active_hit_data) {
        before = hd->damage;
        changed = before == 255 ? 254 : before + 1;
        tkc_var_set_int(app->tk, app->var_hd_damage, changed);
        CHECK(app_on_hit_data_changed(app));
        CHECK_INT_EQ(app_current_hit_data(app)->damage, changed);
        CHECK(app->dirty_data);
        CHECK_INT_EQ(save_caught(app), 1);
        CHECK(!app->dirty_data);
        file = in_root("data/hit_dt00.c");
        CHECK(sha256_file(file, saved_hash, NULL));
        app_undo(app);
        hd = app_current_hit_data(app);
        CHECK(hd && hd->damage == before);
        CHECK(app->dirty_data);
        CHECK(sha256_file(file, actual, NULL));
        CHECK_STR_EQ(actual, saved_hash);
        app_redo(app);
        hd = app_current_hit_data(app);
        CHECK(hd && hd->damage == changed);
        CHECK(!app->dirty_data);
        CHECK(sha256_file(file, actual, NULL));
        CHECK_STR_EQ(actual, saved_hash);
        free(file);
    }
    end_app(app, false);
}

/* ---- the movelist page overrides ---- */

/* test_editor.py MoveEditorVerificationTests.test_32_movelist_page_panel_edits_undo_and_save, its Save part: the name
 * is edited in the Movelist workspace's panel (the in-memory part is test_app_movelist's), the writers are the real
 * ones on the scratch root instead of mocks; after Save the panel, the table and the status bar show the saved state */
static void test_32_movelist_page_panel_edits_undo_and_save(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    char *ov = in_root("tools/move_editor/move_overrides/char_00.json");
    char *before = read_all(ov);
    CHECK(before != NULL);
    CHECK(!app_overrides_dirty(app));
    const EdMove *hadou = NULL;
    for (size_t i = 0; i < app->editor_moves.n && !hadou; i++) {
        const EdMove *m = &app->editor_moves.v[i];
        if (!strcmp(m->category, "Specials") && !strcmp(m->catalog_key, "sp_hadou") && !strcmp(m->vkey, "LP"))
            hadou = m;
    }
    CHECK(hadou != NULL);
    if (!hadou) {
        free(ov);
        free(before);
        end_app(app, true);
        return;
    }
    app_pick_editor_move(app, hadou);
    SmapVal nv;
    const char *name_var = smap_get(&app->ov_vars, "name", &nv) ? nv.p : "";
    CHECK_STR_EQ(tkc_var_get(app->tk, name_var), "Hadouken");
    int hadouken_rows = table_rows_named(app, "Hadouken");
    CHECK(hadouken_rows > 0);
    tkc_var_set(app->tk, name_var, "Fireball");
    app_override_field_edited(app, "name");
    CHECK(app_overrides_dirty(app));

    CHECK_INT_EQ(save_caught(app), 1);
    char *files = snapshot_files(app);
    CHECK(strstr(files, "tools/move_editor/move_overrides/char_00.json") != NULL);
    free(files);
    CHECK(!app_overrides_dirty(app));
    CHECK(app->overrides_saved != app->overrides); /* a deep copy */
    CHECK_STR_EQ(tkc_var_get(app->tk, name_var), "Fireball"); /* the panel */
    CHECK_INT_EQ(table_rows_named(app, "Fireball"), hadouken_rows); /* the table */
    CHECK_INT_EQ(table_rows_named(app, "Hadouken"), 0);
    check_sb_dirty(app); /* "No unsaved changes": an override Save leaves no source edit */
    char *raw = read_all(ov);
    char *text = raw ? util_replace(raw, "\r\n", "\n") : NULL;
    char *err = NULL;
    PyJson *saved = text ? pyjson_loads(text, strlen(text), &err) : NULL;
    free(err);
    CHECK(saved && pyjson_equal(saved, app->overrides));
    const PyJson *sm = saved ? pyjson_obj_get(saved, "moves") : NULL;
    const PyJson *sh = sm ? pyjson_obj_get(sm, "sp_hadou") : NULL;
    const PyJson *nm = sh ? pyjson_obj_get(sh, "name") : NULL;
    CHECK(nm && !strcmp(pyjson_get_str(nm), "Fireball"));
    char *dump = saved ? move_catalog_dump_overrides(saved) : NULL;
    CHECK(dump && text && !strcmp(text, dump));
    free(dump);
    pyjson_free(saved);

    /* nothing changed since: the file and the backup list are left alone */
    CHECK_INT_EQ(save_caught(app), 1);
    files = snapshot_files(app);
    CHECK(strstr(files, "char_00.json") == NULL);
    free(files);
    char *again = read_all(ov);
    CHECK(again && raw && !strcmp(again, raw));
    CHECK(raw && before && strcmp(raw, before) != 0); /* the hand-made layout was rewritten once, on the change */
    free(again);
    free(raw);
    free(text);
    free(before);
    free(ov);
    end_app(app, false);
}

/* test_editor.py MoveEditorVerificationTests.test_33_unsaved_override_edits_count_as_unsaved, and the close's list */
static void test_33_unsaved_override_edits_count_as_unsaved(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    PyJson *traits = pyjson_new_array();
    pyjson_arr_append(traits, pyjson_new_cstr("Changed in memory"));
    pyjson_obj_set(app->overrides, "traits", traits);
    app_load_char(app, 0x01, true);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Unsaved Changes");
    CHECK_INT_EQ(app->char_id, 0x00); /* declined: still on the first character */
    msgs_reset();
    app_on_close(app); /* Cancel */
    CHECK_INT_EQ(msgs.count, 1);
    app_test_check_prompt(msgs.msg[0], "Save changes before closing?\n\nUnsaved: movelist page.");
    CHECK(root_alive(app->tk));
    pyjson_free(app->overrides);
    app->overrides = pyjson_copy(app->overrides_saved);
    end_app(app, true);
}

/* ---- the measurement after Save ---- */

/* test_editor.py MoveEditorVerificationTests.test_29_update_on_save_measures_only_when_checked_and_rebuilt: through
 * Save (_measure_after_save is static), with the fake measurer */
static void test_29_update_on_save_measures_only_when_checked_and_rebuilt(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    CHECK(!tkc_var_get_bool(app->tk, app->var_update_ml));
    CHECK_INT_EQ(save_caught(app), 1);
    CHECK(wait_workers(5000));
    CHECK_INT_EQ(fake.calls, 0);
    char *snap = status_snapshot(app);
    char *want = fmt("Saved C sources, patched PL00_DAT.BIN, and kept backup '%s'.", snap ? snap : "?");
    CHECK_STR_EQ(status(app), want);
    free(want);
    free(snap);

    tkc_var_set(app->tk, app->var_update_ml, "1");
    char *dat = in_root("ports/build-dist/disc/PL00_DAT.BIN");
    char *kept = fmt("%s.kept", dat);
    CHECK(MoveFileA(dat, kept)); /* no PL00_DAT.BIN installed: nothing measured */
    app_capture_baseline(app); /* fixture models loading without the installed DAT */
    CHECK_INT_EQ(save_caught(app), 1);
    CHECK(wait_workers(5000));
    CHECK_INT_EQ(fake.calls, 0);
    CHECK(MoveFileA(kept, dat));
    app_capture_baseline(app); /* fixture models loading after a port install */

    app->source_generation++;
    CHECK_INT_EQ(save_caught(app), 1);
    CHECK(wait_workers(5000));
    CHECK_INT_EQ(fake.calls, 0);
    snap = status_snapshot(app);
    want = fmt("Saved C sources, patched PL00_DAT.BIN, and kept backup '%s'. Movelist not updated: the EXE needs a "
               "rebuild first; Save, Rebuild & Measure (Build menu) does both.",
               snap ? snap : "?");
    CHECK_STR_EQ(status(app), want);
    free(want);
    free(snap);

    app->built_generation = app->source_generation;
    msgs_reset();
    CHECK_INT_EQ(save_caught(app), 1);
    CHECK(wait_workers(20000));
    CHECK_INT_EQ(fake.calls, 1);
    CHECK(spin_until(app, not_measuring, 20000));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Measure & Update Movelist");
    free(dat);
    free(kept);
    end_app(app, false);
}

/* ---- switching and reloading ---- */

/* test_char_workspace.py CharacterWorkspaceTests.test_switching_character_asks_first_when_a_property_is_staged: the
 * switch is app_nav's yes/no (ruling 7), and Yes discards without a Save */
static void test_switching_character_asks_first_when_a_property_is_staged(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    CHECK(stage_op(app, prop_op("walk_fwd", 1100)));
    app_load_char(app, 0x01, true);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_YESNO);
    CHECK_INT_EQ(app->char_id, 0x00);
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    msgs.yesno = TKC_MSG_YES;
    app_load_char(app, 0x01, true);
    tkc_update(app->tk);
    CHECK_INT_EQ(msgs.count, 2);
    CHECK_INT_EQ(app->char_id, 0x01);
    CHECK(app->src_stage && app->src_stage->ops.n == 0);
    CHECK_INT_EQ(count_snapshots(), 0); /* discarded, not saved */
    CharProps real = {0}, staged = {0};
    SrcPatchErr e = {0};
    CHECK(char_props_read_character(test_root(), 0x01, &real, &e));
    src_patch_err_free(&e);
    CHECK(app->src_stage && src_stage_properties(app->src_stage, &staged, &e));
    src_patch_err_free(&e);
    const CharProp *a = char_props_get(&real, "walk_fwd"), *b = char_props_get(&staged, "walk_fwd");
    CHECK(a && b && a->value == b->value);
    char_props_free(&real);
    char_props_free(&staged);
    end_app(app, false);
}

/* The character box with unsaved edits, as the user picks another character: app_nav's yes / no "Unsaved Changes"
 * (app.py:2288-2293; the Python asks only that, with no Cancel and no Save). No, and a Cancel (what the hook can
 * answer; the C takes anything but Yes as No), keep the character and put the box back. Yes discards and switches, also while a
 * measurement runs: it saves nothing, so Save's "measurement running" refusal never shows. */
static void test_the_character_box_with_unsaved_edits_asks_yes_no_or_cancel(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    char *ryu = app_char_label(0x00), *zangief = app_char_label(0x01);
    app->dirty_data = true;
    static const TkcMsgResult answers[2] = {TKC_MSG_NO, TKC_MSG_CANCEL};
    for (int i = 0; i < 2; i++) {
        msgs.yesno = answers[i];
        tkc_var_set(tk, app->var_char, zangief);
        TKC(tk, "event", "generate", app->cb_char, "<<ComboboxSelected>>");
        CHECK_INT_EQ(msgs.count, i + 1);
        CHECK(msgs.kind[i] == TKC_MSG_YESNO);
        CHECK_STR_EQ(msgs.title[i], "Unsaved Changes");
        app_test_check_prompt(msgs.msg[i], "You have unsaved changes. Discard and switch character?");
        CHECK_INT_EQ(app->char_id, 0x00);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_char), ryu); /* the box is put back */
        CHECK(app->dirty_data);
    }
    start_blocked_measure(app);
    msgs.yesno = TKC_MSG_YES;
    tkc_var_set(tk, app->var_char, zangief);
    TKC(tk, "event", "generate", app->cb_char, "<<ComboboxSelected>>");
    CHECK_INT_EQ(msgs.count, 3); /* the question only: no Save, so no refusal */
    CHECK_INT_EQ(app->char_id, 0x01);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), zangief);
    CHECK(!app->dirty_data);
    CHECK_INT_EQ(count_snapshots(), 0);
    CHECK(app_measure_running(app)); /* the measurement of pl00 goes on */
    finish_measure(app);
    CHECK_INT_EQ(msgs.count, 4);
    CHECK_STR_EQ(msgs.title[3], "Measure & Update Movelist");
    CHECK(util_startswith(status(app), "pl00 movelist "));
    free(ryu);
    free(zangief);
    end_app(app, false);
}

/* the Build menu's check button whose variable is var (its menu and index), or false */
static bool menu_check_of(App *app, const char *menu, const char *var, char **out_menu, int *out_index)
{
    Tkc *tk = app->tk;
    TKC(tk, menu, "index", "end");
    int64_t last = -1;
    if (!strcmp(tkc_result(tk), "none") || !tkc_result_int(tk, &last)) return false;
    for (int64_t i = 0; i <= last; i++) {
        char idx[24];
        snprintf(idx, sizeof idx, "%lld", (long long)i);
        TKC(tk, menu, "type", idx);
        if (!strcmp(tkc_result(tk), "cascade")) {
            TKC(tk, menu, "entrycget", idx, "-menu");
            char *sub = util_xstrdup(tkc_result(tk));
            bool found = menu_check_of(app, sub, var, out_menu, out_index);
            free(sub);
            if (found) return true;
        } else if (!strcmp(tkc_result(tk), "checkbutton")) {
            TKC(tk, menu, "entrycget", idx, "-variable");
            if (!strcmp(tkc_result(tk), var)) {
                *out_menu = util_xstrdup(menu);
                *out_index = (int)i;
                return true;
            }
        }
    }
    return false;
}

/* ---- Save, Rebuild & Measure ---- */

static bool chain_idle(App *app)
{
    return !app_chain_running(app);
}

/* the cmake of a rebuild that fails: --build prints a line and exits 2 */
static char *failing_cmake(void)
{
    char *path = fmt("%s\\fake_cmake_fail.cmd", root);
    put_file(path, "@echo off\r\nif \"%~1\"==\"--install\" exit /b 0\r\necho the build broke\r\nexit /b 2\r\n");
    return path;
}

/* "Save, Rebuild & Measure pl00 <what>: <rest>" */
static char *chain_line(App *app, const char *rest)
{
    return fmt("Save, Rebuild & Measure pl00 %s: %s", app->measure_what ? app->measure_what : "?", rest);
}

/* Save, Rebuild & Measure on the scratch root, with the fake cmake and the fake measurer: a data edit is saved and
 * measured with no rebuild; a staged source operation runs all three steps; a failing rebuild stops the chain with one
 * error report and no measurement; Cancel during the rebuild cancels the rest; and Measure's unsaved warning answered
 * Yes runs the chain. No box opens in any of them but the warning itself. */
static void test_save_rebuild_and_measure_runs_the_steps_in_order(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    const EdMove *lp = NULL;
    for (size_t i = 0; i < app->editor_moves.n && !lp; i++)
        if (app->editor_moves.v[i].move_id && !strcmp(app->editor_moves.v[i].move_id, "sp_hadou:LP"))
            lp = &app->editor_moves.v[i];
    CHECK(lp != NULL);
    if (app->workspaces && app->ws_move) TKC(app->tk, app->workspaces, "select", app->ws_move);
    if (lp) app_pick_editor_move(app, lp);
    do_release(); /* the fake cmake runs through */

    /* 1. a data edit: saved and measured, no rebuild */
    app->dirty_data = true;
    app_save_rebuild_measure(app);
    CHECK(app_chain_running(app));
    CHECK(spin_until(app, chain_idle, 30000));
    CHECK(wait_workers(30000));
    CHECK_INT_EQ(msgs.count, 0);
    CHECK_INT_EQ(fake.calls, 1);
    CHECK(!app->dirty_data);
    CHECK_INT_EQ(count_snapshots(), 1);
    CHECK(app->measure_what && strcmp(app->measure_what, "whole character") != 0);
    char *want = chain_line(app, "saved, measured in 0:00: ok.");
    CHECK_STR_EQ(status(app), want);
    free(want);

    /* 2. a staged source operation: the warning names it; the chain saves, rebuilds and measures */
    CHECK(stage_op(app, prop_op("walk_fwd", 1100)));
    msgs.ync = TKC_MSG_CANCEL;
    app_measure_movelist(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(util_startswith(msgs.msg[0], "Unsaved: character properties.\n\n"));
    CHECK(strstr(msgs.msg[0], "the source edits also need Rebuild EXE") != NULL);
    CHECK(!app_measure_running(app));
    msgs_reset();
    fake.calls = 0;
    app_save_rebuild_measure(app);
    CHECK(spin_until(app, chain_idle, 30000));
    CHECK(wait_workers(30000));
    CHECK_INT_EQ(msgs.count, 0); /* not Save's "C Code Edited" question, nor the jobs' boxes */
    CHECK_INT_EQ(fake.calls, 1);
    CHECK(!app_rebuild_needed(app));
    want = chain_line(app, "saved, rebuilt in 0:00, measured in 0:00: ok.");
    CHECK_STR_EQ(status(app), want);
    free(want);

    /* 3. a failing rebuild: one error report, no measurement */
    char *broken = failing_cmake();
    app->rebuild_cmake = broken;
    CHECK(stage_op(app, prop_op("walk_fwd", 1200)));
    fake.calls = 0;
    app_save_rebuild_measure(app);
    CHECK(spin_until(app, chain_idle, 30000));
    CHECK(wait_workers(30000));
    CHECK_INT_EQ(msgs.count, 0);
    CHECK_INT_EQ(fake.calls, 0);
    CHECK(app_rebuild_needed(app));
    want = chain_line(app, "saved; rebuild failed: cmake --build failed");
    CHECK(util_startswith(status(app), want));
    if (!util_startswith(status(app), want)) printf("  status: %s\n", status(app));
    free(want);
    CHECK(!app_output_folded(app)); /* the error report opens the pane */
    fold_group_set_folded(app->output_fold, true, true);

    /* 4. Cancel during the rebuild (nothing unsaved, the EXE still needs it): the rest is cancelled */
    app->rebuild_cmake = cmake_path;
    DeleteFileA(release);
    app_save_rebuild_measure(app);
    CHECK(app_rebuild_running(app));
    app_test_pump(app->tk, 500); /* the fake cmake's helper runs and waits */
    app_jobs_cancel(app);
    CHECK(spin_until(app, chain_idle, 30000));
    CHECK(wait_workers(30000));
    CHECK_INT_EQ(msgs.count, 0);
    CHECK_INT_EQ(fake.calls, 0);
    want = chain_line(app, "rebuild cancelled.");
    CHECK_STR_EQ(status(app), want);
    free(want);
    CHECK(app_rebuild_needed(app));
    CHECK(!app_mutation_busy(app));

    /* 5. Measure's warning, Yes: the chain */
    do_release();
    app->dirty_data = true;
    msgs.ync = TKC_MSG_YES;
    app_measure_movelist(app);
    CHECK(spin_until(app, chain_idle, 30000));
    CHECK(wait_workers(30000));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_YESNOCANCEL);
    CHECK_INT_EQ(fake.calls, 1);
    want = chain_line(app, "saved, rebuilt in 0:00, measured in 0:00: ok.");
    CHECK_STR_EQ(status(app), want);
    free(want);
    app->rebuild_cmake = cmake_path;
    free(broken);
    end_app(app, false);
}

/* The two "Update movelist (.ml) on Save" boxes are the variable Save reads (_measure_after_save, app.py:5078-5080):
 * ticked in the Movelist workspace, Save measures (the fake measurer runs once); unticked in the Build menu, Save
 * measures nothing */
static void test_the_update_on_save_boxes_are_what_save_reads(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    char *box = app_test_find_by_var(tk, app->ws_movelist, "TCheckbutton", app->var_update_ml);
    char *menu = NULL;
    int index = -1;
    bool in_menu = menu_check_of(app, app->menubar, app->var_update_ml, &menu, &index);
    CHECK(box != NULL);
    CHECK(in_menu);
    if (box && in_menu) {
        TKC(tk, box, "invoke");
        CHECK_STR_EQ(tkc_var_get(tk, app->var_update_ml), "1");
        CHECK_INT_EQ(save_caught(app), 1);
        CHECK(wait_workers(20000));
        CHECK_INT_EQ(fake.calls, 1);
        CHECK(spin_until(app, not_measuring, 20000));
        CHECK_INT_EQ(msgs.count, 1);
        CHECK_STR_EQ(msgs.title[0], "Measure & Update Movelist");

        char idx[16];
        snprintf(idx, sizeof idx, "%d", index);
        TKC(tk, menu, "invoke", idx);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_update_ml), "0");
        CHECK_INT_EQ(save_caught(app), 1);
        CHECK(wait_workers(5000));
        CHECK_INT_EQ(fake.calls, 1); /* no second measurement */
        CHECK_INT_EQ(msgs.count, 1);
    }
    free(box);
    free(menu);
    end_app(app, false);
}

static const char *invoke_menu(App *app, const char *name)
{
    const char *menu = NULL;
    int index = 0;
    if (!app_menu_entry(app, name, &menu, &index)) return "no entry";
    char num[16];
    snprintf(num, sizeof num, "%d", index);
    return TKC_TRY(app->tk, menu, "invoke", num) ? "" : tkc_result(app->tk);
}

/* test_keyboard2.py FrameCommandKeyTests.test_ctrl_r_reloads_the_character, and the menu's Reload: nothing unsaved,
 * no question, a new load of the same character */
static void test_ctrl_r_reloads_the_character(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    const CharSourceData *before = app->char_data;
    CHECK(app_press_key(app, "Control-r", NULL, 0));
    CHECK_INT_EQ(msgs.count, 0);
    CHECK_INT_EQ(app->char_id, 0x00);
    CHECK(app->char_data != NULL && app->char_data != before);
    before = app->char_data;
    CHECK_STR_EQ(invoke_menu(app, "reload"), "");
    CHECK_INT_EQ(msgs.count, 0);
    CHECK(app->char_data != NULL && app->char_data != before);
    CHECK_INT_EQ(count_snapshots(), 0);
    end_app(app, true);
}

/* test_keyboard2.py FrameCommandKeyTests.test_ctrl_r_asks_before_it_throws_edits_away: No keeps the edits, Yes reloads
 * without a Save */
static void test_ctrl_r_asks_before_it_throws_edits_away(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    app->dirty_data = true;
    const CharSourceData *before = app->char_data;
    CHECK(app_press_key(app, "Control-r", NULL, 0));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_YESNO);
    CHECK_STR_EQ(msgs.title[0], "Unsaved Changes");
    app_test_check_prompt(msgs.msg[0], "You have unsaved changes. Discard and switch character?");
    CHECK(app->dirty_data); /* the edits are kept when the user says no */
    CHECK(app->char_data == before);
    msgs.yesno = TKC_MSG_YES;
    CHECK_STR_EQ(invoke_menu(app, "reload"), "");
    CHECK_INT_EQ(msgs.count, 2);
    CHECK(!app->dirty_data);
    CHECK(app->char_data != before);
    CHECK_INT_EQ(count_snapshots(), 0);
    end_app(app, true);
}

/* ---- closing: test_keyboard2.py CloseTests ---- */

static void set_state_path(App *app)
{
    if (app == app_test_shared_state()->app && !state_path_aside) {
        aside_state_path = app->state_path; /* end_app gives the editor its own state file back */
        state_path_aside = true;
    } else {
        free(app->state_path);
    }
    app->state_path = fmt("%s\\state.json", root);
    DeleteFileA(app->state_path);
}

/* test_close_with_nothing_unsaved_does_not_ask. Private editor: Close destroys the window. */
static void test_close_with_nothing_unsaved_does_not_ask(void)
{
    int errors = 0;
    App *app = open_private(&errors, 0x00);
    CHECK(app != NULL);
    if (!app) return;
    set_state_path(app);
    app_on_close(app);
    CHECK_INT_EQ(msgs.count, 0);
    CHECK(!root_alive(app->tk));
    CHECK_INT_EQ(count_snapshots(), 0);
    CHECK(util_file_exists(app->state_path)); /* the state is remembered on close */
    app_test_close(app, &errors);
}

/* test_cancel_keeps_the_editor_open_and_changes_nothing */
static void test_cancel_keeps_the_editor_open_and_changes_nothing(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    set_state_path(app);
    app->dirty_data = true;
    app->bounce_dirty = true;
    app_on_close(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_YESNOCANCEL);
    CHECK_STR_EQ(msgs.title[0], "Unsaved Changes");
    app_test_check_prompt(msgs.msg[0], "Save changes before closing?\n\nUnsaved: character data, bounces.");
    CHECK(root_alive(app->tk));
    CHECK_INT_EQ(count_snapshots(), 0);
    CHECK(!util_file_exists(app->state_path));
    CHECK(app->dirty_data && app->bounce_dirty);
    app->dirty_data = app->bounce_dirty = false;
    end_app(app, true);
}

typedef struct {
    int snapshots;    /* at the destroy */
    bool state_saved; /* at the destroy */
    int destroys;
    const char *state_path;
} DestroySeen;

static void on_root_destroyed(void *ctx)
{
    DestroySeen *d = ctx;
    d->snapshots = count_snapshots();
    d->state_saved = util_file_exists(d->state_path);
    d->destroys++;
}

/* test_yes_saves_then_closes: Save, then the state, then the destroy. Private editor: Close destroys the window. */
static void test_yes_saves_then_closes(void)
{
    int errors = 0;
    App *app = open_private(&errors, 0x00);
    CHECK(app != NULL);
    if (!app) return;
    set_state_path(app);
    app->dirty_data = true;
    msgs.ync = TKC_MSG_YES;
    DestroySeen seen = {-1, false, 0, app->state_path};
    tkc_on_destroy(app->tk, ".", on_root_destroyed, &seen);
    app_on_close(app);
    CHECK_INT_EQ(seen.destroys, 1);
    CHECK_INT_EQ(seen.snapshots, 1); /* saved before the destroy */
    CHECK(seen.state_saved);
    CHECK(!root_alive(app->tk));
    CHECK(!app->dirty_data);
    CHECK_INT_EQ(msgs.count, 1); /* the question; the save asks nothing more */
    app_test_close(app, &errors);
}

/* test_no_closes_without_saving. Private editor: Close destroys the window. */
static void test_no_closes_without_saving(void)
{
    int errors = 0;
    App *app = open_private(&errors, 0x00);
    CHECK(app != NULL);
    if (!app) return;
    set_state_path(app);
    app->dirty_data = true;
    msgs.ync = TKC_MSG_NO;
    app_on_close(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(!root_alive(app->tk));
    CHECK_INT_EQ(count_snapshots(), 0);
    CHECK(util_file_exists(app->state_path));
    app->dirty_data = false;
    app_test_close(app, &errors);
}

/* test_unsaved_source_edits_and_overrides_are_also_asked_about, with each area's word */
static void test_unsaved_source_edits_and_overrides_are_also_asked_about(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    app->cancel_dirty = true;
    app_on_close(app);
    CHECK_INT_EQ(msgs.count, 1);
    app_test_check_prompt(msgs.msg[0], "Save changes before closing?\n\nUnsaved: cancels.");
    CHECK(root_alive(app->tk));
    app->cancel_dirty = false;
    msgs_reset();
    app->dirty_src_c = true;
    app_on_close(app);
    app_test_check_prompt(msgs.msg[0], "Save changes before closing?\n\nUnsaved: source.");
    msgs_reset();
    CHECK(stage_op(app, prop_op("walk_fwd", 1100)));
    app->normal_whiff_dirty = true;
    app_on_close(app);
    app_test_check_prompt(msgs.msg[0], "Save changes before closing?\n\nUnsaved: character properties, gauge.");
    CHECK(root_alive(app->tk));
    app->dirty_src_c = app->normal_whiff_dirty = false;
    end_app(app, true);
}

/* test_a_running_measurement_or_rebuild_asks_first_and_no_keeps_the_editor: a real measurement and rebuild of the
 * fakes, blocked */
static void test_a_running_measurement_or_rebuild_asks_first_and_no_keeps_the_editor(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    start_blocked_measure(app);
    app_on_close(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_ERROR);
    CHECK_STR_EQ(msgs.title[0], "Measurement running");
    CHECK_STR_EQ(msgs.msg[0], "Wait for the measurement to finish before closing.");
    CHECK(root_alive(app->tk));
    finish_measure(app);
    msgs_reset();

    DeleteFileA(release);
    app_on_rebuild_exe(app);
    CHECK(app_rebuild_running(app));
    app_on_close(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_ERROR);
    CHECK_STR_EQ(msgs.title[0], "Rebuild running");
    CHECK_STR_EQ(msgs.msg[0], "Wait for the rebuild to finish before closing.");
    CHECK(root_alive(app->tk));
    do_release();
    CHECK(spin_until(app, not_rebuilding, 20000));
    CHECK(wait_workers(20000));
    CHECK(app->built_generation == app->source_generation);
    end_app(app, true);
}

/* test_the_close_button_and_quit_run_the_same_handler. Private editor: Quit destroys the window. */
static void test_the_close_button_and_quit_run_the_same_handler(void)
{
    int errors = 0;
    App *app = open_private(&errors, 0x00);
    CHECK(app != NULL);
    if (!app) return;
    TKC(app->tk, "wm", "protocol", ".", "WM_DELETE_WINDOW");
    CHECK(util_startswith(tkc_result(app->tk), "::mv::cmd"));
    app->dirty_data = true; /* the question shows which handler ran */
    invoke_menu(app, "quit");
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Unsaved Changes");
    TKC(app->tk, "wm", "protocol", ".", "WM_DELETE_WINDOW");
    char *cmd = util_xstrdup(tkc_result(app->tk));
    TKC(app->tk, cmd);
    free(cmd);
    CHECK_INT_EQ(msgs.count, 2);
    CHECK_STR_EQ(msgs.title[1], "Unsaved Changes");
    CHECK(root_alive(app->tk));
    app->dirty_data = false;
    invoke_menu(app, "quit");
    CHECK(!root_alive(app->tk));
    app_test_close(app, &errors);
}

/* ---- the write order and the failure boundaries ---- */

/* rel of a path under the real repo ("src/x.c"), or the path as it is */
static char *repo_rel(const char *path)
{
    const char *r = test_root();
    size_t n = strlen(r);
    if (_strnicmp(path, r, n) || (path[n] != '\\' && path[n] != '/')) {
        fprintf(stderr, "test_app_save: not under the repo: %s\n", path);
        CHECK(0);
        return NULL;
    }
    char *rel = util_xstrdup(path + n + 1);
    for (char *s = rel; *s; s++)
        if (*s == '\\') *s = '/';
    return rel;
}

/* Every flag dirty: the snapshot holds the files in the Python's order, before any write; then every flag is clear */
static void test_save_backs_up_then_writes_in_the_python_order(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    app->dirty_data = true;
    CHECK(app->atck_gauge_tbl.n > 0);
    if (app->atck_gauge_tbl.n) app->atck_gauge_tbl.v[0] += 1;
    app->normal_whiff_dirty = true;
    WhiffGaugeEntry we = {0};
    char *whiff_rel = NULL;
    CHECK(app->char_data->whiff_gauges.n > 0);
    if (app->char_data->whiff_gauges.n) {
        we = app->char_data->whiff_gauges.v[0];
        whiff_rel = repo_rel(we.file_path);
    }
    if (whiff_rel) {
        copy_in(whiff_rel);
        we.file_path = in_root(whiff_rel);
        AppEditedWhiff w = {util_xstrdup(we.file_path), we.line_no, &we, we.amount + 1};
        VEC_PUSH(&app->edited_whiffs, w);
    }
    app->bounce_dirty = true;
    app->cancel_dirty = true;
    PdsOptRule opt = {0, 0x12, 42, 6, util_xstrdup("save test")};
    VEC_PUSH(&app->pds_data.opts, opt);
    app->pds_dirty = true;
    RbeatRule rbeat = {0, 70, util_xstrdup("save test reverse beat")};
    VEC_PUSH(&app->rbeat_rules, rbeat);
    app->rbeat_dirty = true;
    ChainOffRule chain = {0, util_xstrdup("save test chains off")};
    VEC_PUSH(&app->chain_off_rules, chain);
    app->chain_dirty = true;
    NmlFromRule from = {0, 2, 1, 0, util_xstrdup("save test from")};
    VEC_PUSH(&app->from_rules, from);
    app->from_dirty = true;
    CHECK(stage_op(app, prop_op("walk_fwd", 1100)));
    PyJson *traits = pyjson_new_array();
    pyjson_arr_append(traits, pyjson_new_cstr("Saved in order"));
    pyjson_obj_set(app->overrides, "traits", traits);
    char *act = in_root("src/pl_act.c"), *dat = in_root("ports/build-dist/disc/PL00_DAT.BIN");
    uint64_t dat_time = mtime_of(dat);
    Sleep(20);

    CHECK_INT_EQ(save_caught(app), 1);
    char *files = snapshot_files(app);
    /* after the data files and the whiff file: each source file of the edited tables, in the order of the table of files
       (engine files, then row files), then the staged ones and the overrides */
    const char *order[6 + SRC_FILE_COUNT + 2] = {"ports/build-dist/disc/PL00_DAT.BIN", "data/char_00.c", "data/frame_box00.c",
                                                 "data/hit_00.c", "data/hit_dt00.c", whiff_rel ? whiff_rel : "data/hit_dt00.c"};
    size_t n_order = 6;
    for (int f = 0; f < SRC_FILE_COUNT; f++)
        if (app_areas_file_dirty(app, (SrcFileId)f)) order[n_order++] = src_files[f].slash;
    order[n_order++] = "src/chrmove.c";
    order[n_order++] = "tools/move_editor/move_overrides/char_00.json";
    StrList got = {0};
    for (const char *p = files; *p;) {
        const char *e = strchr(p, '|');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        char *item = util_xstrndup(p, n);
        strlist_push(&got, item);
        free(item);
        p += n + (e ? 1 : 0);
    }
    long last = -1;
    for (size_t i = 0; i < n_order; i++) {
        long found = -1;
        for (size_t j = 0; j < got.n && found < 0; j++)
            if (!strcmp(got.v[j], order[i])) found = (long)j;
        if (found <= last && !(i == 5 && found == last))
            fprintf(stderr, "test_app_save: %s is not in its place in %s\n", order[i], files);
        CHECK(found > last || (i == 5 && found == last)); /* the whiff file may be one listed before it */
        if (found > last) last = found;
    }
    strlist_free(&got);
    free(files);
    CHECK(!app->dirty_data && !app->normal_whiff_dirty && !app->bounce_dirty && !app->cancel_dirty);
    PdsData saved;
    c_data_parse_pds(root, &saved);
    CHECK(!app->pds_dirty && c_data_pds_equal(&saved, &app->pds_data));
    c_data_pds_free(&saved);
    /* the reverse beat, chain and From tables are on disk as the editor holds them, and their flags are clear */
    CHECK(!app->rbeat_dirty && !app->chain_dirty && !app->from_dirty);
    RbeatVec rb_back = {0};
    c_data_parse_rbeat_rules(root, &rb_back);
    CHECK(rb_back.n == app->rbeat_rules.n && rb_back.n > 0);
    for (size_t i = 0; i < rb_back.n && i < app->rbeat_rules.n; i++) {
        CHECK_INT_EQ(rb_back.v[i].pl_type, app->rbeat_rules.v[i].pl_type);
        CHECK_INT_EQ(rb_back.v[i].pct, app->rbeat_rules.v[i].pct);
        CHECK_STR_EQ(rb_back.v[i].comment, app->rbeat_rules.v[i].comment);
    }
    c_data_rbeat_rules_free(&rb_back);
    ChainOffVec co_back = {0};
    c_data_parse_chain_off_rules(root, &co_back);
    CHECK(co_back.n == app->chain_off_rules.n && co_back.n > 0);
    for (size_t i = 0; i < co_back.n && i < app->chain_off_rules.n; i++) {
        CHECK_INT_EQ(co_back.v[i].pl_type, app->chain_off_rules.v[i].pl_type);
        CHECK_STR_EQ(co_back.v[i].comment, app->chain_off_rules.v[i].comment);
    }
    c_data_chain_off_rules_free(&co_back);
    NmlFromVec fr_back = {0};
    c_data_parse_nml_from_rules(root, &fr_back);
    CHECK(fr_back.n == app->from_rules.n && fr_back.n > 0);
    for (size_t i = 0; i < fr_back.n && i < app->from_rules.n; i++) {
        CHECK_INT_EQ(fr_back.v[i].pl_type, app->from_rules.v[i].pl_type);
        CHECK_INT_EQ(fr_back.v[i].tgt, app->from_rules.v[i].tgt);
        CHECK_INT_EQ(fr_back.v[i].dirs, app->from_rules.v[i].dirs);
        CHECK_INT_EQ(fr_back.v[i].src, app->from_rules.v[i].src);
        CHECK_STR_EQ(fr_back.v[i].comment, app->from_rules.v[i].comment);
    }
    c_data_nml_from_rules_free(&fr_back);
    CHECK_INT_EQ(app->edited_whiffs.n, 0);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CHECK(!app_overrides_dirty(app));
    CHECK(!app->dirty_src_c);
    CHECK(app->source_generation != app->built_generation);
    CHECK(app->pl_archive != NULL);
    char *real_act = in_repo("src/pl_act.c");
    CHECK(!same_bytes(act, real_act)); /* the normal whiff table */
    free(real_act);
    if (whiff_rel) {
        char *a = in_repo(whiff_rel);
        CHECK(!same_bytes(a, we.file_path)); /* the special whiff */
        CHECK_INT_EQ(we.amount, app->char_data->whiff_gauges.v[0].amount + 1);
        free(a);
    }
    CHECK(mtime_of(dat) != dat_time); /* the DAT was replaced */
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "C Code Edited");

    /* Yes to the question: the rebuild (the fake cmake) */
    msgs_reset();
    msgs.yesno = TKC_MSG_YES;
    app->bounce_dirty = true;
    do_release();
    CHECK_INT_EQ(save_caught(app), 1);
    CHECK(app_rebuild_running(app));
    CHECK(spin_until(app, not_rebuilding, 20000));
    CHECK(wait_workers(20000));
    CHECK_INT_EQ(msgs.count, 2);
    CHECK_STR_EQ(msgs.title[1], "Build Complete");
    CHECK(!app->dirty_src_c);
    free(we.file_path);
    free(whiff_rel);
    free(act);
    free(dat);
    end_app(app, false);
}

/* the repo-relative file of a character property */
static char *prop_file(const char *ident, int char_id)
{
    CharProps cp = {0};
    SrcPatchErr e = {0};
    char *f = NULL;
    if (char_props_read_character(test_root(), char_id, &cp, &e)) {
        const CharProp *p = char_props_get(&cp, ident);
        if (p && p->file) f = util_xstrdup(p->file);
    }
    src_patch_err_free(&e);
    char_props_free(&cp);
    return f ? f : util_xstrdup("?");
}

static void test_save_failure_boundaries(void)
{
    /* no character: nothing, silently */
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    CharSourceData *loaded = app->char_data;
    app->char_data = NULL;
    CHECK_INT_EQ(save_caught(app), 0);
    app->char_data = loaded;
    CHECK_INT_EQ(msgs.count, 0);

    /* a measurement running */
    start_blocked_measure(app);
    CHECK_INT_EQ(save_caught(app), 0);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_ERROR);
    CHECK_STR_EQ(msgs.title[0], "Save");
    CHECK_STR_EQ(msgs.msg[0], "A measurement is running in the game folder. Wait for it to finish, then save.");
    finish_measure(app);
    CHECK_INT_EQ(count_snapshots(), 0);
    end_app(app, true);

    /* the preflight refuses: nothing is written */
    char *walk_file = prop_file("walk_fwd", 0x00);
    app = open_app(0x00);
    if (!app) return;
    char *hit = in_root("data/hit_00.c"), *chr = in_root("data/char_00.c");
    uint64_t hit_time = mtime_of(hit), chr_time = mtime_of(chr);
    CHECK(stage_op(app, prop_op("walk_fwd", 1100)));
    char *broken = in_root(walk_file);
    put_file(broken, "/* no table here */\n");
    free(broken);
    app->dirty_data = true;
    CHECK_INT_EQ(save_caught(app), 0);
    if (died[0]) fprintf(stderr, "test_app_save: preflight died: %s\n", died);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_ERROR);
    CHECK_STR_EQ(msgs.title[0], "Cannot save the assist and timer edits");
    CHECK(util_endswith(msgs.msg[0], "\n\nNothing was saved."));
    CHECK_INT_EQ(count_snapshots(), 0);
    CHECK(mtime_of(hit) == hit_time && mtime_of(chr) == chr_time);
    CHECK(app->dirty_data);
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    app->dirty_data = app->dirty_src_c = false;
    end_app(app, true);

    /* the backup fails: an exception, before any write */
    app = open_app(0x00);
    if (!app) return;
    hit_time = mtime_of(hit);
    char *backups = in_root("backups");
    put_file(backups, "a file where the folder goes\n");
    free(backups);
    app->dirty_data = true;
    CHECK_INT_EQ(save_caught(app), 0);
    CHECK(mtime_of(hit) == hit_time);
    CHECK(app->dirty_data);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_ERROR);
    app->dirty_data = false;
    end_app(app, true);

    /* a character file cannot be written: no live file changes */
    app = open_app(0x00);
    if (!app) return;
    hit_time = mtime_of(hit);
    chr_time = mtime_of(chr);
    char *fb = in_root("data/frame_box00.c");
    SetFileAttributesA(fb, FILE_ATTRIBUTE_READONLY);
    app->dirty_data = true;
    app->bounce_dirty = true;
    Sleep(20);
    CHECK_INT_EQ(save_caught(app), 0);
    CHECK_STR_EQ(msgs.title[0], "Save failed");
    CHECK(mtime_of(hit) == hit_time);
    CHECK(mtime_of(chr) == chr_time);
    CHECK(app->dirty_data && app->bounce_dirty);
    CHECK_INT_EQ(count_snapshots(), 1);
    SetFileAttributesA(fb, FILE_ATTRIBUTE_NORMAL);
    free(fb);
    app->dirty_data = app->bounce_dirty = false;
    end_app(app, true);

    /* a table writer finds no table: refuse, preserve dirty state and baseline */
    app = open_app(0x00);
    if (!app) return;
    char *bounce = in_root(src_region_path(SRC_REGION_BOUNCE_RULES)); /* the file of the bounce rows */
    put_file(bounce, "/* no table */\n");
    app->bounce_dirty = true;
    EditorSnapshot *baseline = app->saved_baseline;
    CHECK_INT_EQ(save_caught(app), 0);
    CHECK(app->bounce_dirty);
    CHECK(app->saved_baseline == baseline);
    CHECK(app->source_generation == app->built_generation);
    char *text = read_all(bounce);
    CHECK(text && !strcmp(text, "/* no table */\n"));
    free(text);
    free(bounce);
    CHECK(!util_startswith(status(app), "Saved C"));
    CHECK_INT_EQ(msgs.count, 1);
    /* the file changed outside the editor and this Save writes it: refused by name (app_baseline.c) before any writer */
    CHECK_STR_EQ(msgs.title[0], "Save refused");
    app->dirty_src_c = false;
    end_app(app, true);

    /* A valid external edit to a nonstaged character table must not be
     * overwritten by the editor's stale in-memory data. */
    app = open_app(0x00);
    if (!app) return;
    char *original_text = read_all(chr);
    CHECK(original_text != NULL);
    if (original_text) {
        char *external = fmt("%s\n/* external edit */\n", original_text);
        put_file(chr, external);
        app->dirty_data = true;
        EditorSnapshot *saved = app->saved_baseline;
        CHECK_INT_EQ(save_caught(app), 0);
        CHECK(app->dirty_data && app->saved_baseline == saved);
        CHECK_INT_EQ(count_snapshots(), 0);
        CHECK(msgs.count == 1 && strstr(msgs.msg[0], "changed outside the editor"));
        char *after = read_all(chr);
        CHECK_STR_EQ(after, external);
        free(after);
        free(external);
        free(original_text);
    }
    end_app(app, true);


    /* an override destination locked against replacement: earlier outputs are rolled back */
    app = open_app(0x00);
    if (!app) return;
    char *ov = in_root("tools/move_editor/move_overrides/char_00.json");
    char *original = in_root("original_char.c");
    CHECK(CopyFileA(chr, original, FALSE));
    /* A character file absent before Save must disappear again on rollback. */
    CHECK(DeleteFileA(hit));
    app_capture_baseline(app); /* fixture models a character file absent at load */
    EditorSnapshot *before_baseline = app->saved_baseline;
    HANDLE locked = CreateFileA(ov, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(locked != INVALID_HANDLE_VALUE);
    PyJson *traits = pyjson_new_array();
    pyjson_arr_append(traits, pyjson_new_cstr("Not saved"));
    pyjson_obj_set(app->overrides, "traits", traits);
    app->bounce_dirty = true;
    CHECK_INT_EQ(save_caught(app), 0);
    CHECK(msgs.count >= 1);
    CHECK(msgs.kind[0] == TKC_MSG_ERROR);
    CHECK_STR_EQ(msgs.title[0], "Save failed");
    CHECK(util_endswith(msgs.msg[0], "Your edits remain unsaved."));
    CHECK(app_overrides_dirty(app));
    CHECK(app->bounce_dirty);
    CHECK(app->saved_baseline == before_baseline);
    CHECK(!util_file_exists(hit));
    CHECK(same_bytes(chr, original));
    CHECK(!app_save_pending(app));
    if (locked != INVALID_HANDLE_VALUE) CloseHandle(locked);
    free(original);
    free(ov);
    pyjson_free(app->overrides);
    app->overrides = pyjson_copy(app->overrides_saved);
    app->dirty_src_c = false;
    end_app(app, false);

    /* the DAT cannot be patched: refuse before publishing any output */
    app = open_app(0x00);
    if (!app) return;
    char *dat = in_root("ports/build-dist/disc/PL00_DAT.BIN");
    char *real_dat = in_repo("ports/build-dist/disc/PL00_DAT.BIN");
    char *dat_before = in_root("dat_before.bin");
    put_file(dat, "invalid DAT");
    CHECK(CopyFileA(dat, dat_before, FALSE));
    app->dirty_data = true;
    app->bounce_dirty = true;
    CHECK_INT_EQ(save_caught(app), 0);
    CHECK(app->bounce_dirty);
    CHECK(app->dirty_data);
    CHECK(same_bytes(dat, dat_before));
    free(dat_before);
    app->dirty_data = false;
    app->dirty_src_c = false;
    end_app(app, true);

    /* no DAT installed: report accurately that only sources were saved, and do not measure */
    app = open_app(0x00);
    if (!app) return;
    CHECK(DeleteFileA(dat));
    app_capture_baseline(app); /* fixture models a port with no installed DAT at load */
    tkc_var_set(app->tk, app->var_update_ml, "1");
    CHECK_INT_EQ(save_caught(app), 1);
    char *snap = status_snapshot(app);
    char *want = fmt("Saved C sources and kept backup '%s'; PL00_DAT.BIN not installed.", snap ? snap : "?");
    CHECK_STR_EQ(status(app), want);
    free(want);
    free(snap);
    CHECK(wait_workers(5000));
    CHECK_INT_EQ(fake.calls, 0);
    CHECK(!util_file_exists(dat));
    CHECK(CreateDirectoryA(dat, NULL));
    app->dirty_data = true;
    msgs_reset();
    CHECK_INT_EQ(save_caught(app), 0);
    CHECK(app->dirty_data);
    CHECK(msgs.count == 1 && strstr(msgs.msg[0], "Cannot access installed DAT"));
    CHECK(RemoveDirectoryA(dat));
    end_app(app, false);
    free(dat);
    free(real_dat);
    free(hit);
    free(chr);
    free(walk_file);
}

/* ---- the review's boundaries (Task 6.2 fix round) ---- */

/* the cleanup never enters a junction: the link goes, the folder it points at stays */
static void test_remove_tree_never_enters_a_junction(void)
{
    char *target = fmt("%s\\junction_target", test_tmp()), *tree = fmt("%s\\junction_tree", test_tmp());
    char *keep = fmt("%s\\keep.txt", target), *link = fmt("%s\\link", tree);
    remove_tree(tree);
    util_mkdirs(target);
    util_mkdirs(tree);
    put_file(keep, "keep\n");
    char *cmd = fmt("cmd.exe /c mklink /J \"%s\" \"%s\"", link, target);
    STARTUPINFOA si;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi;
    bool made = CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    if (made) {
        WaitForSingleObject(pi.hProcess, 10000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    DWORD attr = GetFileAttributesA(link);
    CHECK(made && attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_REPARSE_POINT));
    remove_tree(tree);
    CHECK(GetFileAttributesA(tree) == INVALID_FILE_ATTRIBUTES); /* the tree and its link are gone */
    char *kept = read_all(keep);
    CHECK(kept && !strcmp(kept, "keep\n")); /* what the link pointed at is not */
    free(kept);
    remove_tree(link); /* given a link itself: only the link */
    remove_tree(target);
    free(cmd);
    free(target);
    free(tree);
    free(keep);
    free(link);
}

/* Test in Game's stand-in: this program again, hidden, waiting for the release */
static int spawned;

static bool spawn_blocked(const char *const *argv, size_t argc, const ProcSpawnOptions *opt, ProcChild *child,
                          char **err, unsigned long *winerr)
{
    (void)argv;
    (void)argc;
    (void)opt;
    spawned++;
    char *wait = fmt("wait=%s", release);
    const char *hargv[4] = {self_exe, "app_save", "--save-helper", wait};
    ProcSpawnOptions o;
    memset(&o, 0, sizeof o);
    o.creation_flags = 0x08000000; /* CREATE_NO_WINDOW */
    o.show_window = 0;
    o.std_nul = true;
    bool ok = proc_spawn(hargv, 4, &o, child, err, winerr);
    free(wait);
    return ok;
}

/* the first file named name under dir (malloc'ed), or NULL */
static char *find_named(const char *dir, const char *name)
{
    char *pat = fmt("%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    char *found = NULL;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        char *p = fmt("%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            found = find_named(p, name);
            free(p);
        } else if (!_stricmp(fd.cFileName, name)) {
            found = p;
        } else {
            free(p);
        }
    } while (!found && FindNextFileA(h, &fd));
    FindClose(h);
    return found;
}

/* Close, Yes, while Test in Game's temporary patch is in place: the test game is stopped and restored first, so the
 * snapshot holds the user's DAT and the DAT on disk ends with the saved edit (app.py:5582-5591).
 * Private editor: Close destroys the window. */
static void test_closing_with_yes_during_test_in_game_saves_the_edit_not_the_patch(void)
{
    int errors = 0;
    App *app = open_private(&errors, 0x00);
    CHECK(app != NULL);
    if (!app) return;
    set_state_path(app);
    static char tg_tmp[MAX_PATH * 2];
    snprintf(tg_tmp, sizeof tg_tmp, "%s\\tg_tmp", root);
    util_mkdirs(tg_tmp);
    app->test_temp_parent = tg_tmp;
    app->test_spawn = spawn_blocked;
    spawned = 0;
    DeleteFileA(release);
    char *dat = in_root("ports/build-dist/disc/PL00_DAT.BIN");
    char *orig = in_root("orig_dat.bin"), *patched = in_root("patched_dat.bin");
    CHECK(CopyFileA(dat, orig, FALSE));
    CHECK(app->char_data && app->char_data->hit_data.n > 0);
    if (app->char_data && app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage += 5;
    app->dirty_data = true;

    app_test_in_game(app);
    CHECK_INT_EQ(spawned, 1);
    CHECK(app->test_proc != NULL);
    CHECK(!same_bytes(dat, orig)); /* the temporary patch is in place */
    CHECK(CopyFileA(dat, patched, FALSE));
    msgs.ync = TKC_MSG_YES;
    app_on_close(app);
    CHECK(!root_alive(app->tk));
    CHECK(app->test_proc == NULL);
    CHECK_INT_EQ(count_snapshots(), 1);
    char *snaps = in_root("backups/move_editor/snapshots");
    char *snap_dat = find_named(snaps, "PL00_DAT.BIN");
    CHECK(snap_dat != NULL);
    CHECK(snap_dat && same_bytes(snap_dat, orig)); /* the backup has the user's DAT, not the temporary patch */
    CHECK(!same_bytes(dat, orig));                 /* the saved edit stays on disk after the restore */
    CHECK(same_bytes(dat, patched));               /* the same edit the test game had */
    CHECK(!app->dirty_data);
    CHECK(util_file_exists(app->state_path));
    free(snap_dat);
    free(snaps);
    free(dat);
    free(orig);
    free(patched);
    app_test_close(app, &errors);
}

/* Staged source ops and a dirty override, and the stage's write fails hard after the preflight: the override file is
 * left as it was, as the Python's overrides come after the replay (app.py:5021-5040) */
static void test_a_hard_stage_failure_leaves_the_override_untouched(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    char *walk_file = prop_file("walk_fwd", 0x00);
    CHECK(stage_op(app, prop_op("walk_fwd", 1100)));
    PyJson *traits = pyjson_new_array();
    pyjson_arr_append(traits, pyjson_new_cstr("Not written yet"));
    pyjson_obj_set(app->overrides, "traits", traits);
    CHECK(app_overrides_dirty(app));
    char *ov = in_root("tools/move_editor/move_overrides/char_00.json"), *ov_before = in_root("ov_before.json");
    CHECK(CopyFileA(ov, ov_before, FALSE));
    char *broken = in_root(walk_file);
    break_on_clock = in_root(walk_file);
    break_readonly = true;
    CHECK_INT_EQ(save_caught(app), 0);
    CHECK_STR_EQ(msgs.title[0], "Save failed");
    CHECK(same_bytes(ov, ov_before)); /* never reached */
    CHECK(app_overrides_dirty(app));
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    SetFileAttributesA(broken, FILE_ATTRIBUTE_NORMAL);
    free(break_on_clock);
    break_on_clock = NULL;
    break_readonly = false;
    pyjson_free(app->overrides);
    app->overrides = pyjson_copy(app->overrides_saved);
    app->dirty_src_c = false;
    end_app(app, true);
    free(broken);
    free(ov);
    free(ov_before);
    free(walk_file);
}

/* Refused Save or a running measurement must keep the window and dirty edits alive. */
static void test_close_preserves_unsaved_on_refusal(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    set_state_path(app);
    char *walk_file = prop_file("walk_fwd", 0x00);
    CHECK(stage_op(app, prop_op("walk_fwd", 1100)));
    char *broken = in_root(walk_file);
    put_file(broken, "/* no table here */\n");
    free(broken);
    free(walk_file);
    msgs.ync = TKC_MSG_YES;
    app_on_close(app);
    CHECK_INT_EQ(msgs.count, 2);
    CHECK_STR_EQ(msgs.title[0], "Unsaved Changes");
    app_test_check_prompt(msgs.msg[0], "Save changes before closing?\n\nUnsaved: character properties.");
    CHECK_STR_EQ(msgs.title[1], "Cannot save the assist and timer edits");
    CHECK(root_alive(app->tk));
    CHECK(!util_file_exists(app->state_path));
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    CHECK_INT_EQ(count_snapshots(), 0);
    end_app(app, true);

    app = open_app(0x00);
    if (!app) return;
    set_state_path(app);
    start_blocked_measure(app);
    app->dirty_data = true;
    msgs.yesno = TKC_MSG_YES;
    msgs.ync = TKC_MSG_YES;
    app_on_close(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Measurement running");
    CHECK(msgs.kind[0] == TKC_MSG_ERROR);
    CHECK(root_alive(app->tk));
    CHECK(app->dirty_data);
    CHECK(!util_file_exists(app->state_path));
    CHECK_INT_EQ(count_snapshots(), 0);
    finish_measure(app);
    app->dirty_data = false;
    end_app(app, true);
}

/* Model interruption after publication of an existing and a previously absent file.
 * Recovery is idempotent, refuses an unrelated external modification, and leaves the journal
 * available for a subsequent successful recovery. */
static void test_save_journal_recovery(void)
{
    App *app = open_app(0x00);
    if (!app) return;
    char *dir = in_root("backups/move_editor/save_pending");
    char *pending = fmt("%s\\pending", dir);
    char *old0 = fmt("%s\\old.0", dir), *new0 = fmt("%s\\new.0", dir), *new1 = fmt("%s\\new.1", dir);
    char *existing = in_root("data/recovery_existing.c"), *created = in_root("data/recovery_created.c");
    CHECK(util_mkdirs(dir));
    put_file(old0, "original\n");
    put_file(new0, "replacement\n");
    put_file(new1, "created\n");
    put_file(existing, "external edit\n");
    put_file(created, "created\n");
    char oh[65], nh0[65], nh1[65], digest[65];
    CHECK(sha256_file(old0, oh, NULL));
    CHECK(sha256_file(new0, nh0, NULL));
    CHECK(sha256_file(new1, nh1, NULL));
    char *body = fmt("+data\\recovery_existing.c\t%s\t%s\n-data\\recovery_created.c\t-\t%s\n", oh, nh0, nh1);
    sha256_hex_of(body, strlen(body), digest);
    char *manifest = fmt("MVC2-SAVE-2 %s\n%s", digest, body);
    put_file(pending, manifest);
    free(body);
    free(manifest);
    /* A corrupt original or replacement refuses the entire recovery before
     * even the otherwise safe, independently recoverable entry is touched. */
    put_file(old0, "corrupt original\n");
    CHECK(!app_save_recover(app));
    CHECK(util_file_exists(created));
    CHECK(app_save_pending(app));
    put_file(old0, "original\n");
    put_file(new1, "corrupt replacement\n");
    CHECK(!app_save_recover(app));
    CHECK(util_file_exists(created));
    CHECK(app_save_pending(app));
    put_file(new1, "created\n");
    CHECK(app_save_pending(app));
    CHECK(!app_save_recover(app));
    CHECK(app_save_pending(app));
    CHECK(!util_file_exists(created)); /* unaffected entry was rolled back */
    char *text = read_all(existing);
    CHECK_STR_EQ(text, "external edit\n");
    free(text);
    CHECK(util_file_exists(old0));
    CHECK(util_file_exists(new0));
    put_file(existing, "replacement\n");
    CHECK(app_save_recover(app));
    CHECK(!app_save_pending(app));
    text = read_all(existing);
    CHECK_STR_EQ(text, "original\n");
    free(text);
    CHECK(!util_file_exists(created));
    CHECK(!util_file_exists(dir));
    CHECK(app_save_recover(app));

    /* A commit marker means the new bytes are authoritative, even if cleanup was interrupted. */
    CHECK(util_mkdirs(dir));
    char *committed = fmt("%s\\committed", dir);
    put_file(committed, "+data\\recovery_existing.c\n");
    put_file(old0, "original\n");
    put_file(new0, "replacement\n");
    put_file(existing, "replacement\n");
    CHECK(app_save_recover(app));
    text = read_all(existing);
    CHECK_STR_EQ(text, "replacement\n");
    free(text);
    CHECK(!util_file_exists(dir));

    free(committed); free(existing); free(created); free(old0); free(new0); free(new1); free(pending); free(dir);
    end_app(app, true);
}


/* One hit row edit saved twice: each Save writes "Saving 1 change:" and the line to the Output pane, and the file of
 * saved changes keeps one record with the first old value and the last new one; the commit text is made from it. */
static void test_save_writes_its_changes_and_keeps_them_for_the_commit(void)
{
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    char *changes = fmt("%s\\save_changes", test_tmp());
    char *file = fmt("%s\\char_00.txt", changes);
    DeleteFileA(file);
    app_changes_set_dir(app, changes);
    app_select_atck_no(app, 1, false);
    app_sync_hit_data_to_ui(app);
    HitData *hd = app_current_hit_data(app);
    CHECK(hd != NULL && !app->no_active_hit_data);
    if (!hd || app->no_active_hit_data) goto out;
    int64_t first = hd->hit_stop, mid = first < 250 ? first + 1 : first - 1, last = first < 250 ? first + 2 : first - 2;
    for (int round = 0; round < 2; round++) {
        tkc_var_set_int(tk, app->var_hd_hit_stop, round ? last : mid);
        CHECK(app_on_hit_data_changed(app));
        const AppChangeVec *v = app_changes(app);
        CHECK_INT_EQ(v->n, 1);
        char *line = util_xstrdup(v->n ? v->v[0].line : "");
        CHECK_INT_EQ(save_caught(app), 1);
        CHECK_INT_EQ(app_changes(app)->n, 0);
        char *text = app_output_text(app);
        char *want = fmt("Saving 1 change:\n          %s", line);
        CHECK(strstr(text, want) != NULL);
        free(want);
        free(text);
        free(line);
    }
    char *saved = util_read_text(file);
    CHECK(saved != NULL);
    char *want = fmt("Hitstop\t%lld\t%lld\t", (long long)first, (long long)last);
    if (saved) {
        CHECK(strstr(saved, want) != NULL);
        CHECK(strchr(saved, '\n') == saved + strlen(saved) - 1); /* one record */
    }
    free(want);
    free(saved);
    char *subject = NULL, *body = NULL;
    CHECK(app_changes_commit_text(app, "pl00 (Ryu): ", &subject, &body));
    want = fmt(": Hitstop %lld to %lld", (long long)first, (long long)last);
    CHECK(subject && util_startswith(subject, "pl00 (Ryu): attack row 0x01") && util_endswith(subject, want));
    CHECK(body && util_endswith(body, want));
    free(want);
    free(subject);
    free(body);
    CHECK(app_changes_clear_saved(app));
    CHECK(!app_changes_commit_text(app, "pl00 (Ryu): ", &subject, &body));
out:
    app_changes_set_dir(app, NULL);
    DeleteFileA(file);
    RemoveDirectoryA(changes);
    free(file);
    free(changes);
    end_app(app, false);
}
void suite_app_save(void)
{
    if (is_helper(__argc, __argv)) save_helper(__argc, __argv);
    snprintf(root, sizeof root, "%s\\save_root", test_tmp());
    GetModuleFileNameA(NULL, self_exe, (DWORD)sizeof self_exe);
    uint64_t real_before = real_fingerprint();
    editor_data_set_tool_argv(fake_tool, NULL);
    /* the shared editor first, the tests that leave it reusable before the ones that make the next test reload: pl07,
     * then pl00 */
    test_save_failure_the_replay_fails_at_the_second_op();
    test_26_app_writes_staged_ops_and_timer_spinbox_stages();
    test_33_unsaved_override_edits_count_as_unsaved();
    test_ctrl_r_reloads_the_character();
    test_ctrl_r_asks_before_it_throws_edits_away();
    test_cancel_keeps_the_editor_open_and_changes_nothing();
    test_unsaved_source_edits_and_overrides_are_also_asked_about();
    test_a_running_measurement_or_rebuild_asks_first_and_no_keeps_the_editor();
    test_close_preserves_unsaved_on_refusal();
    test_save_journal_recovery();
    test_a_hard_stage_failure_leaves_the_override_untouched();
    test_save_failure_boundaries();
    test_save_writes_the_right_line_of_a_scratch_copy();
    test_save_writes_a_staged_shot_speed();
    test_save_writes_its_changes_and_keeps_them_for_the_commit();
    test_undo_redo_after_save();
    test_32_movelist_page_panel_edits_undo_and_save();
    test_29_update_on_save_measures_only_when_checked_and_rebuilt();
    test_switching_character_asks_first_when_a_property_is_staged();
    test_the_character_box_with_unsaved_edits_asks_yes_no_or_cancel();
    test_the_update_on_save_boxes_are_what_save_reads();
    test_save_rebuild_and_measure_runs_the_steps_in_order();
    test_save_backs_up_then_writes_in_the_python_order();
    app_test_shared_close();
    /* private editors: the test closes the editor or destroys its window */
    test_close_with_nothing_unsaved_does_not_ask();
    test_yes_saves_then_closes();
    test_no_closes_without_saving();
    test_the_close_button_and_quit_run_the_same_handler();
    test_closing_with_yes_during_test_in_game_saves_the_edit_not_the_patch();
    test_remove_tree_never_enters_a_junction();
    do_release();
    CHECK(wait_workers(30000)); /* the tool hook stays until every fake worker has returned */
    editor_data_set_tool_argv(NULL, NULL);
    bool unchanged = real_fingerprint() == real_before;
    if (!unchanged) fprintf(stderr, "test_app_save: a real file changed\n");
    CHECK(unchanged); /* data/, src/, include/, the overrides, ports/build-dist, the backups, the state file */
    remove_tree(root);
}
