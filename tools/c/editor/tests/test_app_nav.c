/* Suite app_nav: loading a character and the navigation (editor/app_nav.c: app.py:2287-2715 and 2854-2921, with
 * 1095-1126, 1308-1322, 4400-4405 and 4768-4770). The cases ported from tools/move_editor/test_editor.py
 * (MoveEditorVerificationTests) and test_catalog_forms.py (EditorStanceTests) keep the Python's names. Every case
 * checks the model (app->current_*, the choice models and the Tk variables app_nav sets), not what other sections
 * draw, so it does not depend on how those sections draw. Real characters are loaded read only; the source
 * stage mirrors go under test_tmp(). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "c_data.h"
#include "editor_data.h"
#include "move_catalog.h"
#include "pyjson.h"
#include "src_stage.h"
#include "test.h"
#include "tkc.h"
#include "util.h"

void suite_app_nav(void);

#define R(...) (TKC(tk, __VA_ARGS__), tkc_result(tk)) /* one command, its result */

/* The message boxes: every case answers them here, none is shown */
typedef struct {
    int count;
    TkcMsgKind kind;
    char title[128], msg[512];
    TkcMsgResult reply;
} MsgLog;
static MsgLog msgs;

static TkcMsgResult msg_hook(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *msg)
{
    MsgLog *log = ctx;
    (void)parent;
    log->count++;
    log->kind = kind;
    snprintf(log->title, sizeof log->title, "%s", title ? title : "");
    snprintf(log->msg, sizeof log->msg, "%s", msg ? msg : "");
    return log->reply;
}

/* every case answers the message boxes here: a fresh log, "No" for the answer */
static void use_msg_log(Tkc *tk)
{
    memset(&msgs, 0, sizeof msgs);
    msgs.reply = TKC_MSG_NO;
    tkc_set_msg_hook(tk, msg_hook, &msgs);
}

/* The shared editor (app_test.h, "one editor per suite"), on character id (Ryu unless the case says otherwise): a
 * case that only reads, picks or edits and gives the editor back with close_all costs no open and no load. */
#define OPEN_ON(tk, app, id)                    \
    App *app = app_test_shared_get(id);         \
    CHECK(app != NULL);                         \
    if (!app) return;                           \
    Tkc *tk = app->tk;                          \
    use_msg_log(tk)

#define OPEN(tk, app) OPEN_ON(tk, app, 0x00)

/* A private editor with its own Tkc: for a case about a failed load, where the editor may be left in a state the
 * shared one must not inherit. */
static int errors; /* dies inside callbacks: none is expected */

#define OPEN_PRIVATE_WITH(tk, app, start)       \
    Tkc *tk = app_test_open_tk(&errors);        \
    if (!tk) {                                  \
        CHECK(0);                               \
        return;                                 \
    }                                           \
    use_msg_log(tk);                            \
    App *app = (start)

#define OPEN_PRIVATE(tk, app) OPEN_PRIVATE_WITH(tk, app, app_test_open_app(tk))

/* the end of a case: the shared editor goes back to the loaded state, a private one is closed in order (root, App, Tk) */
static void close_all(Tkc *tk, App *app)
{
    (void)tk;
    if (app == app_test_shared_state()->app) app_test_shared_end();
    else app_test_close(app, &errors);
}

/* a check the rest of the case needs: on failure the case ends */
#define REQUIRE(tk, app, cond)  \
    do {                        \
        bool ok_ = (cond);      \
        CHECK(ok_ && #cond);    \
        if (!ok_) {             \
            close_all(tk, app); \
            return;             \
        }                       \
    } while (0)

/* a character loaded without the unsaved prompt (prompt_dirty=False); a failure prints the status line */
#define LOAD(tk, app, id)                                                                   \
    do {                                                                                    \
        bool loaded_ = app_load_char(app, id, false);                                       \
        if (!loaded_) fprintf(stderr, "app_nav: %s\n", tkc_var_get(tk, app->var_status));   \
        REQUIRE(tk, app, loaded_);                                                          \
    } while (0)

static const char *s0(const char *s)
{
    return s ? s : "";
}

static void check_action(int line, const App *app, int64_t group, int64_t anim)
{
    test_check(__FILE__, line, app->current_action != NULL, "app->current_action != NULL");
    if (!app->current_action) return;
    test_check_int(__FILE__, line, app->current_action->group, group, "current_action->group", "group");
    test_check_int(__FILE__, line, app->current_action->anim_idx, anim, "current_action->anim_idx", "anim");
}
#define CHECK_ACTION(app, g, a) check_action(__LINE__, (app), (g), (a))

static bool action_is(const App *app, int64_t group, int64_t anim)
{
    return app->current_action && app->current_action->group == group && app->current_action->anim_idx == anim;
}

static const ActionEntry *find_act(const App *app, int64_t group, int64_t anim)
{
    for (size_t i = 0; i < app->char_data->actions.n; i++)
        if (app->char_data->actions.v[i].group == group && app->char_data->actions.v[i].anim_idx == anim)
            return &app->char_data->actions.v[i];
    return NULL;
}

static bool refs_have(const McStatePtrs *v, int64_t group, int64_t anim)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i]->group == group && v->v[i]->anim == anim) return true;
    return false;
}

static void set_vkey(App *app, const char *k)
{
    free(app->current_version_key);
    app->current_version_key = util_xstrdup(k);
}

/* pick_move: select the first Move dropdown entry whose EdMove fields equal the ones given */
typedef struct {
    const char *category, *catalog_key, *vkey, *label, *input, *move_id;
} Want;

static bool want_eq(const char *want, const char *have)
{
    return !want || !strcmp(want, s0(have));
}

static const EdMove *pick_move(App *app, Want w, int line)
{
    for (size_t i = 0; i < app->move_dd.n; i++) {
        const AppMoveDdRow *r = &app->move_dd.v[i];
        if (strcmp(r->kind, "move")) continue;
        const EdMove *m = r->em;
        if (want_eq(w.category, m->category) && want_eq(w.catalog_key, m->catalog_key) && want_eq(w.vkey, m->vkey) &&
            want_eq(w.label, m->label) && want_eq(w.input, m->input) && want_eq(w.move_id, m->move_id)) {
            choice_model_set_current(&app->cb_move, (int)i);
            app_on_move_selected(app);
            return m;
        }
    }
    fprintf(stderr, "app_nav: no Move dropdown entry for %s %s %s %s %s\n", s0(w.category), s0(w.catalog_key),
            s0(w.vkey), s0(w.label), s0(w.input));
    test_check(__FILE__, line, 0, "a Move dropdown entry");
    return NULL;
}
#define PICK(app, ...) pick_move((app), (Want){__VA_ARGS__}, __LINE__)

/* _headers: the "head" rows of the Move dropdown */
static StrList headers(const App *app)
{
    StrList l = {0};
    for (size_t i = 0; i < app->move_dd.n; i++)
        if (!strcmp(app->move_dd.v[i].kind, "head")) strlist_push(&l, app->move_dd.v[i].head);
    return l;
}

static int index_of(const StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s)) return (int)i;
    return -1;
}

/* _pick: the editor move with that form, catalog key and version, picked */
static const EdMove *pick_em(App *app, const char *form, const char *key, const char *vkey)
{
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        const EdMove *m = &app->editor_moves.v[i];
        if (!strcmp(s0(m->catalog_key), key) && !strcmp(s0(m->vkey), vkey) && m->form && !strcmp(m->form, form)) {
            app_pick_editor_move(app, m);
            return m;
        }
    }
    CHECK(!"an editor move of that form, key and version");
    return NULL;
}

