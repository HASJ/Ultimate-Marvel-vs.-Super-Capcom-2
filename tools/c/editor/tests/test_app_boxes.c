/* Suite app_boxes: the hitbox editor bar, slot/flag/lift/coord controls, and the box, layer and zoom keys
 * (editor/app_boxes.c and app_canvas.c's layer/zoom keys), on withdrawn roots with no main loop.
 *
 * Ports:
 *   - tools/move_editor/test_editor.py: MoveEditorVerificationTests
 *     (test_07_gui_smoke_and_hitbox_drag [box part], test_12_throw_prox_box_is_labelled_and_not_active [box part]);
 *   - tools/move_editor/test_keyboard2.py: BoxKeyTests (all 16 methods);
 *   - tools/move_editor/test_form_round_trip.py: FrameAndBoxFormTests (test_box_flag_words_survive_the_form,
 *     test_the_throw_box_and_body3_controls_still_apply) and LiftTests
 *     (test_lift_word_survives_the_form_and_edits_apply, test_the_note_follows_the_frame,
 *      test_lift_edit_undoes_and_clones_a_shared_row, test_lift_number_waits_for_the_box,
 *      test_lift_spinbox_calls_the_waiting_handler);
 *   - Additional tests for slot selection, push stance, frame-box clone, remove keeping row, id table growth,
 *     empty-slot coords and out-of-range pushbox edit;
 *   - an edit of one frame's box changes that frame alone (the user's ruling of 2026-12-14), on Juggernaut's jumping HP,
 *     whose FrameBox 87 eight frames of one animation name. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "constants.h"
#include "field_bits.h"
#include "test.h"
#include "tkc.h"
#include "util.h"

void suite_app_boxes(void);

static const AppBoxRect *find_screen_rect(const App *app, const char *slot)
{
    for (size_t i = 0; i < app->box_screen_rects.n; i++) {
        if (!strcmp(app->box_screen_rects.v[i].slot, slot)) return &app->box_screen_rects.v[i];
    }
    return NULL;
}

static char *find_by_text(Tkc *tk, const char *root, const char *class_name, const char *text)
{
    if (TKC_TRY(tk, "winfo", "class", root) && !strcmp(tkc_result(tk), class_name)) {
        if (TKC_TRY(tk, root, "cget", "-text") && !strcmp(tkc_result(tk), text)) return util_xstrdup(root);
    }
    if (!TKC_TRY(tk, "winfo", "children", root)) return NULL;
    StrList children = tkc_result_list(tk);
    char *found = NULL;
    for (size_t i = 0; i < children.n && !found; i++)
        found = find_by_text(tk, children.v[i], class_name, text);
    strlist_free(&children);
    return found;
}

static HitBox *hb_of(App *app, const char *slot)
{
    CGFrame *fr = app_current_frame(app);
    if (!fr) return NULL;
    FrameBox *fb = app_get_frame_box(app, fr->box);
    HitBox *hb = NULL;
    app_resolve_box_for_slot(app, fb, slot ? slot : app->selected_box_slot, &hb);
    return hb;
}

static void clear_stacks(App *app)
{
    for (size_t i = 0; i < app->undo_stack.n; i++) app_snapshot_free(app->undo_stack.v[i]);
    app->undo_stack.n = 0;
    for (size_t i = 0; i < app->redo_stack.n; i++) app_snapshot_free(app->redo_stack.v[i]);
    app->redo_stack.n = 0;
    app->box_burst.active = false;
    app->box_burst.snap = NULL;
}

/* Message-box spy used to verify pushbox info dialogs and non-dialog key refusals. */
typedef struct {
    int count;
    TkcMsgKind kind;
    char title[128];
    char msg[256];
} BoxMsgSpy;

static TkcMsgResult box_msg_hook(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *msg)
{
    BoxMsgSpy *spy = ctx;
    (void)parent;
    spy->count++;
    spy->kind = kind;
    snprintf(spy->title, sizeof spy->title, "%s", title ? title : "");
    snprintf(spy->msg, sizeof spy->msg, "%s", msg ? msg : "");
    return kind == TKC_MSG_YESNOCANCEL ? TKC_MSG_CANCEL : kind == TKC_MSG_YESNO ? TKC_MSG_NO : TKC_MSG_OK;
}

/* ---- Ported from test_editor.py: MoveEditorVerificationTests ---- */

/* MoveEditorVerificationTests.test_07_gui_smoke_and_hitbox_drag (tools/move_editor/test_editor.py:227-253, 260-262) */
static void test_07_gui_smoke_and_hitbox_drag(void)
{
    App *app = app_test_shared_get(0x1E); /* Akuma */
    if (!app) return;
    CHECK_INT_EQ(app->char_id, 0x1E);

    const ActionEntry *sp_act = NULL;
    for (size_t i = 0; i < app->filtered_actions.n; i++) {
        if (app->filtered_actions.v[i]->group == 21) {
            sp_act = app->filtered_actions.v[i];
            break;
        }
    }
    CHECK(sp_act != NULL);
    if (sp_act) {
        app_select_action(app, sp_act, true);
        app->selected_box_slot = "atck_box";
        app_add_box_to_slot(app);
        app_redraw_canvas(app);
        const AppBoxRect *rect = find_screen_rect(app, "atck_box");
        CHECK(rect != NULL);
        if (rect) {
            double x1 = rect->x1, ym = (rect->y0 + rect->y1) / 2.0;
            app_on_canvas_lpress(app, x1, ym);
            CHECK(app->drag_mode != NULL && !strcmp(app->drag_mode, "e"));
            app_on_canvas_ldrag(app, x1 + 15.0, ym);
            app_on_canvas_lrelease(app);
        }
    }

    CHECK(app_test_load_char(app, 0x34)); /* Sentinel */
    CHECK_INT_EQ(app->char_id, 0x34);
    app_stop_play(app);
    app_test_shared_end();
}

/* MoveEditorVerificationTests.test_12_throw_prox_box_is_labelled_and_not_active
 * (tools/move_editor/test_editor.py:439-456, box part) */
static void test_12_throw_prox_box_is_labelled_and_not_active(void)
{
    App *app = app_test_shared_get(0x05); /* Strider Hiryu */
    if (!app) return;
    CHECK(app_jump_to_state(app, 21, 0, false));
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
    tkc_var_set(app->tk, app->var_hb_slot, "atck_box2");
    app_sync_hitbox_fields_to_ui(app);

    const char *disp = tkc_var_get(app->tk, app->var_hb_slot_disp);
    CHECK(strstr(disp, "THROW/PROX") != NULL);
    CHECK(strstr(disp, "not a hitbox") != NULL);
    CHECK(app->cb_hb_slot != NULL);
    if (app->cb_hb_slot) {
        TKC(app->tk, app->cb_hb_slot, "cget", "-values");
        CHECK(strstr(tkc_result(app->tk), "THROW/PROX") != NULL);
    }
    CHECK(tkc_var_get(app->tk, app->var_hb_slot_note)[0] != '\0');
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (fr) CHECK(!app_has_attack_hitbox(app_get_frame_box(app, fr->box)));
    app_test_shared_end();
}

/* ---- Ported from test_keyboard2.py: BoxKeyTests (all 16 methods) ---- */

