/* app_keys: the key dispatcher, the pane cycle and the state step (tools/move_editor/app.py:632-820).
 *
 * Where it differs from app.py, and why:
 *   - the Move panes exist before app_bind_shortcuts, and a second call leaves the installed bindings in place;
 *   - Tk 8.6 on win32 does not bind emacs-style <Control-f>, <Control-b> or <Control-p> on Entry/TEntry/Spinbox/
 *     TSpinbox/TCombobox/Text by default (unlike Tk 9 / X11 / aqua), while TNotebook binds <Control-Tab>,
 *     <Control-Shift-Tab> and (under catch) <Control-ISO_Left_Tab> with break, Text binds <Control-Tab> and
 *     <Control-Shift-Tab>, and TCombobox binds <Down> to ttk::combobox::Post (ttk::combobox::PopdownWindow exists
 *     in Tk 8.6); all _CLASS_OVERRIDES and TCombobox <Up>/<Down> are bound identically to app.py;
 *   - Tk binds <Control-t> on Entry, Spinbox and Text to swap two characters, so test_game (Ctrl+T) is bound on the field
 *     classes too and replaces that: starting a test from a field does not change its text;
 *   - app->key_handlers maps key id -> SmapVal.i (index into this file's handler table); app->key_binds owns the
 *     per-key binding contexts and is freed in app_keys_free with no Tk calls;
 *   - key_ctx_keysym points into app->key_ctx_buf while a handler runs and is reset to "" afterward, so a callback
 *     recovery jump can never leave a dangling stack pointer;
 *   - the key attack_goto (Ctrl+Enter) runs app_cmd_attack_goto, the Tables workspace's Go to Move (not in app.py);
 *   - Ctrl+6 (ws_6) selects the sixth workspace, Sprites (app_sprites.c; app.py has five);
 *   - the keys of the frame strip (KEYMAP_STRIP: Shift+Left / Right, Ctrl+Shift+C, Ctrl+Shift+V) are bound on the
 *     strip, as the canvas keys are on the canvas, and app_press_key routes them by the widget given; so are the keys
 *     of the Tables workspace's attack rows table (KEYMAP_TABLE: Ctrl+A, Ctrl+C, Ctrl+V), on its view;
 *   - the table's commands are app_cannot.c's app_cmd_* where a command needs the Move workspace or a selection (it
 *     says why and offers the way instead of acting), and each key takes away the way button offered before it
 *     (app_cannot_clear) before its command runs. */
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "key_actions.h"
#include "keymap.h"

typedef void (*KeyActionFn)(App *app);

struct KeyBindCtx {
    App *app;
    const KeymapKey *key;
};

/* ---- action table (_key_actions, app.py:632-671) ---- */

static void act_reload(App *app)
{
    app_reload_character(app);
}

static void act_save(App *app)
{
    app_save_all(app);
}

static void act_pane_next(App *app)
{
    app_cycle_pane(app, 1);
}

static void act_pane_prev(App *app)
{
    app_cycle_pane(app, -1);
}

/* Shift+Left / Shift+Right on the strip: the keysym says which way */
static void act_strip_extend(App *app)
{
    app_cmd_strip_extend(app, !strcmp(app->key_ctx_keysym, "Left") ? -1 : 1);
}

static void act_ws_1(App *app)
{
    key_workspace(app, 1);
}

static void act_ws_2(App *app)
{
    key_workspace(app, 2);
}

static void act_ws_3(App *app)
{
    key_workspace(app, 3);
}

static void act_ws_4(App *app)
{
    key_workspace(app, 4);
}

static void act_ws_5(App *app)
{
    key_workspace(app, 5);
}

static void act_ws_6(App *app)
{
    key_workspace(app, 6);
}

