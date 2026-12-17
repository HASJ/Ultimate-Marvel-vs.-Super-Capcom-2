/* The Assists & Timers workspace (app_assists.c). A load or a staged edit rebuilds the panel through
 * app_refresh_src_panels (char_panel.c); the tests also call app_refresh_assist_panel themselves, so that each case
 * starts from a panel built for what it has just set up. */
#include "app_test.h"

#include <inttypes.h>

void suite_app_assists(void);

/* the same layout as app_assists.c's private AppAssistThcRows (a VEC of AppAssistThcRow) */
typedef VEC(AppAssistThcRow) AppAssistThcRows;

#define OPEN(id)                        \
    App *app = app_test_shared_get(id); \
    CHECK(app != NULL);                 \
    if (!app) return;                   \
    Tkc *tk = app->tk;                  \
    (void)tk;                           \
    app_refresh_assist_panel(app)

/* OPEN for a test that keeps a private editor (the test says why): it opens one, loads id only when app_new did not show
 * it already, and closes it with app_test_close. */
#define OPEN_PRIVATE(id)                \
    int errors;                         \
    App *app = app_test_open(&errors);  \
    CHECK(app != NULL);                 \
    if (!app) return;                   \
    Tkc *tk = app->tk;                  \
    (void)tk;                           \
    if (app->char_id != (id) && !app_test_load_char(app, id)) { \
        app_test_close(app, &errors); \
        return;                       \
    }                                 \
    app_refresh_assist_panel(app)

static const char *wv(const App *app, const char *slot, const char *name)
{
    SmapVal v;
    if (!smap_get(&app->assist_widgets, slot, &v)) return NULL;
    return smap_get(v.p, name, &v) ? v.p : NULL;
}

static FdAssistInfo *info_of(FdAssists *a, const char *slot)
{
    for (size_t i = 0; i < a->n; i++)
        if (!strcmp(a->v[i].slot, slot)) return &a->v[i];
    return NULL;
}

/* the staged assist of one slot: a copy of the fields the tests compare */
typedef struct {
    bool found, has_level, has_offset, has_clevel;
    int64_t level, offset, clevel;
    char macro[96], kind[64];
} Staged;

static Staged staged(const App *app, const char *slot)
{
    Staged s = {0};
    FdAssists a = {0};
    src_stage_assists(app->src_stage, &a);
    const FdAssistInfo *i = info_of(&a, slot);
    if (i) {
        s = (Staged){true, i->has_level, i->has_offset, i->has_counter_level, i->level, i->offset, i->counter_level,
                     "", ""};
        snprintf(s.macro, sizeof s.macro, "%s", i->macro ? i->macro : "");
        snprintf(s.kind, sizeof s.kind, "%s", i->kind ? i->kind : "");
    }
    frame_data_assists_free(&a);
    return s;
}

/* the bytes of the real stage files of a character, joined */
static char *real_src(int64_t char_id)
{
    StrList files = src_stage_stage_files(char_id);
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < files.n; i++) {
        char *p = util_path_join(test_root(), files.v[i]);
        char *t = util_file_exists(p) ? util_read_text(p) : NULL;
        sb_printf(&sb, "%s\n%s\n", files.v[i], t ? t : "");
        free(t);
        free(p);
    }
    strlist_free(&files);
    return sb_take(&sb);
}

/* every widget under w, depth first */
static void walk(Tkc *tk, const char *w, StrList *out)
{
    TKC(tk, "winfo", "children", w);
    StrList kids = tkc_result_list(tk);
    for (size_t i = 0; i < kids.n; i++) {
        strlist_push(out, kids.v[i]);
        walk(tk, kids.v[i], out);
    }
    strlist_free(&kids);
}

static char *wclass(Tkc *tk, const char *w)
{
    TKC(tk, "winfo", "class", w);
    return util_xstrdup(tkc_result(tk));
}

static char *wtext(Tkc *tk, const char *w)
{
    TKC(tk, w, "cget", "-text");
    return util_xstrdup(tkc_result(tk));
}

/* the first widget of class cls under box whose -text is text (text NULL: any) */
static char *find_widget(Tkc *tk, const char *box, const char *cls, const char *text)
{
    StrList all = {0};
    walk(tk, box, &all);
    char *found = NULL;
    for (size_t i = 0; i < all.n && !found; i++) {
        char *c = wclass(tk, all.v[i]);
        if (!strcmp(c, cls)) {
            char *t = text ? wtext(tk, all.v[i]) : NULL;
            if (!text || !strcmp(t, text)) found = util_xstrdup(all.v[i]);
            free(t);
        }
        free(c);
    }
    strlist_free(&all);
    return found;
}

static bool has_label(Tkc *tk, const char *box, const char *text)
{
    char *w = find_widget(tk, box, "TLabel", text);
    free(w);
    return w != NULL;
}

typedef struct {
    int errors, yesno;
    TkcMsgResult answer;
    StrList titles, msgs;
} Shown;

static TkcMsgResult record(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *msg)
{
    (void)parent;
    Shown *s = ctx;
    strlist_push(&s->titles, title);
    strlist_push(&s->msgs, msg);
    if (kind == TKC_MSG_ERROR) s->errors++;
    if (kind == TKC_MSG_YESNO) {
        s->yesno++;
        return s->answer;
    }
    return TKC_MSG_OK;
}

static void shown_free(Shown *s)
{
    strlist_free(&s->titles);
    strlist_free(&s->msgs);
}

static bool abyss(int c)
{
    return c >= 0x18 && c <= 0x1a;
}

