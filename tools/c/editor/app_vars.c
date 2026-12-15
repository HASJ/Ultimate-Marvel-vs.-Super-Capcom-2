/* app_vars: the state of MoveEditorApp.__init__ (tools/move_editor/app.py:345-448, with _init_key_state of
 * key_actions.py:31-35), the Tk variables of _init_vars (472-622), the choice models of 452-459 and the constants of
 * 149-191 the sections share. See app_vars_fields.inc for what each field owns.
 *
 * Where it differs from app.py, and why:
 * - each Tk variable is "::mv::<the attribute without var_>" (tkinter's PY_VARn names cannot be found by a name); the
 *   dict var_show_layer is the array var_show_layer[i], "::mv::show_layer_<APP_BOX_SLOT_ORDER[i]>", and the list
 *   var_whiff_normal the array var_whiff_normal[i], "::mv::whiff_normal_<i>", with n_whiff_normal its length;
 * - a variable holds the text Tcl gives the Python value: a BooleanVar True "1" and False "0", an IntVar the decimal
 *   digits (0x60 is "96"), the DoubleVar var_speed "1.0";
 * - the bounce rules, the cancel rules and the whiff gauge table are parsed after the theme is made (app.py parses
 *   them first): a missing src/pl_act.c dies the same way, only later;
 * - the dicts and sets of __init__ are StrMaps or VECs (see app_vars_fields.inc); a queue or a thread of app.py is a
 *   pointer to a type of the section that uses it, NULL until that section makes one;
 * - _key_ctx is key_ctx_keysym ("") and key_ctx_state (0); _box_burst None is box_burst.active false;
 * - app_wire records the AppField in a widget-path map for tests, where Python attaches callables to the widget. */
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "constants.h"
#include "util.h"

const AppBoxColor APP_BOX_COLORS[8] = {
    {"atck_box", "#ff3b30", "Attack Box 1"},      {"atck_box2", "#ff9500", "Attack Box 2 / Throw"},
    {"body_box0", "#3898ff", "Hurtbox 0 (Head)"}, {"body_box1", "#00c7be", "Hurtbox 1 (Torso)"},
    {"body_box2", "#2b6cb0", "Hurtbox 2 (Legs)"}, {"body_box3", "#5ac8fa", "Hurtbox 3 (Extra)"},
    {"catch_box", "#34c759", "Throw Hurtbox"},    {"push_box", "#ffd60a", "Pushbox"},
};
const char *const APP_BOX_SLOT_ORDER[8] = {"atck_box",  "atck_box2", "body_box0", "body_box1",
                                           "body_box2", "body_box3", "catch_box", "push_box"};
const char *const APP_LIVE_COLS[5] = {"st", "act", "rec", "hit", "blk"};
const char *const APP_LIVE_DIFF_BG = "#ffb3b3";

static double clock_seconds(void)
{
    LARGE_INTEGER count, frequency;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&count);
    return (double)count.QuadPart / (double)frequency.QuadPart;
}

double (*app_clock)(void) = clock_seconds;
bool (*app_render_sprite)(PlDatArchive *, int64_t, int64_t, bool, const int64_t *, int64_t, PlImage *) =
    pl_dat_render_sprite;

AppField *app_wire(App *app, const char *widget, const char *var, AppFieldApplyFn apply, void *ctx, bool numeric,
                   int64_t lo, int64_t hi, const char *name, bool real, bool is_spinbox)
{
    AppField *f = app_wire_field(app->tk, widget, var, app->var_status, apply, ctx, numeric, lo, hi, name, real,
                                 is_spinbox);
    AppField *previous = app_field_of(app, widget);
    if (previous) app_field_set_registry(previous, NULL);
    smap_set(&app->fields, widget, (SmapVal){.p = f});
    app_field_set_registry(f, &app->fields);
    return f;
}

AppField *app_field_of(const App *app, const char *widget)
{
    SmapVal field;
    return smap_get(&app->fields, widget, &field) ? field.p : NULL;
}

static const char *new_var(Tkc *tk, const char *name, const char *value)
{
    const char *var = tkc_var(tk, name);
    tkc_var_set(tk, var, value);
    return var;
}

