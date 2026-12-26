/* The Move workspace through the app shell, with real character data loaded read-only. */
#include "app_test.h"
#include "fold_group.h"
#include "session.h"

void suite_move_workspace(void);

#define R(...) (TKC(tk, __VA_ARGS__), tkc_result(tk))
/* the suite's one editor (Ryu, as app_new loads it), borrowed: a test that moves a ui variable puts it back before
 * app_test_shared_end */
#define OPEN()                             App *app = app_test_shared_get(0);     CHECK(app != NULL);                    if (!app) return;                      Tkc *tk = app->tk

/* a test of its own editor: one that is about the theme, a file on disk, the start-up or the close */
#define OPEN_PRIVATE()                     int errors;                            App *app = app_test_open(&errors);     CHECK(app != NULL);                    if (!app) return;                      Tkc *tk = app->tk

/* pumps Tk until cond holds or ms passed: the debounce and the like are awaited, not slept */
#define PUMP_UNTIL(tk, cond, ms)                                                       do {                                                                                   ULONGLONG pump_t0_ = GetTickCount64();                                             tkc_update(tk);                                                                    while (!(cond) && GetTickCount64() - pump_t0_ < (ms)) {                                Sleep(1);                                                                          tkc_update(tk);                                                                }                                                                              } while (0)

static const char *selected_tab(Tkc *tk, const char *notebook)
{
    char *tab = util_xstrdup(R(notebook, "select"));
    TKC(tk, notebook, "tab", tab, "-text");
    free(tab);
    return tkc_result(tk);
}

static PyJson *restore_json(App *app, const char *json)
{
    PyJson *state = pyjson_loads(json, strlen(json), NULL);
    CHECK(state != NULL);
    PyJson *restored = app_restore_state(app, state);
    pyjson_free(state);
    return restored;
}

static FoldGroup *group(App *app, const char *title)
{
    SmapVal found;
    if (smap_get(&app->frame_groups, title, &found)) return found.p;
    CHECK(0);
    return NULL;
}

/* MoveEditorVerificationTests, test_editor.py. */
static void test_20_live_readout_follows_hit_data_and_bounce_edits(void)
{
    OPEN();
    if (app_test_pick_state(app, 7, 2)) {
        const EdMove *move = app->current_editor_move;
        CHECK(move != NULL);
        if (move) {
            CHECK_STR_EQ(move->label, "Stand HP");
            CHECK_INT_EQ(app->current_atck_no, move->atck_no.value);
        }
        app_flush_live_readout(app);
        CHECK(app->live_c != NULL);
        char *block = util_xstrdup(R(app->live_cells[0][4], "cget", "-text"));
        int64_t old_guard = 0;
        CHECK(tkc_var_get_int(tk, app->var_hd_guard_time, &old_guard));
        int64_t new_guard = (old_guard + 6) & 0xff;
        tkc_var_set_int(tk, app->var_hd_guard_time, new_guard);
        app_on_hit_data_changed(app);
        CHECK(app->live_after_id != NULL);
        PUMP_UNTIL(tk, app->live_after_id == NULL, 2000); /* the debounce fires after APP_LIVE_DEBOUNCE_MS */
        CHECK(app->live_after_id == NULL);
        CHECK(app->live_c && strcmp(app->live_c->blk, block));
        if (app->live_c) CHECK_STR_EQ(R(app->live_cells[0][4], "cget", "-text"), app->live_c->blk);
        free(block);

        char *old_prop = util_xstrdup(tkc_var_get(tk, app->var_bounce_prop));
        tkc_var_set(tk, app->var_bounce_prop, "3: Wall Bounce (1 per combo)");
        app_on_bounce_changed(app);
        CHECK(app->live_after_id != NULL);
        app_flush_live_readout(app);
        CHECK(app->bounce_dirty);
        CHECK(strstr(tkc_var_get(tk, app->var_live_props), "Wall Bounce") != NULL);
        /* the ui variables the test moved: put back (the data go back with app_test_shared_end) */
        tkc_var_set_int(tk, app->var_hd_guard_time, old_guard);
        tkc_var_set(tk, app->var_bounce_prop, old_prop);
        free(old_prop);
    }
    app_test_shared_end();
}

