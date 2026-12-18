
/* app_cancel: cancel overrides, whiff writes and physics readouts (tools/move_editor/app.py:4251-4456).
 *
 * Where it differs from app.py, and why:
 * - Parse and index errors print a single line and stop the local call chain, as Tk catches Python's traceback.
 * - A failure inside app_sync_whiff_special_ui stops at its void interface.
 * - app_current_frames and app_state_frames return a C array that the caller frees. */
#include "app.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "pyfloat.h"

/* app.h request */
bool app_inspector_read_int(Tkc *tk, const char *var, int64_t *out);
bool app_inspector_read_bool(Tkc *tk, const char *var, bool *out);
bool app_inspector_read_choice(Tkc *tk, const char *var, int base, int64_t *out);
char *app_inspector_rule_comment(int64_t char_id, const char *label);
size_t app_inspector_whiff_index(const App *app, const WhiffGaugeEntry *entry);

typedef struct {
    int64_t kind, id;
    const char *label;
} CancelKey;

static bool current_cancel_key(App *app, CancelKey *key)
{
    const ActionEntry *act = app->current_action;
    const McMove *move = app->current_move;
    if (act && act->group == 21 && move && move->sp_types.n) {
        *key = (CancelKey){1, move->sp_types.v[0], move->name};
        return true;
    }
    const HitData *hd = app->no_active_hit_data ? NULL : app_current_hit_data(app);
    if (hd) {
        *key = (CancelKey){0, app->current_atck_no, hd->comment};
        return true;
    }
    if (move && move->sp_types.n) {
        *key = (CancelKey){1, move->sp_types.v[0], move->name};
        return true;
    }
    return false;
}

static bool cancel_matches(const App *app, const CancelKey *key, const CancelRule *rule)
{
    return rule->pl_type == app->char_id && rule->act_kind == key->kind && rule->move_id == key->id;
}

static unsigned cancel_rule_mask(const CancelRule *rule)
{
    return rule->vers ? rule->vers : CANCEL_VERS_ALL;
}

static bool can_separate_cancel(const App *app)
{
    const McMove *move = app->current_move;
    return move && move->sp_types.n && move->versions.n >= 2;
}

static unsigned cancel_version_mask(const App *app)
{
    const char *key = app->current_version_key;
    if (!can_separate_cancel(app) || !key || !strcmp(key, "*")) return CANCEL_VERS_ALL;
    const McVersion *version = move_catalog_move_version(app->current_move, key);
    if (!version || !version->combos.n) return CANCEL_VERS_ALL;

    unsigned mask = 0;
    for (size_t i = 0; i < version->combos.n; i++) {
        CVer combo = version->combos.v[i];
        mask |= 1u << (2 * !!combo.level + !!combo.pk);
    }
    return mask;
}

static int64_t cancel_flags(const App *app, const CancelKey *key, unsigned mask, bool *split)
{
    int64_t flags = 0;
    *split = false;
    for (size_t i = 0; i < app->cancel_rules.n; i++) {
        const CancelRule *r = &app->cancel_rules.v[i];
        if (!cancel_matches(app, key, r)) continue;
        unsigned rule_mask = cancel_rule_mask(r);
        if (rule_mask != CANCEL_VERS_ALL) *split = true;
        if (rule_mask & mask) flags |= r->flags;
    }
    return flags;
}

/* app.py:4292-4307. The normal's catalog slot can point at a state outside groups 7-12. */
static void normal_chain(StrBuf *status, const App *app, int64_t group, int64_t anim)
{
    static const char *const table_names[6][6] = {
        {"lp_tbl", "mp_tbl", "hp_tbl"},
        {"lk_tbl", "mk_tbl", "hk_tbl"},
        {"lp_tbl", "mp_tbl", "hp_tbl"},
        {"lk_tbl", "mk_tbl", "hk_tbl"},
        {"j_lp_tbl", "j_mp_tbl", "j_hp_tbl", "sj_lp_tbl", "sj_mp_tbl", "sj_hp_tbl"},
        {"j_lk_tbl", "j_mk_tbl", "j_hk_tbl", "sj_lk_tbl", "sj_mk_tbl", "sj_hk_tbl"},
    };
    if (anim < 0 || anim >= 6) return;
    const char *name = table_names[group - 7][anim];
    SmapVal table;
    if (!name || !smap_get(&app->chain_tables, name, &table)) return;
    const IntVec *values = table.p;
    if (!values->n) return;

    static const char *const buttons[] = {"LP", "HP", "LK", "HK"};
    sb_puts(status, "Normal Chain: ");
    bool any = false;
    for (size_t i = 0; i < values->n && i < sizeof buttons / sizeof buttons[0]; i++) {
        if (values->v[i] >= 0) {
            if (any) sb_puts(status, ", ");
            sb_puts(status, buttons[i]);
            any = true;
        }
    }
    if (!any) sb_puts(status, "None");
    sb_putc(status, '\n');
}

