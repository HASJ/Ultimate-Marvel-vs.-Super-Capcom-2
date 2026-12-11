/* app_output: the Output pane and the day's log file.
 *
 * The pane sits between the workspaces and the status bar: a fold group titled "Output" (fold_group.c), folded at
 * start, whose body is a ttk::notebook (app->output_notebook) with two tabs: "Output", holding a read-only text and
 * its scrollbar, and "Changes", the list of unsaved changes, which app_changes.c builds and fills. Each line reads "HH:MM:SS  <text>" (local time); a text of several lines continues on lines indented to
 * the text. A line has one of three kinds, each a text tag of its name: status (every text app_set_status shows, but
 * not the running clocks of the jobs), job (the output of Rebuild EXE and Measure & Update Movelist, and their result),
 * and error (app_report_error), which the theme's "warn" colour marks. The text keeps output_max_lines lines
 * (APP_OUTPUT_MAX_LINES when 0) and drops the oldest.
 *
 * Whether the pane is open is remembered with the folded frame groups: the name "Output pane open" is in
 * app->folded_groups while it is open, so a state file that names no such entry (an older one, or none) leaves it folded;
 * app_output_sync_fold applies the set after a restore.
 *
 * Every line is also appended to <log dir>/YYYY-MM-DD.log, the day of the line, flushed per line, once
 * app_output_set_log_dir has named the folder: the start-up does so (backups/move_editor/logs under the repository)
 * only when it remembers state, so a hidden or withdrawn editor and the tests write no file. A failed write is
 * reported once in the pane and ends the logging. */
#include "app.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "fold_group.h"

const char APP_OUTPUT_OPEN_NAME[] = "Output pane open";

static const char *const KIND_TAGS[3] = {"status", "job", "error"};
static const char KIND_LETTERS[3] = {'s', 'j', 'e'};
enum { INDENT = 10 }; /* the width of "HH:MM:SS  " */

static bool widget_alive(App *app)
{
    return app->output_text && TKC_TRY(app->tk, "winfo", "exists", app->output_text) &&
           !strcmp(tkc_result(app->tk), "1");
}

static int max_lines(const App *app)
{
    return app->output_max_lines > 0 ? app->output_max_lines : APP_OUTPUT_MAX_LINES;
}

/* "HH:MM:SS  text", the lines after the first indented to the text; malloc'ed */
static char *format_line(const SYSTEMTIME *st, const char *text)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%02u:%02u:%02u  ", (unsigned)st->wHour, (unsigned)st->wMinute, (unsigned)st->wSecond);
    for (const char *p = text; *p; p++) {
        if (*p == '\r' && p[1] == '\n') continue;
        sb_putc(&sb, *p);
        if (*p == '\n') sb_printf(&sb, "%*s", INDENT, "");
    }
    return sb_take(&sb);
}

static wchar_t *wide_path(const char *path)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
    if (n <= 0) return NULL;
    wchar_t *w = util_xmalloc((size_t)n * sizeof *w);
    MultiByteToWideChar(CP_UTF8, 0, path, -1, w, n);
    return w;
}

/* Appends text (one or more lines, each ending with a newline) to the day's file; false on any failure. */
static bool log_write(const char *dir, const SYSTEMTIME *st, const char *text)
{
    if (!util_mkdirs(dir)) return false;
    char name[32];
    snprintf(name, sizeof name, "%04u-%02u-%02u.log", (unsigned)st->wYear, (unsigned)st->wMonth, (unsigned)st->wDay);
    char *path = util_path_join(dir, name);
    wchar_t *w = wide_path(path);
    free(path);
    FILE *f = w ? _wfopen(w, L"ab") : NULL;
    free(w);
    if (!f) return false;
    size_t len = strlen(text);
    bool ok = fwrite(text, 1, len, f) == len;
    ok = fflush(f) == 0 && ok;
    ok = fclose(f) == 0 && ok;
    return ok;
}

static void append_line(App *app, AppOutKind kind, const char *line);

/* A log write failed: the logging stops, and the pane says so once (not into the file). */
static void log_failed(App *app)
{
    char *dir = app->output_log_dir;
    app->output_log_dir = NULL;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "The log file in %s could not be written; this session is no longer logged to a file.", dir);
    SYSTEMTIME st;
    GetLocalTime(&st);
    char *line = format_line(&st, sb.s);
    append_line(app, APP_OUT_ERROR, line);
    free(line);
    sb_free(&sb);
    free(dir);
}

