/* app_movelist: the Movelist workspace, its table of the movelist page and the override panel
 * (tools/move_editor/app.py:1920-1929, 1950-2018, 4771-4934).
 *
 * Where it differs from app.py, and why:
 * - _apply_overrides_to_page builds the catalogue, the state links and the move list into locals and swaps them in
 *   only when all three were built (the Python assigns each as it goes, so a raise leaves a half-replaced page); a
 *   build that fails prints "error: <text>" on stderr and leaves the page as it was, as Tk prints a callback's raise.
 * - _apply_overrides_to_page also re-indexes em_by_key and cat_by_key into the new move list and catalogue: the
 *   Python's dicts keep the old objects alive, the C's would point at freed memory.
 * - _commit_overrides formats its status before the rebuild, which frees the move the text names.
 * - the Measure frame has three buttons (app_jobs.c runs them): Measure & Update Movelist (app_measure_movelist, the
 *   Python's measure_movelist; it measures the selected move), Whole Character (app_measure_whole_character) and Save,
 *   Rebuild & Measure (app_save_rebuild_measure).
 * - beside "Update movelist (.ml) on Save" the Measure frame has "Write changes to the balance document", the Build
 *   menu's switch of app_balance_doc.c (var_balance_doc); app.py has no such switch.
 * - the four field contexts of _wire_field's lambdas are an array in App (ov_ctx), not closures.
 * - str.strip of a field's text strips the Unicode spaces as app_hit_data.c does (mismatch_triage_uni_isspace). */
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mismatch_triage.h"
#include "override_edit.h"
#include "state_groups.h"
#include "tooltip.h"

static const char *str0(const char *s)
{
    return s ? s : "";
}

static void tip(App *app, const char *widget, const char *key)
{
    const char *text = tooltip_field(key);
    if (text) tooltip_attach(app->tips, widget, text);
}

static int field_index(const char *field)
{
    for (int i = 0; i < OVERRIDE_EDIT_N_FIELDS; i++)
        if (!strcmp(override_edit_fields[i], field)) return i;
    return -1;
}

static bool is_flag_field(const char *field)
{
    for (size_t i = 0; i < 3; i++)
        if (!strcmp(override_edit_flag_fields[i], field)) return true;
    return false;
}

static void oe_move(const EdMove *em, OeMove *om)
{
    om->label = str0(em->label);
    om->input = str0(em->input);
    om->move_id = str0(em->move_id);
    om->catalog_key = str0(em->catalog_key);
    om->vkey = str0(em->vkey);
    om->assist = em->assist != NULL;
    om->recipe = em->row ? em->row->recipe : NULL;
}

static void describe(const EdMove *em, const PyJson *over, OeFieldState out[OVERRIDE_EDIT_N_FIELDS])
{
    OeMove om;
    oe_move(em, &om);
    override_edit_describe(&om, over, out);
}

/* editor_key(em); malloc'ed */
static char *ed_key(const EdMove *m)
{
    SgEditorMove sm;
    editor_data_sg_move(m, &sm);
    char *k = state_groups_editor_key(&sm);
    state_groups_editor_move_free(&sm);
    return k;
}

/* f"{m.key}@{m.form or ''}"; malloc'ed */
static char *cat_key(const McMove *m)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s@%s", m->key, m->form ? m->form : "");
    return sb_take(&sb);
}

/* str.strip */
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

static const char *ov_var(const App *app, const char *field)
{
    SmapVal v;
    return smap_get(&app->ov_vars, field, &v) ? v.p : NULL;
}

static const char *ov_flag(const App *app, const char *flag)
{
    SmapVal v;
    return smap_get(&app->ov_flags, flag, &v) ? v.p : NULL;
}

static const char *ov_widget(const App *app, const char *field)
{
    SmapVal v;
    return smap_get(&app->ov_widgets, field, &v) ? v.p : NULL;
}

/* ---- the table of the movelist page ---- */

/* _on_ml_pick (4841-4850) */
static void on_ml_pick(void *ctx, const MlRow *row)
{
    App *app = ctx;
    const EdMove *em = row->ref;
    if (!em || !app->char_data) return;
    const EdMove *cur = app->current_editor_move;
    if (cur) {
        char *k = ed_key(cur);
        bool same = !strcmp(k, str0(row->key));
        free(k);
        if (same) return;
    }
    char *prefer = util_xstrdup(str0(row->key));
    free(app->tree_prefer);
    app->tree_prefer = prefer;
    app_pick_editor_move(app, em);
}

