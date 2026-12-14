/* Suite app_keys: the key dispatcher, the pane cycle and the state step (editor/app_keys.c), on withdrawn roots with
 * no main loop.
 *
 * Ports:
 *   - tools/move_editor/test_keyboard2.py: KeyTableTests (test_every_key_has_a_handler_a_binding_and_a_menu_entry,
 *     test_a_key_with_a_control_held_never_reaches_a_plain_canvas_key, test_plain_canvas_keys_are_not_global),
 *     NavigationKeyTests (test_ctrl_1_to_5_select_the_workspaces, test_ctrl_1_to_5_work_inside_a_text_field,
 *     test_ctrl_tab_is_bound_on_the_classes_that_use_it_themselves,
 *     test_ctrl_f_shows_the_move_workspace_and_focuses_the_search, test_ctrl_f_also_works_with_focus_in_a_field,
 *     test_ctrl_p_opens_the_goto_box_and_enter_selects_a_row,
 *     test_the_goto_box_lists_moves_animations_and_hit_rows,
 *     test_goto_with_a_search_active_clears_it_to_find_the_row, test_escape_closes_the_goto_box,
 *     test_tree_keys_select_fold_and_unfold, test_enter_in_the_tree_picks_the_move),
 *     FrameCommandKeyTests (test_ctrl_r_reloads_the_character, test_ctrl_r_asks_before_it_throws_edits_away);
 *   - tools/move_editor/test_layout_shell.py: LayoutShellTests (test_f6_cycles_the_four_panes,
 *     test_ctrl_z_in_the_traits_box_does_not_run_the_editors_undo, test_bracket_keys_step_the_state);
 *   - tools/move_editor/test_catalog_forms.py: EditorStanceTests (_step_state on Spider-Man sp_swing (21,12));
 *   - TCombobox <Up>/<Down> stepping (app.py:701-725) and checks of key dispatch and of the stage 6 keys reaching
 *     their functions. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "key_actions.h"
#include "keymap.h"
#include "move_catalog.h"
#include "move_tree_view.h"
#include "src_stage.h"
#include "state_groups.h"
#include "test.h"
#include "tkc.h"
#include "util.h"

void suite_app_keys(void);

#define R(...) (TKC(tk, __VA_ARGS__), tkc_result(tk))

/* One editor (Ryu) for the whole suite (app_test.h): app_test_shared_end puts the data back, so a test puts back only
 * what that cannot see: the selected workspace, the zoom and the layer boxes (see give_back). */
typedef struct {
    bool set;
    char workspace[128], zoom[32], layer[8][8];
} Home;

static Home home;

static void remember_home(App *app)
{
    if (home.set) return;
    Tkc *tk = app->tk;
    snprintf(home.workspace, sizeof home.workspace, "%s", R(app->workspaces, "select"));
    snprintf(home.zoom, sizeof home.zoom, "%s", tkc_var_get(tk, app->var_zoom));
    for (int i = 0; i < 8; i++)
        snprintf(home.layer[i], sizeof home.layer[i], "%s", tkc_var_get(tk, app->var_show_layer[i]));
    home.set = true;
}

#define OPEN(tk, app)                     \
    App *app = app_test_shared_get(0x00); \
    CHECK(app != NULL);                   \
    if (!app) return;                     \
    Tkc *tk = app->tk;                    \
    remember_home(app)

/* where close_all stood: the ui state back to what the editor opened with, then the shared end */
static void give_back(Tkc *tk, App *app)
{
    TKC(tk, app->workspaces, "select", home.workspace);
    tkc_var_set(tk, app->var_zoom, home.zoom);
    for (int i = 0; i < 8; i++) tkc_var_set(tk, app->var_show_layer[i], home.layer[i]);
    app_test_shared_end();
}

static const char *selected_ws_text(App *app)
{
    Tkc *tk = app->tk;
    TKC(tk, app->workspaces, "select");
    char *sel = util_xstrdup(tkc_result(tk));
    TKC(tk, app->workspaces, "tab", sel, "-text");
    free(sel);
    return tkc_result(tk);
}

typedef struct {
    const char *want; /* the command to count */
    int wanted;
} FocusLog;

/* an "enter" execution trace: argv[0] is the command about to run */
static void log_focus(void *ctx, int argc, const char *const *argv)
{
    FocusLog *log = ctx;
    if (argc > 0 && !strcmp(argv[0], log->want)) log->wanted++;
}

/* ---- KeyTableTests (tools/move_editor/test_keyboard2.py) ---- */

static void test_every_key_has_a_handler_a_binding_and_a_menu_entry(void)
{
    OPEN(tk, app);
    StrList clashes = keymap_clashes(KEYMAP_KEYS, KEYMAP_N_KEYS);
    CHECK_INT_EQ(clashes.n, 0);
    strlist_free(&clashes);

    const char *canvas_w = app->canvas;
    const char *tree_w = move_tree_view_view(app->move_tree);

    for (size_t i = 0; i < KEYMAP_N_KEYS; i++) {
        const KeymapKey *k = &KEYMAP_KEYS[i];
        CHECK(smap_get(&app->key_handlers, k->id, NULL));
        CHECK(app_menu_has_key(app, k->id));
        const char *tag = k->scope == KEYMAP_CANVAS  ? canvas_w
                          : k->scope == KEYMAP_TREE  ? tree_w
                          : k->scope == KEYMAP_STRIP ? app->timeline
                          : k->scope == KEYMAP_TABLE ? movelist_table_view(app->attack_table)
                                                     : "all";
        for (size_t s = 0; s < k->n_seqs; s++) {
            const char *script = R("bind", tag, k->seqs[s]);
            CHECK(script && script[0] != '\0');
        }
    }
    CHECK_INT_EQ(smap_len(&app->key_handlers), KEYMAP_N_KEYS);
    give_back(tk, app);
}

static void test_a_key_with_a_control_held_never_reaches_a_plain_canvas_key(void)
{
    OPEN(tk, app);
    TKC(tk, app->workspaces, "select", app->ws_move);
    bool before = tkc_var_get_bool(tk, app->var_show_layer[0]);
    app_set_status(app, "Ready.");
    CHECK(!app_press_key(app, "Key-1", NULL, 0x4u));
    CHECK_INT_EQ(tkc_var_get_bool(tk, app->var_show_layer[0]), before);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Ready.");
    CHECK(!app_press_key(app, "Tab", NULL, 0x4u));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Ready.");
    /* Control held on a plain tree key is also declined */
    CHECK(!app_press_key(app, "Left", move_tree_view_view(app->move_tree), 0x4u));
    give_back(tk, app);
}

