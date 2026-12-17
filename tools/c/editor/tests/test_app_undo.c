/* Suite app_undo: snapshots, undo/redo, 60-step cap and Discard Action (editor/app_undo.c: app.py:306-330,
 * 2105-2282), on withdrawn roots with no main loop.
 *
 * Ports item 5 of MoveEditorTests.test_08_strider_moves_sync_undo_discard (tools/move_editor/test_editor.py) and
 * tests the Stage 3 plan cases (60-step cap, redo clear, button/menu states, full collection round-trip including
 * src_stage and overrides, and Discard Action on frames/boxes/hit_data/bounce_rules/edited_whiffs). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "app.h"
#include "app_test.h"
#include "c_data.h"
#include "char_props.h"
#include "constants.h"
#include "move_catalog.h"
#include "pyjson.h"
#include "src_patch.h"
#include "src_stage.h"
#include "test.h"
#include "tkc.h"
#include "util.h"

void suite_app_undo(void);

#define R(...) (TKC(tk, __VA_ARGS__), tkc_result(tk))

/* The suite shares one editor (app_test.h, "one editor per suite"): the tests are grouped by character, 0x00 first (the
 * editor opens on it), then 0x05, then 0x1E, so the suite loads two characters. The runner puts the source mirrors
 * under test_tmp(). */
#define OPEN(app, char_id)                          \
    App *app = app_test_shared_get(char_id);        \
    CHECK(app != NULL);                             \
    if (!app) return;                               \
    CHECK(app->char_data != NULL && app->saved_baseline != NULL); \
    Tkc *tk = app->tk;                              \
    (void)tk

static const char *menu_entry_state(App *app, const char *name)
{
    const char *menu = NULL;
    int idx = -1;
    CHECK(app_menu_entry(app, name, &menu, &idx));
    if (!menu || idx < 0) return "";
    char ibuf[16];
    snprintf(ibuf, sizeof ibuf, "%d", idx);
    TKC(app->tk, menu, "entrycget", ibuf, "-state");
    return tkc_result(app->tk);
}

static void select_action_by_ptr(App *app, const ActionEntry *act)
{
    app->current_action = act;
    app->current_seq = NULL;
    if (act && act->seq_name) {
        SmapVal sv;
        if (smap_get(&app->char_data->sequences, act->seq_name, &sv)) app->current_seq = sv.p;
    }
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
}

static bool action_has_atck(const ActionEntry *act, int64_t atck_no)
{
    for (size_t i = 0; i < act->atck_candidates.n; i++)
        if (act->atck_candidates.v[i] == atck_no) return true;
    return false;
}

static bool seq_uses_frame_box(const CharSequence *seq, int64_t fb_idx)
{
    for (size_t i = 0; i < seq->items.n; i++)
        if (seq->items.v[i].kind == SEQ_ITEM_FRAME && seq->items.v[i].frame.box == fb_idx) return true;
    return false;
}

static const ActionEntry *find_action_by_ref(const CharSourceData *cd, int64_t group, int64_t anim_idx)
{
    for (size_t i = 0; i < cd->actions.n; i++) {
        const ActionEntry *a = &cd->actions.v[i];
        if (a->group == group && a->anim_idx == anim_idx) return a;
    }
    return NULL;
}

static int64_t read_stage_prop(const SrcStage *st, const char *id)
{
    CharProps cp = {0};
    SrcPatchErr err = {0};
    CHECK(src_stage_properties(st, &cp, &err));
    src_patch_err_free(&err);
    const CharProp *p = char_props_get(&cp, id);
    CHECK(p != NULL);
    int64_t v = p ? p->value : -1;
    char_props_free(&cp);
    return v;
}

/* Port of MoveEditorTests.test_08_strider_moves_sync_undo_discard (item 5) from tools/move_editor/test_editor.py */
static void test_08_strider_moves_sync_undo_discard(void)
{
    OPEN(app, 0x05); /* Strider Hiryu */
    CHECK(app->char_data->hit_data.n > 0x4C);

    /* Position at Excalibur LP (atck_no 0x4C, group 21), matching item 4 -> item 5 of test_08 */
    const McMove *mv = move_catalog_catalog_move_by_key(app->char_catalog, "sp_jexcalibur");
    CHECK(mv != NULL);
    const ActionEntry *act = NULL;
    if (mv) {
        for (size_t i = 0; i < mv->states.n; i++) {
            const McState *st = mv->states.v[i];
            if (st->group == 21) {
                act = find_action_by_ref(app->char_data, st->group, st->anim);
                if (act) break;
            }
        }
    }
    CHECK(act != NULL && act->group == 21);
    if (!act) {
        app_test_shared_end();
        return;
    }
    select_action_by_ptr(app, act);
    app->current_atck_no = 0x4C;
    app->no_active_hit_data = false;

    int64_t orig_dmg = app->char_data->hit_data.v[0x4C].damage;

    /* Mutate hit_data after pushing undo */
    app_push_undo(app, "test edit");
    app->char_data->hit_data.v[0x4C].damage = orig_dmg + 5;
    app->dirty_data = true;
    CHECK_INT_EQ(app->char_data->hit_data.v[0x4C].damage, orig_dmg + 5);
    CHECK_INT_EQ(app->undo_stack.n, 1);
    CHECK_INT_EQ(app->redo_stack.n, 0);

    /* Undo restores original damage */
    app_undo(app);
    CHECK_INT_EQ(app->char_data->hit_data.v[0x4C].damage, orig_dmg);
    CHECK(!app->dirty_data);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Undid: test edit");
    CHECK_INT_EQ(app->undo_stack.n, 0);
    CHECK_INT_EQ(app->redo_stack.n, 1);

    /* Redo re-applies the mutation */
    app_redo(app);
    CHECK_INT_EQ(app->char_data->hit_data.v[0x4C].damage, orig_dmg + 5);
    CHECK(app->dirty_data);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Redid: test edit");
    CHECK_INT_EQ(app->undo_stack.n, 1);
    CHECK_INT_EQ(app->redo_stack.n, 0);

    /* Discard Action reverts to saved_baseline */
    app_discard_selected_action(app);
    CHECK_INT_EQ(app->char_data->hit_data.v[0x4C].damage, orig_dmg);
    char want_status[256];
    snprintf(want_status, sizeof want_status, "Discarded unsaved changes for [%02lld:%02lld] %s (Ctrl+Z to undo).",
             (long long)act->group, (long long)act->anim_idx, act->seq_name);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want_status);

    /* Discard itself is undoable */
    app_undo(app);
    CHECK_INT_EQ(app->char_data->hit_data.v[0x4C].damage, orig_dmg + 5);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Undid: discard action");

    app_test_shared_end();
}

