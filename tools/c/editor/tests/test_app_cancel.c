
#include "app_test.h"
#include "constants.h"

void suite_app_cancel(void);

#define OPEN(id)                        \
    App *app = app_test_shared_get(id); \
    CHECK(app != NULL);                 \
    if (!app) return;                   \
    Tkc *tk = app->tk;

#define REQUIRE(cond)              \
    do {                           \
        bool ok = (cond);          \
        CHECK(ok);                 \
        if (!ok) {                 \
            app_test_shared_end(); \
            return;                \
        }                          \
    } while (0)

/* MoveEditorVerificationTests, tools/move_editor/test_editor.py. */
static void test_09b_redirected_normal_shows_its_chain(void)
{
    OPEN(0);
    REQUIRE(app_test_pick_state(app, 20, 3));
    CHECK(strstr(tkc_var_get(tk, app->var_cancel_status), "Normal Chain:") != NULL);
    REQUIRE(app_test_pick_state(app, 20, 1));
    CHECK(strstr(tkc_var_get(tk, app->var_cancel_status), "Normal Chain:") == NULL);
    app_test_shared_end();
}

static bool pick_gram(App *app)
{
    for (size_t i = 0; i < app->move_dd.n; i++) {
        const AppMoveDdRow *row = &app->move_dd.v[i];
        if (row->em && !strcmp(row->em->catalog_key, "sp_gram") && !strcmp(row->em->vkey, "LP")) {
            choice_model_set_current(&app->cb_move, (int)i);
            app_on_move_selected(app);
            return app->current_action && app->current_action->group == 21;
        }
    }
    return false;
}

/* MoveEditorVerificationTests, tools/move_editor/test_editor.py, GUI portion. */
static void test_09_cancel_options_and_overrides(void)
{
    OPEN(0x05);
    REQUIRE(app_test_pick_state(app, 7, 0));
    const char *status = tkc_var_get(tk, app->var_cancel_status);
    CHECK(strstr(status, "Normal Chain:") != NULL);
    CHECK(strstr(status, "HP") != NULL);

    REQUIRE(pick_gram(app));
    CHECK(strstr(tkc_var_get(tk, app->var_cancel_status), "Special Move") != NULL);
    tkc_var_set_int(tk, app->var_cancel_jump, 1);
    tkc_var_set_int(tk, app->var_cancel_special, 1);
    app_on_cancel_changed(app);
    CHECK(app->cancel_dirty);
    status = tkc_var_get(tk, app->var_cancel_status);
    CHECK(strstr(status, "Jump: Yes (Override)") != NULL);
    CHECK(strstr(status, "Special: Yes (Override)") != NULL);
    app_undo(app);
    CHECK(!tkc_var_get_bool(tk, app->var_cancel_jump));
    app_test_shared_end();
}

