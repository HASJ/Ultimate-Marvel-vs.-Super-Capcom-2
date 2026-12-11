/* Suite app_projectiles: the inspector's Projectiles tab (app_projectiles.c), through its widgets, on Ryu (00) loaded by
 * the shared editor on a withdrawn root. Each test puts back the move, the inspector tab, the workspace and the status
 * line it moved. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "test.h"

void suite_app_projectiles(void);

#define R(...) (TKC(tk, __VA_ARGS__), tkc_result(tk))

typedef struct {
    int move_index;
    char *insp_tab, *workspace, *status;
} KeptUi;

static KeptUi keep_ui(App *app)
{
    Tkc *tk = app->tk;
    KeptUi k;
    k.move_index = choice_model_current(&app->cb_move);
    k.insp_tab = util_xstrdup(R(app->insp, "index", "current"));
    k.workspace = util_xstrdup(R(app->workspaces, "select"));
    k.status = util_xstrdup(tkc_var_get(tk, app->var_status));
    return k;
}

static void restore_ui(App *app, KeptUi *k)
{
    Tkc *tk = app->tk;
    if (k->move_index >= 0) { /* the move again, its first state too (Go to shot moves to an fx state) */
        choice_model_set_current(&app->cb_move, k->move_index);
        app_on_move_selected(app);
    }
    TKC_TRY(tk, app->insp, "select", k->insp_tab); /* gone when it was the Projectiles tab of another move */
    TKC(tk, app->workspaces, "select", k->workspace);
    app_set_status(app, k->status);
    free(k->insp_tab);
    free(k->workspace);
    free(k->status);
}

/* Picks the first editor move of the Move list with this category whose label contains `label` (NULL: any), as the
 * user does. */
static const EdMove *pick(App *app, const char *category, const char *label)
{
    for (size_t i = 0; i < app->move_dd.n; i++) {
        const AppMoveDdRow *r = &app->move_dd.v[i];
        if (strcmp(r->kind, "move") || !r->em) continue;
        const EdMove *em = r->em;
        if (strcmp(em->category ? em->category : "", category)) continue;
        if (label && !strstr(em->label ? em->label : "", label)) continue;
        choice_model_set_current(&app->cb_move, (int)i);
        app_on_move_selected(app);
        return em;
    }
    fprintf(stderr, "app_projectiles: no move %s / %s\n", category, label ? label : "*");
    CHECK(0);
    return NULL;
}

static size_t n_tabs(App *app)
{
    Tkc *tk = app->tk;
    TKC(tk, app->insp, "tabs");
    StrList tabs = tkc_result_list(tk);
    size_t n = tabs.n;
    strlist_free(&tabs);
    return n;
}

/* every widget under path, path included */
static void walk(Tkc *tk, const char *path, StrList *out)
{
    strlist_push(out, path);
    if (!TKC_TRY(tk, "winfo", "children", path)) return;
    StrList ch = tkc_result_list(tk);
    for (size_t i = 0; i < ch.n; i++) walk(tk, ch.v[i], out);
    strlist_free(&ch);
}

/* The blocks of the Projectiles tab: its TLabelframe widgets, in order. */
static StrList blocks(App *app)
{
    Tkc *tk = app->tk;
    StrList all = {0}, out = {0};
    if (app->proj_tab) walk(tk, app->proj_tab, &all);
    for (size_t i = 0; i < all.n; i++)
        if (TKC_TRY(tk, "winfo", "class", all.v[i]) && !strcmp(tkc_result(tk), "TLabelframe")) strlist_push(&out, all.v[i]);
    strlist_free(&all);
    return out;
}

