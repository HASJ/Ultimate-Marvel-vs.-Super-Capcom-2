/* Suite app_dock: the animation player, timeline strip, frame fields, folded groups, move timeline and live readout
 * (editor/app_dock.c, app_dock_strip.c, app_dock_frame.c and app_dock_play.c), on withdrawn roots with no main loop.
 *
 * Ports:
 *   - tools/move_editor/test_editor.py: MoveEditorVerificationTests (test_10_timing_ignores_atk_flag_and_throw_box2,
 *     test_11_invuln_on_timeline_and_summary, test_12_throw_prox_box_is_labelled_and_not_active [timeline part],
 *     test_13_spawn_checkbox_toggles_bit_0x80_and_undoes,
 *     test_18_live_readout_matches_measured_then_edit_highlights_and_undo_clears,
 *     test_18b_live_readout_highlights_a_real_advantage_mismatch, test_19_live_readout_assist_and_unmeasured);
 *   - tools/move_editor/test_keyboard2.py: FrameCommandKeyTests
 *     (test_ctrl_d_duplicates_and_ctrl_delete_removes_the_frame,
 *     test_ctrl_d_and_ctrl_delete_leave_a_text_field_alone);
 *   - tools/move_editor/test_layout_shell.py: LayoutShellTests (test_frame_field_applies_on_focus_loss,
 *     test_unusable_frame_value_turns_the_field_red, test_playback_keys_move_the_frame,
 *     test_playback_keys_leave_a_number_field_alone);
 *   - tools/move_editor/test_frame_data.py: EditorFrameDurationTests
 *     (test_preview_uses_runtime_zero_and_hold_durations, test_playback_skips_zero_duration_rows);
 *   - tools/move_editor/test_catalog_forms.py: EditorStanceTests (test_the_app_callers,
 *     test_without_a_stance_the_callers_are_as_before [their _refresh_move_timeline parts]);
 *   - tools/move_editor/test_polish14.py: Polish14Tests (test_frame_groups_fold_by_click_enter_and_space,
 *     test_folded_groups_are_remembered [set_folded_groups part],
 *     test_frame_field_groups_wrap_with_the_width_and_keep_reading_order,
 *     test_folding_groups_lets_more_fit_on_a_row, test_undo_and_redo_keep_the_selected_box_and_frame);
 *   - tools/move_editor/test_form_round_trip.py: FrameAndBoxFormTests (test_frame_attack_byte_survives_the_form),
 *     FramePrioShadowTests (test_prio_and_shadow_show_and_apply,
 *     test_prio_and_shadow_survive_the_form_for_every_byte_value);
 *   - New tests for timeline clicks, flag1 jump, prev_tick, fake-clock playback, state scaling, effect invuln,
 *     14-chip cap, review focus (a)/(b)/(d)/(e)/(f), suppress_callbacks recovery and split animations;
 *   - new tests for Strip Selection stage 1: the range (clicks, Shift+click, Shift+arrows, the resets), the band's
 *     brackets (one run on Strider, several on 02's pl02_crouch_k_02), the shared-box marks and share label
 *     (Juggernaut's FrameBox 87), the right-click menu, Copy / Paste Boxes with undo, and scrubbing. */
#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "constants.h"
#include "editor_data.h"
#include "fold_group.h"
#include "frame_data.h"
#include "move_catalog.h"
#include "move_tree_view.h"
#include "test.h"
#include "theme.h"
#include "tkc.h"
#include "tooltip.h"
#include "util.h"

void suite_app_dock(void);

/* ---- helpers ---- */

static const EdMove *pick_move_dd(App *app, const char *category, const char *catalog_key, const char *vkey,
                                  const char *move_id, const char *input)
{
    for (size_t i = 0; i < app->move_dd.n; i++) {
        const AppMoveDdRow *r = &app->move_dd.v[i];
        if (strcmp(r->kind, "move") != 0 || !r->em) continue;
        const EdMove *em = r->em;
        if (category && (!em->category || strcmp(em->category, category) != 0)) continue;
        if (catalog_key && (!em->catalog_key || strcmp(em->catalog_key, catalog_key) != 0)) continue;
        if (vkey && (!em->vkey || strcmp(em->vkey, vkey) != 0)) continue;
        if (move_id && (!em->move_id || strcmp(em->move_id, move_id) != 0)) continue;
        if (input && (!em->input || strcmp(em->input, input) != 0)) continue;
        choice_model_set_current(&app->cb_move, (int)i);
        app_on_move_selected(app);
        return em;
    }
    CHECK(0);
    return NULL;
}

static const ActionEntry *first_multi_frame_action(const App *app, size_t min_frames)
{
    if (!app->char_data) return NULL;
    for (size_t i = 0; i < app->char_data->actions.n; i++) {
        const ActionEntry *a = &app->char_data->actions.v[i];
        SmapVal v;
        if (!a->seq_name || !smap_get(&app->char_data->sequences, a->seq_name, &v)) continue;
        size_t n = 0;
        CGFrame **frs = c_data_seq_frames(v.p, &n);
        free(frs);
        if (n >= min_frames) return a;
    }
    return NULL;
}

static size_t timeline_tag_count(App *app, const char *tag)
{
    TKC(app->tk, app->timeline, "find", "withtag", tag);
    StrList items = tkc_result_list(app->tk);
    size_t n = items.n;
    strlist_free(&items);
    return n;
}

static char *find_frame_spin(App *app, const char *var)
{
    return app_test_find_by_var(app->tk, app->pane_dock, "TSpinbox", var);
}

static FoldGroup *get_frame_group(App *app, const char *title)
{
    SmapVal v;
    return smap_get(&app->frame_groups, title, &v) ? v.p : NULL;
}

static int64_t widget_int_info(Tkc *tk, const char *cmd, const char *w, const char *key)
{
    TKC(tk, cmd, "info", w);
    StrList kv = tkc_result_list(tk);
    int64_t out = -1;
    for (size_t i = 0; i + 1 < kv.n; i += 2) {
        if (!strcmp(kv.v[i], key)) {
            util_py_int(kv.v[i + 1], 10, &out);
            break;
        }
    }
    strlist_free(&kv);
    return out;
}

/* app.live_c.values() == want, for the columns st, act, rec, hit, blk */
static bool live_c_is(const App *app, const char *const want[5])
{
    if (!app->live_c) return false;
    const char *got[5] = {app->live_c->st, app->live_c->act, app->live_c->rec, app->live_c->hit, app->live_c->blk};
    for (int i = 0; i < 5; i++)
        if (!got[i] || strcmp(got[i], want[i]) != 0) return false;
    return true;
}

static int64_t total_tick_pos(App *app)
{
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    int64_t pos = 0;
    for (int64_t i = 0; i < app->current_frame_idx && (size_t)i < n; i++) pos += app_frame_dur(app, frs[i]);
    int64_t cur = app->current_frame_idx;
    if (cur >= 0 && (size_t)cur < n && app_frame_dur(app, frs[cur])) pos += app->current_tick_in_frame;
    free(frs);
    return pos;
}

/* ---- MoveEditorVerificationTests (tools/move_editor/test_editor.py) ---- */

static void test_10_timing_ignores_atk_flag_and_throw_box2(App *app)
{

    pick_move_dd(app, NULL, "sp_murakumo", "LP", NULL, NULL);
    /* the strip opens on its first state, 21:0 (was: 21:1, the state with the attack); the summary is the state's */
    CHECK(app->current_action != NULL);
    if (app->current_action) {
        CHECK_INT_EQ(app->current_action->group, 21);
        CHECK_INT_EQ(app->current_action->anim_idx, 0);
    }
    CHECK(strstr(tkc_var_get(app->tk, app->var_timing_summary), "Non-attack") != NULL);

    CHECK(app_jump_to_state(app, 21, 1, false));
    CHECK_INT_EQ(app->current_action->anim_idx, 1);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_timing_summary),
                 "Startup: 16F | Active: 4F | Recovery: 31F | Total: 50F");

    CHECK(app_jump_to_state(app, 21, 0, false));
    CHECK(strstr(tkc_var_get(app->tk, app->var_timing_summary), "Non-attack") != NULL);
    app_stop_play(app);
}

static void test_11_invuln_on_timeline_and_summary(App *app)
{

    pick_move_dd(app, NULL, "sp_shouryu", "LP", NULL, NULL);
    CHECK(app->current_action != NULL);
    if (app->current_action) {
        CHECK_INT_EQ(app->current_action->group, 21);
        CHECK_INT_EQ(app->current_action->anim_idx, 2);
    }
    CHECK(strstr(tkc_var_get(app->tk, app->var_timing_summary), "Invuln:1-13F") != NULL);
    size_t n_spans = 0;
    int64_t *spans = app_current_invuln_spans(app, &n_spans);
    CHECK(n_spans >= 1);
    if (n_spans >= 1) {
        CHECK_INT_EQ(spans[0], 1);
        CHECK_INT_EQ(spans[1], 13);
    }
    free(spans);
    app_refresh_timeline(app);
    CHECK(timeline_tag_count(app, "invuln_bar") > 0);
    app_stop_play(app);
}

static void test_12_throw_prox_box_is_labelled_and_not_active(App *app)
{
    /* MoveEditorVerificationTests.test_12_throw_prox_box_is_labelled_and_not_active (timeline part, 451-455) */
    CHECK(app_jump_to_state(app, 21, 0, false));
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);

    CHECK(timeline_tag_count(app, "throw_bar") > 0);
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (fr) CHECK(!app_has_attack_hitbox(app_get_frame_box(app, fr->box)));

    /* the strip goes on into 21:1 (the attack, drawn in the hit colour): only what is drawn left of the divider is 21:0 */
    double divider_x = 1e9;
    TKC(app->tk, app->timeline, "find", "withtag", "strip_divider");
    StrList divs = tkc_result_list(app->tk);
    if (divs.n) {
        TKC(app->tk, app->timeline, "coords", divs.v[0]);
        StrList dc = tkc_result_list(app->tk);
        if (dc.n) divider_x = atof(dc.v[0]);
        strlist_free(&dc);
    }
    CHECK(divs.n == 1);
    strlist_free(&divs);

    const char *hit_col = theme_c(app->theme, "tl_hit");
    TKC(app->tk, app->timeline, "find", "all");
    StrList items = tkc_result_list(app->tk);
    for (size_t i = 0; i < items.n; i++) {
        TKC(app->tk, app->timeline, "type", items.v[i]);
        if (strcmp(tkc_result(app->tk), "rectangle") != 0) continue;
        TKC(app->tk, app->timeline, "coords", items.v[i]);
        StrList rc = tkc_result_list(app->tk);
        bool in_state = rc.n && atof(rc.v[0]) < divider_x - 0.5;
        strlist_free(&rc);
        if (!in_state) continue;
        TKC(app->tk, app->timeline, "itemcget", items.v[i], "-fill");
        const char *fill = tkc_result(app->tk);
        CHECK(strcmp(fill, hit_col) != 0);
        CHECK(strcmp(fill, "#d9383a") != 0);
    }
    strlist_free(&items);
    app_stop_play(app);
}

static void test_13_spawn_checkbox_toggles_bit_0x80_and_undoes(App *app)
{
    CHECK(app_jump_to_state(app, 21, 2, false));

    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (!fr) return;
    int64_t orig = fr->ftype;
    CHECK(!(tkc_var_get_bool(app->tk, app->var_fr_spawn) && !(orig & 0x80)));
    bool want_on = (orig & 0x80) == 0;
    tkc_var_set(app->tk, app->var_fr_spawn, want_on ? "1" : "0");
    app_on_spawn_toggled(app);
    fr = app_current_frame(app);
    CHECK(fr != NULL);
    CHECK(((fr->ftype & 0x80) != 0) == want_on);
    int64_t type_v = 0;
    CHECK(app_intvar_get(app->tk, app->var_fr_type, &type_v));
    CHECK_INT_EQ(type_v & 0xFF, fr->ftype);
    CHECK_INT_EQ(fr->ftype & 0x7F, orig & 0x7F);
    CHECK(app->dirty_data);

    app_refresh_timeline(app);
    size_t n_frs = 0;
    CGFrame **frs = app_current_frames(app, &n_frs);
    size_t expected = 0;
    for (size_t i = 0; i < n_frs; i++)
        if (frs[i]->ftype & 0x80) expected++;
    free(frs);
    CHECK_INT_EQ(timeline_tag_count(app, "spawn_marker"), expected);

    /* type spinbox -> checkbox sync */
    tkc_var_set_int(app->tk, app->var_fr_type, 0);
    app_on_frame_fields_changed(app);
    CHECK(!tkc_var_get_bool(app->tk, app->var_fr_spawn));

    app_undo(app);
    app_undo(app);
    CHECK_INT_EQ(app_current_frame(app)->ftype, orig);
    CHECK(tkc_var_get_bool(app->tk, app->var_fr_spawn) == ((orig & 0x80) != 0));
    app_stop_play(app);
}

static void test_18_live_readout_matches_measured_then_edit_highlights_and_undo_clears(App *app)
{

    const EdMove *em = pick_move_dd(app, NULL, NULL, NULL, "norm_2hk", NULL);
    app_flush_live_readout(app);
    CHECK(app->current_editor_move == em);
    static const char *const want[5] = {"10", "4", "33", "KD", "-19"};
    CHECK(app->live_c != NULL);
    CHECK(app->live_m != NULL);
    if (app->live_c) {
        const char *got[5] = {app->live_c->st, app->live_c->act, app->live_c->rec, app->live_c->hit, app->live_c->blk};
        for (int i = 0; i < 5; i++) {
            CHECK_STR_EQ(got[i], want[i]);
            TKC(app->tk, app->live_cells[0][i], "cget", "-text");
            CHECK_STR_EQ(tkc_result(app->tk), want[i]);
            TKC(app->tk, app->live_cells[1][i], "cget", "-text");
            CHECK_STR_EQ(tkc_result(app->tk), want[i]);
            TKC(app->tk, app->live_cells[0][i], "cget", "-bg");
            CHECK_STR_EQ(tkc_result(app->tk), app->live_default_bg);
            CHECK(!app->live_diff[i]);
        }
    }
    CHECK(strstr(tkc_var_get(app->tk, app->var_live_measured), "matches") != NULL);
    CHECK(strstr(tkc_var_get(app->tk, app->var_live_recipe), "setup=") != NULL);
    CHECK(util_startswith(tkc_var_get(app->tk, app->var_live_props), "Props:"));

    /* An edit is recomputed after a debounce, not synchronously */
    app->current_frame_idx = 0;
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    tkc_var_set_int(app->tk, app->var_fr_ctr, fr->ctr + 3);
    app_on_frame_fields_changed(app);
    CHECK(app->live_after_id != NULL);
    CHECK(live_c_is(app, want)); /* not recomputed yet */

    app_flush_live_readout(app);
    CHECK(app->live_after_id == NULL);
    CHECK(app->live_c != NULL);
    if (app->live_c) CHECK(strcmp(app->live_c->st, "10") != 0);
    CHECK(app->live_diff[0]);
    TKC(app->tk, app->live_cells[0][0], "cget", "-bg");
    CHECK_STR_EQ(tkc_result(app->tk), APP_LIVE_DIFF_BG);
    TKC(app->tk, app->live_cells[1][0], "cget", "-bg");
    CHECK_STR_EQ(tkc_result(app->tk), APP_LIVE_DIFF_BG);
    TKC(app->tk, app->live_cells[1][0], "cget", "-text");
    CHECK_STR_EQ(tkc_result(app->tk), "10");
    CHECK(strstr(tkc_var_get(app->tk, app->var_live_measured), "differs") != NULL);

    app_undo(app);
    app_flush_live_readout(app);
    CHECK(live_c_is(app, want));
    for (int i = 0; i < 5; i++) CHECK(!app->live_diff[i]);
    TKC(app->tk, app->live_cells[0][0], "cget", "-bg");
    CHECK_STR_EQ(tkc_result(app->tk), app->live_default_bg);
    app_stop_play(app);
}

static void test_18b_live_readout_highlights_a_real_advantage_mismatch(App *app)
{
    pick_move_dd(app, NULL, NULL, NULL, "norm_5hk", NULL);
    app_flush_live_readout(app);

    static const char *const want_m[5] = {"7", "20(18)", "16", "Launch", "-12"};
    static const char *const want_c[5] = {"7", "20(18)", "16", "Launch", "-10"};
    for (int i = 0; i < 5; i++) {
        TKC(app->tk, app->live_cells[1][i], "cget", "-text");
        CHECK_STR_EQ(tkc_result(app->tk), want_m[i]);
        TKC(app->tk, app->live_cells[0][i], "cget", "-text");
        CHECK_STR_EQ(tkc_result(app->tk), want_c[i]);
        CHECK(app->live_diff[i] == (i == 4));
    }
    TKC(app->tk, app->live_cells[0][4], "cget", "-bg");
    CHECK_STR_EQ(tkc_result(app->tk), APP_LIVE_DIFF_BG);
    TKC(app->tk, app->live_cells[0][3], "cget", "-bg");
    CHECK_STR_EQ(tkc_result(app->tk), app->live_default_bg);
    TKC(app->tk, app->live_cells[0][0], "cget", "-bg");
    CHECK_STR_EQ(tkc_result(app->tk), app->live_default_bg);
    app_stop_play(app);
}

static void test_19_live_readout_assist_and_unmeasured(App *app)
{

    pick_move_dd(app, "Assists", NULL, NULL, NULL, "alpha");
    app_flush_live_readout(app);
    CHECK(app->live_c == NULL);
    CHECK(util_startswith(tkc_var_get(app->tk, app->var_live_props), "Props:"));
    for (int i = 0; i < 5; i++) {
        TKC(app->tk, app->live_cells[0][i], "cget", "-text");
        CHECK_STR_EQ(tkc_result(app->tk), "-");
        CHECK(!app->live_diff[i]);
    }

    const EdMeasuredTable *mt = editor_data_load_measured(app->repo_root);
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        const EdMove *m = &app->editor_moves.v[i];
        if (!m->row || !m->move_id) continue;
        const GenMeasured *gm = editor_data_measured_get(mt, 0, m->move_id);
        if (gm && strcmp(gm->status, "OK") != 0) {
            pick_move_dd(app, NULL, NULL, NULL, m->move_id, NULL);
            app_flush_live_readout(app);
            for (int c = 0; c < 5; c++) CHECK(!app->live_diff[c]);
            CHECK(strstr(tkc_var_get(app->tk, app->var_live_measured), gm->status) != NULL);
            break;
        }
    }

    EdMove *first = NULL;
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        if (app->editor_moves.v[i].row) {
            first = &app->editor_moves.v[i];
            break;
        }
    }
    CHECK(first != NULL);
    if (first) {
        char *saved = first->move_id;
        first->move_id = util_xstrdup("no_such_move");
        app->current_editor_move = first;
        app_flush_live_readout(app);
        CHECK(strstr(tkc_var_get(app->tk, app->var_live_measured), "not measured") != NULL);
        for (int c = 0; c < 5; c++) CHECK(!app->live_diff[c]);
        free(first->move_id);
        first->move_id = saved;
    }
    app_stop_play(app);
}

/* ---- FrameCommandKeyTests (tools/move_editor/test_keyboard2.py) ---- */