static void test_special_cancel_versions(void)
{
    OPEN(0x05);
    REQUIRE(app_test_pick_state(app, 7, 0));
    CHECK(TKC_TRY(tk, app->chk_cancel_separate, "instate", "disabled"));
    CHECK_STR_EQ(tkc_result(tk), "1");

    REQUIRE(pick_gram(app));
    tkc_var_set_int(tk, app->var_sync_action_hit, 0);
    REQUIRE(app_jump_to_state(app, 21, 5, false)); /* Gram's shared startup state. */
    const ActionEntry *startup = app->current_action;
    c_data_cancel_rules_free(&app->cancel_rules); /* Use a fixture independent of the checkout's authored rules. */
    app_sync_cancel_to_ui(app);
    CHECK(!tkc_var_get_bool(tk, app->var_cancel_separate));
    CHECK(TKC_TRY(tk, app->chk_cancel_separate, "instate", "!disabled"));
    CHECK_STR_EQ(tkc_result(tk), "1");

    tkc_var_set_int(tk, app->var_cancel_jump, 1);
    app_on_cancel_changed(app);
    REQUIRE(app->cancel_rules.n == 1);
    CHECK_INT_EQ(app->cancel_rules.v[0].vers, 0);
    free(app->cancel_rules.v[0].comment);
    app->cancel_rules.v[0].comment = util_xstrdup("Gram startup");
    app_set_version(app, "HP");
    CHECK(app->current_action == startup);
    CHECK(tkc_var_get_bool(tk, app->var_cancel_jump));

    size_t undo_n = app->undo_stack.n, rules_n = app->cancel_rules.n;
    CHECK(TKC_TRY(tk, app->chk_cancel_separate, "invoke"));
    CHECK(tkc_var_get_bool(tk, app->var_cancel_separate));
    CHECK_INT_EQ(app->undo_stack.n, undo_n);
    CHECK_INT_EQ(app->cancel_rules.n, rules_n);
    app_set_version(app, "LP");
    CHECK(tkc_var_get_bool(tk, app->var_cancel_separate));
    app_set_version(app, "HP");

    tkc_var_set_int(tk, app->var_cancel_hyper, 1);
    app_on_cancel_changed(app);
    REQUIRE(app->cancel_rules.n == rules_n + 1);
    CHECK_INT_EQ(app->cancel_rules.v[rules_n - 1].vers, 0x0b);
    CHECK_STR_EQ(app->cancel_rules.v[rules_n - 1].comment, "Gram startup");
    CHECK_INT_EQ(app->cancel_rules.v[rules_n].vers, 0x04);
    CHECK(strstr(app->cancel_rules.v[rules_n].comment, "HP") != NULL);
    app_set_version(app, "LP");
    CHECK(app->current_action == startup);
    CHECK(tkc_var_get_bool(tk, app->var_cancel_jump));
    CHECK(!tkc_var_get_bool(tk, app->var_cancel_hyper));
    CHECK(strstr(tkc_var_get(tk, app->var_cancel_status), "Hyper: Yes (Custom Override)") == NULL);
    app_set_version(app, "HP");
    CHECK(tkc_var_get_bool(tk, app->var_cancel_hyper));
    CHECK(strstr(tkc_var_get(tk, app->var_cancel_status), "Hyper: Yes (Custom Override)") != NULL);

    CHECK(TKC_TRY(tk, app->chk_cancel_separate, "invoke"));
    CHECK(!tkc_var_get_bool(tk, app->var_cancel_separate));
    CHECK(strstr(tkc_var_get(tk, app->var_status), "all versions") != NULL);
    REQUIRE(app->cancel_rules.n == rules_n);
    CHECK_INT_EQ(app->cancel_rules.v[rules_n - 1].vers, 0);
    CHECK_STR_EQ(app->cancel_rules.v[rules_n - 1].comment, "Gram startup");
    app_set_version(app, "LP");
    CHECK(tkc_var_get_bool(tk, app->var_cancel_hyper));
    app_undo(app);
    CHECK(tkc_var_get_bool(tk, app->var_cancel_separate));
    CHECK(!tkc_var_get_bool(tk, app->var_cancel_hyper));
    app_set_version(app, "HP");
    CHECK(tkc_var_get_bool(tk, app->var_cancel_hyper));
    app_redo(app);
    CHECK(!tkc_var_get_bool(tk, app->var_cancel_separate));
    CHECK(tkc_var_get_bool(tk, app->var_cancel_hyper));
    app_test_shared_end();
}

static void test_separate_cancel_mode_without_edits_is_transient(void)
{
    OPEN(0x05);
    REQUIRE(pick_gram(app));
    c_data_cancel_rules_free(&app->cancel_rules);
    app_sync_cancel_to_ui(app);
    size_t undo_n = app->undo_stack.n;
    CHECK(TKC_TRY(tk, app->chk_cancel_separate, "invoke"));
    CHECK(tkc_var_get_bool(tk, app->var_cancel_separate));
    CHECK(!app->cancel_dirty && !app->dirty_src_c);
    CHECK_INT_EQ(app->undo_stack.n, undo_n);
    REQUIRE(app_test_pick_state(app, 7, 0));
    CHECK(!tkc_var_get_bool(tk, app->var_cancel_separate));
    REQUIRE(pick_gram(app));
    CHECK(!tkc_var_get_bool(tk, app->var_cancel_separate));
    app_test_shared_end();
}

