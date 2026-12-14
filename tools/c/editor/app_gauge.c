/* app_gauge: the Tables workspace (its internal name stays "gauge": the remembered state stores the workspace by its
 * page). At the top the on-whiff meter of the normals (tools/move_editor/app.py:1931-1948): its "Apply Normals" button
 * runs app_apply_normal_whiff_table, which app_cancel.c holds (app.py:4377-4384). Under it the "Attack rows" box: every
 * attack row (hit data) of the loaded character in one sortable MovelistTable, one row per row of
 * CharSourceData.hit_data in row order: the row's number and name (the name the Attack choice shows), the hit form's
 * fields in the form's order with the form's labels (the choices read-only, as the form shows them), and "Used by", the
 * first user of the row with "(+N)" when there are more. app_refresh_attack_table fills it.
 *
 * The users of a row (app_attack_row_users) are one list: every entry of the move tree with a hit row of it, in tree
 * order (a catalog move's entry once per version with a hit of the row, each going to the same row), then the catalog
 * moves and versions with a hit of it that the tree does not list. The Used by column, Go to Move and
 * app_select_atck_no (app_nav.c) take its first element; the "Used by (N)" menu buttons beside Go to Move and in the
 * hit form (app_inspector.c) list them all, the menu filled as it is posted, and an entry goes to its user as Go to
 * Move does. The Go to Move button, Ctrl+Enter and the Edit menu run app_cmd_attack_goto (app_cannot.c), which says
 * why and offers the way (the Tables workspace, the first row) when no row of the table can be followed.
 *
 * The table takes several selected rows (Ctrl+click, Shift+click, Ctrl+A); its selected row, for Go to Move, Used by
 * and the cell editor, is the one clicked last. The batch commands of app_tables_batch.c (Scale Column..., Copy and
 * Paste Row Values; their buttons and the right-click menu are built here through app_build_attack_batch_*) read the
 * columns through app_attack_column and app_attack_value, and write through app_attack_rows_write: every value checked
 * against the form's range first, all or nothing, one undo step, then the table, the form and the Changes list follow.
 *
 * Where it differs from app.py, and why: the button's command is a C callback; app.py has no attack rows table. */
#include "app.h"

#include <inttypes.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "field_bits.h"
#include "key_actions.h"
#include "tooltip.h"

/* The columns of the attack rows, in the hit form's order (app_inspector.c). */
enum {
    AC_ROW, AC_NAME, AC_DAMAGE, AC_GUARD, AC_STRENGTH, AC_ELEMENT, AC_HIT_STOP, AC_GUARD_TIME, AC_SANDBAG, AC_SLEEP,
    AC_CATCH_NG, AC_PIYO, AC_HIT_CNT, AC_JUG, AC_ABYSS_JUG, AC_DM_NO, AC_POWER, AC_VECTOR, AC_BOUNCE, AC_SHC, AC_MARK,
    AC_SE, AC_SCORE, AC_RANGE, AC_CPU_ANS, AC_RBOX1, AC_RBOX2, AC_UNK13, AC_UNK15, AC_UNK1A0, AC_UNK1A1, AC_USED_BY,
    AC_COUNT
};

typedef struct {
    MlColumn column;
    size_t var;  /* offsetof(App, var_hd_...): the form's variable of a number column; 0 for the others */
    int lo, hi;  /* the form's range of a number column */
} AttackColumn;

#define NUM(i, id, label, width, field, lo, hi) [i] = {{id, label, width, false, true}, offsetof(App, field), lo, hi}
#define TEXT(i, id, label, width, stretch) [i] = {{id, label, width, stretch, false}, 0, 0, 0}
static const AttackColumn ATTACK_COLUMNS[AC_COUNT] = {
    TEXT(AC_ROW, "row", "Row", 60, false),
    TEXT(AC_NAME, "name", "Name", 200, true),
    NUM(AC_DAMAGE, "damage", "Damage on Hit", 90, var_hd_damage, 0, 255),
    TEXT(AC_GUARD, "guard", "Guard", 150, false),
    TEXT(AC_STRENGTH, "strength", "Strength", 120, false),
    TEXT(AC_ELEMENT, "element", "Element", 100, false),
    NUM(AC_HIT_STOP, "hit_stop", "Hitstop", 60, var_hd_hit_stop, 0, 255),
    NUM(AC_GUARD_TIME, "guard_time", "Blockstun (0=default)", 130, var_hd_guard_time, 0, 255),
    NUM(AC_SANDBAG, "sandbag_time", "Air Tech Lockout", 110, var_hd_sandbag_time, 0, 255),
    NUM(AC_SLEEP, "sleep_time", "Down Time", 80, var_hd_sleep_time, 0, 255),
    NUM(AC_CATCH_NG, "catch_ng", "Throw Invuln", 90, var_hd_catch_ng, 0, 63),
    NUM(AC_PIYO, "piyo", "Dizzy/Stun", 80, var_hd_piyo, 0, 255),
    NUM(AC_HIT_CNT, "hit_cnt", "Hit Count", 70, var_hd_hit_cnt, 0, 255),
    NUM(AC_JUG, "jug", "Armor Damage", 95, var_hd_jug, 0, 255),
    NUM(AC_ABYSS_JUG, "abyss_jug", "Abyss Armor Dmg", 110, var_hd_abyss_jug, 0, 255),
    TEXT(AC_DM_NO, "dm_no", "Reaction Type", 200, false),
    NUM(AC_POWER, "power", "Knockback Power (0..15)", 150, var_hd_power, 0, 15),
    NUM(AC_VECTOR, "vector", "Launch Angle (0..31)", 130, var_hd_vector, -128, 127),
    TEXT(AC_BOUNCE, "bounce", "Bounce Property", 200, false),
    NUM(AC_SHC, "shc", "On Hit Base (0..63)", 120, var_hd_shc, 0, 63),
    NUM(AC_MARK, "mark", "Hit Spark", 70, var_hd_mark, 0, 255),
    NUM(AC_SE, "se", "Hit Sound", 70, var_hd_se, 0, 255),
    NUM(AC_SCORE, "score", "Score", 60, var_hd_score, 0, 255),
    NUM(AC_RANGE, "range", "Range Byte", 75, var_hd_range, 0, 255),
    NUM(AC_CPU_ANS, "cpu_ans", "AI Answer", 70, var_hd_cpu_ans, 0, 255),
    NUM(AC_RBOX1, "rbox1", "AI Range Box 1", 100, var_hd_rbox1, 0, 255),
    NUM(AC_RBOX2, "rbox2", "AI Range Box 2", 100, var_hd_rbox2, 0, 255),
    NUM(AC_UNK13, "unk13", "Special Flag (unk_13)", 130, var_hd_unk13, 0, 255),
    NUM(AC_UNK15, "unk15", "Hyper/Move ID (unk_15)", 140, var_hd_unk15, 0, 255),
    NUM(AC_UNK1A0, "unk1a0", "Extra Hit Stun (unk_1a[0])", 150, var_hd_unk1a0, 0, 255),
    NUM(AC_UNK1A1, "unk1a1", "Ex Flags (unk_1a[1])", 120, var_hd_unk1a1, 0, 255),
    TEXT(AC_USED_BY, "used_by", "Used by", 200, false),
};
#undef NUM
#undef TEXT