/* One variable of _init_vars: the field it goes in, its name without "::mv::", the Tcl text of its default */
typedef struct {
    const char **field;
    const char *name;
    const char *value;
} VarDef;

/* The state of __init__ that is not zero, NULL or empty */
static void init_state(App *app)
{
    c_data_parse_bounce_rules(app->repo_root, &app->bounce_rules);
    c_data_parse_cancel_rules(app->repo_root, &app->cancel_rules);
    c_data_parse_rbeat_rules(app->repo_root, &app->rbeat_rules);
    app->rbeat_default = c_data_parse_rbeat_default(app->repo_root, app->char_id, app->rbeat_default_air);
    c_data_parse_chain_off_rules(app->repo_root, &app->chain_off_rules);
    c_data_parse_nml_from_rules(app->repo_root, &app->from_rules);
    c_data_parse_pds(app->repo_root, &app->pds_data);
    app->from_normals_char = -1;
    smap_init(&app->chain_tables);
    c_data_parse_atck_gauge_tbl(app->repo_root, &app->atck_gauge_tbl);

    app->overrides = pyjson_new_object();
    app->overrides_saved = pyjson_new_object();
    smap_init(&app->ov_vars);
    smap_init(&app->ov_flags);
    smap_init(&app->ov_widgets);
    smap_init(&app->assist_widgets);
    smap_init(&app->timer_vars);
    smap_init(&app->src_after);
    app->current_version_key = util_xstrdup("*");

    smap_init(&app->sprite_cache);
    app->origin_px_x = 280.0;
    app->origin_px_y = 380.0;
    app->selected_box_slot = APP_BOX_SLOT_ORDER[0];

    smap_init(&app->fields);
    smap_init(&app->key_handlers);
    app->key_ctx_keysym = "";
    app->key_ctx_state = 0;
    app->box_burst.active = false;
    smap_init(&app->saved_sashes);
    smap_init(&app->folded_groups);
    smap_init(&app->frame_groups);
    smap_init(&app->em_by_key);
    smap_init(&app->cat_by_key);
    app->live_default_bg = util_xstrdup(theme_c(app->theme, "field_bg"));
    backup_git_manager_init(&app->backup_mgr, app->repo_root);
}

