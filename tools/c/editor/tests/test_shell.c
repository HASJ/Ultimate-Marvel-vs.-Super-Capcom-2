/* Suite shell: the shell of the move editor (editor/app_shell.c), on withdrawn roots with no main loop. Ports the
 * shell's part of tools/move_editor/test_layout_shell.py (LayoutShellTests) and test_keyboard2.py (KeyTableTests,
 * RememberedStateTests), with the cases of the plan and checks of what app.py builds. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "constants.h"
#include "fold_group.h"
#include "key_actions.h"
#include "keymap.h"
#include "pyjson.h"
#include "session.h"
#include "test.h"
#include "theme.h"
#include "tkc.h"
#include "tooltip.h"
#include "util.h"

void suite_shell(void);

#define R(...) (TKC(tk, __VA_ARGS__), tkc_result(tk)) /* one command, its result */

static int errors; /* dies inside callbacks: none is expected */
static void on_error(void *ctx, const char *msg)
{
    (void)ctx;
    errors++;
    fprintf(stderr, "shell: a callback died: %s\n", msg);
}

static int dark_reads; /* how often the theme read "Windows" */
static bool dark_answer = true;
static bool fake_dark(void)
{
    dark_reads++;
    return dark_answer;
}

static Tkc *open_tk(void)
{
    char *err = NULL;
    Tkc *tk = tkc_new(true, &err);
    if (!tk) {
        fprintf(stderr, "shell: Tk did not start: %s\n", err ? err : "?");
        free(err);
        return NULL;
    }
    tkc_set_error_handler(tk, on_error, NULL);
    return tk;
}

static App *open_app(Tkc *tk)
{
    dark_answer = true;
    app_theme_uses_dark = fake_dark;
    return app_new(tk, test_root());
}

/* one withdrawn Tkc and App, or a failed check and a return */
#define OPEN(tk, app)          \
    Tkc *tk = open_tk();       \
    if (!tk) {                 \
        CHECK(0);              \
        return;                \
    }                          \
    App *app = open_app(tk)

/* the suite's one editor (Ryu, as app_new loads it), borrowed by the tests that only read the built window or put back
 * what they move (the stage 6 test puts back the backup manager it replaces); app_test_shared_end gives it back. The
 * tests about the window's own life (closing, the theme, the remembered state, a file on disk) keep an editor of their
 * own with OPEN. Those of them that can follow one another on one editor share it: theme_editor_cases and
 * window_editor_cases open it, give it to each case in turn and close it. */
#define SHARED(tk, app)                \
    App *app = app_test_shared_get(0); \
    CHECK(app != NULL);                \
    if (!app) return;                  \
    Tkc *tk = app->tk

static void close_all(Tkc *tk, App *app)
{
    app_free(app);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
    errors = 0;
}

/* The end of a case whose editor goes on to the next case: no callback died in it. close_all makes the same check
 * after the editor's last case. */
static void end_case(const char *name)
{
    if (errors) fprintf(stderr, "shell: %s: %d callback(s) died\n", name, errors);
    CHECK_INT_EQ(errors, 0);
    errors = 0;
}

/* A case's state file is removed: the editor has no state path again, as when it opened, and the next case sets its
 * own. */
static void forget_state_path(App *app)
{
    free(app->state_path);
    app->state_path = NULL;
}

static PyJson *json(const char *text)
{
    char *err = NULL;
    PyJson *v = pyjson_loads(text, strlen(text), &err);
    if (!v) fprintf(stderr, "shell: bad JSON in a case: %s\n", err ? err : "?");
    free(err);
    return v;
}

static char *tmp_file(const char *name)
{
    char *p = util_path_join(test_tmp(), name);
    remove(p);
    return p;
}

/* "pack info <w>" option, malloc'ed ("" when w is not packed or has no such option) */
static char *pack_opt(Tkc *tk, const char *w, const char *opt)
{
    if (!TKC_TRY(tk, "pack", "info", w)) return util_xstrdup("");
    StrList l = tkc_result_list(tk);
    char *v = NULL;
    for (size_t i = 0; i + 1 < l.n; i += 2)
        if (!strcmp(l.v[i], opt)) v = util_xstrdup(l.v[i + 1]);
    strlist_free(&l);
    return v ? v : util_xstrdup("");
}

#define CHECK_PACK(w, opt, want)              \
    do {                                      \
        char *got_ = pack_opt(tk, (w), (opt)); \
        CHECK_STR_EQ(got_, (want));           \
        free(got_);                           \
    } while (0)

/* every entry of a menu and of its cascades, in order (test_keyboard2.py's _menu_entries) */
typedef struct {
    char *menu, *type, *label, *accel, *value;
    int index, depth;
} Entry;
typedef VEC(Entry) Entries;

static void walk(Tkc *tk, const char *menu, int depth, Entries *out)
{
    TKC(tk, menu, "index", "end");
    int64_t last = -1;
    if (strcmp(tkc_result(tk), "none") && !tkc_result_int(tk, &last)) return;
    char *m = util_xstrdup(menu);
    for (int64_t i = 0; i <= last; i++) {
        char idx[24];
        snprintf(idx, sizeof idx, "%lld", (long long)i);
        Entry e = {0};
        e.menu = util_xstrdup(m);
        e.index = (int)i;
        e.depth = depth;
        e.type = util_xstrdup(R(m, "type", idx));
        bool sep = !strcmp(e.type, "separator");
        e.label = util_xstrdup(sep ? "" : R(m, "entrycget", idx, "-label"));
        e.accel = util_xstrdup(!strcmp(e.type, "command") ? R(m, "entrycget", idx, "-accelerator") : "");
        e.value = util_xstrdup(!strcmp(e.type, "radiobutton") ? R(m, "entrycget", idx, "-value") : "");
        VEC_PUSH(out, e);
        if (!strcmp(e.type, "cascade")) {
            char *sub = util_xstrdup(R(m, "entrycget", idx, "-menu"));
            walk(tk, sub, depth + 1, out);
            free(sub);
        }
    }
    free(m);
}

static void entries_free(Entries *es)
{
    for (size_t i = 0; i < es->n; i++) {
        free(es->v[i].menu);
        free(es->v[i].type);
        free(es->v[i].label);
        free(es->v[i].accel);
        free(es->v[i].value);
    }
    VEC_FREE(es);
}

static char *dump(const Entries *es)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < es->n; i++) {
        const Entry *e = &es->v[i];
        for (int d = 0; d < e->depth; d++) sb_puts(&sb, "  ");
        sb_puts(&sb, e->type);
        if (*e->label) sb_printf(&sb, " %s", e->label);
        if (!strcmp(e->type, "command")) sb_printf(&sb, " [%s]", e->accel);
        if (*e->value) sb_printf(&sb, " = %s", e->value);
        sb_putc(&sb, '\n');
    }
    return sb_take(&sb);
}

static void invoke(Tkc *tk, const char *menu, int index)
{
    char idx[16];
    snprintf(idx, sizeof idx, "%d", index);
    TKC(tk, menu, "invoke", idx);
}

static void invoke_named(App *app, const char *name)
{
    const char *menu;
    int index;
    CHECK(app_menu_entry(app, name, &menu, &index));
    invoke(app->tk, menu, index);
}

static const char *selected_tab(App *app)
{
    Tkc *tk = app->tk;
    char *sel = util_xstrdup(R(app->workspaces, "select"));
    const char *text = R(app->workspaces, "tab", sel, "-text");
    free(sel);
    return text;
}

/* ---- the window ---- */

static void test_the_window_and_the_status_bar(void)
{
    SHARED(tk, app);
    CHECK_STR_EQ(R("wm", "title", "."), "UMvSC2 Move Property & Hitbox Editor (mvc2-naomi-dc)");
    CHECK_STR_EQ(R("wm", "minsize", "."), "1200 740");
    const char *status = tkc_var_get(tk, app->var_status);
    if (app->char_data) CHECK(util_startswith(status, "Loaded 00: "));
    else CHECK_STR_EQ(status, "Ready.");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_dirty), "No unsaved changes");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_char), "00: Ryu");
    char *path = util_path_join(test_root(), "VERSION");
    char *text = util_read_text(path);
    CHECK(text != NULL);
    if (text) {
        text[strcspn(text, "\r\n")] = '\0';
        CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_version), text);
    }
    free(text);
    free(path);
    /* the other variables of _init_vars, the character box and the menubar of the root */
    CHECK_INT_EQ(app->char_id, 0);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), "00: Ryu");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_palette), "Color 1"); /* cb_pal.current(0) replaced "Color 1 (LP)" */
    CHECK_STR_EQ(tkc_var_get(tk, app->var_form), "");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_update_ml), "0");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_theme), "follow");
    CHECK_STR_EQ(R(".", "cget", "-menu"), app->menubar);
    CHECK(app->state_path == NULL);
    /* the close button runs app_on_close */
    TKC(tk, "wm", "protocol", ".", "WM_DELETE_WINDOW");
    CHECK(util_startswith(tkc_result(tk), "::mv::cmd"));
    app_test_shared_end();
}

static void test_the_toolbar_as_app_py_builds_it(void)
{
    SHARED(tk, app);
    TKC(tk, "pack", "slaves", ".");
    StrList slaves = tkc_result_list(tk);
    CHECK_INT_EQ(slaves.n, 4); /* toolbar, status bar, Output pane, workspaces: the order of _build_ui */
    if (slaves.n == 4) {
        const char *top = slaves.v[0];
        CHECK_STR_EQ(R("winfo", "class", top), "TFrame");
        CHECK_STR_EQ(R(top, "cget", "-padding"), "6 4");
        CHECK_PACK(top, "-fill", "x");
        CHECK_PACK(top, "-side", "top");
        CHECK_STR_EQ(slaves.v[3], app->workspaces);
        TKC(tk, "winfo", "children", top);
        StrList kids = tkc_result_list(tk);
        CHECK_INT_EQ(kids.n, 10);
        if (kids.n == 10) {
            CHECK_STR_EQ(R("winfo", "class", kids.v[0]), "TLabel");
            CHECK_STR_EQ(R(kids.v[0], "cget", "-text"), "Character:");
            CHECK_PACK(kids.v[0], "-side", "left");
            CHECK_STR_EQ(kids.v[1], app->cb_char);
            CHECK_STR_EQ(R(kids.v[2], "cget", "-text"), "Palette:");
            CHECK_PACK(kids.v[2], "-side", "left");
            CHECK_STR_EQ(kids.v[3], app->cb_pal);
            CHECK_STR_EQ(kids.v[4], app->frm_form);
            CHECK_STR_EQ(kids.v[5], app->btn_undo);
            CHECK_STR_EQ(kids.v[6], app->btn_redo);
            CHECK_STR_EQ(kids.v[7], app->btn_save);
            CHECK_STR_EQ(kids.v[8], app->btn_test_game);
            CHECK_STR_EQ(kids.v[9], app->btn_push_edits);
        }
        strlist_free(&kids);
        TKC(tk, "pack", "slaves", top);
        StrList packed = tkc_result_list(tk);
        CHECK_INT_EQ(packed.n, 9); /* the form frame is packed only for a character with forms */
        strlist_free(&packed);
    }
    strlist_free(&slaves);

    CHECK_STR_EQ(R("winfo", "class", app->cb_char), "TCombobox");
    CHECK_STR_EQ(R(app->cb_char, "cget", "-textvariable"), app->var_char);
    CHECK_STR_EQ(R(app->cb_char, "cget", "-state"), "readonly");
    CHECK_STR_EQ(R(app->cb_char, "cget", "-width"), "20");
    CHECK_PACK(app->cb_char, "-side", "left");
    CHECK_PACK(app->cb_char, "-padx", "2 8");
    TKC(tk, app->cb_char, "cget", "-values");
    StrList vals = tkc_result_list(tk);
    CHECK_INT_EQ(vals.n, CONSTANTS_N_CHARACTERS);
    for (size_t i = 0; i < vals.n && i < CONSTANTS_N_CHARACTERS; i++) {
        char want[64];
        snprintf(want, sizeof want, "%02X: %s", constants_characters[i].id, constants_characters[i].name);
        CHECK_STR_EQ(vals.v[i], want);
    }
    strlist_free(&vals);

    CHECK_STR_EQ(R(app->cb_pal, "cget", "-textvariable"), app->var_palette);
    CHECK_STR_EQ(R(app->cb_pal, "cget", "-values"), "{Color 1} {Color 2} {Color 3} {Color 4} {Color 5} {Color 6}");
    CHECK_STR_EQ(R(app->cb_pal, "cget", "-state"), "readonly");
    CHECK_STR_EQ(R(app->cb_pal, "cget", "-width"), "9");
    CHECK_STR_EQ(R(app->cb_pal, "current"), "0");
    CHECK_PACK(app->cb_pal, "-padx", "2 8");

    CHECK_STR_EQ(R("winfo", "class", app->frm_form), "TFrame");
    CHECK_STR_EQ(R("winfo", "manager", app->frm_form), "");
    TKC(tk, "winfo", "children", app->frm_form);
    StrList form = tkc_result_list(tk);
    CHECK_INT_EQ(form.n, 2);
    if (form.n == 2) {
        CHECK_STR_EQ(R(form.v[0], "cget", "-text"), "Form:");
        CHECK_PACK(form.v[0], "-side", "left");
        CHECK_STR_EQ(form.v[1], app->cb_form);
    }
    strlist_free(&form);
    CHECK_STR_EQ(R(app->cb_form, "cget", "-textvariable"), app->var_form);
    CHECK_STR_EQ(R(app->cb_form, "cget", "-values"), "");
    CHECK_STR_EQ(R(app->cb_form, "cget", "-state"), "readonly");
    CHECK_STR_EQ(R(app->cb_form, "cget", "-width"), "12");
    CHECK_PACK(app->cb_form, "-side", "left");
    CHECK_PACK(app->cb_form, "-padx", "2 8");

    const char *btns[5] = {app->btn_undo, app->btn_redo, app->btn_save, app->btn_test_game, app->btn_push_edits};
    const char *texts[5] = {"Undo", "Redo", "Save", "Test in Game", "Push Edits to Game"};
    const char *states[5] = {"disabled", "disabled", "normal", "normal", "normal"};
    const char *padx[5] = {"8 2", "2", "8 2", "2", "2"};
    for (int i = 0; i < 5; i++) {
        CHECK_STR_EQ(R("winfo", "class", btns[i]), "TButton");
        CHECK_STR_EQ(R(btns[i], "cget", "-text"), texts[i]);
        CHECK_STR_EQ(R(btns[i], "cget", "-state"), states[i]);
        CHECK_PACK(btns[i], "-side", "left");
        CHECK_PACK(btns[i], "-padx", padx[i]);
    }
    /* the whole row fits the window at its smallest, the longest button text included */
    TKC(tk, app->btn_test_game, "configure", "-text", "Stop Test & Restore");
    TKC(tk, "update", "idletasks");
    TKC(tk, "wm", "minsize", ".");
    int min_w = atoi(tkc_result(tk));
    TKC(tk, "winfo", "reqwidth", R("winfo", "parent", app->btn_push_edits));
    int row_w = atoi(tkc_result(tk));
    CHECK(row_w > 0 && row_w <= min_w);
    if (row_w > min_w) fprintf(stderr, "shell: the toolbar needs %d of %d pixels\n", row_w, min_w);
    TKC(tk, app->btn_test_game, "configure", "-text", "Test in Game");
    app_test_shared_end();
}

