
/* app_inspector: the inspector notebook (tools/move_editor/app.py:1454-1750; key_actions.py:59-74).
 *
 * The hit form's Attack Identity row ends with the "Used by (N)" menu button of the row the form shows
 * (app_used_by_button, app_gauge.c).
 *
 * Where it differs from app.py, and why:
 * - app_wire alone installs each wired spinbox's command; Python first sets a command that _wire_field replaces.
 * - The notebook paths are borrowed from Tkc and the flows from their widgets; App owns only the vector. */
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "key_actions.h"
#include "src_regions.h"

/* session.py:26 */
static const char *const inspector_tabs[] = {"Hit, Guard & Stun", "Knockback & Bounce", "Gauge, Cancels & Other"};

/* app.py:1595-1606 */
static const char *const presets[] = {
    "Ground Hitstun (ZU = 0)",
    "Air Launch - Techable (BU_O = 1)",
    "Soft Knockdown - No Air Tech (dm_no = 2)",
    "Hard Knockdown - No Air/Ground Tech (dm_no = 21)",
    "Sweep Knockdown (AS = 4)",
    "Launcher - Super Jump Cancel (BLACK_COMBO)",
    "Air Combo Finisher (AERIAL_FINISH)",
    "Slam - Soft Knockdown (dm_no = 17)",
    "Dizzy Crumple (dm_no = 16)",
    "Snapback (dm_no = 12)",
};

static void hit_changed(void *ctx) { app_on_hit_data_changed(ctx); }
static void bounce_changed(void *ctx) { app_on_bounce_changed(ctx); }
static void air_changed(void *ctx) { app_on_air_changed(ctx); }
static void ground_changed(void *ctx) { app_on_ground_changed(ctx); }
static void cancel_changed(void *ctx) { app_on_cancel_changed(ctx); }
static void cancel_separate_changed(void *ctx) { app_on_cancel_separate_changed(ctx); }
static void rbeat_changed(void *ctx) { app_on_rbeat_changed(ctx); }
static void rbeat_default_changed(void *ctx) { app_on_rbeat_default_changed(ctx); }
static void chains_changed(void *ctx) { app_on_chains_changed(ctx); }
static void from_add(void *ctx) { app_on_from_add(ctx); }
static void from_remove(void *ctx) { app_on_from_remove(ctx); }
static void pds_exempt_changed(void *ctx) { app_on_pds_exempt_changed(ctx); }
static void pds_opt_changed(void *ctx) { app_on_pds_opt_changed(ctx); }
static void pds_share_move(void *ctx) { app_on_pds_share_move(ctx); }
static void pds_split_move(void *ctx) { app_on_pds_split_move(ctx); }
static void pds_install_changed(void *ctx) { app_on_pds_install_changed(ctx); }
static void apply_preset(void *ctx) { app_apply_kd_preset(ctx); }
static void apply_whiff(void *ctx) { app_apply_special_whiff(ctx); }

static bool hit_selected(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    hit_changed(ctx);
    return false;
}

static bool bounce_selected(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    bounce_changed(ctx);
    return false;
}

static bool air_selected(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    air_changed(ctx);
    return false;
}

static bool air_level_selected(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_on_air_level_selected(ctx);
    return false;
}

static bool ground_selected(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    ground_changed(ctx);
    return false;
}

static bool ground_level_selected(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_on_ground_level_selected(ctx);
    return false;
}

static void vector_changed(void *ctx, int argc, const char *const *argv)
{
    (void)argc;
    (void)argv;
    app_on_vector_slider(ctx);
}

static void tip(App *app, const char *widget, const char *key)
{
    const char *text = tooltip_field(key);
    if (text) tooltip_attach(app->tips, widget, text);
}

static ColumnFlow *tab(App *app, const char *title)
{
    ScrollableFrame *sf = scrollable_frame_new(app->tk, app->insp);
    TKC(app->tk, app->insp, "add", scrollable_frame_path(sf), "-text", title);
    VEC_PUSH(&app->scrollers, sf);
    ColumnFlow *flow = column_flow_new(app->tk, scrollable_frame_inner(sf), COL_FLOW_MIN_CELL_WIDTH);
    VEC_PUSH(&app->insp_flows, flow);
    return flow;
}

/* a section title that names the file the rows of a rule table are in (lib/src_regions.h) */
static const char *rule_title(char *buf, size_t n, const char *what, SrcRegionId region)
{
    snprintf(buf, n, "%s (%s)", what, src_region_path(region));
    return buf;
}

static const char *section(Tkc *tk, const char *parent, const char *title)
{
    const char *box = TKW(tk, "ttk::labelframe", parent, "section", "-text", title, "-padding", "5");
    TKC(tk, "pack", box, "-fill", "x", "-padx", "4", "-pady", "3");
    return box;
}