/* the current character's row of rbeat_rules[], or -1 */
static ptrdiff_t rbeat_row(const App *app)
{
    for (size_t i = 0; i < app->rbeat_rules.n; i++)
        if (app->rbeat_rules.v[i].pl_type == app->char_id) return (ptrdiff_t)i;
    return -1;
}

/* The default (the percent the character's original chain gives, pl_rbeat_pct) when the character has no row, else its override row: on/off and the percent.
 * An off row shows the default percent, the one an override turned on again starts from. */
static void sync_rbeat_to_ui(App *app)
{
    ptrdiff_t i = rbeat_row(app);
    int64_t def = app->rbeat_default, pct = i >= 0 ? app->rbeat_rules.v[i].pct : def;
    bool on = pct > 0;
    if (!on) pct = def > 0 ? def : 100;
    bool suppressed = app->suppress_callbacks;
    app->suppress_callbacks = true;
    tkc_var_set_int(app->tk, app->var_rbeat_default, i < 0);
    tkc_var_set_int(app->tk, app->var_rbeat_on, on);
    tkc_var_set_int(app->tk, app->var_rbeat_pct, pct);
    app->suppress_callbacks = suppressed;
    char text[160];
    if (def < 0) snprintf(text, sizeof text, "Reverse beat: RBEAT_DEFAULT_PCT not found in src/pl_com.c");
    else if (i < 0)
        snprintf(text, sizeof text,
                 "Reverse beat: the default by its chain (%s, %" PRId64 "%%; jump %" PRId64 "%%, super jump %" PRId64 "%%)",
                 def ? "on" : "off", def, app->rbeat_default_air[0], app->rbeat_default_air[1]);
    else if (on) snprintf(text, sizeof text, "Reverse beat: this character's override (on, %" PRId64 "%%)", pct);
    else snprintf(text, sizeof text, "Reverse beat: this character's override (off)");
    tkc_var_set(app->tk, app->var_rbeat_status, text);
}

/* Sets the character's override row to pct (0: off), or removes it (pct < 0: use the default). */
static void set_rbeat_row(App *app, int64_t pct)
{
    ptrdiff_t i = rbeat_row(app);
    if (pct < 0 ? i < 0 : i >= 0 && app->rbeat_rules.v[i].pct == pct) {
        sync_rbeat_to_ui(app);
        return;
    }
    app_push_undo(app, "reverse beat");
    RbeatVec *rules = &app->rbeat_rules;
    if (pct >= 0 && i >= 0) {
        rules->v[i].pct = pct;
    } else if (pct >= 0) {
        RbeatRule rule = {app->char_id, pct, app_inspector_rule_comment(app->char_id, "reverse beat")};
        VEC_PUSH(rules, rule);
    } else {
        free(rules->v[i].comment);
        memmove(&rules->v[i], &rules->v[i + 1], (rules->n - (size_t)i - 1) * sizeof *rules->v);
        rules->n--;
    }
    app->rbeat_dirty = true;
    app->dirty_src_c = true;
    sync_rbeat_to_ui(app);
    app_set_status(app, pct < 0 ? "Reverse beat: this character uses the default."
                                : "Reverse beat: this character has an override.");
}

static void sync_chains_to_ui(App *app);
static void sync_from_to_ui(App *app);

