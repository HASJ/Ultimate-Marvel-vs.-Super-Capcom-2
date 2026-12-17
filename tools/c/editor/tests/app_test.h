/* Shared fixtures for the Move workspace suites. The runner puts the source mirrors under test_tmp(). */
#ifndef MVC2EDITOR_APP_TEST_H
#define MVC2EDITOR_APP_TEST_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "app.h"
#include "fold_group.h"
#include "key_event_fixture.h"
#include "test.h"

static inline void app_test_on_error(void *ctx, const char *msg)
{
    int *errors = ctx;
    (*errors)++;
    fprintf(stderr, "app_test: callback died: %s\n", msg);
}

static inline TkcMsgResult app_test_answer_no(void *ctx, TkcMsgKind kind, const char *parent, const char *title,
                                              const char *msg)
{
    (void)ctx;
    (void)parent;
    (void)title;
    (void)msg;
    return kind == TKC_MSG_YESNOCANCEL ? TKC_MSG_CANCEL : kind == TKC_MSG_YESNO ? TKC_MSG_NO : TKC_MSG_OK;
}

static inline Tkc *app_test_open_tk(int *errors)
{
    *errors = 0;
    char *err = NULL;
    Tkc *tk = key_event_open_tk(&err);
    if (!tk) {
        fprintf(stderr, "app_test: Tk did not start: %s\n", err ? err : "?");
        free(err);
        return NULL;
    }
    tkc_set_error_handler(tk, app_test_on_error, errors);
    tkc_set_msg_hook(tk, app_test_answer_no, NULL);
    return tk;
}

static inline bool app_test_dark(void)
{
    return true;
}

static inline App *app_test_open_app(Tkc *tk)
{
    bool (*saved_theme)(void) = app_theme_uses_dark;
    app_theme_uses_dark = app_test_dark;
    App *app = app_new(tk, test_root());
    app_theme_uses_dark = saved_theme;
    return app;
}

/* app_test_open_app on char_id: the one character the window loads (app_new loads 00) */
static inline App *app_test_open_app_on(Tkc *tk, int char_id)
{
    bool (*saved_theme)(void) = app_theme_uses_dark;
    app_theme_uses_dark = app_test_dark;
    App *app = app_new_with_char(tk, test_root(), char_id);
    app_theme_uses_dark = saved_theme;
    return app;
}

/* errors must live until app_test_close. NULL means Tk could not start. */
static inline App *app_test_open(int *errors)
{
    Tkc *tk = app_test_open_tk(errors);
    return tk ? app_test_open_app(tk) : NULL;
}

static inline bool app_test_load_char(App *app, int char_id)
{
    bool loaded = app_load_char(app, char_id, false);
    if (!loaded) fprintf(stderr, "app_test: %s\n", tkc_var_get(app->tk, app->var_status));
    CHECK(loaded);
    return loaded;
}

static inline bool app_test_pick_state(App *app, int64_t group, int64_t anim)
{
    bool picked = app_jump_to_state(app, group, anim, true);
    if (!picked) fprintf(stderr, "app_test: no state (%lld, %lld)\n", (long long)group, (long long)anim);
    CHECK(picked);
    return picked;
}

/* The same editor key as app->em_by_key (from state_groups_editor_key). */
static inline const EdMove *app_test_pick_move(App *app, const char *key)
{
    SmapVal value;
    bool found = smap_get(&app->em_by_key, key, &value);
    if (!found) fprintf(stderr, "app_test: no editor move %s\n", key);
    CHECK(found);
    if (!found) return NULL;
    const EdMove *move = value.p;
    app_pick_editor_move(app, move);
    CHECK(app->current_editor_move == move);
    return move;
}

/* One fake clock per suite translation unit. Each read advances by the configured step. */
typedef struct {
    double (*saved)(void);
    double next, step;
} AppTestClock;

static inline AppTestClock *app_test_clock_state(void)
{
    static AppTestClock clock;
    return &clock;
}

static inline double app_test_clock_read(void)
{
    AppTestClock *clock = app_test_clock_state();
    double now = clock->next;
    clock->next += clock->step;
    return now;
}

static inline void app_test_clock_set(double t)
{
    AppTestClock *clock = app_test_clock_state();
    if (app_clock != app_test_clock_read) clock->saved = app_clock;
    clock->next = t;
    clock->step = 0.0;
    app_clock = app_test_clock_read;
}

static inline void app_test_clock_step(double dt)
{
    app_test_clock_state()->step = dt;
}

/* As app_run_gui after its main loop: the root is destroyed first, so that every widget's <Destroy> callback runs
 * while the App is alive and frees what the widget owns; then the App, then the bridge. */
static inline void app_test_close(App *app, int *errors)
{
    Tkc *tk = app->tk;
    if (TKC_TRY(tk, "winfo", "exists", ".") && !strcmp(tkc_result(tk), "1")) tkc_destroy(tk, ".");
    app_free(app);
    tkc_free(tk);
    if (app_clock == app_test_clock_read) app_clock = app_test_clock_state()->saved;
    CHECK_INT_EQ(*errors, 0);
}