static const struct {
    const char *id;
    KeyActionFn fn;
} KEY_ACTIONS[] = {
    {"undo", app_undo},
    {"redo", app_redo},
    {"redo_alt", app_redo},
    {"save", act_save},
    {"test_game", app_test_in_game},
    {"test_game_alt", app_test_in_game},
    {"push_edits", app_push_edits},
    {"pane_next", act_pane_next},
    {"pane_prev", act_pane_prev},
    {"play", app_cmd_play},
    {"frame_back", app_cmd_frame_back},
    {"frame_fwd", app_cmd_frame_fwd},
    {"frame_first", app_cmd_frame_first},
    {"frame_last", app_cmd_frame_last},
    {"state_prev", app_cmd_state_prev},
    {"state_next", app_cmd_state_next},
    {"reload", act_reload},
    {"rebuild", app_on_rebuild_exe},
    {"measure", app_measure_movelist},
    {"measure_whole", app_measure_whole_character},
    {"dup_frame", app_cmd_dup_frame},
    {"del_frame", app_cmd_del_frame},
    {"find", key_find},
    {"goto", key_goto},
    {"attack_goto", app_cmd_attack_goto},
    {"insp_next", app_key_inspector_next},
    {"insp_prev", app_key_inspector_prev},
    {"help", key_help},
    {"tree_pick", app_cmd_tree_pick},
    {"tree_fold", app_cmd_tree_fold},
    {"tree_unfold", app_cmd_tree_unfold},
    {"box_next", app_cmd_box_next},
    {"box_prev", app_cmd_box_prev},
    {"box_move", app_cmd_box_move_key},
    {"box_resize", app_cmd_box_resize_key},
    {"box_delete", app_cmd_box_delete},
    {"box_add", app_cmd_box_add},
    {"layer_toggle", app_cmd_layer_key},
    {"zoom_in", app_cmd_zoom_in},
    {"zoom_out", app_cmd_zoom_out},
    {"center", app_cmd_center},
    {"strip_extend", act_strip_extend},
    {"copy_boxes", app_cmd_copy_boxes},
    {"paste_boxes", app_cmd_paste_boxes},
    {"attack_select_all", app_cmd_attack_select_all},
    {"attack_copy", app_cmd_attack_copy},
    {"attack_paste", app_cmd_attack_paste},
    {"ws_1", act_ws_1},
    {"ws_2", act_ws_2},
    {"ws_3", act_ws_3},
    {"ws_4", act_ws_4},
    {"ws_5", act_ws_5},
    {"ws_6", act_ws_6},
};

#define N_KEY_ACTIONS (sizeof(KEY_ACTIONS) / sizeof(KEY_ACTIONS[0]))

/* _CLASS_OVERRIDES (app.py:676-682) */
static const char *const FIELD_CLASSES[] = {"Entry", "TEntry", "Spinbox", "TSpinbox", "TCombobox", "Text"};
static const char *const INSP_CLASSES[] = {"Text", "TNotebook"};

static const char *const *class_overrides(const char *key_id, size_t *n)
{
    if (!strcmp(key_id, "find") || !strcmp(key_id, "goto") || !strcmp(key_id, "rebuild") ||
        !strcmp(key_id, "test_game")) {
        *n = sizeof(FIELD_CLASSES) / sizeof(FIELD_CLASSES[0]);
        return FIELD_CLASSES;
    }
    if (!strcmp(key_id, "insp_next") || !strcmp(key_id, "insp_prev")) {
        *n = sizeof(INSP_CLASSES) / sizeof(INSP_CLASSES[0]);
        return INSP_CLASSES;
    }
    *n = 0;
    return NULL;
}

static const char *tree_target(const App *app)
{
    return app->move_tree ? move_tree_view_view(app->move_tree) : NULL;
}

/* A scope bound on one widget (the tree, the canvas, the strip, the attack rows table) */
static bool widget_scope(KeymapScope scope)
{
    return scope == KEYMAP_CANVAS || scope == KEYMAP_TREE || scope == KEYMAP_STRIP || scope == KEYMAP_TABLE;
}

static const char *table_target(const App *app)
{
    return app->attack_table ? movelist_table_view(app->attack_table) : NULL;
}

/* ---- key dispatch (_widget_class, _on_key_event, press_key; app.py:727-767) ---- */

static const char *widget_class(Tkc *tk, const char *widget)
{
    if (!widget || !*widget) return NULL;
    return TKC_TRY(tk, "winfo", "class", widget) ? tkc_result(tk) : NULL;
}

static bool key_has_control_seq(const KeymapKey *key)
{
    for (size_t i = 0; i < key->n_seqs; i++) {
        if (strstr(key->seqs[i], "Control") != NULL) return true;
    }
    return false;
}

