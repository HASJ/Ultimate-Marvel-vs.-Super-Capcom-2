/* The Tables workspace (app_gauge.c): the Apply Normals button (app_cancel.c's app_apply_normal_whiff_table).
 * The Python has no test of it. */
#include "app_test.h"

void suite_app_gauge(void);

#define OPEN(id)                        \
    App *app = app_test_shared_get(id); \
    CHECK(app != NULL);                 \
    if (!app) return;                   \
    Tkc *tk = app->tk;

#define REQUIRE(cond)              \
    do {                           \
        bool ok_ = (cond);         \
        CHECK(ok_);                \
        if (!ok_) {                \
            app_test_shared_end(); \
            return;                \
        }                          \
    } while (0)

static void check_tip(App *app, const char *widget, const char *key)
{
    const ToolTip *t = tooltip_of(app->tips, widget);
    const char *want = tooltip_field(key);
    CHECK(t != NULL);
    CHECK(want != NULL);
    if (t && want) CHECK_STR_EQ(tooltip_text(t), want);
}

static void set_vars(App *app, const int64_t *v)
{
    for (size_t i = 0; i < app->n_whiff_normal; i++) tkc_var_set_int(app->tk, app->var_whiff_normal[i], v[i]);
}

static void check_table(App *app, const int64_t *v, size_t n)
{
    CHECK_INT_EQ(app->atck_gauge_tbl.n, n);
    for (size_t i = 0; i < n && i < app->atck_gauge_tbl.n; i++) CHECK_INT_EQ(app->atck_gauge_tbl.v[i], v[i]);
}

static void test_gauge_workspace_initial_values_and_tooltips(void)
{
    OPEN(0x00);
    IntVec disk = {0};
    c_data_parse_atck_gauge_tbl(test_root(), &disk);
    REQUIRE(disk.n >= 4);
    CHECK_INT_EQ(app->n_whiff_normal, 4);
    for (size_t i = 0; i < 4; i++) {
        REQUIRE(app->gauge_spins[i] != NULL);
        TKC(tk, app->gauge_spins[i], "get");
        int64_t v = -1;
        CHECK(tkc_result_int(tk, &v));
        CHECK_INT_EQ(v, disk.v[i]);
        TKC(tk, app->gauge_spins[i], "cget", "-to");
        CHECK_STR_EQ(tkc_result(tk), "144");
        check_tip(app, app->gauge_spins[i], "whiff_normal");
    }
    VEC_FREE(&disk);
    TKC(tk, app->gauge_frame, "cget", "-text");
    CHECK_STR_EQ(tkc_result(tk), "On-whiff gauge of normals (atck_gauge_tbl in src/pl_act.c) [144 = 1 Bar]");
    /* the labels: the note, "On Whiff (Normals ...)", then L: M: H: Ex: */
    TKC(tk, "winfo", "children", app->gauge_frame);
    StrList outer = tkc_result_list(tk);
    REQUIRE(outer.n == 2);
    check_tip(app, outer.v[0], "gauge_note");
    TKC(tk, "winfo", "children", outer.v[1]);
    StrList row = tkc_result_list(tk);
    strlist_free(&outer);
    static const char *const want[] = {"On Whiff (Normals - src/pl_act.c):", "L:", NULL, "M:", NULL, "H:", NULL,
                                       "Ex:", NULL, "Apply Normals"};
    static const char *const tips[] = {"whiff_normal", "whiff_L", "whiff_normal", "whiff_M", "whiff_normal",
                                       "whiff_H", "whiff_normal", "whiff_Ex", "whiff_normal", "btn_apply_normals"};
    CHECK_INT_EQ(row.n, 10);
    for (size_t i = 0; i < row.n && i < 10; i++) {
        if (want[i]) {
            TKC(tk, row.v[i], "cget", "-text");
            CHECK_STR_EQ(tkc_result(tk), want[i]);
        }
        check_tip(app, row.v[i], tips[i]);
    }
    if (row.n == 10) CHECK_STR_EQ(row.v[9], app->btn_apply_normals);
    strlist_free(&row);
    app_test_shared_end();
}