/* The first widget under root of this class with this -text, malloc'ed, or NULL. */
static char *find_text(Tkc *tk, const char *root, const char *class_name, const char *text)
{
    StrList all = {0};
    walk(tk, root, &all);
    char *found = NULL;
    for (size_t i = 0; i < all.n && !found; i++)
        if (TKC_TRY(tk, "winfo", "class", all.v[i]) && !strcmp(tkc_result(tk), class_name) &&
            TKC_TRY(tk, all.v[i], "cget", "-text") && !strcmp(tkc_result(tk), text))
            found = util_xstrdup(all.v[i]);
    strlist_free(&all);
    return found;
}

/* The text of the tab as its widgets hold it: each block's title, then its lines and buttons. Malloc'ed. */
static char *tab_text(App *app)
{
    Tkc *tk = app->tk;
    StrBuf sb;
    sb_init(&sb);
    StrList all = {0};
    if (app->proj_tab) walk(tk, app->proj_tab, &all);
    for (size_t i = 0; i < all.n; i++) {
        if (!TKC_TRY(tk, "winfo", "class", all.v[i])) continue;
        const char *cls = tkc_result(tk);
        const char *fmt = !strcmp(cls, "TLabelframe") ? "== %s ==\n"
                          : !strcmp(cls, "TLabel")    ? "%s\n"
                          : !strcmp(cls, "TButton")   ? "[%s]\n"
                                                      : NULL;
        if (!fmt) continue;
        bool disabled = !strcmp(cls, "TButton") && TKC_TRY(tk, all.v[i], "instate", "disabled") &&
                        !strcmp(tkc_result(tk), "1");
        TKC(tk, all.v[i], "cget", "-text");
        sb_printf(&sb, fmt, tkc_result(tk));
        if (disabled) sb_puts(&sb, "  (disabled)\n");
    }
    strlist_free(&all);
    return sb_take(&sb);
}

/* The first block's button with this text, malloc'ed, or NULL. */
static char *block_button(App *app, const char *text)
{
    StrList b = blocks(app);
    char *found = b.n ? find_text(app->tk, b.v[0], "TButton", text) : NULL;
    strlist_free(&b);
    return found;
}

static void test_the_tab_follows_the_shots_of_the_selected_move(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    KeptUi kept = keep_ui(app);

    /* a normal spawns no shot: the three tabs of today */
    CHECK(pick(app, "Normals", NULL) != NULL);
    CHECK_INT_EQ(n_tabs(app), 3);
    CHECK(app->proj_tab == NULL);

    /* Shinkuu Hadouken spawns its shots: a fourth tab, Projectiles, with a block named after shl00_ */
    CHECK(pick(app, "Hypers", "Shinkuu") != NULL);
    CHECK_INT_EQ(n_tabs(app), 4);
    CHECK(app->proj_tab != NULL);
    if (n_tabs(app) == 4) CHECK_STR_EQ(R(app->insp, "tab", "3", "-text"), "Projectiles");
    StrList b = blocks(app);
    CHECK(b.n >= 1);
    bool named = false;
    for (size_t i = 0; i < b.n; i++) named = named || strstr(R(b.v[i], "cget", "-text"), "shl00_") != NULL;
    CHECK(named);
    strlist_free(&b);

    /* back to the normal while the fourth tab is selected: three tabs, and a valid one selected (the first) */
    TKC(tk, app->insp, "select", "3");
    CHECK(pick(app, "Normals", NULL) != NULL);
    CHECK_INT_EQ(n_tabs(app), 3);
    CHECK(app->proj_tab == NULL);
    CHECK_STR_EQ(R(app->insp, "index", "current"), "0");

    restore_ui(app, &kept);
    app_test_shared_end();
}

static void test_go_to_shot_selects_an_fx_row(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    KeptUi kept = keep_ui(app);
    CHECK(pick(app, "Hypers", "Shinkuu") != NULL);
    char *go = block_button(app, "Go to shot");
    CHECK(go != NULL);
    if (go) {
        TKC(app->tk, go, "invoke");
        free(go);
        const SgEntry *e = NULL;
        const SgItem *it = NULL;
        CHECK(move_tree_view_selected(app->move_tree, &e, &it));
        CHECK(it != NULL && !strcmp(it->kind, "anim") && it->effect);
        if (it) CHECK(app->current_action && app->current_action->group == it->ref[0] &&
                      app->current_action->anim_idx == it->ref[1]);
        CHECK(app->proj_tab != NULL); /* the shot's state is the move's: the tab stays */
    }
    restore_ui(app, &kept);
    app_test_shared_end();
}

