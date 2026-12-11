/* Suite app_sprites: the Sprites workspace (editor/app_sprites.c), on the suite's one withdrawn editor. The sixth page
 * of the notebook is reached by its tab, Ctrl+6 and View > Workspace, and the state file stores and restores it as
 * "Sprites". The grid lists the new sprites of a character first (Morrigan's, from base_sprites 943 of
 * data/sprites/char_03.txt; ports/build-dist/disc/PL03_DAT.BIN is built from that recipe), then the rest in number
 * order; Ryu has no recipe, so his grid is 0 up in order with no headings. */
#include "app_test.h"

#include "key_actions.h"
#include "keymap.h"

void suite_app_sprites(void);

#define OPEN(app, id)                   \
    App *app = app_test_shared_get(id); \
    CHECK(app != NULL);                 \
    if (!app) return

static const char *selected_ws(App *app)
{
    TKC(app->tk, app->workspaces, "select");
    return tkc_result(app->tk);
}

static void show_sprites(App *app)
{
    TKC(app->tk, app->workspaces, "select", app->ws_sprites);
    app_sprites_refresh(app);
}

static void back_to_move(App *app)
{
    TKC(app->tk, app->workspaces, "select", app->ws_move);
    tkc_update(app->tk);
}

/* ---- step 1: the page and the order ---- */

static void test_the_sixth_page_is_sprites_and_is_remembered(void)
{
    OPEN(app, 0x00);
    Tkc *tk = app->tk;
    TKC(tk, app->workspaces, "tabs");
    StrList tabs = tkc_result_list(tk);
    CHECK_INT_EQ(tabs.n, 6);
    if (tabs.n == 6) {
        CHECK_STR_EQ(tabs.v[5], app->ws_sprites);
        CHECK_STR_EQ(app->workspace_pages[5], app->ws_sprites);
    }
    strlist_free(&tabs);
    TKC(tk, app->workspaces, "tab", app->ws_sprites, "-text");
    CHECK_STR_EQ(tkc_result(tk), "Sprites");

    /* Ctrl+6, from a text field too, and View > Workspace > Sprites [Ctrl+6] */
    CHECK_STR_EQ(keymap_accel("ws_6"), "Ctrl+6");
    CHECK(app_press_key(app, "Control-Key-6", app->btn_save, 0));
    CHECK_STR_EQ(selected_ws(app), app->ws_sprites);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Workspace: Sprites.");
    back_to_move(app);
    CHECK(app_press_key(app, "Control-Key-6", move_tree_view_ent_search(app->move_tree), 0));
    CHECK_STR_EQ(selected_ws(app), app->ws_sprites);
    back_to_move(app);
    const char *menu = NULL;
    int index = -1;
    CHECK(app_menu_entry(app, "ws_6", &menu, &index));
    if (menu) {
        char idx[16];
        snprintf(idx, sizeof idx, "%d", index);
        TKC(tk, menu, "entrycget", idx, "-label");
        CHECK_STR_EQ(tkc_result(tk), "Sprites");
        TKC(tk, menu, "entrycget", idx, "-accelerator");
        CHECK_STR_EQ(tkc_result(tk), "Ctrl+6");
        TKC(tk, menu, "invoke", idx);
        CHECK_STR_EQ(selected_ws(app), app->ws_sprites);
    }

    /* the state file: stored as "Sprites", restored, and the older names still open their pages */
    PyJson *snap = app_state_snapshot(app);
    const PyJson *ws = pyjson_obj_get(snap, "workspace");
    CHECK(ws && pyjson_type(ws) == PYJSON_STRING && !strcmp(pyjson_get_str(ws), "Sprites"));
    pyjson_free(snap);
    back_to_move(app);
    PyJson *st = pyjson_new_object();
    pyjson_obj_set(st, "workspace", pyjson_new_cstr("Sprites"));
    pyjson_free(app_restore_state(app, st));
    CHECK_STR_EQ(selected_ws(app), app->ws_sprites);
    pyjson_obj_set(st, "workspace", pyjson_new_cstr("Gauge tables"));
    pyjson_free(app_restore_state(app, st));
    CHECK_STR_EQ(selected_ws(app), app->ws_gauge);
    pyjson_free(st);
    back_to_move(app);
    app_test_shared_end();
}