static void test_the_status_bar_as_app_py_builds_it(void)
{
    SHARED(tk, app);
    char *bar = util_xstrdup(R("winfo", "parent", app->status_lbl));
    CHECK_STR_EQ(R("winfo", "class", bar), "TFrame");
    CHECK_STR_EQ(R(bar, "cget", "-padding"), "6 2");
    CHECK_PACK(bar, "-fill", "x");
    CHECK_PACK(bar, "-side", "bottom");
    TKC(tk, "winfo", "children", bar);
    StrList kids = tkc_result_list(tk);
    CHECK_INT_EQ(kids.n, 7);
    if (kids.n == 7) {
        const char *vars[3] = {app->var_sb_char, app->var_sb_dirty, app->var_sb_version};
        for (int i = 0; i < 3; i++) {
            CHECK_STR_EQ(R("winfo", "class", kids.v[i]), "TLabel");
            CHECK_STR_EQ(R(kids.v[i], "cget", "-textvariable"), vars[i]);
            CHECK_STR_EQ(R(kids.v[i], "cget", "-style"), "Status.TLabel");
            CHECK_PACK(kids.v[i], "-side", "left");
            CHECK_PACK(kids.v[i], "-padx", "0 4");
        }
        CHECK_STR_EQ(kids.v[3], app->status_lbl);
        CHECK_STR_EQ(kids.v[4], app->progress_bar);
        CHECK_STR_EQ(kids.v[5], app->btn_job_cancel);
        CHECK_STR_EQ(kids.v[6], app->cannot_btn);
    }
    strlist_free(&kids);
    CHECK_STR_EQ(R(app->status_lbl, "cget", "-textvariable"), app->var_status);
    CHECK_STR_EQ(R(app->status_lbl, "cget", "-style"), "Status.TLabel");
    CHECK_STR_EQ(R(app->status_lbl, "cget", "-anchor"), "w");
    CHECK_PACK(app->status_lbl, "-side", "left");
    CHECK_PACK(app->status_lbl, "-fill", "x");
    CHECK_PACK(app->status_lbl, "-expand", "1");
    CHECK_STR_EQ(R("winfo", "class", app->progress_bar), "TProgressbar");
    CHECK_STR_EQ(R(app->progress_bar, "cget", "-mode"), "indeterminate");
    CHECK_STR_EQ(R(app->progress_bar, "cget", "-length"), "120");
    CHECK_STR_EQ(R("winfo", "manager", app->progress_bar), ""); /* packed only while a long command runs */
    CHECK_STR_EQ(R("winfo", "class", app->btn_job_cancel), "TButton");
    CHECK_STR_EQ(R(app->btn_job_cancel, "cget", "-text"), "Cancel");
    CHECK_STR_EQ(R("winfo", "manager", app->btn_job_cancel), ""); /* beside the bar, only while a job runs */
    CHECK_STR_EQ(R("winfo", "class", app->cannot_btn), "TButton");
    CHECK_STR_EQ(R("winfo", "manager", app->cannot_btn), ""); /* packed only while a command offers its way */
    /* set_status refreshes the character field: an id CHAR_BY_ID lacks is pl<id> */
    int char_id = app->char_id;
    char *status = util_xstrdup(tkc_var_get(tk, app->var_status));
    app->char_id = 0x7f;
    app_set_status(app, "Something.");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Something.");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_char), "7F: pl7f");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_dirty), "No unsaved changes");
    free(bar);
    app->char_id = char_id; /* put back, with the status line and the character field it refreshes */
    app_set_status(app, status);
    free(status);
    app_test_shared_end();
}

/* LayoutShellTests.test_five_workspaces, with the sixth, Sprites (app_sprites.c) */
static void test_six_workspaces(void)
{
    SHARED(tk, app);
    TKC(tk, app->workspaces, "tabs");
    StrList tabs = tkc_result_list(tk);
    CHECK_INT_EQ(tabs.n, APP_N_WORKSPACES);
    for (size_t i = 0; i < tabs.n && i < APP_N_WORKSPACES; i++) {
        CHECK_STR_EQ(R(app->workspaces, "tab", tabs.v[i], "-text"), APP_WORKSPACE_TITLES[i]);
        CHECK_STR_EQ(tabs.v[i], app->workspace_pages[i]);
    }
    strlist_free(&tabs);
    CHECK_STR_EQ(app->workspace_pages[0], app->ws_move);
    CHECK_STR_EQ(app->workspace_pages[1], app->ws_char);
    CHECK_STR_EQ(app->workspace_pages[2], app->ws_assist);
    CHECK_STR_EQ(app->workspace_pages[3], app->ws_movelist);
    CHECK_STR_EQ(app->workspace_pages[4], app->ws_gauge);
    CHECK_STR_EQ(app->workspace_pages[5], app->ws_sprites);
    CHECK_STR_EQ(R("winfo", "class", app->workspaces), "TNotebook");
    CHECK_PACK(app->workspaces, "-fill", "both");
    CHECK_PACK(app->workspaces, "-expand", "1");
    CHECK_PACK(app->workspaces, "-padx", "6");
    CHECK_PACK(app->workspaces, "-pady", "2");
    const char *padding[APP_N_WORKSPACES] = {"", "10", "", "6", "10", "6"};
    for (int i = 0; i < APP_N_WORKSPACES; i++) {
        CHECK_STR_EQ(R("winfo", "class", app->workspace_pages[i]), "TFrame");
        CHECK_STR_EQ(R(app->workspace_pages[i], "cget", "-padding"), padding[i]);
    }
    TKC(tk, "winfo", "children", app->ws_move);
    CHECK_STR_EQ(tkc_result(tk), app->move_vp);
    CHECK_STR_EQ(selected_tab(app), "Move");
    app_test_shared_end();
}

/* ---- the menus ---- */

static const char MENUS[] = "cascade File\n"
                            "  command Save (C + BIN + backup) [Ctrl+S]\n"
                            "  command Reload character [Ctrl+R]\n"
                            "  command Discard Draft... []\n"
                            "  separator\n"
                            "  command Backups / Restore... []\n"
                            "  command Git Commit... []\n"
                            "  separator\n"
                            "  command Quit []\n"
                            "cascade Edit\n"
                            "  command Undo [Ctrl+Z]\n"
                            "  command Redo [Ctrl+Y]\n"
                            "  command Redo (second key) [Ctrl+Shift+Z]\n"
                            "  separator\n"
                            "  command Duplicate Frame [Ctrl+D]\n"
                            "  command Delete Frame [Ctrl+Delete]\n"
                            "  command Extend Selection Left [Shift+Left]\n"
                            "  command Extend Selection Right [Shift+Right]\n"
                            "  command Copy Boxes [Ctrl+Shift+C]\n"
                            "  command Paste Boxes [Ctrl+Shift+V]\n"
                            "  checkbutton Edit Selected Frames Together\n"
                            "  separator\n"
                            "  command Find Move [Ctrl+F]\n"
                            "  command Go to... [Ctrl+P]\n"
                            "  command Go to Move of Attack Row [Ctrl+Enter]\n"
                            "  command Select All Attack Rows [Ctrl+A]\n"
                            "  command Scale Attack Column... []\n"
                            "  command Copy Attack Row Values [Ctrl+C]\n"
                            "  command Paste Attack Row Values... [Ctrl+V]\n"
                            "  separator\n"
                            "  command Discard Action []\n"
                            "cascade Build\n"
                            "  command Test in Game [Ctrl+T]\n"
                            "  command Test in Game (second key) [F5]\n"
                            "  command Push Edits to Game [Shift+F5]\n"
                            "  command Rebuild EXE [Ctrl+B]\n"
                            "  separator\n"
                            "  command Measure & Update Movelist [Ctrl+M]\n"
                            "  command Measure Whole Character [Ctrl+Shift+M]\n"
                            "  command Save, Rebuild & Measure []\n"
                            "  checkbutton Update movelist (.ml) on Save\n"
                            "  checkbutton Write changes to the balance document\n"
                            "  command Button Timing... []\n"
                            "cascade View\n"
                            "  cascade Workspace\n"
                            "    command Move [Ctrl+1]\n"
                            "    command Character [Ctrl+2]\n"
                            "    command Assists & Timers [Ctrl+3]\n"
                            "    command Movelist [Ctrl+4]\n"
                            "    command Tables [Ctrl+5]\n"
                            "    command Sprites [Ctrl+6]\n"
                            "  cascade Inspector\n"
                            "    command Next tab [Ctrl+Tab]\n"
                            "    command Previous tab [Ctrl+Shift+Tab]\n"
                            "  cascade Focus pane\n"
                            "    command Next pane [F6]\n"
                            "    command Previous pane [Shift+F6]\n"
                            "  cascade Move tree\n"
                            "    command Select Move [Enter]\n"
                            "    command Fold Row [Left]\n"
                            "    command Unfold Row [Right]\n"
                            "  cascade Playback\n"
                            "    command Play / Pause [Space]\n"
                            "    command Frame back [,]\n"
                            "    command Frame forward [.]\n"
                            "    command First frame [Home]\n"
                            "    command Last frame [End]\n"
                            "    command Previous state [[]\n"
                            "    command Next state []]\n"
                            "  separator\n"
                            "  command Zoom In [+]\n"
                            "  command Zoom Out [-]\n"
                            "  command Center View [Ctrl+0]\n"
                            "  cascade Theme\n"
                            "    radiobutton Follow Windows = follow\n"
                            "    radiobutton Light = light\n"
                            "    radiobutton Dark = dark\n"
                            "cascade Box\n"
                            "  command Next Box [Tab]\n"
                            "  command Previous Box [Shift+Tab]\n"
                            "  command Add Box [Insert]\n"
                            "  command Remove Box [Delete]\n"
                            "  separator\n"
                            "  cascade Move Box\n"
                            "    command Move left [Left]\n"
                            "    command Move right [Right]\n"
                            "    command Move up [Up]\n"
                            "    command Move down [Down]\n"
                            "  cascade Resize Box\n"
                            "    command Narrow [Alt+Left]\n"
                            "    command Widen [Alt+Right]\n"
                            "    command Shorten [Alt+Up]\n"
                            "    command Heighten [Alt+Down]\n"
                            "  cascade Toggle Layer\n"
                            "    command atck_box [1]\n"
                            "    command atck_box2 [2]\n"
                            "    command body_box0 [3]\n"
                            "    command body_box1 [4]\n"
                            "    command body_box2 [5]\n"
                            "    command body_box3 [6]\n"
                            "    command catch_box [7]\n"
                            "    command push_box [8]\n"
                            "cascade Help\n"
                            "  command Keyboard Shortcuts [F1]\n";

/* _menu_items: every name and the label of its entry */
static const char *const ITEMS[][2] = {
    {"save", "Save (C + BIN + backup)"}, {"reload", "Reload character"}, {"discard_draft", "Discard Draft..."},
    {"backups", "Backups / Restore..."},
    {"git", "Git Commit..."}, {"quit", "Quit"}, {"undo", "Undo"}, {"redo", "Redo"}, {"redo_alt", "Redo (second key)"},
    {"dup_frame", "Duplicate Frame"}, {"del_frame", "Delete Frame"}, {"find", "Find Move"}, {"goto", "Go to..."},
    {"attack_goto", "Go to Move of Attack Row"}, {"attack_select_all", "Select All Attack Rows"},
    {"attack_scale", "Scale Attack Column..."}, {"attack_copy", "Copy Attack Row Values"},
    {"attack_paste", "Paste Attack Row Values..."}, {"discard", "Discard Action"}, {"test_game", "Test in Game"},
    {"test_game_alt", "Test in Game (second key)"}, {"push_edits", "Push Edits to Game"},
    {"rebuild", "Rebuild EXE"}, {"button_timing", "Button Timing..."},
    {"measure", "Measure & Update Movelist"}, {"measure_whole", "Measure Whole Character"},
    {"measure_chain", "Save, Rebuild & Measure"}, {"ws_1", "Move"}, {"ws_2", "Character"}, {"ws_3", "Assists & Timers"},
    {"ws_4", "Movelist"}, {"ws_5", "Tables"}, {"ws_6", "Sprites"}, {"insp_next", "Next tab"}, {"insp_prev", "Previous tab"},
    {"pane_next", "Next pane"}, {"pane_prev", "Previous pane"}, {"tree_pick", "Select Move"},
    {"tree_fold", "Fold Row"}, {"tree_unfold", "Unfold Row"}, {"play", "Play / Pause"}, {"frame_back", "Frame back"},
    {"frame_fwd", "Frame forward"}, {"frame_first", "First frame"}, {"frame_last", "Last frame"},
    {"state_prev", "Previous state"}, {"state_next", "Next state"}, {"zoom_in", "Zoom In"}, {"zoom_out", "Zoom Out"},
    {"center", "Center View"}, {"box_next", "Next Box"}, {"box_prev", "Previous Box"}, {"box_add", "Add Box"},
    {"box_delete", "Remove Box"}, {"box_move_Left", "Move left"}, {"box_resize_Left", "Narrow"},
    {"box_move_Right", "Move right"}, {"box_resize_Right", "Widen"}, {"box_move_Up", "Move up"},
    {"box_resize_Up", "Shorten"}, {"box_move_Down", "Move down"}, {"box_resize_Down", "Heighten"},
    {"layer_1", "atck_box"}, {"layer_2", "atck_box2"}, {"layer_3", "body_box0"}, {"layer_4", "body_box1"},
    {"layer_5", "body_box2"}, {"layer_6", "body_box3"}, {"layer_7", "catch_box"}, {"layer_8", "push_box"},
    {"help", "Keyboard Shortcuts"},
};