/* ---- one editor per suite ----
 *
 * Building the window costs seconds (about a thousand ttk widgets) and so does each app_load_char (about 500 widgets and
 * the character's sources), so a suite opens ONE editor and every test borrows it:
 *
 *     OPEN(id):  App *app = app_test_shared_get(id);     CHECK(app != NULL); if (!app) return;
 *     the test:  as before, on app
 *     the end:   app_test_shared_end();                  (where app_test_close(app, &errors) stood, REQUIRE's too)
 *     suite end: app_test_shared_close();                (once, after the last test: destroys the editor)
 *
 * The editor lives in key_event_fixture.c, one per thread (a Tcl interpreter belongs to the thread that made it: a suite
 * run on a private desktop's thread, key_event_suite, has its own). app_test_shared_close, at the end of each suite,
 * destroys it (the root, then the App, then the bridge, as app_test_close; the Tk error counter checked), so every suite
 * starts on a new window; app_test_shared_destroy does the same inside a suite whose next test needs a fresh Tk root. An
 * editor of the main thread still open when the process exits (a suite that ended early) is destroyed then (atexit).
 *
 * app_test_shared_get opens the editor on first use, on char_id itself (app_new_with_char: the one load), and loads
 * char_id only when the editor shows another character or the last test left it unclean; a test that only reads costs no
 * load. The characters it keeps for switches (MVC2_EDITOR_KEEP, default 40: char_keep.h) are 4 in a run that does all
 * its suites in one process (the 32-bit memory checks of the --jobs 1 run hold), 16 in a parallel child (runner.c: its
 * scratch folder is <run>/job<k>), unless the environment says otherwise.
 * app_test_shared_end checks the Tk error counter (and resets it) and puts back what a test may have replaced (the
 * message hook, tool argv, game_root, rebuild_cmake, test_spawn, app_clock). Then, unless the test called
 * app_test_shared_taint(), it brings the editor back to the loaded state the cheap way: when the data differ from the
 * baseline (app_recompute_dirty compares char_data, bounce, cancel, gauge and whiff edits with it, so edits made
 * straight on char_data show too) it calls app_restore_snapshot(app, app->saved_baseline), what Undo All does, in
 * milliseconds where a reload takes seconds. If the editor is still not clean after that (an unsaved area, a pending
 * source edit, playback, a preview, a worker thread, an open Go-to or Help window) it is tainted: the next get reloads
 * the character with app_load_char(app, id, false). A clean editor also forgets its undo and redo steps, so the next
 * test starts at depth 0.
 *
 * What the checks cannot see: the editor's own source mirror (a test that writes into app->src_stage->mirror, or
 * points the stage at another root), widgets a test destroys, and ui variables a test leaves changed. The first two
 * call app_test_shared_taint() (the next get reloads) or keep a private app_test_open; the last a test puts back
 * itself (a test that types into a spinbox or flips a checkbox restores the variable before it ends). A test that
 * points app->repo_root at a fixture puts it back with app_test_rebind_root. Keep a private open for a test about
 * app_new/app_free/closing, state remembered between runs, the theme at start, a failed load, or anything that leaves
 * Tk state you cannot put back, and say why in a comment on the test. */
typedef struct {
    App *app;
    int errors;
    bool tainted;
    const char *game_root, *rebuild_cmake;
    __typeof__(((App *)0)->test_spawn) test_spawn;
} AppTestShared;

/* key_event_fixture.c: this thread's shared editor */
AppTestShared *app_test_shared_state(void);
/* key_event_fixture.c: destroys this thread's editor when the process exits (the main thread's; once) */
void app_test_shared_at_exit(void (*destroy)(void));
/* key_event_fixture.c: whether this thread runs a key_event_suite */
bool key_event_on_private_desktop(void);

/* The next app_test_shared_get reloads the character, whatever the checks of app_test_shared_end say. */
static inline void app_test_shared_taint(void)
{
    app_test_shared_state()->tainted = true;
}

/* A parallel child of the runner: its scratch folder is <run folder>/job<k> (runner.c, run_parallel). */
static inline bool app_test_parallel_child(void)
{
    const char *tmp = test_tmp();
    const char *base = tmp + strlen(tmp);
    while (base > tmp && base[-1] != '\\' && base[-1] != '/') base--;
    if (strncmp(base, "job", 3) || !base[3]) return false;
    for (const char *p = base + 3; *p; p++)
        if (*p < '0' || *p > '9') return false;
    return true;
}

/* As app_test_close, for the shared editor: the root, the App, the bridge; the error counter checked. The next
 * app_test_shared_get builds a new one. */
static inline void app_test_shared_destroy(void)
{
    AppTestShared *s = app_test_shared_state();
    if (!s->app) return;
    App *app = s->app;
    s->app = NULL;
    s->tainted = false;
    app_test_close(app, &s->errors);
    s->errors = 0;
}

/* NULL (after a failed CHECK) when the editor did not open or char_id did not load. */
static inline App *app_test_shared_get(int char_id)
{
    AppTestShared *s = app_test_shared_state();
    if (!s->app) {
        /* the editor keeps recently shown characters (MVC2_EDITOR_KEEP, default 40: char_keep.h); the many tests that load
         * characters one after another need only a few: 4 in a run of every suite in one process, whose 32-bit memory
         * must hold the whole run, 16 in a parallel child, which runs a share of the suites */
        if (!getenv("MVC2_EDITOR_KEEP")) _putenv(app_test_parallel_child() ? "MVC2_EDITOR_KEEP=16" : "MVC2_EDITOR_KEEP=4");
        Tkc *tk = app_test_open_tk(&s->errors);
        s->app = tk ? app_test_open_app_on(tk, char_id) : NULL;
        CHECK(s->app != NULL);
        if (!s->app) return NULL;
        if (!key_event_on_private_desktop()) app_test_shared_at_exit(app_test_shared_destroy);
        s->game_root = s->app->game_root;
        s->rebuild_cmake = s->app->rebuild_cmake;
        s->test_spawn = s->app->test_spawn;
        s->tainted = false;
    }
    App *app = s->app;
    if (s->tainted || app->char_id != char_id || !app->char_data) {
        s->tainted = false;
        if (!app_test_load_char(app, char_id)) {
            s->tainted = true;
            return NULL;
        }
    }
    return app;
}

