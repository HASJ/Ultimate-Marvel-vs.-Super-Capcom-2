/* app_tables_batch: one decision for many attack rows in the Tables workspace (Tables, stage 2).
 *
 * The attack rows table takes several selected rows (movelist_table.c's multiselect: Ctrl+click, Shift+click, Ctrl+A).
 * Three commands act on them, each a button of the workspace's bar, an entry of the table's right-click menu and, but
 * for Scale Column, a key of the table (app_keys.c); app_cannot.c's app_cmd_attack_* say why when one cannot act.
 *
 * - Scale Column... opens a window for the selected rows: the column (the number columns; the one last clicked is
 *   preselected, and the window says so when that column has no numbers), "Scale by" a percent or "Set to" a whole
 *   number, the rounding rule in words, and a preview of every row's old and new value: a row that would not change is
 *   greyed (the theme's muted colour), one that would leave the hit form's range is in the error colour (warn). Apply is
 *   disabled while the input is not a number, nothing would change or any row is out of range, and the window says
 *   which rows and what the range is: one row out of range refuses the whole batch. A row at 0 stays 0 under a percent;
 *   the window counts them. Apply writes the changed rows with app_attack_rows_write (app_gauge.c: the form's range
 *   check, one undo step named for it, the table's changed tag and the Changes list as after a cell edit), puts what it
 *   did in the status line and closes.
 * - Copy Row Values remembers the values of one row (every number and choice column, and its bounce rule) with the
 *   character it was copied from; the row's name and note are never copied.
 * - Paste Row Values... opens the same kind of window: a check button per field (the numbers ticked, the choices
 *   Guard, Strength, Element, Reaction Type and Bounce Property not), and per selected row what would change. Apply is
 *   one undo step ("paste row 0x12 onto 3 rows"). A paste after a character switch is refused with the reason.
 *
 * The window is one at a time (app->batch_dialog; opening another closes it); it is transient, grabs the input and
 * follows the theme as the Backups window does (app_dialogs.c). */
#include "app.h"

#include <ctype.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "keymap.h"
#include "tooltip.h"

#define ROUNDING_TEXT                                                                                                   \
    "Rounding: to the nearest whole number, halves away from zero (12.5 becomes 13, -12.5 becomes -13). A row at 0 "  \
    "stays 0."

static void tip(App *app, const char *widget, const char *key)
{
    const char *text = tooltip_field(key);
    if (text && app->tips) tooltip_attach(app->tips, widget, text);
}

/* ---- numbers as typed ---- */

/* "-10", "+12.5", ".5", "10%": an optional sign, digits with an optional decimal part, an optional percent sign;
 * spaces around allowed. */
static bool parse_percent(const char *text, double *out)
{
    const char *p = text;
    while (isspace((unsigned char)*p)) p++;
    const char *start = p;
    if (*p == '+' || *p == '-') p++;
    size_t digits = 0;
    while (isdigit((unsigned char)*p)) p++, digits++;
    if (*p == '.') {
        p++;
        while (isdigit((unsigned char)*p)) p++, digits++;
    }
    if (!digits) return false;
    char *number = util_xstrndup(start, (size_t)(p - start));
    *out = strtod(number, NULL);
    free(number);
    while (isspace((unsigned char)*p)) p++;
    if (*p == '%') p++;
    while (isspace((unsigned char)*p)) p++;
    return !*p;
}

/* "12", "-3", "+7": a whole number with an optional sign, spaces around allowed. */
static bool parse_whole(const char *text, int64_t *out)
{
    const char *p = text;
    while (isspace((unsigned char)*p)) p++;
    const char *start = p;
    if (*p == '+' || *p == '-') p++;
    size_t digits = 0;
    while (isdigit((unsigned char)*p)) p++, digits++;
    const char *end = p;
    while (isspace((unsigned char)*p)) p++;
    if (!digits || *p || digits > 9) return false;
    char *number = util_xstrndup(start, (size_t)(end - start));
    *out = strtoll(number, NULL, 10);
    free(number);
    return true;
}

/* old scaled by pct percent, rounded to the nearest whole number with halves away from zero; a tiny margin keeps a half
 * that the double arithmetic put just under .5 a half */
static int64_t scaled(int64_t old, double pct)
{
    double v = (double)old * (100.0 + pct) / 100.0;
    double r = floor(fabs(v) + 0.5 + 1e-9);
    return (int64_t)(v < 0 ? -r : r);
}

static const char *plural(size_t n)
{
    return n == 1 ? "" : "s";
}

/* ---- the window ---- */

static void update(void *ctx);