/* _on_ml_blocked (4852-4857) */
static void on_ml_blocked(void *ctx, const MlRow *row, const char *col)
{
    App *app = ctx;
    if (!strcmp(col, "c") || !strcmp(col, "m")) {
        app_set_status(app, "[C] and [M] are results, not fields: Measure & Update Movelist refreshes [M].");
        return;
    }
    char *note = NULL;
    int fi = field_index(col);
    if (row->ref && fi >= 0) {
        OeFieldState st[OVERRIDE_EDIT_N_FIELDS];
        describe(row->ref, app->overrides, st);
        if (st[fi].note && *st[fi].note) note = util_xstrdup(st[fi].note);
        override_edit_field_states_free(st);
    }
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s: %s has no place for this kind of move", row->values[0] ? row->values[0] : str0(row->key), col);
    if (note) sb_printf(&sb, " (%s).", note);
    else sb_puts(&sb, ".");
    app_set_status(app, sb.s);
    sb_free(&sb);
    free(note);
}

/* _on_ml_edit (4859-4870) */
static void on_ml_edit(void *ctx, const MlRow *row, const char *col, const char *text)
{
    App *app = ctx;
    const char *var = ov_var(app, col);
    if (!row->ref || !app->char_data || !var) return;
    char *key = util_xstrdup(str0(row->key)); /* the rebuilds below replace the table's rows */
    char *value = util_xstrdup(text);
    char *field = util_xstrdup(col);
    on_ml_pick(ctx, row);
    const EdMove *em = app->current_editor_move;
    char *cur = em ? ed_key(em) : NULL;
    if (cur && !strcmp(cur, key)) {
        tkc_var_set(app->tk, var, value);
        app_override_field_edited(app, field);
        app_refresh_override_panel(app);
    }
    free(cur);
    free(field);
    free(value);
    free(key);
}

/* _refresh_movelist_table (4815-4839) */
void app_refresh_movelist_table(App *app)
{
    MovelistTable *tbl = app->ml_table;
    if (!tbl) return;
    size_t n = app->char_data ? app->editor_moves.n : 0;
    MlRow *rows = util_xcalloc(n ? n : 1, sizeof *rows);
    StrList owned = {0}; /* every string the rows point at */
    if (app->char_data) {
        const EdMeasuredTable *measured = editor_data_load_measured(app->repo_root);
        static const char *const text_cols[4] = {"name", "properties", "input", "setup"};
        for (size_t i = 0; i < n; i++) {
            const EdMove *em = &app->editor_moves.v[i];
            OeFieldState st[OVERRIDE_EDIT_N_FIELDS];
            describe(em, app->overrides, st);
            MlRow *r = &rows[i];
            for (int c = 0; c < 4; c++) {
                const OeFieldState *fs = &st[field_index(text_cols[c])];
                r->editable[c] = fs->enabled;
                char *v;
                if (fs->enabled) v = util_xstrdup(str0(fs->text));
                else if (c == 0) v = util_xstrdup(str0(em->label));
                else if (c == 1) v = strlist_join(&em->props, ", ");
                else if (c == 2) v = util_xstrdup("");
                else v = util_xstrdup(str0(em->setup));
                strlist_push(&owned, v);
                free(v);
                r->values[c] = NULL;
            }
            override_edit_field_states_free(st);
            StrBuf c4;
            sb_init(&c4);
            if (em->row) sb_printf(&c4, "%s/%s/%s", str0(em->row->st), str0(em->row->act), str0(em->row->rec));
            else sb_puts(&c4, "-");
            strlist_push(&owned, c4.s);
            sb_free(&c4);
            const GenMeasured *meas = em->move_id && *em->move_id
                                          ? editor_data_measured_get(measured, app->char_id, em->move_id)
                                          : NULL;
            strlist_push(&owned, !em->row ? "-" : !meas ? "not measured" : str0(meas->status));
            char *k = ed_key(em);
            strlist_push(&owned, k);
            free(k);
            r->section = str0(em->category);
            r->page_input = str0(em->input);
            r->ref = (void *)em;
        }
        /* the pointers are taken once the list no longer grows */
        for (size_t i = 0; i < n; i++) {
            for (int c = 0; c < 6; c++) rows[i].values[c] = owned.v[i * 7 + (size_t)c];
            rows[i].key = owned.v[i * 7 + 6];
        }
    }
    movelist_table_set_rows(tbl, rows, n);
    strlist_free(&owned);
    free(rows);
    char *cur = app->current_editor_move ? ed_key(app->current_editor_move) : NULL;
    movelist_table_select_key(tbl, cur, true);
    free(cur);
}