static bool box_key_setup(App *app)
{
    TKC(app->tk, app->workspaces, "select", app->ws_move);
    tkc_var_set(app->tk, app->var_face_right, "1");
    app->box_burst.active = false;
    app->box_burst.snap = NULL;
    for (size_t ai = 0; ai < app->char_data->actions.n; ai++) {
        const ActionEntry *a = &app->char_data->actions.v[ai];
        SmapVal sv;
        if (!a->seq_name || !smap_get(&app->char_data->sequences, a->seq_name, &sv)) continue;
        size_t nf = 0;
        CGFrame **frs = c_data_seq_frames(sv.p, &nf);
        for (size_t fi = 0; fi < nf; fi++) {
            FrameBox *fb = app_get_frame_box(app, frs[fi]->box);
            if ((fb->atck_box & CONST_BOX_MASK) > 0 && (fb->body_box0 & CONST_BOX_MASK) > 0) {
                free(frs);
                if (!app_jump_to_state(app, a->group, a->anim_idx, false)) return false;
                app->current_frame_idx = (int64_t)fi;
                app->selected_box_slot = "atck_box";
                tkc_var_set(app->tk, app->var_hb_slot, "atck_box");
                clear_stacks(app);
                app->drag_cloned_done = false;
                return true;
            }
        }
        free(frs);
    }
    return false;
}

/* BoxKeyTests.test_tab_and_shift_tab_cycle_the_boxes_of_the_frame (tools/move_editor/test_keyboard2.py) */
static void test_tab_and_shift_tab_cycle_the_boxes_of_the_frame(App *app)
{
    CHECK(box_key_setup(app));
    const char *slots[8];
    size_t n = app_frame_slots(app, slots);
    CHECK(n >= 3);
    bool has_push = false;
    for (size_t i = 0; i < n; i++)
        if (!strcmp(slots[i], "push_box")) has_push = true;
    CHECK(has_push);
    CHECK_STR_EQ(slots[0], "atck_box");

    CHECK(app_press_key(app, "Tab", app->canvas, 0));
    CHECK_STR_EQ(app->selected_box_slot, slots[1]);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_hb_slot), slots[1]);
    CHECK(app_press_key(app, "Shift-Tab", app->canvas, 0));
    CHECK_STR_EQ(app->selected_box_slot, slots[0]);
    CHECK(app_press_key(app, "Shift-Tab", app->canvas, 0));
    CHECK_STR_EQ(app->selected_box_slot, slots[n - 1]);
    CHECK(app_press_key(app, "Tab", app->canvas, 0));
    CHECK_STR_EQ(app->selected_box_slot, slots[0]);
}

/* BoxKeyTests.test_arrows_move_the_box_one_unit_in_the_screen_direction (tools/move_editor/test_keyboard2.py) */
static void test_arrows_move_the_box_one_unit_in_the_screen_direction(App *app)
{
    CHECK(box_key_setup(app));
    HitBox *hb = hb_of(app, NULL);
    CHECK(hb != NULL);
    int64_t x0 = hb->x, y0 = hb->y;
    CHECK(app_press_key(app, "Right", app->canvas, 0));
    CHECK_INT_EQ(hb_of(app, NULL)->x, x0 - 1);
    CHECK_INT_EQ(hb_of(app, NULL)->y, y0);
    CHECK(app_press_key(app, "Down", app->canvas, 0));
    CHECK_INT_EQ(hb_of(app, NULL)->y, y0 + 1);
    CHECK(app_press_key(app, "Left", app->canvas, 0));
    CHECK(app_press_key(app, "Up", app->canvas, 0));
    CHECK_INT_EQ(hb_of(app, NULL)->x, x0);
    CHECK_INT_EQ(hb_of(app, NULL)->y, y0);
    tkc_var_set(app->tk, app->var_face_right, "0");
    CHECK(app_press_key(app, "Right", app->canvas, 0));
    CHECK_INT_EQ(hb_of(app, NULL)->x, x0 + 1);
}

/* BoxKeyTests.test_shift_arrows_move_eight_units (tools/move_editor/test_keyboard2.py) */
static void test_shift_arrows_move_eight_units(App *app)
{
    CHECK(box_key_setup(app));
    int64_t y0 = hb_of(app, NULL)->y;
    CHECK(app_press_key(app, "Down", app->canvas, 1u));
    CHECK_INT_EQ(hb_of(app, NULL)->y, y0 + 8);
}

/* BoxKeyTests.test_the_pushbox_moves_with_the_inverted_y (tools/move_editor/test_keyboard2.py) */
static void test_the_pushbox_moves_with_the_inverted_y(App *app)
{
    CHECK(box_key_setup(app));
    app->selected_box_slot = "push_box";
    int64_t y0 = hb_of(app, NULL)->y;
    CHECK(app_press_key(app, "Down", app->canvas, 0));
    CHECK_INT_EQ(hb_of(app, NULL)->y, y0 - 1);
}

/* BoxKeyTests.test_alt_arrows_resize_by_half_width_and_half_height (tools/move_editor/test_keyboard2.py) */
static void test_alt_arrows_resize_by_half_width_and_half_height(App *app)
{
    CHECK(box_key_setup(app));
    HitBox *hb = hb_of(app, NULL);
    int64_t w0 = hb->w, h0 = hb->h;
    CHECK(app_press_key(app, "<Alt-Right>", app->canvas, 0));
    CHECK_INT_EQ(hb_of(app, NULL)->w, w0 + 1);
    CHECK(app_press_key(app, "<Alt-Left>", app->canvas, 0));
    CHECK_INT_EQ(hb_of(app, NULL)->w, w0);
    CHECK(app_press_key(app, "<Alt-Down>", app->canvas, 0));
    CHECK_INT_EQ(hb_of(app, NULL)->h, h0 + 1);
    CHECK(app_press_key(app, "<Alt-Up>", app->canvas, 0));
    CHECK_INT_EQ(hb_of(app, NULL)->h, h0);
    CHECK(app_press_key(app, "<Alt-Right>", app->canvas, 1u));
    CHECK_INT_EQ(hb_of(app, NULL)->w, w0 + 8);
}

/* BoxKeyTests.test_a_box_cannot_be_resized_below_one (tools/move_editor/test_keyboard2.py) */
static void test_a_box_cannot_be_resized_below_one(App *app)
{
    CHECK(box_key_setup(app));
    app_test_clock_set(100.0);
    app_test_clock_step(0.01);
    /* Shift+Alt shrinks by 8 a press: the presses that reach 1 (each redraws the whole canvas), then 5 into the clamp */
    int64_t w0 = hb_of(app, NULL)->w, h0 = hb_of(app, NULL)->h;
    for (int64_t i = 0; i <= w0 / 8 + 1 && hb_of(app, NULL)->w > 1; i++) app_press_key(app, "<Alt-Left>", app->canvas, 1u);
    CHECK_INT_EQ(hb_of(app, NULL)->w, 1);
    for (int i = 0; i < 5; i++) {
        app_press_key(app, "<Alt-Left>", app->canvas, 1u);
        CHECK_INT_EQ(hb_of(app, NULL)->w, 1);
    }
    for (int64_t i = 0; i <= h0 / 8 + 1 && hb_of(app, NULL)->h > 1; i++) app_press_key(app, "<Alt-Up>", app->canvas, 1u);
    CHECK_INT_EQ(hb_of(app, NULL)->h, 1);
    for (int i = 0; i < 5; i++) {
        app_press_key(app, "<Alt-Up>", app->canvas, 1u);
        CHECK_INT_EQ(hb_of(app, NULL)->h, 1);
        CHECK_INT_EQ(hb_of(app, NULL)->w, 1);
    }
}

/* BoxKeyTests.test_a_burst_of_arrow_presses_is_one_undo_step (tools/move_editor/test_keyboard2.py) */
static void test_a_burst_of_arrow_presses_is_one_undo_step(App *app)
{
    CHECK(box_key_setup(app));
    app_test_clock_set(100.0);
    app_test_clock_step(0.05);
    int64_t x0 = hb_of(app, NULL)->x;
    for (int i = 0; i < 12; i++) app_press_key(app, "Right", app->canvas, 0);
    CHECK_INT_EQ(hb_of(app, NULL)->x, x0 - 12);
    CHECK_INT_EQ(app->undo_stack.n, 1);
    app_undo(app);
    CHECK_INT_EQ(hb_of(app, "atck_box")->x, x0);
    CHECK_INT_EQ(app->undo_stack.n, 0);
    app_redo(app);
    CHECK_INT_EQ(hb_of(app, "atck_box")->x, x0 - 12);
}