static const char *row(Tkc *tk, const char *parent, const char *pady)
{
    const char *frame = tkc_widget(tk, "ttk::frame", parent, "row", NULL);
    TKC(tk, "pack", frame, "-fill", "x", "-pady", pady);
    return frame;
}

static const char *label(Tkc *tk, const char *parent, const char *text, const char *padx)
{
    const char *widget = TKW(tk, "ttk::label", parent, "label", "-text", text);
    TKC(tk, "pack", widget, "-side", "left", "-padx", padx);
    return widget;
}

static const char *readout(Tkc *tk, const char *parent, const char *var, const char *style, const char *font, const char *pady)
{
    const char *widget = TKW(tk, "ttk::label", parent, "readout", "-textvariable", var,
                             "-style", style, "-justify", "left", "-wraplength", "480");
    if (font) TKC(tk, widget, "configure", "-font", font);
    TKC(tk, "pack", widget, "-anchor", "w", "-pady", pady);
    return widget;
}

static void spin(App *app, const char *parent, const char *text, const char *var, int lo, int hi,
                 const char *width, const char *key)
{
    Tkc *tk = app->tk;
    char from[16], to[16];
    snprintf(from, sizeof from, "%d", lo);
    snprintf(to, sizeof to, "%d", hi);
    const char *lbl = label(tk, parent, text, "0");
    const char *widget = TKW(tk, "ttk::spinbox", parent, "spin", "-from", from, "-to", to,
                             "-textvariable", var, "-width", width);
    TKC(tk, "pack", widget, "-side", "left", "-padx", "2 8");
    char *name = util_py_rstrip_chars(text, ":");
    app_wire(app, widget, var, hit_changed, app, true, lo, hi, name, false, true);
    free(name);
    tip(app, lbl, key);
    tip(app, widget, key);
}

static const char *check(App *app, const char *parent, const char *text, const char *var, TkcFn apply,
                         const char *key, const char *padx)
{
    Tkc *tk = app->tk;
    const char *widget = tkc_path(tk, parent, "check");
    TKC(tk, "ttk::checkbutton", widget, "-text", text, "-variable", var, "-command",
        tkc_command(tk, widget, apply, app));
    TKC(tk, "pack", widget, "-side", "left", "-padx", padx);
    tip(app, widget, key);
    return widget;
}

static void button(App *app, const char *parent, const char *text, TkcFn apply, const char *padx)
{
    Tkc *tk = app->tk;
    const char *widget = tkc_path(tk, parent, "button");
    TKC(tk, "ttk::button", widget, "-text", text, "-command", tkc_command(tk, widget, apply, app));
    TKC(tk, "pack", widget, "-side", "left", "-padx", padx);
}

static const char *combo(App *app, const char *parent, const char *var, const char *width,
                         const char *const *names, size_t count, const char *key, TkcEventFn apply)
{
    Tkc *tk = app->tk;
    char *values = tkc_list(names, count);
    const char *widget = TKW(tk, "ttk::combobox", parent, "combo", "-textvariable", var,
                             "-values", values, "-state", "readonly", "-width", width);
    free(values);
    if (apply) tkc_bind(tk, widget, "<<ComboboxSelected>>", false, apply, app);
    tip(app, widget, key);
    return widget;
}

static void hit_cell(App *app, const char *cell)
{
    Tkc *tk = app->tk;
    const char *id = section(tk, cell, "Attack Identity");
    const char *r = row(tk, id, "0");
    label(tk, r, "Name / Note:", "0");
    const char *entry = TKW(tk, "ttk::entry", r, "comment", "-textvariable", app->var_hd_comment);
    TKC(tk, "pack", entry, "-side", "left", "-fill", "x", "-expand", "1", "-padx", "4");
    app_wire(app, entry, app->var_hd_comment, hit_changed, app, false, 0, 0, "Name / Note", false, false);
    tip(app, entry, "hd_comment");
    TKC(tk, "pack", app_used_by_button(app, r, true), "-side", "left", "-padx", "0 2"); /* every move of the row */

    const char *damage = section(tk, cell, "Damage, Chip & Attack Class");
    r = row(tk, damage, "0");
    spin(app, r, "Damage on Hit:", app->var_hd_damage, 0, 255, "6", "hd_damage");
    const char *chip = TKW(tk, "ttk::label", r, "chip", "-textvariable", app->var_hd_chip_info,
                           "-style", "Info.TLabel");
    TKC(tk, "pack", chip, "-side", "left", "-padx", "4");

    r = row(tk, damage, "3 0");
    check(app, r, "Special Move (Chip + Meter)", app->var_hd_special, hit_changed, "hd_special", "2");
    check(app, r, "Hyper Combo (Chip + Scaling)", app->var_hd_hyper, hit_changed, "hd_hyper", "2");
    r = row(tk, damage, "3 0");
    check(app, r, "Cmd/Throw (0x40)", app->var_hd_cls40, hit_changed, "hd_cls40", "2");
    check(app, r, "Chip Bit (0x80)", app->var_hd_cls80, hit_changed, "hd_cls80", "2");

    r = row(tk, damage, "3 0");
    check(app, r, "No Chip Damage", app->var_hd_no_chip, hit_changed, "hd_no_chip", "2");
    check(app, r, "No Combo Scaling", app->var_hd_no_scale, hit_changed, "hd_no_scale", "2");
    r = row(tk, damage, "3 0");
    check(app, r, "Don't Count Combo", app->var_hd_no_combo, hit_changed, "hd_no_combo", "2");
    check(app, r, "Non-Lethal (No KO)", app->var_hd_no_ko, hit_changed, "hd_no_ko", "2");
}