static void test_apply_normal_whiff_table_updates_memory_dirty_and_undo(void)
{
    OPEN(0x00);
    int64_t before[4];
    for (size_t i = 0; i < 4; i++) before[i] = app->atck_gauge_tbl.v[i];
    CHECK(!app->normal_whiff_dirty);
    size_t depth = app->undo_stack.n;
    const int64_t next[4] = {3, 7, 9, 12};
    set_vars(app, next);
    TKC(tk, app->btn_apply_normals, "invoke");
    check_table(app, next, 4);
    CHECK(app->normal_whiff_dirty);
    CHECK(app->dirty_src_c);
    CHECK_INT_EQ(app->undo_stack.n, depth + 1);
    CHECK(strstr(tkc_var_get(tk, app->var_sb_dirty), "gauge") != NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status),
                 "Updated atck_gauge_tbl in memory (Save & Rebuild EXE to apply in game).");
    app_undo(app);
    check_table(app, before, 4);
    CHECK(!app->normal_whiff_dirty);
    int64_t v = -1;
    CHECK(tkc_var_get_int(tk, app->var_whiff_normal[0], &v));
    CHECK_INT_EQ(v, before[0]);
    app_redo(app);
    check_table(app, next, 4);
    CHECK(app->normal_whiff_dirty);
    app_test_shared_end();
}

static void test_apply_accepts_out_of_spinbox_range_integer(void)
{
    OPEN(0x00);
    int64_t next[4];
    for (size_t i = 0; i < 4; i++) next[i] = app->atck_gauge_tbl.v[i];
    next[2] = 200; /* above the spinbox's -to 144: no clamp, as in the Python */
    set_vars(app, next);
    TKC(tk, app->btn_apply_normals, "invoke");
    check_table(app, next, 4);
    CHECK(app->normal_whiff_dirty);
    app_test_shared_end();
}

static void test_apply_bad_integer_triggers_error_and_leaves_table_intact(void)
{
    OPEN(0x00);
    int64_t before[4];
    for (size_t i = 0; i < 4; i++) before[i] = app->atck_gauge_tbl.v[i];
    size_t depth = app->undo_stack.n;
    tkc_var_set(tk, app->var_whiff_normal[1], "abc");
    TKC(tk, app->btn_apply_normals, "invoke");
    check_table(app, before, 4);
    CHECK(!app->normal_whiff_dirty);
    CHECK(!app->dirty_src_c);
    CHECK_INT_EQ(app->undo_stack.n, depth); /* invalid candidates must not consume undo history */
    app_test_check_reported(app, "Expected a number but got \"abc\""); /* the refusal says why (the Python is silent) */
    CHECK_STR_EQ(tkc_var_get(tk, app->var_whiff_normal[1]), "abc");
    tkc_var_set_int(tk, app->var_whiff_normal[1], 32768);
    TKC(tk, app->btn_apply_normals, "invoke");
    check_table(app, before, 4);
    CHECK_INT_EQ(app->undo_stack.n, depth);
    set_vars(app, before); /* the typed 32768 stays in the spinbox; the next test reads those variables */
    CHECK(!app->normal_whiff_dirty && !app->dirty_src_c);
    app_test_shared_end();
}

static void test_load_char_clears_normal_whiff_dirty(void)
{
    OPEN(0x00);
    int64_t before[4], next[4];
    for (size_t i = 0; i < 4; i++) {
        before[i] = app->atck_gauge_tbl.v[i];
        next[i] = before[i] + 1;
    }
    set_vars(app, next);
    TKC(tk, app->btn_apply_normals, "invoke");
    REQUIRE(app->normal_whiff_dirty);
    tkc_var_set_int(tk, app->var_whiff_normal[0], next[0] + 10); /* typed, never applied */
    CHECK(app_load_char(app, 0x01, false));
    CHECK_INT_EQ(app->char_id, 0x01);
    /* Explicit discard reloads the shared table; an unsaved edit must not survive as clean. */
    check_table(app, before, 4);
    CHECK(!app->normal_whiff_dirty);
    CHECK(!app->dirty_src_c);
    CHECK_INT_EQ(app->undo_stack.n, 0);
    for (size_t i = 0; i < 4; i++) {
        int64_t v = -1;
        CHECK(tkc_var_get_int(tk, app->var_whiff_normal[i], &v));
        CHECK_INT_EQ(v, before[i]);
    }
    app_test_shared_end();
}

/* ---- the attack rows ---- */

/* the shown text of a cell of the attack rows table */
static const char *cell(App *app, size_t row, const char *col)
{
    char iid[24];
    snprintf(iid, sizeof iid, "row%zu", row);
    const MlRow *r = movelist_table_row(app->attack_table, iid);
    size_t c = movelist_table_column_index(app->attack_table, col);
    return r && c != SIZE_MAX ? r->values[c] : "(none)";
}

static int64_t cell_int(App *app, size_t row, const char *col)
{
    return strtoll(cell(app, row, col), NULL, 10);
}