static void test_nothing_in_the_tab_is_editable_and_every_part_has_a_tooltip(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    KeptUi kept = keep_ui(app);
    CHECK(pick(app, "Hypers", "Shinkuu") != NULL);
    StrList all = {0};
    if (app->proj_tab) walk(tk, app->proj_tab, &all);
    static const char *const inputs[] = {"TEntry", "TSpinbox", "TCombobox", "TScale", "Entry", "Spinbox", "Scale",
                                         "Text", "Listbox", "TCheckbutton", "TRadiobutton"};
    size_t n_lines = 0, n_buttons = 0;
    for (size_t i = 0; i < all.n; i++) {
        const char *cls = R("winfo", "class", all.v[i]);
        bool input = false;
        for (size_t k = 0; k < sizeof inputs / sizeof inputs[0]; k++) input = input || !strcmp(cls, inputs[k]);
        char expr[256];
        snprintf(expr, sizeof expr, "%s (%s) is not an input", all.v[i], cls);
        test_check(__FILE__, __LINE__, !input, expr);
        bool part = !strcmp(cls, "TLabel") || !strcmp(cls, "TButton") || !strcmp(cls, "TLabelframe");
        n_lines += !strcmp(cls, "TLabel");
        n_buttons += !strcmp(cls, "TButton");
        snprintf(expr, sizeof expr, "%s (%s) has a tooltip", all.v[i], cls);
        if (part) test_check(__FILE__, __LINE__, tooltip_has(app->tips, all.v[i]), expr);
    }
    CHECK(n_lines >= 4);
    CHECK(n_buttons >= 2);
    strlist_free(&all);
    restore_ui(app, &kept);
    app_test_shared_end();
}

/* "Show with the move" opens the preview of the move (withdrawn with the root); the tab then shows the spawn ticks
 * from it. The text of the tab before and with the preview is written to test_tmp()/app_projectiles_shinkuu.txt. */
static void test_show_with_the_move_opens_the_preview_and_gives_the_spawn_ticks(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    KeptUi kept = keep_ui(app);
    CHECK(pick(app, "Hypers", "Shinkuu") != NULL);
    char *before = tab_text(app);
    CHECK(strstr(before, "Spawn tick: not known (the move's preview is built while this tab is shown)") != NULL);
    char *show = block_button(app, "Show with the move");
    CHECK(show != NULL);
    char *with = NULL;
    if (show) {
        TKC(tk, show, "invoke");
        free(show);
        CHECK(app_move_preview_total(app) > 0);
        /* the preview's toplevel stays withdrawn, as the root is */
        StrList top = {0};
        TKC(tk, "winfo", "children", ".");
        StrList ch = tkc_result_list(tk);
        for (size_t i = 0; i < ch.n; i++)
            if (TKC_TRY(tk, "winfo", "class", ch.v[i]) && !strcmp(tkc_result(tk), "Toplevel")) strlist_push(&top, ch.v[i]);
        strlist_free(&ch);
        for (size_t i = 0; i < top.n; i++) CHECK_STR_EQ(R("wm", "state", top.v[i]), "withdrawn");
        strlist_free(&top);
        with = tab_text(app);
        CHECK(strstr(with, "is built while this tab is shown") == NULL);
        CHECK(strstr(with, "[preview ticks, 1 = the move's first]") != NULL);
        app_close_move_preview(app);
        CHECK_INT_EQ(app_move_preview_total(app), 0);
    }
    char path[1024];
    snprintf(path, sizeof path, "%s/app_projectiles_shinkuu.txt", test_tmp());
    FILE *f = fopen(path, "wb");
    if (f) {
        fprintf(f, "---- Shinkuu Hadouken, no preview open ----\n%s\n---- with Preview whole move open ----\n%s",
                before, with ? with : "(not opened)\n");
        fclose(f);
    }
    free(before);
    free(with);
    restore_ui(app, &kept);
    app_test_shared_end();
}