static void test_new_sprites_come_first(void)
{
    OPEN(app, 0x03);
    show_sprites(app);
    int64_t total = pl_dat_spr_count(app->pl_archive);
    CHECK(total > 943); /* the archive holds the recipe's new sprites */
    CHECK_INT_EQ(app_sprites_base(app), 943);
    size_t n = 0, n_new = 0;
    const int64_t *order = app_sprites_order(app, &n, &n_new);
    CHECK(order != NULL);
    CHECK_INT_EQ(n, total);
    CHECK_INT_EQ(n_new, total - 943);
    if (order && n == (size_t)total && n_new == (size_t)(total - 943)) {
        bool in_order = true;
        for (size_t i = 0; i < n_new; i++) in_order = in_order && order[i] == 943 + (int64_t)i;
        for (size_t i = n_new; i < n; i++) in_order = in_order && order[i] == (int64_t)(i - n_new);
        CHECK(in_order);
    }
    /* the heading "New" is row 0, the new sprites follow, then the heading "Original" and sprite 0's row */
    CHECK_INT_EQ(app_sprites_row_of(app, 943), 1);
    CHECK_INT_EQ(app_sprites_row_of(app, 0), app_sprites_row_of(app, total - 1) + 2);
    CHECK_INT_EQ(app_sprites_row_of(app, total), -1);
    CHECK_INT_EQ(app_sprites_row_of(app, -1), -1);
    TKC(app->tk, "winfo", "manager", app->spr_body);
    CHECK_STR_EQ(tkc_result(app->tk), "pack");
    back_to_move(app);
    app_test_shared_end();
}

static void test_a_character_without_new_sprites_lists_them_in_order(void)
{
    OPEN(app, 0x00);
    show_sprites(app);
    int64_t total = pl_dat_spr_count(app->pl_archive);
    CHECK(total > 0);
    CHECK_INT_EQ(app_sprites_base(app), -1);
    size_t n = 0, n_new = 99;
    const int64_t *order = app_sprites_order(app, &n, &n_new);
    CHECK_INT_EQ(n, total);
    CHECK_INT_EQ(n_new, 0);
    bool in_order = order != NULL;
    for (size_t i = 0; order && i < n; i++) in_order = in_order && order[i] == (int64_t)i;
    CHECK(in_order);
    CHECK_INT_EQ(app_sprites_row_of(app, 0), 0); /* no heading */
    back_to_move(app);
    app_test_shared_end();
}

/* ---- step 2: thumbnails for the rows on show, kept in a bounded cache ---- */

static size_t items_tagged(App *app, const char *tag)
{
    TKC(app->tk, app->spr_grid, "find", "withtag", tag);
    StrList l = tkc_result_list(app->tk);
    size_t n = l.n;
    strlist_free(&l);
    return n;
}

