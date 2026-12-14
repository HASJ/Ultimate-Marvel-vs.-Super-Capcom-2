/* Keyboard commands that need no panel and the shell's tooltips / key sheet, ported from
 * tools/move_editor/key_actions.py lines 26-242 and 389-408.
 *
 * Differs by the user's ruling of 2026-11-28 (dark theme): Go to and the key sheet have the theme's title bar.
 * Go to (Ctrl+P) also lists the characters of the character box (key_goto_results): after the loaded character's
 * rows, for a query that is not blank, marked "character: "; choosing one picks it as the box does (app_on_char_selected),
 * with the same unsaved-changes question and refusals. The key sheet (F1) ends with a sentence on the status bar's way
 * button of a command that cannot act (app_cannot.c). */
#include "key_actions.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "keymap.h"
#include "theme.h"
#include "tooltip.h"
#include "util.h"

typedef struct {
    App *app;
    const char *win;
    const char *var;
    const char *entry;
    const char *list;
    const char *hint;
    int busy;
    bool dead;
} GotoCtx;

typedef struct {
    App *app;
    const char *win;
} HelpCtx;

static bool root_withdrawn(Tkc *tk)
{
    return TKC_TRY(tk, "wm", "state", ".") && !strcmp(tkc_result(tk), "withdrawn");
}

void key_show_move_workspace(App *app)
{
    TKC(app->tk, app->workspaces, "select");
    if (strcmp(tkc_result(app->tk), app->ws_move) != 0)
        TKC(app->tk, app->workspaces, "select", app->ws_move);
}

void key_actions_init(App *app)
{
    app->goto_win = NULL;
    app->goto_var = NULL;
    app->goto_entry = NULL;
    app->goto_list = NULL;
    app->help_win = NULL;
    app->help_text = NULL;
    memset(&app->goto_rows, 0, sizeof app->goto_rows);
}

void key_find(App *app)
{
    if (!app->move_tree) return;
    key_show_move_workspace(app);
    move_tree_view_focus_search(app->move_tree);
    app_set_status(app, "Find: type to narrow the move tree, Esc clears the search.");
}

void key_workspace(App *app, int n)
{
    Tkc *tk = app->tk;
    TKC(tk, app->workspaces, "tabs");
    StrList tabs = tkc_result_list(tk);
    if (n >= 1 && (size_t)n <= tabs.n) {
        char *tab = util_xstrdup(tabs.v[n - 1]);
        TKC(tk, app->workspaces, "select", tab);
        TKC(tk, app->workspaces, "tab", tab, "-text");
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "Workspace: %s.", tkc_result(tk));
        app_set_status(app, sb.s);
        sb_free(&sb);
        free(tab);
    }
    strlist_free(&tabs);
}

void key_tree_pick(App *app)
{
    if (!app->move_tree) return;
    move_tree_view_pick_focused(app->move_tree);
}

void key_tree_fold(App *app)
{
    if (!app->move_tree) return;
    move_tree_view_fold(app->move_tree, false);
}

void key_tree_unfold(App *app)
{
    if (!app->move_tree) return;
    move_tree_view_fold(app->move_tree, true);
}

/* A character row of the go-to box: "character: " and the text the character box shows for it ("0A: Name"). */
#define KEY_GOTO_CHAR_MARK "character: "

/* The loaded character's rows first (up to MTV_MATCH_LIMIT), then, for a query that is not blank, every character of the
 * character box whose text holds the query (ASCII case ignored), in the box's order: entry and item NULL. */
MtvMatches key_goto_results(App *app, const char *query)
{
    const SgTree *tree = app->move_tree ? move_tree_view_tree(app->move_tree) : NULL;
    MtvMatches out = tree ? mtv_match_list(tree, query ? query : "", MTV_MATCH_LIMIT) : (MtvMatches){0};
    char *q = util_py_strip(query ? query : "");
    for (char *p = q; *p; p++)
        if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
    if (q[0]) {
        VEC(MtvMatch) list = {out.v, out.n, out.n};
        for (size_t i = 0; i < CONSTANTS_N_CHARACTERS; i++) {
            char *label = app_char_label(constants_characters[i].id);
            char *low = util_xstrdup(label);
            for (char *p = low; *p; p++)
                if (*p >= 'A' && *p <= 'Z') *p = (char)(*p - 'A' + 'a');
            if (strstr(low, q)) {
                StrBuf sb;
                sb_init(&sb);
                sb_printf(&sb, "%s%s", KEY_GOTO_CHAR_MARK, label);
                MtvMatch m = {sb_take(&sb), NULL, NULL};
                VEC_PUSH(&list, m);
            }
            free(low);
            free(label);
        }
        out.v = list.v;
        out.n = list.n;
    }
    free(q);
    return out;
}