static void test_ctrl_d_duplicates_and_ctrl_delete_removes_the_frame(App *app)
{
    const ActionEntry *a = first_multi_frame_action(app, 3);
    CHECK(a != NULL);
    CHECK(app_jump_to_state(app, a->group, a->anim_idx, false));

    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    CHECK(app_press_key(app, "Control-d", NULL, 0));
    size_t n2 = 0;
    frs = app_current_frames(app, &n2);
    free(frs);
    CHECK_INT_EQ(n2, n + 1);

    CHECK(app_press_key(app, "Control-Delete", NULL, 0));
    size_t n3 = 0;
    frs = app_current_frames(app, &n3);
    free(frs);
    CHECK_INT_EQ(n3, n);

    app_undo(app);
    app_undo(app);
    size_t n4 = 0;
    frs = app_current_frames(app, &n4);
    free(frs);
    CHECK_INT_EQ(n4, n);
}

static void test_ctrl_d_and_ctrl_delete_leave_a_text_field_alone(App *app)
{
    const ActionEntry *a = first_multi_frame_action(app, 3);
    CHECK(a != NULL);
    CHECK(app_jump_to_state(app, a->group, a->anim_idx, false));

    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    const char *search = move_tree_view_ent_search(app->move_tree);
    CHECK(!app_press_key(app, "Control-d", search, 0));
    CHECK(!app_press_key(app, "Control-Delete", search, 0));
    size_t n2 = 0;
    frs = app_current_frames(app, &n2);
    free(frs);
    CHECK_INT_EQ(n2, n);
}

/* ---- LayoutShellTests (tools/move_editor/test_layout_shell.py) ---- */

static void test_frame_field_applies_on_focus_loss(App *app)
{
    tkc_update(app->tk);
    const ActionEntry *a = first_multi_frame_action(app, 3);
    CHECK(a != NULL);
    CHECK(app_jump_to_state(app, a->group, a->anim_idx, false));
    tkc_update(app->tk);

    char *sp = find_frame_spin(app, app->var_fr_ctr);
    CHECK(sp != NULL);
    if (sp) {
        CGFrame *fr = app_current_frame(app);
        int64_t nw = (fr->ctr % 100) + 5;
        TKC(app->tk, "event", "generate", sp, "<FocusIn>");
        tkc_var_set_int(app->tk, app->var_fr_ctr, nw);
        TKC(app->tk, "event", "generate", sp, "<FocusOut>");
        tkc_update(app->tk);
        CHECK_INT_EQ(app_current_frame(app)->ctr, nw & 0xFF);
        free(sp);
    }
}

static void test_unusable_frame_value_turns_the_field_red(App *app)
{
    tkc_update(app->tk);
    const ActionEntry *a = first_multi_frame_action(app, 3);
    CHECK(a != NULL);
    CHECK(app_jump_to_state(app, a->group, a->anim_idx, false));

    char *sp = find_frame_spin(app, app->var_fr_ctr);
    CHECK(sp != NULL);
    if (sp) {
        AppField *f = app_field_of(app, sp);
        CHECK(f != NULL);
        int64_t before = app_current_frame(app)->ctr;
        TKC(app->tk, "event", "generate", sp, "<FocusIn>");
        TKC(app->tk, sp, "delete", "0", "end");
        TKC(app->tk, sp, "insert", "0", "banana");
        app_field_commit(f, "return");
        tkc_update(app->tk);
        TKC(app->tk, sp, "instate", "invalid");
        CHECK_STR_EQ(tkc_result(app->tk), "1");
        CHECK(strstr(tkc_var_get(app->tk, app->var_status), "banana") != NULL);
        CHECK_INT_EQ(app_current_frame(app)->ctr, before);
        tkc_var_set_int(app->tk, app->var_fr_ctr, before);
        app_field_commit(f, "return");
        TKC(app->tk, sp, "instate", "invalid");
        CHECK_STR_EQ(tkc_result(app->tk), "0");
        free(sp);
    }
}

static void test_playback_keys_move_the_frame(App *app)
{
    tkc_update(app->tk);
    const ActionEntry *a = first_multi_frame_action(app, 3);
    CHECK(a != NULL);
    CHECK(app_jump_to_state(app, a->group, a->anim_idx, false));

    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    CHECK(app_press_key(app, "Home", NULL, 0));
    CHECK_INT_EQ(app->current_frame_idx, 0);
    CHECK(app_press_key(app, "period", NULL, 0));
    CHECK_INT_EQ(app->current_frame_idx, 1);
    CHECK(app_press_key(app, "comma", NULL, 0));
    CHECK_INT_EQ(app->current_frame_idx, 0);
    CHECK(app_press_key(app, "End", NULL, 0));
    CHECK_INT_EQ(app->current_frame_idx, (int64_t)n - 1);
    CHECK(app_press_key(app, "space", NULL, 0));
    CHECK(app->is_playing);
    CHECK(app_press_key(app, "space", NULL, 0));
    CHECK(!app->is_playing);
}

static void test_playback_keys_leave_a_number_field_alone(App *app)
{
    tkc_update(app->tk);
    const ActionEntry *a = first_multi_frame_action(app, 3);
    CHECK(a != NULL);
    CHECK(app_jump_to_state(app, a->group, a->anim_idx, false));

    char *sp = find_frame_spin(app, app->var_fr_ctr);
    CHECK(sp != NULL);
    if (sp) {
        CHECK(app_press_key(app, "Home", NULL, 0));
        CHECK(!app_press_key(app, "period", sp, 0));
        CHECK_INT_EQ(app->current_frame_idx, 0);
        free(sp);
    }
}

/* ---- EditorFrameDurationTests (tools/move_editor/test_frame_data.py) ---- */

static void test_preview_uses_runtime_zero_and_hold_durations(App *app)
{
    static const int64_t cases[4][2] = {{0, 0}, {2, 2}, {255, 30}, {254, 254}};
    for (int i = 0; i < 4; i++) {
        CGFrame fr = {0};
        fr.ctr = cases[i][0];
        CHECK_INT_EQ(app_frame_dur(app, &fr), cases[i][1]);
    }
}

static void test_playback_skips_zero_duration_rows(App *app)
{
    CharSequence seq = {0};
    static const int64_t durs[3] = {2, 0, 2};
    for (int i = 0; i < 3; i++) {
        SeqItem it = {0};
        it.kind = SEQ_ITEM_FRAME;
        it.frame.ctr = durs[i];
        VEC_PUSH(&seq.items, it);
    }
    CharSequence *saved_seq = app->current_seq;
    app->current_seq = &seq;
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
    tkc_var_set(app->tk, app->var_loop, "0");
    app->is_playing = true;
    app_advance_ticks(app, 2);
    CHECK_INT_EQ(app->current_frame_idx, 2);
    CHECK_INT_EQ(app->current_tick_in_frame, 0);
    app->is_playing = false;
    app->current_seq = saved_seq;
    c_data_seq_items_free(&seq.items);
}

/* ---- EditorStanceTests (tools/move_editor/test_catalog_forms.py) ---- */

static void test_the_app_callers(App *app)
{
    /* EditorStanceTests.test_the_app_callers (_refresh_move_timeline part, Spider-Man sp_swing HK) */

    const McMove *swing = move_catalog_catalog_move_by_key(app->char_catalog, "sp_swing");
    CHECK(swing != NULL);
    if (swing) {
        app->current_move = swing;
        app->current_editor_move = NULL;
        free(app->current_version_key);
        app->current_version_key = util_xstrdup("HK");
        app_refresh_move_timeline(app);
        CHECK(strstr(tkc_var_get(app->tk, app->var_move_timing), ": 3 main states,") != NULL);
    }
}

static void test_without_a_stance_the_callers_are_as_before(App *app)
{
    /* EditorStanceTests.test_without_a_stance_the_callers_are_as_before (_refresh_move_timeline part) */

    const McMove *swing = move_catalog_catalog_move_by_key(app->char_catalog, "sp_swing");
    CHECK(swing != NULL);
    if (swing) {
        /* An EdMove with air == MC_NONE makes editor_data_move_air(swing, &em, NULL) return MC_NONE. */
        EdMove em = editor_data_move_new("Specials", "Web Swing", "", "");
        free(em.catalog_key);
        em.catalog_key = util_xstrdup("sp_swing");
        em.air = MC_NONE;
        app->current_move = swing;
        app->current_editor_move = &em;
        free(app->current_version_key);
        app->current_version_key = util_xstrdup("HK");
        app_refresh_move_timeline(app);
        /* the air states are on the air_variant's own row (sp_swing_air), so the ground row lists its 3 either way */
        CHECK(strstr(tkc_var_get(app->tk, app->var_move_timing), ": 3 main states,") != NULL);
        app->current_editor_move = NULL;
        editor_data_move_free(&em);
    }
}

/* ---- Polish14Tests (tools/move_editor/test_polish14.py) ---- */

static void test_frame_groups_fold_by_click_enter_and_space(App *app)
{
    tkc_update(app->tk);

    static const char *const titles[6] = {"Attack phase", "Boxes", "Look", "Signals", "Sound", "Timing"};
    CHECK_INT_EQ(smap_len(&app->frame_groups), 6);
    for (int i = 0; i < 6; i++) CHECK(get_frame_group(app, titles[i]) != NULL);

    FoldGroup *g = get_frame_group(app, "Timing");
    CHECK(g != NULL);
    if (g) {
        CHECK(!fold_group_folded(g));
        TKC(app->tk, "winfo", "manager", fold_group_body(g));
        CHECK_STR_EQ(tkc_result(app->tk), "pack");

        /* g._click(): a button event reaches a withdrawn window, so the <Button-1> binding itself runs */
        TKC(app->tk, "event", "generate", fold_group_header(g), "<Button-1>");
        CHECK(fold_group_folded(g));
        TKC(app->tk, "winfo", "manager", fold_group_body(g));
        CHECK_STR_EQ(tkc_result(app->tk), "");
        TKC(app->tk, fold_group_header(g), "cget", "-text");
        CHECK(util_startswith(tkc_result(app->tk), FOLD_FOLDED_MARK));

        /* g._key(): a key event goes to the focus window and a withdrawn window has none, so the Python test calls the
         * handler; fold_group.c's key handler is fold_group_toggle */
        fold_group_toggle(g);
        CHECK(!fold_group_folded(g));
        TKC(app->tk, fold_group_header(g), "cget", "-text");
        CHECK(util_startswith(tkc_result(app->tk), FOLD_OPEN_MARK));

        static const char *const seqs[4] = {"<Return>", "<KP_Enter>", "<space>", "<Button-1>"};
        for (int i = 0; i < 4; i++) {
            TKC(app->tk, "bind", fold_group_header(g), seqs[i]);
            CHECK(tkc_result(app->tk)[0] != '\0');
        }
        TKC(app->tk, fold_group_header(g), "cget", "-takefocus");
        CHECK_STR_EQ(tkc_result(app->tk), "1");
        fold_group_set_folded(g, false, false);
        smap_del(&app->folded_groups, "Timing");
    }
}

static void test_folded_groups_are_remembered(App *app)
{
    /* Polish14Tests.test_folded_groups_are_remembered (set_folded_groups & on_frame_group_folded part) */
    tkc_update(app->tk);

    FoldGroup *g_sound = get_frame_group(app, "Sound");
    FoldGroup *g_look = get_frame_group(app, "Look");
    CHECK(g_sound != NULL && g_look != NULL);
    if (g_sound && g_look) {
        fold_group_toggle(g_sound);
        fold_group_toggle(g_look);
        CHECK(smap_get(&app->folded_groups, "Sound", NULL));
        CHECK(smap_get(&app->folded_groups, "Look", NULL));
        CHECK_INT_EQ(smap_len(&app->folded_groups), 2);

        StrList empty = {0};
        app_set_folded_groups(app, &empty);
        CHECK(!fold_group_folded(g_sound));
        CHECK(!fold_group_folded(g_look));
        CHECK_INT_EQ(smap_len(&app->folded_groups), 0);

        StrList names = {0};
        strlist_push(&names, "Sound");
        strlist_push(&names, "NoSuchGroup");
        app_set_folded_groups(app, &names);
        CHECK(fold_group_folded(g_sound));
        CHECK(!fold_group_folded(g_look));
        CHECK(smap_get(&app->folded_groups, "Sound", NULL));
        CHECK(smap_get(&app->folded_groups, "NoSuchGroup", NULL));
        strlist_free(&names);
    }
}

static void test_frame_field_groups_wrap_with_the_width_and_keep_reading_order(App *app)
{
    tkc_update(app->tk);

    WrapFlow *flow = app->frame_flow;
    CHECK(flow != NULL);
    if (!flow) return;
    static const char *const order[6] = {"Timing", "Look", "Boxes", "Sound", "Attack phase", "Signals"};
    CHECK_INT_EQ(wrap_flow_n_items(flow), 6);
    TKC(app->tk, "winfo", "children", wrap_flow_path(flow));
    StrList children = tkc_result_list(app->tk);
    CHECK_INT_EQ(children.n, 6);
    for (size_t i = 0; i < 6 && i < children.n; i++) {
        FoldGroup *g = get_frame_group(app, order[i]);
        CHECK(g != NULL);
        if (g) {
            CHECK_STR_EQ(wrap_flow_item(flow, i), fold_group_path(g));
            CHECK_STR_EQ(children.v[i], fold_group_path(g));
        }
    }
    strlist_free(&children);

    wrap_flow_layout(flow, 100);
    CHECK_INT_EQ(wrap_flow_n_rows(flow), 6);
    for (size_t i = 0; i < 6; i++) CHECK_INT_EQ(wrap_flow_row_of(flow, i), i);

    wrap_flow_layout(flow, 5000);
    CHECK_INT_EQ(wrap_flow_n_rows(flow), 1);

    wrap_flow_layout(flow, 700);
    size_t nrows = wrap_flow_n_rows(flow);
    CHECK(nrows > 1 && nrows < 6);
    /* row by row, left to right is the creation (Tab) order: the flattened rows are 0..5 */
    CHECK_INT_EQ(wrap_flow_row_of(flow, 0), 0);
    for (size_t i = 1; i < 6; i++) {
        size_t step = wrap_flow_row_of(flow, i) - wrap_flow_row_of(flow, i - 1);
        CHECK(step == 0 || step == 1);
    }
    CHECK_INT_EQ(wrap_flow_row_of(flow, 5), nrows - 1);
    int64_t prev_row_y = -1;
    for (size_t r = 0; r < nrows; r++) {
        int64_t prev_x = -1;
        int64_t row_y = -1;
        for (size_t i = 0; i < 6; i++) {
            if (wrap_flow_row_of(flow, i) != r) continue;
            int64_t x = widget_int_info(app->tk, "place", wrap_flow_item(flow, i), "-x");
            int64_t y = widget_int_info(app->tk, "place", wrap_flow_item(flow, i), "-y");
            CHECK(x >= prev_x);
            prev_x = x;
            if (row_y < 0) row_y = y;
            else CHECK_INT_EQ(y, row_y);
        }
        CHECK(row_y >= prev_row_y);
        prev_row_y = row_y;
    }
    wrap_flow_layout(flow, 100);
}

static void test_folding_groups_lets_more_fit_on_a_row(App *app)
{
    tkc_update(app->tk);

    WrapFlow *flow = app->frame_flow;
    CHECK(flow != NULL);
    if (!flow) return;
    wrap_flow_layout(flow, 5000);
    tkc_update(app->tk);
    int64_t full = 0;
    for (size_t i = 0; i < wrap_flow_n_items(flow); i++) {
        TKC(app->tk, "winfo", "reqwidth", wrap_flow_item(flow, i));
        int64_t rw = 0;
        CHECK(tkc_result_int(app->tk, &rw));
        full += rw + WRAP_FLOW_PAD;
    }
    wrap_flow_layout(flow, (int)(full - 20));
    size_t unfolded_rows = wrap_flow_n_rows(flow);
    CHECK(unfolded_rows > 1);

    size_t it = 0;
    const char *key;
    SmapVal val;
    while (smap_next(&app->frame_groups, &it, &key, &val)) fold_group_set_folded(val.p, true, false);
    tkc_update(app->tk);
    wrap_flow_layout(flow, (int)(full - 20));
    CHECK(wrap_flow_n_rows(flow) < unfolded_rows);
    it = 0;
    while (smap_next(&app->frame_groups, &it, &key, &val)) fold_group_set_folded(val.p, false, false);
    tkc_update(app->tk);
    wrap_flow_layout(flow, 100);
}

static void test_undo_and_redo_keep_the_selected_box_and_frame(App *app)
{
    tkc_update(app->tk);

    /* Find a state with a non-pushbox slot in a later frame that frame 0 lacks. */
    const ActionEntry *found_act = NULL;
    int64_t found_frame = -1;
    const char *found_slot = NULL;
    for (size_t i = 0; i < app->char_data->actions.n && !found_act; i++) {
        const ActionEntry *a = &app->char_data->actions.v[i];
        SmapVal v;
        if (!a->seq_name || !smap_get(&app->char_data->sequences, a->seq_name, &v)) continue;
        size_t n = 0;
        CGFrame **frs = c_data_seq_frames(v.p, &n);
        if (n >= 3) {
            const FrameBox *fb0 = app_get_frame_box(app, frs[0]->box);
            bool has0[7];
            for (int s = 0; s < 7; s++)
                has0[s] = (app_get_slot_raw(app, fb0, APP_BOX_SLOT_ORDER[s]) & CONST_BOX_MASK) != 0;
            for (size_t f = 1; f < n && !found_act; f++) {
                const FrameBox *fbf = app_get_frame_box(app, frs[f]->box);
                for (int s = 0; s < 7; s++) {
                    if (!has0[s] && (app_get_slot_raw(app, fbf, APP_BOX_SLOT_ORDER[s]) & CONST_BOX_MASK) != 0) {
                        found_act = a;
                        found_frame = (int64_t)f;
                        found_slot = APP_BOX_SLOT_ORDER[s];
                        break;
                    }
                }
            }
        }
        free(frs);
    }
    CHECK(found_act != NULL);
    if (found_act) {
        CHECK(app_jump_to_state(app, found_act->group, found_act->anim_idx, false));
        app->current_frame_idx = found_frame;
        app->selected_box_slot = found_slot;
        tkc_var_set(app->tk, app->var_hb_slot, found_slot);
        app_sync_frame_to_ui(app);
        CHECK_INT_EQ(app->current_frame_idx, found_frame);
        CHECK_STR_EQ(app->selected_box_slot, found_slot);

        app_push_undo(app, "test edit");
        app_undo(app);
        tkc_update(app->tk);
        CHECK_INT_EQ(app->current_frame_idx, found_frame);
        CHECK_STR_EQ(app->selected_box_slot, found_slot);

        app_redo(app);
        tkc_update(app->tk);
        CHECK_INT_EQ(app->current_frame_idx, found_frame);
        CHECK_STR_EQ(app->selected_box_slot, found_slot);
    }
}

/* ---- FrameAndBoxFormTests & FramePrioShadowTests (tools/move_editor/test_form_round_trip.py) ---- */

static void select_akuma_special(App *app)
{
    const ActionEntry *sp = NULL;
    for (size_t i = 0; i < app->filtered_actions.n; i++) {
        if (app->filtered_actions.v[i]->group == 21) {
            sp = app->filtered_actions.v[i];
            break;
        }
    }
    CHECK(sp != NULL);
    if (sp) app_select_action(app, sp, true);
    tkc_var_set(app->tk, app->var_clone_shared, "0");
}