/* ---- the override panel ---- */

/* _refresh_override_panel (4771-4811) */
void app_refresh_override_panel(App *app)
{
    if (!app->txt_traits) return;
    Tkc *tk = app->tk;
    app->ov_loading = true;
    app_refresh_movelist_table(app);
    TKC(tk, app->txt_traits, "delete", "1.0", "end");
    char *traits = override_edit_traits_text(app->overrides);
    TKC(tk, app->txt_traits, "insert", "1.0", traits);
    free(traits);
    const EdMove *em = app->current_editor_move;
    OeFieldState st[OVERRIDE_EDIT_N_FIELDS];
    if (em) describe(em, app->overrides, st);
    StrBuf title;
    sb_init(&title);
    if (em) sb_printf(&title, "%s  [%s]", str0(em->label), str0(em->input));
    else if (app->current_move)
        sb_printf(&title, "%s: not on the movelist page (pick it from a category)", str0(app->current_move->name));
    else sb_puts(&title, "Pick a move of the movelist page in the Move list to edit its name and hints.");
    tkc_var_set(tk, app->var_ov_title, title.s);
    sb_free(&title);
    for (size_t i = 0; i < 5; i++) {
        const char *f = override_edit_text_fields[i];
        const OeFieldState *fs = em ? &st[field_index(f)] : NULL;
        bool on = fs && fs->enabled;
        const char *var = ov_var(app, f), *w = ov_widget(app, f);
        if (var) tkc_var_set(tk, var, on ? str0(fs->text) : "");
        if (w) TKC(tk, w, "configure", "-state", on ? (!strcmp(f, "distance") ? "readonly" : "normal") : "disabled");
    }
    for (size_t i = 0; i < 3; i++) {
        const char *f = override_edit_flag_fields[i];
        const OeFieldState *fs = em ? &st[field_index(f)] : NULL;
        bool on = fs && fs->enabled;
        const char *var = ov_flag(app, f), *w = ov_widget(app, f);
        if (var) tkc_var_set(tk, var, on && fs->flag ? "1" : "0");
        if (w) TKC(tk, w, "configure", "-state", on ? "normal" : "disabled");
    }
    StrBuf notes;
    sb_init(&notes);
    if (em) {
        StrBuf stored;
        sb_init(&stored);
        for (int i = 0; i < OVERRIDE_EDIT_N_FIELDS; i++) {
            const char *f = override_edit_fields[i];
            if (!st[i].enabled || (strcmp(f, "name") && strcmp(f, "properties"))) continue;
            /* U+2192 RIGHTWARDS ARROW */
            sb_printf(&stored, "%s%s \xE2\x86\x92 %s", stored.len ? "; " : "", f, str0(st[i].note));
        }
        size_t lines = 0;
        if (stored.len) {
            sb_printf(&notes, "Stored in: %s", stored.s);
            lines++;
        }
        sb_free(&stored);
        StrList whys = {0}; /* the notes of the disabled fields, in first-seen order */
        for (int i = 0; i < OVERRIDE_EDIT_N_FIELDS; i++) {
            if (st[i].enabled || !st[i].note || !*st[i].note) continue;
            bool seen = false;
            for (size_t j = 0; j < whys.n && !seen; j++) seen = !strcmp(whys.v[j], st[i].note);
            if (!seen) strlist_push(&whys, st[i].note);
        }
        for (size_t j = 0; j < whys.n; j++) {
            if (lines++) sb_puts(&notes, "\n");
            bool first = true;
            for (int i = 0; i < OVERRIDE_EDIT_N_FIELDS; i++) {
                if (st[i].enabled || !st[i].note || strcmp(st[i].note, whys.v[j])) continue;
                sb_printf(&notes, "%s%s", first ? "" : ", ", override_edit_fields[i]);
                first = false;
            }
            sb_printf(&notes, ": %s", whys.v[j]);
        }
        strlist_free(&whys);
        override_edit_field_states_free(st);
    }
    tkc_var_set(tk, app->var_ov_note, notes.s ? notes.s : "");
    sb_free(&notes);
    app->ov_loading = false;
}