static void test_button_timing(void)
{
    SHARED(tk, app);
    char *root = util_path_join(test_tmp(), "button_timing");
    char *dir = util_path_join(root, "include");
    char *path = util_path_join(dir, "button_timing.h");
    CHECK(util_mkdirs(dir));
    CHECK(util_write_text(path, "#define BUTTON_GAP_FRAMES 3\n"));
    const char *saved = app->game_root;
    app->game_root = root;
    TKC(tk, "after", "100", ".buttonTiming.button1 invoke");
    invoke_named(app, "button_timing");
    CHECK(app_rebuild_needed(app));
    TKC(tk, "after", "100", ".buttonTiming.button4 invoke");
    invoke_named(app, "button_timing");
    char *text = util_read_text(path);
    CHECK_STR_EQ(text, "#define BUTTON_GAP_FRAMES 1\n");
    app->game_root = saved;
    free(text);
    free(path);
    free(dir);
    free(root);
}

static void test_the_menus_as_app_py_builds_them(void)
{
    SHARED(tk, app);
    Entries es = {0};
    walk(tk, app->menubar, 0, &es);
    char *got = dump(&es);
    CHECK_STR_EQ(got, MENUS);
    free(got);
    for (size_t i = 0; i < es.n; i++) {
        const Entry *e = &es.v[i];
        char idx[16];
        snprintf(idx, sizeof idx, "%d", e->index);
        if (e->depth == 0) CHECK_STR_EQ(R(e->menu, "entrycget", idx, "-underline"), "0");
        if (!strcmp(e->type, "cascade")) {
            char *sub = util_xstrdup(R(e->menu, "entrycget", idx, "-menu"));
            CHECK_STR_EQ(R(sub, "cget", "-tearoff"), "0");
            free(sub);
        }
        if (!strcmp(e->type, "checkbutton")) { /* Edit Selected Frames Together, and the Build menu's two Save switches */
            const char *label = R(e->menu, "entrycget", idx, "-label");
            const char *want = !strcmp(label, "Edit Selected Frames Together") ? app->var_group_edit
                               : !strcmp(label, "Write changes to the balance document") ? app->var_balance_doc
                               : app->var_update_ml;
            CHECK_STR_EQ(R(e->menu, "entrycget", idx, "-variable"), want);
        }
        if (!strcmp(e->type, "radiobutton")) CHECK_STR_EQ(R(e->menu, "entrycget", idx, "-variable"), app->var_theme);
    }
    entries_free(&es);
    for (size_t i = 0; i < sizeof ITEMS / sizeof ITEMS[0]; i++) {
        const char *menu = NULL;
        int index = -1;
        CHECK(app_menu_entry(app, ITEMS[i][0], &menu, &index));
        if (!menu) continue;
        char idx[16];
        snprintf(idx, sizeof idx, "%d", index);
        CHECK_STR_EQ(R(menu, "entrycget", idx, "-label"), ITEMS[i][1]);
    }
    CHECK(!app_menu_entry(app, "no_such_entry", NULL, NULL));
    app_test_shared_end();
}

/* LayoutShellTests.test_menus_hold_the_toolbar_commands */
static void test_menus_hold_the_toolbar_commands(void)
{
    SHARED(tk, app);
    char *mb = util_xstrdup(R(".", "cget", "-menu"));
    static const char *const want[6] = {"File", "Edit", "Build", "View", "Box", "Help"};
    TKC(tk, mb, "index", "end");
    int64_t last = -1;
    CHECK(tkc_result_int(tk, &last));
    CHECK_INT_EQ(last + 1, 6);
    for (int64_t i = 0; i <= last && i < 6; i++) {
        char idx[16];
        snprintf(idx, sizeof idx, "%lld", (long long)i);
        CHECK_STR_EQ(R(mb, "entrycget", idx, "-label"), want[i]);
    }
    free(mb);
    app_test_shared_end();
}

/* KeyTableTests.test_menus_show_every_accelerator, and the "a key without a menu entry" line */
static void test_menus_show_every_accelerator(void)
{
    SHARED(tk, app);
    Entries es = {0};
    walk(tk, app->menubar, 0, &es);
    StrMap shown;
    smap_init(&shown);
    for (size_t i = 0; i < es.n; i++)
        if (!strcmp(es.v[i].type, "command") && *es.v[i].accel) smap_set(&shown, es.v[i].accel, smap_val_i(1));
    entries_free(&es);
    for (size_t i = 0; i < KEYMAP_N_KEYS; i++) {
        const KeymapKey *k = &KEYMAP_KEYS[i];
        bool want = k->n_seqs == 1 || !strcmp(k->id, "undo") || !strcmp(k->id, "redo") || !strcmp(k->id, "redo_alt") ||
                    !strcmp(k->id, "save") || !strcmp(k->id, "test_game");
        if (want && !smap_get(&shown, k->accel, NULL)) fprintf(stderr, "shell: %s: %s is not shown\n", k->id, k->accel);
        if (want) CHECK(smap_get(&shown, k->accel, NULL));
        if (!app_menu_has_key(app, k->id)) fprintf(stderr, "shell: %s: a key without a menu entry\n", k->id);
        CHECK(app_menu_has_key(app, k->id));
    }
    static const char *const syms[4] = {"Left", "Right", "Up", "Down"};
    for (int i = 0; i < 4; i++) {
        char *mv = keymap_seq_for("box_move", syms[i]);
        char *rs = keymap_seq_for("box_resize", syms[i]);
        CHECK(smap_get(&shown, mv, NULL));
        CHECK(smap_get(&shown, rs, NULL));
        free(mv);
        free(rs);
    }
    for (int n = 1; n <= 8; n++) {
        char s[4];
        snprintf(s, sizeof s, "%d", n);
        CHECK(smap_get(&shown, s, NULL));
    }
    smap_free(&shown);
    CHECK(!app_menu_has_key(app, "no_such_key"));
    app_test_shared_end();
}

/* KeyTableTests.test_menu_entries_run_their_commands, and the other four of View > Workspace */
static void test_menu_entries_run_their_commands(void)
{
    SHARED(tk, app);
    TKC(tk, app->workspaces, "select", app->ws_move);
    invoke_named(app, "ws_3");
    CHECK_STR_EQ(selected_tab(app), "Assists & Timers");
    TKC(tk, app->workspaces, "select", app->ws_move);
    for (int n = 5; n >= 1; n--) { /* from the last, so each one moves the selection */
        char name[8], status[64];
        snprintf(name, sizeof name, "ws_%d", n);
        invoke_named(app, name);
        CHECK_STR_EQ(selected_tab(app), APP_WORKSPACE_TITLES[n - 1]);
        snprintf(status, sizeof status, "Workspace: %s.", APP_WORKSPACE_TITLES[n - 1]);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), status);
    }
    app_test_shared_end();
}

/* the plan's case, then View > Theme through its three entries */
static void test_the_theme_menu_sets_the_theme(Tkc *tk, App *app)
{ /* the theme editor (theme_editor_cases): the theme is the subject, and each step sets the mode it then reads */
    app_set_theme(app, "dark");
    CHECK(theme_is_dark(app->theme));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_theme), "dark");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Theme: dark.");
    TKC(tk, app->menubar, "cget", "-background");
    CHECK_STR_EQ(tkc_result(tk), "#202124");
    app_set_theme(app, "light");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Theme: light.");

    Entries es = {0};
    walk(tk, app->menubar, 0, &es);
    const char *theme_menu = NULL;
    int first = -1;
    for (size_t i = 0; i < es.n; i++)
        if (!strcmp(es.v[i].type, "radiobutton") && first < 0) {
            theme_menu = es.v[i].menu;
            first = es.v[i].index;
        }
    CHECK(theme_menu != NULL);
    if (theme_menu) {
        invoke(tk, theme_menu, first + 2); /* Dark */
        CHECK_STR_EQ(theme_mode(app->theme), "dark");
        CHECK(theme_is_dark(app->theme));
        CHECK_STR_EQ(tkc_var_get(tk, app->var_theme), "dark");
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Theme: dark.");
        CHECK_STR_EQ(R(app->menubar, "cget", "-background"), theme_dark("bg"));
        invoke(tk, theme_menu, first + 1); /* Light */
        CHECK_STR_EQ(theme_mode(app->theme), "light");
        CHECK(!theme_is_dark(app->theme));
        CHECK_STR_EQ(tkc_var_get(tk, app->var_theme), "light");
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Theme: light.");
        CHECK_STR_EQ(R(app->menubar, "cget", "-background"), theme_light("bg"));
        dark_answer = true;
        invoke(tk, theme_menu, first); /* Follow Windows: the fake says dark */
        CHECK_STR_EQ(theme_mode(app->theme), "follow");
        CHECK(theme_is_dark(app->theme));
        CHECK_STR_EQ(tkc_var_get(tk, app->var_theme), "follow");
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Theme: follow Windows (dark).");
    }
    entries_free(&es);
    dark_answer = false;
    app_set_theme(app, "follow"); /* the mode does not change: theme_set_mode applies again and reads Windows */
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Theme: follow Windows (light).");
}

/* _on_root_focus_in: the root's focus-in reads Windows again in follow mode, a child's does not, a forced mode does
 * not */
static void test_the_root_focus_in_reads_windows_again_on_follow(Tkc *tk, App *app)
{ /* the theme editor's first case (theme_editor_cases): a new editor, on follow with Windows dark */
    CHECK(theme_is_dark(app->theme));
    int before = dark_reads;
    TKC(tk, "event", "generate", ".", "<FocusIn>"); /* Windows unchanged: one read, nothing applied */
    CHECK_INT_EQ(dark_reads, before + 1);
    CHECK(theme_is_dark(app->theme));
    before = dark_reads;
    dark_answer = false;
    TKC(tk, "event", "generate", ".", "<FocusIn>"); /* changed: refresh's read, then apply's (as theme.py) */
    CHECK_INT_EQ(dark_reads, before + 2);
    CHECK(!theme_is_dark(app->theme));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_theme), "follow");
    CHECK_STR_EQ(R(app->menubar, "cget", "-background"), theme_light("bg"));
    before = dark_reads;
    TKC(tk, "event", "generate", app->cb_char, "<FocusIn>"); /* the root's binding sees it with %W the box */
    CHECK_INT_EQ(dark_reads, before);
    app_set_theme(app, "dark");
    before = dark_reads;
    dark_answer = false;
    TKC(tk, "event", "generate", ".", "<FocusIn>");
    CHECK_INT_EQ(dark_reads, before);
    CHECK(theme_is_dark(app->theme));
}

/* the plan's case: File > Save has its label and its accelerator, and runs app_save_all: under the test root, with a
 * measurement marked as running, it shows Save's own refusal and writes nothing */
static void test_the_save_entry_runs_save(void)
{
    SHARED(tk, app);
    AppTestMsgs m;
    app_test_record_msgs(tk, &m);
    app_test_use_test_root(app);
    const char *menu;
    int index;
    CHECK(app_menu_entry(app, "save", &menu, &index));
    char idx[16];
    snprintf(idx, sizeof idx, "%d", index);
    CHECK_STR_EQ(R(menu, "entrycget", idx, "-label"), "Save (C + BIN + backup)");
    CHECK_STR_EQ(R(menu, "entrycget", idx, "-accelerator"), "Ctrl+S");
    CHECK(app->char_data != NULL);
    app->measure_pending = true;
    invoke(tk, menu, index);
    app_test_check_msg(&m, 1, "Save", APP_TEST_SAVE_BUSY);
    app->measure_pending = false;
    app_test_end_test_root();
    app_test_shared_end();
}

/* The menu entries whose commands are assigned to stages 3 and 4. */
static const char *const STAGE3_ENTRIES[] = {
    "reload",    "undo",      "redo",      "redo_alt",    "find",       "goto",       "discard",
    "pane_next", "pane_prev", "tree_pick", "tree_fold", "tree_unfold", "state_prev", "state_next",
};

static const char *const STAGE4_ENTRIES[] = {
    "dup_frame", "del_frame", "insp_next", "insp_prev",
    "play", "frame_back", "frame_fwd", "frame_first", "frame_last",
    "zoom_in", "zoom_out", "center",
    "box_next", "box_prev", "box_add", "box_delete",
    "box_move_Left", "box_move_Right", "box_move_Up", "box_move_Down",
    "box_resize_Left", "box_resize_Right", "box_resize_Up", "box_resize_Down",
    "layer_1", "layer_2", "layer_3", "layer_4", "layer_5", "layer_6", "layer_7", "layer_8",
};

static bool entry_in(App *app, const Entry *e, const char *const *names, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        const char *menu;
        int index;
        if (app_menu_entry(app, names[i], &menu, &index) && !strcmp(menu, e->menu) && index == e->index)
            return true;
    }
    return false;
}

/* a question a stage 3 command asks is answered No (Cancel), so no native dialog opens */
static TkcMsgResult answer_no(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *msg)
{
    (void)ctx;
    (void)parent;
    (void)title;
    (void)msg;
    return kind == TKC_MSG_YESNOCANCEL ? TKC_MSG_CANCEL : kind == TKC_MSG_YESNO ? TKC_MSG_NO : TKC_MSG_OK;
}

#define BACKUP_TITLE "Backups & Restore (Originals + Snapshots)"

/* the toplevel child of "." with this title (malloc'ed), or NULL */
static char *toplevel_titled(Tkc *tk, const char *title)
{
    TKC(tk, "winfo", "children", ".");
    StrList kids = tkc_result_list(tk);
    char *found = NULL;
    for (size_t i = 0; i < kids.n && !found; i++)
        if (!strcmp(R("winfo", "class", kids.v[i]), "Toplevel") && !strcmp(R("wm", "title", kids.v[i]), title))
            found = util_xstrdup(kids.v[i]);
    strlist_free(&kids);
    return found;
}

