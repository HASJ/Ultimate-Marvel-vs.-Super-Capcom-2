/* app_dialogs: the Backups / Restore and Git Commit windows (tools/move_editor/app.py:5225-5390).
 *
 * Where it differs from app.py, and why:
 * - Each open window owns an AppDialog (its variables, its backup or git records), listed in app->dialogs and freed
 *   with its window; app_dialogs_free frees the records of windows still listed and makes no Tk call.
 * - WM_DELETE_WINDOW destroys the window through tkc_destroy (Tk's default does the same destroy), so that the
 *   window's commands go with it.
 * - Under a withdrawn root (the tests) the window is withdrawn before it gets its geometry and its grab.
 * - The file list of the git window is in app->scrollers while the window lives, so a theme change recolours it;
 *   app.py leaves that ScrollableFrame out of _scrollers.
 * - The user's ruling of 2026-11-28 (dark theme): both windows have the theme's bg, from the start and after a theme
 *   change, and so has the file list from the start; app.py gives neither a colour. Their title bars follow too
 *   (theme_window_title_bar, once the window is built).
 * - A window destroyed while "Confirm Restore" is up restores nothing.
 * - Where app.py raises (a backup or git call, a character id without a name), the C dies with the error's class and
 *   text, which the bridge's error handler shows; a restore after which the character cannot be loaded stops there,
 *   with the status line app_load_char set.
 * - backup_git's own differences hold: git runs without the GIT_* variables that pick a repository, and a commit is
 *   refused ("Git Commit Failed") unless repo_root is the top level of its repository.
 * - The Git Commit window proposes its message from the changes saved since the last commit (app_changes_commit_text:
 *   a subject of at most 72 characters, and a body of every line, named by a note under the entry) and empties that
 *   record after a commit that succeeds; app.py proposes a fixed text.
 * - While a Save wrote lines into the loaded character's balance document since the last commit that had it
 *   (app->balance_doc_pending, app_balance_doc.c), the character's own presets ("Character data (plXX ...)",
 *   "Character code (plXX ...)") check that document too, so that its lines go into the commit of the changes they
 *   describe. */
#include "app.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "mod_version.h"

#define DIFF_MAX_CHARS 40000 /* get_diff's max_chars */
#define RECENT_MAX_CHARS 95  /* recent[:95] */

typedef struct AppDialog {
    App *app;
    struct AppDialog *next;
    const char *win;
    int busy;  /* callbacks that wait in a message box of this window */
    bool dead; /* the window is gone: freed when busy is 0 */
    /* the backup window */
    const char *tree, *var_filter;
    BackupGitInfoList backups; /* backups_ref: the rows, by their iid */
    /* the git window */
    const char *combo, *diff_txt, *var_group, *var_msg, *var_bump;
    const char *var_body_note; /* the line under the message: what body the commit gets */
    char *msg_body;            /* the saved changes (app_changes_commit_text), appended as the body; NULL: none */
    bool versioned;
    BackupGitStatusList status;
    BackupGitGroupList groups;
    const char **file_vars; /* one per status item, NULL before its check button is made */
    ScrollableFrame *scroller;
} AppDialog;

static void dialog_free(AppDialog *d)
{
    backup_git_info_list_free(&d->backups);
    backup_git_status_list_free(&d->status);
    backup_git_group_list_free(&d->groups);
    free(d->file_vars);
    free(d->msg_body);
    free(d);
}

/* after a message box: the window may be gone */
static void dialog_leave(AppDialog *d)
{
    if (!--d->busy && d->dead) dialog_free(d);
}

static void drop_var(Tkc *tk, const char *var)
{
    if (var) tkc_var_drop(tk, var);
}