/* BoxKeyTests.test_a_different_kind_of_edit_or_a_pause_starts_a_new_undo_step (tools/move_editor/test_keyboard2.py) */
static void test_a_different_kind_of_edit_or_a_pause_starts_a_new_undo_step(App *app)
{
    CHECK(box_key_setup(app));
    app_test_clock_set(200.0);
    app_test_clock_step(0.0);
    app_press_key(app, "Right", app->canvas, 0);
    app_press_key(app, "<Alt-Right>", app->canvas, 0);
    CHECK_INT_EQ(app->undo_stack.n, 2);
    app_test_clock_set(205.0);
    app_press_key(app, "<Alt-Right>", app->canvas, 0);
    CHECK_INT_EQ(app->undo_stack.n, 3);
}

/* BoxKeyTests.test_arrow_keys_mark_the_character_unsaved (tools/move_editor/test_keyboard2.py) */
static void test_arrow_keys_mark_the_character_unsaved(App *app)
{
    CHECK(box_key_setup(app));
    app->dirty_data = false;
    app_press_key(app, "Left", app->canvas, 0);
    CHECK(app->dirty_data);
    StrList areas = app_unsaved_areas(app);
    bool has_cd = false;
    for (size_t i = 0; i < areas.n; i++)
        if (!strcmp(areas.v[i], "character data")) has_cd = true;
    strlist_free(&areas);
    CHECK(has_cd);
    app->dirty_data = false;
}

/* BoxKeyTests.test_arrows_clone_a_shared_box_like_a_drag_does (tools/move_editor/test_keyboard2.py) */
static void test_arrows_clone_a_shared_box_like_a_drag_does(App *app)
{
    CHECK(box_key_setup(app));
    tkc_var_set(app->tk, app->var_clone_shared, "1");
    FrameBox *fb = app_get_frame_box(app, app_current_frame(app)->box);
    int64_t idx = fb->atck_box & CONST_BOX_MASK;
    IntVec u1 = c_data_count_hit_box_users(app->char_data, idx);
    size_t users = u1.n;
    VEC_FREE(&u1);
    int64_t x0 = hb_of(app, NULL)->x;
    app_press_key(app, "Right", app->canvas, 0);
    FrameBox *fb2 = app_get_frame_box(app, app_current_frame(app)->box);
    int64_t idx2 = fb2->atck_box & CONST_BOX_MASK;
    if (users > 1) {
        CHECK(idx2 != idx);
        IntVec u2 = c_data_count_hit_box_users(app->char_data, idx);
        CHECK_INT_EQ(u2.n, users - 1);
        VEC_FREE(&u2);
    }
    CHECK_INT_EQ(hb_of(app, NULL)->x, x0 - 1);
}

/* BoxKeyTests.test_delete_removes_the_selected_box_and_undo_brings_it_back (tools/move_editor/test_keyboard2.py) */
static void test_delete_removes_the_selected_box_and_undo_brings_it_back(App *app)
{
    CHECK(box_key_setup(app));
    FrameBox *fb = app_get_frame_box(app, app_current_frame(app)->box);
    CHECK((app_get_slot_raw(app, fb, "atck_box") & CONST_BOX_MASK) > 0);
    CHECK(app_press_key(app, "Delete", app->canvas, 0));
    fb = app_get_frame_box(app, app_current_frame(app)->box);
    CHECK_INT_EQ(app_get_slot_raw(app, fb, "atck_box") & CONST_BOX_MASK, 0);
    app_undo(app);
    fb = app_get_frame_box(app, app_current_frame(app)->box);
    CHECK((app_get_slot_raw(app, fb, "atck_box") & CONST_BOX_MASK) > 0);
}

/* BoxKeyTests.test_delete_on_the_pushbox_or_an_empty_slot_changes_nothing (tools/move_editor/test_keyboard2.py) */
static void test_delete_on_the_pushbox_or_an_empty_slot_changes_nothing(App *app)
{
    CHECK(box_key_setup(app));
    BoxMsgSpy spy = {0};
    tkc_set_msg_hook(app->tk, box_msg_hook, &spy);
    app->selected_box_slot = "push_box";
    size_t n = app->undo_stack.n;
    CHECK(app_press_key(app, "Delete", app->canvas, 0));
    CHECK_INT_EQ(spy.count, 0);
    CHECK_INT_EQ(app->undo_stack.n, n);
    CHECK(strstr(tkc_var_get(app->tk, app->var_status), "pushbox") != NULL);

    app->selected_box_slot = "body_box3";
    FrameBox *fb = app_get_frame_box(app, app_current_frame(app)->box);
    if ((app_get_slot_raw(app, fb, "body_box3") & CONST_BOX_MASK) == 0) {
        app_press_key(app, "Delete", app->canvas, 0);
        CHECK_INT_EQ(app->undo_stack.n, n);
    }
    tkc_set_msg_hook(app->tk, app_test_answer_no, NULL);
}

/* BoxKeyTests.test_insert_adds_a_box_in_an_empty_slot_and_undo_removes_it (tools/move_editor/test_keyboard2.py) */
static void test_insert_adds_a_box_in_an_empty_slot_and_undo_removes_it(App *app)
{
    CHECK(box_key_setup(app));
    const char *slot = NULL;
    FrameBox *fb = app_get_frame_box(app, app_current_frame(app)->box);
    for (size_t i = 0; i < 7; i++) {
        if ((app_get_slot_raw(app, fb, APP_BOX_SLOT_ORDER[i]) & CONST_BOX_MASK) == 0) {
            slot = APP_BOX_SLOT_ORDER[i];
            break;
        }
    }
    CHECK(slot != NULL);
    if (slot) {
        app->selected_box_slot = slot;
        CHECK(app_press_key(app, "Insert", app->canvas, 0));
        fb = app_get_frame_box(app, app_current_frame(app)->box);
        CHECK((app_get_slot_raw(app, fb, slot) & CONST_BOX_MASK) > 0);
        CHECK(hb_of(app, slot) != NULL);
        app_undo(app);
        fb = app_get_frame_box(app, app_current_frame(app)->box);
        CHECK_INT_EQ(app_get_slot_raw(app, fb, slot) & CONST_BOX_MASK, 0);
    }
}

/* BoxKeyTests.test_number_keys_toggle_the_layers_in_the_layer_bar_order (tools/move_editor/test_keyboard2.py) */
static void test_number_keys_toggle_the_layers_in_the_layer_bar_order(App *app)
{
    CHECK(box_key_setup(app));
    for (int n = 1; n <= 8; n++) {
        char spec[16];
        snprintf(spec, sizeof spec, "Key-%d", n);
        CHECK(tkc_var_get_bool(app->tk, app->var_show_layer[n - 1]));
        CHECK(app_press_key(app, spec, app->canvas, 0));
        CHECK(!tkc_var_get_bool(app->tk, app->var_show_layer[n - 1]));
        CHECK(app_press_key(app, spec, app->canvas, 0));
        CHECK(tkc_var_get_bool(app->tk, app->var_show_layer[n - 1]));
    }
    CHECK(!app_press_key(app, "Key-9", app->canvas, 0));
}

