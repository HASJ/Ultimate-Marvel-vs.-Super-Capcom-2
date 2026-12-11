/* app_try: Try This Move, the selected move measured on the unsaved data without writing anything the repository
 * tracks.
 *
 * The command (app_try_this_move) takes the selection as Measure takes it (app_measure_selection: the Movelist
 * workspace's row when it is on show, else the Move workspace's move with every version of it, by their JOB lines in
 * tools/movelist_measure_jobs/char_XX.txt). It publishes the unsaved character data the way Test in Game does
 * (app_prepare_temp_test_patch without sources: PLXX_DAT.BIN and the installed movelist page in ports/build-dist, each
 * through the test journal, under the "Test" mutation), then runs measure_movelists --moves XX:id[,...] --no-gen
 * --out-dir <run folder> [--p2 A,B,C] as a job on app_jobs.c's measurement slot (its poll, its Cancel, the jobs it
 * blocks and that block it). The run folder is ROOT\backups\move_editor\try\run_<pid>_<n> (ROOT: the jobs' root).
 * When the run ends, well, failed or cancelled, app_try_done puts the published files back through the journal
 * (app_restore_temp_test_patch), reads the rows of the folder and removes it. Nothing under tools/movelist_measured,
 * docs/movelists or ports/port/dist/movelists is written; the journal recovers the published files after a crash.
 *
 * The result is one status line, also in the Output pane: "Try 5HK against Ryu: startup 7, active 3, recovery 18, on
 * hit +2, on block -4 (unsaved data, 0:06).", with the fields the row has. The rows are kept (try_rows) for the move's
 * editor key, and the Live grid's [M] row shows them, labelled "[M] unsaved data" in the theme's accent colour
 * (app_try_row, app_try_mark, called by app_dock.c's readout). They are dropped by an edit, an undo or redo, a Save or
 * a load (app_try_data_changed, from app_undo.c), by a finished Measure (app_try_forget, from app_jobs.c), and when
 * another move is selected (app_try_row); the grid then shows the stored measured rows again. Tried rows are never
 * written to the measured data. A run during which the data changed shows its line but not its rows.
 *
 * What it refuses, with app_cannot (the reason in the status line and the way as a button where there is one): unsaved
 * source edits or a rebuild due (the installed game would not have them: the way is Save, Rebuild & Measure), a move
 * with no JOB line (the way is Measure Whole Character, which regenerates the jobs), nothing selected; a running
 * Measure, Rebuild, Test in Game or chain blocks it with their sentences (app_measure_may_start). */
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "constants.h"
#include "measure.h"

static const char *const TRY_TITLE = "Try This Move";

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

static const char *jobs_root(const App *app)
{
    return app->game_root ? app->game_root : app->repo_root;
}

/* the victim's name: the character box's name of the "Against" choice */
static const char *victim_name(int id)
{
    const ConstChar *c = constants_char_by_id(id);
    return c && c->name ? c->name : "Ryu";
}

/* --p2 for the victim: the victim on point, with the default team's partners (05, 27) where they differ from it, as
 * the harness picks player 1's partners; NULL for Ryu, the game's default victim (no --p2) */
static char *victim_team(int id)
{
    if (id <= 0) return NULL;
    return fmt("%02x,%02x,%02x", id, id == 0x05 ? 0x00 : 0x05, id == 0x27 ? 0x06 : 0x27);
}