static inline bool app_test_shared_unclean(App *app)
{
    if (!app->char_data) return true;
    app_recompute_dirty(app);
    StrList areas = app_unsaved_areas(app);
    bool dirty = areas.n != 0;
    strlist_free(&areas);
    if (app->goto_win) tkc_destroy(app->tk, app->goto_win);
    if (app->help_win) tkc_destroy(app->tk, app->help_win);
    return dirty || app->dirty_data || app->dirty_src_c || app->bounce_dirty || app->cancel_dirty ||
           app->normal_whiff_dirty || app->edited_whiffs.n || smap_len(&app->src_after) || app->is_playing ||
           app->play_after_id || app->move_preview || app->goto_win || app->help_win || app->drag_pre_snapshot ||
           app->measure_thread || app->rebuild_thread || app->testbuild_thread || app->test_prep || app->test_proc;
}

/* Data equal to the baseline and nothing pending: the undo and redo steps left (a test that ends on undo or redo, or
 * that edits and puts it back) point at states nobody can reach, so they go, and the next test starts at depth 0. */
static inline void app_test_shared_forget_history(App *app)
{
    for (size_t i = 0; i < app->undo_stack.n; i++) app_snapshot_free(app->undo_stack.v[i]);
    app->undo_stack.n = 0;
    for (size_t i = 0; i < app->redo_stack.n; i++) app_snapshot_free(app->redo_stack.v[i]);
    app->redo_stack.n = 0;
    app->box_burst.active = false;
    app->box_burst.snap = NULL;
    app_update_undo_buttons(app);
}

static inline void app_test_shared_end(void)
{
    AppTestShared *s = app_test_shared_state();
    App *app = s->app;
    if (!app) return;
    CHECK_INT_EQ(s->errors, 0);
    s->errors = 0;
    tkc_set_msg_hook(app->tk, app_test_answer_no, NULL);
    editor_data_set_tool_argv(NULL, NULL);
    app->game_root = s->game_root;
    app->rebuild_cmake = s->rebuild_cmake;
    app->test_spawn = s->test_spawn;
    if (app_clock == app_test_clock_read) app_clock = app_test_clock_state()->saved;
    if (s->tainted) return; /* the test said so: the next get reloads, nothing to try here */
    bool unclean = app_test_shared_unclean(app);
    if (unclean && app->saved_baseline) {
        /* the editor's own way back to the loaded state (what Undo All would do): milliseconds, where a reload takes seconds */
        app_restore_snapshot(app, app->saved_baseline);
        unclean = app_test_shared_unclean(app);
    }
    if (unclean) s->tainted = true; /* still not the loaded state: the next get reloads */
    else app_test_shared_forget_history(app);
}

/* A check the rest of the test depends on: when it fails, the test ends the way a normal end does (app_test_shared_end) and
 * returns. Not for a suite that ends its tests in another way (test_app_balance_doc.c, test_app_nav.c keep their own). */
#define APP_TEST_REQUIRE(cond)     \
    do {                           \
        bool ok_ = (cond);         \
        CHECK(ok_);                \
        if (!ok_) {                \
            app_test_shared_end(); \
            return;                \
        }                          \
    } while (0)

/* A test that pointed the shared editor at a fixture repository (app->repo_root, the backup manager) puts back the
 * real one, test_root(), and the next get reloads the character from it. */
static inline void app_test_rebind_root(App *app)
{
    if (strcmp(app->repo_root, test_root())) {
        free(app->repo_root);
        app->repo_root = util_xstrdup(test_root());
    }
    backup_git_manager_free(&app->backup_mgr);
    backup_git_manager_init(&app->backup_mgr, app->repo_root);
    app_test_shared_taint();
}

/* The end of a suite: the editor is destroyed (app_test_shared_destroy), so the next suite starts on a window of its own.
 * Kept across suites, it carried what one suite leaves in the window and the App that no test of it puts back (the Output
 * pane unfolded, folded groups, rows of the reverse beat table...), which the next suite's first test reads as the
 * state of a new window; a suite reloads its character anyway, so keeping it would have saved only the window's build. */
static inline void app_test_shared_close(void)
{
    app_test_shared_destroy();
}

/* An error report (app_report_error) said text: the status line is text, the Output pane is open and its last line is
 * text with the error tag. The pane is folded again afterwards, as the other tests expect it. */
static inline void app_test_check_reported(App *app, const char *text)
{
    Tkc *tk = app->tk;
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), text);
    CHECK(!app_output_folded(app));
    StrBuf want;
    sb_init(&want);
    sb_printf(&want, "  %s\n", text);
    char *out = app_output_text(app);
    CHECK(util_endswith(out, want.s));
    free(out);
    char *tagged = NULL;
    if (TKC_TRY(tk, app->output_text, "tag", "prevrange", "error", "end")) {
        StrList range = tkc_result_list(tk);
        if (range.n == 2 && TKC_TRY(tk, app->output_text, "get", range.v[0], range.v[1])) tagged = util_xstrdup(tkc_result(tk));
        strlist_free(&range);
    }
    CHECK(tagged && util_endswith(tagged, want.s));
    if (!tagged || !util_endswith(tagged, want.s)) fprintf(stderr, "app_test: last error line: %s\n", tagged ? tagged : "(none)");
    free(tagged);
    sb_free(&want);
    fold_group_set_folded(app->output_fold, true, true);
}