static void test_plain_canvas_keys_are_not_global(void)
{
    OPEN(tk, app);
    const char *ent_search = move_tree_view_ent_search(app->move_tree);
    CHECK(!app_press_key(app, "Tab", app->insp, 0));
    CHECK(!app_press_key(app, "Delete", ent_search, 0));
    CHECK(!app_press_key(app, "Left", app->btn_save, 0));
    CHECK(!app_press_key(app, "Key-1", app->btn_save, 0));
    /* Plain tree keys are not global either */
    CHECK(!app_press_key(app, "Return", app->btn_save, 0));
    give_back(tk, app);
}

/* Ctrl+0 is View > Center View while the canvas has the focus; a field or a button leaves the view alone */
static void test_ctrl_0_centres_the_view_on_the_canvas(void)
{
    OPEN(tk, app);
    const char *menu = NULL;
    int index = 0;
    CHECK(app_menu_entry(app, "center", &menu, &index));
    if (menu) {
        char idx[16];
        snprintf(idx, sizeof idx, "%d", index);
        CHECK_STR_EQ(R(menu, "entrycget", idx, "-accelerator"), "Ctrl+0");
    }
    tkc_update(tk); /* the canvas gets a size to centre on */
    app->origin_px_x = 999.0;
    app->origin_px_y = 888.0;
    app->view_auto = false;
    CHECK(!app_press_key(app, "Control-Key-0", move_tree_view_ent_search(app->move_tree), 0x4u));
    CHECK(!app_press_key(app, "Control-Key-0", app->btn_save, 0x4u));
    CHECK(!app->view_auto && app->origin_px_x == 999.0 && app->origin_px_y == 888.0);
    CHECK(app_press_key(app, "Control-Key-0", app->canvas, 0x4u));
    CHECK(app->view_auto);
    CHECK(app->origin_px_x != 999.0 && app->origin_px_y != 888.0);
    give_back(tk, app);
}

/* Every binding script app_bind_shortcuts installs, in table order. */
static StrList binding_scripts(App *app)
{
    Tkc *tk = app->tk;
    StrList out = {0};
    const char *tree_w = move_tree_view_view(app->move_tree);
    for (size_t i = 0; i < KEYMAP_N_KEYS; i++) {
        const KeymapKey *k = &KEYMAP_KEYS[i];
        const char *tag = k->scope == KEYMAP_CANVAS  ? app->canvas
                          : k->scope == KEYMAP_TREE  ? tree_w
                          : k->scope == KEYMAP_STRIP ? app->timeline
                          : k->scope == KEYMAP_TABLE ? movelist_table_view(app->attack_table)
                                                     : "all";
        for (size_t s = 0; s < k->n_seqs; s++) strlist_push(&out, R("bind", tag, k->seqs[s]));
    }
    static const char *const classes[] = {"Entry", "TEntry", "Spinbox", "TSpinbox", "TCombobox", "Text", "TNotebook"};
    static const char *const seqs[] = {"<Control-f>",   "<Control-p>",         "<Control-b>",
                                       "<Control-Tab>", "<Control-Shift-Tab>", "<Control-ISO_Left_Tab>"};
    for (size_t c = 0; c < sizeof classes / sizeof classes[0]; c++)
        for (size_t s = 0; s < sizeof seqs / sizeof seqs[0]; s++)
            strlist_push(&out, R("bind", classes[c], seqs[s]));
    return out;
}

static void test_a_second_bind_leaves_each_binding_once(void)
{
    OPEN(tk, app);
    StrList before = binding_scripts(app);
    app_bind_shortcuts(app);
    StrList after = binding_scripts(app);
    CHECK_INT_EQ(after.n, before.n);
    for (size_t i = 0; i < before.n && i < after.n; i++) CHECK_STR_EQ(after.v[i], before.v[i]);
    strlist_free(&before);
    strlist_free(&after);
    /* and the one binding still reaches its command */
    bool shown = tkc_var_get_bool(tk, app->var_show_layer[0]);
    CHECK(app_press_key(app, "Key-1", app->canvas, 0));
    CHECK_INT_EQ(tkc_var_get_bool(tk, app->var_show_layer[0]), !shown);
    give_back(tk, app);
}

/* ---- NavigationKeyTests (tools/move_editor/test_keyboard2.py) ---- */

static void test_ctrl_1_to_5_select_the_workspaces(void)
{
    OPEN(tk, app);
    for (int n = 1; n <= APP_N_WORKSPACES; n++) { /* Ctrl+6 too: the Sprites workspace */
        char spec[32];
        snprintf(spec, sizeof spec, "Control-Key-%d", n);
        CHECK(app_press_key(app, spec, app->btn_save, 0));
        CHECK_STR_EQ(selected_ws_text(app), APP_WORKSPACE_TITLES[n - 1]);
    }
    TKC(tk, app->workspaces, "select", app->ws_move);
    give_back(tk, app);
}

static void test_ctrl_1_to_5_work_inside_a_text_field(void)
{
    OPEN(tk, app);
    const char *ent_search = move_tree_view_ent_search(app->move_tree);
    CHECK(app_press_key(app, "Control-Key-2", ent_search, 0));
    CHECK_STR_EQ(selected_ws_text(app), "Character");
    TKC(tk, app->workspaces, "select", app->ws_move);
    give_back(tk, app);
}

