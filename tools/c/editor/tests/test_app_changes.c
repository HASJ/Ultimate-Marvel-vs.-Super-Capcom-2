/* The Changes list (app_changes.c): the unsaved edits, field by field, against the saved files, on Ryu's real data. */
#include "app_test.h"
#include "shot_props.h"

#include <inttypes.h>

void suite_app_changes(void);

#define OPEN(id)                        \
    App *app = app_test_shared_get(id); \
    CHECK(app != NULL);                 \
    if (!app) return;                   \
    Tkc *tk = app->tk;                  \
    (void)tk;

#define REQUIRE(cond)              \
    do {                           \
        bool ok_ = (cond);         \
        CHECK(ok_);                \
        if (!ok_) {                \
            app_test_shared_end(); \
            return;                \
        }                          \
    } while (0)

/* The rule of the list: it is empty exactly when the status bar names no unsaved area. */
static void check_rule(App *app)
{
    StrList areas = app_unsaved_areas(app);
    size_t n = app_changes(app)->n;
    if ((areas.n == 0) != (n == 0)) {
        char *joined = strlist_join(&areas, ", ");
        fprintf(stderr, "app_changes: %zu lines, unsaved areas \"%s\"\n", n, joined);
        free(joined);
    }
    CHECK((areas.n == 0) == (n == 0));
    /* every edit the tests make is named by a line of its own kind, never by the catch-all */
    for (size_t i = 0; i < n; i++) CHECK(app_changes(app)->v[i].kind != APP_CH_OTHER);
    strlist_free(&areas);
}

static void dump(const AppChangeVec *v)
{
    for (size_t i = 0; i < v->n; i++) fprintf(stderr, "  change: %s\n", v->v[i].line);
}

/* The number of frames whose box set uses hit box h in any slot, as the list counts them. */
static size_t box_users(const App *app, int64_t h)
{
    const CharSourceData *cd = app->char_data;
    size_t n = 0, it = 0;
    const char *key;
    SmapVal v;
    while (smap_next(&cd->sequences, &it, &key, &v)) {
        const CharSequence *seq = v.p;
        for (size_t i = 0; i < seq->items.n; i++) {
            if (seq->items.v[i].kind != SEQ_ITEM_FRAME) continue;
            int64_t fb = seq->items.v[i].frame.box;
            if (fb < 0 || (size_t)fb >= cd->frame_boxes.n) continue;
            const FrameBox *b = &cd->frame_boxes.v[fb];
            int64_t slots[8] = {b->atck_box, b->atck_box2, b->body_box0, b->body_box1, b->body_box2, b->body_box3,
                                b->catch_box, b->catch_box2 > 0 && b->catch_box2 < 0x8000 ? b->catch_box2 : 0};
            for (size_t s = 0; s < 8; s++)
                if ((slots[s] & 0x1FFF) == h) {
                    n++;
                    break;
                }
        }
    }
    return n;
}

/* A box several frames share, moved once, is one line with its old and new place and the count of its users; undo
 * empties the list. */
static void test_shared_box_edit_is_one_line(void)
{
    OPEN(0x00);
    CHECK_INT_EQ(app_changes(app)->n, 0);
    check_rule(app);
    int64_t h = -1;
    size_t users = 0;
    for (size_t i = 1; i < app->char_data->hit_boxes.n && i < 252 && h < 0; i++) {
        users = box_users(app, (int64_t)i);
        if (users >= 3) h = (int64_t)i;
    }
    REQUIRE(h > 0);
    int64_t x = app->char_data->hit_boxes.v[h].x;
    app_push_undo(app, "move atk box");
    app->char_data->hit_boxes.v[h].x = x + 8;
    app_recompute_dirty(app);
    const AppChangeVec *v = app_changes(app);
    CHECK_INT_EQ(v->n, 1);
    if (v->n != 1) dump(v);
    if (v->n) {
        const AppChange *c = &v->v[0];
        CHECK_INT_EQ(c->kind, APP_CH_BOX);
        CHECK_INT_EQ(c->index, h);
        CHECK_STR_EQ(c->field, "x");
        char want[64];
        snprintf(want, sizeof want, "%" PRId64, x);
        CHECK_STR_EQ(c->old_text, want);
        snprintf(want, sizeof want, "%" PRId64, x + 8);
        CHECK_STR_EQ(c->new_text, want);
        char line[96];
        snprintf(line, sizeof line, ": x %" PRId64 " to %" PRId64 " (used by %zu frames)", x, x + 8, users);
        CHECK(util_endswith(c->line, line));
        if (!util_endswith(c->line, line)) fprintf(stderr, "  line: %s\n  want the end: %s\n", c->line, line);
        CHECK(c->has_state);
        CHECK(strstr(c->line, ", frame ") != NULL);
    }
    check_rule(app);
    app_undo(app);
    CHECK_INT_EQ(app_changes(app)->n, 0);
    check_rule(app);
    app_test_shared_end();
}

