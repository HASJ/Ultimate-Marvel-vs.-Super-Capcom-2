/* test_app_test_game: Test in Game (app_test_game.c) on a scratch game root. Ports the temporary-patch part of
 * test_editor.py MoveEditorVerificationTests.test_08_strider_moves_sync_undo_discard and its test_30, test_34 and
 * test_31, and adds the restore, exception and race checks of the stage 6 plan's review focus 3 and 4.
 *
 * game_root points at a scratch root holding a dummy mvc2dc.exe and mvc2.exe, copies of PL00_DAT.BIN and PL05_DAT.BIN
 * and copies of src/pl_bounce.c and src/pl_com.c; test_temp_parent keeps the mvc2_test_ folders under test_tmp(). The launch goes
 * through the test_spawn seam, which records its arguments and starts this test program again as a hidden inert child
 * ("move_editor_tests.exe app_test_game --tg-helper wait=F": it waits until the file F exists, at most a minute). The
 * fake cmake is a .cmd file. Nothing runs the game or a real build, and only files under test_tmp() are written.
 *
 * Push Edits to Game talks to a fake game, a thread of this program with the port's listener on loopback and its port
 * file in the scratch root. */
#include <winsock2.h>

#include "app_test.h"
#include "app_test_journal.h"
#include "src_regions.h"

#include <setjmp.h>
#include <stdarg.h>

void suite_app_test_game(void);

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

static void tg_helper(int argc, char **argv)
{
    const char *wait = NULL;
    for (int i = 1; i < argc; i++)
        if (!strncmp(argv[i], "wait=", 5)) wait = argv[i] + 5;
    if (wait) {
        ULONGLONG t0 = GetTickCount64();
        while (!util_file_exists(wait) && GetTickCount64() - t0 < 60000) Sleep(10);
    }
    ExitProcess(0);
}

static bool is_helper(int argc, char **argv)
{
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--tg-helper")) return true;
    return false;
}

/* ---- the scratch root ---- */

static char root[MAX_PATH], temp_parent[MAX_PATH * 2], self_exe[MAX_PATH], release[MAX_PATH * 2];
static char exe_dc[MAX_PATH * 2], exe_pc[MAX_PATH * 2], page[MAX_PATH * 2], bounce_src[MAX_PATH * 2];
/* the test root's file of a table (the file of its region, src_regions.h), with the back slashes the launch uses */
static char *region_src(SrcRegionId r)
{
    char *p = fmt("%s\\%s", root, src_region_path(r));
    for (char *c = p; *c; c++)
        if (*c == '/') *c = '\\';
    return p;
}
static char shot_src[MAX_PATH * 2]; /* the test root's src/shl00_00.c, while test_the_test_build_has_a_staged_shot_speed runs */
static unsigned char *orig_dat[2];
static size_t orig_dat_len[2];
static const int dat_ids[2] = {0x00, 0x05};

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

static bool file_is(const char *path, const char *text)
{
    char *s = read_all(path);
    bool same = s && !strcmp(s, text);
    free(s);
    return same;
}

static char *dat_path(int id)
{
    return fmt("%s\\ports\\build-dist\\disc\\PL%02X_DAT.BIN", root, id);
}

static bool dat_is_orig(int k)
{
    char *p = dat_path(dat_ids[k]);
    size_t n = 0;
    unsigned char *b = util_read_bytes(p, &n);
    free(p);
    bool same = b && n == orig_dat_len[k] && !memcmp(b, orig_dat[k], n);
    free(b);
    return same;
}

static void put_back_dats(void)
{
    for (int k = 0; k < 2; k++) {
        if (!orig_dat[k]) continue;
        char *p = dat_path(dat_ids[k]);
        util_write_bytes(p, orig_dat[k], orig_dat_len[k]);
        free(p);
    }
}

