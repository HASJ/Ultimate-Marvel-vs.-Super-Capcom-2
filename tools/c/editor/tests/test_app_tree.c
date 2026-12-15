/* Suite app_tree: the Move workspace's panes, sashes and tree foot, and the move tree (editor/app_tree.c), on withdrawn
 * roots with no main loop. Ports the tree's part of tools/move_editor/test_layout_shell.py (test_picking_a_tree_item_
 * selects_that_state, test_tree_search_narrows), test_polish14.py (the version and hit rows of the tree) and
 * test_keyboard2.py (the tree_search of RememberedStateTests), with checks of what app.py builds.
 *
 * The tests that only read or pick share one editor (app_test.h, "one editor per suite"); the ones about the state of
 * a freshly opened window (the sashes still to be placed), about destroying its widgets or about restoring a saved
 * state keep a private open. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "app.h"
#include "app_test.h"
#include "key_actions.h"
#include "move_tree_view.h"
#include "pyjson.h"
#include "session.h"
#include "state_groups.h"
#include "test.h"
#include "tkc.h"
#include "tooltip.h"
#include "util.h"

void suite_app_tree(void);

#define R(...) (TKC(tk, __VA_ARGS__), tkc_result(tk)) /* one command, its result */

/* The shared editor: a test borrows it on a character and gives it back with app_test_shared_end. */
#define OPEN(app, char_id)                       App *app = app_test_shared_get(char_id);     CHECK(app != NULL);                          if (!app) return;                            Tkc *tk = app->tk;                           (void)tk

/* A private editor of its own, for a test that starts from a window just opened or that leaves Tk state behind. */
#define OPEN_PRIVATE(app, errs)               int errs = 0;                             App *app = app_test_open(&errs);          CHECK(app != NULL);                       if (!app) return;                         Tkc *tk = app->tk;                        (void)tk

/* Waits for the sashes to be placed (the first place runs 80 ms after the window opens, and again until the window has
 * a size); true when they were. */
static bool wait_sashes_placed(App *app)
{
    for (int tries = 0; tries < 400 && app->sash_after; tries++) {
        tkc_update(app->tk);
        Sleep(15);
    }
    tkc_update(app->tk);
    return app->sash_after == NULL;
}

static void pump_ms(Tkc *tk, int ms)
{
    for (int e = 0; e < ms; e += 15) {
        tkc_update(tk);
        Sleep(15);
    }
    tkc_update(tk);
}

/* "pack info <w>" option, malloc'ed ("" when w is not packed or has no such option) */
static char *pack_opt(Tkc *tk, const char *w, const char *opt)
{
    if (!TKC_TRY(tk, "pack", "info", w)) return util_xstrdup("");
    StrList l = tkc_result_list(tk);
    char *v = NULL;
    for (size_t i = 0; i + 1 < l.n; i += 2)
        if (!strcmp(l.v[i], opt)) v = util_xstrdup(l.v[i + 1]);
    strlist_free(&l);
    return v ? v : util_xstrdup("");
}

#define CHECK_PACK(w, opt, want)               \
    do {                                       \
        char *got_ = pack_opt(tk, (w), (opt)); \
        CHECK_STR_EQ(got_, (want));            \
        free(got_);                            \
    } while (0)

/* "grid info <w>" option, as pack_opt */
static char *grid_opt(Tkc *tk, const char *w, const char *opt)
{
    if (!TKC_TRY(tk, "grid", "info", w)) return util_xstrdup("");
    StrList l = tkc_result_list(tk);
    char *v = NULL;
    for (size_t i = 0; i + 1 < l.n; i += 2)
        if (!strcmp(l.v[i], opt)) v = util_xstrdup(l.v[i + 1]);
    strlist_free(&l);
    return v ? v : util_xstrdup("");
}

#define CHECK_GRID(w, opt, want)               \
    do {                                       \
        char *got_ = grid_opt(tk, (w), (opt)); \
        CHECK_STR_EQ(got_, (want));            \
        free(got_);                            \
    } while (0)

/* the one widget gridded at (row, column) of foot, malloc'ed ("" when none) */
static char *grid_at(Tkc *tk, const char *foot, const char *row, const char *col)
{
    StrList l = {0};
    if (TKC_TRY(tk, "grid", "slaves", foot, "-row", row, "-column", col)) l = tkc_result_list(tk);
    char *v = util_xstrdup(l.n == 1 ? l.v[0] : "");
    strlist_free(&l);
    return v;
}

static double num(const char *s)
{
    return strtod(s, NULL);
}

/* one row of the tree, copied */
typedef struct {
    char *iid, *entry_key, *item_key;
    const char *kind;
    int64_t ref[2];
} Row;
typedef VEC(Row) Rows;

static void rows_free(Rows *r)
{
    for (size_t i = 0; i < r->n; i++) {
        free(r->v[i].iid);
        free(r->v[i].entry_key);
        free(r->v[i].item_key);
    }
    VEC_FREE(r);
}

/* the item rows of the tree of that kind ("ver", "hit", "anim"; NULL: every kind) */
static Rows tree_items(App *app, const char *kind)
{
    Rows out = {0};
    StrList iids = move_tree_view_iids(app->move_tree, "item");
    for (size_t i = 0; i < iids.n; i++) {
        const SgEntry *e = NULL;
        const SgItem *it = NULL;
        if (!move_tree_view_row(app->move_tree, iids.v[i], &e, &it) || !it) continue;
        if (kind && strcmp(it->kind, kind)) continue;
        Row r = {util_xstrdup(iids.v[i]), util_xstrdup(e->key ? e->key : ""), util_xstrdup(it->key ? it->key : ""),
                 it->kind, {it->ref[0], it->ref[1]}};
        VEC_PUSH(&out, r);
    }
    strlist_free(&iids);
    return out;
}

static size_t count_rows(App *app, const char *kind)
{
    StrList l = move_tree_view_iids(app->move_tree, kind);
    size_t n = l.n;
    strlist_free(&l);
    return n;
}

static bool has_kind(App *app, const char *kind)
{
    Rows r = tree_items(app, NULL);
    bool found = false;
    for (size_t i = 0; i < r.n && !found; i++) found = !strcmp(r.v[i].kind, kind);
    rows_free(&r);
    return found;
}

static void render_search(App *app, const char *text)
{
    move_tree_view_set_search(app->move_tree, text); /* the box renders after a short delay: set and render now, the delay cancelled */
}

/* ---- the panes ---- */