static void free_dialog(AppBatchDialog *d)
{
    free(d->rows);
    free(d->note);
    free(d);
}

static void drop_var(Tkc *tk, const char *var, AppBatchDialog *d)
{
    if (!var) return;
    tkc_var_untrace(tk, var, update, d);
    tkc_var_drop(tk, var);
}

static void on_dialog_destroy(void *ctx)
{
    AppBatchDialog *d = ctx;
    App *app = d->app;
    Tkc *tk = app->tk;
    if (app->batch_dialog == d) app->batch_dialog = NULL;
    drop_var(tk, d->var_column, d);
    drop_var(tk, d->var_mode, d);
    drop_var(tk, d->var_percent, d);
    drop_var(tk, d->var_value, d);
    drop_var(tk, d->var_message, d);
    for (size_t i = 0; i < d->n_fields; i++) drop_var(tk, d->field_vars[i], d);
    free_dialog(d);
}

void app_attack_batch_close(App *app)
{
    if (app->batch_dialog) tkc_destroy(app->tk, app->batch_dialog->win);
}

static void on_close(void *ctx)
{
    AppBatchDialog *d = ctx;
    app_attack_batch_close(d->app);
}

static void on_apply(void *ctx)
{
    AppBatchDialog *d = ctx;
    app_attack_batch_apply(d->app);
}

/* the window's colours: its background, and the preview's greyed and error rows */
static void dialog_colors(AppBatchDialog *d)
{
    Tkc *tk = d->app->tk;
    Theme *th = d->app->theme;
    TKC(tk, d->win, "configure", "-background", theme_c(th, "bg"));
    if (d->preview) {
        TKC(tk, d->preview, "tag", "configure", "same", "-foreground", theme_c(th, "muted"));
        TKC(tk, d->preview, "tag", "configure", "error", "-foreground", theme_c(th, "warn"));
    }
}

static bool on_theme_changed(void *ctx, const TkcEvent *ev)
{
    AppBatchDialog *d = ctx;
    if (!strcmp(ev->widget, d->win)) dialog_colors(d);
    return false;
}

static AppBatchDialog *dialog_new(App *app, bool paste, const char *title)
{
    app_attack_batch_close(app);
    Tkc *tk = app->tk;
    AppBatchDialog *d = util_xcalloc(1, sizeof *d);
    d->app = app;
    d->paste = paste;
    d->char_id = app->char_id;
    StrList keys = {0};
    movelist_table_selected_keys(app->attack_table, &keys);
    d->rows = util_xcalloc(keys.n ? keys.n : 1, sizeof *d->rows);
    for (size_t i = 0; i < keys.n; i++) d->rows[d->n_rows++] = strtoll(keys.v[i], NULL, 10);
    strlist_free(&keys);
    d->win = tkc_widget(tk, "toplevel", ".", "batch", (const char *)NULL);
    app->batch_dialog = d;
    tkc_on_destroy(tk, d->win, on_dialog_destroy, d);
    tkc_bind(tk, d->win, "<<ThemeChanged>>", false, on_theme_changed, d);
    TKC(tk, "wm", "protocol", d->win, "WM_DELETE_WINDOW", tkc_command(tk, d->win, on_close, d));
    if (TKC_TRY(tk, "wm", "state", ".") && !strcmp(tkc_result(tk), "withdrawn")) TKC(tk, "wm", "withdraw", d->win);
    TKC(tk, "wm", "title", d->win, title);
    TKC(tk, "wm", "transient", d->win, ".");
    d->var_message = tkc_var(tk, "batch_message");
    return d;
}

static const char *frame(Tkc *tk, const char *parent)
{
    const char *path = TKW(tk, "ttk::frame", parent, "frame", "-padding", "6 3");
    TKC(tk, "pack", path, "-fill", "x");
    return path;
}

