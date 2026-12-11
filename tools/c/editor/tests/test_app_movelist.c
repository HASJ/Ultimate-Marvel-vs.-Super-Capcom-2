/* The Movelist workspace: the table of the movelist page, the override panel and the Traits box (app_movelist.c). */
#include "app_test.h"
#include "override_edit.h"
#include "state_groups.h"

void suite_app_movelist(void);

/* one editor for the whole suite (app_test.h): a test that leaves the data edited is put back by app_test_shared_end */
#define OPEN(id)                          \
    App *app = app_test_shared_get(id);   \
    CHECK(app != NULL);                   \
    if (!app) return;                     \
    Tkc *tk = app->tk

#define REQUIRE(cond)                \
    do {                             \
        bool ok_ = (cond);           \
        CHECK(ok_);                  \
        if (!ok_) {                  \
            app_test_shared_end();   \
            return;                  \
        }                            \
    } while (0)

static char *em_key(const EdMove *m)
{
    SgEditorMove sm;
    editor_data_sg_move(m, &sm);
    char *k = state_groups_editor_key(&sm);
    state_groups_editor_move_free(&sm);
    return k;
}

static const char *ovar(const App *app, const StrMap *m, const char *name)
{
    (void)app;
    SmapVal v;
    return smap_get(m, name, &v) ? v.p : "";
}

static const char *state_of(Tkc *tk, const App *app, const char *field)
{
    TKC(tk, ovar(app, &app->ov_widgets, field), "cget", "-state");
    return tkc_result(tk);
}

/* pick_move of test_editor.py: the first editor move with these fields (NULL: any) */
static const EdMove *find_move(const App *app, const char *category, const char *move_id, const char *catalog_key,
                               const char *vkey)
{
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        const EdMove *m = &app->editor_moves.v[i];
        if (category && strcmp(m->category, category)) continue;
        if (move_id && strcmp(m->move_id, move_id)) continue;
        if (catalog_key && strcmp(m->catalog_key, catalog_key)) continue;
        if (vkey && strcmp(m->vkey, vkey)) continue;
        return m;
    }
    return NULL;
}

static const EdMove *pick(App *app, const char *category, const char *move_id, const char *catalog_key,
                          const char *vkey)
{
    const EdMove *m = find_move(app, category, move_id, catalog_key, vkey);
    CHECK(m != NULL);
    if (m) app_pick_editor_move(app, m);
    return app->current_editor_move;
}

static const PyJson *ov_move(const App *app, const char *key)
{
    const PyJson *moves = pyjson_obj_get(app->overrides, "moves");
    return moves ? pyjson_obj_get(moves, key) : NULL;
}

/* the rows of the table in display order (the sections' children); the rows are the table's */
static size_t table_rows(Tkc *tk, MovelistTable *t, const MlRow **out, size_t cap)
{
    const char *view = movelist_table_view(t);
    TKC(tk, view, "children", "");
    StrList secs = tkc_result_list(tk);
    size_t n = 0;
    for (size_t i = 0; i < secs.n; i++) {
        const MlRow *r = movelist_table_row(t, secs.v[i]);
        if (r) {
            if (n < cap) out[n] = r;
            n++;
            continue;
        }
        TKC(tk, view, "children", secs.v[i]);
        StrList kids = tkc_result_list(tk);
        for (size_t j = 0; j < kids.n; j++) {
            r = movelist_table_row(t, kids.v[j]);
            if (!r) continue;
            if (n < cap) out[n] = r;
            n++;
        }
        strlist_free(&kids);
    }
    strlist_free(&secs);
    return n;
}

#define MAX_ROWS 512

/* _editable_row(field) of test_polish14.py: a copy of the key */
static char *editable_row(Tkc *tk, App *app, int col, bool want)
{
    const MlRow *rows[MAX_ROWS];
    size_t n = table_rows(tk, app->ml_table, rows, MAX_ROWS);
    for (size_t i = 0; i < n && i < MAX_ROWS; i++)
        if (rows[i]->editable[col] == want) return util_xstrdup(rows[i]->key);
    return NULL;
}

