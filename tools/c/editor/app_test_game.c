/* Test in Game: all temporary writes are covered by a persistent recovery journal.
 * The editor holds the repository mutation guard until the child has exited and
 * the original bytes have been restored. Never discard an unresolved journal.
 *
 * With unsaved source, table or assist edits (or a rebuild due) the preparation has three phases: on the Tk thread
 * the data is patched and the edited sources are staged into the live tree through the journal (prep_start); the
 * build runs as a job of app_jobs.c, into the journal's private prefix, while the button reads "Preparing Test..."
 * and test_preparing and the "Test" mutation stay held; the poll that takes its result calls app_test_build_done,
 * which publishes the runtime files, puts the live sources back and starts the game, or restores everything and
 * reports (a failed build: a short box and the Output pane; a cancel: one status line). Edits made during the build
 * do not go into that test. The editor torn down during the build abandons it (app_test_build_abandoned): the
 * journal stays on disk for the next start's recovery. app_prepare_temp_test_patch keeps the whole preparation, the
 * build included, on the calling thread (the tests use it). The game starts as mvc2dc.exe --training-char=XX.
 *
 * Push Edits to Game (app_push_edits) sends the data edits to that running game: the DAT (from the journal's original)
 * and the movelist page are composed on the Tk thread into the journal's folder, a job of app_jobs.c replaces the
 * published files through the journal and sends RELOAD XX (lib/game_reload.c). An edit that needs a compile and that
 * the running game was not built with (test_built_edits) is refused. A restore ends a push first (app_push_settle). */
#include "app_test_journal.h"
#include "game_reload.h"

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

typedef struct AppTestPrep {
    App *app;
    char *root, *dat, *install;
    char *error;
    SrcStage prepared;
    StrList source_paths;
    bool include_sources, build_ok;
    bool needs_build; /* the sources are staged in the live tree: the build, then build_finish, are due */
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
    app_push_settle(app); /* its worker writes through the same journal */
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

/* The loaded character's four parts, compiled and put in a copy of from (a PLxx_DAT.BIN), written at out. */
static void compile_dat(const CharSourceData *cd, const char *from, const char *out)
{
    size_t n[4];
    uint8_t *parts[4];
    parts[0] = c_data_compile_char_bin(cd, &n[0]);
    parts[1] = c_data_compile_frame_box_bin(cd->frame_boxes.v, cd->frame_boxes.n, &n[1]);
    parts[2] = c_data_compile_hit_box_bin(cd->hit_boxes.v, cd->hit_boxes.n, &n[2]);
    parts[3] = c_data_compile_hit_data_bin(cd->hit_data.v, cd->hit_data.n, 128, &n[3]);
    char err[1024] = "";
    int64_t written = pl_dat_patch_pl_dat(from, (PlSlice){parts[0], n[0]}, (PlSlice){parts[1], n[1]},
                                          (PlSlice){parts[2], n[2]}, (PlSlice){parts[3], n[3]}, out, err, sizeof err);
    for (size_t i = 0; i < 4; i++) free(parts[i]);
    if (written < 0) util_die("%s", err);
}

static void patch_dat(Prep *p)
{
    test_journal_record(p->app->test_backup, p->dat);
    char *scratch = util_path_join(test_journal_dir(p->app->test_backup), "dat.tmp");
    compile_dat(p->app->char_data, p->dat, scratch);
    test_journal_replace(p->app->test_backup, scratch, p->dat);
    free(scratch);
}

/* The lines of the unsaved edits a push cannot send, the compiled game holding them: the rules and tables of src/, the
 * staged source operations, and an unnamed area other than the data's and the page's. */
static StrList compile_edits(App *app)
{
    StrList out = {0};
    app_changes_invalidate(app);
    const AppChangeVec *v = app_changes(app);
    for (size_t i = 0; i < v->n; i++) {
        const AppChange *ch = &v->v[i];
        bool compile = (ch->kind >= APP_CH_BOUNCE && ch->kind <= APP_CH_SOURCE) ||
                       (ch->kind == APP_CH_OTHER && strcmp(ch->place, "character data") &&
                        strcmp(ch->place, "movelist page"));
        if (compile) strlist_push(&out, ch->line);
    }
    return out;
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

/* Phase 1 of a source build, on the Tk thread: stage the edited sources into a mirror and publish them into the live
 * tree through the journal. The build itself is due after it (p->needs_build). */
static void build_stage(Prep *p)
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
    if (app->cancel_dirty || app->rbeat_dirty || app->chain_dirty || app->from_dirty) stage_source(p, "src\\pl_com.c");
    if (app->pds_dirty) stage_source(p, "src\\pl_pds.c");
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
        StrList files = src_stage_files_at(p->root, app->char_id); /* the shot files too */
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
    if (app->pds_dirty && !c_data_save_pds(p->prepared.mirror, &app->pds_data))
        util_die("Could not write temporary PDS rules");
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
    if (app->game_root && !app->rebuild_cmake)
        util_die("RuntimeError: game_root is a test root and rebuild_cmake is not set; cmake was not run");
    p->needs_build = true;
}

/* Phase 2 on the Tk thread, for app_prepare_temp_test_patch only (Test in Game runs it as a job). */
static void build_here(Prep *p)
{
    App *app = p->app;
    app_set_status(app, "Building temporary test mvc2dc.exe (C files will be restored)...");
    TKC(app->tk, "update", "idletasks");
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
}

/* Phase 3 of a successful build, on the Tk thread: check the installed mvc2dc.exe, publish the runtime files through
 * the journal, and put the live sources back. */
static void build_finish(void *ctx)
{
    Prep *p = ctx;
    char *runtime = util_path_join(p->install, "mvc2dc.exe");
    DWORD attr = GetFileAttributesA(runtime);
    free(runtime);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
        p->error = util_xstrdup("Temporary installation did not produce mvc2dc.exe.");
        return;
    }
    publish_runtime(p, "", false);
    if (!test_journal_restore(p->app->test_backup, true, &p->error)) return;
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
    strlist_free(&app->test_built_edits);
    if (p->include_sources && (app->dirty_src_c || app_rebuild_needed(app))) {
        app->test_built_edits = compile_edits(app); /* edits made during the build do not go into this game */
        build_stage(p);
        return;
    }
    p->build_ok = true;
}

