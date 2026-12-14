/* Suite key_actions: editor/key_actions.c on withdrawn roots with no main loop.
 * Ports KeyTableTests / NavigationKeyTests / TooltipHintTests (tools/move_editor/test_keyboard2.py),
 * TooltipCoverageTests (tools/move_editor/test_tooltips.py), and the Stage 2 Task 6 plan cases. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "app.h"
#include "app_test.h"
#include "constants.h"
#include "key_actions.h"
#include "keymap.h"
#include "move_tree_view.h"
#include "src_stage.h"
#include "state_groups.h"
#include "test.h"
#include "theme.h"
#include "tkc.h"
#include "tooltip.h"
#include "util.h"

void suite_key_actions(void);

/* One editor for the whole suite (app_test.h). Tests that mount a sample tree take it away again (unmount_tree) and
 * put back what app_test_shared_end cannot see: the selected workspace (give_back) and the theme. test_no_tree and
 * the theme-at-open test keep a private editor. */
static char home_workspace[128];

static void remember_home(App *app)
{
    if (home_workspace[0]) return;
    TKC(app->tk, app->workspaces, "select");
    snprintf(home_workspace, sizeof home_workspace, "%s", tkc_result(app->tk));
}

#define OPEN()                            \
    App *app = app_test_shared_get(0x00); \
    CHECK(app != NULL);                   \
    if (!app) return;                     \
    Tkc *tk = app->tk;                    \
    (void)tk;                             \
    remember_home(app)

/* where close_app stood: the workspace the editor opened on comes back, then the shared end */
static void give_back(App *app)
{
    TKC(app->tk, app->workspaces, "select", home_workspace);
    app_test_shared_end();
}

static SgTree *make_sample_tree(void)
{
    SgTree *t = util_xcalloc(1, sizeof *t);
    t->char_id = 0;

    SgFolder *f0 = state_groups_folder_new("Normals");
    SgEntry *e0 = state_groups_entry_new("norm_5lp", "Standing LP", "move", "5LP", "5lp_raw");
    SgItem *i0 = state_groups_item_new("anim", 0, 2, "Stand LP", "PL00_LP", "norm", NULL, false, "");
    SgItem *i1 = state_groups_item_new("hit", 12, 0, "LP Hit", "ATCK_12", "hit", NULL, false, "light poke");
    VEC_PUSH(&e0->items, i0);
    VEC_PUSH(&e0->items, i1);
    VEC_PUSH(&f0->entries, e0);

    SgFolder *f1 = state_groups_folder_new("Specials");
    SgEntry *e1 = state_groups_entry_new("sp_hadou", "Hadouken", "move", "236P", "sp_hadou_raw");
    SgItem *h0 = state_groups_item_new("anim", 6, 0, "Hadou Anim", "SP_HADOU", "sp", NULL, false, "");
    VEC_PUSH(&e1->items, h0);
    VEC_PUSH(&f1->entries, e1);

    VEC_PUSH(&t->folders, f0);
    VEC_PUSH(&t->folders, f1);
    return t;
}

static MoveTreeView *real_tree; /* the editor's own tree view while a sample tree is mounted */

static MoveTreeView *mount_tree(App *app, const SgTree *tree)
{
    MoveTreeView *mtv = move_tree_view_new(app->tk, app->tips, app->ws_move, NULL, NULL);
    TKC(app->tk, "pack", move_tree_view_path(mtv), "-fill", "both", "-expand", "1");
    move_tree_view_set_tree(mtv, tree);
    real_tree = app->move_tree;
    app->move_tree = mtv;
    tkc_update(app->tk);
    return mtv;
}

/* the sample view goes (widgets, tooltips and search variable with it), the editor's own view comes back */
static void unmount_tree(App *app, MoveTreeView *mtv)
{
    app->move_tree = real_tree;
    char *path = util_xstrdup(move_tree_view_path(mtv));
    tkc_destroy(app->tk, path);
    free(path);
}

static void press_popup_key(Tkc *tk, const char *widget, const char *key)
{
    TKC(tk, "winfo", "toplevel", widget);
    char *popup = util_xstrdup(tkc_result(tk));
    TKC(tk, "wm", "deiconify", ".");
    TKC(tk, "wm", "deiconify", popup);
    free(popup);
    tkc_update(tk);
    key_event_send(tk, widget, key);
    TKC(tk, "wm", "withdraw", ".");
}

/* Tk's event generate does not accept Double. The mouse case still invokes the registered command. */
static void invoke_double_click(Tkc *tk, const char *widget)
{
    CHECK(widget != NULL);
    if (!widget) return;
    TKC(tk, "bind", widget, "<Double-Button-1>");
    StrList words = tkc_result_list(tk);
    CHECK(words.n > 0);
    if (words.n) {
        TKC(tk, "catch", words.v[0]);
        CHECK_STR_EQ(tkc_result(tk), "3");
    }
    strlist_free(&words);
}

static const char *selected_tab_text(App *app)
{
    Tkc *tk = app->tk;
    TKC(tk, app->workspaces, "select");
    char *sel = util_xstrdup(tkc_result(tk));
    TKC(tk, app->workspaces, "tab", sel, "-text");
    free(sel);
    return tkc_result(tk);
}

/* ---- Ported cases from tools/move_editor/test_keyboard2.py & test_tooltips.py ---- */