static void on_dialog_destroy(void *ctx)
{
    AppDialog *d = ctx;
    Tkc *tk = d->app->tk;
    for (AppDialog **p = &d->app->dialogs; *p; p = &(*p)->next) {
        if (*p == d) {
            *p = d->next;
            break;
        }
    }
    drop_var(tk, d->var_filter);
    drop_var(tk, d->var_group);
    drop_var(tk, d->var_msg);
    drop_var(tk, d->var_bump);
    drop_var(tk, d->var_body_note);
    for (size_t i = 0; d->file_vars && i < d->status.n; i++) drop_var(tk, d->file_vars[i]);
    d->dead = true;
    if (!d->busy) dialog_free(d);
}

static void close_dialog(void *ctx)
{
    AppDialog *d = ctx;
    tkc_destroy(d->app->tk, d->win);
}

/* ttk draws no background for a toplevel: its own shows round the children packed with a margin */
static void dialog_background(AppDialog *d)
{
    TKC(d->app->tk, d->win, "configure", "-background", theme_c(d->app->theme, "bg"));
}

/* ttk sends this once a theme's styles are in place; the window's binding gets its children's events too */
static bool ev_dialog_theme_changed(void *ctx, const TkcEvent *ev)
{
    AppDialog *d = ctx;
    if (!strcmp(ev->widget, d->win)) dialog_background(d);
    return false;
}

/* tk.Toplevel(self.root) with its title, geometry, transient and grab */
static AppDialog *dialog_new(App *app, const char *stem, const char *title, const char *geometry)
{
    Tkc *tk = app->tk;
    AppDialog *d = util_xcalloc(1, sizeof *d);
    d->app = app;
    d->win = tkc_widget(tk, "toplevel", ".", stem, (const char *)NULL);
    d->next = app->dialogs;
    app->dialogs = d;
    tkc_on_destroy(tk, d->win, on_dialog_destroy, d);
    dialog_background(d);
    tkc_bind(tk, d->win, "<<ThemeChanged>>", false, ev_dialog_theme_changed, d);
    TKC(tk, "wm", "protocol", d->win, "WM_DELETE_WINDOW", tkc_command(tk, d->win, close_dialog, d));
    if (TKC_TRY(tk, "wm", "state", ".") && !strcmp(tkc_result(tk), "withdrawn")) TKC(tk, "wm", "withdraw", d->win);
    TKC(tk, "wm", "title", d->win, title);
    TKC(tk, "wm", "geometry", d->win, geometry);
    TKC(tk, "wm", "transient", d->win, ".");
    TKC(tk, "grab", "set", d->win);
    return d;
}

static const char *frame(Tkc *tk, const char *parent, const char *stem)
{
    const char *path = TKW(tk, "ttk::frame", parent, stem, "-padding", "6");
    TKC(tk, "pack", path, "-fill", "x");
    return path;
}

static const char *label(Tkc *tk, const char *parent, const char *text)
{
    const char *path = TKW(tk, "ttk::label", parent, "label", "-text", text);
    TKC(tk, "pack", path, "-side", "left");
    return path;
}

static const char *button(AppDialog *d, const char *parent, const char *text, TkcFn fn)
{
    Tkc *tk = d->app->tk;
    const char *path = tkc_path(tk, parent, "button");
    TKC(tk, "ttk::button", path, "-text", text, "-command", tkc_command(tk, path, fn, d));
    return path;
}

/* the call that app.py would see raise: the error's class and text. Frees err. */
static _Noreturn void die_backup(const char *what, BackupGitErr *err)
{
    char text[2048];
    snprintf(text, sizeof text, "%s: %s: %s", what, err->type ? err->type : "Error", err->msg ? err->msg : "");
    backup_git_err_free(err);
    util_die("%s", text);
}

/* ---- Backups / Restore ---- */