static void test_command_normal_cancel_status_for_all_overrides(void)
{
    OPEN(0);
    REQUIRE(app_test_pick_state(app, 20, 1)); /* Ryu's forward HK. */
    size_t n_frames;
    CGFrame **frames = app_current_frames(app, &n_frames);
    bool all_ng = n_frames != 0;
    for (size_t i = 0; i < n_frames; i++)
        all_ng = all_ng && (frames[i]->atck & CONST_CG_ATCK_NG);
    free(frames);
    REQUIRE(all_ng);

    app_select_atck_no(app, 0x14, true); /* pl00_at_fwd_hk keys the overrides. */
    static const char *const want[] = {
        "Jump: No | Special: No | Hyper: No",
        "Jump: No | Special: Yes | Hyper: No",
        "Jump: No | Special: No | Hyper: Yes",
        "Jump: No | Special: Yes | Hyper: Yes",
    };
    tkc_var_set_int(tk, app->var_cancel_jump, 0);
    for (size_t i = 0; i < sizeof want / sizeof want[0]; i++) {
        tkc_var_set_int(tk, app->var_cancel_special, (i & 1) != 0);
        tkc_var_set_int(tk, app->var_cancel_hyper, (i & 2) != 0);
        app_on_cancel_changed(app);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_cancel_status), want[i]);
    }
    app_test_shared_end();
}

static void test_the_normal_whiff_table_applies_and_undoes(void)
{
    OPEN(0);
    REQUIRE(app->n_whiff_normal == 4 && app->atck_gauge_tbl.n == 4);
    int64_t original[4], want[4] = {12, -6, 7, 0};
    memcpy(original, app->atck_gauge_tbl.v, sizeof original);
    for (size_t i = 0; i < 4; i++) tkc_var_set_int(tk, app->var_whiff_normal[i], want[i]);
    app_apply_normal_whiff_table(app);
    CHECK_INT_EQ(app->atck_gauge_tbl.n, 4);
    CHECK_MEM_EQ(app->atck_gauge_tbl.v, want, sizeof want);
    CHECK(app->normal_whiff_dirty && app->dirty_src_c);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status),
                 "Updated atck_gauge_tbl in memory (Save & Rebuild EXE to apply in game).");
    app_undo(app);
    CHECK_MEM_EQ(app->atck_gauge_tbl.v, original, sizeof original);
    CHECK(!app->normal_whiff_dirty && !app->dirty_src_c);
    app_test_shared_end();
}

static void test_a_whiff_value_that_is_not_a_number_changes_nothing(void)
{
    OPEN(0);
    REQUIRE(app->n_whiff_normal == 4 && app->atck_gauge_tbl.n == 4);
    int64_t original[4];
    memcpy(original, app->atck_gauge_tbl.v, sizeof original);
    size_t before = app->undo_stack.n;
    tkc_var_set_int(tk, app->var_whiff_normal[0], original[0] + 1);
    tkc_var_set(tk, app->var_whiff_normal[1], "abc");
    app_apply_normal_whiff_table(app);
    CHECK_INT_EQ(app->undo_stack.n, before);
    CHECK_MEM_EQ(app->atck_gauge_tbl.v, original, sizeof original);
    CHECK(!app->normal_whiff_dirty && !app->dirty_src_c);
    for (size_t i = 0; i < 4; i++) tkc_var_set_int(tk, app->var_whiff_normal[i], original[i]); /* the spinboxes keep the typed text */
    app_test_shared_end();
}