/* removes the run folder: its files, then the folder (best effort) */
static void remove_run_dir(const char *dir)
{
    if (!dir) return;
    char *pattern = util_path_join(dir, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    free(pattern);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            char *p = util_path_join(dir, fd.cFileName);
            DeleteFileA(p);
            free(p);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

static char *new_run_dir(const App *app)
{
    static long counter;
    char *dir = fmt("%s\\backups\\move_editor\\try\\run_%lu_%ld", jobs_root(app), (unsigned long)GetCurrentProcessId(),
                    ++counter);
    remove_run_dir(dir);
    return dir;
}

static void run_clear(App *app)
{
    free(app->try_out_dir);
    free(app->try_p2);
    free(app->try_run_key);
    free(app->try_run_name);
    free(app->try_run_against);
    app->try_out_dir = app->try_p2 = app->try_run_key = app->try_run_name = app->try_run_against = NULL;
}

/* ---- the rows the Live grid shows ---- */

static void rows_free(App *app)
{
    if (app->live_m) {
        for (size_t i = 0; i < app->try_rows.n; i++)
            if (app->live_m == &app->try_rows.v[i]) app->live_m = NULL;
    }
    gen_merge_measurements_free(&app->try_rows);
    free(app->try_key);
    app->try_key = NULL;
}

void app_try_forget(App *app)
{
    if (!app || !app->try_key) return;
    rows_free(app);
    if (app->tk && app->live_m_label) app_schedule_live_readout(app);
}

void app_try_data_changed(App *app)
{
    if (!app) return;
    app->try_serial++;
    app_try_forget(app);
}

const GenMeasured *app_try_row(App *app, const EdMove *em)
{
    if (!app->try_key || !em) return NULL;
    char *key = app_editor_move_key(em);
    bool same = app->try_char == app->char_id && !strcmp(key, app->try_key);
    free(key);
    if (!same) { /* another move is selected: the tried rows go */
        rows_free(app);
        return NULL;
    }
    const char *raw = em->move_id ? em->move_id : "";
    char *clean = gen_render_clean(raw);
    const GenMeasured *found = NULL;
    for (size_t i = 0; i < app->try_rows.n && !found; i++) {
        const GenMeasured *m = &app->try_rows.v[i];
        if (m->char_id == app->char_id && m->move_id && (!strcmp(m->move_id, clean) || !strcmp(m->move_id, raw)))
            found = m;
    }
    free(clean);
    return found;
}

void app_try_mark(App *app, bool tried)
{
    if (!app->live_m_label) return;
    TKC_TRY(app->tk, app->live_m_label, "configure", "-text", tried ? "[M] unsaved data" : "[M]", "-foreground",
            tried ? theme_c(app->theme, "accent") : "");
}

/* ---- the result line ---- */

static bool has_value(const char *s)
{
    return s && *s && strcmp(s, "-") != 0;
}

/* "startup 7, active 3, recovery 18, on hit +2, on block -4", or the status and note of a row with no result */
static void row_text(StrBuf *sb, const GenMeasured *m)
{
    if (!m->status || strcmp(m->status, "OK") != 0) {
        sb_puts(sb, m->status && *m->status ? m->status : "no result");
        if (has_value(m->note)) sb_printf(sb, " (%s)", m->note);
        return;
    }
    const struct {
        const char *name, *value;
    } f[5] = {{"startup", m->st}, {"active", m->act}, {"recovery", m->rec}, {"on hit", m->hit}, {"on block", m->blk}};
    bool first = true;
    for (int i = 0; i < 5; i++) {
        if (!has_value(f[i].value)) continue;
        sb_printf(sb, "%s%s %s", first ? "" : ", ", f[i].name, f[i].value);
        first = false;
    }
    if (first) sb_puts(sb, "OK");
}

static char *result_line(const App *app, const GenMeasurements *rows, const char *elapsed, bool kept)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Try %s against %s: ", app->try_run_name ? app->try_run_name : "?",
              app->try_run_against ? app->try_run_against : "Ryu");
    if (!rows->n) sb_puts(&sb, "no row was measured");
    for (size_t i = 0; i < rows->n; i++) {
        if (rows->n > 1) sb_printf(&sb, "%s%s ", i ? "; " : "", rows->v[i].move_id ? rows->v[i].move_id : "?");
        row_text(&sb, &rows->v[i]);
    }
    sb_printf(&sb, " (unsaved data, %s)%s", elapsed ? elapsed : "0:00",
              kept ? "." : "; the data changed during the run, so the Live grid keeps its rows.");
    return sb_take(&sb);
}

/* ---- the command ---- */

void app_try_controls(App *app, bool busy)
{
    if (app->btn_try)
        TKC_TRY(app->tk, app->btn_try, "configure", "-state", busy ? "disabled" : "normal", "-text",
                busy && app->try_running ? "Trying..." : "Try This Move");
    app_menu_state(app, "try_move", !busy);
}

static void way_chain(App *app)
{
    app_save_rebuild_measure(app);
}

