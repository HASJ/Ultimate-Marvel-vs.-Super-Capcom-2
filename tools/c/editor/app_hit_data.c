
/* app_hit_data: the HitData fields (tools/move_editor/app.py:3968-4250).
 *
 * An applied hit data or bounce edit fills the Tables workspace's attack rows table again (app_refresh_attack_table);
 * its cell edits come back here through the form's fields (app_gauge.c). Showing a row sets the form's "Used by (N)"
 * (app_used_by_update).
 *
 * Where it differs from app.py, and why:
 * - Parse and index errors are reported (app_report_error_tk: status line, Output pane, stderr) and stop the local call
 *   chain, as Tk catches Python's traceback.
 * - A failure inside app_update_physics_readouts stops at its void interface; the hit-data handler still redraws.
 * - Combo indices are limited to int64_t by the editor model. */
#include "app.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "field_bits.h"
#include "hit_audit.h"
#include "mismatch_triage.h"
#include "pyfloat.h"

/* app.h request */
bool app_inspector_read_int(Tkc *tk, const char *var, int64_t *out);
bool app_inspector_read_bool(Tkc *tk, const char *var, bool *out);
bool app_inspector_read_choice(Tkc *tk, const char *var, int base, int64_t *out);
char *app_inspector_rule_comment(int64_t char_id, const char *label);
size_t app_inspector_whiff_index(const App *app, const WhiffGaugeEntry *entry);

/* tkinter.IntVar.get retries a failed integer read as a double. */
bool app_inspector_read_int(Tkc *tk, const char *var, int64_t *out)
{
    if (app_intvar_get(tk, var, out)) return true;
    const char *text = tkc_var_get(tk, var);
    double value;
    if (tkc_var_get_double(tk, var, &value))
        app_report_error_tk(tk, "Not a usable number: %s", isinf(value) ? "cannot convert float infinity to integer"
                                                                              : "integer outside int64 range");
    else
        app_report_error_tk(tk, "Expected a number but got \"%s\"", text);
    return false;
}

bool app_inspector_read_bool(Tkc *tk, const char *var, bool *out)
{
    const char *text = tkc_var_get(tk, var);
    TKC(tk, "string", "is", "boolean", "-strict", text);
    if (!strcmp(tkc_result(tk), "1")) {
        *out = tkc_var_get_bool(tk, var);
        return true;
    }
    app_report_error_tk(tk, "Expected a yes/no value but got \"%s\"", text);
    return false;
}

bool app_inspector_read_choice(Tkc *tk, const char *var, int base, int64_t *out)
{
    const char *text = tkc_var_get(tk, var);
    char *prefix = util_xstrndup(text, strcspn(text, ":"));
    /* app_parse_int checks representability without letting util_py_int abort on overflow. */
    bool ok = app_parse_int(prefix, NULL) && util_py_int(prefix, base, out);
    if (!ok) {
        StrBuf repr;
        sb_init(&repr);
        move_catalog_repr_str(&repr, prefix, strlen(prefix));
        app_report_error_tk(tk, "%s is not a base-%d number", repr.s, base);
        sb_free(&repr);
    }
    free(prefix);
    return ok;
}

char *app_inspector_rule_comment(int64_t char_id, const char *label)
{
    const ConstChar *character = constants_char_by_id(char_id);
    StrBuf text;
    sb_init(&text);
    sb_printf(&text, "%s %s", character ? character->name : "", label);
    /* Python cmt[:48] counts code points, not bytes. */
    size_t offset = 0, points = 0;
    for (; text.s[offset]; offset++)
        if (((unsigned char)text.s[offset] & 0xC0) != 0x80 && points++ == 48) break;
    text.s[offset] = '\0';
    return sb_take(&text);
}

size_t app_inspector_whiff_index(const App *app, const WhiffGaugeEntry *entry)
{
    for (size_t i = 0; i < app->edited_whiffs.n; i++) {
        const AppEditedWhiff *edit = &app->edited_whiffs.v[i];
        if (edit->line_no == entry->line_no && !strcmp(edit->file_path, entry->file_path)) return i;
    }
    return app->edited_whiffs.n;
}

static char *strip_text(const char *text)
{
    size_t n = strlen(text), first = n, last = 0;
    for (size_t i = 0, len; i < n; i += len) {
        uint32_t cp = mismatch_triage_utf8_decode(text + i, n - i, &len);
        if (!mismatch_triage_uni_isspace(cp)) {
            if (first == n) first = i;
            last = i + len;
        }
    }
    return first < last ? util_xstrndup(text + first, last - first) : util_xstrdup("");
}

