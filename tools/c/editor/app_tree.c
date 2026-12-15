/* app_tree: the Move workspace's panes, sashes and tree foot, and the move tree (tools/move_editor/app.py:1236-1307,
 * 2024-2103, _apply_saved_sashes of 5687-5700, the sash part of state_snapshot of 5619-5628, and _on_sync_toggled of
 * 2643). _on_hit_row_spin is app_nav.c's.
 *
 * Where it differs from app.py, and why:
 *   - the throws, throw kinds and chains build_move_tree computes (state_groups.py:823-837) are computed here, since
 *     state_groups_build_move_tree takes them as arguments; _nml_source's text and functions are read again on each
 *     populate (frame_data_cmd.c keeps its own copy private), with the same reading: the file's bytes, comments
 *     stripped;
 *   - with no char_data or no char_catalog the tree is empty (NULL): build_move_tree would load them itself, and the
 *     editor never populates the tree without them;
 *   - Go to refills before C frees the old entries. Python keeps them alive and may say "'X' is not in the tree.";
 *   - _on_tree_pick copies what it reads of the entry and the item before it calls anything, since a call may set a
 *     new tree and free the old one;
 *   - _place_sashes first pushes out a pending live readout and runs "update idletasks". On a mapped window both
 *     editors hold the sashes; on a withdrawn root (the tests) this timer ran before the start-up's pending relayout,
 *     which then moved them (the Python does the same when withdrawn). Settled first, both cases hold;
 *   - the pending _place_sashes is cancelled when move_vp is destroyed and in app_tree_free (a Tk "after" of a
 *     destroyed widget raises TclError in Python and would read freed memory in C);
 *   - app->move_tree is set to NULL when the tree's frame is destroyed (the view frees itself then);
 *   - app_read_sashes is the sashes part of state_snapshot, written into the object the snapshot gives. */
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csrc.h"
#include "frame_data_cmd.h"
#include "move_catalog_src.h"
#include "throw_states.h"

/* ---- the panes and the sashes ---- */

static void place_sashes(void *ctx);

static void on_move_vp_destroy(void *ctx)
{
    App *app = ctx;
    tkc_after_cancel(app->tk, &app->sash_after);
}

static void on_tree_destroy(void *ctx)
{
    App *app = ctx;
    app->move_tree = NULL;
}

/* "<pw> sashpos <i> <pos>": false on a Tcl error */
static bool set_sash(App *app, const char *pw, const char *index, int64_t pos)
{
    char num[32];
    snprintf(num, sizeof num, "%lld", (long long)pos);
    return TKC_TRY(app->tk, pw, "sashpos", index, num);
}

static int64_t max64(int64_t a, int64_t b)
{
    return a > b ? a : b;
}

/* _place_sashes: every Tk call inside the Python's try/except TclError */
static void place_sashes(void *ctx)
{
    App *app = ctx;
    Tkc *tk = app->tk;
    /* Settle what the start-up still owes first. This is a timer, and timers run before the pending idle relayout,
     * which would move the sashes after they are set. */
    if (app->live_after_id) app_flush_live_readout(app);
    if (!TKC_TRY(tk, "update", "idletasks")) return;
    int64_t w = 0, h = 0;
    if (!TKC_TRY(tk, "winfo", "width", app->move_top) || !tkc_result_int(tk, &w)) return;
    if (!TKC_TRY(tk, "winfo", "height", app->move_vp) || !tkc_result_int(tk, &h)) return;
    if (w < 500 || h < 300) {
        app->sash_tries++;
        if (app->sash_tries < 25) tkc_after(tk, &app->sash_after, 120, place_sashes, app);
        return;
    }
    if (smap_len(&app->saved_sashes) && app_apply_saved_sashes(app)) return;
    if (!set_sash(app, app->move_top, "0", 300)) return;
    if (!set_sash(app, app->move_top, "1", max64(700, w - 560))) return;
    set_sash(app, app->move_vp, "0", max64(300, h - 300));
}