/* Stage 3 plan case: 60-step cap, redo_stack clear on new edit, and btn_undo/btn_redo + Edit menu states */
static void test_undo_cap_60_and_redo_clear(void)
{
    OPEN(app, 0x00); /* any character with hit row 0x30 */
    CHECK(app->char_data->hit_data.n > 0x30);

    /* Initially stacks are empty and both toolbar buttons and Edit menu entries are disabled */
    CHECK_INT_EQ(app->undo_stack.n, 0);
    CHECK_INT_EQ(app->redo_stack.n, 0);
    CHECK_STR_EQ(R(app->btn_undo, "cget", "-state"), "disabled");
    CHECK_STR_EQ(R(app->btn_redo, "cget", "-state"), "disabled");
    CHECK_STR_EQ(menu_entry_state(app, "undo"), "disabled");
    CHECK_STR_EQ(menu_entry_state(app, "redo"), "disabled");

    /* Empty undo / redo change nothing and say so (app.py:2203, 2213 returned silently) */
    app_undo(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Nothing to undo.");
    app_redo(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Nothing to redo.");

    int64_t base_dmg = app->char_data->hit_data.v[0x30].damage;

    /* Push 65 edits: undo_stack must stay capped at 60, freeing the 5 oldest (base_dmg + 0..4) */
    for (int i = 0; i < 65; i++) {
        app_push_undo(app, "test edit");
        app->char_data->hit_data.v[0x30].damage = base_dmg + i + 1;
        CHECK(app->undo_stack.n <= 60);
    }
    CHECK_INT_EQ(app->undo_stack.n, 60);
    CHECK_INT_EQ(app->redo_stack.n, 0);
    CHECK_INT_EQ(app->char_data->hit_data.v[0x30].damage, base_dmg + 65);
    CHECK_STR_EQ(R(app->btn_undo, "cget", "-state"), "normal");
    CHECK_STR_EQ(R(app->btn_redo, "cget", "-state"), "disabled");
    CHECK_STR_EQ(menu_entry_state(app, "undo"), "normal");
    CHECK_STR_EQ(menu_entry_state(app, "redo"), "disabled");

    /* Undo twice: both undo and redo become enabled */
    app_undo(app);
    app_undo(app);
    CHECK_INT_EQ(app->char_data->hit_data.v[0x30].damage, base_dmg + 63);
    CHECK_INT_EQ(app->undo_stack.n, 58);
    CHECK_INT_EQ(app->redo_stack.n, 2);
    CHECK_STR_EQ(R(app->btn_undo, "cget", "-state"), "normal");
    CHECK_STR_EQ(R(app->btn_redo, "cget", "-state"), "normal");
    CHECK_STR_EQ(menu_entry_state(app, "undo"), "normal");
    CHECK_STR_EQ(menu_entry_state(app, "redo"), "normal");

    /* A new edit clears redo_stack and disables redo button + menu entry */
    app_push_undo(app, "test edit");
    app->char_data->hit_data.v[0x30].damage = base_dmg + 999;
    CHECK_INT_EQ(app->undo_stack.n, 59);
    CHECK_INT_EQ(app->redo_stack.n, 0);
    CHECK_STR_EQ(R(app->btn_undo, "cget", "-state"), "normal");
    CHECK_STR_EQ(R(app->btn_redo, "cget", "-state"), "disabled");
    CHECK_STR_EQ(menu_entry_state(app, "undo"), "normal");
    CHECK_STR_EQ(menu_entry_state(app, "redo"), "disabled");

    /* Undoing all 59 remaining entries reaches base_dmg + 5 (proving the 5 oldest were evicted) */
    for (int i = 0; i < 59; i++) app_undo(app);
    CHECK_INT_EQ(app->char_data->hit_data.v[0x30].damage, base_dmg + 5);
    CHECK_INT_EQ(app->undo_stack.n, 0);
    CHECK_INT_EQ(app->redo_stack.n, 59);
    CHECK_STR_EQ(R(app->btn_undo, "cget", "-state"), "disabled");
    CHECK_STR_EQ(R(app->btn_redo, "cget", "-state"), "normal");
    CHECK_STR_EQ(menu_entry_state(app, "undo"), "disabled");
    CHECK_STR_EQ(menu_entry_state(app, "redo"), "normal");

    app_test_shared_end();
}

/* Stage 3 plan case: round-trip every collection, src_stage ops, overrides, selection context and dirty flags */
static void test_snapshot_restores_all_collections(void)
{
    OPEN(app, 0x05);
    CharSourceData *cd = app->char_data;

    /* Pick a sequence with at least 2 frames so non-zero frame_idx round-trip, frame edits and clamping are tested */
    const ActionEntry *act = NULL;
    CharSequence *seq = NULL;
    for (size_t i = 0; i < cd->actions.n; i++) {
        SmapVal sv;
        if (!cd->actions.v[i].seq_name || !smap_get(&cd->sequences, cd->actions.v[i].seq_name, &sv)) continue;
        CharSequence *cand = sv.p;
        size_t nf = 0;
        CGFrame **frs = c_data_seq_frames(cand, &nf);
        free(frs);
        if (nf >= 2) {
            act = &cd->actions.v[i];
            seq = cand;
            break;
        }
    }
    CHECK(act != NULL && seq != NULL);
    select_action_by_ptr(app, act);
    app->current_frame_idx = 1;
    app->current_atck_no = 0x30;
    app->no_active_hit_data = false;
    app->selected_box_slot = APP_BOX_SLOT_ORDER[2]; /* "body_box0" */

    /* Record originals before mutation */
    size_t orig_seq_n = seq->items.n;
    size_t first_fr_idx = 0;
    while (first_fr_idx < seq->items.n && seq->items.v[first_fr_idx].kind != SEQ_ITEM_FRAME) first_fr_idx++;
    CHECK(first_fr_idx < seq->items.n);
    int64_t orig_fr_ctr = seq->items.v[first_fr_idx].frame.ctr;
    int64_t orig_fr_spr = seq->items.v[first_fr_idx].frame.spr;

    size_t orig_fb_n = cd->frame_boxes.n;
    int64_t orig_fb0_atck = cd->frame_boxes.v[0].atck_box;
    size_t orig_hb_n = cd->hit_boxes.n;
    HitBox orig_hb1 = cd->hit_boxes.v[1];
    size_t orig_hd_n = cd->hit_data.n;
    int64_t orig_hd_dmg = cd->hit_data.v[0x30].damage;
    char *orig_hd_cmt = cd->hit_data.v[0x30].comment ? util_xstrdup(cd->hit_data.v[0x30].comment) : NULL;
    size_t orig_bounce_n = app->bounce_rules.n;
    size_t orig_cancel_n = app->cancel_rules.n;
    size_t orig_gauge_n = app->atck_gauge_tbl.n;
    int64_t orig_gauge0 = app->atck_gauge_tbl.v[0];
    int64_t orig_airjump = read_stage_prop(app->src_stage, "airjump_n");
    CHECK(orig_airjump != 2);

    /* Capture snapshot before mutating every collection and flag */
    app_push_undo(app, "test edit");

    /* 1. sequences: mutate frame + append SEQ_ITEM_NEXT with owned target string */
    seq->items.v[first_fr_idx].frame.ctr = orig_fr_ctr + 9;
    seq->items.v[first_fr_idx].frame.spr = orig_fr_spr + 3;
    SeqItem extra_next = {0};
    extra_next.kind = SEQ_ITEM_NEXT;
    extra_next.target = util_xstrdup("pl05_test_target");
    VEC_PUSH(&seq->items, extra_next);

    /* 2. frame_boxes */
    cd->frame_boxes.v[0].atck_box = orig_fb0_atck ^ 7;
    FrameBox extra_fb = {1, 2, 3, 4, 5, 6, 7, 8};
    VEC_PUSH(&cd->frame_boxes, extra_fb);

    /* 3. hit_boxes */
    cd->hit_boxes.v[1].x = orig_hb1.x + 11;
    cd->hit_boxes.v[1].w = orig_hb1.w + 5;
    HitBox extra_hb = {10, 20, -30, 40};
    VEC_PUSH(&cd->hit_boxes, extra_hb);

    /* 4. hit_data */
    cd->hit_data.v[0x30].damage = orig_hd_dmg + 13;
    free(cd->hit_data.v[0x30].comment);
    cd->hit_data.v[0x30].comment = util_xstrdup("edited hd comment");
    HitData extra_hd = {0};
    extra_hd.damage = 77;
    extra_hd.comment = util_xstrdup("appended hd");
    VEC_PUSH(&cd->hit_data, extra_hd);

    /* 5. bounce_rules */
    BounceRule extra_br = {0x05, 0x30, 1, 2, 0, 5.5, util_xstrdup("test bounce")};
    VEC_PUSH(&app->bounce_rules, extra_br);

    /* 6. cancel_rules */
    CancelRule extra_cr = {0x05, 0, 0x30, 0x07, util_xstrdup("test cancel"), 0};
    VEC_PUSH(&app->cancel_rules, extra_cr);

    /* 7. atck_gauge_tbl */
    app->atck_gauge_tbl.v[0] = orig_gauge0 + 4;
    VEC_PUSH(&app->atck_gauge_tbl, 42);

    /* 8. edited_whiffs */
    WhiffGaugeEntry *wptr = cd->whiff_gauges.n ? &cd->whiff_gauges.v[0] : NULL;
    AppEditedWhiff ew = {util_xstrdup(wptr && wptr->file_path ? wptr->file_path : "src/s_pl05.c"),
                         wptr ? wptr->line_no : 123, wptr, 99};
    VEC_PUSH(&app->edited_whiffs, ew);

    /* 9. overrides */
    pyjson_obj_set(app->overrides, "_undo_test_marker", pyjson_new_cstr("mutated"));

    /* 10. src_stage ops */
    SrcOp sop = SRC_OP("prop", "airjump_n");
    sop.has_value = true;
    sop.value = CHAR_PROPS_INT(2);
    StrList written = {0};
    SrcPatchErr serr = {0};
    CHECK(src_stage_apply(app->src_stage, &sop, &written, &serr));
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    CHECK_INT_EQ(read_stage_prop(app->src_stage, "airjump_n"), 2);
    strlist_free(&written);
    src_patch_err_free(&serr);

    /* 11. dirty flags + selection context */
    app->dirty_data = true;
    app->dirty_src_c = true;
    app->bounce_dirty = true;
    app->cancel_dirty = true;
    app->normal_whiff_dirty = true;
    app->current_frame_idx = 0;
    app->current_atck_no = 0x32;
    app->no_active_hit_data = true;
    app->selected_box_slot = APP_BOX_SLOT_ORDER[6]; /* "catch_box" */

    /* Undo must restore every single collection, src_stage mirror, overrides, selection and dirty flag */
    app_undo(app);

    CHECK_INT_EQ(seq->items.n, orig_seq_n);
    CHECK_INT_EQ(seq->items.v[first_fr_idx].frame.ctr, orig_fr_ctr);
    CHECK_INT_EQ(seq->items.v[first_fr_idx].frame.spr, orig_fr_spr);
    CHECK_INT_EQ(cd->frame_boxes.n, orig_fb_n);
    CHECK_INT_EQ(cd->frame_boxes.v[0].atck_box, orig_fb0_atck);
    CHECK_INT_EQ(cd->hit_boxes.n, orig_hb_n);
    CHECK_INT_EQ(cd->hit_boxes.v[1].x, orig_hb1.x);
    CHECK_INT_EQ(cd->hit_boxes.v[1].w, orig_hb1.w);
    CHECK_INT_EQ(cd->hit_data.n, orig_hd_n);
    CHECK_INT_EQ(cd->hit_data.v[0x30].damage, orig_hd_dmg);
    if (orig_hd_cmt) CHECK_STR_EQ(cd->hit_data.v[0x30].comment, orig_hd_cmt);
    else CHECK(cd->hit_data.v[0x30].comment == NULL);
    CHECK_INT_EQ(app->bounce_rules.n, orig_bounce_n);
    CHECK_INT_EQ(app->cancel_rules.n, orig_cancel_n);
    CHECK_INT_EQ(app->atck_gauge_tbl.n, orig_gauge_n);
    CHECK_INT_EQ(app->atck_gauge_tbl.v[0], orig_gauge0);
    CHECK_INT_EQ(app->edited_whiffs.n, 0);
    CHECK(pyjson_obj_get(app->overrides, "_undo_test_marker") == NULL);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CHECK_INT_EQ(read_stage_prop(app->src_stage, "airjump_n"), orig_airjump);
    CHECK(!app->dirty_data && !app->dirty_src_c && !app->bounce_dirty && !app->cancel_dirty &&
          !app->normal_whiff_dirty);
    CHECK_INT_EQ(app->current_frame_idx, 1);
    CHECK_INT_EQ(app->current_atck_no, 0x30);
    CHECK(!app->no_active_hit_data);
    CHECK_STR_EQ(app->selected_box_slot, "body_box0");

    /* Redo must restore every mutated collection, deep-copied strings, src_stage ops, overrides and flags */
    app_redo(app);

    CHECK_INT_EQ(seq->items.n, orig_seq_n + 1);
    CHECK_INT_EQ(seq->items.v[first_fr_idx].frame.ctr, orig_fr_ctr + 9);
    CHECK_INT_EQ(seq->items.v[first_fr_idx].frame.spr, orig_fr_spr + 3);
    CHECK_INT_EQ(seq->items.v[orig_seq_n].kind, SEQ_ITEM_NEXT);
    CHECK_STR_EQ(seq->items.v[orig_seq_n].target, "pl05_test_target");
    CHECK_INT_EQ(cd->frame_boxes.n, orig_fb_n + 1);
    CHECK_INT_EQ(cd->frame_boxes.v[0].atck_box, orig_fb0_atck ^ 7);
    CHECK_INT_EQ(cd->frame_boxes.v[orig_fb_n].catch_box2, 8);
    CHECK_INT_EQ(cd->hit_boxes.n, orig_hb_n + 1);
    CHECK_INT_EQ(cd->hit_boxes.v[1].x, orig_hb1.x + 11);
    CHECK_INT_EQ(cd->hit_boxes.v[orig_hb_n].y, -30);
    CHECK_INT_EQ(cd->hit_data.n, orig_hd_n + 1);
    CHECK_INT_EQ(cd->hit_data.v[0x30].damage, orig_hd_dmg + 13);
    CHECK_STR_EQ(cd->hit_data.v[0x30].comment, "edited hd comment");
    CHECK_INT_EQ(cd->hit_data.v[orig_hd_n].damage, 77);
    CHECK_STR_EQ(cd->hit_data.v[orig_hd_n].comment, "appended hd");
    CHECK_INT_EQ(app->bounce_rules.n, orig_bounce_n + 1);
    CHECK_STR_EQ(app->bounce_rules.v[orig_bounce_n].comment, "test bounce");
    CHECK_INT_EQ(app->cancel_rules.n, orig_cancel_n + 1);
    CHECK_STR_EQ(app->cancel_rules.v[orig_cancel_n].comment, "test cancel");
    CHECK_INT_EQ(app->atck_gauge_tbl.n, orig_gauge_n + 1);
    CHECK_INT_EQ(app->atck_gauge_tbl.v[0], orig_gauge0 + 4);
    CHECK_INT_EQ(app->atck_gauge_tbl.v[orig_gauge_n], 42);
    CHECK_INT_EQ(app->edited_whiffs.n, 1);
    CHECK_INT_EQ(app->edited_whiffs.v[0].amount, 99);
    const PyJson *ov = pyjson_obj_get(app->overrides, "_undo_test_marker");
    CHECK(ov != NULL && pyjson_type(ov) == PYJSON_STRING && !strcmp(pyjson_get_str(ov), "mutated"));
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    CHECK_INT_EQ(read_stage_prop(app->src_stage, "airjump_n"), 2);
    CHECK(app->dirty_data && app->dirty_src_c && app->bounce_dirty && app->cancel_dirty && app->normal_whiff_dirty);
    CHECK_INT_EQ(app->current_frame_idx, 0);
    CHECK_INT_EQ(app->current_atck_no, 0x32);
    CHECK(app->no_active_hit_data);
    CHECK_STR_EQ(app->selected_box_slot, "catch_box");

    /* Snapshot isolation: mutating live model after undo does not corrupt redo_stack */
    app_undo(app);
    cd->hit_data.v[0x30].damage = 12345;
    app_redo(app);
    CHECK_INT_EQ(cd->hit_data.v[0x30].damage, orig_hd_dmg + 13);

    /* Frame index clamp (app_restore_snapshot, app_undo.c): a snapshot frame_idx past the end clamps to n_frames - 1 */
    size_t cur_nf = 0;
    CGFrame **cur_frs = app_current_frames(app, &cur_nf);
    free(cur_frs);
    CHECK(cur_nf >= 2);
    app->current_frame_idx = (int64_t)cur_nf + 5;
    app_push_undo(app, "test edit");
    app->current_frame_idx = 0;
    app_undo(app);
    CHECK_INT_EQ(app->current_frame_idx, (int64_t)cur_nf - 1);

    free(orig_hd_cmt);
    app_test_shared_end();
}

/* Verify Discard Action reverts sequence frames, FrameBox, HitBox, HitData (candidates + no_active_hit_data),
 * baseline/unsaved BounceRules, and action whiffs while leaving dirty flags and other actions untouched */
static void test_discard_reverts_frames_boxes_bounce_and_whiffs(void)
{
    OPEN(app, 0x05);
    CharSourceData *cd = app->char_data;

    /* Find an action with a non-zero hitbox slot, at least one valid attack candidate, and whiff entries */
    const ActionEntry *act = NULL;
    CharSequence *seq = NULL;
    int64_t fb_idx = -1, hb_idx = -1;
    for (size_t i = 0; i < cd->actions.n; i++) {
        const ActionEntry *cand = &cd->actions.v[i];
        if (!cand->atck_candidates.n || !cand->whiff_entries.n) continue;
        int64_t first_aid = cand->atck_candidates.v[0];
        if (first_aid < 0 || (size_t)first_aid >= cd->hit_data.n) continue;
        if (!cand->whiff_entries.v[0] || !cand->whiff_entries.v[0]->file_path) continue;
        SmapVal sv;
        if (!cand->seq_name || !smap_get(&cd->sequences, cand->seq_name, &sv)) continue;
        CharSequence *cseq = sv.p;
        int64_t found_fb = -1, found_hb = -1;
        for (size_t k = 0; k < cseq->items.n && found_hb < 0; k++) {
            if (cseq->items.v[k].kind != SEQ_ITEM_FRAME) continue;
            int64_t b = cseq->items.v[k].frame.box;
            if (b < 0 || (size_t)b >= cd->frame_boxes.n) continue;
            const FrameBox *fb = &cd->frame_boxes.v[b];
            int64_t slots[7] = {fb->atck_box,  fb->atck_box2, fb->body_box0, fb->body_box1,
                                fb->body_box2, fb->body_box3, fb->catch_box};
            for (int s = 0; s < 7; s++) {
                int64_t hi = slots[s] & CONST_BOX_MASK;
                if (hi > 0 && (size_t)hi < cd->hit_boxes.n) {
                    found_fb = b;
                    found_hb = hi;
                    break;
                }
            }
        }
        if (found_hb > 0) {
            act = cand;
            seq = cseq;
            fb_idx = found_fb;
            hb_idx = found_hb;
            break;
        }
    }
    CHECK(act != NULL && seq != NULL && fb_idx >= 0 && hb_idx > 0);
    if (!act || !seq || fb_idx < 0 || hb_idx <= 0) {
        app_test_shared_end();
        return;
    }
    CHECK(act->atck_candidates.n > 0);
    CHECK(act->whiff_entries.n > 0 && act->whiff_entries.v[0] && act->whiff_entries.v[0]->file_path);

    int64_t aid = act->atck_candidates.v[0];
    CHECK(aid >= 0 && (size_t)aid < cd->hit_data.n);

    /* Find a different hit_data row not in act->atck_candidates */
    int64_t other_aid = -1;
    for (size_t i = 0; i < cd->hit_data.n; i++) {
        if (!action_has_atck(act, (int64_t)i)) {
            other_aid = (int64_t)i;
            break;
        }
    }
    CHECK(other_aid >= 0 && other_aid != aid);

    /* Find another action with its own sequence and a FrameBox not referenced by act */
    CharSequence *other_seq = NULL;
    size_t other_fr_pos = 0;
    int64_t other_fb_idx = -1;
    for (size_t i = 0; i < cd->actions.n && !other_seq; i++) {
        const ActionEntry *cand = &cd->actions.v[i];
        if (!cand->seq_name || !strcmp(cand->seq_name, act->seq_name)) continue;
        SmapVal sv;
        if (!smap_get(&cd->sequences, cand->seq_name, &sv)) continue;
        CharSequence *cseq = sv.p;
        for (size_t k = 0; k < cseq->items.n; k++) {
            if (cseq->items.v[k].kind != SEQ_ITEM_FRAME) continue;
            int64_t b = cseq->items.v[k].frame.box;
            if (b >= 0 && (size_t)b < cd->frame_boxes.n && !seq_uses_frame_box(seq, b)) {
                other_seq = cseq;
                other_fr_pos = k;
                other_fb_idx = b;
                break;
            }
        }
    }
    CHECK(other_seq != NULL && other_fb_idx >= 0);

    /* Seed a saved baseline bounce rule for (0x05, aid), then re-capture saved_baseline as a load does. The editor's own
     * baseline is kept and put back at the end: the shared editor goes back to it after the test. */
    EditorSnapshot *loaded_baseline = app->saved_baseline;
    size_t orig_bounce_n = app->bounce_rules.n;
    BounceRule base_br = {0x05, aid, 1, 2, 0, 4.5, util_xstrdup("saved baseline bounce")};
    size_t base_br_idx = app->bounce_rules.n;
    VEC_PUSH(&app->bounce_rules, base_br);
    app->saved_baseline = app_capture_snapshot(app);
    CHECK(app->saved_baseline != NULL);

    /* Select act, point current_atck_no at other_aid with no_active_hit_data = true */
    select_action_by_ptr(app, act);
    app->current_atck_no = other_aid;
    app->no_active_hit_data = true;

    size_t fr_pos = 0;
    while (fr_pos < seq->items.n && seq->items.v[fr_pos].kind != SEQ_ITEM_FRAME) fr_pos++;
    CHECK(fr_pos < seq->items.n);
    int64_t orig_ctr = seq->items.v[fr_pos].frame.ctr;
    FrameBox orig_fb = cd->frame_boxes.v[fb_idx];
    HitBox orig_hb = cd->hit_boxes.v[hb_idx];
    int64_t orig_dmg = cd->hit_data.v[aid].damage;
    int64_t orig_other_dmg = cd->hit_data.v[other_aid].damage;
    int64_t orig_other_ctr = other_seq->items.v[other_fr_pos].frame.ctr;
    FrameBox orig_other_fb = cd->frame_boxes.v[other_fb_idx];

    /* Set stale dirty flags: Discard must derive them from the saved baseline. */
    app->dirty_data = true;
    app->dirty_src_c = false;
    app->bounce_dirty = true;
    app->cancel_dirty = false;
    app->normal_whiff_dirty = true;

    /* Mutate act's frame/boxes/candidate hit_data, another action's frame/rows, bounce rules and whiffs */
    seq->items.v[fr_pos].frame.ctr = orig_ctr + 7;
    cd->frame_boxes.v[fb_idx].atck_box = orig_fb.atck_box ^ 3;
    cd->hit_boxes.v[hb_idx].x = orig_hb.x + 17;
    cd->hit_data.v[aid].damage = orig_dmg + 9;
    cd->hit_data.v[other_aid].damage = orig_other_dmg + 11;
    other_seq->items.v[other_fr_pos].frame.ctr = orig_other_ctr + 13;
    cd->frame_boxes.v[other_fb_idx].atck_box = orig_other_fb.atck_box ^ 5;

    /* Edit the live baseline bounce rule, add one unsaved action rule and one other-char rule */
    app->bounce_rules.v[base_br_idx].prop = 9;
    app->bounce_rules.v[base_br_idx].height = 9.5;
    free(app->bounce_rules.v[base_br_idx].comment);
    app->bounce_rules.v[base_br_idx].comment = util_xstrdup("edited live bounce");
    BounceRule action_br = {0x05, aid, 0, 5, 1, 1.0, util_xstrdup("action bounce")};
    BounceRule other_br = {0x00, aid, 1, 1, 0, 3.0, util_xstrdup("other char bounce")};
    VEC_PUSH(&app->bounce_rules, action_br);
    VEC_PUSH(&app->bounce_rules, other_br);

    /* Add one whiff edit tied to this action unconditionally, plus one unrelated whiff edit */
    WhiffGaugeEntry *w = act->whiff_entries.v[0];
    AppEditedWhiff ew = {util_xstrdup(w->file_path), w->line_no, w, 77};
    VEC_PUSH(&app->edited_whiffs, ew);
    AppEditedWhiff keep_ew = {util_xstrdup("src/unrelated.c"), 999999, NULL, 55};
    VEC_PUSH(&app->edited_whiffs, keep_ew);
    CHECK_INT_EQ(app->edited_whiffs.n, 2);

    app_discard_selected_action(app);

    /* Action's own frame, boxes, and candidate hit_data reverted; other_aid and other action kept */
    CHECK_INT_EQ(seq->items.v[fr_pos].frame.ctr, orig_ctr);
    CHECK_INT_EQ(cd->frame_boxes.v[fb_idx].atck_box, orig_fb.atck_box);
    CHECK_INT_EQ(cd->hit_boxes.v[hb_idx].x, orig_hb.x);
    CHECK_INT_EQ(cd->hit_data.v[aid].damage, orig_dmg);
    CHECK_INT_EQ(cd->hit_data.v[other_aid].damage, orig_other_dmg + 11);
    CHECK_INT_EQ(other_seq->items.v[other_fr_pos].frame.ctr, orig_other_ctr + 13);
    CHECK_INT_EQ(cd->frame_boxes.v[other_fb_idx].atck_box, orig_other_fb.atck_box ^ 5);

    /* Dirty flags represent the remaining edits, not the stale flag pattern. */
    CHECK(app->dirty_data);
    CHECK(app->dirty_src_c);
    CHECK(app->bounce_dirty);
    CHECK(!app->cancel_dirty);
    CHECK(!app->normal_whiff_dirty);

    /* Baseline bounce rule restored once with original values/comment; extra action rule dropped; other char kept */
    CHECK_INT_EQ(app->bounce_rules.n, orig_bounce_n + 2);
    size_t match_action = 0, match_other = 0;
    const BounceRule *restored_br = NULL;
    for (size_t i = 0; i < app->bounce_rules.n; i++) {
        const BounceRule *r = &app->bounce_rules.v[i];
        if (r->pl_type == 0x05 && r->atck_no == aid) {
            match_action++;
            restored_br = r;
        } else if (r->pl_type == 0x00 && r->atck_no == aid) {
            match_other++;
            CHECK_STR_EQ(r->comment, "other char bounce");
        }
    }
    CHECK_INT_EQ(match_action, 1);
    CHECK(restored_br != NULL);
    if (restored_br) {
        CHECK_INT_EQ(restored_br->need_air, 1);
        CHECK_INT_EQ(restored_br->prop, 2);
        CHECK_INT_EQ(restored_br->no_fly_screen, 0);
        CHECK(restored_br->height == 4.5);
        CHECK_STR_EQ(restored_br->comment, "saved baseline bounce");
    }
    CHECK_INT_EQ(match_other, 1);

    /* Whiff edit tied to this action removed; unrelated edit kept */
    CHECK_INT_EQ(app->edited_whiffs.n, 1);
    CHECK_STR_EQ(app->edited_whiffs.v[0].file_path, "src/unrelated.c");
    CHECK_INT_EQ(app->current_frame_idx, 0);
    CHECK_INT_EQ(app->current_tick_in_frame, 0);

    /* With no_active_hit_data = false, Discard also reverts current_atck_no (other_aid) */
    app->no_active_hit_data = false;
    app_discard_selected_action(app);
    CHECK_INT_EQ(cd->hit_data.v[other_aid].damage, orig_other_dmg);
    CHECK_INT_EQ(other_seq->items.v[other_fr_pos].frame.ctr, orig_other_ctr + 13);

    app_snapshot_free(app->saved_baseline);
    app->saved_baseline = loaded_baseline;
    app_test_shared_end();
}

/* Verify forget_burst_snap clears box_burst when the snapshot it points to is popped or evicted past 60 */
static void test_forget_burst_snap(void)
{
    OPEN(app, 0x00);

    /* Case 1: popping the pointed-to snapshot via app_undo clears box_burst; popping another leaves it */
    app_push_undo(app, "test edit");
    const EditorSnapshot *snap0 = app->undo_stack.v[0];
    app->box_burst.active = true;
    app->box_burst.snap = snap0;
    app_push_undo(app, "test edit");
    CHECK(app->box_burst.active && app->box_burst.snap == snap0);
    app_undo(app);
    CHECK(app->box_burst.active && app->box_burst.snap == snap0);
    app_undo(app);
    CHECK(!app->box_burst.active);
    CHECK(app->box_burst.snap == NULL);

    /* Case 2: evicting the oldest snapshot past the 60-step cap clears box_burst */
    CHECK_INT_EQ(app->undo_stack.n, 0);
    app_push_undo(app, "test edit");
    const EditorSnapshot *oldest = app->undo_stack.v[0];
    app->box_burst.active = true;
    app->box_burst.snap = oldest;
    for (int i = 0; i < 59; i++) app_push_undo(app, "test edit");
    CHECK_INT_EQ(app->undo_stack.n, 60);
    CHECK(app->box_burst.active && app->box_burst.snap == oldest);
    app_push_undo(app, "test edit");
    CHECK_INT_EQ(app->undo_stack.n, 60);
    CHECK(!app->box_burst.active);
    CHECK(app->box_burst.snap == NULL);

    app_test_shared_end();
}

static void test_null_and_unloaded_guards(void)
{
    OPEN(app, 0x00);
    CHECK(app_capture_snapshot(NULL) == NULL);
    app_snapshot_free(NULL);
    app_restore_snapshot(NULL, NULL);
    app_restore_snapshot(app, NULL);
    app_push_undo(NULL, NULL);
    app_undo(NULL);
    app_redo(NULL);
    app_discard_selected_action(NULL);
    app_update_undo_buttons(NULL);
    /* app_new loads Ryu, so an editor with no character is made by taking the model away for these calls */
    CharSourceData *model = app->char_data;
    app->char_data = NULL;
    app_set_status(app, "Ready.");
    CHECK(app_capture_snapshot(app) == NULL);
    app_push_undo(app, "test edit");
    CHECK_INT_EQ(app->undo_stack.n, 0);
    app_undo(app);
    app_redo(app);
    app_discard_selected_action(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Ready.");
    app->char_data = model;
    tkc_after_cancel(tk, &app->live_after_id); /* app_push_undo scheduled the live readout of a model that was away */
    app_test_shared_end();
}

/* A minimal, entirely private fixture tests both the staged image and the
 * separate disk baseline without mutating the loaded repository. */
static void test_disk_baseline_refuses_inaccessible_and_changed_files(void)
{
    char *root = util_path_join(test_tmp(), "undo_disk_baseline");
    char *src = util_path_join(root, "src");
    CHECK(util_mkdirs(src));
    char *stage_file = util_path_join(src, "s_pl00.c");
    char *rules = util_path_join(src, "pl_bounce.c");
    DeleteFileA(stage_file);
    DeleteFileA(rules);
    RemoveDirectoryA(stage_file);
    RemoveDirectoryA(rules);
    CHECK(util_write_text(rules, "original rules\n"));
    SrcStage stage = {0};
    SrcPatchErr err = {0};
    CHECK(src_stage_open(&stage, root, 0, &err));
    src_patch_err_free(&err);
    if (!stage.mirror) goto done;
    CharSourceData cd = {0};
    App app = {.src_stage = &stage, .char_data = &cd, .repo_root = root};
    app_capture_baseline(&app);
    CHECK(app_source_baseline_matches(&app));
    CHECK(CreateDirectoryA(stage_file, NULL));
    CHECK(!app_source_baseline_matches(&app));
    CHECK(RemoveDirectoryA(stage_file));
    CHECK(app_source_baseline_matches(&app));
    CHECK(util_write_text(stage_file, "external source\n"));
    HANDLE locked = CreateFileA(stage_file, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(locked != INVALID_HANDLE_VALUE);
    CHECK(!app_source_baseline_matches(&app));
    if (locked != INVALID_HANDLE_VALUE) CloseHandle(locked);
    CHECK(DeleteFileA(stage_file));
    CHECK(app_source_baseline_matches(&app));
    CHECK(util_write_text(rules, "external rules\n"));
    CHECK(!app_source_baseline_matches(&app));
    CHECK(util_write_text(rules, "original rules\n"));
    CHECK(app_source_baseline_matches(&app));
    locked = CreateFileA(rules, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(locked != INVALID_HANDLE_VALUE);
    CHECK(!app_source_baseline_matches(&app));
    if (locked != INVALID_HANDLE_VALUE) CloseHandle(locked);
    CHECK(app_source_baseline_matches(&app));
    strlist_push(&stage.touched, "src/untracked_writer_destination.c");
    CHECK(!app_source_baseline_matches(&app));
    strlist_free(&stage.touched);
    CHECK(app_source_baseline_matches(&app));
    CHECK(DeleteFileA(rules));
    app_snapshot_free(app.saved_baseline);
    src_stage_close(&stage);
done:
    free(stage_file);
    free(rules);
    free(src);
    free(root);
}

/* ---- the status bar after the first edit (the user's ruling of 2026-11-28; no Python case) ----
 * Each edit runs on a clean character as its handler would; tkc_update lets Tk reach idle, as it does after any
 * handler. The bar must then name the unsaved area; an Undo after it shows what the C shows today. */

static const char *sb_dirty(App *app)
{
    tkc_update(app->tk);
    return tkc_var_get(app->tk, app->var_sb_dirty);
}

static void check_undo_after(App *app)
{
    app_undo(app);
    CHECK_STR_EQ(sb_dirty(app), "No unsaved changes");
}

static bool select_special(App *app)
{
    for (size_t i = 0; i < app->filtered_actions.n; i++) {
        if (app->filtered_actions.v[i]->group == 21) {
            app_select_action(app, app->filtered_actions.v[i], true);
            return true;
        }
    }
    return false;
}

static void test_statusbar_first_frame_field_edit(void)
{
    OPEN(app, 0x1E); /* Akuma */
    if (app_test_pick_state(app, 7, 0)) {
        CHECK_STR_EQ(sb_dirty(app), "No unsaved changes");
        CGFrame *fr = app_current_frame(app);
        CHECK(fr != NULL);
        if (fr) {
            tkc_var_set_int(app->tk, app->var_fr_ctr, (fr->ctr + 1) & 0xFF);
            app_on_frame_fields_changed(app);
            CHECK(app->dirty_data);
            CHECK_STR_EQ(sb_dirty(app), "Unsaved: 1 (character data)");
            check_undo_after(app);
        }
    }
    app_test_shared_end();
}

static void test_statusbar_first_box_edit(void)
{
    OPEN(app, 0x1E);
    if (select_special(app)) {
        char *clone_shared = util_xstrdup(tkc_var_get(app->tk, app->var_clone_shared));
        tkc_var_set(app->tk, app->var_clone_shared, "0");
        CHECK_STR_EQ(sb_dirty(app), "No unsaved changes");
        bool on = tkc_var_get_bool(app->tk, app->var_hb_throw_bit);
        tkc_var_set(app->tk, app->var_hb_throw_bit, on ? "0" : "1");
        app_on_hb_flags_changed(app);
        CHECK(app->dirty_data);
        CHECK_STR_EQ(sb_dirty(app), "Unsaved: 1 (character data)");
        check_undo_after(app);
        tkc_var_set(app->tk, app->var_clone_shared, clone_shared); /* a ui variable: put back */
        free(clone_shared);
    } else {
        CHECK(0);
    }
    app_test_shared_end();
}

static void test_statusbar_first_hit_data_edit(void)
{
    OPEN(app, 0x1E);
    if (select_special(app) && !app->no_active_hit_data && app_current_hit_data(app)) {
        CHECK_STR_EQ(sb_dirty(app), "No unsaved changes");
        int64_t dmg = app_current_hit_data(app)->damage;
        tkc_var_set_int(app->tk, app->var_hd_damage, dmg < 255 ? dmg + 1 : dmg - 1);
        app_on_hit_data_changed(app);
        CHECK(app->dirty_data);
        CHECK_STR_EQ(sb_dirty(app), "Unsaved: 1 (character data)");
        check_undo_after(app);
    } else {
        CHECK(0);
    }
    app_test_shared_end();
}

static void test_statusbar_first_override_edit(void)
{
    OPEN(app, 0x00); /* Ryu */
    const EdMove *had = NULL;
    for (size_t i = 0; i < app->editor_moves.n && !had; i++) {
        const EdMove *m = &app->editor_moves.v[i];
        if (!strcmp(m->catalog_key, "sp_hadou") && !strcmp(m->vkey, "LP")) had = m;
    }
    CHECK(had != NULL);
    if (had) app_pick_editor_move(app, had);
    if (had && app->current_editor_move == had) {
        CHECK_STR_EQ(sb_dirty(app), "No unsaved changes");
        SmapVal v;
        CHECK(smap_get(&app->ov_vars, "name", &v));
        char *name = util_xstrdup(tkc_var_get(app->tk, v.p));
        tkc_var_set(app->tk, v.p, "Fireball");
        app_override_field_edited(app, "name");
        CHECK(app_overrides_dirty(app));
        CHECK_STR_EQ(sb_dirty(app), "Unsaved: 1 (movelist page)");
        check_undo_after(app);
        tkc_var_set(app->tk, v.p, name); /* a ui variable: put back */
        free(name);
    }
    app_test_shared_end();
}

static char *menu_entry_label(App *app, const char *name)
{
    const char *menu = NULL;
    int idx = -1;
    CHECK(app_menu_entry(app, name, &menu, &idx));
    if (!menu || idx < 0) return util_xstrdup("");
    char ibuf[16];
    snprintf(ibuf, sizeof ibuf, "%d", idx);
    TKC(app->tk, menu, "entrycget", ibuf, "-label");
    return util_xstrdup(tkc_result(app->tk));
}

static void check_labels(App *app, const char *undo, const char *redo)
{
    char *u = menu_entry_label(app, "undo"), *r = menu_entry_label(app, "redo");
    CHECK_STR_EQ(u, undo);
    CHECK_STR_EQ(r, redo);
    free(u);
    free(r);
    /* the toolbar buttons' tooltips name the step first, as the menu does */
    const ToolTip *tu = tooltip_of(app->tips, app->btn_undo), *tr = tooltip_of(app->tips, app->btn_redo);
    CHECK(tu && tr);
    if (!tu || !tr) return;
    if (strcmp(undo, "Undo")) CHECK(util_startswith(tooltip_text(tu), undo) && strstr(tooltip_text(tu), ".\n\n"));
    else CHECK(!util_startswith(tooltip_text(tu), "Undo: ") && strstr(tooltip_text(tu), "Ctrl+Z"));
    if (strcmp(redo, "Redo")) CHECK(util_startswith(tooltip_text(tr), redo) && strstr(tooltip_text(tr), ".\n\n"));
    else CHECK(!util_startswith(tooltip_text(tr), "Redo: ") && strstr(tooltip_text(tr), "Ctrl+Y"));
}

/* Each undo step has a name: the Undo and Redo entries (and the buttons' tooltips) name the step they would take, plain
 * "Undo" / "Redo" when there is none, and the status after an undo or a redo names it (in the Output pane too). */
static void test_undo_and_redo_name_their_step(void)
{
    OPEN(app, 0x00);
    check_labels(app, "Undo", "Redo");
#define DMG (app->char_data->hit_data.v[0].damage) /* a restore replaces the table: no pointer into it is kept */
    int64_t dmg = DMG;
    app_push_undo(app, "hit row damage");
    DMG = dmg + 1;
    app_push_undo(app, "move atk box");
    DMG = dmg + 2;
    app->dirty_data = true;
    check_labels(app, "Undo: move atk box", "Redo");

    app_undo(app);
    CHECK_INT_EQ(DMG, dmg + 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Undid: move atk box");
    check_labels(app, "Undo: hit row damage", "Redo: move atk box");
    app_undo(app);
    CHECK_INT_EQ(DMG, dmg);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Undid: hit row damage");
    check_labels(app, "Undo", "Redo: hit row damage");

    app_redo(app);
    CHECK_INT_EQ(DMG, dmg + 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Redid: hit row damage");
    check_labels(app, "Undo: hit row damage", "Redo: move atk box");
    app_redo(app);
    CHECK_INT_EQ(DMG, dmg + 2);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Redid: move atk box");
    check_labels(app, "Undo: move atk box", "Redo");

    char *pane = app_output_text(app);
    const char *order[] = {"  Undid: move atk box\n", "  Undid: hit row damage\n", "  Redid: hit row damage\n",
                           "  Redid: move atk box\n"};
    const char *at = pane;
    for (size_t i = 0; i < 4; i++) {
        const char *p = strstr(at, order[i]);
        CHECK(p != NULL);
        if (p) at = p + strlen(order[i]);
    }
    free(pane);

    /* a step without a name keeps the old texts */
    app_push_undo(app, NULL);
    check_labels(app, "Undo", "Redo");
    app_undo(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Undid last change.");
    check_labels(app, "Undo: move atk box", "Redo");
    DMG = dmg;
#undef DMG
    app_test_shared_end();
}

/* With no step to take, the keys and the second-key menu entry say so in the status line instead of doing nothing. */
static void test_undo_and_redo_with_no_step_say_so(void)
{
    OPEN(app, 0x00);
    CHECK_INT_EQ(app->undo_stack.n, 0);
    CHECK_INT_EQ(app->redo_stack.n, 0);

    app_set_status(app, "Ready.");
    CHECK(app_press_key(app, "Control-z", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Nothing to undo.");
    CHECK(app_press_key(app, "Control-y", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Nothing to redo.");
    app_set_status(app, "Ready.");
    CHECK(app_press_key(app, "Control-Shift-z", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Nothing to redo.");
    app_set_status(app, "Ready.");
    const char *menu = NULL;
    int idx = -1;
    CHECK(app_menu_entry(app, "redo_alt", &menu, &idx));
    if (menu && idx >= 0) {
        char ibuf[16];
        snprintf(ibuf, sizeof ibuf, "%d", idx);
        TKC(tk, menu, "invoke", ibuf);
    }
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Nothing to redo.");

    /* after the last step is taken, the next key says so */
    app_push_undo(app, "hit row damage");
    CHECK(app_press_key(app, "Control-z", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Undid: hit row damage");
    CHECK(app_press_key(app, "Control-z", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Nothing to undo.");
    CHECK(app_press_key(app, "Control-y", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Redid: hit row damage");
    CHECK(app_press_key(app, "Control-y", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Nothing to redo.");
    app_test_shared_end();
}
void suite_app_undo(void)
{
    test_undo_and_redo_name_their_step();
    test_undo_and_redo_with_no_step_say_so();
    /* the editor opens on Ryu: those tests first, then Strider, then Akuma */
    test_statusbar_first_override_edit();
    test_undo_cap_60_and_redo_clear();
    test_forget_burst_snap();
    test_null_and_unloaded_guards();
    test_08_strider_moves_sync_undo_discard();
    test_snapshot_restores_all_collections();
    test_discard_reverts_frames_boxes_bounce_and_whiffs();
    test_statusbar_first_frame_field_edit();
    test_statusbar_first_box_edit();
    test_statusbar_first_hit_data_edit();
    app_test_shared_close();
    test_disk_baseline_refuses_inaccessible_and_changed_files();
}
