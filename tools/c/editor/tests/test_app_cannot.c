/* Suite app_cannot: a command that cannot act says why and offers the way (editor/app_cannot.c), on the suite's one
 * withdrawn editor with Ryu. A command of the Move workspace run from another workspace, by its menu entry or its key,
 * changes no data, says why in the status line and offers "Go to the Move workspace"; pressing the button selects the
 * Move workspace and, for a command that does not edit, runs it. In the Move workspace the command acts as before. */
#include "app_test.h"

#include "key_actions.h"

void suite_app_cannot(void);

#define OPEN(app)                         \
    App *app = app_test_shared_get(0x00); \
    CHECK(app != NULL);                   \
    if (!app) return

static const char *selected_ws(App *app)
{
    Tkc *tk = app->tk;
    TKC(tk, app->workspaces, "select");
    return tkc_result(tk);
}

static bool way_shown(App *app)
{
    Tkc *tk = app->tk;
    return app_cannot_offered(app) && TKC_TRY(tk, "winfo", "manager", app->cannot_btn) &&
           !strcmp(tkc_result(tk), "pack");
}

static const char *way_label(App *app)
{
    Tkc *tk = app->tk;
    TKC(tk, app->cannot_btn, "cget", "-text");
    return tkc_result(tk);
}

/* no edit since the load: nothing unsaved, no undo step */
static bool data_unchanged(App *app)
{
    app_recompute_dirty(app);
    StrList areas = app_unsaved_areas(app);
    bool clean = areas.n == 0 && !app->dirty_data && app->undo_stack.n == 0;
    if (!clean && areas.n) fprintf(stderr, "app_cannot: unsaved: %s\n", areas.v[0]);
    strlist_free(&areas);
    return clean;
}

static void invoke_named(App *app, const char *name)
{
    const char *menu;
    int index;
    bool found = app_menu_entry(app, name, &menu, &index);
    CHECK(found);
    if (!found) return;
    char idx[16];
    snprintf(idx, sizeof idx, "%d", index);
    TKC(app->tk, menu, "invoke", idx);
}

/* a frame of Ryu with a box in body_box0, selected */
static bool ready_frame(App *app)
{
    TKC(app->tk, app->workspaces, "select", app->ws_move);
    CHECK(app_current_frame(app) != NULL);
    app->selected_box_slot = "body_box0";
    CGFrame *fr = app_current_frame(app);
    HitBox *hb = NULL;
    bool has = fr && app_resolve_box_for_slot(app, app_get_frame_box(app, fr->box), "body_box0", &hb) > 0 && hb;
    CHECK(has);
    return has;
}

typedef struct {
    const char *entry; /* the menu entry's name; NULL: the key below */
    const char *key;   /* the key's spec for app_press_key */
    bool on_canvas;    /* the key is the canvas's */
    const char *why;
} Worst;

static const Worst WORST[] = {
    {"dup_frame", NULL, false, "Duplicate Frame works on a frame of the Move workspace."},
    {NULL, "Control-d", false, "Duplicate Frame works on a frame of the Move workspace."},
    {"del_frame", NULL, false, "Delete Frame works on a frame of the Move workspace."},
    {NULL, "Control-Delete", false, "Delete Frame works on a frame of the Move workspace."},
    {"discard", NULL, false, "Discard Action works on the animation on show of the Move workspace."},
    {"box_add", NULL, false, "Add Box works on a frame of the Move workspace."},
    {"box_delete", NULL, false, "Remove Box works on a frame of the Move workspace."},
    {NULL, "Delete", true, "Remove Box works on a frame of the Move workspace."},
    {"box_move_Left", NULL, false, "Move Box works on a frame of the Move workspace."},
    {"box_move_Down", NULL, false, "Move Box works on a frame of the Move workspace."},
    {NULL, "Right", true, "Move Box works on a frame of the Move workspace."},
    {"box_resize_Right", NULL, false, "Resize Box works on a frame of the Move workspace."},
    {"box_resize_Up", NULL, false, "Resize Box works on a frame of the Move workspace."},
};

/* Each command that edits, from the Character workspace: no data change, the reason, the way; the way's press selects
 * the Move workspace and still edits nothing (the modder runs the command again, now seeing the frame). */