static void test_frame_attack_byte_survives_the_form(App *app)
{
    select_akuma_special(app);
    for (int b = 0; b < 256; b++) {
        app_current_frame(app)->atck = b;
        app_sync_frame_to_ui(app);
        CHECK(tkc_var_get_bool(app->tk, app->var_fr_atk) == ((b & CONST_ATK) != 0));
        CHECK(tkc_var_get_bool(app->tk, app->var_fr_ate) == ((b & CONST_ATE) != 0));
        CHECK(tkc_var_get_bool(app->tk, app->var_fr_ng) == ((b & CONST_CG_ATCK_NG) != 0));
        app_on_frame_fields_changed(app);
        CHECK_INT_EQ(app_current_frame(app)->atck, b);
    }
}

static void test_prio_and_shadow_show_and_apply(App *app)
{
    select_akuma_special(app);

    CGFrame *fr = app_current_frame(app);
    fr->prio = 0x90;
    fr->shadow = 0xE3;
    app_sync_frame_to_ui(app);
    int64_t prio_v = 0, shadow_v = 0;
    CHECK(app_intvar_get(app->tk, app->var_fr_prio, &prio_v));
    CHECK(app_intvar_get(app->tk, app->var_fr_shadow, &shadow_v));
    CHECK_INT_EQ(prio_v, -112);
    CHECK_INT_EQ(shadow_v, 0xE3);

    tkc_var_set_int(app->tk, app->var_fr_prio, -128);
    tkc_var_set_int(app->tk, app->var_fr_shadow, 0xFF);
    app_on_frame_fields_changed(app);
    fr = app_current_frame(app);
    CHECK_INT_EQ(fr->prio, 0x80);
    CHECK_INT_EQ(fr->shadow, 0xFF);
    CHECK(app->dirty_data);
}

static void test_prio_and_shadow_survive_the_form_for_every_byte_value(App *app)
{
    select_akuma_special(app);
    for (int b = 0; b < 256; b++) {
        CGFrame *fr = app_current_frame(app);
        fr->prio = b;
        fr->shadow = b;
        app_sync_frame_to_ui(app);
        int64_t prio = 0, shadow = 0;
        CHECK(app_intvar_get(app->tk, app->var_fr_prio, &prio));
        CHECK(app_intvar_get(app->tk, app->var_fr_shadow, &shadow));
        CHECK_INT_EQ(prio, b < 128 ? b : b - 256);
        CHECK_INT_EQ(shadow, b);
        app_on_frame_fields_changed(app);
        fr = app_current_frame(app);
        CHECK_INT_EQ(fr->prio, b);
        CHECK_INT_EQ(fr->shadow, b);
    }
}

/* ---- New dock tests ---- */

static void test_a_timeline_click_picks_the_frame_and_the_tick(App *app)
{

    CharSequence seq = {0};
    static const int64_t durs[4] = {4, 0, 6, 10}; /* total = 20 */
    for (int i = 0; i < 4; i++) {
        SeqItem it = {0};
        it.kind = SEQ_ITEM_FRAME;
        it.frame.ctr = durs[i];
        VEC_PUSH(&seq.items, it);
    }
    CharSequence *saved_seq = app->current_seq;
    app->current_seq = &seq;
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;

    int64_t w = 1;
    TKC(app->tk, "winfo", "width", app->timeline);
    tkc_result_int(app->tk, &w);
    if (w < 200) w = 200; /* the strip is laid out for 200 px at least; here every block is wider than the minimum */

    /* Target tick 5.0 (0.25 of 20) -> frame 2 (after skipping 0-dur frame 1), tick 1 */
    app_on_timeline_click(app, (5.0 / 20.0) * (double)w);
    CHECK_INT_EQ(app->current_frame_idx, 2);
    CHECK_INT_EQ(app->current_tick_in_frame, 1);

    /* Target past the end -> last non-zero frame (3), last tick (9) */
    app_on_timeline_click(app, (double)w * 2.0);
    CHECK_INT_EQ(app->current_frame_idx, 3);
    CHECK_INT_EQ(app->current_tick_in_frame, 9);

    /* Target before start -> frame 0, tick 0 */
    app_on_timeline_click(app, -5.0);
    CHECK_INT_EQ(app->current_frame_idx, 0);
    CHECK_INT_EQ(app->current_tick_in_frame, 0);

    app->current_seq = saved_seq;
    c_data_seq_items_free(&seq.items);
}

/* ---- The strip and the width it is drawn for ---- */

static int64_t strip_width(App *app)
{
    int64_t w = 0;
    TKC(app->tk, "winfo", "width", app->timeline);
    CHECK(tkc_result_int(app->tk, &w));
    return w;
}

/* How far right the strip's drawing goes. */
static double strip_drawn_right(App *app)
{
    TKC(app->tk, app->timeline, "bbox", "all");
    StrList box = tkc_result_list(app->tk);
    double right = box.n == 4 ? strtod(box.v[2], NULL) : 0.0;
    strlist_free(&box);
    return right;
}

/* The frame rectangles reach the strip's two ends; their 1 or 2 px outline adds up to 2 px to the bbox. */
static bool strip_is_filled(App *app)
{
    double right = strip_drawn_right(app);
    int64_t w = strip_width(app);
    bool filled = right >= (double)w && right <= (double)w + 2.0;
    if (!filled) fprintf(stderr, "app_dock: strip drawn to %.0f, %lld wide\n", right, (long long)w);
    return filled;
}

/* The untagged rectangles are the frames, left to right. *x: the middle of the last one; returns its item id,
 * malloc'ed, or NULL. */
static char *last_frame_rect(App *app, double *x)
{
    Tkc *tk = app->tk;
    TKC(tk, app->timeline, "find", "all");
    StrList items = tkc_result_list(tk);
    char *found = NULL;
    for (size_t i = items.n; i > 0 && !found; i--) {
        TKC(tk, app->timeline, "type", items.v[i - 1]);
        if (strcmp(tkc_result(tk), "rectangle")) continue;
        TKC(tk, app->timeline, "gettags", items.v[i - 1]);
        if (*tkc_result(tk)) continue;
        TKC(tk, app->timeline, "coords", items.v[i - 1]);
        StrList xy = tkc_result_list(tk);
        if (xy.n == 4) {
            *x = (strtod(xy.v[0], NULL) + strtod(xy.v[2], NULL)) / 2.0;
            found = util_xstrdup(items.v[i - 1]);
        }
        strlist_free(&xy);
    }
    strlist_free(&items);
    return found;
}

/* A withdrawn root gives the strip a size but no window, and so no <Configure>. Making the window first, as mapping
 * the root does, makes Tk send the <Configure> of the sizes given before and after. */
static void sized_strip(App *app)
{
    const ActionEntry *a = first_multi_frame_action(app, 3);
    CHECK(a != NULL);
    if (a) CHECK(app_jump_to_state(app, a->group, a->anim_idx, false));
    tkc_update(app->tk);
    TKC(app->tk, "winfo", "id", app->timeline);
    tkc_update(app->tk);
}

static void test_the_strip_fills_its_bar_once_it_has_a_size(App *app)
{
    sized_strip(app);
    CHECK(strip_width(app) > 200);
    CHECK(strip_is_filled(app));
}

static void test_a_click_picks_the_frame_drawn_under_the_pointer(App *app)
{
    sized_strip(app);
    CHECK_INT_EQ(app->current_frame_idx, 0);

    double x = 0.0;
    char *rect = last_frame_rect(app, &x);
    CHECK(rect != NULL);
    free(rect);
    char at[32];
    snprintf(at, sizeof at, "%d", (int)x);
    TKC(app->tk, "event", "generate", app->timeline, "<Button-1>", "-x", at, "-y", "14");

    CHECK(app->current_frame_idx > 0);
    double now_x = 0.0;
    rect = last_frame_rect(app, &now_x); /* the click redrew the strip */
    CHECK(rect != NULL);
    if (rect) {
        CHECK(now_x == x);
        TKC(app->tk, app->timeline, "itemcget", rect, "-outline");
        CHECK_STR_EQ(tkc_result(app->tk), theme_c(app->theme, "tl_cur"));
    }
    free(rect);
}

static char *strip_items(App *app)
{
    TKC(app->tk, app->timeline, "find", "all");
    return util_xstrdup(tkc_result(app->tk));
}

static void test_only_a_new_width_draws_the_strip_again(App *app)
{
    sized_strip(app);
    Tkc *tk = app->tk;
    char *before = strip_items(app); /* a redraw makes new items, with new ids */
    CHECK(*before != '\0');

    TKC(tk, "event", "generate", app->timeline, "<Configure>");
    char *after = strip_items(app);
    CHECK_STR_EQ(after, before);
    free(after);

    char width[32];
    snprintf(width, sizeof width, "%lld", (long long)strip_width(app));
    TKC(tk, "place", app->timeline, "-x", "0", "-y", "0", "-width", width, "-height", "40");
    tkc_update(tk);
    after = strip_items(app); /* taller only */
    CHECK_STR_EQ(after, before);
    free(after);

    TKC(tk, "place", "configure", app->timeline, "-width", "520");
    tkc_update(tk);
    CHECK_INT_EQ(strip_width(app), 520);
    CHECK(strip_is_filled(app));
    after = strip_items(app);
    CHECK(strcmp(after, before) != 0);
    free(after);
    free(before);
}

static void test_the_flag1_button_jumps_to_its_attack(App *app)
{

    /* Find a non-empty hit_data index > 0 */
    int64_t target = -1;
    for (size_t i = 1; i < app->char_data->hit_data.n; i++) {
        if (!c_data_hit_data_is_empty(&app->char_data->hit_data.v[i])) {
            target = (int64_t)i;
            break;
        }
    }
    CHECK(target > 0);
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (fr && target > 0) {
        int64_t saved_flag1 = fr->flag1;
        fr->flag1 = 0;
        app_sync_frame_to_ui(app);
        TKC(app->tk, app->btn_flag1_jump, "cget", "-state");
        CHECK_STR_EQ(tkc_result(app->tk), "disabled");
        CHECK_STR_EQ(tkc_var_get(app->tk, app->var_flag1_text), "flag1 \xe2\x86\x92 atck"); /* U+2192 */

        fr->flag1 = target;
        app->current_atck_no = 0;
        const ActionEntry *before_act = app->current_action;
        app_sync_frame_to_ui(app);
        TKC(app->tk, app->btn_flag1_jump, "cget", "-state");
        CHECK_STR_EQ(tkc_result(app->tk), "normal");
        char want_hex[32];
        snprintf(want_hex, sizeof want_hex, "0x%02llX", (unsigned long long)target);
        CHECK(strstr(tkc_var_get(app->tk, app->var_flag1_text), want_hex) != NULL);

        TKC(app->tk, app->btn_flag1_jump, "invoke");
        CHECK_INT_EQ(app->current_atck_no, target);
        CHECK(app->current_action == before_act);
        CHECK(strstr(tkc_var_get(app->tk, app->var_status), want_hex) != NULL);
        fr->flag1 = saved_flag1;
    }
}

static void test_prev_tick_steps_back_across_frames(App *app)
{

    CharSequence seq = {0};
    static const int64_t durs[3] = {3, 0, 2};
    for (int i = 0; i < 3; i++) {
        SeqItem it = {0};
        it.kind = SEQ_ITEM_FRAME;
        it.frame.ctr = durs[i];
        VEC_PUSH(&seq.items, it);
    }
    CharSequence *saved_seq = app->current_seq;
    app->current_seq = &seq;
    app->current_frame_idx = 2;
    app->current_tick_in_frame = 1;

    /* Find the "< Tick" button in pane_dock and invoke it */
    TKC(app->tk, "winfo", "children", app->pane_dock);
    StrList lf = tkc_result_list(app->tk);
    CHECK(lf.n >= 1);
    TKC(app->tk, "winfo", "children", lf.v[0]);
    StrList rows = tkc_result_list(app->tk);
    CHECK(rows.n >= 1);
    TKC(app->tk, "winfo", "children", rows.v[0]);
    StrList btns = tkc_result_list(app->tk);
    const char *prev_btn = NULL;
    for (size_t i = 0; i < btns.n; i++) {
        if (TKC_TRY(app->tk, btns.v[i], "cget", "-text") && !strcmp(tkc_result(app->tk), "< Tick")) {
            prev_btn = btns.v[i];
            break;
        }
    }
    CHECK(prev_btn != NULL);
    if (prev_btn) {
        TKC(app->tk, prev_btn, "invoke"); /* (2, 1) -> (2, 0) */
        CHECK_INT_EQ(app->current_frame_idx, 2);
        CHECK_INT_EQ(app->current_tick_in_frame, 0);

        TKC(app->tk, prev_btn, "invoke"); /* (2, 0) -> skips 0-dur frame 1 -> (0, 2) */
        CHECK_INT_EQ(app->current_frame_idx, 0);
        CHECK_INT_EQ(app->current_tick_in_frame, 2);

        app->current_tick_in_frame = 0;
        TKC(app->tk, prev_btn, "invoke"); /* (0, 0) -> wraps to (2, 1) */
        CHECK_INT_EQ(app->current_frame_idx, 2);
        CHECK_INT_EQ(app->current_tick_in_frame, 1);
    }
    strlist_free(&btns);
    strlist_free(&rows);
    strlist_free(&lf);
    app->current_seq = saved_seq;
    c_data_seq_items_free(&seq.items);
}

static void test_play_step_advances_by_the_clock(App *app)
{

    CharSequence seq = {0};
    for (int i = 0; i < 6; i++) {
        SeqItem it = {0};
        it.kind = SEQ_ITEM_FRAME;
        it.frame.ctr = 10; /* 60 ticks total */
        VEC_PUSH(&seq.items, it);
    }
    CharSequence *saved_seq = app->current_seq;
    app->current_seq = &seq;
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
    tkc_var_set(app->tk, app->var_loop, "0");
    tkc_var_set(app->tk, app->var_speed, "1.0");

    /* Fake clock: read k gives 100.0 + 0.0625 * k => 3.75 ticks per play_step, exact in binary. */
    app_test_clock_set(100.0);
    app_test_clock_step(0.0625);
    app_toggle_play(app);
    CHECK(app->is_playing);
    CHECK_INT_EQ(total_tick_pos(app), 3);
    CHECK(app->tick_accum == 0.75);

    ULONGLONG t0 = GetTickCount64();
    int steps = 1;
    /* The fake clock controls playback math, not how quickly a loaded host dispatches Tk timers. */
    while (steps < 4 && GetTickCount64() - t0 < 10000) {
        app_test_pump(app->tk, 20);
        steps = (int)llround((app_test_clock_state()->next - 100.0) / 0.0625) - 1;
    }
    app_stop_play(app);
    CHECK(steps >= 4);
    int64_t expected_ticks = ((int64_t)steps * 15) / 4;
    double expected_rem = (double)((steps * 15) % 4) * 0.25;
    CHECK_INT_EQ(total_tick_pos(app), expected_ticks);
    CHECK(app->tick_accum == expected_rem);

    app->current_seq = saved_seq;
    c_data_seq_items_free(&seq.items);
}

static void test_scaling_a_state_with_nothing_to_scale_still_pushes_undo(App *app)
{
    /* Dock Q5 (app.py:2837): _scale_current_state_duration pushes undo before knowing whether anything changes. */

    CharSequence seq = {0};
    SeqItem it = {0};
    it.kind = SEQ_ITEM_FRAME;
    it.frame.ctr = 255; /* hold sentinel: skipped by scaling */
    VEC_PUSH(&seq.items, it);

    CharSequence *saved_seq = app->current_seq;
    app->current_seq = &seq;
    app->dirty_data = false;
    size_t undo_before = app->undo_stack.n;

    /* Find the "+25%" button in the Move Timeline panel (a tab of the summary box) and invoke it */
    StrList lf = {0};
    TKC(app->tk, "winfo", "children", app->move_timeline_parent);
    StrList mv_rows = tkc_result_list(app->tk);
    const char *btn_plus = NULL;
    for (size_t r = 0; r < mv_rows.n && !btn_plus; r++) {
        TKC(app->tk, "winfo", "children", mv_rows.v[r]);
        StrList kids = tkc_result_list(app->tk);
        for (size_t k = 0; k < kids.n; k++) {
            if (TKC_TRY(app->tk, kids.v[k], "cget", "-text") && !strcmp(tkc_result(app->tk), "+25%")) {
                btn_plus = kids.v[k];
                break;
            }
        }
        if (btn_plus) TKC(app->tk, btn_plus, "invoke");
        strlist_free(&kids);
    }
    strlist_free(&mv_rows);
    strlist_free(&lf);

    CHECK(btn_plus != NULL);
    CHECK_INT_EQ(app->undo_stack.n, undo_before + 1);
    CHECK(!app->dirty_data);
    CHECK_INT_EQ(seq.items.v[0].frame.ctr, 255);

    app->current_seq = saved_seq;
    c_data_seq_items_free(&seq.items);
}

static void test_an_effect_state_has_no_invuln_spans(App *app)
{

    /* Find an effect action (group 23) */
    const ActionEntry *eff = NULL;
    for (size_t i = 0; i < app->char_data->actions.n; i++) {
        if (app->char_data->actions.v[i].group == FRAME_DATA_GROUP_EFFECT) {
            eff = &app->char_data->actions.v[i];
            break;
        }
    }
    CHECK(eff != NULL);
    if (eff) {
        CHECK(app_jump_to_state(app, eff->group, eff->anim_idx, false));
        size_t n_spans = 99;
        int64_t *spans = app_current_invuln_spans(app, &n_spans);
        CHECK_INT_EQ(n_spans, 0);
        CHECK(spans == NULL);
        app_refresh_timeline(app);
        CHECK_INT_EQ(timeline_tag_count(app, "invuln_bar"), 0);
    }
}

static void test_the_move_timeline_shows_at_most_14_chips(App *app)
{

    McMove *mv = move_catalog_move_new("synthetic_many", "Many States");
    for (int i = 0; i < 20; i++) {
        McState *st = move_catalog_state_new(21, i);
        free(st->label);
        st->label = util_xstrdup("Move: A Very Long State Label Exceeding 22 Characters");
        VEC_PUSH(&mv->states, st);
    }
    const McMove *saved_mv = app->current_move;
    const EdMove *saved_em = app->current_editor_move;
    app->current_move = mv;
    app->current_editor_move = NULL;
    app_refresh_move_timeline(app);

    TKC(app->tk, "winfo", "children", app->move_states_bar);
    StrList kids = tkc_result_list(app->tk);
    CHECK_INT_EQ(kids.n, 14);
    if (kids.n > 0) {
        TKC(app->tk, kids.v[0], "cget", "-text");
        /* Label > 22 code points is truncated to 21 + U+2026 */
        CHECK(strstr(tkc_result(app->tk), "\xe2\x80\xa6") != NULL); /* U+2026 */
    }
    strlist_free(&kids);

    app->current_move = saved_mv;
    app->current_editor_move = saved_em;
    move_catalog_move_free(mv);
}

/* ---- Review focus (a), (b), (d), (e), (f) ---- */