HitData *app_current_hit_data(App *app)
{
    int64_t index = app->current_atck_no;
    if (!app->char_data || index < 0 || (uint64_t)index >= app->char_data->hit_data.n) return NULL;
    return &app->char_data->hit_data.v[index];
}

static bool sync_whiff_special_ui(App *app)
{
    Tkc *tk = app->tk;
    for (size_t i = 0; i < app->n_whiff_normal; i++)
        tkc_var_set_int(tk, app->var_whiff_normal[i], i < app->atck_gauge_tbl.n ? app->atck_gauge_tbl.v[i] : 0);

    const ActionEntry *act = app->current_action;
    const WhiffGaugeEntry *entry = act && act->whiff_entries.n ? act->whiff_entries.v[0] : NULL;
    if (!entry && app->char_data) {
        int64_t group = act ? act->group : -1;
        for (size_t i = 0; i < app->char_data->whiff_gauges.n; i++) {
            const WhiffGaugeEntry *candidate = &app->char_data->whiff_gauges.v[i];
            if (candidate->has_group && candidate->group == group) {
                entry = candidate;
                break;
            }
        }
    }

    StrBuf label;
    sb_init(&label);
    if (entry) {
        size_t index = app_inspector_whiff_index(app, entry);
        int64_t amount = index < app->edited_whiffs.n ? app->edited_whiffs.v[index].amount : entry->amount;
        tkc_var_set_int(tk, app->var_whiff_sp_amt, amount);
        sb_printf(&label, "%s (s_pl%02x.c:%" PRId64 ")", entry->func_name, (unsigned)app->char_id, entry->line_no);
    } else {
        tkc_var_set_int(tk, app->var_whiff_sp_amt, 0);
        int64_t row = app->current_atck_no;
        if (row < 0x12 && constants_standard_atck_name(row)) {
            size_t level = (size_t)(row % 3);
            if (level >= app->atck_gauge_tbl.n) {
                fputs("error: list index out of range\n", stderr);
                sb_free(&label);
                return false;
            }
            sb_printf(&label, "Normal uses atck_gauge_tbl[%zu] = %" PRId64, level, app->atck_gauge_tbl.v[level]);
        } else {
            sb_puts(&label, "No pl_gauge_add call found on this animation");
        }
    }
    tkc_var_set(tk, app->var_whiff_sp_label, label.s);
    sb_free(&label);
    return true;
}

void app_sync_whiff_special_ui(App *app)
{
    sync_whiff_special_ui(app);
}

static size_t bounce_index(const App *app)
{
    for (size_t i = 0; i < app->bounce_rules.n; i++) {
        const BounceRule *r = &app->bounce_rules.v[i];
        if (r->pl_type == app->char_id && r->atck_no == app->current_atck_no) return i;
    }
    return app->bounce_rules.n;
}

static void sync_bounce_to_ui(App *app)
{
    Tkc *tk = app->tk;
    size_t index = bounce_index(app);
    const BounceRule *rule = index < app->bounce_rules.n ? &app->bounce_rules.v[index] : NULL;
    int64_t prop = rule ? rule->prop : 0;
    const ConstIdNameDesc *name = &constants_bounce_props[prop >= 0 && prop < CONSTANTS_N_BOUNCE_PROPS ? prop : 0];
    StrBuf label;
    sb_init(&label);
    sb_printf(&label, "%" PRId64 ": %s (%s)", prop, name->name, name->desc);
    char *height = rule ? pyfloat_format(rule->height, "g") : util_xstrdup("0.0");

    app->suppress_callbacks = true;
    tkc_var_set(tk, app->var_bounce_prop, label.s);
    tkc_var_set_int(tk, app->var_bounce_need_air, !rule || !rule->prop || rule->need_air);
    tkc_var_set_int(tk, app->var_bounce_no_fly, !rule || !rule->prop || rule->no_fly_screen);
    tkc_var_set(tk, app->var_bounce_height, height);
    app->suppress_callbacks = false;

    free(height);
    sb_free(&label);
}

/* ---- "Against an Airborne Opponent" and "Against a Grounded Opponent": air_hit_rules and ground_hit_rules
   (src/pl_bounce.c), kept in the hit row's BounceRule. The two blocks are the same form over the two tables: `ground`
   says which (0 the airborne one, 1 the grounded one). ---- */

const char *const APP_AIR_LEVELS[3] = {"Both versions", "Light version", "Heavy version"};
const char *const APP_AIR_DOWNS[3] = {"Hit row's own reaction", "Soft knockdown", "Hard knockdown"};