static void test_the_move_workspace_as_app_py_builds_it(void)
{
    OPEN(app, 0x00);
    CHECK(app->move_vp && app->move_top && app->pane_dock && app->pane_tree && app->pane_centre && app->pane_inspector);
    CHECK(app->move_tree != NULL);
    if (!app->move_vp || !app->move_tree) {
        app_test_shared_end();
        return;
    }
    CHECK_STR_EQ(R("winfo", "parent", app->move_vp), app->ws_move);
    CHECK_STR_EQ(R("winfo", "class", app->move_vp), "TPanedwindow");
    CHECK_STR_EQ(R(app->move_vp, "cget", "-orient"), "vertical");
    CHECK_STR_EQ(R(app->move_top, "cget", "-orient"), "horizontal");
    CHECK_PACK(app->move_vp, "-fill", "both");
    CHECK_PACK(app->move_vp, "-expand", "1");
    StrList panes = (TKC(tk, app->move_vp, "panes"), tkc_result_list(tk));
    CHECK_INT_EQ(panes.n, 2);
    if (panes.n == 2) {
        CHECK_STR_EQ(panes.v[0], app->move_top);
        CHECK_STR_EQ(panes.v[1], app->pane_dock);
    }
    strlist_free(&panes);
    panes = (TKC(tk, app->move_top, "panes"), tkc_result_list(tk));
    CHECK_INT_EQ(panes.n, 3);
    if (panes.n == 3) {
        CHECK_STR_EQ(panes.v[0], app->pane_tree);
        CHECK_STR_EQ(panes.v[1], app->pane_centre);
        CHECK_STR_EQ(panes.v[2], app->pane_inspector);
    }
    strlist_free(&panes);
    CHECK_STR_EQ(R(app->move_vp, "pane", app->move_top, "-weight"), "5");
    CHECK_STR_EQ(R(app->move_vp, "pane", app->pane_dock, "-weight"), "2");
    CHECK_STR_EQ(R(app->move_top, "pane", app->pane_tree, "-weight"), "2");
    CHECK_STR_EQ(R(app->move_top, "pane", app->pane_centre, "-weight"), "5");
    CHECK_STR_EQ(R(app->move_top, "pane", app->pane_inspector, "-weight"), "4");
    CHECK_STR_EQ(R(app->pane_dock, "cget", "-padding"), "0 2 0 0");

    const char *mtv = move_tree_view_path(app->move_tree);
    CHECK_STR_EQ(R("winfo", "parent", mtv), app->pane_tree);
    CHECK_PACK(mtv, "-fill", "both");
    CHECK_PACK(mtv, "-expand", "1");
    CHECK_PACK(mtv, "-padx", "0 3");
    CHECK(tooltip_of(app->tips, move_tree_view_view(app->move_tree)) != NULL);
    CHECK(tooltip_of(app->tips, move_tree_view_status(app->move_tree)) != NULL);
    /* the text the tip was given; tooltips_apply may add a "Key:" line */
    const ToolTip *t = tooltip_of(app->tips, move_tree_view_view(app->move_tree));
    if (t && tooltip_field("move_tree")) CHECK(util_startswith(tooltip_text(t), tooltip_field("move_tree")));
    t = tooltip_of(app->tips, move_tree_view_status(app->move_tree));
    if (t && tooltip_field("tree_status")) CHECK(util_startswith(tooltip_text(t), tooltip_field("tree_status")));
    app_test_shared_end();
}

static void test_the_tree_foot_as_app_py_builds_it(void)
{
    OPEN(app, 0x00);
    CHECK(app->sp_hit_row != NULL && app->btn_discard_action != NULL);
    if (!app->sp_hit_row || !app->btn_discard_action || !app->move_tree) {
        app_test_shared_end();
        return;
    }
    char *foot = util_xstrdup(R("winfo", "parent", app->sp_hit_row));
    CHECK_STR_EQ(R("winfo", "parent", foot), app->pane_tree);
    CHECK_PACK(foot, "-side", "bottom");
    CHECK_PACK(foot, "-fill", "x");
    CHECK_PACK(foot, "-padx", "0 3");
    CHECK_PACK(foot, "-pady", "4 0");
    StrList packed = (TKC(tk, "pack", "slaves", app->pane_tree), tkc_result_list(tk));
    CHECK_INT_EQ(packed.n, 2); /* the foot is packed before the tree */
    if (packed.n == 2) {
        CHECK_STR_EQ(packed.v[0], foot);
        CHECK_STR_EQ(packed.v[1], move_tree_view_path(app->move_tree));
    }
    strlist_free(&packed);
    CHECK_STR_EQ(R("grid", "columnconfigure", foot, "1", "-weight"), "1");

    char *w = grid_at(tk, foot, "0", "0");
    CHECK_STR_EQ(R(w, "cget", "-text"), "Version:");
    free(w);
    char *ver = grid_at(tk, foot, "0", "1");
    CHECK_STR_EQ(R(ver, "cget", "-textvariable"), app->var_version);
    CHECK_STR_EQ(R(ver, "cget", "-style"), "Info.TLabel");
    CHECK_STR_EQ(R(ver, "cget", "-wraplength"), "220");
    CHECK_STR_EQ(R(ver, "cget", "-justify"), "left");
    CHECK_GRID(ver, "-columnspan", "2");
    CHECK_GRID(ver, "-sticky", "ew");
    CHECK_GRID(ver, "-padx", "4 0");
    TKC(tk, "event", "generate", ver, "<Configure>", "-width", "300");
    CHECK_STR_EQ(R(ver, "cget", "-wraplength"), "296");
    TKC(tk, "event", "generate", ver, "<Configure>", "-width", "50");
    CHECK_STR_EQ(R(ver, "cget", "-wraplength"), "80");
    TKC(tk, "event", "generate", ver, "<Configure>", "-width", "224"); /* back to the 220 it was built with */
    CHECK_STR_EQ(R(ver, "cget", "-wraplength"), "220");
    const ToolTip *t = tooltip_of(app->tips, ver);
    CHECK(t != NULL);
    if (t && tooltip_field("version")) CHECK(util_startswith(tooltip_text(t), tooltip_field("version")));
    free(ver);

    w = grid_at(tk, foot, "1", "0");
    CHECK_STR_EQ(R(w, "cget", "-text"), "Hit row:");
    free(w);
    const char *sp = app->sp_hit_row;
    CHECK_STR_EQ(R("winfo", "class", sp), "TSpinbox");
    CHECK(num(R(sp, "cget", "-from")) == 0.0);
    CHECK(app->char_data != NULL);
    if (app->char_data) CHECK(num(R(sp, "cget", "-to")) == (double)app->char_data->hit_data.n - 1.0);
    CHECK_STR_EQ(R(sp, "cget", "-width"), "5");
    CHECK_STR_EQ(R(sp, "cget", "-textvariable"), app->var_hit_row);
    CHECK(strlen(R(sp, "cget", "-command")) > 0);
    CHECK_GRID(sp, "-row", "1");
    CHECK_GRID(sp, "-column", "1");
    CHECK_GRID(sp, "-sticky", "w");
    t = tooltip_of(app->tips, sp);
    CHECK(t != NULL);
    if (t && tooltip_field("atck")) CHECK(util_startswith(tooltip_text(t), tooltip_field("atck")));

    char *hit = grid_at(tk, foot, "2", "0");
    CHECK_STR_EQ(R(hit, "cget", "-textvariable"), app->var_atck);
    CHECK_GRID(hit, "-columnspan", "3");
    CHECK(tooltip_of(app->tips, hit) != NULL);
    free(hit);

    char *chk = grid_at(tk, foot, "3", "0");
    CHECK_STR_EQ(R(chk, "cget", "-text"), "Sync Action <-> Hit Data");
    CHECK_STR_EQ(R(chk, "cget", "-variable"), app->var_sync_action_hit);
    CHECK(tooltip_of(app->tips, chk) != NULL);
    bool was = tkc_var_get_bool(tk, app->var_sync_action_hit);
    TKC(tk, chk, "invoke");
    CHECK(tkc_var_get_bool(tk, app->var_sync_action_hit) != was);
    TKC(tk, chk, "invoke");
    CHECK(tkc_var_get_bool(tk, app->var_sync_action_hit) == was);
    free(chk);

    char *btns = grid_at(tk, foot, "4", "0");
    StrList b = (TKC(tk, "pack", "slaves", btns), tkc_result_list(tk));
    CHECK_INT_EQ(b.n, 2);
    if (b.n == 2) {
        CHECK_STR_EQ(b.v[0], app->btn_discard_action);
        CHECK_STR_EQ(R(b.v[0], "cget", "-text"), "Discard Action");
        CHECK_STR_EQ(R(b.v[1], "cget", "-text"), "+ New Attack");
        CHECK(tooltip_of(app->tips, b.v[0]) != NULL);
    }
    strlist_free(&b);
    free(btns);
    free(foot);
    app_test_shared_end();
}