static void check_theme(App *app, const char *mode)
{
    Tkc *tk = app->tk;
    app_set_theme(app, mode);
    Theme *th = app->theme;
    CHECK_INT_EQ(theme_is_dark(th), !strcmp(mode, "dark"));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_theme), mode);
    CHECK_STR_EQ(R(app->canvas, "cget", "-background"), theme_c(th, "canvas_bg"));
    CHECK_STR_EQ(R(app->canvas, "cget", "-highlightbackground"), theme_c(th, "canvas_bg"));
    CHECK_STR_EQ(R(app->canvas, "cget", "-highlightcolor"), theme_c(th, "focus"));
    CHECK_STR_EQ(R(app->timeline, "cget", "-background"), theme_c(th, "tl_bg"));
    CHECK_STR_EQ(R(app->timeline, "cget", "-highlightbackground"), theme_c(th, "tl_edge"));
    CHECK_STR_EQ(R(app->timeline, "cget", "-highlightcolor"), theme_c(th, "focus"));
    CHECK_INT_EQ(app->scrollers.n, 5); /* the inspector's three tabs, Assists & Timers, Character */
    for (size_t i = 0; i < app->scrollers.n; i++) {
        const char *canvas = scrollable_frame_canvas(app->scrollers.v[i]);
        CHECK_STR_EQ(R(canvas, "cget", "-background"), theme_c(th, "bg"));
    }
    CHECK_STR_EQ(app->live_default_bg, theme_c(th, "field_bg"));
    for (int i = 0; i < 5; i++) {
        const char *bg = app->live_diff[i] ? APP_LIVE_DIFF_BG : theme_c(th, "field_bg");
        CHECK_STR_EQ(R(app->live_cells[0][i], "cget", "-background"), bg);
        CHECK_STR_EQ(R(app->live_cells[1][i], "cget", "-background"), bg);
    }
}

/* LayoutShellTests, test_layout_shell.py. Traits belongs to a later stage. */
static void test_theme_switches_both_ways(void)
{ /* own editor: the theme is not a ui variable a test can put back */
    OPEN_PRIVATE();
    app_test_pick_state(app, 7, 2);
    (void)tk;
    check_theme(app, "light");
    char *light_bg = util_xstrdup(theme_c(app->theme, "bg"));
    check_theme(app, "dark");
    CHECK(strcmp(light_bg, theme_c(app->theme, "bg")) != 0);
    check_theme(app, "light");
    app_set_theme(app, "follow");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_theme), "follow");
    free(light_bg);
    app_test_close(app, &errors);
}

static int64_t widget_num(Tkc *tk, const char *op, const char *widget)
{
    int64_t value = 0;
    TKC(tk, "winfo", op, widget);
    CHECK(tkc_result_int(tk, &value));
    return value;
}

static bool takes_tab(Tkc *tk, const char *widget)
{
    static const char *const skip[] = {
        "Frame", "TFrame", "Labelframe", "TLabelframe", "Label", "TLabel",
        "TNotebook", "TPanedwindow", "Panedwindow", "Scrollbar", "TScrollbar",
    };
    const char *cls = R("winfo", "class", widget);
    for (size_t i = 0; i < sizeof skip / sizeof skip[0]; i++)
        if (!strcmp(cls, skip[i])) return false;
    bool canvas = !strcmp(cls, "Canvas");
    if (!TKC_TRY(tk, widget, "cget", "-takefocus") || !strcmp(tkc_result(tk), "0")) return false;
    if (canvas && !*tkc_result(tk)) return false;
    return *R("winfo", "manager", widget) && widget_num(tk, "width", widget) > 1;
}

