
#include "app_test.h"

void suite_app_inspector(void);

/* The suite's one editor (Ryu, as app_new loads it), borrowed: a test that changes the selected tab or the status line
 * puts them back (keep_ui / restore_ui) before app_test_shared_end. */
#define OPEN()                             App *app = app_test_shared_get(0);     CHECK(app != NULL);                    if (!app) return;                      Tkc *tk = app->tk;                     CHECK(app->insp != NULL);              if (!app->insp) {                          app_test_shared_end();                 return;                            }

#define R(...) (TKC(tk, __VA_ARGS__), tkc_result(tk))

/* the ui a test may move: the inspector's selected tab, the workspace tab and the status line */
typedef struct {
    char *insp_tab, *workspace, *status;
} KeptUi;

static KeptUi keep_ui(App *app)
{
    Tkc *tk = app->tk;
    KeptUi k;
    k.insp_tab = util_xstrdup(R(app->insp, "select"));
    k.workspace = util_xstrdup(R(app->workspaces, "select"));
    k.status = util_xstrdup(tkc_var_get(tk, app->var_status));
    return k;
}

static void restore_ui(App *app, KeptUi *k)
{
    Tkc *tk = app->tk;
    TKC(tk, app->insp, "select", k->insp_tab);
    TKC(tk, app->workspaces, "select", k->workspace);
    app_set_status(app, k->status);
    free(k->insp_tab);
    free(k->workspace);
    free(k->status);
}

/* Polish14Tests, tools/move_editor/test_polish14.py. */
static void test_inspector_has_three_merged_tabs_with_every_old_section(void)
{
    OPEN();
    static const char *const names[] = {"Hit, Guard & Stun", "Knockback & Bounce", "Gauge, Cancels & Other"};
    static const size_t counts[] = {2, 5, 4};
    TKC(tk, app->insp, "tabs");
    StrList tabs = tkc_result_list(tk);
    CHECK_INT_EQ(tabs.n, 3);
    CHECK_INT_EQ(app->insp_flows.n, 3);
    for (size_t i = 0; i < tabs.n && i < 3; i++)
        CHECK_STR_EQ(R(app->insp, "tab", tabs.v[i], "-text"), names[i]);
    for (size_t i = 0; i < app->insp_flows.n && i < 3; i++)
        CHECK_INT_EQ(column_flow_n_cells(app->insp_flows.v[i]), counts[i]);
    const char *const vars[] = {app->var_hd_damage, app->var_hd_guard, app->var_hd_power, app->var_bounce_prop,
                                app->var_hd_shc, app->var_cancel_jump, app->var_hd_mark};
    static const char *const classes[] = {"TSpinbox", "TCombobox", "TSpinbox", "TCombobox",
                                         "TSpinbox", "TCheckbutton", "TSpinbox"};
    for (size_t i = 0; i < sizeof vars / sizeof vars[0]; i++) {
        char *path = app_test_find_by_var(tk, app->insp, classes[i], vars[i]);
        CHECK(path != NULL);
        free(path);
    }
    CHECK(app->cb_kd_preset != NULL);
    if (app->cb_kd_preset) CHECK_STR_EQ(R("winfo", "exists", app->cb_kd_preset), "1");
    strlist_free(&tabs);
    app_test_shared_end();
}