/* A block's variables and the widgets it disables. */
typedef struct {
    const char *level, *on, *down, *launch, *vector, *power;
    const char *const *widgets;
} SideUi;

static SideUi side_ui(const App *app, int ground)
{
    if (ground)
        return (SideUi){app->var_ground_level, app->var_ground_on, app->var_ground_down, app->var_ground_launch,
                        app->var_ground_vector, app->var_ground_power, app->ground_widgets};
    return (SideUi){app->var_air_level, app->var_air_on, app->var_air_down, app->var_air_launch,
                    app->var_air_vector, app->var_air_power, app->air_widgets};
}

static int air_choice(Tkc *tk, const char *var, const char *const *names)
{
    const char *text = tkc_var_get(tk, var);
    for (int i = 0; i < 3; i++)
        if (!strcmp(text, names[i])) return i;
    return 0;
}

static bool air_same(const BounceAir *a, const BounceAir *b)
{
    if (!a->on != !b->on) return false;
    if (!a->on) return true;
    if (a->down != b->down || !a->launch != !b->launch) return false;
    return !a->launch || (a->vector == b->vector && a->power == b->power);
}

static const BounceAir *side_shown(const App *app, int ground)
{
    size_t index = bounce_index(app);
    if (index >= app->bounce_rules.n) return NULL;
    const BounceRule *r = &app->bounce_rules.v[index];
    const BounceAir *a = &(ground ? r->ground : r->air)[air_choice(app->tk, side_ui(app, ground).level, APP_AIR_LEVELS) == 2];
    return a->on ? a : NULL;
}

const BounceAir *app_air_shown(const App *app)
{
    return side_shown(app, 0);
}

const BounceAir *app_ground_shown(const App *app)
{
    return side_shown(app, 1);
}

/* A block's fields from the rule. pick: choose the Version too (a new row on show): Both when the two versions are
   the same, else the one that has values. */
static void sync_side_to_ui(App *app, int ground, bool pick)
{
    Tkc *tk = app->tk;
    SideUi ui = side_ui(app, ground);
    size_t index = bounce_index(app);
    static const BounceAir none[2] = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}};
    const BounceRule *r = index < app->bounce_rules.n ? &app->bounce_rules.v[index] : NULL;
    const BounceAir *l = r ? (ground ? r->ground : r->air) : none, *h = l + 1;
    const HitData *hd = app_current_hit_data(app);

    app->suppress_callbacks = true;
    if (pick) tkc_var_set(tk, ui.level, APP_AIR_LEVELS[air_same(l, h) ? 0 : l->on ? 1 : 2]);
    const BounceAir *a = air_choice(tk, ui.level, APP_AIR_LEVELS) == 2 ? h : l;
    tkc_var_set_int(tk, ui.on, !!a->on);
    tkc_var_set(tk, ui.down, APP_AIR_DOWNS[a->on && a->down >= 0 && a->down < 3 ? a->down : 0]);
    tkc_var_set_int(tk, ui.launch, a->on && a->launch);
    tkc_var_set_int(tk, ui.vector, a->on && a->launch ? a->vector : hd ? hd->vector & 31 : 0);
    tkc_var_set_int(tk, ui.power, a->on && a->launch ? a->power : hd ? hd->power & 15 : 0);
    app->suppress_callbacks = false;

    /* the fields that do nothing in this state are disabled: all of them without "Different in the Air" (or "on the
       Ground"), the angle and the power without "Own Launch" */
    for (size_t i = 0; i < 5; i++) {
        const char *w = ui.widgets[i];
        if (!w) continue;
        bool on = i == 0 ? true : i < 3 ? !!a->on : a->on && a->launch;
        TKC(tk, w, "state", on ? "!disabled" : "disabled");
    }
}

void app_on_air_level_selected(App *app)
{
    if (app->suppress_callbacks) return;
    sync_side_to_ui(app, 0, false);
    app_redraw_canvas(app);
}

void app_on_ground_level_selected(App *app)
{
    if (app->suppress_callbacks) return;
    sync_side_to_ui(app, 1, false);
    app_redraw_canvas(app);
}

/* The rule of the versions the block's Version choice names becomes want; the entry is made, or dropped once it
   holds nothing. Returns false when nothing changed. */