static void test_invalid_frame_edit_is_atomic(App *app)
{

    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    CGFrame orig = *fr;
    app->dirty_data = false;
    size_t undo_before = app->undo_stack.n;

    tkc_var_set_int(app->tk, app->var_fr_ctr, (orig.ctr + 5) & 0x7F);
    tkc_var_set_int(app->tk, app->var_fr_flag1, (orig.flag1 + 1) & 0xFF);
    tkc_var_set(app->tk, app->var_fr_se, "abc");
    tkc_var_set_int(app->tk, app->var_fr_zoom, (orig.zoom + 1) & 0x1F);
    app_on_frame_fields_changed(app);

    /* A late invalid field must leave the model and history untouched. */
    CHECK_INT_EQ(app->undo_stack.n, undo_before);
    CHECK_INT_EQ(fr->ctr, orig.ctr);
    CHECK_INT_EQ(fr->flag1, orig.flag1);
    CHECK_INT_EQ(fr->se, orig.se);
    CHECK_INT_EQ(fr->zoom, orig.zoom);
    CHECK(!app->dirty_data);

    size_t boxes_before = app->char_data->frame_boxes.n;
    tkc_var_set_int(app->tk, app->var_fr_se, orig.se);
    tkc_var_set_int(app->tk, app->var_fr_box, 65536);
    app_on_frame_fields_changed(app);
    CHECK_INT_EQ(app->char_data->frame_boxes.n, boxes_before);
    CHECK_INT_EQ(app->undo_stack.n, undo_before);
    CHECK(!app->dirty_data);
    tkc_var_set_int(app->tk, app->var_fr_box, orig.box);
    app_on_frame_fields_changed(app);
    CHECK_INT_EQ(app->undo_stack.n, undo_before + 1);
    CHECK_INT_EQ(fr->ctr, (orig.ctr + 5) & 0x7F);
    CHECK_INT_EQ(fr->flag1, (orig.flag1 + 1) & 0xFF);
    CHECK(app->dirty_data);
    /* One undo restores the accepted edit. */
    app_undo(app);
    fr = app_current_frame(app);
    CHECK_INT_EQ(fr->ctr, orig.ctr);
    CHECK_INT_EQ(fr->flag1, orig.flag1);
    CHECK_INT_EQ(fr->se, orig.se);
    CHECK_INT_EQ(fr->zoom, orig.zoom);
}

static jmp_buf test_die_jb;
static void test_die_catch(const char *msg)
{
    (void)msg;
    longjmp(test_die_jb, 1);
}

static void test_suppress_is_reset_after_a_sync_that_stops(void)
{
    int errors = 0;
    App *app = app_test_open(&errors);
    CHECK(app != NULL);
    if (!app) return;

    /* Turn var_fr_se into an array so writing it inside app_sync_frame_to_ui dies mid-try. */
    TKC(app->tk, "unset", app->var_fr_se);
    TKC(app->tk, "array", "set", app->var_fr_se, "k 1");

    void (*saved_hook)(const char *) = util_die_hook;
    volatile bool caught = false;
    util_die_hook = test_die_catch;
    if (setjmp(test_die_jb) == 0) app_sync_frame_to_ui(app);
    else caught = true;
    util_die_hook = saved_hook;

    CHECK(caught);
    CHECK(!app->suppress_callbacks);

    /* Restore var_fr_se as a scalar variable and verify normal sync works again. */
    TKC(app->tk, "unset", app->var_fr_se);
    tkc_var_set(app->tk, app->var_fr_se, "0");
    app_sync_frame_to_ui(app);
    CHECK(!app->suppress_callbacks);
    app_test_close(app, &errors);
}

static void test_a_spin_arrow_applies_once_and_pushes_one_undo(App *app)
{

    char *sp = find_frame_spin(app, app->var_fr_ctr);
    CHECK(sp != NULL);
    if (sp) {
        size_t before = app->undo_stack.n;
        int64_t want = (app_current_frame(app)->ctr % 100) + 4;
        tkc_var_set_int(app->tk, app->var_fr_ctr, want);
        TKC(app->tk, sp, "cget", "-command");
        char *cmd = util_xstrdup(tkc_result(app->tk));
        CHECK(cmd[0] != '\0');
        TKC(app->tk, cmd);
        free(cmd);
        CHECK_INT_EQ(app->undo_stack.n, before + 1);
        CHECK_INT_EQ(app_current_frame(app)->ctr, want);
        free(sp);
    }
}

static void test_enter_then_focus_out_pushes_one_undo(App *app)
{

    char *sp = find_frame_spin(app, app->var_fr_ctr);
    CHECK(sp != NULL);
    if (sp) {
        AppField *f = app_field_of(app, sp);
        CHECK(f != NULL);
        size_t before = app->undo_stack.n;
        int64_t want = (app_current_frame(app)->ctr % 100) + 7;
        app_field_focus_in(f);
        tkc_var_set_int(app->tk, app->var_fr_ctr, want);
        app_field_commit(f, "enter");
        app_field_commit(f, "focusout");
        CHECK_INT_EQ(app->undo_stack.n, before + 1);
        CHECK_INT_EQ(app_current_frame(app)->ctr, want);
        free(sp);
    }
}

static void test_stop_play_cancels_the_timer(App *app)
{
    const ActionEntry *a = first_multi_frame_action(app, 3);
    CHECK(a != NULL);
    CHECK(app_jump_to_state(app, a->group, a->anim_idx, false));

    app_test_clock_set(10.0);
    app_test_clock_step(0.0625);
    app_toggle_play(app);
    CHECK(app->is_playing);
    CHECK(app->play_after_id != NULL);
    TKC(app->tk, app->btn_play, "cget", "-text");
    CHECK_STR_EQ(tkc_result(app->tk), "Pause");

    app_stop_play(app);
    CHECK(!app->is_playing);
    CHECK(app->play_after_id == NULL);
    TKC(app->tk, app->btn_play, "cget", "-text");
    CHECK_STR_EQ(tkc_result(app->tk), "Play");

    int64_t idx = app->current_frame_idx;
    int64_t tick = app->current_tick_in_frame;
    app_test_pump(app->tk, 200);
    CHECK_INT_EQ(app->current_frame_idx, idx);
    CHECK_INT_EQ(app->current_tick_in_frame, tick);
}

static void test_a_character_change_stops_the_playback(App *app)
{
    const ActionEntry *a = first_multi_frame_action(app, 3);
    CHECK(a != NULL);
    CHECK(app_jump_to_state(app, a->group, a->anim_idx, false));

    app_test_clock_set(20.0);
    app_test_clock_step(0.0625);
    app_toggle_play(app);
    CHECK(app->is_playing);
    CHECK(app->play_after_id != NULL);

    CHECK(app_test_load_char(app, 0x05));
    CHECK(!app->is_playing);
    CHECK(app->play_after_id == NULL);
    TKC(app->tk, app->btn_play, "cget", "-text");
    CHECK_STR_EQ(tkc_result(app->tk), "Play");
}

static void test_app_free_while_playing_leaves_no_timer(void)
{
    /* Before tkc_free (verify app_dock_free cancels the timer while alive, then app_free before tkc_free) */
    int errors = 0;
    App *app = app_test_open(&errors);
    CHECK(app != NULL);
    if (app) {
        CHECK(app_test_load_char(app, 0x00));
        const ActionEntry *a = first_multi_frame_action(app, 3);
        CHECK(a != NULL);
        CHECK(app_jump_to_state(app, a->group, a->anim_idx, false));
        app_test_clock_set(30.0);
        app_test_clock_step(0.0625);
        app_toggle_play(app);
        CHECK(app->play_after_id != NULL);
        int64_t idx = app->current_frame_idx;
        int64_t tick = app->current_tick_in_frame;
        app_dock_free(app);
        CHECK(app->play_after_id == NULL);
        CHECK(!app->is_playing);
        app_test_pump(app->tk, 80);
        CHECK_INT_EQ(app->current_frame_idx, idx);
        CHECK_INT_EQ(app->current_tick_in_frame, tick);

        /* Now start playing again and call app_free before tkc_free (no event in between, per app.h). */
        app_toggle_play(app);
        CHECK(app->play_after_id != NULL);
        Tkc *tk = app->tk;
        app_free(app);
        tkc_free(tk);
        if (app_clock == app_test_clock_read) app_clock = app_test_clock_state()->saved;
        CHECK_INT_EQ(errors, 0);
    }

    /* After tkc_free */
    errors = 0;
    app = app_test_open(&errors);
    CHECK(app != NULL);
    if (app) {
        CHECK(app_test_load_char(app, 0x00));
        const ActionEntry *a = first_multi_frame_action(app, 3);
        CHECK(a != NULL);
        CHECK(app_jump_to_state(app, a->group, a->anim_idx, false));
        app_test_clock_set(40.0);
        app_test_clock_step(0.0625);
        app_toggle_play(app);
        CHECK(app->play_after_id != NULL);
        Tkc *tk = app->tk;
        tkc_free(tk);
        CHECK(app->play_after_id == NULL);
        app_free(app);
        if (app_clock == app_test_clock_read) app_clock = app_test_clock_state()->saved;
        CHECK_INT_EQ(errors, 0);
    }
}

static void test_the_timing_summary_reads_as_python_formats_it(App *app)
{

    /* Attack without gaps */
    pick_move_dd(app, NULL, "sp_murakumo", "LP", NULL, NULL);
    CHECK(app_jump_to_state(app, 21, 1, false)); /* the pick opens the strip on 21:0 (was: on the attack, 21:1) */
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_timing_summary),
                 "Startup: 16F | Active: 4F | Recovery: 31F | Total: 50F");

    /* Non-attack: the state under the cursor, not the whole strip */
    CHECK(app_jump_to_state(app, 21, 0, false));
    size_t n_frs = 0;
    CGFrame **frs = app_state_frames(app, &n_frs);
    int64_t tot = 0;
    for (size_t i = 0; i < n_frs; i++) tot += app_frame_dur(app, frs[i]);
    free(frs);
    char expect_non[128];
    snprintf(expect_non, sizeof expect_non, "Non-attack / Neutral | Frames: %zu | Total: %lldF", n_frs, (long long)tot);
    CHECK(util_startswith(tkc_var_get(app->tk, app->var_timing_summary), expect_non));

    /* Attack with active gaps (Magneto 5HK) */
    CHECK(app_test_load_char(app, 0x2C));
    pick_move_dd(app, NULL, NULL, NULL, "norm_5hk", NULL);
    CHECK(strstr(tkc_var_get(app->tk, app->var_timing_summary), "F hit)") != NULL);

    /* Empty sequence */
    CharSequence *saved_seq = app->current_seq;
    app->current_seq = NULL;
    app_sync_frame_to_ui(app);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_timing_summary), "No frames");
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_frame_status), "No animation frames");

    /* HOLD frame status */
    CharSequence seq = {0};
    SeqItem it = {0};
    it.kind = SEQ_ITEM_FRAME;
    it.frame.ctr = 255;
    VEC_PUSH(&seq.items, it);
    app->current_seq = &seq;
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
    app_sync_frame_to_ui(app);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_frame_status), "Step 1/1 (step tick 1/30 (HOLD)) | Total 1/30F");

    app->current_seq = saved_seq;
    c_data_seq_items_free(&seq.items);
}

static size_t list_len_cmd(Tkc *tk, const char *a, const char *b, const char *c)
{
    TKC(tk, a, b, c);
    StrList l = tkc_result_list(tk);
    size_t n = l.n;
    strlist_free(&l);
    return n;
}

static size_t dock_trace_count(App *app)
{
    const char *vars[] = {
        app->var_loop,          app->var_speed,    app->var_frame_status, app->var_timing_summary,
        app->var_move_timing,   app->var_move_notes, app->var_live_props, app->var_live_measured,
        app->var_live_recipe,   app->var_fr_ctr,   app->var_fr_spr,       app->var_fr_box,
        app->var_fr_atk,        app->var_fr_ate,   app->var_fr_ng,        app->var_fr_flag1,
        app->var_fr_se,         app->var_fr_zoom,  app->var_fr_prio,      app->var_fr_shadow,
        app->var_fr_prm,        app->var_fr_type,  app->var_fr_spawn,     app->var_flag1_text,
        app->var_fr_flag2,      app->var_fr_rival,
    };
    size_t total = 0;
    for (size_t i = 0; i < sizeof vars / sizeof vars[0]; i++) {
        TKC(app->tk, "trace", "info", "variable", vars[i]);
        StrList l = tkc_result_list(app->tk);
        total += l.n;
        strlist_free(&l);
    }
    return total;
}

static void test_200_move_timeline_refreshes_leave_no_pile_up(App *app)
{
    pick_move_dd(app, NULL, "sp_shouryu", "LP", NULL, NULL);

    app_refresh_move_timeline(app);
    tkc_after_cancel(app->tk, &app->live_after_id);
    tkc_update(app->tk);

    TKC(app->tk, "winfo", "children", app->move_states_bar);
    StrList first_kids = tkc_result_list(app->tk);
    CHECK(first_kids.n > 0 && first_kids.n <= 14);
    char *first_chip = first_kids.n ? util_xstrdup(first_kids.v[0]) : NULL;
    if (first_chip) CHECK(tooltip_of(app->tips, first_chip) != NULL);
    size_t n_kids = first_kids.n;
    strlist_free(&first_kids);

    size_t n_cmds = list_len_cmd(app->tk, "info", "commands", "::mv::cmd*");
    size_t n_vars = list_len_cmd(app->tk, "info", "vars", "::mv::*");
    size_t n_traces = dock_trace_count(app);

    for (int i = 0; i < 200; i++) {
        app_refresh_move_timeline(app);
        tkc_after_cancel(app->tk, &app->live_after_id);
    }
    tkc_update(app->tk);

    TKC(app->tk, "winfo", "children", app->move_states_bar);
    StrList end_kids = tkc_result_list(app->tk);
    CHECK(end_kids.n <= 14);
    CHECK_INT_EQ(end_kids.n, n_kids);
    strlist_free(&end_kids);

    CHECK_INT_EQ(list_len_cmd(app->tk, "info", "commands", "::mv::cmd*"), n_cmds);
    CHECK_INT_EQ(list_len_cmd(app->tk, "info", "vars", "::mv::*"), n_vars);
    CHECK_INT_EQ(dock_trace_count(app), n_traces);
    if (first_chip) {
        CHECK(tooltip_of(app->tips, first_chip) == NULL);
        free(first_chip);
    }
}

/* ---- Split animations (mvc2-naomi-dc-5hr.7.5.1) ---- */

static CharSequence *seq_named(App *app, const char *name)
{
    SmapVal v;
    return smap_get(&app->char_data->sequences, name, &v) ? v.p : NULL;
}

static size_t seq_frame_count(const CharSequence *s)
{
    size_t n = 0;
    CGFrame **frs = s ? c_data_seq_frames(s, &n) : NULL;
    free(frs);
    return n;
}

/* the "NF anim total" the move timeline shows; -1 when it shows none */
static int64_t move_anim_total(App *app)
{
    const char *t = tkc_var_get(app->tk, app->var_move_timing);
    const char *p = t ? strstr(t, "F anim total") : NULL;
    if (!p) return -1;
    while (p > t && p[-1] >= '0' && p[-1] <= '9') p--;
    return strtoll(p, NULL, 10);
}

/* Strider's Legion (22:0) plays pl05_super_00's four frames and then, as the game reads on through the memory, the
 * unreferenced pl05_super_00_loop's two (sprites 276 and 277, 3F each, the second ending and looping). The editor shows
 * those six real frames; Duplicate and Delete work in the declaration that holds the frame, and undo puts it back. */
/* Legion's move holds more than the one state, so the strip is longer than 22:0 and its split declaration: what these checks
 * count is the state under the cursor (app_state_frames), and frame numbers are the strip's (22:0 is its first state). */
static void test_a_split_animation_shows_its_later_declaration(App *app)
{
    AppTestMsgs msgs;
    app_test_record_msgs(app->tk, &msgs);
    CHECK(app_jump_to_state(app, 22, 0, false));
    CHECK(app->current_action && app->current_action->seq_name &&
          !strcmp(app->current_action->seq_name, "pl05_super_00"));
    CharSequence *head = seq_named(app, "pl05_super_00"), *loop = seq_named(app, "pl05_super_00_loop");
    CHECK(head && loop && app->current_seq == head);
    if (!head || !loop || app->current_seq != head) return;
    CHECK(app->strip_states.n > 1);
    CHECK_INT_EQ(app_current_state_first_frame(app), 0);
    CHECK_INT_EQ(seq_frame_count(head), 4);
    CHECK_INT_EQ(seq_frame_count(loop), 2);

    size_t n = 0;
    CGFrame **frs = app_state_frames(app, &n);
    CHECK_INT_EQ(n, 6);
    if (n == 6) {
        CHECK(frs[3] == &head->items.v[3].frame);
        CHECK(frs[4] == &loop->items.v[0].frame && frs[5] == &loop->items.v[1].frame); /* the real frames */
        CHECK_INT_EQ(frs[4]->spr, 276);
        CHECK_INT_EQ(frs[5]->spr, 277);
        CHECK_INT_EQ(app_frame_dur(app, frs[4]), 3);
        CHECK_INT_EQ(app_frame_dur(app, frs[5]), 3);
        CHECK(!(frs[4]->end & CONST_END_OF_DATA) && (frs[5]->end & CONST_END_OF_DATA));
    }
    free(frs);
    app->current_frame_idx = 5; /* the state's last frame */
    app_sync_frame_to_ui(app);
    CGFrame *last = app_current_frame(app);
    CHECK(last && last->spr == 277);

    const char *notes = tkc_var_get(app->tk, app->var_move_notes);
    CHECK(notes && strstr(notes, "summon pose loops at the end of 22:00"));
    CHECK(notes && strstr(notes, "Assists & Timers"));
    CHECK(app_jump_to_state(app, 22, 33, false));
    notes = tkc_var_get(app->tk, app->var_move_notes);
    CHECK(notes && strstr(notes, "22:33 is the recovery animation"));
    CHECK(app_jump_to_state(app, 22, 0, false));

    /* the move timeline's anim total counts the loop too: it equals the frames frame_data_from_char_data shows */
    if (app->current_move) {
        app_refresh_move_timeline(app);
        FdPlDatCharData view;
        frame_data_from_char_data(0x05, app->char_data, &view);
        const McMove *mv = app->current_move;
        const char *vkey = app->current_version_key ? app->current_version_key : "*";
        int air = editor_data_move_air(mv, app->current_editor_move, NULL);
        McStatePtrs filtered = move_catalog_move_states_for(mv, vkey, air, false);
        const McState *const *st_v =
            filtered.n ? (const McState *const *)filtered.v : (const McState *const *)mv->states.v;
        size_t st_n = filtered.n ? filtered.n : mv->states.n;
        int64_t want = 0;
        bool has_legion = false;
        for (size_t i = 0; i < st_n; i++) {
            if (st_v[i]->effect) continue;
            has_legion |= st_v[i]->group == 22 && st_v[i]->anim == 0;
            const FdAnim *an = frame_data_anims_get(&view.anims, st_v[i]->group, st_v[i]->anim);
            for (size_t f = 0; an && f < an->frames.n; f++) want += app_frame_dur(app, &an->frames.v[f]);
        }
        VEC_FREE(&filtered);
        frame_data_free(&view);
        CHECK(has_legion);
        CHECK_INT_EQ(move_anim_total(app), want);
    } else {
        CHECK(0); /* Legion's state selects its move */
    }

    /* Duplicate the first loop frame: the loop declaration grows, pl05_super_00 keeps its four */
    app->current_frame_idx = 4;
    app_sync_frame_to_ui(app);
    app_duplicate_current_frame(app);
    CHECK_INT_EQ(seq_frame_count(head), 4);
    CHECK_INT_EQ(seq_frame_count(loop), 3);
    CHECK_INT_EQ(app->current_frame_idx, 5);
    frs = app_state_frames(app, &n);
    CHECK_INT_EQ(n, 7);
    free(frs);
    app_undo(app);
    loop = seq_named(app, "pl05_super_00_loop");
    head = seq_named(app, "pl05_super_00");
    CHECK_INT_EQ(seq_frame_count(head), 4);
    CHECK_INT_EQ(seq_frame_count(loop), 2);

    /* Delete the ending loop frame: the loop's remaining frame ends it */
    app->current_frame_idx = 5;
    app_delete_current_frame(app);
    CHECK_INT_EQ(seq_frame_count(head), 4);
    CHECK_INT_EQ(seq_frame_count(loop), 1);
    CHECK(loop->items.n && loop->items.v[0].kind == SEQ_ITEM_FRAME && loop->items.v[0].frame.spr == 276 &&
          (loop->items.v[0].frame.end & CONST_END_OF_DATA));
    CHECK(!(head->items.v[3].frame.end & CONST_END_OF_DATA)); /* pl05_super_00 still runs on into the loop */
    CHECK_INT_EQ(app->current_frame_idx, 4);
    CHECK_INT_EQ(msgs.count, 0);

    /* the loop's only frame is refused, and nothing changes */
    app_delete_current_frame(app);
    app_test_check_msg(&msgs, 1, "Delete Frame", "Cannot delete the only frame in a sequence.");
    CHECK_INT_EQ(seq_frame_count(loop), 1);
    CHECK_INT_EQ(seq_frame_count(head), 4);

    app_undo(app);
    loop = seq_named(app, "pl05_super_00_loop");
    CHECK_INT_EQ(seq_frame_count(loop), 2);
    CHECK(loop && loop->items.n > 2 && loop->items.v[1].frame.spr == 277 &&
          (loop->items.v[1].frame.end & CONST_END_OF_DATA) && loop->items.v[2].kind == SEQ_ITEM_NEXT);

    /* a next declaration of the other record kind (EF_FRAME after CG_FRAME) is not run into */
    if (loop && loop->items.n) {
        app->current_frame_idx = 0; /* in 22:0, whose frames are what is counted (without the loop the strip's frame 5 is the next state's) */
        loop->items.v[0].frame.is_ef = true;
        frs = app_state_frames(app, &n);
        CHECK_INT_EQ(n, 4);
        free(frs);
        loop->items.v[0].frame.is_ef = false;
        frs = app_state_frames(app, &n);
        CHECK_INT_EQ(n, 6);
        free(frs);
    }

    /* Ouroboros (22:2) runs the same way into pl05_super_02_loop's one frame */
    CHECK(app_jump_to_state(app, 22, 2, false));
    CharSequence *ouro = seq_named(app, "pl05_super_02"), *oloop = seq_named(app, "pl05_super_02_loop");
    frs = app_state_frames(app, &n);
    CHECK(ouro && oloop && app->current_seq == ouro);
    CHECK_INT_EQ(n, seq_frame_count(ouro) + 1);
    if (oloop && n == seq_frame_count(ouro) + 1) CHECK(frs[n - 1] == &oloop->items.v[0].frame);
    free(frs);
}