/* Puts one formatted line into the text (or the pending list before the pane exists) and drops the oldest lines. */
static void append_line(App *app, AppOutKind kind, const char *line)
{
    if (!app->output_text) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%c%s", KIND_LETTERS[kind], line);
        strlist_push(&app->output_pending, sb.s);
        sb_free(&sb);
        return;
    }
    if (!widget_alive(app)) return; /* the window is gone: only the file still gets the line */
    Tkc *tk = app->tk;
    const char *t = app->output_text;
    char *with_nl = util_xmalloc(strlen(line) + 2);
    sprintf(with_nl, "%s\n", line);
    TKC_TRY(tk, t, "configure", "-state", "normal");
    TKC_TRY(tk, t, "insert", "end-1c", with_nl, KIND_TAGS[kind]);
    free(with_nl);
    int64_t lines = 0;
    if (TKC_TRY(tk, t, "count", "-lines", "1.0", "end-1c") && tkc_result_int(tk, &lines) && lines > max_lines(app)) {
        char upto[32];
        snprintf(upto, sizeof upto, "%lld.0", (long long)(lines - max_lines(app) + 1));
        TKC_TRY(tk, t, "delete", "1.0", upto);
    }
    TKC_TRY(tk, t, "configure", "-state", "disabled");
    TKC_TRY(tk, t, "see", "end-1c");
}

void app_output_append(App *app, AppOutKind kind, const char *text)
{
    if (!app || !app->tk || !text) return;
    if ((unsigned)kind > APP_OUT_ERROR) kind = APP_OUT_STATUS;
    char *last = util_xstrdup(text);
    free(app->output_last);
    app->output_last = last;
    SYSTEMTIME st;
    GetLocalTime(&st);
    char *line = format_line(&st, text);
    append_line(app, kind, line);
    if (app->output_log_dir) {
        char *with_nl = util_xmalloc(strlen(line) + 2);
        sprintf(with_nl, "%s\n", line);
        bool ok = log_write(app->output_log_dir, &st, with_nl);
        free(with_nl);
        if (!ok) log_failed(app);
    }
    free(line);
}

const char *app_output_last(const App *app)
{
    return app && app->output_last ? app->output_last : NULL;
}

static void report(App *app, const char *text)
{
    fprintf(stderr, "error: %s\n", text);
    if (!app || !app->tk) return;
    /* the same error again (a redraw that keeps failing) adds no line and leaves the pane as the user left it */
    bool again = app->output_last && !strcmp(app->output_last, text);
    if (!again) app_output_append(app, APP_OUT_ERROR, text);
    app_set_status_quiet(app, text);
    if (!again) app_output_show(app);
}

void app_report_error(App *app, const char *f, ...)
{
    StrBuf sb;
    sb_init(&sb);
    va_list ap;
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    report(app, sb.s);
    sb_free(&sb);
}

/* The Apps whose pane is built, by their Tkc: a helper that has only the Tkc reports through its App. */
typedef struct {
    Tkc *tk;
    App *app;
} TkApp;
static VEC(TkApp) tk_apps;

void app_report_error_tk(Tkc *tk, const char *f, ...)
{
    StrBuf sb;
    sb_init(&sb);
    va_list ap;
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    App *app = NULL;
    for (size_t i = 0; i < tk_apps.n && !app; i++)
        if (tk_apps.v[i].tk == tk) app = tk_apps.v[i].app;
    report(app, sb.s);
    sb_free(&sb);
}

char *app_output_text(const App *app)
{
    if (!app) return util_xstrdup("");
    App *a = (App *)app;
    StrBuf sb;
    sb_init(&sb);
    if (a->output_text && widget_alive(a) && TKC_TRY(a->tk, a->output_text, "get", "1.0", "end-1c"))
        sb_printf(&sb, "%s", tkc_result(a->tk));
    for (size_t i = 0; i < a->output_pending.n; i++) sb_printf(&sb, "%s\n", a->output_pending.v[i] + 1);
    return sb_take(&sb);
}

bool app_output_folded(const App *app)
{
    return !app || !app->output_fold || fold_group_folded(app->output_fold);
}

void app_output_show(App *app)
{
    if (app && app->output_fold && widget_alive(app)) fold_group_set_folded(app->output_fold, false, true);
}

static void on_output_folded(void *ctx, FoldGroup *g)
{
    App *app = ctx;
    if (fold_group_folded(g)) smap_del(&app->folded_groups, APP_OUTPUT_OPEN_NAME);
    else smap_set(&app->folded_groups, APP_OUTPUT_OPEN_NAME, smap_val_i(1));
}