/* _apply_overrides_to_page (4872-4890) */
void app_apply_overrides_to_page(App *app)
{
    if (!app->char_data) return;
    const char *root = app->repo_root;
    const EdMove *old = app->current_editor_move;
    bool had_em = old != NULL;
    char *k_cat = had_em ? util_xstrdup(str0(old->category)) : NULL;
    char *k_mid = had_em ? util_xstrdup(str0(old->move_id)) : NULL;
    char *k_in = had_em ? util_xstrdup(str0(old->input)) : NULL;
    char *mv_key = app->current_move ? util_xstrdup(str0(app->current_move->key)) : NULL;

    char *err = NULL, *odir = move_catalog_override_dir(root);
    McCatalog *cat = move_catalog_build_catalog(root, app->char_id, &app->acts_meta, true, app->overrides, odir, &err);
    free(odir);
    SgLinks links = {0};
    EdMoves moves = {0};
    bool ok = cat != NULL;
    if (ok) {
        links = state_groups_ternary_links(root, app->char_id, cat);
        ok = editor_data_build_editor_moves(root, app->char_id, app->char_data, cat, &app->bounce_rules,
                                            app->overrides, &moves, &err);
    }
    if (!ok) {
        app_report_error(app, "Movelist not refreshed: %s",
                         err ? err : cat ? "the editor's moves could not be built" : "the move catalog could not be built");
        free(err);
        editor_data_moves_free(&moves);
        state_groups_links_free(&links);
        if (cat) move_catalog_catalog_free(cat);
        free(k_cat);
        free(k_mid);
        free(k_in);
        free(mv_key);
        return;
    }

    /* the swap: nothing below reads the old collections */
    app->current_editor_move = NULL;
    app->current_move = NULL;
    smap_free(&app->em_by_key);
    smap_init(&app->em_by_key);
    smap_free(&app->cat_by_key);
    smap_init(&app->cat_by_key);
    editor_data_moves_free(&app->editor_moves);
    app->editor_moves = moves;
    state_groups_links_free(&app->state_links);
    app->state_links = links;
    if (app->char_catalog) move_catalog_catalog_free(app->char_catalog);
    app->char_catalog = cat;
    for (size_t i = 0; i < app->editor_moves.n; i++) { /* _populate_move_tree's indexes (2024-2029) */
        char *k = ed_key(&app->editor_moves.v[i]);
        smap_set(&app->em_by_key, k, smap_val_p(&app->editor_moves.v[i]));
        free(k);
    }
    for (size_t i = 0; i < cat->moves.n; i++) {
        char *k = cat_key(cat->moves.v[i]);
        smap_set(&app->cat_by_key, k, smap_val_p((void *)cat->moves.v[i]));
        free(k);
    }

    if (had_em) {
        for (size_t i = 0; i < app->editor_moves.n; i++) {
            const EdMove *m = &app->editor_moves.v[i];
            if (!strcmp(str0(m->category), k_cat) && !strcmp(str0(m->move_id), k_mid) &&
                !strcmp(str0(m->input), k_in)) {
                app->current_editor_move = m;
                break;
            }
        }
    }
    app->current_move = mv_key ? move_catalog_catalog_move_by_key(cat, mv_key) : NULL;
    free(k_cat);
    free(k_mid);
    free(k_in);
    free(mv_key);
    app_refresh_move_dropdown(app);
    app_refresh_version_dropdown(app);
    app_refresh_override_panel(app);
    app_sync_cancel_to_ui(app);
    app_schedule_live_readout(app);
}

/* _commit_overrides (4892-4898): takes trial and status */
static void commit_overrides(App *app, PyJson *trial, char *status, bool rebuild)
{
    app_push_undo(app, rebuild ? "movelist override" : "movelist traits");
    pyjson_free(app->overrides);
    app->overrides = trial;
    if (rebuild) app_apply_overrides_to_page(app);
    app_set_status(app, status);
    free(status);
}

