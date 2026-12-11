/* Test in Game: all temporary writes are covered by a persistent recovery journal.
 * The editor holds the repository mutation guard until the child has exited and
 * the original bytes have been restored. Never discard an unresolved journal. */
#include "app_test_journal.h"

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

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

/* ---- a local recovery point (Tk thread only) ---- */

typedef struct Catch {
    jmp_buf jump;
    char *volatile msg; /* written by catch_hook after the setjmp and read after the longjmp: volatile keeps it defined */
    void (*old_hook)(const char *);
    struct Catch *prev;
} Catch;

static Catch *catch_top;

static void catch_hook(const char *msg)
{
    Catch *c = catch_top;
    free(c->msg);
    size_t n = strlen(msg) + 1;
    c->msg = malloc(n);
    if (c->msg) memcpy(c->msg, msg, n);
    longjmp(c->jump, 1);
}

typedef void (*CaughtFn)(void *ctx);

/* fn(ctx); false when it died, with the die's text in *msg (the caller's) */
static bool run_caught(CaughtFn fn, void *ctx, char **msg)
{
    Catch c;
    memset(&c, 0, sizeof c);
    c.old_hook = util_die_hook;
    c.prev = catch_top;
    catch_top = &c;
    util_die_hook = catch_hook;
    if (setjmp(c.jump)) {
        util_die_hook = c.old_hook;
        catch_top = c.prev;
        if (msg) *msg = c.msg ? c.msg : util_xstrdup("MemoryError");
        else free(c.msg);
        return false;
    }
    fn(ctx);
    util_die_hook = c.old_hook;
    catch_top = c.prev;
    if (msg) *msg = NULL;
    return true;
}

/* ---- files ---- */

/* str(Path(p).resolve()) as far as the messages need it: the full path with backslashes; malloc'ed */
static char *full_path(const char *p)
{
    char buf[MAX_PATH * 4];
    DWORD n = GetFullPathNameA(p, (DWORD)sizeof buf, buf, NULL);
    if (!n || n >= sizeof buf) return util_replace(p, "/", "\\");
    return util_xstrdup(buf);
}

static char *game_root(const App *app)
{
    return full_path(app->game_root ? app->game_root : app->repo_root);
}

typedef struct {
    App *app;
    char *root, *dat, *install;
    char *error;
    uint8_t *parts[4];
    SrcStage prepared;
    StrList source_paths;
    bool include_sources, build_ok;
} Prep;

static bool root_alive(App *app)
{
    return app->tk && TKC_TRY(app->tk, "winfo", "exists", ".") && !strcmp(tkc_result(app->tk), "1");
}

bool app_test_pending(const App *app)
{
    return app->test_backup != NULL || test_journal_pending(app);
}

bool app_test_recover(App *app)
{
    if (!test_journal_pending(app)) return true;
    TestJournal *j = test_journal_open(app, false);
    char *err = NULL;
    bool ok = j && test_journal_restore(j, false, &err);
    if (!ok) {
        char *path = test_journal_path(app);
        char *msg = fmt("%s\nKeep the recovery journal at %s.", err ? err : "Cannot read temporary test journal.", path);
        tkc_msg_error(app->tk, NULL, "Test recovery required", msg);
        free(path);
        free(msg);
    }
    test_journal_free(j);
    free(err);
    return ok;
}

static bool owns_test(const App *app)
{
    return app->mutation_operation && !strcmp(app->mutation_operation, "Test");
}

static bool restore(App *app, bool ui)
{
    if (app->test_proc && !proc_poll(app->test_proc)) return false;
    if (!app->test_backup && !test_journal_pending(app)) {
        if (owns_test(app)) app_mutation_end(app);
        return false;
    }
    if (!owns_test(app) && !app_mutation_begin(app, "Test")) return false;
    if (!app->test_backup) app->test_backup = test_journal_open(app, false);
    char *err = NULL;
    bool ok = app->test_backup && test_journal_restore(app->test_backup, false, &err);
    if (ok) {
        test_journal_free(app->test_backup);
        app->test_backup = NULL;
        app_mutation_end(app);
    } else {
        const char *msg = err ? err : "Could not read temporary test journal.";
        if (ui && root_alive(app)) app_report_error(app, "%s", msg);
        else fprintf(stderr, "%s\n", msg);
    }
    free(err);
    return ok;
}