static void test_ctrl_1_to_5_select_the_workspaces(void)
{
    OPEN();
    for (int n = 1; n <= APP_N_WORKSPACES; n++) { /* the sixth is Sprites */
        key_workspace(app, n);
        CHECK_STR_EQ(selected_tab_text(app), APP_WORKSPACE_TITLES[n - 1]);
        char want[64];
        snprintf(want, sizeof want, "Workspace: %s.", APP_WORKSPACE_TITLES[n - 1]);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want);
    }
    key_workspace(app, 0);
    CHECK_STR_EQ(selected_tab_text(app), APP_WORKSPACE_TITLES[APP_N_WORKSPACES - 1]);
    key_workspace(app, APP_N_WORKSPACES + 1);
    CHECK_STR_EQ(selected_tab_text(app), APP_WORKSPACE_TITLES[APP_N_WORKSPACES - 1]);
    give_back(app);
}

static void test_ctrl_f_shows_the_move_workspace_and_focuses_the_search(void)
{
    OPEN();
    SgTree *tree = make_sample_tree();
    MoveTreeView *mtv = mount_tree(app, tree);
    key_workspace(app, 2);
    CHECK_STR_EQ(selected_tab_text(app), "Character");

    tkc_var_set(tk, move_tree_view_var_search(mtv), "hadou");
    key_find(app);
    TKC(tk, app->workspaces, "select");
    CHECK_STR_EQ(tkc_result(tk), app->ws_move);
    CHECK(strstr(tkc_var_get(tk, app->var_status), "Find") != NULL);
    TKC(tk, move_tree_view_ent_search(mtv), "selection", "present");
    CHECK_STR_EQ(tkc_result(tk), "1");
    TKC(tk, move_tree_view_ent_search(mtv), "index", "insert");
    CHECK_STR_EQ(tkc_result(tk), "5");

    unmount_tree(app, mtv);
    give_back(app);
    state_groups_tree_free(tree);
}

static void test_ctrl_p_opens_the_goto_box_and_enter_selects_a_row(void)
{
    OPEN();
    SgTree *tree = make_sample_tree();
    MoveTreeView *mtv = mount_tree(app, tree);
    const SgEntry *entry = tree->folders.v[0]->entries.v[0];

    key_goto(app);
    CHECK(app->goto_win != NULL);
    TKC(tk, "winfo", "exists", app->goto_win);
    CHECK_STR_EQ(tkc_result(tk), "1");

    tkc_var_set(tk, app->goto_var, entry->name);
    tkc_update(tk);
    CHECK(app->goto_rows.n > 0);
    TKC(tk, app->goto_list, "get", "0", "end");
    CHECK(strstr(tkc_result(tk), entry->name) != NULL);

    int idx = -1;
    for (size_t i = 0; i < app->goto_rows.n; i++) {
        if (app->goto_rows.v[i].entry == entry && app->goto_rows.v[i].item == NULL) {
            idx = (int)i;
            break;
        }
    }
    CHECK(idx >= 0);
    key_goto_choose(app, idx);
    CHECK(app->goto_win == NULL);

    TKC(tk, move_tree_view_view(mtv), "selection");
    StrList sel = tkc_result_list(tk);
    CHECK_INT_EQ(sel.n, 1);
    if (sel.n == 1) {
        const SgEntry *got_e = NULL;
        const SgItem *got_i = NULL;
        CHECK(move_tree_view_row(mtv, sel.v[0], &got_e, &got_i));
        CHECK(got_e == entry);
        CHECK(got_i == NULL);
    }
    strlist_free(&sel);

    unmount_tree(app, mtv);
    give_back(app);
    state_groups_tree_free(tree);
}


static void test_the_goto_box_lists_moves_animations_and_hit_rows(void)
{
    OPEN();
    SgTree *tree = make_sample_tree();
    MoveTreeView *mtv = mount_tree(app, tree);
    const SgEntry *entry = tree->folders.v[0]->entries.v[0];
    const SgItem *anim = entry->items.v[0];
    const SgItem *hit = entry->items.v[1];

    MtvMatches anim_rows = key_goto_results(app, anim->name);
    bool has_anim = false;
    for (size_t i = 0; i < anim_rows.n; i++) {
        if (anim_rows.v[i].item == anim) has_anim = true;
    }
    CHECK(has_anim);
    mtv_matches_free(&anim_rows);

    MtvMatches hit_rows = key_goto_results(app, hit->name);
    bool has_hit = false;
    for (size_t i = 0; i < hit_rows.n; i++) {
        if (hit_rows.v[i].item == hit) has_hit = true;
    }
    CHECK(has_hit);
    mtv_matches_free(&hit_rows);

    MtvMatches move_rows = key_goto_results(app, entry->name);
    bool has_move = false;
    for (size_t i = 0; i < move_rows.n; i++) {
        if (move_rows.v[i].entry == entry && move_rows.v[i].item == NULL) has_move = true;
    }
    CHECK(has_move);
    mtv_matches_free(&move_rows);

    unmount_tree(app, mtv);
    state_groups_tree_free(tree);
}