/* MoveEditorVerificationTests, tools/move_editor/test_editor.py */
static void test_21_assist_and_timer_metadata_load(void)
{
    FdAssists infos = {0};
    frame_data_parse_assist_details(test_root(), 0x00, &infos);
    CHECK_INT_EQ(infos.n, 3);
    for (size_t i = 0; i < infos.n && i < 3; i++) {
        const FdAssistInfo *a = &infos.v[i];
        CHECK_STR_EQ(a->slot, frame_data_assist_names[i]);
        CHECK(util_startswith(a->macro, "pl00_sp_"));
        CHECK(a->has_level && (a->level == 0 || a->level == 1));
        CHECK(a->has_offset);
        CHECK(a->thc_macros.n > 0);
    }
    frame_data_assists_free(&infos);
    FdTimers timers = {0};
    frame_data_extract_timer_durations(test_root(), 0x07, &timers);
    const FdTimerDuration *td = NULL;
    for (size_t i = 0; i < timers.n && !td; i++)
        if (!strcmp(timers.v[i].macro, "pl07_sp_charge")) td = &timers.v[i];
    CHECK(td != NULL);
    if (td) {
        CHECK(frame_data_timer_patchable(td));
        CHECK(td->frames > 0);
        char rel[64];
        snprintf(rel, sizeof rel, "src/%s", td->file);
        char *p = util_path_join(test_root(), rel);
        CHECK(util_file_exists(p));
        free(p);
    }
    frame_data_timers_free(&timers);
    size_t unpatchable = 0;
    for (int cid = 0; cid < 0x3b; cid++) {
        StrList srcs = {0};
        frame_data_timer_source_files(cid, &srcs);
        bool any = srcs.n > 0;
        strlist_free(&srcs);
        if (!any || abyss(cid)) continue;
        frame_data_extract_timer_durations(test_root(), cid, &timers);
        for (size_t i = 0; i < timers.n; i++) unpatchable += !frame_data_timer_patchable(&timers.v[i]);
        frame_data_timers_free(&timers);
    }
    CHECK(unpatchable > 0); /* Rogue's stolen powers have no single number */
}

/* MoveEditorVerificationTests, tools/move_editor/test_editor.py */
static void test_22_staged_assist_edits_change_the_view_and_undo_redo(void)
{
    char *before = real_src(0x00);
    OPEN(0x00);
    CHECK_INT_EQ(smap_len(&app->assist_widgets), 3);
    Staged alpha = staged(app, "alpha");
    APP_TEST_REQUIRE(alpha.found && alpha.has_level);
    int64_t want = 1 - alpha.level;
    const char *lh[2] = {"L", "H"};
    tkc_var_set(tk, wv(app, "alpha", "level"), lh[want]);
    app_assist_changed(app, "alpha", "level", false, 0);
    CHECK_INT_EQ(staged(app, "alpha").level, want);
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    CHECK(app->dirty_src_c);
    CHECK_STR_EQ(tkc_var_get(tk, wv(app, "alpha", "level")), lh[want]);
    CHECK(strstr(tkc_var_get(tk, app->var_status), "Staged assist alpha") != NULL);
    char *now = real_src(0x00);
    CHECK_STR_EQ(now, before);
    free(now);

    tkc_var_set(tk, wv(app, "beta", "offset"), "77");
    app_assist_changed(app, "beta", "offset", false, 0);
    CHECK_INT_EQ(staged(app, "beta").offset, 77);
    StrList names = {0};
    src_stage_type_names(app->src_stage, &names);
    Staged gamma = staged(app, "gamma");
    const char *other = NULL;
    for (size_t i = 0; i < names.n && !other; i++)
        if (strcmp(names.v[i], gamma.kind)) other = names.v[i];
    CHECK(other != NULL);
    if (other) {
        tkc_var_set(tk, wv(app, "gamma", "type"), other);
        app_assist_changed(app, "gamma", "type", false, 0);
        CHECK_STR_EQ(staged(app, "gamma").kind, other);
    }
    CHECK_INT_EQ(app->src_stage->ops.n, 3);

    app_undo(app);
    CHECK_INT_EQ(app->src_stage->ops.n, 2);
    if (other) CHECK(strcmp(staged(app, "gamma").kind, other) != 0);
    app_undo(app);
    app_undo(app);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CHECK_INT_EQ(staged(app, "alpha").level, alpha.level);
    app_redo(app);
    CHECK_INT_EQ(staged(app, "alpha").level, want);
    now = real_src(0x00);
    CHECK_STR_EQ(now, before);
    free(now);
    strlist_free(&names);
    free(before);
    app_test_shared_end();
}

/* MoveEditorVerificationTests, tools/move_editor/test_editor.py */
static void test_23_refusal_text_is_shown_unchanged_and_stages_nothing(void)
{
    OPEN(0x00);
    SrcOp op = SRC_OP("offset", "beta");
    op.has_value = true;
    op.value = CHAR_PROPS_INT(70000);
    StrList written = {0};
    SrcPatchErr err = {0};
    CHECK(!src_stage_run_op(app->src_stage->mirror, 0x00, &op, &written, &err));
    char *want = util_xstrdup(err.msg ? err.msg : "");
    src_patch_err_free(&err);
    strlist_free(&written);
    Shown shown = {0};
    tkc_set_msg_hook(tk, record, &shown);
    size_t depth = app->undo_stack.n;
    CHECK(!app_stage_op(app, &op));
    tkc_set_msg_hook(tk, app_test_answer_no, NULL);
    CHECK_INT_EQ(shown.yesno, 0); /* an offset refusal does not ask to retry */
    CHECK_INT_EQ(shown.titles.n, 1);
    if (shown.titles.n == 1) {
        CHECK_STR_EQ(shown.titles.v[0], "Cannot change the source");
        CHECK_STR_EQ(shown.msgs.v[0], want);
    }
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CHECK_INT_EQ(app->undo_stack.n, depth);
    CHECK(!app->dirty_src_c);
    shown_free(&shown);
    free(want);
    app_test_shared_end();
}