static void stage_source(Prep *p, const char *relative)
{
    char *joined = util_path_join(p->root, relative);
    char *path = full_path(joined);
    free(joined);
    for (size_t i = 0; i < p->source_paths.n; i++) {
        if (!_stricmp(p->source_paths.v[i], path)) { free(path); return; }
    }
    test_journal_record(p->app->test_backup, path);
    strlist_push(&p->source_paths, path);
    joined = util_path_join(p->prepared.mirror, relative);
    char *dst = full_path(joined);
    free(joined);
    char *parent = util_xstrdup(dst), *slash = strrchr(parent, '\\');
    if (slash) *slash = 0;
    bool ok = util_mkdirs(parent) && (!util_file_exists(path) || CopyFileA(path, dst, FALSE));
    free(parent);
    free(dst);
    free(path);
    if (!ok) util_die("Cannot stage temporary source %s", relative);
}

/* Whiff entries are owned by the loaded character, but scratch game roots
 * must never direct a writer back into the source checkout. */
static char *whiff_path(const Prep *p, const char *path)
{
    char *absolute = full_path(path);
    char *base = full_path(p->app->repo_root);
    size_t n = strlen(base);
    if (strlen(absolute) > n && !_strnicmp(absolute, base, n) && absolute[n] == '\\') {
        char *mapped = util_path_join(p->root, absolute + n + 1);
        free(absolute);
        absolute = mapped;
    }
    free(base);
    return absolute;
}

static void patch_dat(Prep *p)
{
    const CharSourceData *cd = p->app->char_data;
    size_t n[4];
    p->parts[0] = c_data_compile_char_bin(cd, &n[0]);
    p->parts[1] = c_data_compile_frame_box_bin(cd->frame_boxes.v, cd->frame_boxes.n, &n[1]);
    p->parts[2] = c_data_compile_hit_box_bin(cd->hit_boxes.v, cd->hit_boxes.n, &n[2]);
    p->parts[3] = c_data_compile_hit_data_bin(cd->hit_data.v, cd->hit_data.n, 128, &n[3]);
    char err[1024] = "";
    test_journal_record(p->app->test_backup, p->dat);
    char *scratch = util_path_join(test_journal_dir(p->app->test_backup), "dat.tmp");
    if (pl_dat_patch_pl_dat(p->dat, (PlSlice){p->parts[0], n[0]}, (PlSlice){p->parts[1], n[1]},
                           (PlSlice){p->parts[2], n[2]}, (PlSlice){p->parts[3], n[3]}, scratch, err, sizeof err) < 0) {
        free(scratch);
        util_die("%s", err);
    }
    test_journal_replace(p->app->test_backup, scratch, p->dat);
    free(scratch);
}

/* Install to the journal's private prefix. Only publish runtime binaries and
 * patch modules; never overwrite user config, unrelated movelists or discs. */
static void publish_runtime(Prep *p, const char *relative, bool patch_tree)
{
    char *dir = util_path_join(p->install, relative);
    char *pattern = util_path_join(dir, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    free(pattern);
    free(dir);
    if (h == INVALID_HANDLE_VALUE) util_die("Missing temporary installation");
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
            FindClose(h);
            util_die("Unexpected reparse point in temporary installation");
        }
        char *rel = relative[0] ? util_path_join(relative, fd.cFileName) : util_xstrdup(fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (patch_tree || !_stricmp(fd.cFileName, "patches")) publish_runtime(p, rel, true);
        } else if (patch_tree || util_endswith(fd.cFileName, ".exe") || util_endswith(fd.cFileName, ".dll")) {
            char *from = util_path_join(p->install, rel);
            char *dist = util_path_join(p->root, "ports/build-dist");
            char *to = util_path_join(dist, rel);
            test_journal_replace(p->app->test_backup, from, to);
            free(from);
            free(dist);
            free(to);
        }
        free(rel);
    } while (FindNextFileA(h, &fd));
    DWORD e = GetLastError();
    FindClose(h);
    if (e != ERROR_NO_MORE_FILES) util_die("Cannot enumerate temporary installation");
}