static void test_a_walk_through_the_character_keeps_the_cache_bounded(void)
{
    OPEN(app, 0x03);
    show_sprites(app);
    size_t n = 0, n_new = 0;
    const int64_t *order = app_sprites_order(app, &n, &n_new);
    CHECK(n > APP_SPRITES_THUMB_MAX + 100); /* the walk has to go past the bound */
    if (!order || n <= APP_SPRITES_THUMB_MAX + 100) {
        back_to_move(app);
        app_test_shared_end();
        return;
    }
    /* the first screen: only the rows on show and their margin are drawn, each cell a thumbnail or "no picture" */
    CHECK(app_sprites_scroll_to(app, order[0]));
    int64_t first = -2, last = -2;
    app_sprites_drawn_rows(app, &first, &last);
    CHECK_INT_EQ(first, 0);
    CHECK(last > 0 && (size_t)last + 1 < app_sprites_row_count(app));
    CHECK(app_sprites_has_thumb(app, order[0]));
    size_t cells = items_tagged(app, "cell");
    CHECK(cells > 0 && cells < 100);
    CHECK_INT_EQ(items_tagged(app, "thumb") + items_tagged(app, "nopic"), cells);
    CHECK_INT_EQ(items_tagged(app, "num"), cells);
    /* "New", and "Original" when its row (the one above sprite 0's) is drawn too */
    CHECK_INT_EQ(items_tagged(app, "head"), app_sprites_row_of(app, 0) - 1 <= last ? 2 : 1);

    /* every row in turn, to the last: the cache never passes its bound */
    size_t most = 0;
    bool bounded = true;
    for (size_t i = 0; i < n; i += 6) {
        app_sprites_scroll_to(app, order[i]);
        size_t k = app_sprites_thumb_count(app);
        if (k > most) most = k;
        bounded = bounded && k <= APP_SPRITES_THUMB_MAX;
    }
    app_sprites_scroll_to(app, order[n - 1]);
    CHECK(bounded);
    CHECK_INT_EQ(most, APP_SPRITES_THUMB_MAX);
    CHECK(app_sprites_render_count(app) >= n);
    app_sprites_drawn_rows(app, &first, &last);
    CHECK_INT_EQ(last, (int64_t)app_sprites_row_count(app) - 1);
    CHECK(app_sprites_has_thumb(app, order[n - 1]));

    /* back to the top: the first row's thumbnails went, and are made again */
    CHECK(!app_sprites_has_thumb(app, order[0]));
    size_t before = app_sprites_render_count(app);
    CHECK(app_sprites_scroll_to(app, order[0]));
    CHECK(app_sprites_has_thumb(app, order[0]));
    CHECK(app_sprites_render_count(app) > before);
    CHECK(app_sprites_thumb_count(app) <= APP_SPRITES_THUMB_MAX);

    /* a character switch empties the grid and its cache */
    back_to_move(app);
    app_test_shared_end();
    App *ryu = app_test_shared_get(0x00);
    CHECK(ryu == app);
    if (ryu) {
        CHECK_INT_EQ(app_sprites_thumb_count(app), 0);
        CHECK(app_sprites_order(app, &n, NULL) == NULL && n == 0);
        app_test_shared_end();
    }
}

/* ---- step 3: a click picks and previews, and writes nothing ---- */

static size_t preview_tagged(App *app, const char *tag)
{
    TKC(app->tk, app->spr_preview, "find", "withtag", tag);
    StrList l = tkc_result_list(app->tk);
    size_t n = l.n;
    strlist_free(&l);
    return n;
}

/* the boxes of the frame on show that the canvas draws (its layer switches on) */
static size_t shown_boxes(App *app)
{
    CGFrame *fr = app_current_frame(app);
    if (!fr) return 0;
    FrameBox *fb = app_get_frame_box(app, fr->box);
    size_t n = 0;
    for (int i = 0; i < 8; i++) {
        HitBox *hb = NULL;
        app_resolve_box_for_slot(app, fb, APP_BOX_SLOT_ORDER[i], &hb);
        if (hb && (hb->w || hb->h) && tkc_var_get_bool(app->tk, app->var_show_layer[i])) n++;
    }
    return n;
}

static bool unchanged(App *app, int64_t spr)
{
    CGFrame *fr = app_current_frame(app);
    app_recompute_dirty(app);
    int64_t shown = -2;
    tkc_var_get_int(app->tk, app->var_fr_spr, &shown);
    return fr && fr->spr == spr && shown == spr && app->undo_stack.n == 0 && !app->dirty_data;
}