static void test_the_special_whiff_writes_every_entry_of_the_animation(void)
{
    OPEN(0x05);
    REQUIRE(pick_gram(app));
    const ActionEntry *selected = app->current_action;
    /* Two calls in one animation, independent of how many calls the current source matches for Gram. */
    ActionEntry action = *selected;
    WhiffGaugeEntry first = {.file_path = "s_pl05.c", .line_no = 10, .func_name = "first_whiff", .amount = 1};
    WhiffGaugeEntry second = {.file_path = "s_pl05.c", .line_no = 20, .func_name = "second_whiff", .amount = 2};
    WhiffGaugeEntry *entries[] = {&first, &second};
    action.whiff_entries.v = entries;
    action.whiff_entries.n = 2;
    app->current_action = &action;
    tkc_var_set_int(tk, app->var_whiff_sp_amt, -7);
    size_t before = app->undo_stack.n;
    app_apply_special_whiff(app);
    CHECK_INT_EQ(app->edited_whiffs.n, 2);
    for (size_t i = 0; i < app->edited_whiffs.n && i < 2; i++) {
        CHECK(app->edited_whiffs.v[i].entry == entries[i]);
        CHECK_INT_EQ(app->edited_whiffs.v[i].line_no, entries[i]->line_no);
        CHECK_INT_EQ(app->edited_whiffs.v[i].amount, -7);
    }
    CHECK_INT_EQ(app->undo_stack.n, before + 1);
    CHECK(app->dirty_src_c);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status),
                 "Staged special whiff meter = -7 for first_whiff (Save & Rebuild EXE to apply).");
    app->current_action = selected;
    app_undo(app);
    CHECK_INT_EQ(app->edited_whiffs.n, 0);
    app_test_shared_end();
}

static void test_the_cancel_key_falls_back_to_the_special_move_key(void)
{
    OPEN(0x05);
    REQUIRE(pick_gram(app) && app->current_move && app->current_move->sp_types.n);
    int64_t move_id = app->current_move->sp_types.v[0];
    ActionEntry action = *app->current_action;
    const ActionEntry *selected = app->current_action;
    action.group = 20; /* exercise the fallback below the ordinary attack-key branch */
    app->current_action = &action;
    app->no_active_hit_data = true;
    tkc_var_set_int(tk, app->var_cancel_jump, 1);
    tkc_var_set_int(tk, app->var_cancel_special, 0);
    tkc_var_set_int(tk, app->var_cancel_hyper, 0);
    app_on_cancel_changed(app);
    app->current_action = selected;
    const CancelRule *rule = NULL;
    for (size_t i = 0; i < app->cancel_rules.n; i++) {
        const CancelRule *candidate = &app->cancel_rules.v[i];
        if (candidate->pl_type == 5 && candidate->act_kind == 1 && candidate->move_id == move_id) rule = candidate;
    }
    CHECK(rule != NULL);
    if (rule) CHECK_INT_EQ(rule->flags, 1);
    CHECK(app->cancel_dirty);
    app_test_shared_end();
}

static void test_an_out_of_range_bounce_property_stops_the_readout(void)
{
    OPEN(0);
    REQUIRE(app_test_pick_state(app, 7, 0));
    REQUIRE(app_current_hit_data(app) && !app->no_active_hit_data);
    char *prop = util_xstrdup(tkc_var_get(tk, app->var_bounce_prop));
    tkc_var_set(tk, app->var_bounce_prop, "999: Unknown");
    tkc_var_set(tk, app->var_hd_physics_detail, "Old detail");
    tkc_var_set(tk, app->var_hd_summary, "Old summary");
    app_update_physics_readouts(app);
    CHECK(strcmp(tkc_var_get(tk, app->var_hd_physics_detail), "Old detail") != 0);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_summary), "Old summary");
    tkc_var_set(tk, app->var_bounce_prop, prop);
    free(prop);
    app_test_shared_end();
}

