/* Suite app_forms: picking a move of a mode sets the Form selector. Ports
 * ModeMovesTests.test_the_app_previews_a_mode_only_move_in_the_mode_palette and
 * MechaLariatTests.test_the_editor_picks_the_mecha_palette_for_the_mecha_lariat
 * (tools/move_editor/test_form_palettes.py).
 *
 * The Move dropdown is a model with no widget in both editors (cb_move, app.py:457). Each move is therefore picked
 * twice: once through that model, as the Python does (app_pick_editor_move, or cb_move and app_on_move_selected for a
 * move listed under "Other"), and once through its entry row in the move tree, which is where the user picks a move
 * (move_tree_view_pick: the tree's Enter and double-click; the row carries the catalog move's key, so the tree selects
 * the catalog move). After each pick the check covers the model (form_idx), the
 * visible Form combobox (its current index and its text) and the sprite palette's form (form_idx is the form
 * app_redraw_canvas renders with). Real characters are loaded read only. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "editor_data.h"
#include "move_catalog.h"
#include "move_tree_view.h"
#include "pl_dat.h"
#include "state_groups.h"
#include "test.h"
#include "tkc.h"
#include "util.h"

void suite_app_forms(void);

typedef struct {
    const char *key, *form;
} ModeMove;

/* MODES of test_form_palettes.py: char id, the mode's form id, the moves that exist in that mode only */
static const struct {
    int id;
    const char *fid;
    ModeMove moves[3];
    size_t n;
} MODES[] = {
    {0x01, "mecha", {{"sp_vodka", "mecha"}, {"sp_blizzard", "mecha"}}, 2},
    {0x14, "giant", {{"sp_enou", "giant"}, {"sp_enou_auto", "giant"}}, 2},
    {0x22, "dark", {{"sp_dshinkuu", "dark"}, {"sp_shungoku", "dark"}}, 2},
    {0x37, "burning", {{"sp_shine", "burning"}}, 1},
};

static const char *s0(const char *s)
{
    return s ? s : "";
}

/* list(app.char_catalog.forms.forms).index(fid), or -1 */
static int catalog_form_index(const App *app, const char *fid)
{
    if (!app->char_catalog || !app->char_catalog->forms) return -1;
    for (size_t i = 0; i < app->char_catalog->forms->forms.n; i++)
        if (!strcmp(s0(app->char_catalog->forms->forms.v[i].id), fid)) return (int)i;
    return -1;
}

/* form_idx, the Form box's current index and its text all name the form want */
static void check_form(int line, App *app, int want, const char *what)
{
    char expr[200];
    snprintf(expr, sizeof expr, "%s: form_idx == %d", what, want);
    test_check(__FILE__, line, app->form_idx == want, expr);
    TKC(app->tk, app->cb_form, "current");
    int64_t cur = -1;
    bool is_int = tkc_result_int(app->tk, &cur);
    snprintf(expr, sizeof expr, "%s: cb_form current == %d", what, want);
    test_check(__FILE__, line, is_int && cur == want, expr);
    int n = 0;
    const char *const *labels = pl_dat_form_labels(app->char_id, &n);
    snprintf(expr, sizeof expr, "%s: the Form box shows form %d", what, want);
    test_check(__FILE__, line, want >= 0 && want < n && !strcmp(tkc_var_get(app->tk, app->var_form), labels[want]),
               expr);
}
#define CHECK_FORM(app, want, what) check_form(__LINE__, app, want, what)

/* The catalog move of a picked move: mv itself, or the one em's catalog key names. The tree's entry rows carry the
 * catalog keys (cat_by_key, e.g. "sp_dshinkuu@dark"), so a pick in the tree selects this catalog move. */
static const McMove *catalog_move(const App *app, const EdMove *em, const McMove *mv)
{
    if (mv || !em || !app->char_catalog) return mv;
    return move_catalog_catalog_move_by_key(app->char_catalog, s0(em->catalog_key));
}

/* the key of mv in cat_by_key, which its entry row in the tree carries; NULL: none */
static const char *tree_key(const App *app, const McMove *mv)
{
    size_t it = 0;
    const char *key = NULL;
    SmapVal sv;
    while (mv && smap_next(&app->cat_by_key, &it, &key, &sv))
        if (sv.p == mv) return key;
    return NULL;
}

/* picks the move tree's entry row with that key, as Enter or a double-click on it does; false when no row has it */
static bool pick_in_tree(App *app, const char *key)
{
    if (!app->move_tree || !key) return false;
    char *k = util_xstrdup(key); /* a pick rebuilds the maps the key points into */
    StrList iids = move_tree_view_iids(app->move_tree, "entry");
    char *iid = NULL;
    for (size_t i = 0; i < iids.n && !iid; i++) {
        const SgEntry *e = NULL;
        const SgItem *item = NULL;
        if (move_tree_view_row(app->move_tree, iids.v[i], &e, &item) && e && !item && !strcmp(s0(e->key), k))
            iid = util_xstrdup(iids.v[i]);
    }
    strlist_free(&iids);
    bool found = iid != NULL;
    if (found) move_tree_view_pick(app->move_tree, iid);
    free(iid);
    free(k);
    return found;
}

/* the Move dropdown's row of that kind ("move": its EditorMove's catalog key; "other": its catalog move's key);
 * -1: none */