static bool on_key_event(App *app, const TkcEvent *ev, const KeymapKey *key)
{
    if (!keymap_applies(key, widget_class(app->tk, ev->widget))) return false;
    unsigned st = ev->state;
    if (widget_scope(key->scope) && (st & 0x4u) && !key_has_control_seq(key))
        return false;
    SmapVal v;
    if (!smap_get(&app->key_handlers, key->id, &v)) return false;
    if (v.i < 0 || (size_t)v.i >= N_KEY_ACTIONS) return false;
    KeyActionFn fn = KEY_ACTIONS[v.i].fn;
    if (!fn) return false;

    const char *ks = ev->keysym ? ev->keysym : "";
    snprintf(app->key_ctx_buf, sizeof app->key_ctx_buf, "%s", ks);
    app->key_ctx_keysym = app->key_ctx_buf;
    app->key_ctx_state = st;
    app_cannot_clear(app); /* a new command: the way offered for the last one goes */
    fn(app);
    app->key_ctx_keysym = "";
    app->key_ctx_state = 0;
    return true;
}

static bool on_bound_key(void *ctx, const TkcEvent *ev)
{
    struct KeyBindCtx *kb = ctx;
    return on_key_event(kb->app, ev, kb->key);
}

/* ---- TCombobox <Up>/<Down> (_step_combobox; app.py:701-725) ---- */

static bool step_combobox(App *app, const TkcEvent *ev, int delta)
{
    Tkc *tk = app->tk;
    const char *w = ev->widget;
    if (!w || !*w) return false;
    if (!TKC_TRY(tk, "winfo", "class", w) || strcmp(tkc_result(tk), "TCombobox") != 0) return false;
    if (TKC_TRY(tk, "ttk::combobox::PopdownWindow", w)) {
        char *popdown = util_xstrdup(tkc_result(tk));
        int64_t mapped = 0;
        bool open = TKC_TRY(tk, "winfo", "ismapped", popdown) && tkc_result_int(tk, &mapped) && mapped != 0;
        free(popdown);
        if (open) return false; /* let open dropdown navigate normally */
    }
    if (!TKC_TRY(tk, w, "cget", "-values")) return true;
    StrList vals = tkc_result_list(tk);
    size_t n = vals.n;
    strlist_free(&vals);
    if (n == 0) return true;
    int64_t cur = -1;
    if (!TKC_TRY(tk, w, "current") || !tkc_result_int(tk, &cur)) cur = -1;
    int64_t nxt;
    if (cur < 0) {
        nxt = 0;
    } else {
        nxt = cur + delta;
        if (nxt < 0) nxt = 0;
        if ((size_t)nxt >= n) nxt = (int64_t)n - 1;
    }
    if (nxt != cur) {
        char ibuf[32];
        snprintf(ibuf, sizeof ibuf, "%lld", (long long)nxt);
        TKC(tk, w, "current", ibuf);
        TKC(tk, "event", "generate", w, "<<ComboboxSelected>>");
    }
    return true;
}

static bool on_combobox_up(void *ctx, const TkcEvent *ev)
{
    return step_combobox(ctx, ev, -1);
}

static bool on_combobox_down(void *ctx, const TkcEvent *ev)
{
    return step_combobox(ctx, ev, 1);
}

/* ---- _bind_shortcuts (app.py:684-725) ---- */

void app_bind_shortcuts(App *app)
{
    if (app->key_binds) return; /* scoped bindings append to each widget's other bindings */
    Tkc *tk = app->tk;
    smap_free(&app->key_handlers);
    smap_init(&app->key_handlers);
    for (size_t i = 0; i < N_KEY_ACTIONS; i++) smap_set(&app->key_handlers, KEY_ACTIONS[i].id, smap_val_i((int64_t)i));

    app->key_binds = util_xcalloc(KEYMAP_N_KEYS, sizeof *app->key_binds);

    const char *canvas_w = app->canvas;
    const char *tree_w = tree_target(app);

    for (size_t i = 0; i < KEYMAP_N_KEYS; i++) {
        const KeymapKey *key = &KEYMAP_KEYS[i];
        if (!smap_get(&app->key_handlers, key->id, NULL)) continue;
        app->key_binds[i].app = app;
        app->key_binds[i].key = key;

        if (widget_scope(key->scope)) {
            const char *widget = key->scope == KEYMAP_CANVAS  ? canvas_w
                                 : key->scope == KEYMAP_TREE  ? tree_w
                                 : key->scope == KEYMAP_STRIP ? app->timeline
                                                              : table_target(app);
            if (!widget) continue;
            for (size_t s = 0; s < key->n_seqs; s++)
                tkc_bind(tk, widget, key->seqs[s], true, on_bound_key, &app->key_binds[i]);
            continue;
        }

        size_t n_cls = 0;
        const char *const *classes = class_overrides(key->id, &n_cls);
        for (size_t s = 0; s < key->n_seqs; s++) {
            const char *seq = key->seqs[s];
            tkc_bind(tk, "all", seq, false, on_bound_key, &app->key_binds[i]);
            for (size_t c = 0; c < n_cls; c++) tkc_bind(tk, classes[c], seq, false, on_bound_key, &app->key_binds[i]);
        }
    }

    tkc_bind(tk, "TCombobox", "<Up>", false, on_combobox_up, app);
    tkc_bind(tk, "TCombobox", "<Down>", false, on_combobox_down, app);
}