/* f"pl{b.char_id:02x}" if b.char_id is not None else "all" */
static void char_text(const PyJson *id, char *out, size_t size)
{
    if (!id || pyjson_type(id) == PYJSON_NULL) snprintf(out, size, "all");
    else if (pyjson_type(id) == PYJSON_INT) snprintf(out, size, "pl%02" PRIx64, (uint64_t)pyjson_get_int(id));
    else if (pyjson_type(id) == PYJSON_BOOL) snprintf(out, size, "pl%02x", (unsigned)pyjson_get_bool(id));
    else util_die("backups: ValueError: a backup's char_id is not a number");
}

static void populate(AppDialog *d)
{
    App *app = d->app;
    Tkc *tk = app->tk;
    TKC(tk, d->tree, "children", "");
    StrList rows = tkc_result_list(tk);
    char *all = tkc_list((const char *const *)rows.v, rows.n);
    TKC(tk, d->tree, "delete", all);
    free(all);
    strlist_free(&rows);
    backup_git_info_list_free(&d->backups);

    BackupGitCharId cid = {tkc_var_get_bool(tk, d->var_filter), app->char_id};
    BackupGitErr err = {0};
    if (!backup_git_list_backups(&app->backup_mgr, cid, &d->backups, &err)) die_backup("list backups", &err);
    for (size_t i = 0; i < d->backups.n; i++) {
        const BackupGitInfo *b = &d->backups.v[i];
        char iid[24], who[32];
        snprintf(iid, sizeof iid, "%zu", i);
        char_text(b->char_id, who, sizeof who);
        char *kind = util_xstrdup(b->kind);
        for (char *p = kind; *p; p++)
            if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 'a' + 'A');
        const char *const values[] = {kind, b->timestamp, who, b->label, b->summary};
        char *list = tkc_list(values, 5);
        TKC(tk, d->tree, "insert", "", "end", "-id", iid, "-values", list);
        free(list);
        free(kind);
    }
}

static void on_filter(void *ctx) { populate(ctx); }

static void on_manual_backup(void *ctx)
{
    AppDialog *d = ctx;
    App *app = d->app;
    if (!app_mutation_begin(app, "Backup")) return;
    char summary[48];
    snprintf(summary, sizeof summary, "Manual backup for pl%02x", (unsigned)app->char_id);
    BackupGitCharId cid = {true, app->char_id};
    BackupGitInfo made = {0};
    BackupGitErr err = {0};
    bool ok = backup_git_create_snapshot(&app->backup_mgr, cid, "manual", summary, NULL, &made, &err);
    app_mutation_end(app);
    if (!ok)
        die_backup("manual backup", &err);
    backup_git_info_free(&made);
    populate(d);
}

/* the last part of a path */
static const char *base_name(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p; p++)
        if ((*p == '\\' || *p == '/') && p[1]) name = p + 1;
    return name;
}

/* false when the restore failed: *err says why */
static bool restore(AppDialog *d, const BackupGitInfo *info, BackupGitErr *err)
{
    App *app = d->app;
    Tkc *tk = app->tk;
    StrList restored = {0};
    BackupGitInfo safety = {0};
    bool has_safety = false;
    for (size_t i = 0; i < pyjson_arr_len(info->files); i++) {
        const char *path = pyjson_get_str(pyjson_arr_get(info->files, i));
        if (path && (util_startswith(path, "src/") || util_startswith(path, "src\\") ||
                     util_startswith(path, "include/") || util_startswith(path, "include\\"))) {
            if (!app_mark_rebuild_needed(app)) {
                err->type = "OSError";
                err->msg = util_xstrdup("Cannot persist rebuild-required state; restore refused");
                return false;
            }
            break;
        }
    }
    if (!backup_git_restore_backup(&app->backup_mgr, info, &restored, &has_safety, &safety, err)) return false;
    for (size_t i = 0; i < restored.n; i++) {
        const char *path = restored.v[i];
        if (util_startswith(path, "src/") || util_startswith(path, "src\\") ||
            util_startswith(path, "include/") || util_startswith(path, "include\\")) {
            app_note_sources_saved(app);
            break;
        }
    }
    backup_git_info_free(&safety); /* the safety snapshot stays on disk */
    if (!app_load_char(app, app->char_id, false)) {
        strlist_free(&restored);
        return true;
    }
    StrBuf text;
    sb_init(&text);
    sb_printf(&text, "Restored %zu files from backup '%s'.", restored.n, base_name(info->backup_dir));
    app_set_status(app, text.s);
    sb_clear(&text);
    char *paths = strlist_join(&restored, "\n");
    sb_printf(&text, "Restored %zu files:\n%s", restored.n, paths);
    free(paths);
    strlist_free(&restored);
    tkc_msg_info(tk, d->dead ? NULL : d->win, "Restore Complete", text.s);
    sb_free(&text);
    if (!d->dead) populate(d);
    return true;
}