/* the row of the first "hit" item of the tree for atck, or NULL */
static const SgEntry *first_user(App *app, int64_t atck)
{
    const SgTree *tree = move_tree_view_tree(app->move_tree);
    for (size_t f = 0; tree && f < tree->folders.n; f++)
        for (size_t e = 0; e < tree->folders.v[f]->entries.n; e++) {
            const SgEntry *entry = tree->folders.v[f]->entries.v[e];
            for (size_t i = 0; i < entry->items.n; i++)
                if (!strcmp(entry->items.v[i]->kind, "hit") && entry->items.v[i]->ref[0] == atck) return entry;
        }
    return NULL;
}

static void test_attack_rows_match_hit_data(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL);
    TKC(tk, app->workspaces, "tab", app->ws_gauge, "-text");
    CHECK_STR_EQ(tkc_result(tk), "Tables");
    TKC(tk, "winfo", "children", app->ws_gauge);
    StrList boxes = tkc_result_list(tk);
    REQUIRE(boxes.n == 2);
    CHECK_STR_EQ(boxes.v[0], app->gauge_frame); /* the gauge box stays at the top */
    CHECK_STR_EQ(boxes.v[1], app->attack_box);
    strlist_free(&boxes);
    TKC(tk, app->attack_box, "cget", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Attack rows");
    const char *view = movelist_table_view(app->attack_table);
    TKC(tk, view, "heading", "damage", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Damage on Hit");
    TKC(tk, view, "heading", "catch_ng", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Throw Invuln");

    const HitDataVec *hd = &app->char_data->hit_data;
    REQUIRE(hd->n > 0x12);
    TKC(tk, view, "children", "");
    StrList kids = tkc_result_list(tk);
    CHECK_INT_EQ(kids.n, hd->n);
    for (size_t i = 0; i < kids.n && i < hd->n; i++) {
        char want[24];
        snprintf(want, sizeof want, "row%zu", i);
        CHECK_STR_EQ(kids.v[i], want); /* row order */
    }
    strlist_free(&kids);
    size_t used = 0;
    for (size_t r = 0; r < hd->n; r++) {
        const HitData *h = &hd->v[r];
        char row[16];
        snprintf(row, sizeof row, "0x%02zX", r);
        CHECK_STR_EQ(cell(app, r, "row"), row);
        CHECK_INT_EQ(cell_int(app, r, "damage"), h->damage);
        CHECK_INT_EQ(cell_int(app, r, "hit_stop"), h->hit_stop);
        CHECK_INT_EQ(cell_int(app, r, "guard_time"), h->guard_time);
        CHECK_INT_EQ(cell_int(app, r, "catch_ng"), h->catch_ng_time & 0x3F);
        CHECK_INT_EQ(cell_int(app, r, "piyo"), h->piyo);
        CHECK_INT_EQ(cell_int(app, r, "power"), h->power & 15);
        CHECK_INT_EQ(cell_int(app, r, "vector"), h->vector);
        CHECK_INT_EQ(cell_int(app, r, "shc"), h->shc & 63);
        CHECK_INT_EQ(cell_int(app, r, "unk1a1"), h->unk_1a_1);
        /* the first user, and "(+N)" for the others (app_attack_row_users: the tree's entries, then the catalog's rest) */
        const SgEntry *user = first_user(app, (int64_t)r);
        AppRowUsers all = app_attack_row_users(app, (int64_t)r);
        char want[256];
        snprintf(want, sizeof want, "%s", all.n ? all.v[0].label : "");
        if (all.n > 1) snprintf(want + strlen(want), sizeof want - strlen(want), " (+%zu)", all.n - 1);
        CHECK(!user || (all.n && all.v[0].entry == user));
        CHECK_STR_EQ(cell(app, r, "used_by"), want);
        app_attack_row_users_free(&all);
        if (user) used++;
    }
    CHECK(used > 0);
    /* what the hit form shows for the selected row */
    int64_t atck = app->current_atck_no;
    REQUIRE(atck >= 0 && (uint64_t)atck < hd->n);
    CHECK_STR_EQ(cell(app, (size_t)atck, "guard"), tkc_var_get(tk, app->var_hd_guard));
    CHECK_STR_EQ(cell(app, (size_t)atck, "strength"), tkc_var_get(tk, app->var_hd_strength));
    CHECK_STR_EQ(cell(app, (size_t)atck, "dm_no"), tkc_var_get(tk, app->var_hd_dm_no));
    CHECK_STR_EQ(cell(app, (size_t)atck, "bounce"), tkc_var_get(tk, app->var_bounce_prop));
    app_test_shared_end();
}

static void test_attack_rows_sort_by_damage(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL);
    const char *view = movelist_table_view(app->attack_table);
    TKC(tk, view, "heading", "damage", "-command");
    char *script = util_xstrdup(tkc_result(tk));
    REQUIRE(*script);
    TKC(tk, "eval", script);
    TKC(tk, view, "children", "");
    StrList kids = tkc_result_list(tk);
    CHECK_INT_EQ(kids.n, app->char_data->hit_data.n);
    int64_t last = -1;
    size_t last_row = 0;
    for (size_t i = 0; i < kids.n; i++) {
        size_t r = strtoul(kids.v[i] + 3, NULL, 10);
        int64_t damage = app->char_data->hit_data.v[r].damage;
        CHECK(damage >= last);
        if (damage == last) CHECK(r > last_row); /* equal damage keeps row order */
        last = damage;
        last_row = r;
    }
    strlist_free(&kids);
    TKC(tk, view, "heading", "damage", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Damage on Hit \xe2\x96\xb2");
    TKC(tk, "eval", script); /* reversed */
    TKC(tk, view, "children", "");
    kids = tkc_result_list(tk);
    if (kids.n) CHECK_INT_EQ(app->char_data->hit_data.v[strtoul(kids.v[0] + 3, NULL, 10)].damage, last);
    strlist_free(&kids);
    movelist_table_sort(app->attack_table, NULL, false); /* the next tests read the rows in row order */
    free(script);
    app_test_shared_end();
}

/* a row other than the form's whose damage can grow by 5, or SIZE_MAX */
static size_t editable_row(App *app)
{
    for (size_t r = 0; r < app->char_data->hit_data.n; r++)
        if ((int64_t)r != app->current_atck_no && app->char_data->hit_data.v[r].damage <= 250) return r;
    return SIZE_MAX;
}

/* types text into the cell of row r and column col and applies it, as Enter does */
static void edit_cell(App *app, size_t r, const char *col, const char *text)
{
    char iid[24];
    snprintf(iid, sizeof iid, "row%zu", r);
    CHECK(movelist_table_begin_edit(app->attack_table, iid, col));
    movelist_table_set_entry_text(app->attack_table, text);
    movelist_table_commit_edit(app->attack_table);
    CHECK(!movelist_table_editing(app->attack_table, NULL, NULL));
}

static void test_attack_cell_edit_is_the_hit_form_edit(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL);
    size_t r = editable_row(app);
    REQUIRE(r != SIZE_MAX);
    int64_t form_row = app->current_atck_no;
    char *form_damage = util_xstrdup(tkc_var_get(tk, app->var_hd_damage));
    int64_t before = app->char_data->hit_data.v[r].damage;
    size_t depth = app->undo_stack.n;
    CHECK(!app->dirty_data);
    char typed[32], shown[32], status[128];
    snprintf(typed, sizeof typed, " %lld ", (long long)before + 5);
    snprintf(shown, sizeof shown, "%lld", (long long)before + 5);
    edit_cell(app, r, "damage", typed);
    CHECK_INT_EQ(app->char_data->hit_data.v[r].damage, before + 5);
    CHECK(app->dirty_data);
    CHECK_INT_EQ(app->undo_stack.n, depth + 1);
    CHECK_STR_EQ(cell(app, r, "damage"), shown);
    snprintf(status, sizeof status, "Attack row 0x%02zX: Damage on Hit is %s.", r, shown);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), status);
    CHECK(strstr(tkc_var_get(tk, app->var_sb_dirty), "character data") != NULL);
    /* the hit form shows the row it showed before */
    CHECK_INT_EQ(app->current_atck_no, form_row);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_damage), form_damage);

    app_undo(app);
    CHECK_INT_EQ(app->char_data->hit_data.v[r].damage, before);
    CHECK(!app->dirty_data);
    snprintf(shown, sizeof shown, "%lld", (long long)before);
    CHECK_STR_EQ(cell(app, r, "damage"), shown);
    app_redo(app);
    CHECK_INT_EQ(app->char_data->hit_data.v[r].damage, before + 5);
    snprintf(shown, sizeof shown, "%lld", (long long)before + 5);
    CHECK_STR_EQ(cell(app, r, "damage"), shown);
    free(form_damage);
    app_test_shared_end();
}