static void tip(App *app, const char *widget, const char *key)
{
    const char *text = tooltip_field(key);
    if (text) tooltip_attach(app->tips, widget, text);
}

static void on_apply_normals(void *ctx)
{
    app_apply_normal_whiff_table(ctx);
}

/* ---- the attack rows ---- */

static const char *nz(const char *s)
{
    return s ? s : "";
}

/* The number the form shows for a number column (app_sync_hit_data_to_ui). */
static int64_t number_of(const HitData *hd, int c)
{
    switch (c) {
    case AC_DAMAGE: return hd->damage;
    case AC_HIT_STOP: return hd->hit_stop;
    case AC_GUARD_TIME: return hd->guard_time;
    case AC_SANDBAG: return hd->sandbag_time;
    case AC_SLEEP: return hd->sleep_time;
    case AC_CATCH_NG: return hd->catch_ng_time & 0x3F;
    case AC_PIYO: return hd->piyo;
    case AC_HIT_CNT: return hd->hit_cnt;
    case AC_JUG: return hd->jug;
    case AC_ABYSS_JUG: return hd->abyss_jug;
    case AC_POWER: return hd->power & 15;
    case AC_VECTOR: return hd->vector;
    case AC_SHC: return hd->shc & 63;
    case AC_MARK: return hd->hit_mark;
    case AC_SE: return hd->hit_se;
    case AC_SCORE: return hd->score;
    case AC_RANGE: return hd->atck_range;
    case AC_CPU_ANS: return hd->cpu_answer_no;
    case AC_RBOX1: return hd->range_box;
    case AC_RBOX2: return hd->range_box2;
    case AC_UNK13: return hd->unk_13;
    case AC_UNK15: return hd->unk_15;
    case AC_UNK1A0: return hd->unk_1a_0;
    case AC_UNK1A1: return hd->unk_1a_1;
    default: return 0;
    }
}

/* The bounce rule label the form's Bounce Property shows for the row (sync_bounce_to_ui). */
static char *bounce_label(const App *app, int64_t row)
{
    int64_t prop = 0;
    for (size_t i = 0; i < app->bounce_rules.n; i++) {
        const BounceRule *r = &app->bounce_rules.v[i];
        if (r->pl_type == app->char_id && r->atck_no == row) {
            prop = r->prop;
            break;
        }
    }
    const ConstIdNameDesc *name = &constants_bounce_props[prop >= 0 && prop < CONSTANTS_N_BOUNCE_PROPS ? prop : 0];
    StrBuf label;
    sb_init(&label);
    sb_printf(&label, "%" PRId64 ": %s (%s)", prop, name->name, name->desc);
    return sb_take(&label);
}

/* What the cell of column c shows for row (malloc'ed); used_by is the "Used by" text. */
static char *cell_text(const App *app, const HitData *hd, size_t row, int c, const char *used_by)
{
    StrBuf sb;
    sb_init(&sb);
    switch (c) {
    case AC_ROW:
        sb_printf(&sb, "0x%02zX", row);
        break;
    case AC_NAME: {
        const char *name = app->char_catalog ? move_catalog_catalog_hit_label(app->char_catalog, (int64_t)row) : "";
        if (!*nz(name)) name = hd->comment;
        if (!*nz(name)) name = c_data_intstr_get(&app->char_data->atck_names, (int64_t)row);
        sb_puts(&sb, nz(name));
        break;
    }
    case AC_GUARD: {
        char *label = field_bits_choice_label(constants_guard_types, CONSTANTS_N_GUARD_TYPES,
                                              hd->atck_kind & CONST_A_GUARD_MASK, 0);
        sb_puts(&sb, label);
        free(label);
        break;
    }
    case AC_STRENGTH: {
        char *label = field_bits_choice_label(constants_strength_levels, CONSTANTS_N_STRENGTH_LEVELS,
                                              hd->damage_kind & CONST_K_LV_MASK, 2);
        sb_puts(&sb, label);
        free(label);
        break;
    }
    case AC_ELEMENT: {
        const char *element = constants_element_name(hd->damage_kind & CONST_K_ELEM_MASK);
        sb_puts(&sb, element ? element : constants_elements[0].name);
        break;
    }
    case AC_DM_NO: {
        int64_t dm_no = hd->damage_type & CONST_DM_NO_MASK;
        const ConstIdNameDesc *dm = constants_dm_type(dm_no);
        if (dm) sb_puts(&sb, dm->name);
        else sb_printf(&sb, "%" PRId64 ": Unknown", dm_no);
        break;
    }
    case AC_BOUNCE: {
        char *label = bounce_label(app, (int64_t)row);
        sb_puts(&sb, label);
        free(label);
        break;
    }
    case AC_USED_BY:
        sb_puts(&sb, nz(used_by));
        break;
    default:
        sb_printf(&sb, "%" PRId64, number_of(hd, c));
        break;
    }
    return sb_take(&sb);
}

/* ---- the users of an attack row ---- */

/* The catalog move of a tree entry and the version it is (an editor move's vkey), NULL when the entry is neither an
 * editor move nor a catalog move (*vkey NULL: every version). */