/* True when seq is spec, "<spec>", or "<Key-spec>" */
static bool seq_matches_spec(const char *seq, const char *spec)
{
    if (!strcmp(seq, spec)) return true;
    size_t slen = strlen(spec);
    size_t qlen = strlen(seq);
    if (qlen == slen + 2 && seq[0] == '<' && seq[qlen - 1] == '>' && !memcmp(seq + 1, spec, slen)) return true;
    if (qlen == slen + 6 && !memcmp(seq, "<Key-", 5) && seq[qlen - 1] == '>' && !memcmp(seq + 5, spec, slen))
        return true;
    return false;
}

bool app_press_key(App *app, const char *spec, const char *widget, unsigned state)
{
    if (!spec || !*spec) return false;
    const char *canvas_w = app->canvas;
    const char *tree_w = tree_target(app);
    const char *w = widget ? widget : canvas_w;

    bool has_where = false;
    KeymapScope where = KEYMAP_GLOBAL;
    if (w && canvas_w && !strcmp(w, canvas_w)) {
        has_where = true;
        where = KEYMAP_CANVAS;
    } else if (w && tree_w && !strcmp(w, tree_w)) {
        has_where = true;
        where = KEYMAP_TREE;
    } else if (w && app->timeline && !strcmp(w, app->timeline)) {
        has_where = true;
        where = KEYMAP_STRIP;
    } else if (w && table_target(app) && !strcmp(w, table_target(app))) {
        has_where = true;
        where = KEYMAP_TABLE;
    }

    for (size_t i = 0; i < KEYMAP_N_KEYS; i++) {
        const KeymapKey *key = &KEYMAP_KEYS[i];
        if (!smap_get(&app->key_handlers, key->id, NULL)) continue;
        if (widget_scope(key->scope) && (!has_where || key->scope != where))
            continue;
        for (size_t s = 0; s < key->n_seqs; s++) {
            const char *seq = key->seqs[s];
            if (!seq_matches_spec(seq, spec)) continue;
            char *bare = util_py_strip_chars(seq, "<>");
            StrList parts = util_py_split(bare, "-");
            free(bare);
            unsigned st = state;
            for (size_t p = 0; p + 1 < parts.n; p++) {
                if (!strcmp(parts.v[p], "Shift")) st |= 1u;
                if (!strcmp(parts.v[p], "Control")) st |= 4u;
            }
            TkcEvent ev = {0};
            ev.widget = w ? w : "";
            ev.keysym = parts.n ? parts.v[parts.n - 1] : "";
            ev.state = st;
            bool ran = on_key_event(app, &ev, key);
            strlist_free(&parts);
            return ran;
        }
    }
    return false;
}

/* ---- pane cycling (_panes, _current_pane, _cycle_pane; app.py:769-800) ---- */

typedef struct {
    const char *name;
    const char *box;
    const char *target;
} AppPane;

static void get_panes(const App *app, AppPane out[4])
{
    const char *tree_w = tree_target(app);
    out[0] = (AppPane){"tree", app->pane_tree, tree_w ? tree_w : app->pane_tree};
    out[1] = (AppPane){"canvas", app->pane_centre, app->canvas};
    out[2] = (AppPane){"inspector", app->pane_inspector, app->insp};
    out[3] = (AppPane){"timeline", app->pane_dock, app->timeline};
}