/* _select_other: the catalog move `key` of the "Other" rows, selected while its form reads `form` (NULL: None) */
static const McMove *select_other(App *app, const char *key, const char *form)
{
    for (size_t i = 0; i < app->move_dd.n; i++) {
        const AppMoveDdRow *r = &app->move_dd.v[i];
        if (strcmp(r->kind, "other") || strcmp(s0(r->mv->key), key)) continue;
        McMove *mv = (McMove *)r->mv; /* the Python's mock.patch.object(mv, "form", form) */
        char *saved = mv->form, buf[32];
        snprintf(buf, sizeof buf, "%s", s0(form));
        mv->form = form ? buf : NULL;
        choice_model_set_current(&app->cb_move, (int)i);
        app_on_move_selected(app);
        mv->form = saved;
        return mv;
    }
    CHECK(!"an Other row with that key");
    return NULL;
}

static int64_t cb_form_current(Tkc *tk, App *app)
{
    TKC(tk, app->cb_form, "current");
    int64_t v = -2;
    CHECK(tkc_result_int(tk, &v));
    return v;
}

static void check_areas(int line, const App *app, const char *want)
{
    StrList a = app_unsaved_areas(app);
    char *got = strlist_join(&a, ", ");
    test_check_str(__FILE__, line, got, want, "app_unsaved_areas", want);
    free(got);
    strlist_free(&a);
}
#define CHECK_AREAS(app, want) check_areas(__LINE__, (app), (want))

/* ---- load_char ---- */

/* A load fills the model, selects standing idle and says what it loaded */
static void test_load_char_fills_the_model(void)
{
    OPEN(tk, app);
    LOAD(tk, app, 0x00); /* the load is the subject: Ryu again, whatever the editor showed */
    CHECK_INT_EQ(app->char_id, 0);
    char *label = app_char_label(0);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), label);
    REQUIRE(tk, app, app->char_data && app->char_catalog && app->src_stage);
    char want[256];
    snprintf(want, sizeof want, "Loaded %s (%lld animations/states, %lld moves)", label,
             (long long)app->char_data->actions.n, (long long)app->char_catalog->moves.n);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_char), label);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_dirty), "No unsaved changes");
    free(label);
    CHECK_INT_EQ(app->acts_meta.n, app->char_data->actions.n);
    CHECK(app->overrides && app->overrides_saved && app->overrides != app->overrides_saved);
    CHECK(!app_overrides_dirty(app));
    CHECK(app->src_stage->mirror != NULL);
    char *dat = util_path_join(test_root(), "ports/build-dist/disc/PL00_DAT.BIN");
    CHECK_INT_EQ(app->pl_archive != NULL, util_file_exists(dat));
    free(dat);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_category), "All Categories");
    CHECK_ACTION(app, 0, 0);
    CHECK_INT_EQ(choice_model_count(&app->cb_action), app->action_rows.n);
    CHECK(app->filtered_actions.n > 0 && app->filtered_actions.n <= app->char_data->actions.n);
    CHECK_INT_EQ(choice_model_count(&app->cb_atck), app->char_data->hit_data.n);
    CHECK_INT_EQ(choice_model_count(&app->cb_move), app->move_dd.n);
    CHECK(!app->dirty_data && !app->dirty_src_c && !app->bounce_dirty);
    CHECK(!app->cancel_dirty && !app->normal_whiff_dirty);
    CHECK(app->no_active_hit_data); /* standing idle has no hit row: Sync finds none */
    CHECK(strstr(tkc_var_get(tk, app->var_hd_summary), "No Attack Hitbox on ") != NULL);
    CHECK_INT_EQ(app->undo_stack.n, 0);
    /* a second character replaces the first */
    LOAD(tk, app, 0x01);
    CHECK_INT_EQ(app->char_id, 1);
    label = app_char_label(1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), label);
    snprintf(want, sizeof want, "Loaded %s (", label);
    CHECK(!strncmp(tkc_var_get(tk, app->var_status), want, strlen(want)));
    free(label);
    CHECK_INT_EQ(app->acts_meta.n, app->char_data->actions.n);
    close_all(tk, app);
}

/* What the load keeps an eye on before it changes anything */
typedef struct {
    int char_id;
    CharSourceData *cd;
    McCatalog *cat;
    SrcStage *stage;
    PyJson *ov;
    const EdMove *moves;
    const ActionEntry *act;
    char var_char[64];
} Kept;

static Kept keep(Tkc *tk, const App *app)
{
    Kept k = {app->char_id, app->char_data, app->char_catalog, app->src_stage, app->overrides, app->editor_moves.v,
              app->current_action, {0}};
    snprintf(k.var_char, sizeof k.var_char, "%s", tkc_var_get(tk, app->var_char));
    return k;
}

static void check_kept(int line, Tkc *tk, const App *app, const Kept *k, int failed_id)
{
    test_check_int(__FILE__, line, app->char_id, k->char_id, "char_id", "the old char_id");
    test_check(__FILE__, line, app->char_data == k->cd, "char_data kept");
    test_check(__FILE__, line, app->char_catalog == k->cat, "char_catalog kept");
    test_check(__FILE__, line, app->src_stage == k->stage, "src_stage kept");
    test_check(__FILE__, line, app->overrides == k->ov, "overrides kept");
    test_check(__FILE__, line, app->editor_moves.v == k->moves, "editor_moves kept");
    test_check(__FILE__, line, app->current_action == k->act, "current_action kept");
    test_check_str(__FILE__, line, tkc_var_get(tk, app->var_char), k->var_char, "var_char", "the old var_char");
    char *label = app_char_label(failed_id), want[96];
    snprintf(want, sizeof want, "Could not load %s: ", label);
    free(label);
    const char *st = tkc_var_get(tk, app->var_status);
    test_check(__FILE__, line, !strncmp(st, want, strlen(want)) && strlen(st) > strlen(want),
               "the Could not load status");
}
#define CHECK_KEPT(tk, app, k, id) check_kept(__LINE__, (tk), (app), (k), (id))

/* A load that fails, or dies, at its first read or at its last one leaves the old character whole */
static void test_a_failed_load_keeps_the_old_character(void)
{
    OPEN_PRIVATE(tk, app); /* a deliberately failed load: the editor is not handed on */
    Kept k = keep(tk, app);
    /* no such character: load_character fails */
    CHECK(!app_load_char(app, -1, false));
    CHECK_KEPT(tk, app, &k, -1);
    /* include/pl01_def.h holds a byte above 0x7f: the reader dies */
    char *root = util_path_join(test_tmp(), "app_nav_bad_root"), *inc = util_path_join(root, "include");
    char *hdr = util_path_join(inc, "pl01_def.h");
    CHECK(util_mkdirs(inc));
    CHECK(util_write_text(hdr, "#define X 1 /* \xc3\xa9 */\n"));
    char *real_root = app->repo_root;
    app->repo_root = root;
    CHECK(!app_load_char(app, 0x01, false));
    app->repo_root = real_root;
    CHECK_KEPT(tk, app, &k, 0x01);
    CHECK(strstr(tkc_var_get(tk, app->var_status), "holds a byte above 0x7f") != NULL);
    free(hdr);
    free(inc);
    free(root);
    /* the source stage has no folder to go to: everything else was read */
    char *gone = util_path_join(test_tmp(), "app_nav_no_such_folder/sub");
    CHECK(!util_file_exists(gone));
    src_stage_set_temp_dir(gone);
    CHECK(!app_load_char(app, 0x01, false));
    src_stage_set_temp_dir(test_tmp());
    free(gone);
    CHECK_KEPT(tk, app, &k, 0x01);
    CHECK_ACTION(app, 0, 0);
    CHECK_INT_EQ(choice_model_count(&app->cb_atck), app->char_data->hit_data.n);
    /* a later load works */
    LOAD(tk, app, 0x01);
    CHECK_INT_EQ(app->char_id, 1);
    CHECK(app->char_data != k.cd);
    close_all(tk, app);
}

/* test_editor.py MoveEditorVerificationTests.test_33_unsaved_override_edits_count_as_unsaved */
static void test_33_unsaved_override_edits_count_as_unsaved(void)
{
    OPEN_ON(tk, app, 0x00);
    PyJson *traits = pyjson_new_array();
    pyjson_arr_append(traits, pyjson_new_cstr("Changed in memory"));
    pyjson_obj_set(app->overrides, "traits", traits);
    CHECK(app_overrides_dirty(app));
    msgs.reply = TKC_MSG_NO;
    CHECK(!app_load_char(app, 0x01, true));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title, "Unsaved Changes");
    CHECK_INT_EQ(app->char_id, 0); /* declined: still on the first character */
    pyjson_free(app->overrides);
    app->overrides = pyjson_copy(app->overrides_saved);
    CHECK(!app_overrides_dirty(app));
    close_all(tk, app);
}