/* ---- One strip for all the animation states of a move ---- */

/* The editor move whose states hold (group, anim), narrowed by catalog key and version when given. */
static const EdMove *em_with_state(App *app, int64_t group, int64_t anim, const char *catalog_key, const char *vkey)
{
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        const EdMove *em = &app->editor_moves.v[i];
        if (catalog_key && strcmp(em->catalog_key ? em->catalog_key : "", catalog_key)) continue;
        if (vkey && strcmp(em->vkey ? em->vkey : "", vkey)) continue;
        for (size_t k = 0; k < em->states.n; k++)
            if (em->states.v[k].group == group && em->states.v[k].anim == anim && !em->states.v[k].effect) return em;
    }
    return NULL;
}

/* The strip is exactly the frames of seqs[0..n), each pointing into its own sequence's items (these have no continuation). */
static void check_strip_is(App *app, CharSequence *const *seqs, size_t n)
{
    size_t want = 0, got = 0;
    for (size_t i = 0; i < n; i++) want += seq_frame_count(seqs[i]);
    CGFrame **frs = app_current_frames(app, &got);
    if (got != want) {
        fprintf(stderr, "strip is %zu frames, wanted %zu; states:", got, want);
        for (size_t i = 0; i < app->strip_states.n; i++)
            fprintf(stderr, " %lld:%lld", (long long)app->strip_states.v[i].group, (long long)app->strip_states.v[i].anim);
        fprintf(stderr, " (char %02X)\n", app->char_id);
    }
    CHECK_INT_EQ(got, want);
    size_t at = 0;
    for (size_t i = 0; i < n && got == want; i++)
        for (size_t j = 0; j < seqs[i]->items.n; j++)
            if (seqs[i]->items.v[j].kind == SEQ_ITEM_FRAME) CHECK(frs[at++] == &seqs[i]->items.v[j].frame);
    free(frs);
}

static void check_state_is(App *app, int64_t group, int64_t anim)
{
    CHECK(app->current_action != NULL);
    if (!app->current_action) return;
    CHECK_INT_EQ(app->current_action->group, group);
    CHECK_INT_EQ(app->current_action->anim_idx, anim);
}

static void invoke_dock_button(App *app, const char *text)
{
    TKC(app->tk, "winfo", "children", app->pane_dock);
    StrList lf = tkc_result_list(app->tk);
    strlist_push(&lf, app->move_timeline_parent); /* the move timeline panel is a tab of the summary box now */
    bool done = false;
    for (size_t c = 0; c < lf.n && !done; c++) {
        TKC(app->tk, "winfo", "children", lf.v[c]);
        StrList rows = tkc_result_list(app->tk);
        for (size_t r = 0; r < rows.n && !done; r++) {
            TKC(app->tk, "winfo", "children", rows.v[r]);
            StrList kids = tkc_result_list(app->tk);
            for (size_t k = 0; k < kids.n && !done; k++)
                if (TKC_TRY(app->tk, kids.v[k], "cget", "-text") && !strcmp(tkc_result(app->tk), text)) {
                    TKC(app->tk, kids.v[k], "invoke");
                    done = true;
                }
            strlist_free(&kids);
        }
        strlist_free(&rows);
    }
    strlist_free(&lf);
    CHECK(done);
}

/* Strider's Slide (3+HK) is pl05_crouch_k_03 (a split animation: the game reads on into pl05_crouch_k_03_loop) and then
 * pl05_crouch_k_04: one strip, the cursor on the first state. */
static void test_a_move_of_two_states_is_one_strip(App *app)
{
    const EdMove *em = em_with_state(app, 10, 3, NULL, NULL);
    CHECK(em != NULL);
    CharSequence *s3 = seq_named(app, "pl05_crouch_k_03"), *s4 = seq_named(app, "pl05_crouch_k_04");
    CharSequence *s3loop = seq_named(app, "pl05_crouch_k_03_loop");
    CHECK(s3 && s4 && s3loop);
    if (!em || !s3 || !s4 || !s3loop) return;
    app_pick_editor_move(app, em);
    CHECK(app->current_editor_move == em);
    CHECK_INT_EQ(app->strip_states.n, 2);
    if (app->strip_states.n == 2) { /* the two states in play order; the strip adds k_03's loop declaration between them */
        CHECK_INT_EQ(app->strip_states.v[0].anim, 3);
        CHECK_INT_EQ(app->strip_states.v[1].anim, 4);
    }
    CharSequence *all3[3] = {s3, s3loop, s4};
    check_strip_is(app, all3, 3);
    CHECK_INT_EQ(app->current_frame_idx, 0);
    check_state_is(app, 10, 3);
    CHECK(app->current_seq == s3);

    /* the divider between the two states */
    CHECK_INT_EQ(timeline_tag_count(app, "strip_divider"), 1);
    const EdMove *old_move = app->current_editor_move;
    const McMove *old_catalog = app->current_move;
    int64_t atck = app->current_atck_no;
    bool no_hit = app->no_active_hit_data;
    char *vkey = util_xstrdup(app->current_version_key);

    /* the cursor crossing into the second state changes only the state under it */
    size_t n3 = seq_frame_count(s3) + seq_frame_count(s3loop), n4 = seq_frame_count(s4);
    app_last_frame(app);
    CHECK_INT_EQ(app->current_frame_idx, (int64_t)(n3 + n4) - 1);
    check_state_is(app, 10, 4);
    CHECK(app->current_seq == s4);
    CHECK(app->current_editor_move == old_move && app->current_move == old_catalog);
    CHECK_STR_EQ(app->current_version_key, vkey);
    CHECK_INT_EQ(app->current_atck_no, atck);
    CHECK(app->no_active_hit_data == no_hit);
    free(vkey);
    app_first_frame(app);
    check_state_is(app, 10, 3);
    app->current_frame_idx = (int64_t)n3 - 1;
    app_next_frame(app);
    CHECK_INT_EQ(app->current_frame_idx, (int64_t)n3);
    check_state_is(app, 10, 4);
    CHECK(app->current_seq == s4);

    /* scaling the durations changes the state under the cursor only */
    int64_t before3[64] = {0}, before4[64] = {0};
    size_t i3 = 0, i4 = 0;
    for (size_t j = 0; j < s3->items.n && i3 < 64; j++)
        if (s3->items.v[j].kind == SEQ_ITEM_FRAME) before3[i3++] = s3->items.v[j].frame.ctr;
    for (size_t j = 0; j < s4->items.n && i4 < 64; j++)
        if (s4->items.v[j].kind == SEQ_ITEM_FRAME) before4[i4++] = s4->items.v[j].frame.ctr;
    invoke_dock_button(app, "+25%");
    bool same3 = true, changed4 = false;
    i3 = i4 = 0;
    for (size_t j = 0; j < s3->items.n && i3 < 64; j++)
        if (s3->items.v[j].kind == SEQ_ITEM_FRAME) same3 = same3 && before3[i3++] == s3->items.v[j].frame.ctr;
    for (size_t j = 0; j < s4->items.n && i4 < 64; j++)
        if (s4->items.v[j].kind == SEQ_ITEM_FRAME) changed4 = changed4 || before4[i4++] != s4->items.v[j].frame.ctr;
    CHECK(same3);
    CHECK(changed4);
    app_undo(app);
    app->current_frame_idx = 0;
    app_sync_frame_to_ui(app);

    /* a state that stands alone draws no divider */
    const ActionEntry *idle = &app->char_data->actions.v[0];
    CHECK(app_jump_to_state(app, idle->group, idle->anim_idx, false));
    app_refresh_timeline(app);
    if (app->strip_states.n < 2) CHECK_INT_EQ(timeline_tag_count(app, "strip_divider"), 0);
}

/* ---- The strip's block width, scrolling and keys; where the move timeline panel lives ---- */

static void test_the_strip_layout_gives_each_block_a_minimum_width(void)
{
    double edges[32], total = 0.0;

    /* every share is wide enough: proportional to the durations, the strip as wide as the view */
    static const int64_t fit[4] = {4, 0, 6, 10};
    app_timeline_layout(fit, 4, 200.0, 14.0, edges, &total);
    CHECK(edges[0] == 0.0 && edges[1] == 40.0 && edges[2] == 40.0 && edges[3] == 100.0 && edges[4] == 200.0);
    CHECK(total == 200.0);

    /* narrow blocks get the minimum and the others share what is left: still the width of the view */
    static const int64_t mixed[5] = {1, 1, 1, 1, 100};
    app_timeline_layout(mixed, 5, 200.0, 14.0, edges, &total);
    for (int i = 0; i < 4; i++) CHECK(edges[i + 1] - edges[i] == 14.0);
    CHECK(edges[5] - edges[4] > 143.9 && edges[5] - edges[4] < 144.1);
    CHECK(total > 199.9 && total < 200.1);

    /* too many blocks for the view: all of them the minimum, the strip wider than the view */
    int64_t many[20];
    for (int i = 0; i < 20; i++) many[i] = i % 3 == 2 ? 0 : 1 + i % 5;
    app_timeline_layout(many, 20, 150.0, 14.0, edges, &total);
    size_t nz = 0;
    for (int i = 0; i < 20; i++) {
        if (many[i] > 0) {
            nz++;
            CHECK(edges[i + 1] - edges[i] == 14.0);
        } else {
            CHECK(edges[i + 1] == edges[i]);
        }
    }
    CHECK(total == 14.0 * (double)nz);
    CHECK(total > 150.0);

    /* the click finds the block under x: before the start the first, past the end the last one with ticks */
    CHECK_INT_EQ(app_timeline_block_at(edges, many, 20, -3.0), 0);
    CHECK_INT_EQ(app_timeline_block_at(edges, many, 20, 14.0 * 3 + 1.0), 4);
    CHECK_INT_EQ(app_timeline_block_at(edges, many, 20, total + 50.0), 19);
    static const int64_t none[2] = {0, 0};
    app_timeline_layout(none, 2, 200.0, 14.0, edges, &total);
    CHECK_INT_EQ(app_timeline_block_at(edges, none, 2, 5.0), 2);
}

/* A key or wheel turn on the strip as Tk runs the widget's binding (a generated key event goes to the focus, which a
 * withdrawn window does not have); the return code of the binding: 3 is break. */
static int fire_on_strip(App *app, const char *sequence, const char *delta)
{
    Tkc *tk = app->tk;
    TKC(tk, "bind", app->timeline, sequence);
    StrList w = tkc_result_list(tk);
    int code = -1;
    if (w.n) {
        const char *argv[13] = {w.v[0], app->timeline, "5", "5", "0", "0", "0", "0", "", "", delta, "0", "0"};
        char *script = tkc_list(argv, 13);
        TKC(tk, "catch", script);
        free(script);
        code = atoi(tkc_result(tk));
    }
    strlist_free(&w);
    return code;
}

static char *strip_xview(App *app)
{
    TKC(app->tk, app->timeline, "xview");
    return util_xstrdup(tkc_result(app->tk));
}

static void test_a_long_strip_scrolls_and_follows_the_cursor(App *app)
{
    Tkc *tk = app->tk;
    CharSequence seq = {0};
    enum { N = 200 };
    for (int i = 0; i < N; i++) {
        SeqItem it = {0};
        it.kind = SEQ_ITEM_FRAME;
        it.frame.ctr = 4;
        VEC_PUSH(&seq.items, it);
    }
    CharSequence *saved_seq = app->current_seq;
    app->current_seq = &seq;
    tkc_update(tk);
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
    app_refresh_timeline(app);

    TKC(tk, app->timeline, "cget", "-scrollregion");
    StrList reg = tkc_result_list(tk);
    CHECK_INT_EQ(reg.n, 4);
    if (reg.n == 4) CHECK(atof(reg.v[2]) == 2800.0);
    strlist_free(&reg);
    TKC(tk, "winfo", "manager", app->timeline_scroll);
    CHECK_STR_EQ(tkc_result(tk), "grid");
    TKC(tk, app->timeline, "cget", "-height");
    CHECK_STR_EQ(tkc_result(tk), "50"); /* the band of brackets, the blocks, the selection mark */

    /* a click on the third block, 3 px in: that block, a tick of it */
    app_on_timeline_click(app, 2 * 14.0 + 3.0);
    CHECK_INT_EQ(app->current_frame_idx, 2);

    /* the cursor at the end scrolls the strip there, and back at the start scrolls it back (the first block shows) */
    app_last_frame(app);
    char *xv = strip_xview(app);
    CHECK(atof(strrchr(xv, ' ') + 1) > 0.999);
    free(xv);
    app_first_frame(app);
    xv = strip_xview(app);
    CHECK(atof(xv) == 0.0);
    free(xv);
    for (int i = 0; i < 60; i++) app_next_frame(app);
    CHECK_INT_EQ(app->current_frame_idx, 60);
    xv = strip_xview(app);
    double f0 = atof(xv), f1 = atof(strrchr(xv, ' ') + 1);
    free(xv);
    CHECK(f0 * 2800.0 <= 60 * 14.0 && f1 * 2800.0 >= 61 * 14.0); /* block 60 is inside the view */

    /* the wheel over the strip scrolls it sideways */
    app_first_frame(app);
    CHECK_INT_EQ(fire_on_strip(app, "<MouseWheel>", "-120"), 3);
    xv = strip_xview(app);
    CHECK(atof(xv) > 0.0);
    free(xv);

    /* a strip that fits has no scrollbar and does not scroll */
    app->current_seq = saved_seq;
    CharSequence few = {0};
    for (int i = 0; i < 3; i++) {
        SeqItem it = {0};
        it.kind = SEQ_ITEM_FRAME;
        it.frame.ctr = 10;
        VEC_PUSH(&few.items, it);
    }
    app->current_seq = &few;
    app->current_frame_idx = 0;
    app_refresh_timeline(app);
    TKC(tk, "winfo", "manager", app->timeline_scroll);
    CHECK_STR_EQ(tkc_result(tk), "");
    xv = strip_xview(app);
    CHECK(atof(xv) == 0.0);
    free(xv);

    app->current_seq = saved_seq;
    app->current_frame_idx = 0;
    c_data_seq_items_free(&seq.items);
    c_data_seq_items_free(&few.items);
}

/* Left / Right step the strip's blocks and Ctrl+Left / Ctrl+Right its states, while it has the focus. Strider's Slide
 * (3+HK): pl05_crouch_k_03 and its loop, then pl05_crouch_k_04. */
static void test_the_strip_keys_step_blocks_and_states(App *app)
{
    Tkc *tk = app->tk;
    const EdMove *em = em_with_state(app, 10, 3, NULL, NULL);
    CHECK(em != NULL);
    CharSequence *s3 = seq_named(app, "pl05_crouch_k_03"), *s3loop = seq_named(app, "pl05_crouch_k_03_loop");
    CHECK(s3 && s3loop);
    if (!em || !s3 || !s3loop) return;
    app_pick_editor_move(app, em);
    CHECK_INT_EQ(app->strip_states.n, 2);
    size_t n3 = seq_frame_count(s3) + seq_frame_count(s3loop);
    CHECK_INT_EQ(app->current_frame_idx, 0);

    CHECK_INT_EQ(fire_on_strip(app, "<Right>", "0"), 3);
    CHECK_INT_EQ(app->current_frame_idx, 1);
    CHECK_INT_EQ(fire_on_strip(app, "<Left>", "0"), 3);
    CHECK_INT_EQ(app->current_frame_idx, 0);
    CHECK(strstr(tkc_var_get(tk, app->var_frame_status), "Step 1/") != NULL); /* the status follows as for the buttons */

    CHECK_INT_EQ(fire_on_strip(app, "<Control-Right>", "0"), 3);
    CHECK_INT_EQ(app->current_frame_idx, (int64_t)n3);
    check_state_is(app, 10, 4);
    CHECK_INT_EQ(fire_on_strip(app, "<Control-Right>", "0"), 3); /* no state after the last */
    CHECK_INT_EQ(app->current_frame_idx, (int64_t)n3);
    CHECK_INT_EQ(fire_on_strip(app, "<Right>", "0"), 3);
    CHECK_INT_EQ(app->current_frame_idx, (int64_t)n3 + 1);
    CHECK_INT_EQ(fire_on_strip(app, "<Control-Left>", "0"), 3); /* the first step of the previous state, not of this one */
    CHECK_INT_EQ(app->current_frame_idx, 0);
    check_state_is(app, 10, 3);
    CHECK_INT_EQ(fire_on_strip(app, "<Control-Left>", "0"), 3);
    CHECK_INT_EQ(app->current_frame_idx, 0);

    app_first_frame(app);
}