static void test_attack_cell_edit_refused_with_the_form_message(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL);
    size_t r = editable_row(app);
    REQUIRE(r != SIZE_MAX);
    char *form_damage = util_xstrdup(tkc_var_get(tk, app->var_hd_damage));
    int64_t before = app->char_data->hit_data.v[r].damage;
    size_t depth = app->undo_stack.n;
    char shown[32];
    snprintf(shown, sizeof shown, "%lld", (long long)before);
    edit_cell(app, r, "damage", "300");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Damage on Hit: 300 is outside 0 to 255.");
    CHECK_INT_EQ(app->char_data->hit_data.v[r].damage, before);
    CHECK_INT_EQ(app->undo_stack.n, depth);
    CHECK(!app->dirty_data);
    CHECK_STR_EQ(cell(app, r, "damage"), shown);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_damage), form_damage);
    edit_cell(app, r, "catch_ng", "64");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Throw Invuln: 64 is outside 0 to 63.");
    edit_cell(app, r, "vector", "abc");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Launch Angle (0..31): 'abc' is not a whole number (use -128 to 127).");
    CHECK_INT_EQ(app->undo_stack.n, depth);
    /* the form's fields are not left red */
    const char *found = app_test_find_by_var(tk, app->insp, "TSpinbox", app->var_hd_damage);
    if (found) {
        TKC(tk, found, "instate", "invalid");
        CHECK_STR_EQ(tkc_result(tk), "0");
        free((char *)found);
    }
    /* a choice cell does not open */
    char iid[24];
    snprintf(iid, sizeof iid, "row%zu", r);
    CHECK(!movelist_table_begin_edit(app->attack_table, iid, "guard"));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Guard is a choice: pick it in the hit form of the Move workspace.");
    free(form_damage);
    app_test_shared_end();
}