/* the windows an invoked command may leave open: the help, the go-to box and the backup window */
static void close_opened_windows(App *app)
{
    app_close_move_preview(app);
    if (app->help_win) key_help_close(app);
    if (app->goto_win) key_goto_close(app);
    char *win = toplevel_titled(app->tk, BACKUP_TITLE);
    if (win) tkc_destroy(app->tk, win);
    free(win);
}

/* the buttons and check buttons at or under w, outside the menus and the toplevels (tips, dialogs) */
static void find_buttons(Tkc *tk, const char *w, StrList *out)
{
    const char *cls = R("winfo", "class", w);
    if (!strcmp(cls, "Toplevel") || !strcmp(cls, "Menu")) return;
    if (!strcmp(cls, "TButton") || !strcmp(cls, "Button") || !strcmp(cls, "TCheckbutton") ||
        !strcmp(cls, "Checkbutton"))
        strlist_push(out, w);
    TKC(tk, "winfo", "children", w);
    StrList kids = tkc_result_list(tk);
    for (size_t i = 0; i < kids.n; i++) find_buttons(tk, kids.v[i], out);
    strlist_free(&kids);
}

static bool root_alive(Tkc *tk)
{
    return TKC_TRY(tk, "winfo", "exists", ".") && !strcmp(tkc_result(tk), "1");
}

/* the status the last invoke left has no "Not built yet"; what invoked it is printed when it does */
static void check_built(App *app, const char *what)
{
    const char *status = tkc_var_get(app->tk, app->var_status);
    if (strstr(status, "Not built yet")) fprintf(stderr, "shell: %s: %s\n", what, status);
    CHECK(strstr(status, "Not built yet") == NULL);
}

/* ---- the scan: a control counts only when its own callback ran ---- */

typedef struct {
    int calls;
} Calls;

static void count_call(void *ctx, int argc, const char *const *argv)
{
    (void)argc;
    (void)argv;
    ((Calls *)ctx)->calls++;
}

typedef struct {
    int traced;        /* presses whose -command ran once, under an execution trace */
    int variable_only; /* presses of a check button with no -command whose variable changed */
    int prepared;      /* disabled controls (Undo, Redo) given a step to take first, then pressed */
    int vanished;      /* buttons destroyed by an earlier press before their turn */
    int failed;        /* presses that did neither: a no-op, a disabled control, a dead command */
    int dedicated;     /* disabled controls left to the suite that sets up their state (named where counted) */
    int intended;      /* presses the walk means to make: each control once, each check entry or button twice */
    int missing;       /* intended presses not made: the control was gone before its first or second press */
} Coverage;

/* One press of a menu entry (index >= 0) or of a widget (index < 0): its -command (script, first word), when it has
 * one, must run exactly once, which an execution trace on that Tcl command counts; a check entry or button (var not
 * "") must also change its variable, on its first press and on its second; a control with neither fails. A disabled
 * entry or button, whose invoke runs nothing, fails here. */
static bool press(App *app, Coverage *cov, const char *what, const char *w, int index, const char *script,
                  const char *var)
{
    Tkc *tk = app->tk;
    char *cmd = util_xstrdup(*script && TKC_TRY(tk, "lindex", script, "0") ? tkc_result(tk) : "");
    char *before = util_xstrdup(*var ? tkc_var_get(tk, var) : "");
    Calls calls = {0};
    char *tracer = util_xstrdup(tkc_command_args(tk, NULL, count_call, &calls));
    bool traced = *cmd && TKC_TRY(tk, "trace", "add", "execution", cmd, "enter", tracer);
    app_set_status(app, "Ready.");
    char idx[16];
    snprintf(idx, sizeof idx, "%d", index);
    bool ran = index >= 0 ? TKC_TRY(tk, w, "invoke", idx) : TKC_TRY(tk, w, "invoke");
    if (!ran) fprintf(stderr, "shell: %s: %s\n", what, tkc_result(tk));
    if (traced) TKC_TRY(tk, "trace", "remove", "execution", cmd, "enter", tracer); /* gone with a destroyed widget */
    TKC(tk, "rename", tracer, "");
    bool changed = *var && strcmp(before, tkc_var_get(tk, var)) != 0;
    bool ok = ran && (traced ? calls.calls == 1 : !*cmd) && (traced || *var) && (!*var || changed);
    if (!ok)
        fprintf(stderr, "shell: %s: nothing ran (command '%s', %s, %d calls, variable '%s' %s)\n", what, cmd,
                traced ? "traced" : "not traced", calls.calls, var, changed ? "changed" : "unchanged");
    if (!ok) cov->failed++;
    else if (traced) cov->traced++;
    else cov->variable_only++;
    check_built(app, what);
    free(tracer);
    free(before);
    free(cmd);
    return ok;
}

/* Undo and Redo are disabled with empty stacks (the walk's File > Reload empties both): a step is pushed, and undone
 * for Redo, so that the press runs their commands. True when the control is enabled after it. */
static bool prepare_undo_redo(App *app, bool redo)
{
    app_push_undo(app, "test edit");
    if (redo) app_undo(app);
    return redo ? app->redo_stack.n > 0 : app->undo_stack.n > 0;
}

/* a Tk button's -state, or a ttk button's state flag (ttk keeps both) */
static bool button_disabled(Tkc *tk, const char *b)
{
    if (!strcmp(R(b, "cget", "-state"), "disabled")) return true;
    return TKC_TRY(tk, b, "instate", "disabled") && !strcmp(tkc_result(tk), "1");
}

/* "flag1 -> atck" is disabled while the frame's flag1 names no attack: the frame is given the first attack after 0,
 * as test_app_dock's test_the_flag1_button_jumps_to_its_attack does, and its flag1 is put back after the press */
typedef struct {
    CGFrame *frame;
    int64_t saved;
} Flag1Prep;

static bool prepare_flag1(App *app, Flag1Prep *prep)
{
    CGFrame *fr = app_current_frame(app);
    if (!fr || !app->char_data) return false;
    for (size_t i = 1; i < app->char_data->hit_data.n; i++) {
        if (c_data_hit_data_is_empty(&app->char_data->hit_data.v[i])) continue;
        prep->frame = fr;
        prep->saved = fr->flag1;
        fr->flag1 = (int64_t)i;
        app_sync_frame_to_ui(app);
        return !button_disabled(app->tk, app->btn_flag1_jump);
    }
    return false;
}

static bool is_check(const char *type_or_class)
{
    return !strcmp(type_or_class, "checkbutton") || !strcmp(type_or_class, "TCheckbutton") ||
           !strcmp(type_or_class, "Checkbutton");
}

/* press itself refuses what runs nothing: a disabled button, a disabled menu entry, a disabled check entry; and it
 * counts a press whose command ran and a check entry with no command whose variable changed */
static void test_the_scan_counts_only_presses_that_ran(void)
{
    SHARED(tk, app);
    Coverage cov = {0};
    Calls n = {0};
    char *cmd = util_xstrdup(tkc_command_args(tk, NULL, count_call, &n));
    const char *b = TKW(tk, "ttk::button", ".", "button", "-command", cmd);
    CHECK(press(app, &cov, "probe button", b, -1, cmd, ""));
    CHECK_INT_EQ(n.calls, 1);
    TKC(tk, b, "state", "disabled");
    CHECK(!press(app, &cov, "probe button, disabled (refusal expected)", b, -1, cmd, ""));
    CHECK_INT_EQ(n.calls, 1);
    const char *mn = TKW(tk, "menu", ".", "menu", "-tearoff", "0");
    TKC(tk, mn, "add", "command", "-label", "probe", "-command", cmd, "-state", "disabled");
    CHECK(!press(app, &cov, "probe entry, disabled (refusal expected)", mn, 0, cmd, ""));
    tkc_var_set(tk, "::shell_scan_probe", "0");
    TKC(tk, mn, "add", "checkbutton", "-label", "probe", "-variable", "::shell_scan_probe");
    CHECK(press(app, &cov, "probe check entry", mn, 1, "", "::shell_scan_probe"));
    TKC(tk, mn, "entryconfigure", "1", "-state", "disabled");
    CHECK(!press(app, &cov, "probe check entry, disabled (refusal expected)", mn, 1, "", "::shell_scan_probe"));
    CHECK_INT_EQ(n.calls, 1);
    CHECK_INT_EQ(cov.traced, 1);
    CHECK_INT_EQ(cov.variable_only, 1);
    CHECK_INT_EQ(cov.failed, 3);
    tkc_destroy(tk, b);
    tkc_destroy(tk, mn);
    TKC(tk, "rename", cmd, "");
    free(cmd);
    app_test_shared_end();
}

/* The plan's scan: every menu entry and every toolbar or workspace button is pressed, under the test root, with a
 * measurement marked as running (Save, Test in Game, Rebuild and Measure refuse, Quit asks), and every message box
 * answered No or Cancel. Each press must run the control's own callback (press above), a check entry or button is
 * pressed twice (its first press and its second each change its variable), Undo and Redo are given a step first,
 * none leaves "Not built yet" in the status bar, none dies, the editor stays open, nothing starts. Left out, one
 * entry: Git Commit runs git in the repository, so its menu entry is invoked in test_app_dialogs, under that suite's
 * git fence, and shows its message there (test_a_folder_that_is_no_repository_opens_no_window,
 * test_commit_files_uses_only_selected_paths). */
static void test_every_entry_and_button_runs_and_none_is_not_built_yet(Tkc *tk, App *app, AppTestMsgs *m)
{ /* the theme editor's last case (theme_editor_cases): it presses every entry and button, so the theme, the state path
   * and the backup manager change, and the editor is closed after it. m is the caller's: the message hook records in
   * it until the editor is closed */
    app_test_record_msgs(tk, m);
    app_test_use_test_root(app);
    free(app->state_path);
    app->state_path = tmp_file("shell_scan_state.json"); /* a close that goes through writes only here */
    char *backups = util_path_join(test_tmp(), "shell_scan_backups");
    util_mkdirs(backups);
    backup_git_manager_free(&app->backup_mgr);
    backup_git_manager_init(&app->backup_mgr, backups);
    CHECK(app->char_data != NULL);
    app->measure_pending = true;

    Entries es = {0};
    walk(tk, app->menubar, 0, &es);
    /* Git Commit, and Discard Draft (disabled with nothing unsaved; the suite app_drafts presses it) */
    static const char *const git[] = {"git", "discard_draft"};
    static const char *const undo[] = {"undo"}, *const redo[] = {"redo", "redo_alt"};
    Coverage menus = {0};
    int entries = 0, left_out = 0, stage3 = 0, stage4 = 0;
    for (size_t i = 0; i < es.n && root_alive(tk); i++) {
        const Entry *e = &es.v[i];
        if (strcmp(e->type, "command") && !is_check(e->type) && strcmp(e->type, "radiobutton")) continue;
        if (entry_in(app, e, git, 2)) {
            left_out++;
            continue;
        }
        entries++;
        char idx[16];
        snprintf(idx, sizeof idx, "%d", e->index);
        if (!strcmp(R(e->menu, "entrycget", idx, "-state"), "disabled")) {
            bool is_undo = entry_in(app, e, undo, 1), is_redo = entry_in(app, e, redo, 2);
            if ((is_undo || is_redo) && prepare_undo_redo(app, is_redo)) menus.prepared++;
            else fprintf(stderr, "shell: disabled: %s\n", e->label);
        }
        stage3 += entry_in(app, e, STAGE3_ENTRIES, sizeof STAGE3_ENTRIES / sizeof STAGE3_ENTRIES[0]);
        stage4 += entry_in(app, e, STAGE4_ENTRIES, sizeof STAGE4_ENTRIES / sizeof STAGE4_ENTRIES[0]);
        char *script = util_xstrdup(R(e->menu, "entrycget", idx, "-command"));
        char *var = util_xstrdup(is_check(e->type) ? R(e->menu, "entrycget", idx, "-variable") : "");
        int presses = is_check(e->type) ? 2 : 1;
        menus.intended += presses;
        for (int n = 1; n <= presses; n++) {
            if (!root_alive(tk)) {
                fprintf(stderr, "shell: %s: the editor was gone before press %d of %d\n", e->label, n, presses);
                menus.missing += presses - n + 1;
                break;
            }
            char what[160];
            snprintf(what, sizeof what, "%s (press %d of %d)", e->label, n, presses);
            if (!strcmp(e->label, "Button Timing...")) TKC(tk, "after", "100", "destroy .buttonTiming");
            press(app, &menus, what, e->menu, e->index, script, var);
            close_opened_windows(app);
        }
        free(script);
        free(var);
    }
    entries_free(&es);
    CHECK(root_alive(tk));
    CHECK_INT_EQ(left_out, 2);
    CHECK_INT_EQ(menus.failed, 0);
    CHECK_INT_EQ(menus.missing, 0);
    CHECK_INT_EQ(menus.traced + menus.variable_only, menus.intended); /* every intended press ran, once each */
    CHECK(menus.prepared >= 1);         /* Undo, disabled after File > Reload; Redo follows its press */
    CHECK_INT_EQ(stage3, 14);           /* every stage 3 and stage 4 entry was pressed */
    CHECK_INT_EQ(stage4, 32);
    CHECK(entries >= 14 + 32 + 5);
    bool asked_close = false;
    for (int i = 0; i < m->count && i < APP_TEST_MSGS; i++) asked_close |= !strcmp(m->title[i], "Measurement running");
    CHECK(asked_close); /* Quit ran the close handler, which asked and kept the editor */

    StrList buttons = {0};
    if (root_alive(tk)) find_buttons(tk, ".", &buttons);
    CHECK(buttons.n > 4);
    Coverage btns = {0};
    Flag1Prep flag1 = {0};
    for (size_t i = 0; i < buttons.n && root_alive(tk); i++) {
        const char *b = buttons.v[i];
        if (strcmp(R("winfo", "exists", b), "1")) {
            fprintf(stderr, "shell: gone before its first press: %s\n", b);
            btns.vanished++;
            continue;
        }
        /* Whole-move preview needs a selected move recipe. The dock suite
         * tests its real button invocation, disabled state and playback. */
        if (app->btn_preview_move && !strcmp(b, app->btn_preview_move)) {
            btns.dedicated++;
            continue;
        }
        if (button_disabled(tk, b)) {
            bool is_undo = app->btn_undo && !strcmp(b, app->btn_undo);
            bool is_redo = app->btn_redo && !strcmp(b, app->btn_redo);
            if ((is_undo || is_redo) && prepare_undo_redo(app, is_redo)) btns.prepared++;
            else if (app->btn_flag1_jump && !strcmp(b, app->btn_flag1_jump) && prepare_flag1(app, &flag1))
                btns.prepared++;
            else if ((app->btn_pds_share && !strcmp(b, app->btn_pds_share)) ||
                     (app->btn_pds_split && !strcmp(b, app->btn_pds_split)) ||
                     (app->chk_pds_install && !strcmp(b, app->chk_pds_install))) {
                btns.dedicated++; /* test_pds_edit_and_undo uses Strider and a multi-row move. */
                continue;
            }
            else if ((app->sound_play_btn && !strcmp(b, app->sound_play_btn)) ||
                     (app->sound_rename_btn && !strcmp(b, app->sound_rename_btn))) {
                btns.dedicated++; /* The sound tests in test_app_dock.c select a frame with a sound. */
                continue;
            }
            else if (app->chk_cancel_separate && !strcmp(b, app->chk_cancel_separate)) {
                btns.dedicated++; /* test_app_cancel's test_special_cancel_versions presses it on Strider's Gram */
                continue;
            } else if ((app->air_widgets[2] && !strcmp(b, app->air_widgets[2])) ||
                       (app->ground_widgets[2] && !strcmp(b, app->ground_widgets[2]))) {
                btns.dedicated++; /* "Own Launch Angle and Power" is disabled until its block is on: test_app_hit_data
                                     sets both with "Different in the Air" and "Different on the Ground" on */
                continue;
            } else {
                char *text = util_xstrdup(R(b, "cget", "-text"));
                fprintf(stderr, "shell: disabled: %s (%s)\n", b, text);
                free(text);
            }
        }
        char *cls = util_xstrdup(R("winfo", "class", b));
        char *script = util_xstrdup(R(b, "cget", "-command"));
        char *var = util_xstrdup(is_check(cls) ? R(b, "cget", "-variable") : "");
        int presses = is_check(cls) ? 2 : 1;
        btns.intended += presses;
        for (int n = 1; n <= presses; n++) {
            if (!root_alive(tk) || strcmp(R("winfo", "exists", b), "1")) {
                fprintf(stderr, "shell: gone before press %d of %d: %s\n", n, presses, b);
                btns.missing += presses - n + 1;
                break;
            }
            char what[400];
            snprintf(what, sizeof what, "%s (press %d of %d)", b, n, presses);
            press(app, &btns, what, b, -1, script, var);
            close_opened_windows(app);
        }
        free(cls);
        free(script);
        free(var);
        if (flag1.frame) {
            flag1.frame->flag1 = flag1.saved;
            flag1.frame = NULL;
            app_sync_frame_to_ui(app);
        }
    }
    fprintf(stderr, "shell: scan: %d entries (%d presses intended, %d traced, %d variable only, %d prepared, %d "
                    "missing), "
                    "%zu buttons (%d presses intended, %d traced, %d variable only, %d prepared, %d gone, %d missing, "
                    "%d left to their own test)\n",
            entries, menus.intended, menus.traced, menus.variable_only, menus.prepared, menus.missing, buttons.n,
            btns.intended, btns.traced, btns.variable_only, btns.prepared, btns.vanished, btns.missing,
            btns.dedicated);
    CHECK_INT_EQ(btns.failed, 0);
    CHECK_INT_EQ(btns.vanished, 0);
    CHECK_INT_EQ(btns.missing, 0);
    CHECK_INT_EQ(btns.traced + btns.variable_only, btns.intended); /* every intended press ran, once each */
    CHECK(btns.prepared >= 1);          /* flag1 -> atck, and Undo or Redo when the presses before left them disabled */
    CHECK_INT_EQ(btns.dedicated, 9);
    CHECK(btns.traced > 4);
    CHECK(root_alive(tk));
    strlist_free(&buttons);
    CHECK(!app_rebuild_running(app));
    CHECK(!app_test_game_running(app));
    CHECK(!util_file_exists(app->state_path));
    app->measure_pending = false;
    app_stop_play(app);
    app_test_end_test_root();
    free(backups);
}