static void build_sources(Prep *p)
{
    App *app = p->app;
    SrcPatchErr setup = {0};
    if (!src_stage_open(&p->prepared, p->root, app->char_id, &setup)) {
        p->error = fmt("Cannot prepare temporary source mirror: %s", setup.msg ? setup.msg : "");
        src_patch_err_free(&setup);
        return;
    }
    src_patch_err_free(&setup);
    if (app->bounce_dirty) stage_source(p, "src\\pl_bounce.c");
    if (app->cancel_dirty) stage_source(p, "src\\pl_com.c");
    if (app->normal_whiff_dirty) stage_source(p, "src\\pl_act.c");
    for (size_t i = 0; i < app->edited_whiffs.n; i++) {
        char *path = whiff_path(p, app->edited_whiffs.v[i].entry->file_path);
        size_t rootlen = strlen(p->root);
        if (strlen(path) <= rootlen || _strnicmp(path, p->root, rootlen) || path[rootlen] != '\\') {
            free(path);
            util_die("Invalid temporary whiff destination");
        }
        stage_source(p, path + rootlen + 1);
        free(path);
    }
    if (app->src_stage && app->src_stage->ops.n) {
        StrList files = src_stage_stage_files(app->char_id);
        for (size_t i = 0; i < files.n; i++) stage_source(p, files.v[i]);
        strlist_free(&files);
    }
    for (size_t i = 0; app->src_stage && i < app->src_stage->ops.n; i++) {
        StrList written = {0};
        SrcPatchErr err = {0};
        bool ok = src_stage_run_op(p->prepared.mirror, app->char_id, &app->src_stage->ops.v[i].op, &written, &err);
        strlist_free(&written);
        if (!ok) {
            p->error = fmt("%s: %s", err.type ? err.type : "Source edit", err.msg ? err.msg : "");
            src_patch_err_free(&err);
            return;
        }
        src_patch_err_free(&err);
    }
    if (app->bounce_dirty && !c_data_save_bounce_rules(p->prepared.mirror, app->bounce_rules.v, app->bounce_rules.n))
        util_die("Could not write temporary bounce rules");
    if (app->cancel_dirty && !c_data_save_cancel_rules(p->prepared.mirror, app->cancel_rules.v, app->cancel_rules.n))
        util_die("Could not write temporary cancel rules");
    if (app->rbeat_dirty && !c_data_save_rbeat_rules(p->prepared.mirror, app->rbeat_rules.v, app->rbeat_rules.n))
        util_die("Could not write temporary reverse beat rules");
    if (app->chain_dirty && !c_data_save_chain_off_rules(p->prepared.mirror, app->chain_off_rules.v, app->chain_off_rules.n))
        util_die("Could not write temporary chain rules");
    if (app->from_dirty && !c_data_save_nml_from_rules(p->prepared.mirror, app->from_rules.v, app->from_rules.n))
        util_die("Could not write temporary from rules");
    if (app->normal_whiff_dirty && !c_data_save_atck_gauge_tbl(p->prepared.mirror, app->atck_gauge_tbl.v, app->atck_gauge_tbl.n))
        util_die("Could not write temporary gauge table");
    for (size_t i = 0; i < app->edited_whiffs.n; i++) {
        AppEditedWhiff *edit = &app->edited_whiffs.v[i];
        WhiffGaugeEntry copy = *edit->entry;
        char *live = whiff_path(p, copy.file_path);
        copy.file_path = util_path_join(p->prepared.mirror, live + strlen(p->root) + 1);
        free(live);
        bool ok = c_data_save_whiff_gauge_entry(&copy, edit->amount);
        free(copy.file_path);
        if (!ok) util_die("Could not write temporary whiff gauge entry");
    }
    for (size_t i = 0; i < p->source_paths.n; i++) {
        const char *live = p->source_paths.v[i];
        char *staged = util_path_join(p->prepared.mirror, live + strlen(p->root) + 1);
        if (util_file_exists(staged)) test_journal_replace(app->test_backup, staged, live);
        free(staged);
    }
    app_set_status(app, "Building temporary test mvc2dc.exe (C files will be restored)...");
    TKC(app->tk, "update", "idletasks");
    if (app->game_root && !app->rebuild_cmake)
        util_die("RuntimeError: game_root is a test root and rebuild_cmake is not set; cmake was not run");
    BackupGitErr err = {0};
    char *msg = NULL;
    bool ok = false;
    if (!backup_git_rebuild_pc_port_to(p->root, app->rebuild_cmake, p->install, &ok, &msg, &err)) {
        p->error = fmt("%s: %s", err.type ? err.type : "Build error", err.msg ? err.msg : "");
        backup_git_err_free(&err);
        free(msg);
        return;
    }
    if (!ok) p->error = fmt("Temporary build failed:\n%s", msg ? msg : "");
    free(msg);
    if (!ok) return;
    char *runtime = util_path_join(p->install, "mvc2dc.exe");
    DWORD attr = GetFileAttributesA(runtime);
    free(runtime);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
        p->error = util_xstrdup("Temporary installation did not produce mvc2dc.exe.");
        return;
    }
    publish_runtime(p, "", false);
    p->build_ok = true;
}