/* BoxKeyTests.test_plus_and_minus_zoom_within_the_spinbox_range (tools/move_editor/test_keyboard2.py) */
static void test_plus_and_minus_zoom_within_the_spinbox_range(App *app)
{
    CHECK(box_key_setup(app));
    tkc_var_set_int(app->tk, app->var_zoom, 3);
    CHECK(app_press_key(app, "plus", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_zoom), "4");
    CHECK(app_press_key(app, "KP_Add", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_zoom), "5");
    CHECK(app_press_key(app, "equal", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_zoom), "6");
    CHECK(app_press_key(app, "minus", app->canvas, 0));
    CHECK(app_press_key(app, "KP_Subtract", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_zoom), "4");
    for (int i = 0; i < 20; i++) app_press_key(app, "plus", app->canvas, 0);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_zoom), "8");
    for (int i = 0; i < 20; i++) app_press_key(app, "minus", app->canvas, 0);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_zoom), "1");
    tkc_var_set(app->tk, app->var_zoom, "9223372036854775807");
    CHECK(app_press_key(app, "plus", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_zoom), "8");
    tkc_var_set(app->tk, app->var_zoom, "-9223372036854775808");
    CHECK(app_press_key(app, "minus", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_zoom), "1");
    tkc_var_set_int(app->tk, app->var_zoom, 3);
}

/* BoxKeyTests.test_box_keys_do_nothing_without_a_character (tools/move_editor/test_keyboard2.py) */
static void test_box_keys_do_nothing_without_a_character(App *app)
{
    CHECK(box_key_setup(app));
    CharSourceData *saved = app->char_data;
    app->char_data = NULL;
    static const char *const specs[] = {"Tab", "Left", "<Alt-Left>", "Delete", "Insert"};
    for (size_t i = 0; i < sizeof specs / sizeof specs[0]; i++) app_press_key(app, specs[i], app->canvas, 0);
    app->char_data = saved;
}

/* ---- Ported from test_form_round_trip.py: FrameAndBoxFormTests & LiftTests ---- */

static bool form_case_setup(App *app, bool jump_held)
{
    const ActionEntry *sp = NULL;
    for (size_t i = 0; i < app->filtered_actions.n; i++) {
        if (app->filtered_actions.v[i]->group == 21) {
            sp = app->filtered_actions.v[i];
            break;
        }
    }
    if (!sp) return false;
    app_select_action(app, sp, true);
    tkc_var_set(app->tk, app->var_clone_shared, "0");
    if (jump_held) {
        if (!app_jump_to_state(app, 16, 0, false)) return false;
    }
    return true;
}

static FrameBox *cur_box(App *app)
{
    return &app->char_data->frame_boxes.v[app_current_frame(app)->box];
}

static CGFrame *find_other_frame(App *app, const CGFrame *fr)
{
    size_t it = 0;
    const char *k;
    SmapVal sv;
    while (smap_next(&app->char_data->sequences, &it, &k, &sv)) {
        CharSequence *seq = sv.p;
        for (size_t i = 0; i < seq->items.n; i++) {
            if (seq->items.v[i].kind == SEQ_ITEM_FRAME && !seq->items.v[i].frame.is_ef &&
                &seq->items.v[i].frame != fr)
                return &seq->items.v[i].frame;
        }
    }
    return NULL;
}

/* FrameAndBoxFormTests.test_box_flag_words_survive_the_form (tools/move_editor/test_form_round_trip.py) */
static void test_box_flag_words_survive_the_form(App *app)
{
    CHECK(form_case_setup(app, false));
    FrameBox *fb = cur_box(app);
    for (int64_t hi = 0; hi < 0x10000; hi += 0x2000) {
        fb->atck_box2 = hi | 0x0123;
        fb->body_box3 = hi | 0x0045;
        app_sync_hitbox_fields_to_ui(app);
        app_on_hb_flags_changed(app);
        CHECK_INT_EQ(fb->atck_box2 & 0xFFFF, hi | 0x0123);
        CHECK_INT_EQ(fb->body_box3 & 0xFFFF, hi | 0x0045);
    }
}

/* FrameAndBoxFormTests.test_the_throw_box_and_body3_controls_still_apply (tools/move_editor/test_form_round_trip.py) */
static void test_the_throw_box_and_body3_controls_still_apply(App *app)
{
    CHECK(form_case_setup(app, false));
    FrameBox *fb = cur_box(app);
    fb->atck_box2 = 0x2123;
    fb->body_box3 = 0x8045;
    app_sync_hitbox_fields_to_ui(app);
    tkc_var_set(app->tk, app->var_hb_throw_bit, "1");
    tkc_var_set(app->tk, app->var_hb_body3_type, "0x4000 (Type 6)");
    app_on_hb_flags_changed(app);
    CHECK_INT_EQ(fb->atck_box2 & 0xFFFF, 0xA123);
    CHECK_INT_EQ(fb->body_box3 & 0xFFFF, 0xC045);
}

/* LiftTests.test_lift_word_survives_the_form_and_edits_apply (tools/move_editor/test_form_round_trip.py) */
static void test_lift_word_survives_the_form_and_edits_apply(App *app)
{
    CHECK(form_case_setup(app, true));
    FrameBox *fb = cur_box(app);
    static const int64_t words[] = {0x0000, 0x0001, 0x8000, 0x8060, 0x92FF};
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        fb->catch_box2 = words[i];
        app_sync_hitbox_fields_to_ui(app);
        app_on_hb_flags_changed(app);
        CHECK_INT_EQ(fb->catch_box2 & 0xFFFF, words[i]);
    }
    fb->catch_box2 = 0x8060;
    app_sync_hitbox_fields_to_ui(app);
    CHECK(tkc_var_get_bool(app->tk, app->var_hb_lift_on));
    int64_t lv = 0;
    CHECK(app_intvar_get(app->tk, app->var_hb_lift, &lv));
    CHECK_INT_EQ(lv, 0x60);

    tkc_var_set_int(app->tk, app->var_hb_lift, 0x40);
    app_on_hb_flags_changed(app);
    CHECK_INT_EQ(cur_box(app)->catch_box2 & 0xFFFF, 0x8040);

    tkc_var_set(app->tk, app->var_hb_lift_on, "0");
    app_on_hb_flags_changed(app);
    CHECK_INT_EQ(cur_box(app)->catch_box2 & 0xFFFF, 0x0000);
}

/* LiftTests.test_the_note_follows_the_frame (tools/move_editor/test_form_round_trip.py) */
static void test_the_note_follows_the_frame(App *app)
{
    CHECK(form_case_setup(app, true));
    app_sync_hitbox_fields_to_ui(app);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_hb_lift_note), "");
    const ActionEntry *sp = NULL;
    for (size_t i = 0; i < app->filtered_actions.n; i++) {
        if (app->filtered_actions.v[i]->group == 21) {
            sp = app->filtered_actions.v[i];
            break;
        }
    }
    CHECK(sp != NULL);
    if (sp) {
        app_select_action(app, sp, true);
        app_sync_hitbox_fields_to_ui(app);
        CHECK_STR_EQ(tkc_var_get(app->tk, app->var_hb_lift_note), field_bits_lift_only_first);
    }
}

/* LiftTests.test_lift_edit_undoes_and_clones_a_shared_row (tools/move_editor/test_form_round_trip.py) */
static void test_lift_edit_undoes_and_clones_a_shared_row(App *app)
{
    CHECK(form_case_setup(app, true));
    tkc_var_set(app->tk, app->var_clone_shared, "1");
    CGFrame *fr = app_current_frame(app);
    int64_t old_box = fr->box;
    CGFrame *other = find_other_frame(app, fr);
    CHECK(other != NULL);
    if (other) other->box = old_box;
    int64_t old_word = cur_box(app)->catch_box2;
    app_sync_hitbox_fields_to_ui(app);
    tkc_var_set(app->tk, app->var_hb_lift_on, "1");
    tkc_var_set_int(app->tk, app->var_hb_lift, 0x7E);
    app_on_hb_flags_changed(app);
    CHECK(app_current_frame(app)->box != old_box);
    CHECK_INT_EQ(app->char_data->frame_boxes.v[old_box].catch_box2, old_word);
    CHECK_INT_EQ(cur_box(app)->catch_box2 & 0xFFFF, 0x807E);
    app_undo(app);
    CHECK_INT_EQ(app_current_frame(app)->box, old_box);
}