/* Polish14Tests, tools/move_editor/test_polish14.py. */
static void test_inspector_cells_reflow_by_width(void)
{
    OPEN();
    CHECK_INT_EQ(app->insp_flows.n, 3);
    if (app->insp_flows.n == 3) {
        ColumnFlow *flow = app->insp_flows.v[2]; /* left laid out for 9000 pixels: the last test of the suite */
        tkc_update(tk);
        int want = COL_FLOW_MIN_CELL_WIDTH;
        for (size_t i = 0; i < column_flow_n_cells(flow); i++) {
            int req = atoi(R("winfo", "reqwidth", column_flow_cell_at(flow, i))) + 4;
            if (req > want) want = req;
        }
        const int widths[] = {300, 2 * want, 3 * want + 50, 9000};
        const int cols[] = {1, 2, 3, 4};
        for (size_t i = 0; i < 4; i++) {
            column_flow_layout(flow, true, widths[i]);
            CHECK_INT_EQ(column_flow_cols(flow), cols[i]);
            for (size_t j = 0; j < column_flow_n_cells(flow); j++) {
                TKC(tk, "grid", "info", column_flow_cell_at(flow, j));
                char *info = util_xstrdup(tkc_result(tk));
                CHECK_INT_EQ(atoi(R("dict", "get", info, "-row")), (int)j / cols[i]);
                CHECK_INT_EQ(atoi(R("dict", "get", info, "-column")), (int)j % cols[i]);
                free(info);
            }
        }
    }
    app_test_shared_end();
}

/* Polish14Tests, tools/move_editor/test_polish14.py. */
static void test_inspector_cells_are_made_in_reading_order(void)
{
    OPEN();
    CHECK_INT_EQ(app->insp_flows.n, 3);
    for (size_t i = 0; i < app->insp_flows.n; i++) {
        ColumnFlow *flow = app->insp_flows.v[i];
        TKC(tk, "winfo", "children", column_flow_path(flow));
        StrList cells = tkc_result_list(tk);
        CHECK_INT_EQ(cells.n, column_flow_n_cells(flow));
        for (size_t j = 0; j < cells.n; j++)
            CHECK_STR_EQ(cells.v[j], column_flow_cell_at(flow, j));
        strlist_free(&cells);
    }
    app_test_shared_end();
}

/* Polish14Tests, tools/move_editor/test_polish14.py. */
static void test_ctrl_tab_cycles_the_three_tabs(void)
{
    OPEN();
    KeptUi kept = keep_ui(app);
    static const char *const want[] = {"Knockback & Bounce", "Gauge, Cancels & Other",
                                       "Hit, Guard & Stun", "Knockback & Bounce"};
    TKC(tk, app->insp, "select", "0");
    for (size_t i = 0; i < sizeof want / sizeof want[0]; i++) {
        app_key_inspector(app, 1);
        char *selected = util_xstrdup(R(app->insp, "select"));
        CHECK_STR_EQ(R(app->insp, "tab", selected, "-text"), want[i]);
        free(selected);
    }
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Inspector: Knockback & Bounce.");
    restore_ui(app, &kept);
    app_test_shared_end();
}

/* Polish14Tests, tools/move_editor/test_polish14.py. */
static void test_inspector_column_width_follows_the_content(void)
{
    OPEN();
    ColumnFlow *flow = column_flow_new(tk, ".", COL_FLOW_MIN_CELL_WIDTH);
    const char *a = column_flow_cell(flow), *b = column_flow_cell(flow);
    char wide[151];
    memset(wide, 'x', sizeof wide - 1);
    wide[sizeof wide - 1] = '\0';
    const char *label = TKW(tk, "ttk::label", a, "label", "-text", wide);
    TKC(tk, "pack", label);
    TKC(tk, "pack", TKW(tk, "ttk::label", b, "label", "-text", "y"));
    tkc_update(tk);
    column_flow_layout(flow, true, 1000);
    CHECK_INT_EQ(column_flow_cols(flow), 1);
    TKC(tk, label, "configure", "-text", "x");
    tkc_update(tk);
    column_flow_layout(flow, true, 1000);
    CHECK_INT_EQ(column_flow_cols(flow), 2);
    tkc_destroy(tk, column_flow_path(flow));
    app_test_shared_end();
}