bool app_apply_saved_sashes(App *app)
{
    StrMap *sh = &app->saved_sashes;
    if (!smap_len(sh) || !app->move_top) return false;
    static const char *const names[3] = {"tree", "inspector", "dock"};
    const char *pws[3] = {app->move_top, app->move_top, app->move_vp};
    static const char *const idx[3] = {"0", "1", "0"};
    for (int i = 0; i < 3; i++) {
        SmapVal v;
        if (smap_get(sh, names[i], &v) && !set_sash(app, pws[i], idx[i], v.i)) return false;
    }
    return true;
}

void app_read_sashes(App *app, PyJson *sashes_obj)
{
    if (!app->move_top) return;
    Tkc *tk = app->tk;
    static const char *const names[3] = {"tree", "inspector", "dock"};
    const char *pws[3] = {app->move_top, app->move_top, app->move_vp};
    static const char *const idx[3] = {"0", "1", "0"};
    int64_t got[3];
    for (int i = 0; i < 3; i++) /* a Tcl error anywhere: sashes = {} */
        if (!TKC_TRY(tk, pws[i], "sashpos", idx[i]) || !tkc_result_int(tk, &got[i])) return;
    for (int i = 0; i < 3; i++)
        if (got[i] > 0) pyjson_obj_set(sashes_obj, names[i], pyjson_new_int(got[i]));
}

/* ---- the tree foot ---- */

static bool on_wrap_configure(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    char num[32];
    snprintf(num, sizeof num, "%d", ev->width - 4 > 80 ? ev->width - 4 : 80);
    TKC(app->tk, ev->widget, "configure", "-wraplength", num);
    return false;
}

static void on_hit_row_spin(void *ctx)
{
    app_on_hit_row_spin(ctx);
}

/* _on_sync_toggled */
static void on_sync_toggled(void *ctx)
{
    App *app = ctx;
    if (tkc_var_get_bool(app->tk, app->var_sync_action_hit) && app->current_action)
        app_sync_hit_from_action(app, app->current_action);
}

static void on_discard(void *ctx)
{
    app_discard_selected_action(ctx);
}

static void on_new_attack(void *ctx)
{
    app_add_hit_data_entry(ctx);
}

static void tip(App *app, const char *widget, const char *key)
{
    tooltip_attach(app->tips, widget, tooltip_field(key));
}