/* the preview's treeview with its columns, the message and the Apply and Cancel buttons; then the grab */
static void dialog_finish(AppBatchDialog *d, const char *const *ids, const char *const *headings, const int *widths,
                          size_t ncols)
{
    App *app = d->app;
    Tkc *tk = app->tk;
    const char *box = TKW(tk, "ttk::frame", d->win, "preview", "-padding", "6 3");
    TKC(tk, "pack", box, "-fill", "both", "-expand", "1");
    char *list = tkc_list(ids, ncols);
    d->preview = TKW(tk, "ttk::treeview", box, "tree", "-columns", list, "-show", "headings", "-height", "12",
                     "-selectmode", "none");
    free(list);
    for (size_t i = 0; i < ncols; i++) {
        char width[16];
        snprintf(width, sizeof width, "%d", widths[i]);
        TKC(tk, d->preview, "heading", ids[i], "-text", headings[i]);
        TKC(tk, d->preview, "column", ids[i], "-width", width, "-stretch", i + 1 == ncols ? "1" : "0", "-anchor", "w");
    }
    const char *bar = TKW(tk, "ttk::scrollbar", box, "scroll", "-orient", "vertical");
    const char *yview[] = {d->preview, "yview"}, *yset[] = {bar, "set"};
    char *cmd = tkc_list(yview, 2);
    TKC(tk, bar, "configure", "-command", cmd);
    free(cmd);
    cmd = tkc_list(yset, 2);
    TKC(tk, d->preview, "configure", "-yscrollcommand", cmd);
    free(cmd);
    TKC(tk, "pack", d->preview, "-side", "left", "-fill", "both", "-expand", "1");
    TKC(tk, "pack", bar, "-side", "right", "-fill", "y");
    tip(app, d->preview, "batch_preview");

    const char *msg = TKW(tk, "ttk::label", d->win, "message", "-textvariable", d->var_message, "-wraplength", "560",
                          "-justify", "left", "-padding", "6 3");
    TKC(tk, "pack", msg, "-fill", "x");
    const char *buttons = frame(tk, d->win);
    d->btn_cancel = TKW(tk, "ttk::button", buttons, "button", "-text", "Cancel", "-command",
                        tkc_command(tk, buttons, on_close, d));
    TKC(tk, "pack", d->btn_cancel, "-side", "right");
    d->btn_apply = TKW(tk, "ttk::button", buttons, "button", "-text", "Apply", "-command",
                       tkc_command(tk, buttons, on_apply, d));
    TKC(tk, "pack", d->btn_apply, "-side", "right", "-padx", "0 6");
    tip(app, d->btn_apply, "batch_apply");
    dialog_colors(d);
    (void)theme_window_title_bar(app->theme, d->win);
    update(d);
    TKC(tk, "grab", "set", d->win);
}

/* the preview's rows go; then one is added per call */
static void preview_clear(AppBatchDialog *d)
{
    Tkc *tk = d->app->tk;
    TKC(tk, d->preview, "children", "");
    char *kids = util_xstrdup(tkc_result(tk));
    if (*kids) TKC(tk, d->preview, "delete", kids);
    free(kids);
}

static void preview_add(AppBatchDialog *d, const char *const *values, size_t n, const char *tag)
{
    char *list = tkc_list(values, n);
    TKC(d->app->tk, d->preview, "insert", "", "end", "-values", list, "-tags", tag ? tag : "");
    free(list);
}

static void set_apply(AppBatchDialog *d, bool enabled)
{
    TKC(d->app->tk, d->btn_apply, "state", enabled ? "!disabled" : "disabled");
}

/* "0x03" */
static char *row_text(int64_t row)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "0x%02llX", (long long)row);
    return sb_take(&sb);
}

/* The window's rows still name this character's rows (a load since it opened would make them another's) */
static bool rows_valid(const AppBatchDialog *d)
{
    const App *app = d->app;
    if (app->char_id != d->char_id || !app->char_data) return false;
    for (size_t i = 0; i < d->n_rows; i++)
        if (d->rows[i] < 0 || (uint64_t)d->rows[i] >= app->char_data->hit_data.n) return false;
    return true;
}

#define STALE_TEXT "The character changed since this window opened: close it and open it again."

/* ---- Scale Column ---- */

/* the number column the window's combobox names, or SIZE_MAX */
static size_t scale_column(const AppBatchDialog *d)
{
    const char *heading = tkc_var_get(d->app->tk, d->var_column);
    for (size_t c = 0; c < app_attack_column_count(); c++) {
        const AppAttackColumn *col = app_attack_column(c);
        if (col->kind == APP_ATTACK_NUMBER && !strcmp(col->heading, heading)) return c;
    }
    return SIZE_MAX;
}

/* What Scale Column would do, from the window's variables: the writes of the rows that change (into *writes, owned by
 * the caller; NULL when Apply cannot act), the preview's rows when fill, the message, the step's name and the status
 * line's text. Its count of changed rows. */