/* A box moved with the arrow keys' nudge (which gives a shared box its own copy first) lists every record it changed,
 * each placed on a frame; undo empties the list. */
static void test_nudged_box_lists_its_records(void)
{
    OPEN(0x00);
    CGFrame *fr = app_current_frame(app);
    REQUIRE(fr != NULL);
    const char *slots[8];
    size_t n = app_frame_slots(app, slots);
    REQUIRE(n > 0);
    app->selected_box_slot = slots[0];
    REQUIRE(app_nudge_box(app, 2, 0, 0, 0, "move"));
    const AppChangeVec *v = app_changes(app);
    CHECK(v->n > 0);
    bool box_line = false;
    for (size_t i = 0; i < v->n; i++) {
        CHECK(*v->v[i].line != 0);
        if (v->v[i].kind == APP_CH_BOX) box_line = true;
    }
    CHECK(box_line);
    check_rule(app);
    app_undo(app);
    CHECK_INT_EQ(app_changes(app)->n, 0);
    check_rule(app);
    app_test_shared_end();
}

/* An attack row edited through the hit form is one line with the form's label, placed on the row. */
static void test_attack_row_edit_has_the_form_label(void)
{
    OPEN(0x00);
    REQUIRE(app->char_data->hit_data.n > 1);
    app_select_atck_no(app, 1, false);
    app_sync_hit_data_to_ui(app);
    HitData *hd = app_current_hit_data(app);
    REQUIRE(hd != NULL && !app->no_active_hit_data);
    int64_t r = hd - app->char_data->hit_data.v;
    int64_t before = hd->hit_stop;
    int64_t after = before < 255 ? before + 1 : before - 1;
    tkc_var_set_int(tk, app->var_hd_hit_stop, after);
    CHECK(app_on_hit_data_changed(app));
    const AppChangeVec *v = app_changes(app);
    CHECK_INT_EQ(v->n, 1);
    if (v->n != 1) dump(v);
    if (v->n) {
        const AppChange *c = &v->v[0];
        CHECK_INT_EQ(c->kind, APP_CH_HIT_ROW);
        CHECK_INT_EQ(c->atck_no, r);
        CHECK_STR_EQ(c->field, "Hitstop");
        char head[32], tail[64];
        snprintf(head, sizeof head, "attack row 0x%02" PRIX64, r);
        snprintf(tail, sizeof tail, ": Hitstop %" PRId64 " to %" PRId64, before, after);
        CHECK(util_startswith(c->line, head));
        CHECK(util_endswith(c->line, tail));
        if (!util_endswith(c->line, tail)) fprintf(stderr, "  line: %s\n", c->line);
    }
    check_rule(app);
    app_undo(app);
    CHECK_INT_EQ(app_changes(app)->n, 0);
    check_rule(app);
    app_test_shared_end();
}

/* A frame field edited through the frame form is one line with the form's label, on the state and its step. */
static void test_frame_edit_names_state_and_step(void)
{
    OPEN(0x00);
    app->current_frame_idx = 0;
    CGFrame *fr = app_current_frame(app);
    REQUIRE(fr != NULL);
    int64_t before = fr->ctr;
    tkc_var_set_int(tk, app->var_fr_ctr, before + 3);
    app_on_frame_fields_changed(app);
    const AppChangeVec *v = app_changes(app);
    bool found = false;
    for (size_t i = 0; i < v->n; i++) {
        const AppChange *c = &v->v[i];
        if (c->kind != APP_CH_FRAME || strcmp(c->field, "Duration (ctr)")) continue;
        found = true;
        CHECK(c->has_state);
        CHECK(c->step >= 1);
        char tail[64];
        snprintf(tail, sizeof tail, ": Duration (ctr) %" PRId64 " to %" PRId64, before, before + 3);
        CHECK(util_endswith(c->line, tail));
        CHECK(strstr(c->line, ", frame ") != NULL);
    }
    CHECK(found);
    if (!found) dump(v);
    check_rule(app);
    app_undo(app);
    CHECK_INT_EQ(app_changes(app)->n, 0);
    check_rule(app);
    app_test_shared_end();
}