static void guard_cell(App *app, const char *cell)
{
    Tkc *tk = app->tk;
    const char *box = section(tk, cell, "Guard, Strength, Stun & Timing");
    const char *guard[CONSTANTS_N_GUARD_TYPES], *strength[CONSTANTS_N_STRENGTH_LEVELS];
    const char *element[CONSTANTS_N_ELEMENTS];
    for (size_t i = 0; i < CONSTANTS_N_GUARD_TYPES; i++) guard[i] = constants_guard_types[i].name;
    for (size_t i = 0; i < CONSTANTS_N_STRENGTH_LEVELS; i++) strength[i] = constants_strength_levels[i].name;
    for (size_t i = 0; i < CONSTANTS_N_ELEMENTS; i++) element[i] = constants_elements[i].name;

    const char *r = row(tk, box, "0");
    label(tk, r, "Guard:", "0");
    const char *widget = combo(app, r, app->var_hd_guard, "24", guard, CONSTANTS_N_GUARD_TYPES,
                               "hd_guard", hit_selected);
    TKC(tk, "pack", widget, "-side", "left", "-padx", "2 8");

    r = row(tk, box, "3 0");
    label(tk, r, "Strength:", "0");
    widget = combo(app, r, app->var_hd_strength, "24", strength, CONSTANTS_N_STRENGTH_LEVELS,
                   "hd_strength", hit_selected);
    TKC(tk, "pack", widget, "-side", "left", "-padx", "2");

    r = row(tk, box, "3 0");
    check(app, r, "Lower-Body Hit Anim (K_LOW)", app->var_hd_k_low, hit_changed, "hd_k_low", "2");
    check(app, r, "Max Block Push (K_BACK_MAX)", app->var_hd_k_back_max, hit_changed, "hd_k_back_max", "6");
    r = row(tk, box, "3 0");
    label(tk, r, "Element:", "0 2");
    widget = combo(app, r, app->var_hd_element, "20", element, CONSTANTS_N_ELEMENTS, "hd_element", hit_selected);
    TKC(tk, "pack", widget, "-side", "left");

    r = row(tk, box, "4 0");
    spin(app, r, "Hitstop:", app->var_hd_hit_stop, 0, 255, "5", "hd_hit_stop");
    spin(app, r, "Blockstun (0=default):", app->var_hd_guard_time, 0, 255, "5", "hd_guard_time");
    const char *eff = TKW(tk, "ttk::label", r, "effective", "-textvariable", app->var_hd_guard_time_eff,
                          "-style", "Info.TLabel");
    TKC(tk, "pack", eff, "-side", "left");

    r = row(tk, box, "3 0");
    spin(app, r, "Air Tech Lockout:", app->var_hd_sandbag_time, 0, 255, "5", "hd_sandbag");
    spin(app, r, "Down Time:", app->var_hd_sleep_time, 0, 255, "5", "hd_sleep");
    r = row(tk, box, "3 0");
    spin(app, r, "Throw Invuln:", app->var_hd_catch_ng, 0, 63, "4", "hd_catch_ng");
    r = row(tk, box, "3 0");
    spin(app, r, "Dizzy/Stun:", app->var_hd_piyo, 0, 255, "4", "hd_piyo");
    spin(app, r, "Hit Count:", app->var_hd_hit_cnt, 0, 255, "4", "hd_hit_cnt");
    r = row(tk, box, "3 0");
    spin(app, r, "Armor Damage:", app->var_hd_jug, 0, 255, "4", "hd_jug");
    spin(app, r, "Abyss Armor Dmg:", app->var_hd_abyss_jug, 0, 255, "4", "hd_abyss_jug");
}