static inline void app_test_pump(Tkc *tk, unsigned ms)
{
    ULONGLONG start = GetTickCount64();
    tkc_update(tk);
    while (GetTickCount64() - start < ms) {
        Sleep(1);
        tkc_update(tk);
    }
}

/* First matching widget's path, malloc'ed, or NULL. root is included in the search. */
static inline char *app_test_find_by_var(Tkc *tk, const char *root, const char *class_name, const char *var)
{
    if (TKC_TRY(tk, "winfo", "class", root) && !strcmp(tkc_result(tk), class_name)) {
        if ((TKC_TRY(tk, root, "cget", "-textvariable") && !strcmp(tkc_result(tk), var)) ||
            (TKC_TRY(tk, root, "cget", "-variable") && !strcmp(tkc_result(tk), var)))
            return util_xstrdup(root);
    }
    if (!TKC_TRY(tk, "winfo", "children", root)) return NULL;
    StrList children = tkc_result_list(tk);
    char *found = NULL;
    for (size_t i = 0; i < children.n && !found; i++)
        found = app_test_find_by_var(tk, children.v[i], class_name, var);
    strlist_free(&children);
    return found;
}

/* ---- a test root: the stage 6 commands start nothing ----
 *
 * app_test_use_test_root points the jobs and Test in Game at an empty folder under test_tmp() (game_root: no
 * mvc2dc.exe, no build), gives Test in Game a launch that refuses and counts, gives the measurement a tool hook that
 * refuses and counts (editor_data_set_tool_argv), and leaves rebuild_cmake NULL, so a rebuild job refuses before it
 * runs cmake (app_jobs.c: a test root without rebuild_cmake). app_test_end_test_root restores the tool hook and checks
 * that nothing was refused: a refusal means a command got further than the test meant it to. */
typedef struct {
    volatile LONG spawns, tools;
} AppTestRefused;

static inline AppTestRefused *app_test_refused(void)
{
    static AppTestRefused refused;
    return &refused;
}

static inline bool app_test_refuse_spawn(const char *const *argv, size_t argc, const ProcSpawnOptions *opt,
                                         ProcChild *child, char **err, unsigned long *winerr)
{
    (void)argv;
    (void)argc;
    (void)opt;
    (void)child;
    (void)winerr;
    InterlockedIncrement(&app_test_refused()->spawns);
    fprintf(stderr, "app_test: the test root refused to start %s\n", argc ? argv[0] : "?");
    *err = util_xstrdup("refused by the test root");
    return false;
}

static inline bool app_test_refuse_tool(void *ctx, const char *repo_root, const char *name, StrList *argv)
{
    (void)ctx;
    (void)repo_root;
    (void)argv;
    InterlockedIncrement(&app_test_refused()->tools);
    fprintf(stderr, "app_test: the test root refused the tool %s\n", name);
    return false;
}

/* test_tmp()/stage6_test_root: a folder with no mvc2dc.exe (removed again on each call) */
static inline const char *app_test_game_root(void)
{
    static char path[MAX_PATH];
    snprintf(path, sizeof path, "%s\\stage6_test_root", test_tmp());
    util_mkdirs(path);
    char exe[MAX_PATH + 40];
    snprintf(exe, sizeof exe, "%s\\ports\\build-dist\\mvc2dc.exe", path);
    DeleteFileA(exe);
    return path;
}

static inline void app_test_use_test_root(App *app)
{
    AppTestRefused *r = app_test_refused();
    r->spawns = r->tools = 0;
    app->game_root = app_test_game_root();
    app->test_spawn = app_test_refuse_spawn;
    app->rebuild_cmake = NULL;
    editor_data_set_tool_argv(app_test_refuse_tool, NULL);
}

static inline void app_test_end_test_root(void)
{
    editor_data_set_tool_argv(NULL, NULL);
    AppTestRefused *r = app_test_refused();
    CHECK_INT_EQ(r->spawns, 0);
    CHECK_INT_EQ(r->tools, 0);
    r->spawns = r->tools = 0;
}

/* ---- the message boxes, recorded ---- */

#define APP_TEST_MSGS 32

typedef struct {
    int count;
    TkcMsgKind kind[APP_TEST_MSGS];
    char title[APP_TEST_MSGS][128];
    char text[APP_TEST_MSGS][1024];
    TkcMsgResult yesno, ync; /* the answers: No and Cancel unless a test sets them */
} AppTestMsgs;

static inline TkcMsgResult app_test_record_msg(void *ctx, TkcMsgKind kind, const char *parent, const char *title,
                                               const char *msg)
{
    AppTestMsgs *m = ctx;
    (void)parent;
    if (m->count < APP_TEST_MSGS) {
        m->kind[m->count] = kind;
        snprintf(m->title[m->count], sizeof m->title[0], "%s", title ? title : "");
        snprintf(m->text[m->count], sizeof m->text[0], "%s", msg ? msg : "");
    }
    m->count++;
    return kind == TKC_MSG_YESNO ? m->yesno : kind == TKC_MSG_YESNOCANCEL ? m->ync : TKC_MSG_OK;
}

/* records every message box of tk in m, answering No and Cancel */
static inline void app_test_record_msgs(Tkc *tk, AppTestMsgs *m)
{
    memset(m, 0, sizeof *m);
    m->yesno = TKC_MSG_NO;
    m->ync = TKC_MSG_CANCEL;
    tkc_set_msg_hook(tk, app_test_record_msg, m);
}

