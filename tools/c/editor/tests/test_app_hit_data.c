
#include "app_test.h"
#include "constants.h"
#include "src_regions.h"

void suite_app_hit_data(void);

/* The suite's one editor, borrowed: it loads character id only when it shows another one (the tests run grouped by
 * character), and app_test_shared_end brings back the data a test edited. */
#define OPEN(id)                           App *app = app_test_shared_get(id);     CHECK(app != NULL);                    if (!app) return;                      Tkc *tk = app->tk

/* a copy of every game source file of the rule tables (engine files and row files, lib/src_regions.h) in the scratch root dir */
static bool copy_sources(const App *app, const char *dir)
{
    bool ok = true;
    for (int f = 0; f < SRC_FILE_COUNT; f++) {
        char *from = util_path_join(app->repo_root, src_files[f].slash), *to = util_path_join(dir, src_files[f].slash);
        char *parent = util_xstrdup(to), *cut = strrchr(parent, '/');
        size_t len = 0;
        unsigned char *bytes = util_read_bytes(from, &len);
        if (cut) {
            *cut = 0;
            ok = util_mkdirs(parent) && ok;
        }
        ok = bytes != NULL && util_write_bytes(to, bytes, len) && ok;
        free(bytes);
        free(parent);
        free(to);
        free(from);
    }
    return ok;
}

static bool select_first_special(App *app)
{
    for (size_t i = 0; i < app->char_data->actions.n; i++) {
        const ActionEntry *a = &app->char_data->actions.v[i];
        if (a->group == 21) {
            app_select_action(app, a, true);
            return !app->no_active_hit_data && app_current_hit_data(app);
        }
    }
    return false;
}

static bool select_normal(App *app)
{
    return app_test_pick_state(app, 7, 0) && !app->no_active_hit_data && app_current_hit_data(app);
}

/* MoveEditorVerificationTests, tools/move_editor/test_editor.py, hit data portion. */
static void test_07_gui_smoke_and_hitbox_drag(void)
{
    OPEN(0x1E);
    APP_TEST_REQUIRE(select_first_special(app));
    tkc_var_set_int(tk, app->var_hd_damage, 22);
    tkc_var_set_int(tk, app->var_hd_special, 1);
    app_on_hit_data_changed(app);
    CHECK_INT_EQ(app_current_hit_data(app)->damage, 22);
    CHECK(app_current_hit_data(app)->atck_kind & CONST_A_SPECIAL);
    CHECK(app->dirty_data);
    app_test_shared_end();
}

static void test_pds_edit_and_undo(void)
{
    OPEN(0x05);
    APP_TEST_REQUIRE(select_normal(app));
    size_t opts = app->pds_data.opts.n, exempt = app->pds_data.exempt.n, installs = app->pds_data.installs.n;
    tkc_var_set_int(tk, app->var_pds_group, 42);
    tkc_var_set_int(tk, app->var_pds_free_uses, 6);
    app_on_pds_opt_changed(app);
    APP_TEST_REQUIRE(app->pds_data.opts.n == opts + 1);
    CHECK_INT_EQ(app->pds_data.opts.v[opts].group, 42);
    CHECK_INT_EQ(app->pds_data.opts.v[opts].free_uses, 6);
    CHECK(app->pds_dirty && app->dirty_src_c);
    tkc_var_set_int(tk, app->var_pds_exempt, 1);
    app_on_pds_exempt_changed(app);
    CHECK_INT_EQ(app->pds_data.exempt.n, exempt + 1);
    TKC(tk, app->chk_pds_install, "invoke");
    CHECK_INT_EQ(app->pds_data.installs.n, installs + 1);
    app_undo(app);
    CHECK_INT_EQ(app->pds_data.installs.n, installs);
    app_undo(app);
    CHECK_INT_EQ(app->pds_data.exempt.n, exempt);
    app_undo(app);
    CHECK(!app->pds_dirty);
    CHECK_INT_EQ(app->pds_data.opts.n, opts);
    app_redo(app);
    CHECK(app->pds_dirty);
    tkc_var_set_int(tk, app->var_hd_hyper, 1);
    CHECK(app_on_hit_data_changed(app));
    CHECK(strstr(tkc_var_get(tk, app->var_pds_status), "Exempt (hyper)") != NULL);
    tkc_var_set_int(tk, app->var_hd_hyper, 0);
    CHECK(app_on_hit_data_changed(app));
    CHECK(strstr(tkc_var_get(tk, app->var_pds_status), "#42") != NULL);
    const McMove *multi = NULL;
    for (size_t i = 0; i < app->char_catalog->moves.n && !multi; i++) {
        const McMove *mv = app->char_catalog->moves.v[i];
        for (size_t j = 1; j < mv->hits.n; j++)
            if (mv->hits.v[j]->atck_no != mv->hits.v[0]->atck_no) multi = mv;
    }
    APP_TEST_REQUIRE(multi != NULL);
    app_select_catalog_move(app, multi);
    TKC(tk, app->btn_pds_share, "invoke");
    APP_TEST_REQUIRE(app->pds_data.opts.n >= 2);
    for (int split = 0; split <= 1; split++) {
        if (split) TKC(tk, app->btn_pds_split, "invoke");
        int64_t first = 0;
        for (size_t j = 0; j < multi->hits.n; j++) {
            int64_t row = multi->hits.v[j]->atck_no, group = 0;
            for (size_t k = 0; k < app->pds_data.opts.n; k++) {
                const PdsOptRule *opt = &app->pds_data.opts.v[k];
                if (opt->pl_type == app->char_id && opt->atck_no == row) group = opt->group;
            }
            CHECK(group > 0);
            if (!j) first = group;
            else if (row != multi->hits.v[0]->atck_no) CHECK((group != first) == split);
        }
    }
    app_test_shared_end();
}