static void collect_tab_stops(Tkc *tk, const char *box, StrList *order)
{
    TKC(tk, "winfo", "children", box);
    StrList children = tkc_result_list(tk);
    for (size_t i = 0; i < children.n; i++) {
        if (takes_tab(tk, children.v[i])) strlist_push(order, children.v[i]);
        collect_tab_stops(tk, children.v[i], order);
    }
    strlist_free(&children);
}

static size_t check_reading_order(Tkc *tk, const char *box, StrList *order)
{
    collect_tab_stops(tk, box, order);
    int64_t row_y = -1, last_x = -1;
    for (size_t i = 0; i < order->n; i++) {
        int64_t y = widget_num(tk, "rooty", order->v[i]);
        int64_t x = widget_num(tk, "rootx", order->v[i]);
        if (!y && !x) {
            /* only the drawing canvas may lack a position (as in the Python); anything else would go unchecked */
            if (strcmp(R("winfo", "class", order->v[i]), "Canvas")) fprintf(stderr, "no position: %s\n", order->v[i]);
            CHECK_STR_EQ(R("winfo", "class", order->v[i]), "Canvas");
            continue;
        }
        if (row_y < 0 || llabs(row_y - y) > 8) {
            if (row_y > y) fprintf(stderr, "Tab goes up in %s at %s\n", box, order->v[i]);
            CHECK(row_y <= y);
            row_y = y;
        } else {
            if (last_x > x) fprintf(stderr, "Tab goes left in %s at %s\n", box, order->v[i]);
            CHECK(last_x <= x);
        }
        last_x = x;
    }
    return order->n;
}

static size_t count_in_reading_order(Tkc *tk, const char *box)
{
    StrList order = {0};
    size_t n = check_reading_order(tk, box, &order);
    strlist_free(&order);
    return n;
}

/* LayoutShellTests, test_layout_shell.py. Tab sequence follows the depth-first widget order. */
static void test_tab_order_of_each_pane_follows_reading_order(void)
{
    OPEN();
    tkc_update(tk);
    bool show = widget_num(tk, "width", app->canvas) <= 1;
    if (show) fprintf(stderr, "test_tab_order shows the window\n");
    if (show) {
        TKC(tk, "wm", "deiconify", ".");
        tkc_update(tk);
    }
    CHECK(count_in_reading_order(tk, app->pane_tree) >= 2);
    StrList order = {0};
    CHECK(check_reading_order(tk, app->pane_centre, &order) >= 2);
    size_t at = 0;
    while (at < order.n && strcmp(order.v[at], app->canvas)) at++;
    CHECK(at > 0 && at + 1 < order.n);
    if (at > 0 && at + 1 < order.n) {
        CHECK_STR_EQ(R("winfo", "class", order.v[at - 1]), "TCheckbutton");
        const char *cls = R("winfo", "class", order.v[at + 1]);
        CHECK(!strcmp(cls, "TCombobox") || !strcmp(cls, "TSpinbox"));
    }
    strlist_free(&order);

    char *insp_tab = util_xstrdup(R(app->insp, "select")); /* put back below */
    TKC(tk, app->insp, "tabs");
    StrList tabs = tkc_result_list(tk);
    CHECK_INT_EQ(tabs.n, 3);
    size_t inspector = 0;
    for (size_t i = 0; i < tabs.n; i++) {
        TKC(tk, app->insp, "select", tabs.v[i]);
        TKC(tk, "update", "idletasks");
        inspector += count_in_reading_order(tk, tabs.v[i]);
    }
    CHECK(inspector >= 2);
    strlist_free(&tabs);
    TKC(tk, app->insp, "select", insp_tab);
    free(insp_tab);

    TKC(tk, "winfo", "children", app->pane_dock);
    StrList cols = tkc_result_list(tk);
    size_t dock = 0;
    for (size_t i = 0; i < cols.n; i++) dock += count_in_reading_order(tk, cols.v[i]);
    CHECK(dock >= 2);
    strlist_free(&cols);
    if (show) TKC(tk, "wm", "withdraw", ".");
    app_test_shared_end();
}