/* Selects the Projectiles tab as a click does: the notebook's <<NotebookTabChanged>> runs. */
static void show_tab(App *app)
{
    Tkc *tk = app->tk;
    CHECK(app->proj_tab != NULL);
    if (!app->proj_tab) return;
    TKC(tk, app->insp, "select", app->proj_tab);
    tkc_update(tk);
}

/* The block whose title names this stem, malloc'ed, or NULL. */
static char *block_of(App *app, const char *stem)
{
    Tkc *tk = app->tk;
    StrList b = blocks(app);
    char *found = NULL;
    for (size_t i = 0; i < b.n && !found; i++)
        if (strstr(R(b.v[i], "cget", "-text"), stem)) found = util_xstrdup(b.v[i]);
    strlist_free(&b);
    return found;
}

/* The text of the block's line that starts with `head` ("Animation:", "Hitboxes:", "Attack row:", ...), malloc'ed;
 * the appears line holds "Spawn flag", "Set by" and "Spawn tick" on its lines. NULL when absent. */
static char *part_of(App *app, const char *block, const char *head)
{
    Tkc *tk = app->tk;
    StrList all = {0};
    walk(tk, block, &all);
    char *found = NULL;
    for (size_t i = 0; i < all.n && !found; i++) {
        if (!TKC_TRY(tk, "winfo", "class", all.v[i]) || strcmp(tkc_result(tk), "TLabel")) continue;
        TKC(tk, all.v[i], "cget", "-text");
        const char *t = tkc_result(tk);
        const char *at = strstr(t, head);
        if (at && (at == t || at[-1] == '\n')) found = util_xstrdup(t);
    }
    strlist_free(&all);
    return found;
}

/* The beam of Shinkuu Hadouken (shl00_01) picks its state with a computed number (shl00_01.c:175): the move tree lists
 * every state of group 25 as an fx row of the move, so the block takes its states from them; the move's preview, which
 * the tab builds when it is shown, without the preview window, adds the steps it showed (25:02 it never shows) and the
 * spawn tick. The tab's text is written to test_tmp()/app_projectiles_shinkuu_tab.txt and the build time to the report. */