/* count message boxes so far, the last one with this title (and this text, unless text is NULL) */
/* An unsaved-changes prompt: its question, then nothing or a blank line and the lines of the Changes list
 * (app_changes_summary). */
static inline void app_test_check_prompt(const char *got, const char *question)
{
    bool head = got && util_startswith(got, question);
    if (!head) fprintf(stderr, "app_test: prompt \"%s\"\n  does not start with \"%s\"\n", got ? got : "", question);
    CHECK(head);
    if (head) CHECK(!got[strlen(question)] || util_startswith(got + strlen(question), "\n\n"));
}

static inline void app_test_check_msg(const AppTestMsgs *m, int count, const char *title, const char *text)
{
    CHECK_INT_EQ(m->count, count);
    int i = count - 1;
    if (m->count != count || i < 0 || i >= APP_TEST_MSGS) return;
    CHECK_STR_EQ(m->title[i], title);
    if (text && util_startswith(text, "You have unsaved changes.")) app_test_check_prompt(m->text[i], text);
    else if (text) CHECK_STR_EQ(m->text[i], text);
}

/* the refusals only the stage 6 functions show (app_save.c, app_jobs.c, app_test_game.c) */
#define APP_TEST_SAVE_BUSY "A measurement is running in the game folder. Wait for it to finish, then save."
#define APP_TEST_TEST_BUSY "A measurement is running in the game folder. Wait for it to finish, then test."
#define APP_TEST_REBUILD_BUSY "A measurement is using mvc2dc.exe. Wait for it to finish, then rebuild."
#define APP_TEST_MEASURE_BUSY "A measurement is already running."
#define APP_TEST_MEASURE_NO_EXE "Could not find ports/build-dist/mvc2dc.exe.\nBuild and install the PC port first."

/* ---- app_test_dump: what a load shows, as text ----
 *
 * One text of the shown character: the character box and status, the Move tree's rows, the movelist table's rows, the
 * movelist panel, every widget of the Character and Assists & Timers panels (class, text, variable value, values, state,
 * style, from, to, increment, width, justify, padding, anchor, the ttk state flags, the grid or pack options and the
 * tooltip text, by child index), the choice lists, the Action / State list, the selected state's frame fields, the form
 * selector and the dirty, undo and unsaved state. Two loads of the same data give the same text: it holds the rows'
 * ids, texts, values and tags (they come from the data), and no pointer, no timing, no Tk path or window geometry (a
 * widget path carries a counter that differs per load; a widget is named by its place in its parent; -wraplength is
 * left out, since a label's wrap width is set from the window's width). Keyed maps are written in key order, not
 * insertion order. The caller frees the text. A panel whose widgets a switch keeps (Task 12) is compared widget by
 * widget with a fresh load through these options, so a property a switch changes on a kept widget must be one of them.
 *
 * Not in the dump, and what a task that adds such state to the editor must add:
 *   - the sprite cache, the strip, the timeline and the canvas (Task 12's sprite cache: dump its keys and what each
 *     holds, or a stale sprite of the previous character passes);
 *   - what depends on the selected attack row, hitbox slot and the Live readout: app_test_dump_picked.
 * The widget walk does not enter a Treeview (the Move tree and the movelist table are dumped as rows above).  */

static inline void app_test_dump_var(StrBuf *sb, Tkc *tk, const char *label, const char *var)
{
    sb_printf(sb, "%s=%s\n", label, var ? tkc_var_get(tk, var) : "(none)");
}