/* ---- the sashes ---- */

/* The three tests that start from a window just opened and need no other, on one private editor, in this order. They
 * wait for the sashes to be placed on the condition, not for a fixed time. */
static void test_the_sashes_are_placed_once_the_window_has_a_size(App *app)
{
    Tkc *tk = app->tk;
    CHECK(app->sash_after != NULL); /* _place_sashes in 80 ms */
    CHECK_INT_EQ(app->sash_tries, 0);
    CHECK(wait_sashes_placed(app));
    CHECK_INT_EQ(app->sash_tries, 0);
    int64_t w = 0, h = 0;
    CHECK(tkc_result_int((TKC(tk, "winfo", "width", app->move_top), tk), &w) && w >= 500);
    CHECK(tkc_result_int((TKC(tk, "winfo", "height", app->move_vp), tk), &h) && h >= 300);
    char want[32];
    CHECK_STR_EQ(R(app->move_top, "sashpos", "0"), "300");
    snprintf(want, sizeof want, "%lld", (long long)(w - 560 > 700 ? w - 560 : 700));
    CHECK_STR_EQ(R(app->move_top, "sashpos", "1"), want);
    snprintf(want, sizeof want, "%lld", (long long)(h - 300 > 300 ? h - 300 : 300));
    CHECK_STR_EQ(R(app->move_vp, "sashpos", "0"), want);
}

static void test_saved_sashes_are_applied_and_read_back(App *app)
{
    Tkc *tk = app->tk;
    smap_free(&app->saved_sashes);
    smap_init(&app->saved_sashes);
    CHECK(!app_apply_saved_sashes(app)); /* none saved */
    CHECK(wait_sashes_placed(app)); /* laid out, the first sashes placed */
    smap_set(&app->saved_sashes, "tree", smap_val_i(450));
    smap_set(&app->saved_sashes, "inspector", smap_val_i(800));
    smap_set(&app->saved_sashes, "dock", smap_val_i(400));
    CHECK(app_apply_saved_sashes(app));
    TKC(tk, "update", "idletasks");
    PyJson *got = pyjson_new_object();
    app_read_sashes(app, got);
    PyJson *want = pyjson_new_object();
    pyjson_obj_set(want, "tree", pyjson_new_int(450));
    pyjson_obj_set(want, "inspector", pyjson_new_int(800));
    pyjson_obj_set(want, "dock", pyjson_new_int(400));
    CHECK(pyjson_equal(got, want));
    pyjson_free(got);
    pyjson_free(want);
    PyJson *snap = app_state_snapshot(app);
    const PyJson *sh = pyjson_obj_get(snap, "sashes");
    CHECK(sh && pyjson_obj_len(sh) == 3);
    pyjson_free(snap);
}

/* RememberedStateTests: the tree's search box is remembered (app_restore_state sets the window, the sashes and the
 * tabs back, so it has a window of its own) */
static void test_the_tree_search_is_remembered(App *app)
{
    Tkc *tk = app->tk;
    if (!app->move_tree) {
        CHECK(0);
        return;
    }
    move_tree_view_set_search(app->move_tree, "jump");
    PyJson *snap = app_state_snapshot(app);
    const PyJson *ts = pyjson_obj_get(snap, "tree_search");
    CHECK(ts && pyjson_type(ts) == PYJSON_STRING && !strcmp(pyjson_get_str(ts), "jump"));
    move_tree_view_set_search(app->move_tree, "");
    PyJson *clean = session_clean_state(snap);
    pyjson_free(app_restore_state(app, clean));
    CHECK_STR_EQ(tkc_var_get(tk, move_tree_view_var_search(app->move_tree)), "jump");
    pyjson_free(clean);
    pyjson_free(snap);
    move_tree_view_set_search(app->move_tree, "");
    snap = app_state_snapshot(app);
    ts = pyjson_obj_get(snap, "tree_search");
    CHECK(!ts || (pyjson_type(ts) == PYJSON_STRING && !*pyjson_get_str(ts)));
    pyjson_free(snap);
}

static void test_a_window_just_opened_and_the_state_it_remembers(void)
{
    OPEN_PRIVATE(app, errs);
    test_the_sashes_are_placed_once_the_window_has_a_size(app);
    test_saved_sashes_are_applied_and_read_back(app);
    test_the_tree_search_is_remembered(app);
    app_test_close(app, &errs);
}

/* about app_free: a private editor */
static void test_a_pending_place_is_cancelled_by_app_free(void)
{
    OPEN_PRIVATE(app, errs);
    CHECK(app->sash_after != NULL);
    app_test_close(app, &errs); /* app_free cancels the pending one: nothing runs on the freed App */
}

static void test_the_saved_sashes_are_placed_once_the_window_has_a_size(void)
{
    OPEN_PRIVATE(app, errs); /* the saved sashes are read by the first place, still to run */
    /* Leave room for the loaded Hit row label so Tk can keep the requested positions after relayout. */
    smap_set(&app->saved_sashes, "tree", smap_val_i(450));
    smap_set(&app->saved_sashes, "inspector", smap_val_i(800));
    smap_set(&app->saved_sashes, "dock", smap_val_i(400));
    CHECK(wait_sashes_placed(app));
    CHECK_INT_EQ(app->sash_tries, 0);
    CHECK_STR_EQ(R(app->move_top, "sashpos", "0"), "450");
    CHECK_STR_EQ(R(app->move_top, "sashpos", "1"), "800");
    CHECK_STR_EQ(R(app->move_vp, "sashpos", "0"), "400");
    app_test_close(app, &errs);
}

/* destroys widgets: a private editor */
static void test_destroying_the_workspace_cancels_the_sashes_and_drops_the_tree(void)
{
    OPEN_PRIVATE(app, errs);
    CHECK(app->sash_after != NULL);
    TKC(tk, "destroy", app->move_vp);
    CHECK(app->sash_after == NULL);
    CHECK(app->move_tree == NULL);
    pump_ms(tk, 200); /* nothing left to run: this wait is real time on purpose */
    app_sync_tree_highlight(app); /* no tree: nothing */
    app_test_close(app, &errs);
}

/* ---- the tree ---- */

static void test_the_tree_shows_the_loaded_character(void)
{
    OPEN(app, 0x00);
    CharSourceData *keep = app->char_data;
    app->char_data = NULL; /* no character: no tree */
    app_populate_move_tree(app);
    CHECK(app->sg_tree == NULL);
    CHECK(app->move_tree && move_tree_view_tree(app->move_tree) == NULL);
    app->char_data = keep;
    app_populate_move_tree(app);
    CHECK(app->sg_tree != NULL);
    if (!app->sg_tree || !app->move_tree) {
        app_test_shared_end();
        return;
    }
    CHECK(move_tree_view_tree(app->move_tree) == app->sg_tree);
    CHECK(count_rows(app, "entry") > 0);
    CHECK(count_rows(app, "item") > 0);
    CHECK(smap_len(&app->em_by_key) > 0 && smap_len(&app->em_by_key) <= app->editor_moves.n);
    CHECK(smap_len(&app->cat_by_key) > 0 && smap_len(&app->cat_by_key) <= app->char_catalog->moves.n);
    app_populate_move_tree(app); /* again: the old tree is freed, the view shows the new one */
    CHECK(move_tree_view_tree(app->move_tree) == app->sg_tree);
    app_test_shared_end();
}