static const MlRow *row_of(App *app, const char *key)
{
    const char *iid = movelist_table_row_iid(app->ml_table, key);
    return iid ? movelist_table_row(app->ml_table, iid) : NULL;
}

static const char *cell(App *app, const char *key, int col)
{
    const MlRow *r = row_of(app, key);
    return r && r->values[col] ? r->values[col] : "";
}

/* a key binding's C command run as Tk would (the window is withdrawn, so no key event reaches it) */
static void run_binding(Tkc *tk, const char *widget, const char *seq)
{
    TKC(tk, "bind", widget, seq);
    StrList words = tkc_result_list(tk);
    CHECK(words.n > 0);
    if (words.n) TKC(tk, "catch", words.v[0]);
    strlist_free(&words);
}

/* MoveEditorVerificationTests, tools/move_editor/test_editor.py: the in-memory part (the Save part: test_app_save) */
static void test_32_movelist_page_panel_edits_undo_and_save(void)
{
    OPEN(0x00);
    CHECK(!app_overrides_dirty(app));
    REQUIRE(pick(app, "Normals", "norm_5lp", NULL, NULL));
    CHECK_STR_EQ(state_of(tk, app, "name"), "disabled"); /* a normal's name is fixed */
    CHECK_STR_EQ(state_of(tk, app, "properties"), "normal");

    REQUIRE(pick(app, "Specials", NULL, "sp_hadou", "LP"));
    CHECK_STR_EQ(state_of(tk, app, "name"), "normal");
    CHECK_STR_EQ(tkc_var_get(tk, ovar(app, &app->ov_vars, "name")), "Hadouken");
    size_t undo_before = app->undo_stack.n;
    tkc_var_set(tk, ovar(app, &app->ov_vars, "name"), "Fireball");
    app_override_field_edited(app, "name");
    CHECK(app_overrides_dirty(app));
    CHECK_INT_EQ(app->undo_stack.n, undo_before + 1);
    const PyJson *had = ov_move(app, "sp_hadou");
    const PyJson *name = had ? pyjson_obj_get(had, "name") : NULL;
    CHECK_STR_EQ(name ? pyjson_get_str(name) : "", "Fireball");
    CHECK(strstr(tkc_var_get(tk, app->var_move), "Fireball (LP)") != NULL); /* shown at once, selection kept */
    app_override_field_edited(app, "name"); /* unchanged: no second undo step */
    CHECK_INT_EQ(app->undo_stack.n, undo_before + 1);

    tkc_var_set(tk, ovar(app, &app->ov_flags, "skip"), "1");
    app_override_flag_edited(app, "skip");
    had = ov_move(app, "sp_hadou");
    const PyJson *skip = had ? pyjson_obj_get(had, "skip") : NULL;
    CHECK(skip && pyjson_get_bool(skip));
    TKC(tk, app->txt_traits, "delete", "1.0", "end");
    TKC(tk, app->txt_traits, "insert", "1.0", "Fast\nLow health");
    app_override_traits_edited(app);
    StrList traits = override_edit_get_traits(app->overrides);
    CHECK_INT_EQ(traits.n, 2);
    if (traits.n == 2) {
        CHECK_STR_EQ(traits.v[0], "Fast");
        CHECK_STR_EQ(traits.v[1], "Low health");
    }
    strlist_free(&traits);

    app_undo(app);
    const PyJson *t1 = pyjson_obj_get(app->overrides, "traits"), *t2 = pyjson_obj_get(app->overrides_saved, "traits");
    CHECK((!t1 && !t2) || (t1 && t2 && pyjson_equal(t1, t2)));
    app_undo(app);
    had = ov_move(app, "sp_hadou");
    CHECK(!had || !pyjson_obj_get(had, "skip"));
    app_undo(app);
    CHECK(!app_overrides_dirty(app));
    CHECK_STR_EQ(tkc_var_get(tk, ovar(app, &app->ov_vars, "name")), "Hadouken");
    app_redo(app);
    had = ov_move(app, "sp_hadou");
    name = had ? pyjson_obj_get(had, "name") : NULL;
    CHECK_STR_EQ(name ? pyjson_get_str(name) : "", "Fireball");
    CHECK(app_overrides_dirty(app));
    app_test_shared_end();
}