static void test_the_beam_s_fx_rows_keep_what_the_preview_showed(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    KeptUi kept = keep_ui(app);
    tkc_var_set(tk, app->var_show_shots, "0"); /* the tab builds the preview, not the canvas */
    CHECK(pick(app, "Hypers", "Shinkuu") != NULL);
    int builds = app_projectiles_preview_builds(app);
    show_tab(app);
    CHECK_INT_EQ(app_projectiles_preview_builds(app), builds + 1);
    CHECK_INT_EQ(app_move_preview_total(app), 0); /* the preview window stays closed */
    char *beam = block_of(app, "shl00_01");
    CHECK(beam != NULL);
    if (beam) {
        char *anim = part_of(app, beam, "Animation:");
        CHECK(anim != NULL);
        if (anim) {
            CHECK(strstr(anim, "not known") == NULL);
            /* one line per state of group 25, in order: the ones the preview showed say so, 25:02 does not */
            size_t n = 0;
            for (const char *q = strstr(anim, "\n  25:"); q; q = strstr(q + 1, "\n  25:")) n++;
            CHECK_INT_EQ(n, 24);
            const char *s00 = strstr(anim, "\n  25:00 "), *s01 = strstr(anim, "\n  25:01 "), *s02 = strstr(anim, "\n  25:02 ");
            const char *s03 = strstr(anim, "\n  25:03 ");
            CHECK(s00 && s01 && s02 && s03 && s00 < s01 && s01 < s02 && s02 < s03);
            if (s00 && s01 && s02 && s03) {
                char *l00 = util_xstrndup(s00, (size_t)(s01 - s00)), *l02 = util_xstrndup(s02, (size_t)(s03 - s02));
                CHECK(strstr(l00, ": 1 steps, 30F; the preview showed step 1") != NULL);
                CHECK(strstr(l02, ": 1 steps, 30F") != NULL);
                CHECK(strstr(l02, "the preview showed") == NULL);
                free(l00);
                free(l02);
            }
            CHECK(strstr(anim, "; set by ") == NULL); /* every state is an fx row: none comes from the source alone */
        }
        char *boxes = part_of(app, beam, "Hitboxes:");
        CHECK(boxes != NULL);
        if (boxes) {
            CHECK(strstr(boxes, "\n  25:00 step 1, FrameBox#88, Attack Box 1: HitBox ID 98 ") != NULL); /* a head */
            CHECK(strstr(boxes, "\n  25:01 step 1, FrameBox#81, Attack Box 1: HitBox ID 95 ") != NULL); /* a part */
            CHECK(strstr(boxes, "\n  25:02 step 1, FrameBox#81, Attack Box 1: HitBox ID 95 ") != NULL);
            CHECK(strstr(boxes, "not known") == NULL);
            CHECK(strstr(boxes, "none") == NULL);
        }
        char *props = part_of(app, beam, "Attack row:");
        CHECK(props != NULL);
        if (props) CHECK(strstr(props, "pl00_at_shinkuu_beam") != NULL);
        char *appears = part_of(app, beam, "Spawn tick:");
        CHECK(appears != NULL);
        if (appears) {
            const char *t = strstr(appears, "Spawn tick: ");
            CHECK(t && t[12] >= '1' && t[12] <= '9');
        }
        free(anim);
        free(boxes);
        free(props);
        free(appears);
        free(beam);
    }
    /* shown again: the kept preview, no second build */
    TKC(tk, app->insp, "select", "0");
    tkc_update(tk);
    show_tab(app);
    CHECK_INT_EQ(app_projectiles_preview_builds(app), builds + 1);
    char *text = tab_text(app);
    char path[1024];
    snprintf(path, sizeof path, "%s/app_projectiles_shinkuu_tab.txt", test_tmp());
    FILE *f = fopen(path, "wb");
    if (f) {
        fprintf(f, "%s", text);
        fclose(f);
    }
    fprintf(stderr, "---- app_projectiles: the tab of Shinkuu Hadouken, shown ----\n%s---- end ----\n", text);
    free(text);
    fprintf(stderr, "app_projectiles: the tab's preview of Shinkuu Hadouken took %.3f s\n",
            app_projectiles_preview_secs(app));
    /* Go to shot of the beam selects its first fx row, 25:00 under Shinkuu Hadouken */
    beam = block_of(app, "shl00_01");
    char *go = beam ? find_text(tk, beam, "TButton", "Go to shot") : NULL;
    CHECK(go != NULL);
    if (go) {
        CHECK(tooltip_has(app->tips, go));
        bool off = TKC_TRY(tk, go, "instate", "disabled") && !strcmp(tkc_result(tk), "1");
        CHECK(!off);
        if (!off) {
            const SgEntry *move = app_current_tree_entry(app);
            TKC(tk, go, "invoke");
            const SgEntry *e = NULL;
            const SgItem *it = NULL;
            CHECK(move_tree_view_selected(app->move_tree, &e, &it));
            CHECK(e != NULL && e == move);
            CHECK(it != NULL && !strcmp(it->kind, "anim") && it->effect && it->ref[0] == 25 && it->ref[1] == 0);
        }
        free(go);
    }
    free(beam);
    tkc_var_set(tk, app->var_show_shots, "1");
    restore_ui(app, &kept);
    app_test_shared_end();
}