/* MoveEditorVerificationTests, tools/move_editor/test_editor.py */
static void test_24_counter_that_differs_is_its_own_value(void)
{
    int cid = -1;
    for (int c = 0; c < 0x3b && cid < 0; c++) {
        if (abyss(c)) continue;
        FdAssists a = {0};
        frame_data_parse_assist_details(test_root(), c, &a);
        for (size_t i = 0; i < a.n; i++)
            if (frame_data_assist_counter_differs(&a.v[i])) cid = c;
        frame_data_assists_free(&a);
    }
    CHECK(cid >= 0);
    if (cid < 0) return;
    OPEN(cid);
    FdAssists infos = {0};
    src_stage_assists(app->src_stage, &infos);
    const FdAssistInfo *diff = NULL, *same = NULL;
    for (size_t i = 0; i < infos.n; i++) {
        if (!diff && frame_data_assist_counter_differs(&infos.v[i])) diff = &infos.v[i];
        if (!same && infos.v[i].counter_macro && *infos.v[i].counter_macro &&
            !frame_data_assist_counter_differs(&infos.v[i]))
            same = &infos.v[i];
    }
    if (!diff) frame_data_assists_free(&infos);
    APP_TEST_REQUIRE(diff != NULL);
    const char *slot = diff->slot;
    CHECK(wv(app, slot, "cmove") != NULL);
    if (diff->has_counter_level) {
        const char *lh[2] = {"L", "H"};
        int64_t lvl = diff->counter_level;
        tkc_var_set(tk, wv(app, slot, "clevel"), lh[1 - lvl]);
        app_assist_changed(app, slot, "counter_level", false, 0);
        Staged after = staged(app, slot);
        CHECK_INT_EQ(after.clevel, 1 - lvl);
        CHECK_INT_EQ(after.level, diff->level); /* the assist itself is unchanged */
        CHECK_STR_EQ(after.macro, diff->macro);
    }
    if (same) CHECK(wv(app, same->slot, "cmove") == NULL);
    frame_data_assists_free(&infos);
    app_test_shared_end();
}

/* MoveEditorVerificationTests, tools/move_editor/test_editor.py (_write_src_stage is static in app_save.c: its commit,
 * reset and refresh are run here on a scratch copy; test_app_save runs the whole Save) */
static void test_26_app_writes_staged_ops_and_timer_spinbox_stages(void)
{
    char *tmp = util_path_join(test_tmp(), "assists_t26");
    StrList files = src_stage_stage_files(0x07);
    for (int ch = 0; ch < 0x3b; ch++) { /* the stage mirrors every character's header */
        char hdr[32];
        snprintf(hdr, sizeof hdr, "include/pl%02x_def.h", ch);
        strlist_push(&files, hdr);
    }
    for (size_t i = 0; i < files.n; i++) {
        char *from = util_path_join(test_root(), files.v[i]);
        if (util_file_exists(from)) {
            char *to = util_path_join(tmp, files.v[i]);
            char *dir = util_xstrndup(to, (size_t)(strrchr(to, '/') - to));
            util_mkdirs(dir);
            char *t = util_read_text(from);
            CHECK(util_write_text(to, t));
            free(t);
            free(dir);
            free(to);
        }
        free(from);
    }
    strlist_free(&files);
    char *before = real_src(0x07);
    OPEN(0x07);
    app_test_shared_taint(); /* the stage goes to a scratch repo below */
    SmapVal v;
    APP_TEST_REQUIRE(smap_get(&app->timer_vars, "pl07_sp_charge", &v));
    int64_t old = -1;
    CHECK(util_py_int(tkc_var_get(tk, v.p), 10, &old));
    tkc_var_set_int(tk, v.p, old + 30);
    app_timer_changed(app, "pl07_sp_charge");
    FdTimers timers = {0};
    src_stage_timers(app->src_stage, &timers);
    for (size_t i = 0; i < timers.n; i++)
        if (!strcmp(timers.v[i].macro, "pl07_sp_charge")) CHECK_INT_EQ(timers.v[i].frames, old + 30);
    frame_data_timers_free(&timers);
    APP_TEST_REQUIRE(app->src_stage->ops.n == 1);
    CHECK_STR_EQ(app->src_stage->ops.v[0].op.kind, "timer");
    char *now = real_src(0x07);
    CHECK_STR_EQ(now, before);
    free(now);
    /* point the stage at the scratch repo and write: only the scratch files change */
    SrcStageOpVec ops = src_stage_ops_copy(app->src_stage->ops.v, app->src_stage->ops.n);
    src_stage_close(app->src_stage);
    SrcPatchErr err = {0};
    CHECK(src_stage_open(app->src_stage, tmp, 0x07, &err));
    SrcOp *plain = util_xmalloc(ops.n * sizeof *plain);
    for (size_t i = 0; i < ops.n; i++) plain[i] = ops.v[i].op;
    CHECK(src_stage_reset(app->src_stage, plain, ops.n, &err));
    free(plain);
    src_stage_ops_free(&ops);
    StrList written = {0};
    CHECK(src_stage_commit(app->src_stage, &written, &err));
    CHECK(written.n > 0);
    strlist_free(&written);
    CHECK(src_stage_reset(app->src_stage, NULL, 0, &err));
    src_patch_err_free(&err);
    app_refresh_src_panels(app, false);
    app_refresh_assist_panel(app);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    frame_data_extract_timer_durations(tmp, 0x07, &timers);
    for (size_t i = 0; i < timers.n; i++)
        if (!strcmp(timers.v[i].macro, "pl07_sp_charge")) CHECK_INT_EQ(timers.v[i].frames, old + 30);
    frame_data_timers_free(&timers);
    APP_TEST_REQUIRE(smap_get(&app->timer_vars, "pl07_sp_charge", &v));
    CHECK_INT_EQ(atoll(tkc_var_get(tk, v.p)), old + 30); /* the rebuilt row shows the saved value */
    now = real_src(0x07);
    CHECK_STR_EQ(now, before);
    free(now);
    free(before);
    free(tmp);
    app_test_shared_end();
}

/* TooltipCoverageTests, tools/move_editor/test_tooltips.py */
static void test_assist_rows_and_timer_rows_get_tips_when_rebuilt(void)
{
    OPEN(0x1C);
    app_refresh_assist_panel(app); /* the slots keep their widgets, the timer rows are made again */
    TKC(tk, "update", "idletasks");
    static const char *const checked[] = {"TLabel", "Label", "TEntry", "Entry", "TSpinbox", "TCombobox",
                                          "TCheckbutton", "Checkbutton", "TButton", "Button", "TScale", "Scale",
                                          "Text", "Canvas"};
    StrList all = {0};
    walk(tk, app->assist_box, &all);
    walk(tk, app->timer_box, &all);
    size_t n = 0, missing = 0;
    for (size_t i = 0; i < all.n; i++) {
        char *c = wclass(tk, all.v[i]);
        bool is = false;
        for (size_t k = 0; k < sizeof checked / sizeof *checked; k++) is |= !strcmp(c, checked[k]);
        if (is) {
            n++;
            if (!tooltip_has(app->tips, all.v[i])) {
                missing++;
                fprintf(stderr, "app_assists: no tooltip: %s %s\n", c, all.v[i]);
            }
        }
        free(c);
    }
    CHECK(n > 0); /* Mega Man has assist or timer rows */
    CHECK_INT_EQ(missing, 0);
    strlist_free(&all);
    app_test_shared_end();
}