/* load_char's askyesno: No (and a hook's Cancel) keeps the character and its edits, Yes discards them */
static void test_the_unsaved_prompt(void)
{
    OPEN_ON(tk, app, 0x00);
    char *label0 = app_char_label(0);
    app->dirty_data = true;
    const TkcMsgResult replies[] = {TKC_MSG_NO, TKC_MSG_CANCEL};
    for (size_t i = 0; i < 2; i++) {
        memset(&msgs, 0, sizeof msgs);
        msgs.reply = replies[i];
        tkc_var_set(tk, app->var_char, "01: something else");
        CHECK(!app_load_char(app, 0x01, true));
        CHECK_INT_EQ(msgs.count, 1);
        CHECK_INT_EQ(msgs.kind, TKC_MSG_YESNO);
        CHECK_STR_EQ(msgs.title, "Unsaved Changes");
        app_test_check_prompt(msgs.msg, "You have unsaved changes. Discard and switch character?");
        CHECK_INT_EQ(app->char_id, 0);
        CHECK(app->dirty_data);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_char), label0); /* the character box is put back */
    }
    /* without prompt_dirty there is no question */
    memset(&msgs, 0, sizeof msgs);
    msgs.reply = TKC_MSG_NO;
    LOAD(tk, app, 0x00);
    CHECK_INT_EQ(msgs.count, 0);
    CHECK(!app->dirty_data);
    /* nothing unsaved: no question either */
    CHECK(app_load_char(app, 0x01, true));
    CHECK_INT_EQ(msgs.count, 0);
    CHECK_INT_EQ(app->char_id, 1);
    /* Yes discards */
    app->dirty_src_c = true;
    msgs.reply = TKC_MSG_YES;
    CHECK(app_load_char(app, 0x00, true));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_INT_EQ(app->char_id, 0);
    CHECK(!app->dirty_src_c);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), label0);
    free(label0);
    close_all(tk, app);
}

/* _on_char_selected: the box's hex number before ':' loads that character (with the prompt) */
static void test_on_char_selected(void)
{
    OPEN_ON(tk, app, 0x01); /* the box names another character than the one shown: selecting it loads it */
    char *label = app_char_label(0);
    tkc_var_set(tk, app->var_char, label);
    app_on_char_selected(app);
    free(label);
    REQUIRE(tk, app, app->char_data != NULL);
    CHECK_INT_EQ(app->char_id, 0);
    CharSourceData *cd = app->char_data;
    app_on_char_selected(app); /* loaded: nothing to do */
    CHECK(app->char_data == cd);
    tkc_var_set(tk, app->var_char, "zz: nobody"); /* int() refuses it */
    app_on_char_selected(app);
    CHECK(app->char_data == cd);
    tkc_var_set(tk, app->var_char, "");
    app_on_char_selected(app);
    CHECK(app->char_data == cd);
    label = app_char_label(1);
    tkc_var_set(tk, app->var_char, label);
    app_on_char_selected(app);
    CHECK_INT_EQ(app->char_id, 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), label);
    free(label);
    close_all(tk, app);
}

/* ---- forms and palette ---- */

/* test_editor.py MoveEditorVerificationTests.test_38_form_selector_exists_only_for_characters_with_forms */
static void test_38_form_selector_exists_only_for_characters_with_forms(void)
{
    OPEN_ON(tk, app, 0x00); /* Ryu */
    CHECK_STR_EQ(R("winfo", "manager", app->frm_form), "");
    LOAD(tk, app, 0x22); /* Sakura */
    CHECK_STR_EQ(R("winfo", "manager", app->frm_form), "pack");
    const char *forms[] = {"Sakura", "Dark Sakura"};
    char *want = tkc_list(forms, 2);
    CHECK_STR_EQ(R(app->cb_form, "cget", "-values"), want);
    free(want);
    CHECK_INT_EQ(app->form_idx, 0);
    TKC(tk, app->cb_form, "current", "1");
    app_on_form_selected(app);
    CHECK_INT_EQ(app->form_idx, 1);
    LOAD(tk, app, 0x00);
    CHECK_INT_EQ(app->form_idx, 0);
    CHECK_STR_EQ(R("winfo", "manager", app->frm_form), "");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_form), "");
    close_all(tk, app);
}

/* set_form clamps; the palette box sets palette_idx; a NULL widget path is skipped */
static void test_set_form_palette_and_missing_widgets(void)
{
    OPEN_ON(tk, app, 0x22);
    app_set_form(app, 7);
    CHECK_INT_EQ(app->form_idx, 1);
    CHECK_INT_EQ(cb_form_current(tk, app), 1);
    app_set_form(app, -3);
    CHECK_INT_EQ(app->form_idx, 0);
    CHECK_INT_EQ(cb_form_current(tk, app), 0);
    TKC(tk, app->cb_pal, "current", "3");
    app_on_palette_selected(app);
    CHECK_INT_EQ(app->palette_idx, 3);
    const char *cb_form = app->cb_form, *frm_form = app->frm_form, *cb_pal = app->cb_pal;
    app->cb_form = app->frm_form = app->cb_pal = NULL;
    LOAD(tk, app, 0x22);
    CHECK_INT_EQ(app->form_idx, 0);
    app_set_form(app, 1);
    CHECK_INT_EQ(app->form_idx, 1);
    app_on_form_selected(app);
    app_on_palette_selected(app);
    CHECK_INT_EQ(app->form_idx, 1);
    CHECK_INT_EQ(app->palette_idx, 3);
    LOAD(tk, app, 0x00);
    app->cb_form = cb_form;
    app->frm_form = frm_form;
    app->cb_pal = cb_pal;
    app_set_form(app, 1); /* Ryu has no forms */
    CHECK_INT_EQ(app->form_idx, 0);
    app->palette_idx = 0; /* the palette the box had before the case */
    close_all(tk, app);
}

static void test_40_picking_a_dark_move_switches_the_form_selector_and_the_palette(void)
{
    OPEN_ON(tk, app, 0x22);
    CHECK_INT_EQ(app->form_idx, 0);
    REQUIRE(tk, app, pick_em(app, "dark", "sp_hadou@dark", "LP") != NULL); /* 236+LP, states 21:45..48 */
    CHECK_INT_EQ(app->form_idx, 1);
    CHECK_INT_EQ(cb_form_current(tk, app), 1);
    close_all(tk, app);
}

static void test_41_picking_a_normal_move_switches_back_to_the_normal_form(void)
{
    OPEN_ON(tk, app, 0x22);
    REQUIRE(tk, app, pick_em(app, "dark", "sp_hadou@dark", "LP") != NULL);
    CHECK_INT_EQ(app->form_idx, 1);
    REQUIRE(tk, app, pick_em(app, "normal", "sp_hadou", "LP") != NULL); /* 214+LP */
    CHECK_INT_EQ(app->form_idx, 0);
    CHECK_INT_EQ(cb_form_current(tk, app), 0);
    close_all(tk, app);
}

static void test_42_a_shared_move_leaves_the_form_where_it_is_and_a_manual_pick_still_works(void)
{
    OPEN_ON(tk, app, 0x22);
    const EdMove *shared = NULL;
    for (size_t i = 0; i < app->editor_moves.n && !shared; i++)
        if (!app->editor_moves.v[i].form_index.present && app->editor_moves.v[i].states.n)
            shared = &app->editor_moves.v[i];
    REQUIRE(tk, app, shared != NULL);
    for (int start = 0; start < 2; start++) {
        app_set_form(app, start);
        app_pick_editor_move(app, shared);
        CHECK_INT_EQ(app->form_idx, start);
    }
    TKC(tk, app->cb_form, "current", "0"); /* a manual pick after a dark move wins until the next move is selected */
    REQUIRE(tk, app, pick_em(app, "dark", "sp_hadou@dark", "LP") != NULL);
    TKC(tk, app->cb_form, "current", "0");
    app_on_form_selected(app);
    CHECK_INT_EQ(app->form_idx, 0);
    close_all(tk, app);
}