/* LiftTests.test_lift_number_waits_for_the_box (tools/move_editor/test_form_round_trip.py) */
static void test_lift_number_waits_for_the_box(App *app)
{
    CHECK(form_case_setup(app, true));
    tkc_var_set(app->tk, app->var_clone_shared, "1");
    CGFrame *fr = app_current_frame(app);
    CGFrame *other = find_other_frame(app, fr);
    CHECK(other != NULL);
    if (other) other->box = fr->box;
    cur_box(app)->catch_box2 = 0x0000;
    app_sync_hitbox_fields_to_ui(app);
    CHECK(!tkc_var_get_bool(app->tk, app->var_hb_lift_on));
    app->dirty_data = false;
    int64_t row = app_current_frame(app)->box;
    size_t rows = app->char_data->frame_boxes.n;
    size_t undo_depth = app->undo_stack.n;

    tkc_var_set_int(app->tk, app->var_hb_lift, 0x60);
    app_on_hb_lift_changed(app);
    CHECK_INT_EQ(app_current_frame(app)->box, row);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, rows);
    CHECK_INT_EQ(app->undo_stack.n, undo_depth);
    CHECK(!app->dirty_data);
    int64_t lv = 0;
    CHECK(app_intvar_get(app->tk, app->var_hb_lift, &lv));
    CHECK_INT_EQ(lv, 0x60);
    CHECK_INT_EQ(cur_box(app)->catch_box2 & 0xFFFF, 0x0000);

    tkc_var_set(app->tk, app->var_hb_lift_on, "1");
    app_on_hb_flags_changed(app);
    CHECK_INT_EQ(cur_box(app)->catch_box2 & 0xFFFF, 0x8060);
}

/* LiftTests.test_lift_spinbox_calls_the_waiting_handler (tools/move_editor/test_form_round_trip.py) */
static void test_lift_spinbox_calls_the_waiting_handler(App *app)
{
    CHECK(form_case_setup(app, true));
    char *sp = app_test_find_by_var(app->tk, ".", "TSpinbox", app->var_hb_lift);
    CHECK(sp != NULL);
    if (sp) {
        tkc_var_set(app->tk, app->var_clone_shared, "1");
        for (int lift_on = 0; lift_on < 2; lift_on++) {
            for (int how = 0; how < 2; how++) {
                CGFrame *fr = app_current_frame(app);
                CGFrame *other = find_other_frame(app, fr);
                CHECK(other != NULL);
                if (other) other->box = fr->box;
                int64_t original = lift_on ? 0x8060 : 0x0000;
                cur_box(app)->catch_box2 = original;
                app_sync_hitbox_fields_to_ui(app);
                CHECK_INT_EQ(tkc_var_get_bool(app->tk, app->var_hb_lift_on), lift_on);
                int64_t row = fr->box;
                size_t rows = app->char_data->frame_boxes.n;
                size_t undo_depth = app->undo_stack.n;

                tkc_var_set_int(app->tk, app->var_hb_lift, 0x61);
                if (how == 0) {
                    TKC(app->tk, sp, "cget", "-command");
                    char *cmd = util_xstrdup(tkc_result(app->tk));
                    CHECK(cmd[0] != '\0');
                    TKC(app->tk, cmd);
                    free(cmd);
                } else {
                    AppField *fld = app_field_of(app, sp);
                    CHECK(fld != NULL);
                    if (fld) app_field_commit(fld, "enter");
                }

                CHECK_INT_EQ(app_current_frame(app)->box, lift_on ? (int64_t)rows : row);
                CHECK_INT_EQ(app->char_data->frame_boxes.n, rows + (size_t)lift_on);
                CHECK_INT_EQ(app->undo_stack.n, undo_depth + (size_t)lift_on);
                CHECK_INT_EQ(cur_box(app)->catch_box2 & 0xFFFF, lift_on ? 0x8061 : 0x0000);
                CHECK_INT_EQ(app->char_data->frame_boxes.v[row].catch_box2, original);
            }
        }
        free(sp);
    }
}

/* ---- New tests for app_boxes.c ---- */

static void test_picking_a_slot_selects_it_and_redraws(App *app)
{
    CHECK(box_key_setup(app));
    CHECK(app->cb_hb_slot != NULL);
    TKC(app->tk, app->cb_hb_slot, "current", "2"); /* body_box0 */
    TKC(app->tk, "event", "generate", app->cb_hb_slot, "<<ComboboxSelected>>");
    CHECK_STR_EQ(app->selected_box_slot, "body_box0");
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_hb_slot), "body_box0");
    FrameBox *fb = app_get_frame_box(app, app_current_frame(app)->box);
    HitBox *hb = NULL;
    int64_t idx = app_resolve_box_for_slot(app, fb, "body_box0", &hb);
    int64_t got_id = -1;
    CHECK(app_intvar_get(app->tk, app->var_hb_id, &got_id));
    CHECK_INT_EQ(got_id, idx);
    CHECK(find_screen_rect(app, "body_box0") != NULL);
}

static void test_a_push_stance_change_selects_the_pushbox(App *app)
{
    CHECK(box_key_setup(app));
    char *cb_ps = app_test_find_by_var(app->tk, ".", "TCombobox", app->var_hb_push_stance);
    CHECK(cb_ps != NULL);
    if (cb_ps) {
        TKC(app->tk, cb_ps, "current", "2"); /* 2: Air (254) */
        TKC(app->tk, "event", "generate", cb_ps, "<<ComboboxSelected>>");
        CHECK_INT_EQ(app->selected_push_stance, 2);
        CHECK_STR_EQ(app->selected_box_slot, "push_box");
        CHECK_STR_EQ(tkc_var_get(app->tk, app->var_hb_slot), "push_box");
        int64_t got_id = -1;
        CHECK(app_intvar_get(app->tk, app->var_hb_id, &got_id));
        CHECK_INT_EQ(got_id, (int64_t)CONST_PUSH_BOX_BASE + 2);
        TKC(app->tk, cb_ps, "current", "0"); /* the editor is shared: back to Stand */
        TKC(app->tk, "event", "generate", cb_ps, "<<ComboboxSelected>>");
        free(cb_ps);
    }
}

static void test_clone_makes_a_private_frame_box(App *app)
{
    CHECK(box_key_setup(app));
    char *btn = find_by_text(app->tk, ".", "TButton", "Clone FrameBox");
    CHECK(btn != NULL);
    if (btn) {
        CGFrame *fr = app_current_frame(app);
        int64_t old_fb = fr->box;
        FrameBox orig = app->char_data->frame_boxes.v[old_fb];
        size_t old_n = app->char_data->frame_boxes.n;
        app->dirty_data = false;

        TKC(app->tk, btn, "invoke");
        CHECK_INT_EQ(app->char_data->frame_boxes.n, old_n + 1);
        CHECK_INT_EQ(fr->box, (int64_t)old_n);
        CHECK(app->dirty_data);
        FrameBox copy = app->char_data->frame_boxes.v[fr->box];
        CHECK_INT_EQ(copy.atck_box, orig.atck_box);
        CHECK_INT_EQ(copy.body_box0, orig.body_box0);
        char want[128];
        snprintf(want, sizeof want, "Cloned FrameBox into new row #%lld for current frame.", (long long)old_n);
        CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), want);

        app_undo(app);
        CHECK_INT_EQ(app_current_frame(app)->box, old_fb);
        free(btn);
    }
}