static void test_f1_opens_a_window_listing_every_key_by_group(void)
{
    OPEN();
    key_help(app);
    CHECK(app->help_win != NULL);
    CHECK(app->help_text != NULL);

    TKC(tk, app->help_text, "get", "1.0", "end");
    char *text = util_xstrdup(tkc_result(tk));
    KeymapSheetGroup groups[KEYMAP_N_SCOPES];
    size_t ng = keymap_sheet(KEYMAP_KEYS, KEYMAP_N_KEYS, groups);
    for (size_t gi = 0; gi < ng; gi++) {
        CHECK(strstr(text, groups[gi].heading) != NULL);
        for (size_t ri = 0; ri < groups[gi].n; ri++) {
            CHECK(strstr(text, groups[gi].rows[ri]->accel) != NULL);
            CHECK(strstr(text, groups[gi].rows[ri]->what) != NULL);
        }
    }
    keymap_sheet_free(groups, ng);

    const char *p_global = strstr(text, keymap_scope_title(KEYMAP_GLOBAL));
    const char *p_canvas = strstr(text, keymap_scope_title(KEYMAP_CANVAS));
    CHECK(p_global != NULL && p_canvas != NULL && p_global < p_canvas);
    free(text);

    TKC(tk, app->help_text, "cget", "-state");
    CHECK_STR_EQ(tkc_result(tk), "disabled");

    char *win = util_xstrdup(app->help_win);
    key_help(app);
    CHECK_STR_EQ(app->help_win, win);

    key_help_close(app);
    CHECK(app->help_win == NULL);
    TKC(tk, "winfo", "exists", win);
    CHECK_STR_EQ(tkc_result(tk), "0");
    free(win);
    give_back(app);
}

static void test_tooltips_end_with_their_key(void)
{
    OPEN();
    SgTree *tree = make_sample_tree();
    MoveTreeView *mtv = mount_tree(app, tree);
    tooltip_attach(app->tips, move_tree_view_view(mtv), tooltip_field("move_tree"));
    tooltip_attach(app->tips, move_tree_view_status(mtv), tooltip_field("tree_status"));
    tooltips_apply(app->tips, move_tree_view_path(mtv));
    key_add_hints(app);

    const char *widgets[5] = {app->btn_save, app->btn_undo, app->btn_redo, app->btn_test_game, app->btn_push_edits};
    const char *ids[5] = {"save", "undo", "redo", "test_game", "push_edits"};
    for (int i = 0; i < 5; i++) {
        ToolTip *t = tooltip_of(app->tips, widgets[i]);
        CHECK(t != NULL);
        if (t) CHECK(strstr(tooltip_text(t), keymap_accel(ids[i])) != NULL);
    }
    ToolTip *t_search = tooltip_of(app->tips, move_tree_view_ent_search(mtv));
    ToolTip *t_view = tooltip_of(app->tips, move_tree_view_view(mtv));
    CHECK(t_search != NULL && strstr(tooltip_text(t_search), "Ctrl+F") != NULL);
    CHECK(t_view != NULL && strstr(tooltip_text(t_view), "Enter selects") != NULL);

    char *b_save = util_xstrdup(tooltip_text(tooltip_of(app->tips, app->btn_save)));
    char *b_undo = util_xstrdup(tooltip_text(tooltip_of(app->tips, app->btn_undo)));
    char *b_search = util_xstrdup(tooltip_text(t_search));
    key_add_hints(app);
    CHECK_STR_EQ(tooltip_text(tooltip_of(app->tips, app->btn_save)), b_save);
    CHECK_STR_EQ(tooltip_text(tooltip_of(app->tips, app->btn_undo)), b_undo);
    CHECK_STR_EQ(tooltip_text(t_search), b_search);

    free(b_save);
    free(b_undo);
    free(b_search);
    unmount_tree(app, mtv);
    give_back(app);
    state_groups_tree_free(tree);
}

static bool is_checked_class(const char *cls)
{
    static const char *const checked[] = {"TLabel",  "Label",   "TEntry",       "Entry",      "TSpinbox",
                                          "TCombobox", "TCheckbutton", "Checkbutton", "TButton",  "Button",
                                          "TScale",  "Scale",   "Text",         "Canvas"};
    for (size_t i = 0; i < sizeof checked / sizeof checked[0]; i++) {
        if (!strcmp(cls, checked[i])) return true;
    }
    return false;
}

static void collect_missing_tips(App *app, const char *w, bool parent_is_scrollable, StrList *out)
{
    Tkc *tk = app->tk;
    TKC(tk, "winfo", "class", w);
    const char *cls = tkc_result(tk);
    bool allowed_canvas = parent_is_scrollable && !strcmp(cls, "Canvas");
    if (is_checked_class(cls) && !allowed_canvas && !tooltip_has(app->tips, w)) strlist_push(out, w);

    /* test_tooltips.py checks the parent's ScrollableFrame type. In C its Tk class is TFrame. */
    bool is_scrollable = false;
    for (size_t i = 0; i < app->scrollers.n; i++) {
        if (!strcmp(w, scrollable_frame_path(app->scrollers.v[i]))) {
            is_scrollable = true;
            break;
        }
    }

    TKC(tk, "winfo", "children", w);
    StrList kids = tkc_result_list(tk);
    for (size_t i = 0; i < kids.n; i++) collect_missing_tips(app, kids.v[i], is_scrollable, out);
    strlist_free(&kids);
}

/* TooltipCoverageTests.test_every_widget_has_a_tooltip (tools/move_editor/test_tooltips.py): the shared editor with each
 * of CHARS loaded (read only), then every checked widget of the window has a tooltip. The editor as app_new leaves it
 * (Ryu, the old "no character loaded" case) is the first of them. */