/* _build_tree_foot */
static void build_tree_foot(App *app, const char *parent)
{
    Tkc *tk = app->tk;
    const char *foot = tkc_widget(tk, "ttk::frame", parent, "frame", (const char *)NULL);
    TKC(tk, "pack", foot, "-side", "bottom", "-fill", "x", "-padx", "0 3", "-pady", "4 0", "-before",
        move_tree_view_path(app->move_tree));
    TKC(tk, "grid", "columnconfigure", foot, "1", "-weight", "1");
    TKC(tk, "grid", TKW(tk, "ttk::label", foot, "label", "-text", "Version:"), "-row", "0", "-column", "0", "-sticky",
        "w");
    const char *lbl_ver = TKW(tk, "ttk::label", foot, "label", "-textvariable", app->var_version, "-style",
                              "Info.TLabel", "-wraplength", "220", "-justify", "left");
    TKC(tk, "grid", lbl_ver, "-row", "0", "-column", "1", "-columnspan", "2", "-sticky", "ew", "-padx", "4 0");
    tkc_bind(tk, lbl_ver, "<Configure>", false, on_wrap_configure, app);
    tip(app, lbl_ver, "version");
    TKC(tk, "grid", TKW(tk, "ttk::label", foot, "label", "-text", "Hit row:"), "-row", "1", "-column", "0", "-sticky",
        "w", "-pady", "3 0");
    const char *sp = tkc_path(tk, foot, "spinbox");
    TKC(tk, "ttk::spinbox", sp, "-from", "0", "-to", "255", "-textvariable", app->var_hit_row, "-width", "5",
        "-command", tkc_command(tk, sp, on_hit_row_spin, app));
    app->sp_hit_row = sp;
    TKC(tk, "grid", sp, "-row", "1", "-column", "1", "-sticky", "w", "-padx", "4 0", "-pady", "3 0");
    app_wire_field(tk, sp, app->var_hit_row, app->var_status, on_hit_row_spin, app, true, 0, 255, "Hit row", false,
                   true);
    tip(app, sp, "atck");
    const char *lbl_hit = TKW(tk, "ttk::label", foot, "label", "-textvariable", app->var_atck, "-style",
                              "Info.TLabel", "-wraplength", "220", "-justify", "left");
    TKC(tk, "grid", lbl_hit, "-row", "2", "-column", "0", "-columnspan", "3", "-sticky", "ew", "-pady", "1 0");
    tkc_bind(tk, lbl_hit, "<Configure>", false, on_wrap_configure, app);
    tip(app, lbl_hit, "atck");
    const char *chk = tkc_path(tk, foot, "checkbutton");
    TKC(tk, "ttk::checkbutton", chk, "-text", "Sync Action <-> Hit Data", "-variable", app->var_sync_action_hit,
        "-command", tkc_command(tk, chk, on_sync_toggled, app));
    TKC(tk, "grid", chk, "-row", "3", "-column", "0", "-columnspan", "3", "-sticky", "w", "-pady", "3 0");
    tip(app, chk, "sync_toggle");
    const char *btns = tkc_widget(tk, "ttk::frame", foot, "frame", (const char *)NULL);
    TKC(tk, "grid", btns, "-row", "4", "-column", "0", "-columnspan", "3", "-sticky", "w", "-pady", "3 0");
    const char *bd = tkc_path(tk, btns, "button");
    TKC(tk, "ttk::button", bd, "-text", "Discard Action", "-command", tkc_command(tk, bd, on_discard, app));
    app->btn_discard_action = bd;
    TKC(tk, "pack", bd, "-side", "left", "-padx", "0 4");
    tip(app, bd, "discard_action");
    const char *bn = tkc_path(tk, btns, "button");
    TKC(tk, "ttk::button", bn, "-text", "+ New Attack", "-command", tkc_command(tk, bn, on_new_attack, app));
    TKC(tk, "pack", bn, "-side", "left");
}

/* ---- the move tree ---- */

static void on_tree_pick(void *ctx, const SgEntry *entry, const SgItem *item);

/* _build_move_workspace */
void app_build_move_workspace(App *app, const char *page)
{
    Tkc *tk = app->tk;
    app->move_vp = TKW(tk, "ttk::panedwindow", page, "panedwindow", "-orient", "vertical");
    TKC(tk, "pack", app->move_vp, "-fill", "both", "-expand", "1");
    app->move_top = TKW(tk, "ttk::panedwindow", app->move_vp, "panedwindow", "-orient", "horizontal");
    app->pane_dock = TKW(tk, "ttk::frame", app->move_vp, "frame", "-padding", "0 2 0 0");
    TKC(tk, app->move_vp, "add", app->move_top, "-weight", "5");
    TKC(tk, app->move_vp, "add", app->pane_dock, "-weight", "2");
    app->pane_tree = tkc_widget(tk, "ttk::frame", app->move_top, "frame", (const char *)NULL);
    app->pane_centre = tkc_widget(tk, "ttk::frame", app->move_top, "frame", (const char *)NULL);
    app->pane_inspector = tkc_widget(tk, "ttk::frame", app->move_top, "frame", (const char *)NULL);
    TKC(tk, app->move_top, "add", app->pane_tree, "-weight", "2");
    TKC(tk, app->move_top, "add", app->pane_centre, "-weight", "5");
    TKC(tk, app->move_top, "add", app->pane_inspector, "-weight", "4");

    app->move_tree = move_tree_view_new(tk, app->tips, app->pane_tree, on_tree_pick, app);
    const char *mtv = move_tree_view_path(app->move_tree);
    TKC(tk, "pack", mtv, "-fill", "both", "-expand", "1", "-padx", "0 3");
    tkc_on_destroy(tk, mtv, on_tree_destroy, app);
    build_tree_foot(app, app->pane_tree); /* made after the tree (Tab goes tree, then foot), packed above it */
    tip(app, move_tree_view_view(app->move_tree), "move_tree");
    tip(app, move_tree_view_status(app->move_tree), "tree_status");
    app_build_centre(app, app->pane_centre);
    app_build_inspector(app, app->pane_inspector);
    app_build_dock(app, app->pane_dock);
    app->sash_tries = 0;
    tkc_on_destroy(tk, app->move_vp, on_move_vp_destroy, app);
    tkc_after(tk, &app->sash_after, 80, place_sashes, app);
}