static const McMove *entry_move(const App *app, const SgEntry *e, const char **vkey)
{
    SmapVal v;
    *vkey = NULL;
    if (!e->key) return NULL;
    if (smap_get(&app->em_by_key, e->key, &v)) {
        const EdMove *em = v.p;
        if (em->vkey && *em->vkey) *vkey = em->vkey;
        return em->catalog_key && *em->catalog_key && app->char_catalog
                   ? move_catalog_catalog_move_by_key(app->char_catalog, em->catalog_key)
                   : NULL;
    }
    if (smap_get(&app->cat_by_key, e->key, &v)) return v.p;
    return NULL;
}

/* A user of the list covers the catalog move mv in version ver (NULL: in any version). */
static bool covered(const AppRowUsers *u, const McMove *mv, const char *ver)
{
    for (size_t i = 0; i < u->n; i++)
        if (u->v[i].entry && u->v[i].mv == mv && (!u->v[i].vkey || !ver || !strcmp(u->v[i].vkey, ver))) return true;
    return false;
}

/* The users of the rows 0..n-1, one list per row: first every entry of the move tree with a "hit" item of the row, in
 * tree order (once per entry, its first such item); then each catalog move and version with a hit of the row that no
 * such entry is, in catalog order, without a place to go. The one walk behind app_attack_row_users and the table. */
static AppRowUsers *users_of_rows(const App *app, size_t n)
{
    AppRowUsers *all = util_xcalloc(n ? n : 1, sizeof *all);
    const SgTree *tree = app->move_tree ? move_tree_view_tree(app->move_tree) : NULL;
    for (size_t f = 0; tree && f < tree->folders.n; f++) {
        const SgFolder *folder = tree->folders.v[f];
        for (size_t e = 0; e < folder->entries.n; e++) {
            const SgEntry *entry = folder->entries.v[e];
            for (size_t i = 0; i < entry->items.n; i++) {
                const SgItem *item = entry->items.v[i];
                if (strcmp(item->kind, "hit") || item->ref[0] < 0 || (uint64_t)item->ref[0] >= n) continue;
                AppRowUsers *u = &all[item->ref[0]];
                if (u->n && u->v[u->n - 1].entry == entry) continue; /* the entry is listed already */
                const char *vkey = NULL;
                const McMove *mv = entry_move(app, entry, &vkey);
                /* a catalog move's entry holds all its versions: one user per version with a hit of the row, in the
                 * move's order, each going to this same row */
                size_t versions = 0;
                for (size_t k = 0; mv && !vkey && k < mv->versions.n; k++) {
                    const char *ver = mv->versions.v[k].key;
                    bool has = false;
                    for (size_t h = 0; h < mv->hits.n && !has; h++)
                        has = mv->hits.v[h]->atck_no == item->ref[0] &&
                              move_catalog_strset_has(&mv->hits.v[h]->versions, ver);
                    if (!has) continue;
                    StrBuf label;
                    sb_init(&label);
                    sb_printf(&label, "%s (%s)", nz(entry->name), ver);
                    AppRowUser user = {entry, item, mv, ver, sb_take(&label)};
                    VEC_PUSH(u, user);
                    versions++;
                }
                if (versions) continue;
                AppRowUser user = {entry, item, mv, vkey, util_xstrdup(nz(entry->name))};
                VEC_PUSH(u, user);
            }
        }
    }
    const McCatalog *cat = app->char_catalog;
    for (size_t m = 0; cat && m < cat->moves.n; m++) {
        const McMove *mv = cat->moves.v[m];
        for (size_t h = 0; h < mv->hits.n; h++) {
            const McHit *hit = mv->hits.v[h];
            if (hit->atck_no < 0 || (uint64_t)hit->atck_no >= n) continue;
            AppRowUsers *u = &all[hit->atck_no];
            /* its versions in the move's order; a hit with none of them is the move's */
            size_t listed = 0;
            for (size_t k = 0; k <= mv->versions.n; k++) {
                const char *ver = k < mv->versions.n ? mv->versions.v[k].key : NULL;
                if (k < mv->versions.n ? !move_catalog_strset_has(&hit->versions, ver) : listed)
                    continue;
                listed++;
                if (covered(u, mv, ver)) continue;
                bool again = false; /* another hit of the move with the same row and version */
                for (size_t i = 0; i < u->n && !again; i++)
                    again = !u->v[i].entry && u->v[i].mv == mv && (!ver || (u->v[i].vkey && !strcmp(u->v[i].vkey, ver)));
                if (again) continue;
                StrBuf label;
                sb_init(&label);
                sb_puts(&label, nz(mv->name));
                if (ver) sb_printf(&label, " (%s)", ver);
                sb_puts(&label, ", not in the move tree");
                AppRowUser user = {NULL, NULL, mv, ver, sb_take(&label)};
                VEC_PUSH(u, user);
            }
        }
    }
    return all;
}

static void users_free_rows(AppRowUsers *all, size_t n)
{
    for (size_t r = 0; r < n; r++) app_attack_row_users_free(&all[r]);
    free(all);
}

AppRowUsers app_attack_row_users(const App *app, int64_t atck_no)
{
    AppRowUsers out = {0};
    size_t n = app->char_data ? app->char_data->hit_data.n : 0;
    if (atck_no < 0 || (uint64_t)atck_no >= n) return out;
    AppRowUsers *all = users_of_rows(app, n);
    out = all[atck_no];
    all[atck_no] = (AppRowUsers){0};
    users_free_rows(all, n);
    return out;
}

void app_attack_row_users_free(AppRowUsers *u)
{
    for (size_t i = 0; i < u->n; i++) free(u->v[i].label);
    VEC_FREE(u);
}

/* "Hadouken (LP)", "Hadouken (LP) (+2)" with more users, "" with none; malloc'ed. */
static char *used_by_text(const AppRowUsers *u)
{
    StrBuf sb;
    sb_init(&sb);
    if (u->n) sb_puts(&sb, u->v[0].label);
    if (u->n > 1) sb_printf(&sb, " (+%zu)", u->n - 1);
    return sb_take(&sb);
}