/* Not a check: over every move of Ryu with shots, the shots without an fx row under their move (an Animation part
 * with no fx state line), counted from the tab's widgets with the tab hidden. Written to the report. */
static void report_ryu_shots_without_fx_rows(void)
{
    App *app = app_test_shared_get(0x00);
    if (!app) return;
    Tkc *tk = app->tk;
    KeptUi kept = keep_ui(app);
    TKC(tk, app->insp, "select", "0");
    size_t moves = 0, shots = 0, no_fx = 0;
    StrList stems = {0}, stems_no_fx = {0};
    StrBuf list;
    sb_init(&list);
    for (size_t i = 0; i < app->move_dd.n; i++) {
        const AppMoveDdRow *r = &app->move_dd.v[i];
        if (strcmp(r->kind, "move") || !r->em) continue;
        /* the selection rebuilds move_dd: r is not used after it */
        char *label = util_xstrdup(r->em->label ? r->em->label : "?");
        choice_model_set_current(&app->cb_move, (int)i);
        app_on_move_selected(app);
        StrList b = blocks(app);
        if (b.n) moves++;
        for (size_t k = 0; k < b.n; k++) {
            char *title = util_xstrdup(R(b.v[k], "cget", "-text"));
            char *anim = part_of(app, b.v[k], "Animation:");
            size_t fx_lines = 0;
            for (const char *q = anim ? strstr(anim, "\n  ") : NULL; q; q = strstr(q + 1, "\n  ")) {
                const char *end = strchr(q + 1, '\n');
                size_t len = end ? (size_t)(end - q) : strlen(q);
                char *ln = util_xstrndup(q, len);
                if (!strstr(ln, "; set by ") && !strstr(ln, "the number is computed") && !strstr(ln, "rows of the preview"))
                    fx_lines++;
                free(ln);
            }
            shots++;
            char stem[16] = "";
            const char *at = strstr(title, "shl") ? strstr(title, "shl") : strstr(title, "pls");
            if (at) snprintf(stem, sizeof stem, "%.8s", at);
            bool have = false;
            for (size_t j = 0; j < stems.n && !have; j++) have = !strcmp(stems.v[j], stem);
            if (!have && stem[0]) strlist_push(&stems, stem);
            if (!fx_lines) {
                no_fx++;
                sb_printf(&list, "  %s: %s\n", label, title);
                have = false;
                for (size_t j = 0; j < stems_no_fx.n && !have; j++) have = !strcmp(stems_no_fx.v[j], stem);
                if (!have && stem[0]) strlist_push(&stems_no_fx, stem);
            }
            free(title);
            free(anim);
        }
        strlist_free(&b);
        free(label);
    }
    fprintf(stderr,
            "app_projectiles: Ryu: %zu moves with shots, %zu (move, shot) blocks, %zu of them without an fx row under "
            "their move; %zu shot files, %zu of them without an fx row under some move\n%s",
            moves, shots, no_fx, stems.n, stems_no_fx.n, list.s ? list.s : "");
    sb_free(&list);
    strlist_free(&stems);
    strlist_free(&stems_no_fx);
    restore_ui(app, &kept);
    app_test_shared_end();
}

/* While the Projectiles tab is not the selected one and the canvas's Shots switch is off, picking moves builds no
 * preview. With the switch on, picking the move builds its preview once, for the canvas, and showing the tab then reads
 * that one (app_shots.c keeps one preview for both). */
