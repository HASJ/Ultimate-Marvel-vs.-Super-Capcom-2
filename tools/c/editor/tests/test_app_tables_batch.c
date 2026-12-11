/* The Tables workspace's batch commands (app_tables_batch.c, with app_gauge.c and movelist_table.c): several attack rows
 * selected, the batch write of a field, Scale Column... and Set, Copy and Paste Row Values. On Ryu (00). */
#include "app_test.h"
#include "constants.h"

void suite_app_tables_batch(void);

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

static StrList keys_of(const int64_t *rows, size_t n)
{
    StrList keys = {0};
    for (size_t i = 0; i < n; i++) {
        char key[24];
        snprintf(key, sizeof key, "%lld", (long long)rows[i]);
        strlist_push(&keys, key);
    }
    return keys;
}

/* the Tables workspace on show, rows selected, focus the selected row */
static void select_rows(App *app, const int64_t *rows, size_t n, int64_t focus)
{
    TKC(app->tk, app->workspaces, "select", app->ws_gauge);
    StrList keys = keys_of(rows, n);
    char key[24];
    snprintf(key, sizeof key, "%lld", (long long)focus);
    movelist_table_select_keys(app->attack_table, &keys, key, false);
    strlist_free(&keys);
}

static char *selected_text(App *app)
{
    StrList keys = {0};
    movelist_table_selected_keys(app->attack_table, &keys);
    char *text = strlist_join(&keys, " ");
    strlist_free(&keys);
    return text;
}

static const char *shown_workspace(App *app)
{
    TKC(app->tk, app->workspaces, "select");
    return tkc_result(app->tk);
}

/* the first row a move of the tree uses, other than skip, or -1 */
static int64_t used_row(App *app, int64_t skip)
{
    for (size_t r = 0; r < app->char_data->hit_data.n; r++) {
        if ((int64_t)r == skip) continue;
        AppRowUsers users = app_attack_row_users(app, (int64_t)r);
        bool used = users.n && users.v[0].entry;
        app_attack_row_users_free(&users);
        if (used) return (int64_t)r;
    }
    return -1;
}

/* ---- step 1: several rows selected ---- */

static void test_several_rows_selected(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL && app->ml_table != NULL);
    const char *view = movelist_table_view(app->attack_table);
    TKC(tk, view, "cget", "-selectmode");
    CHECK_STR_EQ(tkc_result(tk), "extended");
    TKC(tk, movelist_table_view(app->ml_table), "cget", "-selectmode");
    CHECK_STR_EQ(tkc_result(tk), "browse"); /* the Movelist workspace's table keeps one row */

    const int64_t rows[] = {3, 5, 7};
    select_rows(app, rows, 3, 5);
    char *text = selected_text(app);
    CHECK_STR_EQ(text, "3 5 7");
    free(text);
    CHECK_INT_EQ(movelist_table_selected_count(app->attack_table), 3);
    CHECK_STR_EQ(movelist_table_selected_key(app->attack_table), "5"); /* the row with the focus */

    /* the row clicked last (Tk's Ctrl+click moves the focus) is the selected row; the selection stays */
    TKC(tk, view, "selection", "add", "row9");
    TKC(tk, view, "focus", "row9");
    CHECK_STR_EQ(movelist_table_selected_key(app->attack_table), "9");
    CHECK_INT_EQ(movelist_table_selected_count(app->attack_table), 4);

    /* a single row chosen again is the selection alone */
    movelist_table_select_key(app->attack_table, "4", false);
    text = selected_text(app);
    CHECK_STR_EQ(text, "4");
    free(text);

    /* every row */
    movelist_table_select_all(app->attack_table);
    CHECK_INT_EQ(movelist_table_selected_count(app->attack_table), app->char_data->hit_data.n);
    CHECK_STR_EQ(movelist_table_selected_key(app->attack_table), "4"); /* the selected row keeps the focus */

    /* a table refresh keeps the selection */
    select_rows(app, rows, 3, 7);
    app_refresh_attack_table(app);
    text = selected_text(app);
    CHECK_STR_EQ(text, "3 5 7");
    free(text);
    CHECK_STR_EQ(movelist_table_selected_key(app->attack_table), "7");
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