/* ---- Go to box (Ctrl+P) ---- */

static void goto_refill(GotoCtx *g)
{
    App *app = g->app;
    if (g->dead || app->goto_win != g->win) return;
    g->busy++;
    Tkc *tk = app->tk;
    char *raw = util_xstrdup(tkc_var_get(tk, g->var));
    mtv_matches_free(&app->goto_rows);
    app->goto_rows = key_goto_results(app, raw);
    TKC(tk, g->list, "delete", "0", "end");
    for (size_t i = 0; i < app->goto_rows.n; i++) {
        TKC(tk, g->list, "insert", "end", app->goto_rows.v[i].label);
    }
    if (app->goto_rows.n > 0) {
        TKC(tk, g->list, "selection", "set", "0");
        TKC(tk, g->list, "activate", "0");
    }
    char *stripped = util_py_strip(raw);
    StrBuf sb;
    sb_init(&sb);
    if (stripped[0]) sb_printf(&sb, "%zu match(es). ", app->goto_rows.n);
    sb_puts(&sb, "Enter selects, Up / Down move, Esc closes.");
    TKC(tk, g->hint, "configure", "-text", sb.s);
    sb_free(&sb);
    free(stripped);
    free(raw);
    g->busy--;
    if (g->dead && !g->busy) free(g);
}

static void on_goto_var_write(void *ctx)
{
    goto_refill(ctx);
}

static bool goto_move(GotoCtx *g, int delta)
{
    if (g->dead || g->app->goto_win != g->win) return true;
    g->busy++;
    Tkc *tk = g->app->tk;
    TKC(tk, g->list, "size");
    int64_t n = 0;
    tkc_result_int(tk, &n);
    if (n > 0) {
        TKC(tk, g->list, "curselection");
        StrList sel = tkc_result_list(tk);
        int64_t cur = -1;
        if (sel.n > 0) cur = strtoll(sel.v[0], NULL, 10);
        strlist_free(&sel);
        int64_t idx = cur + delta;
        if (idx < 0) idx = 0;
        if (idx >= n) idx = n - 1;
        char ibuf[24];
        snprintf(ibuf, sizeof ibuf, "%lld", (long long)idx);
        TKC(tk, g->list, "selection", "clear", "0", "end");
        TKC(tk, g->list, "selection", "set", ibuf);
        TKC(tk, g->list, "activate", ibuf);
        TKC(tk, g->list, "see", ibuf);
    }
    g->busy--;
    if (g->dead && !g->busy) free(g);
    return true;
}

static bool on_goto_up(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    return goto_move(ctx, -1);
}

static bool on_goto_down(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    return goto_move(ctx, 1);
}

static bool on_goto_prior(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    return goto_move(ctx, -8);
}

static bool on_goto_next(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    return goto_move(ctx, 8);
}

static bool on_goto_choose_ev(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    key_goto_choose(ctx, -1);
    return true;
}

static bool on_goto_escape_ev(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    key_goto_close(ctx);
    return true;
}

static void on_goto_close_cmd(void *ctx)
{
    key_goto_close(ctx);
}

static void on_goto_destroy(void *ctx)
{
    GotoCtx *g = ctx;
    App *app = g->app;
    g->dead = true;
    tkc_var_drop(app->tk, g->var);
    if (app->goto_win == g->win) {
        app->goto_win = NULL;
        app->goto_var = NULL;
        app->goto_entry = NULL;
        app->goto_list = NULL;
        mtv_matches_free(&app->goto_rows);
    }
    if (!g->busy) free(g);
}