static void test_no_preview_is_built_while_the_tab_is_hidden(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    KeptUi kept = keep_ui(app);
    tkc_var_set(tk, app->var_show_shots, "0");
    CHECK(pick(app, "Hypers", "Shinkuu") != NULL);
    TKC(tk, app->insp, "select", "1");
    tkc_update(tk);
    int builds = app_projectiles_preview_builds(app);
    CHECK(pick(app, "Normals", NULL) != NULL);
    tkc_update(tk);
    CHECK(pick(app, "Hypers", "Shinkuu") != NULL);
    tkc_update(tk);
    CHECK(app->proj_tab != NULL);
    CHECK(strcmp(R(app->insp, "select"), app->proj_tab ? app->proj_tab : "") != 0);
    CHECK_INT_EQ(app_projectiles_preview_builds(app), builds);
    CHECK_INT_EQ(app_move_preview_total(app), 0);
    /* the switch on: the canvas builds the preview of the move, once; the tab shown builds no other */
    tkc_var_set(tk, app->var_show_shots, "1");
    app_redraw_canvas(app);
    CHECK_INT_EQ(app_projectiles_preview_builds(app), builds + 1);
    app_redraw_canvas(app);
    show_tab(app);
    CHECK_INT_EQ(app_projectiles_preview_builds(app), builds + 1);
    restore_ui(app, &kept);
    app_test_shared_end();
}

/* Picks the move of this category whose label is exactly `label`. */
static const EdMove *pick_exact(App *app, const char *category, const char *label)
{
    for (size_t i = 0; i < app->move_dd.n; i++) {
        const AppMoveDdRow *r = &app->move_dd.v[i];
        if (strcmp(r->kind, "move") || !r->em || strcmp(r->em->category ? r->em->category : "", category) ||
            strcmp(r->em->label ? r->em->label : "", label))
            continue;
        const EdMove *em = r->em; /* the selection rebuilds move_dd: r is not used after it */
        choice_model_set_current(&app->cb_move, (int)i);
        app_on_move_selected(app);
        return em;
    }
    fprintf(stderr, "app_projectiles: no move %s / %s\n", category, label);
    CHECK(0);
    return NULL;
}

/* The Speed part of the block of `stem` of the selected move, the tab shown; malloc'ed or NULL. */
static char *speed_of(App *app, const char *stem)
{
    show_tab(app);
    char *block = block_of(app, stem);
    char *sp = block ? part_of(app, block, "Speed per tick") : NULL;
    free(block);
    return sp;
}

/* The 1-based line of src/<file> that holds `text`, else 0; with *tbl_lp, *tbl_hp the spd_x of the first two rows of the
 * table that follows a line holding `table` (when table is not NULL). */
static int src_line(App *app, const char *file, const char *text, const char *table, int *tbl_lp, int *tbl_hp)
{
    char rel[64];
    snprintf(rel, sizeof rel, "src/%s", file);
    char *path = util_path_join(app->repo_root, rel);
    char *raw = util_read_text(path);
    free(path);
    int found = 0, n = 0, rows = -1;
    for (char *ln = raw; ln && *ln;) {
        char *end = strchr(ln, '\n');
        if (end) *end = '\0';
        n++;
        if (!found && strstr(ln, text)) found = n;
        if (table && rows < 0 && strstr(ln, table)) rows = 0;
        else if (rows >= 0 && rows < 2 && sscanf(ln, " { %d", rows ? tbl_hp : tbl_lp) == 1) rows++;
        ln = end ? end + 1 : NULL;
    }
    free(raw);
    return found;
}

/* The Speed line of Ryu's Hadouken: its fireball (shl00_00) flies at the table's spd_x (shl00_00_tbl, row 0 for LP and 1
 * for HP: atck_level + type * 2 in shl00_00_init), turned to face forward (shl00_00_shot_set negates it for disp_dir 1),
 * and the line names the assignment ew->spd.x = spd as a table, with the line its value comes from. */