static bool side_write(App *app, int ground, const BounceAir *want, const char *undo_name)
{
    int level = air_choice(app->tk, side_ui(app, ground).level, APP_AIR_LEVELS);
    BounceVec *rules = &app->bounce_rules;
    size_t index = bounce_index(app);
    BounceAir now[2] = {{0}, {0}};
    if (index < rules->n) memcpy(now, ground ? rules->v[index].ground : rules->v[index].air, sizeof now);
    BounceAir next[2] = {now[0], now[1]};
    if (level != 2) next[0] = *want;
    if (level != 1) next[1] = *want;
    if (air_same(&now[0], &next[0]) && air_same(&now[1], &next[1])) return false;

    if (undo_name) app_push_undo(app, undo_name);
    if (index >= rules->n) {
        BounceRule rule;
        memset(&rule, 0, sizeof rule);
        rule.pl_type = app->char_id;
        rule.atck_no = app->current_atck_no;
        rule.comment = util_xstrdup("");
        VEC_PUSH(rules, rule);
        index = rules->n - 1;
    }
    BounceRule *r = &rules->v[index];
    char **side_note = ground ? &r->ground_note : &r->air_note;
    if ((!*side_note || !**side_note) && (next[0].on || next[1].on)) { /* the table's rows of this hit row get their comment */
        const HitData *hd = app_current_hit_data(app);
        char fallback[32];
        snprintf(fallback, sizeof fallback, "0x%02" PRIx64, (uint64_t)app->current_atck_no);
        char *note = app_inspector_rule_comment(app->char_id, hd && hd->comment && *hd->comment ? hd->comment : fallback);
        free(*side_note);
        *side_note = note;
    }
    memcpy(ground ? r->ground : r->air, next, sizeof r->air);
    if (!r->prop && !c_data_bounce_rule_has_hit_rule(r)) {
        c_data_bounce_rule_free_text(r);
        memmove(r, r + 1, (rules->n - index - 1) * sizeof *r);
        rules->n--;
    }
    app->bounce_dirty = true;
    app->dirty_src_c = true;
    return true;
}

static void side_changed(App *app, int ground)
{
    if (app->suppress_callbacks || !app->char_data || app->no_active_hit_data) return;
    Tkc *tk = app->tk;
    SideUi ui = side_ui(app, ground);
    const HitData *hd = app_current_hit_data(app);
    if (!hd) return;
    bool on, launch;
    int64_t vector, power;
    if (!app_inspector_read_bool(tk, ui.on, &on) || !app_inspector_read_bool(tk, ui.launch, &launch) ||
        !app_inspector_read_int(tk, ui.vector, &vector) || !app_inspector_read_int(tk, ui.power, &power))
        return;
    BounceAir want = {0, 0, 0, 0, 0};
    if (on) {
        want.on = 1;
        want.down = air_choice(tk, ui.down, APP_AIR_DOWNS);
        want.launch = launch;
        want.vector = launch ? vector & 31 : 0;
        want.power = launch ? (power < 0 ? 0 : power > 15 ? 15 : power) : 0;
    }
    bool changed = side_write(app, ground, &want, ground ? "grounded hit" : "airborne hit");
    sync_side_to_ui(app, ground, false);
    if (!changed) return;
    app_update_physics_readouts(app);
    app_redraw_canvas(app);
    app_refresh_attack_table(app);
}

void app_on_air_changed(App *app)
{
    side_changed(app, 0);
}

void app_on_ground_changed(App *app)
{
    side_changed(app, 1);
}

void app_air_launch_set(App *app, int64_t vector, int64_t power)
{
    const BounceAir *a = app_air_shown(app);
    if (!a || !a->launch) return;
    BounceAir want = *a;
    want.vector = vector & 31;
    want.power = power & 15;
    if (!side_write(app, 0, &want, NULL)) return; /* the drag's own snapshot is its undo step (app_canvas.c) */
    sync_side_to_ui(app, 0, false);
}

/* "Also Decided Outside This Hit Row": move code that changes the opponent's reaction, rule tables and engine lines
   that name the hit row, and what an opponent in another stance takes (lib/hit_audit.h). The source is read once a
   run, on the first hit row shown. */
void app_sync_hit_audit(App *app)
{
    const HitData *hd = app_current_hit_data(app);
    if (!hd || app->no_active_hit_data || !app->repo_root) {
        tkc_var_set(app->tk, app->var_hd_audit, "");
        return;
    }
    if (!app->hit_audit) app->hit_audit = hit_audit_new(app->repo_root);
    const ActionEntry *act = app->current_action;
    char *text = hit_audit_row_text(app->hit_audit, app->char_id, app->current_atck_no, hd->damage_type & CONST_DM_NO_MASK,
                                    act ? &act->routine_hints : NULL);
    tkc_var_set(app->tk, app->var_hd_audit, *text ? text : APP_AUDIT_NONE);
    free(text);
}