static void on_restore(void *ctx)
{
    AppDialog *d = ctx;
    Tkc *tk = d->app->tk;
    TKC(tk, d->tree, "selection");
    StrList selected = tkc_result_list(tk);
    size_t at = selected.n ? (size_t)strtoul(selected.v[0], NULL, 10) : d->backups.n;
    strlist_free(&selected);
    if (at >= d->backups.n) return;
    const BackupGitInfo *info = &d->backups.v[at];
    if (!app_mutation_begin(d->app, "Restore")) return;
    StrBuf question;
    sb_init(&question);
    sb_printf(&question,
              "Restore %zu file(s) from '%s' (%s)?\nA safety backup of the current files will be saved first.",
              pyjson_arr_len(info->files), info->label, info->timestamp);
    StrList unsaved = app_unsaved_areas(d->app);
    if (unsaved.n) {
        sb_puts(&question, "\n\nThis will discard unsaved editor changes. Continue only if you want to discard them.");
        char *list = app_changes_summary(d->app, 12); /* the first 12 lines of the Changes list (app_changes.c) */
        if (*list) sb_printf(&question, "\n\n%s", list);
        free(list);
    }
    strlist_free(&unsaved);
    d->busy++; /* keeps d, and with it info, while the message boxes are up */
    bool yes = tkc_msg_yesno(tk, d->win, "Confirm Restore", question.s);
    sb_free(&question);
    BackupGitErr err = {0};
    bool failed = yes && !d->dead && !restore(d, info, &err);
    app_mutation_end(d->app);
    dialog_leave(d);
    if (failed) die_backup("restore backup", &err);
}

void app_open_backup_dialog(App *app)
{
    Tkc *tk = app->tk;
    AppDialog *d = dialog_new(app, "backups", "Backups & Restore (Originals + Snapshots)", "760x460");

    d->var_filter = tkc_var(tk, "backup_filter");
    tkc_var_set_int(tk, d->var_filter, 1);
    const char *top = frame(tk, d->win, "top");
    char text[48];
    snprintf(text, sizeof text, "Show only backups for pl%02x", (unsigned)app->char_id);
    const char *check = tkc_path(tk, top, "check");
    TKC(tk, "ttk::checkbutton", check, "-text", text, "-variable", d->var_filter, "-command",
        tkc_command(tk, check, on_filter, d));
    TKC(tk, "pack", check, "-side", "left");
    TKC(tk, "pack", button(d, top, "Create Manual Backup Now", on_manual_backup), "-side", "right");

    static const char *const columns[] = {"kind", "time", "char", "label", "summary"};
    static const char *const headings[] = {"Type", "Timestamp", "Char", "Label", "Summary"};
    static const char *const widths[] = {"75", "135", "55", "150", "320"};
    char *list = tkc_list(columns, 5);
    d->tree = TKW(tk, "ttk::treeview", d->win, "tree", "-columns", list, "-show", "headings");
    free(list);
    for (int i = 0; i < 5; i++) {
        TKC(tk, d->tree, "heading", columns[i], "-text", headings[i]);
        TKC(tk, d->tree, "column", columns[i], "-width", widths[i]);
    }
    TKC(tk, "pack", d->tree, "-fill", "both", "-expand", "1", "-padx", "6", "-pady", "4");

    const char *buttons = frame(tk, d->win, "buttons");
    TKC(tk, "pack", button(d, buttons, "Restore Selected Backup", on_restore), "-side", "left");
    TKC(tk, "pack", button(d, buttons, "Close", close_dialog), "-side", "right");
    populate(d);
    (void)theme_window_title_bar(app->theme, d->win);
}