void app_sync_cancel_to_ui(App *app)
{
    sync_rbeat_to_ui(app);
    sync_chains_to_ui(app);
    sync_from_to_ui(app);
    Tkc *tk = app->tk;
    const char *move_key = app->current_move ? app->current_move->key : NULL;
    if (app->cancel_separate_move_key && (!move_key || strcmp(app->cancel_separate_move_key, move_key)))
        app_cancel_free(app);

    CancelKey key;
    bool split = false;
    int64_t flags = current_cancel_key(app, &key) ? cancel_flags(app, &key, cancel_version_mask(app), &split) : 0;
    bool can_separate = can_separate_cancel(app);
    bool suppressed = app->suppress_callbacks;
    app->suppress_callbacks = true;
    if (app->chk_cancel_separate)
        TKC(tk, app->chk_cancel_separate, "state", can_separate ? "!disabled" : "disabled");
    tkc_var_set_int(tk, app->var_cancel_separate, can_separate && (split || app->cancel_separate_move_key));
    tkc_var_set_int(tk, app->var_cancel_jump, !!(flags & 1));
    tkc_var_set_int(tk, app->var_cancel_special, !!(flags & 2));
    tkc_var_set_int(tk, app->var_cancel_hyper, !!(flags & 4));
    app->suppress_callbacks = suppressed;

    const ActionEntry *act = app->current_action;
    size_t n_frames;
    CGFrame **frames = app_state_frames(app, &n_frames); /* the cancel rules are per state */
    bool has_atk = false, all_ng = n_frames != 0;
    for (size_t i = 0; i < n_frames; i++) {
        int64_t atck = frames[i]->atck;
        if ((atck & CONST_ATK) && !(atck & (CONST_ATE | CONST_CG_ATCK_NG))) has_atk = true;
        if (!(atck & CONST_CG_ATCK_NG)) all_ng = false;
    }
    free(frames);

    int64_t group = act ? act->group : -1, anim = act ? act->anim_idx : -1;
    if (act) {
        for (size_t i = 0; i < app->plain_redirect.n; i++) {
            const AppPlainRedirect *redirect = &app->plain_redirect.v[i];
            if (redirect->group == group && redirect->anim == anim) {
                group = redirect->fgrp;
                anim = redirect->level;
                break;
            }
        }
    }

    const HitData *hd = app->no_active_hit_data ? NULL : app_current_hit_data(app);
    bool launcher = hd && (hd->hit_flag & CONST_BLACK_COMBO);
    bool jump = (flags & 1) != 0;
    bool special = !all_ng || (flags & 2);
    bool hyper = !all_ng || (flags & 4);
    StrBuf status;
    sb_init(&status);
    if (act && group >= 7 && group <= 12) {
        normal_chain(&status, app, group, anim);
        const char *sj = launcher ? "Launcher (BLACK_COMBO)"
                         : jump    ? "Custom Override"
                         : flags & 8 ? "Custom Override (super jump only, on hit)"
                                     : "No";
        sb_printf(&status, "Special: %s | Hyper: %s | Super Jump: %s",
                  special ? "Yes" : "No (CG_ATCK_NG)", hyper ? "Yes" : "No (CG_ATCK_NG)", sj);
    } else if (act && act->group == 21) {
        const char *hyper_status;
        if (flags & 4) hyper_status = "Yes (Custom Override)";
        else if (has_atk && !all_ng) hyper_status = "Yes (on ATK frames)";
        else if (all_ng) hyper_status = "No (CG_ATCK_NG)";
        else hyper_status = "No (needs ATK frame or Override)";
        /* U+2014 */
        sb_printf(&status, "Special Move \xE2\x80\x94 Jump: %s | Special: %s | Hyper: %s",
                  jump ? "Yes (Override)" : "No", flags & 2 ? "Yes (Override)" : "No", hyper_status);
    } else if (act && act->group == 22) {
        /* U+2014 */
        sb_puts(&status, "Hyper Combo \xE2\x80\x94 DHC (Delayed Hyper Combo) into partner if meter >= 1;"
                         " Jump/Special/Hyper: No");
    } else {
        sb_printf(&status, "Jump: %s | Special: %s | Hyper: %s",
                  jump || launcher ? "Yes" : "No", special ? "Yes" : "No", hyper ? "Yes" : "No");
    }
    tkc_var_set(tk, app->var_cancel_status, status.s);
    sb_free(&status);
    app_sync_pds_to_ui(app);
}