typedef struct {
    StrList titles;
} Asked;

static TkcMsgResult record_no(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *msg)
{
    Asked *a = ctx;
    strlist_push(&a->titles, title);
    return app_test_answer_no(NULL, kind, parent, title, msg);
}

/* MoveEditorVerificationTests, tools/move_editor/test_editor.py */
static void test_33_unsaved_override_edits_count_as_unsaved(void)
{
    OPEN(0x00);
    PyJson *traits = pyjson_new_array();
    pyjson_arr_append(traits, pyjson_new_cstr("Changed in memory"));
    pyjson_obj_set(app->overrides, "traits", traits);
    Asked asked = {0};
    tkc_set_msg_hook(tk, record_no, &asked);
    app_load_char(app, 0x01, true);
    tkc_set_msg_hook(tk, app_test_answer_no, NULL);
    CHECK_INT_EQ(asked.titles.n, 1);
    if (asked.titles.n) CHECK_STR_EQ(asked.titles.v[0], "Unsaved Changes");
    CHECK_INT_EQ(app->char_id, 0x00); /* declined: still on the first character */
    CHECK(app_overrides_dirty(app));
    strlist_free(&asked.titles);
    pyjson_free(app->overrides);
    app->overrides = pyjson_copy(app->overrides_saved);
    app_test_shared_end();
}

/* Polish14Tests, tools/move_editor/test_polish14.py */
static void test_the_table_lists_every_row_of_the_page(void)
{
    OPEN(0x00);
    REQUIRE(app->ml_table != NULL);
    const MlRow *rows[MAX_ROWS];
    size_t n = table_rows(tk, app->ml_table, rows, MAX_ROWS);
    CHECK_INT_EQ(n, app->editor_moves.n);
    for (size_t i = 0; i < n && i < MAX_ROWS && i < app->editor_moves.n; i++) {
        char *k = em_key(&app->editor_moves.v[i]);
        CHECK_STR_EQ(rows[i]->key, k);
        CHECK(rows[i]->ref == &app->editor_moves.v[i]);
        free(k);
    }
    REQUIRE(n > 0);
    for (size_t c = 0; c < 6; c++) CHECK(rows[0]->values[c] != NULL);
    const char *c4 = rows[0]->values[4];
    size_t slashes = 0;
    for (const char *p = c4; p && *p; p++) slashes += *p == '/';
    CHECK_INT_EQ(slashes, 2);
    app_test_shared_end();
}

/* Polish14Tests, tools/move_editor/test_polish14.py */
static void test_picking_a_table_row_selects_the_move_and_the_selection_follows(void)
{
    OPEN(0x00);
    MovelistTable *tbl = app->ml_table;
    char *target = editable_row(tk, app, 0, true);
    REQUIRE(target != NULL);
    movelist_table_pick(tbl, target);
    tkc_update(tk);
    char *cur = app->current_editor_move ? em_key(app->current_editor_move) : NULL;
    CHECK_STR_EQ(cur ? cur : "", target);
    free(cur);
    const char *sel = movelist_table_selected_key(tbl);
    CHECK_STR_EQ(sel ? sel : "", target);
    const MlRow *rows[MAX_ROWS];
    size_t n = table_rows(tk, tbl, rows, MAX_ROWS), others = 0;
    const MlRow *other = NULL;
    for (size_t i = 0; i < n && i < MAX_ROWS && !other; i++)
        if (strcmp(rows[i]->key, target) && others++ == 5) other = rows[i];
    if (!other) free(target);
    REQUIRE(other != NULL);
    char *other_key = util_xstrdup(other->key);
    app_pick_editor_move(app, other->ref); /* the Move workspace picks: the table follows */
    tkc_update(tk);
    sel = movelist_table_selected_key(tbl);
    CHECK_STR_EQ(sel ? sel : "", other_key);
    free(other_key);
    free(target);
    app_test_shared_end();
}