static void test_a_click_picks_and_previews_with_the_frames_boxes(void)
{
    OPEN(app, 0x00);
    Tkc *tk = app->tk;
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (!fr) {
        app_test_shared_end();
        return;
    }
    int64_t own = fr->spr;
    size_t boxes = shown_boxes(app);
    CHECK(boxes > 0);
    show_sprites(app);
    int64_t other = own == 5 ? 6 : 5;
    CHECK(app_sprites_pick(app, other));
    CHECK_INT_EQ(app_sprites_picked(app), other);
    CHECK_INT_EQ(preview_tagged(app, "sprite"), 1);
    CHECK_INT_EQ(preview_tagged(app, "box"), boxes);
    CHECK_INT_EQ(app->spr_preview_boxes, boxes);
    CHECK(app->spr_preview_scale >= 1.0 && app->spr_preview_scale <= 8.0);
    TKC(tk, app->spr_preview_lbl, "cget", "-text");
    char want[32];
    snprintf(want, sizeof want, "Sprite %lld at zoom", (long long)other);
    CHECK(util_startswith(tkc_result(tk), want));
    CHECK_INT_EQ(items_tagged(app, "pick"), 1);
    CHECK(unchanged(app, own));
    CHECK(!app_sprites_pick(app, -1) && !app_sprites_pick(app, pl_dat_spr_count(app->pl_archive)));
    CHECK_INT_EQ(app_sprites_picked(app), other);

    /* a click on the second cell of the first row (Ryu has no new sprites: no heading) picks sprite 1 */
    app_sprites_scroll_to(app, 0);
    TKC(tk, "winfo", "id", app->spr_grid); /* a page never shown has no window yet, and Tk drops an event sent to none */
    app_sprites_scroll_to(app, 0);
    TKC(tk, "event", "generate", app->spr_grid, "<Button-1>", "-x", "134", "-y", "46");
    tkc_update(tk);
    CHECK_INT_EQ(app_sprites_picked(app), 1);
    CHECK(unchanged(app, own));

    /* Go to number scrolls and picks; a number out of range says why */
    tkc_var_set(tk, app->spr_goto_var, "300");
    CHECK(app_sprites_goto_typed(app));
    CHECK_INT_EQ(app_sprites_picked(app), 300);
    int64_t first = -1, last = -1;
    app_sprites_drawn_rows(app, &first, &last);
    int64_t row = app_sprites_row_of(app, 300);
    CHECK(row >= first && row <= last);
    tkc_var_set(tk, app->spr_goto_var, "99999");
    CHECK(!app_sprites_goto_typed(app));
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Go to number: \"99999\" is no sprite of this character"));
    CHECK_INT_EQ(app_sprites_picked(app), 300);
    CHECK(unchanged(app, own));
    back_to_move(app);
    app_test_shared_end();
}

/* ---- step 4: Use for Frame sets the frame's sprite as one named step; Back and Escape change nothing ---- */

static const char *undo_label(App *app)
{
    const char *menu = NULL;
    int index = -1;
    if (!app_menu_entry(app, "undo", &menu, &index)) return "";
    char idx[16];
    snprintf(idx, sizeof idx, "%d", index);
    TKC(app->tk, menu, "entrycget", idx, "-label");
    return tkc_result(app->tk);
}

static bool changes_have(App *app, const char *field, const char *old_text, const char *new_text)
{
    const AppChangeVec *ch = app_changes(app);
    for (size_t i = 0; ch && i < ch->n; i++) {
        const AppChange *c = &ch->v[i];
        if (c->kind == APP_CH_FRAME && !strcmp(c->field, field) && c->old_text && !strcmp(c->old_text, old_text) &&
            c->new_text && !strcmp(c->new_text, new_text))
            return true;
    }
    return false;
}

/* Runs the grid's binding of seq as Tk would on a key press (a withdrawn window has no focus for a generated key event to
 * reach): the binding breaks, as it must, so no other binding of the key runs. */
static void run_binding(App *app, const char *seq)
{
    TKC(app->tk, "bind", app->spr_grid, seq);
    StrList script = tkc_result_list(app->tk);
    CHECK(script.n > 0);
    if (script.n) {
        TKC(app->tk, "catch", script.v[0]);
        CHECK_STR_EQ(tkc_result(app->tk), "3");
    }
    strlist_free(&script);
}