static int current_pane(const App *app, const AppPane panes[4])
{
    Tkc *tk = app->tk;
    if (!TKC_TRY(tk, "focus", "-displayof", ".")) return -1;
    char *cur = util_xstrdup(tkc_result(tk));
    int found = -1;
    while (*cur) {
        for (int i = 0; i < 4; i++) {
            if (panes[i].box && !strcmp(cur, panes[i].box)) {
                found = i;
                break;
            }
        }
        if (found >= 0 || !strcmp(cur, ".")) break;
        if (!TKC_TRY(tk, "winfo", "parent", cur)) break;
        char *parent = util_xstrdup(tkc_result(tk));
        free(cur);
        cur = parent;
    }
    free(cur);
    return found;
}

void app_cycle_pane(App *app, int delta)
{
    Tkc *tk = app->tk;
    AppPane panes[4];
    get_panes(app, panes);
    if (app->workspaces && app->ws_move && TKC_TRY(tk, app->workspaces, "select") &&
        strcmp(tkc_result(tk), app->ws_move) != 0) {
        TKC(tk, app->workspaces, "select", app->ws_move);
        if (panes[0].target) TKC(tk, "focus", panes[0].target);
        return;
    }
    int cur = current_pane(app, panes);
    int nxt = cur < 0 ? 0 : ((cur + delta) % 4 + 4) % 4;
    if (panes[nxt].target) TKC(tk, "focus", panes[nxt].target);
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Focus: %s pane.", panes[nxt].name);
    app_set_status(app, sb.s);
    sb_free(&sb);
}

/* ---- state stepping (_step_state; app.py:802-820) ---- */

static int find_ref(const SgRefVec *refs, int64_t group, int64_t anim)
{
    for (size_t i = 0; i < refs->n; i++) {
        if (refs->v[i].group == group && refs->v[i].anim == anim) return (int)i;
    }
    return -1;
}

void app_step_state(App *app, int delta)
{
    if (!app->char_data || !app->current_action) return;
    int64_t cur_g = app->current_action->group;
    int64_t cur_a = app->current_action->anim_idx;
    SgRefVec refs = {0};

    if (app->current_move) {
        int air = editor_data_move_air(app->current_move, app->current_editor_move, NULL);
        const char *vkey = app->current_version_key ? app->current_version_key : "*";
        McStatePtrs states = move_catalog_move_states_for(app->current_move, vkey, air, true);
        if (states.n > 0) {
            for (size_t i = 0; i < states.n; i++) {
                SgRef r = {states.v[i]->group, states.v[i]->anim};
                VEC_PUSH(&refs, r);
            }
        } else {
            for (size_t i = 0; i < app->current_move->states.n; i++) {
                SgRef r = {app->current_move->states.v[i]->group, app->current_move->states.v[i]->anim};
                VEC_PUSH(&refs, r);
            }
        }
        VEC_FREE(&states);
    } else if (app->current_editor_move) {
        for (size_t i = 0; i < app->current_editor_move->states.n; i++) {
            SgRef r = {app->current_editor_move->states.v[i].group, app->current_editor_move->states.v[i].anim};
            VEC_PUSH(&refs, r);
        }
    }

    int pos = find_ref(&refs, cur_g, cur_a);
    if (pos < 0) {
        refs.n = 0;
        for (size_t i = 0; i < app->filtered_actions.n; i++) {
            SgRef r = {app->filtered_actions.v[i]->group, app->filtered_actions.v[i]->anim_idx};
            VEC_PUSH(&refs, r);
        }
        pos = find_ref(&refs, cur_g, cur_a);
    }
    if (pos < 0) {
        VEC_FREE(&refs);
        return;
    }

    int64_t nxt_idx = (int64_t)pos + delta;
    if (nxt_idx < 0) nxt_idx = 0;
    if ((size_t)nxt_idx >= refs.n) nxt_idx = (int64_t)refs.n - 1;
    int64_t nxt_g = refs.v[nxt_idx].group;
    int64_t nxt_a = refs.v[nxt_idx].anim;
    VEC_FREE(&refs);

    if (nxt_g != cur_g || nxt_a != cur_a)
        app_jump_to_state(app, nxt_g, nxt_a, tkc_var_get_bool(app->tk, app->var_sync_action_hit));
}

void app_keys_free(App *app)
{
    free(app->key_binds);
    app->key_binds = NULL;
    app->key_ctx_keysym = "";
    app->key_ctx_state = 0;
}