static void test_ctrl_tab_is_bound_on_the_classes_that_use_it_themselves(void)
{
    OPEN(tk, app);
    /* Tk binds some of these itself (TNotebook's Ctrl+Tab), so a script that merely exists proves nothing: it has to
     * be the editor's command */
    static const char *const tab_classes[] = {"Text", "TNotebook"};
    static const char *const tab_seqs[] = {"<Control-Tab>", "<Control-Shift-Tab>", "<Control-ISO_Left_Tab>"};
    for (size_t i = 0; i < 2; i++)
        for (size_t s = 0; s < 3; s++) CHECK(strstr(R("bind", tab_classes[i], tab_seqs[s]), "::mv::cmd") != NULL);
    static const char *const field_classes[] = {"Entry", "TEntry", "Spinbox", "TSpinbox", "TCombobox", "Text"};
    static const char *const field_seqs[] = {"<Control-f>", "<Control-p>", "<Control-b>", "<Control-t>", "<Control-T>"};
    for (size_t i = 0; i < 6; i++)
        for (size_t s = 0; s < 5; s++) CHECK(strstr(R("bind", field_classes[i], field_seqs[s]), "::mv::cmd") != NULL);
    /* The global dispatcher also handles both inspector shortcuts. */
    CHECK(app_press_key(app, "Control-Tab", NULL, 0));
    CHECK(app_press_key(app, "Control-Shift-Tab", NULL, 0));
    give_back(tk, app);
}

static void test_ctrl_f_shows_the_move_workspace_and_focuses_the_search(void)
{
    OPEN(tk, app);
    TKC(tk, app->workspaces, "select", app->ws_char);
    /* a withdrawn root cannot take focus, but Tk still receives the request for the search field */
    const char *words[] = {"focus", move_tree_view_ent_search(app->move_tree)};
    char *request = tkc_list(words, 2);
    FocusLog log = {.want = request};
    const char *trace = tkc_command_args(tk, NULL, log_focus, &log);
    TKC(tk, "trace", "add", "execution", "focus", "enter", trace);
    CHECK(app_press_key(app, "Control-f", app->btn_save, 0));
    TKC(tk, "trace", "remove", "execution", "focus", "enter", trace);
    CHECK_INT_EQ(log.wanted, 1);
    free(request);
    CHECK_STR_EQ(R(app->workspaces, "select"), app->ws_move);
    CHECK(strstr(tkc_var_get(tk, app->var_status), "Find") != NULL);
    give_back(tk, app);
}

static void test_ctrl_f_also_works_with_focus_in_a_field(void)
{
    OPEN(tk, app);
    const char *ent_search = move_tree_view_ent_search(app->move_tree);
    CHECK(app_press_key(app, "Control-f", ent_search, 0));
    CHECK(strstr(tkc_var_get(tk, app->var_status), "Find") != NULL);
    give_back(tk, app);
}

static void test_ctrl_p_opens_the_goto_box_and_enter_selects_a_row(void)
{
    OPEN(tk, app);
    CHECK(app_press_key(app, "Control-p", NULL, 0));
    CHECK(app->goto_win != NULL);
    CHECK_STR_EQ(R("winfo", "exists", app->goto_win), "1");

    const SgTree *tree = move_tree_view_tree(app->move_tree);
    CHECK(tree != NULL);
    const SgEntry *entry = NULL;
    for (size_t f = 0; tree && f < tree->folders.n && !entry; f++) {
        if (tree->folders.v[f]->entries.n > 0) entry = tree->folders.v[f]->entries.v[0];
    }
    CHECK(entry != NULL);
    if (entry) {
        tkc_var_set(tk, app->goto_var, entry->name);
        tkc_update(tk);
        CHECK(app->goto_rows.n > 0);
        TKC(tk, app->goto_list, "get", "0", "end");
        StrList labels = tkc_result_list(tk);
        bool has_name = false;
        for (size_t i = 0; i < labels.n && !has_name; i++)
            if (strstr(labels.v[i], entry->name) != NULL) has_name = true;
        strlist_free(&labels);
        CHECK(has_name);

        int idx = -1;
        for (size_t i = 0; i < app->goto_rows.n; i++) {
            if (app->goto_rows.v[i].entry == entry && app->goto_rows.v[i].item == NULL) {
                idx = (int)i;
                break;
            }
        }
        CHECK(idx >= 0);
        if (idx >= 0) {
            key_goto_choose(app, idx);
            CHECK(app->goto_win == NULL);
            TKC(tk, move_tree_view_view(app->move_tree), "selection");
            StrList sel = tkc_result_list(tk);
            CHECK_INT_EQ(sel.n, 1);
            if (sel.n == 1) {
                const SgEntry *got_e = NULL;
                const SgItem *got_it = NULL;
                CHECK(move_tree_view_row(app->move_tree, sel.v[0], &got_e, &got_it));
                CHECK(got_e == entry);
            }
            strlist_free(&sel);
        }
    }
    give_back(tk, app);
}

static void test_the_goto_box_lists_moves_animations_and_hit_rows(void)
{
    OPEN(tk, app);
    const SgTree *tree = move_tree_view_tree(app->move_tree);
    CHECK(tree != NULL);
    bool has_anim = false;
    const SgEntry *item_entry = NULL;
    for (size_t f = 0; tree && f < tree->folders.n; f++) {
        for (size_t e = 0; e < tree->folders.v[f]->entries.n; e++) {
            const SgEntry *ent = tree->folders.v[f]->entries.v[e];
            if (!item_entry && ent->items.n > 0) item_entry = ent;
            for (size_t k = 0; k < ent->items.n; k++) {
                if (!strcmp(ent->items.v[k]->kind, "anim")) has_anim = true;
            }
        }
    }
    CHECK(has_anim);
    CHECK(item_entry != NULL);
    if (item_entry) {
        const SgItem *it = item_entry->items.v[0];
        MtvMatches rows = key_goto_results(app, it->name);
        bool found_it = false;
        for (size_t i = 0; i < rows.n && !found_it; i++)
            if (rows.v[i].item == it) found_it = true;
        mtv_matches_free(&rows);
        CHECK(found_it);

        rows = key_goto_results(app, item_entry->name);
        bool found_ent = false;
        for (size_t i = 0; i < rows.n && !found_ent; i++)
            if (rows.v[i].item == NULL) found_ent = true;
        mtv_matches_free(&rows);
        CHECK(found_ent);
    }
    give_back(tk, app);
}

static void test_goto_with_a_search_active_clears_it_to_find_the_row(void)
{
    OPEN(tk, app);
    const SgTree *tree = move_tree_view_tree(app->move_tree);
    const SgEntry *entry = NULL;
    for (size_t f = 0; tree && f < tree->folders.n && !entry; f++) {
        if (tree->folders.v[f]->entries.n > 0) entry = tree->folders.v[f]->entries.v[0];
    }
    CHECK(entry != NULL);
    if (entry) {
        move_tree_view_set_search(app->move_tree, "zzzz-no-such-move");
        CHECK(move_tree_view_goto(app->move_tree, entry, NULL));
        CHECK_STR_EQ(tkc_var_get(tk, move_tree_view_var_search(app->move_tree)), "");
    }
    give_back(tk, app);
}