/* EditorStanceTests, tools/move_editor/test_catalog_forms.py (the _jump_to_macro case, on the real Spider-Man; the
 * page rows are hidden so the stance filter is what picks) */
static void test_the_app_callers(void)
{
    OPEN(0x0C);
    APP_TEST_REQUIRE(app->char_catalog != NULL);
    McDefs *defs = move_catalog_src_parse_defs(app->repo_root, app->char_id);
    SmapVal v;
    bool has = smap_get(&defs->values, "pl0c_sp_swing", &v);
    const McMove *mv = move_catalog_catalog_move_for_sp(app->char_catalog, has, has ? v.i : 0);
    move_catalog_src_defs_free(defs);
    APP_TEST_REQUIRE(mv != NULL);
    const char *vkey = editor_data_assist_version(mv, true, 1);
    McStatePtrs st = move_catalog_move_states_for(mv, vkey, editor_data_move_air(mv, NULL, NULL), false);
    const McState *want = app_pick_primary_mc_state(app, st.n ? &st : &mv->states);
    size_t n_moves = app->editor_moves.n;
    app->editor_moves.n = 0; /* no page row */
    app_jump_to_macro(app, "pl0c_sp_swing", true, 1);
    app->editor_moves.n = n_moves;
    CHECK(want != NULL);
    CHECK(app->current_action != NULL);
    if (want && app->current_action) {
        CHECK_INT_EQ(app->current_action->group, want->group);
        CHECK_INT_EQ(app->current_action->anim_idx, want->anim);
    }
    if (want && st.n) { /* the state is one of the command's stance */
        bool in = false;
        for (size_t i = 0; i < st.n; i++) in |= st.v[i] == want;
        CHECK(in);
    }
    VEC_FREE(&st);
    /* with its page row the move itself is picked */
    app_jump_to_macro(app, "pl0c_sp_swing", true, 1);
    CHECK(app->current_editor_move != NULL); /* the page has the move's row */
    if (app->current_editor_move) CHECK_STR_EQ(app->current_editor_move->catalog_key, mv->key);
    app_test_shared_end();
}

static void test_counter_row_labels_and_multi_thc_slot(void)
{
    {
        OPEN(0x00);
        FdAssists infos = {0};
        src_stage_assists(app->src_stage, &infos);
        size_t same = 0, diff = 0;
        for (size_t i = 0; i < infos.n; i++) {
            if (!infos.v[i].counter_macro || !*infos.v[i].counter_macro) continue;
            if (frame_data_assist_counter_differs(&infos.v[i])) diff++;
            else same++;
        }
        frame_data_assists_free(&infos);
        CHECK_INT_EQ(has_label(tk, app->assist_box, "same move as the assist (changes with it)"), same > 0);
        CHECK_INT_EQ(has_label(tk, app->assist_box, "(not the assist's move: edited on its own)"), diff > 0);
        app_test_shared_end();
    }
    OPEN(0x2F);
    FdPersonalSites e = {0};
    src_stage_unison_entries(app->src_stage, &e);
    APP_TEST_REQUIRE(e.n > 3);
    SmapVal v;
    APP_TEST_REQUIRE(smap_get(&app->assist_thc, "gamma", &v));
    const AppAssistThcRows *rows = v.p;
    size_t want = 0;
    for (size_t i = 0; i < e.n; i++) {
        if (e.v[i].slot < 2) continue;
        want++;
        char t[32];
        snprintf(t, sizeof t, "THC hyper %" PRId64 ":", e.v[i].slot);
        CHECK(has_label(tk, app->assist_box, t));
    }
    CHECK_INT_EQ(rows->n, want);
    for (size_t i = 0; i < rows->n; i++) {
        CHECK(rows->v[i].has_arg);
        CHECK_INT_EQ(rows->v[i].arg, rows->v[i].key);
        if (i) CHECK(rows->v[i - 1].key < rows->v[i].key);
    }
    APP_TEST_REQUIRE(smap_get(&app->assist_thc, "alpha", &v));
    rows = v.p;
    for (size_t i = 0; i < rows->n; i++) CHECK(!rows->v[i].has_arg);
    CHECK(has_label(tk, app->assist_box, "THC hyper:"));
    /* a level edit on one THC row of the gamma slot names its entry */
    if (want) {
        const AppAssistThcRow *r = NULL;
        APP_TEST_REQUIRE(smap_get(&app->assist_thc, "gamma", &v));
        rows = v.p;
        const FdPersonalSite *cur = NULL;
        for (size_t i = 0; i < rows->n && !r; i++)
            for (size_t j = 0; j < e.n; j++)
                if (e.v[j].slot == rows->v[i].key && e.v[j].has_level) {
                    r = &rows->v[i];
                    cur = &e.v[j];
                }
        if (r) {
            int64_t key = r->key;
            tkc_var_set(tk, r->lvar, cur->level ? "L" : "H");
            app_assist_changed(app, "gamma", "thc_level", true, key);
            CHECK_INT_EQ(app->src_stage->ops.n, 1);
            if (app->src_stage->ops.n) {
                CHECK_STR_EQ(app->src_stage->ops.v[0].op.kind, "unison");
                CHECK(app->src_stage->ops.v[0].op.entry.set);
                CHECK_INT_EQ(app->src_stage->ops.v[0].op.entry.v, key);
            }
        }
    }
    frame_data_personal_sites_free(&e);
    app_test_shared_end();
}