void key_goto(App *app)
{
    Tkc *tk = app->tk;
    if (app->goto_win) {
        if (TKC_TRY(tk, "winfo", "exists", app->goto_win) && !strcmp(tkc_result(tk), "1")) {
            if (!root_withdrawn(tk)) TKC(tk, "wm", "deiconify", app->goto_win);
            TKC(tk, "raise", app->goto_win);
            TKC(tk, "focus", app->goto_entry);
            return;
        }
        app->goto_win = NULL;
        app->goto_var = NULL;
        app->goto_entry = NULL;
        app->goto_list = NULL;
        mtv_matches_free(&app->goto_rows);
    }

    key_show_move_workspace(app);
    const char *win = tkc_widget(tk, "toplevel", ".", "goto", (const char *)NULL);
    if (root_withdrawn(tk)) TKC(tk, "wm", "withdraw", win);
    TKC(tk, "wm", "title", win, "Go to");
    TKC(tk, "wm", "transient", win, ".");
    TKC(tk, "wm", "geometry", win, "720x380");

    const Theme *th = app->theme;
    const char *top = TKW(tk, "ttk::frame", win, "top", "-padding", "8");
    TKC(tk, "pack", top, "-fill", "both", "-expand", "1");
    const char *prompt = TKW(tk, "ttk::label", top, "lbl", "-text",
                             "Move, group, animation (grp06, 6:2), hit row or character:");
    TKC(tk, "pack", prompt, "-anchor", "w");

    const char *var = tkc_var(tk, "goto_var");
    const char *ent = TKW(tk, "ttk::entry", top, "ent", "-textvariable", var);
    TKC(tk, "pack", ent, "-fill", "x", "-pady", "2 6");

    const char *body = tkc_widget(tk, "ttk::frame", top, "body", (const char *)NULL);
    TKC(tk, "pack", body, "-fill", "both", "-expand", "1");
    const char *lst = TKW(tk, "listbox", body, "lst", "-activestyle", "none", "-exportselection", "0", "-bg",
                          theme_c(th, "field_bg"), "-fg", theme_c(th, "field_fg"), "-selectbackground",
                          theme_c(th, "select"), "-selectforeground", theme_c(th, "select_fg"),
                          "-highlightthickness", "1", "-highlightbackground", theme_c(th, "border"), "-highlightcolor",
                          theme_c(th, "focus"), "-borderwidth", "0");
    const char *ycmd_items[] = {lst, "yview"};
    char *ycmd = tkc_list(ycmd_items, 2);
    const char *ys = TKW(tk, "ttk::scrollbar", body, "ys", "-orient", "vertical", "-command", ycmd);
    free(ycmd);
    const char *set_items[] = {ys, "set"};
    char *yscroll = tkc_list(set_items, 2);
    TKC(tk, lst, "configure", "-yscrollcommand", yscroll);
    free(yscroll);
    TKC(tk, "pack", lst, "-side", "left", "-fill", "both", "-expand", "1");
    TKC(tk, "pack", ys, "-side", "right", "-fill", "y");

    const char *hint = TKW(tk, "ttk::label", top, "hint", "-text", "Enter selects, Up / Down move, Esc closes.",
                           "-style", "Muted.TLabel");
    TKC(tk, "pack", hint, "-anchor", "w", "-pady", "4 0");

    app->goto_win = win;
    app->goto_var = var;
    app->goto_entry = ent;
    app->goto_list = lst;

    GotoCtx *g = util_xcalloc(1, sizeof *g);
    g->app = app;
    g->win = win;
    g->var = var;
    g->entry = ent;
    g->list = lst;
    g->hint = hint;

    tkc_var_trace(tk, var, on_goto_var_write, g);
    tkc_bind(tk, ent, "<Up>", false, on_goto_up, g);
    tkc_bind(tk, ent, "<Down>", false, on_goto_down, g);
    tkc_bind(tk, ent, "<Prior>", false, on_goto_prior, g);
    tkc_bind(tk, ent, "<Next>", false, on_goto_next, g);
    tkc_bind(tk, ent, "<Return>", false, on_goto_choose_ev, app);
    tkc_bind(tk, lst, "<Return>", false, on_goto_choose_ev, app);
    tkc_bind(tk, lst, "<Double-Button-1>", false, on_goto_choose_ev, app);
    const char *esc_widgets[3] = {win, ent, lst};
    for (int i = 0; i < 3; i++) tkc_bind(tk, esc_widgets[i], "<Escape>", false, on_goto_escape_ev, app);
    TKC(tk, "wm", "protocol", win, "WM_DELETE_WINDOW", tkc_command(tk, win, on_goto_close_cmd, app));
    tkc_on_destroy(tk, win, on_goto_destroy, g);

    goto_refill(g);
    TKC(tk, "focus", ent);
    (void)theme_window_title_bar(th, win);
}