static void test_escape_closes_the_goto_box(void)
{
    OPEN(tk, app);
    CHECK(app_press_key(app, "Control-p", NULL, 0));
    CHECK(app->goto_win != NULL);
    CHECK_STR_EQ(R("winfo", "exists", app->goto_win), "1");
    /* Invoke the Escape binding installed on the entry */
    TKC(tk, "bind", app->goto_entry, "<Escape>");
    StrList words = tkc_result_list(tk);
    CHECK(words.n > 0);
    if (words.n > 0) {
        TKC(tk, "catch", words.v[0]);
        CHECK_STR_EQ(tkc_result(tk), "3");
    }
    strlist_free(&words);
    CHECK(app->goto_win == NULL);
    /* Also verify key_goto_close directly */
    key_goto(app);
    CHECK(app->goto_win != NULL);
    char *win = app->goto_win ? util_xstrdup(app->goto_win) : NULL;
    key_goto_close(app);
    CHECK(app->goto_win == NULL);
    if (win) CHECK_STR_EQ(R("winfo", "exists", win), "0"); /* the window is gone (from the key_actions copy) */
    free(win);
    give_back(tk, app);
}

static void test_tree_keys_select_fold_and_unfold(void)
{
    OPEN(tk, app);
    const char *view = move_tree_view_view(app->move_tree);
    TKC(tk, view, "children", "");
    StrList roots = tkc_result_list(tk);
    char *folder = NULL;
    for (size_t i = 0; i < roots.n && !folder; i++) {
        TKC(tk, view, "children", roots.v[i]);
        StrList ch = tkc_result_list(tk);
        if (ch.n > 0) folder = util_xstrdup(roots.v[i]);
        strlist_free(&ch);
    }
    strlist_free(&roots);
    CHECK(folder != NULL);
    char *folder_was = NULL, *child_was = NULL, *child_iid = NULL; /* the rows' open state is the tree's own: put back */
    if (folder) {
        folder_was = util_xstrdup(R(view, "item", folder, "-open"));
        TKC(tk, view, "children", folder);
        StrList first = tkc_result_list(tk);
        if (first.n > 0) {
            child_iid = util_xstrdup(first.v[0]);
            child_was = util_xstrdup(R(view, "item", child_iid, "-open"));
        }
        strlist_free(&first);
        TKC(tk, view, "item", folder, "-open", "1");
        TKC(tk, view, "focus", folder);
        TKC(tk, view, "selection", "set", folder);

        CHECK(app_press_key(app, "Left", view, 0));
        CHECK_STR_EQ(R(view, "item", folder, "-open"), "0");

        CHECK(app_press_key(app, "Right", view, 0));
        CHECK_STR_EQ(R(view, "item", folder, "-open"), "1");

        CHECK(app_press_key(app, "Right", view, 0));
        TKC(tk, view, "children", folder);
        StrList ch = tkc_result_list(tk);
        CHECK(ch.n > 0);
        if (ch.n > 0) {
            CHECK_STR_EQ(R(view, "focus"), ch.v[0]);
            TKC(tk, view, "item", ch.v[0], "-open", "0");
            CHECK(app_press_key(app, "Left", view, 0));
            CHECK_STR_EQ(R(view, "focus"), folder);
        }
        strlist_free(&ch);
        if (child_iid && child_was) TKC(tk, view, "item", child_iid, "-open", child_was);
        TKC(tk, view, "item", folder, "-open", folder_was);
        free(folder);
    }
    free(child_iid);
    free(child_was);
    free(folder_was);
    give_back(tk, app);
}

static void test_enter_in_the_tree_picks_the_move(void)
{
    OPEN(tk, app);
    const char *view = move_tree_view_view(app->move_tree);
    StrList entries = move_tree_view_iids(app->move_tree, "entry");
    char *target_iid = NULL;
    const SgEntry *target_entry = NULL;
    for (size_t i = 0; i < entries.n && !target_iid; i++) {
        const SgEntry *e = NULL;
        const SgItem *it = NULL;
        if (!move_tree_view_row(app->move_tree, entries.v[i], &e, &it) || !e || it) continue;
        /* Pick an entry with at least one anim item and none equal to the current action */
        bool has_anim = false;
        bool has_cur = false;
        for (size_t k = 0; k < e->items.n; k++) {
            if (!strcmp(e->items.v[k]->kind, "anim")) {
                has_anim = true;
                if (app->current_action && e->items.v[k]->ref[0] == app->current_action->group &&
                    e->items.v[k]->ref[1] == app->current_action->anim_idx)
                    has_cur = true;
            }
        }
        if (has_anim && !has_cur) {
            target_iid = util_xstrdup(entries.v[i]);
            target_entry = e;
        }
    }
    strlist_free(&entries);
    CHECK(target_iid != NULL);
    if (target_iid && target_entry) {
        int64_t before_g = app->current_action->group;
        int64_t before_a = app->current_action->anim_idx;
        TKC(tk, view, "focus", target_iid);
        CHECK(app_press_key(app, "Return", view, 0));
        CHECK(app->current_action != NULL);
        CHECK(app->current_action->group != before_g || app->current_action->anim_idx != before_a);
        free(target_iid);
    }
    give_back(tk, app);
}

typedef struct {
    int calls;
    const SgEntry *entry;
    const SgItem *item;
} Picks;

static void count_pick(void *ctx, const SgEntry *entry, const SgItem *item)
{
    Picks *picks = ctx;
    picks->calls++;
    picks->entry = entry;
    picks->item = item;
}

/* The count of the same Python test (it replaces on_pick): a second tree view with a counting handler stands in for
 * the app's while Return is pressed. */