/* The one line of a kind in the list, or NULL (and the list on stderr) when there is not exactly one. */
static const AppChange *only_of_kind(App *app, AppChangeKind kind)
{
    const AppChangeVec *v = app_changes(app);
    const AppChange *found = NULL;
    size_t n = 0;
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i].kind == kind) {
            found = &v->v[i];
            n++;
        }
    if (n != 1) {
        fprintf(stderr, "app_changes: %zu lines of kind %d\n", n, (int)kind);
        dump(v);
    }
    CHECK_INT_EQ(n, 1);
    return n == 1 ? found : NULL;
}

static void check_line(const AppChange *c, const char *want)
{
    if (!c) return;
    CHECK_STR_EQ(c->line, want);
}

static void undo_to_clean(App *app)
{
    app_undo(app);
    CHECK_INT_EQ(app_changes(app)->n, 0);
    check_rule(app);
}

/* The reverse beat and the chains, edited through the inspector, are one line each with old and new. */
static void test_reverse_beat_and_chains(void)
{
    OPEN(0x00);
    tkc_var_set_int(tk, app->var_rbeat_pct, 70);
    app_on_rbeat_changed(app);
    check_line(only_of_kind(app, APP_CH_RBEAT), "reverse beat: default to on, 70% \"Ryu reverse beat\"");
    check_rule(app);
    undo_to_clean(app);
    tkc_var_set_int(tk, app->var_chains_on, 0);
    app_on_chains_changed(app);
    check_line(only_of_kind(app, APP_CH_CHAINS), "chains: on to off \"Ryu chains off\"");
    check_rule(app);
    undo_to_clean(app);
    app_sync_cancel_to_ui(app);
    app_test_shared_end();
}

/* A bounce rule, a cancel rule and a From rule added to the tables are a line each, the first two on their attack row. */
static void test_bounce_cancel_and_from_rules(void)
{
    OPEN(0x00);
    app_push_undo(app, "bounce");
    BounceRule b = {0};
    b.pl_type = app->char_id;
    b.atck_no = 2;
    b.prop = 3;
    b.need_air = 1;
    VEC_PUSH(&app->bounce_rules, b);
    app_recompute_dirty(app);
    const AppChange *c = only_of_kind(app, APP_CH_BOUNCE);
    if (c) {
        CHECK_INT_EQ(c->atck_no, 2);
        CHECK(util_startswith(c->line, "attack row 0x02"));
        CHECK(util_endswith(c->line, ": bounce rule added property 3, airborne target"));
    }
    check_rule(app);
    undo_to_clean(app);

    app_push_undo(app, "cancel");
    CancelRule r = {app->char_id, 0, 2, 1 | 4, NULL, 0};
    VEC_PUSH(&app->cancel_rules, r);
    app_recompute_dirty(app);
    c = only_of_kind(app, APP_CH_CANCEL);
    if (c) {
        CHECK_INT_EQ(c->atck_no, 2);
        CHECK(util_endswith(c->line, ": cancel added Jump, Hyper"));
    }
    check_rule(app);
    undo_to_clean(app);

    app_push_undo(app, "from");
    NmlFromRule f = {app->char_id, 2, 1, 0, util_xstrdup("Ryu: 5HP from 5LP")};
    VEC_PUSH(&app->from_rules, f);
    app_recompute_dirty(app);
    check_line(only_of_kind(app, APP_CH_FROM), "From limits: rule added Ryu: 5HP from 5LP");
    check_rule(app);
    undo_to_clean(app);
    app_test_shared_end();
}