void app_refresh_attack_table(App *app)
{
    if (!app->attack_table) return;
    if (movelist_table_editing(app->attack_table, NULL, NULL)) return; /* the edit's end refreshes */
    size_t n = app->char_data ? app->char_data->hit_data.n : 0;
    AppRowUsers *users = users_of_rows(app, n);
    MlRow *rows = util_xcalloc(n ? n : 1, sizeof *rows);
    StrList owned = {0}; /* every string the rows point at */
    const HitDataVec *saved = app_saved_hit_data(app);
    for (size_t r = 0; r < n; r++) {
        const HitData *hd = &app->char_data->hit_data.v[r];
        const HitData *was = saved && r < saved->n ? &saved->v[r] : NULL;
        MlRow *row = &rows[r];
        if (saved && (!was || memcmp(was->v, hd->v, sizeof hd->v) || strcmp(nz(was->comment), nz(hd->comment))))
            row->tag = "changed";
        for (int c = 0; was && row->tag && c < AC_COUNT; c++) {
            if (c == AC_NAME) row->marked[c] = strcmp(nz(was->comment), nz(hd->comment)) != 0;
            else if (ATTACK_COLUMNS[c].var) row->marked[c] = number_of(was, c) != number_of(hd, c);
            else if (c == AC_GUARD || c == AC_STRENGTH || c == AC_ELEMENT || c == AC_DM_NO) {
                char *a = cell_text(app, was, r, c, NULL), *b = cell_text(app, hd, r, c, NULL);
                row->marked[c] = strcmp(a, b) != 0;
                free(a);
                free(b);
            }
        }
        StrBuf key;
        sb_init(&key);
        sb_printf(&key, "%zu", r);
        row->key = sb_take(&key);
        VEC_PUSH(&owned, (char *)row->key);
        row->page_input = "";
        char *used_by = used_by_text(&users[r]);
        VEC_PUSH(&owned, used_by);
        for (int c = 0; c < AC_COUNT; c++) {
            char *text = cell_text(app, hd, r, c, used_by);
            VEC_PUSH(&owned, text);
            row->values[c] = text;
            row->editable[c] = ATTACK_COLUMNS[c].column.editable;
        }
    }
    movelist_table_set_rows(app->attack_table, rows, n);
    strlist_free(&owned);
    free(rows);
    users_free_rows(users, n);
    app_used_by_update(app);
}

/* ---- a cell edit is the hit form's edit ---- */

/* The hit form's widget of a variable (a field app_wire recorded), or NULL. */
static const char *form_widget(App *app, const char *var)
{
    size_t it = 0;
    const char *widget;
    SmapVal value;
    while (smap_next(&app->fields, &it, &widget, &value))
        if (TKC_TRY(app->tk, widget, "cget", "-textvariable") && !strcmp(tkc_result(app->tk), var)) return widget;
    return NULL;
}

/* Shows row again in the hit form as it was before a cell edit made the form show another row: the Attack choice, the
 * fields and, when the selected state had no attack hitbox, the summary and cancel options that say so (as a load does,
 * app_nav.c's load_sync_hit_fields). */
static void restore_form_row(App *app, int64_t row, bool inactive)
{
    if (!app->char_data || row < 0 || (uint64_t)row >= app->char_data->hit_data.n) return;
    app->current_atck_no = row;
    app_refresh_atck_dropdown(app);
    app->no_active_hit_data = false;
    app_sync_hit_data_to_ui(app);
    app->no_active_hit_data = inactive;
    if (inactive) {
        app_sync_cancel_to_ui(app);
        app_update_physics_readouts(app);
    }
    app_redraw_canvas(app);
}

/* The table's edit of a number cell: the hit form shows the row, the text goes into the form's field and the field
 * applies it (its range check and refusal text in the status line, then app_on_hit_data_changed: the undo step and the
 * dirty state); a refused text is taken back out of the field. The form then shows the row it showed before. */
static void on_cell_edit(void *ctx, const MlRow *row, const char *col, const char *text)
{
    App *app = ctx;
    Tkc *tk = app->tk;
    size_t c = app->attack_table ? movelist_table_column_index(app->attack_table, col) : SIZE_MAX;
    if (c == SIZE_MAX || !ATTACK_COLUMNS[c].var || !app->char_data) return;
    char *end = NULL;
    long long atck = strtoll(row->key, &end, 10);
    if (*end || atck < 0 || (uint64_t)atck >= app->char_data->hit_data.n) return;
    const char *var = *(const char *const *)((const char *)app + ATTACK_COLUMNS[c].var);
    const char *found = form_widget(app, var);
    AppField *field = found ? app_field_of(app, found) : NULL;
    if (!field) {
        app_set_status(app, "The hit form is not built: the attack rows cannot be edited.");
        return;
    }
    char *widget = util_xstrdup(found);
    int64_t before = number_of(&app->char_data->hit_data.v[atck], (int)c);
    int64_t shown = app->current_atck_no;
    bool inactive = app->no_active_hit_data;
    bool switched = shown != atck || inactive;
    if (switched) app_select_atck_no(app, atck, true);

    app_field_focus_in(field);
    tkc_var_set(tk, var, text);
    app_field_commit(field, "enter");
    bool refused = TKC_TRY(tk, widget, "instate", "invalid") && !strcmp(tkc_result(tk), "1");
    if (refused) app_field_escape(field); /* the field's old text; the status line keeps the reason */
    if (switched) restore_form_row(app, shown, inactive);
    app_refresh_attack_table(app);

    const HitData *hd = (uint64_t)atck < app->char_data->hit_data.n ? &app->char_data->hit_data.v[atck] : NULL;
    if (!refused && hd && number_of(hd, (int)c) != before) {
        StrBuf status;
        sb_init(&status);
        sb_printf(&status, "Attack row 0x%02llX: %s is %" PRId64 ".", atck, ATTACK_COLUMNS[c].column.heading,
                  number_of(hd, (int)c));
        app_set_status(app, status.s);
        sb_free(&status);
    }
    free(widget);
}

/* A read-only cell: the status line says where the value is edited. */
static void on_cell_blocked(void *ctx, const MlRow *row, const char *col)
{
    (void)row;
    App *app = ctx;
    size_t c = app->attack_table ? movelist_table_column_index(app->attack_table, col) : SIZE_MAX;
    if (c == SIZE_MAX) return;
    StrBuf status;
    sb_init(&status);
    if (c == AC_ROW || c == AC_NAME || c == AC_USED_BY)
        sb_printf(&status, "%s is not edited here.", ATTACK_COLUMNS[c].column.heading);
    else
        sb_printf(&status, "%s is a choice: pick it in the hit form of the Move workspace.",
                  ATTACK_COLUMNS[c].column.heading);
    app_set_status(app, status.s);
    sb_free(&status);
}