static void test_every_widget_has_a_tooltip(void)
{
    static const int CHARS[] = {0x00, 0x1C, 0x22, 0x0B};
    for (size_t c = 0; c < sizeof CHARS / sizeof CHARS[0]; c++) {
        char what[96];
        App *app = app_test_shared_get(CHARS[c]);
        snprintf(what, sizeof what, "char %02X loads", (unsigned)CHARS[c]);
        test_check(__FILE__, __LINE__, app != NULL, what);
        if (!app) continue;
        Tkc *tk = app->tk;
        TKC(tk, "update", "idletasks");
        StrList missing = {0};
        collect_missing_tips(app, ".", false, &missing);
        for (size_t i = 0; i < missing.n; i++) {
            const char *w = missing.v[i];
            TKC(tk, "winfo", "class", w);
            fprintf(stderr, "char %02X: missing tooltip for %s (%s)\n", (unsigned)CHARS[c], w, tkc_result(tk));
        }
        snprintf(what, sizeof what, "char %02X: no widget without a tooltip", (unsigned)CHARS[c]);
        test_check(__FILE__, __LINE__, missing.n == 0, what);
        strlist_free(&missing);
        app_test_shared_end();
    }
}

static void test_a_widget_that_is_not_listed_is_reported(void)
{
    OPEN();
    char *stray = util_xstrdup(tkc_widget(tk, "ttk::entry", ".", "stray", (const char *)NULL));
    CHECK(!tooltip_has(app->tips, stray));
    StrList missing = {0};
    collect_missing_tips(app, ".", false, &missing);
    CHECK_INT_EQ(missing.n, 1);
    if (missing.n >= 1) CHECK_STR_EQ(missing.v[0], stray);
    strlist_free(&missing);
    tkc_destroy(tk, stray); /* a widget the shared end cannot see */
    free(stray);
    give_back(app);
}

/* ---- Stage 2 Task 6 plan behaviour & regression cases ---- */

static void test_the_goto_box_is_built_as_the_python(void)
{
    OPEN();
    const Theme *th = app->theme;
    key_goto(app);
    tkc_update(tk);

    TKC(tk, "wm", "title", app->goto_win);
    CHECK_STR_EQ(tkc_result(tk), "Go to");
    TKC(tk, "wm", "transient", app->goto_win);
    CHECK_STR_EQ(tkc_result(tk), ".");
    /* Tk 8.6 on Windows keeps wm geometry at "1x1+0+0" on a withdrawn transient toplevel until "." is mapped. */
    TKC(tk, "wm", "state", app->goto_win);
    CHECK_STR_EQ(tkc_result(tk), "withdrawn");
    TKC(tk, "wm", "geometry", app->goto_win);
    CHECK(util_startswith(tkc_result(tk), "720x380+") || !strcmp(tkc_result(tk), "1x1+0+0"));

    TKC(tk, app->goto_entry, "cget", "-textvariable");
    CHECK_STR_EQ(tkc_result(tk), app->goto_var);

    TKC(tk, app->goto_list, "cget", "-activestyle");
    CHECK_STR_EQ(tkc_result(tk), "none");
    TKC(tk, app->goto_list, "cget", "-exportselection");
    CHECK_STR_EQ(tkc_result(tk), "0");
    TKC(tk, app->goto_list, "cget", "-bg");
    CHECK_STR_EQ(tkc_result(tk), theme_c(th, "field_bg"));
    TKC(tk, app->goto_list, "cget", "-fg");
    CHECK_STR_EQ(tkc_result(tk), theme_c(th, "field_fg"));
    TKC(tk, app->goto_list, "cget", "-selectbackground");
    CHECK_STR_EQ(tkc_result(tk), theme_c(th, "select"));
    TKC(tk, app->goto_list, "cget", "-selectforeground");
    CHECK_STR_EQ(tkc_result(tk), theme_c(th, "select_fg"));
    TKC(tk, app->goto_list, "cget", "-highlightbackground");
    CHECK_STR_EQ(tkc_result(tk), theme_c(th, "border"));
    TKC(tk, app->goto_list, "cget", "-highlightcolor");
    CHECK_STR_EQ(tkc_result(tk), theme_c(th, "focus"));

    TKC(tk, "winfo", "parent", app->goto_entry);
    char *top = util_xstrdup(tkc_result(tk));
    TKC(tk, "winfo", "children", top);
    StrList kids = tkc_result_list(tk);
    CHECK_INT_EQ(kids.n, 4);
    if (kids.n == 4) {
        TKC(tk, kids.v[0], "cget", "-text");
        CHECK_STR_EQ(tkc_result(tk), "Move, group, animation (grp06, 6:2), hit row or character:");
        TKC(tk, kids.v[3], "cget", "-text");
        CHECK_STR_EQ(tkc_result(tk), "Enter selects, Up / Down move, Esc closes.");
        TKC(tk, kids.v[3], "cget", "-style");
        CHECK_STR_EQ(tkc_result(tk), "Muted.TLabel");
    }
    strlist_free(&kids);
    free(top);

    key_goto_close(app);
    give_back(app);
}