static void test_invalid_offset_and_timer_refresh_silently(void)
{
    {
        OPEN(0x00);
        Shown shown = {0};
        tkc_set_msg_hook(tk, record, &shown);
        Staged beta = staged(app, "beta");
        const char *old_var = wv(app, "beta", "offset");
        tkc_var_set(tk, old_var, "abc");
        size_t depth = app->undo_stack.n;
        app_assist_changed(app, "beta", "offset", false, 0);
        const char *nv = wv(app, "beta", "offset");
        CHECK(nv != NULL);
        char want[32];
        snprintf(want, sizeof want, "%" PRId64, beta.offset);
        if (nv) CHECK_STR_EQ(tkc_var_get(tk, nv), want); /* the panel shows the staged value again */
        tkc_var_set(tk, wv(app, "beta", "offset"), "\xD9\xA7"); /* U+0667, ARABIC-INDIC DIGIT SEVEN */
        app_assist_changed(app, "beta", "offset", false, 0);
        tkc_var_set(tk, wv(app, "beta", "offset"), " 7.5 ");
        app_assist_changed(app, "beta", "offset", false, 0);
        tkc_var_set(tk, wv(app, "beta", "offset"), "999999999999999999999x"); /* malformed before it overflows */
        app_assist_changed(app, "beta", "offset", false, 0);
        CHECK_INT_EQ(shown.titles.n, 0);
        tkc_var_set(tk, wv(app, "beta", "offset"), "-12345678901234567890_");
        app_assist_changed(app, "beta", "offset", false, 0);
        CHECK_INT_EQ(shown.titles.n, 0);
        CHECK_INT_EQ(app->src_stage->ops.n, 0);
        CHECK_INT_EQ(app->undo_stack.n, depth);
        /* a number too long for int64: refused by the writer's bounds, nothing staged */
        tkc_var_set(tk, wv(app, "beta", "offset"), "123456789012345678901234");
        app_assist_changed(app, "beta", "offset", false, 0);
        CHECK_INT_EQ(app->src_stage->ops.n, 0);
        CHECK_INT_EQ(shown.errors, 1);
        CHECK_INT_EQ(app->undo_stack.n, depth);
        /* spaces around a number are stripped */
        tkc_var_set(tk, wv(app, "beta", "offset"), " 1_2 ");
        app_assist_changed(app, "beta", "offset", false, 0);
        CHECK_INT_EQ(staged(app, "beta").offset, 12);
        tkc_set_msg_hook(tk, app_test_answer_no, NULL);
        shown_free(&shown);
        app_test_shared_end();
    }
    OPEN(0x07);
    Shown shown = {0};
    tkc_set_msg_hook(tk, record, &shown);
    SmapVal v;
    APP_TEST_REQUIRE(smap_get(&app->timer_vars, "pl07_sp_charge", &v));
    char *old = util_xstrdup(tkc_var_get(tk, v.p));
    tkc_var_set(tk, v.p, "x1");
    app_timer_changed(app, "pl07_sp_charge");
    APP_TEST_REQUIRE(smap_get(&app->timer_vars, "pl07_sp_charge", &v));
    tkc_var_set(tk, v.p, "123456789012345678901234567890y");
    app_timer_changed(app, "pl07_sp_charge");
    CHECK_INT_EQ(shown.titles.n, 0);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    APP_TEST_REQUIRE(smap_get(&app->timer_vars, "pl07_sp_charge", &v));
    CHECK_STR_EQ(tkc_var_get(tk, v.p), old);
    app_timer_changed(app, "pl07_sp_charge"); /* unchanged: nothing staged */
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    app_timer_changed(app, "no_such_timer");
    tkc_set_msg_hook(tk, app_test_answer_no, NULL);
    free(old);
    shown_free(&shown);
    app_test_shared_end();
}

static void test_unpatchable_timer_and_no_assist_slots(void)
{
    {
        OPEN(0x0A);
        CHECK(has_label(tk, app->timer_box, "no single number to edit in the source"));
        CHECK(has_label(tk, app->timer_box, "Timers & installs (Timer_Gauge_Set)"));
        app_test_shared_end();
    }
    OPEN(0x00);
    app_test_shared_taint(); /* the test writes into the stage's mirror */
    CHECK(!has_label(tk, app->assist_box, "This character has no assist slots."));
    /* the mirror (a scratch copy under test_tmp) without the assist routine: no slot to show */
    char *p = util_path_join(app->src_stage->mirror, "src/s_pl00.c");
    char *text = util_read_text(p);
    APP_TEST_REQUIRE(text != NULL);
    char *at = strstr(text, "void\tpl00_sp_assist( PLAYER_WORK *pl_w )\n");
    if (!at) free(text);
    APP_TEST_REQUIRE(at != NULL);
    memcpy(at + strlen("void\tpl00_sp_assis"), "q", 1);
    CHECK(util_write_text(p, text));
    free(text);
    free(p);
    app_refresh_assist_panel(app);
    CHECK(has_label(tk, app->assist_box, "This character has no assist slots."));
    CHECK_INT_EQ(smap_len(&app->assist_widgets), 0);
    app_test_shared_end();
}

/* the mirror's pl00_sp_zero renamed: the twin of the assist routine is missing, the writer asks for twin=False */
static void break_twin(App *app)
{
    char *p = util_path_join(app->src_stage->mirror, "src/s_pl00.c");
    char *text = util_read_text(p);
    CHECK(text != NULL);
    char *at = text ? strstr(text, "void\tpl00_sp_zero( PLAYER_WORK *pl_w )\n") : NULL;
    CHECK(at != NULL);
    if (at) {
        memcpy(at + strlen("void\tpl00_sp_zer"), "q", 1);
        CHECK(util_write_text(p, text));
    }
    free(text);
    free(p);
}