/* ---- the columns and the batch write (app_tables_batch.c) ---- */

static bool is_choice(size_t c)
{
    return c == AC_GUARD || c == AC_STRENGTH || c == AC_ELEMENT || c == AC_DM_NO || c == AC_BOUNCE;
}

size_t app_attack_column_count(void)
{
    return AC_COUNT;
}

const AppAttackColumn *app_attack_column(size_t c)
{
    static AppAttackColumn columns[AC_COUNT];
    if (c >= AC_COUNT) return NULL;
    const AttackColumn *a = &ATTACK_COLUMNS[c];
    columns[c] = (AppAttackColumn){a->column.id, a->column.heading,
                                   a->var ? APP_ATTACK_NUMBER : is_choice(c) ? APP_ATTACK_CHOICE : APP_ATTACK_TEXT,
                                   a->lo, a->hi};
    return &columns[c];
}

size_t app_attack_column_index(const char *id)
{
    for (size_t c = 0; id && c < AC_COUNT; c++)
        if (!strcmp(ATTACK_COLUMNS[c].column.id, id)) return c;
    return SIZE_MAX;
}

static const BounceRule *bounce_rule_of(const App *app, int64_t row, size_t *index)
{
    for (size_t i = 0; i < app->bounce_rules.n; i++) {
        const BounceRule *r = &app->bounce_rules.v[i];
        if (r->pl_type == app->char_id && r->atck_no == row) {
            if (index) *index = i;
            return r;
        }
    }
    if (index) *index = app->bounce_rules.n;
    return NULL;
}

int64_t app_attack_value(const App *app, int64_t row, size_t c)
{
    if (!app->char_data || row < 0 || (uint64_t)row >= app->char_data->hit_data.n || c >= AC_COUNT) return 0;
    const HitData *hd = &app->char_data->hit_data.v[row];
    switch (c) {
    case AC_GUARD: return hd->atck_kind & CONST_A_GUARD_MASK;
    case AC_STRENGTH: return hd->damage_kind & CONST_K_LV_MASK;
    case AC_ELEMENT: return hd->damage_kind & CONST_K_ELEM_MASK;
    case AC_DM_NO: return hd->damage_type & CONST_DM_NO_MASK;
    case AC_BOUNCE: {
        const BounceRule *r = bounce_rule_of(app, row, NULL);
        return r ? r->prop : 0;
    }
    default: return ATTACK_COLUMNS[c].var ? number_of(hd, (int)c) : 0;
    }
}

char *app_attack_value_text(const App *app, int64_t row, size_t c)
{
    if (!app->char_data || row < 0 || (uint64_t)row >= app->char_data->hit_data.n || c >= AC_COUNT)
        return util_xstrdup("");
    return cell_text(app, &app->char_data->hit_data.v[row], (size_t)row, (int)c, "");
}

/* A number of column c into hd, as the form's field writes it (the bits outside the field kept). */
static void set_number(HitData *hd, size_t c, int64_t v)
{
    switch (c) {
    case AC_DAMAGE: hd->damage = v; break;
    case AC_HIT_STOP: hd->hit_stop = v; break;
    case AC_GUARD_TIME: hd->guard_time = v; break;
    case AC_SANDBAG: hd->sandbag_time = v; break;
    case AC_SLEEP: hd->sleep_time = v; break;
    case AC_CATCH_NG: hd->catch_ng_time = field_bits_merge_bits(hd->catch_ng_time, v, 0x3F); break;
    case AC_PIYO: hd->piyo = v; break;
    case AC_HIT_CNT: hd->hit_cnt = v; break;
    case AC_JUG: hd->jug = v; break;
    case AC_ABYSS_JUG: hd->abyss_jug = v; break;
    case AC_POWER: hd->power = field_bits_merge_bits(hd->power, v, 0x0F); break;
    case AC_VECTOR: hd->vector = v; break;
    case AC_SHC: hd->shc = field_bits_merge_bits(hd->shc, v, 0x3F); break;
    case AC_MARK: hd->hit_mark = v; break;
    case AC_SE: hd->hit_se = v; break;
    case AC_SCORE: hd->score = v; break;
    case AC_RANGE: hd->atck_range = v; break;
    case AC_CPU_ANS: hd->cpu_answer_no = v; break;
    case AC_RBOX1: hd->range_box = v; break;
    case AC_RBOX2: hd->range_box2 = v; break;
    case AC_UNK13: hd->unk_13 = v; break;
    case AC_UNK15: hd->unk_15 = v; break;
    case AC_UNK1A0: hd->unk_1a_0 = v; break;
    case AC_UNK1A1: hd->unk_1a_1 = v; break;
    case AC_GUARD: hd->atck_kind = field_bits_merge_bits(hd->atck_kind, v, CONST_A_GUARD_MASK); break;
    case AC_STRENGTH: hd->damage_kind = field_bits_merge_bits(hd->damage_kind, v, CONST_K_LV_MASK); break;
    case AC_ELEMENT: hd->damage_kind = field_bits_merge_bits(hd->damage_kind, v, CONST_K_ELEM_MASK); break;
    case AC_DM_NO: hd->damage_type = field_bits_merge_bits(hd->damage_type, v, CONST_DM_NO_MASK); break;
    default: break;
    }
}

/* A choice's values, as the form's own check takes them (app_on_hit_data_changed, app_on_bounce_changed). */
static bool choice_fits(size_t c, int64_t v)
{
    switch (c) {
    case AC_GUARD: return v >= 0 && v <= CONST_A_GUARD_MASK;
    case AC_STRENGTH: return v >= 0 && !(v & ~CONST_K_LV_MASK);
    case AC_ELEMENT: return v >= 0 && v <= CONST_K_ELEM_MASK;
    case AC_DM_NO: return v >= 0 && v <= CONST_DM_NO_MASK;
    case AC_BOUNCE: return v >= 0 && v < CONSTANTS_N_BOUNCE_PROPS;
    default: return false;
    }
}

/* The bounce rule a write gives the row differs from the row's own. */
static bool bounce_differs(const BounceRule *have, const BounceRule *want)
{
    bool none_have = !have || !have->prop, none_want = !want || !want->prop;
    if (none_have || none_want) return none_have != none_want;
    return have->prop != want->prop || !have->need_air != !want->need_air ||
           !have->no_fly_screen != !want->no_fly_screen || have->height != want->height;
}