/* MoveEditorVerificationTests, tools/move_editor/test_editor.py, part 5. */
static void test_08_strider_moves_sync_undo_discard(void)
{
    OPEN(0x05);
    app_select_atck_no(app, 0x4C, false);
    APP_TEST_REQUIRE(app_current_hit_data(app) && !app->no_active_hit_data);
    int64_t original = app_current_hit_data(app)->damage;
    tkc_var_set_int(tk, app->var_hd_damage, original + 5);
    app_on_hit_data_changed(app);
    CHECK_INT_EQ(app_current_hit_data(app)->damage, original + 5);
    app_undo(app);
    CHECK_INT_EQ(app_current_hit_data(app)->damage, original);
    app_redo(app);
    CHECK_INT_EQ(app_current_hit_data(app)->damage, original + 5);
    app_discard_selected_action(app);
    CHECK_INT_EQ(app_current_hit_data(app)->damage, original);
    app_undo(app);
    CHECK_INT_EQ(app_current_hit_data(app)->damage, original + 5);
    app_test_shared_end();
}

/* HitRowFormTests, tools/move_editor/test_form_round_trip.py. */
static void test_hit_row_survives_the_form_for_every_byte_value(void)
{
    OPEN(0x1E);

    APP_TEST_REQUIRE(select_first_special(app));
    HitData *hd = app_current_hit_data(app);
    for (int b = 0; b < 256; b++) {
        for (size_t i = 0; i < C_DATA_HIT_DATA_FIELDS; i++) hd->v[i] = b;
        hd->vector = b < 128 ? b : b - 256;
        size_t before_n, after_n;
        uint8_t *before = c_data_compile_hit_data_bin(hd, 1, 1, &before_n);
        app_sync_hit_data_to_ui(app);
        int64_t damage;
        bool read = tkc_var_get_int(tk, app->var_hd_damage, &damage);
        CHECK(read && damage == b);
        app_on_hit_data_changed(app);
        uint8_t *after = c_data_compile_hit_data_bin(hd, 1, 1, &after_n);
        CHECK_INT_EQ(before_n, after_n);
        if (before_n == after_n) CHECK_MEM_EQ(before, after, before_n);
        free(before);
        free(after);
    }
    app_test_shared_end();
}

/* HitRowFormTests, tools/move_editor/test_form_round_trip.py. */
static void test_a_named_level_replaces_an_unknown_label(void)
{
    OPEN(0x1E);
    APP_TEST_REQUIRE(select_first_special(app));
    HitData *hd = app_current_hit_data(app);
    hd->damage_kind = 0x60;
    app_sync_hit_data_to_ui(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_strength), "0x60: Unknown");
    hd->damage_kind = 0x40;
    app_sync_hit_data_to_ui(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_strength), constants_strength_level_name(0x40));
    hd->atck_kind = 0x03;
    app_sync_hit_data_to_ui(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_guard), "3: Unknown");
    app_test_shared_end();
}

static void test_each_kd_preset_sets_its_reaction(void)
{
    OPEN(0);
    APP_TEST_REQUIRE(select_normal(app));
    APP_TEST_REQUIRE(app->cb_kd_preset != NULL);
    const int want[] = {0, 1, 2, 21, 4, 1, 1, 17, 16, 12};
    TKC(tk, app->cb_kd_preset, "cget", "-values");
    StrList presets = tkc_result_list(tk);
    CHECK_INT_EQ(presets.n, sizeof want / sizeof want[0]);
    for (size_t i = 0; i < presets.n && i < sizeof want / sizeof want[0]; i++) {
        HitData *hd = app_current_hit_data(app);
        hd->damage_type = 9;
        hd->hit_flag = CONST_BLACK_COMBO | CONST_AERIAL_FINISH;
        app_sync_hit_data_to_ui(app);
        tkc_var_set(tk, app->var_hd_kd_preset, presets.v[i]);
        app_apply_kd_preset(app);
        CHECK_INT_EQ(hd->damage_type & CONST_DM_NO_MASK, want[i]);
        if (i == 0) CHECK_INT_EQ(hd->hit_flag & (CONST_BLACK_COMBO | CONST_AERIAL_FINISH), 0);
        if (i == 1) CHECK_INT_EQ(hd->hit_flag & CONST_BLACK_COMBO, 0);
        if (i == 5) {
            CHECK(hd->hit_flag & CONST_NO_WEIGHT);
            CHECK(hd->damage_type & CONST_NO_VEC);
            CHECK_INT_EQ(hd->power & 15, 11);
            CHECK_INT_EQ(hd->vector, 0);
        }
        if (i == 6) CHECK(hd->damage_type & CONST_NO_VEC);
    }
    strlist_free(&presets);
    app_test_shared_end();
}

static void test_a_bounce_height_that_is_not_a_number_is_0(void)
{
    OPEN(0);
    APP_TEST_REQUIRE(select_normal(app));
    tkc_var_set(tk, app->var_bounce_prop, "1");
    const char *values[] = {"abc", "nan", "inf"};
    for (size_t i = 0; i < 3; i++) {
        tkc_var_set(tk, app->var_bounce_height, values[i]);
        app_on_bounce_changed(app);
        const BounceRule *rule = NULL;
        for (size_t j = 0; j < app->bounce_rules.n; j++) {
            const BounceRule *candidate = &app->bounce_rules.v[j];
            if (candidate->pl_type == 0 && candidate->atck_no == app->current_atck_no) rule = candidate;
        }
        CHECK(rule != NULL);
        if (rule) {
            CHECK_INT_EQ(rule->prop, 1);
            if (i == 2) CHECK(rule->height > 1e100);
            else CHECK(rule->height == 0.0);
        }
    }
    CHECK(app->bounce_dirty && app->dirty_src_c);
    app_test_shared_end();
}