static void test_twin_prompt_confirm_and_cancel(void)
{
    OPEN(0x00);
    app_test_shared_taint(); /* break_twin writes into the stage's mirror */
    break_twin(app);
    Staged alpha = staged(app, "alpha");
    APP_TEST_REQUIRE(alpha.found && alpha.has_level);
    SrcOp op = SRC_OP("assist", "alpha");
    op.level = SRC_PATCH_INT(1 - alpha.level);
    Shown shown = {0};
    shown.answer = TKC_MSG_NO;
    tkc_set_msg_hook(tk, record, &shown);
    size_t depth = app->undo_stack.n;
    CHECK(!app_stage_op(app, &op));
    CHECK_INT_EQ(shown.yesno, 1);
    CHECK_INT_EQ(shown.errors, 0);
    if (shown.titles.n) {
        CHECK_STR_EQ(shown.titles.v[0], "Change one routine only?");
        CHECK(strstr(shown.msgs.v[0], "twin=False") != NULL);
        CHECK(strstr(shown.msgs.v[0], "\n\nChange plXX_sp_assist alone and leave the twin routine as it is?") !=
              NULL);
    }
    CHECK_INT_EQ(app->undo_stack.n, depth);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CHECK(!app->dirty_src_c);

    shown.answer = TKC_MSG_YES;
    CHECK(app_stage_op(app, &op));
    CHECK_INT_EQ(shown.yesno, 2);
    CHECK_INT_EQ(shown.errors, 0);
    CHECK_INT_EQ(app->undo_stack.n, depth + 1);
    APP_TEST_REQUIRE(app->src_stage->ops.n == 1);
    CHECK(!app->src_stage->ops.v[0].op.twin);
    CHECK_INT_EQ(staged(app, "alpha").level, 1 - alpha.level);
    CHECK(app->dirty_src_c);
    char want[160];
    snprintf(want, sizeof want, "Staged assist alpha level=%" PRId64 " (Save writes it", 1 - alpha.level);
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), want));
    tkc_set_msg_hook(tk, app_test_answer_no, NULL);
    shown_free(&shown);
    app_test_shared_end();
}

/* Private editor: the test destroys the assist page's frame, which the next test would still need, and ends on
 * app_test_close, where a double free or a dangling timer crashes. */
static void test_defer_src_edit_cancels_previous_and_cleans_up(void)
{
    OPEN_PRIVATE(0x00);
    char *sp = find_widget(tk, app->assist_box, "TSpinbox", NULL);
    CHECK(sp != NULL);
    if (!sp) {
        app_test_close(app, &errors);
        return;
    }
    Staged alpha = staged(app, "alpha");
    TKC(tk, "ttk::spinbox::Spin", sp, "1"); /* the up arrow */
    TKC(tk, "ttk::spinbox::Spin", sp, "1"); /* the up arrow */
    CHECK_INT_EQ(smap_len(&app->src_after), 1); /* the second click replaced the first's timer */
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    for (int ms = 0; ms < 2000 && smap_len(&app->src_after); ms += 5) app_test_pump(tk, 5); /* the debounce fires */
    CHECK_INT_EQ(smap_len(&app->src_after), 0);
    CHECK_INT_EQ(app->src_stage->ops.n, 1); /* one edit for the run of clicks */
    CHECK_INT_EQ(staged(app, "alpha").offset, alpha.offset + 2);
    free(sp);
    /* a click, then the workspace goes before the timer fires */
    app_refresh_assist_panel(app);
    sp = find_widget(tk, app->assist_box, "TSpinbox", NULL);
    CHECK(sp != NULL);
    if (!sp) {
        app_test_close(app, &errors);
        return;
    }
    TKC(tk, "ttk::spinbox::Spin", sp, "1"); /* the up arrow */
    CHECK_INT_EQ(smap_len(&app->src_after), 1);
    TKC(tk, "winfo", "parent", app->assist_box);
    char *f_as = util_xstrdup(tkc_result(tk));
    tkc_destroy(tk, f_as);
    CHECK(app->assist_box == NULL);
    CHECK_INT_EQ(smap_len(&app->src_after), 0);
    CHECK_INT_EQ(smap_len(&app->assist_widgets), 0);
    app_test_pump(tk, 700);
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    app_refresh_assist_panel(app); /* unbuilt: nothing */
    app_assist_changed(app, "alpha", "offset", false, 0);
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    free(f_as);
    free(sp);
    app_test_close(app, &errors); /* a double free or a dangling timer crashes here */
}

/* Private editor: the test is about app_free with a timer still pending. */
static void test_refresh_then_free_neither_leaks_nor_double_frees(void)
{
    OPEN_PRIVATE(0x2F);
    for (int i = 0; i < 3; i++) app_refresh_assist_panel(app);
    char *sp = find_widget(tk, app->assist_box, "TSpinbox", NULL);
    if (sp) TKC(tk, "ttk::spinbox::Spin", sp, "1"); /* the up arrow: a timer still pending at app_free */
    free(sp);
    CHECK(smap_len(&app->assist_widgets) == 3);
    app_test_close(app, &errors);
}

static void test_jump_to_macro_miss_messages(void)
{
    OPEN(0x00);
    app_jump_to_macro(app, "pl00_sp_no_such_move", false, 0);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "pl00_sp_no_such_move: no move of that name in the catalog.");
    /* Jump to Assist Move: the staged slot's move, from another move */
    FdAssists infos = {0};
    src_stage_assists(app->src_stage, &infos);
    const FdAssistInfo *alpha = info_of(&infos, "alpha");
    if (!alpha) frame_data_assists_free(&infos);
    APP_TEST_REQUIRE(alpha != NULL);
    McDefs *defs = move_catalog_src_parse_defs(app->repo_root, app->char_id);
    SmapVal v;
    bool has = smap_get(&defs->values, alpha->macro, &v);
    const McMove *mv = move_catalog_catalog_move_for_sp(app->char_catalog, has, has ? v.i : 0);
    move_catalog_src_defs_free(defs);
    const EdMove *target = NULL, *first = NULL, *start = NULL;
    if (mv) {
        const char *vkey = editor_data_assist_version(mv, alpha->has_level, alpha->level);
        for (size_t i = 0; i < app->editor_moves.n && !target; i++) {
            const EdMove *m = &app->editor_moves.v[i];
            if (strcmp(m->catalog_key, mv->key) || !strcmp(m->category, "Assists")) continue;
            if (!first) first = m;
            if (!strcmp(m->vkey, vkey)) target = m;
        }
    }
    frame_data_assists_free(&infos);
    if (!target) target = first;
    APP_TEST_REQUIRE(target != NULL);
    for (size_t i = 0; i < app->editor_moves.n && !start; i++) {
        const EdMove *m = &app->editor_moves.v[i];
        if (strcmp(m->catalog_key, target->catalog_key) && m->states.n) start = m;
    }
    APP_TEST_REQUIRE(start != NULL);
    app_pick_editor_move(app, start);
    APP_TEST_REQUIRE(app->current_editor_move == start);
    const ActionEntry *start_action = app->current_action;
    app_jump_to_assist_move(app, "alpha");
    CHECK(app->current_editor_move == target);
    CHECK(app->current_action != NULL && app->current_action != start_action);
    /* the Move tree's selection is a row of the target */
    TKC(tk, move_tree_view_view(app->move_tree), "selection");
    StrList sel = tkc_result_list(tk);
    CHECK_INT_EQ(sel.n, 1);
    if (sel.n == 1) {
        const SgEntry *e = NULL;
        const SgItem *item = NULL;
        CHECK(move_tree_view_row(app->move_tree, sel.v[0], &e, &item));
        SgEditorMove sm;
        editor_data_sg_move(target, &sm);
        char *ek = state_groups_editor_key(&sm);
        state_groups_editor_move_free(&sm);
        SmapVal cv;
        bool mine = e && e->key && !strcmp(e->key, ek);
        if (e && e->key && !mine && smap_get(&app->cat_by_key, e->key, &cv))
            mine = !strcmp(((const McMove *)cv.p)->key, target->catalog_key);
        CHECK(mine);
        free(ek);
    }
    strlist_free(&sel);
    app_test_shared_end();
}