/* editor_key(em) of an EdMove; malloc'ed */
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

/* The throws, throw kinds and chains of build_move_tree (state_groups.py:825-837), and the source's functions (for the
 * ground and air branches) into *funcs_out, which the caller frees with csrc_funcs_free. */
static void tree_inputs(const App *app, ThrowSpecVec *specs, SgThrowKinds *kinds, SgChains *chains, StrMap *funcs_out)
{
    const char *root = app->repo_root;
    int cid = app->char_id;
    char rel[64];
    snprintf(rel, sizeof rel, "src/s_pl%02x.c", (unsigned)cid);
    char *path = util_path_join(root, rel);
    bool have_src = util_file_exists(path);
    if (!have_src) {
        free(path);
        return;
    }
    char *raw = util_read_text(path);
    if (!raw) util_die("cannot read %s", path);
    free(path);
    char *text = csrc_strip_comments(raw);
    free(raw);
    StrMap funcs = csrc_parse_functions(text);
    McDefs *defs = move_catalog_src_parse_defs(root, cid);

    FdExtraThrowVec extras = frame_data_extract_extra_throws(root, cid);
    ThrowCommand *cmds = util_xcalloc(extras.n ? extras.n : 1, sizeof *cmds);
    size_t ncmds = 0;
    for (size_t i = 0; i < extras.n; i++) {
        if (strcmp(extras.v[i].kind, "command")) continue;
        cmds[ncmds].command = extras.v[i].command;
        cmds[ncmds].func = extras.v[i].func;
        ncmds++;
    }
    *specs = throw_states_extract_throw_specs(&funcs, &defs->values, cid, cmds, ncmds, text);
    free(cmds);
    for (size_t i = 0; i < extras.n; i++) { /* {x.command: x.kind}: a repeated command keeps its place */
        const FdExtraThrow *x = &extras.v[i];
        size_t j = 0;
        while (j < kinds->n && strcmp(kinds->v[j].input, x->command)) j++;
        if (j < kinds->n) {
            free(kinds->v[j].kind);
            kinds->v[j].kind = util_xstrdup(x->kind);
        } else {
            SgThrowKind k = {util_xstrdup(x->command), util_xstrdup(x->kind)};
            VEC_PUSH(kinds, k);
        }
    }
    frame_data_extra_throws_free(&extras);

    FdCommandNormalVec cns = frame_data_extract_command_normals(root, cid);
    for (size_t i = 0; i < cns.n; i++) {
        const FdCommandNormal *c = &cns.v[i];
        ThrowAnimVec res = throw_states_extract_chain_states(&funcs, &defs->values, c->func, c->kase, c->group, text);
        bool rest = false;
        for (size_t k = 0; k < res.n; k++) rest = rest || res.v[k] != c->anim;
        if (rest) {
            size_t j = 0;
            while (j < chains->n && !(chains->v[j].group == c->group && chains->v[j].anim == c->anim)) j++;
            if (j == chains->n) {
                SgChain ch = {c->group, c->anim, {0}};
                VEC_PUSH(chains, ch);
            }
            SgRefVec *refs = &chains->v[j].refs;
            for (size_t k = 0; k < res.n; k++) {
                if (res.v[k] == c->anim) continue;
                bool seen = false;
                for (size_t r = 0; r < refs->n && !seen; r++)
                    seen = refs->v[r].group == c->group && refs->v[r].anim == res.v[k];
                if (seen) continue;
                SgRef ref = {c->group, res.v[k]};
                VEC_PUSH(refs, ref);
            }
        }
        VEC_FREE(&res);
    }
    frame_data_command_normals_free(&cns);
    move_catalog_src_defs_free(defs);
    *funcs_out = funcs;
    free(text);
}