static void test_use_for_frame_sets_the_sprite_as_one_step(void)
{
    OPEN(app, 0x00);
    Tkc *tk = app->tk;
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (!fr) {
        app_test_shared_end();
        return;
    }
    int64_t own = fr->spr, idx = app->current_frame_idx;
    int64_t other = own == 7 ? 8 : 7;
    char own_s[32], other_s[32], name[48];
    snprintf(own_s, sizeof own_s, "%lld", (long long)own);
    snprintf(other_s, sizeof other_s, "%lld", (long long)other);
    snprintf(name, sizeof name, "set sprite %lld", (long long)other);

    /* the button: one undo step named for it, the frame's field and the Changes list follow, the Move workspace shows */
    show_sprites(app);
    TKC(tk, app->spr_target_lbl, "cget", "-text");
    CHECK(util_startswith(tkc_result(tk), "For the frame on show: "));
    CHECK(app_sprites_pick(app, other));
    TKC(tk, app->spr_btn_use, "invoke");
    fr = app_current_frame(app);
    CHECK(fr && fr->spr == other);
    CHECK_INT_EQ(app->current_frame_idx, idx);
    CHECK_INT_EQ(app->undo_stack.n, 1);
    if (app->undo_stack.n) CHECK_STR_EQ(app_snapshot_name(app->undo_stack.v[app->undo_stack.n - 1]), name);
    CHECK(app->dirty_data);
    int64_t shown = -1;
    tkc_var_get_int(tk, app->var_fr_spr, &shown);
    CHECK_INT_EQ(shown, other);
    CHECK(changes_have(app, "Sprite", own_s, other_s));
    char undo_want[64];
    snprintf(undo_want, sizeof undo_want, "Undo: %s", name);
    CHECK_STR_EQ(undo_label(app), undo_want);
    CHECK_STR_EQ(selected_ws(app), app->ws_move);
    char status[96];
    snprintf(status, sizeof status, "Set sprite %lld on the frame. Ctrl+Z to undo.", (long long)other);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), status);

    /* undo puts the frame's own sprite back */
    app_undo(app);
    fr = app_current_frame(app);
    CHECK(fr && fr->spr == own);
    CHECK(!changes_have(app, "Sprite", own_s, other_s));

    /* a double click on a cell sets that cell's sprite (sprite 1: the second cell of the first row) */
    show_sprites(app);
    app_sprites_scroll_to(app, 0);
    TKC(tk, "winfo", "id", app->spr_grid); /* a page never shown has no window yet, and Tk drops an event sent to none */
    TKC(tk, "event", "generate", app->spr_grid, "<ButtonPress-1>", "-x", "134", "-y", "46");
    TKC(tk, "event", "generate", app->spr_grid, "<ButtonRelease-1>", "-x", "134", "-y", "46");
    TKC(tk, "event", "generate", app->spr_grid, "<ButtonPress-1>", "-x", "134", "-y", "46");
    TKC(tk, "event", "generate", app->spr_grid, "<ButtonRelease-1>", "-x", "134", "-y", "46");
    fr = app_current_frame(app);
    if (own != 1) {
        CHECK(fr && fr->spr == 1);
        CHECK_STR_EQ(selected_ws(app), app->ws_move);
        app_undo(app);
    }

    /* Enter on the grid uses the pick; Escape and Back go back with nothing changed */
    show_sprites(app);
    app_sprites_pick(app, other);
    run_binding(app, "<Escape>");
    CHECK_STR_EQ(selected_ws(app), app->ws_move);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Back to the Move workspace: nothing changed.");
    show_sprites(app);
    TKC(tk, app->spr_btn_back, "invoke");
    CHECK_STR_EQ(selected_ws(app), app->ws_move);
    CHECK(unchanged(app, own));
    show_sprites(app);
    run_binding(app, "<Return>");
    fr = app_current_frame(app);
    CHECK(fr && fr->spr == other);
    CHECK_STR_EQ(selected_ws(app), app->ws_move);

    /* the sprite the frame has already: nothing is written */
    show_sprites(app);
    size_t depth = app->undo_stack.n;
    CHECK(!app_sprites_use(app));
    CHECK_INT_EQ(app->undo_stack.n, depth);
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "The frame already uses sprite "));
    back_to_move(app);
    app_test_shared_end();
}

/* ---- step 5: the button at the Sprite field, and Use for Frame with no frame on show ---- */