static void test_the_vector_slider_rounds_to_int_and_applies(void)
{
    OPEN(0);
    APP_TEST_REQUIRE(select_normal(app));
    APP_TEST_REQUIRE(app->insp != NULL);
    char *scale = app_test_find_by_var(tk, app->insp, "TScale", app->var_hd_vector);
    APP_TEST_REQUIRE(scale != NULL);
    size_t before = app->undo_stack.n;
    TKC(tk, scale, "set", "18.75");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_vector), "18");
    CHECK_INT_EQ(app_current_hit_data(app)->vector, 18);
    CHECK_INT_EQ(app->undo_stack.n, before + 1);
    free(scale);
    app_test_shared_end();
}

static void test_guard_damage_kind_and_type_are_written_whole(void)
{
    OPEN(0);
    APP_TEST_REQUIRE(select_normal(app));
    HitData *hd = app_current_hit_data(app);
    hd->atck_kind = hd->damage_kind = hd->damage_type = 255;
    app_sync_hit_data_to_ui(app);
    tkc_var_set(tk, app->var_hd_guard, "2");
    tkc_var_set(tk, app->var_hd_strength, "0x20");
    tkc_var_set(tk, app->var_hd_element, "3");
    tkc_var_set(tk, app->var_hd_dm_no, "12");
    const char *const clear[] = {app->var_hd_special, app->var_hd_hyper, app->var_hd_cls40, app->var_hd_cls80,
                                 app->var_hd_k_low, app->var_hd_k_back_max, app->var_hd_fly_screen,
                                 app->var_hd_no_vec, app->var_hd_no_zu};
    for (size_t i = 0; i < sizeof clear / sizeof clear[0]; i++) tkc_var_set_int(tk, clear[i], 0);
    app_on_hit_data_changed(app);
    CHECK_INT_EQ(hd->atck_kind, 2);
    CHECK_INT_EQ(hd->damage_kind, 0x23);
    CHECK_INT_EQ(hd->damage_type, 12);
    app_test_shared_end();
}

/* EX_PULL is bit 0 of unk_1a[1]: the check box sets and clears it, keeps the other bits, and the byte's box follows */
static void test_the_pull_box_owns_bit_0_of_the_last_byte(void)
{
    OPEN(0);
    APP_TEST_REQUIRE(select_normal(app));
    HitData *hd = app_current_hit_data(app);
    hd->unk_1a_1 = 0x40;
    app_sync_hit_data_to_ui(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_pull), "0");
    tkc_var_set_int(tk, app->var_hd_pull, 1);
    app_on_hit_data_changed(app);
    hd = app_current_hit_data(app);
    CHECK_INT_EQ(hd->unk_1a_1, 0x41);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_unk1a1), "65");
    tkc_var_set_int(tk, app->var_hd_pull, 0);
    app_on_hit_data_changed(app);
    CHECK_INT_EQ(app_current_hit_data(app)->unk_1a_1, 0x40);
    app_current_hit_data(app)->unk_1a_1 = 0;
    app_sync_hit_data_to_ui(app);
    app_test_shared_end();
}

static void test_invalid_hit_data_edit_is_atomic(void)
{
    OPEN(0);
    APP_TEST_REQUIRE(select_normal(app));
    HitData *hd = app_current_hit_data(app);
    HitData original = *hd;
    char *comment = util_xstrdup(hd->comment ? hd->comment : "");
    tkc_var_set(tk, app->var_hd_comment, "  Partial edit  ");
    tkc_var_set_int(tk, app->var_hd_damage, original.damage == 99 ? 98 : 99);
    tkc_var_set(tk, app->var_hd_guard, "abc");
    size_t before = app->undo_stack.n;
    app_on_hit_data_changed(app);
    CHECK_STR_EQ(hd->comment ? hd->comment : "", comment);
    CHECK_MEM_EQ(hd->v, original.v, sizeof original.v);
    CHECK_INT_EQ(app->undo_stack.n, before);
    CHECK(!app->dirty_data);
    app_sync_hit_data_to_ui(app);
    tkc_var_set(tk, app->var_hd_comment, "  Partial edit  ");
    tkc_var_set_int(tk, app->var_hd_damage, 256);
    app_on_hit_data_changed(app);
    CHECK_MEM_EQ(hd->v, original.v, sizeof original.v);
    CHECK_INT_EQ(app->undo_stack.n, before);
    CHECK(!app->dirty_data);
    tkc_var_set_int(tk, app->var_hd_damage, original.damage == 99 ? 98 : 99);
    app_on_hit_data_changed(app);
    CHECK_STR_EQ(hd->comment, "Partial edit");
    CHECK_INT_EQ(hd->damage, original.damage == 99 ? 98 : 99);
    CHECK_INT_EQ(app->undo_stack.n, before + 1);
    CHECK(app->dirty_data);
    app_undo(app);
    hd = app_current_hit_data(app);
    CHECK_MEM_EQ(hd->v, original.v, sizeof original.v);
    CHECK_STR_EQ(hd->comment ? hd->comment : "", comment);
    free(comment);
    app_test_shared_end();
}

/* The Name entry goes into the comments of the game's source, so what a source cannot hold is refused with its reason
   and the row stays as it was: a comment end, a byte above 0x7f. A backslash is allowed and Saves as typed. */