/* Each shot file a move entry's move spawns (the shots the Projectiles tab lists) gets one "shot" item of the entry,
 * key the file's stem, before the entry's fx and hit rows: a pick of it plays the shot on the canvas (app_shots.c). */
static void add_shot_items(App *app, SgTree *tree)
{
    for (size_t f = 0; tree && f < tree->folders.n; f++) {
        SgFolder *fo = tree->folders.v[f];
        for (size_t i = 0; i < fo->entries.n; i++) {
            SgEntry *e = fo->entries.v[i];
            if (!e->kind || strcmp(e->kind, "move")) continue;
            SmapVal v;
            const McMove *mv = NULL;
            if (smap_get(&app->em_by_key, e->key, &v)) {
                const EdMove *em = v.p;
                mv = em->catalog_key && *em->catalog_key && app->char_catalog
                         ? move_catalog_catalog_move_by_key(app->char_catalog, em->catalog_key)
                         : NULL;
            } else if (smap_get(&app->cat_by_key, e->key, &v)) {
                mv = v.p;
            }
            StrList stems = {0}, calls = {0};
            app_projectiles_shot_files(app, e, mv, &stems, &calls);
            size_t at = 0;
            while (at < e->items.n && !e->items.v[at]->effect && strcmp(e->items.v[at]->kind, "hit")) at++;
            for (size_t k = 0; k < stems.n; k++) {
                SgItem *it = state_groups_item_new("shot", (int64_t)k, 0, stems.v[k], calls.v[k], "set", NULL, false,
                                                    "select to play the shot");
                free(it->key);
                it->key = util_xstrdup(stems.v[k]);
                VEC_PUSH(&e->items, it);
                memmove(&e->items.v[at + 1], &e->items.v[at], (e->items.n - 1 - at) * sizeof e->items.v[0]);
                e->items.v[at++] = it;
            }
            strlist_free(&stems);
            strlist_free(&calls);
        }
    }
}

/* _populate_move_tree */
void app_populate_move_tree(App *app)
{
    smap_free(&app->em_by_key);
    smap_init(&app->em_by_key);
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        char *k = ed_key(&app->editor_moves.v[i]);
        smap_set(&app->em_by_key, k, smap_val_p(&app->editor_moves.v[i]));
        free(k);
        /* Both helper entries share the measured 22+P movelist row. */
        const EdMove *em = &app->editor_moves.v[i];
        if (app->char_id == 0x38 && (!strcmp(em->input, "22+P") || !strcmp(em->input, "air 22+P"))) {
            EdMove alias = *em;
            bool air = !strcmp(em->input, "air 22+P");
            for (int hp = 0; hp < 2; hp++) {
                alias.input = air ? (hp ? "air 22+HP" : "air 22+LP") : (hp ? "22+HP" : "22+LP");
                k = ed_key(&alias);
                smap_set(&app->em_by_key, k, smap_val_p(&app->editor_moves.v[i]));
                free(k);
            }
        }
    }
    smap_free(&app->cat_by_key);
    smap_init(&app->cat_by_key);
    if (app->char_catalog) {
        for (size_t i = 0; i < app->char_catalog->moves.n; i++) {
            const McMove *m = app->char_catalog->moves.v[i];
            char *k = cat_key(m);
            smap_set(&app->cat_by_key, k, smap_val_p((void *)m));
            free(k);
        }
    }
    SgTree *tree = NULL;
    if (app->char_data && app->char_catalog) {
        size_t n = app->editor_moves.n;
        SgEditorMove *moves = util_xcalloc(n ? n : 1, sizeof *moves);
        for (size_t i = 0; i < n; i++) editor_data_sg_move(&app->editor_moves.v[i], &moves[i]);
        ThrowSpecVec specs = {0};
        SgThrowKinds kinds = {0};
        SgChains chains = {0};
        StrMap funcs;
        smap_init(&funcs);
        tree_inputs(app, &specs, &kinds, &chains, &funcs);
        tree = state_groups_build_move_tree(app->char_id, app->char_data, app->char_catalog, moves, n,
                                            &app->state_links, specs.v, specs.n, &kinds, &chains, &funcs);
        state_groups_split_branches(tree, app->char_catalog, &funcs);
        csrc_funcs_free(&funcs);
        state_groups_chains_free(&chains);
        state_groups_throw_kinds_free(&kinds);
        throw_states_specs_free(&specs);
        for (size_t i = 0; i < n; i++) state_groups_editor_move_free(&moves[i]);
        free(moves);
    }
    SgTree *old = app->sg_tree;
    app->sg_tree = tree;
    add_shot_items(app, tree);
    if (app->move_tree) move_tree_view_set_tree(app->move_tree, tree);
    if (app->goto_win) {
        char *query = util_xstrdup(tkc_var_get(app->tk, app->goto_var));
        tkc_var_set(app->tk, app->goto_var, query); /* the write trace refills the box */
        free(query);
    }
    state_groups_tree_free(old);
}