static void test_43_a_character_without_forms_ignores_the_form_of_a_move(void)
{
    OPEN_ON(tk, app, 0x00);
    bool none = true;
    const EdMove *first = NULL;
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        none = none && !app->editor_moves.v[i].form_index.present;
        if (!first && app->editor_moves.v[i].states.n) first = &app->editor_moves.v[i];
    }
    CHECK(none);
    REQUIRE(tk, app, first != NULL);
    app_pick_editor_move(app, first);
    CHECK_INT_EQ(app->form_idx, 0);
    close_all(tk, app);
}

static void test_44_a_dark_catalog_move_from_other_switches_the_form(void)
{
    OPEN_ON(tk, app, 0x22);
    CHECK_INT_EQ(app->form_idx, 0);
    const McMove *mv = select_other(app, "sp_chouhatsu", "dark");
    REQUIRE(tk, app, mv != NULL);
    CHECK(app->current_move == mv);
    const McForms *forms = app->char_catalog->forms;
    REQUIRE(tk, app, forms != NULL);
    int64_t dark = -1;
    for (size_t i = 0; i < forms->forms.n; i++)
        if (!strcmp(forms->forms.v[i].id, "dark")) dark = (int64_t)i;
    CHECK_INT_EQ(app->form_idx, dark);
    CHECK_INT_EQ(cb_form_current(tk, app), 1);
    REQUIRE(tk, app, select_other(app, "sp_snapback", "normal") != NULL); /* a normal-form move switches back */
    CHECK_INT_EQ(app->form_idx, 0);
    CHECK_INT_EQ(cb_form_current(tk, app), 0);
    close_all(tk, app);
}

static void test_45_a_catalog_move_from_other_without_a_form_leaves_the_selector(void)
{
    OPEN_ON(tk, app, 0x22);
    for (int start = 0; start < 2; start++) {
        app_set_form(app, start);
        REQUIRE(tk, app, select_other(app, "sp_chouhatsu", NULL) != NULL);
        CHECK_INT_EQ(app->form_idx, start);
        CHECK_INT_EQ(cb_form_current(tk, app), start);
    }
    app_set_form(app, 0); /* the selector back on the normal form */
    close_all(tk, app);
}

/* ---- the Action / State list ---- */

/* The category filter, a header row of the list, and a jump out of the filter */
static void test_action_list_category_and_headers(void)
{
    OPEN_ON(tk, app, 0x00);
    tkc_var_set(tk, app->var_category, "21: Specials");
    app_refresh_action_list(app, false);
    REQUIRE(tk, app, app->filtered_actions.n > 0);
    bool all21 = true;
    for (size_t i = 0; i < app->filtered_actions.n; i++) all21 = all21 && app->filtered_actions.v[i]->group == 21;
    CHECK(all21);
    CHECK(app->current_action && app->current_action->group == 21);
    const ActionEntry *act = app->current_action;
    size_t n = app->filtered_actions.n;
    tkc_var_set(tk, app->var_category, "abc: nothing"); /* int() refuses it: nothing changes */
    app_refresh_action_list(app, false);
    CHECK_INT_EQ(app->filtered_actions.n, n);
    CHECK(app->current_action == act);
    tkc_var_set(tk, app->var_category, "21: Specials");
    app_refresh_action_list(app, true); /* keep_current: the selection stays */
    CHECK(app->current_action == act);
    /* a header row is a label: the previous selection comes back */
    int head = -1, mine = -1;
    for (size_t i = 0; i < app->action_rows.n; i++) {
        if (!app->action_rows.v[i].action && head < 0) head = (int)i;
        if (app->action_rows.v[i].action == act) mine = (int)i;
    }
    if (head >= 0) {
        choice_model_set_current(&app->cb_action, head);
        app_on_action_selected(app);
        CHECK(app->current_action == act);
        CHECK_INT_EQ(choice_model_current(&app->cb_action), mine);
    }
    /* a row with an action selects it */
    int other = -1;
    for (size_t i = 0; i < app->action_rows.n && other < 0; i++)
        if (app->action_rows.v[i].action && app->action_rows.v[i].action != act) other = (int)i;
    if (other >= 0) {
        choice_model_set_current(&app->cb_action, other);
        app_on_action_selected(app);
        CHECK(app->current_action == app->action_rows.v[other].action);
    }
    /* a state outside the filter: the filter goes back to All Categories */
    CHECK(app_jump_to_state(app, 0, 0, true));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_category), "All Categories");
    CHECK_ACTION(app, 0, 0);
    int row = choice_model_current(&app->cb_action);
    CHECK(row >= 0 && (size_t)row < app->action_rows.n && app->action_rows.v[row].action == app->current_action);
    CHECK(!app_jump_to_state(app, 999, 999, true));
    char *lbl = app_action_dropdown_label(app, app->current_action);
    const char *st = move_catalog_catalog_state_label(app->char_catalog, 0, 0);
    char want[256];
    if (*st) snprintf(want, sizeof want, "[00:00] %s", st);
    else snprintf(want, sizeof want, "%s", s0(app->current_action->display_label));
    CHECK_STR_EQ(lbl, want);
    free(lbl);
    close_all(tk, app);
}

/* test_editor.py MoveEditorVerificationTests.test_09b_redirected_normal_shows_its_chain: the redirect the cancel
 * summary reads, and the two jumps (the summary itself is the cancel section's) */
static void test_09b_redirected_normal_shows_its_chain(void)
{
    OPEN_ON(tk, app, 0x00);
    bool has203 = false, has201 = false;
    for (size_t i = 0; i < app->plain_redirect.n; i++) {
        const AppPlainRedirect *r = &app->plain_redirect.v[i];
        has203 = has203 || (r->group == 20 && r->anim == 3);
        has201 = has201 || (r->group == 20 && r->anim == 1);
        CHECK(!(r->group == r->fgrp && r->anim == r->level));
    }
    CHECK(has203);  /* Ryu's air LK plays (20, 3), not the catalog's (12, 0) */
    CHECK(!has201); /* a taunt-group animation that is no normal */
    CHECK(app_jump_to_state(app, 20, 3, true));
    CHECK_ACTION(app, 20, 3);
    CHECK(app_jump_to_state(app, 20, 1, true));
    CHECK_ACTION(app, 20, 1);
    close_all(tk, app);
}

/* ---- the Move and version choices ---- */

/* Force the first source-stage open to fail before it can publish any character data. */
static App *open_without_character(Tkc *tk)
{
    char *missing = util_path_join(test_tmp(), "app_nav_no_such_folder/sub");
    src_stage_set_temp_dir(missing);
    bool (*saved_theme)(void) = app_theme_uses_dark;
    app_theme_uses_dark = app_test_dark;
    App *app = app_new(tk, test_root());
    app_theme_uses_dark = saved_theme;
    src_stage_set_temp_dir(test_tmp());
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Could not load 00: Ryu: "));
    CHECK(strstr(tkc_var_get(tk, app->var_status), missing) != NULL);
    free(missing);
    return app;
}

/* No catalog: the Move dropdown reads (None), the version one All versions. */
static void test_the_dropdowns_without_a_character(void)
{
    OPEN_PRIVATE_WITH(tk, app, open_without_character(tk)); /* a load that fails on purpose: a private editor */
    char *status = util_xstrdup(tkc_var_get(tk, app->var_status));
    app_refresh_move_dropdown(app);
    CHECK_INT_EQ(choice_model_count(&app->cb_move), 1);
    CHECK_STR_EQ(choice_model_at(&app->cb_move, 0), "(None)");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_move), "(None)");
    set_vkey(app, "LP");
    app_refresh_version_dropdown(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_version), "All versions");
    CHECK_STR_EQ(app->current_version_key, "*");
    app_on_move_selected(app);
    app_on_version_selected(app);
    app_on_action_selected(app);
    app_on_sync_toggled(app);
    app_on_hit_row_spin(app);
    app_refresh_action_list(app, false);
    app_refresh_atck_dropdown(app);
    app_add_hit_data_entry(app);
    CHECK(!app_jump_to_state(app, 0, 0, true));
    CHECK(app->current_action == NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), status);
    free(status);
    close_all(tk, app);
}