static void knockback_cell(App *app, const char *cell)
{
    Tkc *tk = app->tk;
    const char *box = section(tk, cell, "Knockback, Launch Trajectory & Knockdown (On Hit / On Block)");
    const char *r = row(tk, box, "0");
    label(tk, r, "Knockdown Preset:", "0");
    app->cb_kd_preset = combo(app, r, app->var_hd_kd_preset, "34", presets, sizeof presets / sizeof presets[0],
                              "hd_kd_preset", NULL);
    TKC(tk, "pack", app->cb_kd_preset, "-side", "left", "-padx", "4");
    button(app, r, "Apply Preset", apply_preset, "0");

    r = row(tk, box, "4 0");
    label(tk, r, "Reaction Type:", "0");
    const char *reactions[CONSTANTS_N_DM_TYPES];
    for (size_t i = 0; i < CONSTANTS_N_DM_TYPES; i++) reactions[i] = constants_dm_types[i].name;
    const char *widget = combo(app, r, app->var_hd_dm_no, "38", reactions, CONSTANTS_N_DM_TYPES,
                               "hd_dm_no", hit_selected);
    TKC(tk, "pack", widget, "-side", "left", "-padx", "4", "-fill", "x", "-expand", "1");
    readout(tk, box, app->var_hd_dm_desc, "Muted.TLabel", NULL, "1 2");

    r = row(tk, box, "0");
    check(app, r, "Launcher (Super Jump Cancel)", app->var_hd_black_combo, hit_changed, "hd_black_combo", "2");
    check(app, r, "Aerial Finisher", app->var_hd_aerial_fin, hit_changed, "hd_aerial_fin", "2");
    r = row(tk, box, "2 0");
    check(app, r, "Camera Follow Offscreen", app->var_hd_fly_screen, hit_changed, "hd_fly_screen", "2");
    r = row(tk, box, "2 0");
    check(app, r, "Fixed Angle (NO_VEC)", app->var_hd_no_vec, hit_changed, "hd_no_vec", "2");
    check(app, r, "No Corner Pushback (NO_ZU)", app->var_hd_no_zu, hit_changed, "hd_no_zu", "2");
    r = row(tk, box, "2 0");
    check(app, r, "Ignore Weight (NO_WEIGHT)", app->var_hd_no_weight, hit_changed, "hd_no_weight", "2");
    check(app, r, "Pull on Grounded Hit/Block (EX_PULL)", app->var_hd_pull, hit_changed, "hd_pull", "2");

    r = row(tk, box, "4 0");
    spin(app, r, "Knockback Power (0..15):", app->var_hd_power, 0, 15, "5", "hd_power");
    r = row(tk, box, "3 0");
    spin(app, r, "Launch Angle (0..31):", app->var_hd_vector, -128, 127, "5", "hd_vector");
    const char *scale = tkc_path(tk, r, "scale");
    TKC(tk, "ttk::scale", scale, "-from", "0", "-to", "31", "-variable", app->var_hd_vector,
        "-orient", "horizontal", "-length", "110", "-command", tkc_command_args(tk, scale, vector_changed, app));
    TKC(tk, "pack", scale, "-side", "left", "-padx", "4");
    tip(app, scale, "hd_vector");

    widget = TKW(tk, "ttk::label", box, "physics", "-textvariable", app->var_hd_physics_detail, "-font", "Consolas 9",
                 "-justify", "left", "-style", "InfoDark.TLabel");
    TKC(tk, "pack", widget, "-anchor", "w", "-pady", "3 0");
}

static void bounce_cell(App *app, const char *cell)
{
    Tkc *tk = app->tk;
    char title[160];
    const char *box = section(tk, cell, rule_title(title, sizeof title, "Ground Bounce & Wall Bounce", SRC_REGION_BOUNCE_RULES));
    const char *r = row(tk, box, "0");
    label(tk, r, "Bounce Property:", "0");
    const char *props[CONSTANTS_N_BOUNCE_PROPS];
    StrList labels = {0};
    for (size_t i = 0; i < CONSTANTS_N_BOUNCE_PROPS; i++) {
        const ConstIdNameDesc *p = &constants_bounce_props[i];
        StrBuf text;
        sb_init(&text);
        sb_printf(&text, "%d: %s (%s)", p->id, p->name, p->desc);
        char *value = sb_take(&text);
        VEC_PUSH(&labels, value);
        props[i] = value;
    }
    const char *widget = combo(app, r, app->var_bounce_prop, "36", props, CONSTANTS_N_BOUNCE_PROPS,
                               "hd_bounce_prop", bounce_selected);
    strlist_free(&labels);
    TKC(tk, "pack", widget, "-side", "left", "-padx", "4");

    r = row(tk, box, "3 0");
    check(app, r, "Require Airborne Target", app->var_bounce_need_air, bounce_changed, "hd_bounce_air", "2");
    check(app, r, "Suppress Offscreen Camera", app->var_bounce_no_fly, bounce_changed, "hd_bounce_nofly", "6");
    r = row(tk, box, "3 0");
    label(tk, r, "Bounce Height:", "0 2");
    widget = TKW(tk, "ttk::entry", r, "height", "-textvariable", app->var_bounce_height, "-width", "6");
    TKC(tk, "pack", widget, "-side", "left");
    app_wire(app, widget, app->var_bounce_height, bounce_changed, app, false, 0, 0, "Bounce Height", false, false);
    tip(app, widget, "hd_bounce_height");
}