static void set_version_key(App *app, const char *key)
{
    char *k = util_xstrdup(key);
    free(app->current_version_key);
    app->current_version_key = k;
}

/* _adopt_entry(entry), by the entry's key */
static void adopt_entry(App *app, const char *key)
{
    const McCatalog *cat = app->char_catalog;
    if (!cat) return;
    SmapVal v;
    if (smap_get(&app->em_by_key, key, &v)) {
        const EdMove *em = v.p;
        app->current_editor_move = em;
        if (em->form_index.present) app_set_form(app, (int)em->form_index.value);
        const McMove *mv = em->catalog_key && *em->catalog_key ? move_catalog_catalog_move_by_key(cat, em->catalog_key)
                                                               : NULL;
        app->current_move = mv;
        if (mv && em->vkey && move_catalog_move_version(mv, em->vkey)) set_version_key(app, em->vkey);
        else set_version_key(app, mv && mv->versions.n ? mv->versions.v[0].key : "*");
        app_refresh_version_dropdown(app);
        app_refresh_override_panel(app);
        return;
    }
    if (!smap_get(&app->cat_by_key, key, &v)) return;
    const McMove *mv = v.p;
    app->current_editor_move = NULL;
    app->current_move = mv;
    if (cat->forms && mv->form) {
        for (size_t i = 0; i < cat->forms->forms.n; i++) {
            if (!strcmp(cat->forms->forms.v[i].id, mv->form)) {
                app_set_form(app, (int)i);
                break;
            }
        }
    }
    bool found = false;
    for (size_t i = 0; i < mv->versions.n && !found; i++)
        found = app->current_version_key && !strcmp(mv->versions.v[i].key, app->current_version_key);
    if (!found) set_version_key(app, mv->versions.n ? mv->versions.v[0].key : "*");
    app_refresh_version_dropdown(app);
    app_refresh_override_panel(app);
}

/* _on_tree_pick */
/* Tree-only ordinary throws have no catalog GenRow. Keep their preview
 * selection independent of the normal frame-data selection. */
static void pick_ground_throw_preview(App *app, const char *key, const char *input)
{
    int64_t no;
    if (!util_startswith(key, "throw:")) return;
    const char *suffix = key + 6;
    char *end = NULL;
    long parsed = strtol(suffix, &end, 10);
    if (end == suffix || strcmp(end, ":ground") || parsed < 0 || parsed > 63) return;
    no = parsed;
    unsigned button = !strcmp(input, "4/6+HP") ? 1 : !strcmp(input, "4/6+HK") ? 2 : 0;
    if (!button) return;
    app->preview_throw_no = no;
    app->preview_throw_button = button;
    app_move_preview_summary(app, NULL);
}