typedef struct {
    const char *command;
    int calls;
} CommandCount;

static void count_command(void *ctx, int argc, const char *const *argv)
{
    CommandCount *count = ctx;
    if (argc > 0 && !strcmp(argv[0], count->command)) count->calls++;
}

/* A command whose effect a withdrawn root cannot show: trace the Tcl callback installed by the shell. */

static void invoke_traced(App *app, const char *name)
{
    Tkc *tk = app->tk;
    const char *menu;
    int index;
    bool found = app_menu_entry(app, name, &menu, &index);
    CHECK(found);
    if (!found) return;
    char idx[16];
    snprintf(idx, sizeof idx, "%d", index);
    char *command = util_xstrdup(R(menu, "entrycget", idx, "-command"));
    CommandCount count = {command, 0};
    const char *trace = tkc_command_args(tk, NULL, count_command, &count);
    bool traced = *command && TKC_TRY(tk, "trace", "add", "execution", command, "enter", trace);
    CHECK(traced);
    if (traced) {
        invoke(tk, menu, index);
        TKC(tk, "trace", "remove", "execution", command, "enter", trace);
        CHECK_INT_EQ(count.calls, 1);
    }
    TKC(tk, "rename", trace, "");
    free(command);
}

/* The six stage 6 entries and the toolbar's Save and Test in Game reach their functions. Under the test root, with a
 * measurement marked as running, each shows what only its function shows (app_save.c, app_test_game.c, app_jobs.c);
 * with none running, Measure and Test in Game stop at the test root's missing mvc2dc.exe. Backups opens the real
 * window, withdrawn as the root is. Git Commit's routing is test_app_dialogs' (it runs git). */
static void test_the_stage_6_entries_and_buttons_reach_their_functions(void)
{ /* the shared editor, before a test loads another character: the shared end puts back the message hook and what the
   * test root replaced, this test the backup manager */
    SHARED(tk, app);
    AppTestMsgs m;
    app_test_record_msgs(tk, &m);
    app_test_use_test_root(app);
    static const char *const names[] = {"save", "backups", "git", "test_game", "rebuild", "measure"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        const char *menu;
        int index;
        bool found = app_menu_entry(app, names[i], &menu, &index);
        CHECK(found);
        if (!found) continue;
        char idx[16];
        snprintf(idx, sizeof idx, "%d", index);
        CHECK_STR_EQ(R(menu, "entrycget", idx, "-accelerator"), keymap_accel(names[i])); /* "" for backups, git */
    }
    CHECK(app->char_data != NULL);

    static const char *const why = "Push Edits to Game: no game started by Test in Game is running.";
    invoke_named(app, "push_edits");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), why);
    app_set_status(app, "Ready.");
    TKC(tk, app->btn_push_edits, "invoke");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), why);
    app_set_status(app, "Ready.");

    app->measure_pending = true;
    invoke_named(app, "save");
    app_test_check_msg(&m, 1, "Save", APP_TEST_SAVE_BUSY);
    TKC(tk, app->btn_save, "invoke");
    app_test_check_msg(&m, 2, "Save", APP_TEST_SAVE_BUSY);
    invoke_named(app, "test_game");
    app_test_check_msg(&m, 3, "Test in Game", APP_TEST_TEST_BUSY);
    TKC(tk, app->btn_test_game, "invoke");
    app_test_check_msg(&m, 4, "Test in Game", APP_TEST_TEST_BUSY);
    invoke_named(app, "rebuild");
    app_test_check_msg(&m, 5, "Rebuild EXE", APP_TEST_REBUILD_BUSY);
    CHECK(!app_rebuild_running(app));
    app_set_status(app, "Ready.");
    invoke_named(app, "measure");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), APP_TEST_MEASURE_BUSY);
    CHECK_INT_EQ(m.count, 5);

    app->measure_pending = false;
    invoke_named(app, "measure");
    app_test_check_msg(&m, 6, "Measure & Update Movelist", APP_TEST_MEASURE_NO_EXE);
    CHECK(!app_measure_running(app));
    TKC(tk, app->btn_test_game, "invoke");
    app_test_check_msg(&m, 7, "Test in Game", NULL);
    if (m.count == 7) {
        CHECK(util_startswith(m.text[6], "Could not find "));
        CHECK(strstr(m.text[6], "stage6_test_root") != NULL);
        CHECK(util_endswith(m.text[6], "mvc2dc.exe.\nBuild the PC port first."));
    }
    CHECK(!app_test_game_running(app));

    char *backups = util_path_join(test_tmp(), "shell_backups");
    util_mkdirs(backups);
    backup_git_manager_free(&app->backup_mgr);
    backup_git_manager_init(&app->backup_mgr, backups);
    invoke_named(app, "backups");
    char *win = toplevel_titled(tk, BACKUP_TITLE);
    CHECK(win != NULL);
    if (win) {
        CHECK_STR_EQ(R("wm", "state", win), "withdrawn");
        tkc_destroy(tk, win);
    }
    free(win);
    /* the window that listed the scratch folder is gone: the borrowed editor gets its own backup manager back */
    backup_git_manager_free(&app->backup_mgr);
    backup_git_manager_init(&app->backup_mgr, app->repo_root);
    free(backups);
    CHECK_INT_EQ(m.count, 7);
    app_test_end_test_root();
    app_test_shared_end();
}

static void test_the_pane_menu_cycles_focus(void)
{
    SHARED(tk, app);
    const char *names[] = {"pane_next", "pane_prev"};
    for (size_t i = 0; i < 2; i++) {
        TKC(tk, app->workspaces, "select", app->ws_gauge);
        app_cycle_pane(app, i == 0 ? 1 : -1);
        char *expected = util_xstrdup(selected_tab(app)); /* where the pane cycle lands from Tables */
        TKC(tk, app->workspaces, "select", app->ws_gauge);
        invoke_traced(app, names[i]);
        CHECK_STR_EQ(selected_tab(app), expected);
        free(expected);
    }
    TKC(tk, app->workspaces, "select", app->ws_move); /* the workspace tab is a ui variable: put back */
    app_test_shared_end();
}

static void test_the_state_menu_steps_between_actions(void)
{
    SHARED(tk, app);
    (void)tk;
    bool can_step = app->filtered_actions.n >= 2;
    CHECK(can_step);
    const ActionEntry *prev = NULL, *next = NULL;
    if (can_step) {
        prev = app->filtered_actions.v[0];
        next = app->filtered_actions.v[1];
        app_select_action(app, next, false);
        app->current_move = NULL;
        app->current_editor_move = NULL;
    }
    invoke_traced(app, "state_prev");
    if (can_step) CHECK(app->current_action == prev);
    app->current_move = NULL;
    app->current_editor_move = NULL;
    invoke_traced(app, "state_next");
    if (can_step) CHECK(app->current_action == next);
    app_test_shared_end();
}

static void test_undo_and_redo_move_snapshots_and_update_the_buttons(void)
{
    SHARED(tk, app);
    /* Stack transitions need a loaded character and the real app_undo.c. */
    app_push_undo(app, "test edit");
    CHECK_STR_EQ(R(app->btn_undo, "cget", "-state"), "normal");
    const char *redo[] = {"redo", "redo_alt"};
    for (size_t i = 0; i < 3; i++) {
        if (i < 2) invoke_named(app, "undo");
        else TKC(tk, app->btn_undo, "invoke");
        CHECK(app->undo_stack.n == 0 && app->redo_stack.n == 1);
        CHECK(!strcmp(R(app->btn_undo, "cget", "-state"), "disabled") &&
              !strcmp(R(app->btn_redo, "cget", "-state"), "normal"));

        if (i < 2) invoke_named(app, redo[i]);
        else TKC(tk, app->btn_redo, "invoke");
        CHECK(app->undo_stack.n == 1 && app->redo_stack.n == 0);
        CHECK(!strcmp(R(app->btn_undo, "cget", "-state"), "normal") &&
              !strcmp(R(app->btn_redo, "cget", "-state"), "disabled"));
    }
    app_test_shared_end();
}

static void test_reload_and_discard_menu_entries(void)
{
    SHARED(tk, app);
    tkc_set_msg_hook(tk, answer_no, NULL);
    app_set_status(app, "Ready.");
    invoke_named(app, "reload");
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Loaded 00: "));
    invoke_named(app, "discard");
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), "Discarded unsaved changes for ["));
    app_test_shared_end();
}

static void test_the_palette_and_form_boxes_change_the_preview(void)
{
    SHARED(tk, app);
    TKC(tk, app->cb_pal, "current", "2");
    TKC(tk, "event", "generate", app->cb_pal, "<<ComboboxSelected>>");
    CHECK_INT_EQ(app->palette_idx, 2);
    TKC(tk, app->cb_pal, "current", "0"); /* the palette box is a ui variable: put back */
    TKC(tk, "event", "generate", app->cb_pal, "<<ComboboxSelected>>");

    app = app_test_shared_get(0x01); /* Zangief has a second form. */
    if (!app) return;
    if (app->char_id == 0x01) TKC(tk, app->cb_form, "current", "1");
    TKC(tk, "event", "generate", app->cb_form, "<<ComboboxSelected>>");
    CHECK_INT_EQ(app->form_idx, 1);
    TKC(tk, app->cb_form, "current", "0"); /* and the form box too */
    TKC(tk, "event", "generate", app->cb_form, "<<ComboboxSelected>>");
    app_test_shared_end();
}

/* the character box: a pick loads the character (app_on_char_selected) and shows it in the box and the status bar */
static void test_a_picked_character_is_shown(void)
{
    /* the editor shows Zangief here (the test before): any character but Iceman will do as the start */
    App *app = app_test_shared_get(0x01);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    tkc_var_set(tk, app->var_char, "1E: Iceman"); /* what picking the row sets */
    TKC(tk, "event", "generate", app->cb_char, "<<ComboboxSelected>>");
    CHECK_INT_EQ(app->char_id, 0x1e);
    const ConstChar *c = constants_char_by_id(0x1e);
    char want[64], loaded[80];
    snprintf(want, sizeof want, "1E: %s", c ? c->name : "?");
    snprintf(loaded, sizeof loaded, "Loaded %s (", want);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_char), want);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_char), want);
    CHECK(util_startswith(tkc_var_get(tk, app->var_status), loaded));
    tkc_var_set(tk, app->var_char, "");
    TKC(tk, "event", "generate", app->cb_char, "<<ComboboxSelected>>"); /* nothing picked: nothing changes */
    CHECK_INT_EQ(app->char_id, 0x1e);
    app_test_shared_end(); /* leaves Iceman loaded: the last shared test */
}