static void test_typing_fills_the_list(void)
{
    OPEN();
    SgTree *tree = make_sample_tree();
    MoveTreeView *mtv = mount_tree(app, tree);
    key_goto(app);

    TKC(tk, "winfo", "parent", app->goto_entry);
    char *top = util_xstrdup(tkc_result(tk));
    TKC(tk, "winfo", "children", top);
    StrList kids = tkc_result_list(tk);
    char *hint = util_xstrdup(kids.v[3]);
    strlist_free(&kids);
    free(top);

    tkc_var_set(tk, app->goto_var, "hadou");
    CHECK(app->goto_rows.n > 0);
    TKC(tk, app->goto_list, "curselection");
    CHECK_STR_EQ(tkc_result(tk), "0");
    TKC(tk, app->goto_list, "index", "active");
    CHECK_STR_EQ(tkc_result(tk), "0");
    TKC(tk, hint, "cget", "-text");
    char prefix[32];
    snprintf(prefix, sizeof prefix, "%zu match(es). ", app->goto_rows.n);
    CHECK(util_startswith(tkc_result(tk), prefix));

    MtvMatches all = key_goto_results(app, "");
    tkc_var_set(tk, app->goto_var, "   ");
    CHECK_INT_EQ(app->goto_rows.n, all.n);
    mtv_matches_free(&all);
    TKC(tk, hint, "cget", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Enter selects, Up / Down move, Esc closes.");

    free(hint);
    key_goto_close(app);
    unmount_tree(app, mtv);
    state_groups_tree_free(tree);
}

static void test_the_arrows_move_the_highlight(void)
{
    OPEN();
    SgTree *tree = util_xcalloc(1, sizeof *tree);
    SgFolder *f = state_groups_folder_new("Normals");
    for (int i = 0; i < 12; i++) {
        char key[24], name[24];
        snprintf(key, sizeof key, "m_%02d", i);
        snprintf(name, sizeof name, "Move %02d", i);
        VEC_PUSH(&f->entries, state_groups_entry_new(key, name, "move", "", key));
    }
    VEC_PUSH(&tree->folders, f);
    MoveTreeView *mtv = mount_tree(app, tree);
    key_goto(app);

    TKC(tk, app->goto_list, "curselection");
    CHECK_STR_EQ(tkc_result(tk), "0");
    press_popup_key(tk, app->goto_entry, "<Up>");
    TKC(tk, app->goto_list, "curselection");
    CHECK_STR_EQ(tkc_result(tk), "0");
    press_popup_key(tk, app->goto_entry, "<Down>");
    TKC(tk, app->goto_list, "curselection");
    CHECK_STR_EQ(tkc_result(tk), "1");
    press_popup_key(tk, app->goto_entry, "<Next>");
    TKC(tk, app->goto_list, "curselection");
    CHECK_STR_EQ(tkc_result(tk), "9");
    press_popup_key(tk, app->goto_entry, "<Next>");
    TKC(tk, app->goto_list, "curselection");
    CHECK_STR_EQ(tkc_result(tk), "11");
    press_popup_key(tk, app->goto_entry, "<Down>");
    TKC(tk, app->goto_list, "curselection");
    CHECK_STR_EQ(tkc_result(tk), "11");
    press_popup_key(tk, app->goto_entry, "<Prior>");
    TKC(tk, app->goto_list, "curselection");
    CHECK_STR_EQ(tkc_result(tk), "3");
    press_popup_key(tk, app->goto_entry, "<Prior>");
    TKC(tk, app->goto_list, "curselection");
    CHECK_STR_EQ(tkc_result(tk), "0");

    tkc_var_set(tk, app->goto_var, "zzzz-no-such");
    CHECK_INT_EQ(app->goto_rows.n, 0);
    press_popup_key(tk, app->goto_entry, "<Down>");
    press_popup_key(tk, app->goto_entry, "<Up>");
    press_popup_key(tk, app->goto_entry, "<Next>");
    press_popup_key(tk, app->goto_entry, "<Prior>");
    TKC(tk, app->goto_list, "curselection");
    CHECK_STR_EQ(tkc_result(tk), "");

    key_goto_close(app);
    unmount_tree(app, mtv);
    state_groups_tree_free(tree);
}

static void test_enter_goes_to_the_row_and_says_so(void)
{
    OPEN();
    SgTree *tree = make_sample_tree();
    MoveTreeView *mtv = mount_tree(app, tree);

    /* <Return> in entry picks entry row 0 ("Standing LP"). */
    key_goto(app);
    press_popup_key(tk, app->goto_entry, "<Return>");
    CHECK(app->goto_win == NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Went to Standing LP.");

    /* <Return> in list on an item row ("Stand LP", row 1 after parent entry "Standing LP"). */
    key_goto(app);
    tkc_var_set(tk, app->goto_var, "Stand LP");
    press_popup_key(tk, app->goto_entry, "<Down>");
    press_popup_key(tk, app->goto_list, "<Return>");
    CHECK(app->goto_win == NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Went to Standing LP / Stand LP.");

    /* <Double-Button-1> in list. */
    key_goto(app);
    tkc_var_set(tk, app->goto_var, "Hadouken");
    invoke_double_click(tk, app->goto_list);
    CHECK(app->goto_win == NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Went to Hadouken.");

    /* Row missing from tree after tree swap while stale tree pointers remain alive. */
    key_goto(app);
    SgTree *empty = util_xcalloc(1, sizeof *empty);
    move_tree_view_set_tree(mtv, empty);
    key_goto_choose(app, 0);
    CHECK(app->goto_win == NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "'Standing LP' is not in the tree.");

    unmount_tree(app, mtv);
    give_back(app);
    state_groups_tree_free(empty);
    state_groups_tree_free(tree);
}

static void test_escape_runs_once_though_two_bindings_see_it(void)
{
    OPEN();

    key_goto(app);
    char *gwin = util_xstrdup(app->goto_win);
    TKC(tk, "bind", gwin, "<Escape>");
    CHECK(tkc_result(tk)[0] != '\0');
    press_popup_key(tk, app->goto_entry, "<Escape>");
    CHECK(app->goto_win == NULL);
    TKC(tk, "winfo", "exists", gwin);
    CHECK_STR_EQ(tkc_result(tk), "0");
    free(gwin);

    key_help(app);
    char *hwin1 = util_xstrdup(app->help_win);
    TKC(tk, "bind", hwin1, "<Escape>");
    CHECK(tkc_result(tk)[0] != '\0');
    press_popup_key(tk, app->help_text, "<Escape>");
    CHECK(app->help_win == NULL);
    TKC(tk, "winfo", "exists", hwin1);
    CHECK_STR_EQ(tkc_result(tk), "0");
    free(hwin1);

    key_help(app);
    char *hwin2 = util_xstrdup(app->help_win);
    TKC(tk, "bind", hwin2, "<F1>");
    CHECK(tkc_result(tk)[0] != '\0');
    press_popup_key(tk, app->help_text, "<F1>");
    CHECK(app->help_win == NULL);
    TKC(tk, "winfo", "exists", hwin2);
    CHECK_STR_EQ(tkc_result(tk), "0");
    free(hwin2);

    give_back(app);
}

static void test_a_second_ctrl_p_shows_the_same_box(void)
{
    OPEN();
    key_goto(app);
    char *first = util_xstrdup(app->goto_win);
    key_goto(app);
    CHECK_STR_EQ(app->goto_win, first);

    TKC(tk, "wm", "protocol", first, "WM_DELETE_WINDOW");
    char *cmd = util_xstrdup(tkc_result(tk));
    TKC(tk, cmd);
    free(cmd);
    CHECK(app->goto_win == NULL);

    key_goto(app);
    CHECK(app->goto_win != NULL);
    CHECK(strcmp(app->goto_win, first) != 0);
    free(first);
    key_goto_close(app);
    give_back(app);
}

static void test_the_box_opened_and_closed_100_times_leaves_no_variable_and_no_trace(void)
{
    OPEN();
    for (int i = 0; i < 100; i++) {
        key_goto(app);
        key_goto_close(app);
    }
    TKC(tk, "info", "vars", "::mv::goto_var*");
    CHECK_STR_EQ(tkc_result(tk), "");
    give_back(app);
}

static void test_more_matches_than_the_limit(void)
{
    OPEN();
    SgTree *tree = util_xcalloc(1, sizeof *tree);
    SgFolder *f = state_groups_folder_new("Normals");
    for (int i = 0; i < 150; i++) {
        char key[24], name[24];
        snprintf(key, sizeof key, "m_%03d", i);
        snprintf(name, sizeof name, "Alpha %03d", i);
        SgEntry *e = state_groups_entry_new(key, name, "move", "", key);
        VEC_PUSH(&e->items, state_groups_item_new("anim", 0, i, "Alpha anim", "RAW_A", "v", NULL, false, ""));
        VEC_PUSH(&e->items, state_groups_item_new("hit", i, 0, "Alpha hit", "RAW_H", "h", NULL, false, ""));
        VEC_PUSH(&f->entries, e);
    }
    VEC_PUSH(&tree->folders, f);
    MoveTreeView *mtv = mount_tree(app, tree);

    key_goto(app);
    tkc_var_set(tk, app->goto_var, "alpha");
    CHECK_INT_EQ(app->goto_rows.n, MTV_MATCH_LIMIT);
    TKC(tk, app->goto_list, "size");
    CHECK_STR_EQ(tkc_result(tk), "200");

    key_goto_close(app);
    unmount_tree(app, mtv);
    state_groups_tree_free(tree);
}


/* the go-to box's character row with this text after the mark, or -1 */
static int goto_char_row(const App *app, const char *label)
{
    char want[96];
    snprintf(want, sizeof want, "character: %s", label);
    for (size_t i = 0; i < app->goto_rows.n; i++)
        if (!app->goto_rows.v[i].entry && !strcmp(app->goto_rows.v[i].label, want)) return (int)i;
    return -1;
}

/* Ctrl+P lists the characters of the character box after the loaded character's rows, by name or hex id; a blank
 * query lists none. Choosing one picks it as the box does: with unsaved edits it asks first, No keeps the character. */
static void test_the_goto_box_finds_characters(void)
{
    OPEN();
    SgTree *tree = make_sample_tree();
    MoveTreeView *mtv = mount_tree(app, tree);
    char *ryu = app_char_label(0x00), *ken = app_char_label(0x27), *magneto = app_char_label(0x2C);
    char *zangief = app_char_label(0x01);

    key_goto(app);
    tkc_var_set(tk, app->goto_var, "ken"); /* the sample tree's Hadouken, and Ken */
    int k = goto_char_row(app, ken);
    CHECK(k > 0);
    CHECK(app->goto_rows.n > 0 && app->goto_rows.v[0].entry == tree->folders.v[1]->entries.v[0]);
    bool chars_last = true;
    for (size_t i = 1; i < app->goto_rows.n; i++)
        if (!app->goto_rows.v[i - 1].entry && app->goto_rows.v[i].entry) chars_last = false;
    CHECK(chars_last);
    if (k > 0) {
        char idx[16];
        snprintf(idx, sizeof idx, "%d", k);
        TKC(tk, app->goto_list, "get", idx);
        CHECK_STR_EQ(tkc_result(tk), "character: 27: Ken");
    }
    tkc_var_set(tk, app->goto_var, "2c");
    CHECK(goto_char_row(app, magneto) >= 0);
    tkc_var_set(tk, app->goto_var, "  ");
    for (size_t i = 0; i < app->goto_rows.n; i++) CHECK(app->goto_rows.v[i].entry != NULL);
    key_goto_close(app);
    unmount_tree(app, mtv);
    state_groups_tree_free(tree);

    AppTestMsgs msgs;
    app_test_record_msgs(tk, &msgs);
    app->dirty_data = true;
    key_goto(app);
    tkc_var_set(tk, app->goto_var, "zangief");
    int z = goto_char_row(app, zangief);
    CHECK(z >= 0);
    key_goto_choose(app, z);
    CHECK(app->goto_win == NULL);
    app_test_check_msg(&msgs, 1, "Unsaved Changes", "You have unsaved changes. Discard and switch character?");
    CHECK_INT_EQ(app->char_id, 0x00);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), ryu);

    msgs.yesno = TKC_MSG_YES;
    key_goto(app);
    tkc_var_set(tk, app->goto_var, "01");
    z = goto_char_row(app, zangief);
    CHECK(z >= 0);
    key_goto_choose(app, z);
    app_test_check_msg(&msgs, 2, "Unsaved Changes", NULL);
    CHECK_INT_EQ(app->char_id, 0x01);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), zangief);
    CHECK(!app->dirty_data);

    free(ryu);
    free(ken);
    free(magneto);
    free(zangief);
    give_back(app);
}