/* Go to Move and Used by follow the selected row (the focus) of a selection of several. */
static void test_go_to_move_and_used_by_with_several_rows(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL);
    int64_t used = used_row(app, app->current_atck_no);
    REQUIRE(used >= 0);
    int64_t other = used == 0 ? 1 : 0;
    const int64_t rows[] = {other, used};
    select_rows(app, rows, 2, used);
    app_used_by_update(app);
    AppRowUsers users = app_attack_row_users(app, used);
    char want[64];
    snprintf(want, sizeof want, "Used by (%zu)", users.n);
    TKC(tk, app->used_by_table_btn, "cget", "-text");
    CHECK_STR_EQ(tkc_result(tk), want);
    TKC(tk, app->btn_goto_move, "invoke");
    CHECK_STR_EQ(shown_workspace(app), app->ws_move);
    const SgEntry *entry = NULL;
    const SgItem *item = NULL;
    CHECK(move_tree_view_selected(app->move_tree, &entry, &item));
    CHECK(users.n && entry == users.v[0].entry);
    CHECK(item != NULL && item->ref[0] == used);
    app_attack_row_users_free(&users);
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

/* A cell edit on a row of a selection of several keeps the selection. */
static void test_cell_edit_keeps_the_selection(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL);
    const int64_t rows[] = {2, 4, 6};
    REQUIRE(app->char_data->hit_data.v[4].damage < 255);
    select_rows(app, rows, 3, 2);
    char want[24];
    snprintf(want, sizeof want, "%lld", (long long)app->char_data->hit_data.v[4].damage + 1);
    CHECK(movelist_table_begin_edit(app->attack_table, "row4", "damage"));
    movelist_table_set_entry_text(app->attack_table, want);
    movelist_table_commit_edit(app->attack_table);
    CHECK_INT_EQ(app->char_data->hit_data.v[4].damage, strtoll(want, NULL, 10));
    char *text = selected_text(app);
    CHECK_STR_EQ(text, "2 4 6");
    free(text);
    CHECK_STR_EQ(movelist_table_selected_key(app->attack_table), "4"); /* the edited row has the focus */
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

/* ---- step 2: the batch write ---- */

static size_t col(const char *id)
{
    size_t c = app_attack_column_index(id);
    CHECK(c != SIZE_MAX);
    return c;
}

/* n rows other than the form's whose damage is between lo and hi, into out; how many were found */
static size_t rows_with_damage(App *app, int64_t lo, int64_t hi, int64_t *out, size_t n)
{
    size_t k = 0;
    for (size_t r = 0; r < app->char_data->hit_data.n && k < n; r++) {
        int64_t d = app->char_data->hit_data.v[r].damage;
        if ((int64_t)r != app->current_atck_no && d >= lo && d <= hi) out[k++] = (int64_t)r;
    }
    return k;
}

static const char *top_step(App *app)
{
    return app->undo_stack.n ? app_snapshot_name(app->undo_stack.v[app->undo_stack.n - 1]) : "";
}

static void test_batch_write_is_one_undo_step(void)
{
    OPEN(0x00);
    int64_t rows[3], before[3], after[3];
    REQUIRE(rows_with_damage(app, 10, 200, rows, 3) == 3);
    size_t damage = col("damage");
    AppAttackWrite w[4];
    for (size_t i = 0; i < 3; i++) {
        before[i] = app->char_data->hit_data.v[rows[i]].damage;
        after[i] = before[i] - before[i] / 10;
        w[i] = (AppAttackWrite){rows[i], damage, after[i], NULL};
    }
    /* the form's row too, in another field: the form shows the new value */
    int64_t form = app->current_atck_no;
    REQUIRE(form >= 0);
    int64_t stop = app->char_data->hit_data.v[form].hit_stop;
    int64_t new_stop = stop < 255 ? stop + 1 : stop - 1;
    w[3] = (AppAttackWrite){form, col("hit_stop"), new_stop, NULL};
    size_t depth = app->undo_stack.n;
    CHECK_INT_EQ(app_attack_rows_write(app, w, 4, "scale Damage on Hit by -10% on 3 rows", NULL), 4);
    for (size_t i = 0; i < 3; i++) CHECK_INT_EQ(app->char_data->hit_data.v[rows[i]].damage, after[i]);
    CHECK_INT_EQ(app->char_data->hit_data.v[form].hit_stop, new_stop);
    CHECK_INT_EQ(app->undo_stack.n, depth + 1);
    CHECK_STR_EQ(top_step(app), "scale Damage on Hit by -10% on 3 rows");
    CHECK(app->dirty_data);
    char text[32];
    snprintf(text, sizeof text, "%lld", (long long)new_stop);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_hit_stop), text);
    snprintf(text, sizeof text, "%lld", (long long)after[0]);
    char *cell = app_attack_value_text(app, rows[0], damage);
    CHECK_STR_EQ(cell, text);
    free(cell);

    app_undo(app);
    for (size_t i = 0; i < 3; i++) CHECK_INT_EQ(app->char_data->hit_data.v[rows[i]].damage, before[i]);
    CHECK_INT_EQ(app->char_data->hit_data.v[form].hit_stop, stop);
    CHECK(!app->dirty_data);
    app_redo(app);
    for (size_t i = 0; i < 3; i++) CHECK_INT_EQ(app->char_data->hit_data.v[rows[i]].damage, after[i]);
    CHECK_INT_EQ(app->char_data->hit_data.v[form].hit_stop, new_stop);
    app_test_shared_end();
}