/* The on-whiff gauge of the normals, applied from the Tables workspace, is one line per changed strength. */
static void test_normal_whiff_gauge(void)
{
    OPEN(0x00);
    REQUIRE(app->n_whiff_normal == 4 && app->atck_gauge_tbl.n == 4);
    int64_t old = app->atck_gauge_tbl.v[1];
    for (size_t i = 0; i < 4; i++) tkc_var_set_int(tk, app->var_whiff_normal[i], app->atck_gauge_tbl.v[i]);
    tkc_var_set_int(tk, app->var_whiff_normal[1], old + 3);
    app_apply_normal_whiff_table(app);
    char want[96];
    snprintf(want, sizeof want, "on-whiff gauge of the normals: M %" PRId64 " to %" PRId64, old, old + 3);
    check_line(only_of_kind(app, APP_CH_GAUGE), want);
    check_rule(app);
    undo_to_clean(app);
    tkc_var_set_int(tk, app->var_whiff_normal[1], old);
    app_test_shared_end();
}

/* A staged assist edit is a line of the source kind, named as the undo step names it. */
static void test_staged_assist_edit(void)
{
    OPEN(0x00);
    SmapVal slot, var;
    REQUIRE(smap_get(&app->assist_widgets, "alpha", &slot) && smap_get(slot.p, "level", &var));
    const char *level = var.p;
    char *was = util_xstrdup(tkc_var_get(tk, level));
    tkc_var_set(tk, level, !strcmp(was, "L") ? "H" : "L");
    app_assist_changed(app, "alpha", "level", false, 0);
    const AppChange *c = only_of_kind(app, APP_CH_SOURCE);
    if (c) CHECK(util_startswith(c->line, "assist move (alpha): set to "));
    check_rule(app);
    undo_to_clean(app);
    tkc_var_set(tk, level, was);
    free(was);
    app_test_shared_end();
}

/* A shot's speed staged twice (Guile's Sonic Boom, the literal of LP's line in shl02_00.c) is one line that names the
 * move, the axis and the file, with the value the file had and the last staged one; two undo steps empty the list. */
static void test_staged_shot_speed(void)
{
    OPEN(0x02);
    REQUIRE(app->src_stage != NULL);
    ShotSpdSets sets = {0};
    SrcPatchErr e = {0};
    CHECK(shot_props_read(app->src_stage->mirror, "shl02_00", &sets, &e));
    src_patch_err_free(&e);
    const ShotSpdSet *lp = NULL;
    for (size_t i = 0; i < sets.n && !lp; i++)
        if (sets.v[i].literal && sets.v[i].rhs && !strcmp(sets.v[i].rhs, "-5.0f")) lp = &sets.v[i];
    CHECK(lp != NULL);
    if (lp) {
        char *key = src_stage_shot_key("shl02_00", lp->func, lp->axis, lp->ordinal);
        static const double steps[2][2] = {{-5.0, -7.0}, {-7.0, -8.0}};
        for (int k = 0; k < 2; k++) {
            SrcOp op = SRC_OP("shot", key);
            op.macro = "Sonic Boom (LP)";
            op.has_value = true;
            op.value = CHAR_PROPS_FLOAT(steps[k][1]);
            op.has_old = true;
            op.old = steps[k][0];
            CHECK(app_stage_op(app, &op));
        }
        char want[160];
        snprintf(want, sizeof want, "Sonic Boom (LP) speed x (src/shl02_00.c, %s): speed -5 to -8", lp->func);
        const AppChange *c = only_of_kind(app, APP_CH_SOURCE);
        if (c) CHECK_STR_EQ(c->line, want);
        check_rule(app);
        app_undo(app);
        undo_to_clean(app);
        free(key);
    }
    shot_props_sets_free(&sets);
    app_test_shared_end();
}

/* A movelist override changed in memory is a line named by its path, with the saved and the new value. */
static void test_movelist_override(void)
{
    OPEN(0x00);
    PyJson *traits = pyjson_new_array();
    pyjson_arr_append(traits, pyjson_new_cstr("Changed in memory"));
    pyjson_obj_set(app->overrides, "traits", traits);
    app_changes_invalidate(app);
    const AppChange *c = only_of_kind(app, APP_CH_MOVELIST);
    if (c) {
        CHECK_STR_EQ(c->field, "traits");
        CHECK_STR_EQ(c->new_text, "[\"Changed in memory\"]");
        CHECK(util_startswith(c->line, "movelist page: traits "));
    }
    check_rule(app);
    pyjson_free(app->overrides);
    app->overrides = pyjson_copy(app->overrides_saved);
    app_changes_invalidate(app);
    CHECK_INT_EQ(app_changes(app)->n, 0);
    check_rule(app);
    app_test_shared_end();
}