static void test_the_name_entry_refuses_what_a_source_cannot_hold(void)
{
    OPEN(0);
    APP_TEST_REQUIRE(select_normal(app));
    HitData *hd = app_current_hit_data(app);
    char *comment = util_xstrdup(hd->comment ? hd->comment : "");
    size_t before = app->undo_stack.n;
    static const char *const bad[] = {"ends */ here", "caf\xc3\xa9"};
    for (size_t i = 0; i < 2; i++) {
        tkc_var_set(tk, app->var_hd_comment, bad[i]);
        CHECK(!app_on_hit_data_changed(app));
        CHECK_STR_EQ(hd->comment ? hd->comment : "", comment);
        CHECK_INT_EQ(app->undo_stack.n, before);
        CHECK(c_data_comment_problem(bad[i]) != NULL);
    }
    tkc_var_set(tk, app->var_hd_comment, "back\\slash \\q \\n \\2 \\0 \\\\");
    CHECK(app_on_hit_data_changed(app));
    hd = app_current_hit_data(app);
    CHECK_STR_EQ(hd->comment, "back\\slash \\q \\n \\2 \\0 \\\\");
    CHECK_INT_EQ(app->undo_stack.n, before + 1);
    {
        /* saved into a scratch root and read back */
        char *dir = util_path_join(test_tmp(), "name_entry_root"), *data_dir = util_path_join(dir, "data");
        char *path = NULL, *err = NULL;
        HitDataVec back = {0};
        CHECK(util_mkdirs(data_dir));
        path = c_data_save_hit_dt_c(dir, app->char_data);
        CHECK(path != NULL);
        CHECK(path && c_data_parse_hit_dt_c(path, &back, &err));
        CHECK(back.n > (size_t)app->current_atck_no &&
              strstr(back.v[app->current_atck_no].comment, "back\\slash \\q \\n \\2 \\0 \\\\") != NULL);
        c_data_hit_data_free(&back);
        free(err);
        free(path);
        free(data_dir);
        free(dir);
    }
    app_undo(app);
    hd = app_current_hit_data(app);
    CHECK_STR_EQ(hd->comment ? hd->comment : "", comment);
    free(comment);
    app_test_shared_end();
}

static void test_a_hit_data_spin_arrow_pushes_one_undo(void)
{
    OPEN(0);
    APP_TEST_REQUIRE(select_normal(app));
    APP_TEST_REQUIRE(app->insp != NULL);
    char *spin = app_test_find_by_var(tk, app->insp, "TSpinbox", app->var_hd_damage);
    APP_TEST_REQUIRE(spin != NULL);
    CHECK(app_field_of(app, spin) != NULL);
    TKC(tk, spin, "cget", "-command");
    StrList command = tkc_result_list(tk);
    CHECK_INT_EQ(command.n, 1);
    if (command.n == 1) {
        size_t before = app->undo_stack.n;
        int64_t original = app_current_hit_data(app)->damage;
        int64_t next = original < 255 ? original + 1 : original - 1;
        tkc_var_set_int(tk, app->var_hd_damage, next);
        TKC(tk, command.v[0]);
        CHECK_INT_EQ(app_current_hit_data(app)->damage, next);
        CHECK_INT_EQ(app->undo_stack.n, before + 1);
        app_undo(app);
        CHECK_INT_EQ(app_current_hit_data(app)->damage, original);
    }
    strlist_free(&command);
    free(spin);
    app_test_shared_end();
}

/* A HitData field holding what it cannot read says so in the status line and the Output pane (it went only to stderr
 * before), and nothing changes. */
static void test_an_unreadable_hit_data_field_reports_why(void)
{
    OPEN(0);
    APP_TEST_REQUIRE(select_normal(app));
    char *old = util_xstrdup(tkc_var_get(tk, app->var_hd_vector));
    size_t before = app->undo_stack.n;
    tkc_var_set(tk, app->var_hd_vector, "abc");
    app_on_vector_slider(app);
    app_test_check_reported(app, "Expected a number but got \"abc\"");
    CHECK_INT_EQ(app->undo_stack.n, before);
    tkc_var_set(tk, app->var_hd_vector, old);
    free(old);
    app_test_shared_end();
}

/* The hit form's "Used by (N)" menu button, in the Attack Identity row beside Name / Note: for a row of Strider that
 * several tree entries use, its menu (filled by its -postcommand, not posted) lists them in tree order, and its second
 * entry shows that entry in the Move workspace with its hit row selected. */