/* Polish14Tests, test_polish14.py. The session parser has separate tests for the mapping itself. */
static void test_old_inspector_tab_names_map_to_the_merged_tabs(void)
{
    OPEN();
    static const struct {
        const char *old, *now;
        size_t tab;
    } cases[] = {
        {"Hit", "Hit, Guard & Stun", 0},           {"Guard & Stun", "Hit, Guard & Stun", 0},
        {"Knockback", "Knockback & Bounce", 1},    {"Bounce", "Knockback & Bounce", 1},
        {"Gauge", "Gauge, Cancels & Other", 2},    {"Cancels", "Gauge, Cancels & Other", 2},
        {"Other", "Gauge, Cancels & Other", 2},
    };
    CHECK_INT_EQ(app->scrollers.n, 5); /* the first three are the inspector's tabs */
    char *insp_tab = util_xstrdup(R(app->insp, "select")); /* put back below */
    for (size_t i = 0; i < sizeof cases / sizeof cases[0] && app->scrollers.n >= 3; i++) {
        char json[80];
        snprintf(json, sizeof json, "{\"inspector\":\"%s\"}", cases[i].old);
        /* start on another tab, so the restore has to move */
        TKC(tk, app->insp, "select", scrollable_frame_path(app->scrollers.v[(cases[i].tab + 1) % 3]));
        pyjson_free(restore_json(app, json));
        CHECK_STR_EQ(selected_tab(tk, app->insp), cases[i].now);
    }
    TKC(tk, app->insp, "select", insp_tab);
    free(insp_tab);
    app_test_shared_end();
}

/* Polish14Tests, test_polish14.py. */
static void test_folded_groups_are_remembered(void)
{
    OPEN();
    FoldGroup *sound = group(app, "Sound"), *look = group(app, "Look");
    if (sound && look) {
        tkc_update(tk);
        fold_group_toggle(sound);
        fold_group_toggle(look);
        CHECK(fold_group_folded(sound));
        CHECK(fold_group_folded(look));
        PyJson *state = app_state_snapshot(app);
        const PyJson *folded = pyjson_obj_get(state, "folded");
        CHECK_INT_EQ((folded ? pyjson_arr_len(folded) : 0), 2);
        if ((folded ? pyjson_arr_len(folded) : 0) == 2) {
            CHECK_STR_EQ(pyjson_get_str(pyjson_arr_get(folded, 0)), "Look");
            CHECK_STR_EQ(pyjson_get_str(pyjson_arr_get(folded, 1)), "Sound");
        }
        pyjson_free(state);
        app_set_folded_groups(app, NULL);
        CHECK(!fold_group_folded(sound));
        CHECK(!fold_group_folded(look));
        state = app_state_snapshot(app);
        CHECK(pyjson_obj_get(state, "folded") == NULL);
        pyjson_free(state);
        pyjson_free(restore_json(app, "{\"folded\":[\"Sound\",\"NoSuchGroup\"]}"));
        CHECK(fold_group_folded(sound));
        CHECK(!fold_group_folded(look));
        app_set_folded_groups(app, NULL); /* the folds are ui state: put back */
    }
    app_test_shared_end();
}