static void test_go_to_and_tree_search_survive_repopulation(void)
{
    OPEN(app, 0x00);
    app_populate_move_tree(app);
    CHECK(app->move_tree && app->sg_tree);
    if (!app->move_tree || !app->sg_tree) {
        app_test_shared_end();
        return;
    }

    key_goto(app);
    CHECK(app->goto_win != NULL);
    if (app->goto_win) {
        const char *query = "standing";
        tkc_var_set(tk, app->goto_var, query);
        CHECK(app->goto_rows.n > 0);
        CHECK(app_test_load_char(app, 0x01)); /* the next get loads Ryu again */
        app_populate_move_tree(app);
        CHECK(app->goto_win != NULL);
        if (app->goto_win) CHECK_STR_EQ(tkc_var_get(tk, app->goto_var), query);
        MtvMatches fresh = key_goto_results(app, query);
        CHECK(fresh.n > 0);
        CHECK_INT_EQ(app->goto_rows.n, fresh.n);
        bool rows_are_current = app->goto_rows.n == fresh.n;
        for (size_t i = 0; i < app->goto_rows.n && i < fresh.n; i++) {
            rows_are_current &= app->goto_rows.v[i].entry == fresh.v[i].entry &&
                                app->goto_rows.v[i].item == fresh.v[i].item;
        }
        CHECK(rows_are_current);
        if (rows_are_current && fresh.n > 0) {
            const MtvMatch *first = &fresh.v[0];
            StrBuf want;
            sb_init(&want);
            sb_printf(&want, "Went to %s", first->entry->name);
            if (first->item) sb_printf(&want, " / %s", first->item->name);
            sb_putc(&want, '.');
            key_goto_choose(app, -1);
            CHECK(app->goto_win == NULL);
            CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want.s);
            sb_free(&want);
        }
        mtv_matches_free(&fresh);
        key_goto_close(app);
    }

    size_t all_entries = count_rows(app, "entry");
    render_search(app, "standing");
    StrList rows = move_tree_view_iids(app->move_tree, "entry");
    size_t items = count_rows(app, "item");
    const char *view = move_tree_view_view(app->move_tree);
    StrList labels = {0};
    for (size_t i = 0; i < rows.n; i++) strlist_push(&labels, R(view, "item", rows.v[i], "-text"));
    CHECK(rows.n > 0 && rows.n < all_entries && items > 0);
    app_populate_move_tree(app);
    CHECK_STR_EQ(tkc_var_get(tk, move_tree_view_var_search(app->move_tree)), "standing");
    StrList rebuilt = move_tree_view_iids(app->move_tree, "entry");
    CHECK_INT_EQ(rebuilt.n, labels.n);
    for (size_t i = 0; i < rebuilt.n && i < labels.n; i++) {
        CHECK_STR_EQ(R(view, "item", rebuilt.v[i], "-text"), labels.v[i]);
    }
    CHECK_INT_EQ(count_rows(app, "item"), items);
    strlist_free(&rebuilt);
    strlist_free(&labels);
    strlist_free(&rows);
    render_search(app, ""); /* the search box back to empty */
    app_test_shared_end();
}

static void test_tree_search_narrows(void)
{
    OPEN(app, 0x00);
    app_populate_move_tree(app);
    if (!app->move_tree) {
        CHECK(0);
        app_test_shared_end();
        return;
    }
    size_t before = count_rows(app, "entry");
    CHECK(before > 0);
    render_search(app, "zzzz-no-such-move");
    CHECK(count_rows(app, "entry") < before);
    render_search(app, "");
    CHECK_INT_EQ(count_rows(app, "entry"), before);
    app_test_shared_end();
}

static void test_search_matches_version_and_hit_rows(void)
{
    OPEN(app, 0x00);
    app_populate_move_tree(app);
    if (!app->move_tree) {
        CHECK(0);
        app_test_shared_end();
        return;
    }
    render_search(app, "version HP");
    CHECK(has_kind(app, "ver"));
    render_search(app, "hit row");
    CHECK(has_kind(app, "hit"));
    render_search(app, "");
    app_test_shared_end();
}

static void test_picking_a_tree_item_selects_that_state(void)
{
    OPEN(app, 0x00);
    app_populate_move_tree(app);
    Rows anims = app->move_tree ? tree_items(app, "anim") : (Rows){0};
    CHECK(anims.n > 0); /* the tree has an animation item */
    if (anims.n) {
        int64_t ref[2] = {anims.v[0].ref[0], anims.v[0].ref[1]};
        move_tree_view_pick(app->move_tree, anims.v[0].iid);
        tkc_update(tk);
        CHECK(app->current_action != NULL);
        if (app->current_action) {
            CHECK_INT_EQ(app->current_action->group, ref[0]);
            CHECK_INT_EQ(app->current_action->anim_idx, ref[1]);
        }
    }
    rows_free(&anims);
    app_test_shared_end();
}

static void test_a_move_with_versions_has_version_rows_that_select_them(void)
{
    OPEN(app, 0x00);
    app_populate_move_tree(app);
    Rows all = app->move_tree ? tree_items(app, "ver") : (Rows){0};
    Rows vers = {0};
    for (size_t i = 0; i < all.n; i++) {
        if (!util_startswith(all.v[i].entry_key, "sp_hadou@")) continue;
        Row r = {util_xstrdup(all.v[i].iid), util_xstrdup(all.v[i].entry_key), util_xstrdup(all.v[i].item_key),
                 all.v[i].kind, {all.v[i].ref[0], all.v[i].ref[1]}};
        VEC_PUSH(&vers, r);
    }
    rows_free(&all);
    CHECK_INT_EQ(vers.n, 2);
    if (vers.n == 2) {
        CHECK_STR_EQ(vers.v[0].item_key, "LP");
        CHECK_STR_EQ(vers.v[1].item_key, "HP");
        move_tree_view_pick(app->move_tree, vers.v[1].iid);
        tkc_update(tk);
        CHECK(app->current_move != NULL);
        if (app->current_move) CHECK_STR_EQ(app->current_move->key, "sp_hadou");
        CHECK_STR_EQ(app->current_version_key, "HP");
        CHECK(strstr(tkc_var_get(tk, app->var_version), "Heavy Punch") != NULL);
        if (app->move_tree) {
            Rows again = tree_items(app, "ver"); /* a pick may render the tree again: its iids are read anew */
            for (size_t i = 0; i < again.n; i++) {
                if (!util_startswith(again.v[i].entry_key, "sp_hadou@") || strcmp(again.v[i].item_key, "LP")) continue;
                move_tree_view_pick(app->move_tree, again.v[i].iid);
                break;
            }
            rows_free(&again);
            tkc_update(tk);
        }
        CHECK_STR_EQ(app->current_version_key, "LP");
    }
    rows_free(&vers);
    app_test_shared_end();
}

static void test_a_hit_row_of_the_tree_selects_that_row(void)
{
    OPEN(app, 0x00);
    app_populate_move_tree(app);
    Rows hits = app->move_tree ? tree_items(app, "hit") : (Rows){0};
    CHECK(hits.n > 0);
    const Row *h = NULL;
    for (size_t i = 0; i < hits.n && !h; i++)
        if (hits.v[i].ref[0] != app->current_atck_no) h = &hits.v[i];
    CHECK(h != NULL);
    if (h) {
        int64_t row = h->ref[0];
        move_tree_view_pick(app->move_tree, h->iid);
        tkc_update(tk);
        CHECK_INT_EQ(app->current_atck_no, row);
        char want[32];
        snprintf(want, sizeof want, "%lld", (long long)row);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_hit_row), want);
    }
    rows_free(&hits);
    app_test_shared_end();
}