/* test_editor.py MoveEditorVerificationTests.test_14_move_dropdown_groups_by_category_in_order */
static void test_14_move_dropdown_groups_by_category_in_order(void)
{
    OPEN_ON(tk, app, 0x00); /* Ryu */
    StrList heads = headers(app);
    const char *want[] = {"Normals", "Command Normals", "Throws", "Specials", "Hypers", "Assists", "Other"};
    CHECK_INT_EQ(heads.n, 7); /* catalog moves the page does not list stay reachable, last */
    for (size_t i = 0; i < 7 && i < heads.n; i++) CHECK_STR_EQ(heads.v[i], want[i]);
    strlist_free(&heads);
    CHECK_INT_EQ(choice_model_count(&app->cb_move), app->move_dd.n);
    bool normals = false;
    for (size_t i = 0; i < choice_model_count(&app->cb_move); i++)
        normals = normals || !strcmp(choice_model_at(&app->cb_move, i), "\xe2\x94\x80\xe2\x94\x80 Normals "
                                                                             "\xe2\x94\x80\xe2\x94\x80"); /* U+2500 */
    CHECK(normals);
    CHECK_STR_EQ(choice_model_at(&app->cb_move, 0), "(All / None)");
    /* every row of a category sits after its own header and before the next one */
    const char *seen = NULL;
    for (size_t i = 0; i < app->move_dd.n; i++) {
        const AppMoveDdRow *r = &app->move_dd.v[i];
        if (!strcmp(r->kind, "head")) seen = r->head;
        else if (!strcmp(r->kind, "move")) CHECK_STR_EQ(r->em->category, s0(seen));
    }
    /* picking a header puts the previous selection back and changes nothing */
    const ActionEntry *act = app->current_action;
    const EdMove *em = app->current_editor_move;
    char *var_move = util_xstrdup(tkc_var_get(tk, app->var_move));
    int head = -1;
    for (size_t i = 0; i < app->move_dd.n && head < 0; i++)
        if (!strcmp(app->move_dd.v[i].kind, "head")) head = (int)i;
    choice_model_set_current(&app->cb_move, head);
    app_on_move_selected(app);
    CHECK(app->current_action == act);
    CHECK(app->current_editor_move == em);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_move), var_move);
    free(var_move);
    close_all(tk, app);
}

/* test_editor.py MoveEditorVerificationTests.test_15_unused_move_is_tagged */
static void test_15_unused_move_is_tagged(void)
{
    OPEN_ON(tk, app, 0x22); /* Sakura */
    int shouou = 0, tagged = 0, unused = 0, moves = 0;
    for (size_t i = 0; i < app->move_dd.n; i++) {
        const AppMoveDdRow *r = &app->move_dd.v[i];
        const char *v = choice_model_at(&app->cb_move, i);
        bool tag = strstr(v, "[UNUSED IN ENGINE]") != NULL;
        tagged += tag;
        if (strcmp(r->kind, "move")) continue;
        moves++;
        unused += r->em->unused;
        if (!strcmp(s0(r->em->catalog_key), "sp_jshouou")) {
            shouou++;
            CHECK(tag);
        }
    }
    CHECK_INT_EQ(shouou, 2);
    CHECK_INT_EQ(tagged, unused);
    CHECK(tagged < moves);
    close_all(tk, app);
}

/* test_editor.py MoveEditorVerificationTests.test_16_strider_followups_between_specials_and_hypers */
static void test_16_strider_followups_between_specials_and_hypers(void)
{
    OPEN_ON(tk, app, 0x05); /* Strider Hiryu */
    StrList heads = headers(app);
    int fu = index_of(&heads, "Follow-ups");
    CHECK(fu > 0);
    CHECK_INT_EQ(fu - 1, index_of(&heads, "Specials"));
    CHECK_INT_EQ(fu + 1, index_of(&heads, "Hypers"));
    strlist_free(&heads);
    /* a follow-up opens its own state, not the whole Kabe Hari Tsuki */
    const EdMove *em = PICK(app, .category = "Follow-ups", .label = "Wall Punch");
    REQUIRE(tk, app, em != NULL);
    GenState prim;
    REQUIRE(tk, app, editor_data_primary_state(em, &prim));
    CHECK_ACTION(app, prim.group, prim.anim);
    CHECK(app->current_editor_move == em);
    REQUIRE(tk, app, app->current_move != NULL);
    CHECK_STR_EQ(app->current_move->key, "sp_kabe");
    close_all(tk, app);
}

/* test_editor.py MoveEditorVerificationTests.test_17_picking_a_move_opens_its_state_and_a_state_maps_back */
static void test_17_picking_a_move_opens_its_state_and_a_state_maps_back(void)
{
    OPEN_ON(tk, app, 0x00); /* Ryu */
    /* a normal opens its state and has no catalog move */
    REQUIRE(tk, app, PICK(app, .category = "Normals", .label = "Stand LP") != NULL);
    CHECK_ACTION(app, 7, 0);
    CHECK(app->current_move == NULL);
    CHECK(strstr(tkc_var_get(tk, app->var_move), "Stand LP") != NULL);
    /* a special: the version dropdown keeps working, and follows the Move dropdown */
    REQUIRE(tk, app, PICK(app, .catalog_key = "sp_hadou", .vkey = "HP") != NULL);
    CHECK_STR_EQ(app->current_version_key, "HP");
    const McMove *mv = app->current_move;
    REQUIRE(tk, app, mv != NULL);
    const McVersion *hp = move_catalog_move_version(mv, "HP");
    REQUIRE(tk, app, hp != NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_version), hp->label);
    int lp = -1;
    for (size_t i = 0; i < mv->versions.n && lp < 0; i++)
        if (!strcmp(mv->versions.v[i].key, "LP")) lp = (int)i;
    REQUIRE(tk, app, lp >= 0);
    choice_model_set_current(&app->cb_version, lp);
    app_on_version_selected(app);
    REQUIRE(tk, app, app->current_editor_move != NULL);
    CHECK_STR_EQ(app->current_editor_move->catalog_key, "sp_hadou");
    CHECK_STR_EQ(app->current_editor_move->vkey, "LP");
    CHECK(strstr(tkc_var_get(tk, app->var_move), "Hadouken (LP)") != NULL);
    /* picking a state somewhere else maps back to its move */
    CHECK(app_jump_to_state(app, 7, 2, true));
    REQUIRE(tk, app, app->current_editor_move != NULL);
    CHECK_STR_EQ(app->current_editor_move->label, "Stand HP");
    CHECK(app_jump_to_state(app, 21, 3, true));
    REQUIRE(tk, app, app->current_editor_move != NULL);
    CHECK_STR_EQ(app->current_editor_move->label, "Shoryuken (HP)");
    /* an assist entry opens the assist move's state, and stays selected there */
    const EdMove *asst = PICK(app, .category = "Assists", .input = "alpha");
    REQUIRE(tk, app, asst != NULL);
    GenState prim;
    REQUIRE(tk, app, editor_data_primary_state(asst, &prim));
    CHECK_ACTION(app, prim.group, prim.anim);
    CHECK(app->current_editor_move == asst);
    REQUIRE(tk, app, app->current_move != NULL);
    CHECK_STR_EQ(app->current_move->key, asst->catalog_key);
    close_all(tk, app);
}