/* What the hit does to an opponent in the air, and to one on the ground, where that differs from the hit row:
   air_hit_rules and ground_hit_rules (src/rules/air_hit_rules.h, ground_hit_rules.h). The two blocks are the same form. */
static const char *air_spin(App *app, const char *parent, const char *text, const char *var, int hi, const char *key,
                            void (*changed)(void *))
{
    Tkc *tk = app->tk;
    char to[16];
    snprintf(to, sizeof to, "%d", hi);
    const char *lbl = label(tk, parent, text, "0");
    const char *widget = TKW(tk, "ttk::spinbox", parent, "spin", "-from", "0", "-to", to, "-textvariable", var, "-width", "5");
    TKC(tk, "pack", widget, "-side", "left", "-padx", "2 8");
    char *name = util_py_rstrip_chars(text, ":");
    app_wire(app, widget, var, changed, app, true, 0, hi, name, false, true);
    free(name);
    tip(app, lbl, key);
    tip(app, widget, key);
    return widget;
}

static void air_cell(App *app, const char *cell)
{
    Tkc *tk = app->tk;
    char title[160];
    const char *box = section(tk, cell, rule_title(title, sizeof title, "Against an Airborne Opponent", SRC_REGION_AIR_HIT_RULES));
    const char *r = row(tk, box, "0");
    label(tk, r, "Version:", "0");
    const char *widget = combo(app, r, app->var_air_level, "16", APP_AIR_LEVELS, 3, "hd_air_level", air_level_selected);
    TKC(tk, "pack", widget, "-side", "left", "-padx", "4");
    app->air_widgets[0] = check(app, r, "Different in the Air", app->var_air_on, air_changed, "hd_air_on", "6");

    r = row(tk, box, "3 0");
    tip(app, label(tk, r, "Knockdown:", "0"), "hd_air_down");
    widget = combo(app, r, app->var_air_down, "24", APP_AIR_DOWNS, 3, "hd_air_down", air_selected);
    TKC(tk, "pack", widget, "-side", "left", "-padx", "4");
    app->air_widgets[1] = widget;

    r = row(tk, box, "3 0");
    app->air_widgets[2] = check(app, r, "Own Launch Angle and Power", app->var_air_launch, air_changed, "hd_air_launch", "2");
    r = row(tk, box, "3 0");
    app->air_widgets[3] = air_spin(app, r, "Air Launch Angle (0..31):", app->var_air_vector, 31, "hd_air_vector", air_changed);
    app->air_widgets[4] = air_spin(app, r, "Air Knockback Power (0..15):", app->var_air_power, 15, "hd_air_power", air_changed);
}

static void ground_cell(App *app, const char *cell)
{
    Tkc *tk = app->tk;
    char title[160];
    const char *box = section(tk, cell, rule_title(title, sizeof title, "Against a Grounded Opponent", SRC_REGION_GROUND_HIT_RULES));
    const char *r = row(tk, box, "0");
    label(tk, r, "Version:", "0");
    const char *widget = combo(app, r, app->var_ground_level, "16", APP_AIR_LEVELS, 3, "hd_ground_level", ground_level_selected);
    TKC(tk, "pack", widget, "-side", "left", "-padx", "4");
    app->ground_widgets[0] = check(app, r, "Different on the Ground", app->var_ground_on, ground_changed, "hd_ground_on", "6");

    r = row(tk, box, "3 0");
    tip(app, label(tk, r, "Knockdown:", "0"), "hd_ground_down");
    widget = combo(app, r, app->var_ground_down, "24", APP_AIR_DOWNS, 3, "hd_ground_down", ground_selected);
    TKC(tk, "pack", widget, "-side", "left", "-padx", "4");
    app->ground_widgets[1] = widget;

    r = row(tk, box, "3 0");
    app->ground_widgets[2] = check(app, r, "Own Launch Angle and Power", app->var_ground_launch, ground_changed,
                                   "hd_ground_launch", "2");
    r = row(tk, box, "3 0");
    app->ground_widgets[3] = air_spin(app, r, "Ground Launch Angle (0..31):", app->var_ground_vector, 31, "hd_ground_vector",
                                      ground_changed);
    app->ground_widgets[4] = air_spin(app, r, "Ground Knockback Power (0..15):", app->var_ground_power, 15,
                                      "hd_ground_power", ground_changed);
}