void key_goto_choose(App *app, int index)
{
    Tkc *tk = app->tk;
    if (index < 0 && app->goto_list) {
        TKC(tk, app->goto_list, "curselection");
        StrList sel = tkc_result_list(tk);
        index = sel.n > 0 ? (int)strtol(sel.v[0], NULL, 10) : 0;
        strlist_free(&sel);
    }
    if (index < 0 || (size_t)index >= app->goto_rows.n) return;
    if (!app->goto_rows.v[index].entry) {
        /* a character row: picked as in the character box, with its prompt and refusals (app_on_char_selected) */
        char *label = util_xstrdup(app->goto_rows.v[index].label + strlen(KEY_GOTO_CHAR_MARK));
        key_goto_close(app);
        tkc_var_set(tk, app->var_char, label);
        free(label);
        app_on_char_selected(app);
        return;
    }
    const SgEntry *entry = app->goto_rows.v[index].entry;
    const SgItem *item = app->goto_rows.v[index].item;
    key_goto_close(app);
    StrBuf sb;
    sb_init(&sb);
    if (!app->move_tree || !move_tree_view_goto_branch(app->move_tree, entry, item, app->strip_branch)) {
        sb_printf(&sb, "'%s' is not in the tree.", entry->name ? entry->name : "");
    } else if (item) {
        sb_printf(&sb, "Went to %s / %s.", entry->name ? entry->name : "", item->name ? item->name : "");
    } else {
        sb_printf(&sb, "Went to %s.", entry->name ? entry->name : "");
    }
    app_set_status(app, sb.s);
    sb_free(&sb);
}

void key_goto_close(App *app)
{
    const char *win = app->goto_win;
    const char *var = app->goto_var;
    app->goto_win = NULL;
    app->goto_var = NULL;
    app->goto_entry = NULL;
    app->goto_list = NULL;
    mtv_matches_free(&app->goto_rows);
    if (win) tkc_destroy(app->tk, win);
    if (var) tkc_var_drop(app->tk, var);
}

/* ---- F1: keyboard shortcuts sheet ---- */

static bool on_help_close_ev(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    key_help_close(ctx);
    return true;
}

static void on_help_close_cmd(void *ctx)
{
    key_help_close(ctx);
}

static void on_help_destroy(void *ctx)
{
    HelpCtx *h = ctx;
    App *app = h->app;
    if (app->help_win == h->win) {
        app->help_win = NULL;
        app->help_text = NULL;
    }
    free(h);
}