static void test_grouped_hyper_selection(void)
{
    OPEN_ON(tk, app, 0x05);
    const EdMove *em = PICK(app, .catalog_key = "sp_legion", .category = "Hypers");
    REQUIRE(tk, app, em != NULL);
    CHECK(em->grouped_hyper);
    CHECK_STR_EQ(app->current_version_key, "HK");
    CHECK_INT_EQ(choice_model_count(&app->cb_version), 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_version), "KK");
    REQUIRE(tk, app, app->current_move != NULL);
    CHECK(move_catalog_move_version(app->current_move, "LK") != NULL);
    app_on_version_selected(app);
    CHECK_STR_EQ(app->current_version_key, "HK");
    CHECK(app->current_editor_move == em);
    const SgEntry *entry = state_groups_tree_entry(app->sg_tree, "Hypers", "Legion");
    REQUIRE(tk, app, entry != NULL);
    for (size_t i = 0; i < entry->items.n; i++) CHECK(strcmp(entry->items.v[i]->kind, "ver") != 0);
    SgItemPtrs anims = state_groups_entry_anims(entry);
    CHECK(anims.n > 0);
    VEC_FREE(&anims);
    close_all(tk, app);
}

/* The (All / None) row clears the move; a move with no state of its own opens its tree entry's strip, or says so */
static void test_the_none_row_and_a_move_without_states(void)
{
    OPEN_ON(tk, app, 0x00);
    REQUIRE(tk, app, PICK(app, .catalog_key = "sp_hadou", .vkey = "HP") != NULL);
    choice_model_set_current(&app->cb_move, 0);
    app_on_move_selected(app);
    CHECK(app->current_move == NULL);
    CHECK(app->current_editor_move == NULL);
    CHECK_STR_EQ(app->current_version_key, "*");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_version), "All versions");
    const EdMove *empty = NULL;
    for (size_t i = 0; i < app->editor_moves.n && !empty; i++)
        if (!app->editor_moves.v[i].states.n) empty = &app->editor_moves.v[i];
    if (empty) { /* e.g. an air throw */
        char *key = app_editor_move_key(empty);
        const SgEntry *te = app_tree_entry_by_key(app, key);
        free(key);
        bool tree_states = false; /* the movelist row has no state, but its tree entry may: that strip opens */
        for (size_t i = 0; te && i < te->items.n && !tree_states; i++)
            tree_states = state_groups_item_in_strip(te, te->items.v[i]);
        app_pick_editor_move(app, empty);
        CHECK(app->current_editor_move == empty);
        if (tree_states) {
            CHECK(app->current_action != NULL);
            CHECK(app->strip_states.n >= 1);
            CHECK_INT_EQ(app->current_frame_idx, 0);
        } else {
            char want[256];
            snprintf(want, sizeof want, "%s: no animation state of its own.", empty->label);
            CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want);
        }
    }
    close_all(tk, app);
}

/* test_editor.py MoveEditorVerificationTests.test_08_strider_moves_sync_undo_discard, steps 1 to 4 (the undo, the
 * discard and the test patch are other sections') */
static void test_08_strider_moves_sync_undo_discard(void)
{
    OPEN_ON(tk, app, 0x05); /* Strider Hiryu */
    REQUIRE(tk, app, app->char_catalog != NULL);
    /* 1. Ame no Murakumo: LP -> 0x30, HP -> 0x32 */
    const McMove *mura = move_catalog_catalog_move_by_key(app->char_catalog, "sp_murakumo");
    REQUIRE(tk, app, mura != NULL);
    REQUIRE(tk, app, PICK(app, .catalog_key = "sp_murakumo", .vkey = "LP") != NULL);
    CHECK_INT_EQ(app->current_atck_no, 0x30);
    int hp = -1;
    for (size_t i = 0; i < mura->versions.n && hp < 0; i++)
        if (!strcmp(mura->versions.v[i].key, "HP")) hp = (int)i;
    REQUIRE(tk, app, hp >= 0);
    choice_model_set_current(&app->cb_version, hp);
    app_on_version_selected(app);
    CHECK_INT_EQ(app->current_atck_no, 0x32);
    /* 2. Warp: no attack hitbox -> no_active_hit_data */
    REQUIRE(tk, app, PICK(app, .catalog_key = "sp_warp", .vkey = "LP") != NULL);
    CHECK(app->no_active_hit_data);
    const char *summary = tkc_var_get(tk, app->var_hd_summary);
    CHECK(strstr(summary, "No Attack Hitbox") != NULL);
    REQUIRE(tk, app, app->current_action != NULL);
    char *lbl = app_action_dropdown_label(app, app->current_action), want[512];
    snprintf(want, sizeof want,
             "No Attack Hitbox on %s (movement / teleport / visual clone).\nMove Hit Data is N/A. Select an attacking "
             "state or uncheck 'Sync Action <-> Hit Data' to inspect a HIT_DATA entry.",
             lbl);
    free(lbl);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hd_summary), want);
    /* 3. Formation A includes projectile 23:16 and 23:35 */
    const McMove *fa = move_catalog_catalog_move_by_key(app->char_catalog, "sp_formation_a");
    REQUIRE(tk, app, fa != NULL);
    CHECK(refs_have(&fa->states, 21, 17));
    CHECK(refs_have(&fa->states, 23, 16));
    CHECK(refs_have(&fa->states, 23, 35));
    /* 4. Sync from Move Hit Data (0x4c Excalibur LP) jumps to the Excalibur state */
    app_select_atck_no(app, 0x4C, false);
    REQUIRE(tk, app, app->current_move != NULL);
    CHECK_STR_EQ(app->current_move->key, "sp_jexcalibur");
    REQUIRE(tk, app, app->current_action != NULL);
    CHECK_INT_EQ(app->current_action->group, 21);
    CHECK_INT_EQ(app->current_atck_no, 0x4C);
    CHECK(!app->no_active_hit_data);
    close_all(tk, app);
}

/* test_editor.py MoveEditorVerificationTests.test_35_command_normal_selects_its_hit_data */
static void test_35_command_normal_selects_its_hit_data(void)
{
    OPEN_ON(tk, app, 0x00); /* Ryu */
    tkc_var_set(tk, app->var_sync_action_hit, "1");
    const char *inputs[] = {"6+HP", "6+HK"}; /* Collarbone Breaker (20:0), Forward Heavy Kick (20:1) */
    for (size_t i = 0; i < 2; i++) {
        REQUIRE(tk, app, PICK(app, .category = "Normals", .input = "5LP") != NULL);
        const EdMove *em = PICK(app, .category = "Command Normals", .input = inputs[i]);
        REQUIRE(tk, app, em != NULL && em->states.n > 0);
        CHECK(em->atck_no.present);
        CHECK_ACTION(app, em->states.v[0].group, em->states.v[0].anim);
        CHECK(!app->no_active_hit_data);
        CHECK_INT_EQ(app->current_atck_no, em->atck_no.value);
    }
    close_all(tk, app);
}

/* test_catalog_forms.py EditorStanceTests.test_the_app_callers: _select_catalog_move, _set_version and _select_atck_no
 * take the stance of their row. The Python's fake records the states given to _pick_primary_state; here the real one
 * picks among them, so the cases check the state it lands on and the list the stance gives. */