/* What decides this hit outside its hit row, found in the game's source (lib/hit_audit.h): read-only. */
static void audit_cell(App *app, const char *cell)
{
    Tkc *tk = app->tk;
    const char *box = section(tk, cell, "Also Decided Outside This Hit Row (found in the game's source)");
    tooltip_attach(app->tips, readout(tk, box, app->var_hd_audit, "Plain.TLabel", NULL, "0"),
                   "Source rules and move code that can affect this hit, including potential PDS overrides.");
}

static void gauge_cell(App *app, const char *cell)
{
    Tkc *tk = app->tk;
    const char *box = section(tk, cell, "Gauge Generation (On Hit / On Whiff / On Block) [144 = 1 Bar]");
    const char *r = row(tk, box, "0");
    spin(app, r, "On Hit Base (0..63):", app->var_hd_shc, 0, 63, "5", "hd_shc");
    r = row(tk, box, "3 0");
    check(app, r, "No Attacker Meter on Hit", app->var_hd_shc_nogauge, hit_changed, "hd_shc_nogauge", "0");
    readout(tk, box, app->var_hd_meter_info, "Plain.TLabel", NULL, "2 2");

    r = row(tk, box, "3 0");
    tip(app, label(tk, r, "On Whiff (Special Move):", "0"), "whiff_sp");
    const char *whiff = TKW(tk, "ttk::spinbox", r, "whiff", "-from", "-144", "-to", "144",
                            "-textvariable", app->var_whiff_sp_amt, "-width", "5");
    TKC(tk, "pack", whiff, "-side", "left", "-padx", "4");
    tip(app, whiff, "whiff_sp");
    button(app, r, "Update pl_gauge_add", apply_whiff, "2");
    readout(tk, box, app->var_whiff_sp_label, "Muted.TLabel", NULL, "2 0");

    const char *note = TKW(tk, "ttk::label", box, "note", "-style", "Muted.TLabel",
                           "-wraplength", "480", "-justify", "left", "-text",
                           "On Whiff for normals is one table for every character: Tables workspace.");
    TKC(tk, "pack", note, "-anchor", "w", "-pady", "4 0");
    tip(app, note, "gauge_note");
    note = TKW(tk, "ttk::label", box, "note", "-style", "Muted.TLabel",
               "-wraplength", "480", "-justify", "left", "-text",
               "On Block Gain: +0 extra hit meter (block only grants startup whiff gauge if applicable;"
               " chip via Guard Flags).");
    TKC(tk, "pack", note, "-anchor", "w", "-pady", "2 0");
}

static void cancel_cell(App *app, const char *cell)
{
    Tkc *tk = app->tk;
    char title[160];
    snprintf(title, sizeof title, "Cancel Options (Current & Custom Overrides in %s)", src_region_path(SRC_REGION_CANCEL_RULES));
    const char *box = section(tk, cell, title);
    readout(tk, box, app->var_cancel_status, "InfoDark.TLabel", "Consolas 8", "0 3");
    const char *r = row(tk, box, "0");
    check(app, r, "Grant Jump Cancel", app->var_cancel_jump, cancel_changed, "cancel_jump", "2");
    check(app, r, "Grant Special Cancel", app->var_cancel_special, cancel_changed, "cancel_special", "8");
    r = row(tk, box, "3 0");
    check(app, r, "Grant Hyper Cancel", app->var_cancel_hyper, cancel_changed, "cancel_hyper", "2");
    app->chk_cancel_separate = check(app, r, "Separate per strength", app->var_cancel_separate,
                                    cancel_separate_changed, "cancel_separate", "8");
    TKC(tk, app->chk_cancel_separate, "state", "disabled");
    /* reverse beat: RBEAT_DEFAULT_PCT, or the character's override row of rbeat_rules[] (src/rules/rbeat_rules.h) */
    readout(tk, box, app->var_rbeat_status, "InfoDark.TLabel", "Consolas 8", "6 0");
    r = row(tk, box, "3 0");
    check(app, r, "Use Default", app->var_rbeat_default, rbeat_default_changed, "rbeat_default", "2");
    check(app, r, "Reverse Beat", app->var_rbeat_on, rbeat_changed, "rbeat_on", "8");
    const char *lbl = label(tk, r, "Damage after one (%):", "8 2");
    const char *pct = TKW(tk, "ttk::spinbox", r, "spin", "-from", "1", "-to", "100", "-textvariable", app->var_rbeat_pct,
                          "-width", "4");
    TKC(tk, "pack", pct, "-side", "left", "-padx", "2 8");
    app_wire(app, pct, app->var_rbeat_pct, rbeat_changed, app, true, 1, 100, "Damage after one", false, true);
    tip(app, lbl, "rbeat_pct");
    tip(app, pct, "rbeat_pct");
    /* chains on or off: the character's row of chain_off_rules[] (src/rules/chain_off_rules.h) */
    r = row(tk, box, "3 0");
    check(app, r, "Chains", app->var_chains_on, chains_changed, "chains_on", "2");
    /* "from" limits of the selected normal as a target: rows of nml_from_rules[] (src/rules/nml_from_rules.h) */
    readout(tk, box, app->var_from_status, "InfoDark.TLabel", "Consolas 8", "6 0");
    r = row(tk, box, "3 0");
    lbl = label(tk, r, "Source:", "2 2");
    tip(app, lbl, "from_src");
    app->cmb_from_src = combo(app, r, app->var_from_src, "10", NULL, 0, "from_src", NULL);
    TKC(tk, "pack", app->cmb_from_src, "-side", "left", "-padx", "2 4");
    button(app, r, "Add From", from_add, "4");
    button(app, r, "Remove From", from_remove, "4");
}

