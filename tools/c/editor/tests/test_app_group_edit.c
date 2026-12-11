/* Suite app_group_edit: an edit of a box on every selected frame of the strip (editor/app_group_edit.c, with the nudge
 * and resize keys and the box form of app_boxes.c and the drag of app_canvas.c), on withdrawn roots with no main loop.
 * New tests, no Python case behind them.
 *
 * Juggernaut's jumping HP (pl29_jump_p_02) names FrameBox 87 on its frames 3 to 10 and nowhere else, and FrameBoxes of
 * their own on frames 0 to 2. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "constants.h"
#include "test.h"
#include "tkc.h"
#include "util.h"

void suite_app_group_edit(void);

/* Shows the state whose sequence is seq_name with the cursor on its frame `at`; the strip's first block's index. */
static int64_t show_seq(App *app, const char *seq_name, int64_t at)
{
    const ActionEntry *act = NULL;
    for (size_t i = 0; i < app->char_data->actions.n && !act; i++)
        if (app->char_data->actions.v[i].seq_name && !strcmp(app->char_data->actions.v[i].seq_name, seq_name))
            act = &app->char_data->actions.v[i];
    CHECK(act != NULL);
    if (!act || !app_jump_to_state(app, act->group, act->anim_idx, false)) return -1;
    int64_t base = app_current_state_first_frame(app);
    app->current_frame_idx = base + at;
    app->current_tick_in_frame = 0;
    app_strip_sel_reset(app);
    app_sync_frame_to_ui(app);
    return base;
}

static void select_range(App *app, int64_t first, int64_t last)
{
    app_strip_select(app, first, last);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
}

static int64_t slot_hb(App *app, int64_t fb, const char *slot)
{
    return app_get_slot_raw(app, &app->char_data->frame_boxes.v[fb], slot) & CONST_BOX_MASK;
}

/* The first FrameBox slot of row fb that holds a box. */
static const char *first_slot(App *app, int64_t fb)
{
    for (size_t s = 0; s < 7; s++)
        if (slot_hb(app, fb, APP_BOX_SLOT_ORDER[s]) > 0) return APP_BOX_SLOT_ORDER[s];
    return NULL;
}

static int64_t frame_box_at(App *app, int64_t idx)
{
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    int64_t box = idx >= 0 && (size_t)idx < n ? frs[idx]->box : -1;
    free(frs);
    return box;
}

static bool frame_in_range(App *app, const CGFrame *fr, int64_t first, int64_t last)
{
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    bool in = false;
    for (int64_t i = first; i <= last && (size_t)i < n && !in; i++) in = frs[i] == fr;
    free(frs);
    return in;
}

/* After the clones, the targets are private to the range: every FrameBox that names a target HitBox is named by frames
 * of the range alone, and so is every target FrameBox. */
static bool targets_private(App *app, const AppGroupTargets *t, int64_t first, int64_t last)
{
    const CharSourceData *cd = app->char_data;
    bool ok = true;
    IntVec fbs = c_data_intvec_copy(t->frame_boxes.v, t->frame_boxes.n);
    for (size_t b = 0; b < t->boxes.n; b++) {
        IntVec users = c_data_count_hit_box_users(cd, t->boxes.v[b].hb);
        for (size_t u = 0; u < users.n; u++) {
            bool known = false;
            for (size_t k = 0; k < fbs.n && !known; k++) known = fbs.v[k] == users.v[u];
            if (!known) VEC_PUSH(&fbs, users.v[u]);
        }
        VEC_FREE(&users);
    }
    for (size_t k = 0; k < fbs.n; k++) {
        CDataBoxUses uses = c_data_frame_box_uses(cd, fbs.v[k]);
        for (size_t u = 0; u < uses.n; u++)
            if (!frame_in_range(app, &uses.v[u].seq->items.v[uses.v[u].item].frame, first, last)) {
                fprintf(stderr, "app_group_edit: FrameBox #%lld is named outside the range\n", (long long)fbs.v[k]);
                ok = false;
            }
        VEC_FREE(&uses);
    }
    VEC_FREE(&fbs);
    return ok;
}