/* RememberedStateTests, test_keyboard2.py. The shell suite covers the other keys. */
static void test_state_round_trips_through_the_editor(void)
{ /* own editor: a state file on disk, the state path and the remembered tabs */
    OPEN_PRIVATE();
    app->state_path = util_path_join(test_tmp(), "move_workspace_state.json");
    TKC(tk, app->insp, "select", scrollable_frame_path(app->scrollers.v[1]));
    TKC(tk, app->workspaces, "select", app->ws_assist);
    StrList names = {0};
    strlist_push(&names, "Timing");
    app_set_folded_groups(app, &names);
    strlist_free(&names);
    CHECK(app_save_state(app));

    PyJson *saved = session_load_state(app->state_path);
    const PyJson *inspector = pyjson_obj_get(saved, "inspector");
    CHECK(inspector != NULL);
    if (inspector) CHECK_STR_EQ(pyjson_get_str(inspector), "Knockback & Bounce");
    const PyJson *folded = pyjson_obj_get(saved, "folded");
    CHECK_INT_EQ((folded ? pyjson_arr_len(folded) : 0), 1);
    if ((folded ? pyjson_arr_len(folded) : 0) == 1) CHECK_STR_EQ(pyjson_get_str(pyjson_arr_get(folded, 0)), "Timing");
    TKC(tk, app->insp, "select", scrollable_frame_path(app->scrollers.v[2]));
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_set_folded_groups(app, NULL);
    PyJson *restored = app_restore_state(app, NULL);
    CHECK(pyjson_equal(restored, saved));
    CHECK_STR_EQ(selected_tab(tk, app->insp), "Knockback & Bounce");
    CHECK_STR_EQ(selected_tab(tk, app->workspaces), "Assists & Timers");
    FoldGroup *timing = group(app, "Timing");
    if (timing) CHECK(fold_group_folded(timing));
    pyjson_free(restored);
    pyjson_free(saved);
    app_test_close(app, &errors);
}

/* TooltipHintTests, test_keyboard2.py. The shell suite covers the toolbar. */
static void test_tooltips_end_with_their_key(void)
{
    OPEN();
    (void)tk;
    ToolTip *tip = tooltip_of(app->tips, app->canvas);
    CHECK(tip != NULL);
    if (tip) {
        CHECK(strstr(tooltip_text(tip), "Alt+arrows") != NULL);
    }
    app_test_shared_end();
}

/* KeyTableTests, test_keyboard2.py. */
static void test_plain_canvas_keys_are_not_global(void)
{
    OPEN();
    CHECK_STR_EQ(R("bind", "all", "<Delete>"), "");
    CHECK(*R("bind", app->canvas, "<Delete>") != '\0');
    app_test_shared_end();
}

static void invoke(App *app, const char *name)
{
    Tkc *tk = app->tk;
    const char *menu;
    int index;
    bool found = app_menu_entry(app, name, &menu, &index);
    CHECK(found);
    if (!found) return;
    char idx[16];
    snprintf(idx, sizeof idx, "%d", index);
    CHECK_STR_EQ(R(menu, "entrycget", idx, "-state"), "normal");
    app_set_status(app, "Ready.");
    TKC(tk, menu, "invoke", idx);
    const char *status = tkc_var_get(tk, app->var_status);
    if (strstr(status, "Not built yet")) fprintf(stderr, "%s: %s\n", name, status);
    CHECK(strstr(status, "Not built yet") == NULL);
}

static size_t frame_count(App *app)
{
    size_t n;
    free(app_current_frames(app, &n));
    return n;
}

static HitBox *selected_box(App *app)
{
    CGFrame *frame = app_current_frame(app);
    HitBox *box = NULL;
    if (frame) app_resolve_box_for_slot(app, app_get_frame_box(app, frame->box), app->selected_box_slot, &box);
    return box;
}

static int64_t slot_box_index(App *app, const char *slot)
{
    CGFrame *frame = app_current_frame(app);
    HitBox *box = NULL;
    CHECK(frame != NULL);
    return frame ? app_resolve_box_for_slot(app, app_get_frame_box(app, frame->box), slot, &box) : -1;
}

