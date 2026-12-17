/* Suite char_panel: the Character workspace (editor/char_panel.c) on withdrawn roots.
 * Ports CharacterWorkspaceTests (tools/move_editor/test_char_workspace.py) and the three Character layout tests of
 * Polish14Tests (tools/move_editor/test_polish14.py).
 * type_value commits the field and looks at what the commit did: if it staged, there is one new op and one new undo
 * step. If it staged nothing and the field is valid, the op the panel builds for what it shows must stage nothing
 * through app_stage_op either: one that does shows a commit that did not call it, a failure. */
#include "app_test.h"

#include "char_props.h"
#include "pyfloat.h"
#include "src_stage.h"
#include "tooltip.h"

void suite_char_panel(void);

/* The shared editor (app_test.h, "one editor per suite") on character char_id; the test gives it back with
 * app_test_shared_end. */
#define OPEN(char_id)                                         \
    src_stage_set_temp_dir(test_tmp());                       \
    App *app = app_test_shared_get(char_id);                  \
    CHECK(app != NULL);                                       \
    if (!app) return;                                         \
    Tkc *tk = app->tk;                                        \
    if (!app->char_box || !app->char_cp) {                    \
        CHECK(!"the Character panel");                        \
        app_test_shared_end();                                \
        return;                                               \
    }

#define R(...) (TKC(tk, __VA_ARGS__), tkc_result(tk))

static AppCharField *field(const App *app, const char *ident);

/* The page as the source shows it: every field takes the source's value again and loses its red mark. A test that
 * typed into fields without committing, or left a constant invalid, calls this before it ends (app_test_shared_end
 * puts the data back, not the text of the fields). */
static void panel_back(App *app)
{
    app_refresh_src_panels(app, false);
    size_t it = 0;
    const char *ident;
    SmapVal v;
    while (smap_next(&app->char_fields, &it, &ident, &v))
        TKC_TRY(app->tk, ((const AppCharField *)v.p)->widget, "state", "!invalid");
    tkc_update(app->tk);
}

static AppCharField *field(const App *app, const char *ident)
{
    SmapVal v;
    return smap_get(&app->char_fields, ident, &v) ? v.p : NULL;
}

/* f["var"].get(); "" for a field that is not there (and a failed check) */
static const char *value_of(const App *app, const char *ident)
{
    const AppCharField *f = field(app, ident);
    CHECK(f != NULL);
    if (!f) fprintf(stderr, "char_panel: no field %s\n", ident);
    return f ? tkc_var_get(app->tk, f->var) : "";
}

static void put_text(App *app, const char *ident, const char *text)
{
    const AppCharField *f = field(app, ident);
    CHECK(f != NULL);
    if (f) tkc_var_set(app->tk, f->var, text);
}

static bool is_invalid(App *app, const char *ident)
{
    const AppCharField *f = field(app, ident);
    if (!f) return false;
    TKC(app->tk, f->widget, "instate", "invalid");
    return !strcmp(tkc_result(app->tk), "1");
}

/* Stage what the field shows, if the panel builds an op for it, through app_stage_op (what a commit of the field
 * calls). True when that staged something. */
static bool stage_shown(App *app, const char *ident)
{
    SrcOp op;
    if (!app_char_field_op(app, ident, &op)) return false;
    size_t ops = app->src_stage->ops.n;
    return app_stage_op(app, &op) || app->src_stage->ops.n != ops;
}

/* _type */
static void type_value(App *app, const char *ident, const char *text)
{
    put_text(app, ident, text);
    AppCharField *f = field(app, ident);
    if (!f) return;
    size_t ops = app->src_stage->ops.n, undo = app->undo_stack.n;
    app_field_commit(f->field, "enter"); /* a staged edit refreshes the panel, which may free f */
    if (app->src_stage->ops.n != ops || app->undo_stack.n != undo) {
        CHECK_INT_EQ(app->src_stage->ops.n, ops + 1);
        CHECK_INT_EQ(app->undo_stack.n, undo + 1);
    } else if (!is_invalid(app, ident)) {
        CHECK(!stage_shown(app, ident)); /* else the commit left app_stage_op uncalled */
    }
    tkc_update(app->tk);
}

static void library_props(const App *app, CharProps *out)
{
    SrcPatchErr err = {0};
    memset(out, 0, sizeof *out);
    CHECK(src_stage_properties(app->src_stage, out, &err));
    src_patch_err_free(&err);
}

static int64_t staged_value(const App *app, const char *ident)
{
    CharProps cp;
    library_props(app, &cp);
    const CharProp *p = char_props_get(&cp, ident);
    CHECK(p != NULL);
    int64_t v = p ? p->value : INT64_MIN;
    char_props_free(&cp);
    return v;
}

static double staged_constant(const App *app, const char *ident)
{
    CharProps cp;
    library_props(app, &cp);
    const CharConstant *c = char_props_constant(&cp, ident);
    CHECK(c != NULL);
    double v = c ? c->value : -1e300;
    char_props_free(&cp);
    return v;
}

/* staged op i is SrcOp("prop", ident, value=...) */
static void check_prop_op(const App *app, size_t i, const char *ident, bool real, double value)
{
    CHECK(i < app->src_stage->ops.n);
    if (i >= app->src_stage->ops.n) return;
    const SrcOp *op = &app->src_stage->ops.v[i].op;
    CHECK_STR_EQ(op->kind, "prop");
    CHECK_STR_EQ(op->key, ident);
    CHECK(op->has_value);
    CHECK_INT_EQ(op->value.is_float, real);
    CHECK((op->value.is_float ? op->value.f : (double)op->value.i) == value);
}

/* ---- the widget tree ---- */

/* _walk: root and everything under it */
static void walk_tree(Tkc *tk, const char *root, StrList *out)
{
    strlist_push(out, root);
    TKC(tk, "winfo", "children", root);
    StrList children = tkc_result_list(tk);
    for (size_t i = 0; i < children.n; i++) walk_tree(tk, children.v[i], out);
    strlist_free(&children);
}

static bool is_class(Tkc *tk, const char *widget, const char *cls)
{
    return !strcmp(R("winfo", "class", widget), cls);
}

/* the -text of every widget of the class under char_box that contains needle (or equals it with exact) */
static int count_texts(App *app, const char *cls, const char *needle, bool exact, char **first)
{
    Tkc *tk = app->tk;
    StrList all = {0};
    walk_tree(tk, app->char_box, &all);
    int n = 0;
    for (size_t i = 0; i < all.n; i++) {
        if (!is_class(tk, all.v[i], cls)) continue;
        const char *text = R(all.v[i], "cget", "-text");
        if (exact ? !strcmp(text, needle) : strstr(text, needle) != NULL) {
            if (!n && first) *first = util_xstrdup(all.v[i]);
            n++;
        }
    }
    strlist_free(&all);
    return n;
}