static void on_tree_pick(void *ctx, const SgEntry *entry, const SgItem *item)
{
    App *app = ctx;
    if (!app->char_data) return;
    app_close_move_preview(app);
    app->preview_throw_button = 0;
    char *key = util_xstrdup(entry->key);
    char *input = util_xstrdup(entry->input ? entry->input : "");
    free(app->tree_prefer);
    app->tree_prefer = util_xstrdup(key);
    bool sync = tkc_var_get_bool(app->tk, app->var_sync_action_hit);
    if (!item) {
        SmapVal v;
        if (smap_get(&app->em_by_key, key, &v)) {
            app_pick_editor_move(app, v.p);
        } else if (smap_get(&app->cat_by_key, key, &v)) {
            app_select_catalog_move(app, v.p);
        } else if (!app_open_tree_entry(app, entry, sync)) {
            const SgItem *first = NULL;
            for (size_t i = 0; i < entry->items.n && !first; i++)
                if (!strcmp(entry->items.v[i]->kind, "anim")) first = entry->items.v[i];
            if (first) app_jump_to_state(app, first->ref[0], first->ref[1], sync);
        }
        pick_ground_throw_preview(app, key, input);
        free(input);
        free(key);
        return;
    }
    const char *kind = item->kind; /* a string literal */
    int64_t ref0 = item->ref[0], ref1 = item->ref[1];
    char *ikey = util_xstrdup(item->key ? item->key : "");
    /* a shot row keeps the version picked before the click when its entry is that move's (below) */
    const McMove *was_move = app->current_move;
    char *was_vkey = util_xstrdup(app->current_version_key ? app->current_version_key : "");
    adopt_entry(app, key);
    if (!strcmp(kind, "anim")) {
        /* a state of a move's strip: the strip of its entry or of the branch it is listed under, the cursor on its first frame */
        unsigned pb = move_tree_view_pick_branch(app->move_tree);
        if (pb) app->strip_branch = pb;
        app_jump_to_state(app, ref0, ref1, sync);
    }
    else if (!strcmp(kind, "branch")) /* a Ground or Air branch of the move: its strip, from its first state */
        app_open_tree_branch(app, app_tree_entry_by_key(app, key), (unsigned)ref0, sync);
    else if (!strcmp(kind, "ver")) app_set_version(app, ikey); /* a version of the move: what the Version box did */
    else if (!strcmp(kind, "shot")) {
        /* a shot of the move: the move's strip as a pick of its entry opens it, then the strip and the canvas play the
         * shot (app_shots.c) while this row stays selected */
        SmapVal v;
        if (smap_get(&app->em_by_key, key, &v)) app_pick_editor_move(app, v.p);
        else if (smap_get(&app->cat_by_key, key, &v)) app_select_catalog_move(app, v.p);
        /* the pick of the entry opened its own version (Bone-merang's entry holds LP and HP and opens LP): the row
         * plays the shot of the version that was picked */
        if (was_move && app->current_move == was_move && *was_vkey && app->current_version_key &&
            strcmp(was_vkey, app->current_version_key))
            app_set_version(app, was_vkey);
        app_shots_open_row(app, entry, item);
    } else app_select_atck_no(app, ref0, false);
    if (!strcmp(kind, "anim")) pick_ground_throw_preview(app, key, input);
    app_move_preview_summary(app, NULL);
    free(was_vkey);
    free(input);
    free(ikey);
    free(key);
}

static const SgEntry *tree_entry_by_key(const SgTree *t, const char *key)
{
    for (size_t f = 0; t && key && f < t->folders.n; f++)
        for (size_t i = 0; i < t->folders.v[f]->entries.n; i++)
            if (!strcmp(t->folders.v[f]->entries.v[i]->key, key)) return t->folders.v[f]->entries.v[i];
    return NULL;
}

const SgEntry *app_tree_entry_by_key(const App *app, const char *key)
{
    return tree_entry_by_key(app->sg_tree, key);
}

static bool entry_has_state(const SgEntry *e, int64_t group, int64_t anim)
{
    for (size_t i = 0; i < e->items.n; i++)
        if (!strcmp(e->items.v[i]->kind, "anim") && e->items.v[i]->ref[0] == group && e->items.v[i]->ref[1] == anim) return true;
    return false;
}

/* True when `e` is a move entry whose animation strip holds the state (the tree lists it as a row of that entry or of a branch). */
static bool entry_strip_has_state(const SgEntry *e, int64_t group, int64_t anim)
{
    for (size_t i = 0; i < e->items.n; i++)
        if (state_groups_item_in_strip(e, e->items.v[i]) && e->items.v[i]->ref[0] == group && e->items.v[i]->ref[1] == anim) return true;
    return false;
}