static void test_the_hit_row_box_reaches_a_row_the_tree_does_not_list(void)
{
    OPEN(app, 0x00);
    app_populate_move_tree(app);
    int64_t last = (int64_t)app->char_data->hit_data.n - 1;
    Rows hits = app->move_tree ? tree_items(app, "hit") : (Rows){0};
    int64_t target = -1;
    for (int64_t n = last; n >= 0 && target < 0; n--) {
        bool listed = false;
        for (size_t i = 0; i < hits.n && !listed; i++) listed = hits.v[i].ref[0] == n;
        if (!listed) target = n;
    }
    rows_free(&hits);
    if (target < 0) target = last;
    char s[32];
    snprintf(s, sizeof s, "%lld", (long long)target);
    tkc_var_set(tk, app->var_hit_row, s);
    app_on_hit_row_spin(app);
    CHECK_INT_EQ(app->current_atck_no, target);
    char out[32];
    snprintf(out, sizeof out, "%lld", (long long)(last + 50));
    tkc_var_set(tk, app->var_hit_row, out); /* out of range: refused, the box goes back */
    app_on_hit_row_spin(app);
    CHECK_INT_EQ(app->current_atck_no, target);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hit_row), s);
    app_test_shared_end();
}

/* _sync_tree_highlight: the action's row under the entry the last pick named, and the name is used once */
static void test_the_selected_action_is_highlighted_under_the_picked_entry(void)
{
    OPEN(app, 0x00);
    app_populate_move_tree(app);
    Rows anims = app->move_tree ? tree_items(app, "anim") : (Rows){0};
    const ActionEntry *act = NULL;
    const Row *row = NULL;
    for (size_t i = anims.n; i-- > 0 && !act;) { /* the last listed state that is an action */
        for (size_t a = 0; a < app->char_data->actions.n && !act; a++) {
            const ActionEntry *e = &app->char_data->actions.v[a];
            if (e->group == anims.v[i].ref[0] && e->anim_idx == anims.v[i].ref[1]) {
                act = e;
                row = &anims.v[i];
            }
        }
    }
    CHECK(act != NULL);
    if (act) {
        app->current_action = act;
        free(app->tree_prefer);
        app->tree_prefer = util_xstrdup(row->entry_key);
        app_sync_tree_highlight(app);
        CHECK(app->tree_prefer == NULL);
        SgEntry want = {0};
        want.key = row->entry_key;
        const char *iid = move_tree_view_find(app->move_tree, NULL, "anim", row->ref, &want);
        CHECK(iid != NULL);
        StrList sel = (TKC(tk, move_tree_view_view(app->move_tree), "selection"), tkc_result_list(tk));
        CHECK_INT_EQ(sel.n, 1);
        if (sel.n == 1 && iid) CHECK_STR_EQ(sel.v[0], iid);
        strlist_free(&sel);
        app_sync_tree_highlight(app); /* no name: the current move's (none here), or the first row of the state */
        CHECK(app->tree_prefer == NULL);
    }
    rows_free(&anims);
    app_test_shared_end();
}

/* ---- a move is one move in the tree: its animation sequences are parts of its strip, not rows ---- */

/* The iid of the selected row, malloc'ed; NULL for none. */
static char *selected_iid(App *app)
{
    TKC(app->tk, move_tree_view_view(app->move_tree), "selection");
    StrList sel = tkc_result_list(app->tk);
    char *out = sel.n ? util_xstrdup(sel.v[0]) : NULL;
    strlist_free(&sel);
    return out;
}

static bool selected_is(App *app, const char *iid)
{
    char *sel = selected_iid(app);
    bool same = sel && iid && !strcmp(sel, iid);
    free(sel);
    return same;
}

/* The move entry that holds a state named `raw` (a sequence), with that item; NULL for none. */
static const SgEntry *move_entry_with_sequence(App *app, const char *raw, const SgItem **item)
{
    MtvMatches m = mtv_match_list(app->sg_tree, raw, MTV_MATCH_LIMIT);
    const SgEntry *found = NULL;
    for (size_t i = 0; i < m.n && !found; i++) {
        if (!m.v[i].item || !state_groups_item_in_strip(m.v[i].entry, m.v[i].item)) continue;
        if (!m.v[i].item->raw || !strstr(m.v[i].item->raw, raw)) continue;
        found = m.v[i].entry;
        *item = m.v[i].item;
    }
    mtv_matches_free(&m);
    return found;
}

/* Strider's Slide (pl05_crouch_k_03, then pl05_crouch_k_04): its child rows are its strip states, in the strip's order, then hit
 * rows; a search for the second sequence shows the move with that state's row, and going to that sequence opens the move's strip on
 * that state's first frame with the highlight on the state's row. */
static void test_a_move_lists_its_states_as_child_rows(void)
{
    OPEN(app, 0x05);
    app_populate_move_tree(app);
    const SgItem *state = NULL;
    const SgEntry *slide = app->move_tree ? move_entry_with_sequence(app, "pl05_crouch_k_04", &state) : NULL;
    CHECK(slide != NULL);
    if (!slide) {
        app_test_shared_end();
        return;
    }
    CHECK(strstr(slide->name, "Slide") != NULL);
    MoveTreeView *mt = app->move_tree;
    const char *eid = move_tree_view_find(mt, slide->key, NULL, NULL, NULL);
    CHECK(eid != NULL);
    char *iid = eid ? util_xstrdup(eid) : NULL;
    if (iid) {
        TKC(tk, move_tree_view_view(mt), "children", iid);
        StrList kids = tkc_result_list(tk);
        SgItemPtrs strip = state_groups_strip_items(slide, 0);
        CHECK(strip.n >= 2);
        CHECK(kids.n >= strip.n);
        for (size_t i = 0; i < kids.n; i++) {
            const SgItem *it = NULL;
            CHECK(move_tree_view_row(mt, kids.v[i], NULL, &it) && it != NULL);
            if (i < strip.n) CHECK(it == strip.v[i]); /* the states first, in the strip's order */
            else if (it) CHECK(!state_groups_item_in_strip(slide, it));
        }
        VEC_FREE(&strip);
        strlist_free(&kids);
    }
    const char *sid = move_tree_view_find(mt, NULL, "anim", state->ref, slide);
    const SgEntry *se = NULL;
    CHECK(sid != NULL && move_tree_view_row(mt, sid, &se, NULL) && se == slide);

    /* a search for the sequence shows the move with that state's row */
    render_search(app, "pl05_crouch_k_04");
    CHECK(move_tree_view_find(mt, slide->key, NULL, NULL, NULL) != NULL);
    CHECK(move_tree_view_find_state(mt, slide, 0, state->ref) != NULL);
    render_search(app, "");
    mt = app->move_tree;

    /* goto of the state: its row is selected, the strip is Slide's, the cursor is on that state's first frame */
    CHECK(move_tree_view_goto(mt, slide, state));
    tkc_update(tk);
    sid = move_tree_view_find_state(mt, slide, 0, state->ref);
    CHECK(sid != NULL && selected_is(app, sid));
    CHECK(app->current_action != NULL);
    if (app->current_action) {
        CHECK_INT_EQ(app->current_action->group, state->ref[0]);
        CHECK_INT_EQ(app->current_action->anim_idx, state->ref[1]);
    }
    CHECK(app->strip_states.n >= 2);
    CHECK(app->current_frame_idx > 0);
    CHECK_INT_EQ(app->current_frame_idx, app_current_state_first_frame(app));
    CHECK(app->current_seq == NULL || strstr(app->current_seq->name, "crouch_k_04") != NULL);

    /* the strip cursor into another state moves the highlight to that state's row */
    SgItemPtrs strip = state_groups_strip_items(slide, 0);
    if (strip.n >= 2) {
        app_first_frame(app); /* the cursor crosses into the strip's first state */
        const char *first = move_tree_view_find_state(app->move_tree, slide, 0, strip.v[0]->ref);
        CHECK(first != NULL && selected_is(app, first));
        CHECK_INT_EQ(app->current_action->group, strip.v[0]->ref[0]);
    }
    VEC_FREE(&strip);

    /* the same with the search open: the box is cleared as goto does for any row not shown, then the row is found */
    render_search(app, "pl05_crouch_k_04");
    CHECK(move_tree_view_goto(app->move_tree, slide, state));
    CHECK_INT_EQ(app->current_frame_idx, app_current_state_first_frame(app));
    render_search(app, "");
    free(iid);
    app_test_shared_end();
}