/* ---- Strip Selection, stage 1: the range of blocks beside the cursor ---- */

/* A strip of n blocks of `dur` ticks each, made the current state's (the strip of a state that is not in strip_states is
 * that state alone). */
static void fake_strip(App *app, CharSequence *seq, size_t n, int64_t dur)
{
    memset(seq, 0, sizeof *seq);
    for (size_t i = 0; i < n; i++) {
        SeqItem it = {0};
        it.kind = SEQ_ITEM_FRAME;
        it.frame.ctr = dur;
        VEC_PUSH(&seq->items, it);
    }
    app->current_seq = seq;
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
    app_strip_sel_reset(app);
    app_refresh_timeline(app);
}

/* The middle x of block idx of a strip of n equal blocks, as the strip lays them out now. */
static double block_mid(App *app, size_t n, size_t idx)
{
    int64_t w = 0;
    TKC(app->tk, "winfo", "width", app->timeline);
    tkc_result_int(app->tk, &w);
    int64_t *durs = util_xmalloc(n * sizeof *durs);
    double *edges = util_xmalloc((n + 1) * sizeof *edges);
    for (size_t i = 0; i < n; i++) durs[i] = 1;
    app_timeline_layout(durs, n, (double)(w > 200 ? w : 200), 14.0, edges, NULL);
    double mid = (edges[idx] + edges[idx + 1]) / 2.0;
    free(durs);
    free(edges);
    return mid;
}

static void check_range(App *app, int64_t first, int64_t last)
{
    CHECK_INT_EQ(app_strip_sel_first(app), first);
    CHECK_INT_EQ(app_strip_sel_last(app), last);
    CHECK_INT_EQ(app_strip_sel_count(app), (size_t)(last - first + 1));
}

/* Runs the strip's binding of `sequence` with this keysym and modifier state, as Tk would; the Tcl return code. */
static int fire_key_on_strip(App *app, const char *sequence, const char *keysym, const char *state)
{
    Tkc *tk = app->tk;
    TKC(tk, "bind", app->timeline, sequence);
    StrList w = tkc_result_list(tk);
    int code = -1;
    if (w.n) {
        const char *argv[13] = {w.v[0], app->timeline, "5", "5", "0", "0", state, "0", keysym, "", "0", "0", "0"};
        char *script = tkc_list(argv, 13);
        TKC(tk, "catch", script);
        free(script);
        code = atoi(tkc_result(tk));
    }
    strlist_free(&w);
    return code;
}

/* A plain click makes the range one block, Shift+click runs it from the anchor, Shift+Left / Shift+Right move its end
 * with the cursor (not past the strip's ends, not with Ctrl held), a plain Left / Right collapse it; the selected blocks
 * carry a mark under them. */
static void test_the_range_follows_clicks_shift_clicks_and_shift_arrows(App *app)
{
    Tkc *tk = app->tk;
    CharSequence *saved = app->current_seq;
    CharSequence seq;
    enum { N = 6 };
    fake_strip(app, &seq, N, 10);
    check_range(app, 0, 0);
    CHECK_INT_EQ(timeline_tag_count(app, "sel_mark"), 1);

    app_on_timeline_press(app, block_mid(app, N, 1), 20.0, false);
    CHECK_INT_EQ(app->current_frame_idx, 1);
    check_range(app, 1, 1);
    app_on_timeline_press(app, block_mid(app, N, 3), 20.0, true);
    CHECK_INT_EQ(app->current_frame_idx, 3);
    check_range(app, 1, 3);
    CHECK(app_strip_sel_has(app, 2) && !app_strip_sel_has(app, 0) && !app_strip_sel_has(app, 4));
    CHECK_INT_EQ(timeline_tag_count(app, "sel_mark"), 3);
    app_on_timeline_press(app, block_mid(app, N, 0), 20.0, true); /* the anchor stays on block 1 */
    CHECK_INT_EQ(app->current_frame_idx, 0);
    check_range(app, 0, 1);
    app_on_timeline_click(app, block_mid(app, N, 2));
    check_range(app, 2, 2);

    /* Shift+Right / Shift+Left through the key table, on the strip */
    CHECK(app_press_key(app, "Shift-Right", app->timeline, 0x1u));
    CHECK_INT_EQ(app->current_frame_idx, 3);
    check_range(app, 2, 3);
    CHECK(app_press_key(app, "Shift-Left", app->timeline, 0x1u));
    CHECK(app_press_key(app, "Shift-Left", app->timeline, 0x1u));
    CHECK_INT_EQ(app->current_frame_idx, 1);
    check_range(app, 1, 2);
    CHECK(!app_press_key(app, "Shift-Left", app->timeline, 0x5u)); /* Ctrl held: not this key */
    CHECK(!app_press_key(app, "Shift-Left", app->canvas, 0x1u));   /* a strip key acts on the strip only */
    check_range(app, 1, 2);
    /* and through the strip's own binding */
    CHECK_INT_EQ(fire_key_on_strip(app, "<Shift-Left>", "Left", "1"), 3);
    CHECK_INT_EQ(app->current_frame_idx, 0);
    check_range(app, 0, 2);
    CHECK_INT_EQ(fire_key_on_strip(app, "<Shift-Left>", "Left", "1"), 3); /* the first block: no wrap */
    check_range(app, 0, 2);
    for (int i = 0; i < N + 2; i++) CHECK(app_press_key(app, "Shift-Right", app->timeline, 0x1u));
    CHECK_INT_EQ(app->current_frame_idx, N - 1);
    check_range(app, 2, N - 1);
    CHECK_INT_EQ(timeline_tag_count(app, "sel_mark"), N - 2);

    /* a plain Left collapses the range on the cursor's block */
    CHECK_INT_EQ(fire_key_on_strip(app, "<Left>", "Left", "0"), 3);
    CHECK_INT_EQ(app->current_frame_idx, N - 2);
    check_range(app, N - 2, N - 2);

    /* a Shift+click generated on the strip */
    char at[32];
    snprintf(at, sizeof at, "%d", (int)block_mid(app, N, 1));
    TKC(tk, "event", "generate", app->timeline, "<Button-1>", "-x", at, "-y", "30", "-state", "1");
    CHECK_INT_EQ(app->current_frame_idx, 1);
    check_range(app, 1, N - 2);
    /* the Edit menu's entries extend it too */
    const char *menu = NULL;
    int index = 0;
    CHECK(app_menu_entry(app, "strip_extend_left", &menu, &index));
    if (menu) {
        char idx[16];
        snprintf(idx, sizeof idx, "%d", index);
        TKC(tk, menu, "entrycget", idx, "-accelerator");
        CHECK_STR_EQ(tkc_result(tk), "Shift+Left");
        TKC(tk, menu, "invoke", idx);
        CHECK_INT_EQ(app->current_frame_idx, 0);
        check_range(app, 0, N - 2);
    }

    app->current_seq = saved;
    app->current_frame_idx = 0;
    app_strip_sel_reset(app);
    c_data_seq_items_free(&seq.items);
    app_refresh_timeline(app);
}

/* A move pick, a state pick, a frame added or removed and a character load make the range the cursor's block again.
 * Strider's Slide (3+HK) and his standing state. */
static void test_the_range_resets_when_the_strip_changes(App *app)
{
    const EdMove *em = em_with_state(app, 10, 3, NULL, NULL);
    CHECK(em != NULL);
    if (!em) return;
    app_pick_editor_move(app, em);
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    CHECK(n >= 4);
    if (n < 4) return;
    app_strip_select(app, 1, 3);
    check_range(app, 1, 3);
    app_pick_editor_move(app, em); /* the same move again: a pick */
    check_range(app, 0, 0);

    app_strip_select(app, 1, 3);
    const ActionEntry *idle = &app->char_data->actions.v[0];
    CHECK(app_jump_to_state(app, idle->group, idle->anim_idx, false));
    CHECK_INT_EQ(app_strip_sel_count(app), 1);
    app_pick_editor_move(app, em);
    check_range(app, 0, 0); /* coming back does not bring the old range back */

    app_strip_select(app, 1, 3);
    app->current_frame_idx = 1;
    app_duplicate_current_frame(app);
    CHECK_INT_EQ(app->current_frame_idx, 2);
    check_range(app, 2, 2);
    app_strip_select(app, 0, 3);
    app_delete_current_frame(app);
    CHECK_INT_EQ(app_strip_sel_count(app), 1);
    CHECK_INT_EQ(app_strip_sel_first(app), app->current_frame_idx);
    app_undo(app);
    app_undo(app);

    app_strip_select(app, 1, 3);
    CHECK(app_load_char(app, app->char_id, false)); /* a reload is a character load */
    CHECK_INT_EQ(app_strip_sel_count(app), 1);
    CHECK_INT_EQ(app_strip_sel_first(app), app->current_frame_idx);
}

/* The first action of the character whose timing (as the timing line computes it) is an attack with `runs` active runs
 * (at least `runs` when or_more), with startup and recovery frames. *t gets that timing (frame_data_timing_free it). */
static const ActionEntry *action_with_runs(App *app, int64_t runs, bool or_more, FdTiming *t)
{
    for (size_t i = 0; i < app->char_data->actions.n; i++) {
        const ActionEntry *a = &app->char_data->actions.v[i];
        size_t n = 0;
        CGFrame **frs = app_anim_frames(app, a->group, a->anim_idx, &n);
        CGFrame *arr = util_xmalloc((n ? n : 1) * sizeof *arr);
        for (size_t k = 0; k < n; k++) arr[k] = *frs[k];
        free(frs);
        frame_data_compute_sequence_timing(arr, n, app->char_data->frame_boxes.v, app->char_data->frame_boxes.n,
                                           FRAME_DATA_HOLD_DUR, false, t);
        free(arr);
        bool ok = t->has_startup && t->startup > 1 && t->recovery > 0 &&
                  (or_more ? t->run_count >= runs : t->run_count == runs);
        if (ok && app_jump_to_state(app, a->group, a->anim_idx, false) && app->current_action == a) return a;
        frame_data_timing_free(t);
    }
    return NULL;
}

/* The ticks of blocks first..last of the strip. */
static int64_t strip_ticks(App *app, int64_t first, int64_t last)
{
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    int64_t sum = 0;
    for (int64_t i = first; i <= last && i >= 0 && (size_t)i < n; i++) sum += app_frame_dur(app, frs[i]);
    free(frs);
    return sum;
}

/* The band over the cursor's state shows its startup, each active run and its recovery, from the timing line's numbers;
 * a press on a bracket selects its blocks and puts the cursor on its first. */
static void check_band_of_state(App *app, const FdTiming *t)
{
    int64_t base = app_current_state_first_frame(app);
    size_t n_state = 0;
    CGFrame **st = app_state_frames(app, &n_state);
    free(st);
    AppStripBrackets br = app_strip_brackets(app);
    AppStripBrackets mine = {0};
    for (size_t b = 0; b < br.n; b++)
        if (br.v[b].first >= base && br.v[b].last < base + (int64_t)n_state) VEC_PUSH(&mine, br.v[b]);
    VEC_FREE(&br);
    CHECK_INT_EQ(mine.n, (size_t)t->run_count + 2);
    if (mine.n == (size_t)t->run_count + 2) {
        CHECK_INT_EQ(mine.v[0].kind, APP_BRACKET_STARTUP);
        CHECK_INT_EQ(strip_ticks(app, mine.v[0].first, mine.v[0].last), t->startup - 1);
        for (int64_t r = 0; r < t->run_count; r++) {
            CHECK_INT_EQ(mine.v[1 + r].kind, APP_BRACKET_ACTIVE);
            CHECK_INT_EQ(mine.v[1 + r].run, r + 1);
            CHECK(mine.v[1 + r].first > mine.v[r].last); /* left to right, apart */
        }
        CHECK_INT_EQ(strip_ticks(app, mine.v[1].first, mine.v[t->run_count].last), t->active);
        CHECK_INT_EQ(mine.v[mine.n - 1].kind, APP_BRACKET_RECOVERY);
        CHECK_INT_EQ(strip_ticks(app, mine.v[mine.n - 1].first, mine.v[mine.n - 1].last), t->recovery);
    }
    CHECK(timeline_tag_count(app, "bracket") >= mine.n);

    /* a press on each bracket, at the middle of its line in the band */
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    int64_t *durs = util_xmalloc((n ? n : 1) * sizeof *durs);
    double *edges = util_xmalloc((n + 1) * sizeof *edges);
    for (size_t i = 0; i < n; i++) durs[i] = app_frame_dur(app, frs[i]);
    free(frs);
    int64_t w = 0;
    TKC(app->tk, "winfo", "width", app->timeline);
    tkc_result_int(app->tk, &w);
    app_timeline_layout(durs, n, (double)(w > 200 ? w : 200), 14.0, edges, NULL);
    for (size_t b = 0; b < mine.n; b++) {
        app_on_timeline_click(app, edges[n] + 50.0); /* the last block first */
        app_on_timeline_press(app, (edges[mine.v[b].first] + edges[mine.v[b].last + 1]) / 2.0, 6.0, false);
        CHECK_INT_EQ(app->current_frame_idx, mine.v[b].first);
        check_range(app, mine.v[b].first, mine.v[b].last);
    }
    /* a Shift+click after a bracket click runs the range from the bracket's first block */
    if (mine.n >= 2) {
        const AppStripBracket *rec = &mine.v[mine.n - 1];
        app_on_timeline_press(app, (edges[mine.v[1].first] + edges[mine.v[1].last + 1]) / 2.0, 6.0, false);
        app_on_timeline_press(app, (edges[rec->last] + edges[rec->last + 1]) / 2.0, 30.0, true);
        check_range(app, mine.v[1].first, rec->last);
    }
    free(durs);
    free(edges);
    VEC_FREE(&mine);
}

/* A state with several active runs: neither Ryu nor Strider has one (their multi-hit moves hit again inside one run), so
 * character 02's first, pl02_crouch_k_02 (two runs). */
static void test_the_band_brackets_several_runs(App *app)
{
    FdTiming t;
    const ActionEntry *several = action_with_runs(app, 2, true, &t);
    CHECK(several != NULL);
    if (several) {
        CHECK_STR_EQ(several->seq_name, "pl02_crouch_k_02");
        check_band_of_state(app, &t);
        frame_data_timing_free(&t);
    }
}

/* A state with one active run (Strider's first), and a state that is no attack. */
static void test_the_band_brackets_one_run(App *app)
{
    FdTiming t;
    const ActionEntry *one = action_with_runs(app, 1, false, &t);
    CHECK(one != NULL);
    if (one) {
        check_band_of_state(app, &t);
        frame_data_timing_free(&t);
    }
    /* a state that is no attack has an empty band */
    const ActionEntry *idle = &app->char_data->actions.v[0];
    CHECK(app_jump_to_state(app, idle->group, idle->anim_idx, false));
    AppStripBrackets br = app_strip_brackets(app);
    size_t n_state = 0;
    CGFrame **st = app_state_frames(app, &n_state);
    CGFrame *arr = util_xmalloc((n_state ? n_state : 1) * sizeof *arr);
    for (size_t k = 0; k < n_state; k++) arr[k] = *st[k];
    free(st);
    frame_data_compute_sequence_timing(arr, n_state, app->char_data->frame_boxes.v, app->char_data->frame_boxes.n,
                                       FRAME_DATA_HOLD_DUR, false, &t);
    free(arr);
    if (!t.has_startup && app->strip_states.n < 2) CHECK_INT_EQ(br.n, 0);
    frame_data_timing_free(&t);
    VEC_FREE(&br);
}

/* Juggernaut's jumping HP (pl29_jump_p_02) names FrameBox 87 on its frames 3 to 10 and nowhere else: with the cursor on
 * one of them the eight blocks carry the shared-box mark, and the box form's share label counts the uses outside the
 * range. */
static void test_shared_boxes_are_marked_and_counted_outside_the_range(App *app)
{
    Tkc *tk = app->tk;
    const ActionEntry *jp = NULL;
    for (size_t i = 0; i < app->char_data->actions.n && !jp; i++)
        if (app->char_data->actions.v[i].seq_name && !strcmp(app->char_data->actions.v[i].seq_name, "pl29_jump_p_02"))
            jp = &app->char_data->actions.v[i];
    CHECK(jp != NULL);
    if (!jp || !app_jump_to_state(app, jp->group, jp->anim_idx, false)) return;
    int64_t base = app_current_state_first_frame(app);
    app->current_frame_idx = base + 3;
    app_strip_sel_reset(app);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    CGFrame *fr = app_current_frame(app);
    CHECK(fr && fr->box == 87);
    CHECK_INT_EQ(timeline_tag_count(app, "share_mark"), 8);
    CHECK_INT_EQ(app_strip_box_uses(app, 87, NULL), 8);
    CHECK(util_startswith(tkc_var_get(tk, app->var_hb_share_info),
                          "FrameBox#87 shared with 7 frames outside the selection | HitBox#"));

    /* a range over three of them, then over all eight */
    app_strip_select(app, base + 3, base + 5);
    app_sync_frame_to_ui(app);
    CHECK(strstr(tkc_var_get(tk, app->var_hb_share_info), "FrameBox#87 shared with 5 frames outside the selection"));
    app_strip_select(app, base + 2, base + 10);
    app_sync_frame_to_ui(app);
    CHECK(strstr(tkc_var_get(tk, app->var_hb_share_info), "FrameBox#87 not used outside the selection"));

    /* frame 2 has a FrameBox of its own: no block is marked */
    app->current_frame_idx = base + 2;
    app_strip_sel_reset(app);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    fr = app_current_frame(app);
    CHECK(fr && fr->box == 86);
    if (fr && app_strip_box_uses(app, fr->box, NULL) == 1) CHECK_INT_EQ(timeline_tag_count(app, "share_mark"), 0);
}

/* The strip menu's entry with this label; -1 for none. */
static int strip_menu_entry(App *app, const char *label)
{
    Tkc *tk = app->tk;
    int64_t last = -1;
    TKC(tk, app->strip_menu, "index", "end");
    tkc_result_int(tk, &last);
    for (int64_t i = 0; i <= last; i++) {
        char idx[32];
        snprintf(idx, sizeof idx, "%lld", (long long)i);
        TKC(tk, app->strip_menu, "type", idx);
        if (strcmp(tkc_result(tk), "command")) continue;
        TKC(tk, app->strip_menu, "entrycget", idx, "-label");
        if (!strcmp(tkc_result(tk), label)) return (int)i;
    }
    return -1;
}

static void invoke_strip_menu(App *app, const char *label)
{
    int i = strip_menu_entry(app, label);
    CHECK(i >= 0);
    if (i < 0) return;
    char idx[16];
    snprintf(idx, sizeof idx, "%d", i);
    TKC(app->tk, app->strip_menu, "invoke", idx);
}

/* A right click moves the cursor to the block (keeping the range when the block is in it) and opens the strip's menu,
 * whose Duplicate Frame and Delete Frame are the buttons' commands; the theme recolours the menu. The menu is never
 * posted here: the test calls the right click without the popup and invokes the entries. */