/* sends keys to the character box with the root shown (on the suite's private desktop) */
static void type_in_char_box(App *app, const char *const *keys, size_t n)
{
    for (size_t i = 0; i < n; i++) key_event_send(app->tk, app->cb_char, keys[i]);
}

/* Type-ahead in the character box: letters within a second extend the prefix, a pause starts a new one, the box shows
 * the first name that starts with it and loads nothing; Escape and the focus leaving put the loaded character back;
 * Enter picks the shown character as the list does (here the unsaved-edits question, answered No). */
static void test_the_character_box_takes_typing(void)
{
    OPEN();
    char *ryu = app_char_label(0x00);
    TKC(tk, "wm", "deiconify", ".");
    tkc_update(tk);

    static const char *const z[] = {"<KeyPress-z>"};
    type_in_char_box(app, z, 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), "01: Zangief");
    CHECK_INT_EQ(app->char_id, 0x00);
    static const char *const esc[] = {"<KeyPress-Escape>"};
    type_in_char_box(app, esc, 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), ryu);

    static const char *const c[] = {"<KeyPress-c>"}, *const a[] = {"<KeyPress-A>"}, *const b[] = {"<KeyPress-b>"};
    type_in_char_box(app, c, 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), "06: Cyclops");
    type_in_char_box(app, a, 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), "0B: Captain America");
    type_in_char_box(app, b, 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), "17: Cable");
    static const char *const cap[] = {"<KeyPress-Escape>", "<KeyPress-c>", "<KeyPress-a>", "<KeyPress-p>",
                                      "<KeyPress-t>",      "<KeyPress-a>", "<KeyPress-i>", "<KeyPress-n>",
                                      "<KeyPress-space>",  "<KeyPress-c>"};
    type_in_char_box(app, cap, sizeof cap / sizeof *cap);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), "38: Captain Commando");

    Sleep(1200); /* a pause: the next letter starts a new prefix */
    static const char *const ro[] = {"<KeyPress-r>", "<KeyPress-o>"};
    type_in_char_box(app, ro, 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), ryu);
    type_in_char_box(app, ro + 1, 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), "0A: Rogue");
    TKC(tk, "focus", "-force", app->canvas);
    tkc_update(tk);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), ryu);
    CHECK_INT_EQ(app->char_id, 0x00);

    AppTestMsgs msgs;
    app_test_record_msgs(tk, &msgs);
    app->dirty_data = true;
    static const char *const pick[] = {"<KeyPress-z>", "<KeyPress-Return>"};
    type_in_char_box(app, pick, 1);
    CHECK_INT_EQ(msgs.count, 0); /* typing loads nothing */
    type_in_char_box(app, pick + 1, 1);
    app_test_check_msg(&msgs, 1, "Unsaved Changes", "You have unsaved changes. Discard and switch character?");
    CHECK_INT_EQ(app->char_id, 0x00);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), ryu);
    app->dirty_data = false;

    TKC(tk, "wm", "withdraw", ".");
    free(ryu);
    give_back(app);
}