char *app_inspector_rule_comment(int64_t char_id, const char *label); /* app_hit_data.c */

static void write_bounce(App *app, int64_t row, const BounceRule *want)
{
    BounceVec *rules = &app->bounce_rules;
    size_t index;
    bounce_rule_of(app, row, &index);
    if (!want || !want->prop) {
        if (index < rules->n && c_data_bounce_rule_has_hit_rule(&rules->v[index])) {
            /* the row keeps what it does to an opponent in the air or on the ground (air_hit_rules, ground_hit_rules) */
            rules->v[index].prop = rules->v[index].need_air = rules->v[index].no_fly_screen = 0;
            rules->v[index].height = 0.0;
        } else if (index < rules->n) {
            free(rules->v[index].comment);
            memmove(&rules->v[index], &rules->v[index + 1], (rules->n - index - 1) * sizeof *rules->v);
            rules->n--;
        }
        return;
    }
    const HitData *hd = &app->char_data->hit_data.v[row];
    char fallback[32];
    snprintf(fallback, sizeof fallback, "0x%02" PRIx64, (uint64_t)row);
    BounceRule rule = {app->char_id, row, want->need_air, want->prop, want->no_fly_screen, want->height,
                       app_inspector_rule_comment(app->char_id, hd->comment && *hd->comment ? hd->comment : fallback)};
    if (index < rules->n) {
        memcpy(rule.air, rules->v[index].air, sizeof rule.air);
        memcpy(rule.air_note, rules->v[index].air_note, sizeof rule.air_note);
        memcpy(rule.ground, rules->v[index].ground, sizeof rule.ground);
        memcpy(rule.ground_note, rules->v[index].ground_note, sizeof rule.ground_note);
        free(rules->v[index].comment);
        rules->v[index] = rule;
    } else {
        VEC_PUSH(rules, rule);
    }
}

/* "0x03" */
static void row_name(StrBuf *sb, int64_t row)
{
    sb_printf(sb, "0x%02llX", (long long)row);
}

int app_attack_rows_write(App *app, const AppAttackWrite *w, size_t n, const char *step, StrBuf *why)
{
    StrBuf reason;
    sb_init(&reason);
    size_t rows = app->char_data ? app->char_data->hit_data.n : 0;
    /* the checks, all before any write; the out-of-range numbers of the first column that has any, by row */
    size_t bad_column = SIZE_MAX, bad = 0;
    for (size_t i = 0; i < n && !reason.len; i++) {
        size_t c = w[i].column;
        if (w[i].row < 0 || (uint64_t)w[i].row >= rows) {
            sb_puts(&reason, "Attack row ");
            row_name(&reason, w[i].row);
            sb_puts(&reason, " does not exist; nothing was changed.");
        } else if (c >= AC_COUNT || (!ATTACK_COLUMNS[c].var && !is_choice(c))) {
            sb_printf(&reason, "%s is not a number or a choice of the hit form; nothing was changed.",
                      c < AC_COUNT ? ATTACK_COLUMNS[c].column.heading : "That column");
        } else if (is_choice(c) && !choice_fits(c, w[i].value)) {
            sb_printf(&reason, "%s: %" PRId64 " is not one of its choices; nothing was changed.",
                      ATTACK_COLUMNS[c].column.heading, w[i].value);
        } else if (ATTACK_COLUMNS[c].var && (w[i].value < ATTACK_COLUMNS[c].lo || w[i].value > ATTACK_COLUMNS[c].hi) &&
                   (bad_column == SIZE_MAX || bad_column == c)) {
            bad_column = c;
            bad++;
        }
    }
    if (!reason.len && bad) {
        const AttackColumn *col = &ATTACK_COLUMNS[bad_column];
        sb_printf(&reason, "%s: ", col->column.heading);
        size_t listed = 0;
        for (size_t i = 0; i < n; i++) {
            if (w[i].column != bad_column || (w[i].value >= col->lo && w[i].value <= col->hi)) continue;
            if (listed == 6) {
                sb_printf(&reason, " and %zu more", bad - listed);
                break;
            }
            sb_printf(&reason, "%s%" PRId64 " on row ", !listed ? "" : listed + 1 == bad ? " and " : ", ", w[i].value);
            row_name(&reason, w[i].row);
            listed++;
        }
        sb_printf(&reason, " %s outside %d to %d; nothing was changed.", bad == 1 ? "is" : "are", col->lo, col->hi);
    }
    if (reason.len) {
        app_set_status(app, reason.s);
        if (why) sb_puts(why, reason.s);
        sb_free(&reason);
        return -1;
    }
    sb_free(&reason);

    /* what would change, per row */
    bool *changes = util_xcalloc(rows ? rows : 1, sizeof *changes);
    size_t changed = 0;
    bool bounce = false, data = false;
    for (size_t i = 0; i < n; i++) {
        const HitData *hd = &app->char_data->hit_data.v[w[i].row];
        bool differs;
        if (w[i].column == AC_BOUNCE) {
            differs = bounce_differs(bounce_rule_of(app, w[i].row, NULL), w[i].bounce);
            bounce |= differs;
        } else {
            HitData copy = *hd;
            set_number(&copy, w[i].column, w[i].value);
            differs = memcmp(copy.v, hd->v, sizeof copy.v) != 0;
            data |= differs;
        }
        if (differs && !changes[w[i].row]) {
            changes[w[i].row] = true;
            changed++;
        }
    }
    if (changed) {
        app_push_undo(app, step);
        for (size_t i = 0; i < n; i++) {
            if (w[i].column == AC_BOUNCE) write_bounce(app, w[i].row, w[i].bounce);
            else set_number(&app->char_data->hit_data.v[w[i].row], w[i].column, w[i].value);
        }
        if (data) app->dirty_data = true;
        if (bounce) {
            app->bounce_dirty = true;
            app->dirty_src_c = true;
        }
        int64_t form = app->current_atck_no;
        if (form >= 0 && (uint64_t)form < rows && changes[form])
            restore_form_row(app, form, app->no_active_hit_data); /* the form shows the row's new values */
        app_update_physics_readouts(app);
        app_redraw_canvas(app);
        app_refresh_attack_table(app);
        app_changes_invalidate(app);
    }
    free(changes);
    return (int)changed;
}

/* ---- Go to Move ---- */