/* The eight frames of FrameBox 87 selected: one FrameBox, no frame outside names it, so it is not cloned; the slot's
 * HitBox is cloned only when another FrameBox names it. Planning changes nothing; the clones undo in one step. */
static void test_the_eight_frames_of_one_frame_box_need_no_frame_box_clone(App *app)
{
    int64_t base = show_seq(app, "pl29_jump_p_02", 3);
    if (base < 0) return;
    CHECK_INT_EQ(frame_box_at(app, base + 3), 87);
    const char *slot = first_slot(app, 87);
    CHECK(slot != NULL);
    if (!slot) return;
    select_range(app, base + 3, base + 10);
    int64_t hb = slot_hb(app, 87, slot);
    IntVec users = c_data_count_hit_box_users(app->char_data, hb);
    size_t hb_users = users.n;
    VEC_FREE(&users);
    size_t n_fb = app->char_data->frame_boxes.n, n_hb = app->char_data->hit_boxes.n;

    AppGroupTargets t;
    char why[160];
    CHECK_INT_EQ(app_group_targets(app, slot, 0, &t, why, sizeof why), 1);
    CHECK_INT_EQ(t.frames, 8);
    CHECK_INT_EQ(t.skipped, 0);
    CHECK_INT_EQ(t.frame_boxes.n, 1);
    CHECK_INT_EQ(t.fb_cloned, 0);
    CHECK_INT_EQ(t.boxes.n, 1);
    CHECK_INT_EQ(t.hb_cloned, hb_users > 1 ? 1 : 0);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb); /* planning makes nothing */
    CHECK_INT_EQ(app->char_data->hit_boxes.n, n_hb);
    CHECK_INT_EQ(slot_hb(app, 87, slot), hb);
    app_group_targets_free(&t);

    app_push_undo(app, "group clones");
    CHECK_INT_EQ(app_group_targets(app, slot, APP_GROUP_UNSHARE, &t, why, sizeof why), 1);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb);
    for (int64_t i = base + 3; i <= base + 10; i++) CHECK_INT_EQ(frame_box_at(app, i), 87);
    CHECK_INT_EQ(t.frame_boxes.n, 1);
    CHECK(t.frame_boxes.n && t.frame_boxes.v[0] == 87);
    CHECK(t.boxes.n && t.boxes.v[0].frame == base + 3);
    CHECK(t.boxes.n && (hb_users > 1) == (t.boxes.v[0].hb != hb));
    CHECK(targets_private(app, &t, base + 3, base + 10));
    app_group_targets_free(&t);
    app_undo(app);
    CHECK_INT_EQ(slot_hb(app, 87, slot), hb);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb);
}

/* Seven of the eight selected: FrameBox 87 is cloned once, the seven name the clone and the eighth keeps 87, whose slot
 * keeps its HitBox; the clone's slot names a new HitBox with the same numbers. Undo puts all of it back. */
static void test_seven_of_the_eight_frames_clone_the_frame_box_once(App *app)
{
    int64_t base = show_seq(app, "pl29_jump_p_02", 3);
    if (base < 0) return;
    const char *slot = first_slot(app, 87);
    CHECK(slot != NULL);
    if (!slot) return;
    select_range(app, base + 3, base + 9);
    int64_t hb = slot_hb(app, 87, slot);
    HitBox before = app->char_data->hit_boxes.v[hb];
    size_t n_fb = app->char_data->frame_boxes.n;

    AppGroupTargets t;
    char why[160];
    CHECK_INT_EQ(app_group_targets(app, slot, 0, &t, why, sizeof why), 1);
    CHECK_INT_EQ(t.frames, 7);
    CHECK_INT_EQ(t.fb_cloned, 1);
    CHECK_INT_EQ(t.hb_cloned, 1);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb);
    app_group_targets_free(&t);

    app_push_undo(app, "group clones");
    CHECK_INT_EQ(app_group_targets(app, slot, APP_GROUP_UNSHARE, &t, why, sizeof why), 1);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb + 1);
    for (int64_t i = base + 3; i <= base + 9; i++) CHECK_INT_EQ(frame_box_at(app, i), (int64_t)n_fb);
    CHECK_INT_EQ(frame_box_at(app, base + 10), 87);
    CHECK_INT_EQ(slot_hb(app, 87, slot), hb);
    CHECK(t.frame_boxes.n == 1 && t.frame_boxes.v[0] == (int64_t)n_fb);
    CHECK(t.boxes.n == 1 && t.boxes.v[0].hb != hb && t.boxes.v[0].hb == slot_hb(app, (int64_t)n_fb, slot));
    if (t.boxes.n == 1) CHECK(!memcmp(&app->char_data->hit_boxes.v[t.boxes.v[0].hb], &before, sizeof before));
    CHECK(targets_private(app, &t, base + 3, base + 9));
    app_group_targets_free(&t);

    app_undo(app);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb);
    for (int64_t i = base + 3; i <= base + 10; i++) CHECK_INT_EQ(frame_box_at(app, i), 87);
    app_redo(app); /* the same numbers again */
    CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb + 1);
    CHECK_INT_EQ(frame_box_at(app, base + 3), (int64_t)n_fb);
    CHECK_INT_EQ(frame_box_at(app, base + 10), 87);
}