/* the text the treeview shows in a cell (a changed one starts with ML_MARK) */
static char *shown_cell(App *app, size_t r, const char *col)
{
    Tkc *tk = app->tk;
    char iid[24];
    snprintf(iid, sizeof iid, "row%zu", r);
    TKC(tk, movelist_table_view(app->attack_table), "set", iid, col);
    return util_xstrdup(tkc_result(tk));
}

static char *row_tags(App *app, size_t r)
{
    char iid[24];
    snprintf(iid, sizeof iid, "row%zu", r);
    TKC(app->tk, movelist_table_view(app->attack_table), "item", iid, "-tags");
    return util_xstrdup(tkc_result(app->tk));
}

static void test_attack_rows_mark_changes_against_the_saved_file(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL);
    const char *view = movelist_table_view(app->attack_table);
    TKC(tk, view, "tag", "configure", "changed", "-foreground");
    CHECK_STR_EQ(tkc_result(tk), theme_c(app->theme, "info"));
    size_t r = editable_row(app);
    REQUIRE(r != SIZE_MAX);
    int64_t before = app->char_data->hit_data.v[r].damage;
    char *tags = row_tags(app, r);
    CHECK_STR_EQ(tags, "");
    free(tags);
    char want[48];
    snprintf(want, sizeof want, "%lld", (long long)before + 1);
    edit_cell(app, r, "damage", want);
    tags = row_tags(app, r);
    CHECK_STR_EQ(tags, "changed");
    free(tags);
    char *text = shown_cell(app, r, "damage");
    char marked[64];
    snprintf(marked, sizeof marked, ML_MARK "%lld", (long long)before + 1);
    CHECK_STR_EQ(text, marked);
    free(text);
    text = shown_cell(app, r, "hit_stop"); /* an unchanged cell of the changed row */
    CHECK(strncmp(text, ML_MARK, strlen(ML_MARK)) != 0);
    free(text);
    /* the edit box opens with the plain value */
    char iid[24];
    snprintf(iid, sizeof iid, "row%zu", r);
    CHECK(movelist_table_begin_edit(app->attack_table, iid, "damage"));
    CHECK_STR_EQ(movelist_table_entry_text(app->attack_table), want);
    movelist_table_cancel_edit(app->attack_table);

    app_undo(app);
    tags = row_tags(app, r);
    CHECK_STR_EQ(tags, "");
    free(tags);
    text = shown_cell(app, r, "damage");
    snprintf(want, sizeof want, "%lld", (long long)before);
    CHECK_STR_EQ(text, want);
    free(text);
    app_test_shared_end();
}

static const char *shown_workspace(App *app)
{
    TKC(app->tk, app->workspaces, "select");
    return tkc_result(app->tk);
}

static void select_attack_row(App *app, size_t r)
{
    char key[24];
    snprintf(key, sizeof key, "%zu", r);
    TKC(app->tk, app->workspaces, "select", app->ws_gauge);
    movelist_table_select_key(app->attack_table, key, false);
    CHECK_STR_EQ(movelist_table_selected_key(app->attack_table), key);
}