static const char *tab_title(App *app)
{
    TKC(app->tk, app->output_notebook, "tab", app->changes_tab, "-text");
    return tkc_result(app->tk);
}

static size_t tab_rows(App *app)
{
    TKC(app->tk, app->changes_view, "children", "");
    StrList kids = tkc_result_list(app->tk);
    size_t n = kids.n;
    strlist_free(&kids);
    return n;
}

/* The Changes tab comes after Output, counts the lines in its title and shows one row per line; undo empties it. */
static void test_changes_tab_lists_the_lines(void)
{
    OPEN(0x00);
    REQUIRE(app->changes_tab != NULL && app->changes_view != NULL);
    TKC(tk, app->output_notebook, "tabs");
    StrList tabs = tkc_result_list(tk);
    CHECK_INT_EQ(tabs.n, 2);
    if (tabs.n == 2) CHECK_STR_EQ(tabs.v[1], app->changes_tab);
    strlist_free(&tabs);
    app_changes_refresh_views(app);
    CHECK_STR_EQ(tab_title(app), "Changes");
    CHECK_INT_EQ(tab_rows(app), 0);
    TKC(tk, "bind", app->changes_view, "<Double-1>");
    CHECK(*tkc_result(tk) != 0);
    TKC(tk, "bind", app->changes_view, "<Return>");
    CHECK(*tkc_result(tk) != 0);

    tkc_var_set_int(tk, app->var_chains_on, 0);
    app_on_chains_changed(app);
    tkc_var_set_int(tk, app->var_rbeat_pct, 70);
    app_on_rbeat_changed(app);
    CHECK(app->changes_after != NULL); /* the refresh waits for the burst to end */
    app_changes_refresh_views(app);
    CHECK(app->changes_after == NULL);
    CHECK_STR_EQ(tab_title(app), "Changes (2)");
    CHECK_INT_EQ(tab_rows(app), 2);
    TKC(tk, app->changes_view, "item", "c0", "-text");
    CHECK_STR_EQ(tkc_result(tk), app_changes(app)->v[0].line);
    app_undo(app);
    app_undo(app);
    app_changes_refresh_views(app);
    CHECK_STR_EQ(tab_title(app), "Changes");
    CHECK_INT_EQ(tab_rows(app), 0);
    app_sync_cancel_to_ui(app);
    app_test_shared_end();
}

/* Going to a frame's change opens its state on the edited frame, from another state; an attack row's change goes to
 * its first move in the Move workspace. */
static void test_changes_go_to_their_place(void)
{
    OPEN(0x00);
    size_t n = 0;
    CGFrame **frs = app_state_frames(app, &n);
    free(frs);
    REQUIRE(n > 1);
    app->current_frame_idx = app_current_state_first_frame(app) + 1;
    app_sync_frame_to_ui(app);
    CGFrame *edited = app_current_frame(app);
    REQUIRE(edited != NULL);
    tkc_var_set_int(tk, app->var_fr_ctr, edited->ctr + 1);
    app_on_frame_fields_changed(app);
    const AppChangeVec *v = app_changes(app);
    REQUIRE(v->n == 1 && v->v[0].has_state);
    const ActionEntry *other = NULL;
    for (size_t i = 0; i < app->char_data->actions.n && !other; i++) {
        const ActionEntry *a = &app->char_data->actions.v[i];
        if (a->group != v->v[0].group || a->anim_idx != v->v[0].anim) other = a;
    }
    REQUIRE(other != NULL);
    REQUIRE(app_test_pick_state(app, other->group, other->anim_idx));
    TKC(tk, app->workspaces, "select", app->ws_gauge);
    CHECK(app_changes_goto(app, 0));
    TKC(tk, app->workspaces, "select");
    CHECK_STR_EQ(tkc_result(tk), app->ws_move);
    CHECK(app_current_frame(app) == edited);
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Change: "));
    app_undo(app);

    REQUIRE(app->char_data->hit_data.n > 1);
    app_select_atck_no(app, 1, false);
    app_sync_hit_data_to_ui(app);
    HitData *hd = app_current_hit_data(app);
    REQUIRE(hd != NULL && !app->no_active_hit_data);
    tkc_var_set_int(tk, app->var_hd_score, hd->score < 255 ? hd->score + 1 : 0);
    CHECK(app_on_hit_data_changed(app));
    v = app_changes(app);
    REQUIRE(v->n == 1 && v->v[0].atck_no == 1);
    TKC(tk, app->workspaces, "select", app->ws_gauge);
    bool went = app_changes_goto(app, 0);
    TKC(tk, app->workspaces, "select");
    if (went) CHECK_STR_EQ(tkc_result(tk), app->ws_move);
    else CHECK(strstr(tkc_var_get(tk, app->var_status), "no move of the tree") != NULL);
    app_undo(app);
    CHECK_INT_EQ(app_changes(app)->n, 0);
    app_test_shared_end();
}