/* _override_field_edited (4900-4923) */
void app_override_field_edited(App *app, const char *field)
{
    const EdMove *em = app->current_editor_move;
    if (app->ov_loading || !em || !app->char_data) return;
    int fi = field_index(field);
    if (fi < 0) return;
    OeFieldState st[OVERRIDE_EDIT_N_FIELDS];
    describe(em, app->overrides, st);
    const OeFieldState *fs = &st[fi];
    if (!fs->enabled) {
        override_edit_field_states_free(st);
        return;
    }
    PyJson *value;
    bool same;
    if (is_flag_field(field)) {
        const char *var = ov_flag(app, field);
        bool b = var && tkc_var_get_bool(app->tk, var);
        same = b == fs->flag;
        value = pyjson_new_bool(b);
    } else {
        const char *var = ov_var(app, field);
        char *text = strip_text(var ? tkc_var_get(app->tk, var) : "");
        same = !strcmp(text, str0(fs->text));
        value = pyjson_new_cstr(text);
        free(text);
    }
    if (same) {
        pyjson_free(value);
        override_edit_field_states_free(st);
        return;
    }
    StrBuf status;
    sb_init(&status);
    sb_printf(&status, "%s: %s changed (%s). Save writes it.", str0(em->label), field, str0(fs->note));
    override_edit_field_states_free(st);
    PyJson *trial = pyjson_copy(app->overrides);
    OeMove om;
    oe_move(em, &om);
    bool changed = false;
    char *err = NULL;
    bool ok = override_edit_set_field(&om, trial, field, value, &changed, &err);
    pyjson_free(value);
    if (!ok || !changed) {
        if (!ok) app_set_status(app, str0(err));
        free(err);
        pyjson_free(trial);
        sb_free(&status);
        app_refresh_override_panel(app);
        return;
    }
    commit_overrides(app, trial, sb_take(&status), true);
}

/* _override_flag_edited (4925-4926) */
void app_override_flag_edited(App *app, const char *flag)
{
    app_override_field_edited(app, flag);
}

/* _override_traits_edited (4928-4934) */
void app_override_traits_edited(App *app)
{
    if (app->ov_loading || !app->char_data || !app->txt_traits) return;
    TKC(app->tk, app->txt_traits, "get", "1.0", "end");
    char *text = util_xstrdup(tkc_result(app->tk));
    PyJson *trial = pyjson_copy(app->overrides);
    bool changed = override_edit_set_traits(trial, text);
    free(text);
    if (!changed) {
        pyjson_free(trial);
        return;
    }
    commit_overrides(app, trial, util_xstrdup("Traits changed. Save writes them."), false);
}

/* ---- the workspace ---- */

static void on_measure(void *ctx)
{
    app_measure_movelist(ctx);
}

static void on_measure_whole(void *ctx)
{
    app_measure_whole_character(ctx);
}

static void on_measure_chain(void *ctx)
{
    app_save_rebuild_measure(ctx);
}

static bool on_traits_focus_out(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_override_traits_edited(ctx);
    return false;
}

static bool on_distance_selected(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_override_field_edited(ctx, "distance");
    return false;
}

static void on_field_commit(void *ctx)
{
    const struct AppOvCtx *c = ctx;
    app_override_field_edited(c->app, c->field);
}

static void on_flag(void *ctx)
{
    const struct AppOvCtx *c = ctx;
    app_override_flag_edited(c->app, c->field);
}

static void on_movelist_destroy(void *ctx)
{
    App *app = ctx;
    app->btn_measure = NULL;
    app->btn_measure_whole = NULL;
    app->btn_measure_chain = NULL;
    app->chk_update_ml = NULL;
    app->txt_traits = NULL;
    app->ml_table = NULL; /* the table frees itself with its frame */
    for (size_t i = 0; i < 4; i++) app->ov_entry_fields[i] = NULL;
    smap_free(&app->ov_widgets);
    smap_init(&app->ov_widgets);
}

