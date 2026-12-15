/* app_pds: Move Editor controls and sync for src/pl_pds.c (pds_rules, pds_move_opts, pds_exempt_installs). */
#include "app.h"
#include "constants.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

/* app_hit_data.c helpers */
bool app_inspector_read_int(Tkc *tk, const char *var, int64_t *out);
bool app_inspector_read_bool(Tkc *tk, const char *var, bool *out);
char *app_inspector_rule_comment(int64_t char_id, const char *label);

static bool active_row(App *app, int64_t *out_atck)
{
    if (!app || !app->char_data || app->no_active_hit_data || !app_current_hit_data(app)) return false;
    if (app->current_atck_no < 0 || app->current_atck_no > 0xff) return false;
    if (out_atck) *out_atck = app->current_atck_no;
    return true;
}

static ptrdiff_t find_exempt(const App *app, int64_t char_id, int64_t atck_no)
{
    for (size_t i = 0; i < app->pds_data.exempt.n; i++) {
        const PdsExemptRule *r = &app->pds_data.exempt.v[i];
        if (r->pl_type == char_id && r->atck_no == atck_no) return (ptrdiff_t)i;
    }
    return -1;
}

static ptrdiff_t find_opt(const App *app, int64_t char_id, int64_t atck_no)
{
    for (size_t i = 0; i < app->pds_data.opts.n; i++) {
        const PdsOptRule *r = &app->pds_data.opts.v[i];
        if (r->pl_type == char_id && r->atck_no == atck_no) return (ptrdiff_t)i;
    }
    return -1;
}

static ptrdiff_t find_install(const App *app, int64_t inst_id)
{
    for (size_t i = 0; i < app->pds_data.installs.n; i++)
        if (app->pds_data.installs.v[i].id == inst_id) return (ptrdiff_t)i;
    return -1;
}

static void push_unique_row(McIntVec *rows, int64_t atck_no)
{
    if (atck_no < 0 || atck_no > 0xff) return;
    for (size_t i = 0; i < rows->n; i++)
        if (rows->v[i] == atck_no) return;
    VEC_PUSH(rows, atck_no);
}

static McIntVec move_atck_rows(App *app)
{
    McIntVec rows = {0};
    int64_t cur = -1;
    if (app && app->current_move) {
        const McMove *mv = app->current_move;
        for (size_t i = 0; i < mv->hits.n; i++)
            push_unique_row(&rows, mv->hits.v[i]->atck_no);
    }
    if (active_row(app, &cur)) push_unique_row(&rows, cur);
    return rows;
}

static char *pds_row_comment(App *app, int64_t atck_no)
{
    const char *label = NULL;
    char hex[24];
    if (app->char_data && atck_no >= 0 && (size_t)atck_no < app->char_data->hit_data.n) {
        const char *cmt = app->char_data->hit_data.v[atck_no].comment;
        if (cmt && *cmt) label = cmt;
    }
    if ((!label || !*label) && app->current_move && app->current_move->name && *app->current_move->name)
        label = app->current_move->name;
    if (!label || !*label) {
        snprintf(hex, sizeof hex, "atck 0x%02" PRIx64, (uint64_t)(atck_no & 0xff));
        label = hex;
    }
    return app_inspector_rule_comment(app->char_id, label);
}

static void set_opt_row(App *app, int64_t atck_no, int64_t group, int64_t free_uses)
{
    ptrdiff_t idx = find_opt(app, app->char_id, atck_no);
    if (group == 0 && free_uses == 0) {
        if (idx >= 0) {
            PdsOptVec *v = &app->pds_data.opts;
            free(v->v[idx].comment);
            memmove(&v->v[idx], &v->v[idx + 1], (v->n - (size_t)idx - 1) * sizeof *v->v);
            v->n--;
        }
        return;
    }
    if (idx >= 0) {
        app->pds_data.opts.v[idx].group = group;
        app->pds_data.opts.v[idx].free_uses = free_uses;
    } else {
        PdsOptRule r = {app->char_id, atck_no, group, free_uses, pds_row_comment(app, atck_no)};
        VEC_PUSH(&app->pds_data.opts, r);
    }
}