static void test_go_to_move_selects_the_hit_row(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL && app->btn_goto_move != NULL);
    TKC(tk, app->btn_goto_move, "cget", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Go to Move");
    size_t used = SIZE_MAX, unused = SIZE_MAX;
    for (size_t r = 0; r < app->char_data->hit_data.n; r++) {
        if (first_user(app, (int64_t)r)) {
            if (used == SIZE_MAX && (int64_t)r != app->current_atck_no) used = r;
        } else if (unused == SIZE_MAX) {
            unused = r;
        }
    }
    REQUIRE(used != SIZE_MAX);

    select_attack_row(app, used);
    TKC(tk, app->btn_goto_move, "invoke");
    CHECK_STR_EQ(shown_workspace(app), app->ws_move);
    const SgEntry *entry = NULL;
    const SgItem *item = NULL;
    CHECK(move_tree_view_selected(app->move_tree, &entry, &item));
    CHECK(entry == first_user(app, (int64_t)used));
    CHECK(item != NULL && !strcmp(item->kind, "hit") && item->ref[0] == (int64_t)used);
    char want[256];
    snprintf(want, sizeof want, "Went to %s / %s.", entry ? entry->name : "", item ? item->name : "");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want);
    CHECK_INT_EQ(app->current_atck_no, (int64_t)used); /* the hit form shows the row */

    /* Ctrl+Enter does the same, in the Tables workspace only */
    CHECK(app_press_key(app, "<Control-Return>", movelist_table_view(app->attack_table), 0));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Go to Move: select an attack row in the Tables workspace first.");
    select_attack_row(app, used);
    CHECK(app_press_key(app, "<Control-Return>", movelist_table_view(app->attack_table), 0));
    CHECK_STR_EQ(shown_workspace(app), app->ws_move);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want);

    if (unused != SIZE_MAX) { /* a row no move uses: the status says so and nothing switches */
        select_attack_row(app, unused);
        TKC(tk, app->btn_goto_move, "invoke");
        CHECK_STR_EQ(shown_workspace(app), app->ws_gauge);
        snprintf(want, sizeof want, "Attack row 0x%02zX: no move of the tree uses it.", unused);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want);
    } else {
        fprintf(stderr, "app_gauge: every attack row of 00 has a move (the unused case not reached)\n");
    }
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

/* The distinct entries of the tree with a "hit" item of atck, in tree order, into out (at most max); their count. */
static size_t tree_users(App *app, int64_t atck, const SgEntry **out, size_t max)
{
    const SgTree *tree = move_tree_view_tree(app->move_tree);
    size_t n = 0;
    for (size_t f = 0; tree && f < tree->folders.n; f++)
        for (size_t e = 0; e < tree->folders.v[f]->entries.n; e++) {
            const SgEntry *entry = tree->folders.v[f]->entries.v[e];
            bool uses = false;
            for (size_t i = 0; i < entry->items.n && !uses; i++)
                uses = !strcmp(entry->items.v[i]->kind, "hit") && entry->items.v[i]->ref[0] == atck;
            if (!uses) continue;
            if (n < max) out[n] = entry;
            n++;
        }
    return n;
}

/* The label is the entry's: its name, or its name and a version in brackets. */
static bool label_of(const char *label, const SgEntry *entry)
{
    size_t n = strlen(entry->name);
    return !strncmp(label, entry->name, n) && (!label[n] || (label[n] == ' ' && label[n + 1] == '('));
}

/* Runs the menu's -postcommand, as Tk does before it posts the menu (nothing is posted), then reads its entries: the
 * labels, and in *states each entry's -state. */
static StrList menu_entries(App *app, const char *menu, StrList *states)
{
    Tkc *tk = app->tk;
    StrList labels = {0};
    TKC(tk, menu, "cget", "-postcommand");
    char *post = util_xstrdup(tkc_result(tk));
    TKC(tk, "uplevel", "#0", post);
    free(post);
    TKC(tk, menu, "index", "end");
    int64_t last = -1;
    if (!tkc_result_int(tk, &last)) last = -1; /* "none": no entry */
    for (int64_t i = 0; i <= last; i++) {
        char index[24];
        snprintf(index, sizeof index, "%lld", (long long)i);
        TKC(tk, menu, "entrycget", index, "-label");
        strlist_push(&labels, tkc_result(tk));
        TKC(tk, menu, "entrycget", index, "-state");
        strlist_push(states, tkc_result(tk));
    }
    return labels;
}

/* The Used by menu of the Tables workspace: a row of Ryu that several moves or versions use lists them all, the tree's
 * entries first and in tree order; picking the second shows it in the Move workspace with its hit row selected. A row
 * no move uses reads "Used by (0)" with one disabled entry, "no catalog match". */