/* Ame no Murakumo keeps its version rows. A pick of one opens that version's strip and the highlight stays on that version row;
 * a move without versions highlights its entry row. */
static void test_a_move_with_versions_highlights_its_version_row(void)
{
    OPEN(app, 0x05);
    app_populate_move_tree(app);
    MoveTreeView *mt = app->move_tree;
    const SgEntry *ame = NULL;
    for (size_t f = 0; mt && app->sg_tree && f < app->sg_tree->folders.n && !ame; f++)
        for (size_t i = 0; i < app->sg_tree->folders.v[f]->entries.n && !ame; i++) {
            const SgEntry *e = app->sg_tree->folders.v[f]->entries.v[i];
            size_t vers = 0;
            for (size_t k = 0; k < e->items.n; k++) vers += !strcmp(e->items.v[k]->kind, "ver");
            if (!strcmp(e->kind, "move") && util_startswith(e->key, "sp_murakumo") && vers >= 2) ame = e;
        }
    CHECK(ame != NULL);
    if (ame) {
        for (size_t k = 0; k < ame->items.n; k++) {
            const SgItem *it = ame->items.v[k];
            if (strcmp(it->kind, "ver")) continue;
            const char *vid = move_tree_view_find_version(mt, ame, it->key);
            CHECK(vid != NULL);
            if (!vid) continue;
            move_tree_view_pick(mt, vid);
            tkc_update(tk);
            CHECK_STR_EQ(app->current_version_key, it->key);
            CHECK(app->strip_states.n >= 2);
            vid = move_tree_view_find_version(app->move_tree, ame, it->key); /* a pick may render the tree again */
            CHECK(vid != NULL && selected_is(app, vid));
        }
        /* a pick of a state of the strip highlights that state's row under the move, not the version row */
        const SgItem *state = NULL;
        for (size_t k = 0; k < ame->items.n && !state; k++)
            if (state_groups_item_in_strip(ame, ame->items.v[k])) state = ame->items.v[k];
        CHECK(state != NULL);
        if (state) {
            CHECK(move_tree_view_goto(app->move_tree, ame, state));
            tkc_update(tk);
            const char *sid = move_tree_view_find_state(app->move_tree, ame, 0, state->ref);
            CHECK(sid != NULL && selected_is(app, sid));
        }
    }

    /* a move with no versions: its entry row */
    const SgItem *hidden = NULL;
    const SgEntry *slide = move_entry_with_sequence(app, "pl05_crouch_k_04", &hidden);
    CHECK(slide != NULL);
    if (slide) {
        const char *eid = move_tree_view_find(app->move_tree, slide->key, NULL, NULL, NULL);
        CHECK(eid != NULL);
        move_tree_view_pick(app->move_tree, eid);
        tkc_update(tk);
        eid = move_tree_view_find(app->move_tree, slide->key, NULL, NULL, NULL);
        CHECK(eid != NULL && selected_is(app, eid));
    }
    app_test_shared_end();
}

/* A "rest" or group entry keeps every row: the highlight of one of its states is its anim row. And a sequence that a move's strip
 * holds and a group entry lists too is highlighted under the move when the move is the current entry. */
static void test_a_group_entry_keeps_its_anim_rows_and_the_highlight_is_one_of_them(void)
{
    OPEN(app, 0x05);
    app_populate_move_tree(app);
    MoveTreeView *mt = app->move_tree;
    Rows anims = mt ? tree_items(app, "anim") : (Rows){0};
    const Row *row = NULL;
    const SgEntry *rest = NULL;
    const SgItem *rest_item = NULL;
    for (size_t i = 0; i < anims.n && !row; i++) {
        const SgEntry *e = NULL;
        const SgItem *it = NULL;
        move_tree_view_row(mt, anims.v[i].iid, &e, &it);
        if (e && !strcmp(e->kind, "rest") && !it->effect) {
            row = &anims.v[i];
            rest = e;
            rest_item = it;
        }
    }
    CHECK(row != NULL);
    if (row) {
        char *iid = util_xstrdup(row->iid);
        move_tree_view_pick(mt, iid);
        tkc_update(tk);
        CHECK(app->current_action != NULL);
        CHECK(selected_is(app, move_tree_view_find(app->move_tree, NULL, "anim", rest_item->ref, rest)));
        free(iid);
    }
    /* every anim item of a "rest" entry has its row */
    size_t listed = 0, items = 0;
    for (size_t f = 0; app->sg_tree && f < app->sg_tree->folders.n; f++)
        for (size_t i = 0; i < app->sg_tree->folders.v[f]->entries.n; i++) {
            const SgEntry *e = app->sg_tree->folders.v[f]->entries.v[i];
            if (strcmp(e->kind, "rest")) continue;
            for (size_t k = 0; k < e->items.n; k++) {
                if (strcmp(e->items.v[k]->kind, "anim")) continue;
                items++;
                listed += move_tree_view_find(mt, NULL, "anim", e->items.v[k]->ref, e) != NULL;
            }
        }
    CHECK(items > 0);
    CHECK_INT_EQ(listed, items);

    rows_free(&anims);
    app_test_shared_end();
}

/* A move entry with a shared item in its strip carries the shared mark and tag on its own row. */
static void test_a_move_entry_with_a_shared_state_takes_the_shared_mark(void)
{
    OPEN(app, 0x05);
    app_populate_move_tree(app);
    MoveTreeView *mt = app->move_tree;
    size_t marked = 0, with_shared = 0;
    for (size_t f = 0; mt && app->sg_tree && f < app->sg_tree->folders.n; f++)
        for (size_t i = 0; i < app->sg_tree->folders.v[f]->entries.n; i++) {
            const SgEntry *e = app->sg_tree->folders.v[f]->entries.v[i];
            bool shared = false;
            for (size_t k = 0; k < e->items.n; k++)
                shared = shared || (state_groups_item_in_strip(e, e->items.v[k]) && e->items.v[k]->shared);
            const char *eid = move_tree_view_find(mt, e->key, NULL, NULL, NULL);
            if (!eid) continue;
            TKC(tk, move_tree_view_view(mt), "item", eid, "-text");
            bool mark = util_startswith(tkc_result(tk), MTV_SHARED_MARK);
            TKC(tk, move_tree_view_view(mt), "item", eid, "-tags");
            bool tag = strstr(tkc_result(tk), "shared") != NULL;
            CHECK(mark == shared && tag == shared);
            with_shared += shared;
            marked += mark;
        }
    CHECK(with_shared > 0);
    CHECK_INT_EQ(marked, with_shared);
    app_test_shared_end();
}