static void prepare_body(void *ctx)
{
    Prep *p = ctx;
    App *app = p->app;
    if (!app_source_baseline_matches(app)) {
        p->error = util_xstrdup("Source files changed outside the editor. Reload before testing.");
        return;
    }
    p->root = game_root(app);
    p->dat = fmt("%s\\ports\\build-dist\\disc\\PL%02X_DAT.BIN", p->root, app->char_id);
    if (!util_file_exists(p->dat)) {
        p->error = fmt("Could not find %s.", p->dat);
        return;
    }
    app->test_backup = test_journal_open(app, true);
    if (!app->test_backup) util_die("Cannot create temporary test recovery journal");
    p->install = util_path_join(test_journal_dir(app->test_backup), "installed");
    char *page = fmt("%s\\ports\\build-dist\\movelists\\char_%02x.ml", p->root, app->char_id);
    test_journal_record(app->test_backup, page);
    char *text = editor_data_render_temp_ml(app->repo_root, app->char_id, app->char_data, app->char_catalog,
                                            &app->bounce_rules, app->overrides, &p->error);
    if (!text) {
        free(page);
        return;
    }
    char *scratch = util_path_join(test_journal_dir(app->test_backup), "page.tmp");
    bool ok = util_write_bytes(scratch, text, strlen(text));
    free(text);
    if (!ok) util_die("Could not stage temporary movelist");
    test_journal_replace(app->test_backup, scratch, page);
    free(scratch);
    free(page);
    patch_dat(p);
    if (p->include_sources && (app->dirty_src_c || app_rebuild_needed(app))) {
        build_sources(p);
        if (!p->build_ok) return;
        if (!test_journal_restore(app->test_backup, true, &p->error)) return;
    }
    p->build_ok = true;
}

bool app_prepare_temp_test_patch(App *app, bool include_src_c, char **err)
{
    if (err) *err = NULL;
    if (!app->char_data || app->test_preparing || app->test_proc) return false;
    if (app_test_pending(app) && !restore(app, true)) {
        if (err) *err = util_xstrdup("Could not restore files from previous test.");
        return false;
    }
    if (!app_mutation_begin(app, "Test")) {
        if (err) *err = util_xstrdup("Another repository operation is active.");
        return false;
    }
    Prep preparation = {0};
    Prep *p = &preparation;
    p->app = app;
    p->include_sources = include_src_c;
    char *die = NULL;
    app->test_preparing = true;
    bool done = run_caught(prepare_body, p, &die);
    app->test_preparing = false;
    bool ok = done && p->build_ok && !p->error;
    if (!ok) {
        if (err) *err = util_xstrdup(die ? die : p->error ? p->error : "Temporary test preparation failed.");
        if (app_test_pending(app)) restore(app, true);
        else app_mutation_end(app);
    }
    free(die);
    free(p->error);
    free(p->root);
    free(p->dat);
    free(p->install);
    for (size_t i = 0; i < 4; i++) free(p->parts[i]);
    if (p->prepared.mirror) src_stage_close(&p->prepared);
    strlist_free(&p->source_paths);
    return ok;
}

bool app_restore_temp_test_patch(App *app)
{
    app_keep_clear(app); /* the restore puts files of the repository back */
    return !app->test_preparing && restore(app, true);
}

/* Keep the Stop label until the child has actually exited. */
static void set_test_button(App *app, bool running)
{
    Tkc *tk = app->tk;
    const char *text = running ? "Stop Test & Restore" : "Test in Game";
    if (app->btn_test_game) TKC(tk, app->btn_test_game, "configure", "-text", text);
    const char *menu = NULL;
    int index = 0;
    if (app_menu_entry(app, "test_game", &menu, &index)) {
        char num[16];
        snprintf(num, sizeof num, "%d", index);
        TKC(tk, menu, "entryconfigure", num, "-label", text);
    }
}

static void close_child(App *app)
{
    if (!app->test_proc) return;
    proc_close(app->test_proc);
    free(app->test_proc);
    app->test_proc = NULL;
}


static bool stop_child(App *app)
{
    if (!app->test_proc || proc_poll(app->test_proc)) return true;
    proc_kill(app->test_proc);
    return proc_wait(app->test_proc, 3000);
}

bool app_test_game_running(App *app)
{
    return app->test_proc && !proc_poll(app->test_proc);
}

static bool end_ended_test(App *app)
{
    if (app_test_game_running(app)) return false;
    bool had_proc = app->test_proc != NULL;
    close_child(app);
    set_test_button(app, false);
    if (!restore(app, true)) return false;
    app_set_status(app, had_proc
        ? "Test game closed; restored original PLXX_DAT.BIN (unsaved edits kept in editor)."
        : "Restored original files from previous test (unsaved edits kept in editor).");
    return true;
}