/* _build_override_panel (1950-2018) */
static void build_override_panel(App *app, const char *p)
{
    Tkc *tk = app->tk;
    const char *body = tkc_widget(tk, "ttk::frame", p, "frame", (const char *)NULL);
    TKC(tk, "pack", body, "-fill", "both", "-expand", "1", "-pady", "3");
    TKC(tk, "grid", "columnconfigure", body, "1", "-weight", "1");
    TKC(tk, "grid", "rowconfigure", body, "0", "-weight", "1");

    const char *f_tr = TKW(tk, "ttk::labelframe", body, "labelframe", "-text", "Traits", "-padding", "5");
    TKC(tk, "grid", f_tr, "-row", "0", "-column", "0", "-sticky", "ns", "-padx", "0 6");
    const char *hint = TKW(tk, "ttk::label", f_tr, "label", "-text",
                           "The character's traits, shown on the movelist page. Save writes the override file (with a "
                           "backup). Undo/Redo cover them.",
                           "-style", "Muted.TLabel", "-wraplength", "260", "-justify", "left");
    TKC(tk, "pack", hint, "-anchor", "w");
    tip(app, hint, "override_panel");
    /* -undo 1: Ctrl+Z / Ctrl+Y in this box edit its text (keymap scope "text"); the editor's Undo runs elsewhere */
    app->txt_traits = TKW(tk, "text", f_tr, "text", "-height", "10", "-width", "34", "-wrap", "word", "-undo", "1",
                          "-maxundo", "200");
    TKC(tk, "pack", app->txt_traits, "-fill", "both", "-expand", "1", "-pady", "4 0");
    tkc_bind(tk, app->txt_traits, "<FocusOut>", false, on_traits_focus_out, app);
    tip(app, app->txt_traits, "ov_traits");

    const char *right = tkc_widget(tk, "ttk::frame", body, "frame", (const char *)NULL);
    TKC(tk, "grid", right, "-row", "0", "-column", "1", "-sticky", "nsew");
    const char *f_tbl = TKW(tk, "ttk::labelframe", right, "labelframe", "-text",
                            "Moves on the page (tools/move_editor/move_overrides/char_XX.json): double-click a cell, "
                            "or Enter on a row, to edit",
                            "-padding", "4");
    TKC(tk, "pack", f_tbl, "-fill", "both", "-expand", "1");
    app->ml_table = movelist_table_new(tk, f_tbl, on_ml_pick, on_ml_edit, on_ml_blocked, app);
    TKC(tk, "pack", movelist_table_path(app->ml_table), "-fill", "both", "-expand", "1");
    tip(app, movelist_table_view(app->ml_table), "ml_table");
    const char *f_ov = TKW(tk, "ttk::labelframe", right, "labelframe", "-text", "Selected move", "-padding", "5");
    TKC(tk, "pack", f_ov, "-fill", "x", "-pady", "4 0");

    app->var_ov_title = tkc_var(tk, "ov_title");
    const char *title = TKW(tk, "ttk::label", f_ov, "label", "-textvariable", app->var_ov_title, "-font",
                            "TkDefaultFont 9 bold");
    TKC(tk, "pack", title, "-anchor", "w", "-pady", "6 2");
    app->var_ov_note = tkc_var(tk, "ov_note");
    static const char *const fields[5][2] = {
        {"name", "Name:"}, {"properties", "Properties:"}, {"input", "Measure input:"}, {"distance", "Distance:"},
        {"setup", "Setup:"}};
    size_t entry_idx = 0, ctx_idx = 0;
    for (size_t i = 0; i < 5; i++) {
        const char *field = fields[i][0], *label = fields[i][1];
        const char *row = tkc_widget(tk, "ttk::frame", f_ov, "frame", (const char *)NULL);
        TKC(tk, "pack", row, "-fill", "x", "-pady", "1");
        const char *lbl = TKW(tk, "ttk::label", row, "label", "-text", label, "-width", "14");
        TKC(tk, "pack", lbl, "-side", "left");
        char vname[32];
        snprintf(vname, sizeof vname, "ov_val_%s", field);
        const char *var = tkc_var(tk, vname);
        smap_set(&app->ov_vars, field, smap_val_p((void *)var));
        const char *w;
        if (!strcmp(field, "distance")) {
            const char *items[3] = {"", override_edit_distances[0], override_edit_distances[1]};
            char *values = tkc_list(items, 3);
            w = TKW(tk, "ttk::combobox", row, "combobox", "-textvariable", var, "-values", values, "-width", "8",
                    "-state", "readonly");
            free(values);
            tkc_bind(tk, w, "<<ComboboxSelected>>", false, on_distance_selected, app);
            TKC(tk, "pack", w, "-side", "left");
        } else {
            w = TKW(tk, "ttk::entry", row, "entry", "-textvariable", var);
            TKC(tk, "pack", w, "-side", "left", "-fill", "x", "-expand", "1");
            struct AppOvCtx *c = &app->ov_ctx[ctx_idx++];
            c->app = app;
            c->field = field;
            char *name = util_xstrndup(label, strlen(label) - 1); /* label.rstrip(":") */
            app->ov_entry_fields[entry_idx++] = app_wire(app, w, var, on_field_commit, c, false, 0, 0, name, false,
                                                         false);
            free(name);
        }
        smap_set(&app->ov_widgets, field, smap_val_p((void *)w));
        char key[32];
        snprintf(key, sizeof key, "ov_%s", field);
        tip(app, w, key);
    }
    const char *rf = tkc_widget(tk, "ttk::frame", f_ov, "frame", (const char *)NULL);
    TKC(tk, "pack", rf, "-fill", "x", "-pady", "2 0");
    static const char *const flags[3][2] = {
        {"non_attack", "No hitbox (non-attack)"}, {"attack", "Force attack"}, {"skip", "Unused (skip)"}};
    for (size_t i = 0; i < 3; i++) {
        const char *flag = flags[i][0];
        char vname[32];
        snprintf(vname, sizeof vname, "ov_flag_%s", flag);
        const char *var_b = tkc_var(tk, vname);
        tkc_var_set(tk, var_b, "0");
        smap_set(&app->ov_flags, flag, smap_val_p((void *)var_b));
        struct AppOvCtx *c = &app->ov_ctx[ctx_idx++];
        c->app = app;
        c->field = flag;
        const char *cb = TKW(tk, "ttk::checkbutton", rf, "checkbutton", "-text", flags[i][1], "-variable", var_b,
                             "-command", tkc_command(tk, rf, on_flag, c));
        TKC(tk, "pack", cb, "-side", "left", "-padx", "0 10");
        smap_set(&app->ov_widgets, flag, smap_val_p((void *)cb));
        char key[32];
        snprintf(key, sizeof key, "ov_%s", flag);
        tip(app, cb, key);
    }
    const char *note = TKW(tk, "ttk::label", f_ov, "label", "-textvariable", app->var_ov_note, "-style",
                           "Muted.TLabel", "-wraplength", "900", "-justify", "left");
    TKC(tk, "pack", note, "-anchor", "w", "-pady", "3 0");
}