/* private editor: the character load fails on purpose, so the editor has no tree */
static void test_no_tree(void)
{
    int errors = 0;
    Tkc *tk = app_test_open_tk(&errors);
    if (!tk) {
        CHECK(0);
        return;
    }
    char *missing = util_path_join(test_tmp(), "key_actions_no_such_folder/sub");
    src_stage_set_temp_dir(missing);
    App *app = app_test_open_app(tk);
    src_stage_set_temp_dir(test_tmp());
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Could not load 00: Ryu: "));
    CHECK(strstr(tkc_var_get(tk, app->var_status), missing) != NULL);
    free(missing);
    CHECK(app->move_tree != NULL && move_tree_view_tree(app->move_tree) == NULL);
    MtvMatches res = key_goto_results(app, "");
    CHECK_INT_EQ(res.n, 0);
    mtv_matches_free(&res);
    key_find(app);
    key_tree_pick(app);
    key_tree_fold(app);
    key_tree_unfold(app);
    app_test_close(app, &errors);
}

static void test_the_key_sheet_is_read_only_text(void)
{
    OPEN();
    key_help(app);
    tkc_update(tk);

    TKC(tk, "wm", "title", app->help_win);
    CHECK_STR_EQ(tkc_result(tk), "Keyboard shortcuts");
    TKC(tk, "wm", "transient", app->help_win);
    CHECK_STR_EQ(tkc_result(tk), ".");
    TKC(tk, "wm", "state", app->help_win);
    CHECK_STR_EQ(tkc_result(tk), "withdrawn");
    TKC(tk, "wm", "geometry", app->help_win);
    CHECK(util_startswith(tkc_result(tk), "760x640+") || !strcmp(tkc_result(tk), "1x1+0+0"));

    TKC(tk, app->help_text, "cget", "-state");
    CHECK_STR_EQ(tkc_result(tk), "disabled");
    TKC(tk, app->help_text, "cget", "-wrap");
    CHECK_STR_EQ(tkc_result(tk), "word");
    TKC(tk, app->help_text, "cget", "-tabs");
    CHECK_STR_EQ(tkc_result(tk), "150");
    TKC(tk, app->help_text, "tag", "cget", "h", "-font");
    CHECK_STR_EQ(tkc_result(tk), "{Segoe UI} 11 bold");
    TKC(tk, app->help_text, "tag", "cget", "k", "-font");
    CHECK_STR_EQ(tkc_result(tk), "Consolas 10 bold");

    give_back(app);
}