static void prep_free(Prep *p)
{
    free(p->error);
    free(p->root);
    free(p->dat);
    free(p->install);
    if (p->prepared.mirror) src_stage_close(&p->prepared);
    strlist_free(&p->source_paths);
    free(p);
}

/* The preparation failed: what it wrote is restored (or the mutation released), and p is freed. *err (when err is
 * not NULL) gets die, else p's error. */
static void prep_fail(Prep *p, const char *die, char **err)
{
    App *app = p->app;
    if (err) *err = util_xstrdup(die ? die : p->error ? p->error : "Temporary test preparation failed.");
    app->test_preparing = false;
    if (app_test_pending(app)) restore(app, true);
    else app_mutation_end(app);
    prep_free(p);
}

/* Phase 1: takes the "Test" mutation, sets test_preparing, and patches the data (and stages the sources when a build
 * is due). NULL when it failed, with everything restored and *err set (left NULL when nothing could start). Else the
 * preparation, still preparing: ready (build_ok) or waiting for its build (needs_build). */
static Prep *prep_start(App *app, bool include_src_c, char **err)
{
    if (err) *err = NULL;
    if (!app->char_data || app->test_preparing || app->test_proc) return NULL;
    if (app_test_pending(app) && !restore(app, true)) {
        if (err) *err = util_xstrdup("Could not restore files from previous test.");
        return NULL;
    }
    if (!app_mutation_begin(app, "Test")) {
        if (err) *err = util_xstrdup("Another repository operation is active.");
        return NULL;
    }
    Prep *p = util_xcalloc(1, sizeof *p);
    p->app = app;
    p->include_sources = include_src_c;
    char *die = NULL;
    app->test_preparing = true;
    bool done = run_caught(prepare_body, p, &die);
    if (done && !p->error && (p->build_ok || p->needs_build)) return p;
    prep_fail(p, die, err);
    free(die);
    return NULL;
}