static void test_an_edit_on_another_workspace_changes_nothing_and_offers_the_move_workspace(void)
{
    OPEN(app);
    Tkc *tk = app->tk;
    if (!ready_frame(app)) {
        app_test_shared_end();
        return;
    }
    CHECK(data_unchanged(app));
    for (size_t i = 0; i < sizeof WORST / sizeof WORST[0]; i++) {
        const Worst *w = &WORST[i];
        const char *name = w->entry ? w->entry : w->key;
        TKC(tk, app->workspaces, "select", app->ws_char);
        tkc_update(tk);
        if (w->entry) invoke_named(app, w->entry);
        else CHECK(app_press_key(app, w->key, w->on_canvas ? app->canvas : ".", 0));
        bool unchanged = data_unchanged(app);
        CHECK(unchanged);
        if (!unchanged) fprintf(stderr, "app_cannot: %s changed data from the Character workspace\n", name);
        CHECK_STR_EQ(selected_ws(app), app->ws_char);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), w->why);
        CHECK_STR_EQ(app_output_last(app), w->why);
        CHECK(way_shown(app));
        CHECK_STR_EQ(way_label(app), "Go to the Move workspace");
        TKC(tk, app->cannot_btn, "invoke");
        CHECK_STR_EQ(selected_ws(app), app->ws_move);
        CHECK(!way_shown(app));
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Workspace: Move.");
        CHECK(data_unchanged(app));
    }
    app_test_shared_end();
}

/* The same commands on the Move workspace act as before: one undo step each. */
static void test_on_the_move_workspace_the_edits_act(void)
{
    OPEN(app);
    Tkc *tk = app->tk;
    if (!ready_frame(app)) {
        app_test_shared_end();
        return;
    }
    static const char *const entries[] = {"box_move_Left", "box_resize_Right", "dup_frame"};
    for (size_t i = 0; i < sizeof entries / sizeof entries[0]; i++) {
        size_t depth = app->undo_stack.n;
        app->box_burst.active = false; /* each nudge its own step */
        invoke_named(app, entries[i]);
        CHECK_INT_EQ(app->undo_stack.n, depth + 1);
        CHECK(!way_shown(app));
    }
    CHECK(app_press_key(app, "Right", app->canvas, 0));
    CHECK(!way_shown(app));
    CHECK_STR_EQ(selected_ws(app), app->ws_move);
    (void)tk;
    app_test_shared_end();
}

typedef struct {
    const char *entry;
    const char *why;
} Hidden;

static const Hidden HIDDEN[] = {
    {"play", "Play / Pause works on the move on show of the Move workspace."},
    {"frame_back", "Frame back works on the frame strip of the Move workspace."},
    {"frame_fwd", "Frame forward works on the frame strip of the Move workspace."},
    {"frame_first", "First frame works on the frame strip of the Move workspace."},
    {"frame_last", "Last frame works on the frame strip of the Move workspace."},
    {"state_prev", "Previous state works on the move on show of the Move workspace."},
    {"state_next", "Next state works on the move on show of the Move workspace."},
    {"tree_pick", "Select Move works on the move tree of the Move workspace."},
    {"tree_fold", "Fold Row works on the move tree of the Move workspace."},
    {"tree_unfold", "Unfold Row works on the move tree of the Move workspace."},
    {"zoom_in", "Zoom In works on the drawing of the Move workspace."},
    {"zoom_out", "Zoom Out works on the drawing of the Move workspace."},
    {"center", "Center View works on the drawing of the Move workspace."},
    {"layer_3", "Toggle Layer works on the drawing of the Move workspace."},
    {"box_next", "Next Box works on a frame of the Move workspace."},
    {"box_prev", "Previous Box works on a frame of the Move workspace."},
};

/* What the hidden Move workspace shows: the frame, the zoom, the layers, the box, playback. */
typedef struct {
    int64_t frame, zoom;
    bool playing;
    const char *slot;
    char layers[8];
} MoveView;

static MoveView move_view(App *app)
{
    MoveView v = {.frame = app->current_frame_idx, .playing = app->is_playing, .slot = app->selected_box_slot};
    tkc_var_get_int(app->tk, app->var_zoom, &v.zoom);
    for (int i = 0; i < 8; i++) v.layers[i] = tkc_var_get(app->tk, app->var_show_layer[i])[0];
    return v;
}