static void test_the_right_click_menu_duplicates_and_deletes(App *app)
{
    Tkc *tk = app->tk;
    CHECK(app->strip_menu != NULL);
    if (!app->strip_menu) return;
    TKC(tk, "bind", app->timeline, "<Button-3>");
    CHECK(*tkc_result(tk) != '\0');
    TKC(tk, "winfo", "class", app->strip_menu);
    CHECK_STR_EQ(tkc_result(tk), "Menu");
    int dup = strip_menu_entry(app, "Duplicate Frame"), del = strip_menu_entry(app, "Delete Frame");
    CHECK(dup >= 0 && del > dup);
    if (dup >= 0) {
        char idx[16];
        snprintf(idx, sizeof idx, "%d", dup);
        TKC(tk, app->strip_menu, "entrycget", idx, "-accelerator");
        CHECK_STR_EQ(tkc_result(tk), "Ctrl+D");
    }

    const ActionEntry *a = first_multi_frame_action(app, 4);
    CHECK(a != NULL);
    if (!a || !app_jump_to_state(app, a->group, a->anim_idx, false)) return;
    size_t n0 = 0;
    CGFrame **frs = app_current_frames(app, &n0);
    int64_t *durs = util_xmalloc(n0 * sizeof *durs);
    double *edges = util_xmalloc((n0 + 1) * sizeof *edges);
    for (size_t i = 0; i < n0; i++) durs[i] = app_frame_dur(app, frs[i]);
    free(frs);
    int64_t w = 0;
    TKC(tk, "winfo", "width", app->timeline);
    tkc_result_int(tk, &w);
    app_timeline_layout(durs, n0, (double)(w > 200 ? w : 200), 14.0, edges, NULL);
    /* the drawn blocks (some frames may have no ticks) */
    int64_t drawn[64];
    size_t nd = 0;
    for (size_t i = 0; i < n0 && nd < 64; i++)
        if (durs[i]) drawn[nd++] = (int64_t)i;
    CHECK(nd >= 3);
    if (nd >= 3) {
        app_strip_select(app, drawn[0], drawn[2]);
        CHECK(app_strip_context(app, (edges[drawn[1]] + edges[drawn[1] + 1]) / 2.0, 0, 0, false));
        CHECK_INT_EQ(app->current_frame_idx, drawn[1]);
        check_range(app, drawn[0], drawn[2]); /* inside the range: kept */
        CHECK(app_strip_context(app, (edges[drawn[nd - 1]] + edges[drawn[nd - 1] + 1]) / 2.0, 0, 0, false));
        CHECK_INT_EQ(app->current_frame_idx, drawn[nd - 1]);
        check_range(app, drawn[nd - 1], drawn[nd - 1]); /* outside: the block alone */

        CGFrame *fr = app_current_frame(app);
        int64_t spr = fr ? fr->spr : -1;
        invoke_strip_menu(app, "Duplicate Frame");
        size_t n1 = 0;
        frs = app_current_frames(app, &n1);
        free(frs);
        CHECK_INT_EQ(n1, n0 + 1);
        CHECK_INT_EQ(app->current_frame_idx, drawn[nd - 1] + 1);
        CHECK(app_current_frame(app) && app_current_frame(app)->spr == spr);
        CHECK(app->dirty_data);
        invoke_strip_menu(app, "Delete Frame");
        frs = app_current_frames(app, &n1);
        free(frs);
        CHECK_INT_EQ(n1, n0);
    }
    free(durs);
    free(edges);

    /* a theme change recolours the menu */
    char *mode = util_xstrdup(tkc_var_get(tk, app->var_theme));
    app_set_theme(app, "light");
    TKC(tk, app->strip_menu, "cget", "-background");
    CHECK_STR_EQ(tkc_result(tk), theme_c(app->theme, "bg"));
    app_set_theme(app, "dark");
    TKC(tk, app->strip_menu, "cget", "-background");
    CHECK_STR_EQ(tkc_result(tk), theme_c(app->theme, "bg"));
    app_set_theme(app, mode);
    free(mode);
}

/* Copy Boxes on a frame, Paste Boxes on a range of three: the three name the copied FrameBox, as one undo step; the
 * editor is dirty after and clean after the undo. Paste is refused with nothing copied and for another character's
 * copy. The keys and the strip menu reach the same commands. */
static void test_paste_boxes_shares_the_copied_frame_box_over_the_range(App *app)
{
    Tkc *tk = app->tk;
    CHECK(!app->dirty_data);
    /* a state with four drawn frames, three of them on another FrameBox than the first */
    const ActionEntry *pick = NULL;
    for (size_t a = 0; a < app->char_data->actions.n && !pick; a++) {
        const ActionEntry *e = &app->char_data->actions.v[a];
        size_t n = 0;
        CGFrame **frs = app_anim_frames(app, e->group, e->anim_idx, &n);
        bool ok = n >= 4;
        for (size_t i = 0; i < 4 && ok; i++) ok = app_frame_dur(app, frs[i]) > 0;
        for (size_t i = 1; i < 4 && ok; i++) ok = frs[i]->box != frs[0]->box;
        free(frs);
        if (ok && app_jump_to_state(app, e->group, e->anim_idx, false) && app->current_action == e) pick = e;
    }
    CHECK(pick != NULL);
    if (!pick) return;
    int64_t base = app_current_state_first_frame(app);
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    CGFrame *f0 = frs[base], *f1 = frs[base + 1], *f2 = frs[base + 2], *f3 = frs[base + 3];
    free(frs);
    int64_t copied = f0->box, old1 = f1->box, old2 = f2->box, old3 = f3->box;

    /* nothing copied yet: refused, nothing pushed */
    app->boxes_copied = false;
    size_t depth = app->undo_stack.n;
    app->current_frame_idx = base + 1;
    app_strip_select(app, base + 1, base + 3);
    app_paste_boxes(app);
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Paste Boxes refused: nothing copied"));
    CHECK_INT_EQ(app->undo_stack.n, depth);
    CHECK(f1->box == old1);

    /* Copy on frame 0 with the key, paste on 1..3 with the key */
    app->current_frame_idx = base;
    app_strip_sel_reset(app);
    app_sync_frame_to_ui(app);
    CHECK(app_press_key(app, "Control-Shift-C", app->timeline, 0x5u));
    CHECK(app->boxes_copied && app->boxes_copy_box == copied && app->boxes_copy_char == app->char_id);
    CHECK(f0->box == copied); /* a copy changes nothing */
    CHECK(!app->dirty_data);
    app->current_frame_idx = base + 1;
    app_strip_select(app, base + 1, base + 3);
    CHECK(app_press_key(app, "Control-Shift-V", app->timeline, 0x5u));
    CHECK_INT_EQ(app->undo_stack.n, depth + 1); /* one step for the three frames */
    CHECK(f1->box == copied && f2->box == copied && f3->box == copied);
    CHECK(app->dirty_data);
    StrList areas = app_unsaved_areas(app);
    CHECK(areas.n > 0);
    strlist_free(&areas);
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Pasted FrameBox #"));
    CHECK_INT_EQ(timeline_tag_count(app, "share_mark") >= 4, 1); /* the four share the row now */

    app_undo(app);
    CHECK_INT_EQ(app->undo_stack.n, depth);
    frs = app_current_frames(app, &n); /* undo restores a snapshot: the frames are new objects */
    CHECK(n > (size_t)base + 3);
    if (n > (size_t)base + 3) {
        CHECK_INT_EQ(frs[base + 1]->box, old1);
        CHECK_INT_EQ(frs[base + 2]->box, old2);
        CHECK_INT_EQ(frs[base + 3]->box, old3);
        CHECK_INT_EQ(frs[base]->box, copied);
    }
    free(frs);
    app_recompute_dirty(app);
    CHECK(!app->dirty_data);
    areas = app_unsaved_areas(app);
    CHECK_INT_EQ(areas.n, 0);
    strlist_free(&areas);

    /* the strip menu's entries are the same commands; a copy of another character is refused */
    CHECK(strip_menu_entry(app, "Copy Boxes") > strip_menu_entry(app, "Delete Frame"));
    CHECK(strip_menu_entry(app, "Paste Boxes") > strip_menu_entry(app, "Copy Boxes"));
    app->current_frame_idx = base;
    app_strip_sel_reset(app);
    invoke_strip_menu(app, "Copy Boxes");
    CHECK(app->boxes_copied && app->boxes_copy_box == copied);
    app->boxes_copy_char = app->char_id == 0 ? 1 : 0;
    app->current_frame_idx = base + 1;
    app_strip_select(app, base + 1, base + 3);
    depth = app->undo_stack.n;
    invoke_strip_menu(app, "Paste Boxes");
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Paste Boxes refused: the boxes were copied from character"));
    CHECK_INT_EQ(app->undo_stack.n, depth);
    frs = app_current_frames(app, &n);
    if (n > (size_t)base + 1) CHECK_INT_EQ(frs[base + 1]->box, old1);
    free(frs);
    app->boxes_copied = false;
}

/* Dragging with the left button held across the blocks moves the cursor to the block under the pointer; the range stays
 * as the press made it, and the release ends the drag. */
static void test_dragging_across_the_blocks_scrubs_the_cursor(App *app)
{
    Tkc *tk = app->tk;
    CharSequence *saved = app->current_seq;
    CharSequence seq;
    enum { N = 6 };
    fake_strip(app, &seq, N, 10);
    char at[32];
    snprintf(at, sizeof at, "%d", (int)block_mid(app, N, 1));
    TKC(tk, "event", "generate", app->timeline, "<Button-1>", "-x", at, "-y", "30");
    CHECK_INT_EQ(app->current_frame_idx, 1);
    check_range(app, 1, 1);
    snprintf(at, sizeof at, "%d", (int)block_mid(app, N, 3));
    TKC(tk, "event", "generate", app->timeline, "<B1-Motion>", "-x", at, "-y", "30", "-state", "256");
    CHECK_INT_EQ(app->current_frame_idx, 3);
    check_range(app, 1, 1); /* the press's range */
    snprintf(at, sizeof at, "%d", (int)block_mid(app, N, 4));
    TKC(tk, "event", "generate", app->timeline, "<B1-Motion>", "-x", at, "-y", "30", "-state", "256");
    CHECK_INT_EQ(app->current_frame_idx, 4);
    CHECK(strstr(tkc_var_get(tk, app->var_frame_status), "Step 5/") != NULL); /* the fields follow */
    TKC(tk, "event", "generate", app->timeline, "<ButtonRelease-1>", "-x", at, "-y", "30", "-state", "256");
    app_on_timeline_scrub(app, block_mid(app, N, 0)); /* after the release a motion moves nothing */
    CHECK_INT_EQ(app->current_frame_idx, 4);

    /* a Shift+press keeps its range while the drag moves the cursor */
    app_on_timeline_click(app, block_mid(app, N, 0));
    app_on_timeline_press(app, block_mid(app, N, 2), 30.0, true);
    check_range(app, 0, 2);
    app_on_timeline_scrub(app, block_mid(app, N, 5));
    CHECK_INT_EQ(app->current_frame_idx, 5);
    check_range(app, 0, 2);
    app_on_timeline_release(app);

    app->current_seq = saved;
    app->current_frame_idx = 0;
    app_strip_sel_reset(app);
    c_data_seq_items_free(&seq.items);
    app_refresh_timeline(app);
}

/* The move timeline panel is the second tab of the Move Property Summary box. */
static void test_the_move_timeline_panel_is_a_tab_of_the_summary_box(App *app)
{
    Tkc *tk = app->tk;
    CHECK(app->summary_nb && app->move_timeline_parent);
    TKC(tk, "winfo", "parent", app->move_timeline_parent);
    CHECK_STR_EQ(tkc_result(tk), app->summary_nb);
    TKC(tk, "winfo", "class", app->summary_nb);
    CHECK_STR_EQ(tkc_result(tk), "TNotebook");
    TKC(tk, app->summary_nb, "tabs");
    StrList tabs = tkc_result_list(tk);
    CHECK_INT_EQ(tabs.n, 2);
    if (tabs.n == 2) {
        TKC(tk, app->summary_nb, "tab", tabs.v[0], "-text");
        CHECK_STR_EQ(tkc_result(tk), "Summary");
        TKC(tk, app->summary_nb, "tab", tabs.v[1], "-text");
        CHECK_STR_EQ(tkc_result(tk), "Move Timeline");
        CHECK_STR_EQ(tabs.v[1], app->move_timeline_parent);
    }
    strlist_free(&tabs);
    size_t plen = strlen(app->move_timeline_parent);
    CHECK(strncmp(app->btn_preview_move, app->move_timeline_parent, plen) == 0);
    CHECK(strncmp(app->preview_duration_label, app->move_timeline_parent, plen) == 0);
    CHECK(strncmp(app->move_states_bar, app->move_timeline_parent, plen) == 0);

    /* the box that holds the notebook is the labelframe of the summary; the dock keeps only the player */
    TKC(tk, "winfo", "parent", app->summary_nb);
    char *box = util_xstrdup(tkc_result(tk));
    TKC(tk, "winfo", "class", box);
    CHECK_STR_EQ(tkc_result(tk), "TLabelframe");
    free(box);
    TKC(tk, "winfo", "children", app->pane_dock);
    StrList kids = tkc_result_list(tk);
    CHECK_INT_EQ(kids.n, 1);
    strlist_free(&kids);
}

/* Ame no Murakumo: 21:00 start-up then 21:01 dash and slash, for LP and for HP. */
static void test_ame_no_murakumo_is_one_strip_per_version(App *app)
{
    const char *versions[2] = {"LP", "HP"};
    for (int v = 0; v < 2; v++) {
        const EdMove *em = em_with_state(app, 21, 0, "sp_murakumo", versions[v]);
        CHECK(em != NULL);
        if (!em) continue;
        app_pick_editor_move(app, em);
        CHECK_STR_EQ(app->current_version_key, versions[v]);
        const ActionEntry *a0 = NULL, *a1 = NULL;
        for (size_t i = 0; i < app->char_data->actions.n; i++) {
            const ActionEntry *a = &app->char_data->actions.v[i];
            if (a->group == 21 && a->anim_idx == 0) a0 = a;
            if (a->group == 21 && a->anim_idx == 1) a1 = a;
        }
        CHECK(a0 && a1);
        if (!a0 || !a1) continue;
        /* 21:0 is pl05_special_00, whose last frame has no END_OF_DATA: the game reads on into pl05_special_00_loop, so
         * the state is those two declarations; 21:1 is pl05_special_01 on its own. The strip is all three, in that order. */
        CharSequence *s0 = seq_named(app, a0->seq_name), *s1 = seq_named(app, a1->seq_name);
        char loop_name[128];
        snprintf(loop_name, sizeof loop_name, "%s_loop", a0->seq_name);
        CharSequence *s0loop = seq_named(app, loop_name);
        CHECK(s0 && s0loop && s1);
        if (!s0 || !s0loop || !s1) continue;
        CHECK_INT_EQ(app->strip_states.n, 2);
        if (app->strip_states.n == 2) {
            CHECK_INT_EQ(app->strip_states.v[0].group, 21);
            CHECK_INT_EQ(app->strip_states.v[0].anim, 0);
            CHECK_INT_EQ(app->strip_states.v[1].group, 21);
            CHECK_INT_EQ(app->strip_states.v[1].anim, 1);
        }
        CharSequence *chain[3] = {s0, s0loop, s1};
        check_strip_is(app, chain, 3);
        CHECK_INT_EQ(app->current_frame_idx, 0);
        check_state_is(app, 21, 0);
        CHECK_INT_EQ(timeline_tag_count(app, "strip_divider"), 1);
        app_last_frame(app); /* the last frame is the second state's, and back */
        check_state_is(app, 21, 1);
        app_first_frame(app);
        check_state_is(app, 21, 0);
        CHECK_INT_EQ(timeline_tag_count(app, "strip_divider"), 1);
    }
}

/* Moving the cursor across the states leaves the pick (the move, the version, the hit row) as it was. */
static void test_the_cursor_crossing_states_keeps_the_hit_row(App *app)
{
    const EdMove *em = em_with_state(app, 21, 0, "sp_murakumo", "HP");
    CHECK(em != NULL);
    if (!em) return;
    app_pick_editor_move(app, em);
    int64_t atck = app->current_atck_no;
    bool no_hit = app->no_active_hit_data;
    const McMove *mv = app->current_move;
    check_state_is(app, 21, 0); /* the strip opens at its beginning ... */
    app_last_frame(app);
    check_state_is(app, 21, 1);
    CHECK_INT_EQ(app->current_atck_no, atck); /* ... and the hit row the pick chose stays */
    CHECK(app->no_active_hit_data == no_hit && app->current_move == mv && app->current_editor_move == em);
    int64_t row = -1;
    util_py_int(tkc_var_get(app->tk, app->var_hit_row), 10, &row);
    CHECK_INT_EQ(row, atck);
}

/* Undo after an edit on a frame of the second state puts the cursor back on that frame. */
static void test_undo_after_an_edit_in_the_second_state_keeps_the_frame(App *app)
{
    const EdMove *em = em_with_state(app, 10, 3, NULL, NULL);
    CHECK(em != NULL);
    if (!em) return;
    app_pick_editor_move(app, em);
    CHECK_INT_EQ(app->strip_states.n, 2);
    app_last_frame(app);
    int64_t idx = app->current_frame_idx;
    check_state_is(app, 10, 4);
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (!fr) return;
    int64_t old_ctr = fr->ctr;
    tkc_var_set_int(app->tk, app->var_fr_ctr, old_ctr == 7 ? 8 : 7);
    app_on_frame_fields_changed(app);
    CHECK(app_current_frame(app)->ctr != old_ctr);
    app_undo(app);
    CHECK_INT_EQ(app->current_frame_idx, idx);
    check_state_is(app, 10, 4);
    CHECK(app_current_frame(app) && app_current_frame(app)->ctr == old_ctr); /* undo restores a snapshot: the frame is a new object */
    app_redo(app);
    CHECK_INT_EQ(app->current_frame_idx, idx);
    check_state_is(app, 10, 4);
    app_undo(app);
}