static struct {
    uintptr_t hwnd;
    bool dark;
} dwm[64]; /* what the fake of the DWM call was asked */
static size_t dwm_n;

static bool fake_dwm(uintptr_t hwnd, bool dark)
{
    if (dwm_n < sizeof dwm / sizeof *dwm) {
        dwm[dwm_n].hwnd = hwnd;
        dwm[dwm_n].dark = dark;
        dwm_n++;
    }
    return true;
}

/* since dwm_n was set to 0, the window's title bar was asked for, last with the theme of now */
static void check_title_bar(Tkc *tk, const char *win, bool want)
{
    TKC(tk, "wm", "frame", win);
    uintptr_t hwnd = (uintptr_t)strtoull(tkc_result(tk), NULL, 16);
    int calls = 0;
    bool dark = !want;
    for (size_t i = 0; i < dwm_n; i++) {
        if (dwm[i].hwnd != hwnd) continue;
        dark = dwm[i].dark;
        calls++;
    }
    CHECK(calls > 0);
    CHECK_INT_EQ(dark, want);
}

/* Help and Go to: opened in each theme, changed to the other and back while open */
static void test_help_and_goto_have_the_title_bar_of_the_theme(void)
{
    /* private editor: it changes the theme and the DWM call, which the shared one cannot put back */
    int errors = 0;
    Tkc *tk = app_test_open_tk(&errors);
    if (!tk) {
        CHECK(0);
        return;
    }
    theme_dwm_call = fake_dwm;
    App *app = app_test_open_app(tk);
    static const char *const modes[2] = {"dark", "light"};
    for (int go = 0; go < 2; go++) {
        for (int first = 0; first < 2; first++) {
            app_set_theme(app, modes[first]);
            dwm_n = 0; /* a destroyed window's frame handle may come again */
            if (go) key_goto(app);
            else key_help(app);
            const char *win = go ? app->goto_win : app->help_win;
            CHECK(win != NULL);
            for (int step = 0; win && step < 3; step++) {
                const char *mode = modes[(first + step) % 2];
                if (step) {
                    dwm_n = 0;
                    app_set_theme(app, mode);
                }
                check_title_bar(tk, win, !strcmp(mode, "dark"));
            }
            if (go) key_goto_close(app);
            else key_help_close(app);
        }
    }
    theme_dwm_call = NULL;
    app_test_close(app, &errors);
}

static void test_key_actions(void)
{
    test_ctrl_1_to_5_select_the_workspaces();
    test_ctrl_f_shows_the_move_workspace_and_focuses_the_search();
    test_ctrl_p_opens_the_goto_box_and_enter_selects_a_row();
    test_the_goto_box_lists_moves_animations_and_hit_rows();
    test_f1_opens_a_window_listing_every_key_by_group();
    test_tooltips_end_with_their_key();
    test_a_widget_that_is_not_listed_is_reported();
    test_the_goto_box_is_built_as_the_python();
    test_typing_fills_the_list();
    test_the_arrows_move_the_highlight();
    test_enter_goes_to_the_row_and_says_so();
    test_escape_runs_once_though_two_bindings_see_it();
    test_a_second_ctrl_p_shows_the_same_box();
    test_the_box_opened_and_closed_100_times_leaves_no_variable_and_no_trace();
    test_more_matches_than_the_limit();
    test_the_goto_box_finds_characters();
    test_the_character_box_takes_typing();
    test_no_tree();
    test_the_key_sheet_is_read_only_text();
    test_every_widget_has_a_tooltip(); /* last: it loads three more characters into the shared editor */
    app_test_shared_close();
    test_no_tree();
    test_help_and_goto_have_the_title_bar_of_the_theme();
}

void suite_key_actions(void)
{
    key_event_suite(test_key_actions);
}