/* NavigationKeyTests, tools/move_editor/test_keyboard2.py. */
static void test_ctrl_tab_cycles_the_inspector_tabs_both_ways(void)
{
    OPEN();
    KeptUi kept = keep_ui(app);
    TKC(tk, app->workspaces, "select", app->ws_char);
    TKC(tk, app->insp, "select", "0");
    const char *keys[] = {"Control-Tab", "Control-Shift-Tab", "Control-Shift-Tab", "Control-Tab"};
    const char *indices[] = {"1", "0", "2", "0"};
    for (size_t i = 0; i < 4; i++) {
        CHECK(app_press_key(app, keys[i], NULL, 0));
        CHECK_STR_EQ(R(app->workspaces, "select"), app->ws_move);
        CHECK_STR_EQ(R(app->insp, "index", "current"), indices[i]);
    }
    restore_ui(app, &kept);
    app_test_shared_end();
}

typedef struct {
    const char *var, *key, *label;
} InspectorTip;

static void check_field_tip(App *app, const char *widget, const char *key)
{
    const char *want = tooltip_field(key);
    const ToolTip *tip = tooltip_of(app->tips, widget);
    CHECK(want && *want);
    CHECK_STR_EQ(tip ? tooltip_text(tip) : "", want);
}

/* which expected members a control or a label of the inspector was found for */
typedef struct {
    bool *var, *label; /* one flag per expected entry */
} InspectorSeen;

static void check_inspector_tips(App *app, const char *parent, const InspectorTip *expected, size_t n,
                                 InspectorSeen *seen)
{
    Tkc *tk = app->tk;
    const char *class_name = R("winfo", "class", parent);
    bool uses_variable = !strcmp(class_name, "TScale") || !strcmp(class_name, "TCheckbutton");
    if (uses_variable || !strcmp(class_name, "TSpinbox") || !strcmp(class_name, "TEntry") ||
        !strcmp(class_name, "TCombobox")) {
        const char *var = R(parent, "cget", uses_variable ? "-variable" : "-textvariable");
        const char *key = NULL;
        for (size_t i = 0; i < n; i++)
            if (expected[i].var && !strcmp(var, expected[i].var)) {
                key = expected[i].key;
                seen->var[i] = true;
                break;
            }
        CHECK(key != NULL);
        if (key) check_field_tip(app, parent, key);
    } else if (!strcmp(class_name, "TButton")) {
        const char *text = R(parent, "cget", "-text");
        CHECK(!strcmp(text, "Apply Preset") || !strcmp(text, "Update pl_gauge_add") || !strcmp(text, "Add From") ||
              !strcmp(text, "Remove From") || !strcmp(text, "Share Move Group") || !strcmp(text, "Split Versions"));
        CHECK(tooltip_has(app->tips, parent));
    } else if (!strcmp(class_name, "TLabel")) {
        const char *text = R(parent, "cget", "-text");
        for (size_t i = 0; i < n; i++)
            if (expected[i].label && !strcmp(text, expected[i].label)) {
                seen->label[i] = true;
                check_field_tip(app, parent, expected[i].key);
                break;
            }
    }

    TKC(tk, "winfo", "children", parent);
    StrList children = tkc_result_list(tk);
    for (size_t i = 0; i < children.n; i++)
        check_inspector_tips(app, children.v[i], expected, n, seen);
    strlist_free(&children);
}