static void way_whole(App *app)
{
    app_measure_whole_character(app);
}

void app_try_this_move(App *app)
{
    if (!app->char_data || !app_measure_may_start(app, TRY_TITLE)) return;
    if (app->dirty_src_c || app_rebuild_needed(app)) {
        app_cannot(app,
                   app->dirty_src_c
                       ? "Try This Move runs the installed mvc2dc.exe, which does not have the unsaved source edits "
                         "(they need Save and Rebuild EXE); Save, Rebuild & Measure measures them."
                       : "Try This Move runs the installed mvc2dc.exe, which does not have the saved source edits yet "
                         "(Rebuild EXE is due); Save, Rebuild & Measure measures them.",
                   "Save, Rebuild & Measure", way_chain, NULL);
        return;
    }
    if (!app_measure_exe_installed(app)) {
        tkc_msg_error(app->tk, NULL, TRY_TITLE, "Could not find ports/build-dist/mvc2dc.exe.\nBuild and install the PC "
                                                "port first.");
        return;
    }
    StrList ids = {0};
    char *name = NULL, *key = NULL, *why = NULL;
    if (!app_measure_selection(app, &ids, &name, &key, &why)) {
        if (key) { /* a move with no JOB line: Measure Whole Character regenerates the jobs */
            char *text = fmt("%s It cannot be tried; when the move is new, Measure Whole Character refreshes the jobs.",
                             why ? why : "");
            app_cannot(app, text, "Measure Whole Character", way_whole, NULL);
            free(text);
        } else {
            app_cannot(app, why ? why : "No move is selected.", NULL, NULL, NULL);
        }
        strlist_free(&ids);
        free(name);
        free(key);
        free(why);
        return;
    }
    free(why);
    if (!app->no_active_hit_data && !app_on_hit_data_changed(app)) {
        tkc_msg_error(app->tk, NULL, TRY_TITLE, "Correct invalid hit data fields before trying the move.");
        strlist_free(&ids);
        free(name);
        free(key);
        return;
    }
    char *err = NULL;
    if (!app_prepare_temp_test_patch(app, false, &err)) { /* Test in Game's publish, through its journal */
        tkc_msg_error(app->tk, NULL, TRY_TITLE, err && *err ? err : "Could not publish the unsaved data.");
        free(err);
        strlist_free(&ids);
        free(name);
        free(key);
        return;
    }
    run_clear(app);
    app->try_out_dir = new_run_dir(app);
    app->try_p2 = victim_team(app->try_victim);
    app->try_run_key = key;
    app->try_run_name = util_xstrdup(name);
    app->try_run_against = util_xstrdup(victim_name(app->try_victim));
    app->try_run_serial = app->try_serial;
    bool started = util_mkdirs(app->try_out_dir) && app_start_try_job(app, &ids, name);
    strlist_free(&ids);
    free(name);
    if (!started) {
        app_restore_temp_test_patch(app);
        remove_run_dir(app->try_out_dir);
        run_clear(app);
    }
}

void app_try_done(App *app, bool ok, bool cancelled, const char *msg, const char *elapsed)
{
    bool restored = app_restore_temp_test_patch(app); /* reports its own error */
    char *dir = app->try_out_dir;
    app->try_out_dir = NULL;
    if (cancelled || !ok) {
        remove_run_dir(dir);
        free(dir);
        if (cancelled)
            app_set_status(app, restored ? "Try This Move cancelled; the published files are restored."
                                         : "Try This Move cancelled.");
        else
            app_report_error(app, "Try %s against %s failed: %s", app->try_run_name ? app->try_run_name : "?",
                             app->try_run_against ? app->try_run_against : "Ryu", msg && *msg ? msg : "no result");
        run_clear(app);
        return;
    }
    char *path = measure_results_path(dir, app->char_id);
    GenMeasurements rows = gen_merge_parse_measured(path);
    free(path);
    remove_run_dir(dir);
    free(dir);
    bool kept = app->try_run_serial == app->try_serial && app->char_data;
    char *line = result_line(app, &rows, elapsed, kept);
    app_set_status(app, line);
    free(line);
    if (kept && rows.n) {
        rows_free(app);
        app->try_rows = rows;
        app->try_key = app->try_run_key;
        app->try_run_key = NULL;
        app->try_char = app->char_id;
        app_flush_live_readout(app);
    } else {
        gen_merge_measurements_free(&rows);
    }
    run_clear(app);
}