static void test_the_hit_form_lists_the_users_of_its_row(void)
{
    OPEN(0x05);
    APP_TEST_REQUIRE(app->used_by_form_btn != NULL && app->used_by_form_menu != NULL);
    CHECK_STR_EQ((TKC(tk, "winfo", "class", app->used_by_form_btn), tkc_result(tk)), "TMenubutton");
    CHECK(tooltip_has(app->tips, app->used_by_form_btn));
    /* its row is the one of the Name / Note entry */
    TKC(tk, "winfo", "parent", app->used_by_form_btn);
    char *parent = util_xstrdup(tkc_result(tk));
    TKC(tk, "winfo", "children", parent);
    StrList kids = tkc_result_list(tk);
    bool beside_name = false;
    for (size_t i = 0; i < kids.n; i++)
        beside_name = beside_name || (TKC_TRY(tk, kids.v[i], "cget", "-textvariable") &&
                                      !strcmp(tkc_result(tk), app->var_hd_comment));
    CHECK(beside_name);
    strlist_free(&kids);
    free(parent);

    /* the first row of Strider with two tree entries or more */
    const SgTree *tree = move_tree_view_tree(app->move_tree);
    int64_t row = -1;
    const SgEntry *users[64];
    size_t k = 0;
    for (size_t r = 0; r < app->char_data->hit_data.n && row < 0; r++) {
        k = 0;
        for (size_t f = 0; tree && f < tree->folders.n; f++)
            for (size_t e = 0; e < tree->folders.v[f]->entries.n; e++) {
                const SgEntry *entry = tree->folders.v[f]->entries.v[e];
                bool uses = false;
                for (size_t i = 0; i < entry->items.n && !uses; i++)
                    uses = !strcmp(entry->items.v[i]->kind, "hit") && entry->items.v[i]->ref[0] == (int64_t)r;
                if (uses && k < 64) users[k++] = entry;
            }
        if (k >= 2) row = (int64_t)r;
    }
    APP_TEST_REQUIRE(row >= 0);
    app_select_atck_no(app, row, true);
    APP_TEST_REQUIRE(!app->no_active_hit_data && app->current_atck_no == row);
    const char *menu = app->used_by_form_menu;
    TKC(tk, menu, "cget", "-postcommand");
    char *post = util_xstrdup(tkc_result(tk));
    TKC(tk, "uplevel", "#0", post);
    free(post);
    TKC(tk, menu, "index", "end");
    int64_t last = -1;
    CHECK(tkc_result_int(tk, &last));
    char want[64];
    snprintf(want, sizeof want, "Used by (%lld)", (long long)(last + 1));
    TKC(tk, app->used_by_form_btn, "cget", "-text");
    CHECK_STR_EQ(tkc_result(tk), want);
    APP_TEST_REQUIRE(last + 1 >= (int64_t)k);
    fprintf(stderr, "app_hit_data: Strider's row 0x%02llX: %lld users in the hit form's menu\n", (long long)row,
            (long long)(last + 1));
    /* the tree's entries in order: each by its name, or once per version ("Name (LP)") for a catalog move's entry */
    size_t j = 0, owner1 = 0;
    for (int64_t i = 0; i <= last; i++) {
        char index[24];
        snprintf(index, sizeof index, "%lld", (long long)i);
        TKC(tk, menu, "entrycget", index, "-label");
        const char *label = tkc_result(tk);
        bool mine = false;
        for (size_t step = 0; step < 2 && !mine && j + step < k; step++) {
            size_t n = strlen(users[j + step]->name);
            mine = !strncmp(label, users[j + step]->name, n) && (!label[n] || (label[n] == ' ' && label[n + 1] == '('));
            if (mine) j += step;
        }
        CHECK(mine || strstr(label, ", not in the move tree") != NULL);
        if (i == 1) owner1 = j;
    }
    CHECK_INT_EQ(j, k - 1);
    TKC(tk, menu, "invoke", "1");
    TKC(tk, app->workspaces, "select");
    CHECK_STR_EQ(tkc_result(tk), app->ws_move);
    const SgEntry *entry = NULL;
    const SgItem *item = NULL;
    CHECK(move_tree_view_selected(app->move_tree, &entry, &item));
    CHECK(entry == users[owner1]);
    CHECK(item != NULL && !strcmp(item->kind, "hit") && item->ref[0] == row);
    app_test_shared_end();
}

static const BounceRule *rule_of_row(const App *app)
{
    for (size_t j = 0; j < app->bounce_rules.n; j++) {
        const BounceRule *r = &app->bounce_rules.v[j];
        if (r->pl_type == app->char_id && r->atck_no == app->current_atck_no) return r;
    }
    return NULL;
}

/* "Against an Airborne Opponent": the block writes the hit row's rule per version, a drag of the canvas's blue
   arrow tip sets its angle and power, the rules come back from a saved src/pl_bounce.c, and the block's last value
   taken away removes the rule. */