static void test_menu_state_enables_and_disables_an_entry(void)
{
    SHARED(tk, app);
    const char *menu;
    int index;
    CHECK(app_menu_entry(app, "undo", &menu, &index));
    char idx[16];
    snprintf(idx, sizeof idx, "%d", index);
    CHECK_STR_EQ(R(menu, "entrycget", idx, "-state"), "disabled");
    app_push_undo(app, "test edit"); /* there is now a snapshot to undo */
    CHECK_STR_EQ(R(menu, "entrycget", idx, "-state"), "normal");
    app_menu_state(app, "undo", false);
    CHECK_STR_EQ(R(menu, "entrycget", idx, "-state"), "disabled");
    app_set_status(app, "Ready.");
    TKC(tk, menu, "invoke", idx); /* a disabled entry runs nothing */
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Ready.");
    CHECK_INT_EQ(app->undo_stack.n, 1);
    CHECK_INT_EQ(app->redo_stack.n, 0);
    app_menu_state(app, "undo", true);
    CHECK_STR_EQ(R(menu, "entrycget", idx, "-state"), "normal");
    app_menu_state(app, "no_such_entry", false); /* nothing */
    app_test_shared_end();
}

/* File > Quit and the close button: the state is saved, then the root is destroyed (a Tkc of each case's own) */
static void quit_through(bool by_menu)
{ /* own editor: it closes it */
    OPEN(tk, app);
    app->state_path = tmp_file(by_menu ? "shell_quit_state.json" : "shell_close_state.json");
    app_set_theme(app, "dark");
    if (by_menu) {
        invoke_named(app, "quit");
    } else {
        char *cmd = util_xstrdup(R("wm", "protocol", ".", "WM_DELETE_WINDOW"));
        TKC(tk, cmd); /* what the window manager runs */
        free(cmd);
    }
    CHECK(!TKC_TRY(tk, "winfo", "exists", "."));
    PyJson *st = session_load_state(app->state_path);
    const PyJson *theme = pyjson_obj_get(st, "theme");
    CHECK(theme && pyjson_type(theme) == PYJSON_STRING && !strcmp(pyjson_get_str(theme), "dark"));
    const PyJson *ws = pyjson_obj_get(st, "workspace");
    CHECK(ws && pyjson_type(ws) == PYJSON_STRING && !strcmp(pyjson_get_str(ws), "Move"));
    pyjson_free(st);
    remove(app->state_path);
    close_all(tk, app);
}

static void test_file_quit_saves_and_closes(void)
{
    quit_through(true);
}

static void test_the_close_button_saves_and_closes(void)
{
    quit_through(false);
}

/* ---- the remembered state ---- */

/* RememberedStateTests.test_a_fresh_editor_remembers_nothing_and_writes_nothing, and a close that writes nothing */
static void test_a_fresh_editor_remembers_nothing_and_writes_nothing(void)
{ /* own editor: about a fresh editor and the real state file */
    char *real = session_default_path(test_root());
    size_t n_before = 0, n_after = 0;
    unsigned char *before = util_read_bytes(real, &n_before);
    Tkc *tk = open_tk();
    if (!tk) {
        free(before);
        free(real);
        CHECK(0);
        return;
    }
    App *app = open_app(tk);
    CHECK(app->state_path == NULL);
    CHECK(!app_save_state(app));
    PyJson *got = app_restore_state(app, NULL);
    CHECK(got && pyjson_type(got) == PYJSON_OBJECT && pyjson_obj_len(got) == 0);
    pyjson_free(got);
    app_on_close(app);
    CHECK(!TKC_TRY(tk, "winfo", "exists", "."));
    unsigned char *after = util_read_bytes(real, &n_after);
    CHECK((before == NULL) == (after == NULL));
    if (before && after) {
        CHECK_INT_EQ(n_after, n_before);
        if (n_after == n_before) CHECK_MEM_EQ(after, before, n_before);
    }
    free(before);
    free(after);
    free(real);
    close_all(tk, app);
}

/* The lines of test_state_round_trips_through_the_editor about the workspace, the theme, the character and the
 * window */
static void test_state_round_trips_through_the_editor(void)
{ /* own editor: a state file, the theme and the window geometry */
    OPEN(tk, app);
    app->state_path = tmp_file("shell_state.json");
    tkc_var_set(tk, app->var_char, "01: Zangief");
    TKC(tk, "event", "generate", app->cb_char, "<<ComboboxSelected>>");
    TKC(tk, app->workspaces, "select", app->ws_assist);
    app_set_theme(app, "dark");
    TKC(tk, "wm", "geometry", ".", "1633x987+30+40");
    tkc_update(tk);
    TKC(tk, "event", "generate", ".", "<Map>"); /* changed: a root never mapped writes the remembered window */
    CHECK(app_save_state(app));
    char *text = util_read_text(app->state_path);
    PyJson *saved = text ? json(text) : NULL;
    free(text);
    CHECK(saved != NULL);
    if (saved) {
        const PyJson *v = pyjson_obj_get(saved, "char");
        CHECK(v && pyjson_type(v) == PYJSON_INT && pyjson_get_int(v) == 1);
        v = pyjson_obj_get(saved, "theme");
        CHECK(v && pyjson_type(v) == PYJSON_STRING && !strcmp(pyjson_get_str(v), "dark"));
        v = pyjson_obj_get(saved, "workspace");
        CHECK(v && pyjson_type(v) == PYJSON_STRING && !strcmp(pyjson_get_str(v), "Assists & Timers"));
        v = pyjson_obj_get(saved, "tree_search");
        CHECK(v && pyjson_type(v) == PYJSON_STRING && !strcmp(pyjson_get_str(v), ""));
        PyJson *win = pyjson_obj_get(saved, "window");
        CHECK(win && pyjson_type(win) == PYJSON_OBJECT);
        if (win && pyjson_type(win) == PYJSON_OBJECT) {
            const PyJson *x = pyjson_obj_get(win, "x"), *y = pyjson_obj_get(win, "y");
            CHECK(x && pyjson_get_int(x) == 30);
            CHECK(y && pyjson_get_int(y) == 40);
            pyjson_obj_set(win, "w", pyjson_new_int(1500));
            pyjson_obj_set(win, "h", pyjson_new_int(900));
            pyjson_obj_set(win, "x", pyjson_new_int(55));
            pyjson_obj_set(win, "y", pyjson_new_int(66));
        }
        char *out = pyjson_dumps(saved, -1, false, true);
        CHECK(util_write_text(app->state_path, out));
        free(out);
        pyjson_free(saved);
    }
    /* move everything elsewhere, then restore from the file */
    tkc_var_set(tk, app->var_char, "00: Ryu");
    TKC(tk, "event", "generate", app->cb_char, "<<ComboboxSelected>>");
    app_set_theme(app, "light");
    TKC(tk, app->workspaces, "select", app->ws_move);
    CHECK_INT_EQ(app->char_id, 0);
    PyJson *got = app_restore_state(app, NULL);
    const PyJson *c = pyjson_obj_get(got, "char");
    CHECK(c && pyjson_type(c) == PYJSON_INT && pyjson_get_int(c) == 1); /* the saved char */
    PyJson *want = json("{\"w\": 1500, \"h\": 900, \"x\": 55, \"y\": 66}");
    CHECK(pyjson_equal(pyjson_obj_get(got, "window"), want));
    pyjson_free(want);
    CHECK_INT_EQ(app->char_id, 0); /* a restore loads no character (the start-up loaded it before the restore: see
                                      * test_the_start_up_runs_in_its_real_order) */
    CHECK_INT_EQ(app_initial_char(got, false, 0), 1);
    CHECK(app_load_char(app, app_initial_char(got, false, 0), false)); /* the remembered one, loaded by hand here */
    pyjson_free(got);
    CHECK_INT_EQ(app->char_id, 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_char), "01: Zangief");
    CHECK_STR_EQ(theme_mode(app->theme), "dark");
    CHECK_STR_EQ(selected_tab(app), "Assists & Timers");
    tkc_update(tk);
    CHECK(util_endswith(R("wm", "geometry", "."), "+55+66"));
    remove(app->state_path);
    close_all(tk, app);
}

/* the rule of the window: a root never mapped keeps the remembered window, a zoomed one included */
static void test_a_remembered_zoomed_window_is_kept_until_the_root_is_mapped(Tkc *tk, App *app)
{ /* the window editor (window_editor_cases), its root not mapped yet: a remembered window and a state file */
    app->state_path = tmp_file("shell_zoomed.json");
    PyJson *raw = json("{\"window\": {\"w\": 1500, \"h\": 900, \"x\": 10, \"y\": 20, \"zoomed\": true}}");
    PyJson *clean = session_clean_state(raw);
    const PyJson *want = pyjson_obj_get(clean, "window");
    CHECK(want != NULL);
    pyjson_free(app_restore_state(app, raw));
    CHECK_STR_EQ(R("wm", "state", "."), "withdrawn"); /* the zoom waits */
    PyJson *snap = app_state_snapshot(app);
    CHECK(pyjson_equal(pyjson_obj_get(snap, "window"), want));
    pyjson_free(snap);
    CHECK(app_save_state(app));
    PyJson *loaded = session_load_state(app->state_path);
    CHECK(pyjson_equal(pyjson_obj_get(loaded, "window"), want));
    pyjson_free(loaded);
    pyjson_free(clean);
    pyjson_free(raw);
    remove(app->state_path);
    forget_state_path(app);
}

static void test_nothing_remembered_gives_no_window(void)
{
    SHARED(tk, app);
    tkc_update(tk);
    PyJson *snap = app_state_snapshot(app);
    CHECK(pyjson_obj_get(snap, "window") == NULL);
    CHECK(pyjson_obj_get(snap, "char") != NULL);
    pyjson_free(snap);
    app_test_shared_end();
}

static void test_a_map_of_the_root_reads_the_window_from_tk(Tkc *tk, App *app)
{ /* the window editor's last case (window_editor_cases): the root stays mapped for the editor's life; the restore
   * here replaces the remembered window of the case before and ends its waiting zoom */
    PyJson *raw = json("{\"window\": {\"w\": 1500, \"h\": 900, \"x\": 55, \"y\": 66}}");
    PyJson *clean = session_clean_state(raw);
    pyjson_free(app_restore_state(app, raw));
    TKC(tk, "wm", "geometry", ".", "1633x987+30+40");
    tkc_update(tk);
    PyJson *snap = app_state_snapshot(app);
    CHECK(pyjson_equal(pyjson_obj_get(snap, "window"), pyjson_obj_get(clean, "window")));
    pyjson_free(snap);
    TKC(tk, "event", "generate", app->cb_char, "<Map>"); /* a child's map is not the root's */
    snap = app_state_snapshot(app);
    CHECK(pyjson_equal(pyjson_obj_get(snap, "window"), pyjson_obj_get(clean, "window")));
    pyjson_free(snap);
    TKC(tk, "event", "generate", ".", "<Map>");
    snap = app_state_snapshot(app);
    const PyJson *win = pyjson_obj_get(snap, "window");
    CHECK(win != NULL);
    if (win) {
        const PyJson *x = pyjson_obj_get(win, "x"), *y = pyjson_obj_get(win, "y");
        CHECK(x && pyjson_get_int(x) == 30);
        CHECK(y && pyjson_get_int(y) == 40);
        CHECK(pyjson_obj_get(win, "zoomed") == NULL);
    }
    CHECK_STR_EQ(R("wm", "state", "."), "withdrawn");
    pyjson_free(snap);
    pyjson_free(clean);
    pyjson_free(raw);
}

/* a widget the snapshot asks is gone before the close: the save still writes, the close still closes. No die can be
 * provoked in app_save_state without a test switch: every Tk call of the snapshot is a TKC_TRY, and the rest dies only
 * when memory runs out. */
static void test_a_save_never_stops_the_close(void)
{ /* own editor: destroys a widget and closes */
    OPEN(tk, app);
    app->state_path = tmp_file("shell_no_notebook.json");
    tkc_destroy(tk, app->workspaces);
    app_on_close(app);
    CHECK(!TKC_TRY(tk, "winfo", "exists", "."));
    PyJson *st = session_load_state(app->state_path);
    CHECK(pyjson_obj_get(st, "char") != NULL);
    CHECK(pyjson_obj_get(st, "workspace") == NULL);
    pyjson_free(st);
    remove(app->state_path);
    close_all(tk, app);
}

static void test_a_damaged_state_file_leaves_the_editor_as_it_is(App *app)
{ /* the window editor's first case (window_editor_cases): a state file on disk, which changes nothing */
    app->state_path = tmp_file("shell_damaged.json");
    CHECK(util_write_text(app->state_path, "{ not json"));
    PyJson *got = app_restore_state(app, NULL);
    CHECK(got && pyjson_obj_len(got) == 0);
    pyjson_free(got);
    CHECK_INT_EQ(app->char_id, 0);
    remove(app->state_path);
    forget_state_path(app);
}

static void test_a_remembered_window_larger_than_the_screen_is_fitted(Tkc *tk, App *app)
{ /* the window editor (window_editor_cases): the window geometry */
    PyJson *st = json("{\"window\": {\"w\": 10000, \"h\": 600}}");
    pyjson_free(app_restore_state(app, st));
    pyjson_free(st);
    tkc_update(tk);
    int64_t sw = 0;
    TKC(tk, "winfo", "screenwidth", ".");
    CHECK(tkc_result_int(tk, &sw));
    int64_t w = atoll(R("wm", "geometry", "."));
    CHECK(w > 0 && w <= sw);
}