/* Polish14Tests, tools/move_editor/test_polish14.py */
static void test_editing_a_cell_goes_through_the_override_and_undo_path(void)
{
    OPEN(0x00);
    MovelistTable *tbl = app->ml_table;
    char *key = editable_row(tk, app, 0, true);
    REQUIRE(key != NULL);
    char *old = util_xstrdup(cell(app, key, 0));
    size_t depth = app->undo_stack.n;
    CHECK(movelist_table_begin_edit(tbl, movelist_table_row_iid(tbl, key), "name"));
    CHECK_STR_EQ(movelist_table_entry_text(tbl), old);
    movelist_table_set_entry_text(tbl, "Edited name");
    movelist_table_commit_edit(tbl);
    tkc_update(tk);
    CHECK(!movelist_table_editing(tbl, NULL, NULL));
    CHECK_INT_EQ(app->undo_stack.n, depth + 1);
    CHECK_STR_EQ(cell(app, key, 0), "Edited name");
    char *cur = app->current_editor_move ? em_key(app->current_editor_move) : NULL;
    CHECK_STR_EQ(cur ? cur : "", key); /* the edit selected the move */
    free(cur);
    CHECK_STR_EQ(tkc_var_get(tk, ovar(app, &app->ov_vars, "name")), "Edited name");
    app_undo(app);
    tkc_update(tk);
    CHECK_STR_EQ(cell(app, key, 0), old);
    app_redo(app);
    CHECK_STR_EQ(cell(app, key, 0), "Edited name");
    app_undo(app);
    free(old);
    free(key);
    app_test_shared_end();
}

/* Polish14Tests, tools/move_editor/test_polish14.py */
static void test_esc_cancels_and_an_unchanged_cell_makes_no_undo_step(void)
{
    OPEN(0x00);
    MovelistTable *tbl = app->ml_table;
    char *key = editable_row(tk, app, 1, true);
    REQUIRE(key != NULL);
    char *before = util_xstrdup(cell(app, key, 1));
    const char *iid = movelist_table_row_iid(tbl, key);
    size_t depth = app->undo_stack.n;
    CHECK(movelist_table_begin_edit(tbl, iid, "properties"));
    movelist_table_set_entry_text(tbl, "Never applied");
    const char *ed = movelist_table_editor(tbl);
    if (ed) {
        TKC(tk, "bind", ed, "<Escape>");
        CHECK(*tkc_result(tk));
    }
    movelist_table_cancel_edit(tbl);
    CHECK_INT_EQ(app->undo_stack.n, depth);
    CHECK_STR_EQ(cell(app, key, 1), before);
    iid = movelist_table_row_iid(tbl, key);
    CHECK(movelist_table_begin_edit(tbl, iid, "properties"));
    movelist_table_commit_edit(tbl); /* nothing typed */
    CHECK_INT_EQ(app->undo_stack.n, depth);
    const char *seqs[3] = {"<Return>", "<FocusOut>", "<Tab>"};
    for (size_t i = 0; i < 3; i++) {
        iid = movelist_table_row_iid(tbl, key);
        movelist_table_begin_edit(tbl, iid, "properties");
        ed = movelist_table_editor(tbl);
        CHECK(ed != NULL);
        if (ed) {
            TKC(tk, "bind", ed, seqs[i]);
            CHECK(*tkc_result(tk));
        }
        movelist_table_cancel_edit(tbl);
    }
    /* the table remembers the last column it edited (Enter reopens there): back to the first, as it opens */
    char *name_row = editable_row(tk, app, 0, true);
    CHECK(name_row != NULL);
    if (name_row) {
        CHECK(movelist_table_begin_edit(tbl, movelist_table_row_iid(tbl, name_row), "name"));
        movelist_table_cancel_edit(tbl);
    }
    free(name_row);
    free(before);
    free(key);
    app_test_shared_end();
}