static bool same_view(const MoveView *a, const MoveView *b)
{
    return a->frame == b->frame && a->zoom == b->zoom && a->playing == b->playing && a->slot == b->slot &&
           !memcmp(a->layers, b->layers, sizeof a->layers);
}

/* Each command that shows or steps something of the Move workspace, from the Character workspace: nothing of the hidden
 * workspace changes, the reason, the way; after the press the Move workspace is on show and the command has run. */
static void test_a_view_command_on_another_workspace_waits_for_the_move_workspace(void)
{
    OPEN(app);
    Tkc *tk = app->tk;
    if (!ready_frame(app)) {
        app_test_shared_end();
        return;
    }
    MoveView start = move_view(app);
    for (size_t i = 0; i < sizeof HIDDEN / sizeof HIDDEN[0]; i++) {
        const Hidden *h = &HIDDEN[i];
        TKC(tk, app->workspaces, "select", app->ws_char);
        tkc_update(tk);
        MoveView before = move_view(app);
        invoke_named(app, h->entry);
        MoveView after = move_view(app);
        bool same = same_view(&before, &after);
        CHECK(same);
        if (!same) fprintf(stderr, "app_cannot: %s changed the hidden Move workspace\n", h->entry);
        CHECK_STR_EQ(selected_ws(app), app->ws_char);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), h->why);
        CHECK(way_shown(app));
        CHECK_STR_EQ(way_label(app), "Go to the Move workspace");
        TKC(tk, app->cannot_btn, "invoke");
        CHECK_STR_EQ(selected_ws(app), app->ws_move);
        CHECK(!way_shown(app));
        MoveView ran = move_view(app);
        if (!strcmp(h->entry, "play")) {
            CHECK(ran.playing); /* the press went there and played */
            app_stop_play(app);
        } else if (!strcmp(h->entry, "frame_fwd") || !strcmp(h->entry, "frame_last")) {
            CHECK(ran.frame != before.frame);
        } else if (!strcmp(h->entry, "zoom_in")) {
            CHECK_INT_EQ(ran.zoom, before.zoom + 1);
        } else if (!strcmp(h->entry, "zoom_out")) {
            CHECK_INT_EQ(ran.zoom, before.zoom - 1);
        } else if (!strcmp(h->entry, "box_next") || !strcmp(h->entry, "box_prev")) {
            CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Selected "));
        } else if (!strcmp(h->entry, "layer_3")) {
            CHECK(same_view(&before, &ran)); /* an edit of the view with a number: the modder presses it again */
            CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Workspace: Move.");
        }
        CHECK(data_unchanged(app));
    }
    tkc_var_set_int(tk, app->var_zoom, start.zoom); /* the view as it was: the zoom and the box */
    app->selected_box_slot = start.slot;
    app_test_shared_end();
}

/* The first slot of the frame with no box, the pushbox apart; NULL for none */
static const char *empty_slot(App *app)
{
    FrameBox *fb = app_get_frame_box(app, app_current_frame(app)->box);
    for (int i = 0; i < 7; i++)
        if ((app_get_slot_raw(app, fb, APP_BOX_SLOT_ORDER[i]) & 0x1FFF) == 0) return APP_BOX_SLOT_ORDER[i];
    return NULL;
}