/* ---- Strider's Legion countdowns (mvc2-naomi-dc-5hr.7.5.2) ---- */

#define LEGION_SUMMON "pl05_legion_summon_window"
#define LEGION_HOLD "pl05_legion_post_summon_hold"

/* a scratch copy of a character's stage files (and every character's header, which the stage mirrors) */
static char *scratch_stage_root(int64_t cid, const char *name)
{
    char *tmp = util_path_join(test_tmp(), name);
    StrList files = src_stage_stage_files(cid);
    for (int ch = 0; ch < 0x3b; ch++) {
        char hdr[32];
        snprintf(hdr, sizeof hdr, "include/pl%02x_def.h", ch);
        strlist_push(&files, hdr);
    }
    for (size_t i = 0; i < files.n; i++) {
        char *from = util_path_join(test_root(), files.v[i]);
        if (util_file_exists(from)) {
            char *to = util_path_join(tmp, files.v[i]);
            char *dir = util_xstrndup(to, (size_t)(strrchr(to, '/') - to));
            util_mkdirs(dir);
            char *t = util_read_text(from);
            CHECK(util_write_text(to, t));
            free(t);
            free(dir);
            free(to);
        }
        free(from);
    }
    strlist_free(&files);
    return tmp;
}

/* the lines of a text, split at "\n" */
static StrList text_lines(const char *t)
{
    StrList l = {0};
    for (const char *p = t; p;) {
        const char *nl = strchr(p, '\n');
        char *s = nl ? util_xstrndup(p, (size_t)(nl - p)) : util_xstrdup(p);
        strlist_push(&l, s);
        free(s);
        p = nl ? nl + 1 : NULL;
    }
    return l;
}

/* the 1-based line of the first line equal to want after the line that starts with after; 0 for none */
static int64_t line_after(const StrList *l, const char *after, const char *want)
{
    bool in = false;
    for (size_t i = 0; i < l->n; i++) {
        if (!in) in = util_startswith(l->v[i], after);
        else if (!strcmp(l->v[i], want)) return (int64_t)i + 1;
    }
    return 0;
}

/* the value the panel's spinbox of a timer key shows; -1 when the panel has no spinbox for it */
static int64_t timer_shown(App *app, const char *key)
{
    SmapVal v;
    int64_t n = -1;
    if (!smap_get(&app->timer_vars, key, &v)) return -1;
    if (!util_py_int(tkc_var_get(app->tk, v.p), 10, &n)) return -1;
    return n;
}

static void set_timer(App *app, const char *key, int64_t frames)
{
    SmapVal v;
    CHECK(smap_get(&app->timer_vars, key, &v));
    if (!smap_get(&app->timer_vars, key, &v)) return;
    tkc_var_set_int(app->tk, v.p, frames);
    app_timer_changed(app, key);
}

/* legion_wait sets timer0 = 48 (the summon window) and legion_move timer0 = 8 (the hold before legion_keep goes to
 * 22:33): two distinct rows of the Assists & Timers panel, staged, undone, written to a scratch copy and read back, and
 * only those two numbers change. */