static void test_enter_in_the_tree_picks_the_focused_entry_once(void)
{
    OPEN(tk, app);
    MoveTreeView *real = app->move_tree;
    Picks picks = {0};
    MoveTreeView *counted = move_tree_view_new(tk, app->tips, app->pane_tree, count_pick, &picks);
    move_tree_view_set_tree(counted, move_tree_view_tree(real));
    app->move_tree = counted;
    const char *view = move_tree_view_view(counted);

    StrList entries = move_tree_view_iids(counted, "entry");
    CHECK(entries.n > 1);
    if (entries.n > 1) {
        const SgEntry *want = NULL;
        const SgItem *item = NULL;
        CHECK(move_tree_view_row(counted, entries.v[1], &want, &item));
        TKC(tk, view, "focus", entries.v[1]);
        tkc_update(tk);
        picks = (Picks){0};
        CHECK(app_press_key(app, "Return", view, 0));
        tkc_update(tk); /* <<TreeviewSelect>> of the selection Return made is delivered here */
        CHECK_INT_EQ(picks.calls, 1);
        CHECK(want != NULL && picks.entry == want);
        CHECK(picks.item == NULL);
    }
    strlist_free(&entries);

    app->move_tree = real;
    char *path = util_xstrdup(move_tree_view_path(counted));
    tkc_destroy(tk, path);
    free(path);
    give_back(tk, app);
}

/* ---- LayoutShellTests (tools/move_editor/test_layout_shell.py) ---- */

static void test_f6_cycles_the_four_panes(void)
{
    OPEN(tk, app);
    CHECK(app->pane_tree && app->pane_centre && app->pane_inspector && app->pane_dock);
    /* From another workspace, F6 switches back to Move workspace */
    TKC(tk, app->workspaces, "select", app->ws_char);
    CHECK(app_press_key(app, "F6", NULL, 0));
    CHECK_STR_EQ(R(app->workspaces, "select"), app->ws_move);

    /* The Python checks the order of app._panes(): tree, canvas, inspector, timeline. A withdrawn root has no live
     * focus, so "focus" is made to answer with a widget of each pane in turn, and each key must go to its neighbour. */
    static const char *const names[4] = {"tree", "canvas", "inspector", "timeline"};
    const char *targets[4] = {move_tree_view_view(app->move_tree), app->canvas, app->insp, app->timeline};
    TKC(tk, "rename", "focus", "::mv_test_focus");
    for (int from = 0; from < 4; from++) {
        for (int delta = 1; delta >= -1; delta -= 2) {
            int to = (from + delta + 4) % 4;
            /* "format <path> -displayof ." is <path>: format ignores what it has no field for */
            TKC(tk, "interp", "alias", "", "focus", "", "format", targets[from]);
            const char *words[] = {"focus", targets[to]};
            char *request = tkc_list(words, 2);
            FocusLog log = {.want = request};
            const char *trace = tkc_command_args(tk, NULL, log_focus, &log);
            TKC(tk, "trace", "add", "execution", "focus", "enter", trace);
            CHECK(app_press_key(app, delta > 0 ? "F6" : "Shift-F6", NULL, 0));
            TKC(tk, "trace", "remove", "execution", "focus", "enter", trace);
            CHECK_INT_EQ(log.wanted, 1);
            free(request);
            char want[48];
            snprintf(want, sizeof want, "Focus: %s pane.", names[to]);
            CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want);
            TKC(tk, "interp", "alias", "", "focus", "");
        }
    }
    TKC(tk, "rename", "::mv_test_focus", "focus");
    /* F6 works even from inside a text field (KEYMAP_GLOBAL) */
    TKC(tk, app->workspaces, "select", app->ws_gauge);
    CHECK(app_press_key(app, "F6", move_tree_view_ent_search(app->move_tree), 0));
    CHECK_STR_EQ(R(app->workspaces, "select"), app->ws_move);
    give_back(tk, app);
}

static void test_ctrl_z_in_the_traits_box_does_not_run_the_editors_undo(void)
{
    OPEN(tk, app);
    /* Stage 5's txt_traits is a Tk Text widget; use a Text widget on ws_char to test class "Text". */
    const char *txt = tkc_widget(tk, "text", app->ws_char, "traits", (const char *)NULL);
    CHECK_STR_EQ(R("winfo", "class", txt), "Text");

    app_push_undo(app, "test edit");
    CHECK_INT_EQ(app->undo_stack.n, 1);
    CHECK_INT_EQ(app->redo_stack.n, 0);

    CHECK(!app_press_key(app, "Control-z", txt, 0));
    CHECK_INT_EQ(app->undo_stack.n, 1);
    CHECK(!app_press_key(app, "Control-y", txt, 0));
    CHECK(!app_press_key(app, "Control-Shift-z", txt, 0));

    /* Outside Text (canvas or TEntry), Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z run undo and redo */
    CHECK(app_press_key(app, "Control-z", NULL, 0));
    CHECK_INT_EQ(app->undo_stack.n, 0);
    CHECK_INT_EQ(app->redo_stack.n, 1);
    CHECK(app_press_key(app, "Control-y", NULL, 0));
    CHECK_INT_EQ(app->undo_stack.n, 1);
    CHECK_INT_EQ(app->redo_stack.n, 0);
    CHECK(app_press_key(app, "Control-z", move_tree_view_ent_search(app->move_tree), 0));
    CHECK_INT_EQ(app->undo_stack.n, 0);
    CHECK_INT_EQ(app->redo_stack.n, 1);
    CHECK(app_press_key(app, "Control-Shift-z", NULL, 0));
    CHECK_INT_EQ(app->undo_stack.n, 1);
    CHECK_INT_EQ(app->redo_stack.n, 0);
    tkc_destroy(tk, txt); /* the editor stays: the next test does not find it */
    give_back(tk, app);
}