static size_t scale_plan(AppBatchDialog *d, bool fill, AppAttackWrite **writes, StrBuf *msg, StrBuf *step,
                         StrBuf *done)
{
    App *app = d->app;
    Tkc *tk = app->tk;
    *writes = NULL;
    if (d->note) sb_printf(msg, "%s ", d->note);
    if (fill) preview_clear(d);
    if (!rows_valid(d)) {
        sb_puts(msg, STALE_TEXT);
        return 0;
    }
    size_t c = scale_column(d);
    const AppAttackColumn *col = c == SIZE_MAX ? NULL : app_attack_column(c);
    bool set = !strcmp(tkc_var_get(tk, d->var_mode), "set");
    double pct = 0;
    int64_t value = 0;
    bool valid = col != NULL;
    if (!col) {
        sb_puts(msg, "Pick the column to change.");
    } else if (set) {
        valid = parse_whole(tkc_var_get(tk, d->var_value), &value);
        if (!valid) sb_puts(msg, "Type the whole number every selected row gets (an optional sign, no decimals).");
    } else {
        valid = parse_percent(tkc_var_get(tk, d->var_percent), &pct) && pct >= -100 && pct <= 1000;
        if (!valid) sb_puts(msg, "Type a percent from -100 to +1000 (a number with an optional sign and decimals: -10 "
                                 "is 10% less).");
    }
    AppAttackWrite *w = util_xcalloc(d->n_rows ? d->n_rows : 1, sizeof *w);
    size_t changed = 0, zeros = 0, out = 0;
    StrBuf outs;
    sb_init(&outs);
    for (size_t i = 0; i < d->n_rows; i++) {
        int64_t row = d->rows[i];
        int64_t old = col ? app_attack_value(app, row, c) : 0;
        int64_t now = !valid ? old : set ? value : old == 0 ? 0 : scaled(old, pct);
        bool zero = valid && !set && old == 0;
        bool bad = valid && (now < col->lo || now > col->hi);
        zeros += zero;
        if (bad) {
            if (out < 6) sb_printf(&outs, "%s0x%02llX: %" PRId64, out ? ", " : "", (long long)row, now);
            out++;
        } else if (valid && now != old) {
            w[changed++] = (AppAttackWrite){row, c, now, NULL};
        }
        if (fill) {
            char *rt = row_text(row);
            char *name = app_attack_value_text(app, row, app_attack_column_index("name"));
            char olds[32], nows[32];
            snprintf(olds, sizeof olds, "%" PRId64, old);
            snprintf(nows, sizeof nows, "%" PRId64, now);
            const char *values[] = {rt, name, col ? olds : "", valid ? nows : ""};
            preview_add(d, values, 4, bad ? "error" : (!valid || now == old) ? "same" : NULL);
            free(rt);
            free(name);
        }
    }
    if (valid) {
        if (out) {
            if (out > 6) sb_printf(&outs, " and %zu more", out - 6);
            sb_printf(msg, "%zu row%s would leave %d to %d (%s): one row out of range refuses the whole batch.", out,
                      plural(out), col->lo, col->hi, outs.s);
        } else if (!changed) {
            sb_puts(msg, "Nothing would change.");
        } else {
            sb_printf(msg, "%zu of %zu row%s change.", changed, d->n_rows, plural(d->n_rows));
        }
        if (zeros) sb_printf(msg, " %zu row%s at 0 stay%s 0.", zeros, plural(zeros), zeros == 1 ? "s" : "");
    }
    sb_free(&outs);
    if (!valid || out || !changed) {
        free(w);
        return 0;
    }
    char how[48];
    if (set) snprintf(how, sizeof how, "to %" PRId64, value);
    else snprintf(how, sizeof how, "by %+g%%", pct);
    sb_printf(step, "%s %s %s on %zu row%s", set ? "set" : "scale", col->heading, how, changed, plural(changed));
    sb_printf(done, "%s %s %s on %zu row%s", set ? "Set" : "Scaled", col->heading, how, changed, plural(changed));
    if (zeros) sb_printf(done, " (%zu row%s at 0 kept 0)", zeros, plural(zeros));
    sb_puts(done, ". Ctrl+Z to undo.");
    *writes = w;
    return changed;
}

static void scale_mode_states(AppBatchDialog *d)
{
    Tkc *tk = d->app->tk;
    bool set = !strcmp(tkc_var_get(tk, d->var_mode), "set");
    TKC(tk, d->ent_percent, "state", set ? "disabled" : "!disabled");
    TKC(tk, d->ent_value, "state", set ? "!disabled" : "disabled");
}