static void test_the_window_geometry_parser_reads_negative_positions(void)
{
    int w = 0, h = 0, x = 0, y = 0;
    CHECK(app_parse_geometry("1500x900+-8+-8", &w, &h, &x, &y));
    CHECK_INT_EQ(x, -8);
    CHECK_INT_EQ(y, -8);
    CHECK_INT_EQ(w, 1500);
    CHECK_INT_EQ(h, 900);
    CHECK(app_parse_geometry("1x2+3+4 and more", &w, &h, &x, &y)); /* re.match: the start is enough */
    CHECK_INT_EQ(y, 4);
    CHECK(!app_parse_geometry("1500x900", &w, &h, &x, &y));
    CHECK(!app_parse_geometry("1500x900-8-8", &w, &h, &x, &y));
    CHECK(!app_parse_geometry("x900+0+0", &w, &h, &x, &y));
    CHECK(!app_parse_geometry("-1x900+0+0", &w, &h, &x, &y));
    CHECK(!app_parse_geometry("1500x900+0+99999999999", &w, &h, &x, &y)); /* beyond an int */
    CHECK(app_parse_geometry("1500x900+-2147483648+2147483647", &w, &h, &x, &y));
    CHECK_INT_EQ(x, -2147483647 - 1);
    CHECK_INT_EQ(y, 2147483647);
}

/* the plan's case: since stage 4 the shell applies every remembered key, the inspector tab and the folded groups
 * included, so it keeps nothing aside (state_kept stays empty) */
static void test_what_the_shell_cannot_apply_is_kept(void)
{ /* own editor: restores a whole remembered state: theme, character, sashes */
    OPEN(tk, app);
    PyJson *raw = json("{\"char\": 1, \"theme\": \"dark\", \"workspace\": \"Movelist\", \"tree_search\": \"jump\", "
                       "\"inspector\": \"Knockback & Bounce\", \"folded\": [\"Look\", \"Sound\"], "
                       "\"sashes\": {\"tree\": 300, \"inspector\": 900, \"dock\": 500}}");
    PyJson *all = session_clean_state(raw);
    pyjson_free(raw);
    PyJson *got = app_restore_state(app, all);
    CHECK(pyjson_equal(got, all));
    CHECK_INT_EQ(app->char_id, 0); /* a restore loads no character: loaded by hand here (the real order is
                                      * test_the_start_up_runs_in_its_real_order) */
    CHECK(app_load_char(app, app_initial_char(got, false, 0), false));
    CHECK_INT_EQ(app->char_id, 1);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_char), "01: Zangief");
    CHECK_STR_EQ(theme_mode(app->theme), "dark");
    CHECK_STR_EQ(selected_tab(app), "Movelist");
    CHECK(app->move_tree != NULL);
    if (app->move_tree) CHECK_STR_EQ(tkc_var_get(tk, move_tree_view_var_search(app->move_tree)), "jump");
    SmapVal sv;
    CHECK(smap_get(&app->saved_sashes, "tree", &sv) && sv.i == 300);
    CHECK(smap_get(&app->saved_sashes, "inspector", &sv) && sv.i == 900);
    CHECK(smap_get(&app->saved_sashes, "dock", &sv) && sv.i == 500);
    CHECK_INT_EQ(pyjson_obj_len(app->state_kept), 0);
    TKC(tk, app->insp, "select");
    char *insp_tab = util_xstrdup(tkc_result(tk));
    CHECK_STR_EQ(R(app->insp, "tab", insp_tab, "-text"), "Knockback & Bounce");
    free(insp_tab);
    static const char *const folded[] = {"Look", "Sound"};
    for (size_t i = 0; i < 2; i++) {
        SmapVal group;
        CHECK(smap_get(&app->frame_groups, folded[i], &group) && fold_group_folded(group.p));
    }
    PyJson *snap = app_state_snapshot(app);
    const PyJson *sc = pyjson_obj_get(snap, "char");
    CHECK(sc && pyjson_equal(sc, pyjson_obj_get(all, "char")));
    static const char *const keys[6] = {"theme", "workspace", "tree_search", "inspector", "folded", "sashes"};
    for (int i = 0; i < 6; i++) {
        const PyJson *a = pyjson_obj_get(snap, keys[i]), *b = pyjson_obj_get(all, keys[i]);
        if (!(a && b && pyjson_equal(a, b))) fprintf(stderr, "shell: %s is not kept\n", keys[i]);
        CHECK(a && b && pyjson_equal(a, b));
    }
    pyjson_free(snap);
    pyjson_free(got);
    pyjson_free(all);
    close_all(tk, app);
}

/* Task 7 of v0.6.70: the start-up loads the one character it shows. */
static void test_the_start_up_character_is_chosen(void)
{ /* no editor: app_initial_char reads a state */
    PyJson *remembered = json("{\"char\": 5}");
    PyJson *last = json("{\"char\": 58}");
    PyJson *past = json("{\"char\": 59}");
    PyJson *below = json("{\"char\": -1}");
    PyJson *text = json("{\"char\": \"5\"}");
    PyJson *empty = json("{}");
    CHECK_INT_EQ(app_initial_char(remembered, true, 7), 7); /* --char beats the remembered one */
    CHECK_INT_EQ(app_initial_char(NULL, true, 0x1e), 0x1e);
    CHECK_INT_EQ(app_initial_char(remembered, false, 7), 5);
    CHECK_INT_EQ(app_initial_char(last, false, 0), 0x3a); /* the last of the 59 characters */
    CHECK_INT_EQ(app_initial_char(past, false, 0), 0);    /* out of range */
    CHECK_INT_EQ(app_initial_char(below, false, 0), 0);
    CHECK_INT_EQ(app_initial_char(text, false, 0), 0);    /* not an int */
    CHECK_INT_EQ(app_initial_char(empty, false, 0), 0);
    CHECK_INT_EQ(app_initial_char(NULL, false, 0), 0);
    pyjson_free(remembered);
    pyjson_free(last);
    pyjson_free(past);
    pyjson_free(below);
    pyjson_free(text);
    pyjson_free(empty);
}

static void test_the_editor_opens_on_one_character_and_a_restore_loads_none(void)
{ /* own editor: how often the start-up loads */
    Tkc *tk = open_tk();
    if (!tk) {
        CHECK(0);
        return;
    }
    dark_answer = true;
    app_theme_uses_dark = fake_dark;
    App *app = app_new_with_char(tk, test_root(), 0x05);
    CHECK(app != NULL);
    if (!app) {
        tkc_free(tk);
        return;
    }
    CHECK_INT_EQ(app->char_id, 5);
    CHECK_INT_EQ(app_load_count(app), 1);
    CHECK(app->char_data != NULL);
    char *label = app_char_label(5);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_char), label);
    free(label);
    PyJson *st = json("{\"char\": 5}");
    pyjson_free(app_restore_state(app, st));
    CHECK_INT_EQ(app_load_count(app), 1); /* the remembered character is the one shown: nothing more loads */
    CHECK_INT_EQ(app->char_id, 5);
    pyjson_free(st);
    st = json("{\"char\": 1}");
    pyjson_free(app_restore_state(app, st)); /* a restore never loads a character, whichever it names */
    CHECK_INT_EQ(app_load_count(app), 1);
    CHECK_INT_EQ(app->char_id, 5);
    pyjson_free(st);
    CHECK(app_load_char(app, 1, false)); /* a later load counts */
    CHECK_INT_EQ(app_load_count(app), 2);
    close_all(tk, app);
}

/* The start-up in the order of app_run_gui after Tk starts: the state, the window on the chosen character (with the
 * remembered one as the fallback of --char), then app_start_finish. NULL when no editor opens. */
static App *start_up(Tkc *tk, const char *state_json, bool char_given, int char_id)
{
    dark_answer = true;
    app_theme_uses_dark = fake_dark;
    PyJson *state = json(state_json);
    App *app = app_new_with_fallback(tk, test_root(), app_initial_char(state, char_given, char_id),
                                     app_initial_char(state, false, 0));
    if (app) app_start_finish(app, 1.0, NULL, state, char_given, false);
    pyjson_free(state);
    return app;
}

static bool starts_with(const char *s, const char *prefix)
{
    return !strncmp(s, prefix, strlen(prefix));
}

static void test_the_start_up_runs_in_its_real_order(void)
{ /* own editor, four times: the character and the status line the start-up leaves */
    Tkc *tk = open_tk();
    if (!tk) {
        CHECK(0);
        return;
    }
    /* the remembered Strider with a remembered theme: the status stays the load's, not "Theme: dark." */
    App *app = start_up(tk, "{\"char\": 5, \"theme\": \"dark\"}", false, 0);
    CHECK(app != NULL);
    if (!app) {
        tkc_free(tk);
        return;
    }
    CHECK_INT_EQ(app->char_id, 5);
    CHECK_INT_EQ(app_load_count(app), 1);
    CHECK_STR_EQ(theme_mode(app->theme), "dark");
    CHECK(starts_with(tkc_var_get(tk, app->var_status), "Loaded 05"));
    close_all(tk, app);

    /* --char beats the remembered character and its status is the last */
    tk = open_tk();
    app = tk ? start_up(tk, "{\"char\": 5, \"theme\": \"light\"}", true, 1) : NULL;
    CHECK(app != NULL);
    if (app) {
        CHECK_INT_EQ(app->char_id, 1);
        CHECK_INT_EQ(app_load_count(app), 1);
        CHECK(starts_with(tkc_var_get(tk, app->var_status), "Loaded 01"));
        close_all(tk, app);
    }

    /* a --char that cannot be loaded leaves the remembered character shown, with the failure as the status */
    tk = open_tk();
    app = tk ? start_up(tk, "{\"char\": 5, \"theme\": \"dark\"}", true, -1) : NULL;
    CHECK(app != NULL);
    if (app) {
        CHECK_INT_EQ(app->char_id, 5);
        CHECK(app->char_data != NULL);
        CHECK_INT_EQ(app_load_count(app), 1);
        CHECK(starts_with(tkc_var_get(tk, app->var_status), "Could not load "));
        close_all(tk, app);
    }

    /* a remembered 00 with a theme: the restore's own line, as before */
    tk = open_tk();
    app = tk ? start_up(tk, "{\"char\": 0, \"theme\": \"dark\"}", false, 0) : NULL;
    CHECK(app != NULL);
    if (app) {
        CHECK_INT_EQ(app->char_id, 0);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Theme: dark.");
        close_all(tk, app);
    }
}

static void test_a_character_that_cannot_be_loaded_gives_ryu(void)
{ /* own editor: app_new_with_char with an id no character has */
    Tkc *tk = open_tk();
    if (!tk) {
        CHECK(0);
        return;
    }
    dark_answer = true;
    app_theme_uses_dark = fake_dark;
    App *app = app_new_with_char(tk, test_root(), -1);
    CHECK(app != NULL);
    if (!app) {
        tkc_free(tk);
        return;
    }
    CHECK_INT_EQ(app->char_id, 0);
    CHECK(app->char_data != NULL);
    CHECK_INT_EQ(app_load_count(app), 1);
    CHECK(starts_with(tkc_var_get(tk, app->var_status), "Could not load "));
    char *label = app_char_label(0);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_sb_char), label);
    free(label);
    close_all(tk, app);
}

/* the plan's case */
static void test_closing_never_fails_on_the_state_file(void)
{ /* own editor: closes the editor */
    OPEN(tk, app);
    app->state_path = util_path_join(test_tmp(), "no/such/folder/state.json");
    CHECK(!app_save_state(app));
    app_on_close(app);
    CHECK(!TKC_TRY(tk, "winfo", "exists", ".")); /* the root is gone */
    close_all(tk, app);
}

/* ---- find_repo_root ---- */

static void test_the_repository_is_found(void)
{
    char *got = app_find_repo_root(test_root());
    CHECK_STR_EQ(got, test_root());
    free(got);
    /* Explicit invalid roots must not fall back to an unrelated repository. */
    got = app_find_repo_root(test_tmp());
    CHECK(got == NULL);
    free(got);
    got = app_find_repo_root("");
    CHECK(got == NULL);
    free(got);
    /* Discovery is permitted only when the option is omitted. */
    got = app_find_repo_root(NULL);
    CHECK(got != NULL);
    if (got) {
        char *inc = util_path_join(got, "include/fighter.h");
        CHECK(util_file_exists(inc));
        free(inc);
    }
    free(got);
}

static void test_the_toolbar_and_the_status_bar_have_tips(void)
{
    SHARED(tk, app);
    CHECK(tooltip_has(app->tips, app->cb_char));
    CHECK(tooltip_has(app->tips, app->cb_pal));
    CHECK(tooltip_has(app->tips, app->cb_form));
    CHECK(tooltip_has(app->tips, app->btn_undo));
    CHECK(tooltip_has(app->tips, app->btn_redo));
    CHECK(tooltip_has(app->tips, app->btn_save));
    CHECK(tooltip_has(app->tips, app->btn_test_game));
    CHECK(tooltip_has(app->tips, app->status_lbl));
    CHECK(tooltip_has(app->tips, app->progress_bar));

    TKC(tk, "winfo", "parent", app->btn_save);
    char *top = util_xstrdup(tkc_result(tk));
    TKC(tk, "winfo", "children", top);
    StrList tkids = tkc_result_list(tk);
    if (tkids.n >= 3) {
        CHECK(tooltip_has(app->tips, tkids.v[0]));
        CHECK(tooltip_has(app->tips, tkids.v[2]));
    }
    strlist_free(&tkids);
    free(top);

    TKC(tk, "winfo", "parent", app->cb_form);
    char *fbar = util_xstrdup(tkc_result(tk));
    TKC(tk, "winfo", "children", fbar);
    StrList fkids = tkc_result_list(tk);
    if (fkids.n >= 1) CHECK(tooltip_has(app->tips, fkids.v[0]));
    strlist_free(&fkids);
    free(fbar);

    TKC(tk, "winfo", "parent", app->status_lbl);
    char *sbar = util_xstrdup(tkc_result(tk));
    TKC(tk, "winfo", "children", sbar);
    StrList skids = tkc_result_list(tk);
    CHECK_INT_EQ(skids.n, 7);
    for (size_t i = 0; i < skids.n; i++) CHECK(tooltip_has(app->tips, skids.v[i]));
    strlist_free(&skids);
    free(sbar);

    ToolTip *t_save = tooltip_of(app->tips, app->btn_save);
    ToolTip *t_redo = tooltip_of(app->tips, app->btn_redo);
    CHECK(t_save && strstr(tooltip_text(t_save), "Ctrl+S") != NULL);
    CHECK(t_redo && strstr(tooltip_text(t_redo), "Ctrl+Y") != NULL);
    app_test_shared_end();
}