/* ---- Git Commit ---- */

/* [p for p, v in file_vars.items() if v.get()] */
static StrList checked_paths(const AppDialog *d)
{
    StrList paths = {0};
    for (size_t i = 0; i < d->status.n; i++)
        if (tkc_var_get_bool(d->app->tk, d->file_vars[i])) strlist_push(&paths, d->status.v[i].path);
    return paths;
}

static void update_diff(void *ctx)
{
    AppDialog *d = ctx;
    Tkc *tk = d->app->tk;
    StrList paths = checked_paths(d);
    char *diff = NULL;
    if (paths.n) {
        BackupGitErr err = {0};
        if (!backup_git_get_diff(d->app->repo_root, &paths, DIFF_MAX_CHARS, &diff, &err)) {
            strlist_free(&paths);
            die_backup("git diff", &err);
        }
    }
    const char *shown = !paths.n ? "(Select files on the left to inspect diff)"
                        : *diff  ? diff
                                 : "(New untracked files or binary changes)";
    TKC(tk, d->diff_txt, "delete", "1.0", "end");
    TKC(tk, d->diff_txt, "insert", "1.0", shown);
    free(diff);
    strlist_free(&paths);
}

static bool group_has(const BackupGitGroup *group, const char *path)
{
    for (size_t i = 0; i < group->paths.n; i++)
        if (!strcmp(group->paths.v[i], path)) return true;
    return false;
}

/* The loaded character's balance document (doc) goes with its own groups ("Character data (pl05 ...)", "Character code
 * (pl05 ...)") while a Save of this editor wrote lines into it since its last commit (app_balance_doc.c), so that the
 * lines are committed with the changes they describe; the README of docs/balance/ goes the same way while a Save added
 * the character's line to its list. */
static bool balance_doc_goes(const AppDialog *d, const BackupGitGroup *group, const char *doc, const char *path)
{
    const uint64_t pending = !strcmp(path, doc)                ? d->app->balance_doc_pending
                             : !strcmp(path, BALANCE_DOC_LIST) ? d->app->balance_list_pending
                                                               : 0;
    if (!group || !(pending >> d->app->char_id & 1)) return false;
    char head[16];
    snprintf(head, sizeof head, "(pl%02x ", (unsigned)d->app->char_id & 0xffu);
    return strstr(group->title, head) != NULL;
}

static void apply_group(AppDialog *d)
{
    App *app = d->app;
    Tkc *tk = app->tk;
    TKC(tk, d->combo, "current");
    int64_t at = -1;
    tkc_result_int(tk, &at);
    const BackupGitGroup *group = at > 0 && (size_t)at <= d->groups.n ? &d->groups.v[at - 1] : NULL;
    char *doc = app_balance_doc_rel_path(app);
    for (size_t i = 0; i < d->status.n; i++)
        tkc_var_set_int(tk, d->file_vars[i], !group || group_has(group, d->status.v[i].path) ||
                                                   balance_doc_goes(d, group, doc, d->status.v[i].path));
    free(doc);
    free(d->msg_body);
    d->msg_body = NULL;
    if (group) {
        tkc_var_set(tk, d->var_msg, group->msg);
    } else {
        const ConstChar *c = constants_char_by_id(app->char_id);
        if (!c) util_die("git commit: KeyError: %d", app->char_id);
        StrBuf text;
        sb_init(&text);
        sb_printf(&text, "pl%02x (%s): ", (unsigned)app->char_id, c->name);
        char *subject = NULL;
        /* the changes saved since the last commit (app_changes.c), else the fixed text */
        if (app_changes_commit_text(app, text.s, &subject, &d->msg_body)) {
            tkc_var_set(tk, d->var_msg, subject);
            free(subject);
        } else {
            sb_puts(&text, "update move properties and hitboxes");
            tkc_var_set(tk, d->var_msg, text.s);
        }
        sb_free(&text);
    }
    if (d->var_body_note) {
        size_t lines = 0;
        for (const char *p = d->msg_body; p && *p; p++) lines += *p == '\n';
        StrBuf note;
        sb_init(&note);
        if (d->msg_body) sb_printf(&note, "The commit's body lists the %zu change(s) saved since the last commit.", lines + 1);
        tkc_var_set(tk, d->var_body_note, note.s ? note.s : "");
        sb_free(&note);
    }
    update_diff(d);
}