void app_attack_scale_open(App *app)
{
    if (!app->attack_table || !app->char_data || !movelist_table_selected_count(app->attack_table)) return;
    Tkc *tk = app->tk;
    AppBatchDialog *d = dialog_new(app, false, "Scale Column");
    /* the column: the one last clicked when it is a number column */
    size_t clicked = app_attack_column_index(movelist_table_current_column(app->attack_table));
    const AppAttackColumn *col = clicked == SIZE_MAX ? NULL : app_attack_column(clicked);
    const char *headings[APP_BATCH_MAX_FIELDS];
    size_t n = 0;
    for (size_t c = 0; c < app_attack_column_count() && n < APP_BATCH_MAX_FIELDS; c++)
        if (app_attack_column(c)->kind == APP_ATTACK_NUMBER) headings[n++] = app_attack_column(c)->heading;
    const char *chosen = col && col->kind == APP_ATTACK_NUMBER ? col->heading : headings[0];
    if (col && col->kind != APP_ATTACK_NUMBER && clicked != app_attack_column_index("row")) {
        StrBuf note;
        sb_init(&note);
        sb_printf(&note, "%s has no numbers to scale: %s is chosen.", col->heading, chosen);
        d->note = sb_take(&note);
    }
    d->var_column = tkc_var(tk, "batch_column");
    d->var_mode = tkc_var(tk, "batch_mode");
    d->var_percent = tkc_var(tk, "batch_percent");
    d->var_value = tkc_var(tk, "batch_value");
    tkc_var_set(tk, d->var_column, chosen);
    tkc_var_set(tk, d->var_mode, "scale");
    tkc_var_set(tk, d->var_percent, "");
    tkc_var_set(tk, d->var_value, "");

    char head[96];
    snprintf(head, sizeof head, "%zu selected attack row%s.", d->n_rows, plural(d->n_rows));
    const char *top = frame(tk, d->win);
    TKC(tk, "pack", TKW(tk, "ttk::label", top, "label", "-text", head), "-side", "left");
    top = frame(tk, d->win);
    TKC(tk, "pack", TKW(tk, "ttk::label", top, "label", "-text", "Column:"), "-side", "left");
    char *values = tkc_list(headings, n);
    d->cmb_column = TKW(tk, "ttk::combobox", top, "column", "-textvariable", d->var_column, "-values", values,
                        "-state", "readonly", "-width", "28");
    free(values);
    TKC(tk, "pack", d->cmb_column, "-side", "left", "-padx", "4");
    tip(app, d->cmb_column, "batch_column");
    top = frame(tk, d->win);
    const char *radio = TKW(tk, "ttk::radiobutton", top, "scale", "-text", "Scale by", "-variable", d->var_mode,
                            "-value", "scale");
    TKC(tk, "pack", radio, "-side", "left");
    tip(app, radio, "batch_percent");
    d->ent_percent = TKW(tk, "ttk::entry", top, "percent", "-textvariable", d->var_percent, "-width", "8");
    TKC(tk, "pack", d->ent_percent, "-side", "left", "-padx", "4 0");
    tip(app, d->ent_percent, "batch_percent");
    TKC(tk, "pack", TKW(tk, "ttk::label", top, "label", "-text", "%"), "-side", "left", "-padx", "2 16");
    radio = TKW(tk, "ttk::radiobutton", top, "set", "-text", "Set to", "-variable", d->var_mode, "-value", "set");
    TKC(tk, "pack", radio, "-side", "left");
    tip(app, radio, "batch_set");
    d->ent_value = TKW(tk, "ttk::entry", top, "value", "-textvariable", d->var_value, "-width", "8");
    TKC(tk, "pack", d->ent_value, "-side", "left", "-padx", "4 0");
    tip(app, d->ent_value, "batch_set");
    top = frame(tk, d->win);
    TKC(tk, "pack", TKW(tk, "ttk::label", top, "label", "-text", ROUNDING_TEXT, "-style", "Muted.TLabel",
                        "-wraplength", "560", "-justify", "left"),
        "-side", "left");

    static const char *const ids[] = {"row", "name", "old", "new"};
    static const char *const heads[] = {"Row", "Name", "Old", "New"};
    static const int widths[] = {60, 240, 70, 70};
    tkc_var_trace(tk, d->var_column, update, d);
    tkc_var_trace(tk, d->var_mode, update, d);
    tkc_var_trace(tk, d->var_percent, update, d);
    tkc_var_trace(tk, d->var_value, update, d);
    dialog_finish(d, ids, heads, widths, 4);
    TKC(tk, "focus", d->ent_percent);
}

/* ---- Copy and Paste Row Values ---- */

static void copy_free(App *app)
{
    for (size_t c = 0; c < APP_BATCH_MAX_FIELDS; c++) {
        free(app->batch_copy_texts[c]);
        app->batch_copy_texts[c] = NULL;
    }
    app->batch_copied = false;
    app->batch_copy_has_bounce = false;
}