static void test_the_speed_line_follows_the_table_of_ryu_s_fireball(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    KeptUi kept = keep_ui(app);
    tkc_var_set(tk, app->var_show_shots, "0");
    int lp_tbl = 0, hp_tbl = 0;
    int set_line = src_line(app, "shl00_00.c", "ew->spd.x = spd ;", "shl00_00_tbl[4]", &lp_tbl, &hp_tbl);
    int via_line = src_line(app, "shl00_00.c", "spd = dt->spd_x ;", NULL, NULL, NULL);
    CHECK(set_line > 0 && via_line > 0 && lp_tbl != 0 && hp_tbl != 0);
    double speed[2] = {0, 0}, units[2] = {0, 0};
    static const char *const labels[] = {"Hadouken (LP)", "Hadouken (HP)"};
    for (int v = 0; v < 2; v++) {
        CHECK(pick_exact(app, "Specials", labels[v]) != NULL);
        char *sp = speed_of(app, "shl00_00");
        CHECK(sp != NULL);
        if (!sp) continue;
        fprintf(stderr, "app_projectiles: %s: %s\n", labels[v], sp);
        const char *x = strstr(sp, "): x ");
        CHECK(x != NULL && sscanf(x, "): x %lf [%lf]", &speed[v], &units[v]) == 2);
        /* one speed from the first tick on: the fireball's last tick (it leaves the screen) is the only other */
        CHECK(strstr(sp, "for ticks 1-") != NULL);
        CHECK(strstr(sp, "; y 0") != NULL);
        CHECK(strstr(sp, "not known") == NULL);
        char want[96];
        snprintf(want, sizeof want, "a table (shl00_00.c:%d, its value from line %d)", set_line, via_line);
        CHECK(strstr(sp, want) != NULL);
        free(sp);
        TKC(tk, app->insp, "select", "0");
    }
    /* the table's numbers, forward: game units as the table holds them, dots by DOT_X (5/3 units a dot) */
    CHECK(units[0] == (double)-lp_tbl && units[1] == (double)-hp_tbl);
    CHECK(speed[0] > 0 && speed[1] > 0);
    CHECK((speed[1] > speed[0]) == (-hp_tbl > -lp_tbl));
    CHECK(speed[0] > units[0] * 0.6 - 0.06 && speed[0] < units[0] * 0.6 + 0.06);
    tkc_var_set(tk, app->var_show_shots, "1");
    restore_ui(app, &kept);
    app_test_shared_end();
}

/* Strider's Ouroboros (05): its preview makes no work of shl05_01, so the Speed line says so, and still names the
 * places of the file that set the speed. */
static void test_the_speed_line_says_when_the_preview_has_no_track(void)
{
    App *app = app_test_shared_get(0x05);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    KeptUi kept = keep_ui(app);
    tkc_var_set(tk, app->var_show_shots, "0");
    CHECK(pick(app, "Hypers", "Ouroboros") != NULL);
    char *sp = speed_of(app, "shl05_01");
    CHECK(sp != NULL);
    if (sp) {
        fprintf(stderr, "app_projectiles: Ouroboros: %s\n", sp);
        CHECK(strstr(sp, "): not known (the preview of this move made no work of this file)") != NULL);
        CHECK(strstr(sp, "\n  set by its code: ") != NULL);
    }
    free(sp);
    tkc_var_set(tk, app->var_show_shots, "1");
    restore_ui(app, &kept);
    app_test_shared_end();
}

void suite_app_projectiles(void)
{
    test_the_beam_s_fx_rows_keep_what_the_preview_showed();
    test_no_preview_is_built_while_the_tab_is_hidden();
    report_ryu_shots_without_fx_rows();
    test_the_tab_follows_the_shots_of_the_selected_move();
    test_go_to_shot_selects_an_fx_row();
    test_nothing_in_the_tab_is_editable_and_every_part_has_a_tooltip();
    test_show_with_the_move_opens_the_preview_and_gives_the_spawn_ticks();
    test_the_speed_line_follows_the_table_of_ryu_s_fireball();
    test_the_speed_line_says_when_the_preview_has_no_track(); /* last: it loads Strider */
    app_test_shared_close();
}