/* Frames 0 to 2 name a FrameBox each: each that holds the slot's box is one target, and after the clones the targets
 * are the range's alone. */
static void test_frames_with_their_own_frame_boxes_are_each_a_target(App *app)
{
    int64_t base = show_seq(app, "pl29_jump_p_02", 0);
    if (base < 0) return;
    const char *slot = "body_box0";
    select_range(app, base, base + 2);
    size_t with_box = 0;
    IntVec distinct = {0};
    for (int64_t i = base; i <= base + 2; i++) {
        int64_t fb = frame_box_at(app, i);
        if (slot_hb(app, fb, slot) <= 0) continue;
        with_box++;
        bool seen = false;
        for (size_t k = 0; k < distinct.n && !seen; k++) seen = distinct.v[k] == fb;
        if (!seen) VEC_PUSH(&distinct, fb);
    }
    CHECK(with_box > 0);
    AppGroupTargets t;
    char why[160];
    app_push_undo(app, "group clones");
    CHECK_INT_EQ(app_group_targets(app, slot, APP_GROUP_UNSHARE, &t, why, sizeof why), 1);
    CHECK_INT_EQ(t.frames, with_box);
    CHECK_INT_EQ(t.skipped, 3 - with_box);
    CHECK_INT_EQ(t.frame_boxes.n, distinct.n);
    CHECK(targets_private(app, &t, base, base + 2));
    app_group_targets_free(&t);
    VEC_FREE(&distinct);
    app_undo(app);
}

/* No group edit with one block, the switch off, the push box, or the cursor outside the range. */
static void test_no_group_edit_with_one_block_the_switch_off_or_the_push_box(App *app)
{
    int64_t base = show_seq(app, "pl29_jump_p_02", 3);
    if (base < 0) return;
    const char *slot = first_slot(app, 87);
    AppGroupTargets t;
    char why[160];
    CHECK_INT_EQ(app_group_targets(app, slot, 0, &t, why, sizeof why), 0); /* one block */
    select_range(app, base + 3, base + 10);
    CHECK(app_group_edit_on(app));
    CHECK_INT_EQ(app_group_targets(app, "push_box", 0, &t, why, sizeof why), 0);
    tkc_var_set(app->tk, app->var_group_edit, "0");
    CHECK_INT_EQ(app_group_targets(app, slot, 0, &t, why, sizeof why), 0);
    tkc_var_set(app->tk, app->var_group_edit, "1");
    app_strip_select(app, base + 4, base + 10); /* the cursor (base + 3) outside the range */
    CHECK_INT_EQ(app_group_targets(app, slot, 0, &t, why, sizeof why), 0);
    app_strip_select(app, base + 3, base + 10);
    CHECK_INT_EQ(app_group_targets(app, slot, 0, &t, why, sizeof why), 1);
    app_group_targets_free(&t);
}