static void test_remove_keeps_the_box_row(App *app)
{
    CHECK(box_key_setup(app));
    char *btn_rem = find_by_text(app->tk, ".", "TButton", "Remove Box");
    char *btn_add = find_by_text(app->tk, ".", "TButton", "Add Box");
    CHECK(btn_rem != NULL && btn_add != NULL);
    if (btn_rem && btn_add) {
        size_t rows_before = app->char_data->hit_boxes.n;
        FrameBox *fb = app_get_frame_box(app, app_current_frame(app)->box);
        HitBox *hb = NULL;
        int64_t idx = app_resolve_box_for_slot(app, fb, "atck_box", &hb);
        CHECK(idx > 0 && hb != NULL);
        HitBox saved = hb ? *hb : (HitBox){0};
        const char *next_slot = (fb->atck_box2 & CONST_BOX_MASK) ? "atck_box2" : "body_box0";

        TKC(app->tk, btn_rem, "invoke");
        CHECK_INT_EQ(app->char_data->hit_boxes.n, rows_before);
        fb = app_get_frame_box(app, app_current_frame(app)->box);
        CHECK_INT_EQ(app_get_slot_raw(app, fb, "atck_box"), 0);
        if (idx > 0 && (uint64_t)idx < app->char_data->hit_boxes.n) {
            const HitBox *remaining = &app->char_data->hit_boxes.v[idx];
            CHECK_INT_EQ(remaining->x, saved.x);
            CHECK_INT_EQ(remaining->w, saved.w);
            CHECK_INT_EQ(remaining->y, saved.y);
            CHECK_INT_EQ(remaining->h, saved.h);
        }
        /* app.py:3021-3029, 3884-3887 selects the next populated slot before formatting the status. */
        CHECK_STR_EQ(app->selected_box_slot, next_slot);
        CHECK_STR_EQ(tkc_var_get(app->tk, app->var_hb_slot), next_slot);
        char want[128];
        snprintf(want, sizeof want, "Cleared %s on FrameBox #%lld.", next_slot, (long long)app_current_frame(app)->box);
        CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), want);

        /* Pushbox refuses Add and Remove via tkc_msg_info */
        BoxMsgSpy spy = {0};
        tkc_set_msg_hook(app->tk, box_msg_hook, &spy);
        app->selected_box_slot = "push_box";
        TKC(app->tk, btn_add, "invoke");
        CHECK_INT_EQ(spy.count, 1);
        CHECK_STR_EQ(spy.title, "Pushbox");
        CHECK_STR_EQ(spy.msg, "Pushbox slots (252..255) always exist; edit its coordinates directly.");
        TKC(app->tk, btn_rem, "invoke");
        CHECK_INT_EQ(spy.count, 2);
        CHECK_STR_EQ(spy.title, "Pushbox");
        CHECK_STR_EQ(spy.msg, "Pushbox cannot be removed; set w=0, h=0 if needed.");
        tkc_set_msg_hook(app->tk, app_test_answer_no, NULL);
    }
    free(btn_rem);
    free(btn_add);
}

static void test_an_id_past_the_table_grows_the_rows_up_to_8191(App *app)
{
    CHECK(box_key_setup(app));
    char *sp = app_test_find_by_var(app->tk, ".", "TSpinbox", app->var_hb_id);
    CHECK(sp != NULL);
    if (sp) {
        AppField *fld = app_field_of(app, sp);
        CHECK(fld != NULL);
        if (fld) {
            size_t before = app->char_data->hit_boxes.n;
            int64_t target = (int64_t)before + 5;
            tkc_var_set_int(app->tk, app->var_hb_id, target);
            app_field_commit(fld, "enter");
            CHECK_INT_EQ(app->char_data->hit_boxes.n, (size_t)target + 1);
            FrameBox *fb = app_get_frame_box(app, app_current_frame(app)->box);
            CHECK_INT_EQ(app_get_slot_raw(app, fb, "atck_box") & CONST_BOX_MASK, target);
            CHECK_INT_EQ(app->char_data->hit_boxes.v[target].w, 0);

            tkc_var_set_int(app->tk, app->var_hb_id, 8191);
            app_field_commit(fld, "enter");
            CHECK_INT_EQ(app->char_data->hit_boxes.n, 8192);
            fb = app_get_frame_box(app, app_current_frame(app)->box);
            CHECK_INT_EQ(app_get_slot_raw(app, fb, "atck_box") & CONST_BOX_MASK, 8191);
        }
        free(sp);
    }
}

static void test_coords_on_an_empty_slot_change_nothing(App *app)
{
    CHECK(box_key_setup(app));
    /* Clear atck_box so the slot is empty */
    FrameBox *fb = app_get_frame_box(app, app_current_frame(app)->box);
    const int64_t atck_raw = app_get_slot_raw(app, fb, "atck_box");
    app_set_slot_raw(app, fb, "atck_box", 0);
    app->selected_box_slot = "atck_box";
    app->dirty_data = false;
    clear_stacks(app);

    char *sp_x = app_test_find_by_var(app->tk, ".", "TSpinbox", app->var_hb_x);
    CHECK(sp_x != NULL);
    if (sp_x) {
        AppField *fld = app_field_of(app, sp_x);
        CHECK(fld != NULL);
        if (fld) {
            tkc_var_set_int(app->tk, app->var_hb_x, 42);
            app_field_commit(fld, "enter");
            CHECK_INT_EQ(app->undo_stack.n, 0);
            CHECK(!app->dirty_data);
        }
        free(sp_x);
    }
    app_set_slot_raw(app, fb, "atck_box", atck_raw); /* the raw edit is not on the undo stack: put it back by hand */
}

static void test_a_pushbox_edit_past_the_table_changes_nothing(App *app)
{
    CHECK(box_key_setup(app));
    app->selected_box_slot = "push_box";
    app->selected_push_stance = 0;
    /* Cut hit_boxes below PUSH_BOX_BASE + stance (252) */
    CHECK(app->char_data->hit_boxes.n > 10);
    const size_t boxes_n = app->char_data->hit_boxes.n;
    app->char_data->hit_boxes.n = 10;
    app->dirty_data = false;
    clear_stacks(app);

    char *sp_x = app_test_find_by_var(app->tk, ".", "TSpinbox", app->var_hb_x);
    CHECK(sp_x != NULL);
    if (sp_x) {
        AppField *fld = app_field_of(app, sp_x);
        CHECK(fld != NULL);
        if (fld) {
            tkc_var_set_int(app->tk, app->var_hb_x, 15);
            app_field_commit(fld, "enter");
            CHECK_INT_EQ(app->undo_stack.n, 0);
            CHECK(!app->dirty_data);
            CHECK_INT_EQ(app->char_data->hit_boxes.n, 10);
        }
        free(sp_x);
    }
    app->char_data->hit_boxes.n = boxes_n; /* the rows are still there: cut only by the test */
}

/* Runs one test on the suite's editor showing character id, then hands the editor back (app_test_shared_end). The
 * viewer's clone and facing options go back to their defaults, because some tests set them. */
/* A box edit that cannot run says why in the status line and the Output pane (it went only to stderr before): a
 * switch holding no yes/no value, and a frame whose FrameBox is not in the table. */