/* Polish14Tests, tools/move_editor/test_polish14.py */
static void test_enter_on_a_row_opens_the_editor_and_a_cell_without_a_place_is_refused(void)
{
    OPEN(0x00);
    MovelistTable *tbl = app->ml_table;
    char *key = editable_row(tk, app, 0, true);
    REQUIRE(key != NULL);
    const char *view = movelist_table_view(tbl);
    TKC(tk, view, "selection", "set", movelist_table_row_iid(tbl, key));
    run_binding(tk, view, "<Return>");
    const char *iid = NULL, *col = NULL;
    CHECK(movelist_table_editing(tbl, &iid, &col));
    CHECK_STR_EQ(iid ? iid : "", movelist_table_row_iid(tbl, key));
    CHECK_STR_EQ(col ? col : "", "name");
    movelist_table_cancel_edit(tbl);
    char *blocked = editable_row(tk, app, 0, false);
    if (blocked) {
        CHECK(!movelist_table_begin_edit(tbl, movelist_table_row_iid(tbl, blocked), "name"));
        CHECK(!movelist_table_editing(tbl, NULL, NULL));
        CHECK(strstr(tkc_var_get(tk, app->var_status), "no place") != NULL);
    }
    CHECK(!movelist_table_begin_edit(tbl, movelist_table_row_iid(tbl, key), "c"));
    free(blocked);
    free(key);
    app_test_shared_end();
}

static int64_t grid_column(Tkc *tk, const char *w)
{
    TKC(tk, "grid", "info", w);
    StrList info = tkc_result_list(tk);
    int64_t col = -1;
    for (size_t i = 0; i + 1 < info.n; i += 2)
        if (!strcmp(info.v[i], "-column")) util_py_int(info.v[i + 1], 10, &col);
    strlist_free(&info);
    return col;
}

static char *parent_of(Tkc *tk, const char *w)
{
    TKC(tk, "winfo", "parent", w);
    return util_xstrdup(tkc_result(tk));
}

/* Polish14Tests, tools/move_editor/test_polish14.py */
static void test_traits_stay_on_the_left_of_the_table(void)
{
    OPEN(0x00);
    TKC(tk, app->workspaces, "select");
    char *tab_before = util_xstrdup(tkc_result(tk));
    TKC(tk, app->workspaces, "select", app->ws_movelist);
    TKC(tk, "update", "idletasks");
    char *f_tr = parent_of(tk, app->txt_traits);
    CHECK_INT_EQ(grid_column(tk, f_tr), 0);
    char *f_tbl = parent_of(tk, movelist_table_path(app->ml_table));
    char *right = parent_of(tk, f_tbl);
    CHECK_INT_EQ(grid_column(tk, right), 1);
    free(right);
    free(f_tbl);
    free(f_tr);
    TKC(tk, app->workspaces, "select", tab_before); /* the selected tab is a ui state the next test starts from */
    free(tab_before);
    app_test_shared_end();
}

/* LayoutShellTests, tools/move_editor/test_layout_shell.py (the real Traits box) */
static void test_ctrl_z_in_the_traits_box_does_not_run_the_editors_undo(void)
{
    OPEN(0x00);
    (void)tk;
    REQUIRE(app->txt_traits != NULL);
    app_push_undo(app, "test edit");
    size_t depth = app->undo_stack.n;
    CHECK(!app_press_key(app, "Control-z", app->txt_traits, 0));
    CHECK_INT_EQ(app->undo_stack.n, depth);
    CHECK(app_press_key(app, "Control-z", NULL, 0));
    CHECK_INT_EQ(app->undo_stack.n, depth - 1);
    CHECK(!app_press_key(app, "Control-y", app->txt_traits, 0));
    CHECK_INT_EQ(app->undo_stack.n, depth - 1);
    app_test_shared_end();
}

static void test_refresh_movelist_table_empty_char_data(void)
{
    OPEN(0x00);
    CharSourceData *cd = app->char_data;
    const EdMove *cur = app->current_editor_move;
    app->char_data = NULL;
    app->current_editor_move = NULL;
    app_refresh_movelist_table(app);
    const MlRow *rows[4];
    CHECK_INT_EQ(table_rows(tk, app->ml_table, rows, 4), 0);
    CHECK(movelist_table_selected_key(app->ml_table) == NULL);
    app->char_data = cd;
    app->current_editor_move = cur;
    app_refresh_movelist_table(app);
    CHECK_INT_EQ(table_rows(tk, app->ml_table, rows, 4), app->editor_moves.n);
    app_test_shared_end();
}