/* The slot's HitBox of strip frame idx (zeros when it has none). */
static HitBox frame_hb(App *app, int64_t idx, const char *slot)
{
    HitBox z = {0, 0, 0, 0};
    int64_t fb = frame_box_at(app, idx);
    if (fb < 0) return z;
    int64_t hb = slot_hb(app, fb, slot);
    return hb > 0 ? app->char_data->hit_boxes.v[hb] : z;
}

static void use_slot(App *app, const char *slot)
{
    app->selected_box_slot = slot;
    tkc_var_set(app->tk, app->var_hb_slot, slot);
    app_sync_hitbox_fields_to_ui(app);
}

static const char *top_name(const App *app)
{
    return app->undo_stack.n ? app_snapshot_name(app->undo_stack.v[app->undo_stack.n - 1]) : "";
}

/* The arrow keys on seven of FrameBox 87's eight frames: each of the seven moves by the same step (x mirrored with Face
 * Right), the eighth stays; two keys within a second are one step named for the seven frames; the status says what was
 * cloned; undo puts every frame's row back and removes the clones. */
static void test_the_arrow_keys_move_the_box_on_every_selected_frame_as_one_step(App *app)
{
    int64_t base = show_seq(app, "pl29_jump_p_02", 3);
    if (base < 0) return;
    const char *slot = first_slot(app, 87);
    CHECK(slot != NULL);
    if (!slot) return;
    use_slot(app, slot);
    select_range(app, base + 3, base + 9);
    HitBox before = frame_hb(app, base + 3, slot);
    size_t n_fb = app->char_data->frame_boxes.n, depth = app->undo_stack.n;
    bool face_right = tkc_var_get_bool(app->tk, app->var_face_right);
    app_test_clock_set(100.0);
    CHECK(app_nudge_box(app, 1, 0, 0, 0, "move"));
    CHECK(app_nudge_box(app, 1, 0, 0, 0, "move"));
    CHECK_INT_EQ(app->undo_stack.n, depth + 1);
    char want[64];
    snprintf(want, sizeof want, "%s on 7 frames", app_undo_box_name("move", slot));
    CHECK_STR_EQ(top_name(app), want);
    for (int64_t i = base + 3; i <= base + 9; i++) {
        HitBox now = frame_hb(app, i, slot);
        CHECK_INT_EQ(now.x, before.x + (face_right ? -2 : 2));
        CHECK_INT_EQ(now.y, before.y);
        CHECK_INT_EQ(now.w, before.w);
    }
    HitBox eighth = frame_hb(app, base + 10, slot);
    CHECK(!memcmp(&eighth, &before, sizeof before));
    CHECK_INT_EQ(frame_box_at(app, base + 10), 87);
    const char *status = tkc_var_get(app->tk, app->var_status);
    CHECK(util_startswith(status, "Moved "));
    CHECK(strstr(status, " on 7 frames (1 FrameBox). Ctrl+Z to undo.") != NULL); /* the second key clones nothing */
    CHECK(app->dirty_data);

    app_undo(app);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb);
    for (int64_t i = base + 3; i <= base + 10; i++) {
        CHECK_INT_EQ(frame_box_at(app, i), 87);
        HitBox now = frame_hb(app, i, slot);
        CHECK(!memcmp(&now, &before, sizeof before));
    }
}

/* The first status of a nudge that clones names the clones: seven of the eight frames, FrameBox 87 cloned once. */
static void test_the_status_names_the_clones(App *app)
{
    int64_t base = show_seq(app, "pl29_jump_p_02", 3);
    if (base < 0) return;
    const char *slot = first_slot(app, 87);
    if (!slot) return;
    use_slot(app, slot);
    select_range(app, base + 3, base + 9);
    CHECK(app_nudge_box(app, 0, 0, 1, 0, "resize"));
    char want[256];
    snprintf(want, sizeof want,
             "Resized %s on 7 frames (1 FrameBox; 1 cloned because frames outside the selection use it; 1 HitBox "
             "cloned because other FrameBoxes use it). Ctrl+Z to undo.",
             app_undo_box_name("", slot));
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), want);
    snprintf(want, sizeof want, "%s on 7 frames", app_undo_box_name("resize", slot));
    CHECK_STR_EQ(top_name(app), want);
}