/* _init_vars (app.py:472-622) */
static void init_vars(App *app)
{
    Tkc *tk = app->tk;
    char flag1_text[] = "flag1 \xe2\x86\x92 atck"; /* U+2192 */
    StrBuf bounce;
    sb_init(&bounce);
    sb_printf(&bounce, "0: %s (%s)", constants_bounce_props[0].name, constants_bounce_props[0].desc);
    const VarDef defs[] = {
        {&app->var_char, "char", ""},
        {&app->var_palette, "palette", "Color 1 (LP)"},
        {&app->var_form, "form", ""},
        {&app->var_category, "category", "All Categories"},
        {&app->var_action, "action", ""},
        {&app->var_move, "move", "(All / None)"},
        {&app->var_version, "version", "All versions"},
        {&app->var_sync_action_hit, "sync_action_hit", "1"},
        {&app->var_update_ml, "update_ml", "0"},
        {&app->var_balance_doc, "balance_doc", "1"}, /* Save writes the balance document (app_balance_doc.c) */
        {&app->var_atck, "atck", ""},
        {&app->var_hit_row, "hit_row", "0"},
        {&app->var_move_timing, "move_timing", "Select a Move to see chained states and code timers."},
        {&app->var_move_notes, "move_notes", ""},
        {&app->var_live_props, "live_props", ""},
        {&app->var_live_measured, "live_measured", ""},
        {&app->var_live_recipe, "live_recipe", ""},
        /* viewer options (var_show_layer below) */
        {&app->var_zoom, "zoom", "3"},
        {&app->var_aspect_43, "aspect_43", "1"},
        {&app->var_face_right, "face_right", "1"},
        {&app->var_show_traj, "show_traj", "1"},
        {&app->var_show_range, "show_range", "0"},
        {&app->var_show_shots, "show_shots", "1"},
        {&app->var_show_saved, "show_saved", "1"}, /* the saved boxes as ghosts (app_changes.c) */
        {&app->var_clone_shared, "clone_shared", "1"},
        {&app->var_group_edit, "group_edit", "1"},
        /* playback options */
        {&app->var_loop, "loop", "1"},
        {&app->var_speed, "speed", "1.0"},
        {&app->var_frame_status, "frame_status", "Frame 0/0 | Tick 0/0"},
        {&app->var_timing_summary, "timing_summary", "Startup: - | Active: - | Recovery: - | Total: -"},
        /* the frame inspector (CG_FRAME) */
        {&app->var_fr_ctr, "fr_ctr", "1"},
        {&app->var_fr_spr, "fr_spr", "0"},
        {&app->var_fr_box, "fr_box", "0"},
        {&app->var_fr_atk, "fr_atk", "0"},
        {&app->var_fr_ate, "fr_ate", "0"},
        {&app->var_fr_ng, "fr_ng", "0"},
        {&app->var_fr_flag1, "fr_flag1", "0"},
        {&app->var_fr_se, "fr_se", "0"},
        {&app->var_sound_name, "sound_name", "no sound"},
        {&app->var_sound_new, "sound_new", ""},
        {&app->var_fr_zoom, "fr_zoom", "0"},
        {&app->var_fr_prio, "fr_prio", "0"},
        {&app->var_fr_shadow, "fr_shadow", "0"},
        {&app->var_fr_prm, "fr_prm", "0"},
        {&app->var_fr_type, "fr_type", "0"},
        {&app->var_fr_spawn, "fr_spawn", "0"},
        {&app->var_flag1_text, "flag1_text", flag1_text},
        {&app->var_fr_flag2, "fr_flag2", "0"},
        {&app->var_fr_rival, "fr_rival", "0"},
        /* the selected HitBox inspector */
        {&app->var_hb_slot, "hb_slot", "atck_box"},
        {&app->var_hb_slot_disp, "hb_slot_disp", "atck_box"},
        {&app->var_hb_slot_note, "hb_slot_note", ""},
        {&app->var_hb_id, "hb_id", "0"},
        {&app->var_hb_x, "hb_x", "0"},
        {&app->var_hb_w, "hb_w", "0"},
        {&app->var_hb_y, "hb_y", "0"},
        {&app->var_hb_h, "hb_h", "0"},
        {&app->var_hb_throw_bit, "hb_throw_bit", "0"},
        {&app->var_hb_body3_type, "hb_body3_type", "0x0000 (Type 4)"},
        {&app->var_hb_lift_on, "hb_lift_on", "0"},
        {&app->var_hb_lift, "hb_lift", "0"},
        {&app->var_hb_lift_note, "hb_lift_note", ""},
        {&app->var_hb_push_stance, "hb_push_stance", "0: Stand (252)"},
        {&app->var_hb_share_info, "hb_share_info", ""},
        /* move properties: HIT_DATA, bounce and whiff (var_whiff_normal below) */
        {&app->var_hd_comment, "hd_comment", ""},
        {&app->var_hd_summary, "hd_summary", ""},
        {&app->var_hd_damage, "hd_damage", "0"},
        {&app->var_hd_chip_info, "hd_chip_info", "Chip: 0"},
        {&app->var_hd_special, "hd_special", "0"},
        {&app->var_hd_hyper, "hd_hyper", "0"},
        {&app->var_hd_cls40, "hd_cls40", "0"},
        {&app->var_hd_cls80, "hd_cls80", "0"},
        {&app->var_hd_no_chip, "hd_no_chip", "0"},
        {&app->var_hd_no_weight, "hd_no_weight", "0"},
        {&app->var_hd_no_scale, "hd_no_scale", "0"},
        {&app->var_hd_no_combo, "hd_no_combo", "0"},
        {&app->var_hd_no_ko, "hd_no_ko", "0"},
        {&app->var_hd_black_combo, "hd_black_combo", "0"},
        {&app->var_hd_aerial_fin, "hd_aerial_fin", "0"},
        {&app->var_hd_shc, "hd_shc", "0"},
        {&app->var_hd_shc_nogauge, "hd_shc_nogauge", "0"},
        {&app->var_hd_meter_info, "hd_meter_info", ""},
        {&app->var_whiff_sp_amt, "whiff_sp_amt", "0"},
        {&app->var_whiff_sp_label, "whiff_sp_label", "No special whiff call matched"},
        {&app->var_hd_guard, "hd_guard", constants_guard_type_name(0)},
        {&app->var_hd_strength, "hd_strength", constants_strength_level_name(0x10)},
        {&app->var_hd_k_low, "hd_k_low", "0"},
        {&app->var_hd_k_back_max, "hd_k_back_max", "0"},
        {&app->var_hd_element, "hd_element", constants_element_name(0)},
        {&app->var_hd_hit_stop, "hd_hit_stop", "0"},
        {&app->var_hd_guard_time, "hd_guard_time", "0"},
        {&app->var_hd_guard_time_eff, "hd_guard_time_eff", ""},
        {&app->var_hd_sandbag_time, "hd_sandbag_time", "0"},
        {&app->var_hd_sleep_time, "hd_sleep_time", "0"},
        {&app->var_hd_catch_ng, "hd_catch_ng", "0"},
        {&app->var_hd_piyo, "hd_piyo", "0"},
        {&app->var_hd_hit_cnt, "hd_hit_cnt", "0"},
        {&app->var_hd_jug, "hd_jug", "0"},
        {&app->var_hd_abyss_jug, "hd_abyss_jug", "0"},
        {&app->var_hd_kd_preset, "hd_kd_preset", "Select preset to apply..."},
        {&app->var_hd_dm_no, "hd_dm_no", constants_dm_type(0)->name},
        {&app->var_hd_dm_desc, "hd_dm_desc", ""},
        {&app->var_hd_fly_screen, "hd_fly_screen", "0"},
        {&app->var_hd_no_vec, "hd_no_vec", "0"},
        {&app->var_hd_no_zu, "hd_no_zu", "0"},
        {&app->var_hd_pull, "hd_pull", "0"},
        {&app->var_hd_power, "hd_power", "0"},
        {&app->var_hd_vector, "hd_vector", "0"},
        {&app->var_hd_physics_detail, "hd_physics_detail", ""},
        /* bounce */
        {&app->var_bounce_prop, "bounce_prop", bounce.s},
        {&app->var_bounce_need_air, "bounce_need_air", "1"},
        {&app->var_bounce_no_fly, "bounce_no_fly", "1"},
        {&app->var_bounce_height, "bounce_height", "0.0"},
        /* against an airborne opponent */
        {&app->var_hd_audit, "hd_audit", ""},
        {&app->var_air_level, "air_level", APP_AIR_LEVELS[0]},
        {&app->var_air_on, "air_on", "0"},
        {&app->var_air_down, "air_down", APP_AIR_DOWNS[0]},
        {&app->var_air_launch, "air_launch", "0"},
        {&app->var_air_vector, "air_vector", "0"},
        {&app->var_air_power, "air_power", "0"},
        /* against a grounded opponent */
        {&app->var_ground_level, "ground_level", APP_AIR_LEVELS[0]},
        {&app->var_ground_on, "ground_on", "0"},
        {&app->var_ground_down, "ground_down", APP_AIR_DOWNS[0]},
        {&app->var_ground_launch, "ground_launch", "0"},
        {&app->var_ground_vector, "ground_vector", "0"},
        {&app->var_ground_power, "ground_power", "0"},
        /* cancel options */
        {&app->var_cancel_status, "cancel_status", "Cancel Options: -"},
        {&app->var_cancel_jump, "cancel_jump", "0"},
        {&app->var_cancel_special, "cancel_special", "0"},
        {&app->var_cancel_hyper, "cancel_hyper", "0"},
        {&app->var_cancel_separate, "cancel_separate", "0"},
        {&app->var_rbeat_default, "rbeat_default", "1"},
        {&app->var_rbeat_on, "rbeat_on", "1"},
        {&app->var_rbeat_pct, "rbeat_pct", "80"},
        {&app->var_rbeat_status, "rbeat_status", "Reverse beat: -"},
        {&app->var_chains_on, "chains_on", "1"},
        {&app->var_from_status, "from_status", "From limits: -"},
        {&app->var_from_src, "from_src", ""},
        {&app->var_pds_status, "pds_status", "PDS: -"},
        {&app->var_pds_exempt, "pds_exempt", "0"},
        {&app->var_pds_group, "pds_group", "0"},
        {&app->var_pds_free_uses, "pds_free_uses", "0"},
        {&app->var_pds_install, "pds_install", "0"},
        /* presentation and AI */
        {&app->var_hd_mark, "hd_mark", "0"},
        {&app->var_hd_se, "hd_se", "0"},
        {&app->var_hd_score, "hd_score", "4"},
        {&app->var_hd_range, "hd_range", "96"}, /* 0x60 */
        {&app->var_hd_cpu_ans, "hd_cpu_ans", "0"},
        {&app->var_hd_rbox1, "hd_rbox1", "0"},
        {&app->var_hd_rbox2, "hd_rbox2", "0"},
        {&app->var_hd_unk13, "hd_unk13", "0"},
        {&app->var_hd_unk15, "hd_unk15", "0"},
        {&app->var_hd_unk1a0, "hd_unk1a0", "0"},
        {&app->var_hd_unk1a1, "hd_unk1a1", "0"},
        {&app->var_status, "status", "Ready."},
        {&app->var_theme, "theme", theme_mode(app->theme)},
    };
    for (size_t i = 0; i < sizeof defs / sizeof defs[0]; i++) *defs[i].field = new_var(tk, defs[i].name, defs[i].value);
    sb_free(&bounce);

    char name[48];
    for (size_t i = 0; i < 8; i++) {
        snprintf(name, sizeof name, "show_layer_%s", APP_BOX_SLOT_ORDER[i]);
        app->var_show_layer[i] = new_var(tk, name, "1");
    }
    app->n_whiff_normal = app->atck_gauge_tbl.n < 4 ? app->atck_gauge_tbl.n : 4;
    for (size_t i = 0; i < app->n_whiff_normal; i++) {
        snprintf(name, sizeof name, "whiff_normal_%d", (int)i);
        app->var_whiff_normal[i] = new_var(tk, name, "");
        tkc_var_set_int(tk, app->var_whiff_normal[i], app->atck_gauge_tbl.v[i]);
    }
    app->suppress_callbacks = false;
}