static void test_on_ml_blocked_status_messages(void)
{
    OPEN(0x00);
    MovelistTable *tbl = app->ml_table;
    const EdMove *em = find_move(app, "Normals", "norm_5lp", NULL, NULL);
    REQUIRE(em != NULL);
    char *key = em_key(em);
    const char *iid = movelist_table_row_iid(tbl, key);
    CHECK(!movelist_table_begin_edit(tbl, iid, "c"));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status),
                 "[C] and [M] are results, not fields: Measure & Update Movelist refreshes [M].");
    CHECK(!movelist_table_begin_edit(tbl, iid, "m"));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status),
                 "[C] and [M] are results, not fields: Measure & Update Movelist refreshes [M].");
    /* the name of a normal has no place: the library's note says why */
    OeMove om = {em->label, em->input, em->move_id, em->catalog_key, em->vkey, em->assist != NULL,
                 em->row ? em->row->recipe : NULL};
    OeFieldState st[OVERRIDE_EDIT_N_FIELDS];
    override_edit_describe(&om, app->overrides, st);
    CHECK(!st[0].enabled);
    StrBuf want;
    sb_init(&want);
    sb_printf(&want, "%s: name has no place for this kind of move", cell(app, key, 0));
    if (st[0].note && *st[0].note) sb_printf(&want, " (%s).", st[0].note);
    else sb_puts(&want, ".");
    override_edit_field_states_free(st);
    CHECK(!movelist_table_begin_edit(tbl, iid, "name"));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want.s);
    sb_free(&want);
    /* a refused field with no note ends with "." */
    bool found = false;
    for (size_t i = 0; i < app->editor_moves.n && !found; i++) {
        const EdMove *m = &app->editor_moves.v[i];
        OeMove o = {m->label, m->input, m->move_id, m->catalog_key, m->vkey, m->assist != NULL,
                    m->row ? m->row->recipe : NULL};
        override_edit_describe(&o, app->overrides, st);
        static const char *const cols[4] = {"name", "properties", "input", "setup"};
        static const int idx[4] = {0, 1, 2, 4};
        for (int c = 0; c < 4 && !found; c++) {
            if (st[idx[c]].enabled || (st[idx[c]].note && *st[idx[c]].note)) continue;
            CHECK_STR_EQ(override_edit_fields[idx[c]], cols[c]);
            char *k = em_key(m);
            StrBuf w;
            sb_init(&w);
            sb_printf(&w, "%s: %s has no place for this kind of move.", cell(app, k, 0), cols[c]);
            CHECK(!movelist_table_begin_edit(tbl, movelist_table_row_iid(tbl, k), cols[c]));
            CHECK_STR_EQ(tkc_var_get(tk, app->var_status), w.s);
            sb_free(&w);
            free(k);
            found = true;
        }
        override_edit_field_states_free(st);
    }
    if (!found) fprintf(stderr, "app_movelist: no refused field without a note on 00 (the \".\" case not reached)\n");
    free(key);
    app_test_shared_end();
}

static bool in_moves(const App *app, const void *p)
{
    const EdMove *m = p;
    return app->editor_moves.n && m >= app->editor_moves.v && m < app->editor_moves.v + app->editor_moves.n;
}

static bool in_catalog(const App *app, const void *p)
{
    for (size_t i = 0; i < app->char_catalog->moves.n; i++)
        if (app->char_catalog->moves.v[i] == p) return true;
    return false;
}

/* the name of the catalogue move with this key; NULL */
static const char *cat_name(const App *app, const char *key)
{
    for (size_t i = 0; app->char_catalog && i < app->char_catalog->moves.n; i++)
        if (!strcmp(app->char_catalog->moves.v[i]->key, key)) return app->char_catalog->moves.v[i]->name;
    return NULL;
}