static void test_every_inspector_control_has_its_tooltip(void)
{
    OPEN();
    (void)tk;
    /* Python's explicit FIELD_TOOLTIPS keys and label text in _build_inspector. */
    const InspectorTip expected[] = {
        {app->var_pds_exempt, "pds_exempt", NULL},
        {app->var_pds_group, "pds_group", "Group (0=default):"},
        {app->var_pds_free_uses, "pds_free_uses", "Free Uses (0=default 3):"},
        {app->var_pds_install, "pds_install", NULL},
        {app->var_hd_comment, "hd_comment", NULL},
        {app->var_hd_damage, "hd_damage", "Damage on Hit:"},
        {app->var_hd_special, "hd_special", NULL},
        {app->var_hd_hyper, "hd_hyper", NULL},
        {app->var_hd_cls40, "hd_cls40", NULL},
        {app->var_hd_cls80, "hd_cls80", NULL},
        {app->var_hd_no_chip, "hd_no_chip", NULL},
        {app->var_hd_no_scale, "hd_no_scale", NULL},
        {app->var_hd_no_combo, "hd_no_combo", NULL},
        {app->var_hd_no_ko, "hd_no_ko", NULL},
        {app->var_hd_guard, "hd_guard", NULL},
        {app->var_hd_strength, "hd_strength", NULL},
        {app->var_hd_k_low, "hd_k_low", NULL},
        {app->var_hd_k_back_max, "hd_k_back_max", NULL},
        {app->var_hd_element, "hd_element", NULL},
        {app->var_hd_hit_stop, "hd_hit_stop", "Hitstop:"},
        {app->var_hd_guard_time, "hd_guard_time", "Blockstun (0=default):"},
        {app->var_hd_sandbag_time, "hd_sandbag", "Air Tech Lockout:"},
        {app->var_hd_sleep_time, "hd_sleep", "Down Time:"},
        {app->var_hd_catch_ng, "hd_catch_ng", "Throw Invuln:"},
        {app->var_hd_piyo, "hd_piyo", "Dizzy/Stun:"},
        {app->var_hd_hit_cnt, "hd_hit_cnt", "Hit Count:"},
        {app->var_hd_jug, "hd_jug", "Armor Damage:"},
        {app->var_hd_abyss_jug, "hd_abyss_jug", "Abyss Armor Dmg:"},
        {app->var_hd_kd_preset, "hd_kd_preset", NULL},
        {app->var_hd_dm_no, "hd_dm_no", NULL},
        {app->var_hd_black_combo, "hd_black_combo", NULL},
        {app->var_hd_aerial_fin, "hd_aerial_fin", NULL},
        {app->var_hd_fly_screen, "hd_fly_screen", NULL},
        {app->var_hd_no_vec, "hd_no_vec", NULL},
        {app->var_hd_no_zu, "hd_no_zu", NULL},
        {app->var_hd_pull, "hd_pull", NULL},
        {app->var_hd_no_weight, "hd_no_weight", NULL},
        {app->var_hd_power, "hd_power", "Knockback Power (0..15):"},
        {app->var_hd_vector, "hd_vector", "Launch Angle (0..31):"},
        {app->var_bounce_prop, "hd_bounce_prop", NULL},
        {app->var_bounce_need_air, "hd_bounce_air", NULL},
        {app->var_bounce_no_fly, "hd_bounce_nofly", NULL},
        {app->var_bounce_height, "hd_bounce_height", NULL},
        {app->var_air_level, "hd_air_level", NULL},
        {app->var_air_on, "hd_air_on", NULL},
        {app->var_air_down, "hd_air_down", NULL},
        {app->var_air_launch, "hd_air_launch", NULL},
        {app->var_air_vector, "hd_air_vector", "Air Launch Angle (0..31):"},
        {app->var_air_power, "hd_air_power", "Air Knockback Power (0..15):"},
        {app->var_ground_level, "hd_ground_level", NULL},
        {app->var_ground_on, "hd_ground_on", NULL},
        {app->var_ground_down, "hd_ground_down", NULL},
        {app->var_ground_launch, "hd_ground_launch", NULL},
        {app->var_ground_vector, "hd_ground_vector", "Ground Launch Angle (0..31):"},
        {app->var_ground_power, "hd_ground_power", "Ground Knockback Power (0..15):"},
        {app->var_hd_shc, "hd_shc", "On Hit Base (0..63):"},
        {app->var_hd_shc_nogauge, "hd_shc_nogauge", NULL},
        {app->var_whiff_sp_amt, "whiff_sp", "On Whiff (Special Move):"},
        {NULL, "gauge_note", "On Whiff for normals is one table for every character: Tables workspace."},
        {app->var_cancel_jump, "cancel_jump", NULL},
        {app->var_cancel_special, "cancel_special", NULL},
        {app->var_cancel_hyper, "cancel_hyper", NULL},
        {app->var_cancel_separate, "cancel_separate", NULL},
        {app->var_rbeat_default, "rbeat_default", NULL},
        {app->var_rbeat_on, "rbeat_on", NULL},
        {app->var_rbeat_pct, "rbeat_pct", "Damage after one (%):"},
        {app->var_chains_on, "chains_on", NULL},
        {app->var_from_src, "from_src", "Source:"},
        {app->var_hd_mark, "hd_mark", "Hit Spark:"},
        {app->var_hd_se, "hd_se", "Hit Sound:"},
        {app->var_hd_score, "hd_score", "Score:"},
        {app->var_hd_range, "hd_range", "Range Byte:"},
        {app->var_hd_cpu_ans, "hd_cpu_ans", "AI Answer:"},
        {app->var_hd_rbox1, "hd_rbox1", "AI Range Box 1:"},
        {app->var_hd_rbox2, "hd_rbox2", "AI Range Box 2:"},
        {app->var_hd_unk13, "hd_unk13", "Special Flag (unk_13):"},
        {app->var_hd_unk15, "hd_unk15", "Hyper/Move ID (unk_15):"},
        {app->var_hd_unk1a0, "hd_unk1a0", "Extra Hit Stun (unk_1a[0]):"},
        {app->var_hd_unk1a1, "hd_unk1a1", "Ex Flags (unk_1a[1]):"},
    };

    /* every control and label of the inspector has an entry above (and its tip), and every entry above has its control
     * and its label: a control or label that goes missing fails here, one that is added fails in check_inspector_tips */
    enum { N_EXPECTED = sizeof expected / sizeof expected[0] };
    bool var_seen[N_EXPECTED] = {false}, label_seen[N_EXPECTED] = {false};
    InspectorSeen seen = {var_seen, label_seen};
    check_inspector_tips(app, app->insp, expected, N_EXPECTED, &seen);
    for (size_t i = 0; i < N_EXPECTED; i++) {
        if (expected[i].var && !var_seen[i]) fprintf(stderr, "inspector: no control for tip %s\n", expected[i].key);
        if (expected[i].label && !label_seen[i]) fprintf(stderr, "inspector: no label for tip %s\n", expected[i].key);
        CHECK(!expected[i].var || var_seen[i]);
        CHECK(!expected[i].label || label_seen[i]);
    }
    app_test_shared_end();
}