static void test_the_32_stage_4_entries_run_their_commands(void)
{
    OPEN();
    app_test_pick_state(app, 7, 2);
    size_t n = frame_count(app);
    CHECK(n > 1);
    /* the ui this test moves, put back before the end */
    char *insp_tab = util_xstrdup(R(app->insp, "select"));
    char *zoom = util_xstrdup(tkc_var_get(tk, app->var_zoom));
    char *face_right = util_xstrdup(tkc_var_get(tk, app->var_face_right));
    char *status = util_xstrdup(tkc_var_get(tk, app->var_status));
    double origin_x = app->origin_px_x, origin_y = app->origin_px_y;
    const char *slot_before = app->selected_box_slot;

    invoke(app, "dup_frame");
    CHECK_INT_EQ(frame_count(app), n + 1);
    invoke(app, "del_frame");
    CHECK_INT_EQ(frame_count(app), n);

    TKC(tk, app->insp, "select", scrollable_frame_path(app->scrollers.v[1]));
    invoke(app, "insp_next");
    CHECK_STR_EQ(R(app->insp, "select"), scrollable_frame_path(app->scrollers.v[2]));
    invoke(app, "insp_prev");
    CHECK_STR_EQ(R(app->insp, "select"), scrollable_frame_path(app->scrollers.v[1]));

    app_test_clock_set(10);
    invoke(app, "play");
    CHECK(app->is_playing && app->play_after_id);
    invoke(app, "play");
    CHECK(!app->is_playing && !app->play_after_id);
    invoke(app, "frame_last");
    CHECK_INT_EQ(app->current_frame_idx, n - 1);
    invoke(app, "frame_first");
    CHECK_INT_EQ(app->current_frame_idx, 0);
    invoke(app, "frame_fwd");
    CHECK_INT_EQ(app->current_frame_idx, 1);
    invoke(app, "frame_back");
    CHECK_INT_EQ(app->current_frame_idx, 0);

    tkc_var_set_int(tk, app->var_zoom, 3);
    invoke(app, "zoom_in");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_zoom), "4");
    invoke(app, "zoom_out");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_zoom), "3");
    tkc_update(tk); /* a canvas without a size is not centred: Center View would only note that it is due */
    app->origin_px_x = -500;
    invoke(app, "center");
    CHECK(app->origin_px_x > 0);

    const char *slots[8];
    size_t n_slots = app_frame_slots(app, slots);
    CHECK(n_slots > 1);
    if (n_slots > 1) {
        app->selected_box_slot = slots[0];
        app_sync_hitbox_fields_to_ui(app);
        invoke(app, "box_next");
        CHECK_STR_EQ(app->selected_box_slot, slots[1]);
        invoke(app, "box_prev");
        CHECK_STR_EQ(app->selected_box_slot, slots[0]);
    }
    app->selected_box_slot = "atck_box"; /* a slot Insert and Delete work on (not the pushbox) */
    app_sync_hitbox_fields_to_ui(app);
    invoke(app, "box_add");
    CHECK(selected_box(app) != NULL);
    static const char *const dirs[] = {"Left", "Right", "Up", "Down"};
    tkc_var_set(tk, app->var_face_right, "0");
    for (int i = 0; i < 4; i++) {
        char id[32];
        HitBox *box = selected_box(app);
        HitBox before = box ? *box : (HitBox){0};
        snprintf(id, sizeof id, "box_move_%s", dirs[i]);
        invoke(app, id);
        box = selected_box(app);
        CHECK(box && box->x == before.x + (i == 0 ? -1 : i == 1 ? 1 : 0));
        CHECK(box && box->y == before.y + (i == 2 ? -1 : i == 3 ? 1 : 0));

        before = box ? *box : (HitBox){0};
        snprintf(id, sizeof id, "box_resize_%s", dirs[i]);
        invoke(app, id);
        box = selected_box(app);
        CHECK(box && box->w == before.w + (i == 0 ? -1 : i == 1 ? 1 : 0));
        CHECK(box && box->h == before.h + (i == 2 ? -1 : i == 3 ? 1 : 0));
    }
    invoke(app, "box_delete");
    /* the sync after the delete moves the selection to a slot that has a box (app.py:3021-3028) */
    CHECK_INT_EQ(slot_box_index(app, "atck_box"), 0);
    CHECK(strcmp(app->selected_box_slot, "atck_box") != 0);
    for (int i = 0; i < 8; i++) {
        char id[16];
        snprintf(id, sizeof id, "layer_%d", i + 1);
        bool before = tkc_var_get_bool(tk, app->var_show_layer[i]);
        invoke(app, id);
        CHECK_INT_EQ(tkc_var_get_bool(tk, app->var_show_layer[i]), !before);
        invoke(app, id); /* and back */
        CHECK_INT_EQ(tkc_var_get_bool(tk, app->var_show_layer[i]), before);
    }
    TKC(tk, app->insp, "select", insp_tab);
    tkc_var_set(tk, app->var_zoom, zoom);
    tkc_var_set(tk, app->var_face_right, face_right);
    app->origin_px_x = origin_x;
    app->origin_px_y = origin_y;
    app->selected_box_slot = slot_before;
    app_sync_hitbox_fields_to_ui(app);
    app_set_status(app, status);
    free(insp_tab);
    free(zoom);
    free(face_right);
    free(status);
    app_test_shared_end();
}