/* the mvc2_test_ folders left behind */
static int temp_dirs(void)
{
    char *pattern = fmt("%s\\mvc2_test_*", temp_parent);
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

static bool setup_root(void)
{
    char *rel = fmt("%s\\tg_root", test_tmp());
    GetFullPathNameA(rel, (DWORD)sizeof root, root, NULL); /* the full form the messages and the launch use */
    free(rel);
    snprintf(temp_parent, sizeof temp_parent, "%s\\tg_tmp", test_tmp());
    util_mkdirs(temp_parent);
    GetModuleFileNameA(NULL, self_exe, (DWORD)sizeof self_exe);
    snprintf(release, sizeof release, "%s\\release.flag", root);
    snprintf(exe_dc, sizeof exe_dc, "%s\\ports\\build-dist\\mvc2dc.exe", root);
    snprintf(exe_pc, sizeof exe_pc, "%s\\ports\\build-dist\\mvc2.exe", root);
    snprintf(page, sizeof page, "%s\\ports\\build-dist\\movelists\\char_00.ml", root);
    {
        char *b = region_src(SRC_REGION_BOUNCE_RULES);
        snprintf(bounce_src, sizeof bounce_src, "%s", b); /* where the bounce rules are written into */
        free(b);
    }
    snprintf(shot_src, sizeof shot_src, "%s\\src\\shl00_00.c", root);
    put_file(exe_dc, "dummy exe\n");
    put_file(exe_pc, "dummy mvc2\n");
    for (int k = 0; k < 2; k++) {
        char *real = fmt("%s\\ports\\build-dist\\disc\\PL%02X_DAT.BIN", test_root(), dat_ids[k]);
        orig_dat[k] = util_read_bytes(real, &orig_dat_len[k]);
        free(real);
        if (!orig_dat[k]) {
            fprintf(stderr, "app_test_game: PL%02X_DAT.BIN is not installed in the work folder\n", dat_ids[k]);
            return false;
        }
        char *p = dat_path(dat_ids[k]);
        put_file(p, "");
        CHECK(util_write_bytes(p, orig_dat[k], orig_dat_len[k]));
        free(p);
    }
    for (int f = 0; f < SRC_FILE_COUNT; f++) { /* every game source file of the rule tables (engine files and row files) */
        char *real_src = fmt("%s\\%s", test_root(), src_files[f].back), *dst = fmt("%s\\%s", root, src_files[f].back);
        put_file(dst, "");
        CHECK(CopyFileA(real_src, dst, FALSE));
        free(real_src);
        free(dst);
    }
    return true;
}

static void reset_files(void)
{
    App scratch = {0};
    scratch.repo_root = root;
    CHECK(app_clear_rebuild_needed(&scratch));
    DeleteFileA(release);
    DeleteFileA(page);
    put_file(exe_dc, "dummy exe\n");
    put_file(exe_pc, "dummy mvc2\n");
    put_back_dats();
}

/* the fake cmake: --install writes to the requested prefix; --build exits with build_exit (after the
 * helper has waited for the release when wait) */
static char *fake_cmake(int build_exit, bool wait)
{
    char *path = fmt("%s\\fake_cmake.cmd", root);
    char *helper = wait ? fmt("\"%s\" app_test_game --tg-helper \"wait=%s\"\r\n", self_exe, release) : util_xstrdup("");
    char *text = fmt("@echo off\r\nif \"%%~1\"==\"--install\" (\r\n"
                     "  if not exist \"%%~4\" mkdir \"%%~4\"\r\n"
                     "  echo built exe>\"%%~4\\mvc2dc.exe\"\r\n"
                     "  exit /b 0\r\n)\r\n%s"
                     "exit /b %d\r\n",
                     helper, build_exit);
    put_file(path, text);
    free(text);
    free(helper);
    return path;
}

/* ---- the launch seam ---- */

static struct {
    int calls;
    char argv0[MAX_PATH * 2], cwd[MAX_PATH * 2];
    size_t argc;
    int show_window;
    bool std_nul;
    unsigned long flags;
    bool fail;  /* the launch fails with "boom" */
    bool block; /* the child waits for the release; else it exits at once */
    char args[512];     /* argv[1..] joined by spaces */
    char exe_text[64];  /* the installed mvc2dc.exe's text at the launch */
    bool bounce_same;   /* src/pl_bounce.c held bounce_expect at the launch */
} spawn;

static char *bounce_expect; /* NULL: spawn.bounce_same stays false */

static bool fake_spawn(const char *const *argv, size_t argc, const ProcSpawnOptions *opt, ProcChild *child, char **err,
                       unsigned long *winerr)
{
    spawn.calls++;
    snprintf(spawn.argv0, sizeof spawn.argv0, "%s", argc ? argv[0] : "");
    snprintf(spawn.cwd, sizeof spawn.cwd, "%s", opt && opt->cwd ? opt->cwd : "");
    spawn.argc = argc;
    spawn.show_window = opt ? opt->show_window : -2;
    spawn.std_nul = opt && opt->std_nul;
    spawn.flags = opt ? opt->creation_flags : 0;
    spawn.args[0] = 0;
    for (size_t i = 1; i < argc; i++) {
        size_t n = strlen(spawn.args);
        snprintf(spawn.args + n, sizeof spawn.args - n, "%s%s", i > 1 ? " " : "", argv[i]);
    }
    char *installed = read_all(exe_dc);
    snprintf(spawn.exe_text, sizeof spawn.exe_text, "%s", installed ? installed : "");
    free(installed);
    spawn.bounce_same = bounce_expect && file_is(bounce_src, bounce_expect);
    if (spawn.fail) {
        if (err) *err = util_xstrdup("boom");
        if (winerr) *winerr = 5;
        return false;
    }
    char *wait = fmt("wait=%s", spawn.block ? release : "");
    const char *hargv[4] = {self_exe, "app_test_game", "--tg-helper", wait};
    ProcSpawnOptions o;
    memset(&o, 0, sizeof o);
    o.creation_flags = 0x08000000; /* CREATE_NO_WINDOW: the stand-in is inert and hidden */
    o.show_window = 0;
    o.std_nul = true;
    bool ok = proc_spawn(hargv, spawn.block ? 4 : 3, &o, child, err, winerr);
    free(wait);
    return ok;
}

static void spawn_reset(void)
{
    memset(&spawn, 0, sizeof spawn);
}

/* ---- the app ---- */

typedef struct {
    int count;
    TkcMsgKind kind[16];
    char title[16][128];
    char msg[16][2048];
} Msgs;

static Msgs msgs;

/* every reach for a real tool the fail-closed seams turned away (the measurer, a build of the test root with no fake
 * cmake, a launch with no test_spawn); the suite's last check wants none */
static int refused;

static bool refuse_tool(void *ctx, const char *root_dir, const char *name, StrList *argv)
{
    (void)ctx;
    (void)root_dir;
    (void)name;
    (void)argv;
    refused++;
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
    return kind == TKC_MSG_YESNO ? TKC_MSG_NO : kind == TKC_MSG_YESNOCANCEL ? TKC_MSG_CANCEL : TKC_MSG_OK;
}

/* what every test of this suite sets on its editor; app_test_shared_end puts the tool hook, game_root and test_spawn back */
static void setup_app(App *app)
{
    memset(&msgs, 0, sizeof msgs);
    tkc_set_msg_hook(app->tk, record_msg, NULL);
    editor_data_set_tool_argv(refuse_tool, NULL); /* this suite measures nothing */
    app->game_root = root;
    app->test_temp_parent = temp_parent;
    app->test_spawn = fake_spawn;
}

/* The suite's one editor, showing char_id. NULL (after a failed CHECK) when it did not open or load. */
static App *open_app(int char_id)
{
    App *app = app_test_shared_get(char_id);
    if (app) setup_app(app);
    return app;
}

/* A private editor on pl00 (app_new has loaded it), for the test that closes it. */
static App *open_private(int *errors)
{
    App *app = app_test_open(errors);
    if (app) setup_app(app);
    return app;
}

/* The end of a shared test: the editor goes back to the loaded state. */
static void end_app(void)
{
    app_test_shared_end();
}

static const char *status(App *app)
{
    return tkc_var_get(app->tk, app->var_status);
}

static const char *button_text(App *app)
{
    if (!app->btn_test_game) return "?";
    TKC(app->tk, app->btn_test_game, "cget", "-text");
    return tkc_result(app->tk);
}

static const char *menu_label(App *app)
{
    const char *menu = NULL;
    int index = 0;
    if (!app_menu_entry(app, "test_game", &menu, &index)) return "?";
    char num[16];
    snprintf(num, sizeof num, "%d", index);
    TKC(app->tk, menu, "entrycget", num, "-label");
    return tkc_result(app->tk);
}

static bool not_testing(App *app)
{
    return app->test_proc == NULL;
}

/* the preparation, its build job included, has ended */
static bool not_preparing(App *app)
{
    return !app->test_preparing;
}

static const char *button_state(App *app)
{
    if (!app->btn_test_game) return "?";
    TKC(app->tk, app->btn_test_game, "cget", "-state");
    return tkc_result(app->tk);
}

static const char *menu_state(App *app)
{
    const char *menu = NULL;
    int index = 0;
    if (!app_menu_entry(app, "test_game", &menu, &index)) return "?";
    char num[16];
    snprintf(num, sizeof num, "%d", index);
    TKC(app->tk, menu, "entrycget", num, "-state");
    return tkc_result(app->tk);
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

static const EdMove *pick_move_dd(App *app, const char *category, const char *catalog_key, const char *vkey,
                                  const char *move_id)
{
    for (size_t i = 0; i < app->move_dd.n; i++) {
        const AppMoveDdRow *r = &app->move_dd.v[i];
        if (strcmp(r->kind, "move") != 0 || !r->em) continue;
        const EdMove *em = r->em;
        if (category && (!em->category || strcmp(em->category, category) != 0)) continue;
        if (catalog_key && (!em->catalog_key || strcmp(em->catalog_key, catalog_key) != 0)) continue;
        if (vkey && (!em->vkey || strcmp(em->vkey, vkey) != 0)) continue;
        if (move_id && (!em->move_id || strcmp(em->move_id, move_id) != 0)) continue;
        choice_model_set_current(&app->cb_move, (int)i);
        app_on_move_selected(app);
        return em;
    }
    CHECK(0);
    return NULL;
}

/* ---- the temporary patch ---- */

/* test_editor.py MoveEditorVerificationTests.test_08_strider_moves_sync_undo_discard, step 6: a temporary patch and
 * its restore leave PL05_DAT.BIN identical */
static void test_08_strider_moves_sync_undo_discard(void)
{
    reset_files();
    App *app = open_app(0x05);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    CHECK(app->char_data->hit_data.n > 0);
    if (app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage += 5;
    char *err = (char *)"unset";
    CHECK(app_prepare_temp_test_patch(app, false, &err));
    CHECK(err == NULL);
    CHECK(!dat_is_orig(1));
    CHECK(app_restore_temp_test_patch(app));
    CHECK(dat_is_orig(1));
    CHECK_INT_EQ(temp_dirs(), 0);
    if (app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage -= 5;
    end_app();
}

/* test_editor.py MoveEditorVerificationTests.test_30_test_in_game_shows_the_edited_page_and_restores_the_old_one */
static void test_30_test_in_game_shows_the_edited_page_and_restores_the_old_one(void)
{
    reset_files();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    char *rerr = NULL;
    char *untouched = editor_data_render_temp_ml(app->repo_root, 0x00, app->char_data, app->char_catalog,
                                                 &app->bounce_rules, app->overrides, &rerr);
    CHECK(untouched != NULL);
    free(rerr);
    /* an edit that changes Ryu 5LP's startup */
    pick_move_dd(app, NULL, NULL, NULL, "norm_5lp");
    app->current_frame_idx = 0;
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (fr) tkc_var_set_int(app->tk, app->var_fr_ctr, fr->ctr + 3);
    app_on_frame_fields_changed(app);

    const char *olds[2] = {"old page\n", NULL}; /* a page was installed / none was */
    for (int i = 0; i < 2; i++) {
        if (olds[i]) put_file(page, olds[i]);
        else DeleteFileA(page);
        char *err = (char *)"unset";
        CHECK(app_prepare_temp_test_patch(app, false, &err));
        CHECK(err == NULL);
        CHECK(util_file_exists(page));
        char *edited = read_all(page);
        CHECK(edited && untouched && strcmp(edited, untouched) != 0);
        free(edited);
        CHECK(!dat_is_orig(0));
        CHECK(app_restore_temp_test_patch(app));
        CHECK(app->test_ml_backup == NULL);
        CHECK(dat_is_orig(0));
        if (olds[i]) CHECK(file_is(page, olds[i]));
        else CHECK(!util_file_exists(page));
    }
    CHECK(!app_restore_temp_test_patch(app)); /* a second restore has nothing left to do */
    CHECK_INT_EQ(temp_dirs(), 0);
    free(untouched);
    app_undo(app);
    end_app();
}

/* test_editor.py MoveEditorVerificationTests.test_34_test_in_game_page_shows_an_unsaved_rename_and_leaves_the_file_
 * alone (the rename is made in the overrides directly: the Movelist workspace is stage 5) */
static void test_34_test_in_game_page_shows_an_unsaved_rename_and_leaves_the_file_alone(void)
{
    reset_files();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    char *ov_path = fmt("%s\\tools\\move_editor\\move_overrides\\char_00.json", test_root());
    char *ov_bytes = read_all(ov_path);
    CHECK(ov_bytes != NULL);
    PyJson *moves = pyjson_obj_get(app->overrides, "moves");
    PyJson *hadou = moves ? pyjson_obj_get(moves, "sp_hadou") : NULL;
    CHECK(hadou != NULL);
    if (hadou) pyjson_obj_set(hadou, "name", pyjson_new_cstr("Unsaved Fireball"));
    /* _commit_overrides rebuilds the catalog from the overrides (_apply_overrides_to_page, a stage 5 stub here): the
     * catalog entry gets the same name */
    McMove *mv = NULL;
    for (size_t i = 0; app->char_catalog && i < app->char_catalog->moves.n; i++)
        if (!strcmp(app->char_catalog->moves.v[i]->key, "sp_hadou")) mv = app->char_catalog->moves.v[i];
    CHECK(mv != NULL);
    char *old_name = mv ? mv->name : NULL;
    if (mv) mv->name = util_xstrdup("Unsaved Fireball");
    CHECK(app_overrides_dirty(app));
    char *err = (char *)"unset";
    CHECK(app_prepare_temp_test_patch(app, false, &err));
    CHECK(err == NULL);
    char *text = read_all(page);
    CHECK(text && strstr(text, "Unsaved Fireball") != NULL);
    free(text);
    CHECK(app_restore_temp_test_patch(app));
    CHECK(app_overrides_dirty(app)); /* still unsaved */
    CHECK(ov_bytes && file_is(ov_path, ov_bytes)); /* nothing was written to move_overrides/ */
    CHECK(dat_is_orig(0));
    pyjson_free(app->overrides);
    app->overrides = pyjson_copy(app->overrides_saved);
    if (mv) {
        free(mv->name);
        mv->name = old_name;
    }
    free(ov_bytes);
    free(ov_path);
    end_app();
}

/* test_editor.py MoveEditorVerificationTests.test_31_test_in_game_launches_the_dreamcast_exe, and the poll of a game
 * that exits at once */
static void test_31_test_in_game_launches_the_dreamcast_exe(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    app_test_in_game(app);
    CHECK_INT_EQ(spawn.calls, 1);
    CHECK_INT_EQ(spawn.argc, 2);
    CHECK_STR_EQ(spawn.argv0, exe_dc);
    CHECK_STR_EQ(spawn.args, "--training-char=00");
    char *dist = fmt("%s\\ports\\build-dist", root);
    CHECK_STR_EQ(spawn.cwd, dist);
    free(dist);
    CHECK_INT_EQ(spawn.show_window, -1); /* no hidden or no-window flags, no redirection */
    CHECK(!spawn.std_nul);
    CHECK_INT_EQ(spawn.flags, 0);
    CHECK_INT_EQ(msgs.count, 0);
    CHECK_STR_EQ(button_text(app), "Stop Test & Restore");
    CHECK_STR_EQ(menu_label(app), "Stop Test & Restore");
    CHECK_STR_EQ(status(app),
                 "Testing unsaved changes in mvc2dc.exe (C files untouched; will auto-restore when game closes).");
    CHECK(app->test_after_id != NULL);
    CHECK(spin_until(app, not_testing, 10000)); /* the game exits at once: the poll restores */
    CHECK_STR_EQ(status(app), "Test game closed; restored original PLXX_DAT.BIN (unsaved edits kept in editor).");
    CHECK_STR_EQ(button_text(app), "Test in Game");
    CHECK_STR_EQ(menu_label(app), "Test in Game");
    CHECK(dat_is_orig(0));
    CHECK(!util_file_exists(page));
    CHECK(app->test_backup == NULL && app->test_ml_backup == NULL);
    CHECK_INT_EQ(temp_dirs(), 0);
    end_app();
}

/* Not ported: the fail-closed seam. With game_root set and no test_spawn, Test in Game starts nothing and restores. */
static void test_a_test_root_never_starts_the_real_game(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    app->test_spawn = NULL;
    app_test_in_game(app);
    CHECK_INT_EQ(spawn.calls, 0);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Test in Game");
    CHECK_STR_EQ(msgs.msg[0],
                 "Failed to launch mvc2dc.exe:\ngame_root is a test root and test_spawn is not set; nothing was started");
    CHECK(app->test_proc == NULL);
    CHECK(dat_is_orig(0));
    CHECK(!util_file_exists(page));
    CHECK_INT_EQ(temp_dirs(), 0);
    refused--; /* the one refusal this test asked for */
    end_app();
}

/* ---- restore paths: review focus 3 and 4 ---- */

static void test_test_game_restore_on_build_launch_stop_and_exit(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    CHECK(app->char_data->hit_data.n > 0); /* an edit, so that the patched DAT differs */
    if (app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage += 5;
    app_sync_hit_data_to_ui(app);

    /* no installed EXE */
    DeleteFileA(exe_dc);
    app_test_in_game(app);
    CHECK_INT_EQ(spawn.calls, 0);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Test in Game");
    char *want = fmt("Could not find %s.\nBuild the PC port first.", exe_dc);
    CHECK_STR_EQ(msgs.msg[0], want);
    free(want);
    CHECK(dat_is_orig(0));

    /* the temporary build fails before publishing a replacement mvc2dc.exe */
    reset_files();
    msgs.count = 0;
    spawn_reset();
    char *cmake = fake_cmake(1, false);
    app->rebuild_cmake = cmake;
    app->dirty_src_c = true;
    put_file(page, "old page\n");
    app_test_in_game(app);
    CHECK(spin_until(app, not_preparing, 20000)); /* the build runs as a job */
    CHECK_INT_EQ(spawn.calls, 0);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Test in Game");
    CHECK(util_startswith(msgs.msg[0], "Temporary build failed: cmake --build failed."));
    fold_group_set_folded(app->output_fold, true, true); /* the failure opened the Output pane */
    CHECK(dat_is_orig(0));
    CHECK(file_is(exe_dc, "dummy exe\n"));
    CHECK(file_is(exe_pc, "dummy mvc2\n"));
    CHECK(file_is(page, "old page\n"));
    CHECK(app->test_backup == NULL && app->test_ml_backup == NULL && app->test_proc == NULL);
    CHECK(app->dirty_src_c);
    CHECK_INT_EQ(temp_dirs(), 0);
    free(cmake);

    /* A successful build/install exit is not sufficient if the required
     * runtime is absent. The original executable must not be launched. */
    reset_files();
    msgs.count = 0;
    spawn_reset();
    cmake = fake_cmake(0, false);
    put_file(cmake, "@echo off\r\nexit /b 0\r\n");
    app->rebuild_cmake = cmake;
    app->dirty_src_c = true;
    app_test_in_game(app);
    CHECK(spin_until(app, not_preparing, 20000));
    CHECK_INT_EQ(spawn.calls, 0);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.msg[0], "Temporary installation did not produce mvc2dc.exe.");
    CHECK(dat_is_orig(0));
    CHECK(file_is(exe_dc, "dummy exe\n"));
    CHECK(!util_file_exists(page));
    CHECK(!app_test_pending(app) && !app_mutation_busy(app));
    CHECK_INT_EQ(temp_dirs(), 0);
    free(cmake);

    /* the build works and the launch fails */
    reset_files();
    msgs.count = 0;
    spawn_reset();
    spawn.fail = true;
    cmake = fake_cmake(0, false);
    app->rebuild_cmake = cmake;
    app_test_in_game(app);
    CHECK(spin_until(app, not_preparing, 20000));
    CHECK_INT_EQ(spawn.calls, 1);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Test in Game");
    CHECK_STR_EQ(msgs.msg[0], "Failed to launch mvc2dc.exe:\nboom");
    CHECK(dat_is_orig(0));
    CHECK(file_is(exe_dc, "dummy exe\n")); /* the temporary build is undone */
    CHECK(!util_file_exists(page));
    CHECK(app->test_proc == NULL && app->test_backup == NULL);
    CHECK_INT_EQ(temp_dirs(), 0);
    CHECK_STR_EQ(button_text(app), "Test in Game");
    app->dirty_src_c = false;
    app->rebuild_cmake = NULL;
    free(cmake);

    /* a second press stops the game and restores */
    reset_files();
    msgs.count = 0;
    spawn_reset();
    spawn.block = true;
    app_test_in_game(app);
    CHECK(app_test_game_running(app));
    CHECK(!dat_is_orig(0));
    app_test_in_game(app);
    CHECK(!app_test_game_running(app));
    CHECK(app->test_proc == NULL);
    CHECK_STR_EQ(status(app), "Stopped test game and restored original files (unsaved changes remain in editor).");
    CHECK_STR_EQ(button_text(app), "Test in Game");
    CHECK_STR_EQ(menu_label(app), "Test in Game");
    CHECK(dat_is_orig(0));
    CHECK_INT_EQ(temp_dirs(), 0);
    CHECK_INT_EQ(msgs.count, 0);

    /* close while the game runs, twice */
    reset_files();
    spawn_reset();
    spawn.block = true;
    app_test_in_game(app);
    CHECK(app_test_game_running(app));
    app_stop_test_for_close(app);
    CHECK(app->test_proc == NULL && app->test_after_id == NULL);
    CHECK(dat_is_orig(0));
    app_stop_test_for_close(app);
    CHECK_INT_EQ(temp_dirs(), 0);

    /* close after the game ended but before the poll saw it */
    reset_files();
    spawn_reset();
    app_test_in_game(app);
    CHECK(app->test_proc != NULL);
    if (app->test_proc) proc_wait(app->test_proc, 10000);
    CHECK(!app_test_game_running(app));
    CHECK(app->test_proc != NULL);
    app_stop_test_for_close(app);
    CHECK(app->test_proc == NULL);
    CHECK(dat_is_orig(0));
    CHECK_INT_EQ(temp_dirs(), 0);

    if (app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage -= 5; /* the edit goes back */
    put_file(release, "go\n");
    end_app();
}

/* The editor closes while the game runs: app_free restores the user's files (a second press after an ended game:
 * test_a_second_press_after_the_game_ended_restores_first). Private editor: the test is about app_free. */
static void test_closing_the_editor_while_the_game_runs_restores_the_files(void)
{
    reset_files();
    spawn_reset();
    int errors = 0;
    App *app = open_private(&errors);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) app_test_close(app, &errors);
        return;
    }
    CHECK(app->char_data->hit_data.n > 0); /* an edit, so that the patched DAT differs */
    if (app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage += 5;
    app_sync_hit_data_to_ui(app);
    put_file(page, "old page\n");
    spawn.block = true;
    app_test_in_game(app);
    CHECK(app_test_game_running(app));
    CHECK(!dat_is_orig(0));
    if (app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage -= 5;
    app_test_close(app, &errors);
    CHECK(dat_is_orig(0));
    CHECK(file_is(page, "old page\n"));
    CHECK_INT_EQ(temp_dirs(), 0);
    put_file(release, "go\n");
}

/* the statuses var_status shows from now on, kept in ::tg_statuses */
static void trace_statuses(App *app, bool on)
{
    Tkc *tk = app->tk;
    const char *var = app->var_status;
    char *name = util_startswith(var, "::") ? util_xstrdup(var) : fmt("::%s", var);
    if (on) {
        char *body = fmt("lappend ::tg_statuses [set %s]", name);
        TKC(tk, "set", "::tg_statuses", "");
        TKC(tk, "proc", "::tg_status_written", "args", body);
        TKC(tk, "trace", "add", "variable", name, "write", "::tg_status_written");
        free(body);
    } else {
        TKC(tk, "trace", "remove", "variable", name, "write", "::tg_status_written");
    }
    free(name);
}

/* the index of the first traced status that starts with prefix, from index from; -1 */
static int status_at(App *app, const char *prefix, int from)
{
    TKC(app->tk, "set", "::tg_statuses");
    StrList seen = tkc_result_list(app->tk);
    int at = -1;
    for (size_t i = (size_t)(from < 0 ? 0 : from); i < seen.n && at < 0; i++)
        if (util_startswith(seen.v[i], prefix)) at = (int)i;
    strlist_free(&seen);
    return at;
}

/* starts a test whose game exits at once, and waits until it has ended (the poll has not run) */
static void start_ended_test(App *app)
{
    spawn.block = false;
    app_test_in_game(app);
    CHECK(app->test_proc != NULL);
    if (app->test_proc) proc_wait(app->test_proc, 10000);
    CHECK(app->test_proc != NULL && !app_test_game_running(app));
}

#define CLOSED_STATUS "Test game closed; restored original PLXX_DAT.BIN (unsaved edits kept in editor)."
#define RETRIED_STATUS "Restored original files from previous test (unsaved edits kept in editor)."

/* After a press that retried a failed restore (statuses traced): the retry gave back the user's files and started one
 * new test from them; the end of that test gives them back byte for byte and leaves no backup or temp folder. */
static void retried_then_tested(App *app)
{
    CHECK_INT_EQ(spawn.calls, 2);
    CHECK(app_test_game_running(app));
    int retried = status_at(app, RETRIED_STATUS, 0);
    CHECK(retried >= 0);
    CHECK(status_at(app, "Testing unsaved changes in mvc2dc.exe", retried + 1) > retried);
    CHECK_STR_EQ(button_text(app), "Stop Test & Restore");
    CHECK(!dat_is_orig(0));
    CHECK(!file_is(page, "old page\n")); /* the new test's page */
    CHECK_INT_EQ(temp_dirs(), 1);
    put_file(release, "go\n");
    CHECK(spin_until(app, not_testing, 10000)); /* the poll ends the new test */
    CHECK(dat_is_orig(0));
    CHECK(dat_is_orig(1));
    CHECK(file_is(page, "old page\n"));
    CHECK(app->test_backup == NULL && app->test_ml_backup == NULL);
    CHECK_INT_EQ(temp_dirs(), 0);
    CHECK_STR_EQ(status(app), CLOSED_STATUS);
    CHECK_STR_EQ(button_text(app), "Test in Game");
    CHECK_INT_EQ(msgs.count, 0);
}

/* The user's ruling of 2026-11-28 (app.py backs up the files the first test left patched instead): a press after the
 * earlier game ended, before the poll saw it, first ends that test as the poll does, then starts the new one from the
 * user's own files, which the end of the second game gives back byte for byte. A page that cannot be restored there
 * starts no new test and stays the status (the poll's "closed" line does not cover it); a DAT that cannot be restored
 * is the poll's die. Either way the failed file's backup is kept (the DAT's with its temp folder), and the next press,
 * once the file is free, retries the restore before it starts the new test (app_test_game.c end_ended_test). */
static void test_a_second_press_after_the_game_ended_restores_first(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data || !app->char_data->hit_data.n) {
        if (app) end_app();
        return;
    }
    app->char_data->hit_data.v[0].damage += 5; /* an edit, so that the patched DAT differs */

    /* the restore works */
    put_file(page, "old page\n");
    start_ended_test(app);
    trace_statuses(app, true);
    spawn.block = true;
    app_test_in_game(app);
    trace_statuses(app, false);
    CHECK_INT_EQ(spawn.calls, 2);
    CHECK(app_test_game_running(app));
    int closed = status_at(app, CLOSED_STATUS, 0);
    CHECK(closed >= 0);
    CHECK(status_at(app, "Testing unsaved changes in mvc2dc.exe", closed + 1) > closed);
    CHECK_STR_EQ(button_text(app), "Stop Test & Restore");
    CHECK(!dat_is_orig(0));
    CHECK_INT_EQ(temp_dirs(), 1);
    put_file(release, "go\n");
    CHECK(spin_until(app, not_testing, 10000)); /* the poll ends the second test */
    CHECK(dat_is_orig(0));
    CHECK(dat_is_orig(1));
    CHECK(file_is(page, "old page\n"));
    CHECK_INT_EQ(temp_dirs(), 0);
    CHECK_STR_EQ(status(app), CLOSED_STATUS);
    CHECK_STR_EQ(button_text(app), "Test in Game");
    CHECK_INT_EQ(msgs.count, 0);

    /* the page cannot be restored: its failure stays the status, the DAT restored, no second game */
    reset_files();
    spawn_reset();
    put_file(page, "old page\n");
    start_ended_test(app);
    char *patched = read_all(page);
    HANDLE lock = CreateFileA(page, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(lock != INVALID_HANDLE_VALUE);
    trace_statuses(app, true);
    app_test_in_game(app);
    trace_statuses(app, false);
    if (lock != INVALID_HANDLE_VALUE) CloseHandle(lock);
    CHECK_INT_EQ(spawn.calls, 1);
    /* The DAT came back, but the durable page original and mutation guard remain. */
    CHECK(app->test_proc == NULL && app->test_backup != NULL);
    CHECK(app_test_pending(app) && app_mutation_busy(app));
    char *journal = test_journal_path(app);
    char *old_page = util_path_join(journal, "old.0");
    CHECK(file_is(old_page, "old page\n"));
    free(old_page);
    free(journal);
    char *want = fmt("Could not restore %s", page);
    int failed = status_at(app, want, 0);
    CHECK(failed >= 0);
    CHECK(status_at(app, CLOSED_STATUS, failed + 1) < 0); /* a press keeps the failure on screen */
    CHECK(status_at(app, "Testing ", 0) < 0);
    CHECK(util_startswith(status(app), want));
    free(want);
    CHECK_STR_EQ(button_text(app), "Test in Game");
    CHECK(dat_is_orig(0));
    CHECK(patched && file_is(page, patched) && !file_is(page, "old page\n")); /* the first test's page stays */
    free(patched);
    CHECK_INT_EQ(temp_dirs(), 1);
    CHECK_INT_EQ(msgs.count, 0);
    /* unlocked, the next press retries the page's restore, then starts the new test through the fake launch */
    spawn.block = true;
    trace_statuses(app, true);
    app_test_in_game(app);
    trace_statuses(app, false);
    retried_then_tested(app);

    /* The DAT cannot be restored: retain the journal and start no second game. */
    reset_files();
    spawn_reset();
    put_file(page, "old page\n");
    start_ended_test(app);
    char *dat = dat_path(0x00);
    lock = CreateFileA(dat, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(lock != INVALID_HANDLE_VALUE);
    app_test_in_game(app);
    if (lock != INVALID_HANDLE_VALUE) CloseHandle(lock);
    CHECK(util_startswith(status(app), "Could not restore "));
    {
        char *said = util_xstrdup(status(app));
        app_test_check_reported(app, said); /* an error report: the Output pane has it and opened */
        free(said);
    }
    CHECK_INT_EQ(spawn.calls, 1);
    /* the page came back, so its backup is gone; the DAT's failed backup and its temp folder are kept for the retry */
    CHECK(app->test_proc == NULL && app->test_ml_backup == NULL);
    CHECK(app->test_backup != NULL && app_test_pending(app) && app_mutation_busy(app));
    CHECK(file_is(page, "old page\n")); /* the page comes back before the DAT */
    CHECK(!dat_is_orig(0));
    CHECK_INT_EQ(temp_dirs(), 1);
    free(dat);
    /* unlocked, the next press retries the DAT's restore, then starts the new test through the fake launch */
    spawn.block = true;
    trace_statuses(app, true);
    app_test_in_game(app);
    trace_statuses(app, false);
    retried_then_tested(app);

    app->char_data->hit_data.v[0].damage -= 5;
    end_app();
    reset_files();
}

/* A source writer failure after temporary changes rolls all files back. */
static void test_test_game_prepare_exception_state(void)
{
    reset_files();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    char *bounce_before = read_all(bounce_src);
    CHECK(bounce_before != NULL);
    CHECK(app->char_data->hit_data.n > 0); /* an edit, so that the patched DAT differs */
    if (app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage += 5;
    CHECK(app->bounce_rules.n > 0);
    if (app->bounce_rules.n) app->bounce_rules.v[0].height += 7.0;
    app->bounce_dirty = true;
    app->dirty_src_c = true;
    char *missing = fmt("%s\\src\\no_such_pl.c", root);
    WhiffGaugeEntry entry;
    memset(&entry, 0, sizeof entry);
    entry.func_name = (char *)"no_such_func";
    entry.file_path = missing;
    entry.line_no = 1;
    entry.amount = 5;
    AppEditedWhiff w;
    memset(&w, 0, sizeof w);
    w.file_path = util_xstrdup(missing);
    w.line_no = 1;
    w.entry = &entry;
    w.amount = 9;
    VEC_PUSH(&app->edited_whiffs, w);
    put_file(page, "old page\n");

    char *error = NULL;
    CHECK(!app_prepare_temp_test_patch(app, true, &error));
    CHECK(error != NULL);
    free(error);
    char *bounce_after = read_all(bounce_src);
    CHECK(bounce_before && bounce_after && !strcmp(bounce_before, bounce_after)); /* the finally put it back */
    free(bounce_after);
    CHECK_INT_EQ(entry.amount, 5);
    CHECK(dat_is_orig(0));
    CHECK(app->test_backup == NULL && !app_test_pending(app));
    CHECK(app->test_ml_backup == NULL);
    CHECK(file_is(page, "old page\n"));
    CHECK_INT_EQ(temp_dirs(), 0);         /* the private folder is gone */
    CHECK(file_is(exe_dc, "dummy exe\n")); /* the build never started */
    CHECK(!app_restore_temp_test_patch(app)); /* no pending rollback */
    CHECK(file_is(page, "old page\n"));
    CHECK(dat_is_orig(0));

    free(app->edited_whiffs.v[0].file_path);
    app->edited_whiffs.n = 0;
    if (app->char_data->hit_data.n) app->char_data->hit_data.v[0].damage -= 5;
    if (app->bounce_rules.n) app->bounce_rules.v[0].height -= 7.0;
    app->bounce_dirty = app->dirty_src_c = false;
    free(missing);
    free(bounce_before);
    put_back_dats();
    end_app();
}

static bool rebuild_done(App *app)
{
    return !app_rebuild_running(app);
}

/* Simulate interruption without running or killing any real game: discard
 * only the in-memory journal handle, then reopen its durable manifest. */
static void test_restart_recovery(void)
{
    reset_files();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app) return;
    put_file(page, "old page\n");
    app->char_data->hit_data.v[0].damage += 5;
    char *err = NULL;
    CHECK(app_prepare_temp_test_patch(app, false, &err));
    CHECK(err == NULL);
    free(err);
    CHECK(!dat_is_orig(0));
    CHECK(app_test_pending(app));
    test_journal_free(app->test_backup);
    app->test_backup = NULL;
    app_mutation_end(app);
    CHECK(app_test_pending(app));
    CHECK(app_mutation_begin(app, "Test"));
    char *dir = test_journal_path(app);
    char *old = util_path_join(dir, "old.0");
    char *patched_page = read_all(page);
    CHECK(patched_page != NULL);
    put_file(page, "external edit\n");
    CHECK(!app_test_recover(app));
    CHECK(file_is(page, "external edit\n"));
    CHECK(app_test_pending(app));
    if (patched_page) put_file(page, patched_page);
    free(patched_page);
    put_file(old, "corrupt original\n");
    CHECK(!app_test_recover(app));
    CHECK(app_test_pending(app));
    CHECK(file_is(old, "corrupt original\n"));
    put_file(old, "old page\n");
    free(old);
    free(dir);
    CHECK(app_test_recover(app));
    app_mutation_end(app);
    CHECK(!app_test_pending(app));
    CHECK(dat_is_orig(0));
    CHECK(file_is(page, "old page\n"));
    CHECK_INT_EQ(temp_dirs(), 0);
    app->char_data->hit_data.v[0].damage -= 5; /* the edit goes back */
    end_app();
}

/* Writers must exclude one another, including through direct callbacks. */
static void test_rebuild_and_test_game_exclude_each_other(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    char *cmake = fake_cmake(0, true);
    app->rebuild_cmake = cmake;

    /* A rebuild runs; Test in Game must not patch or launch. */
    app_on_rebuild_exe(app);
    CHECK(app_rebuild_running(app));
    spawn.block = true;
    app_test_in_game(app);
    CHECK_INT_EQ(spawn.calls, 0);
    CHECK(!app_test_game_running(app));
    CHECK(dat_is_orig(0));
    CHECK(app_rebuild_running(app));
    CHECK_INT_EQ(msgs.count, 1);
    app_measure_movelist(app);
    CHECK_INT_EQ(msgs.count, 2);
    CHECK_STR_EQ(msgs.title[1], "Measure & Update Movelist");
    CHECK_STR_EQ(msgs.msg[1], "A rebuild is replacing mvc2dc.exe. Wait for it to finish, then measure.");
    put_file(release, "go\n");
    CHECK(spin_until(app, rebuild_done, 20000));
    CHECK_INT_EQ(msgs.count, 3);
    CHECK_STR_EQ(msgs.title[2], "Build Complete");
    CHECK(dat_is_orig(0));
    CHECK(file_is(exe_dc, "built exe\r\n")); /* no C edits: the test kept no EXE backup */

    /* A test game runs; Rebuild, Save and Measure are refused. */
    reset_files();
    msgs.count = 0;
    spawn_reset();
    spawn.block = true;
    app->char_data->hit_data.v[0].damage += 5;
    app_sync_hit_data_to_ui(app);
    app_test_in_game(app);
    CHECK(app_test_game_running(app));
    app_measure_movelist(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Measure & Update Movelist");
    CHECK_STR_EQ(msgs.msg[0], "Close the test game first: the measurement starts the game from the same folder.");
    CHECK(!app_measure_running(app));
    app_on_rebuild_exe(app);
    CHECK(!app_rebuild_running(app));
    CHECK(app_test_game_running(app));
    CHECK(!app_save_all(app));
    CHECK(!dat_is_orig(0));
    put_file(release, "go\n");
    CHECK(spin_until(app, rebuild_done, 20000));
    CHECK(spin_until(app, not_testing, 10000));
    CHECK(file_is(exe_dc, "dummy exe\n"));
    CHECK(dat_is_orig(0));
    CHECK_INT_EQ(temp_dirs(), 0);
    app->rebuild_cmake = NULL;
    app->char_data->hit_data.v[0].damage -= 5; /* the edit goes back */
    end_app();
    free(cmake);
}

/* ---- the temporary build as a job ---- */

/* an edit of src/pl_bounce.c's rules, so that the build stages a source into the live tree */
static void edit_bounce(App *app, double delta)
{
    CHECK(app->bounce_rules.n > 0);
    if (app->bounce_rules.n) app->bounce_rules.v[0].height += delta;
    app->bounce_dirty = app->dirty_src_c = delta > 0.0;
}

/* Test in Game with an unsaved source edit: the build runs on a job thread, so the call returns at once and the
 * window stays live; Save, Measure, Rebuild and a second Test are refused until the build ends; then the game starts
 * with the built mvc2dc.exe published and the live sources back to their saved bytes. */
static void test_the_test_build_runs_on_a_job_thread(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    char *bounce_before = read_all(bounce_src);
    CHECK(bounce_before != NULL);
    bounce_expect = bounce_before;
    edit_bounce(app, 7.0);
    char *cmake = fake_cmake(0, true);
    app->rebuild_cmake = cmake;
    app_test_in_game(app);
    CHECK(app->test_preparing);
    CHECK(app_test_build_running(app)); /* returned while the build waits for the release */
    CHECK_INT_EQ(spawn.calls, 0);
    CHECK_STR_EQ(button_text(app), "Preparing Test...");
    CHECK_STR_EQ(button_state(app), "disabled");
    CHECK_STR_EQ(menu_label(app), "Preparing Test...");
    CHECK_STR_EQ(menu_state(app), "disabled");
    CHECK_STR_EQ(status(app), "Building temporary test mvc2dc.exe (0:00)...");
    CHECK(bounce_before && !file_is(bounce_src, bounce_before)); /* the edited source is in the live tree */
    app_test_pump(app->tk, 600); /* the window is live: a few polls with their clock */
    CHECK(util_startswith(status(app), "Building temporary test mvc2dc.exe (0:0"));

    CHECK(!app_save_all(app));
    CHECK_STR_EQ(status(app), "Save refused: Test is still active.");
    app_measure_movelist(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Measure & Update Movelist");
    CHECK(util_startswith(msgs.msg[0], "Test in Game is building a temporary mvc2dc.exe"));
    CHECK(!app_measure_running(app));
    app_on_rebuild_exe(app);
    CHECK_INT_EQ(msgs.count, 2);
    CHECK_STR_EQ(msgs.title[1], "Rebuild EXE");
    CHECK(util_startswith(msgs.msg[1], "Test in Game is building a temporary mvc2dc.exe"));
    CHECK(!app_rebuild_running(app));
    app_test_in_game(app);
    CHECK_STR_EQ(status(app), "Test in Game is building its temporary mvc2dc.exe; press Cancel to stop the build.");
    CHECK_INT_EQ(spawn.calls, 0);
    CHECK(!app_load_char(app, 0x05, false)); /* no character switch either */
    CHECK_INT_EQ(app->char_id, 0x00);

    put_file(release, "go\n");
    CHECK(spin_until(app, not_preparing, 20000));
    CHECK_INT_EQ(spawn.calls, 1);
    CHECK_INT_EQ(msgs.count, 2);
    CHECK_STR_EQ(spawn.exe_text, "built exe\r\n"); /* the runtime was published before the launch */
    CHECK(spawn.bounce_same);                       /* and the live sources were back */
    CHECK(!app_test_build_running(app));
    char *out = app_output_text(app);
    CHECK(strstr(out, "Test build finished: ok.") != NULL);
    free(out);
    CHECK(spin_until(app, not_testing, 10000)); /* the stand-in game exits at once: the poll restores */
    CHECK(file_is(bounce_src, bounce_before));
    CHECK(file_is(exe_dc, "dummy exe\n"));
    CHECK(dat_is_orig(0));
    CHECK(!app_test_pending(app) && !app_mutation_busy(app));
    CHECK_INT_EQ(temp_dirs(), 0);
    CHECK_STR_EQ(button_text(app), "Test in Game");
    CHECK_STR_EQ(button_state(app), "normal");
    CHECK_STR_EQ(menu_state(app), "normal");

    edit_bounce(app, -7.0);
    app->rebuild_cmake = NULL;
    bounce_expect = NULL;
    free(bounce_before);
    free(cmake);
    end_app();
}

/* Test in Game with one table of src/pl_com.c edited alone (defect A1): the reverse beat rules, the chain switch or the
 * From rules, or the cancel rules (in src/rules/cancel_rules.h), with their flag and dirty_src_c, and no other table's
 * edit or staged source operation. The temporary build has the table in the root's src/pl_com.c (the cancel rules, in
 * their row file) while it builds (read back with the library's parser and compared with the editor's), and the file is
 * back to its saved bytes when the game has ended. */
typedef enum { ALONE_RBEAT, ALONE_CHAIN, ALONE_FROM, ALONE_CANCEL } AloneTable;

/* the table the root's src/pl_com.c holds now has the editor's rows (comment included) */
static bool com_holds_table(const App *app, AloneTable t)
{
    bool same = false;
    if (t == ALONE_RBEAT) {
        RbeatVec back = {0};
        c_data_parse_rbeat_rules(root, &back);
        same = back.n == app->rbeat_rules.n;
        for (size_t i = 0; same && i < back.n; i++)
            same = back.v[i].pl_type == app->rbeat_rules.v[i].pl_type && back.v[i].pct == app->rbeat_rules.v[i].pct &&
                   !strcmp(back.v[i].comment ? back.v[i].comment : "",
                           app->rbeat_rules.v[i].comment ? app->rbeat_rules.v[i].comment : "");
        c_data_rbeat_rules_free(&back);
    } else if (t == ALONE_CHAIN) {
        ChainOffVec back = {0};
        c_data_parse_chain_off_rules(root, &back);
        same = back.n == app->chain_off_rules.n;
        for (size_t i = 0; same && i < back.n; i++)
            same = back.v[i].pl_type == app->chain_off_rules.v[i].pl_type &&
                   !strcmp(back.v[i].comment ? back.v[i].comment : "",
                           app->chain_off_rules.v[i].comment ? app->chain_off_rules.v[i].comment : "");
        c_data_chain_off_rules_free(&back);
    } else if (t == ALONE_CANCEL) {
        CancelVec back = {0};
        c_data_parse_cancel_rules(root, &back);
        same = back.n == app->cancel_rules.n;
        for (size_t i = 0; same && i < back.n; i++)
            same = back.v[i].pl_type == app->cancel_rules.v[i].pl_type && back.v[i].move_id == app->cancel_rules.v[i].move_id &&
                   back.v[i].flags == app->cancel_rules.v[i].flags && back.v[i].vers == app->cancel_rules.v[i].vers;
        c_data_cancel_rules_free(&back);
    } else {
        NmlFromVec back = {0};
        c_data_parse_nml_from_rules(root, &back);
        same = back.n == app->from_rules.n;
        for (size_t i = 0; same && i < back.n; i++)
            same = back.v[i].pl_type == app->from_rules.v[i].pl_type && back.v[i].tgt == app->from_rules.v[i].tgt &&
                   back.v[i].dirs == app->from_rules.v[i].dirs && back.v[i].src == app->from_rules.v[i].src &&
                   !strcmp(back.v[i].comment ? back.v[i].comment : "",
                           app->from_rules.v[i].comment ? app->from_rules.v[i].comment : "");
        c_data_nml_from_rules_free(&back);
    }
    return same;
}

static void table_alone(AloneTable t, bool on)
{
    App *app = app_test_shared_get(0x00);
    if (!app) return;
    if (on) {
        if (t == ALONE_RBEAT) {
            RbeatRule r = {app->char_id, 70, util_xstrdup("Ryu reverse beat 70")};
            VEC_PUSH(&app->rbeat_rules, r);
        } else if (t == ALONE_CHAIN) {
            ChainOffRule r = {app->char_id, util_xstrdup("Ryu chains off")};
            VEC_PUSH(&app->chain_off_rules, r);
        } else if (t == ALONE_CANCEL) {
            CancelRule r = {app->char_id, 0, 2, 1 | 4, util_xstrdup("Ryu 5HP cancels"), 0};
            VEC_PUSH(&app->cancel_rules, r);
        } else {
            NmlFromRule r = {app->char_id, 2, 1, 0, util_xstrdup("Ryu: 5HP from 5LP")};
            VEC_PUSH(&app->from_rules, r);
        }
    } else if (t == ALONE_RBEAT && app->rbeat_rules.n) {
        free(app->rbeat_rules.v[--app->rbeat_rules.n].comment);
    } else if (t == ALONE_CHAIN && app->chain_off_rules.n) {
        free(app->chain_off_rules.v[--app->chain_off_rules.n].comment);
    } else if (t == ALONE_FROM && app->from_rules.n) {
        free(app->from_rules.v[--app->from_rules.n].comment);
    } else if (t == ALONE_CANCEL && app->cancel_rules.n) {
        free(app->cancel_rules.v[--app->cancel_rules.n].comment);
    }
    if (t == ALONE_RBEAT) app->rbeat_dirty = on;
    else if (t == ALONE_CANCEL) app->cancel_dirty = on;
    else if (t == ALONE_CHAIN) app->chain_dirty = on;
    else app->from_dirty = on;
    app->dirty_src_c = on;
}

static void test_one_table_of_pl_com_alone(AloneTable t)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    char *com_file = region_src(t == ALONE_CANCEL ? SRC_REGION_CANCEL_RULES
                                : t == ALONE_RBEAT ? SRC_REGION_REVERSE_BEAT
                                : t == ALONE_CHAIN ? SRC_REGION_CHAIN_RULES
                                                   : SRC_REGION_NML_FROM_RULES); /* the file the table is written into */
    char *com_before = read_all(com_file);
    CHECK(com_before != NULL);
    CHECK((t == ALONE_CANCEL || !app->cancel_dirty) && !app->bounce_dirty && !app->pds_dirty && !app->normal_whiff_dirty);
    table_alone(t, true);
    char *cmake = fake_cmake(0, true);
    app->rebuild_cmake = cmake;
    app_test_in_game(app);
    CHECK(app->test_preparing);
    CHECK(app_test_build_running(app));
    CHECK(com_before && !file_is(com_file, com_before)); /* the edited table is in the live tree while it builds */
    CHECK(com_holds_table(app, t));
    put_file(release, "go\n");
    CHECK(spin_until(app, not_preparing, 20000));
    CHECK_INT_EQ(spawn.calls, 1);
    CHECK(spin_until(app, not_testing, 10000));
    CHECK(file_is(com_file, com_before)); /* and the live file is back */
    free(com_file);
    CHECK(!app_test_pending(app) && !app_mutation_busy(app));
    CHECK_INT_EQ(temp_dirs(), 0);
    table_alone(t, false);
    app->rebuild_cmake = NULL;
    free(com_before);
    free(cmake);
    end_app();
}

static void test_a_reverse_beat_edit_alone_reaches_the_test_build(void)
{
    test_one_table_of_pl_com_alone(ALONE_RBEAT);
}

static void test_a_chain_edit_alone_reaches_the_test_build(void)
{
    test_one_table_of_pl_com_alone(ALONE_CHAIN);
}

static void test_a_from_edit_alone_reaches_the_test_build(void)
{
    test_one_table_of_pl_com_alone(ALONE_FROM);
}

/* the cancel rules live in a file of their own (src/rules/cancel_rules.h): it is the one the build has edited */
static void test_a_cancel_edit_alone_reaches_the_test_build(void)
{
    test_one_table_of_pl_com_alone(ALONE_CANCEL);
}

/* Test in Game with a staged shot speed: the temporary build has the new literal in the shot file (src/shl00_00.c of
  * the test root, a small file of one literal speed, through a stage opened on the test root as the editor's own) while
 * it builds, and the file is back to its bytes when the game has ended. */
static void test_the_test_build_has_a_staged_shot_speed(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    static const char *const shot_text = "void shl00_00_quill( PLAYER_WORK *ew )\r\n{\r\n\tew->spd.x = 3.0f ;\r\n}\r\n";
    put_file(shot_src, shot_text);
    SrcStage *own = app->src_stage, *st = util_xcalloc(1, sizeof *st);
    SrcPatchErr e = {0};
    bool opened = src_stage_open(st, root, 0x00, &e);
    CHECK(opened);
    src_patch_err_free(&e);
    if (!opened) {
        free(st);
        end_app();
        return;
    }
    app->src_stage = st;
    app_capture_baseline(app);
    SrcOp op = SRC_OP("shot", "shl00_00:shl00_00_quill:x:0");
    op.has_value = true;
    op.value = CHAR_PROPS_FLOAT(4.0);
    op.has_old = true;
    op.old = 3.0;
    StrList w = {0};
    CHECK(src_stage_apply(st, &op, &w, &e));
    CHECK_INT_EQ(w.n, 1);
    strlist_free(&w);
    src_patch_err_free(&e);
    app->dirty_src_c = true;
    char *cmake = fake_cmake(0, true); /* the build waits for the release: the live tree is the build's meanwhile */
    app->rebuild_cmake = cmake;
    app_test_in_game(app);
    CHECK(app_test_build_running(app));
    char *built = read_all(shot_src);
    CHECK(built && strstr(built, "\tew->spd.x = 4.0f ;\r\n")); /* the build has the staged literal */
    free(built);
    put_file(release, "go\n");
    CHECK(spin_until(app, not_preparing, 20000));
    CHECK_INT_EQ(spawn.calls, 1);
    CHECK(spin_until(app, not_testing, 10000));
    CHECK(file_is(shot_src, shot_text)); /* and the live file is back */
    CHECK_INT_EQ(temp_dirs(), 0);
    app->dirty_src_c = false;
    app->rebuild_cmake = NULL;
    free(cmake);
    app->src_stage = own;
    src_stage_close(st);
    free(st);
    DeleteFileA(shot_src);
    app_test_shared_taint(); /* the baseline was taken on the test root's stage */
    end_app();
}

/* A failing test build: every file is restored, the box is short and points to the Output pane, which has the
 * result line, and nothing starts. */
static void test_a_failed_test_build_restores_everything_and_reports(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    char *bounce_before = read_all(bounce_src);
    CHECK(bounce_before != NULL);
    edit_bounce(app, 7.0);
    char *cmake = fake_cmake(2, false);
    app->rebuild_cmake = cmake;
    put_file(page, "old page\n");
    app_test_in_game(app);
    CHECK(spin_until(app, not_preparing, 20000));
    CHECK_INT_EQ(spawn.calls, 0);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Test in Game");
    CHECK(util_startswith(msgs.msg[0], "Temporary build failed: cmake --build failed.\n\n"));
    CHECK(util_endswith(msgs.msg[0], "The whole output is in the Output pane."));
    CHECK_STR_EQ(status(app), "Test build failed; restored original files (see error dialog).");
    CHECK(!app_output_folded(app));
    char *out = app_output_text(app);
    CHECK(strstr(out, "Test build finished: failed.") != NULL);
    free(out);
    fold_group_set_folded(app->output_fold, true, true);
    CHECK(file_is(bounce_src, bounce_before));
    CHECK(file_is(page, "old page\n"));
    CHECK(file_is(exe_dc, "dummy exe\n"));
    CHECK(dat_is_orig(0));
    CHECK(!app_test_pending(app) && !app_mutation_busy(app));
    CHECK(app->test_backup == NULL && app->test_prep == NULL && app->test_proc == NULL);
    CHECK_INT_EQ(temp_dirs(), 0);
    CHECK_STR_EQ(button_text(app), "Test in Game");
    CHECK_STR_EQ(button_state(app), "normal");

    edit_bounce(app, -7.0);
    app->rebuild_cmake = NULL;
    free(bounce_before);
    free(cmake);
    end_app();
}

/* A test build stopped with Cancel: the failure path without a box (every file restored, nothing started), and the
 * status and the pane say cancelled. */
static void test_a_cancelled_test_build_restores_without_a_box(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    char *bounce_before = read_all(bounce_src);
    CHECK(bounce_before != NULL);
    edit_bounce(app, 7.0);
    char *cmake = fake_cmake(0, true);
    app->rebuild_cmake = cmake;
    app_test_in_game(app);
    CHECK(app_test_build_running(app));
    TKC(app->tk, "winfo", "manager", app->btn_job_cancel);
    CHECK_STR_EQ(tkc_result(app->tk), "pack");
    Sleep(300); /* cmake --build's waiting child runs */
    app_jobs_cancel(app);
    CHECK(spin_until(app, not_preparing, 20000));
    CHECK_INT_EQ(spawn.calls, 0);
    CHECK_INT_EQ(msgs.count, 0);
    CHECK_STR_EQ(status(app), "Test build cancelled; restored original files.");
    char *out = app_output_text(app);
    CHECK(strstr(out, "Test build finished: cancelled.") != NULL);
    free(out);
    CHECK(file_is(bounce_src, bounce_before));
    CHECK(file_is(exe_dc, "dummy exe\n"));
    CHECK(dat_is_orig(0));
    CHECK(!app_test_pending(app) && !app_mutation_busy(app));
    CHECK_INT_EQ(temp_dirs(), 0);
    CHECK_STR_EQ(button_text(app), "Test in Game");
    CHECK_STR_EQ(button_state(app), "normal");
    TKC(app->tk, "winfo", "manager", app->btn_job_cancel);
    CHECK_STR_EQ(tkc_result(app->tk), "");

    edit_bounce(app, -7.0);
    app->rebuild_cmake = NULL;
    free(bounce_before);
    free(cmake);
    end_app();
}

/* The editor closed during the test build: Close is refused with a box that names the build; a teardown anyway
 * (app_free) abandons the job without restoring under it, so the journal stays on disk and the next start's recovery
 * puts every file back once the build has ended. Private editor: the test closes it. */
static void test_closing_during_the_test_build_keeps_the_journal(void)
{
    reset_files();
    spawn_reset();
    int errors = 0;
    App *app = open_private(&errors);
    CHECK(app != NULL);
    if (!app) return;
    char *bounce_before = read_all(bounce_src);
    CHECK(bounce_before != NULL);
    edit_bounce(app, 7.0);
    char *cmake = fake_cmake(0, true);
    app->rebuild_cmake = cmake;
    app_test_in_game(app);
    CHECK(app_test_build_running(app));
    app_on_close(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Test build running");
    CHECK_STR_EQ(msgs.msg[0], "Wait for Test in Game's temporary build to finish, or cancel it, before closing.");
    app_test_close(app, &errors);
    CHECK_INT_EQ(app_jobs_live_workers(), 1); /* abandoned, not joined or ended */
    App scratch = {0};
    scratch.repo_root = root;
    scratch.test_temp_parent = temp_parent;
    CHECK(test_journal_pending(&scratch));
    put_file(release, "go\n");
    ULONGLONG t0 = GetTickCount64();
    while (app_jobs_live_workers() && GetTickCount64() - t0 < 20000) Sleep(10);
    CHECK_INT_EQ(app_jobs_live_workers(), 0);
    CHECK_INT_EQ(spawn.calls, 0);
    TestJournal *j = test_journal_open(&scratch, false); /* the next start's recovery */
    CHECK(j != NULL);
    if (j) {
        CHECK(test_journal_restore(j, false, NULL));
        test_journal_free(j);
    }
    CHECK(!test_journal_pending(&scratch));
    CHECK(bounce_before && file_is(bounce_src, bounce_before));
    CHECK(file_is(exe_dc, "dummy exe\n"));
    CHECK(dat_is_orig(0));
    CHECK_INT_EQ(temp_dirs(), 0);
    free(bounce_before);
    free(cmake);
}

/* Test in Game starts the game in training on the loaded character: --training-char=XX with its id. */
static void test_test_in_game_starts_training_on_the_loaded_character(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x05);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    app_test_in_game(app);
    CHECK_INT_EQ(spawn.calls, 1);
    CHECK_INT_EQ(spawn.argc, 2);
    CHECK_STR_EQ(spawn.argv0, exe_dc);
    CHECK_STR_EQ(spawn.args, "--training-char=05");
    CHECK(spin_until(app, not_testing, 10000));
    CHECK(dat_is_orig(1));
    CHECK_INT_EQ(temp_dirs(), 0);
    end_app();
}

static void test_initialization_interruption(void)
{
    App app = {0};
    app.repo_root = root;
    app.test_temp_parent = temp_parent;
    char *pending = test_journal_path(&app);
    char *staging = fmt("%s.initializing.interrupted", pending);
    char *sentinel = util_path_join(staging, "manifest.tmp");
    CHECK(util_mkdirs(staging));
    put_file(sentinel, "incomplete manifest\n");
    CHECK(!test_journal_pending(&app));
    TestJournal *j = test_journal_open(&app, true);
    CHECK(j != NULL);
    CHECK(test_journal_pending(&app));
    if (j) {
        CHECK(test_journal_restore(j, false, NULL));
        test_journal_free(j);
    }
    CHECK(!test_journal_pending(&app));
    CHECK(file_is(sentinel, "incomplete manifest\n"));
    CHECK(DeleteFileA(sentinel));
    CHECK(RemoveDirectoryA(staging));

    /* An old unknown pending journal is still a blocker, never discarded. */
    CHECK(CreateDirectoryA(pending, NULL));
    CHECK(test_journal_pending(&app));
    j = test_journal_open(&app, true);
    CHECK(j == NULL);
    test_journal_free(j);
    j = test_journal_open(&app, false);
    CHECK(j == NULL);
    test_journal_free(j);
    CHECK(test_journal_pending(&app));
    CHECK(RemoveDirectoryA(pending));
    free(sentinel);
    free(staging);
    free(pending);
}

/* ---- Push Edits to Game ---- */

/* The fake game: the port's listener on loopback, its port in ROOT\ports\build-dist\mvc2_ipc.port. It keeps what
 * PL00_DAT.BIN and the page held when a message came, then answers (answer NULL: it stays silent). */
static struct {
    SOCKET sock;
    HANDLE thread;
    volatile LONG stop, count;
    const char *answer;
    char got[64];
    unsigned char *dat;
    size_t dat_len;
    char *page_text;
} game;

static DWORD WINAPI fake_game_run(void *arg)
{
    (void)arg;
    while (!game.stop) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(game.sock, &fds);
        struct timeval tv = {0, 20000};
        if (select(0, &fds, NULL, NULL, &tv) <= 0) continue;
        struct sockaddr_in src;
        int slen = sizeof src;
        char buf[64];
        int n = recvfrom(game.sock, buf, (int)sizeof buf - 1, 0, (struct sockaddr *)&src, &slen);
        if (n <= 0) continue;
        buf[n] = 0;
        snprintf(game.got, sizeof game.got, "%s", buf);
        char *p = dat_path(0x00);
        free(game.dat);
        game.dat = util_read_bytes(p, &game.dat_len);
        free(p);
        free(game.page_text);
        game.page_text = read_all(page);
        InterlockedIncrement(&game.count);
        if (game.answer)
            sendto(game.sock, game.answer, (int)strlen(game.answer), 0, (const struct sockaddr *)&src, slen);
    }
    return 0;
}

static char *port_path(void)
{
    return fmt("%s\\ports\\build-dist\\mvc2_ipc.port", root);
}

static void fake_game_start(void)
{
    WSADATA wsa;
    CHECK(WSAStartup(MAKEWORD(2, 2), &wsa) == 0);
    memset(&game, 0, sizeof game);
    game.answer = "RELOAD 00 OK: read again for 1 fighter; fight reset, save slots cleared";
    game.sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in sin;
    memset(&sin, 0, sizeof sin);
    sin.sin_family = AF_INET;
    sin.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int slen = sizeof sin;
    CHECK(bind(game.sock, (const struct sockaddr *)&sin, sizeof sin) == 0);
    CHECK(getsockname(game.sock, (struct sockaddr *)&sin, &slen) == 0);
    char *path = port_path();
    char text[16];
    snprintf(text, sizeof text, "%u\n", (unsigned)ntohs(sin.sin_port));
    put_file(path, text);
    free(path);
    game.thread = CreateThread(NULL, 0, fake_game_run, NULL, 0, NULL);
    CHECK(game.thread != NULL);
}

static void fake_game_end(void)
{
    InterlockedExchange(&game.stop, 1);
    WaitForSingleObject(game.thread, 10000);
    CloseHandle(game.thread);
    closesocket(game.sock);
    WSACleanup();
    free(game.dat);
    free(game.page_text);
    char *path = port_path();
    DeleteFileA(path);
    free(path);
}

static bool not_pushing(App *app)
{
    return !app_push_running(app);
}

static bool game_asked(App *app)
{
    (void)app;
    return game.count > 0;
}

static unsigned char *dat_bytes(size_t *n)
{
    char *p = dat_path(0x00);
    unsigned char *b = util_read_bytes(p, n);
    free(p);
    return b;
}

static bool dat_holds(const unsigned char *want, size_t want_len)
{
    size_t n = 0;
    unsigned char *b = dat_bytes(&n);
    bool same = b && want && n == want_len && !memcmp(b, want, n);
    free(b);
    return same;
}

static void push_and_wait(App *app)
{
    app_push_edits(app);
    CHECK(spin_until(app, not_pushing, 20000));
}

/* the attack row's damage changes by d, in the data and the form */
static void edit_damage(App *app, int d)
{
    app->char_data->hit_data.v[0].damage += d;
    app_sync_hit_data_to_ui(app);
}

#define PUSHED_STATUS "Pushed to the running game."

/* A push after a test replaces the published files again, and again, the message follows the replacement, and the
 * restore still gives the first originals: a page that was there, and one that was not. */
static void test_a_push_replaces_the_published_files_and_the_first_original_comes_back(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data || !app->char_data->hit_data.n) {
        if (app) end_app();
        return;
    }
    /* the saved baseline on the scratch root, as the editor has it on its repository: it holds PL00_DAT.BIN, which the
     * test publishes over, and a push must not take that for an outside change */
    SrcStage *own = app->src_stage, *st = util_xcalloc(1, sizeof *st);
    SrcPatchErr e = {0};
    bool opened = src_stage_open(st, root, 0x00, &e);
    CHECK(opened);
    src_patch_err_free(&e);
    if (!opened) {
        free(st);
        end_app();
        return;
    }
    app->src_stage = st;
    app_capture_baseline(app);
    fake_game_start();
    edit_damage(app, 5);
    for (int with_page = 1; with_page >= 0; with_page--) {
        DeleteFileA(release);
        if (with_page) put_file(page, "old page\n");
        else DeleteFileA(page);
        spawn.block = true;
        app_test_in_game(app);
        CHECK(app_test_game_running(app));
        size_t first_len = 0;
        unsigned char *first = dat_bytes(&first_len);
        CHECK(!dat_is_orig(0));

        edit_damage(app, 7);
        game.count = 0;
        push_and_wait(app);
        CHECK_STR_EQ(status(app), PUSHED_STATUS);
        CHECK_INT_EQ(game.count, 1);
        CHECK_STR_EQ(game.got, "RELOAD 00");
        CHECK(!dat_holds(first, first_len) && !dat_is_orig(0));
        CHECK(dat_holds(game.dat, game.dat_len)); /* the file was in place when the game was asked */
        CHECK(game.page_text && strcmp(game.page_text, "old page\n"));
        char *out = app_output_text(app);
        CHECK(strstr(out, "The game: RELOAD 00 OK: read again for 1 fighter") != NULL);
        free(out);

        edit_damage(app, -7); /* the edit undone: the third replacement is the first one's bytes */
        push_and_wait(app);
        CHECK_INT_EQ(game.count, 2);
        CHECK(dat_holds(first, first_len));
        CHECK(app_test_game_running(app));
        CHECK_STR_EQ(button_text(app), "Stop Test & Restore");

        edit_damage(app, 3);
        push_and_wait(app);
        app_test_in_game(app); /* stop and restore */
        CHECK(dat_is_orig(0));
        if (with_page) CHECK(file_is(page, "old page\n"));
        else CHECK(!util_file_exists(page));
        CHECK(!app_test_pending(app) && !app_mutation_busy(app));
        CHECK_INT_EQ(temp_dirs(), 0);
        edit_damage(app, -3);
        free(first);
    }
    edit_damage(app, -5);
    fake_game_end();
    put_file(release, "go\n");
    app->src_stage = own;
    src_stage_close(st);
    free(st);
    app_test_shared_taint(); /* the baseline was taken on the test root's stage */
    end_app();
}

static DWORD WINAPI close_later(void *arg)
{
    Sleep(600);
    CloseHandle((HANDLE)arg);
    return 0;
}

/* The replace waits while Windows refuses it and gives up after two seconds; a refusal of the game, a file changed
 * outside the editor and a missing port file are reported; a test stopped under a waiting push restores. */
static void test_a_push_that_cannot_complete_says_why_and_keeps_the_originals(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data || !app->char_data->hit_data.n) {
        if (app) end_app();
        return;
    }
    edit_damage(app, 5);
    spawn.block = true;
    put_file(page, "old page\n");
    app_test_in_game(app);
    CHECK(app_test_game_running(app));
    size_t first_len = 0;
    unsigned char *first = dat_bytes(&first_len);
    edit_damage(app, 7);
    char *dat = dat_path(0x00);

    push_and_wait(app); /* no port file: the game has not said where it listens */
    CHECK(util_startswith(status(app), "Push Edits to Game failed: the game has not said where it listens"));

    fake_game_start();
    /* held without delete sharing, as the game holds a file it reads: let go after 600 ms */
    HANDLE held = CreateFileA(dat, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(held != INVALID_HANDLE_VALUE);
    HANDLE closer = CreateThread(NULL, 0, close_later, held, 0, NULL);
    push_and_wait(app);
    CHECK_STR_EQ(status(app), PUSHED_STATUS);
    WaitForSingleObject(closer, 5000);
    CloseHandle(closer);

    edit_damage(app, 1);
    held = CreateFileA(dat, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(held != INVALID_HANDLE_VALUE);
    game.count = 0;
    push_and_wait(app);
    CHECK(util_startswith(status(app), "Push Edits to Game failed: Windows refused to replace "));
    CHECK_INT_EQ(game.count, 0); /* the game is not asked to read a file that did not change */
    CloseHandle(held);

    game.answer = "RELOAD 00 NO: the game is paused";
    push_and_wait(app);
    CHECK_STR_EQ(status(app), "Push Edits to Game failed: RELOAD 00 NO: the game is paused");

    size_t pushed_len = 0;
    unsigned char *pushed = dat_bytes(&pushed_len);
    put_file(dat, "external edit\n");
    push_and_wait(app);
    CHECK(util_startswith(status(app), "Push Edits to Game failed: ") &&
          strstr(status(app), "was changed outside the editor"));
    CHECK(file_is(dat, "external edit\n"));
    CHECK(pushed && util_write_bytes(dat, pushed, pushed_len));
    free(pushed);

    game.answer = NULL; /* silent: the push waits */
    game.count = 0;
    app_push_edits(app);
    CHECK(app_push_running(app));
    CHECK_STR_EQ(status(app), "Pushing edits to the running game...");
    app_push_edits(app);
    CHECK_STR_EQ(status(app), "Push Edits to Game: a push is already running; its result comes in the status line.");
    CHECK(spin_until(app, game_asked, 10000));
    CHECK(app_push_running(app));
    app_test_in_game(app); /* Stop Test & Restore under the waiting push */
    CHECK(!app_push_running(app));
    CHECK_STR_EQ(status(app), "Stopped test game and restored original files (unsaved changes remain in editor).");
    CHECK(dat_is_orig(0));
    CHECK(file_is(page, "old page\n"));
    CHECK(!app_test_pending(app) && !app_mutation_busy(app));
    CHECK_INT_EQ(temp_dirs(), 0);

    fold_group_set_folded(app->output_fold, true, true); /* the failures opened the Output pane */
    edit_damage(app, -13);
    free(dat);
    free(first);
    fake_game_end();
    put_file(release, "go\n");
    end_app();
}

/* No game running gives the reason and offers Test in Game; so does a game that has ended. */
static void test_a_push_with_no_test_game_offers_test_in_game(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    static const char *const why = "Push Edits to Game: no game started by Test in Game is running.";
    app_push_edits(app);
    CHECK_STR_EQ(status(app), why);
    CHECK(app_cannot_offered(app));
    TKC(app->tk, app->cannot_btn, "cget", "-text");
    CHECK_STR_EQ(tkc_result(app->tk), "Test in Game");
    CHECK_INT_EQ(spawn.calls, 0);
    CHECK(dat_is_orig(0));
    CHECK(!app_test_pending(app) && !app_mutation_busy(app));
    spawn.block = true;
    app_cannot_press(app); /* the way out */
    CHECK_INT_EQ(spawn.calls, 1);
    CHECK(app_test_game_running(app));
    app_test_in_game(app);

    start_ended_test(app);
    app_push_edits(app);
    CHECK_STR_EQ(status(app), why);
    CHECK(!app_push_running(app));
    CHECK(spin_until(app, not_testing, 10000));
    CHECK(dat_is_orig(0));
    CHECK_INT_EQ(temp_dirs(), 0);
    CHECK_INT_EQ(msgs.count, 0);
    put_file(release, "go\n");
    end_app();
}

/* An edit that needs a compile is named and not pushed; a game built with it takes the data edits again, until the
 * source edits change once more, also by being undone. */
static void test_a_push_of_an_edit_that_needs_a_compile_is_refused(void)
{
    reset_files();
    spawn_reset();
    App *app = open_app(0x00);
    CHECK(app != NULL);
    if (!app || !app->char_data) {
        if (app) end_app();
        return;
    }
    fake_game_start();
    char *cmake = fake_cmake(0, true);
    app->rebuild_cmake = cmake;
    spawn.block = true;
    app_test_in_game(app); /* no edits: no build */
    CHECK(app_test_game_running(app));
    size_t first_len = 0;
    unsigned char *first = dat_bytes(&first_len);

    edit_bounce(app, 7.0);
    app_push_edits(app);
    CHECK(!app_push_running(app));
    CHECK(util_startswith(status(app), "Push Edits to Game sends data edits only, and these need a compile: "));
    CHECK(strstr(status(app), "bounce") && util_endswith(status(app), ". Test in Game builds them."));
    CHECK(dat_holds(first, first_len));
    CHECK_INT_EQ(game.count, 0);
    CHECK(app_cannot_offered(app));
    TKC(app->tk, app->cannot_btn, "cget", "-text");
    CHECK_STR_EQ(tkc_result(app->tk), "Restart Test in Game");

    app_cannot_press(app); /* stops the game and starts a test with a build */
    CHECK(app_test_build_running(app));
    app_push_edits(app);
    CHECK_STR_EQ(status(app), "Push Edits to Game: Test in Game is still preparing its game; push once it has started.");
    put_file(release, "go\n");
    CHECK(spin_until(app, not_preparing, 20000));
    CHECK_INT_EQ(spawn.calls, 2);
    CHECK(spin_until(app, not_testing, 10000)); /* the stand-in ends once released: the poll restores */
    DeleteFileA(release);

    free(cmake);
    cmake = fake_cmake(0, false);
    app->rebuild_cmake = cmake;
    app_test_in_game(app); /* built with the bounce edit */
    CHECK(spin_until(app, not_preparing, 20000));
    CHECK(app_test_game_running(app));
    push_and_wait(app);
    CHECK_STR_EQ(status(app), PUSHED_STATUS);
    CHECK_INT_EQ(game.count, 1);

    edit_bounce(app, -7.0); /* the edit the game holds is undone */
    app_push_edits(app);
    CHECK(strstr(status(app), "need a compile: undone: ") != NULL);
    CHECK_INT_EQ(game.count, 1);

    app_test_in_game(app);
    CHECK(dat_is_orig(0));
    CHECK_INT_EQ(temp_dirs(), 0);
    CHECK_INT_EQ(msgs.count, 0);
    app->rebuild_cmake = NULL;
    free(cmake);
    free(first);
    fake_game_end();
    put_file(release, "go\n");
    end_app();
}

void suite_app_test_game(void)
{
    if (is_helper(__argc, __argv)) tg_helper(__argc, __argv);
    if (!setup_root()) {
        CHECK(0);
        return;
    }
    editor_data_set_tool_argv(refuse_tool, NULL); /* this suite measures nothing */
    test_30_test_in_game_shows_the_edited_page_and_restores_the_old_one();
    test_34_test_in_game_page_shows_an_unsaved_rename_and_leaves_the_file_alone();
    test_31_test_in_game_launches_the_dreamcast_exe();
    test_a_test_root_never_starts_the_real_game();
    test_test_game_restore_on_build_launch_stop_and_exit();
    test_a_second_press_after_the_game_ended_restores_first();
    test_test_game_prepare_exception_state();
    test_restart_recovery();
    test_initialization_interruption();
    test_rebuild_and_test_game_exclude_each_other();
    test_the_test_build_runs_on_a_job_thread();
    test_a_reverse_beat_edit_alone_reaches_the_test_build();
    test_a_chain_edit_alone_reaches_the_test_build();
    test_a_from_edit_alone_reaches_the_test_build();
    test_a_cancel_edit_alone_reaches_the_test_build();
    test_the_test_build_has_a_staged_shot_speed();
    test_a_failed_test_build_restores_everything_and_reports();
    test_a_cancelled_test_build_restores_without_a_box();
    test_a_push_replaces_the_published_files_and_the_first_original_comes_back();
    test_a_push_that_cannot_complete_says_why_and_keeps_the_originals();
    test_a_push_with_no_test_game_offers_test_in_game();
    test_a_push_of_an_edit_that_needs_a_compile_is_refused();
    test_test_in_game_starts_training_on_the_loaded_character(); /* pl05: the case after it needs no load */
    test_08_strider_moves_sync_undo_discard(); /* pl05, last: the editor loaded pl00 itself, so pl00 costs no load */
    app_test_shared_close();
    test_closing_the_editor_while_the_game_runs_restores_the_files();
    test_closing_during_the_test_build_keeps_the_journal();
    put_file(release, "go\n");
    put_back_dats();
    for (int k = 0; k < 2; k++) free(orig_dat[k]);
    editor_data_set_tool_argv(NULL, NULL);
    CHECK_INT_EQ(refused, 0); /* no test reached for the real cmake, the measurer or the game */
}