/* ---- the button and "Against" ---- */

/* Abyss's three ids are left out of the victims */
static bool is_victim(int id)
{
    return id != 0x18 && id != 0x19 && id != 0x1a;
}

static void show_victim(App *app)
{
    if (!app->var_try_against) return;
    char *label = app_char_label(app->try_victim);
    tkc_var_set(app->tk, app->var_try_against, label);
    free(label);
}

void app_try_set_victim(App *app, int char_id)
{
    const ConstChar *c = constants_char_by_id(char_id);
    app->try_victim = c && is_victim(char_id) ? char_id : 0;
    show_victim(app);
}

static bool on_against(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    App *app = ctx;
    const char *label = tkc_var_get(app->tk, app->var_try_against); /* "2A: Sentinel": the id before the colon */
    int64_t id = 0;
    char *hex = util_xstrndup(label, strcspn(label, ":"));
    if (!util_py_int(hex, 16, &id)) id = 0;
    free(hex);
    app_try_set_victim(app, (int)id);
    return false;
}

static void on_try(void *ctx)
{
    app_try_this_move(ctx);
}

void app_build_try_bar(App *app, const char *parent, const char *row)
{
    Tkc *tk = app->tk;
    const char *bar = tkc_widget(tk, "ttk::frame", parent, "frame", (const char *)NULL);
    TKC(tk, "grid", bar, "-row", row, "-column", "0", "-columnspan", "6", "-sticky", "w", "-pady", "3 0");
    const char *btn = tkc_path(tk, bar, "button");
    TKC(tk, "ttk::button", btn, "-text", "Try This Move", "-command", tkc_command(tk, btn, on_try, app));
    TKC(tk, "pack", btn, "-side", "left");
    tooltip_attach(app->tips, btn, tooltip_field("try_move"));
    app->btn_try = btn;
    const char *lbl = TKW(tk, "ttk::label", bar, "label", "-text", "Against:");
    TKC(tk, "pack", lbl, "-side", "left", "-padx", "8 2");
    tooltip_attach(app->tips, lbl, tooltip_field("try_against"));
    if (!app->var_try_against) app->var_try_against = tkc_var(tk, "try_against");
    const char *vals[CONSTANTS_N_CHARACTERS];
    char *owned[CONSTANTS_N_CHARACTERS];
    size_t n = 0;
    for (size_t i = 0; i < CONSTANTS_N_CHARACTERS; i++) {
        if (!is_victim((int)constants_characters[i].id)) continue;
        owned[n] = app_char_label((int)constants_characters[i].id);
        vals[n] = owned[n];
        n++;
    }
    char *list = tkc_list(vals, n);
    const char *cb = TKW(tk, "ttk::combobox", bar, "combobox", "-textvariable", app->var_try_against, "-values", list,
                         "-state", "readonly", "-width", "20");
    free(list);
    for (size_t i = 0; i < n; i++) free(owned[i]);
    TKC(tk, "pack", cb, "-side", "left");
    tkc_bind(tk, cb, "<<ComboboxSelected>>", false, on_against, app);
    tooltip_attach(app->tips, cb, tooltip_field("try_against"));
    app->cb_try_against = cb;
    show_victim(app);
}

void app_try_state_save(const App *app, PyJson *st)
{
    pyjson_obj_set(st, "try_against", pyjson_new_int(app->try_victim));
}

void app_try_state_load(App *app, const PyJson *st)
{
    const PyJson *v = pyjson_obj_get(st, "try_against");
    if (v && pyjson_type(v) == PYJSON_INT) app_try_set_victim(app, (int)pyjson_get_int(v));
}

void app_try_abandoned(App *app)
{
    app->try_running = false;
    run_clear(app); /* the worker may still write into the run folder: it is left */
}

void app_try_free(App *app)
{
    if (!app) return;
    run_clear(app);
    gen_merge_measurements_free(&app->try_rows);
    free(app->try_key);
    app->try_key = NULL;
}