static const BounceRule *row_bounce(const App *app, int64_t row)
{
    for (size_t i = 0; i < app->bounce_rules.n; i++)
        if (app->bounce_rules.v[i].pl_type == app->char_id && app->bounce_rules.v[i].atck_no == row)
            return &app->bounce_rules.v[i];
    return NULL;
}

void app_attack_copy_row(App *app)
{
    const char *key = app->attack_table ? movelist_table_selected_key(app->attack_table) : NULL;
    if (!key || !app->char_data) return;
    int64_t row = strtoll(key, NULL, 10);
    if (row < 0 || (uint64_t)row >= app->char_data->hit_data.n) return;
    copy_free(app);
    for (size_t c = 0; c < app_attack_column_count() && c < APP_BATCH_MAX_FIELDS; c++) {
        app->batch_copy_values[c] = app_attack_value(app, row, c);
        app->batch_copy_texts[c] = app_attack_value_text(app, row, c);
    }
    const BounceRule *rule = row_bounce(app, row);
    app->batch_copy_has_bounce = rule != NULL;
    if (rule) {
        app->batch_copy_bounce = *rule;
        app->batch_copy_bounce.comment = NULL;
        app->batch_copy_bounce.air_note = app->batch_copy_bounce.ground_note = NULL; /* the copy holds no strings */
    }
    app->batch_copied = true;
    app->batch_copy_char = app->char_id;
    app->batch_copy_row = row;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Copied the values of attack row 0x%02llX: Paste Row Values puts them on the selected rows.",
              (long long)row);
    app_set_status(app, sb.s);
    sb_free(&sb);
}

/* the field i of the paste window is ticked */
static bool field_on(const AppBatchDialog *d, size_t i)
{
    return tkc_var_get_bool(d->app->tk, d->field_vars[i]);
}

/* The row's bounce rule differs from the copied one */
static bool bounce_differs(const App *app, int64_t row)
{
    const BounceRule *have = row_bounce(app, row);
    const BounceRule *want = app->batch_copy_has_bounce ? &app->batch_copy_bounce : NULL;
    bool none_have = !have || !have->prop, none_want = !want || !want->prop;
    if (none_have || none_want) return none_have != none_want;
    return have->prop != want->prop || !have->need_air != !want->need_air ||
           !have->no_fly_screen != !want->no_fly_screen || have->height != want->height;
}

/* As scale_plan, for Paste Row Values. */
static size_t paste_plan(AppBatchDialog *d, bool fill, AppAttackWrite **writes, size_t *nw, StrBuf *msg,
                         StrBuf *step, StrBuf *done)
{
    App *app = d->app;
    *writes = NULL;
    *nw = 0;
    if (fill) preview_clear(d);
    if (!rows_valid(d) || !app->batch_copied || app->batch_copy_char != app->char_id) {
        sb_puts(msg, rows_valid(d) ? "The copied values belong to another character: copy a row of this one."
                                   : STALE_TEXT);
        return 0;
    }
    size_t ticked = 0;
    for (size_t i = 0; i < d->n_fields; i++) ticked += field_on(d, i);
    AppAttackWrite *w = util_xcalloc(d->n_rows * (d->n_fields ? d->n_fields : 1) + 1, sizeof *w);
    size_t changed = 0, fields = 0;
    size_t bounce = app_attack_column_index("bounce");
    for (size_t r = 0; r < d->n_rows; r++) {
        int64_t row = d->rows[r];
        StrBuf what;
        sb_init(&what);
        size_t here = 0;
        for (size_t i = 0; i < d->n_fields; i++) {
            if (!field_on(d, i)) continue;
            size_t c = d->field_cols[i];
            bool differs = c == bounce ? bounce_differs(app, row)
                                       : app_attack_value(app, row, c) != app->batch_copy_values[c];
            if (!differs) continue;
            char *old = app_attack_value_text(app, row, c);
            sb_printf(&what, "%s%s %s to %s", here ? ", " : "", app_attack_column(c)->heading, old,
                      app->batch_copy_texts[c]);
            free(old);
            w[(*nw)++] = (AppAttackWrite){row, c, app->batch_copy_values[c],
                                          app->batch_copy_has_bounce ? &app->batch_copy_bounce : NULL};
            here++;
        }
        fields += here;
        changed += here != 0;
        if (fill) {
            char *rt = row_text(row);
            char *name = app_attack_value_text(app, row, app_attack_column_index("name"));
            const char *values[] = {rt, name, here ? what.s : "no change"};
            preview_add(d, values, 3, here ? NULL : "same");
            free(rt);
            free(name);
        }
        sb_free(&what);
    }
    if (!ticked) sb_puts(msg, "Tick the fields to paste.");
    else if (!changed) sb_puts(msg, "Nothing would change: the rows already have these values.");
    else sb_printf(msg, "%zu of %zu row%s change (%zu field%s).", changed, d->n_rows, plural(d->n_rows), fields,
                   plural(fields));
    if (!changed) {
        free(w);
        *nw = 0;
        return 0;
    }
    sb_printf(step, "paste row 0x%02llX onto %zu row%s", (long long)app->batch_copy_row, changed, plural(changed));
    sb_printf(done, "Pasted the values of row 0x%02llX onto %zu row%s (%zu field%s). Ctrl+Z to undo.",
              (long long)app->batch_copy_row, changed, plural(changed), fields, plural(fields));
    *writes = w;
    return changed;
}