static void test_the_vector_spinbox_and_slider_ranges(void)
{
    OPEN();
    char *spin = app_test_find_by_var(tk, app->insp, "TSpinbox", app->var_hd_vector);
    char *scale = app_test_find_by_var(tk, app->insp, "TScale", app->var_hd_vector);
    CHECK(spin != NULL && scale != NULL);
    if (spin && scale) {
        CHECK_INT_EQ(atoi(R(spin, "cget", "-from")), -128);
        CHECK_INT_EQ(atoi(R(spin, "cget", "-to")), 127);
        CHECK_INT_EQ(atoi(R(scale, "cget", "-from")), 0);
        CHECK_INT_EQ(atoi(R(scale, "cget", "-to")), 31);
    }
    free(spin);
    free(scale);
    app_test_shared_end();
}

void suite_app_inspector(void)
{
    test_inspector_has_three_merged_tabs_with_every_old_section();
    test_inspector_cells_are_made_in_reading_order();
    test_ctrl_tab_cycles_the_three_tabs();
    test_inspector_column_width_follows_the_content();
    test_ctrl_tab_cycles_the_inspector_tabs_both_ways();
    test_every_inspector_control_has_its_tooltip();
    test_the_vector_spinbox_and_slider_ranges();
    test_inspector_cells_reflow_by_width(); /* last: it leaves the flow laid out for 9000 pixels */
    app_test_shared_close();
}