static void test_a_box_edit_that_cannot_run_reports_why(App *app)
{
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (!fr) return;
    app->selected_box_slot = APP_BOX_SLOT_ORDER[0];
    tkc_var_set(app->tk, app->var_clone_shared, "maybe");
    app_add_box_to_slot(app);
    app_test_check_reported(app, "Expected a yes/no value but got \"maybe\"");
    tkc_var_set(app->tk, app->var_clone_shared, "1");

    int64_t box = fr->box;
    int64_t bad = (int64_t)app->char_data->frame_boxes.n + 7;
    fr->box = bad;
    app_add_box_to_slot(app);
    fr->box = box;
    char want[96];
    snprintf(want, sizeof want, "Box not added: the frame's FrameBox #%lld is not in the table", (long long)bad);
    app_test_check_reported(app, want);
}

/* ---- an edit changes the frame on show only ---- */

/* Juggernaut's jumping HP (pl29_jump_p_02) names FrameBox 87 on its frames 3 to 10 and nowhere else. */
enum { JUG_FB = 87, JUG_FIRST = 3, JUG_LAST = 10, JUG_AT = 5 };

typedef struct {
    int64_t base;     /* the strip block of the state's first frame */
    const char *slot; /* the first slot of row 87 that holds a box */
    int64_t raw, hb;  /* that slot's word and HitBox ID */
    HitBox box;       /* that HitBox's numbers */
    size_t n_fb, n_hb;
} Jug;

static int64_t jug_frame_box(App *app, int64_t block)
{
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    int64_t box = block >= 0 && (size_t)block < n ? frs[block]->box : -1;
    free(frs);
    return box;
}

/* The state's frame JUG_AT on show (one strip block selected), the slot picked, no undo step. */
static bool jug_setup(App *app, Jug *j)
{
    const ActionEntry *act = NULL;
    for (size_t i = 0; i < app->char_data->actions.n && !act; i++)
        if (app->char_data->actions.v[i].seq_name && !strcmp(app->char_data->actions.v[i].seq_name, "pl29_jump_p_02"))
            act = &app->char_data->actions.v[i];
    if (!act || !app_jump_to_state(app, act->group, act->anim_idx, false)) return false;
    TKC(app->tk, app->workspaces, "select", app->ws_move);
    j->base = app_current_state_first_frame(app);
    app->current_frame_idx = j->base + JUG_AT;
    app->current_tick_in_frame = 0;
    app_strip_sel_reset(app);
    if (jug_frame_box(app, app->current_frame_idx) != JUG_FB) return false;
    j->slot = NULL;
    for (size_t s = 0; s < 7 && !j->slot; s++) {
        j->raw = app_get_slot_raw(app, &app->char_data->frame_boxes.v[JUG_FB], APP_BOX_SLOT_ORDER[s]);
        if ((j->raw & CONST_BOX_MASK) > 0) j->slot = APP_BOX_SLOT_ORDER[s];
    }
    if (!j->slot) return false;
    j->hb = j->raw & CONST_BOX_MASK;
    j->box = app->char_data->hit_boxes.v[j->hb];
    j->n_fb = app->char_data->frame_boxes.n;
    j->n_hb = app->char_data->hit_boxes.n;
    app->selected_box_slot = j->slot;
    tkc_var_set(app->tk, app->var_hb_slot, j->slot);
    app_sync_frame_to_ui(app);
    clear_stacks(app);
    return true;
}

/* Only the frame on show changed: it names a new row, the other seven still name row 87, whose slot and box are as they
 * were. */
static void jug_one_frame(App *app, const Jug *j)
{
    CHECK_INT_EQ(app->char_data->frame_boxes.n, j->n_fb + 1);
    for (int i = JUG_FIRST; i <= JUG_LAST; i++)
        CHECK_INT_EQ(jug_frame_box(app, j->base + i), i == JUG_AT ? (int64_t)j->n_fb : JUG_FB);
    CHECK_INT_EQ(app_get_slot_raw(app, &app->char_data->frame_boxes.v[JUG_FB], j->slot), j->raw);
    CHECK(!memcmp(&app->char_data->hit_boxes.v[j->hb], &j->box, sizeof j->box));
}

/* One undo takes the clone away with the edit. */
static void jug_undone(App *app, const Jug *j)
{
    CHECK_INT_EQ(app->undo_stack.n, 1);
    app_undo(app);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, j->n_fb);
    CHECK_INT_EQ(app->char_data->hit_boxes.n, j->n_hb);
    for (int i = JUG_FIRST; i <= JUG_LAST; i++) CHECK_INT_EQ(jug_frame_box(app, j->base + i), JUG_FB);
    CHECK_INT_EQ(app_get_slot_raw(app, &app->char_data->frame_boxes.v[JUG_FB], j->slot), j->raw);
    CHECK(!memcmp(&app->char_data->hit_boxes.v[j->hb], &j->box, sizeof j->box));
}

/* With the switch off all eight keep naming row 87, so all eight show the change. */
static void jug_all_eight(App *app, const Jug *j)
{
    CHECK_INT_EQ(app->char_data->frame_boxes.n, j->n_fb);
    CHECK_INT_EQ(app->char_data->hit_boxes.n, j->n_hb);
    for (int i = JUG_FIRST; i <= JUG_LAST; i++) CHECK_INT_EQ(jug_frame_box(app, j->base + i), JUG_FB);
    CHECK(memcmp(&app->char_data->hit_boxes.v[j->hb], &j->box, sizeof j->box) != 0);
}

static bool status_has(App *app, const char *text)
{
    return strstr(tkc_var_get(app->tk, app->var_status), text) != NULL;
}

#define JUG_FB_NOTE " FrameBox cloned because 7 other frames use it."
#define JUG_HB_NOTE " HitBox cloned because other FrameBoxes use it."

static void test_a_nudge_key_changes_the_frame_on_show_only(App *app)
{
    Jug j;
    CHECK(jug_setup(app, &j));
    app_test_clock_set(300.0);
    app_test_clock_step(0.05);
    CHECK(app_press_key(app, "Right", app->canvas, 0));
    jug_one_frame(app, &j);
    CHECK(status_has(app, JUG_FB_NOTE JUG_HB_NOTE));
    CHECK(app_press_key(app, "Right", app->canvas, 0)); /* the row is the frame's own now: nothing more to clone */
    jug_one_frame(app, &j);
    CHECK(!status_has(app, "cloned"));
    jug_undone(app, &j);

    CHECK(jug_setup(app, &j));
    tkc_var_set(app->tk, app->var_clone_shared, "0");
    app_test_clock_set(310.0);
    CHECK(app_press_key(app, "Right", app->canvas, 0));
    jug_all_eight(app, &j);
    CHECK(!status_has(app, "cloned"));
    app_undo(app);
}