static void test_the_tip_colours_follow_the_theme(Tkc *tk, App *app)
{ /* the theme editor (theme_editor_cases): it changes the theme, and puts back the Save button's tip */
    tkc_update(tk);
    ToolTip *tip = tooltip_of(app->tips, app->btn_save);
    CHECK(tip != NULL);
    if (tip) {
        tooltip_set_delay(tip, 0);
        app_set_theme(app, "dark");
        TKC(tk, "event", "generate", app->btn_save, "<Enter>");
        tkc_update(tk);
        const char *win = tooltip_window(tip);
        CHECK(win != NULL);
        if (win) {
            TKC(tk, "winfo", "children", win);
            StrList ch = tkc_result_list(tk);
            CHECK_INT_EQ(ch.n, 1);
            if (ch.n == 1) {
                CHECK_STR_EQ(R(ch.v[0], "cget", "-background"), theme_c(app->theme, "tip_bg"));
                CHECK_STR_EQ(R(ch.v[0], "cget", "-foreground"), theme_c(app->theme, "tip_fg"));
            }
            strlist_free(&ch);
        }
        tooltip_hide(tip);
        app_set_theme(app, "light");
        TKC(tk, "event", "generate", app->btn_save, "<Enter>");
        tkc_update(tk);
        win = tooltip_window(tip);
        CHECK(win != NULL);
        if (win) {
            TKC(tk, "winfo", "children", win);
            StrList ch = tkc_result_list(tk);
            CHECK_INT_EQ(ch.n, 1);
            if (ch.n == 1) {
                CHECK_STR_EQ(R(ch.v[0], "cget", "-background"), theme_c(app->theme, "tip_bg"));
                CHECK_STR_EQ(R(ch.v[0], "cget", "-foreground"), theme_c(app->theme, "tip_fg"));
            }
            strlist_free(&ch);
        }
        /* the editor goes on to the scan: the tip leaves the screen, it waits again as tooltip_attach made it, and the
         * button loses the active state ttk's own <Enter> binding gave it (no <Leave> follows a generated <Enter>) */
        tooltip_hide(tip);
        tooltip_set_delay(tip, 400);
        TKC(tk, app->btn_save, "state", "!active");
    }
}

static void test_help_opens_from_its_menu_entry(void)
{
    SHARED(tk, app);
    invoke_named(app, "help");
    CHECK(app->help_win != NULL);
    if (app->help_win) CHECK_STR_EQ(R("wm", "title", app->help_win), "Keyboard shortcuts");
    key_help_close(app);
    CHECK(app->help_win == NULL);
    app_test_shared_end();
}

/* the plan's case, at stage 3: Find and Go to reach the move tree the Move workspace mounts */
static void test_find_and_go_to_reach_the_move_tree(void)
{
    SHARED(tk, app);
    CHECK(app->move_tree != NULL);
    if (!app->move_tree) {
        app_test_shared_end();
        return;
    }
    const char *search = move_tree_view_ent_search(app->move_tree);
    move_tree_view_set_search(app->move_tree, "standing");
    TKC(tk, search, "selection", "clear");
    TKC(tk, app->workspaces, "select", app->ws_gauge);
    app_set_status(app, "Ready.");
    /* A withdrawn root cannot take focus, but Tk still receives the request for the search field. */
    const char *focus_words[] = {"focus", search};
    char *focus_cmd = tkc_list(focus_words, 2);
    CommandCount focus = {focus_cmd, 0};
    const char *trace = tkc_command_args(tk, NULL, count_command, &focus);
    TKC(tk, "trace", "add", "execution", "focus", "enter", trace);
    invoke_named(app, "find");
    TKC(tk, "trace", "remove", "execution", "focus", "enter", trace);
    TKC(tk, "rename", trace, "");
    free(focus_cmd);
    CHECK_INT_EQ(focus.calls, 1);
    CHECK_STR_EQ(R(search, "selection", "present"), "1");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Find: type to narrow the move tree, Esc clears the search.");
    CHECK_STR_EQ(selected_tab(app), "Move");
    app_set_status(app, "Ready.");
    invoke_named(app, "goto");
    CHECK(app->goto_win != NULL);
    if (app->goto_win) CHECK_STR_EQ(R("winfo", "exists", app->goto_win), "1");
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Ready.");
    key_goto_close(app);
    CHECK(app->goto_win == NULL);
    move_tree_view_set_search(app->move_tree, ""); /* the search box is a ui variable: put back */
    app_test_shared_end();
}

static void test_the_move_tree_menu_folds_and_unfolds_a_folder(void)
{
    SHARED(tk, app);
    CHECK(app->move_tree != NULL);
    if (!app->move_tree) {
        app_test_shared_end();
        return;
    }
    const char *tree = move_tree_view_view(app->move_tree);
    const char *folder = "test_folder";
    TKC(tk, tree, "insert", "", "end", "-id", folder, "-open", "1");
    TKC(tk, tree, "insert", folder, "end", "-text", "A move");
    TKC(tk, tree, "focus", folder);
    invoke_named(app, "tree_fold");
    CHECK_STR_EQ(R(tree, "item", folder, "-open"), "0");
    invoke_named(app, "tree_unfold");
    CHECK_STR_EQ(R(tree, "item", folder, "-open"), "1");
    invoke_named(app, "tree_pick");
    CHECK_STR_EQ(R(tree, "item", folder, "-open"), "0");
    TKC(tk, tree, "delete", folder); /* the probe row goes: the editor is borrowed */
    app_test_shared_end();
}

/* ---- the way button of a command that cannot act (app_cannot.c) ---- */

static int way_runs, then_runs;

static void count_way(App *app)
{
    (void)app;
    way_runs++;
}

static void count_then(App *app)
{
    (void)app;
    then_runs++;
}

static bool way_shown(App *app)
{
    Tkc *tk = app->tk;
    return !strcmp(R("winfo", "manager", app->cannot_btn), "pack") && app_cannot_offered(app);
}

/* the button's own <Return> binding run as Tk runs it: 3 is a break */
static void press_enter_on_way(App *app)
{
    Tkc *tk = app->tk;
    TKC(tk, "bind", app->cannot_btn, "<Return>");
    char *script = util_xstrdup(tkc_result(tk));
    CHECK(script[0] != '\0');
    TKC(tk, "catch", script);
    CHECK_STR_EQ(tkc_result(tk), "3");
    free(script);
}

static void test_a_command_that_cannot_act_says_why_and_offers_the_way(void)
{
    SHARED(tk, app);
    way_runs = then_runs = 0;
    char *status = util_xstrdup(tkc_var_get(tk, app->var_status));
    CHECK(!way_shown(app));

    /* shown: the reason in the status line and the pane (a status line, not an error), the button at the bar's end */
    app_cannot(app, "Shell test: this command cannot act here.", "Take the way", count_way, count_then);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Shell test: this command cannot act here.");
    CHECK_STR_EQ(app_output_last(app), "Shell test: this command cannot act here.");
    CHECK(app_output_folded(app)); /* not an error: the pane stays as it was */
    CHECK(way_shown(app));
    CHECK_STR_EQ(R(app->cannot_btn, "cget", "-text"), "Take the way");
    CHECK_PACK(app->cannot_btn, "-side", "right");
    TKC(tk, "pack", "slaves", R("winfo", "parent", app->status_lbl));
    StrList packed = tkc_result_list(tk);
    size_t at_btn = packed.n, at_lbl = packed.n;
    for (size_t i = 0; i < packed.n; i++) {
        if (!strcmp(packed.v[i], app->cannot_btn)) at_btn = i;
        if (!strcmp(packed.v[i], app->status_lbl)) at_lbl = i;
    }
    CHECK(at_btn < at_lbl && at_lbl < packed.n); /* packed before the expanding label: it keeps its room */
    strlist_free(&packed);

    /* pressed: the way, then the command, and the button is gone */
    TKC(tk, app->cannot_btn, "invoke");
    CHECK_INT_EQ(way_runs, 1);
    CHECK_INT_EQ(then_runs, 1);
    CHECK(!way_shown(app));
    TKC(tk, app->cannot_btn, "invoke"); /* a stale press does nothing */
    CHECK_INT_EQ(way_runs, 1);

    /* Enter on the button presses it */
    app_cannot(app, "Shell test: again.", "Take the way", count_way, NULL);
    press_enter_on_way(app);
    CHECK_INT_EQ(way_runs, 2);
    CHECK_INT_EQ(then_runs, 1);
    CHECK(!way_shown(app));

    /* gone at the next status text, even one set straight on the variable */
    app_cannot(app, "Shell test: again.", "Take the way", count_way, NULL);
    CHECK(way_shown(app));
    app_set_status(app, "Shell test: something else.");
    CHECK(!way_shown(app));
    app_cannot(app, "Shell test: again.", "Take the way", count_way, NULL);
    tkc_var_set(tk, app->var_status, "Shell test: a field's refusal.");
    CHECK(!way_shown(app));

    /* gone at the next command of a menu entry (Help sets no status) and of a key */
    app_cannot(app, "Shell test: again.", "Take the way", count_way, NULL);
    invoke_named(app, "help");
    CHECK(!way_shown(app));
    key_help_close(app);
    app_cannot(app, "Shell test: again.", "Take the way", count_way, NULL);
    CHECK(app_press_key(app, "F1", ".", 0));
    CHECK(!way_shown(app));
    key_help_close(app);

    /* gone when another workspace is selected */
    TKC(tk, app->workspaces, "select", app->ws_move);
    tkc_update(tk);
    app_cannot(app, "Shell test: again.", "Take the way", count_way, NULL);
    TKC(tk, app->workspaces, "select", app->ws_char);
    tkc_update(tk);
    CHECK(!way_shown(app));
    TKC(tk, app->workspaces, "select", app->ws_move);
    tkc_update(tk);

    /* a reason with no way: no button */
    app_cannot(app, "Shell test: no way.", NULL, NULL, NULL);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Shell test: no way.");
    CHECK(!way_shown(app));
    CHECK_INT_EQ(way_runs, 2);

    app_set_status(app, status);
    free(status);
    app_test_shared_end();
}

/* ---- editors shared by the cases that cannot borrow the suite's ---- */

/* One editor for the four cases that change the theme. The focus-in case is first: it reads a new editor, on follow
 * with Windows dark, and counts the theme's reads from there. The menu case and the tip case set each mode they read.
 * The scan is last: it replaces the state path and the backup manager and ends on the theme its last press set, so the
 * editor is closed after it. It starts on the theme a new editor has, and with the Save button's tip put back. */
static void theme_editor_cases(void)
{
    AppTestMsgs scan_msgs; /* here, not in the scan: its message hook lives until close_all */
    OPEN(tk, app);
    test_the_root_focus_in_reads_windows_again_on_follow(tk, app);
    end_case("the root focus-in case");
    test_the_theme_menu_sets_the_theme(tk, app);
    end_case("the theme menu case");
    test_the_tip_colours_follow_the_theme(tk, app);
    end_case("the tip colours case");
    dark_answer = true;
    app_set_theme(app, "follow"); /* as open_app left it: follow, dark */
    test_every_entry_and_button_runs_and_none_is_not_built_yet(tk, app, &scan_msgs);
    close_all(tk, app);
}

/* One editor for the four cases about the remembered window. Its root is not mapped until the last case, so the three
 * before it read the remembered window as a new editor does; each restore replaces the remembered window of the case
 * before (and ends a waiting zoom), and a case that sets a state path removes the file and forgets the path. */
static void window_editor_cases(void)
{
    OPEN(tk, app);
    test_a_damaged_state_file_leaves_the_editor_as_it_is(app);
    end_case("the damaged state file case");
    test_a_remembered_window_larger_than_the_screen_is_fitted(tk, app);
    end_case("the window larger than the screen case");
    test_a_remembered_zoomed_window_is_kept_until_the_root_is_mapped(tk, app);
    end_case("the remembered zoomed window case");
    test_a_map_of_the_root_reads_the_window_from_tk(tk, app);
    close_all(tk, app);
}

void suite_shell(void)
{
    /* the editor with Ryu, borrowed in turn by the tests that read the built window or put back what they move */
    test_the_window_and_the_status_bar(); /* first: it checks the status line the load left */
    test_nothing_remembered_gives_no_window();
    test_the_toolbar_as_app_py_builds_it();
    test_the_status_bar_as_app_py_builds_it();
    test_six_workspaces();
    test_the_menus_as_app_py_builds_them();
    test_button_timing();
    test_menus_hold_the_toolbar_commands();
    test_menus_show_every_accelerator();
    test_menu_entries_run_their_commands();
    test_the_save_entry_runs_save();
    test_the_scan_counts_only_presses_that_ran();
    test_the_pane_menu_cycles_focus();
    test_undo_and_redo_move_snapshots_and_update_the_buttons();
    test_menu_state_enables_and_disables_an_entry();
    test_the_state_menu_steps_between_actions();
    test_the_toolbar_and_the_status_bar_have_tips();
    test_a_command_that_cannot_act_says_why_and_offers_the_way();
    test_help_opens_from_its_menu_entry();
    test_find_and_go_to_reach_the_move_tree();
    test_the_move_tree_menu_folds_and_unfolds_a_folder();
    test_reload_and_discard_menu_entries();
    test_the_stage_6_entries_and_buttons_reach_their_functions(); /* on Ryu, before the two that load another */
    test_the_palette_and_form_boxes_change_the_preview();
    test_a_picked_character_is_shown(); /* last: it leaves another character loaded */
    app_test_shared_close();
    /* an editor of their own: the theme (four cases on one), closing, the remembered state (the four cases about the
     * window on one), the start-up */
    theme_editor_cases();
    test_file_quit_saves_and_closes();
    test_the_close_button_saves_and_closes();
    test_a_fresh_editor_remembers_nothing_and_writes_nothing();
    test_state_round_trips_through_the_editor();
    window_editor_cases();
    test_a_save_never_stops_the_close();
    test_the_window_geometry_parser_reads_negative_positions();
    test_what_the_shell_cannot_apply_is_kept();
    test_the_start_up_character_is_chosen();
    test_the_editor_opens_on_one_character_and_a_restore_loads_none();
    test_the_start_up_runs_in_its_real_order();
    test_a_character_that_cannot_be_loaded_gives_ryu();
    test_closing_never_fails_on_the_state_file();
    test_the_repository_is_found();
}