static void test_the_app_callers(void)
{
    static const int64_t air_swing[3][2] = {{21, 14}, {21, 15}, {21, 16}};
    OPEN_ON(tk, app, 0x0C); /* Spider-Man */
    const McMove *swing = move_catalog_catalog_move_by_key(app->char_catalog, "sp_swing");
    const McMove *webball = move_catalog_catalog_move_by_key(app->char_catalog, "sp_webball");
    const McMove *webball_air = move_catalog_catalog_move_by_key(app->char_catalog, "sp_webball_air");
    REQUIRE(tk, app, swing && webball && webball_air);
    tkc_var_set(tk, app->var_sync_action_hit, "1");
    /* no row: the ground command */
    app->current_move = NULL;
    app->current_editor_move = NULL;
    set_vkey(app, "*");
    app_select_catalog_move(app, swing);
    for (int i = 0; i < 3; i++) CHECK(!action_is(app, air_swing[i][0], air_swing[i][1]));
    REQUIRE(tk, app, app->current_action != NULL);
    McStatePtrs v = move_catalog_move_states_for(swing, app->current_version_key,
                                                 editor_data_move_air(swing, NULL, NULL), false);
    for (int i = 0; i < 3; i++) CHECK(!refs_have(&v, air_swing[i][0], air_swing[i][1]));
    CHECK(refs_have(&v, app->current_action->group, app->current_action->anim_idx));
    VEC_FREE(&v);
    /* the version of an air state of a ground row: a ground state */
    const ActionEntry *a2115 = find_act(app, 21, 15);
    REQUIRE(tk, app, a2115 != NULL && move_catalog_move_version(swing, "HK") != NULL);
    app->current_action = a2115;
    app->current_move = swing;
    app->current_editor_move = NULL;
    set_vkey(app, "HK");
    app_set_version(app, "HK");
    for (int i = 0; i < 3; i++) CHECK(!action_is(app, air_swing[i][0], air_swing[i][1]));
    CHECK(app->current_action != a2115);
    /* no state: the ground hit row of the Web Ball */
    app->current_move = webball;
    app->current_action = NULL;
    app->current_editor_move = NULL;
    set_vkey(app, "LP");
    app->current_atck_no = 0;
    app_set_version(app, "LP");
    CHECK_INT_EQ(app->current_atck_no, 54);
    /* the air Web Ball: its own row (the air_variant sp_webball_air), with the air states */
    app->current_move = NULL;
    app->current_editor_move = NULL;
    set_vkey(app, "LP");
    app_select_atck_no(app, 57, false);
    CHECK(app->current_move == webball_air);
    const McHit *h57 = NULL;
    for (size_t i = 0; i < webball_air->hits.n && !h57; i++)
        if (webball_air->hits.v[i]->atck_no == 57) h57 = webball_air->hits.v[i];
    REQUIRE(tk, app, h57 != NULL);
    const char *vk = "LP";
    for (size_t i = 0; i < webball_air->versions.n && h57->versions.n; i++)
        if (move_catalog_strset_has(&h57->versions, webball_air->versions.v[i].key)) {
            vk = webball_air->versions.v[i].key;
            break;
        }
    v = move_catalog_move_states_for(webball_air, vk, editor_data_move_air(webball_air, NULL, h57), false);
    REQUIRE(tk, app, v.n > 0);
    CHECK_INT_EQ(v.v[0]->group, 21);
    CHECK_INT_EQ(v.v[0]->anim, 9);
    CHECK(!refs_have(&v, 21, 7)); /* the ground LP state */
    CHECK(app->current_action && refs_have(&v, app->current_action->group, app->current_action->anim_idx));
    VEC_FREE(&v);
    close_all(tk, app);
}

/* ---- the hit row ---- */

/* The hit row list, the Sync toggle and the spin box */
static void test_the_hit_row_list_and_spin(void)
{
    OPEN_ON(tk, app, 0x00);
    size_t n = app->char_data->hit_data.n;
    REQUIRE(tk, app, n > 5);
    const char *row0 = choice_model_at(&app->cb_atck, 0);
    CHECK(!strncmp(row0, "0x00 (  0) ", 11));
    CHECK(strstr(row0, " \xe2\x80\x94 ") != NULL); /* U+2014 */
    CHECK(strstr(row0, "[empty]") != NULL || strstr(row0, "dmg=") != NULL);
    char want[64];
    snprintf(want, sizeof want, "0x%02llX (%3lld) ", (unsigned long long)(n - 1), (long long)(n - 1));
    CHECK(!strncmp(choice_model_at(&app->cb_atck, n - 1), want, strlen(want)));
    /* the spin box: a text int() refuses does nothing */
    app->current_atck_no = 2;
    tkc_var_set(tk, app->var_status, "unchanged");
    tkc_var_set(tk, app->var_hit_row, "zz");
    app_on_hit_row_spin(app);
    CHECK_INT_EQ(app->current_atck_no, 2);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "unchanged");
    /* out of range: the status says so and the box goes back */
    tkc_var_set(tk, app->var_hit_row, "9999");
    app_on_hit_row_spin(app);
    snprintf(want, sizeof want, "Hit row 9999: this character has rows 0 to %lld.", (long long)n - 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), want);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hit_row), "2");
    tkc_var_set(tk, app->var_hit_row, "-1");
    app_on_hit_row_spin(app);
    CHECK(strstr(tkc_var_get(tk, app->var_status), "Hit row -1: ") != NULL);
    /* while the list refreshes, nothing */
    app->refreshing_hit_row = true;
    tkc_var_set(tk, app->var_hit_row, "4");
    app_on_hit_row_spin(app);
    CHECK_INT_EQ(app->current_atck_no, 2);
    app->refreshing_hit_row = false;
    /* a row: selected (int(text, 0): hex too) */
    tkc_var_set(tk, app->var_sync_action_hit, "0");
    tkc_var_set(tk, app->var_hit_row, " 0x05 ");
    app_on_hit_row_spin(app);
    CHECK_INT_EQ(app->current_atck_no, 5);
    CHECK_INT_EQ(choice_model_current(&app->cb_atck), 5);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_hit_row), "5");
    CHECK(!app->refreshing_hit_row);
    /* Sync off: a state keeps the hit row; Sync on again: the state's hit row comes back */
    REQUIRE(tk, app, PICK(app, .catalog_key = "sp_hadou", .vkey = "LP") != NULL);
    CHECK_INT_EQ(app->current_atck_no, 5);
    CHECK(!app->no_active_hit_data);
    tkc_var_set(tk, app->var_sync_action_hit, "1");
    app_on_sync_toggled(app);
    CHECK(app->current_atck_no != 5);
    CHECK(!app->no_active_hit_data);
    close_all(tk, app);
}

/* _add_hit_data_entry: the first empty row from 0x12, else a new one */
static void test_add_hit_data_entry(void)
{
    OPEN_ON(tk, app, 0x00);
    for (int round = 0; round < 2; round++) {
        HitDataVec *hd = &app->char_data->hit_data;
        size_t n = hd->n, slot = n;
        for (size_t i = 0x12; i < n; i++)
            if (c_data_hit_data_is_empty(&hd->v[i])) {
                slot = i;
                break;
            }
        app_add_hit_data_entry(app);
        hd = &app->char_data->hit_data;
        CHECK_INT_EQ(hd->n, slot == n ? n + 1 : n);
        REQUIRE(tk, app, slot < hd->n);
        HitData want;
        memset(&want, 0, sizeof want);
        want.damage = 10;
        want.hit_stop = 10;
        want.damage_kind = 0x20;
        want.hit_mark = 1;
        want.score = 8;
        want.hit_se = 6;
        CHECK_MEM_EQ(hd->v[slot].v, want.v, sizeof want.v);
        CHECK_STR_EQ(hd->v[slot].comment, "Custom Attack");
        CHECK(app->dirty_data);
        CHECK_INT_EQ(app->current_atck_no, slot);
        CHECK_INT_EQ(choice_model_count(&app->cb_atck), hd->n);
        char msg[96];
        snprintf(msg, sizeof msg, "Created new attack entry at atck_no 0x%02llX (%lld).", (unsigned long long)slot,
                 (long long)slot);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), msg);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_dirty), "Unsaved: 1 (character data)");
    }
    close_all(tk, app);
}

/* ---- the status bar ---- */

static void push_op(SrcStage *st, const char *kind)
{
    SrcStageOp tmp;
    memset(&tmp, 0, sizeof tmp);
    tmp.op.kind = kind;
    tmp.op.key = "test";
    SrcStageOpVec c = src_stage_ops_copy(&tmp, 1);
    VEC_PUSH(&st->ops, c.v[0]);
    VEC_FREE(&c);
}