/* The two sash tests open the App in run_gui's order (app_new loads the character, the restore follows, then events
 * run) and pump with no flush of their own: _place_sashes has to leave nothing behind that moves a sash later. The
 * root stays withdrawn on purpose: mapping it first drains the idle queue, which hides the drift. The Python does
 * drift here (the saved dock sash ends at 553); the C must not. */
static void test_saved_sashes_survive_the_start_up_in_its_own_order(void)
{ /* own editor: the start-up order is the subject */
    OPEN_PRIVATE();
    pyjson_free(restore_json(app, "{\"sashes\":{\"tree\":450,\"inspector\":800,\"dock\":400}}"));
    app_test_pump(tk, 600);
    CHECK_STR_EQ(R(app->move_top, "sashpos", "0"), "450");
    CHECK_STR_EQ(R(app->move_top, "sashpos", "1"), "800");
    CHECK_STR_EQ(R(app->move_vp, "sashpos", "0"), "400");
    app_test_close(app, &errors);
}

static void test_default_sashes_survive_the_start_up_in_its_own_order(void)
{ /* own editor: the start-up order is the subject */
    OPEN_PRIVATE();
    pyjson_free(app_restore_state(app, NULL)); /* no state file: nothing is restored */
    app_test_pump(tk, 600);
    int64_t w = widget_num(tk, "width", app->move_top), h = widget_num(tk, "height", app->move_vp);
    CHECK(w >= 500 && h >= 300);
    char want[32];
    CHECK_STR_EQ(R(app->move_top, "sashpos", "0"), "300");
    snprintf(want, sizeof want, "%lld", (long long)(w - 560 > 700 ? w - 560 : 700));
    CHECK_STR_EQ(R(app->move_top, "sashpos", "1"), want);
    snprintf(want, sizeof want, "%lld", (long long)(h - 300 > 300 ? h - 300 : 300));
    CHECK_STR_EQ(R(app->move_vp, "sashpos", "0"), want);
    app_test_close(app, &errors);
}

static void test_closing_stops_playback(void)
{ /* own editor: the editor is closed in the test */
    OPEN_PRIVATE();
    app_test_clock_set(10);
    app_test_pick_state(app, 7, 2);
    app_toggle_play(app);
    CHECK(app->is_playing && app->play_after_id);
    app_on_close(app);
    CHECK(!app->is_playing && !app->play_after_id);
    CHECK(!TKC_TRY(tk, "winfo", "exists", "."));
    app_test_close(app, &errors);
}

void suite_move_workspace(void)
{
    /* the editor with Ryu, borrowed by each test in turn */
    test_20_live_readout_follows_hit_data_and_bounce_edits();
    test_tab_order_of_each_pane_follows_reading_order();
    test_old_inspector_tab_names_map_to_the_merged_tabs();
    test_folded_groups_are_remembered();
    test_tooltips_end_with_their_key();
    test_plain_canvas_keys_are_not_global();
    test_the_32_stage_4_entries_run_their_commands();
    app_test_shared_close();
    /* a private editor each: theme, state file, start-up order, closing */
    test_theme_switches_both_ways();
    test_state_round_trips_through_the_editor();
    test_saved_sashes_survive_the_start_up_in_its_own_order();
    test_default_sashes_survive_the_start_up_in_its_own_order();
    test_closing_stops_playback();
}