static void apply_cancel_flags(App *app, const CancelKey *key, unsigned mask, int64_t flags)
{
    app_push_undo(app, "cancel rule");
    CancelVec *rules = &app->cancel_rules;
    size_t target = SIZE_MAX;
    /* A shared edit reuses the first row and its comment. A split prefers a row with matching flags. */
    if (flags && mask != CANCEL_VERS_ALL) {
        for (size_t i = 0; i < rules->n; i++) {
            const CancelRule *r = &rules->v[i];
            if (cancel_matches(app, key, r) && r->flags == flags) {
                target = i;
                break;
            }
        }
    }

    size_t n = 0;
    for (size_t i = 0; i < rules->n; i++) {
        CancelRule r = rules->v[i];
        if (cancel_matches(app, key, &r)) {
            unsigned remaining = cancel_rule_mask(&r) & ~mask;
            if (i == target || (flags && target == SIZE_MAX && !remaining)) {
                target = i;
                r.flags = flags;
                remaining |= mask;
            }
            if (!remaining) {
                free(r.comment);
                continue;
            }
            r.vers = remaining == CANCEL_VERS_ALL ? 0 : (uint8_t)remaining;
        }
        rules->v[n++] = r;
    }
    rules->n = n;

    if (flags && target == SIZE_MAX) {
        StrBuf label;
        sb_init(&label);
        if (key->label && *key->label) sb_puts(&label, key->label);
        else if (key->kind == 0) sb_printf(&label, "0x%02" PRIx64, (uint64_t)key->id);
        if (mask != CANCEL_VERS_ALL) sb_printf(&label, " %s", app->current_version_key);
        CancelRule rule = {app->char_id, key->kind, key->id, flags,
                           app_inspector_rule_comment(app->char_id, label.s ? label.s : ""),
                           mask == CANCEL_VERS_ALL ? 0 : (uint8_t)mask};
        sb_free(&label);
        VEC_PUSH(rules, rule);
    }
    app->cancel_dirty = true;
    app->dirty_src_c = true;
    app_sync_cancel_to_ui(app);
}

void app_on_cancel_changed(App *app)
{
    if (app->suppress_callbacks || !app->char_data) return;
    CancelKey key;
    if (!current_cancel_key(app, &key)) return;

    Tkc *tk = app->tk;
    bool jump, special, hyper;
    if (!app_inspector_read_bool(tk, app->var_cancel_jump, &jump) ||
        !app_inspector_read_bool(tk, app->var_cancel_special, &special) ||
        !app_inspector_read_bool(tk, app->var_cancel_hyper, &hyper))
        return;
    unsigned mask = tkc_var_get_bool(tk, app->var_cancel_separate) ? cancel_version_mask(app) : CANCEL_VERS_ALL;
    bool split;
    /* the bits without a checkbox (bit 3, super jump only, written by hand in src/rules/cancel_rules.h) are kept */
    int64_t flags = (cancel_flags(app, &key, mask, &split) & ~(int64_t)7) | (jump ? 1 : 0) | (special ? 2 : 0) | (hyper ? 4 : 0);
    apply_cancel_flags(app, &key, mask, flags);
}

void app_on_cancel_separate_changed(App *app)
{
    if (app->suppress_callbacks || !app->char_data || !can_separate_cancel(app)) return;
    app_cancel_free(app);
    if (tkc_var_get_bool(app->tk, app->var_cancel_separate)) {
        app->cancel_separate_move_key = util_xstrdup(app->current_move->key);
        return;
    }

    CancelKey key;
    if (!current_cancel_key(app, &key)) return;
    bool split;
    int64_t flags = cancel_flags(app, &key, cancel_version_mask(app), &split);
    if (!split) return;
    apply_cancel_flags(app, &key, CANCEL_VERS_ALL, flags);
    app_set_status(app, "Applied the selected version's cancel settings to all versions.");
}

/* The on/off switch and the percent as one row value: the percent, or 0 for off; -1 when unreadable */
static int64_t rbeat_ui_pct(App *app)
{
    bool on;
    int64_t pct;
    if (!app_inspector_read_bool(app->tk, app->var_rbeat_on, &on) ||
        !app_inspector_read_int(app->tk, app->var_rbeat_pct, &pct) || pct < 1 || pct > 100)
        return -1;
    return on ? pct : 0;
}

/* The on/off switch or the percent: an edit writes the character's override row (one that gives what the default
 * already gives writes none while the character has no row). */
void app_on_rbeat_changed(App *app)
{
    if (app->suppress_callbacks || !app->char_data) return;
    int64_t pct = rbeat_ui_pct(app);
    if (pct < 0) return;
    if (rbeat_row(app) < 0 && pct == app->rbeat_default) {
        sync_rbeat_to_ui(app);
        return;
    }
    set_rbeat_row(app, pct);
}

/* "Use Default": on removes the character's override row, off writes one with what the switch and percent show. */
void app_on_rbeat_default_changed(App *app)
{
    if (app->suppress_callbacks || !app->char_data) return;
    if (tkc_var_get_bool(app->tk, app->var_rbeat_default)) {
        set_rbeat_row(app, -1);
        return;
    }
    int64_t pct = rbeat_ui_pct(app);
    if (pct < 0) {
        sync_rbeat_to_ui(app);
        return;
    }
    set_rbeat_row(app, pct);
}

/* ---- chains on or off: the character's row of chain_off_rules[] (src/rules/chain_off_rules.h) ---- */