/* _build_movelist_workspace (1920-1929) */
void app_build_movelist_workspace(App *app, const char *page)
{
    Tkc *tk = app->tk;
    const char *f_ms = TKW(tk, "ttk::labelframe", page, "labelframe", "-text", "Measure", "-padding", "5");
    TKC(tk, "pack", f_ms, "-fill", "x", "-pady", "0 4");
    app->btn_measure = TKW(tk, "ttk::button", f_ms, "button", "-text", "Measure & Update Movelist", "-command",
                           tkc_command(tk, f_ms, on_measure, app));
    TKC(tk, "pack", app->btn_measure, "-side", "left", "-padx", "0 6");
    tip(app, app->btn_measure, "measure_movelist");
    app->btn_measure_whole = TKW(tk, "ttk::button", f_ms, "button", "-text", "Whole Character", "-command",
                                 tkc_command(tk, f_ms, on_measure_whole, app));
    TKC(tk, "pack", app->btn_measure_whole, "-side", "left", "-padx", "0 6");
    tip(app, app->btn_measure_whole, "measure_whole");
    app->btn_measure_chain = TKW(tk, "ttk::button", f_ms, "button", "-text", "Save, Rebuild & Measure", "-command",
                                 tkc_command(tk, f_ms, on_measure_chain, app));
    TKC(tk, "pack", app->btn_measure_chain, "-side", "left", "-padx", "0 6");
    tip(app, app->btn_measure_chain, "measure_chain");
    app->chk_update_ml = TKW(tk, "ttk::checkbutton", f_ms, "checkbutton", "-text", "Update movelist (.ml) on Save",
                             "-variable", app->var_update_ml);
    TKC(tk, "pack", app->chk_update_ml, "-side", "left");
    tip(app, app->chk_update_ml, "update_ml_on_save");
    app->chk_balance_doc = TKW(tk, "ttk::checkbutton", f_ms, "checkbutton", "-text",
                               "Write changes to the balance document", "-variable", app->var_balance_doc);
    TKC(tk, "pack", app->chk_balance_doc, "-side", "left", "-padx", "8 0");
    tip(app, app->chk_balance_doc, "balance_doc_on_save"); /* the Build menu's switch (app_balance_doc.c) */
    build_override_panel(app, page);
    tkc_on_destroy(tk, page, on_movelist_destroy, app);
}

void app_movelist_free(App *app)
{
    (void)app; /* the widgets, the table and the Tk variables belong to the Tkc */
}