static void test_apply_overrides_keeps_selection_and_reindexes_tree_maps(void)
{
    OPEN(0x00);
    REQUIRE(pick(app, "Specials", NULL, "sp_hadou", "LP"));
    const EdMove *before = app->current_editor_move;
    char *cat = util_xstrdup(before->category), *mid = util_xstrdup(before->move_id), *in = util_xstrdup(before->input);
    char *ckey = util_xstrdup(before->catalog_key);
    REQUIRE(strstr(before->label, "Fireball") == NULL);
    REQUIRE(cat_name(app, ckey) && strcmp(cat_name(app, ckey), "Fireball"));
    tkc_var_set(tk, ovar(app, &app->ov_vars, "name"), "Fireball");
    app_override_field_edited(app, "name");
    /* the rename reached the rebuilt page: the new catalogue and the new move list carry the new name */
    CHECK_STR_EQ(cat_name(app, ckey), "Fireball");
    const EdMove *now = app->current_editor_move;
    CHECK(now != NULL);
    if (now) CHECK(strstr(now->label, "Fireball") != NULL);
    if (now) {
        CHECK(in_moves(app, now));
        CHECK_STR_EQ(now->category, cat);
        CHECK_STR_EQ(now->move_id, mid);
        CHECK_STR_EQ(now->input, in);
    }
    CHECK(app->current_move == NULL || in_catalog(app, app->current_move));
    CHECK_INT_EQ(smap_len(&app->em_by_key), app->editor_moves.n);
    size_t it = 0, bad = 0;
    const char *k;
    SmapVal v;
    while (smap_next(&app->em_by_key, &it, &k, &v)) bad += !in_moves(app, v.p);
    it = 0;
    while (smap_next(&app->cat_by_key, &it, &k, &v)) bad += !in_catalog(app, v.p);
    CHECK_INT_EQ(bad, 0);
    CHECK_INT_EQ(smap_len(&app->cat_by_key), app->char_catalog->moves.n);
    /* the Move tree picks through the new maps (on_tree_pick reads em_by_key, then cat_by_key): leave the move
     * through a row of em_by_key, then pick the renamed move's row */
    char *key = now ? em_key(now) : util_xstrdup("");
    /* its row: an entry under its editor key (em_by_key), or the catalogue entry of the move (cat_by_key) */
    StrList rows = move_tree_view_iids(app->move_tree, "entry");
    const char *iid = move_tree_view_find(app->move_tree, key, NULL, NULL, NULL);
    for (size_t i = 0; i < rows.n && !iid; i++) {
        const SgEntry *e;
        const SgItem *item;
        if (move_tree_view_row(app->move_tree, rows.v[i], &e, &item) && e->key &&
            smap_get(&app->cat_by_key, e->key, &v) && !strcmp(((const McMove *)v.p)->key, ckey))
            iid = rows.v[i];
    }
    CHECK(iid != NULL);
    const char *other = NULL;
    for (size_t i = 0; i < rows.n && !other; i++) {
        const SgEntry *e;
        const SgItem *item;
        if (move_tree_view_row(app->move_tree, rows.v[i], &e, &item) && strcmp(e->key, key) &&
            smap_get(&app->em_by_key, e->key, &v))
            other = rows.v[i];
    }
    CHECK(other != NULL);
    if (other) {
        move_tree_view_pick(app->move_tree, other);
        CHECK(app->current_editor_move != now);
    }
    if (iid) {
        char *iid_copy = util_xstrdup(iid);
        move_tree_view_pick(app->move_tree, iid_copy);
        free(iid_copy);
        const EdMove *picked = app->current_editor_move;
        CHECK(picked != NULL && in_moves(app, picked));
        if (picked) CHECK(strstr(picked->label, "Fireball") != NULL);
        CHECK(app->current_move != NULL && in_catalog(app, app->current_move));
        if (app->current_move) CHECK_STR_EQ(app->current_move->name, "Fireball");
    }
    strlist_free(&rows);
    free(key);
    free(ckey);
    free(cat);
    free(mid);
    free(in);
    app_test_shared_end();
}