static ptrdiff_t chain_off_row(const App *app)
{
    for (size_t i = 0; i < app->chain_off_rules.n; i++)
        if (app->chain_off_rules.v[i].pl_type == app->char_id) return (ptrdiff_t)i;
    return -1;
}

static void sync_chains_to_ui(App *app)
{
    bool suppressed = app->suppress_callbacks;
    app->suppress_callbacks = true;
    tkc_var_set_int(app->tk, app->var_chains_on, chain_off_row(app) < 0);
    app->suppress_callbacks = suppressed;
}

/* The "Chains" switch: off writes the character's row of chain_off_rules[], on removes it. */
void app_on_chains_changed(App *app)
{
    if (app->suppress_callbacks || !app->char_data) return;
    bool on;
    if (!app_inspector_read_bool(app->tk, app->var_chains_on, &on)) return;
    ptrdiff_t i = chain_off_row(app);
    if (on == (i < 0)) {
        sync_chains_to_ui(app);
        return;
    }
    app_push_undo(app, "chains");
    ChainOffVec *rules = &app->chain_off_rules;
    if (!on) {
        ChainOffRule rule = {app->char_id, app_inspector_rule_comment(app->char_id, "chains off")};
        VEC_PUSH(rules, rule);
    } else {
        free(rules->v[i].comment);
        memmove(&rules->v[i], &rules->v[i + 1], (rules->n - (size_t)i - 1) * sizeof *rules->v);
        rules->n--;
    }
    app->chain_dirty = true;
    app->dirty_src_c = true;
    sync_chains_to_ui(app);
    app_set_status(app, on ? "Chains: this character's chain tables are used again."
                           : "Chains: off for this character (its chain tables are never used).");
}

/* ---- "from" limits of the selected normal as a target: rows of nml_from_rules[] (src/rules/nml_from_rules.h) ---- */

/* the character's normals (nml_cancels_normals), read once per character */
static const NmlNormalVec *from_normals(App *app)
{
    if (app->from_normals_char != app->char_id) {
        nml_cancels_normals_free(&app->from_normals);
        app->from_normals = nml_cancels_normals(app->repo_root, app->char_id);
        app->from_normals_char = app->char_id;
    }
    return &app->from_normals;
}

static bool normal_runs(const NmlNormal *n, int64_t atck_no)
{
    for (size_t k = 0; k < n->atck_nos.n; k++)
        if (n->atck_nos.v[k] == atck_no) return true;
    return false;
}

/* the normal whose records hold atck_no (the first one), NULL if none */
static const NmlNormal *normal_of_atck(const NmlNormalVec *v, int64_t atck_no)
{
    for (size_t i = 0; i < v->n; i++)
        if (normal_runs(&v->v[i], atck_no)) return &v->v[i];
    return NULL;
}

/* the selected move as a target normal: the normal that runs the selected HIT_DATA's atck_no; NULL if none */
static const NmlNormal *from_target(App *app)
{
    if (!app->char_data || app->no_active_hit_data || !app_current_hit_data(app)) return NULL;
    const NmlNormal *n = normal_of_atck(from_normals(app), app->current_atck_no);
    return n && n->dirs ? n : NULL;
}

static bool from_row_of(const App *app, const NmlFromRule *r, const NmlNormal *tgt)
{
    return r->pl_type == app->char_id && r->tgt == nml_cancels_normal_tgt(tgt) && (r->dirs & tgt->dirs);
}

static void sync_from_to_ui(App *app)
{
    const NmlNormal *tgt = from_target(app);
    if (app->cmb_from_src) TKC(app->tk, app->cmb_from_src, "state", tgt ? "!disabled" : "disabled");
    if (!tgt) {
        tkc_var_set(app->tk, app->var_from_status, "From limits: select a normal");
        return;
    }
    if (app->cmb_from_src) {
        const NmlNormalVec *v = from_normals(app);
        const char **names = util_xmalloc((v->n + 1) * sizeof *names);
        for (size_t i = 0; i < v->n; i++) names[i] = v->v[i].name;
        char *list = tkc_list(names, v->n);
        TKC(app->tk, app->cmb_from_src, "configure", "-values", list);
        free(list);
        free(names);
    }
    StrBuf text;
    StrList seen = {0};
    sb_init(&text);
    sb_printf(&text, "From limits of %s: ", tgt->name);
    for (size_t i = 0; i < app->from_rules.n; i++) {
        const NmlFromRule *r = &app->from_rules.v[i];
        if (!from_row_of(app, r, tgt)) continue;
        const NmlNormal *src = normal_of_atck(&app->from_normals, r->src);
        char hex[16];
        snprintf(hex, sizeof hex, "0x%02" PRIx64, (uint64_t)r->src);
        const char *name = src ? src->name : hex;
        bool dup = false;
        for (size_t k = 0; k < seen.n; k++)
            if (!strcmp(seen.v[k], name)) dup = true;
        if (dup) continue;
        sb_printf(&text, "%s%s", seen.n ? ", " : "only from ", name);
        strlist_push(&seen, name);
    }
    if (!seen.n) sb_puts(&text, "none (any normal may cancel into it)");
    tkc_var_set(app->tk, app->var_from_status, text.s);
    strlist_free(&seen);
    sb_free(&text);
}