void app_output_sync_fold(App *app)
{
    if (!app || !app->output_fold) return;
    fold_group_set_folded(app->output_fold, !smap_get(&app->folded_groups, APP_OUTPUT_OPEN_NAME, NULL), false);
}

void app_output_apply_theme(App *app)
{
    if (!app || !app->output_text || !app->theme) return;
    Theme *th = app->theme;
    TKC_TRY(app->tk, app->output_text, "configure", "-background", theme_c(th, "field_bg"), "-foreground",
            theme_c(th, "field_fg"), "-insertbackground", theme_c(th, "field_fg"), "-selectbackground",
            theme_c(th, "select"), "-selectforeground", theme_c(th, "select_fg"));
    TKC_TRY(app->tk, app->output_text, "tag", "configure", "error", "-foreground", theme_c(th, "warn"));
}

void app_build_output_pane(App *app)
{
    Tkc *tk = app->tk;
    TkApp entry = {tk, app};
    VEC_PUSH(&tk_apps, entry);
    FoldGroup *g = fold_group_new(tk, ".", "Output", on_output_folded, app);
    app->output_fold = g;
    TKC(tk, "pack", fold_group_path(g), "-fill", "x", "-side", "bottom", "-padx", "6", "-pady", "0 2");
    tooltip_attach(app->tips, fold_group_header(g), tooltip_field("output_pane"));
    app->output_notebook = tkc_widget(tk, "ttk::notebook", fold_group_body(g), "notebook", (const char *)NULL);
    TKC(tk, "pack", app->output_notebook, "-fill", "both", "-expand", "1");
    const char *tab = tkc_widget(tk, "ttk::frame", app->output_notebook, "frame", (const char *)NULL);
    TKC(tk, app->output_notebook, "add", tab, "-text", "Output");
    const char *text = tkc_path(tk, tab, "text");
    const char *bar = tkc_path(tk, tab, "scrollbar");
    char *ycmd = util_xmalloc(strlen(bar) + 8);
    sprintf(ycmd, "%s set", bar);
    TKC(tk, "text", text, "-height", "8", "-wrap", "none", "-borderwidth", "0", "-highlightthickness", "0",
        "-yscrollcommand", ycmd);
    free(ycmd);
    char *scmd = util_xmalloc(strlen(text) + 8);
    sprintf(scmd, "%s yview", text);
    TKC(tk, "ttk::scrollbar", bar, "-orient", "vertical", "-command", scmd);
    free(scmd);
    TKC(tk, "pack", bar, "-side", "right", "-fill", "y");
    TKC(tk, "pack", text, "-side", "left", "-fill", "both", "-expand", "1");
    app->output_text = text;
    tooltip_attach(app->tips, text, tooltip_field("output_text"));
    app_output_apply_theme(app);
    TKC(tk, text, "configure", "-state", "disabled");
    app_build_changes_tab(app); /* the second tab, the unsaved changes (app_changes.c) */
    fold_group_set_folded(g, true, false); /* folded at start; the set names it only while it is open */
    for (size_t i = 0; i < app->output_pending.n; i++) {
        const char *p = app->output_pending.v[i];
        AppOutKind kind = p[0] == 'e' ? APP_OUT_ERROR : p[0] == 'j' ? APP_OUT_JOB : APP_OUT_STATUS;
        append_line(app, kind, p + 1);
    }
    strlist_free(&app->output_pending);
}

void app_output_set_log_dir(App *app, const char *dir)
{
    if (!app) return;
    free(app->output_log_dir);
    app->output_log_dir = NULL;
    if (!dir) return;
    app->output_log_dir = util_xstrdup(dir);
    /* the lines of the start-up, appended before the folder was known */
    char *text = app_output_text(app);
    if (*text) {
        SYSTEMTIME st;
        GetLocalTime(&st);
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s%s", text, util_endswith(text, "\n") ? "" : "\n");
        if (!log_write(app->output_log_dir, &st, sb.s)) log_failed(app);
        sb_free(&sb);
    }
    free(text);
}

void app_output_free(App *app)
{
    if (!app) return;
    for (size_t i = 0; i < tk_apps.n; i++) {
        if (tk_apps.v[i].app != app) continue;
        tk_apps.v[i] = tk_apps.v[tk_apps.n - 1];
        tk_apps.n--;
        break;
    }
    if (!tk_apps.n) VEC_FREE(&tk_apps);
    free(app->output_last);
    app->output_last = NULL;
    strlist_free(&app->output_pending);
    free(app->output_log_dir);
    app->output_log_dir = NULL;
    app->output_fold = NULL;
    app->output_text = NULL;
    app->output_notebook = NULL;
}