char *app_editor_move_key(const EdMove *em)
{
    return ed_key(em);
}

char *app_catalog_move_key(const McMove *mv)
{
    return cat_key(mv);
}

/* The entry of the tree the current state is shown in: app->tree_prefer (what the tree pick named), the editor move's
 * entry, the catalog move's entry, each when it holds the state; else the first of them that exists. */
const SgEntry *app_current_tree_entry(const App *app)
{
    if (!app->sg_tree || !app->current_action) return NULL;
    int64_t g = app->current_action->group, a = app->current_action->anim_idx;
    char *keys[3] = {app->tree_prefer ? util_xstrdup(app->tree_prefer) : NULL,
                     app->current_editor_move ? ed_key(app->current_editor_move) : NULL,
                     app->current_move ? cat_key(app->current_move) : NULL};
    const SgEntry *found = NULL, *first = NULL;
    for (size_t i = 0; i < 3 && !found; i++) {
        const SgEntry *e = tree_entry_by_key(app->sg_tree, keys[i]);
        if (!e) continue;
        if (!first) first = e;
        if (entry_has_state(e, g, a)) found = e;
    }
    for (size_t i = 0; i < 3; i++) free(keys[i]);
    return found ? found : first;
}

/* The row to highlight for the state `ref` under the move entry `entry` (NULL: the entry the state is listed under). A
 * state of a move's strip is its own row, under the branch the strip shows on a split entry; the version, branch and entry
 * rows come after it. */
static const char *highlight_row(App *app, const SgEntry *entry, const char *prefer, const int64_t *ref)
{
    if (entry && entry_strip_has_state(entry, ref[0], ref[1])) {
        const char *iid = move_tree_view_find_state(app->move_tree, entry, app->strip_branch, ref);
        if (!iid && app->current_version_key) iid = move_tree_view_find_version(app->move_tree, entry, app->current_version_key);
        if (!iid && app->strip_branch) iid = move_tree_view_find_branch(app->move_tree, entry, app->strip_branch);
        if (!iid) iid = move_tree_view_find(app->move_tree, entry->key, NULL, NULL, NULL);
        return iid;
    }
    SgEntry want = {0};
    want.key = (char *)prefer;
    return move_tree_view_find(app->move_tree, NULL, "anim", ref, prefer ? &want : NULL);
}

/* _sync_tree_highlight */
void app_sync_tree_highlight(App *app)
{
    if (!app->move_tree || !app->current_action) return;
    char *prefer = app->tree_prefer;
    app->tree_prefer = NULL;
    if (!prefer) {
        if (app->current_editor_move) prefer = ed_key(app->current_editor_move);
        else if (app->current_move) prefer = cat_key(app->current_move);
    }
    int64_t ref[2] = {app->current_action->group, app->current_action->anim_idx};
    const SgEntry *entry = prefer ? tree_entry_by_key(app->sg_tree, prefer) : NULL;
    move_tree_view_highlight(app->move_tree, highlight_row(app, entry, prefer, ref));
    free(prefer);
}

/* The strip cursor went into another state: the highlight goes to that state's row under the entry of the row that is
 * highlighted, when that entry lists the state. */
void app_follow_tree_highlight(App *app)
{
    const SgEntry *entry = NULL;
    if (!app->move_tree || !app->current_action || !move_tree_view_selected(app->move_tree, &entry, NULL) || !entry) return;
    int64_t ref[2] = {app->current_action->group, app->current_action->anim_idx};
    if (!entry_has_state(entry, ref[0], ref[1])) return;
    move_tree_view_highlight(app->move_tree, highlight_row(app, entry, entry->key, ref));
}

/* app_free can run after tkc_free, which suppresses the tree's destroy callback. A non-NULL move_tree can therefore
 * hold a dead Tk view. When app_free runs first, its caller must let no events run before tkc_free (see app.h). */
void app_tree_free(App *app)
{
    tkc_after_cancel(app->tk, &app->sash_after);
    state_groups_tree_free(app->sg_tree);
    app->sg_tree = NULL;
}