/* The choice models of app.py:452-459 */
static void init_choices(App *app)
{
    Tkc *tk = app->tk;
    const char *vals[1 + CONSTANTS_N_ANIM_GROUPS];
    char *owned[CONSTANTS_N_ANIM_GROUPS];
    vals[0] = "All Categories";
    for (size_t i = 0; i < CONSTANTS_N_ANIM_GROUPS; i++) {
        const ConstIdNameDesc *g = &constants_anim_groups[i];
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%02d: %s (%s)", g->id, g->name, g->desc);
        owned[i] = sb_take(&sb);
        vals[1 + i] = owned[i];
    }
    choice_model_init(&app->cb_cat, tk, app->var_category);
    choice_model_set_values(&app->cb_cat, vals, 1 + CONSTANTS_N_ANIM_GROUPS);
    for (size_t i = 0; i < CONSTANTS_N_ANIM_GROUPS; i++) free(owned[i]);
    choice_model_set_current(&app->cb_cat, 0);
    choice_model_init(&app->cb_action, tk, app->var_action);
    choice_model_init(&app->cb_move, tk, app->var_move);
    choice_model_init(&app->cb_version, tk, app->var_version);
    choice_model_init(&app->cb_atck, tk, app->var_atck);
}

void app_vars_init(App *app)
{
    init_state(app);
    init_vars(app);
    init_choices(app);
}