/* the normal the source box names, NULL (with a status) if none */
static const NmlNormal *from_source(App *app)
{
    const char *name = tkc_var_get(app->tk, app->var_from_src);
    const NmlNormalVec *v = from_normals(app);
    for (size_t i = 0; i < v->n; i++)
        if (name && !strcmp(v->v[i].name, name)) {
            if (v->v[i].atck_nos.n) return &v->v[i];
            break;
        }
    app_set_status(app, "From limits: pick a source normal first.");
    return NULL;
}

/* Add: the selected normal may be cancelled into from the source (a row for each record the source runs). */
void app_on_from_add(App *app)
{
    if (app->suppress_callbacks) return;
    const NmlNormal *tgt = from_target(app), *src = tgt ? from_source(app) : NULL;
    if (!src) return;
    int64_t t = nml_cancels_normal_tgt(tgt);
    bool pushed = false;
    for (size_t k = 0; k < src->atck_nos.n; k++) {
        bool have = false;
        for (size_t i = 0; i < app->from_rules.n; i++) {
            const NmlFromRule *r = &app->from_rules.v[i];
            if (r->pl_type == app->char_id && r->tgt == t && r->dirs == tgt->dirs && r->src == src->atck_nos.v[k])
                have = true;
        }
        if (have) continue;
        if (!pushed) app_push_undo(app, "add cancel source");
        pushed = true;
        char label[96];
        snprintf(label, sizeof label, "%s from %s", tgt->name, src->name);
        NmlFromRule rule = {app->char_id, t, tgt->dirs, src->atck_nos.v[k], app_inspector_rule_comment(app->char_id, label)};
        VEC_PUSH(&app->from_rules, rule);
    }
    if (pushed) {
        app->from_dirty = true;
        app->dirty_src_c = true;
    }
    sync_from_to_ui(app);
    if (pushed) app_set_status(app, "From limits: source added.");
}

/* Remove: the rows of the selected normal that name the source. */
void app_on_from_remove(App *app)
{
    if (app->suppress_callbacks) return;
    const NmlNormal *tgt = from_target(app), *src = tgt ? from_source(app) : NULL;
    if (!src) return;
    NmlFromVec *rules = &app->from_rules;
    bool pushed = false;
    for (size_t i = 0; i < rules->n;) {
        if (from_row_of(app, &rules->v[i], tgt) && normal_runs(src, rules->v[i].src)) {
            if (!pushed) app_push_undo(app, "remove cancel source");
            pushed = true;
            free(rules->v[i].comment);
            memmove(&rules->v[i], &rules->v[i + 1], (rules->n - i - 1) * sizeof *rules->v);
            rules->n--;
        } else i++;
    }
    if (pushed) {
        app->from_dirty = true;
        app->dirty_src_c = true;
    }
    sync_from_to_ui(app);
    if (pushed) app_set_status(app, "From limits: source removed.");
}

static bool update_physics_readouts(App *app);

void app_apply_normal_whiff_table(App *app)
{
    int64_t values[sizeof app->var_whiff_normal / sizeof app->var_whiff_normal[0]];
    if (app->n_whiff_normal > sizeof values / sizeof values[0]) return;
    for (size_t i = 0; i < app->n_whiff_normal; i++) {
        if (!app_inspector_read_int(app->tk, app->var_whiff_normal[i], &values[i])) return;
        if (values[i] < INT16_MIN || values[i] > INT16_MAX) {
            app_set_status(app, "Normal whiff gauge must fit a signed 16-bit integer.");
            return;
        }
    }
    if (app->atck_gauge_tbl.n == app->n_whiff_normal &&
        (!app->n_whiff_normal || !memcmp(app->atck_gauge_tbl.v, values, app->n_whiff_normal * sizeof values[0]))) return;
    app_push_undo(app, "normal whiff meter");

    IntVec next = {0};
    for (size_t i = 0; i < app->n_whiff_normal; i++) VEC_PUSH(&next, values[i]);
    VEC_FREE(&app->atck_gauge_tbl);
    app->atck_gauge_tbl = next;
    app_recompute_dirty(app);
    app_sync_whiff_special_ui(app);
    if (!update_physics_readouts(app)) return;
    app_set_status(app, "Updated atck_gauge_tbl in memory (Save & Rebuild EXE to apply in game).");
}