/* The box form's X and HitBox ID, committed as Enter commits them. */
static void test_the_box_form_changes_the_frame_on_show_only(App *app)
{
    Jug j;
    char *sp_x = app_test_find_by_var(app->tk, ".", "TSpinbox", app->var_hb_x);
    char *sp_id = app_test_find_by_var(app->tk, ".", "TSpinbox", app->var_hb_id);
    AppField *fx = sp_x ? app_field_of(app, sp_x) : NULL, *fid = sp_id ? app_field_of(app, sp_id) : NULL;
    CHECK(fx != NULL && fid != NULL);
    if (!fx || !fid) return;
    char want[192];

    CHECK(jug_setup(app, &j));
    app_field_commit(fx, "enter"); /* Enter on the number the box has: no edit, so no clone and no step */
    CHECK_INT_EQ(app->char_data->frame_boxes.n, j.n_fb);
    CHECK_INT_EQ(app->undo_stack.n, 0);

    tkc_var_set_int(app->tk, app->var_hb_x, j.box.x + 3);
    app_field_commit(fx, "enter");
    jug_one_frame(app, &j);
    int64_t own = app_get_slot_raw(app, &app->char_data->frame_boxes.v[j.n_fb], j.slot) & CONST_BOX_MASK;
    CHECK_INT_EQ(app->char_data->hit_boxes.v[own].x, j.box.x + 3);
    snprintf(want, sizeof want, "Changed %s on this frame." JUG_FB_NOTE JUG_HB_NOTE " Ctrl+Z to undo.",
             app_undo_box_name("", j.slot));
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), want);
    int64_t form_box = -1; /* the frame form names the new row */
    CHECK(app_intvar_get(app->tk, app->var_fr_box, &form_box));
    CHECK_INT_EQ(form_box, j.n_fb);
    jug_undone(app, &j);

    CHECK(jug_setup(app, &j));
    tkc_var_set_int(app->tk, app->var_hb_id, j.hb + 1);
    app_field_commit(fid, "enter");
    jug_one_frame(app, &j);
    CHECK_INT_EQ(app_get_slot_raw(app, &app->char_data->frame_boxes.v[j.n_fb], j.slot) & CONST_BOX_MASK, j.hb + 1);
    snprintf(want, sizeof want, "Set HitBox ID %lld of %s on this frame." JUG_FB_NOTE " Ctrl+Z to undo.",
             (long long)(j.hb + 1), app_undo_box_name("", j.slot));
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), want);
    jug_undone(app, &j);

    CHECK(jug_setup(app, &j));
    tkc_var_set(app->tk, app->var_clone_shared, "0");
    tkc_var_set_int(app->tk, app->var_hb_x, j.box.x + 3);
    app_field_commit(fx, "enter");
    jug_all_eight(app, &j);
    CHECK_INT_EQ(app->char_data->hit_boxes.v[j.hb].x, j.box.x + 3);
    app_undo(app);
    free(sp_x);
    free(sp_id);
}

/* Add Box, Remove Box and the flags clone the FrameBox the same way. */
static void test_add_remove_and_flags_change_the_frame_on_show_only(App *app)
{
    Jug j;
    CHECK(jug_setup(app, &j));
    tkc_var_set(app->tk, app->var_hb_throw_bit, "1");
    app_on_hb_flags_changed(app);
    jug_one_frame(app, &j);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status),
                 "Changed the box flags on this frame." JUG_FB_NOTE " Ctrl+Z to undo.");
    jug_undone(app, &j);

    CHECK(jug_setup(app, &j));
    CHECK(app_press_key(app, "Delete", app->canvas, 0));
    jug_one_frame(app, &j);
    CHECK_INT_EQ(app_get_slot_raw(app, &app->char_data->frame_boxes.v[j.n_fb], j.slot), 0);
    CHECK(status_has(app, JUG_FB_NOTE));
    jug_undone(app, &j);

    CHECK(jug_setup(app, &j));
    const char *empty = NULL;
    for (size_t s = 0; s < 7 && !empty; s++)
        if (!app_get_slot_raw(app, &app->char_data->frame_boxes.v[JUG_FB], APP_BOX_SLOT_ORDER[s]))
            empty = APP_BOX_SLOT_ORDER[s];
    CHECK(empty != NULL);
    if (!empty) return;
    app->selected_box_slot = empty;
    tkc_var_set(app->tk, app->var_hb_slot, empty);
    char *remove = find_by_text(app->tk, ".", "TButton", "Remove Box");
    CHECK(remove != NULL);
    if (remove) { /* nothing to remove: no step and no clone */
        TKC(app->tk, remove, "invoke");
        CHECK_INT_EQ(app->char_data->frame_boxes.n, j.n_fb);
        CHECK_INT_EQ(app->undo_stack.n, 0);
        CHECK(status_has(app, "has no box on this frame."));
        free(remove);
    }
    app_add_box_to_slot(app);
    jug_one_frame(app, &j);
    CHECK(status_has(app, "Added HitBox #"));
    CHECK(status_has(app, JUG_FB_NOTE));
    CHECK_INT_EQ(app_get_slot_raw(app, &app->char_data->frame_boxes.v[JUG_FB], empty), 0);
    jug_undone(app, &j);
}

static void run_on(int id, void (*test)(App *))
{
    App *app = app_test_shared_get(id);
    if (!app) return;
    test(app);
    tkc_var_set(app->tk, app->var_clone_shared, "1");
    tkc_var_set(app->tk, app->var_face_right, "1");
    app_test_shared_end();
}

void suite_app_boxes(void)
{
    /* One editor for the suite (app_test.h). app_new has loaded Ryu, so the BoxKeyTests and the new tests (all on Ryu) go
     * first; the tests that edit undo through the editor at the end (app_test_shared_end), a reload only when the
     * data differs after that. Then Akuma (form tests and the drag), Sentinel (loaded by the drag test) and Hiryu. */
    run_on(0x00, test_tab_and_shift_tab_cycle_the_boxes_of_the_frame);
    run_on(0x00, test_arrows_move_the_box_one_unit_in_the_screen_direction);
    run_on(0x00, test_shift_arrows_move_eight_units);
    run_on(0x00, test_the_pushbox_moves_with_the_inverted_y);
    run_on(0x00, test_alt_arrows_resize_by_half_width_and_half_height);
    run_on(0x00, test_a_box_cannot_be_resized_below_one);
    run_on(0x00, test_a_burst_of_arrow_presses_is_one_undo_step);
    run_on(0x00, test_a_different_kind_of_edit_or_a_pause_starts_a_new_undo_step);
    run_on(0x00, test_arrow_keys_mark_the_character_unsaved);
    run_on(0x00, test_arrows_clone_a_shared_box_like_a_drag_does);
    run_on(0x00, test_delete_removes_the_selected_box_and_undo_brings_it_back);
    run_on(0x00, test_delete_on_the_pushbox_or_an_empty_slot_changes_nothing);
    run_on(0x00, test_insert_adds_a_box_in_an_empty_slot_and_undo_removes_it);
    run_on(0x00, test_number_keys_toggle_the_layers_in_the_layer_bar_order);
    run_on(0x00, test_plus_and_minus_zoom_within_the_spinbox_range);
    run_on(0x00, test_box_keys_do_nothing_without_a_character);
    run_on(0x00, test_picking_a_slot_selects_it_and_redraws);
    run_on(0x00, test_a_push_stance_change_selects_the_pushbox);
    run_on(0x00, test_clone_makes_a_private_frame_box);
    run_on(0x00, test_remove_keeps_the_box_row);
    run_on(0x00, test_an_id_past_the_table_grows_the_rows_up_to_8191);
    run_on(0x00, test_coords_on_an_empty_slot_change_nothing);
    run_on(0x00, test_a_pushbox_edit_past_the_table_changes_nothing);
    run_on(0x00, test_a_box_edit_that_cannot_run_reports_why);

    run_on(0x29, test_a_nudge_key_changes_the_frame_on_show_only);
    run_on(0x29, test_the_box_form_changes_the_frame_on_show_only);
    run_on(0x29, test_add_remove_and_flags_change_the_frame_on_show_only);

    run_on(0x1E, test_box_flag_words_survive_the_form);
    run_on(0x1E, test_the_throw_box_and_body3_controls_still_apply);
    run_on(0x1E, test_lift_word_survives_the_form_and_edits_apply);
    run_on(0x1E, test_the_note_follows_the_frame);
    run_on(0x1E, test_lift_edit_undoes_and_clones_a_shared_row);
    run_on(0x1E, test_lift_number_waits_for_the_box);
    run_on(0x1E, test_lift_spinbox_calls_the_waiting_handler);

    test_07_gui_smoke_and_hitbox_drag();
    test_12_throw_prox_box_is_labelled_and_not_active();
    app_test_shared_close();
}