static bool way_shown(App *app)
{
    return app_cannot_offered(app) && TKC_TRY(app->tk, "winfo", "manager", app->cannot_btn) &&
           !strcmp(tkc_result(app->tk), "pack");
}

static void test_the_sprite_field_button_opens_the_picker_on_the_frames_sprite(void)
{
    OPEN(app, 0x03); /* Morrigan: her grid has a heading, so the frame's sprite is not at the grid's top */
    Tkc *tk = app->tk;
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL && app->spr_pick_btn != NULL);
    if (!fr || !app->spr_pick_btn) {
        app_test_shared_end();
        return;
    }
    int64_t own = fr->spr;
    TKC(tk, "winfo", "manager", app->spr_pick_btn);
    CHECK_STR_EQ(tkc_result(tk), "pack");
    TKC(tk, "pack", "info", app->spr_pick_btn); /* beside the Sprite field, in the same row */
    CHECK(strstr(tkc_result(tk), "-side left") != NULL);
    TKC(tk, "winfo", "parent", app->spr_pick_btn);
    char *parent = util_xstrdup(tkc_result(tk));
    TKC(tk, "winfo", "parent", app->spr_frame_spin);
    CHECK_STR_EQ(tkc_result(tk), parent);
    free(parent);
    CHECK(tooltip_has(app->tips, app->spr_pick_btn));

    TKC(tk, app->spr_pick_btn, "invoke");
    CHECK_STR_EQ(selected_ws(app), app->ws_sprites);
    CHECK_INT_EQ(app_sprites_picked(app), own);
    int64_t first = -1, last = -1, row = app_sprites_row_of(app, own);
    app_sprites_drawn_rows(app, &first, &last);
    CHECK(row >= first && row <= last);
    CHECK(app_sprites_has_thumb(app, own));
    char want[96];
    snprintf(want, sizeof want, "Sprites: the frame uses sprite %lld.", (long long)own);
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), want));
    CHECK(unchanged(app, own));
    back_to_move(app);
    app_test_shared_end();
}

static void test_use_for_frame_with_no_frame_says_why_and_offers_the_move_tree(void)
{
    OPEN(app, 0x00);
    Tkc *tk = app->tk;
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (!fr) {
        app_test_shared_end();
        return;
    }
    int64_t own = fr->spr;
    show_sprites(app); /* from its tab: it browses */
    CHECK(app_sprites_pick(app, own == 3 ? 4 : 3));
    __typeof__(app->current_seq) seq = app->current_seq;
    app->current_seq = NULL; /* nothing on show in the Move workspace */
    app_sprites_refresh(app);
    TKC(tk, app->spr_target_lbl, "cget", "-text");
    CHECK_STR_EQ(tkc_result(tk), "No frame on show in the Move workspace: the grid only browses.");
    TKC(tk, app->spr_btn_use, "invoke");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status),
                 "Use for Frame needs a frame on show in the Move workspace: pick a move in the move tree.");
    CHECK(way_shown(app));
    TKC(tk, app->cannot_btn, "cget", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Find a move");
    CHECK_STR_EQ(selected_ws(app), app->ws_sprites);
    app->current_seq = seq;
    CHECK(unchanged(app, own));
    TKC(tk, app->cannot_btn, "invoke"); /* the way: the move tree's search, in the Move workspace */
    CHECK_STR_EQ(selected_ws(app), app->ws_move);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Find: type to narrow the move tree, Esc clears the search.");
    CHECK(!way_shown(app));
    CHECK(unchanged(app, own));
    app_test_shared_end();
}

void suite_app_sprites(void)
{
    test_the_sixth_page_is_sprites_and_is_remembered();
    test_new_sprites_come_first();
    test_a_character_without_new_sprites_lists_them_in_order();
    test_a_walk_through_the_character_keeps_the_cache_bounded();
    test_a_click_picks_and_previews_with_the_frames_boxes();
    test_use_for_frame_sets_the_sprite_as_one_step();
    test_the_sprite_field_button_opens_the_picker_on_the_frames_sprite();
    test_use_for_frame_with_no_frame_says_why_and_offers_the_move_tree();
    app_test_shared_close();
}