/* A state that the strip of a move holds and a group entry lists too: with the move the current entry its row is highlighted, not
 * the group entry's anim row. Looked for on a few characters (the overlap is not on every one). */
static bool strip_state_in_a_group_entry(App *app, const SgEntry **mv, const SgItem **item)
{
    MoveTreeView *mt = app->move_tree;
    for (size_t f = 0; mt && app->sg_tree && f < app->sg_tree->folders.n; f++)
        for (size_t i = 0; i < app->sg_tree->folders.v[f]->entries.n; i++) {
            const SgEntry *e = app->sg_tree->folders.v[f]->entries.v[i];
            for (size_t k = 0; k < e->items.n; k++) {
                const SgItem *it = e->items.v[k];
                if (!state_groups_item_in_strip(e, it)) continue;
                const char *other = move_tree_view_find(mt, NULL, "anim", it->ref, NULL);
                const SgEntry *oe = NULL;
                if (other && move_tree_view_row(mt, other, &oe, NULL) && oe != e && strcmp(oe->kind, "move")) {
                    *mv = e;
                    *item = it;
                    return true;
                }
            }
        }
    return false;
}

static void test_a_state_in_a_strip_and_a_group_entry_is_highlighted_under_the_move(void)
{
    static const int ids[] = {0x00, 0x01, 0x05, 0x0c, 0x1e};
    bool done = false;
    for (size_t n = 0; n < sizeof ids / sizeof ids[0] && !done; n++) {
        OPEN(app, ids[n]);
        app_populate_move_tree(app);
        const SgEntry *mv = NULL;
        const SgItem *item = NULL;
        if (strip_state_in_a_group_entry(app, &mv, &item)) {
            done = true;
            CHECK(move_tree_view_goto(app->move_tree, mv, item));
            tkc_update(tk);
            const SgEntry *sel = NULL;
            const SgItem *sel_item = NULL;
            char *sid = selected_iid(app);
            CHECK(sid != NULL && move_tree_view_row(app->move_tree, sid, &sel, &sel_item) && sel == mv);
            CHECK(sel_item == item); /* the state's row under the move */
            free(sid);
        }
        app_test_shared_end();
    }
    CHECK(done);
}


/* The first move entry of the tree whose name starts with `name` and goes on with nothing or " [". */
static const SgEntry *move_entry_named(const SgTree *t, const char *name)
{
    size_t n = strlen(name);
    for (size_t f = 0; t && f < t->folders.n; f++)
        for (size_t i = 0; i < t->folders.v[f]->entries.n; i++) {
            const SgEntry *e = t->folders.v[f]->entries.v[i];
            if (!strcmp(e->kind, "move") && !strncmp(e->name, name, n) && (!e->name[n] || !strncmp(e->name + n, " [", 2)))
                return e;
        }
    return NULL;
}

static const SgItem *anim_of(const SgEntry *e, int64_t group, int64_t anim)
{
    for (size_t i = 0; e && i < e->items.n; i++)
        if (!strcmp(e->items.v[i]->kind, "anim") && e->items.v[i]->ref[0] == group && e->items.v[i]->ref[1] == anim) return e->items.v[i];
    return NULL;
}

/* The attack box (HitBox ID) of the frame the editor shows, -1 for none. */
static int64_t shown_attack_box(App *app)
{
    CGFrame *fr = app_current_frame(app);
    FrameBox *fb = fr ? app_get_frame_box(app, fr->box) : NULL;
    HitBox *hb = NULL;
    return fb ? app_resolve_box_for_slot(app, fb, "atck_box", &hb) : -1;
}

/* Shinkuu Hadouken's beam (shl00_01.c:175 `pl_char_set( ew, 25, no )`) picks its state with a computed number, and no
 * other code of Ryu plays group 25: the move's entry lists every state of group 25 as an fx row, with the routine that
 * sets them, and the Unlinked folder has no group 25. A pick of one of these rows shows that state's frames. */
static void test_a_shot_s_computed_group_is_listed_under_its_move(void)
{
    OPEN(app, 0x00);
    app_populate_move_tree(app);
    const SgTree *t = app->sg_tree;
    const SgEntry *shinkuu = move_entry_named(t, "Shinkuu Hadouken"), *hadouken = move_entry_named(t, "Hadouken");
    CHECK(shinkuu != NULL && hadouken != NULL);
    if (!shinkuu || !hadouken || !app->move_tree) {
        app_test_shared_end();
        return;
    }
    size_t n25 = 0, n_group = 0;
    for (size_t i = 0; i < app->char_data->actions.n; i++) n_group += app->char_data->actions.v[i].group == 25;
    CHECK(n_group > 0);
    for (size_t i = 0; i < shinkuu->items.n; i++) {
        const SgItem *it = shinkuu->items.v[i];
        if (strcmp(it->kind, "anim") || it->ref[0] != 25) continue;
        n25++;
        CHECK(it->effect);
        CHECK_STR_EQ(it->via, "shot");
        CHECK(it->funcs.n == 1 && !strcmp(it->funcs.v[0], "shl00_01_char_set"));
        CHECK_STR_EQ(it->note, "its shot computes the number: any state of group 25");
    }
    CHECK_INT_EQ(n25, n_group); /* every state of group 25, 25:02 too, which the preview never shows */
    CHECK(anim_of(shinkuu, 25, 0) != NULL && anim_of(shinkuu, 25, 2) != NULL);
    /* the fx rows of group 25 are in ascending order, after the move's other fx rows and before its hit rows */
    int64_t last = -1;
    bool fx_seen = false, hit_seen = false, order_ok = true;
    for (size_t i = 0; i < shinkuu->items.n; i++) {
        const SgItem *it = shinkuu->items.v[i];
        if (!strcmp(it->kind, "hit")) hit_seen = true;
        else if (!strcmp(it->kind, "anim") && it->ref[0] == 25) {
            order_ok = order_ok && !hit_seen && it->ref[1] > last;
            last = it->ref[1];
            fx_seen = true;
        } else if (!strcmp(it->kind, "anim") && it->effect) order_ok = order_ok && !fx_seen;
    }
    CHECK(order_ok);
    const SgFolder *unl = state_groups_tree_folder(t, "Unlinked");
    for (size_t i = 0; unl && i < unl->entries.n; i++) CHECK(strcmp(unl->entries.v[i]->key, "unlinked:25") != 0);
    /* Hadouken is as before: its one fx row, 21:13 from the walk (shl00_00_hit); its shot sets its states with numbers,
     * so its entry gets no "shot" row */
    size_t hadouken_fx = 0;
    for (size_t i = 0; i < hadouken->items.n; i++) {
        const SgItem *it = hadouken->items.v[i];
        CHECK(strcmp(it->via, "shot") != 0);
        if (!strcmp(it->kind, "anim") && it->effect) {
            hadouken_fx++;
            CHECK(it->ref[0] == 21 && it->ref[1] == 13);
            CHECK_STR_EQ(it->via, "walk");
        }
    }
    CHECK_INT_EQ(hadouken_fx, 1);

    /* the row reads "fx  ..." with the note; a pick shows the state's frames and their attack box */
    static const struct {
        int64_t anim, hitbox;
    } picks[] = {{0, 98}, {1, 95}}; /* a head of the beam, a part */
    for (size_t p = 0; p < sizeof picks / sizeof picks[0]; p++) {
        const SgItem *it = anim_of(shinkuu, 25, picks[p].anim);
        if (!it) continue;
        CHECK(move_tree_view_goto(app->move_tree, shinkuu, it));
        tkc_update(tk);
        const SgEntry *se = NULL;
        const SgItem *si = NULL;
        CHECK(move_tree_view_selected(app->move_tree, &se, &si) && se == shinkuu && si == it);
        const char *iid = move_tree_view_find(app->move_tree, shinkuu->key, "anim", it->ref, shinkuu);
        CHECK(iid != NULL);
        if (iid) {
            const char *text = R(move_tree_view_view(app->move_tree), "item", iid, "-text");
            CHECK(strstr(text, "fx  ") != NULL);
            CHECK(strstr(R(move_tree_view_view(app->move_tree), "item", iid, "-values"), "its shot computes the number") != NULL);
        }
        CHECK(app->current_action && app->current_action->group == 25 && app->current_action->anim_idx == picks[p].anim);
        CHECK_INT_EQ(shown_attack_box(app), picks[p].hitbox);
    }
    app_test_shared_end();
}