static void test_invalid_override_value_shows_status_and_reverts(void)
{
    OPEN(0x00);
    const EdMove *target = NULL;
    for (size_t i = 0; i < app->editor_moves.n && !target; i++) {
        const EdMove *m = &app->editor_moves.v[i];
        OeMove o = {m->label, m->input, m->move_id, m->catalog_key, m->vkey, m->assist != NULL,
                    m->row ? m->row->recipe : NULL};
        OeFieldState st[OVERRIDE_EDIT_N_FIELDS];
        override_edit_describe(&o, app->overrides, st);
        if (st[3].enabled) target = m;
        override_edit_field_states_free(st);
    }
    REQUIRE(target != NULL);
    app_pick_editor_move(app, target);
    const char *var = ovar(app, &app->ov_vars, "distance");
    char *was = util_xstrdup(tkc_var_get(tk, var));
    size_t depth = app->undo_stack.n;
    tkc_var_set(tk, var, "far");
    app_override_field_edited(app, "distance");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "distance must be one of close, mid (or empty)");
    CHECK_INT_EQ(app->undo_stack.n, depth);
    CHECK(!app_overrides_dirty(app));
    CHECK_STR_EQ(tkc_var_get(tk, var), was);
    CHECK_STR_EQ(state_of(tk, app, "distance"), "readonly");
    free(was);
    app_test_shared_end();
}

/* The workspace's Measure button runs measure_movelist: under the test root (app_test.h) it stops at the missing
 * mvc2dc.exe, and with a measurement marked as running it says so; neither changes the page or starts anything. The
 * workspace's "Update movelist (.ml) on Save" box is var_update_ml, the variable Save reads (test_app_save proves the
 * read). */
static void test_the_measure_button_runs_the_measurement(void)
{
    OPEN(0x00);
    REQUIRE(app->btn_measure != NULL);
    TKC(tk, app->btn_measure, "cget", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Measure & Update Movelist");
    CHECK(tooltip_has(app->tips, app->btn_measure));
    AppTestMsgs m;
    app_test_record_msgs(tk, &m);
    app_test_use_test_root(app);
    size_t depth = app->undo_stack.n;
    TKC(tk, app->btn_measure, "invoke");
    app_test_check_msg(&m, 1, "Measure & Update Movelist", APP_TEST_MEASURE_NO_EXE);
    CHECK(!app_measure_running(app));
    app->measure_pending = true;
    TKC(tk, app->btn_measure, "invoke");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), APP_TEST_MEASURE_BUSY);
    CHECK_INT_EQ(m.count, 1);
    app->measure_pending = false;
    CHECK_INT_EQ(app->undo_stack.n, depth);
    CHECK(!app_overrides_dirty(app));

    char *box = app_test_find_by_var(tk, app->ws_movelist, "TCheckbutton", app->var_update_ml);
    CHECK(box != NULL);
    if (box) {
        CHECK_STR_EQ(tkc_var_get(tk, app->var_update_ml), "0");
        TKC(tk, box, "invoke");
        CHECK_STR_EQ(tkc_var_get(tk, app->var_update_ml), "1");
        TKC(tk, box, "invoke");
        CHECK_STR_EQ(tkc_var_get(tk, app->var_update_ml), "0");
    }
    free(box);
    app_test_end_test_root();
    tkc_set_msg_hook(tk, app_test_answer_no, NULL);
    app_test_shared_end();
}

void suite_app_movelist(void)
{
    test_32_movelist_page_panel_edits_undo_and_save();
    test_33_unsaved_override_edits_count_as_unsaved();
    test_the_table_lists_every_row_of_the_page();
    test_picking_a_table_row_selects_the_move_and_the_selection_follows();
    test_editing_a_cell_goes_through_the_override_and_undo_path();
    test_esc_cancels_and_an_unchanged_cell_makes_no_undo_step();
    test_enter_on_a_row_opens_the_editor_and_a_cell_without_a_place_is_refused();
    test_traits_stay_on_the_left_of_the_table();
    test_ctrl_z_in_the_traits_box_does_not_run_the_editors_undo();
    test_refresh_movelist_table_empty_char_data();
    test_on_ml_blocked_status_messages();
    test_apply_overrides_keeps_selection_and_reindexes_tree_maps();
    test_invalid_override_value_shows_status_and_reverts();
    test_the_measure_button_runs_the_measurement();
    app_test_shared_close();
}