static void test_batch_write_out_of_range_changes_nothing(void)
{
    OPEN(0x00);
    int64_t rows[3];
    REQUIRE(rows_with_damage(app, 0, 200, rows, 3) == 3);
    size_t damage = col("damage");
    int64_t before[3];
    for (size_t i = 0; i < 3; i++) before[i] = app->char_data->hit_data.v[rows[i]].damage;
    AppAttackWrite w[3] = {{rows[0], damage, 50, NULL}, {rows[1], damage, 300, NULL}, {rows[2], damage, -1, NULL}};
    size_t depth = app->undo_stack.n;
    StrBuf why;
    sb_init(&why);
    CHECK_INT_EQ(app_attack_rows_write(app, w, 3, "set", &why), -1);
    char want[160];
    snprintf(want, sizeof want, "Damage on Hit: 300 on row 0x%02llX and -1 on row 0x%02llX are outside 0 to 255; nothing "
             "was changed.", (long long)rows[1], (long long)rows[2]);
    CHECK_STR_EQ(why.s, want);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want);
    sb_free(&why);
    for (size_t i = 0; i < 3; i++) CHECK_INT_EQ(app->char_data->hit_data.v[rows[i]].damage, before[i]);
    CHECK_INT_EQ(app->undo_stack.n, depth);
    CHECK(!app->dirty_data);
    /* a text column, and a value equal to the row's own: no step */
    AppAttackWrite text = {rows[0], col("name"), 1, NULL};
    CHECK_INT_EQ(app_attack_rows_write(app, &text, 1, "set", NULL), -1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Name is not a number or a choice of the hit form; nothing was changed.");
    AppAttackWrite same = {rows[0], damage, before[0], NULL};
    CHECK_INT_EQ(app_attack_rows_write(app, &same, 1, "set", NULL), 0);
    CHECK_INT_EQ(app->undo_stack.n, depth);
    app_test_shared_end();
}

/* ---- step 3: Scale Column ---- */

/* the preview's rows: "values | tags" each */
static StrList preview_rows(App *app)
{
    Tkc *tk = app->tk;
    StrList out = {0};
    const AppBatchDialog *d = app->batch_dialog;
    if (!d) return out;
    TKC(tk, d->preview, "children", "");
    StrList kids = tkc_result_list(tk);
    for (size_t i = 0; i < kids.n; i++) {
        TKC(tk, d->preview, "item", kids.v[i], "-values");
        char *values = util_xstrdup(tkc_result(tk));
        TKC(tk, d->preview, "item", kids.v[i], "-tags");
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s | %s", values, tkc_result(tk));
        strlist_push(&out, sb.s);
        sb_free(&sb);
        free(values);
    }
    strlist_free(&kids);
    return out;
}

static bool apply_enabled(App *app)
{
    TKC(app->tk, app->batch_dialog->btn_apply, "instate", "disabled");
    return !strcmp(tkc_result(app->tk), "0");
}

static const char *message(App *app)
{
    return tkc_var_get(app->tk, app->batch_dialog->var_message);
}

/* Ryu's name of a row as the table shows it */
static char *name_of(App *app, int64_t row)
{
    return app_attack_value_text(app, row, app_attack_column_index("name"));
}

/* the preview line of a row: "{0x03} {name} old new | tag" as Tk lists it */
static char *preview_line(App *app, int64_t row, int64_t old, const char *now, const char *tag)
{
    char rt[16], olds[32];
    snprintf(rt, sizeof rt, "0x%02llX", (long long)row);
    snprintf(olds, sizeof olds, "%lld", (long long)old);
    char *name = name_of(app, row);
    const char *values[] = {rt, name, olds, now};
    char *list = tkc_list(values, 4);
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s | %s", list, tag);
    free(list);
    free(name);
    return sb_take(&sb);
}