static inline int app_test_cmp_str(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* the keys of a map, sorted (the caller frees the list) */
static inline StrList app_test_sorted_keys(const StrMap *m)
{
    StrList keys = {0};
    size_t it = 0;
    const char *key;
    SmapVal val;
    while (smap_next(m, &it, &key, &val)) strlist_push(&keys, key);
    if (keys.n) qsort(keys.v, keys.n, sizeof keys.v[0], app_test_cmp_str);
    return keys;
}

/* a map name -> Tk variable name, as label=value in key order; prefix is put before the label */
static inline void app_test_dump_var_map(StrBuf *sb, Tkc *tk, const char *prefix, const StrMap *m)
{
    StrList keys = app_test_sorted_keys(m);
    for (size_t i = 0; i < keys.n; i++) {
        SmapVal v;
        smap_get(m, keys.v[i], &v);
        char label[200];
        snprintf(label, sizeof label, "%s%s", prefix, keys.v[i]);
        app_test_dump_var(sb, tk, label, v.p);
    }
    strlist_free(&keys);
}

static inline void app_test_dump_choice(StrBuf *sb, const char *title, const ChoiceModel *m)
{
    sb_printf(sb, "[%s] %zu\n", title, choice_model_count(m));
    for (size_t i = 0; i < choice_model_count(m); i++) sb_printf(sb, "%s\n", choice_model_at(m, i));
}

/* the rows of a ttk::treeview below parent, one line each, a child two spaces deeper than its parent */
static inline void app_test_dump_rows(StrBuf *sb, Tkc *tk, const char *view, const char *parent, int depth)
{
    TKC(tk, view, "children", parent);
    StrList kids = tkc_result_list(tk);
    for (size_t i = 0; i < kids.n; i++) {
        const char *iid = kids.v[i];
        TKC(tk, view, "item", iid, "-text");
        char *text = util_xstrdup(tkc_result(tk));
        TKC(tk, view, "item", iid, "-values");
        char *values = util_xstrdup(tkc_result(tk));
        TKC(tk, view, "item", iid, "-tags");
        char *tags = util_xstrdup(tkc_result(tk));
        TKC(tk, view, "item", iid, "-open");
        char *open = util_xstrdup(tkc_result(tk));
        sb_printf(sb, "%*s%s | %s | %s | %s | open=%s\n", depth * 2, "", iid, text, values, tags, open);
        free(text);
        free(values);
        free(tags);
        free(open);
        app_test_dump_rows(sb, tk, view, iid, depth + 1);
    }
    strlist_free(&kids);
}

static inline void app_test_dump_tree(StrBuf *sb, Tkc *tk, const char *title, const char *view)
{
    sb_printf(sb, "[%s]\n", title);
    if (!view) {
        sb_printf(sb, "(none)\n");
        return;
    }
    app_test_dump_rows(sb, tk, view, "", 0);
    TKC(tk, view, "selection");
    sb_printf(sb, "selection=%s\n", tkc_result(tk));
}

/* what a widget shows besides its options: the ttk state flags, how its manager places it (grid or pack, without the
 * "-in" parent path, which carries a counter), and its tooltip text (NULL tips: none read) */
static inline void app_test_dump_widget_extras(StrBuf *sb, Tkc *tk, const Tips *tips, const char *w)
{
    if (TKC_TRY(tk, w, "state") && *tkc_result(tk)) sb_printf(sb, " | flags=%s", tkc_result(tk));
    if (TKC_TRY(tk, "winfo", "manager", w) && *tkc_result(tk)) {
        char *manager = util_xstrdup(tkc_result(tk));
        if (TKC_TRY(tk, manager, "info", w)) {
            StrList info = tkc_result_list(tk);
            sb_printf(sb, " | %s", manager);
            for (size_t i = 0; i + 1 < info.n; i += 2)
                if (strcmp(info.v[i], "-in")) sb_printf(sb, " %s %s", info.v[i], info.v[i + 1]);
            strlist_free(&info);
        }
        free(manager);
    }
    const ToolTip *t = tips ? tooltip_of(tips, w) : NULL;
    if (t) sb_printf(sb, " | tip=%s", tooltip_text(t));
}

/* the widgets below root, depth first, one line each: the child index path, the class, and of -text, -textvariable (its
 * value), -variable (its value), -values and -state those the widget has. A Text widget shows its content. */
static inline void app_test_dump_widgets(StrBuf *sb, Tkc *tk, const Tips *tips, const char *root, const char *indices, int depth)
{
    TKC(tk, "winfo", "children", root);
    StrList kids = tkc_result_list(tk);
    for (size_t i = 0; i < kids.n; i++) {
        const char *w = kids.v[i];
        char index[160];
        snprintf(index, sizeof index, "%s/%zu", indices, i);
        TKC(tk, "winfo", "class", w);
        sb_printf(sb, "%*s%s %s", depth * 2, "", index, tkc_result(tk));
        static const char *const opts[] = {"-text", "-textvariable", "-variable", "-values", "-state",
                                           "-style", "-from", "-to", "-increment", "-width", "-justify",
                                           "-padding", "-anchor"};
        for (size_t o = 0; o < sizeof opts / sizeof opts[0]; o++) {
            if (!TKC_TRY(tk, w, "cget", opts[o])) continue;
            char *val = util_xstrdup(tkc_result(tk));
            if (o == 1 || o == 2) { /* a variable's name carries a counter: its value is what is shown */
                if (*val && TKC_TRY(tk, "info", "exists", val) && !strcmp(tkc_result(tk), "1")) {
                    char *shown = util_xstrdup(tkc_var_get(tk, val));
                    sb_printf(sb, " | %s=%s", opts[o], shown);
                    free(shown);
                }
            } else if (*val) {
                sb_printf(sb, " | %s=%s", opts[o], val);
            }
            free(val);
        }
        app_test_dump_widget_extras(sb, tk, tips, w);
        TKC(tk, "winfo", "class", w);
        if (!strcmp(tkc_result(tk), "Text") && TKC_TRY(tk, w, "get", "1.0", "end")) sb_printf(sb, " | content=%s", tkc_result(tk));
        sb_printf(sb, "\n");
        TKC(tk, "winfo", "class", w);
        bool skip = !strcmp(tkc_result(tk), "Treeview");
        if (!skip) app_test_dump_widgets(sb, tk, tips, w, index, depth + 1);
    }
    strlist_free(&kids);
}

static inline void app_test_dump_panel(StrBuf *sb, Tkc *tk, const Tips *tips, const char *title, const char *root)
{
    sb_printf(sb, "[%s widgets]\n", title);
    if (root) app_test_dump_widgets(sb, tk, tips, root, "", 0);
    else sb_printf(sb, "(none)\n");
}

static inline char *app_test_dump(App *app)
{
    Tkc *tk = app->tk;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "[character]\nchar_id=%02x\n", (unsigned)app->char_id);
    app_test_dump_var(&sb, tk, "box", app->var_char);
    app_test_dump_var(&sb, tk, "status", app->var_status);
    app_test_dump_var(&sb, tk, "sb_char", app->var_sb_char);
    app_test_dump_var(&sb, tk, "sb_dirty", app->var_sb_dirty);
    app_test_dump_var(&sb, tk, "category", app->var_category);
    sb_printf(&sb, "[form selector]\nform_idx=%d\n", app->form_idx);
    app_test_dump_var(&sb, tk, "form", app->var_form);
    if (app->cb_form && TKC_TRY(tk, app->cb_form, "cget", "-values")) sb_printf(&sb, "values=%s\n", tkc_result(tk));
    sb_printf(&sb, "[dirty and undo state]\n");
    sb_printf(&sb, "dirty_data=%d dirty_src_c=%d bounce_dirty=%d cancel_dirty=%d normal_whiff_dirty=%d\n",
              app->dirty_data, app->dirty_src_c, app->bounce_dirty, app->cancel_dirty, app->normal_whiff_dirty);
    sb_printf(&sb, "undo=%zu redo=%zu staged_ops=%zu\n", app->undo_stack.n, app->redo_stack.n,
              app->src_stage ? app->src_stage->ops.n : (size_t)0);
    StrList areas = app_unsaved_areas(app);
    char *joined = strlist_join(&areas, ", ");
    sb_printf(&sb, "unsaved_areas=%s\n", joined);
    free(joined);
    strlist_free(&areas);
    app_test_dump_tree(&sb, tk, "move tree", app->move_tree ? move_tree_view_view(app->move_tree) : NULL);
    app_test_dump_tree(&sb, tk, "movelist table", app->ml_table ? movelist_table_view(app->ml_table) : NULL);
    sb_printf(&sb, "[movelist panel]\n");
    app_test_dump_var(&sb, tk, "ov_title", app->var_ov_title);
    app_test_dump_var(&sb, tk, "ov_note", app->var_ov_note);
    if (app->txt_traits && TKC_TRY(tk, app->txt_traits, "get", "1.0", "end")) sb_printf(&sb, "traits=%s\n", tkc_result(tk));
    app_test_dump_var_map(&sb, tk, "", &app->ov_vars);
    app_test_dump_var_map(&sb, tk, "flag.", &app->ov_flags);
    sb_printf(&sb, "[character panel]\n");
    StrList keys = app_test_sorted_keys(&app->char_fields);
    for (size_t i = 0; i < keys.n; i++) {
        SmapVal v;
        smap_get(&app->char_fields, keys.v[i], &v);
        app_test_dump_var(&sb, tk, keys.v[i], ((const AppCharField *)v.p)->var);
    }
    strlist_free(&keys);
    app_test_dump_panel(&sb, tk, app->tips, "character panel", app->char_box);
    sb_printf(&sb, "[assists panel]\n");
    keys = app_test_sorted_keys(&app->assist_widgets);
    for (size_t i = 0; i < keys.n; i++) {
        SmapVal v;
        smap_get(&app->assist_widgets, keys.v[i], &v);
        char prefix[100];
        snprintf(prefix, sizeof prefix, "%s.", keys.v[i]);
        app_test_dump_var_map(&sb, tk, prefix, v.p);
    }
    strlist_free(&keys);
    app_test_dump_var_map(&sb, tk, "timer.", &app->timer_vars);
    {
        char *ctx = app_assist_ctx_text(app);
        sb_printf(&sb, "[assist jump contexts]\n%s", ctx);
        free(ctx);
    }
    app_test_dump_panel(&sb, tk, app->tips, "assists", app->assist_box);
    app_test_dump_panel(&sb, tk, app->tips, "timers", app->timer_box);
    app_test_dump_choice(&sb, "category choices", &app->cb_cat);
    app_test_dump_choice(&sb, "move choices", &app->cb_move);
    app_test_dump_choice(&sb, "version choices", &app->cb_version);
    app_test_dump_choice(&sb, "attack choices", &app->cb_atck); /* the list, not the index: that is app_test_dump_picked */
    app_test_dump_choice(&sb, "action list", &app->cb_action);
    sb_printf(&sb, "action_current=%d\n", choice_model_current(&app->cb_action));
    sb_printf(&sb, "[selected state and move]\n");
    sb_printf(&sb, "state=%lld,%lld\n", app->current_action ? (long long)app->current_action->group : -1LL,
              app->current_action ? (long long)app->current_action->anim_idx : -1LL);
    sb_printf(&sb, "move=%s\n", app->current_editor_move ? app->current_editor_move->catalog_key : "(none)");
    sb_printf(&sb, "frame_idx=%lld\n", (long long)app->current_frame_idx);
    const struct {
        const char *label, *var;
    } vars[] = {
        {"action", app->var_action}, {"move", app->var_move}, {"version", app->var_version},
        {"frame_status", app->var_frame_status},
        {"timing_summary", app->var_timing_summary}, {"move_timing", app->var_move_timing},
        {"move_notes", app->var_move_notes},
        {"fr_ctr", app->var_fr_ctr}, {"fr_spr", app->var_fr_spr}, {"fr_box", app->var_fr_box},
        {"fr_atk", app->var_fr_atk}, {"fr_ate", app->var_fr_ate}, {"fr_ng", app->var_fr_ng},
        {"fr_flag1", app->var_fr_flag1}, {"fr_se", app->var_fr_se}, {"fr_zoom", app->var_fr_zoom},
        {"fr_prio", app->var_fr_prio}, {"fr_shadow", app->var_fr_shadow}, {"fr_prm", app->var_fr_prm},
        {"fr_type", app->var_fr_type}, {"fr_spawn", app->var_fr_spawn}, {"flag1_text", app->var_flag1_text},
        {"fr_flag2", app->var_fr_flag2}, {"fr_rival", app->var_fr_rival},
    };
    for (size_t i = 0; i < sizeof vars / sizeof vars[0]; i++) app_test_dump_var(&sb, tk, vars[i].label, vars[i].var);
    return sb_take(&sb);
}