static void test_bracket_keys_step_the_state(void)
{
    OPEN(tk, app);
    StrList items = move_tree_view_iids(app->move_tree, "item");
    char *pick_iid = NULL;
    for (size_t i = 0; i < items.n && !pick_iid; i++) {
        const SgEntry *ent = NULL;
        const SgItem *it = NULL;
        if (!move_tree_view_row(app->move_tree, items.v[i], &ent, &it) || !ent || !it) continue;
        if (strcmp(it->kind, "anim") != 0) continue;
        int n_anim = 0;
        for (size_t k = 0; k < ent->items.n; k++)
            if (!strcmp(ent->items.v[k]->kind, "anim")) n_anim++;
        if (n_anim >= 2) pick_iid = util_xstrdup(items.v[i]);
    }
    strlist_free(&items);
    CHECK(pick_iid != NULL);
    if (pick_iid) {
        move_tree_view_pick(app->move_tree, pick_iid);
        free(pick_iid);
        tkc_update(tk);
        CHECK(app->current_action != NULL);
        int64_t start_g = app->current_action->group;
        int64_t start_a = app->current_action->anim_idx;
        bool moved = false;
        CHECK(app_press_key(app, "bracketright", NULL, 0));
        if (app->current_action->group != start_g || app->current_action->anim_idx != start_a) moved = true;
        CHECK(app_press_key(app, "bracketleft", NULL, 0));
        if (app->current_action->group != start_g || app->current_action->anim_idx != start_a) moved = true;
        CHECK(moved);
    }

    /* [ and ] are KEYMAP_NOFIELD: blocked inside text/number/combobox fields */
    CHECK(!app_press_key(app, "bracketright", move_tree_view_ent_search(app->move_tree), 0));
    CHECK(!app_press_key(app, "bracketleft", app->sp_hit_row, 0));
    CHECK(!app_press_key(app, "bracketright", app->cb_pal, 0));

    /* Fallback to filtered_actions when no move is selected, clamped at ends */
    CHECK(app->filtered_actions.n >= 2);
    if (app->filtered_actions.n >= 2) {
        const ActionEntry *a0 = app->filtered_actions.v[0];
        const ActionEntry *a1 = app->filtered_actions.v[1];
        app_select_action(app, a0, false);
        app->current_move = NULL;
        app->current_editor_move = NULL;
        app_step_state(app, -1); /* clamped at 0 */
        CHECK(app->current_action == a0);
        app_step_state(app, 1);
        CHECK(app->current_action == a1);
        app->current_move = NULL;
        app->current_editor_move = NULL;
        app_step_state(app, -1);
        CHECK(app->current_action == a0);
    }
    give_back(tk, app);
}

/* ---- FrameCommandKeyTests (tools/move_editor/test_keyboard2.py) ---- */

typedef struct {
    int calls;
    TkcMsgKind last_kind;
    char title[128];
    TkcMsgResult answer;
} MsgLog;

static TkcMsgResult msg_hook(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *msg)
{
    (void)parent;
    (void)msg;
    MsgLog *log = ctx;
    log->calls++;
    log->last_kind = kind;
    snprintf(log->title, sizeof log->title, "%s", title ? title : "");
    return log->answer;
}

static void test_ctrl_r_reloads_the_character(void)
{
    OPEN(tk, app);
    MsgLog log = {0, TKC_MSG_INFO, "", TKC_MSG_NO};
    tkc_set_msg_hook(tk, msg_hook, &log);
    app->dirty_data = false;
    app_set_status(app, "Ready.");
    CHECK(app_press_key(app, "Control-r", NULL, 0));
    CHECK_INT_EQ(log.calls, 0);
    CHECK_INT_EQ(app->char_id, 0x00);
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Loaded 00: "));
    give_back(tk, app);
}

static void test_ctrl_r_asks_before_it_throws_edits_away(void)
{
    OPEN(tk, app);
    MsgLog log = {0, TKC_MSG_INFO, "", TKC_MSG_NO};
    tkc_set_msg_hook(tk, msg_hook, &log);
    app->dirty_data = true;

    /* User says No: edits kept */
    CHECK(app_press_key(app, "Control-r", NULL, 0));
    CHECK_INT_EQ(log.calls, 1);
    CHECK_INT_EQ(log.last_kind, TKC_MSG_YESNO);
    CHECK_STR_EQ(log.title, "Unsaved Changes");
    CHECK(app->dirty_data);

    /* User says Yes: reloads and clears dirty_data */
    log.answer = TKC_MSG_YES;
    CHECK(app_press_key(app, "Control-r", NULL, 0));
    CHECK_INT_EQ(log.calls, 2);
    CHECK(!app->dirty_data);
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Loaded 00: "));
    give_back(tk, app);
}

/* ---- EditorStanceTests._step_state (tools/move_editor/test_catalog_forms.py) ---- */

static void test_step_state_spiderman_sp_swing(void)
{
    /* Spider-Man (0C) is loaded here by the shared get, once, and the test is the suite's last: nothing reloads 00 */
    App *app = app_test_shared_get(0x0C);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    remember_home(app);
    const McMove *swing = move_catalog_catalog_move_by_key(app->char_catalog, "sp_swing");
    CHECK(swing != NULL);
    if (swing) {
        CHECK(app_jump_to_state(app, 21, 12, false));
        app->current_move = swing;
        app->current_editor_move = NULL;
        free(app->current_version_key);
        app->current_version_key = util_xstrdup("HK");

        /* No ground state precedes (21, 12) for HK Web Swing */
        CHECK(app_press_key(app, "bracketleft", NULL, 0));
        CHECK_INT_EQ(app->current_action->group, 21);
        CHECK_INT_EQ(app->current_action->anim_idx, 12);

        /* Stepping forward stays in ground states (never air swing 21,14..16) */
        CHECK(app_press_key(app, "bracketright", NULL, 0));
        CHECK(!(app->current_action->group == 21 &&
                (app->current_action->anim_idx == 14 || app->current_action->anim_idx == 15 ||
                 app->current_action->anim_idx == 16)));
        CHECK(app->current_action->group != 21 || app->current_action->anim_idx != 12);
    }
    give_back(tk, app);
}

/* ---- TCombobox <Up>/<Down> stepping (app.py:701-725) ---- */

static void fire_class_key_break(Tkc *tk, const char *cls, const char *seq, const char *widget)
{
    TKC(tk, "bind", cls, seq);
    StrList words = tkc_result_list(tk);
    CHECK(words.n > 0);
    if (words.n > 0) {
        /* Invoke the bridge command directly with %W = widget (the rest 0/"") */
        const char *argv[14] = {words.v[0], widget, "0", "0", "0", "0", "0", "0", "", "", "0", "0", "0", NULL};
        char *cmd = tkc_list(argv, 13);
        TKC(tk, "catch", cmd);
        CHECK_STR_EQ(tkc_result(tk), "3"); /* TCL_BREAK */
        free(cmd);
    }
    strlist_free(&words);
}