/* _unsaved_areas and _refresh_statusbar */
static void test_unsaved_areas_and_the_status_bar(void)
{
    OPEN(tk, app);
    CHECK_AREAS(app, ""); /* a clean editor */
    app->dirty_src_c = true;
    CHECK_AREAS(app, "source");
    app->dirty_src_c = false;
    CHECK_AREAS(app, "");
    app->dirty_data = true;
    app_refresh_statusbar(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_dirty), "Unsaved: 1 (character data)");
    app->dirty_src_c = true;
    CHECK_AREAS(app, "character data, source");
    push_op(app->src_stage, "prop"); /* the props staged: dirty_src_c is theirs */
    CHECK_AREAS(app, "character data, character properties");
    push_op(app->src_stage, "assist");
    CHECK_AREAS(app, "character data, character properties, source");
    app->bounce_dirty = true;
    app->cancel_dirty = true;
    CHECK_AREAS(app, "character data, character properties, source, bounces, cancels");
    AppEditedWhiff w = {util_xstrdup("src/x.c"), 1, NULL, 3};
    VEC_PUSH(&app->edited_whiffs, w);
    CHECK_AREAS(app, "character data, character properties, source, bounces, cancels, gauge");
    pyjson_obj_set(app->overrides, "traits", pyjson_new_array());
    app_refresh_statusbar(app);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_dirty),
                 "Unsaved: 7 (character data, character properties, source, bounces, cancels, gauge, movelist page)");
    char *label = app_char_label(0);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_char), label);
    free(label);
    /* a load clears them all (Ryu again: the next case starts from it) */
    LOAD(tk, app, 0x00);
    CHECK_AREAS(app, "");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_dirty), "No unsaved changes");
    app->normal_whiff_dirty = true;
    CHECK_AREAS(app, "gauge");
    app->normal_whiff_dirty = false;
    close_all(tk, app);
}

/* ---- the shared helpers ---- */

static void test_has_attack_hitbox_and_pick_primary_state(void)
{
    FrameBox fb;
    memset(&fb, 0, sizeof fb);
    CHECK(!app_has_attack_hitbox(NULL));
    CHECK(!app_has_attack_hitbox(&fb));
    fb.atck_box = 3;
    CHECK(app_has_attack_hitbox(&fb));
    fb.atck_box = 0x2000; /* outside BOX_MASK */
    CHECK(!app_has_attack_hitbox(&fb));
    fb.atck_box2 = 5;
    CHECK(app_has_attack_hitbox(&fb));
    fb.atck_box2 = 0x8005; /* below 0: a throw / proximity box */
    CHECK(!app_has_attack_hitbox(&fb));
    fb.atck_box2 = 0x2000;
    CHECK(!app_has_attack_hitbox(&fb));

    OPEN(tk, app);
    GenState none = app_pick_primary_state(app, NULL, 0);
    CHECK(none.group == 0 && none.anim == 0 && !none.effect);
    const GenState st[] = {{21, 0, true}, {999, 1, false}, {998, 2, false}};
    GenState g = app_pick_primary_state(app, st, 3); /* no state of these ids in the character: the first non-effect one */
    CHECK(g.group == 999 && g.anim == 1);
    const GenState eff[] = {{21, 0, true}, {21, 1, true}};
    g = app_pick_primary_state(app, eff, 2);
    CHECK(g.group == 21 && g.anim == 0);
    /* Ryu's Shoryuken HP (21, 3) has attack frames: picked over a state that has none */
    const GenState sh[] = {{0, 0, false}, {21, 3, false}};
    g = app_pick_primary_state(app, sh, 2);
    CHECK(g.group == 21 && g.anim == 3);
    close_all(tk, app);
}

/* app_pick_primary_mc_state: the rule of _pick_primary_state (app.py:2593-2604) on catalog states, giving the entry */
static McStatePtrs mc_states(const int64_t (*ga)[3], size_t n)
{
    McStatePtrs v = {0};
    for (size_t i = 0; i < n; i++) {
        McState *s = move_catalog_state_new(ga[i][0], ga[i][1]);
        s->effect = ga[i][2] != 0;
        VEC_PUSH(&v, s);
    }
    return v;
}

static void mc_states_free(McStatePtrs *v)
{
    for (size_t i = 0; i < v->n; i++) move_catalog_state_free(v->v[i]);
    VEC_FREE(v);
}

static void test_pick_primary_mc_state(void)
{
    OPEN(tk, app);
    McStatePtrs empty = {0};
    CHECK(app_pick_primary_mc_state(app, NULL) == NULL);
    CHECK(app_pick_primary_mc_state(app, &empty) == NULL);
    const int64_t st[][3] = {{21, 0, 1}, {999, 1, 0}, {998, 2, 0}};
    McStatePtrs v = mc_states(st, 3);
    CHECK(app_pick_primary_mc_state(app, &v) == v.v[1]); /* no state of these ids in the character: the first non-effect one */
    mc_states_free(&v);
    const int64_t eff[][3] = {{21, 0, 1}, {21, 1, 1}};
    v = mc_states(eff, 2);
    CHECK(app_pick_primary_mc_state(app, &v) == v.v[0]); /* only effects: the first */
    mc_states_free(&v);
    /* Ryu's Shoryuken HP (21, 3) has attack frames: picked over a state that has none, and over a later equal one */
    const int64_t sh[][3] = {{0, 0, 0}, {21, 3, 0}, {21, 3, 0}};
    v = mc_states(sh, 3);
    CHECK(app_pick_primary_mc_state(app, &v) == v.v[1]);
    mc_states_free(&v);
    close_all(tk, app);
}

/* A NULL em, mv, act or vkey does nothing */
static void test_null_arguments(void)
{
    OPEN_ON(tk, app, 0x00);
    const ActionEntry *act = app->current_action;
    tkc_var_set(tk, app->var_status, "unchanged");
    app_pick_editor_move(app, NULL);
    app_select_catalog_move(app, NULL);
    app_set_version(app, NULL);
    app_sync_hit_from_action(app, NULL);
    app_select_action(app, NULL, true);
    CHECK(app->current_action == act);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "unchanged");
    app_set_version(app, "no such version");
    app_select_atck_no(app, -1, false);
    app_select_atck_no(app, 1 << 20, false);
    CHECK(app->current_action == act);
    close_all(tk, app);
}

void suite_app_nav(void)
{
    /* the shared editor, grouped by character: Ryu (the editor opens on him), then Sakura, Strider and Spider-Man;
     * the cases that load on purpose sit where the character they need is the one shown */
    test_33_unsaved_override_edits_count_as_unsaved();
    test_the_unsaved_prompt();
    test_action_list_category_and_headers();
    test_09b_redirected_normal_shows_its_chain();
    test_14_move_dropdown_groups_by_category_in_order();
    test_17_picking_a_move_opens_its_state_and_a_state_maps_back();
    test_the_none_row_and_a_move_without_states();
    test_35_command_normal_selects_its_hit_data();
    test_the_hit_row_list_and_spin();
    test_add_hit_data_entry();
    test_null_arguments();
    test_has_attack_hitbox_and_pick_primary_state();
    test_pick_primary_mc_state();
    test_43_a_character_without_forms_ignores_the_form_of_a_move();
    test_unsaved_areas_and_the_status_bar();
    test_38_form_selector_exists_only_for_characters_with_forms();
    test_set_form_palette_and_missing_widgets();
    test_load_char_fills_the_model();
    test_on_char_selected();
    test_40_picking_a_dark_move_switches_the_form_selector_and_the_palette();
    test_41_picking_a_normal_move_switches_back_to_the_normal_form();
    test_42_a_shared_move_leaves_the_form_where_it_is_and_a_manual_pick_still_works();
    test_44_a_dark_catalog_move_from_other_switches_the_form();
    test_45_a_catalog_move_from_other_without_a_form_leaves_the_selector();
    test_15_unused_move_is_tagged();
    test_16_strider_followups_between_specials_and_hypers();
    test_grouped_hyper_selection();
    test_08_strider_moves_sync_undo_discard();
    test_the_app_callers();
    app_test_shared_close();
    /* a private editor each: loads that fail on purpose */
    test_a_failed_load_keeps_the_old_character();
    test_the_dropdowns_without_a_character();
}