/* Frames 0 to 2 (a FrameBox each): a move keeps the boxes' differences; a shrink that would take the narrowest box's
 * half-width under 1 is refused, naming its frame, and nothing changes (no step, no clone). */
static void test_boxes_keep_their_differences_and_a_change_out_of_range_is_refused(App *app)
{
    int64_t base = show_seq(app, "pl29_jump_p_02", 0);
    if (base < 0) return;
    const char *slot = first_slot(app, frame_box_at(app, base)); /* the cursor frame must hold the box */
    CHECK(slot != NULL);
    if (!slot) return;
    use_slot(app, slot);
    select_range(app, base, base + 2);
    HitBox before[3];
    int64_t narrow = -1, min_w = INT64_MAX;
    for (int i = 0; i < 3; i++) {
        before[i] = frame_hb(app, base + i, slot);
        if (before[i].w > 0 && before[i].w < min_w) {
            min_w = before[i].w;
            narrow = base + i;
        }
    }
    CHECK(narrow >= 0);
    if (narrow < 0) return;
    CHECK(app_nudge_box(app, 0, 1, 0, 0, "move"));
    for (int i = 0; i < 3; i++) {
        HitBox now = frame_hb(app, base + i, slot);
        if (!before[i].w && !before[i].h) continue; /* no box in the slot: skipped */
        CHECK_INT_EQ(now.y, before[i].y + 1);
        CHECK_INT_EQ(now.x, before[i].x);
    }
    app_undo(app);

    size_t n_fb = app->char_data->frame_boxes.n, n_hb = app->char_data->hit_boxes.n, depth = app->undo_stack.n;
    CHECK(!app_nudge_box(app, 0, 0, (int)-min_w, 0, "resize"));
    char want[96];
    snprintf(want, sizeof want, "Resize refused on the selected frames: frame %lld's ", (long long)(narrow + 1));
    CHECK(util_startswith(tkc_var_get(app->tk, app->var_status), want));
    CHECK(strstr(tkc_var_get(app->tk, app->var_status), "Half-W 0, outside 1 to 2048. Nothing changed."));
    CHECK_INT_EQ(app->undo_stack.n, depth);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb);
    CHECK_INT_EQ(app->char_data->hit_boxes.n, n_hb);
    for (int i = 0; i < 3; i++) {
        HitBox now = frame_hb(app, base + i, slot);
        CHECK(!memcmp(&now, &before[i], sizeof now));
    }
}

/* Types value into the box form's spinbox of var and presses Enter. */
static void type_into(App *app, const char *var, int64_t value)
{
    char *sp = app_test_find_by_var(app->tk, ".", "TSpinbox", var);
    CHECK(sp != NULL);
    if (!sp) return;
    AppField *fld = app_field_of(app, sp);
    CHECK(fld != NULL);
    if (fld) {
        app_field_focus_in(fld);
        tkc_var_set_int(app->tk, var, value);
        app_field_commit(fld, "enter");
    }
    free(sp);
}

/* X typed into the form with seven of FrameBox 87's frames selected: the seven get it, the eighth keeps its own, in
 * one step; Half-H typed over frames 0 to 2 sets it in every box that has one and keeps their other numbers. */