static void test_combobox_up_down_stepping(void)
{
    OPEN(tk, app);
    CHECK(R("bind", "TCombobox", "<Up>")[0] != '\0');
    CHECK(R("bind", "TCombobox", "<Down>")[0] != '\0');

    char *pal_was = util_xstrdup(R(app->cb_pal, "current")); /* the palette box and its index: put back below */
    __typeof__(app->palette_idx) palette_was = app->palette_idx;
    TKC(tk, app->cb_pal, "current", "0");
    app->palette_idx = 0;

    /* Down steps 0 -> 1 and emits <<ComboboxSelected>> */
    fire_class_key_break(tk, "TCombobox", "<Down>", app->cb_pal);
    CHECK_STR_EQ(R(app->cb_pal, "current"), "1");
    CHECK_INT_EQ(app->palette_idx, 1);

    /* Up steps 1 -> 0 and emits <<ComboboxSelected>> */
    fire_class_key_break(tk, "TCombobox", "<Up>", app->cb_pal);
    CHECK_STR_EQ(R(app->cb_pal, "current"), "0");
    CHECK_INT_EQ(app->palette_idx, 0);

    /* Up at 0 clamps at 0 */
    fire_class_key_break(tk, "TCombobox", "<Up>", app->cb_pal);
    CHECK_STR_EQ(R(app->cb_pal, "current"), "0");

    /* Down at last index (5) clamps at 5 */
    TKC(tk, app->cb_pal, "current", "5");
    app->palette_idx = 5;
    fire_class_key_break(tk, "TCombobox", "<Down>", app->cb_pal);
    CHECK_STR_EQ(R(app->cb_pal, "current"), "5");

    /* Unselected combobox (current == -1) jumps to 0 */
    const char *cb_tmp = TKW(tk, "ttk::combobox", app->ws_char, "cbtmp", "-values", "A B C");
    CHECK_STR_EQ(R(cb_tmp, "current"), "-1");
    fire_class_key_break(tk, "TCombobox", "<Down>", cb_tmp);
    CHECK_STR_EQ(R(cb_tmp, "current"), "0");

    /* Empty combobox breaks safely without error */
    const char *cb_empty = TKW(tk, "ttk::combobox", app->ws_char, "cbempty", "-values", "");
    fire_class_key_break(tk, "TCombobox", "<Down>", cb_empty);
    CHECK_STR_EQ(R(cb_empty, "current"), "-1");

    tkc_destroy(tk, cb_tmp); /* the two boxes of the test go; the editor's palette box is what it was */
    tkc_destroy(tk, cb_empty);
    if (*pal_was && strcmp(pal_was, "-1")) TKC(tk, app->cb_pal, "current", pal_was);
    app->palette_idx = palette_was;
    free(pal_was);
    give_back(tk, app);
}

/* ---- the stage 6 keys, nofield/skip rules, and F1 help ---- */

/* What Tk runs for seq in widget: each tag of its bindtags in order, the editor's binding (::mv::cmd) called with
 * %W = widget (the rest 0/""), until one breaks. The number of the editor's bindings run. */
static int fire_bound_key(Tkc *tk, const char *widget, const char *seq)
{
    TKC(tk, "bindtags", widget);
    StrList tags = tkc_result_list(tk);
    int ran = 0;
    for (size_t t = 0; t < tags.n; t++) {
        TKC(tk, "bind", tags.v[t], seq);
        if (!strstr(tkc_result(tk), "::mv::cmd")) continue;
        StrList words = tkc_result_list(tk);
        const char *argv[14] = {words.v[0], widget, "0", "0", "0", "0", "0", "0", "", "", "0", "0", "0", NULL};
        char *cmd = tkc_list(argv, 13);
        TKC(tk, "catch", cmd);
        bool broke = !strcmp(tkc_result(tk), "3"); /* TCL_BREAK */
        free(cmd);
        strlist_free(&words);
        ran++;
        if (broke) break;
    }
    strlist_free(&tags);
    return ran;
}

/* The key of id is chord, global (it acts in a field too), and bound to the editor's dispatcher */
static void check_stage_6_key(Tkc *tk, App *app, const char *id, const char *chord)
{
    const KeymapKey *k = keymap_by_id(id);
    CHECK(k != NULL);
    if (!k) return;
    CHECK(k->n_seqs > 0 && !strcmp(k->seqs[0], chord));
    CHECK(k->scope == KEYMAP_GLOBAL);
    CHECK(keymap_applies(k, "TEntry"));
    CHECK(app_menu_has_key(app, id));
    CHECK(strstr(R("bind", "all", chord), "::mv::cmd") != NULL);
}

/* test_keyboard2.py FrameCommandKeyTests.test_ctrl_m_measures_and_ctrl_b_rebuilds: the Python's two mocks are the
 * refusals only measure_movelist and _on_rebuild_exe show, under the test root (app_test.h), so nothing starts. Ctrl+M
 * stops at the test root's missing mvc2dc.exe; Ctrl+B, its installed binding run in the search field, at a measurement marked as running
 * (else it would start a rebuild job, which the test root refuses only on its worker thread). */
static void test_ctrl_m_measures_and_ctrl_b_rebuilds(void)
{
    OPEN(tk, app);
    AppTestMsgs m;
    app_test_record_msgs(tk, &m);
    app_test_use_test_root(app);
    CHECK(app->char_data != NULL);
    CHECK(app_press_key(app, "Control-m", NULL, 0));
    app_test_check_msg(&m, 1, "Measure & Update Movelist", APP_TEST_MEASURE_NO_EXE);
    CHECK(!app_measure_running(app));
    app->measure_pending = true;
    /* the installed binding, run in the search field as Tk runs it: it beats the field's own key */
    CHECK_INT_EQ(fire_bound_key(tk, move_tree_view_ent_search(app->move_tree), "<Control-b>"), 1);
    app_test_check_msg(&m, 2, "Rebuild EXE", APP_TEST_REBUILD_BUSY);
    CHECK(!app_rebuild_running(app));
    app->measure_pending = false;
    app_test_end_test_root();
    give_back(tk, app);
}