static void test_whole_move_preview_preserves_raw_editor(App *app)
{
    /* An unselected recipe must not leave an invocable stale preview. */
    const EdMove *saved_move = app->current_editor_move;
    app->current_editor_move = NULL;
    app_move_preview_summary(app, NULL);
    TKC(app->tk, app->btn_preview_move, "instate", "disabled");
    CHECK_STR_EQ(tkc_result(app->tk), "1");
    TKC(app->tk, app->btn_preview_move, "invoke");
    CHECK_INT_EQ(app_move_preview_total(app), 0);
    app->current_editor_move = saved_move;
    const EdMove *move = pick_move_dd(app, "Hypers", "sp_legion", NULL, NULL, NULL);
    if (move) {
        const ActionEntry *action = app->current_action;
        size_t frame = app->current_frame_idx;
        CGFrame *raw = app_current_frame(app);
        TKC(app->tk, app->btn_preview_move, "invoke");
        CHECK_INT_EQ(app_move_preview_total(app), 114);
        CHECK_INT_EQ(app_move_preview_tick(app), 0);
        char *countdown = app_move_preview_countdown_text(app, 0);
        CHECK(countdown == NULL);
        free(countdown);
        /* the two line numbers follow s_pl05.c, so only the words around them are pinned */
        const char *expected = "Held by legion_move: timer0 = 8 (s_pl05.c:";
        bool found_countdown = false;
        for (int64_t tick = 1; tick < app_move_preview_total(app); tick++) {
            countdown = app_move_preview_countdown_text(app, tick);
            found_countdown = countdown && util_startswith(countdown, expected) && strstr(countdown, "), ends s_pl05.c:");
            free(countdown);
            if (found_countdown) break;
        }
        CHECK(found_countdown);
        app_move_preview_seek(app, 100);
        CHECK_INT_EQ(app_move_preview_tick(app), 100);
        app_move_preview_seek(app, 9999);
        /* the move is 114 ticks; its shots outlive it, so the strip runs to the end of the longest shot track */
        CHECK_INT_EQ(app_move_preview_total(app), 114);
        CHECK(app_move_preview_ticks(app) >= 114);
        CHECK_INT_EQ(app_move_preview_tick(app), app_move_preview_ticks(app) - 1);
        app_move_preview_seek(app, -1);
        CHECK_INT_EQ(app_move_preview_tick(app), 0);
        CHECK(app->current_action == action);
        CHECK_INT_EQ(app->current_frame_idx, frame);
        CHECK(app_current_frame(app) == raw);
        app_close_move_preview(app);
        CHECK_INT_EQ(app_move_preview_total(app), 0);
        CHECK_INT_EQ(app_move_preview_tick(app), -1);
        TKC(app->tk, app->btn_preview_move, "instate", "!disabled");
        CHECK_STR_EQ(tkc_result(app->tk), "1");
        TKC(app->tk, app->btn_preview_move, "invoke");
        CHECK_INT_EQ(app_move_preview_total(app), 114);
        CHECK(app_test_load_char(app, 0x0d));
        CHECK_INT_EQ(app_move_preview_total(app), 0);
    }
    CHECK(app_test_load_char(app, 0x00));
    move = pick_move_dd(app, "Assists", NULL, NULL, NULL, "alpha");
    if (move) {
        CHECK(move->row == NULL);
        const ActionEntry *action = app->current_action;
        size_t frame = app->current_frame_idx;
        CGFrame *raw = app_current_frame(app);
        TKC(app->tk, app->btn_preview_move, "instate", "!disabled");
        CHECK_STR_EQ(tkc_result(app->tk), "1");
        TKC(app->tk, app->btn_preview_move, "invoke");
        CHECK_INT_EQ(app_move_preview_total(app), 85);
        app_move_preview_seek(app, 9999);
        CHECK_INT_EQ(app_move_preview_tick(app), 84);
        CHECK(app->current_action == action);
        CHECK_INT_EQ(app->current_frame_idx, frame);
        CHECK(app_current_frame(app) == raw);
        app_close_move_preview(app);
        CHECK_INT_EQ(app_move_preview_total(app), 0);
    }
}

/* ---- one editor for the suite (app_test.h) ----
 *
 * app_test_shared_end puts the character's data back, but not the ui variables these tests set (looping, speed, the
 * clone option, the box slot) nor the selected slot and attack number: run_on keeps them and puts them back. */
typedef struct {
    char *loop, *speed, *clone, *slot;
    const char *selected_slot;
    int64_t atck_no;
} DockUi;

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

/* Runs one test on the suite's editor showing character id, then hands the editor back. */
/* A frame field holding what it cannot read says so in the status line and the Output pane (it went only to stderr
 * before), and the frame stays as it was. */
static void test_an_unreadable_frame_field_reports_why(App *app)
{
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (!fr) return;
    CGFrame before = *fr;
    char *old = util_xstrdup(tkc_var_get(app->tk, app->var_fr_ctr));
    tkc_var_set(app->tk, app->var_fr_ctr, "abc");
    app_on_frame_fields_changed(app);
    app_test_check_reported(app, "Expected a number but got \"abc\"");
    CHECK(!memcmp(&before, app_current_frame(app), sizeof before));
    tkc_var_set(app->tk, app->var_fr_ctr, old);
    free(old);
}

static void run_on(int id, void (*test)(App *))
{
    App *app = app_test_shared_get(id);
    if (!app) return;
    DockUi ui = {ui_get(app, app->var_loop), ui_get(app, app->var_speed), ui_get(app, app->var_clone_shared),
                 ui_get(app, app->var_hb_slot), app->selected_box_slot, app->current_atck_no};
    test(app);
    app_stop_play(app);
    ui_put(app, app->var_loop, &ui.loop);
    ui_put(app, app->var_speed, &ui.speed);
    ui_put(app, app->var_clone_shared, &ui.clone);
    ui_put(app, app->var_hb_slot, &ui.slot);
    app->selected_box_slot = ui.selected_slot;
    app->current_atck_no = ui.atck_no;
    app_test_shared_end();
}

/* ---- the sound beside "se:" (app_sound.c) ---- */

/* a copy of Ryu's and the shared names in the scratch folder, which the App is told to use; malloc'ed */
static char *sound_names_copy(App *app)
{
    char *dir = util_path_join(test_tmp(), "dock_sound_names");
    util_mkdirs(dir);
    static const int files[2] = {0x00, SOUND_NAMES_EFFECTS};
    char *from_dir = util_path_join(test_root(), SOUND_NAMES_DIR);
    for (int i = 0; i < 2; i++) {
        char *from = sound_names_path(from_dir, files[i]), *to = sound_names_path(dir, files[i]);
        size_t len = 0;
        unsigned char *bytes = util_read_bytes(from, &len);
        CHECK(bytes != NULL);
        if (bytes) CHECK(util_write_bytes(to, bytes, len));
        free(bytes);
        free(from);
        free(to);
    }
    free(from_dir);
    app_sound_set_names_dir(app, dir);
    return dir;
}

static void set_se(App *app, int se)
{
    tkc_var_set_int(app->tk, app->var_fr_se, se);
    app_on_frame_fields_changed(app);
}

static bool a_change_says(App *app, const char *part)
{
    const AppChangeVec *changes = app_changes(app);
    for (size_t i = 0; i < changes->n; i++) {
        if (strstr(changes->v[i].line, part)) return true;
    }
    return false;
}

static void test_the_sound_of_a_frame_is_named_and_can_be_renamed(App *app)
{
    Tkc *tk = app->tk;
    CHECK(app_jump_to_state(app, 21, 2, false));
    CHECK(app_current_frame(app) != NULL);
    if (!app_current_frame(app)) return;
    char *dir = sound_names_copy(app);
    char *repo_dir = util_path_join(test_root(), SOUND_NAMES_DIR);
    char *repo_path = sound_names_path(repo_dir, 0x00);
    char *repo_before = util_read_text(repo_path);
    char *path = sound_names_path(dir, 0x00);
    int64_t orig = app_current_frame(app)->se;

    set_se(app, 0);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sound_name), "no sound");
    TKC(tk, app->sound_rename_btn, "instate", "disabled");
    CHECK_STR_EQ(tkc_result(tk), "1");
    set_se(app, 100);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sound_name), "plays nothing");
    set_se(app, 148); /* shared effect 20 */
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sound_name), "effect 20: swing, light (?)");
    TKC(tk, app->sound_rename_btn, "instate", "disabled");
    CHECK_STR_EQ(tkc_result(tk), "0");
    CHECK(a_change_says(app, "(effect: swing, light)"));

    set_se(app, 21); /* a voice of Ryu's own */
    SoundNames names = {0};
    char *err = NULL;
    CHECK(sound_names_load(path, &names, &err));
    const SoundName *n = sound_names_get(&names, 21);
    CHECK(n != NULL && !n->heard);
    char want[200];
    snprintf(want, sizeof want, "voice 21: %s (?)", n ? n->name : "");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sound_name), want);

    /* Rename...: the window starts with the name, Save writes the file at once; no undo step, no change */
    size_t changes_before = app_changes(app)->n, undo_before = app->undo_stack.n;
    app_sound_rename_open(app);
    CHECK(app->sound_win != NULL);
    if (app->sound_win) {
        CHECK_STR_EQ(tkc_var_get(tk, app->var_sound_new), n ? n->name : "");
        tkc_var_set(tk, app->var_sound_new, "Hado-KEN!");
        CHECK(app_sound_rename_ok(app));
    }
    CHECK(app->sound_win == NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sound_name), "voice 21: Hado-KEN!");
    CHECK_INT_EQ(app_changes(app)->n, changes_before);
    CHECK_INT_EQ(app->undo_stack.n, undo_before);
    CHECK(sound_names_load(path, &names, &err));
    n = sound_names_get(&names, 21);
    CHECK(n && n->heard && !strcmp(n->name, "Hado-KEN!"));
    CHECK(a_change_says(app, "(voice: Hado-KEN!)"));

    /* an empty name is refused and the window stays */
    app_sound_rename_open(app);
    tkc_var_set(tk, app->var_sound_new, "  ");
    CHECK(!app_sound_rename_ok(app));
    CHECK(app->sound_win != NULL);
    if (app->sound_win) tkc_destroy(tk, app->sound_win);
    CHECK(app->sound_win == NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sound_name), "voice 21: Hado-KEN!");

    char *repo_after = util_read_text(repo_path);
    CHECK(repo_before && repo_after && !strcmp(repo_before, repo_after)); /* only the copy was written */

    /* undo gives the frame its sound and the label its name back */
    while (app_current_frame(app)->se != orig && app->undo_stack.n) app_undo(app);
    CHECK_INT_EQ(app_current_frame(app)->se, orig);

    sound_names_free(&names);
    free(err);
    free(repo_after);
    free(repo_before);
    free(path);
    free(repo_path);
    free(repo_dir);
    free(dir);
    app_sound_set_names_dir(app, NULL);
}

/* a number with no recording in the disc's bank says so beside "se:", and says nothing of it without the bank */
static void test_a_silent_sound_says_so(App *app)
{
    Tkc *tk = app->tk;
    char *disc = util_path_join(test_root(), SOUND_NAMES_DISC_DIR);
    char *bank = sound_names_bank_path(disc, 0x00);
    bool there = util_file_exists(bank);
    free(bank);
    free(disc);
    if (!there) {
        fprintf(stderr, "  app_dock: no PL00_VOI.BIN under ports/build-dist/disc, the silent case is not run\n");
        return;
    }
    CHECK(app_jump_to_state(app, 21, 2, false));
    if (!app_current_frame(app)) return;
    int64_t orig = app_current_frame(app)->se;
    char *dir = sound_names_copy(app); /* a fresh copy: the rename test wrote into the last one */
    char *path = sound_names_path(dir, 0x00);
    SoundNames names = {0};
    char *err = NULL;
    CHECK(sound_names_load(path, &names, &err));

    set_se(app, 6); /* an empty entry that nothing uses */
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sound_name), "voice 6: empty, plays nothing");
    set_se(app, 60); /* past the table of Ryu's bank */
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sound_name), "voice 60: empty, plays nothing");

    /* a silent number with a name: the name, then what it does */
    sound_names_set(&names, 6, false, "5LP", "");
    CHECK(sound_names_save(path, &names, &err));
    app_sound_set_names_dir(app, dir);
    set_se(app, 6);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sound_name), "voice 6: 5LP (?) (plays nothing)");

    /* a number with a recording says nothing of the kind */
    set_se(app, 21);
    CHECK(strstr(tkc_var_get(tk, app->var_sound_name), "plays nothing") == NULL);

    /* no disc: the name alone */
    set_se(app, 6);
    char *root = app->repo_root;
    app->repo_root = (char *)test_tmp();
    app_sound_refresh(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sound_name), "voice 6: 5LP (?)");
    app->repo_root = root;
    app_sound_refresh(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sound_name), "voice 6: 5LP (?) (plays nothing)");

    while (app_current_frame(app)->se != orig && app->undo_stack.n) app_undo(app);
    sound_names_free(&names);
    free(err);
    free(path);
    free(dir);
    app_sound_set_names_dir(app, NULL);
}

/* a voice and an effect made from the disc by the port's sound code; nothing is handed to Windows */
static void test_play_makes_the_sound_on_show(App *app)
{
    char *driver = util_path_join(test_root(), "ports/build-dist/disc/AICADRV.BIN");
    bool disc = util_file_exists(driver);
    free(driver);
    if (!disc) {
        fprintf(stderr, "  app_dock: no AICADRV.BIN under ports/build-dist/disc, the Play case is not run\n");
        return;
    }
    CHECK(app_jump_to_state(app, 21, 2, false));
    if (!app_current_frame(app)) return;
    int64_t orig = app_current_frame(app)->se;
    app->sound_play_muted = true;
    set_se(app, 0);
    CHECK(!app_sound_play(app));
    static const int ses[2] = {21, 148}; /* a voice of Ryu's, a shared effect */
    for (int i = 0; i < 2; i++) {
        set_se(app, ses[i]);
        app->sound_played_frames = 0;
        CHECK(app_sound_play(app));
        CHECK(app->sound_played_frames > 0);
        /* shorter than the cut: the sound ended by itself */
        CHECK(app->sound_played_frames < (size_t)44100 * 5);
        fprintf(stderr, "  app_dock: se %d made %zu samples\n", ses[i], app->sound_played_frames);
    }
    /* Ryu's bank has an empty entry there: nothing plays, and the status line says so */
    set_se(app, 6);
    CHECK(!app_sound_play(app));
    CHECK_INT_EQ(app->sound_played_frames, 0);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), "Voice 6 plays nothing");
    app->sound_play_muted = false;
    while (app_current_frame(app)->se != orig && app->undo_stack.n) app_undo(app);
}

void suite_app_dock(void)
{
    /* One editor for the suite, the tests in an order that keeps a character on screen as long as it can: Ryu (loaded by
     * app_new), Hiryu (the end of the character-change test loads it), Ryu again (the end of the move-preview test),
     * Hiryu and Magneto (the timing summary), Spider-Man and Akuma. */
    run_on(0x00, test_11_invuln_on_timeline_and_summary);
    run_on(0x00, test_13_spawn_checkbox_toggles_bit_0x80_and_undoes);
    run_on(0x00, test_18_live_readout_matches_measured_then_edit_highlights_and_undo_clears);
    run_on(0x00, test_19_live_readout_assist_and_unmeasured);
    run_on(0x00, test_ctrl_d_duplicates_and_ctrl_delete_removes_the_frame);
    run_on(0x00, test_ctrl_d_and_ctrl_delete_leave_a_text_field_alone);
    run_on(0x00, test_frame_field_applies_on_focus_loss);
    run_on(0x00, test_unusable_frame_value_turns_the_field_red);
    run_on(0x00, test_playback_keys_move_the_frame);
    run_on(0x00, test_playback_keys_leave_a_number_field_alone);
    run_on(0x00, test_preview_uses_runtime_zero_and_hold_durations);
    run_on(0x00, test_playback_skips_zero_duration_rows);
    run_on(0x00, test_frame_groups_fold_by_click_enter_and_space);
    run_on(0x00, test_folded_groups_are_remembered);
    run_on(0x00, test_frame_field_groups_wrap_with_the_width_and_keep_reading_order);
    run_on(0x00, test_folding_groups_lets_more_fit_on_a_row);
    run_on(0x00, test_undo_and_redo_keep_the_selected_box_and_frame);
    run_on(0x00, test_a_timeline_click_picks_the_frame_and_the_tick);
    test_the_strip_layout_gives_each_block_a_minimum_width();
    run_on(0x00, test_the_move_timeline_panel_is_a_tab_of_the_summary_box);
    run_on(0x00, test_a_long_strip_scrolls_and_follows_the_cursor);
    run_on(0x00, test_the_strip_fills_its_bar_once_it_has_a_size);
    run_on(0x00, test_a_click_picks_the_frame_drawn_under_the_pointer);
    run_on(0x00, test_the_range_follows_clicks_shift_clicks_and_shift_arrows);
    run_on(0x00, test_the_right_click_menu_duplicates_and_deletes);
    run_on(0x00, test_paste_boxes_shares_the_copied_frame_box_over_the_range);
    run_on(0x00, test_dragging_across_the_blocks_scrubs_the_cursor);
    run_on(0x00, test_the_flag1_button_jumps_to_its_attack);
    run_on(0x00, test_prev_tick_steps_back_across_frames);
    run_on(0x00, test_play_step_advances_by_the_clock);
    run_on(0x00, test_scaling_a_state_with_nothing_to_scale_still_pushes_undo);
    run_on(0x00, test_an_effect_state_has_no_invuln_spans);
    run_on(0x00, test_the_move_timeline_shows_at_most_14_chips);
    run_on(0x00, test_invalid_frame_edit_is_atomic);
    run_on(0x00, test_a_spin_arrow_applies_once_and_pushes_one_undo);
    run_on(0x00, test_enter_then_focus_out_pushes_one_undo);
    run_on(0x00, test_stop_play_cancels_the_timer);
    run_on(0x00, test_200_move_timeline_refreshes_leave_no_pile_up);
    run_on(0x00, test_the_sound_of_a_frame_is_named_and_can_be_renamed);
    run_on(0x00, test_a_silent_sound_says_so);
    run_on(0x00, test_play_makes_the_sound_on_show);
    run_on(0x00, test_a_character_change_stops_the_playback); /* its load: Hiryu */

    run_on(0x05, test_10_timing_ignores_atk_flag_and_throw_box2);
    run_on(0x05, test_12_throw_prox_box_is_labelled_and_not_active);
    run_on(0x05, test_a_split_animation_shows_its_later_declaration);
    run_on(0x05, test_a_move_of_two_states_is_one_strip);
    run_on(0x05, test_the_strip_keys_step_blocks_and_states);
    run_on(0x05, test_the_band_brackets_one_run);
    run_on(0x05, test_the_range_resets_when_the_strip_changes);
    run_on(0x05, test_ame_no_murakumo_is_one_strip_per_version);
    run_on(0x05, test_the_cursor_crossing_states_keeps_the_hit_row);
    run_on(0x05, test_undo_after_an_edit_in_the_second_state_keeps_the_frame);
    run_on(0x05, test_whole_move_preview_preserves_raw_editor); /* its loads: Dhalsim, then Ryu */
    run_on(0x05, test_the_timing_summary_reads_as_python_formats_it); /* its load: Magneto */

    run_on(0x2C, test_18b_live_readout_highlights_a_real_advantage_mismatch);

    run_on(0x02, test_the_band_brackets_several_runs);
    run_on(0x29, test_shared_boxes_are_marked_and_counted_outside_the_range);

    run_on(0x0C, test_the_app_callers);
    run_on(0x0C, test_without_a_stance_the_callers_are_as_before);

    run_on(0x1E, test_an_unreadable_frame_field_reports_why);
    run_on(0x1E, test_frame_attack_byte_survives_the_form);
    run_on(0x1E, test_prio_and_shadow_show_and_apply);
    run_on(0x1E, test_prio_and_shadow_survive_the_form_for_every_byte_value);

    /* it re-places the strip: no later test may see that layout, so it is the last of the shared ones */
    run_on(0x1E, test_only_a_new_width_draws_the_strip_again);
    app_test_shared_close();

    /* each opens its own editor, after the shared one is closed */
    test_suppress_is_reset_after_a_sync_that_stops(); /* unsets var_fr_se, which loses its traces */
    test_app_free_while_playing_leaves_no_timer(); /* app_free with a timer pending, before and after tkc_free */
}