static void test_commando_commands(void)
{
    OPEN(app, 0x38);
    static const struct { const char *input; int group, anim, hit; } expected[] = {
        {"j.6HP", 11, 6, 0x12}, {"j.6HP", 23, 19, 0x12}, {"j.8HP / j.9HP", 11, 7, 0x13}, {"j.8HP / j.9HP", 23, 20, 0x13},
        {"22+K", 21, 26, 0x44}, {"22+LP", 25, 8, 0x59}, {"22+LP", 25, 9, 0x5a}, {"22+HP", 20, 28, 0x5b}, {"22+LP+HP", 20, 30, 0x5c},
        {"air 22+K", 21, 26, 0x44}, {"air 22+LP", 25, 8, 0x59}, {"air 22+HP", 20, 28, 0x5b}, {"air 22+LP+HP", 20, 30, 0x5c}
    };
    /* what the catalog walk cannot see: the helpers of 236+K, the turned flames of air 214+P, the air kick's own
     * animations and each kick's last hit; and nothing of the ground move in the two air wrappers */
    static const struct { const char *key; const char *kind; int a, b; bool want; } catalog[] = {
        {"sp_strike@", "anim", 21, 18, true}, {"sp_strike@", "anim", 21, 22, true}, {"sp_strike@", "hit", 0x42, 0, true},
        {"sp_strike@", "hit", 0x43, 0, true}, {"sp_strike_air@", "anim", 21, 18, true}, {"sp_strike_air@", "hit", 0x43, 0, true},
        {"sp_jdfire@", "anim", 21, 39, true}, {"sp_jdfire@", "anim", 21, 40, true}, {"sp_jdfire@", "anim", 21, 6, true},
        {"sp_jdfire@", "anim", 21, 0, false}, {"sp_jdfire@", "hit", 48, 0, false}, {"sp_jkick@", "anim", 21, 41, true},
        {"sp_jkick@", "anim", 21, 42, true}, {"sp_jkick@", "anim", 21, 32, false}, {"sp_jkick@", "hit", 0x5d, 0, true},
        {"sp_kick@", "hit", 86, 0, true}
    };
    for (size_t k = 0; k < sizeof catalog / sizeof catalog[0]; k++) {
        bool entry = false, item = false;
        for (size_t f = 0; app->sg_tree && f < app->sg_tree->folders.n; f++)
            for (size_t i = 0; i < app->sg_tree->folders.v[f]->entries.n; i++) {
                const SgEntry *e = app->sg_tree->folders.v[f]->entries.v[i];
                if (strcmp(e->key, catalog[k].key)) continue;
                entry = true;
                for (size_t j = 0; j < e->items.n; j++)
                    if (!strcmp(e->items.v[j]->kind, catalog[k].kind) && e->items.v[j]->ref[0] == catalog[k].a &&
                        e->items.v[j]->ref[1] == catalog[k].b) item = true;
            }
        CHECK(entry);
        CHECK(item == catalog[k].want);
    }
    {   /* the shuriken's wave is in Sho's entry, and Genity's old tell pose is not in his */
        const char *const inputs[] = {"22+LP", "22+HP"};
        const int refs[][2] = {{25, 10}, {20, 29}};
        for (int k = 0; k < 2; k++) {
            bool item = false;
            for (size_t f = 0; app->sg_tree && f < app->sg_tree->folders.n; f++)
                for (size_t i = 0; i < app->sg_tree->folders.v[f]->entries.n; i++) {
                    const SgEntry *e = app->sg_tree->folders.v[f]->entries.v[i];
                    if (strcmp(e->input, inputs[k])) continue;
                    for (size_t j = 0; j < e->items.n; j++)
                        if (!strcmp(e->items.v[j]->kind, "anim") && e->items.v[j]->ref[0] == refs[k][0] && e->items.v[j]->ref[1] == refs[k][1])
                            item = true;
                }
            CHECK(item == (k == 0));
        }
    }
    for (size_t k = 0; k < sizeof expected / sizeof expected[0]; k++) {
        int found = 0;
        for (size_t f = 0; app->sg_tree && f < app->sg_tree->folders.n; f++)
            for (size_t i = 0; i < app->sg_tree->folders.v[f]->entries.n; i++) {
                const SgEntry *e = app->sg_tree->folders.v[f]->entries.v[i];
                if (strcmp(e->input, expected[k].input)) continue;
                if (strstr(e->input, "22+"))
                    CHECK(util_startswith(e->name, strstr(e->input, "22+K") ? "Commando Strike" : "Captain Squad"));
                SmapVal v;
                CHECK(smap_get(&app->em_by_key, e->key, &v));
                CHECK(move_tree_view_find(app->move_tree, e->key, NULL, NULL, NULL) != NULL);
                bool hit = false;
                for (size_t j = 0; j < e->items.n; j++) {
                    const SgItem *item = e->items.v[j];
                    if (!strcmp(item->kind, "hit") && item->ref[0] == expected[k].hit) hit = true;
                    if (!strcmp(item->kind, "anim") && item->ref[0] == expected[k].group && item->ref[1] == expected[k].anim) found++;
                }
                CHECK(hit);
            }
        CHECK(found == 1);
    }
    app_test_shared_end();
}

void suite_app_tree(void)
{
    test_commando_commands();
    /* the shared editor, on Ryu: the tests that read or pick; the go-to test loads character 01 and goes last of them */
    test_the_move_workspace_as_app_py_builds_it();
    test_the_tree_foot_as_app_py_builds_it();
    test_the_tree_shows_the_loaded_character();
    test_tree_search_narrows();
    test_search_matches_version_and_hit_rows();
    test_the_selected_action_is_highlighted_under_the_picked_entry();
    test_picking_a_tree_item_selects_that_state();
    test_a_move_with_versions_has_version_rows_that_select_them();
    test_a_hit_row_of_the_tree_selects_that_row();
    test_the_hit_row_box_reaches_a_row_the_tree_does_not_list();
    test_go_to_and_tree_search_survive_repopulation();
    test_a_move_lists_its_states_as_child_rows();
    test_a_move_with_versions_highlights_its_version_row();
    test_a_group_entry_keeps_its_anim_rows_and_the_highlight_is_one_of_them();
    test_a_move_entry_with_a_shared_state_takes_the_shared_mark();
    test_a_state_in_a_strip_and_a_group_entry_is_highlighted_under_the_move();
    test_a_shot_s_computed_group_is_listed_under_its_move();
    app_test_shared_close();
    /* a private editor each: the window just opened, destroyed widgets, the state it remembers */
    test_a_window_just_opened_and_the_state_it_remembers();
    test_a_pending_place_is_cancelled_by_app_free();
    test_the_saved_sashes_are_placed_once_the_window_has_a_size();
    test_destroying_the_workspace_cancels_the_sashes_and_drops_the_tree();
}