static void free_snapshots(AppSnapshots *s)
{
    for (size_t i = 0; i < s->n; i++) app_snapshot_free(s->v[i]);
    VEC_FREE(s);
}

void app_vars_free(App *app)
{
    tkc_after_cancel(app->tk, &app->live_after_id);
    tkc_after_cancel(app->tk, &app->play_after_id);

    /* the model */
    if (app->char_data) {
        c_data_free(app->char_data);
        free(app->char_data);
        app->char_data = NULL;
    }
    move_catalog_catalog_free(app->char_catalog);
    app->char_catalog = NULL;
    if (app->pl_archive) {
        pl_dat_close(app->pl_archive);
        free(app->pl_archive);
        app->pl_archive = NULL;
    }
    c_data_bounce_rules_free(&app->bounce_rules);
    c_data_cancel_rules_free(&app->cancel_rules);
    c_data_rbeat_rules_free(&app->rbeat_rules);
    c_data_chain_off_rules_free(&app->chain_off_rules);
    c_data_nml_from_rules_free(&app->from_rules);
    c_data_pds_free(&app->pds_data);
    nml_cancels_normals_free(&app->from_normals);
    c_data_free_chain_tables(&app->chain_tables);
    VEC_FREE(&app->plain_redirect);
    VEC_FREE(&app->atck_gauge_tbl);

    /* the selection */
    VEC_FREE(&app->filtered_actions);
    state_groups_rows_free(&app->action_rows);
    state_groups_links_free(&app->state_links);
    editor_data_moves_free(&app->editor_moves);
    if (app->src_stage) {
        src_stage_close(app->src_stage);
        free(app->src_stage);
        app->src_stage = NULL;
    }
    pyjson_free(app->overrides);
    pyjson_free(app->overrides_saved);
    app->overrides = app->overrides_saved = NULL;
    smap_free(&app->ov_vars);
    smap_free(&app->ov_flags);
    smap_free(&app->ov_widgets);
    size_t it = 0;
    const char *key;
    SmapVal v;
    while (smap_next(&app->assist_widgets, &it, &key, &v)) {
        smap_free(v.p);
        free(v.p);
    }
    smap_free(&app->assist_widgets);
    smap_free(&app->timer_vars);
    smap_free(&app->src_after);
    if (app->live_c) {
        gen_row_free(app->live_c);
        free(app->live_c);
        app->live_c = NULL;
    }
    VEC_FREE(&app->move_dd);
    free(app->current_version_key);
    app->current_version_key = NULL;

    /* dirty flags and undo */
    for (size_t i = 0; i < app->edited_whiffs.n; i++) free(app->edited_whiffs.v[i].file_path);
    VEC_FREE(&app->edited_whiffs);
    free_snapshots(&app->undo_stack);
    free_snapshots(&app->redo_stack);
    app_snapshot_free(app->saved_baseline);
    app_snapshot_free(app->drag_pre_snapshot);
    app->saved_baseline = app->drag_pre_snapshot = NULL;

    /* Test in Game */
    if (app->test_proc) {
        proc_close(app->test_proc);
        free(app->test_proc);
        app->test_proc = NULL;
    }
    if (app->test_ml_backup) {
        editor_data_backup_free(app->test_ml_backup);
        free(app->test_ml_backup);
        app->test_ml_backup = NULL;
    }

    /* the canvas and the rest */
    smap_free(&app->sprite_cache);
    VEC_FREE(&app->box_screen_rects);
    VEC_FREE(&app->scrollers);
    /* A widget may still be alive when app_free runs. Its <Destroy> must not use the freed map. */
    it = 0;
    while (smap_next(&app->fields, &it, &key, &v)) app_field_set_registry(v.p, NULL);
    smap_free(&app->fields);
    smap_free(&app->key_handlers);
    smap_free(&app->saved_sashes);
    smap_free(&app->folded_groups);
    smap_free(&app->frame_groups);
    smap_free(&app->em_by_key);
    smap_free(&app->cat_by_key);
    free(app->tree_prefer);
    free(app->live_default_bg);
    app->tree_prefer = app->live_default_bg = NULL;
    backup_git_manager_free(&app->backup_mgr);

    choice_model_free(&app->cb_cat);
    choice_model_free(&app->cb_action);
    choice_model_free(&app->cb_move);
    choice_model_free(&app->cb_version);
    choice_model_free(&app->cb_atck);
}