void app_attack_paste_open(App *app)
{
    if (!app->attack_table || !app->char_data || !app->batch_copied || app->batch_copy_char != app->char_id ||
        !movelist_table_selected_count(app->attack_table))
        return;
    Tkc *tk = app->tk;
    AppBatchDialog *d = dialog_new(app, true, "Paste Row Values");
    char head[160];
    const char *name = app->batch_copy_texts[app_attack_column_index("name")];
    snprintf(head, sizeof head, "The values of row 0x%02llX%s%s%s onto %zu selected row%s:",
             (long long)app->batch_copy_row, name && *name ? " (" : "", name ? name : "", name && *name ? ")" : "",
             d->n_rows, plural(d->n_rows));
    const char *top = frame(tk, d->win);
    TKC(tk, "pack", TKW(tk, "ttk::label", top, "label", "-text", head), "-side", "left");
    const char *grid = TKW(tk, "ttk::labelframe", d->win, "fields", "-text", "Fields", "-padding", "6");
    TKC(tk, "pack", grid, "-fill", "x", "-padx", "6");
    tip(app, grid, "batch_fields");
    for (size_t c = 0; c < app_attack_column_count() && d->n_fields < APP_BATCH_MAX_FIELDS; c++) {
        const AppAttackColumn *col = app_attack_column(c);
        if (col->kind == APP_ATTACK_TEXT) continue;
        size_t i = d->n_fields++;
        d->field_cols[i] = c;
        d->field_vars[i] = tkc_var(tk, "batch_field");
        tkc_var_set_int(tk, d->field_vars[i], col->kind == APP_ATTACK_NUMBER);
        const char *check = TKW(tk, "ttk::checkbutton", grid, "check", "-text", col->heading, "-variable",
                                d->field_vars[i]);
        char gr[16], gc[16];
        snprintf(gr, sizeof gr, "%zu", i / 4);
        snprintf(gc, sizeof gc, "%zu", i % 4);
        TKC(tk, "grid", check, "-row", gr, "-column", gc, "-sticky", "w", "-padx", "0 12");
        tip(app, check, "batch_fields");
        d->field_checks[i] = check;
    }
    static const char *const ids[] = {"row", "name", "changes"};
    static const char *const heads[] = {"Row", "Name", "What changes"};
    static const int widths[] = {60, 200, 420};
    for (size_t i = 0; i < d->n_fields; i++) tkc_var_trace(tk, d->field_vars[i], update, d);
    dialog_finish(d, ids, heads, widths, 3);
}

/* ---- the preview and Apply ---- */

static void update(void *ctx)
{
    AppBatchDialog *d = ctx;
    if (!d->preview || !d->btn_apply) return; /* still being built */
    StrBuf msg, step, done;
    sb_init(&msg);
    sb_init(&step);
    sb_init(&done);
    AppAttackWrite *w = NULL;
    size_t nw = 0, changed;
    if (d->paste) {
        changed = paste_plan(d, true, &w, &nw, &msg, &step, &done);
    } else {
        scale_mode_states(d);
        changed = scale_plan(d, true, &w, &msg, &step, &done);
    }
    tkc_var_set(d->app->tk, d->var_message, msg.s);
    set_apply(d, changed != 0);
    free(w);
    sb_free(&msg);
    sb_free(&step);
    sb_free(&done);
}