static bool has_label(App *app, const char *text)
{
    return count_texts(app, "TLabel", text, true, NULL) > 0;
}

static bool label_contains(App *app, const char *needle)
{
    return count_texts(app, "TLabel", needle, false, NULL) > 0;
}

static const char *tip_of(App *app, const char *widget)
{
    const ToolTip *t = tooltip_of(app->tips, widget);
    return t ? tooltip_text(t) : "";
}

/* "peak X" as the summary writes it */
static char *peak_text(int64_t rise, int64_t grav, bool has_fall, int64_t fall, int64_t *air)
{
    double peak = 0.0;
    int64_t frame = 0, frames = 0;
    char_props_simulate_jump(rise, grav, has_fall, fall, true, 2000, &peak, &frame, &frames);
    char *shown = pyfloat_format(peak, ".1f");
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "peak %s", shown);
    free(shown);
    if (air) *air = frames;
    return sb_take(&sb);
}

static const char *summary_var(const App *app, const char *key)
{
    SmapVal v;
    bool found = smap_get(&app->char_jump_text, key, &v);
    CHECK(found);
    return found ? v.p : "::mv::missing";
}

static const char *summary(const App *app, const char *key)
{
    return tkc_var_get(app->tk, summary_var(app, key));
}

static bool ends_with(const char *text, const char *tail)
{
    size_t n = strlen(text), m = strlen(tail);
    return n >= m && !strcmp(text + n - m, tail);
}