static bool group_in_use(const App *app, int64_t grp, const McIntVec *extra_used)
{
    for (size_t i = 0; i < app->pds_data.opts.n; i++) {
        const PdsOptRule *r = &app->pds_data.opts.v[i];
        if (r->pl_type == app->char_id && r->group == grp) return true;
    }
    for (size_t i = 0; extra_used && i < extra_used->n; i++)
        if (extra_used->v[i] == grp) return true;
    return false;
}

static int64_t alloc_free_group(const App *app, const McIntVec *extra_used)
{
    for (int64_t g = 1; g <= 255; g++)
        if (!group_in_use(app, g, extra_used)) return g;
    return 1;
}

static void set_widget_state(App *app, const char *w, bool enabled)
{
    if (w) TKC(app->tk, w, "state", enabled ? "!disabled" : "disabled");
}

void app_sync_pds_to_ui(App *app)
{
    if (!app || !app->tk) return;
    int64_t atck_no = -1;
    bool has_row = active_row(app, &atck_no);
    ptrdiff_t ex_idx = has_row ? find_exempt(app, app->char_id, atck_no) : -1;
    ptrdiff_t opt_idx = has_row ? find_opt(app, app->char_id, atck_no) : -1;
    int64_t group = opt_idx >= 0 ? app->pds_data.opts.v[opt_idx].group : 0;
    int64_t free_uses = opt_idx >= 0 ? app->pds_data.opts.v[opt_idx].free_uses : 0;

    McIntVec rows = move_atck_rows(app);
    bool can_multi = rows.n >= 2;
    VEC_FREE(&rows);

    const PdsInstallDef *idef = c_data_pds_install_for_char(app->char_id);
    ptrdiff_t inst_idx = idef ? find_install(app, idef->id) : -1;

    bool prev = app->suppress_callbacks;
    app->suppress_callbacks = true;
    set_widget_state(app, app->chk_pds_exempt, has_row);
    set_widget_state(app, app->spn_pds_group, has_row);
    set_widget_state(app, app->spn_pds_free_uses, has_row);
    set_widget_state(app, app->btn_pds_share, can_multi);
    set_widget_state(app, app->btn_pds_split, can_multi);
    set_widget_state(app, app->chk_pds_install, idef != NULL);
    if (app->chk_pds_install) {
        StrBuf lbl;
        sb_init(&lbl);
        if (idef) sb_printf(&lbl, "Exempt Install: %s", idef->label);
        else sb_puts(&lbl, "Exempt Install: (none for this character)");
        TKC(app->tk, app->chk_pds_install, "configure", "-text", lbl.s);
        sb_free(&lbl);
    }

    tkc_var_set_int(app->tk, app->var_pds_exempt, has_row && ex_idx >= 0 ? 1 : 0);
    tkc_var_set_int(app->tk, app->var_pds_group, has_row ? group : 0);
    tkc_var_set_int(app->tk, app->var_pds_free_uses, has_row ? free_uses : 0);
    tkc_var_set_int(app->tk, app->var_pds_install, (idef && inst_idx >= 0) ? 1 : 0);
    app->suppress_callbacks = prev;

    StrBuf st;
    sb_init(&st);
    if (!has_row) {
        sb_puts(&st, "PDS: Select an attack hit row.");
    } else if (app_current_hit_data(app)->atck_kind & CONST_A_HYPER) {
        sb_puts(&st, "PDS: Exempt (hyper)");
    } else if (ex_idx >= 0) {
        sb_puts(&st, "PDS: Exempt (whitelisted in pds_rules)");
    } else {
        bool is_special = app->current_move && app->current_move->sp_types.n > 0;
        sb_puts(&st, "PDS: Active | Group: ");
        if (group > 0) sb_printf(&st, "#%" PRId64, group);
        else sb_puts(&st, is_special ? "default (shared special)" : "default (per row)");
        if (free_uses > 0) sb_printf(&st, " | Free uses: %" PRId64, free_uses);
        else sb_puts(&st, " | Free uses: default (3)");
    }
    if (idef) sb_printf(&st, " | Install: %s", inst_idx >= 0 ? "Exempt" : "Normal");
    tkc_var_set(app->tk, app->var_pds_status, st.s);
    sb_free(&st);
}