static void test_the_airborne_block_edits_saves_and_drags(void)
{
    OPEN(0);
    APP_TEST_REQUIRE(select_normal(app));
    size_t rules_before = app->bounce_rules.n, undo_before = app->undo_stack.n;
    APP_TEST_REQUIRE(rule_of_row(app) == NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_air_level), APP_AIR_LEVELS[0]);
    CHECK(app_air_shown(app) == NULL);

    /* both versions: a hard knockdown, the hit row's own launch */
    tkc_var_set_int(tk, app->var_air_on, 1);
    tkc_var_set(tk, app->var_air_down, APP_AIR_DOWNS[2]);
    app_on_air_changed(app);
    const BounceRule *r = rule_of_row(app);
    APP_TEST_REQUIRE(r != NULL);
    CHECK_INT_EQ(app->bounce_rules.n, rules_before + 1);
    CHECK_INT_EQ(app->undo_stack.n, undo_before + 1);
    CHECK(r->prop == 0 && r->air[0].on && r->air[1].on);
    CHECK(r->air[0].down == 2 && r->air[1].down == 2 && !r->air[0].launch);
    CHECK(app->bounce_dirty && app->dirty_src_c);
    CHECK(!strncmp(tkc_var_get(tk, app->var_bounce_prop), "0:", 2));

    /* the heavy version alone: a launch of its own */
    tkc_var_set(tk, app->var_air_level, APP_AIR_LEVELS[2]);
    app_on_air_level_selected(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_air_on), "1");
    tkc_var_set_int(tk, app->var_air_launch, 1);
    tkc_var_set_int(tk, app->var_air_vector, 20);
    tkc_var_set_int(tk, app->var_air_power, 9);
    app_on_air_changed(app);
    r = rule_of_row(app);
    APP_TEST_REQUIRE(r != NULL);
    CHECK(!r->air[0].launch && r->air[1].launch);
    CHECK(r->air[1].vector == 20 && r->air[1].power == 9 && r->air[1].down == 2);

    /* a bounce set and taken away again keeps the airborne rule */
    tkc_var_set(tk, app->var_bounce_prop, "3: Wall Bounce (1 per combo)");
    app_on_bounce_changed(app);
    r = rule_of_row(app);
    APP_TEST_REQUIRE(r != NULL);
    CHECK(r->prop == 3 && r->air[1].launch && r->air[1].vector == 20);
    tkc_var_set(tk, app->var_bounce_prop, "0");
    app_on_bounce_changed(app);
    r = rule_of_row(app);
    APP_TEST_REQUIRE(r != NULL);
    CHECK(r->prop == 0 && r->air[0].on && r->air[1].vector == 20);

    /* the canvas: the heavy version's launch has a handle at its tip, and a drag of it sets angle and power */
    tkc_var_set(tk, app->var_show_traj, "1");
    app_redraw_canvas(app);
    CHECK(app->air_tip_on);
    if (app->air_tip_on) {
        double tx = app->air_tip_px[0], ty = app->air_tip_px[1];
        double bx = app->air_start_px[0], by = app->air_start_px[1];
        size_t undo_n = app->undo_stack.n;
        app_on_canvas_lpress(app, tx, ty);
        CHECK(app->drag_mode != NULL && !strcmp(app->drag_mode, "air_launch"));
        /* toward the point at the same angle and twice as far: the angle stays, the power grows */
        app_on_canvas_ldrag(app, bx + (tx - bx) * 2.0, by + (ty - by) * 2.0);
        app_on_canvas_lrelease(app);
        r = rule_of_row(app);
        APP_TEST_REQUIRE(r != NULL);
        CHECK_INT_EQ(r->air[1].vector, 20);
        CHECK(r->air[1].power != 9);
        CHECK(constants_dm_pow_tbl[r->air[1].power] > constants_dm_pow_tbl[9]);
        CHECK_INT_EQ(app->undo_stack.n, undo_n + 1);
        CHECK(app->drag_mode == NULL);
        CHECK_INT_EQ(atoi(tkc_var_get(tk, app->var_air_power)), (int)r->air[1].power);
    }
    tkc_var_set(tk, app->var_show_traj, "0");

    /* saved into a copy of the game sources and read back: one row a version, as they differ */
    r = rule_of_row(app);
    APP_TEST_REQUIRE(r != NULL);
    BounceAir want[2] = {r->air[0], r->air[1]};
    char *dir = util_path_join(test_tmp(), "air_hit_root");
    {
        CHECK(copy_sources(app, dir));
        CHECK(c_data_save_bounce_rules(dir, app->bounce_rules.v, app->bounce_rules.n));
        BounceVec back = {0};
        c_data_parse_bounce_rules(dir, &back);
        CHECK_INT_EQ(back.n, app->bounce_rules.n);
        const BounceRule *got = NULL;
        for (size_t j = 0; j < back.n; j++)
            if (back.v[j].pl_type == app->char_id && back.v[j].atck_no == app->current_atck_no) got = &back.v[j];
        CHECK(got != NULL);
        if (got) {
            CHECK(got->prop == 0 && got->air[0].on && got->air[1].on);
            CHECK(got->air[0].down == want[0].down && !got->air[0].launch);
            CHECK(got->air[1].launch && got->air[1].vector == want[1].vector && got->air[1].power == want[1].power);
            CHECK(got->air_note && got->air_note[0] != 0);
        }
        /* the game's own row is still there: Akuma's light dive, hard */
        bool akuma = false;
        for (size_t j = 0; j < back.n; j++)
            if (back.v[j].pl_type == 0x1E && back.v[j].atck_no == 0x15)
                akuma = back.v[j].air[0].on && back.v[j].air[0].down == 2 && !back.v[j].air[1].on;
        CHECK(akuma);
        c_data_bounce_rules_free(&back);
    }
    free(dir);

    /* both versions without values of their own: the rule is gone */
    tkc_var_set(tk, app->var_air_level, APP_AIR_LEVELS[0]);
    app_on_air_level_selected(app);
    tkc_var_set_int(tk, app->var_air_on, 0);
    app_on_air_changed(app);
    CHECK(rule_of_row(app) == NULL);
    CHECK_INT_EQ(app->bounce_rules.n, rules_before);
    app_test_shared_end();
}

/* The canvas holds a text item with this text. */
static bool canvas_says(App *app, const char *text)
{
    Tkc *tk = app->tk;
    TKC(tk, app->canvas, "find", "all");
    StrList items = tkc_result_list(tk);
    bool found = false;
    for (size_t i = 0; i < items.n && !found; i++) {
        TKC(tk, app->canvas, "type", items.v[i]);
        if (strcmp(tkc_result(tk), "text")) continue;
        TKC(tk, app->canvas, "itemcget", items.v[i], "-text");
        found = !strcmp(tkc_result(tk), text);
    }
    strlist_free(&items);
    return found;
}

/* "Against a Grounded Opponent": the block writes the hit row's rule of ground_hit_rules per version, beside the
   airborne one and the bounce; the canvas names it; the rules come back from a saved src/pl_bounce.c with the game's
   own row (Hayato's chained knock away) still there; and the block's last value taken away removes the rule. */