/* The Move workspace with the user's hit row selected in the tree; the status line says where it went. */
static bool goto_user(App *app, int64_t atck_no, const AppRowUser *use)
{
    StrBuf status;
    sb_init(&status);
    bool went = false;
    if (!use || !use->entry) {
        if (use) sb_printf(&status, "Attack row 0x%02llX: %s.", (long long)atck_no, use->label);
        else sb_printf(&status, "Attack row 0x%02llX: no move of the tree uses it.", (long long)atck_no);
    } else {
        key_show_move_workspace(app);
        went = move_tree_view_goto_branch(app->move_tree, use->entry, use->item, app->strip_branch);
        if (went) sb_printf(&status, "Went to %s / %s.", nz(use->entry->name), nz(use->item->name));
        else sb_printf(&status, "'%s' is not in the tree.", nz(use->entry->name));
    }
    app_set_status(app, status.s);
    sb_free(&status);
    return went;
}

bool app_attack_row_goto_move(App *app, int64_t atck_no)
{
    AppRowUsers users = app_attack_row_users(app, atck_no);
    bool went = goto_user(app, atck_no, users.n ? &users.v[0] : NULL);
    app_attack_row_users_free(&users);
    return went;
}

/* ---- the Used by menu buttons ---- */

/* The row a Used by button is for: the selected row of the table, or the row the hit form shows; -1 for none. */
static int64_t used_by_row(App *app, bool form)
{
    size_t n = app->char_data ? app->char_data->hit_data.n : 0;
    int64_t atck = -1;
    if (form) {
        if (!app->no_active_hit_data) atck = app->current_atck_no;
    } else {
        const char *key = app->attack_table ? movelist_table_selected_key(app->attack_table) : NULL;
        if (key) atck = strtoll(key, NULL, 10);
    }
    return atck >= 0 && (uint64_t)atck < n ? atck : -1;
}

static void set_used_by_text(App *app, const char *button, size_t n)
{
    char text[32];
    snprintf(text, sizeof text, "Used by (%zu)", n);
    TKC(app->tk, button, "configure", "-text", text);
}

void app_used_by_update(App *app)
{
    for (int form = 0; form < 2; form++) {
        const char *button = form ? app->used_by_form_btn : app->used_by_table_btn;
        if (!button) continue;
        AppRowUsers users = app_attack_row_users(app, used_by_row(app, form));
        set_used_by_text(app, button, users.n);
        app_attack_row_users_free(&users);
    }
}

/* The menu as it is posted: one entry per user of the row, in the users' order; an entry runs "<cmd> <row> <index>". A
 * user the tree does not list is disabled, and so is the one entry of a row no move uses, "no catalog match". */
static void fill_used_by(App *app, bool form)
{
    Tkc *tk = app->tk;
    const char *button = form ? app->used_by_form_btn : app->used_by_table_btn;
    const char *menu = form ? app->used_by_form_menu : app->used_by_table_menu;
    const char *cmd = form ? app->used_by_form_cmd : app->used_by_table_cmd;
    if (!menu) return;
    TKC(tk, menu, "delete", "0", "end");
    int64_t atck = used_by_row(app, form);
    AppRowUsers users = app_attack_row_users(app, atck);
    set_used_by_text(app, button, users.n);
    if (atck < 0) {
        TKC(tk, menu, "add", "command", "-label", form ? "no attack row on show" : "select an attack row first",
            "-state", "disabled");
    } else if (!users.n) {
        TKC(tk, menu, "add", "command", "-label", "no catalog match", "-state", "disabled");
    }
    for (size_t i = 0; i < users.n; i++) {
        char script[160];
        snprintf(script, sizeof script, "%s %lld %zu", cmd, (long long)atck, i);
        TKC(tk, menu, "add", "command", "-label", users.v[i].label, "-command", script, "-state",
            users.v[i].entry ? "normal" : "disabled");
    }
    app_attack_row_users_free(&users);
}

static void post_table_menu(void *ctx)
{
    fill_used_by(ctx, false);
}

static void post_form_menu(void *ctx)
{
    fill_used_by(ctx, true);
}

/* A menu entry: argv holds the row and the user's index, looked up again (the tree may have been rebuilt since). */
static void on_used_by_pick(void *ctx, int argc, const char *const *argv)
{
    App *app = ctx;
    if (argc < 2) return;
    int64_t atck = strtoll(argv[0], NULL, 10);
    size_t i = (size_t)strtoull(argv[1], NULL, 10);
    AppRowUsers users = app_attack_row_users(app, atck);
    if (i < users.n) goto_user(app, atck, &users.v[i]);
    else app_set_status(app, "Used by: the moves of this attack row have changed; open the menu again.");
    app_attack_row_users_free(&users);
}

static void on_used_by_table_destroy(void *ctx)
{
    App *app = ctx;
    app->used_by_table_btn = app->used_by_table_menu = app->used_by_table_cmd = NULL;
}

static void on_used_by_form_destroy(void *ctx)
{
    App *app = ctx;
    app->used_by_form_btn = app->used_by_form_menu = app->used_by_form_cmd = NULL;
}

const char *app_used_by_button(App *app, const char *parent, bool form)
{
    Tkc *tk = app->tk;
    const char *button = TKW(tk, "ttk::menubutton", parent, "usedby", "-text", "Used by (0)");
    const char *menu = TKW(tk, "menu", button, "menu", "-tearoff", "0");
    TKC(tk, menu, "configure", "-postcommand", tkc_command(tk, menu, form ? post_form_menu : post_table_menu, app));
    TKC(tk, button, "configure", "-menu", menu);
    const char *cmd = tkc_command_args(tk, menu, on_used_by_pick, app);
    tkc_on_destroy(tk, button, form ? on_used_by_form_destroy : on_used_by_table_destroy, app);
    if (form) {
        app->used_by_form_btn = button;
        app->used_by_form_menu = menu;
        app->used_by_form_cmd = cmd;
    } else {
        app->used_by_table_btn = button;
        app->used_by_table_menu = menu;
        app->used_by_table_cmd = cmd;
    }
    tip(app, button, "used_by");
    app_used_by_update(app);
    return button;
}

static void on_attack_pick(void *ctx, const MlRow *row)
{
    (void)row;
    app_used_by_update(ctx);
}