static void test_a_typed_number_is_set_in_every_selected_frame(App *app)
{
    int64_t base = show_seq(app, "pl29_jump_p_02", 3);
    if (base < 0) return;
    const char *slot = first_slot(app, 87);
    if (!slot) return;
    use_slot(app, slot);
    select_range(app, base + 3, base + 9);
    HitBox before = frame_hb(app, base + 3, slot);
    size_t depth = app->undo_stack.n;
    type_into(app, app->var_hb_x, before.x + 5);
    CHECK_INT_EQ(app->undo_stack.n, depth + 1);
    char want[64];
    snprintf(want, sizeof want, "%s on 7 frames", app_undo_box_name("coords of", slot));
    CHECK_STR_EQ(top_name(app), want);
    for (int64_t i = base + 3; i <= base + 9; i++) {
        HitBox now = frame_hb(app, i, slot);
        CHECK_INT_EQ(now.x, before.x + 5);
        CHECK_INT_EQ(now.w, before.w);
    }
    HitBox eighth = frame_hb(app, base + 10, slot);
    CHECK(!memcmp(&eighth, &before, sizeof before));
    CHECK(util_startswith(tkc_var_get(app->tk, app->var_status), "Set X of "));
    app_undo(app);

    show_seq(app, "pl29_jump_p_02", 0);
    slot = first_slot(app, frame_box_at(app, base));
    if (!slot) return;
    use_slot(app, slot);
    select_range(app, base, base + 2);
    HitBox b3[3];
    for (int i = 0; i < 3; i++) b3[i] = frame_hb(app, base + i, slot);
    type_into(app, app->var_hb_h, b3[0].h + 3);
    for (int i = 0; i < 3; i++) {
        HitBox now = frame_hb(app, base + i, slot);
        if (!b3[i].w && !b3[i].h) continue;
        CHECK_INT_EQ(now.h, b3[0].h + 3);
        CHECK_INT_EQ(now.x, b3[i].x);
        CHECK_INT_EQ(now.y, b3[i].y);
    }
    CHECK(util_startswith(tkc_var_get(app->tk, app->var_status), "Set Half-H of "));
}

/* A HitBox ID typed with frames 0 to 2 selected: the slot of every selected frame that has a box names it, frames outside
 * keep theirs, one step; undo puts the rows back. */
static void test_a_typed_hitbox_id_is_set_in_every_selected_frame(App *app)
{
    int64_t base = show_seq(app, "pl29_jump_p_02", 0);
    if (base < 0) return;
    const char *slot = first_slot(app, frame_box_at(app, base));
    if (!slot) return;
    use_slot(app, slot);
    select_range(app, base, base + 2);
    int64_t fb87_hb = slot_hb(app, 87, slot);
    int64_t target = slot_hb(app, frame_box_at(app, base + 1), slot);
    if (target <= 0) target = slot_hb(app, frame_box_at(app, base), slot);
    bool had[3];
    for (int i = 0; i < 3; i++) had[i] = slot_hb(app, frame_box_at(app, base + i), slot) > 0;
    size_t depth = app->undo_stack.n, n_fb = app->char_data->frame_boxes.n;
    type_into(app, app->var_hb_id, target);
    CHECK_INT_EQ(app->undo_stack.n, depth + 1);
    for (int i = 0; i < 3; i++)
        if (had[i]) CHECK_INT_EQ(slot_hb(app, frame_box_at(app, base + i), slot), target);
    CHECK_INT_EQ(slot_hb(app, 87, slot), fb87_hb);
    char want[64];
    snprintf(want, sizeof want, "Set HitBox ID %lld of ", (long long)target);
    CHECK(util_startswith(tkc_var_get(app->tk, app->var_status), want));
    app_undo(app);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb);
}

static const AppBoxRect *screen_rect(const App *app, const char *slot)
{
    for (size_t i = 0; i < app->box_screen_rects.n; i++)
        if (!strcmp(app->box_screen_rects.v[i].slot, slot)) return &app->box_screen_rects.v[i];
    return NULL;
}

/* A drag of the box on the canvas with seven of FrameBox 87's frames selected: each of the seven moves by the change
 * the frame on show gets, the eighth stays, the release makes one step named for the seven and says so; undo puts the
 * rows back. */