static void test_the_grounded_block_edits_and_saves(void)
{
    OPEN(0);
    APP_TEST_REQUIRE(select_normal(app));
    size_t rules_before = app->bounce_rules.n, undo_before = app->undo_stack.n;
    APP_TEST_REQUIRE(rule_of_row(app) == NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_ground_level), APP_AIR_LEVELS[0]);
    CHECK(app_ground_shown(app) == NULL);

    /* the heavy version alone: a hard knockdown and a launch of its own */
    tkc_var_set(tk, app->var_ground_level, APP_AIR_LEVELS[2]);
    app_on_ground_level_selected(app);
    tkc_var_set_int(tk, app->var_ground_on, 1);
    tkc_var_set(tk, app->var_ground_down, APP_AIR_DOWNS[2]);
    tkc_var_set_int(tk, app->var_ground_launch, 1);
    tkc_var_set_int(tk, app->var_ground_vector, 12);
    tkc_var_set_int(tk, app->var_ground_power, 7);
    app_on_ground_changed(app);
    const BounceRule *r = rule_of_row(app);
    APP_TEST_REQUIRE(r != NULL);
    CHECK_INT_EQ(app->bounce_rules.n, rules_before + 1);
    CHECK_INT_EQ(app->undo_stack.n, undo_before + 1);
    CHECK(r->prop == 0 && !r->ground[0].on && r->ground[1].on && !r->air[0].on && !r->air[1].on);
    CHECK(r->ground[1].down == 2 && r->ground[1].launch && r->ground[1].vector == 12 && r->ground[1].power == 7);
    CHECK(app->bounce_dirty && app->dirty_src_c);
    CHECK(app_ground_shown(app) == &r->ground[1]);
    CHECK_INT_EQ(c_data_ground_down(app->bounce_rules.v, app->bounce_rules.n, app->char_id, app->current_atck_no, 1), 2);
    CHECK_INT_EQ(c_data_ground_down(app->bounce_rules.v, app->bounce_rules.n, app->char_id, app->current_atck_no, 0), 0);
    /* the light version shows none, and its fields are disabled */
    tkc_var_set(tk, app->var_ground_level, APP_AIR_LEVELS[1]);
    app_on_ground_level_selected(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_ground_on), "0");
    CHECK(app_ground_shown(app) == NULL);
    TKC(tk, app->ground_widgets[1], "instate", "disabled");
    CHECK_STR_EQ(tkc_result(tk), "1");
    tkc_var_set(tk, app->var_ground_level, APP_AIR_LEVELS[2]);
    app_on_ground_level_selected(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_ground_vector), "12");

    /* the canvas says whom the rule is for */
    tkc_var_set(tk, app->var_show_traj, "1");
    app_redraw_canvas(app);
    CHECK(canvas_says(app, "on a grounded opponent: hard knockdown"));
    tkc_var_set(tk, app->var_show_traj, "0");
    app_redraw_canvas(app);

    /* the airborne block is another rule of the same entry: set and taken away again, it leaves the grounded one */
    tkc_var_set_int(tk, app->var_air_on, 1);
    tkc_var_set(tk, app->var_air_down, APP_AIR_DOWNS[1]);
    app_on_air_changed(app);
    r = rule_of_row(app);
    APP_TEST_REQUIRE(r != NULL);
    CHECK(r->air[0].on && r->air[1].on && r->ground[1].on && !r->ground[0].on);
    tkc_var_set_int(tk, app->var_air_on, 0);
    app_on_air_changed(app);
    r = rule_of_row(app);
    APP_TEST_REQUIRE(r != NULL);
    CHECK(!r->air[0].on && !r->air[1].on && r->ground[1].vector == 12);
    /* and so does a bounce */
    tkc_var_set(tk, app->var_bounce_prop, "3: Wall Bounce (1 per combo)");
    app_on_bounce_changed(app);
    r = rule_of_row(app);
    APP_TEST_REQUIRE(r != NULL);
    CHECK(r->prop == 3 && r->ground[1].launch && r->ground[1].power == 7);
    tkc_var_set(tk, app->var_bounce_prop, "0");
    app_on_bounce_changed(app);
    r = rule_of_row(app);
    APP_TEST_REQUIRE(r != NULL);
    CHECK(r->prop == 0 && r->ground[1].on && r->ground[1].down == 2);

    /* saved into a copy of the game sources and read back: the heavy version's row alone, with its comment */
    char *dir = util_path_join(test_tmp(), "ground_hit_root");
    {
        CHECK(copy_sources(app, dir));
        CHECK(c_data_save_bounce_rules(dir, app->bounce_rules.v, app->bounce_rules.n));
        BounceVec back = {0};
        c_data_parse_bounce_rules(dir, &back);
        CHECK_INT_EQ(back.n, app->bounce_rules.n);
        const BounceRule *got = NULL;
        bool hayato = false;
        for (size_t j = 0; j < back.n; j++) {
            const BounceRule *b = &back.v[j];
            if (b->pl_type == app->char_id && b->atck_no == app->current_atck_no) got = b;
            /* the game's own row is still there: Hayato's chained knock away, hard on the ground and in the air */
            if (b->pl_type == 0x12 && b->atck_no == 0x4a)
                hayato = b->ground[0].on && b->ground[1].on && b->ground[0].down == 2 && b->ground[1].down == 2 &&
                         !b->ground[0].launch && b->air[0].on && b->air[0].down == 2 && b->ground_note && b->ground_note[0] != 0;
        }
        CHECK(got != NULL);
        if (got) {
            CHECK(got->prop == 0 && !got->ground[0].on && got->ground[1].on && !got->air[0].on && !got->air[1].on);
            CHECK(got->ground[1].down == 2 && got->ground[1].launch && got->ground[1].vector == 12 &&
                  got->ground[1].power == 7);
            CHECK(got->ground_note && got->ground_note[0] != 0);
        }
        CHECK(hayato);
        c_data_bounce_rules_free(&back);
    }
    free(dir);

    /* the version without values of its own: the rule is gone */
    tkc_var_set_int(tk, app->var_ground_on, 0);
    app_on_ground_changed(app);
    CHECK(rule_of_row(app) == NULL);
    CHECK_INT_EQ(app->bounce_rules.n, rules_before);
    app_test_shared_end();
}