void app_attack_goto_move(App *app)
{
    if (!app->attack_table) return;
    Tkc *tk = app->tk;
    TKC(tk, app->workspaces, "select");
    if (strcmp(tkc_result(tk), app->ws_gauge)) {
        app_set_status(app, "Go to Move: select an attack row in the Tables workspace first.");
        return;
    }
    const char *key = movelist_table_selected_key(app->attack_table);
    if (!key) {
        app_set_status(app, "Go to Move: select an attack row first.");
        return;
    }
    app_attack_row_goto_move(app, strtoll(key, NULL, 10));
}

static void on_goto_move(void *ctx)
{
    app_cmd_attack_goto(ctx);
}

static void on_gauge_destroy(void *ctx)
{
    App *app = ctx;
    app->gauge_frame = NULL;
    for (size_t i = 0; i < 4; i++) app->gauge_spins[i] = NULL;
    app->btn_apply_normals = NULL;
}

static void on_attack_destroy(void *ctx)
{
    App *app = ctx;
    app->attack_box = NULL;
    app->btn_goto_move = NULL;
    app->attack_table = NULL;
}

/* A changed row's tag: the theme's "info" colour (readable in light and dark). */
static void color_changed_rows(void *ctx, Theme *th)
{
    App *app = ctx;
    if (app->attack_table)
        TKC(app->tk, movelist_table_view(app->attack_table), "tag", "configure", "changed", "-foreground",
            theme_c(th, "info"));
}

/* _build_gauge_workspace (1931-1948), and the attack rows */
void app_build_gauge_workspace(App *app, const char *page)
{
    Tkc *tk = app->tk;
    app->gauge_frame = TKW(tk, "ttk::labelframe", page, "labelframe", "-text",
                           "On-whiff gauge of normals (atck_gauge_tbl in src/pl_act.c) [144 = 1 Bar]", "-padding", "8");
    TKC(tk, "pack", app->gauge_frame, "-anchor", "nw", "-fill", "x");
    const char *lbl_note = TKW(tk, "ttk::label", app->gauge_frame, "label", "-text",
                               "One table for every character: the meter a normal grants when it misses, by button "
                               "strength.",
                               "-style", "Muted.TLabel", "-wraplength", "700", "-justify", "left");
    TKC(tk, "pack", lbl_note, "-anchor", "w", "-pady", "0 4");
    tip(app, lbl_note, "gauge_note");
    const char *rm2 = tkc_widget(tk, "ttk::frame", app->gauge_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", rm2, "-fill", "x");
    const char *lbl_wn = TKW(tk, "ttk::label", rm2, "label", "-text", "On Whiff (Normals - src/pl_act.c):");
    TKC(tk, "pack", lbl_wn, "-side", "left");
    tip(app, lbl_wn, "whiff_normal");
    static const char *const labels[4] = {"L:", "M:", "H:", "Ex:"};
    for (size_t i = 0; i < app->n_whiff_normal && i < 4; i++) { /* zip(labels, var_whiff_normal) */
        const char *lbl = TKW(tk, "ttk::label", rm2, "label", "-text", labels[i]);
        TKC(tk, "pack", lbl, "-side", "left", "-padx", "4 1");
        app->gauge_spins[i] = TKW(tk, "ttk::spinbox", rm2, "spinbox", "-from", "0", "-to", "144", "-textvariable",
                                  app->var_whiff_normal[i], "-width", "4");
        TKC(tk, "pack", app->gauge_spins[i], "-side", "left");
        tip(app, app->gauge_spins[i], "whiff_normal");
    }
    app->btn_apply_normals = TKW(tk, "ttk::button", rm2, "button", "-text", "Apply Normals", "-command",
                                 tkc_command(tk, rm2, on_apply_normals, app));
    TKC(tk, "pack", app->btn_apply_normals, "-side", "left", "-padx", "6");
    tkc_on_destroy(tk, app->gauge_frame, on_gauge_destroy, app);

    app->attack_box = TKW(tk, "ttk::labelframe", page, "attacks", "-text", "Attack rows", "-padding", "8");
    TKC(tk, "pack", app->attack_box, "-fill", "both", "-expand", "1", "-pady", "8 0");
    tkc_on_destroy(tk, app->attack_box, on_attack_destroy, app);
    const char *bar = tkc_widget(tk, "ttk::frame", app->attack_box, "bar", (const char *)NULL);
    TKC(tk, "pack", bar, "-fill", "x", "-pady", "0 4");
    app->btn_goto_move = TKW(tk, "ttk::button", bar, "button", "-text", "Go to Move", "-command",
                             tkc_command(tk, bar, on_goto_move, app));
    TKC(tk, "pack", app->btn_goto_move, "-side", "left");
    tip(app, app->btn_goto_move, "btn_goto_move");
    TKC(tk, "pack", app_used_by_button(app, bar, false), "-side", "left", "-padx", "6 0");
    app_build_attack_batch_buttons(app, bar); /* Scale Column..., Copy and Paste Row Values (app_tables_batch.c) */
    const char *hint = TKW(tk, "ttk::label", bar, "label", "-style", "Muted.TLabel", "-text",
                           "A heading sorts by its column. Double-click, Enter or F2 edits a number; Ctrl+Enter goes "
                           "to the move. Ctrl+click, Shift+click or Ctrl+A selects several rows.");
    TKC(tk, "pack", hint, "-side", "left", "-padx", "8");
    tip(app, hint, "attack_table");
    MlColumn columns[AC_COUNT];
    for (int c = 0; c < AC_COUNT; c++) columns[c] = ATTACK_COLUMNS[c].column;
    const MlOptions opt = {.columns = columns, .ncolumns = AC_COUNT, .height = "20", .sortable = true, .hscroll = true,
                           .multiselect = true};
    app->attack_table =
        movelist_table_new_with(tk, app->attack_box, &opt, on_attack_pick, on_cell_edit, on_cell_blocked, app);
    TKC(tk, "pack", movelist_table_path(app->attack_table), "-fill", "both", "-expand", "1");
    tip(app, movelist_table_view(app->attack_table), "attack_table");
    app_build_attack_batch_menu(app);
    color_changed_rows(app, app->theme);
    theme_listen(app->theme, color_changed_rows, app);
    app_refresh_attack_table(app);
}

void app_gauge_free(App *app)
{
    (void)app; /* the widgets belong to the Tkc */
}