/* ---- what the page shows ---- */

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_fields_show_ryus_values(void)
{
    OPEN(0x00);
    (void)tk;
    CharProps cp;
    library_props(app, &cp);
    CHECK(smap_len(&app->char_fields) > 60);
    static const char *const always[] = {"walk", "jump", "sjump", "airjump_n", "weight", "size", "gauge", "armor"};
    for (size_t i = 0; i < cp.props.n; i++) {
        const CharProp *p = &cp.props.v[i];
        bool wanted = p->used;
        for (size_t k = 0; k < sizeof always / sizeof always[0]; k++)
            wanted = wanted || !strncmp(p->id, always[k], strlen(always[k]));
        if (!wanted) continue;
        char number[24];
        snprintf(number, sizeof number, "%lld", (long long)p->value);
        CHECK_STR_EQ(value_of(app, p->id), number);
    }
    CHECK_STR_EQ(value_of(app, "walk_fwd"), "1024");
    CHECK_STR_EQ(value_of(app, "jump_neutral_rise"), "2432");
    CHECK_STR_EQ(value_of(app, "weight"), "3");
    CHECK_STR_EQ(value_of(app, "def_rate"), "32");
    char_props_free(&cp);
    app_test_shared_end();
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_groups_are_on_the_page(void)
{
    OPEN(0x00);
    (void)tk;
    static const char *const want[] = {"Walk",       "Jump",     "Super jump",    "Air jump", "Super Hop",
                                       "Air limits", "Air dash", "Dash & flight", "Body"};
    for (size_t i = 0; i < sizeof want / sizeof want[0]; i++)
        CHECK_INT_EQ(count_texts(app, "TLabelframe", want[i], true, NULL), 1);
    CHECK(count_texts(app, "TLabelframe", "Shared by every character", false, NULL) > 0);
    app_test_shared_end();
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_air_dash_columns_follow_the_family(void)
{
    OPEN(0x00);
    CHECK(has_label(app, "Air dash: hop-back speed"));
    CHECK(has_label(app, "Air dash: rise speed")); /* the default take-off does not read it: shown, not editable */
    char *unread = NULL;
    CHECK(count_texts(app, "TLabel", "0  (not read", false, &unread) > 0);
    if (unread) CHECK(!strncmp(R(unread, "cget", "-text"), "0  (not read", 12));
    free(unread);
    CHECK(field(app, "airdash_3") == NULL);
    app_test_load_char(app, 0x35); /* Blackheart: sideways speed, rise speed and gravity are read */
    tkc_update(tk);
    CHECK(has_label(app, "Air dash: sideways speed"));
    CHECK(has_label(app, "Air dash: gravity"));
    CHECK(field(app, "airdash_2") == NULL); /* Blackheart does not read the frames column */
    CHECK(field(app, "airdash_3") != NULL);
    app_test_shared_end();
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_own_routine_character_shows_constants_and_file_lines(void)
{
    OPEN(0x0C); /* one of the seven characters with an air dash routine of their own */
    tkc_update(tk);
    CharProps cp;
    library_props(app, &cp);
    CHECK_STR_EQ(cp.air_dash_family, "own");
    CHECK(label_contains(app, "runs its own air dash routine"));
    CHECK(field(app, "airdash_0") == NULL);
    CHECK(label_contains(app, "src/s_pl0c.c:"));
    const CharConstant *dash = NULL;
    for (size_t i = 0; i < cp.constants.n && !dash; i++)
        if (!strcmp(cp.constants.v[i].group, "Dash")) dash = &cp.constants.v[i];
    CHECK(dash != NULL);
    if (dash) {
        CHECK(field(app, dash->id) != NULL);
        char *shown = pyfloat_format(dash->value, "g");
        CHECK_STR_EQ(value_of(app, dash->id), shown);
        free(shown);
    }
    char_props_free(&cp);
    app_test_shared_end();
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_every_widget_has_a_tooltip_and_the_game_ones_say_read_by(void)
{
    OPEN(0x00);
    StrList all = {0};
    walk_tree(tk, app->char_box, &all);
    int seen = 0;
    for (size_t i = 0; i < all.n; i++) {
        if (!is_class(tk, all.v[i], "TLabel") && !is_class(tk, all.v[i], "TSpinbox") &&
            !is_class(tk, all.v[i], "TEntry"))
            continue;
        seen++;
        bool has = tooltip_has(app->tips, all.v[i]);
        if (!has) fprintf(stderr, "char_panel: no tooltip on %s\n", all.v[i]);
        CHECK(has);
    }
    CHECK(seen > 100);
    size_t it = 0;
    const char *ident;
    SmapVal v;
    while (smap_next(&app->char_fields, &it, &ident, &v)) {
        const AppCharField *f = v.p;
        CHECK(strstr(tip_of(app, f->widget), "Read by:") != NULL);
    }
    strlist_free(&all);
    app_test_shared_end();
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_shared_multipliers_are_read_only_with_a_note(void)
{
    OPEN(0x00);
    (void)tk;
    char *note = NULL;
    CHECK_INT_EQ(count_texts(app, "TLabel", "Speed-up multipliers", false, &note), 1);
    if (note) {
        CHECK(strstr(R(note, "cget", "-text"), "jump_spd_from in src/pl_sub.c") != NULL);
        CHECK(strstr(R(note, "cget", "-text"), "pl_walk_spd_set in src/pl_sub.c") != NULL);
        CHECK(strstr(tip_of(app, note), "Read by:") != NULL);
        CHECK_STR_EQ(note, app->char_note);
    }
    free(note);
    app_test_shared_end();
}

/* ---- editing ---- */

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_an_edit_stages_a_prop_op_and_counts_as_unsaved(void)
{
    OPEN(0x00);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_dirty), "No unsaved changes");
    const char *widget = field(app, "walk_fwd") ? field(app, "walk_fwd")->widget : "";
    type_value(app, "walk_fwd", "1100");
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    check_prop_op(app, 0, "walk_fwd", false, 1100);
    CHECK_INT_EQ(staged_value(app, "walk_fwd"), 1100);
    CHECK_STR_EQ(value_of(app, "walk_fwd"), "1100");
    CHECK(field(app, "walk_fwd") && field(app, "walk_fwd")->widget == widget); /* the same widget: not rebuilt */
    CHECK(field(app, "walk_fwd") && field(app, "walk_fwd")->prop && field(app, "walk_fwd")->prop->value == 1100);
    CHECK(strstr(tkc_var_get(tk, app->var_sb_dirty), "Unsaved: 1 (character properties") != NULL);
    app_test_shared_end();
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_super_hop_fields_stage_edits_and_refuse_out_of_range_values(void)
{
    OPEN(0x00);
    CHECK_STR_EQ(value_of(app, "hop_min"), "7168");
    CHECK_STR_EQ(value_of(app, "hop_stop"), "5");
    CHECK_STR_EQ(value_of(app, "hop_on"), "1");
    const AppCharField *hop = field(app, "hop_min");
    CHECK(hop && hop->equiv);
    if (hop && hop->equiv) CHECK(strstr(R(hop->equiv, "cget", "-text"), "28") != NULL); /* 7168 / 256 dots */
    type_value(app, "hop_stop", "12");
    type_value(app, "hop_min", "5120");
    type_value(app, "hop_on", "0");
    CHECK_INT_EQ(app->src_stage->ops.n, 3);
    check_prop_op(app, 0, "hop_stop", false, 12);
    check_prop_op(app, 1, "hop_min", false, 5120);
    check_prop_op(app, 2, "hop_on", false, 0);
    static const char *const bad[][2] = {{"hop_stop", "0"}, {"hop_stop", "64"}, {"hop_min", "-1"}, {"hop_on", "2"}};
    for (size_t i = 0; i < 4; i++) {
        type_value(app, bad[i][0], bad[i][1]);
        CHECK(is_invalid(app, bad[i][0]));
    }
    CHECK_INT_EQ(app->src_stage->ops.n, 3);
    app_test_shared_end();
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_super_hop_steering_and_limits_show_values_and_support_undo(void)
{
    OPEN(0x00);
    CharProps cp;
    library_props(app, &cp);
    static const char *const sticks[] = {"fwd", "back"}, *const directions[] = {"neutral", "fwd", "back"};
    static const char *const speeds[] = {"hoplim", "hoplim_up"}, *const bounds[] = {"min", "max"};
    StrList ids = {0};
    strlist_push(&ids, "hop_on");
    strlist_push(&ids, "hop_min");
    strlist_push(&ids, "hop_stop");
    char ident[48];
    for (int s = 0; s < 2; s++)
        for (int d = 0; d < 3; d++) {
            snprintf(ident, sizeof ident, "hopctrl_%s_%s", directions[d], sticks[s]);
            strlist_push(&ids, ident);
        }
    for (int s = 0; s < 2; s++)
        for (int b = 0; b < 2; b++) {
            snprintf(ident, sizeof ident, "%s_%s", speeds[s], bounds[b]);
            strlist_push(&ids, ident);
        }
    for (size_t i = 3; i < ids.n; i++) {
        const AppCharField *f = field(app, ids.v[i]);
        const CharProp *prop = char_props_get(&cp, ids.v[i]);
        CHECK(f != NULL && prop != NULL);
        if (!f || !prop) continue;
        char number[24];
        snprintf(number, sizeof number, "%lld", (long long)prop->value);
        CHECK_STR_EQ(value_of(app, ids.v[i]), number);
        CHECK(atof(R(f->widget, "cget", "-from")) == (double)prop->lo);
        CHECK(atof(R(f->widget, "cget", "-to")) == (double)prop->hi);
        CHECK(strstr(tip_of(app, f->widget), prop->unit) != NULL);
    }
    /* each field appears once in the group, in keyboard traversal order */
    char *group = util_xstrdup(field(app, "hop_min") ? R("winfo", "parent", field(app, "hop_min")->widget) : ".");
    TKC(tk, "winfo", "children", group);
    StrList children = tkc_result_list(tk), labels = {0};
    size_t spins = 0;
    for (size_t i = 0; i < children.n; i++) {
        if (is_class(tk, children.v[i], "TSpinbox")) {
            const AppCharField *want = spins < ids.n ? field(app, ids.v[spins]) : NULL;
            CHECK(want != NULL);
            if (want) CHECK_STR_EQ(children.v[i], want->widget);
            spins++;
        } else if (is_class(tk, children.v[i], "TLabel")) {
            strlist_push(&labels, R(children.v[i], "cget", "-text"));
        }
    }
    CHECK_INT_EQ(spins, ids.n);
    static const char *const heads[] = {"Normal", "Sped up", "Toward", "Away"};
    for (int h = 0; h < 4; h++) {
        bool found = false;
        for (size_t i = 0; i < labels.n; i++) found = found || !strcmp(labels.v[i], heads[h]);
        CHECK(found);
    }
    const CharProp *prop = char_props_get(&cp, "hopctrl_fwd_back");
    CHECK(prop != NULL);
    if (prop) {
        char old[24], next[24];
        snprintf(old, sizeof old, "%lld", (long long)prop->value);
        snprintf(next, sizeof next, "%lld", (long long)prop->value + 1);
        type_value(app, "hopctrl_fwd_back", next);
        CHECK_INT_EQ(app->src_stage->ops.n, 1);
        check_prop_op(app, 0, "hopctrl_fwd_back", false, (double)(prop->value + 1));
        app_undo(app);
        tkc_update(tk);
        CHECK_INT_EQ(app->src_stage->ops.n, 0);
        CHECK_STR_EQ(value_of(app, "hopctrl_fwd_back"), old);
    }
    strlist_free(&children);
    strlist_free(&labels);
    strlist_free(&ids);
    free(group);
    char_props_free(&cp);
    app_test_shared_end();
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_the_same_value_stages_nothing(void)
{
    OPEN(0x00);
    (void)tk;
    type_value(app, "walk_fwd", "1024");
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    app_test_shared_end();
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_a_bad_value_turns_the_field_red_and_stages_nothing(void)
{
    OPEN(0x00);
    static const char *const bad[] = {"abc", "99999999"};
    for (size_t i = 0; i < 2; i++) {
        type_value(app, "weight", bad[i]);
        CHECK(is_invalid(app, "weight"));
        CHECK_INT_EQ(app->src_stage->ops.n, 0);
    }
    CHECK(strstr(tkc_var_get(tk, app->var_status), "Weight") != NULL);
    panel_back(app); /* the red mark and the bad text go */
    app_test_shared_end();
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_escape_puts_the_old_value_back_and_shift_arrows_step_ten(void)
{
    OPEN(0x00);
    AppCharField *f = field(app, "gauge");
    CHECK(f != NULL);
    if (f) {
        app_field_focus_in(f->field); /* what the bindings run (a withdrawn window has no focus for key events) */
        put_text(app, "gauge", "40");
        CHECK(app_field_escape(f->field));
        CHECK_STR_EQ(value_of(app, "gauge"), "32");
        /* each step stages its value itself, as one undo step */
        size_t depth = app->undo_stack.n;
        app_field_step(f->field, 10); /* Shift+Up */
        CHECK_INT_EQ(staged_value(app, "gauge"), 42);
        CHECK_INT_EQ(app->undo_stack.n, depth + 1);
        tkc_update(tk);
        CHECK_STR_EQ(value_of(app, "gauge"), "42");
        app_field_step(field(app, "gauge")->field, -10); /* Shift+Down */
        CHECK_INT_EQ(staged_value(app, "gauge"), 32);
        CHECK_INT_EQ(app->undo_stack.n, depth + 2);
        tkc_update(tk);
        CHECK_STR_EQ(value_of(app, "gauge"), "32");
    }
    app_test_shared_end();
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_peak_and_air_time_follow_the_fields_as_typed(void)
{
    OPEN(0x00);
    int64_t air = 0;
    char *want = peak_text(2432, -108, false, 0, &air);
    char frames[48];
    snprintf(frames, sizeof frames, "%lld frames in the air", (long long)air);
    CHECK(strstr(summary(app, "jump:neutral"), want) != NULL);
    CHECK(strstr(summary(app, "jump:neutral"), frames) != NULL);
    free(want);
    int64_t air2 = 0;
    char *higher = peak_text(3000, -108, false, 0, &air2);
    put_text(app, "jump_neutral_rise", "3000"); /* typed, not applied yet */
    snprintf(frames, sizeof frames, "%lld frames", (long long)air2);
    CHECK(strstr(summary(app, "jump:neutral"), higher) != NULL);
    CHECK(strstr(summary(app, "jump:neutral"), frames) != NULL);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    free(higher);
    put_text(app, "jump_neutral_rise", "junk");
    CHECK_STR_EQ(summary(app, "jump:neutral"), "-");
    /* the super jump uses the gravity after the top */
    char *before = util_xstrdup(summary(app, "sjump:neutral"));
    put_text(app, "sjfall", "-40");
    CHECK(strcmp(summary(app, "sjump:neutral"), before) != 0);
    char *fall = peak_text(4096, -100, true, -40, NULL);
    CHECK(strstr(summary(app, "sjump:neutral"), fall) != NULL);
    free(fall);
    free(before);
    (void)tk;
    panel_back(app); /* the fields typed into and not committed */
    app_test_shared_end();
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_an_edit_moves_the_peak_and_undo_puts_everything_back(void)
{
    OPEN(0x00);
    char *old = util_xstrdup(summary(app, "jump:back"));
    type_value(app, "jump_back_rise", "3200");
    char *edited = util_xstrdup(summary(app, "jump:back"));
    CHECK(strcmp(edited, old) != 0);
    CharProps cp;
    library_props(app, &cp);
    double peak = 0.0;
    int64_t frame = 0, air = 0;
    char_props_simulate_jump(3200, -108, false, 0, true, 2000, &peak, &frame, &air);
    CHECK(cp.jumps.n > 2 && cp.jumps.v[2].peak == peak);
    char_props_free(&cp);
    app_undo(app);
    tkc_update(tk);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CHECK_STR_EQ(value_of(app, "jump_back_rise"), "2560");
    CHECK_STR_EQ(summary(app, "jump:back"), old);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_dirty), "No unsaved changes");
    app_redo(app);
    tkc_update(tk);
    CHECK_STR_EQ(value_of(app, "jump_back_rise"), "3200");
    CHECK_STR_EQ(summary(app, "jump:back"), edited);
    CHECK(strstr(tkc_var_get(tk, app->var_sb_dirty), "character properties") != NULL);
    free(old);
    free(edited);
    app_test_shared_end();
}

/* the first constant of the snapshot that is a speed of dash_start (id ":spd.x"), or the first in frames */
static const CharConstant *pick_constant(const CharProps *cp, bool frames)
{
    for (size_t i = 0; i < cp->constants.n; i++) {
        const CharConstant *c = &cp->constants.v[i];
        if (frames ? !strcmp(c->kind, "frames") : ends_with(c->id, ":spd.x") && strstr(c->name, "dash_start"))
            return c;
    }
    return NULL;
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_a_constant_edit_is_staged_on_its_line(void)
{
    OPEN(0x00);
    (void)tk;
    CharProps cp;
    library_props(app, &cp);
    const CharConstant *speed = pick_constant(&cp, false), *frames = pick_constant(&cp, true);
    CHECK(speed != NULL && frames != NULL);
    if (speed && frames) {
        type_value(app, speed->id, "9.5");
        CHECK_INT_EQ(app->src_stage->ops.n, 1);
        check_prop_op(app, 0, speed->id, true, 9.5);
        CHECK(staged_constant(app, speed->id) == 9.5);
        CHECK_STR_EQ(value_of(app, speed->id), "9.5");
        type_value(app, frames->id, "30");
        CHECK(staged_constant(app, frames->id) == 30.0);
        CHECK_INT_EQ(app->src_stage->ops.n, 2);
        check_prop_op(app, 1, frames->id, false, 30);
        type_value(app, speed->id, "-1"); /* a speed is a size: the sign stays as it is */
        CHECK(is_invalid(app, speed->id));
        CHECK_INT_EQ(app->src_stage->ops.n, 2);
    }
    char_props_free(&cp);
    panel_back(app); /* the constant left red */
    app_test_shared_end();
}

/* A constant with more digits than the field shows ("g"): the source keeps them all, and one edit is one op. */
static void test_a_precise_constant_is_staged_once(void)
{
    OPEN(0x00);
    (void)tk;
    CharProps cp;
    library_props(app, &cp);
    const CharConstant *speed = pick_constant(&cp, false);
    CHECK(speed != NULL);
    if (speed) {
        size_t undo = app->undo_stack.n;
        type_value(app, speed->id, "1.234567");
        CHECK_INT_EQ(app->src_stage->ops.n, 1);
        CHECK_INT_EQ(app->undo_stack.n, undo + 1);
        check_prop_op(app, 0, speed->id, true, 1.234567);
        CHECK(staged_constant(app, speed->id) == 1.234567);
        CHECK_STR_EQ(value_of(app, speed->id), "1.23457");
    }
    char_props_free(&cp);
    app_test_shared_end();
}

/* What _char_commit and _char_commit_const hand to _stage_op, and when they hand it nothing. */
static void test_the_op_a_field_builds(void)
{
    OPEN(0x00);
    CharProps cp;
    library_props(app, &cp);
    SrcOp op;
    put_text(app, "walk_fwd", " 1100 ");
    CHECK(app_char_field_op(app, "walk_fwd", &op));
    CHECK_STR_EQ(op.kind, "prop");
    CHECK_STR_EQ(op.key, "walk_fwd");
    CHECK(op.has_value && !op.value.is_float && op.value.i == 1100 && op.twin && !op.has_rules && !op.macro);
    put_text(app, "walk_fwd", "1024");
    CHECK(!app_char_field_op(app, "walk_fwd", &op));
    put_text(app, "walk_fwd", "abc"); /* a value that cannot be used: the panel shows the source's again */
    CHECK(!app_char_field_op(app, "walk_fwd", &op));
    CHECK_STR_EQ(value_of(app, "walk_fwd"), "1024");
    CHECK(!app_char_field_op(app, "no_such_property", &op));

    const CharConstant *speed = pick_constant(&cp, false), *frames = pick_constant(&cp, true);
    CHECK(speed != NULL && frames != NULL);
    if (speed && frames) {
        put_text(app, speed->id, "9.5");
        CHECK(app_char_field_op(app, speed->id, &op));
        CHECK(op.has_value && op.value.is_float && op.value.f == 9.5);
        put_text(app, frames->id, "30");
        CHECK(app_char_field_op(app, frames->id, &op));
        CHECK(op.has_value && !op.value.is_float && op.value.i == 30);
        char almost[64];
        snprintf(almost, sizeof almost, "%.12f", speed->value + 1e-11);
        put_text(app, speed->id, almost);
        CHECK(!app_char_field_op(app, speed->id, &op));
        CHECK(!is_invalid(app, speed->id));
        put_text(app, frames->id, "  2.5  "); /* frames are whole numbers */
        CHECK(!app_char_field_op(app, frames->id, &op));
        CHECK(is_invalid(app, frames->id));
        StrBuf want;
        sb_init(&want);
        sb_printf(&want, "%s: '2.5' is not a usable number.", frames->name);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want.s);
        sb_free(&want);
        put_text(app, speed->id, "fast");
        CHECK(!app_char_field_op(app, speed->id, &op));
        CHECK(is_invalid(app, speed->id));
    }
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    char_props_free(&cp);
    panel_back(app); /* fields typed into, two of them red */
    app_test_shared_end();
}

/* ---- Save and switching ---- */

static bool copy_file(const char *from_root, const char *to_root, const char *rel)
{
    char *from = util_path_join(from_root, rel), *to = util_path_join(to_root, rel);
    bool ok = true;
    FILE *in = fopen(from, "rb");
    if (in) {
        char *dir = util_xstrdup(to);
        char *slash = strrchr(dir, '/');
        char *back = strrchr(dir, '\\');
        if (back && (!slash || back > slash)) slash = back;
        if (slash) *slash = '\0';
        ok = util_mkdirs(dir);
        free(dir);
        FILE *out = ok ? fopen(to, "wb") : NULL;
        ok = out != NULL;
        char buf[65536];
        size_t n;
        while (ok && (n = fread(buf, 1, sizeof buf, in)) > 0) ok = fwrite(buf, 1, n, out) == n;
        if (out) ok = fclose(out) == 0 && ok;
        fclose(in);
    }
    free(from);
    free(to);
    return ok;
}

/* _scratch_repo, plus the headers a mirror of the root needs (src_stage.h): all of them, since the Assists page reads
 * every character's move names under the stage's mirror */
static char *scratch_repo(int char_id)
{
    char *tmp = util_path_join(test_tmp(), "char_panel_repo");
    StrList files = src_stage_stage_files(char_id);
    for (int id = 0; id <= 0x3a; id++) {
        char rel[32];
        snprintf(rel, sizeof rel, "include/pl%02x_def.h", id);
        strlist_push(&files, rel);
    }
    for (size_t i = 0; i < files.n; i++) CHECK(copy_file(test_root(), tmp, files.v[i]));
    strlist_free(&files);
    return tmp;
}

/* the lines of the two files that differ; -1 when their line counts do */
static int changed_lines(const char *a_root, const char *b_root, const char *rel)
{
    char *a_path = util_path_join(a_root, rel), *b_path = util_path_join(b_root, rel);
    char *a = util_read_text(a_path), *b = util_read_text(b_path);
    int changed = a && b ? 0 : -1;
    const char *x = a, *y = b;
    while (changed >= 0 && (*x || *y)) {
        if (!*x || !*y) {
            changed = -1;
            break;
        }
        size_t nx = strcspn(x, "\n"), ny = strcspn(y, "\n");
        if (nx != ny || memcmp(x, y, nx)) changed++;
        x += nx + (x[nx] == '\n');
        y += ny + (y[ny] == '\n');
    }
    free(a);
    free(b);
    free(a_path);
    free(b_path);
    return changed;
}

typedef struct {
    TkcMsgResult answer;
    int asked;
} Ask;

static TkcMsgResult answer(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *msg)
{
    (void)kind;
    (void)parent;
    (void)title;
    (void)msg;
    Ask *ask = ctx;
    ask->asked++;
    return ask->answer;
}

/* CharacterWorkspaceTests, tools/move_editor/test_char_workspace.py. */
static void test_switching_character_asks_first_when_a_property_is_staged(void)
{
    OPEN(0x00);
    type_value(app, "walk_fwd", "1100");
    Ask ask = {TKC_MSG_NO, 0};
    tkc_set_msg_hook(tk, answer, &ask);
    app_load_char(app, 0x01, true);
    CHECK_INT_EQ(ask.asked, 1);
    CHECK_INT_EQ(app->char_id, 0x00);
    CHECK_STR_EQ(value_of(app, "walk_fwd"), "1100");
    ask = (Ask){TKC_MSG_YES, 0};
    app_load_char(app, 0x01, true);
    tkc_update(tk);
    CHECK_INT_EQ(ask.asked, 1);
    CHECK_INT_EQ(app->char_id, 0x01);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CharProps cp = {0};
    SrcPatchErr err = {0};
    CHECK(char_props_read_character(test_root(), 0x01, &cp, &err));
    const CharProp *walk_fwd = char_props_get(&cp, "walk_fwd");
    CHECK(walk_fwd != NULL);
    if (walk_fwd) {
        char number[24];
        snprintf(number, sizeof number, "%lld", (long long)walk_fwd->value);
        CHECK_STR_EQ(value_of(app, "walk_fwd"), number);
    }
    char_props_free(&cp);
    src_patch_err_free(&err);
    app_test_shared_end();
}

/* ---- the columns ---- */

/* Polish14Tests, tools/move_editor/test_polish14.py. */
static void test_char_columns_follow_the_width(void)
{
    static const int widths[] = {800, 1099, 1100, 1999, 2000, 3000}, cols[] = {1, 1, 2, 2, 3, 3};
    for (size_t i = 0; i < 6; i++) CHECK_INT_EQ(app_char_columns(widths[i]), cols[i]);
}

/* int(widget.grid_info()[key]), or -1 */
static int grid_info(Tkc *tk, const char *widget, const char *key)
{
    TKC(tk, "grid", "info", widget);
    char *info = util_xstrdup(tkc_result(tk));
    int v = TKC_TRY(tk, "dict", "get", info, key) ? atoi(tkc_result(tk)) : -1;
    free(info);
    return v;
}

/* Polish14Tests, tools/move_editor/test_polish14.py. */
static void test_char_groups_reflow_to_one_two_or_three_columns(void)
{
    OPEN(0x00);
    static const int widths[] = {900, 1300, 2400, 900}, columns[] = {1, 2, 3, 1};
    for (size_t w = 0; w < 4; w++) {
        int cols = columns[w];
        app_char_layout(app, false, widths[w]);
        CHECK(app->char_groups.n >= 9); /* Walk, three jumps, Super Hop, Air limits, Air dash, Dash & flight, Body */
        int last_row = -1;
        for (size_t i = 0; i < app->char_groups.n; i++) { /* row by row, left to right */
            CHECK_INT_EQ(grid_info(tk, app->char_groups.v[i], "-row"), (int)i / cols);
            CHECK_INT_EQ(grid_info(tk, app->char_groups.v[i], "-column"), (int)i % cols);
            last_row = (int)i / cols;
        }
        CHECK_INT_EQ(grid_info(tk, app->char_wide, "-columnspan"), cols);
        CHECK_INT_EQ(grid_info(tk, app->char_wide, "-column"), 0);
        CHECK(grid_info(tk, app->char_wide, "-row") > last_row); /* the shared note is across the bottom */
        for (int c = 0; c < 3; c++) {
            char index[8];
            snprintf(index, sizeof index, "%d", c);
            CHECK_STR_EQ(R("grid", "columnconfigure", app->char_grid, index, "-weight"), c < cols ? "1" : "0");
            CHECK_STR_EQ(R("grid", "columnconfigure", app->char_grid, index, "-uniform"), c < cols ? "chargroup" : "");
        }
        CHECK_INT_EQ(atoi(R(app->char_hint, "cget", "-wraplength")), widths[w] - 60);
        CHECK_INT_EQ(atoi(R(app->char_note, "cget", "-wraplength")), widths[w] - 90);
    }
    app_char_layout(app, false, 200); /* the wrap length has a floor */
    CHECK_INT_EQ(atoi(R(app->char_hint, "cget", "-wraplength")), 300);
    CHECK_INT_EQ(atoi(R(app->char_note, "cget", "-wraplength")), 270);
    app_char_layout(app, true, 0); /* the layout of the real width again */
    app_test_shared_end();
}

/* Polish14Tests, tools/move_editor/test_polish14.py. */
static void test_char_groups_are_created_in_reading_order(void)
{
    OPEN(0x00);
    CHECK(app->char_groups.n >= 9);
    if (app->char_groups.n >= 9) {
        CHECK_STR_EQ(R(app->char_groups.v[0], "cget", "-text"), "Walk");
        CHECK_STR_EQ(R(app->char_groups.v[app->char_groups.n - 1], "cget", "-text"), "Body");
        bool super_jump = false;
        for (size_t i = 0; i < app->char_groups.n; i++)
            super_jump = super_jump || !strcmp(R(app->char_groups.v[i], "cget", "-text"), "Super jump");
        CHECK(super_jump);
        CHECK_STR_EQ(R(app->char_wide, "cget", "-text"), "Shared by every character (read-only)");
        /* Tk's Tab order is creation order: the groups were created in the order they are laid out */
        TKC(tk, "winfo", "children", app->char_grid);
        StrList kids = tkc_result_list(tk);
        CHECK_INT_EQ(kids.n, app->char_groups.n + 1);
        for (size_t i = 0; i < app->char_groups.n && i < kids.n; i++) CHECK_STR_EQ(kids.v[i], app->char_groups.v[i]);
        strlist_free(&kids);
    }
    app_test_shared_end();
}

/* ---- what the Python tests do not reach ---- */

static void test_jump_summary_edge_cases(void)
{
    OPEN(0x00);
    put_text(app, "jump_neutral_rise", "0");
    CHECK_STR_EQ(summary(app, "jump:neutral"), "no rise");
    put_text(app, "jump_neutral_rise", "100");
    put_text(app, "jump_neutral_grav", "0");
    CHECK_STR_EQ(summary(app, "jump:neutral"), "never comes down (gravity is not negative)");
    put_text(app, "jump_neutral_rise", "20000");
    put_text(app, "jump_neutral_grav", "-1");
    CHECK(ends_with(summary(app, "jump:neutral"), " dots); does not land"));
    put_text(app, "airjump_neutral_rise", "2000");
    put_text(app, "airjump_neutral_grav", "-100");
    CHECK(ends_with(summary(app, "airjump:neutral"), " frames in the air; from the height it starts at"));
    put_text(app, "jump_neutral_rise", "2000");
    put_text(app, "jump_neutral_grav", "-100");
    CHECK(ends_with(summary(app, "jump:neutral"), " frames in the air"));
    put_text(app, "jump_neutral_grav", "-99999999"); /* out of range */
    CHECK_STR_EQ(summary(app, "jump:neutral"), "-");

    /* the text beside a field follows what is typed too */
    const AppCharField *hop = field(app, "hop_min"), *jumps = field(app, "airjump_n");
    CHECK(hop && hop->equiv && hop->prop && hop->prop->has_scale);
    CHECK(jumps && jumps->equiv && jumps->prop && !jumps->prop->has_scale);
    if (hop && hop->equiv && hop->prop && jumps && jumps->equiv && jumps->prop) {
        put_text(app, "hop_min", "512");
        char *dots = pyfloat_format(512.0 * hop->prop->scale, "g");
        StrBuf want;
        sb_init(&want);
        sb_printf(&want, "= %s %s", dots, hop->prop->dots_unit);
        CHECK_STR_EQ(R(hop->equiv, "cget", "-text"), want.s);
        sb_free(&want);
        free(dots);
        put_text(app, "hop_min", "junk");
        CHECK_STR_EQ(R(hop->equiv, "cget", "-text"), "");
        CHECK_STR_EQ(R(jumps->equiv, "cget", "-text"), jumps->prop->unit);
    }
    panel_back(app); /* the typed text goes */
    app_test_shared_end();
}

/* The panel's Tk variables that exist. (tkc_var gives a dropped name out again, so names are counted, not kept.) */
static size_t panel_vars(Tkc *tk)
{
    TKC(tk, "info", "vars", "::mv::cp_*");
    StrList vars = tkc_result_list(tk);
    size_t n = vars.n;
    strlist_free(&vars);
    return n;
}

/* loads the three characters one after the other (the subject), so it starts from whatever the editor shows and ends
 * on Ryu */
static void test_char_refreshing_guard_and_rebuild_hygiene(void)
{
    OPEN(0x00);
    static const int ids[] = {0x35, 0x0C, 0x00};
    for (size_t i = 0; i < 3; i++) {
        app_test_load_char(app, ids[i]);
        tkc_update(tk);
        CHECK_INT_EQ(panel_vars(tk), smap_len(&app->char_fields) + 9);
        TKC(tk, "winfo", "children", app->char_box);
        StrList parts = tkc_result_list(tk);
        CHECK_INT_EQ(parts.n, 2); /* the hint and the grid */
        strlist_free(&parts);
        CHECK_INT_EQ(smap_len(&app->char_jump_text), 9);
        CHECK(!app->char_refreshing);
        /* a write to any variable reaches live fields only */
        size_t it = 0;
        const char *key;
        SmapVal v;
        while (smap_next(&app->char_fields, &it, &key, &v)) tkc_var_set(tk, ((AppCharField *)v.p)->var, "1");
        app_refresh_character_panel(app, false);
    }

    /* a refresh keeps the widgets, and so does a rebuild of a group whose widgets would be the same (the values and the
     * tooltip texts are put in again); a group with other widgets is made again (the groups of constants differ from
     * one character to the next: the switch suite compares every widget with a fresh load) */
    const AppCharField *f = field(app, "walk_fwd");
    CHECK(f != NULL);
    char *widget = util_xstrdup(f ? f->widget : ".");
    app_refresh_character_panel(app, false);
    CHECK_STR_EQ(R("winfo", "exists", widget), "1");
    app_refresh_character_panel(app, true);
    CHECK_STR_EQ(R("winfo", "exists", widget), "1");
    CHECK_INT_EQ(panel_vars(tk), smap_len(&app->char_fields) + 9);
    TKC(tk, "winfo", "children", app->char_grid);
    StrList kids = tkc_result_list(tk);
    CHECK_INT_EQ(kids.n, app->char_groups.n + 1);
    for (size_t i = 0; i < app->char_groups.n && i < kids.n; i++) CHECK_STR_EQ(kids.v[i], app->char_groups.v[i]);
    strlist_free(&kids);

    /* a switch to another character keeps the Walk group, gives its tooltips the new character's texts and leaves the
     * groups in reading order */
    app_test_load_char(app, 0x35);
    f = field(app, "walk_fwd");
    CHECK(f != NULL);
    CHECK_STR_EQ(R("winfo", "exists", widget), "1");
    {
        const ToolTip *tip = f ? tooltip_of(app->tips, f->widget) : NULL;
        CHECK(tip != NULL);
        CHECK(tip && strstr(tooltip_text(tip), "0x35") != NULL);
    }
    TKC(tk, "winfo", "children", app->char_grid);
    kids = tkc_result_list(tk);
    CHECK_INT_EQ(kids.n, app->char_groups.n + 1);
    for (size_t i = 0; i < app->char_groups.n && i < kids.n; i++) CHECK_STR_EQ(kids.v[i], app->char_groups.v[i]);
    strlist_free(&kids);
    CHECK_INT_EQ(panel_vars(tk), smap_len(&app->char_fields) + 9); /* no variable of a dropped group is left */
    app_test_load_char(app, 0x00);
    free(widget);

    /* no source: the panel is cleared, and comes back with it */
    SrcStage *stage = app->src_stage;
    app->src_stage = NULL;
    app_refresh_character_panel(app, false);
    CHECK_STR_EQ(R("winfo", "children", app->char_box), "");
    CHECK_INT_EQ(smap_len(&app->char_fields), 0);
    CHECK(app->char_cp == NULL && app->char_grid == NULL);
    app_char_layout(app, true, 1300);
    app->src_stage = stage;
    app_refresh_character_panel(app, false);
    CHECK(field(app, "walk_fwd") != NULL);
    app_char_layout(app, true, 0); /* the layout of the real width again */
    app_test_shared_end();
}

/* destroys the page: it goes last, and the editor is closed after it */
static void test_destroying_the_character_page_leaves_nothing_behind(void)
{
    OPEN(0x00);
    /* the page goes: the hooks leave nothing behind */
    size_t scrollers = app->scrollers.n;
    TKC(tk, "winfo", "children", app->ws_char);
    StrList pages = tkc_result_list(tk);
    CHECK_INT_EQ(pages.n, 1);
    for (size_t i = 0; i < pages.n; i++) tkc_destroy(tk, pages.v[i]);
    strlist_free(&pages);
    tkc_update(tk);
    CHECK(app->char_box == NULL);
    CHECK_INT_EQ(smap_len(&app->char_fields), 0);
    CHECK_INT_EQ(smap_len(&app->char_jump_text), 0);
    CHECK_INT_EQ(app->scrollers.n, scrollers - 1);
    CHECK_INT_EQ(panel_vars(tk), 0);
    app_refresh_src_panels(app, false);
    app_char_layout(app, true, 1300);
    app_test_load_char(app, 0x01);
    tkc_update(tk);
    app_test_shared_taint(); /* destroyed widgets: nothing to put back */
    app_test_shared_end();
}

static void test_coil_drain_fields(void)
{
    OPEN(0x01); /* a character with no coil drain fields */
    CHECK(field(app,"coil:health_gain") == NULL);
    app_test_load_char(app,0x30);
    CHECK_STR_EQ(value_of(app,"coil:health_gain"),"1");
    CHECK_STR_EQ(value_of(app,"coil:health_loss"),"2");
    CHECK_STR_EQ(value_of(app,"coil:meter_gain"),"1");
    CHECK_STR_EQ(value_of(app,"coil:meter_loss"),"2");
    type_value(app,"coil:health_loss","7");
    CHECK(staged_constant(app,"coil:health_loss") == 7);
    CHECK(staged_constant(app,"coil:health_gain") == 1);
    CHECK(staged_constant(app,"coil:meter_loss") == 2);
    size_t ops = app->src_stage->ops.n;
    type_value(app,"coil:meter_loss","73");
    CHECK_INT_EQ(app->src_stage->ops.n,ops);
    CHECK(staged_constant(app,"coil:meter_loss") == 2);
    type_value(app,"coil:meter_gain","1.5");
    CHECK_INT_EQ(app->src_stage->ops.n,ops);
    CHECK(staged_constant(app,"coil:meter_gain") == 1);
    type_value(app,"coil:meter_loss","72");
    CHECK(staged_constant(app,"coil:meter_loss") == 72);
    app_undo(app);
    CHECK(staged_constant(app,"coil:meter_loss") == 2);
    app_redo(app);
    CHECK(staged_constant(app,"coil:meter_loss") == 72);
    /* Replay the exact UI operations through the normal source-stage
     * writer on a scratch copy; then reopen and check disk values. */
    char *tmp = scratch_repo(0x30);
    SrcStageOpVec saved = src_stage_ops_copy(app->src_stage->ops.v, app->src_stage->ops.n);
    SrcPatchErr err = {0};
    src_stage_close(app->src_stage);
    bool opened = src_stage_open(app->src_stage,tmp,0x30,&err);
    CHECK(opened);
    if (opened) {
        SrcOp replay[2];
        CHECK_INT_EQ(saved.n,2);
        for (size_t i=0;i<saved.n && i<2;i++) replay[i]=saved.v[i].op;
        CHECK(src_stage_reset(app->src_stage,replay,saved.n<2?saved.n:2,&err));
        StrList written = {0};
        CHECK(src_stage_commit(app->src_stage,&written,&err));
        CHECK_INT_EQ(written.n,1);
        strlist_free(&written);
        CHECK(src_stage_reset(app->src_stage,NULL,0,&err));
        app_refresh_src_panels(app,false);
        CHECK_STR_EQ(value_of(app,"coil:health_loss"),"7");
        CHECK_STR_EQ(value_of(app,"coil:meter_loss"),"72");
        CHECK_STR_EQ(value_of(app,"coil:health_gain"),"1");
        CHECK_STR_EQ(value_of(app,"coil:meter_gain"),"1");
        CHECK_INT_EQ(changed_lines(test_root(),tmp,"src/shl30_01.c"),2);
    }
    src_patch_err_free(&err);
    src_stage_ops_free(&saved);
    free(tmp);
    (void)tk;
    app_test_shared_taint(); /* the stage was opened on the scratch copy: the next get reloads */
    app_test_shared_end();
}

/* ---- the suite ---- */

/* every stage file of Ryu, one after the other */
static char *real_sources(void)
{
    StrList files = src_stage_stage_files(0x00);
    StrBuf all;
    sb_init(&all);
    for (size_t i = 0; i < files.n; i++) {
        char *path = util_path_join(test_root(), files.v[i]);
        char *text = util_read_text(path);
        if (text) sb_puts(&all, text);
        free(text);
        free(path);
    }
    strlist_free(&files);
    return sb_take(&all);
}

void suite_char_panel(void)
{
    char *before = real_sources();
    /* the shared editor, on Ryu: what the page shows, then the edits; then the tests that load other characters
     * (the Air dash one, the own routine one, the rebuild hygiene one, which ends on Ryu again), then the ones that
     * reopen the stage on a scratch copy (each leaves the editor to be reloaded) and last the one that destroys the page */
    test_fields_show_ryus_values();
    test_groups_are_on_the_page();
    test_every_widget_has_a_tooltip_and_the_game_ones_say_read_by();
    test_shared_multipliers_are_read_only_with_a_note();
    test_an_edit_stages_a_prop_op_and_counts_as_unsaved();
    test_super_hop_fields_stage_edits_and_refuse_out_of_range_values();
    test_super_hop_steering_and_limits_show_values_and_support_undo();
    test_the_same_value_stages_nothing();
    test_a_bad_value_turns_the_field_red_and_stages_nothing();
    test_escape_puts_the_old_value_back_and_shift_arrows_step_ten();
    test_peak_and_air_time_follow_the_fields_as_typed();
    test_an_edit_moves_the_peak_and_undo_puts_everything_back();
    test_a_constant_edit_is_staged_on_its_line();
    test_a_precise_constant_is_staged_once();
    test_the_op_a_field_builds();
    test_char_columns_follow_the_width();
    test_char_groups_reflow_to_one_two_or_three_columns();
    test_char_groups_are_created_in_reading_order();
    test_jump_summary_edge_cases();
    test_air_dash_columns_follow_the_family();
    test_own_routine_character_shows_constants_and_file_lines();
    test_char_refreshing_guard_and_rebuild_hygiene();
    test_switching_character_asks_first_when_a_property_is_staged();
    test_coil_drain_fields();
    test_destroying_the_character_page_leaves_nothing_behind();
    app_test_shared_close();
    char *after = real_sources();
    CHECK(!strcmp(before, after)); /* no test changed the real src/ */
    free(before);
    free(after);
}