void app_sync_hit_data_to_ui(App *app)
{
    const HitData *hd = app_current_hit_data(app);
    app_used_by_update(app); /* the form's "Used by (N)" for the row it now shows */
    if (!sync_whiff_special_ui(app)) return;
    sync_bounce_to_ui(app);
    {
        bool pick = !app->air_picked || app->air_pick_char != app->char_id || app->air_pick_row != app->current_atck_no;
        app->air_picked = true;
        app->air_pick_char = app->char_id;
        app->air_pick_row = app->current_atck_no;
        sync_side_to_ui(app, 0, pick);
        sync_side_to_ui(app, 1, pick);
    }
    app_sync_cancel_to_ui(app);
    app_sync_hit_audit(app);
    if (!hd) return;

    Tkc *tk = app->tk;
    app->suppress_callbacks = true;
    tkc_var_set(tk, app->var_hd_comment, hd->comment ? hd->comment : "");
#define SET(var, value) tkc_var_set_int(tk, app->var_hd_##var, (value))
    SET(damage, hd->damage);
    SET(special, !!(hd->atck_kind & CONST_A_SPECIAL));
    SET(hyper, !!(hd->atck_kind & CONST_A_HYPER));
    SET(cls40, !!(hd->atck_kind & CONST_A_CLS_40));
    SET(cls80, !!(hd->atck_kind & CONST_A_CLS_80));

    SET(no_chip, !!(hd->hit_flag & CONST_NO_CHIP));
    SET(no_weight, !!(hd->hit_flag & CONST_NO_WEIGHT));
    SET(no_scale, !!(hd->hit_flag & CONST_NO_SCALE));
    SET(no_combo, !!(hd->hit_flag & CONST_NO_COMBO));
    SET(no_ko, !!(hd->hit_flag & CONST_NO_KO));
    SET(black_combo, !!(hd->hit_flag & CONST_BLACK_COMBO));
    SET(aerial_fin, !!(hd->hit_flag & CONST_AERIAL_FINISH));

    SET(shc, hd->shc & 63);
    SET(shc_nogauge, !!(hd->shc & 0x40));

    char *guard = field_bits_choice_label(constants_guard_types, CONSTANTS_N_GUARD_TYPES,
                                          hd->atck_kind & CONST_A_GUARD_MASK, 0);
    tkc_var_set(tk, app->var_hd_guard, guard);
    free(guard);
    char *strength = field_bits_choice_label(constants_strength_levels, CONSTANTS_N_STRENGTH_LEVELS,
                                             hd->damage_kind & CONST_K_LV_MASK, 2);
    tkc_var_set(tk, app->var_hd_strength, strength);
    free(strength);
    SET(k_low, !!(hd->damage_kind & CONST_K_LOW));
    SET(k_back_max, !!(hd->damage_kind & CONST_K_BACK_MAX));
    const char *element = constants_element_name(hd->damage_kind & CONST_K_ELEM_MASK);
    tkc_var_set(tk, app->var_hd_element, element ? element : constants_elements[0].name);

    SET(hit_stop, hd->hit_stop);
    SET(guard_time, hd->guard_time);
    SET(sandbag_time, hd->sandbag_time);
    SET(sleep_time, hd->sleep_time);
    SET(catch_ng, hd->catch_ng_time & 0x3F);
    SET(piyo, hd->piyo);
    SET(hit_cnt, hd->hit_cnt);
    SET(jug, hd->jug);
    SET(abyss_jug, hd->abyss_jug);

    int64_t dm_no = hd->damage_type & CONST_DM_NO_MASK;
    const ConstIdNameDesc *dm = constants_dm_type(dm_no);
    char unknown[32];
    snprintf(unknown, sizeof unknown, "%" PRId64 ": Unknown", dm_no);
    tkc_var_set(tk, app->var_hd_dm_no, dm ? dm->name : unknown);
    tkc_var_set(tk, app->var_hd_dm_desc, dm ? dm->desc : "");
    SET(fly_screen, !!(hd->damage_type & CONST_FLY_SCREEN));
    SET(no_vec, !!(hd->damage_type & CONST_NO_VEC));
    SET(no_zu, !!(hd->damage_type & CONST_NO_ZU));
    SET(pull, !!(hd->unk_1a_1 & CONST_EX_PULL));

    SET(power, hd->power & 15);
    SET(vector, hd->vector);
    SET(mark, hd->hit_mark);
    SET(se, hd->hit_se);
    SET(score, hd->score);
    SET(range, hd->atck_range);
    SET(cpu_ans, hd->cpu_answer_no);
    SET(rbox1, hd->range_box);
    SET(rbox2, hd->range_box2);
    SET(unk13, hd->unk_13);
    SET(unk15, hd->unk_15);
    SET(unk1a0, hd->unk_1a_0);
    SET(unk1a1, hd->unk_1a_1);
#undef SET
    app->suppress_callbacks = false;
    app_update_physics_readouts(app);
}