static void test_a_canvas_drag_moves_the_box_on_every_selected_frame(App *app)
{
    int64_t base = show_seq(app, "pl29_jump_p_02", 3);
    if (base < 0) return;
    const char *slot = first_slot(app, 87);
    if (!slot) return;
    use_slot(app, slot);
    select_range(app, base + 3, base + 9);
    app_redraw_canvas(app);
    const AppBoxRect *r = screen_rect(app, slot);
    CHECK(r != NULL);
    if (!r) return;
    HitBox before = frame_hb(app, base + 3, slot);
    size_t depth = app->undo_stack.n, n_fb = app->char_data->frame_boxes.n;
    double xm = (r->x0 + r->x1) / 2.0, ym = (r->y0 + r->y1) / 2.0;
    app_on_canvas_lpress(app, xm, ym);
    CHECK(app->drag_mode != NULL && !strcmp(app->drag_mode, "move"));
    app_on_canvas_ldrag(app, xm + 10.0, ym + 1.0);
    app_on_canvas_ldrag(app, xm + 24.0, ym + 1.0);
    CHECK(app->group_drag);
    app_on_canvas_lrelease(app);
    CHECK(!app->group_drag);
    CHECK(app->drag_mode == NULL && app->drag_pre_snapshot == NULL);
    CHECK_INT_EQ(app->undo_stack.n, depth + 1);
    char want[64];
    snprintf(want, sizeof want, "%s on 7 frames", app_undo_box_name("move", slot));
    CHECK_STR_EQ(top_name(app), want);
    HitBox shown = frame_hb(app, base + 3, slot);
    CHECK(shown.x != before.x);
    for (int64_t i = base + 4; i <= base + 9; i++) {
        HitBox now = frame_hb(app, i, slot);
        CHECK(!memcmp(&now, &shown, sizeof now)); /* one FrameBox: the same box on the seven */
        CHECK_INT_EQ(frame_box_at(app, i), frame_box_at(app, base + 3));
    }
    HitBox eighth = frame_hb(app, base + 10, slot);
    CHECK(!memcmp(&eighth, &before, sizeof before));
    CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb + 1);
    CHECK(util_startswith(tkc_var_get(app->tk, app->var_status), "Moved "));
    CHECK(strstr(tkc_var_get(app->tk, app->var_status), "on 7 frames (1 FrameBox; 1 cloned because") != NULL);

    app_undo(app);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb);
    for (int64_t i = base + 3; i <= base + 10; i++) {
        HitBox now = frame_hb(app, i, slot);
        CHECK(!memcmp(&now, &before, sizeof now));
    }
}

/* The drag over frames 0 to 2, whose boxes differ: each moves by the same change and keeps its difference from the
 * others. */
static void test_a_canvas_drag_keeps_the_differences_of_the_boxes(App *app)
{
    int64_t base = show_seq(app, "pl29_jump_p_02", 0);
    if (base < 0) return;
    const char *slot = first_slot(app, frame_box_at(app, base));
    if (!slot) return;
    use_slot(app, slot);
    select_range(app, base, base + 2);
    app_redraw_canvas(app);
    const AppBoxRect *r = screen_rect(app, slot);
    CHECK(r != NULL);
    if (!r) return;
    HitBox b3[3];
    for (int i = 0; i < 3; i++) b3[i] = frame_hb(app, base + i, slot);
    double xm = (r->x0 + r->x1) / 2.0, ym = (r->y0 + r->y1) / 2.0;
    app_on_canvas_lpress(app, xm, ym);
    app_on_canvas_ldrag(app, xm, ym + 30.0);
    app_on_canvas_lrelease(app);
    HitBox now0 = frame_hb(app, base, slot);
    int64_t dy = now0.y - b3[0].y;
    CHECK(dy != 0);
    for (int i = 1; i < 3; i++) {
        if (!b3[i].w && !b3[i].h) continue;
        HitBox now = frame_hb(app, base + i, slot);
        CHECK_INT_EQ(now.y, b3[i].y + dy);
        CHECK_INT_EQ(now.x, b3[i].x);
    }
}

/* The switch: a checkbutton on var_group_edit in the Edit menu and in the strip's menu, on by default; off, a key acts
 * on the frame on show as before the group edit (its step names no frames); it is remembered in the state. */