void app_on_pds_exempt_changed(App *app)
{
    int64_t atck_no = -1;
    bool want = false;
    if (!app || app->suppress_callbacks || !active_row(app, &atck_no)) return;
    if (!app_inspector_read_bool(app->tk, app->var_pds_exempt, &want)) return;

    ptrdiff_t idx = find_exempt(app, app->char_id, atck_no);
    if ((want && idx >= 0) || (!want && idx < 0)) return;

    app_push_undo(app, want ? "exempt move from PDS" : "enable PDS on move");
    if (want) {
        PdsExemptRule r = {app->char_id, atck_no, pds_row_comment(app, atck_no)};
        VEC_PUSH(&app->pds_data.exempt, r);
    } else {
        PdsExemptVec *v = &app->pds_data.exempt;
        free(v->v[idx].comment);
        memmove(&v->v[idx], &v->v[idx + 1], (v->n - (size_t)idx - 1) * sizeof *v->v);
        v->n--;
    }
    app_recompute_dirty(app);
    app_sync_pds_to_ui(app);
    app_refresh_statusbar(app);
    app_set_status(app, want ? "PDS: move added to pds_rules whitelist." : "PDS: move removed from whitelist.");
}

void app_on_pds_opt_changed(App *app)
{
    int64_t atck_no = -1, group = 0, free_uses = 0;
    if (!app || app->suppress_callbacks || !active_row(app, &atck_no)) return;
    if (!app_inspector_read_int(app->tk, app->var_pds_group, &group) ||
        !app_inspector_read_int(app->tk, app->var_pds_free_uses, &free_uses))
        return;
    if (group < 0 || group > 255 || free_uses < 0 || free_uses > 255) {
        app_set_status(app, "PDS Group and Free Uses must be 0 to 255.");
        app_sync_pds_to_ui(app);
        return;
    }

    ptrdiff_t idx = find_opt(app, app->char_id, atck_no);
    int64_t cur_g = idx >= 0 ? app->pds_data.opts.v[idx].group : 0;
    int64_t cur_u = idx >= 0 ? app->pds_data.opts.v[idx].free_uses : 0;
    if (group == cur_g && free_uses == cur_u) return;

    app_push_undo(app, "PDS group / free uses");
    set_opt_row(app, atck_no, group, free_uses);
    app_recompute_dirty(app);
    app_sync_pds_to_ui(app);
    app_refresh_statusbar(app);
    app_set_status(app, "PDS: updated group / free uses override.");
}

void app_on_pds_share_move(App *app)
{
    if (!app || app->suppress_callbacks || !app->char_data) return;
    McIntVec rows = move_atck_rows(app);
    if (rows.n < 2) {
        VEC_FREE(&rows);
        return;
    }
    int64_t grp = 0;
    bool all_same = true;
    for (size_t i = 0; i < rows.n; i++) {
        ptrdiff_t idx = find_opt(app, app->char_id, rows.v[i]);
        int64_t g = idx >= 0 ? app->pds_data.opts.v[idx].group : 0;
        if (!grp && g > 0) grp = g;
    }
    if (!grp) grp = alloc_free_group(app, NULL);
    for (size_t i = 0; i < rows.n; i++) {
        ptrdiff_t idx = find_opt(app, app->char_id, rows.v[i]);
        int64_t g = idx >= 0 ? app->pds_data.opts.v[idx].group : 0;
        if (g != grp) all_same = false;
    }
    if (all_same) {
        VEC_FREE(&rows);
        return;
    }

    app_push_undo(app, "share PDS move group");
    for (size_t i = 0; i < rows.n; i++) {
        ptrdiff_t idx = find_opt(app, app->char_id, rows.v[i]);
        int64_t fu = idx >= 0 ? app->pds_data.opts.v[idx].free_uses : 0;
        set_opt_row(app, rows.v[i], grp, fu);
    }
    VEC_FREE(&rows);
    app_recompute_dirty(app);
    app_sync_pds_to_ui(app);
    app_refresh_statusbar(app);
    app_set_status(app, "PDS: versions now share one group.");
}