/* half away from zero, in whole numbers: old * (100 + pct) / 100 */
static int64_t want_scaled(int64_t old, int64_t pct)
{
    int64_t num = old * (100 + pct);
    return num >= 0 ? (num + 50) / 100 : -((-num + 50) / 100);
}

static void test_scale_column_preview_and_apply(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL);
    int64_t rows[4];
    REQUIRE(rows_with_damage(app, 11, 200, rows, 3) == 3);
    int64_t zero = -1;
    for (size_t r = 0; r < app->char_data->hit_data.n && zero < 0; r++)
        if ((int64_t)r != app->current_atck_no && !app->char_data->hit_data.v[r].damage) zero = (int64_t)r;
    REQUIRE(zero >= 0);
    rows[3] = zero;
    select_rows(app, rows, 4, rows[0]);
    /* the column last clicked (a cell edit opened on Damage on Hit and cancelled) is preselected */
    char iid[24];
    snprintf(iid, sizeof iid, "row%lld", (long long)rows[0]);
    CHECK(movelist_table_begin_edit(app->attack_table, iid, "damage"));
    movelist_table_cancel_edit(app->attack_table);
    CHECK_INT_EQ(movelist_table_selected_count(app->attack_table), 4);
    TKC(tk, app->btn_attack_scale, "invoke");
    AppBatchDialog *d = app->batch_dialog;
    REQUIRE(d != NULL && !d->paste);
    CHECK_STR_EQ(tkc_var_get(tk, d->var_column), "Damage on Hit");
    CHECK_STR_EQ(tkc_var_get(tk, d->var_mode), "scale");
    CHECK(!apply_enabled(app)); /* no percent typed */
    CHECK(util_startswith(message(app), "Type a percent from -100 to +1000"));
    TKC(tk, d->cmb_column, "cget", "-values");
    StrList values = tkc_result_list(tk);
    CHECK(values.n == 24); /* the number columns only */
    bool has_guard = false;
    for (size_t i = 0; i < values.n; i++) has_guard |= !strcmp(values.v[i], "Guard");
    CHECK(!has_guard);
    strlist_free(&values);

    int64_t old[4], now[4];
    for (size_t i = 0; i < 4; i++) {
        old[i] = app->char_data->hit_data.v[rows[i]].damage;
        now[i] = want_scaled(old[i], -10);
    }
    tkc_var_set(tk, d->var_percent, "-10");
    StrList lines = preview_rows(app);
    CHECK_INT_EQ(lines.n, 4);
    for (size_t i = 0; i < lines.n && i < 4; i++) {
        char nows[32];
        snprintf(nows, sizeof nows, "%lld", (long long)now[i]);
        char *want = preview_line(app, rows[i], old[i], nows, i == 3 ? "same" : "");
        CHECK_STR_EQ(lines.v[i], want);
        free(want);
    }
    strlist_free(&lines);
    CHECK(apply_enabled(app));
    CHECK_STR_EQ(message(app), "3 of 4 rows change. 1 row at 0 stays 0.");

    /* out of range: the rows and the range are named, Apply is disabled. +1000% is eleven times: a column where a
     * selected row holds 24 or more (on Ryu's small damages, another column) */
    const char *wide = NULL;
    for (size_t c = 0; c < app_attack_column_count() && !wide; c++) {
        const AppAttackColumn *ac = app_attack_column(c);
        if (ac->kind != APP_ATTACK_NUMBER || ac->hi != 255) continue;
        for (size_t i = 0; i < 4 && !wide; i++)
            if (app_attack_value(app, rows[i], c) >= 24) wide = ac->heading;
    }
    size_t depth = app->undo_stack.n;
    if (wide) {
        tkc_var_set(tk, d->var_column, wide);
        tkc_var_set(tk, d->var_percent, "+1000");
        CHECK(!apply_enabled(app));
        CHECK(strstr(message(app), "would leave 0 to 255 (") != NULL);
        CHECK(strstr(message(app), "one row out of range refuses the whole batch.") != NULL);
        lines = preview_rows(app);
        size_t errors = 0;
        for (size_t i = 0; i < lines.n; i++) errors += util_endswith(lines.v[i], "| error");
        CHECK(errors >= 1);
        strlist_free(&lines);
        CHECK(!app_attack_batch_apply(app)); /* Apply refuses too */
        CHECK_INT_EQ(app->undo_stack.n, depth);
        CHECK(app->batch_dialog == d);
        tkc_var_set(tk, d->var_column, "Damage on Hit");
    } else {
        fprintf(stderr, "app_tables_batch: no selected row of 00 holds 24 or more (the +1000%% case not reached)\n");
    }
    tkc_var_set(tk, d->var_percent, "1001");
    CHECK(util_startswith(message(app), "Type a percent from -100 to +1000"));

    tkc_var_set(tk, d->var_percent, " -10 % ");
    TKC(tk, d->btn_apply, "invoke");
    CHECK(app->batch_dialog == NULL); /* closed */
    for (size_t i = 0; i < 4; i++) CHECK_INT_EQ(app->char_data->hit_data.v[rows[i]].damage, now[i]);
    CHECK_INT_EQ(app->undo_stack.n, depth + 1);
    CHECK_STR_EQ(top_step(app), "scale Damage on Hit by -10% on 3 rows");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status),
                 "Scaled Damage on Hit by -10% on 3 rows (1 row at 0 kept 0). Ctrl+Z to undo.");
    app_undo(app);
    for (size_t i = 0; i < 4; i++) CHECK_INT_EQ(app->char_data->hit_data.v[rows[i]].damage, old[i]);
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