static void test_the_two_legion_countdowns_are_their_own_controls(void)
{
    char *tmp = scratch_stage_root(0x05, "assists_legion");
    char *before = real_src(0x05);
    char *opath = util_path_join(test_root(), "src/s_pl05.c");
    char *orig = util_read_text(opath);
    free(opath);
    StrList ol = text_lines(orig ? orig : "");
    int64_t summon_line = line_after(&ol, "static void legion_wait(", "\t\tpl_w->timer0 = 48 ;");
    int64_t hold_line = line_after(&ol, "static void legion_move(", "\t\tpl_w->timer0 = 8 ;");
    CHECK(summon_line > 0 && hold_line > summon_line);
    OPEN(0x05);
    app_test_shared_taint(); /* the stage goes to a scratch repo below */

    /* the panel shows both, with their names, values and sites, next to the Ouroboros install timer */
    CHECK_INT_EQ(timer_shown(app, LEGION_SUMMON), 48);
    CHECK_INT_EQ(timer_shown(app, LEGION_HOLD), 8);
    CHECK(timer_shown(app, "pl05_sp_ouroboros") > 0);
    char want[128];
    snprintf(want, sizeof want, "Legion summon window  Dur:48F  (s_pl05.c:%lld)", (long long)summon_line);
    char *row = find_widget(tk, app->timer_box, "TLabel", want);
    CHECK(row != NULL);
    const ToolTip *tt = row ? tooltip_of(app->tips, row) : NULL;
    const char *tip = tt ? tooltip_text(tt) : NULL; /* not the Timer_Gauge_Set tip */
    CHECK(tip && strstr(tip, "legion_wait sets timer0 = 48") && strstr(tip, "no Timer_Gauge_Set gauge"));
    free(row);
    snprintf(want, sizeof want, "Legion post-summon hold  Dur:8F  (s_pl05.c:%lld)", (long long)hold_line);
    CHECK(has_label(tk, app->timer_box, want));
    CHECK(has_label(tk, app->timer_box, "Move countdowns (set in the move's code, no gauge)"));
    FdTimers plain = {0}; /* the movelist and dump reader keeps only the Timer_Gauge_Set installs */
    frame_data_extract_timer_durations(test_root(), 0x05, &plain);
    for (size_t i = 0; i < plain.n; i++)
        CHECK(strcmp(plain.v[i].macro, LEGION_SUMMON) && strcmp(plain.v[i].macro, LEGION_HOLD));
    frame_data_timers_free(&plain);

    /* both staged as their own ops; the real sources stay as they are */
    set_timer(app, LEGION_SUMMON, 120);
    set_timer(app, LEGION_HOLD, 45);
    APP_TEST_REQUIRE(app->src_stage->ops.n == 2);
    CHECK_STR_EQ(app->src_stage->ops.v[0].op.kind, "timer");
    CHECK_STR_EQ(app->src_stage->ops.v[0].op.key, LEGION_SUMMON);
    CHECK_STR_EQ(app->src_stage->ops.v[1].op.kind, "timer");
    CHECK_STR_EQ(app->src_stage->ops.v[1].op.key, LEGION_HOLD);
    app_refresh_assist_panel(app);
    CHECK_INT_EQ(timer_shown(app, LEGION_SUMMON), 120);
    CHECK_INT_EQ(timer_shown(app, LEGION_HOLD), 45);
    char *now = real_src(0x05);
    CHECK_STR_EQ(now, before);
    free(now);

    /* undo takes back the hold only; redo brings it again */
    app_undo(app);
    app_refresh_assist_panel(app);
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    CHECK_INT_EQ(timer_shown(app, LEGION_SUMMON), 120);
    CHECK_INT_EQ(timer_shown(app, LEGION_HOLD), 8);
    app_redo(app);
    app_refresh_assist_panel(app);
    CHECK_INT_EQ(app->src_stage->ops.n, 2);
    CHECK_INT_EQ(timer_shown(app, LEGION_HOLD), 45);

    /* written to the scratch copy: exactly the two numbers change */
    SrcStageOpVec ops = src_stage_ops_copy(app->src_stage->ops.v, app->src_stage->ops.n);
    src_stage_close(app->src_stage);
    SrcPatchErr err = {0};
    CHECK(src_stage_open(app->src_stage, tmp, 0x05, &err));
    SrcOp *flat = util_xmalloc(ops.n * sizeof *flat);
    for (size_t i = 0; i < ops.n; i++) flat[i] = ops.v[i].op;
    CHECK(src_stage_reset(app->src_stage, flat, ops.n, &err));
    free(flat);
    src_stage_ops_free(&ops);
    StrList written = {0};
    CHECK(src_stage_commit(app->src_stage, &written, &err));
    CHECK_INT_EQ(written.n, 1);
    if (written.n) CHECK(strstr(written.v[0], "s_pl05.c") != NULL);
    strlist_free(&written);
    CHECK(src_stage_reset(app->src_stage, NULL, 0, &err));
    char *path = util_path_join(tmp, "src/s_pl05.c");
    char *out = util_read_text(path);
    StrList nl = text_lines(out ? out : "");
    CHECK_INT_EQ(nl.n, ol.n);
    size_t changed = 0;
    for (size_t i = 0; i < nl.n && i < ol.n; i++) {
        if (!strcmp(nl.v[i], ol.v[i])) continue;
        changed++;
        if ((int64_t)i + 1 == summon_line) CHECK_STR_EQ(nl.v[i], "\t\tpl_w->timer0 = 120 ;");
        else if ((int64_t)i + 1 == hold_line) CHECK_STR_EQ(nl.v[i], "\t\tpl_w->timer0 = 45 ;");
        else CHECK(0);
    }
    CHECK_INT_EQ(changed, 2);
    strlist_free(&nl);

    /* read back: the rebuilt panel shows the written values */
    app_refresh_src_panels(app, false);
    app_refresh_assist_panel(app);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CHECK_INT_EQ(timer_shown(app, LEGION_SUMMON), 120);
    CHECK_INT_EQ(timer_shown(app, LEGION_HOLD), 45);

    /* fail closed: a second timer0 assignment in legion_wait leaves no summon control, the hold stays */
    src_stage_close(app->src_stage);
    char *amb = util_xstrdup(out ? out : "");
    char *at = strstr(amb, "\t\tpl_w->timer0 = 120 ;");
    CHECK(at != NULL);
    if (at) {
        StrBuf sb;
        sb_init(&sb);
        sb_putn(&sb, amb, (size_t)(at - amb));
        sb_puts(&sb, "\t\tpl_w->timer0 = 7 ;\n");
        sb_puts(&sb, at);
        CHECK(util_write_text(path, sb.s));
        sb_free(&sb);
    }
    CHECK(src_stage_open(app->src_stage, tmp, 0x05, &err));
    app_refresh_assist_panel(app);
    CHECK_INT_EQ(timer_shown(app, LEGION_SUMMON), -1);
    CHECK_INT_EQ(timer_shown(app, LEGION_HOLD), 45);
    src_patch_err_free(&err);
    free(amb);
    free(out);
    free(path);

    now = real_src(0x05);
    CHECK_STR_EQ(now, before);
    free(now);
    free(before);
    strlist_free(&ol);
    free(orig);
    free(tmp);
    app_test_shared_end();
}

void suite_app_assists(void)
{
    test_21_assist_and_timer_metadata_load();
    /* One editor for the suite (app_test.h), the tests in an order that keeps a character on screen as long as it can.
     * The ones that write into the stage's mirror or point the stage at a scratch repo call app_test_shared_taint. */
    test_22_staged_assist_edits_change_the_view_and_undo_redo();
    test_23_refusal_text_is_shown_unchanged_and_stages_nothing();
    test_jump_to_macro_miss_messages();
    test_counter_row_labels_and_multi_thc_slot();
    test_assist_rows_and_timer_rows_get_tips_when_rebuilt();
    test_the_app_callers();
    test_the_two_legion_countdowns_are_their_own_controls();
    test_26_app_writes_staged_ops_and_timer_spinbox_stages();
    test_invalid_offset_and_timer_refresh_silently();
    test_24_counter_that_differs_is_its_own_value();
    test_twin_prompt_confirm_and_cancel();
    test_unpatchable_timer_and_no_assist_slots();
    app_test_shared_close();
    /* each opens its own editor, after the shared one is closed */
    test_defer_src_edit_cancels_previous_and_cleans_up();
    test_refresh_then_free_neither_leaks_nor_double_frees();
}