void app_apply_special_whiff(App *app)
{
    const ActionEntry *act = app->current_action;
    if (!act || !act->whiff_entries.n) {
        tkc_msg_info(app->tk, ".", "Special Whiff Meter",
                     "No pl_gauge_add(pl_w, N) call was matched directly to this animation.");
        return;
    }
    int64_t amount;
    if (!app_inspector_read_int(app->tk, app->var_whiff_sp_amt, &amount)) return;
    if (amount < INT16_MIN || amount > INT16_MAX) {
        app_set_status(app, "Special whiff gauge must fit a signed 16-bit integer.");
        return;
    }
    bool changed = false;
    for (size_t i = 0; i < act->whiff_entries.n; i++) {
        WhiffGaugeEntry *entry = act->whiff_entries.v[i];
        size_t index = app_inspector_whiff_index(app, entry);
        int64_t current = index < app->edited_whiffs.n ? app->edited_whiffs.v[index].amount : entry->amount;
        if (current != amount) changed = true;
    }
    if (!changed) return;
    app_push_undo(app, "special whiff meter");
    for (size_t i = 0; i < act->whiff_entries.n; i++) {
        WhiffGaugeEntry *entry = act->whiff_entries.v[i];
        size_t index = app_inspector_whiff_index(app, entry);
        if (index < app->edited_whiffs.n) {
            app->edited_whiffs.v[index].entry = entry;
            app->edited_whiffs.v[index].amount = amount;
        } else {
            AppEditedWhiff edit = {util_xstrdup(entry->file_path), entry->line_no, entry, amount};
            VEC_PUSH(&app->edited_whiffs, edit);
        }
    }
    app_recompute_dirty(app);
    if (!update_physics_readouts(app)) return;
    StrBuf status;
    sb_init(&status);
    sb_printf(&status, "Staged special whiff meter = %" PRId64 " for %s (Save & Rebuild EXE to apply).",
              amount, act->whiff_entries.v[0]->func_name);
    app_set_status(app, status.s);
    sb_free(&status);
}

static void set_physics_detail(App *app, const ConstMovePhysics *p, int power, int64_t damage_type)
{
    StrBuf text;
    sb_init(&text);
    int64_t dm_no = damage_type & CONST_DM_NO_MASK;
    if (dm_no == 0 || dm_no == 4)	/* src/pl_dmg.c's dm_tbl: a launch only in the air */
        sb_puts(&text, "Launch (angle, speed, peak, hang, distance): on an airborne opponent only; grounded, a slide\n");
    sb_puts(&text, "Angle: ");
    pyfloat_format_sb(&text, p->launch_angle_deg, "6.2f");
    sb_puts(&text, " deg | Speed: (");
    pyfloat_format_sb(&text, p->launch_vx_dots, "+.2f");
    sb_puts(&text, ", ");
    pyfloat_format_sb(&text, p->launch_vy_dots, "+.2f");
    sb_printf(&text, ") dots/f | dm_pow=%d\nLaunch Peak Height: ", constants_dm_pow_tbl[power]);
    pyfloat_format_sb(&text, p->launch_peak_height_dots, "5.1f");
    sb_puts(&text, " dots | Hang Time: ");
    pyfloat_format_sb(&text, p->launch_air_time_frames, "4.1f");
    sb_puts(&text, "F | Horiz Dist: ");
    pyfloat_format_sb(&text, p->launch_horiz_distance_dots, "5.1f");
    sb_puts(&text, " dots\nOn-Hit Ground Slide: ");
    pyfloat_format_sb(&text, constants_back_spd_tbl[power] / 256.0, "+.2f");
    sb_puts(&text, " dots/f (~");
    pyfloat_format_sb(&text, p->ground_pushback_total_dots, ".1f");
    sb_printf(&text, " dots) | On-Block Pushback: %" PRId64 " dots (Tier %" PRId64 ")",
              p->block_pushback_dots, p->block_pushback_tier);
    tkc_var_set(app->tk, app->var_hd_physics_detail, text.s);
    sb_free(&text);
}