bool app_prepare_temp_test_patch(App *app, bool include_src_c, char **err)
{
    Prep *p = prep_start(app, include_src_c, err);
    if (!p) return false;
    if (p->needs_build) {
        char *die = NULL;
        build_here(p);
        if (!p->error) run_caught(build_finish, p, &die);
        if (die || p->error || !p->build_ok) {
            prep_fail(p, die, err);
            free(die);
            return false;
        }
    }
    app->test_preparing = false;
    prep_free(p);
    return true;
}

bool app_restore_temp_test_patch(App *app)
{
    app_keep_clear(app); /* the restore puts files of the repository back */
    return !app->test_preparing && restore(app, true);
}

/* The Test in Game button and its two menu entries (the second one is F5's, its label ends in " (second key)"):
 * "Test in Game", "Stop Test & Restore" (kept until the child has actually exited), or "Preparing Test..." and disabled
 * while the temporary build runs. */
typedef enum { TEST_IDLE, TEST_RUNNING, TEST_PREPARING } TestButton;

static void set_test_button(App *app, TestButton state)
{
    Tkc *tk = app->tk;
    const char *text = state == TEST_RUNNING ? "Stop Test & Restore" : state == TEST_PREPARING ? "Preparing Test..."
                                                                                              : "Test in Game";
    const char *enabled = state == TEST_PREPARING ? "disabled" : "normal";
    if (app->btn_test_game) TKC(tk, app->btn_test_game, "configure", "-text", text, "-state", enabled);
    static const char *const entries[2][2] = {{"test_game", ""}, {"test_game_alt", " (second key)"}};
    for (int i = 0; i < 2; i++) {
        const char *menu = NULL;
        int index = 0;
        if (!app_menu_entry(app, entries[i][0], &menu, &index)) continue;
        char num[16], label[48];
        snprintf(num, sizeof num, "%d", index);
        snprintf(label, sizeof label, "%s%s", text, entries[i][1]);
        TKC(tk, menu, "entryconfigure", num, "-label", label, "-state", enabled);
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
    set_test_button(app, TEST_IDLE);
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

/* Starts the prepared game: mvc2dc.exe from the game root's ports/build-dist, which then holds the patched files, with
 * --training-char=XX, so that it boots into training with the loaded character as player 1's point (a character not on
 * the select grid stays at training's character select). A launch that fails restores the files. */
static void launch(App *app)
{
    char *root = game_root(app);
    char *dist = fmt("%s\\ports\\build-dist", root);
    char *exe = fmt("%s\\mvc2dc.exe", dist);
    free(root);
    char training[32];
    snprintf(training, sizeof training, "--training-char=%02x", app->char_id & 0xff);
    const char *argv[2] = {exe, training};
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
        started = (app->test_spawn ? app->test_spawn : proc_spawn)(argv, 2, &opt, child, &perr, &winerr);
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
    set_test_button(app, TEST_RUNNING);
    app_set_status(app, "Testing unsaved changes in mvc2dc.exe (C files untouched; will auto-restore when game closes).");
    free(exe);
    free(dist);
    tkc_after(app->tk, &app->test_after_id, 250, poll_test, app);
}

void app_test_in_game(App *app)
{
    if (!app->char_data) return;
    if (app->test_prep) {
        app_set_status(app, "Test in Game is building its temporary mvc2dc.exe; press Cancel to stop the build.");
        return;
    }
    if (app->test_preparing) return;
    if (app_test_game_running(app)) {
        if (!stop_child(app)) {
            app_set_status(app, "Test game has not exited; restore refused.");
            return;
        }
        tkc_after_cancel(app->tk, &app->test_after_id);
        close_child(app);
        set_test_button(app, TEST_IDLE);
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
    char *exe = fmt("%s\\ports\\build-dist\\mvc2dc.exe", root);
    free(root);
    if (!util_file_exists(exe)) {
        char *msg = fmt("Could not find %s.\nBuild the PC port first.", exe);
        tkc_msg_error(app->tk, NULL, "Test in Game", msg);
        free(msg);
        free(exe);
        return;
    }
    free(exe);
    if (!app->no_active_hit_data && !app_on_hit_data_changed(app)) {
        tkc_msg_error(app->tk, NULL, "Test in Game", "Correct invalid hit data fields before testing.");
        return;
    }
    char *err = NULL;
    Prep *p = prep_start(app, true, &err);
    if (!p) {
        tkc_msg_error(app->tk, NULL, "Test in Game", err && err[0] ? err : "Failed to prepare temporary test build.");
        free(err);
        return;
    }
    if (p->needs_build) {
        /* phase 2 runs on a job thread; test_preparing and the "Test" mutation stay until app_test_build_done */
        app->test_prep = p;
        set_test_button(app, TEST_PREPARING);
        if (!app_start_test_build(app, p->root, p->install)) {
            app->test_prep = NULL;
            prep_fail(p, NULL, NULL);
            set_test_button(app, TEST_IDLE);
        }
        return;
    }
    app->test_preparing = false;
    prep_free(p);
    launch(app);
}

void app_test_build_done(App *app, bool ok, bool cancelled, const char *msg)
{
    Prep *p = app->test_prep;
    if (!p) return;
    app->test_prep = NULL;
    char *die = NULL;
    if (ok) run_caught(build_finish, p, &die);
    if (ok && !die && !p->error && p->build_ok) {
        app->test_preparing = false;
        prep_free(p);
        set_test_button(app, TEST_IDLE);
        launch(app);
        return;
    }
    if (cancelled) { /* the failure path without a box */
        free(die);
        prep_fail(p, NULL, NULL);
        set_test_button(app, TEST_IDLE);
        app_set_status(app, "Test build cancelled; restored original files.");
        return;
    }
    char *text;
    if (!ok) {
        char *head = fmt("Temporary build failed: %s", msg ? msg : "");
        text = app_failed_build_text(head);
        free(head);
    } else {
        text = util_xstrdup(die ? die : p->error ? p->error : "Temporary test preparation failed.");
    }
    free(die);
    prep_fail(p, NULL, NULL);
    set_test_button(app, TEST_IDLE);
    if (!ok) app_output_show(app);
    app_set_status(app, "Test build failed; restored original files (see error dialog).");
    tkc_msg_error(app->tk, NULL, "Test in Game", text);
    free(text);
}

void app_test_build_abandoned(App *app)
{
    Prep *p = app->test_prep;
    if (!p) return;
    app->test_prep = NULL;
    app->test_preparing = false;
    test_journal_free(app->test_backup); /* the journal stays on disk: the next start restores from it */
    app->test_backup = NULL;
    if (owns_test(app)) app_mutation_end(app);
    prep_free(p);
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
    if (root_alive(app)) set_test_button(app, TEST_IDLE);
    restore(app, root_alive(app));
}

void app_test_game_free(App *app)
{
    if (!app) return;
    tkc_after_cancel(app->tk, &app->test_after_id);
    app_push_settle(app);
    strlist_free(&app->test_built_edits);
    if (app->test_prep) { /* the build job is abandoned (app_jobs_free): nothing is restored under it */
        fprintf(stderr, "Test build still running; original files retained in recovery journal.\n");
        app_test_build_abandoned(app);
    }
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

/* ---- Push Edits to Game ---- */

/* "Restart Test in Game": the running test is stopped and restored, then started again from the editor's data */
static void restart_test(App *app)
{
    app_test_in_game(app);
    if (!app->test_proc && !app_test_pending(app)) app_test_in_game(app);
}

static bool has_line(const StrList *list, const char *line)
{
    for (size_t i = 0; i < list->n; i++)
        if (!strcmp(list->v[i], line)) return true;
    return false;
}

/* The compile-needing edits of now that the game was not built with, then those it was built with that are undone;
 * three named, the rest counted. NULL when the two are the same; malloc'ed. */
static char *edits_differ(const StrList *built, const StrList *now)
{
    StrBuf sb;
    sb_init(&sb);
    size_t n = 0;
    for (int undone = 0; undone < 2; undone++) {
        const StrList *from = undone ? built : now, *in = undone ? now : built;
        for (size_t i = 0; i < from->n; i++) {
            if (has_line(in, from->v[i])) continue;
            if (n++ < 3) sb_printf(&sb, "%s%s%s", sb.len ? "; " : "", undone ? "undone: " : "", from->v[i]);
        }
    }
    if (n > 3) sb_printf(&sb, "; and %zu more", n - 3);
    if (n) return sb_take(&sb);
    sb_free(&sb);
    return NULL;
}

typedef struct {
    App *app;
    char *dat, *page, *dat_new, *page_new, *port_file, *error;
} Push;

static void push_free(Push *p)
{
    free(p->dat);
    free(p->page);
    free(p->dat_new);
    free(p->page_new);
    free(p->port_file);
    free(p->error);
}

/* The new DAT and page, composed into the journal's folder; nothing live is touched */
static void push_compose(void *ctx)
{
    Push *p = ctx;
    App *app = p->app;
    char *root = game_root(app);
    char *dist = fmt("%s\\ports\\build-dist", root);
    free(root);
    p->dat = fmt("%s\\disc\\PL%02X_DAT.BIN", dist, app->char_id);
    p->page = fmt("%s\\movelists\\char_%02x.ml", dist, app->char_id);
    p->port_file = game_reload_port_file(dist);
    free(dist);
    char *text = editor_data_render_temp_ml(app->repo_root, app->char_id, app->char_data, app->char_catalog,
                                            &app->bounce_rules, app->overrides, &p->error);
    if (!text) return;
    p->page_new = util_path_join(test_journal_dir(app->test_backup), "push_page.tmp");
    bool ok = util_write_bytes(p->page_new, text, strlen(text));
    free(text);
    if (!ok) util_die("Could not stage temporary movelist");
    char *original = test_journal_original(app->test_backup, p->dat);
    if (!original) {
        p->error = fmt("The test's journal has no original of %s.", p->dat);
        return;
    }
    p->dat_new = util_path_join(test_journal_dir(app->test_backup), "push_dat.tmp");
    compile_dat(app->char_data, original, p->dat_new);
    free(original);
}

/* why the push cannot start now (NULL: it can), with the way out in *label and *way. A push writes no source file, so the saved
 * baseline is not checked: it holds PLxx_DAT.BIN, which the running test has published over. */
static char *push_refusal(App *app, const char **label, AppWayFn *way)
{
    *label = NULL;
    *way = NULL;
    const char *other = app_push_running(app) ? "a push is already running; its result comes in the status line."
        : app->test_preparing ? "Test in Game is still preparing its game; push once it has started."
        : app_measure_running(app) ? "a measurement is running; wait for it to finish."
        : app_rebuild_running(app) ? "a rebuild is running; wait for it to finish."
        : NULL;
    if (other) return fmt("Push Edits to Game: %s", other);
    if (!app_test_game_running(app) || !app->test_backup) {
        *label = "Test in Game";
        *way = app_test_in_game;
        return util_xstrdup("Push Edits to Game: no game started by Test in Game is running.");
    }
    if (!app->no_active_hit_data && !app_on_hit_data_changed(app))
        return util_xstrdup("Push Edits to Game: correct the invalid hit data fields first.");
    StrList now = compile_edits(app);
    char *differ = edits_differ(&app->test_built_edits, &now);
    strlist_free(&now);
    if (!differ) return NULL;
    char *why = fmt("Push Edits to Game sends data edits only, and these need a compile: %s. Test in Game builds them.",
                    differ);
    free(differ);
    *label = "Restart Test in Game";
    *way = restart_test;
    return why;
}

void app_push_edits(App *app)
{
    if (!app->char_data) return;
    const char *label;
    AppWayFn way;
    char *why = push_refusal(app, &label, &way);
    if (why) {
        app_cannot(app, why, label, way, NULL);
        free(why);
        return;
    }
    Push p = {.app = app};
    char *die = NULL;
    if (!run_caught(push_compose, &p, &die) || p.error)
        app_report_error(app, "Push Edits to Game failed: %s", die ? die : p.error);
    else
        app_start_push_job(app, app->char_id, p.dat_new, p.dat, p.page_new, p.page, p.port_file);
    free(die);
    push_free(&p);
}