static const char *pds_button(App *app, const char *parent, const char *text, TkcFn apply, const char *key,
                              const char *padx)
{
    Tkc *tk = app->tk;
    const char *widget = tkc_path(tk, parent, "button");
    TKC(tk, "ttk::button", widget, "-text", text, "-command", tkc_command(tk, widget, apply, app));
    TKC(tk, "pack", widget, "-side", "left", "-padx", padx);
    tip(app, widget, key);
    return widget;
}

static void pds_cell(App *app, const char *cell)
{
    Tkc *tk = app->tk;
    char title[160];
    const char *box = section(tk, cell, rule_title(title, sizeof title, "PDS - Property Deterioration System", SRC_REGION_PDS_RULES));
    tip(app, readout(tk, box, app->var_pds_status, "InfoDark.TLabel", "Consolas 8", "0 3"), "pds_status");

    const char *r = row(tk, box, "0");
    app->chk_pds_exempt = check(app, r, "Exempt from PDS", app->var_pds_exempt, pds_exempt_changed, "pds_exempt", "2");
    const char *lbl = label(tk, r, "Group (0=default):", "8 2");
    app->spn_pds_group = TKW(tk, "ttk::spinbox", r, "spin", "-from", "0", "-to", "255",
                             "-textvariable", app->var_pds_group, "-width", "4");
    TKC(tk, "pack", app->spn_pds_group, "-side", "left", "-padx", "2 8");
    app_wire(app, app->spn_pds_group, app->var_pds_group, pds_opt_changed, app, true, 0, 255, "PDS Group", false, true);
    tip(app, lbl, "pds_group");
    tip(app, app->spn_pds_group, "pds_group");

    lbl = label(tk, r, "Free Uses (0=default 3):", "4 2");
    app->spn_pds_free_uses = TKW(tk, "ttk::spinbox", r, "spin", "-from", "0", "-to", "255",
                                 "-textvariable", app->var_pds_free_uses, "-width", "4");
    TKC(tk, "pack", app->spn_pds_free_uses, "-side", "left", "-padx", "2 4");
    app_wire(app, app->spn_pds_free_uses, app->var_pds_free_uses, pds_opt_changed, app, true, 0, 255,
             "PDS Free Uses", false, true);
    tip(app, lbl, "pds_free_uses");
    tip(app, app->spn_pds_free_uses, "pds_free_uses");

    r = row(tk, box, "3 0");
    app->btn_pds_share = pds_button(app, r, "Share Move Group", pds_share_move, "btn_pds_share", "2");
    app->btn_pds_split = pds_button(app, r, "Split Versions", pds_split_move, "btn_pds_split", "4");

    r = row(tk, box, "3 0");
    app->chk_pds_install = check(app, r, "Exempt Install", app->var_pds_install, pds_install_changed, "pds_install", "2");
}