/* Remove Box and Move Box on a slot with no box keep their words and gain the way: the frame's first box, and Add. */
static void test_a_slot_with_no_box_offers_a_box(void)
{
    OPEN(app);
    Tkc *tk = app->tk;
    if (!ready_frame(app)) {
        app_test_shared_end();
        return;
    }
    const char *slot = empty_slot(app);
    CHECK(slot != NULL);
    const char *slots[8];
    size_t n = app_frame_slots(app, slots);
    CHECK(n >= 2 && strcmp(slots[0], "push_box"));
    if (!slot || n < 2) {
        app_test_shared_end();
        return;
    }
    char why[96], way[64];

    app->selected_box_slot = slot;
    invoke_named(app, "box_delete");
    snprintf(why, sizeof why, "%s has no box on this frame.", slot);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), why);
    snprintf(way, sizeof way, "Select %s", slots[0]);
    CHECK(way_shown(app));
    CHECK_STR_EQ(way_label(app), way);
    CHECK(data_unchanged(app));
    TKC(tk, app->cannot_btn, "invoke");
    CHECK_STR_EQ(app->selected_box_slot, slots[0]);
    CHECK(data_unchanged(app)); /* selected, not removed: the modder presses Remove again */

    app->selected_box_slot = slot;
    invoke_named(app, "box_move_Left");
    snprintf(why, sizeof why, "%s has no box on this frame: Insert adds one.", slot);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), why);
    snprintf(way, sizeof way, "Add %s", slot);
    CHECK_STR_EQ(way_label(app), way);
    CHECK(data_unchanged(app));
    TKC(tk, app->cannot_btn, "invoke");
    CGFrame *fr = app_current_frame(app);
    HitBox *hb = NULL;
    CHECK(fr && app_resolve_box_for_slot(app, app_get_frame_box(app, fr->box), slot, &hb) > 0 && hb);
    CHECK_INT_EQ(app->undo_stack.n, 1); /* the press added the box, as Insert does */
    app_test_shared_end();
}

/* With no frame or no animation on show, a command says so and offers the move tree's search. */
static void test_nothing_on_show_offers_the_move_tree(void)
{
    OPEN(app);
    Tkc *tk = app->tk;
    if (!ready_frame(app)) {
        app_test_shared_end();
        return;
    }
    __typeof__(app->current_seq) seq = app->current_seq;
    app->current_seq = NULL;
    invoke_named(app, "dup_frame");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Duplicate Frame needs a move on show: pick one in the move tree.");
    CHECK_STR_EQ(way_label(app), "Find a move");
    CHECK(data_unchanged(app));
    app->current_seq = seq;
    TKC(tk, app->cannot_btn, "invoke");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Find: type to narrow the move tree, Esc clears the search.");
    CHECK(!way_shown(app));

    const ActionEntry *action = app->current_action;
    app->current_action = NULL;
    invoke_named(app, "discard");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Discard Action needs a move on show: pick one in the move tree.");
    CHECK(way_shown(app));
    CHECK(data_unchanged(app));
    app->current_action = action;
    app_cannot_clear(app);
    app_test_shared_end();
}

/* Go to Move of Attack Row keeps its words and gains the way: to the Tables workspace, then a row selected. Neither
 * way jumps: the modder sees the row first, and Go to Move then goes. */
static void test_go_to_move_of_attack_row_offers_the_tables_and_a_row(void)
{
    OPEN(app);
    Tkc *tk = app->tk;
    CHECK(app->attack_table != NULL);
    if (!app->attack_table) {
        app_test_shared_end();
        return;
    }
    TKC(tk, app->workspaces, "select", app->ws_move);
    tkc_update(tk);
    invoke_named(app, "attack_goto");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Go to Move: select an attack row in the Tables workspace first.");
    CHECK_STR_EQ(way_label(app), "Go to the Tables workspace");
    TKC(tk, app->cannot_btn, "invoke");
    CHECK_STR_EQ(selected_ws(app), app->ws_gauge);
    CHECK(!way_shown(app));

    movelist_table_select_key(app->attack_table, NULL, false);
    CHECK(app_press_key(app, "Control-Return", ".", 0));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Go to Move: select an attack row first.");
    CHECK_STR_EQ(way_label(app), "Select the first row");
    TKC(tk, app->cannot_btn, "invoke");
    CHECK(movelist_table_selected_key(app->attack_table) != NULL);
    CHECK_STR_EQ(selected_ws(app), app->ws_gauge);

    invoke_named(app, "attack_goto");
    CHECK_STR_EQ(selected_ws(app), app->ws_move);
    CHECK(!way_shown(app));
    app_test_shared_end();
}

void suite_app_cannot(void)
{
    test_an_edit_on_another_workspace_changes_nothing_and_offers_the_move_workspace();
    test_on_the_move_workspace_the_edits_act();
    test_a_view_command_on_another_workspace_waits_for_the_move_workspace();
    test_a_slot_with_no_box_offers_a_box();
    test_nothing_on_show_offers_the_move_tree();
    test_go_to_move_of_attack_row_offers_the_tables_and_a_row();
    app_test_shared_close();
}