/* halves go away from zero; Set to gives every row one value */
static void test_scale_rounding_and_set(void)
{
    OPEN(0x00);
    int64_t odd = -1;
    for (size_t r = 0; r < app->char_data->hit_data.n && odd < 0; r++)
        if (app->char_data->hit_data.v[r].damage % 2 == 1) odd = (int64_t)r;
    REQUIRE(odd >= 0);
    int64_t old = app->char_data->hit_data.v[odd].damage;
    select_rows(app, &odd, 1, odd);
    app_cmd_attack_scale(app);
    AppBatchDialog *d = app->batch_dialog;
    REQUIRE(d != NULL);
    tkc_var_set(tk, d->var_column, "Damage on Hit");
    tkc_var_set(tk, d->var_percent, "-50");
    StrList lines = preview_rows(app);
    char nows[32];
    snprintf(nows, sizeof nows, "%lld", (long long)(old + 1) / 2); /* 2.5 becomes 3 */
    char *want = preview_line(app, odd, old, nows, "");
    CHECK(lines.n == 1 && !strcmp(lines.v[0], want));
    free(want);
    strlist_free(&lines);
    app_attack_batch_close(app);
    CHECK(app->batch_dialog == NULL);

    int64_t rows[3];
    REQUIRE(rows_with_damage(app, 0, 255, rows, 3) == 3);
    select_rows(app, rows, 3, rows[1]);
    app_cmd_attack_scale(app);
    d = app->batch_dialog;
    REQUIRE(d != NULL);
    tkc_var_set(tk, d->var_column, "Hitstop");
    tkc_var_set(tk, d->var_mode, "set");
    TKC(tk, d->ent_percent, "instate", "disabled");
    CHECK_STR_EQ(tkc_result(tk), "1");
    tkc_var_set(tk, d->var_value, "300");
    CHECK(!apply_enabled(app));
    CHECK(strstr(message(app), "3 rows would leave 0 to 255") != NULL);
    tkc_var_set(tk, d->var_value, "4.5");
    CHECK(!apply_enabled(app));
    CHECK(util_startswith(message(app), "Type the whole number"));
    size_t changing = 0;
    for (size_t i = 0; i < 3; i++) changing += app->char_data->hit_data.v[rows[i]].hit_stop != 12;
    tkc_var_set(tk, d->var_value, "12");
    CHECK(app_attack_batch_apply(app) == (changing != 0));
    for (size_t i = 0; i < 3; i++) CHECK_INT_EQ(app->char_data->hit_data.v[rows[i]].hit_stop, 12);
    char step[64];
    snprintf(step, sizeof step, "set Hitstop to 12 on %zu row%s", changing, changing == 1 ? "" : "s");
    if (changing) CHECK_STR_EQ(top_step(app), step);
    app_attack_batch_close(app);
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

/* The commands say why they cannot act, and offer the way. */
static void test_batch_commands_that_cannot_act(void)
{
    OPEN(0x00);
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_cmd_attack_scale(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Scale Column works on the attack rows of the Tables workspace.");
    CHECK(app_cannot_offered(app));
    CHECK(app->batch_dialog == NULL);
    app_cannot_press(app);
    CHECK_STR_EQ(shown_workspace(app), app->ws_gauge);
    movelist_table_select_key(app->attack_table, NULL, false);
    CHECK_INT_EQ(movelist_table_selected_count(app->attack_table), 0);
    app_cmd_attack_scale(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status),
                 "Scale Column: select the attack rows first (Ctrl+click, Shift+click, Ctrl+A for every row).");
    CHECK(app->batch_dialog == NULL);
    app_cannot_press(app); /* "Select every row" */
    CHECK_INT_EQ(movelist_table_selected_count(app->attack_table), app->char_data->hit_data.n);
    CHECK(app->batch_dialog == NULL); /* the way selects; the command waits to be run again */
    app_cmd_attack_copy(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Copy Row Values copies one row: select only the row to copy.");
    CHECK(!util_startswith(tkc_var_get(tk, app->var_status), "Copied")); /* nothing copied */
    app_cannot_press(app);
    CHECK_INT_EQ(movelist_table_selected_count(app->attack_table), 1);
    app->batch_copied = false;
    app_cmd_attack_paste(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status),
                 "Paste Row Values: nothing is copied yet; Copy Row Values on a row first.");
    CHECK(app->batch_dialog == NULL);
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

/* ---- step 4: Copy and Paste Row Values ---- */

/* the field check of the paste window for a column id, or SIZE_MAX */
static size_t field_of(const AppBatchDialog *d, const char *id)
{
    size_t c = app_attack_column_index(id);
    for (size_t i = 0; i < d->n_fields; i++)
        if (d->field_cols[i] == c) return i;
    return SIZE_MAX;
}

/* "Damage on Hit 30 to 26, ..." for the number columns of row that differ from src */
static char *number_changes(App *app, int64_t row, int64_t src)
{
    StrBuf sb;
    sb_init(&sb);
    size_t k = 0;
    for (size_t c = 0; c < app_attack_column_count(); c++) {
        if (app_attack_column(c)->kind != APP_ATTACK_NUMBER) continue;
        int64_t a = app_attack_value(app, row, c), b = app_attack_value(app, src, c);
        if (a != b) sb_printf(&sb, "%s%s %lld to %lld", k++ ? ", " : "", app_attack_column(c)->heading, (long long)a,
                              (long long)b);
    }
    return sb_take(&sb);
}

static void test_copy_and_paste_row_values(void)
{
    OPEN(0x00);
    REQUIRE(app->attack_table != NULL);
    int64_t src = -1, targets[3];
    size_t n = app->char_data->hit_data.n;
    /* a source row and three others that differ from it in some number and in Guard for one */
    for (size_t r = 0; r < n && src < 0; r++)
        if (app->char_data->hit_data.v[r].damage > 0) src = (int64_t)r;
    REQUIRE(src >= 0);
    size_t k = 0;
    for (size_t r = 0; r < n && k < 3; r++) {
        if ((int64_t)r == src) continue;
        char *ch = number_changes(app, (int64_t)r, src);
        if (*ch) targets[k++] = (int64_t)r;
        free(ch);
    }
    REQUIRE(k == 3);
    select_rows(app, &src, 1, src);
    TKC(tk, app->btn_attack_copy, "invoke");
    CHECK(app->batch_copied);
    char want[2048];
    snprintf(want, sizeof want, "Copied the values of attack row 0x%02llX: Paste Row Values puts them on the selected rows.",
             (long long)src);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want);

    int64_t sel[4] = {targets[0], targets[1], targets[2], src};
    select_rows(app, sel, 4, targets[0]);
    char *comments[3];
    for (size_t i = 0; i < 3; i++) {
        const char *cm = app->char_data->hit_data.v[targets[i]].comment;
        comments[i] = util_xstrdup(cm ? cm : "");
    }
    char *expect[3];
    for (size_t i = 0; i < 3; i++) expect[i] = number_changes(app, targets[i], src);
    TKC(tk, app->btn_attack_paste, "invoke");
    AppBatchDialog *d = app->batch_dialog;
    REQUIRE(d != NULL && d->paste);
    CHECK_INT_EQ(d->n_fields, 29); /* the 24 numbers and the 5 choices */
    for (size_t i = 0; i < d->n_fields; i++) {
        bool number = app_attack_column(d->field_cols[i])->kind == APP_ATTACK_NUMBER;
        CHECK(tkc_var_get_bool(tk, d->field_vars[i]) == number);
    }
    StrList lines = preview_rows(app);
    CHECK_INT_EQ(lines.n, 4);
    /* the rows in row order: the source row reads "no change", greyed */
    int64_t order[4] = {targets[0], targets[1], targets[2], src};
    for (size_t a = 0; a < 4; a++)
        for (size_t b = a + 1; b < 4; b++)
            if (order[b] < order[a]) {
                int64_t t = order[a];
                order[a] = order[b];
                order[b] = t;
            }
    for (size_t i = 0; i < lines.n && i < 4; i++) {
        char rt[16];
        snprintf(rt, sizeof rt, "0x%02llX", (long long)order[i]);
        char *name = name_of(app, order[i]);
        const char *what = "no change";
        for (size_t t = 0; t < 3; t++)
            if (targets[t] == order[i]) what = expect[t];
        const char *values[] = {rt, name, what};
        char *list = tkc_list(values, 3);
        snprintf(want, sizeof want, "%s | %s", list, order[i] == src ? "same" : "");
        CHECK_STR_EQ(lines.v[i], want);
        free(list);
        free(name);
    }
    strlist_free(&lines);
    CHECK(apply_enabled(app));
    CHECK(util_startswith(message(app), "3 of 4 rows change ("));

    /* no field ticked: nothing to paste */
    for (size_t i = 0; i < d->n_fields; i++) tkc_var_set_int(tk, d->field_vars[i], 0);
    CHECK(!apply_enabled(app));
    CHECK_STR_EQ(message(app), "Tick the fields to paste.");
    for (size_t i = 0; i < d->n_fields; i++)
        tkc_var_set_int(tk, d->field_vars[i], app_attack_column(d->field_cols[i])->kind == APP_ATTACK_NUMBER);
    size_t guard = field_of(d, "guard");
    REQUIRE(guard != SIZE_MAX);
    int64_t src_guard = app_attack_value(app, src, app_attack_column_index("guard"));
    tkc_var_set_int(tk, d->field_vars[guard], 1); /* a choice ticked: it is pasted too */

    size_t depth = app->undo_stack.n;
    TKC(tk, d->btn_apply, "invoke");
    CHECK(app->batch_dialog == NULL);
    CHECK_INT_EQ(app->undo_stack.n, depth + 1);
    snprintf(want, sizeof want, "paste row 0x%02llX onto 3 rows", (long long)src);
    CHECK_STR_EQ(top_step(app), want);
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Pasted the values of row 0x"));
    for (size_t i = 0; i < 3; i++) {
        char *left = number_changes(app, targets[i], src);
        CHECK_STR_EQ(left, ""); /* every number is the source's */
        free(left);
        CHECK_INT_EQ(app_attack_value(app, targets[i], app_attack_column_index("guard")), src_guard);
        const char *cm = app->char_data->hit_data.v[targets[i]].comment;
        CHECK_STR_EQ(cm ? cm : "", comments[i]); /* the name and note are never copied */
    }
    app_undo(app);
    for (size_t i = 0; i < 3; i++) {
        char *back = number_changes(app, targets[i], src);
        CHECK_STR_EQ(back, expect[i]);
        free(back);
    }
    for (size_t i = 0; i < 3; i++) {
        free(comments[i]);
        free(expect[i]);
    }
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

/* A copy belongs to its character: a paste after a switch is refused with the reason. Loads Chun-Li: last. */
static void test_paste_after_a_character_switch(void)
{
    OPEN(0x00);
    int64_t row = 2;
    select_rows(app, &row, 1, row);
    app_cmd_attack_copy(app);
    REQUIRE(app->batch_copied);
    REQUIRE(app_test_load_char(app, 0x01));
    TKC(tk, app->workspaces, "select", app->ws_gauge);
    select_rows(app, &row, 1, row);
    app_cmd_attack_paste(app);
    CHECK(app->batch_dialog == NULL);
    const ConstChar *ryu = constants_char_by_id(0x00), *chun = constants_char_by_id(0x01);
    REQUIRE(ryu && chun);
    char want[256];
    snprintf(want, sizeof want, "Paste Row Values: the copied values are %s's (row 0x02) and %s is loaded; copy a row of "
             "%s first.", ryu->name, chun->name, chun->name);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want);
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

/* ---- step 5: what the modder is shown afterwards ---- */

static char *shown_cell(App *app, int64_t r, const char *col)
{
    char iid[24];
    snprintf(iid, sizeof iid, "row%lld", (long long)r);
    TKC(app->tk, movelist_table_view(app->attack_table), "set", iid, col);
    return util_xstrdup(tkc_result(app->tk));
}

/* After a batch: the changed rows carry the table's changed tag and mark, the Changes list has one line per changed
 * field as for a cell edit, and Used by still answers for the rows. */
static void test_after_a_batch_tag_changes_and_used_by(void)
{
    OPEN(0x00);
    int64_t rows[3];
    REQUIRE(rows_with_damage(app, 11, 200, rows, 3) == 3);
    char *used[3];
    size_t users[3];
    int64_t old[3];
    for (size_t i = 0; i < 3; i++) {
        used[i] = shown_cell(app, rows[i], "used_by");
        AppRowUsers u = app_attack_row_users(app, rows[i]);
        users[i] = u.n;
        app_attack_row_users_free(&u);
        old[i] = app->char_data->hit_data.v[rows[i]].damage;
    }
    select_rows(app, rows, 3, rows[0]);
    app_cmd_attack_scale(app);
    REQUIRE(app->batch_dialog != NULL);
    tkc_var_set(tk, app->batch_dialog->var_column, "Damage on Hit");
    tkc_var_set(tk, app->batch_dialog->var_percent, "-10");
    REQUIRE(app_attack_batch_apply(app));
    char iid[24], want[64];
    for (size_t i = 0; i < 3; i++) {
        snprintf(iid, sizeof iid, "row%lld", (long long)rows[i]);
        TKC(tk, movelist_table_view(app->attack_table), "item", iid, "-tags");
        CHECK_STR_EQ(tkc_result(tk), "changed");
        char *cell = shown_cell(app, rows[i], "damage");
        snprintf(want, sizeof want, ML_MARK "%lld", (long long)want_scaled(old[i], -10));
        CHECK_STR_EQ(cell, want);
        free(cell);
        cell = shown_cell(app, rows[i], "used_by");
        CHECK_STR_EQ(cell, used[i]);
        free(cell);
        AppRowUsers u = app_attack_row_users(app, rows[i]);
        CHECK_INT_EQ(u.n, users[i]);
        app_attack_row_users_free(&u);
    }
    /* the selection and its Used by button stay */
    CHECK_INT_EQ(movelist_table_selected_count(app->attack_table), 3);
    const AppChangeVec *changes = app_changes(app);
    REQUIRE(changes != NULL);
    size_t hit_lines = 0;
    for (size_t k = 0; k < changes->n; k++) {
        const AppChange *ch = &changes->v[k];
        if (ch->kind != APP_CH_HIT_ROW) continue;
        hit_lines++;
        size_t i = 0;
        while (i < 3 && rows[i] != ch->atck_no) i++;
        CHECK(i < 3);
        if (i == 3) continue;
        CHECK_STR_EQ(ch->field, "Damage on Hit");
        snprintf(want, sizeof want, "%lld", (long long)old[i]);
        CHECK_STR_EQ(ch->old_text ? ch->old_text : "", want);
        snprintf(want, sizeof want, "%lld", (long long)want_scaled(old[i], -10));
        CHECK_STR_EQ(ch->new_text ? ch->new_text : "", want);
    }
    CHECK_INT_EQ(hit_lines, 3);
    for (size_t i = 0; i < 3; i++) free(used[i]);
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

/* ---- step 6: the table's keys ---- */

static void test_table_keys(void)
{
    OPEN(0x00);
    const char *view = movelist_table_view(app->attack_table);
    int64_t row = 3;
    select_rows(app, &row, 1, row);
    CHECK(app_press_key(app, "<Control-a>", view, 0));
    CHECK_INT_EQ(movelist_table_selected_count(app->attack_table), app->char_data->hit_data.n);
    select_rows(app, &row, 1, row);
    CHECK(app_press_key(app, "<Control-c>", view, 0));
    CHECK(app->batch_copied && app->batch_copy_row == 3);
    int64_t rows[2] = {4, 5};
    select_rows(app, rows, 2, 4);
    CHECK(app_press_key(app, "<Control-v>", view, 0));
    CHECK(app->batch_dialog != NULL && app->batch_dialog->paste);
    app_attack_batch_close(app);
    CHECK(app->batch_dialog == NULL);
    CHECK(!app_press_key(app, "<Control-c>", app->canvas, 0)); /* the table's keys act in the table only */
    TKC(tk, app->workspaces, "select", app->ws_move);
    app_test_shared_end();
}

void suite_app_tables_batch(void)
{
    test_table_keys();
    test_after_a_batch_tag_changes_and_used_by();
    test_copy_and_paste_row_values();
    test_batch_commands_that_cannot_act();
    test_scale_column_preview_and_apply();
    test_scale_rounding_and_set();
    test_batch_write_is_one_undo_step();
    test_batch_write_out_of_range_changes_nothing();
    test_several_rows_selected();
    test_go_to_move_and_used_by_with_several_rows();
    test_cell_edit_keeps_the_selection();
    test_paste_after_a_character_switch(); /* loads Chun-Li: last */
    app_test_shared_close();
}