void app_on_vector_slider(App *app)
{
    if (app->suppress_callbacks) return;
    int64_t vector;
    if (!app_inspector_read_int(app->tk, app->var_hd_vector, &vector)) return;
    /* IntVar.get has already truncated the scale's float, so round(float(vector)) is vector in the scale range. */
    tkc_var_set_int(app->tk, app->var_hd_vector, vector);
    app_on_hit_data_changed(app);
}

typedef struct {
    const char *var;
    int mask;
} FlagField;

static bool read_flags(Tkc *tk, const FlagField *fields, size_t n, int64_t *bits)
{
    for (size_t i = 0; i < n; i++) {
        bool enabled;
        if (!app_inspector_read_bool(tk, fields[i].var, &enabled)) return false;
        if (enabled) *bits |= fields[i].mask;
    }
    return true;
}

bool app_on_hit_data_changed(App *app)
{
    if (app->suppress_callbacks || !app->char_data || app->no_active_hit_data) return true;
    HitData *original = app_current_hit_data(app);
    if (!original) return true;
    HitData candidate = *original;
    HitData *hd = &candidate;
    Tkc *tk = app->tk;

    int64_t value;
#define READ(var) app_inspector_read_int(tk, app->var_hd_##var, &value)
#define ASSIGN(field, var, lo, hi)             \
    do {                                      \
        if (!READ(var)) return false;         \
        if (value < (lo) || value > (hi)) {    \
            app_set_status(app, "Hit data field out of range: " #var); \
            return false;                     \
        }                                     \
        hd->field = value;                    \
    } while (0)
    ASSIGN(damage, damage, 0, 255);

    if (!app_inspector_read_choice(tk, app->var_hd_guard, 10, &value) ||
        value < 0 || value > CONST_A_GUARD_MASK) return false;
    int64_t attack_kind = value & CONST_A_GUARD_MASK;
    const FlagField attack_flags[] = {
        {app->var_hd_special, CONST_A_SPECIAL}, {app->var_hd_hyper, CONST_A_HYPER},
        {app->var_hd_cls40, CONST_A_CLS_40}, {app->var_hd_cls80, CONST_A_CLS_80},
    };
    if (!read_flags(tk, attack_flags, sizeof attack_flags / sizeof attack_flags[0], &attack_kind)) return false;
    hd->atck_kind = attack_kind;

    int64_t hit_flags = 0;
    const FlagField hit_fields[] = {
        {app->var_hd_no_chip, CONST_NO_CHIP}, {app->var_hd_no_weight, CONST_NO_WEIGHT},
        {app->var_hd_no_scale, CONST_NO_SCALE}, {app->var_hd_no_combo, CONST_NO_COMBO},
        {app->var_hd_no_ko, CONST_NO_KO}, {app->var_hd_black_combo, CONST_BLACK_COMBO},
        {app->var_hd_aerial_fin, CONST_AERIAL_FINISH},
    };
    if (!read_flags(tk, hit_fields, sizeof hit_fields / sizeof hit_fields[0], &hit_flags)) return false;
    hd->hit_flag = field_bits_merge_bits(hd->hit_flag, hit_flags, 0xFE);

    bool no_gauge;
    if (!READ(shc) || value < 0 || value > 63 ||
        !app_inspector_read_bool(tk, app->var_hd_shc_nogauge, &no_gauge)) return false;
    hd->shc = field_bits_merge_bits(hd->shc, (value & 63) | (no_gauge ? 0x40 : 0), 0x7F);

    int64_t level, element;
    if (!app_inspector_read_choice(tk, app->var_hd_strength, 0, &level) ||
        !app_inspector_read_choice(tk, app->var_hd_element, 0, &element) ||
        level < 0 || (level & ~CONST_K_LV_MASK) || element < 0 || element > CONST_K_ELEM_MASK)
        return false;
    int64_t damage_kind = (level & CONST_K_LV_MASK) | (element & CONST_K_ELEM_MASK);
    const FlagField damage_flags[] = {
        {app->var_hd_k_low, CONST_K_LOW}, {app->var_hd_k_back_max, CONST_K_BACK_MAX},
    };
    if (!read_flags(tk, damage_flags, sizeof damage_flags / sizeof damage_flags[0], &damage_kind)) return false;
    hd->damage_kind = damage_kind;

    ASSIGN(hit_stop, hit_stop, 0, 255);
    ASSIGN(guard_time, guard_time, 0, 255);
    ASSIGN(sandbag_time, sandbag_time, 0, 255);
    ASSIGN(sleep_time, sleep_time, 0, 255);
    if (!READ(catch_ng) || value < 0 || value > 63) return false;
    hd->catch_ng_time = field_bits_merge_bits(hd->catch_ng_time, value, 0x3F);
    ASSIGN(piyo, piyo, 0, 255);
    ASSIGN(hit_cnt, hit_cnt, 0, 255);
    ASSIGN(jug, jug, 0, 255);
    ASSIGN(abyss_jug, abyss_jug, 0, 255);

    if (!app_inspector_read_choice(tk, app->var_hd_dm_no, 10, &value) ||
        value < 0 || value > CONST_DM_NO_MASK) return false;
    int64_t dm_no = value & CONST_DM_NO_MASK;
    int64_t damage_type = dm_no;
    const FlagField type_flags[] = {
        {app->var_hd_fly_screen, CONST_FLY_SCREEN}, {app->var_hd_no_vec, CONST_NO_VEC},
        {app->var_hd_no_zu, CONST_NO_ZU},
    };
    if (!read_flags(tk, type_flags, sizeof type_flags / sizeof type_flags[0], &damage_type)) return false;
    hd->damage_type = damage_type;
    if (!READ(power) || value < 0 || value > 15) return false;
    hd->power = field_bits_merge_bits(hd->power, value, 0x0F);
    ASSIGN(vector, vector, -128, 127);
    ASSIGN(hit_mark, mark, 0, 255);
    ASSIGN(hit_se, se, 0, 255);
    ASSIGN(score, score, 0, 255);
    ASSIGN(atck_range, range, 0, 255);
    ASSIGN(cpu_answer_no, cpu_ans, 0, 255);
    ASSIGN(range_box, rbox1, 0, 255);
    ASSIGN(range_box2, rbox2, 0, 255);
    ASSIGN(unk_13, unk13, 0, 255);
    ASSIGN(unk_15, unk15, 0, 255);
    ASSIGN(unk_1a_0, unk1a0, 0, 255);
    ASSIGN(unk_1a_1, unk1a1, 0, 255);
    bool pull; /* EX_PULL, bit 0 of unk_1a[1]: the check box's, whatever the byte's box says */
    if (!app_inspector_read_bool(tk, app->var_hd_pull, &pull)) return false;
    hd->unk_1a_1 = field_bits_merge_bits(hd->unk_1a_1, pull ? CONST_EX_PULL : 0, CONST_EX_PULL);
#undef ASSIGN
#undef READ

    candidate.comment = strip_text(tkc_var_get(tk, app->var_hd_comment));
    const char *comment_problem = c_data_comment_problem(candidate.comment); /* the name goes into source comments */
    if (comment_problem) {
        app_report_error_tk(tk, "The name %s", comment_problem);
        free(candidate.comment);
        return false;
    }
    if (!memcmp(candidate.v, original->v, sizeof candidate.v) &&
        !strcmp(candidate.comment, original->comment ? original->comment : "")) {
        free(candidate.comment);
        return true;
    }
    app_push_undo(app, app_undo_hit_data_name(original, &candidate));
    free(original->comment);
    *original = candidate;
    app->dirty_data = true;
    app->suppress_callbacks = true; /* the byte's box shows the check box's bit */
    tkc_var_set_int(tk, app->var_hd_unk1a1, original->unk_1a_1);
    app->suppress_callbacks = false;
    const ConstIdNameDesc *dm = constants_dm_type(dm_no);
    tkc_var_set(tk, app->var_hd_dm_desc, dm ? dm->desc : "");
    app_sync_hit_audit(app); /* the reaction decides what another stance takes */
    app_sync_pds_to_ui(app); /* A_HYPER overrides the row's PDS settings. */
    app_update_physics_readouts(app);
    app_redraw_canvas(app);
    app_refresh_attack_table(app);
    return true;
}

static void set_reaction(App *app, int id)
{
    tkc_var_set(app->tk, app->var_hd_dm_no, constants_dm_type(id)->name);
}

void app_apply_kd_preset(App *app)
{
    Tkc *tk = app->tk;
    const char *preset = tkc_var_get(tk, app->var_hd_kd_preset);
    if (!app_current_hit_data(app) || strstr(preset, "Select preset")) return;
    if (strstr(preset, "ZU = 0")) {
        set_reaction(app, 0);
        tkc_var_set_int(tk, app->var_hd_black_combo, 0);
        tkc_var_set_int(tk, app->var_hd_aerial_fin, 0);
    } else if (strstr(preset, "BU_O = 1")) {
        set_reaction(app, 1);
        tkc_var_set_int(tk, app->var_hd_black_combo, 0);
    } else if (strstr(preset, "dm_no = 2)")) {
        set_reaction(app, 2);
    } else if (strstr(preset, "dm_no = 21)")) {
        set_reaction(app, 21);
    } else if (strstr(preset, "AS = 4")) {
        set_reaction(app, 4);
    } else if (strstr(preset, "BLACK_COMBO")) {
        set_reaction(app, 1);
        tkc_var_set_int(tk, app->var_hd_no_vec, 1);
        tkc_var_set_int(tk, app->var_hd_no_weight, 1);
        tkc_var_set_int(tk, app->var_hd_black_combo, 1);
        tkc_var_set_int(tk, app->var_hd_vector, 0);
        tkc_var_set_int(tk, app->var_hd_power, 11);
    } else if (strstr(preset, "AERIAL_FINISH")) {
        set_reaction(app, 1);
        tkc_var_set_int(tk, app->var_hd_no_vec, 1);
        tkc_var_set_int(tk, app->var_hd_aerial_fin, 1);
    } else if (strstr(preset, "dm_no = 17")) {
        set_reaction(app, 17);
    } else if (strstr(preset, "dm_no = 16")) {
        set_reaction(app, 16);
    } else if (strstr(preset, "dm_no = 12")) {
        set_reaction(app, 12);
    }
    app_on_hit_data_changed(app);
}

void app_on_bounce_changed(App *app)
{
    if (app->suppress_callbacks || !app->char_data || app->no_active_hit_data) return;
    app_push_undo(app, "bounce rule");

    Tkc *tk = app->tk;
    int64_t prop;
    bool need_air, no_fly;
    if (!app_inspector_read_choice(tk, app->var_bounce_prop, 10, &prop) ||
        !app_inspector_read_bool(tk, app->var_bounce_need_air, &need_air) ||
        !app_inspector_read_bool(tk, app->var_bounce_no_fly, &no_fly))
        return;
    double height;
    char *height_text = strip_text(tkc_var_get(tk, app->var_bounce_height));
    bool parsed_height = pyfloat_from_str(height_text, &height, NULL);
    free(height_text);
    if (!parsed_height || !(height > 0.0))
        height = 0.0;

    BounceVec *rules = &app->bounce_rules;
    size_t index = bounce_index(app);
    if (!prop) {
        if (index < rules->n && c_data_bounce_rule_has_hit_rule(&rules->v[index])) {
            /* the row keeps what it does to an opponent in the air or on the ground (air_hit_rules, ground_hit_rules) */
            rules->v[index].prop = rules->v[index].need_air = rules->v[index].no_fly_screen = 0;
            rules->v[index].height = 0.0;
        } else if (index < rules->n) {
            c_data_bounce_rule_free_text(&rules->v[index]);
            memmove(&rules->v[index], &rules->v[index + 1], (rules->n - index - 1) * sizeof *rules->v);
            rules->n--;
        }
    } else {
        const HitData *hd = app_current_hit_data(app);
        char fallback[32];
        int64_t row = app->current_atck_no;
        if (row < 0) snprintf(fallback, sizeof fallback, "0x-%" PRIx64, 0 - (uint64_t)row);
        else snprintf(fallback, sizeof fallback, "0x%02" PRIx64, (uint64_t)row);
        const char *label = hd && hd->comment && *hd->comment ? hd->comment : fallback;
        BounceRule rule = {app->char_id, app->current_atck_no, need_air, prop, no_fly, height,
                           app_inspector_rule_comment(app->char_id, label)};
        if (index < rules->n) {
            memcpy(rule.air, rules->v[index].air, sizeof rule.air);
            rule.air_note = rules->v[index].air_note; /* the notes move to the new rule */
            rule.ground_note = rules->v[index].ground_note;
            memcpy(rule.ground, rules->v[index].ground, sizeof rule.ground);
            free(rules->v[index].comment);
            rules->v[index] = rule;
        } else {
            VEC_PUSH(rules, rule);
        }
    }
    app->bounce_dirty = true;
    app->dirty_src_c = true;
    app_update_physics_readouts(app);
    app_refresh_attack_table(app);
}

void app_hit_data_free(App *app)
{
    hit_audit_free(app->hit_audit);
    app->hit_audit = NULL;
}