static void test_stage_6_keys_and_nofield_rules(void)
{
    OPEN(tk, app);
    const char *ent_search = move_tree_view_ent_search(app->move_tree);
    const char *tree_w = move_tree_view_view(app->move_tree);

    /* The stage 6 keys: mapped and bound; Ctrl+S, Ctrl+T and F5, pressed in a field, reach Save and Test in Game, which
     * refuse while a measurement is marked as running (the test root keeps anything else from starting) */
    check_stage_6_key(tk, app, "save", "<Control-s>");
    check_stage_6_key(tk, app, "test_game", "<Control-t>");
    check_stage_6_key(tk, app, "test_game_alt", "<F5>");
    check_stage_6_key(tk, app, "push_edits", "<Shift-F5>");
    check_stage_6_key(tk, app, "rebuild", "<Control-b>");
    check_stage_6_key(tk, app, "measure", "<Control-m>");
    AppTestMsgs m;
    app_test_record_msgs(tk, &m);
    app_test_use_test_root(app);
    app->measure_pending = true;
    CHECK_INT_EQ(fire_bound_key(tk, ent_search, "<Control-s>"), 1); /* the installed binding, as Tk runs it */
    app_test_check_msg(&m, 1, "Save", APP_TEST_SAVE_BUSY);
    /* Ctrl+T beats the field's own key (Tk swaps two characters there) */
    CHECK_INT_EQ(fire_bound_key(tk, ent_search, "<Control-t>"), 1);
    app_test_check_msg(&m, 2, "Test in Game", APP_TEST_TEST_BUSY);
    CHECK(app_press_key(app, "F5", ent_search, 0));
    app_test_check_msg(&m, 3, "Test in Game", APP_TEST_TEST_BUSY);
    app_set_status(app, "Ready.");
    CHECK(app_press_key(app, "Shift-F5", ent_search, 0)); /* push_edits: it says why and shows no box */
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status),
                 "Push Edits to Game: a measurement is running; wait for it to finish.");
    app_set_status(app, "Ready.");
    CHECK(app_press_key(app, "Control-m", ent_search, 0));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), APP_TEST_MEASURE_BUSY);
    CHECK_INT_EQ(m.count, 3);
    app->measure_pending = false;
    app_test_end_test_root();
    tkc_set_msg_hook(tk, app_test_answer_no, NULL);

    /* F1 works from inside a text field */
    CHECK(app_press_key(app, "F1", ent_search, 0));
    CHECK(app->help_win != NULL);
    key_help_close(app);
    CHECK(app->help_win == NULL);

    /* Nofield keys: act on canvas, ignored in entry, skip classes honored */
    CHECK(app_press_key(app, "Control-d", NULL, 0));
    CHECK(!app_press_key(app, "Control-d", ent_search, 0));
    CHECK(app_press_key(app, "Control-Delete", NULL, 0));
    CHECK(!app_press_key(app, "Control-Delete", ent_search, 0));

    CHECK(app_press_key(app, "space", NULL, 0));
    CHECK(!app_press_key(app, "space", ent_search, 0));
    CHECK(!app_press_key(app, "space", app->btn_save, 0)); /* TButton in _USES_SPACE */
    CHECK(!app_press_key(app, "space", tree_w, 0));        /* Treeview in _USES_SPACE */

    CHECK(app_press_key(app, "comma", NULL, 0));
    CHECK(app_press_key(app, "period", NULL, 0));
    CHECK(!app_press_key(app, "period", app->sp_hit_row, 0));

    CHECK(app_press_key(app, "Home", NULL, 0));
    CHECK(!app_press_key(app, "Home", tree_w, 0)); /* Treeview in _USES_HOME */
    CHECK(app_press_key(app, "End", NULL, 0));
    CHECK(!app_press_key(app, "End", tree_w, 0));

    /* Canvas dispatch and key_ctx cleanup */
    CHECK(app_press_key(app, "Tab", NULL, 0));
    CHECK(app_press_key(app, "Shift-Tab", NULL, 0));
    CHECK(app_press_key(app, "Left", NULL, 0));
    CHECK(app_press_key(app, "<Alt-Right>", NULL, 0));
    CHECK(app_press_key(app, "Delete", NULL, 0));
    CHECK(app_press_key(app, "Insert", NULL, 0));
    CHECK(app_press_key(app, "Key-1", NULL, 0));
    CHECK(app_press_key(app, "8", NULL, 0));
    CHECK(!app_press_key(app, "Key-9", NULL, 0));
    CHECK(app_press_key(app, "plus", NULL, 0));
    CHECK(app_press_key(app, "minus", NULL, 0));
    /* key_ctx is cleared after dispatch */
    CHECK_STR_EQ(app->key_ctx_keysym, "");
    CHECK_INT_EQ(app->key_ctx_state, 0);

    app_stop_play(app); /* Space started the playback: a running one is not a state the shared end can put back */
    give_back(tk, app);
}

void suite_app_keys(void)
{
    src_stage_set_temp_dir(test_tmp());
    test_every_key_has_a_handler_a_binding_and_a_menu_entry();
    test_a_key_with_a_control_held_never_reaches_a_plain_canvas_key();
    test_plain_canvas_keys_are_not_global();
    test_ctrl_0_centres_the_view_on_the_canvas();
    test_a_second_bind_leaves_each_binding_once();
    test_ctrl_1_to_5_select_the_workspaces();
    test_ctrl_1_to_5_work_inside_a_text_field();
    test_ctrl_tab_is_bound_on_the_classes_that_use_it_themselves();
    test_ctrl_f_shows_the_move_workspace_and_focuses_the_search();
    test_ctrl_f_also_works_with_focus_in_a_field();
    test_ctrl_p_opens_the_goto_box_and_enter_selects_a_row();
    test_the_goto_box_lists_moves_animations_and_hit_rows();
    test_goto_with_a_search_active_clears_it_to_find_the_row();
    test_escape_closes_the_goto_box();
    test_tree_keys_select_fold_and_unfold();
    test_enter_in_the_tree_picks_the_move();
    test_enter_in_the_tree_picks_the_focused_entry_once();
    test_f6_cycles_the_four_panes();
    test_ctrl_z_in_the_traits_box_does_not_run_the_editors_undo();
    test_bracket_keys_step_the_state();
    test_ctrl_r_reloads_the_character();
    test_ctrl_r_asks_before_it_throws_edits_away();
    test_combobox_up_down_stepping();
    test_ctrl_m_measures_and_ctrl_b_rebuilds();
    test_stage_6_keys_and_nofield_rules();
    test_step_state_spiderman_sp_swing(); /* last: it leaves Spider-Man (0C) in the editor */
    app_test_shared_close();
}