static bool on_group_selected(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    apply_group(ctx);
    return false;
}

/* the message of a commit with the saved changes: the subject line, a blank line, the changes (malloc'ed) */
static char *fmt_msg(const char *subject, const char *body)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s\n\n%s", subject, body);
    return sb_take(&sb);
}

static void on_commit(void *ctx)
{
    AppDialog *d = ctx;
    App *app = d->app;
    Tkc *tk = app->tk;
    if (!app_mutation_begin(app, "Git Commit")) return;
    StrList paths = checked_paths(d);
    bool with_doc = false; /* the loaded character's balance document is in this commit */
    bool with_list = false; /* and the README of docs/balance/, with every line the editor added to it */
    char *doc = app_balance_doc_rel_path(app);
    for (size_t i = 0; i < paths.n; i++) {
        with_doc |= !strcmp(paths.v[i], doc);
        with_list |= !strcmp(paths.v[i], BALANCE_DOC_LIST);
    }
    free(doc);
    char *message = d->msg_body ? fmt_msg(tkc_var_get(tk, d->var_msg), d->msg_body)
                                : util_xstrdup(tkc_var_get(tk, d->var_msg));
    bool ok = false;
    char *out = NULL;
    BackupGitErr err = {0};
    int kind = d->versioned ? mod_version_kind(tkc_var_get(tk, d->var_bump)) : -1;
    bool ran = d->versioned
        ? backup_git_commit_versioned(app->repo_root, &paths, message, kind, &ok, &out, &err)
        : backup_git_commit_files(app->repo_root, &paths, message, &ok, &out, &err);
    app_mutation_end(app);
    strlist_free(&paths);
    if (!ran) {
        free(message);
        die_backup("git commit", &err);
    }
    d->busy++;
    if (ok) {
        tkc_msg_info(tk, d->win, "Git Commit", out);
        StrBuf text;
        sb_init(&text);
        sb_printf(&text, "Git commit created: %s", message);
        app_set_status(app, text.s);
        sb_free(&text);
        if (d->msg_body && !app_changes_clear_saved(app)) /* the saved changes are in the commit now */
            app_report_error(app, "Committed, but the list of saved changes could not be emptied.");
        if (with_doc) app->balance_doc_pending &= ~(UINT64_C(1) << app->char_id); /* its lines are committed */
        if (with_list) app->balance_list_pending = 0;
        if (!d->dead) tkc_destroy(tk, d->win);
    } else {
        tkc_msg_error(tk, d->win, "Git Commit Failed", out);
    }
    free(out);
    free(message);
    dialog_leave(d);
}