static void test_the_switch_is_in_both_menus_and_off_edits_the_frame_on_show(App *app)
{
    Tkc *tk = app->tk;
    CHECK(app_group_edit_on(app));
    const char *menu = NULL;
    int index = -1;
    CHECK(app_menu_entry(app, "group_edit", &menu, &index));
    if (menu) {
        char idx[16];
        snprintf(idx, sizeof idx, "%d", index);
        TKC(tk, menu, "type", idx);
        CHECK_STR_EQ(tkc_result(tk), "checkbutton");
        TKC(tk, menu, "entrycget", idx, "-variable");
        CHECK_STR_EQ(tkc_result(tk), app->var_group_edit);
        TKC(tk, menu, "entrycget", idx, "-label");
        CHECK_STR_EQ(tkc_result(tk), "Edit Selected Frames Together");
    }
    TKC(tk, app->strip_menu, "index", "end");
    char last[16];
    snprintf(last, sizeof last, "%s", tkc_result(tk));
    TKC(tk, app->strip_menu, "type", last);
    CHECK_STR_EQ(tkc_result(tk), "checkbutton");
    TKC(tk, app->strip_menu, "entrycget", last, "-variable");
    CHECK_STR_EQ(tkc_result(tk), app->var_group_edit);

    int64_t base = show_seq(app, "pl29_jump_p_02", 3);
    if (base < 0) return;
    const char *slot = first_slot(app, 87);
    if (!slot) return;
    use_slot(app, slot);
    select_range(app, base + 3, base + 9);
    tkc_var_set(tk, app->var_group_edit, "0");
    CHECK(app_nudge_box(app, 0, 1, 0, 0, "move"));
    CHECK_STR_EQ(top_name(app), app_undo_box_name("move", slot));
    CHECK(strstr(tkc_var_get(tk, app->var_status), "frames (") == NULL);
    app_undo(app);

    PyJson *st = app_state_snapshot(app);
    const PyJson *v = pyjson_obj_get(st, "group_edit");
    CHECK(v && pyjson_type(v) == PYJSON_BOOL && !pyjson_get_bool(v));
    pyjson_free(st);
    PyJson *in = pyjson_new_object();
    pyjson_obj_set(in, "group_edit", pyjson_new_bool(true));
    PyJson *out = app_restore_state(app, in);
    CHECK(app_group_edit_on(app));
    pyjson_free(out);
    pyjson_free(in);
}

typedef struct {
    char *clone, *group, *slot;
    const char *selected_slot;
} GroupUi;

static char *ui_get(App *app, const char *var)
{
    return util_xstrdup(tkc_var_get(app->tk, var));
}

static void ui_put(App *app, const char *var, char **value)
{
    tkc_var_set(app->tk, var, *value);
    free(*value);
    *value = NULL;
}

static void run_on(int id, void (*test)(App *))
{
    App *app = app_test_shared_get(id);
    if (!app) return;
    GroupUi ui = {ui_get(app, app->var_clone_shared), ui_get(app, app->var_group_edit), ui_get(app, app->var_hb_slot),
                  app->selected_box_slot};
    test(app);
    app_stop_play(app);
    ui_put(app, app->var_clone_shared, &ui.clone);
    ui_put(app, app->var_group_edit, &ui.group);
    ui_put(app, app->var_hb_slot, &ui.slot);
    app->selected_box_slot = ui.selected_slot;
    app_test_shared_end();
}

void suite_app_group_edit(void)
{
    run_on(0x29, test_the_eight_frames_of_one_frame_box_need_no_frame_box_clone);
    run_on(0x29, test_seven_of_the_eight_frames_clone_the_frame_box_once);
    run_on(0x29, test_frames_with_their_own_frame_boxes_are_each_a_target);
    run_on(0x29, test_no_group_edit_with_one_block_the_switch_off_or_the_push_box);
    run_on(0x29, test_the_arrow_keys_move_the_box_on_every_selected_frame_as_one_step);
    run_on(0x29, test_the_status_names_the_clones);
    run_on(0x29, test_boxes_keep_their_differences_and_a_change_out_of_range_is_refused);
    run_on(0x29, test_a_typed_number_is_set_in_every_selected_frame);
    run_on(0x29, test_a_typed_hitbox_id_is_set_in_every_selected_frame);
    run_on(0x29, test_a_canvas_drag_moves_the_box_on_every_selected_frame);
    run_on(0x29, test_a_canvas_drag_keeps_the_differences_of_the_boxes);
    run_on(0x29, test_the_switch_is_in_both_menus_and_off_edits_the_frame_on_show);
    app_test_shared_close();
}