static const char *window_title(App *app)
{
    TKC(app->tk, "wm", "title", ".");
    return tkc_result(app->tk);
}

/* An edited frame marks its state's row and the move's row above it, leaving their text as it was; the window title
 * starts with a dot while the edit is unsaved. Undo takes both away. */
static void test_tree_marks_and_title_dot(void)
{
    OPEN(0x00);
    REQUIRE(app->move_tree != NULL);
    app_refresh_statusbar(app);
    app_changes_refresh_views(app);
    CHECK_STR_EQ(window_title(app), APP_TITLE_TEXT);
    StrList marked = move_tree_view_marked(app->move_tree);
    CHECK_INT_EQ(marked.n, 0);
    strlist_free(&marked);

    app->current_frame_idx = app_current_state_first_frame(app);
    CGFrame *fr = app_current_frame(app);
    REQUIRE(fr != NULL);
    tkc_var_set_int(tk, app->var_fr_ctr, fr->ctr + 1);
    app_on_frame_fields_changed(app);
    app_refresh_statusbar(app);
    CHECK_STR_EQ(window_title(app), APP_TITLE_DOT APP_TITLE_TEXT);
    const AppChangeVec *v = app_changes(app);
    REQUIRE(v->n >= 1 && v->v[0].has_state);
    int64_t g = v->v[0].group, a = v->v[0].anim;
    app_changes_refresh_views(app);
    marked = move_tree_view_marked(app->move_tree);
    bool state_row = false, entry_row = false;
    for (size_t i = 0; i < marked.n; i++) {
        const SgEntry *entry;
        const SgItem *item;
        CHECK(move_tree_view_row(app->move_tree, marked.v[i], &entry, &item));
        if (item && !strcmp(item->kind, "anim") && item->ref[0] == g && item->ref[1] == a) {
            state_row = true;
            /* the row's text is the tree's own: the mark is only a tag */
            TKC(tk, move_tree_view_view(app->move_tree), "item", marked.v[i], "-text");
            CHECK(strstr(tkc_result(tk), item->name ? item->name : "") != NULL);
        }
        if (!item) {
            entry_row = true;
            TKC(tk, move_tree_view_view(app->move_tree), "item", marked.v[i], "-text");
            CHECK(strstr(tkc_result(tk), entry->name ? entry->name : "") != NULL);
        }
    }
    CHECK(state_row);
    CHECK(entry_row);
    strlist_free(&marked);
    TKC(tk, move_tree_view_view(app->move_tree), "tag", "configure", "changed", "-foreground");
    CHECK_STR_EQ(tkc_result(tk), theme_c(app->theme, "info"));

    app_undo(app);
    app_refresh_statusbar(app);
    app_changes_refresh_views(app);
    CHECK_STR_EQ(window_title(app), APP_TITLE_TEXT);
    marked = move_tree_view_marked(app->move_tree);
    CHECK_INT_EQ(marked.n, 0);
    strlist_free(&marked);
    app_test_shared_end();
}