void key_help(App *app)
{
    Tkc *tk = app->tk;
    if (app->help_win) {
        if (TKC_TRY(tk, "winfo", "exists", app->help_win) && !strcmp(tkc_result(tk), "1")) {
            if (!root_withdrawn(tk)) TKC(tk, "wm", "deiconify", app->help_win);
            TKC(tk, "raise", app->help_win);
            TKC(tk, "focus", app->help_win);
            return;
        }
        app->help_win = NULL;
        app->help_text = NULL;
    }

    const char *win = tkc_widget(tk, "toplevel", ".", "help", (const char *)NULL);
    if (root_withdrawn(tk)) TKC(tk, "wm", "withdraw", win);
    TKC(tk, "wm", "title", win, "Keyboard shortcuts");
    TKC(tk, "wm", "transient", win, ".");
    TKC(tk, "wm", "geometry", win, "760x640");

    const Theme *th = app->theme;
    const char *frame = TKW(tk, "ttk::frame", win, "frame", "-padding", "6");
    TKC(tk, "pack", frame, "-fill", "both", "-expand", "1");
    const char *txt = TKW(tk, "text", frame, "txt", "-wrap", "word", "-font", "{Segoe UI} 10", "-bg",
                          theme_c(th, "field_bg"), "-fg", theme_c(th, "field_fg"), "-borderwidth", "0",
                          "-highlightthickness", "1", "-highlightbackground", theme_c(th, "border"), "-highlightcolor",
                          theme_c(th, "focus"), "-padx", "10", "-pady", "8", "-tabs", "150", "-spacing1", "2");
    const char *ycmd_items[] = {txt, "yview"};
    char *ycmd = tkc_list(ycmd_items, 2);
    const char *ys = TKW(tk, "ttk::scrollbar", frame, "ys", "-orient", "vertical", "-command", ycmd);
    free(ycmd);
    const char *set_items[] = {ys, "set"};
    char *yscroll = tkc_list(set_items, 2);
    TKC(tk, txt, "configure", "-yscrollcommand", yscroll);
    free(yscroll);
    TKC(tk, "pack", ys, "-side", "right", "-fill", "y");
    TKC(tk, "pack", txt, "-side", "left", "-fill", "both", "-expand", "1");

    TKC(tk, txt, "tag", "configure", "h", "-font", "{Segoe UI} 11 bold", "-spacing1", "12", "-spacing3", "3");
    TKC(tk, txt, "tag", "configure", "k", "-font", "Consolas 10 bold");

    KeymapSheetGroup groups[KEYMAP_N_SCOPES];
    size_t ng = keymap_sheet(KEYMAP_KEYS, KEYMAP_N_KEYS, groups);
    StrBuf sb;
    sb_init(&sb);
    for (size_t gi = 0; gi < ng; gi++) {
        sb_clear(&sb);
        sb_printf(&sb, "%s\n", groups[gi].heading);
        TKC(tk, txt, "insert", "end", sb.s, "h");
        for (size_t ri = 0; ri < groups[gi].n; ri++) {
            const KeymapKey *k = groups[gi].rows[ri];
            TKC(tk, txt, "insert", "end", k->accel, "k");
            sb_clear(&sb);
            sb_printf(&sb, "\t%s\n", k->what);
            TKC(tk, txt, "insert", "end", sb.s);
        }
    }
    sb_free(&sb);
    keymap_sheet_free(groups, ng);

    TKC(tk, txt, "insert", "end",
        "\nA text or number field keeps the keys it edits with (Ctrl+Z in a text box edits the text; "
        "Home, End, Space and the other playback keys act when focus is not in a field).\n"
        "A command that cannot act where you are says why in the status line, and a button at the status bar's "
        "right end offers the way (Go to the Move workspace, a selection); Enter presses it while it has the focus.\n");
    TKC(tk, txt, "configure", "-state", "disabled");

    app->help_win = win;
    app->help_text = txt;

    HelpCtx *h = util_xcalloc(1, sizeof *h);
    h->app = app;
    h->win = win;

    const char *close_widgets[2] = {win, txt};
    for (int i = 0; i < 2; i++) {
        tkc_bind(tk, close_widgets[i], "<Escape>", false, on_help_close_ev, app);
        tkc_bind(tk, close_widgets[i], "<F1>", false, on_help_close_ev, app);
    }
    TKC(tk, "wm", "protocol", win, "WM_DELETE_WINDOW", tkc_command(tk, win, on_help_close_cmd, app));
    tkc_on_destroy(tk, win, on_help_destroy, h);
    TKC(tk, "focus", txt);
    (void)theme_window_title_bar(th, win);
}

void key_help_close(App *app)
{
    const char *win = app->help_win;
    app->help_win = NULL;
    app->help_text = NULL;
    if (win) tkc_destroy(app->tk, win);
}

/* ---- tooltip key hints ---- */

static void append_hint(Tips *tips, const char *widget, const char *hint)
{
    if (!tips || !widget || !hint || !hint[0]) return;
    ToolTip *tip = tooltip_of(tips, widget);
    if (!tip) return;
    const char *cur = tooltip_text(tip);
    if (strstr(cur, "Key: ") || strstr(cur, hint)) return;
    char *stripped = util_py_rstrip(cur);
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s\nKey: %s", stripped, hint);
    tooltip_set_text(tip, sb.s);
    sb_free(&sb);
    free(stripped);
}

void key_add_hints(App *app)
{
    if (!app->tips) return;
    append_hint(app->tips, app->btn_undo, keymap_accel("undo"));
    append_hint(app->tips, app->btn_redo, keymap_accel("redo"));
    append_hint(app->tips, app->btn_save, keymap_accel("save"));
    append_hint(app->tips, app->btn_test_game, keymap_accel("test_game"));
    append_hint(app->tips, app->btn_push_edits, keymap_accel("push_edits"));
    if (app->move_tree) {
        StrBuf search_hint;
        sb_init(&search_hint);
        sb_printf(&search_hint, "%s (Ctrl+P: go to)", keymap_accel("find"));
        append_hint(app->tips, move_tree_view_ent_search(app->move_tree), search_hint.s);
        sb_free(&search_hint);
        append_hint(app->tips, move_tree_view_view(app->move_tree), "Enter selects, Left / Right fold");
    }
    append_hint(app->tips, app->canvas,
                "Tab / Shift+Tab select a box, arrows move it (Shift: 8), Alt+arrows resize, Delete removes, "
                "Insert adds, 1-8 layers, + / - or the wheel zoom, Ctrl+0 centres the view");
}