static void test_used_by_lists_every_user_of_a_row(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL && app->used_by_table_btn != NULL && app->used_by_table_menu != NULL);
    CHECK(tooltip_has(app->tips, app->used_by_table_btn));
    size_t n = app->char_data->hit_data.n;
    int64_t shared = -1, unused = -1, versioned = -1;
    size_t leftovers = 0, shared_rows = 0;
    const SgEntry *entries[64];
    for (size_t r = 0; r < n; r++) {
        size_t k = tree_users(app, (int64_t)r, entries, 64);
        if (k >= 2) shared_rows++;
        if (k >= 2 && shared < 0) shared = (int64_t)r;
        AppRowUsers all = app_attack_row_users(app, (int64_t)r);
        for (size_t i = 0; i < all.n; i++) leftovers += all.v[i].entry == NULL;
        for (size_t i = 1; i < all.n && versioned < 0; i++)
            if (all.v[i].entry && all.v[i].entry == all.v[i - 1].entry) versioned = (int64_t)r;
        McMovePtrs cat = move_catalog_catalog_moves_for_hit(app->char_catalog, (int64_t)r);
        if (!k && !cat.n && unused < 0) unused = (int64_t)r;
        CHECK(!k || all.n >= k);
        VEC_FREE(&cat);
        app_attack_row_users_free(&all);
    }
    fprintf(stderr, "app_gauge: Ryu: %zu attack rows, %zu used by two or more tree entries, %zu catalog users the tree "
                    "does not list\n", n, shared_rows, leftovers);
    REQUIRE(shared >= 0);

    size_t k = tree_users(app, shared, entries, 64);
    select_attack_row(app, (size_t)shared);
    StrList states = {0};
    StrList labels = menu_entries(app, app->used_by_table_menu, &states);
    fprintf(stderr, "app_gauge: Used by of row 0x%02llX:", (long long)shared);
    for (size_t i = 0; i < labels.n; i++) fprintf(stderr, " [%s, %s]", labels.v[i], states.v[i]);
    fprintf(stderr, "\n");
    char want[64];
    snprintf(want, sizeof want, "Used by (%zu)", labels.n);
    TKC(tk, app->used_by_table_btn, "cget", "-text");
    CHECK_STR_EQ(tkc_result(tk), want);
    REQUIRE(labels.n >= k);
    /* each tree entry in order, by its name, or once per version ("Hadouken (LP)") for a catalog move's entry */
    size_t owner[64], j = 0;
    for (size_t i = 0; i < labels.n && i < 64; i++) {
        if (j < k && !label_of(labels.v[i], entries[j]) && j + 1 < k && label_of(labels.v[i], entries[j + 1])) j++;
        owner[i] = j;
        if (j < k && label_of(labels.v[i], entries[j])) {
            CHECK_STR_EQ(states.v[i], "normal");
        } else { /* the catalog's moves the tree does not list: nowhere to go */
            CHECK(strstr(labels.v[i], ", not in the move tree") != NULL);
            CHECK_STR_EQ(states.v[i], "disabled");
        }
    }
    char cell_want[256];
    CHECK_INT_EQ(j, k - 1); /* every entry was met */
    snprintf(cell_want, sizeof cell_want, "%s (+%zu)", labels.v[0], labels.n - 1);
    CHECK_STR_EQ(cell(app, (size_t)shared, "used_by"), cell_want);
    strlist_free(&labels);
    strlist_free(&states);

    /* the second user: the Move workspace, its hit row of the row selected */
    TKC(tk, app->used_by_table_menu, "invoke", "1");
    CHECK_STR_EQ(shown_workspace(app), app->ws_move);
    const SgEntry *entry = NULL;
    const SgItem *item = NULL;
    CHECK(move_tree_view_selected(app->move_tree, &entry, &item));
    CHECK(entry == entries[owner[1]]);
    CHECK(item != NULL && !strcmp(item->kind, "hit") && item->ref[0] == shared);
    CHECK_INT_EQ(app->current_atck_no, shared);

    if (unused >= 0) {
        select_attack_row(app, (size_t)unused);
        labels = menu_entries(app, app->used_by_table_menu, &states);
        TKC(tk, app->used_by_table_btn, "cget", "-text");
        CHECK_STR_EQ(tkc_result(tk), "Used by (0)");
        CHECK_INT_EQ(labels.n, 1);
        if (labels.n == 1) {
            CHECK_STR_EQ(labels.v[0], "no catalog match");
            CHECK_STR_EQ(states.v[0], "disabled");
        }
        CHECK_STR_EQ(cell(app, (size_t)unused, "used_by"), "");
        strlist_free(&labels);
        strlist_free(&states);
    } else {
        fprintf(stderr, "app_gauge: every attack row of 00 has a user (the no-match case not reached)\n");
    }
    /* a catalog move's entry with two versions using the row: one entry per version, the same tree row */
    if (versioned >= 0) {
        select_attack_row(app, (size_t)versioned);
        labels = menu_entries(app, app->used_by_table_menu, &states);
        fprintf(stderr, "app_gauge: Used by of row 0x%02llX:", (long long)versioned);
        for (size_t i = 0; i < labels.n; i++) fprintf(stderr, " [%s]", labels.v[i]);
        fprintf(stderr, "\n");
        /* some entry of the row has two labels in a row, "Name (A)" and "Name (B)" */
        size_t nk = tree_users(app, versioned, entries, 64), pairs = 0;
        for (size_t e = 0; e < nk && e < 64; e++) {
            size_t n_name = strlen(entries[e]->name);
            for (size_t i = 1; i < labels.n; i++)
                pairs += label_of(labels.v[i - 1], entries[e]) && label_of(labels.v[i], entries[e]) &&
                         labels.v[i - 1][n_name] == ' ' && labels.v[i][n_name] == ' ' &&
                         strcmp(labels.v[i - 1], labels.v[i]) != 0;
        }
        CHECK(pairs >= 1);
        strlist_free(&labels);
        strlist_free(&states);
    } else {
        fprintf(stderr, "app_gauge: no attack row of 00 is used by two versions of one catalog move's entry\n");
    }
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