/* "Also Decided Outside This Hit Row": the readout names the code of Akuma's hold of the air Messatsu Gou Rasen that
   takes the opponent's air recovery (s_pl1e.c, pl1e_hold_em) and what the push-back does to an opponent in the air; a
   hit with nothing outside its row says so only when its reaction is the same in every stance. His light dive (row
   0x15) is a row of air_hit_rules and no code: a table the form edits is not repeated. */
static void test_the_audit_readout_names_what_is_outside_the_hit_row(void)
{
    OPEN(0x1E);
    app_select_atck_no(app, 0x54, false);
    APP_TEST_REQUIRE(app_current_hit_data(app) && !app->no_active_hit_data);
    const char *text = tkc_var_get(tk, app->var_hd_audit);
    CHECK(strstr(text, "pl1e_hold_em") != NULL);
    CHECK(strstr(text, "recover_ng_flag") != NULL && strstr(text, "src/s_pl1e.c:") != NULL);
    app_select_atck_no(app, 0x15, false);
    APP_TEST_REQUIRE(app_current_hit_data(app) && !app->no_active_hit_data);
    text = tkc_var_get(tk, app->var_hd_audit);
    CHECK(strstr(text, "air_hit_rules") == NULL && strstr(text, "Move code") == NULL);
    HitData *hd = app_current_hit_data(app);

    int64_t old = hd->damage_type;
    hd->damage_type = 0;
    app_sync_hit_data_to_ui(app);
    CHECK(strstr(tkc_var_get(tk, app->var_hd_audit), "Opponent in the air: reacts as 1:") != NULL);
    CHECK(strstr(tkc_var_get(tk, app->var_hd_audit), "Opponent lying down:") != NULL);
    hd->damage_type = old;
    app_sync_hit_data_to_ui(app);
    app_test_shared_end();
}

/* The live readout shows the measured outcome against an opponent in the air and against one lying down, and marks the
   line when the data on show gives another: Akuma's light dive is a hard knockdown in the air by its row of
   air_hit_rules; with that row's knockdown taken away in the unsaved rules, the data gives the launch. */
static void test_the_live_readout_marks_an_outcome_the_data_does_not_give(void)
{
    OPEN(0x1E);
    const EdMove *em = NULL;
    for (size_t i = 0; i < app->move_dd.n && !em; i++) {
        const AppMoveDdRow *r = &app->move_dd.v[i];
        if (strcmp(r->kind, "move") || !r->em || !r->em->move_id || strcmp(r->em->move_id, "sp_kuujin:LK")) continue;
        em = r->em; /* read before the selection: its refreshes rebuild move_dd, and r then points at freed rows */
        choice_model_set_current(&app->cb_move, (int)i);
        app_on_move_selected(app);
    }
    APP_TEST_REQUIRE(em != NULL);
    app_flush_live_readout(app);
    const char *text = tkc_var_get(tk, app->var_live_measured);
    CHECK(strstr(text, "vs air: HKD") != NULL && strstr(text, "vs downed: OTG") != NULL);
    CHECK(strstr(text, "the data gives") == NULL && !app->live_outcome_diff);
    TKC(tk, app->live_measured_label, "cget", "-foreground");
    CHECK_STR_EQ(tkc_result(tk), "");

    BounceRule *rule = NULL;
    for (size_t i = 0; i < app->bounce_rules.n; i++)
        if (app->bounce_rules.v[i].pl_type == 0x1E && app->bounce_rules.v[i].atck_no == 0x15) rule = &app->bounce_rules.v[i];
    APP_TEST_REQUIRE(rule != NULL && rule->air[0].on && rule->air[0].down == 2);
    rule->air[0].down = 0;
    app_flush_live_readout(app);
    text = tkc_var_get(tk, app->var_live_measured);
    CHECK(strstr(text, "vs air: HKD (the data gives Launch)") != NULL);
    CHECK(app->live_outcome_diff);
    TKC(tk, app->live_measured_label, "cget", "-foreground");
    CHECK_STR_EQ(tkc_result(tk), theme_c(app->theme, "warn"));
    rule->air[0].down = 2;
    app_flush_live_readout(app);
    CHECK(!app->live_outcome_diff);
    app_test_shared_end();
}

void suite_app_hit_data(void)
{
    test_an_unreadable_hit_data_field_reports_why();
    /* grouped by character: Ryu, Iceman, then Strider (one load each) */
    test_each_kd_preset_sets_its_reaction();
    test_a_bounce_height_that_is_not_a_number_is_0();
    test_the_airborne_block_edits_saves_and_drags();
    test_the_grounded_block_edits_and_saves();
    test_the_vector_slider_rounds_to_int_and_applies();
    test_guard_damage_kind_and_type_are_written_whole();
    test_the_pull_box_owns_bit_0_of_the_last_byte();
    test_invalid_hit_data_edit_is_atomic();
    test_the_name_entry_refuses_what_a_source_cannot_hold();
    test_a_hit_data_spin_arrow_pushes_one_undo();
    test_07_gui_smoke_and_hitbox_drag();
    test_the_audit_readout_names_what_is_outside_the_hit_row();
    test_the_live_readout_marks_an_outcome_the_data_does_not_give();
    test_hit_row_survives_the_form_for_every_byte_value();
    test_a_named_level_replaces_an_unknown_label();
    test_the_hit_form_lists_the_users_of_its_row();
    test_pds_edit_and_undo();
    test_08_strider_moves_sync_undo_discard();
    app_test_shared_close();
}