static int dd_row(const App *app, const char *kind, const char *key)
{
    for (size_t i = 0; i < app->move_dd.n; i++) {
        const AppMoveDdRow *r = &app->move_dd.v[i];
        if (strcmp(r->kind, kind)) continue;
        if (!strcmp(kind, "move") && r->em && !strcmp(s0(r->em->catalog_key), key)) return (int)i;
        if (!strcmp(kind, "other") && r->mv && !strcmp(s0(r->mv->key), key)) return (int)i;
    }
    return -1;
}

static void select_dd_row(App *app, int idx)
{
    choice_model_set_current(&app->cb_move, idx); /* app.cb_move.current(idx) */
    app_on_move_selected(app);
}

/* ModeMovesTests.test_the_app_previews_a_mode_only_move_in_the_mode_palette
 * (tools/move_editor/test_form_palettes.py) */
static void test_the_app_previews_a_mode_only_move_in_the_mode_palette(void)
{
    App *app = NULL;
    for (size_t c = 0; c < sizeof MODES / sizeof MODES[0]; c++) {
        app = app_test_shared_get(MODES[c].id); /* loads only when the editor shows another character */
        if (!app) continue;
        char what[160];
        CHECK_STR_EQ((TKC(app->tk, "winfo", "manager", app->frm_form), tkc_result(app->tk)), "pack");
        snprintf(what, sizeof what, "char %02X loaded", MODES[c].id);
        CHECK_FORM(app, 0, what);
        int want = catalog_form_index(app, MODES[c].fid);
        CHECK_INT_EQ(want, 1);
        for (size_t m = 0; m < MODES[c].n; m++) {
            const ModeMove *mm = &MODES[c].moves[m];
            /* the model, as the Python picks it */
            app_set_form(app, 0);
            const EdMove *em = NULL;
            for (size_t i = 0; i < app->editor_moves.n && !em; i++) {
                const EdMove *x = &app->editor_moves.v[i];
                if (!strcmp(s0(x->catalog_key), mm->key) && !strcmp(s0(x->form), mm->form) && x->states.n) em = x;
            }
            const McMove *mv = NULL;
            if (em) {
                app_pick_editor_move(app, em);
                CHECK(app->current_editor_move == em);
            } else { /* a move with no command is listed under "Other" */
                int idx = dd_row(app, "other", mm->key);
                snprintf(what, sizeof what, "char %02X: %s is under Other", MODES[c].id, mm->key);
                test_check(__FILE__, __LINE__, idx >= 0, what);
                if (idx < 0) continue;
                mv = app->move_dd.v[idx].mv;
                select_dd_row(app, idx);
                CHECK(app->current_move == mv);
            }
            snprintf(what, sizeof what, "char %02X: %s picked from the Move list", MODES[c].id, mm->key);
            CHECK_FORM(app, want, what);
            /* the tree, as the user picks it */
            const McMove *cm = catalog_move(app, em, mv);
            CHECK(cm != NULL);
            app_set_form(app, 0);
            CHECK_FORM(app, 0, "the normal form put back");
            snprintf(what, sizeof what, "char %02X: %s has a row in the move tree", MODES[c].id, mm->key);
            test_check(__FILE__, __LINE__, pick_in_tree(app, tree_key(app, cm)), what);
            CHECK(app->current_move == cm);
            snprintf(what, sizeof what, "char %02X: %s picked in the tree", MODES[c].id, mm->key);
            CHECK_FORM(app, want, what);
        }
        app_set_form(app, 0); /* the Form box is a ui variable: put back */
    }
    app_test_shared_end();
}

/* MechaLariatTests.test_the_editor_picks_the_mecha_palette_for_the_mecha_lariat
 * (tools/move_editor/test_form_palettes.py) */
static void test_the_editor_picks_the_mecha_palette_for_the_mecha_lariat(void)
{
    static const char *const LARIATS[] = {"sp_lariat", "sp_qlariat"};
    App *app = app_test_shared_get(0x01); /* Zangief */
    if (app) {
        for (size_t l = 0; l < 2; l++) {
            char ck[64], what[160];
            snprintf(ck, sizeof ck, "%s@mecha", LARIATS[l]);
            app_set_form(app, 0);
            int idx = dd_row(app, "move", ck);
            snprintf(what, sizeof what, "%s is listed with its command", ck);
            test_check(__FILE__, __LINE__, idx >= 0, what);
            if (idx < 0) continue;
            const EdMove *em = app->move_dd.v[idx].em;
            select_dd_row(app, idx);
            CHECK(app->current_editor_move == em);
            snprintf(what, sizeof what, "%s picked from the Move list", ck);
            CHECK_FORM(app, 1, what);
            app_set_form(app, 0);
            snprintf(what, sizeof what, "%s has a row in the move tree", ck);
            const McMove *cm = catalog_move(app, em, NULL);
            CHECK(cm != NULL);
            test_check(__FILE__, __LINE__, pick_in_tree(app, tree_key(app, cm)), what);
            CHECK(app->current_move == cm);
            snprintf(what, sizeof what, "%s picked in the tree", ck);
            CHECK_FORM(app, 1, what);
        }
        app_set_form(app, 0); /* the Form box is a ui variable: put back */
    }
    app_test_shared_end();
}

void suite_app_forms(void)
{
    /* one editor: the Zangief test first, so that the mode test (whose first character is Zangief too) does not load
     * him again */
    test_the_editor_picks_the_mecha_palette_for_the_mecha_lariat();
    test_the_app_previews_a_mode_only_move_in_the_mode_palette();
    app_test_shared_close();
}