static void test_attack_rows_follow_form_edits_and_reload(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL);
    int64_t r = app->current_atck_no;
    REQUIRE(r >= 0 && (uint64_t)r < app->char_data->hit_data.n);
    int64_t before = app->char_data->hit_data.v[r].hit_stop;
    char want[32];
    snprintf(want, sizeof want, "%lld", (long long)(before < 255 ? before + 1 : before - 1));
    tkc_var_set(tk, app->var_hd_hit_stop, want);
    CHECK(app_on_hit_data_changed(app)); /* what the form's field runs */
    CHECK_STR_EQ(cell(app, (size_t)r, "hit_stop"), want);
    char *tags = row_tags(app, (size_t)r);
    CHECK_STR_EQ(tags, "changed");
    free(tags);
    CHECK(app_load_char(app, 0x00, false)); /* a reload discards the edit */
    snprintf(want, sizeof want, "%lld", (long long)before);
    CHECK_STR_EQ(cell(app, (size_t)r, "hit_stop"), want);
    tags = row_tags(app, (size_t)r);
    CHECK_STR_EQ(tags, "");
    free(tags);
    app_test_shared_end();
}

/* The remembered state stores the Tables workspace under its old title, and an old state file opens on it. */
static void test_tables_workspace_keeps_its_stored_name(void)
{
    OPEN(0x00);
    TKC(tk, app->workspaces, "select", app->ws_gauge);
    PyJson *st = app_state_snapshot(app);
    const PyJson *ws = pyjson_obj_get(st, "workspace");
    CHECK(ws && pyjson_type(ws) == PYJSON_STRING && !strcmp(pyjson_get_str(ws), "Gauge tables"));
    pyjson_free(st);
    TKC(tk, app->workspaces, "select", app->ws_move);
    PyJson *old = pyjson_new_object();
    pyjson_obj_set(old, "workspace", pyjson_new_cstr("Gauge tables"));
    PyJson *applied = app_restore_state(app, old);
    CHECK_STR_EQ(shown_workspace(app), app->ws_gauge);
    pyjson_free(applied);
    pyjson_free(old);
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

void suite_app_gauge(void)
{
    test_tables_workspace_keeps_its_stored_name();
    test_go_to_move_selects_the_hit_row();
    test_used_by_lists_every_user_of_a_row();
    test_attack_rows_follow_form_edits_and_reload();
    test_attack_rows_mark_changes_against_the_saved_file();
    test_attack_rows_match_hit_data();
    test_attack_rows_sort_by_damage();
    test_attack_cell_edit_is_the_hit_form_edit();
    test_attack_cell_edit_refused_with_the_form_message();
    /* one editor for the suite (app_test.h): the tests that leave an edit make the next one reload Ryu; the one that
     * loads another character goes last */
    test_gauge_workspace_initial_values_and_tooltips();
    test_apply_bad_integer_triggers_error_and_leaves_table_intact();
    test_apply_normal_whiff_table_updates_memory_dirty_and_undo();
    test_apply_accepts_out_of_spinbox_range_integer();
    test_load_char_clears_normal_whiff_dirty();
    app_test_shared_close();
}