void app_on_pds_split_move(App *app)
{
    if (!app || app->suppress_callbacks || !app->char_data) return;
    McIntVec rows = move_atck_rows(app);
    if (rows.n < 2) {
        VEC_FREE(&rows);
        return;
    }

    bool already_split = true;
    McIntVec seen = {0};
    for (size_t i = 0; i < rows.n; i++) {
        ptrdiff_t idx = find_opt(app, app->char_id, rows.v[i]);
        int64_t g = idx >= 0 ? app->pds_data.opts.v[idx].group : 0;
        if (g <= 0) {
            already_split = false;
            break;
        }
        for (size_t k = 0; k < seen.n; k++) {
            if (seen.v[k] == g) {
                already_split = false;
                break;
            }
        }
        if (!already_split) break;
        VEC_PUSH(&seen, g);
    }
    VEC_FREE(&seen);
    if (already_split) {
        VEC_FREE(&rows);
        return;
    }

    app_push_undo(app, "split PDS move versions");
    McIntVec assigned = {0};
    for (size_t i = 0; i < rows.n; i++) {
        ptrdiff_t idx = find_opt(app, app->char_id, rows.v[i]);
        int64_t cur_g = idx >= 0 ? app->pds_data.opts.v[idx].group : 0;
        int64_t fu = idx >= 0 ? app->pds_data.opts.v[idx].free_uses : 0;
        bool taken = cur_g <= 0;
        for (size_t k = 0; !taken && k < assigned.n; k++)
            if (assigned.v[k] == cur_g) taken = true;
        int64_t next_g = taken ? alloc_free_group(app, &assigned) : cur_g;
        VEC_PUSH(&assigned, next_g);
        set_opt_row(app, rows.v[i], next_g, fu);
    }
    VEC_FREE(&assigned);
    VEC_FREE(&rows);
    app_recompute_dirty(app);
    app_sync_pds_to_ui(app);
    app_refresh_statusbar(app);
    app_set_status(app, "PDS: split versions into distinct groups.");
}

void app_on_pds_install_changed(App *app)
{
    bool want = false;
    if (!app || app->suppress_callbacks || !app->char_data) return;
    const PdsInstallDef *idef = c_data_pds_install_for_char(app->char_id);
    if (!idef) return;
    if (!app_inspector_read_bool(app->tk, app->var_pds_install, &want)) return;

    ptrdiff_t idx = find_install(app, idef->id);
    if ((want && idx >= 0) || (!want && idx < 0)) return;

    app_push_undo(app, want ? "exempt install from PDS" : "remove install PDS exemption");
    if (want) {
        char *cmt = app_inspector_rule_comment(app->char_id, idef->label);
        PdsInstallRule r = {idef->id, cmt};
        VEC_PUSH(&app->pds_data.installs, r);
    } else {
        PdsInstallVec *v = &app->pds_data.installs;
        free(v->v[idx].comment);
        memmove(&v->v[idx], &v->v[idx + 1], (v->n - (size_t)idx - 1) * sizeof *v->v);
        v->n--;
    }
    app_recompute_dirty(app);
    app_sync_pds_to_ui(app);
    app_refresh_statusbar(app);
    app_set_status(app, want ? "PDS: install added to exempt list." : "PDS: install removed from exempt list.");
}