/* The fields that depend on the selected attack row, hitbox slot and the Live readout: the Attack choice and Hit row,
 * the HIT_DATA, bounce, cancel and whiff panels, the hitbox inspector, the Live [C] vs [M] cells and the strip's
 * states. The switch tests use this dump alongside app_test_dump. A load selects the new character's attack row and
 * hitbox slot and clears the Live readout. After a move pick, call app_flush_live_readout before taking this dump. */
static inline char *app_test_dump_picked(App *app)
{
    Tkc *tk = app->tk;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "[picked]\natck_no=%lld\nstrip_branch=%u\nstrip_states=", (long long)app->current_atck_no,
              app->strip_branch);
    for (size_t i = 0; i < app->strip_states.n; i++)
        sb_printf(&sb, "%s%lld:%lld", i ? " " : "", (long long)app->strip_states.v[i].group,
                  (long long)app->strip_states.v[i].anim);
    sb_printf(&sb, "\n");
#define APP_TEST_V(name) {#name, app->var_##name}
    const struct {
        const char *label, *var;
    } vars[] = {
        APP_TEST_V(atck), APP_TEST_V(hit_row), APP_TEST_V(live_props), APP_TEST_V(live_measured),
        APP_TEST_V(live_recipe),
        APP_TEST_V(hd_comment), APP_TEST_V(hd_summary), APP_TEST_V(hd_damage), APP_TEST_V(hd_chip_info),
        APP_TEST_V(hd_special), APP_TEST_V(hd_hyper), APP_TEST_V(hd_cls40), APP_TEST_V(hd_cls80),
        APP_TEST_V(hd_no_chip), APP_TEST_V(hd_no_weight), APP_TEST_V(hd_no_scale), APP_TEST_V(hd_no_combo),
        APP_TEST_V(hd_no_ko), APP_TEST_V(hd_black_combo), APP_TEST_V(hd_aerial_fin), APP_TEST_V(hd_shc),
        APP_TEST_V(hd_shc_nogauge), APP_TEST_V(hd_meter_info), APP_TEST_V(whiff_sp_amt), APP_TEST_V(whiff_sp_label),
        APP_TEST_V(hd_guard), APP_TEST_V(hd_strength), APP_TEST_V(hd_k_low), APP_TEST_V(hd_k_back_max),
        APP_TEST_V(hd_element), APP_TEST_V(hd_hit_stop), APP_TEST_V(hd_guard_time), APP_TEST_V(hd_guard_time_eff),
        APP_TEST_V(hd_sandbag_time), APP_TEST_V(hd_sleep_time), APP_TEST_V(hd_catch_ng), APP_TEST_V(hd_piyo),
        APP_TEST_V(hd_hit_cnt), APP_TEST_V(hd_jug), APP_TEST_V(hd_abyss_jug), APP_TEST_V(hd_kd_preset),
        APP_TEST_V(hd_dm_no), APP_TEST_V(hd_dm_desc), APP_TEST_V(hd_fly_screen), APP_TEST_V(hd_no_vec),
        APP_TEST_V(hd_no_zu), APP_TEST_V(hd_pull), APP_TEST_V(hd_power), APP_TEST_V(hd_vector), APP_TEST_V(hd_physics_detail),
        APP_TEST_V(hd_mark), APP_TEST_V(hd_se), APP_TEST_V(hd_score), APP_TEST_V(hd_range), APP_TEST_V(hd_cpu_ans),
        APP_TEST_V(hd_rbox1), APP_TEST_V(hd_rbox2), APP_TEST_V(hd_unk13), APP_TEST_V(hd_unk15),
        APP_TEST_V(hd_unk1a0), APP_TEST_V(hd_unk1a1),
        APP_TEST_V(bounce_prop), APP_TEST_V(bounce_need_air), APP_TEST_V(bounce_no_fly), APP_TEST_V(bounce_height),
        APP_TEST_V(cancel_status), APP_TEST_V(cancel_jump), APP_TEST_V(cancel_special), APP_TEST_V(cancel_hyper),
        APP_TEST_V(cancel_separate),
        APP_TEST_V(hb_slot), APP_TEST_V(hb_slot_disp), APP_TEST_V(hb_slot_note), APP_TEST_V(hb_id), APP_TEST_V(hb_x),
        APP_TEST_V(hb_w), APP_TEST_V(hb_y), APP_TEST_V(hb_h), APP_TEST_V(hb_throw_bit), APP_TEST_V(hb_body3_type),
        APP_TEST_V(hb_lift_on), APP_TEST_V(hb_lift), APP_TEST_V(hb_lift_note), APP_TEST_V(hb_push_stance),
        APP_TEST_V(hb_share_info),
    };
#undef APP_TEST_V
    for (size_t i = 0; i < sizeof vars / sizeof vars[0]; i++) app_test_dump_var(&sb, tk, vars[i].label, vars[i].var);
    for (size_t i = 0; i < app->n_whiff_normal; i++) {
        char label[32];
        snprintf(label, sizeof label, "whiff_normal%zu", i);
        app_test_dump_var(&sb, tk, label, app->var_whiff_normal[i]);
    }
    for (int r = 0; r < 2; r++)
        for (int c = 0; c < 5; c++)
            if (app->live_cells[r][c] && TKC_TRY(tk, app->live_cells[r][c], "cget", "-text"))
                sb_printf(&sb, "live_cell.%c.%s=%s\n", r ? 'M' : 'C', APP_LIVE_COLS[c], tkc_result(tk));
    return sb_take(&sb);
}

#endif