/* the preset box: "All Modified Files" and one line per group; the first group is the one shown */
static void preset_row(AppDialog *d)
{
    Tkc *tk = d->app->tk;
    const char *top = frame(tk, d->win, "top");
    label(tk, top, "Logical Commit Group Preset:");
    StrList names = {0};
    strlist_push(&names, "All Modified Files");
    for (size_t i = 0; i < d->groups.n; i++) {
        StrBuf name;
        sb_init(&name);
        sb_printf(&name, "%s (%zu files)", d->groups.v[i].title, d->groups.v[i].paths.n);
        strlist_push(&names, name.s);
        sb_free(&name);
    }
    d->var_group = tkc_var(tk, "git_group");
    tkc_var_set(tk, d->var_group, names.v[names.n > 1]);
    char *values = tkc_list((const char *const *)names.v, names.n);
    d->combo = TKW(tk, "ttk::combobox", top, "combo", "-textvariable", d->var_group, "-values", values, "-state",
                   "readonly", "-width", "44");
    free(values);
    strlist_free(&names);
    TKC(tk, "pack", d->combo, "-side", "left", "-padx", "6");
}

static void forget_scroller(void *ctx)
{
    AppDialog *d = ctx;
    AppScrollers *all = &d->app->scrollers;
    for (size_t i = 0; i < all->n; i++) {
        if (all->v[i] != d->scroller) continue; /* the frame is freed: its pointer is only compared */
        memmove(&all->v[i], &all->v[i + 1], (all->n - i - 1) * sizeof all->v[0]);
        all->n--;
        break;
    }
}

/* "Files to Include", one check button per changed file, beside "Diff Preview" */
static void files_and_diff(AppDialog *d)
{
    App *app = d->app;
    Tkc *tk = app->tk;
    const char *mid = TKW(tk, "ttk::panedwindow", d->win, "mid", "-orient", "horizontal");
    TKC(tk, "pack", mid, "-fill", "both", "-expand", "1", "-padx", "6", "-pady", "4");
    const char *left = TKW(tk, "ttk::labelframe", mid, "files", "-text", "Files to Include", "-padding", "4");
    const char *right = TKW(tk, "ttk::labelframe", mid, "diff", "-text", "Diff Preview", "-padding", "4");
    TKC(tk, mid, "add", left, "-weight", "1");
    TKC(tk, mid, "add", right, "-weight", "2");

    d->scroller = scrollable_frame_new(tk, left);
    TKC(tk, "pack", scrollable_frame_path(d->scroller), "-fill", "both", "-expand", "1");
    VEC_PUSH(&app->scrollers, d->scroller);
    scrollable_frame_recolor(d->scroller, theme_c(app->theme, "bg")); /* a theme change reaches it through the list */
    tkc_on_destroy(tk, scrollable_frame_path(d->scroller), forget_scroller, d);
    d->file_vars = util_xcalloc(d->status.n ? d->status.n : 1, sizeof *d->file_vars);
    for (size_t i = 0; i < d->status.n; i++) {
        char name[32];
        snprintf(name, sizeof name, "git_file_%zu", i);
        d->file_vars[i] = tkc_var(tk, name);
        tkc_var_set_int(tk, d->file_vars[i], 0);
        char *mark = util_py_strip(d->status.v[i].st);
        StrBuf text;
        sb_init(&text);
        sb_printf(&text, "[%s] %s", *mark ? mark : "M", d->status.v[i].path);
        free(mark);
        const char *check = tkc_path(tk, scrollable_frame_inner(d->scroller), "check");
        TKC(tk, "ttk::checkbutton", check, "-text", text.s, "-variable", d->file_vars[i], "-command",
            tkc_command(tk, check, update_diff, d));
        TKC(tk, "pack", check, "-anchor", "w");
        sb_free(&text);
    }

    d->diff_txt = TKW(tk, "text", right, "text", "-font", "Consolas 9", "-wrap", "none");
    TKC(tk, "pack", d->diff_txt, "-fill", "both", "-expand", "1");
}