static bool set_summary(App *app, const HitData *hd, const ConstMovePhysics *p, bool has_whiff, int64_t whiff)
{
    int64_t prop;
    if (!app_inspector_read_choice(app->tk, app->var_bounce_prop, 10, &prop)) return false;
    if (prop >= CONSTANTS_N_BOUNCE_PROPS) {
        fputs("error: list index out of range\n", stderr);
        return false;
    }
    const char *bounce = prop > 0 ? constants_bounce_props[prop].desc : "No Bounce";
    const char *guard = constants_guard_type_name(hd->atck_kind & CONST_A_GUARD_MASK);
    char whiff_disp[32] = "N/A";
    if (has_whiff) snprintf(whiff_disp, sizeof whiff_disp, "+%" PRId64, whiff);

    StrBuf text;
    sb_init(&text);
    sb_printf(&text, "Hit 0x%02" PRIX64 ": Dmg %" PRId64 " (Chip %" PRId64 ") | Guard: %s\n"
                     "On Hit: %s | Bounce: %s\n"
                     "On Block: %" PRId64 "F stun, %" PRId64 " dots push | "
                     "Meter (Hit/Whiff/Blk): +%" PRId64 " (def +%" PRId64 ") / %s / +0",
              (uint64_t)app->current_atck_no, p->raw_damage, p->chip_damage, guard ? guard : "Mid",
              p->knockdown_label, bounce, p->blockstun_frames, p->block_pushback_dots,
              p->hit_meter_attacker, p->hit_meter_defender, whiff_disp);
    tkc_var_set(app->tk, app->var_hd_summary, text.s);
    sb_free(&text);
    return true;
}

static bool update_physics_readouts(App *app)
{
    Tkc *tk = app->tk;
    const ActionEntry *act = app->current_action;
    if (app->no_active_hit_data) {
        char *label = act ? app_action_dropdown_label(app, act) : NULL;
        StrBuf text;
        sb_init(&text);
        sb_printf(&text, "No Attack Hitbox on %s (movement / teleport / visual clone).\n"
                         "Move Hit Data is N/A. Select an attacking state or uncheck 'Sync Action <-> Hit Data'"
                         " to inspect a HIT_DATA entry.", label ? label : "this state");
        tkc_var_set(tk, app->var_hd_summary, text.s);
        sb_free(&text);
        free(label);
        return true;
    }
    const HitData *hd = app_current_hit_data(app);
    if (!hd) {
        tkc_var_set(tk, app->var_hd_summary, "No HIT_DATA selected.");
        return true;
    }

    bool has_whiff = false;
    int64_t whiff = 0, row = app->current_atck_no;
    if (row < 0x12 && constants_standard_atck_name(row)) {
        size_t level = (size_t)(row % 3);
        if (level >= app->atck_gauge_tbl.n) {
            fputs("error: list index out of range\n", stderr);
            return false;
        }
        has_whiff = true;
        whiff = app->atck_gauge_tbl.v[level];
    } else if (act && act->whiff_entries.n) {
        const WhiffGaugeEntry *entry = act->whiff_entries.v[0];
        size_t index = app_inspector_whiff_index(app, entry);
        has_whiff = true;
        whiff = index < app->edited_whiffs.n ? app->edited_whiffs.v[index].amount : entry->amount;
    }

    ConstMovePhysics p;
    constants_compute_move_physics(hd->damage, hd->damage_type, hd->atck_kind, hd->damage_kind, hd->vector, hd->power,
                                    hd->guard_time, hd->shc, hd->hit_flag, has_whiff, whiff, &p);
    StrBuf text;
    sb_init(&text);
    sb_printf(&text, "Chip: %s", p.chip_reason);
    tkc_var_set(tk, app->var_hd_chip_info, text.s);
    sb_free(&text);
    char effective[64];
    snprintf(effective, sizeof effective, "Effective: %" PRId64 "F (%s)",
             p.blockstun_frames, p.blockstun_is_default ? "default" : "custom");
    tkc_var_set(tk, app->var_hd_guard_time_eff, effective);
    tkc_var_set(tk, app->var_hd_meter_info, p.hit_meter_note);
    set_physics_detail(app, &p, (int)(hd->power & 15), hd->damage_type);
    bool ok = set_summary(app, hd, &p, has_whiff, whiff);
    constants_move_physics_free(&p);
    return ok;
}

void app_update_physics_readouts(App *app)
{
    update_physics_readouts(app);
}

void app_cancel_free(App *app)
{
    free(app->cancel_separate_move_key);
    app->cancel_separate_move_key = NULL;
}