static void other_cell(App *app, const char *cell)
{
    Tkc *tk = app->tk;
    const char *box = section(tk, cell, "Hit Spark, Sound, AI & Other Fields");
    const char *r = row(tk, box, "0");
    spin(app, r, "Hit Spark:", app->var_hd_mark, 0, 255, "5", "hd_mark");
    spin(app, r, "Hit Sound:", app->var_hd_se, 0, 255, "5", "hd_se");
    r = row(tk, box, "3 0");
    spin(app, r, "Score:", app->var_hd_score, 0, 255, "5", "hd_score");
    spin(app, r, "Range Byte:", app->var_hd_range, 0, 255, "5", "hd_range");
    r = row(tk, box, "3 0");
    spin(app, r, "AI Answer:", app->var_hd_cpu_ans, 0, 255, "5", "hd_cpu_ans");
    r = row(tk, box, "3 0");
    spin(app, r, "AI Range Box 1:", app->var_hd_rbox1, 0, 255, "5", "hd_rbox1");
    spin(app, r, "AI Range Box 2:", app->var_hd_rbox2, 0, 255, "5", "hd_rbox2");
    r = row(tk, box, "3 0");
    spin(app, r, "Special Flag (unk_13):", app->var_hd_unk13, 0, 255, "4", "hd_unk13");
    spin(app, r, "Hyper/Move ID (unk_15):", app->var_hd_unk15, 0, 255, "4", "hd_unk15");
    r = row(tk, box, "3 0");
    spin(app, r, "Extra Hit Stun (unk_1a[0]):", app->var_hd_unk1a0, 0, 255, "4", "hd_unk1a0");
    spin(app, r, "Ex Flags (unk_1a[1]):", app->var_hd_unk1a1, 0, 255, "4", "hd_unk1a1");
}

void app_build_inspector(App *app, const char *parent)
{
    Tkc *tk = app->tk;
    const char *box = TKW(tk, "ttk::labelframe", parent, "summary", "-text", "Move Property Summary", "-padding", "5");
    TKC(tk, "pack", box, "-fill", "x", "-pady", "0 4");
    /* The box is a notebook: the summary, and the move timeline panel that app_build_dock fills (it is built after
     * this, but its parent is made here). */
    app->summary_nb = tkc_widget(tk, "ttk::notebook", box, "summary_nb", NULL);
    TKC(tk, "pack", app->summary_nb, "-fill", "x");
    const char *sum_tab = tkc_widget(tk, "ttk::frame", app->summary_nb, "summary_tab", (const char *)NULL);
    TKC(tk, app->summary_nb, "add", sum_tab, "-text", "Summary", "-padding", "3");
    const char *summary = TKW(tk, "ttk::label", sum_tab, "summary", "-textvariable", app->var_hd_summary,
                              "-font", "Consolas 9", "-justify", "left", "-wraplength", "470");
    TKC(tk, "pack", summary, "-fill", "x");
    app->move_timeline_parent = tkc_widget(tk, "ttk::frame", app->summary_nb, "move_timeline", (const char *)NULL);
    TKC(tk, app->summary_nb, "add", app->move_timeline_parent, "-text", "Move Timeline", "-padding", "3");
    app->insp = tkc_widget(tk, "ttk::notebook", parent, "inspector", NULL);
    TKC(tk, "pack", app->insp, "-fill", "both", "-expand", "1");

    ColumnFlow *flow = tab(app, inspector_tabs[0]);
    hit_cell(app, column_flow_cell(flow));
    guard_cell(app, column_flow_cell(flow));
    flow = tab(app, inspector_tabs[1]);
    knockback_cell(app, column_flow_cell(flow));
    audit_cell(app, column_flow_cell(flow));
    bounce_cell(app, column_flow_cell(flow));
    air_cell(app, column_flow_cell(flow));
    ground_cell(app, column_flow_cell(flow));
    flow = tab(app, inspector_tabs[2]);
    gauge_cell(app, column_flow_cell(flow));
    cancel_cell(app, column_flow_cell(flow));
    pds_cell(app, column_flow_cell(flow));
    other_cell(app, column_flow_cell(flow));
}

void app_key_inspector(App *app, int delta)
{
    key_show_move_workspace(app);
    if (!app->insp) return;
    Tkc *tk = app->tk;
    TKC(tk, app->insp, "tabs");
    StrList tabs = tkc_result_list(tk);
    if (tabs.n) {
        TKC(tk, app->insp, "select");
        const char *selected = tkc_result(tk);
        int64_t current = 0;
        for (size_t i = 0; i < tabs.n; i++)
            if (!strcmp(selected, tabs.v[i])) {
                current = (int64_t)i;
                break;
            }
        const char *next = tabs.v[util_py_mod(current + delta, (int64_t)tabs.n)];
        TKC(tk, app->insp, "select", next);
        TKC(tk, app->insp, "tab", next, "-text");
        StrBuf status;
        sb_init(&status);
        sb_printf(&status, "Inspector: %s.", tkc_result(tk));
        app_set_status(app, status.s);
        sb_free(&status);
    }
    strlist_free(&tabs);
}

void app_key_inspector_next(App *app)
{
    app_key_inspector(app, 1);
}

void app_key_inspector_prev(App *app)
{
    app_key_inspector(app, -1);
}

void app_inspector_free(App *app)
{
    VEC_FREE(&app->insp_flows);
}