/* An attack row's edit marks the tree's hit rows of that row. */
static void test_tree_marks_hit_rows(void)
{
    OPEN(0x00);
    REQUIRE(app->move_tree != NULL);
    REQUIRE(app->char_data->hit_data.n > 1);
    app_select_atck_no(app, 1, false);
    app_sync_hit_data_to_ui(app);
    HitData *hd = app_current_hit_data(app);
    REQUIRE(hd != NULL && !app->no_active_hit_data);
    tkc_var_set_int(tk, app->var_hd_score, hd->score < 255 ? hd->score + 1 : 0);
    CHECK(app_on_hit_data_changed(app));
    app_changes_refresh_views(app);
    StrList hits = move_tree_view_iids(app->move_tree, "item");
    StrList marked = move_tree_view_marked(app->move_tree);
    size_t listed = 0, found = 0;
    for (size_t i = 0; i < hits.n; i++) {
        const SgItem *item;
        if (!move_tree_view_row(app->move_tree, hits.v[i], NULL, &item) || !item || strcmp(item->kind, "hit") ||
            item->ref[0] != 1) continue;
        listed++;
        for (size_t j = 0; j < marked.n; j++) found += !strcmp(marked.v[j], hits.v[i]);
    }
    CHECK_INT_EQ(found, listed);
    strlist_free(&hits);
    strlist_free(&marked);
    app_undo(app);
    app_test_shared_end();
}


static size_t ghost_items(App *app)
{
    TKC(app->tk, app->canvas, "find", "withtag", "ghost");
    StrList ids = tkc_result_list(app->tk);
    size_t n = ids.n;
    for (size_t i = 0; i < ids.n; i++) {
        TKC(app->tk, app->canvas, "itemcget", ids.v[i], "-state");
        CHECK_STR_EQ(tkc_result(app->tk), "disabled");
        TKC(app->tk, app->canvas, "itemcget", ids.v[i], "-dash");
        CHECK(*tkc_result(app->tk) != 0);
    }
    strlist_free(&ids);
    return n;
}

/* A nudged box leaves a dashed ghost at its saved place, a disabled item outside box_screen_rects; the Saved switch
 * hides it and undo takes it away. */
static void test_saved_box_ghost(void)
{
    OPEN(0x00);
    REQUIRE(app->canvas != NULL && app->var_show_saved != NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_show_saved), "1");
    CGFrame *fr = app_current_frame(app);
    REQUIRE(fr != NULL);
    const char *slots[8];
    size_t n = app_frame_slots(app, slots);
    REQUIRE(n > 0);
    app->selected_box_slot = slots[0];
    app_redraw_canvas(app);
    CHECK_INT_EQ(app->changes_ghosts, 0);
    CHECK_INT_EQ(ghost_items(app), 0);
    size_t rects = app->box_screen_rects.n;
    REQUIRE(app_nudge_box(app, 3, 0, 0, 0, "move"));
    app_redraw_canvas(app);
    CHECK_INT_EQ(app->changes_ghosts, 1);
    CHECK_INT_EQ(ghost_items(app), 1);
    CHECK_INT_EQ(app->box_screen_rects.n, rects); /* the ghost is not a box: no click, cycle or readout takes it */

    tkc_var_set(tk, app->var_show_saved, "0");
    app_redraw_canvas(app);
    CHECK_INT_EQ(app->changes_ghosts, 0);
    CHECK_INT_EQ(ghost_items(app), 0);
    tkc_var_set(tk, app->var_show_saved, "1");

    app_undo(app);
    app_redraw_canvas(app);
    CHECK_INT_EQ(app->changes_ghosts, 0);
    CHECK_INT_EQ(ghost_items(app), 0);
    app_test_shared_end();
}

void suite_app_changes(void)
{
    test_shared_box_edit_is_one_line();
    test_nudged_box_lists_its_records();
    test_attack_row_edit_has_the_form_label();
    test_frame_edit_names_state_and_step();
    test_reverse_beat_and_chains();
    test_bounce_cancel_and_from_rules();
    test_normal_whiff_gauge();
    test_movelist_override();
    test_staged_assist_edit();
    test_changes_tab_lists_the_lines();
    test_changes_go_to_their_place();
    test_tree_marks_and_title_dot();
    test_tree_marks_hit_rows();
    test_saved_box_ghost();
    test_staged_shot_speed(); /* last: it loads Guile */
    app_test_shared_close();
}