static void test_physics_readouts_read_as_python_formats_them(void)
{
    OPEN(0);
    app_select_atck_no(app, 0x0a, false);
    HitData *hd = app_current_hit_data(app);
    REQUIRE(hd && !app->no_active_hit_data);
    const HitData hd_before = *hd; /* the test writes straight into it; the editor is shared, so it is put back below */
    hd->damage = 24;
    hd->damage_type = 0;
    hd->atck_kind = CONST_A_SPECIAL;
    hd->damage_kind = CONST_K_S;
    hd->hit_flag = 0;
    hd->vector = 8;
    hd->power = 0;
    hd->guard_time = 5;
    hd->shc = 9;
    tkc_var_set(tk, app->var_bounce_prop, "0");
    app_update_physics_readouts(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_chip_info), "Chip: 3 (1/8 of 24; ATR_CHIP N/A)");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_guard_time_eff), "Effective: 5F (custom)");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_physics_detail),
                 "Launch (angle, speed, peak, hang, distance): on an airborne opponent only; grounded, a slide\n"
                 "Angle:   0.00 deg | Speed: (+2.67, +0.00) dots/f | dm_pow=400\n"
                 "Launch Peak Height:   0.0 dots | Hang Time:  0.0F | Horiz Dist:   0.0 dots\n"
                 "On-Hit Ground Slide: -5.00 dots/f (~30.0 dots) | On-Block Pushback: 30 dots (Tier 0)");
    /* 0x0A uses atck_gauge_tbl[1] (6), and the edited shc gives 9 to both sides. */
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_summary),
                 "Hit 0x0A: Dmg 24 (Chip 3) | Guard: 0: A_NOM (Mid / All)\n"
                 "On Hit: Ground Hitstun (Launches if Airborne) | Bounce: No Bounce\n"
                 "On Block: 5F stun, 30 dots push | Meter (Hit/Whiff/Blk): +9 (def +9) / +6 / +0");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_meter_info), "Base +9/144 bar (scaled by combo_cnt & gauge_rate_tbl)");

    /* Ryu's unedited forward HK has no startup gauge call, A_NOM, K_S and shc=4. */
    REQUIRE(app_test_pick_state(app, 20, 1));
    app_select_atck_no(app, 0x14, true);
    tkc_var_set(tk, app->var_bounce_prop, "3: Wall Bounce (1 per combo)");
    app_update_physics_readouts(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_summary),
                 "Hit 0x14: Dmg 13 (Chip 0) | Guard: 0: A_NOM (Mid / All)\n"
                 "On Hit: Ground Hitstun (Launches if Airborne) | Fixed Trajectory (NO_VEC)"
                 " | Bounce: Wall Bounce (1 per combo)\n"
                 "On Block: 11F stun, 30 dots push | Meter (Hit/Whiff/Blk): +4 (def +4) / N/A / +0");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_meter_info), "Base +4/144 bar (scaled by combo_cnt & gauge_rate_tbl)");
    *hd = hd_before;
    app_test_shared_end();
}

void suite_app_cancel(void)
{
    /* One editor for the suite (app_test.h). Ryu first: the tests that leave the data as it was cost no load, then the
     * ones that edit; the editor loads Hiryu once and the tests that edit and do not undo come last, one load each. */
    test_09b_redirected_normal_shows_its_chain();
    test_a_whiff_value_that_is_not_a_number_changes_nothing();
    test_an_out_of_range_bounce_property_stops_the_readout();
    test_the_normal_whiff_table_applies_and_undoes();
    test_physics_readouts_read_as_python_formats_them();
    test_command_normal_cancel_status_for_all_overrides();
    test_09_cancel_options_and_overrides();
    test_the_special_whiff_writes_every_entry_of_the_animation();
    test_special_cancel_versions();
    test_separate_cancel_mode_without_edits_is_transient();
    test_the_cancel_key_falls_back_to_the_special_move_key();
    app_test_shared_close();
}