static void poll_test(void *ctx)
{
    App *app = ctx;
    if (!app->test_proc) return;
    if (!proc_poll(app->test_proc)) {
        tkc_after(app->tk, &app->test_after_id, 250, poll_test, app);
        return;
    }
    end_ended_test(app);
}

void app_test_in_game(App *app)
{
    if (!app->char_data || app->test_preparing) return;
    if (app_test_game_running(app)) {
        if (!stop_child(app)) {
            app_set_status(app, "Test game has not exited; restore refused.");
            return;
        }
        tkc_after_cancel(app->tk, &app->test_after_id);
        close_child(app);
        set_test_button(app, false);
        if (restore(app, true))
            app_set_status(app, "Stopped test game and restored original files (unsaved changes remain in editor).");
        return;
    }
    if (app->test_proc || app_test_pending(app)) {
        tkc_after_cancel(app->tk, &app->test_after_id);
        if (!end_ended_test(app)) return;
    }
    if (app_measure_running(app)) {
        tkc_msg_error(app->tk, NULL, "Test in Game",
                      "A measurement is running in the game folder. Wait for it to finish, then test.");
        return;
    }
    char *root = game_root(app);
    /* PLXX_DAT.BIN edits and the training movelist exist only in the Dreamcast program */
    char *dist = fmt("%s\\ports\\build-dist", root);
    char *exe = fmt("%s\\mvc2dc.exe", dist);
    free(root);
    if (!util_file_exists(exe)) {
        char *msg = fmt("Could not find %s.\nBuild the PC port first.", exe);
        tkc_msg_error(app->tk, NULL, "Test in Game", msg);
        free(msg);
        free(exe);
        free(dist);
        return;
    }
    if (!app->no_active_hit_data && !app_on_hit_data_changed(app)) {
        tkc_msg_error(app->tk, NULL, "Test in Game", "Correct invalid hit data fields before testing.");
        free(exe);
        free(dist);
        return;
    }
    char *err = NULL;
    if (!app_prepare_temp_test_patch(app, true, &err)) {
        tkc_msg_error(app->tk, NULL, "Test in Game", err && err[0] ? err : "Failed to prepare temporary test build.");
        free(err);
        free(exe);
        free(dist);
        return;
    }
    const char *argv[1] = {exe};
    ProcSpawnOptions opt;
    memset(&opt, 0, sizeof opt);
    opt.cwd = dist;
    opt.show_window = -1;
    opt.std_nul = false;
    opt.kill_tree_on_close = true;
    ProcChild *child = util_xcalloc(1, sizeof *child);
    char *perr = NULL;
    unsigned long winerr = 0;
    bool started = false;
    if (app->game_root && !app->test_spawn) /* a test root never starts the real game */
        perr = util_xstrdup("game_root is a test root and test_spawn is not set; nothing was started");
    else
        started = (app->test_spawn ? app->test_spawn : proc_spawn)(argv, 1, &opt, child, &perr, &winerr);
    if (!started) {
        free(child);
        char *msg = fmt("Failed to launch mvc2dc.exe:\n%s", perr ? perr : "");
        free(perr);
        free(exe);
        free(dist);
        restore(app, true);
        tkc_msg_error(app->tk, NULL, "Test in Game", msg);
        free(msg);
        return;
    }
    free(perr);
    app->test_proc = child;
    set_test_button(app, true);
    char *status = util_xstrdup("Testing unsaved changes in mvc2dc.exe (C files untouched; will auto-restore when game closes).");
    app_set_status(app, status);
    free(status);
    free(exe);
    free(dist);
    tkc_after(app->tk, &app->test_after_id, 250, poll_test, app);
}

void app_stop_test_for_close(App *app)
{
    if (app->test_preparing || (!app->test_proc && !app_test_pending(app))) return;
    if (!stop_child(app)) {
        if (root_alive(app)) app_set_status(app, "Test game has not exited; restore refused.");
        return;
    }
    tkc_after_cancel(app->tk, &app->test_after_id);
    close_child(app);
    if (root_alive(app)) set_test_button(app, false);
    restore(app, root_alive(app));
}

void app_test_game_free(App *app)
{
    if (!app) return;
    tkc_after_cancel(app->tk, &app->test_after_id);
    if (stop_child(app)) {
        close_child(app);
        if (app->test_backup) restore(app, false);
    } else {
        fprintf(stderr, "Test game still running; original files retained in recovery journal.\n");
        close_child(app);
    }
    test_journal_free(app->test_backup);
    app->test_backup = NULL;
}