bool app_attack_batch_apply(App *app)
{
    AppBatchDialog *d = app->batch_dialog;
    if (!d) return false;
    StrBuf msg, step, done;
    sb_init(&msg);
    sb_init(&step);
    sb_init(&done);
    AppAttackWrite *w = NULL;
    size_t nw = 0, changed = d->paste ? paste_plan(d, false, &w, &nw, &msg, &step, &done)
                                      : scale_plan(d, false, &w, &msg, &step, &done);
    if (!d->paste) nw = changed;
    bool ok = false;
    if (changed) {
        StrBuf why;
        sb_init(&why);
        ok = app_attack_rows_write(app, w, nw, step.s, &why) >= 0;
        if (ok) {
            app_attack_batch_close(app);
            app_set_status(app, done.s);
        } else {
            tkc_var_set(app->tk, d->var_message, why.s);
        }
        sb_free(&why);
    } else {
        tkc_var_set(app->tk, d->var_message, msg.s);
        set_apply(d, false);
    }
    free(w);
    sb_free(&msg);
    sb_free(&step);
    sb_free(&done);
    return ok;
}

/* ---- the buttons and the right-click menu ---- */

static void on_scale(void *ctx) { app_cmd_attack_scale(ctx); }
static void on_copy(void *ctx) { app_cmd_attack_copy(ctx); }
static void on_paste(void *ctx) { app_cmd_attack_paste(ctx); }
static void on_goto(void *ctx) { app_cmd_attack_goto(ctx); }
static void on_select_all(void *ctx) { app_cmd_attack_select_all(ctx); }

static void on_buttons_destroy(void *ctx)
{
    App *app = ctx;
    app->btn_attack_scale = app->btn_attack_copy = app->btn_attack_paste = NULL;
    app->attack_menu = NULL;
}

void app_build_attack_batch_buttons(App *app, const char *bar)
{
    Tkc *tk = app->tk;
    app->btn_attack_scale = TKW(tk, "ttk::button", bar, "button", "-text", "Scale Column...", "-command",
                                tkc_command(tk, bar, on_scale, app));
    TKC(tk, "pack", app->btn_attack_scale, "-side", "left", "-padx", "6 0");
    tip(app, app->btn_attack_scale, "btn_attack_scale");
    app->btn_attack_copy = TKW(tk, "ttk::button", bar, "button", "-text", "Copy Row Values", "-command",
                               tkc_command(tk, bar, on_copy, app));
    TKC(tk, "pack", app->btn_attack_copy, "-side", "left", "-padx", "6 0");
    tip(app, app->btn_attack_copy, "btn_attack_copy");
    app->btn_attack_paste = TKW(tk, "ttk::button", bar, "button", "-text", "Paste Row Values...", "-command",
                                tkc_command(tk, bar, on_paste, app));
    TKC(tk, "pack", app->btn_attack_paste, "-side", "left", "-padx", "6 0");
    tip(app, app->btn_attack_paste, "btn_attack_paste");
    tkc_on_destroy(tk, bar, on_buttons_destroy, app);
}

/* A right click: the row under the pointer (the selection kept when the row is in it), then the menu */
static bool on_right_click(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    if (!app->attack_table || !app->attack_menu) return false;
    movelist_table_point(app->attack_table, ev->x, ev->y);
    char x[16], y[16];
    snprintf(x, sizeof x, "%d", ev->x_root);
    snprintf(y, sizeof y, "%d", ev->y_root);
    TKC(app->tk, "tk_popup", app->attack_menu, x, y);
    return true;
}

static void menu_entry(App *app, const char *label, TkcFn fn, const char *accel)
{
    Tkc *tk = app->tk;
    TKC(tk, app->attack_menu, "add", "command", "-label", label, "-command", tkc_command(tk, app->attack_menu, fn, app),
        "-accelerator", accel);
}

void app_build_attack_batch_menu(App *app)
{
    if (!app->attack_table) return;
    Tkc *tk = app->tk;
    const char *view = movelist_table_view(app->attack_table);
    app->attack_menu = TKW(tk, "menu", view, "menu", "-tearoff", "0");
    menu_entry(app, "Scale Column...", on_scale, "");
    menu_entry(app, "Copy Row Values", on_copy, keymap_accel("attack_copy"));
    menu_entry(app, "Paste Row Values...", on_paste, keymap_accel("attack_paste"));
    menu_entry(app, "Select All Rows", on_select_all, keymap_accel("attack_select_all"));
    TKC(tk, app->attack_menu, "add", "separator");
    menu_entry(app, "Go to Move", on_goto, keymap_accel("attack_goto"));
    tkc_bind(tk, view, "<Button-3>", true, on_right_click, app);
}

void app_tables_batch_free(App *app)
{
    copy_free(app);
    if (app->batch_dialog) { /* its window was not destroyed: its record goes, with no Tk call */
        free_dialog(app->batch_dialog);
        app->batch_dialog = NULL;
    }
}