/* ("Recent: " + " | ".join(get_recent_commits(3)))[:95], malloc'ed */
static char *recent_text(const App *app)
{
    StrList log = {0};
    BackupGitErr err = {0};
    if (!backup_git_get_recent_commits(app->repo_root, 3, &log, &err)) die_backup("git log", &err);
    char *joined = strlist_join(&log, " | ");
    strlist_free(&log);
    StrBuf text;
    sb_init(&text);
    sb_printf(&text, "Recent: %s", joined);
    free(joined);
    char *all = sb_take(&text);
    size_t chars = 0;
    for (char *p = all; *p; p++) {
        if (((unsigned char)*p & 0xC0) != 0x80 && chars++ == RECENT_MAX_CHARS) {
            *p = '\0';
            break;
        }
    }
    return all;
}

void app_open_git_dialog(App *app)
{
    Tkc *tk = app->tk;
    if (!backup_git_is_repo(app->repo_root)) {
        char *root = backup_git_path_norm(app->repo_root);
        StrBuf text;
        sb_init(&text);
        sb_printf(&text, "Not a git repository: %s", root);
        free(root);
        tkc_msg_error(tk, NULL, "Git", text.s);
        sb_free(&text);
        return;
    }
    AppDialog *d = dialog_new(app, "git", "Git Commit Changes (Single-Responsibility Commits)", "860x580");
    char *version_path = util_path_join(app->repo_root, "VERSION");
    d->versioned = util_file_exists(version_path);
    free(version_path);

    BackupGitErr err = {0};
    if (!backup_git_get_status(app->repo_root, &d->status, &err)) die_backup("git status", &err);
    BackupGitCharId active = {true, app->char_id};
    backup_git_suggest_commit_groups(&d->status, active, &d->groups);

    preset_row(d);
    if (d->versioned) {
        const char *row = frame(tk, d->win, "bump");
        label(tk, row, "Choose bump kind (required):");
        d->var_bump = tkc_var(tk, "git_bump");
        tkc_var_set(tk, d->var_bump, "");
        const char *combo = TKW(tk, "ttk::combobox", row, "kind", "-textvariable", d->var_bump,
                                "-values", "roadmap major minor fix", "-state", "readonly", "-width", "14");
        TKC(tk, "pack", combo, "-side", "left", "-padx", "6");
    }
    files_and_diff(d);

    const char *msg_row = frame(tk, d->win, "message");
    label(tk, msg_row, "Commit Message:");
    d->var_msg = tkc_var(tk, "git_msg");
    const char *entry = TKW(tk, "ttk::entry", msg_row, "entry", "-textvariable", d->var_msg);
    TKC(tk, "pack", entry, "-side", "left", "-fill", "x", "-expand", "1", "-padx", "6");

    const char *body_row = frame(tk, d->win, "body");
    d->var_body_note = tkc_var(tk, "git_body_note");
    tkc_var_set(tk, d->var_body_note, "");
    const char *body_note = TKW(tk, "ttk::label", body_row, "label", "-textvariable", d->var_body_note);
    TKC(tk, "pack", body_note, "-side", "left");

    tkc_bind(tk, d->combo, "<<ComboboxSelected>>", false, on_group_selected, d);
    if (!d->status.n) tkc_var_set(tk, d->var_msg, "(Working tree clean - no changes to commit)");
    else apply_group(d);

    const char *bottom = frame(tk, d->win, "bottom");
    char *recent = recent_text(app);
    const char *log = label(tk, bottom, recent);
    free(recent);
    TKC(tk, log, "configure", "-style", "Muted.TLabel");
    TKC(tk, "pack", button(d, bottom, "Cancel", close_dialog), "-side", "right", "-padx", "2");
    TKC(tk, "pack", button(d, bottom, "Commit Selected Files", on_commit), "-side", "right", "-padx", "2");
    (void)theme_window_title_bar(app->theme, d->win);
}

void app_dialogs_free(App *app)
{
    if (!app) return;
    while (app->dialogs) {
        AppDialog *d = app->dialogs;
        app->dialogs = d->next;
        dialog_free(d);
    }
}
