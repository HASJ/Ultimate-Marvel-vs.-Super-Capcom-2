/* app_shell: the shell of the move editor (tools/move_editor/app.py without its panels); see app.h. The variables of
 * _init_vars and the rest of __init__ are app_vars.c's (app_vars_init); _refresh_statusbar is app_nav.c's.
 *
 * The shell builds the Move workspace before binding its shortcuts and loading the one character it opens with. It wires
 * its menus, colours the canvas, timeline, inspector scrollers, tree and tooltips, and applies all remembered state. Closing
 * saves the state and stops playback before destroying the root. Where it differs from app.py, and why:
 *   - a Tk error in the three theme refreshes is caught via the local util_die hook;
 *   - app_new sets the character box to the character it opens with before app_load_char (set_char), so the box and
 *     the status bar name a character when the load cannot run; the start-up loads only that character (the one
 *     --char names, else the remembered one, else 00); one that cannot be read gives the remembered character (after a
 *     failed --char) or else 00, with the failed load's message as the status, and the status the load left is put
 *     back after the restore (app_start_finish) unless --char is absent and the remembered character is 00, as the old order of loads
 *     left it;
 *   - with no move tree (none was built) the snapshot's tree_search is "" and a restored one is not applied;
 *   - app_refresh_statusbar_at_idle refreshes the status bar again at idle after every app_push_undo, so the first
 *     edit's unsaved text shows at once (the user's ruling of 2026-11-28; the Python waits for the next action);
 *   - a sixth workspace, Sprites (app_sprites.c), picks a frame's sprite from thumbnails (app.py has none); the state
 *     file stores it as "Sprites";
 *   - the fifth workspace is titled "Tables" (app.py: "Gauge tables"); the remembered state still stores it as "Gauge
 *     tables", so a state file of either editor opens on it;
 *   - Edit > Go to Move of Attack Row (Ctrl+Enter) runs app_cmd_attack_goto (app_cannot.c); app.py has no such entry;
 *     nor the entries under it, Select All Attack Rows, Scale Attack Column..., Copy Attack Row Values and Paste Attack
 *     Row Values... (app_cmd_attack_*, app_tables_batch.c);
 *   - a command that cannot act says why and offers the way (app_cannot.c): the status bar has a way button at its right
 *     end, packed only while it is offered; the menu entries that need the Move workspace or a selection run
 *     app_cannot.c's app_cmd_* commands, and every menu entry (on_menu_cmd) takes the button away before it runs;
 *   - the Output pane (app_output.c) is built between the status bar and the workspaces; app_set_status puts every text it
 *     shows into the pane (but a text equal to the pane's last one), app_set_status_quiet sets the status alone (the jobs'
 *     running clocks); app_start_finish names the day's log folder (backups\\move_editor\\logs) and the saved-changes folder
 *     (backups\\move_editor\\changes, app_changes.c) only when it remembers state, and then the drafts' folder
 *     (backups\\move_editor\\drafts, app_drafts.c), restoring the shown character's draft; File > Discard Draft follows
 *     Reload character;
 *   - the window title starts with a dot (APP_TITLE_DOT) while anything is unsaved (app_set_title_unsaved, called by
 *     app_refresh_statusbar); app.py's title never changes;
 *   - the character box takes typing (on_char_key): letters within a second make a prefix, the box shows the first
 *     character whose name starts with it, and Enter picks it as the list does; Escape or leaving the box puts the
 *     loaded character back. */
#include "app.h"

#include <ctype.h>
#include <limits.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "calc_core.h"
#include "constants.h"
#include "key_actions.h"
#include "keymap.h"
#include "session.h"
#include "span.h"
#include "util.h"

const char *const APP_WORKSPACE_TITLES[APP_N_WORKSPACES] = {"Move", "Character", "Assists & Timers", "Movelist", "Tables",
                                                            "Sprites"};
/* What editor_state.json stores for each workspace: the title, but the Tables workspace keeps its old name, so a
 * state file written before the rename still opens on it. */
static const char *const WORKSPACE_STATE_NAMES[APP_N_WORKSPACES] = {"Move", "Character", "Assists & Timers", "Movelist",
                                                                    "Gauge tables", "Sprites"};

/* The stored name of a workspace title, and the title of a stored name (a title is read as itself). */
static const char *workspace_state_name(const char *title)
{
    for (size_t i = 0; i < APP_N_WORKSPACES; i++)
        if (!strcmp(title, APP_WORKSPACE_TITLES[i])) return WORKSPACE_STATE_NAMES[i];
    return title;
}

static const char *workspace_title(const char *name)
{
    for (size_t i = 0; i < APP_N_WORKSPACES; i++)
        if (!strcmp(name, WORKSPACE_STATE_NAMES[i])) return APP_WORKSPACE_TITLES[i];
    return name;
}

bool (*app_theme_uses_dark)(void) = NULL;

typedef struct {
    const char *menu;
    int index;
} MenuItem;

/* What a menu entry, a button or a binding needs when it runs: the app, the text it shows, a number. */
typedef struct {
    App *app;
    char *text;
    int n;
} Act;

/* A menu entry's command: the way button of app_cannot goes first, then fn(ctx). */
typedef struct {
    App *app;
    TkcFn fn;
    void *ctx;
} MenuCmd;

typedef struct {
    App pub; /* first, so that an App * is an AppPriv * */
    StrMap menu_items; /* _menu_items: name -> MenuItem * */
    StrMap menu_keys;  /* _menu_keys */
    VEC(Act *) acts;
    VEC(MenuCmd *) menu_cmds;
    PyJson *window_restored; /* the "window" app_restore_state last applied, as cleaned; NULL for none */
    bool mapped;             /* a <Map> of the root since app_new */
    bool zoom_pending;       /* a remembered zoomed that restore_window could not apply yet */
    TkcTimer *sb_idle;       /* app_refresh_statusbar_at_idle's pending refresh */
    char ahead[32];          /* the character box's type-ahead: the prefix typed so far */
    ULONGLONG ahead_ms;      /* when its last key came (GetTickCount64) */
    bool ahead_shown;        /* the box shows a character the type-ahead found that Enter has not picked yet */
} AppPriv;

static AppPriv *priv(const App *app)
{
    return (AppPriv *)app;
}

static Act *act_new(App *app, const char *text, int n)
{
    Act *a = util_xcalloc(1, sizeof *a);
    a->app = app;
    a->text = util_xstrdup(text ? text : "");
    a->n = n;
    VEC_PUSH(&priv(app)->acts, a);
    return a;
}

/* f"{v:02X}" and f"{v:02x}" as Python writes them (a negative number keeps its sign before the digits) */
static void py_hex02(char *out, size_t size, int v, bool upper)
{
    long long m = v;
    const char *sign = m < 0 ? "-" : "";
    if (m < 0) m = -m;
    if (*sign) snprintf(out, size, upper ? "%s%llX" : "%s%llx", sign, m);
    else snprintf(out, size, upper ? "%02llX" : "%02llx", m);
}

char *app_char_label(int char_id)
{
    char up[24], low[24];
    py_hex02(up, sizeof up, char_id, true);
    py_hex02(low, sizeof low, char_id, false);
    const ConstChar *c = constants_char_by_id(char_id);
    StrBuf sb;
    sb_init(&sb);
    if (c) sb_printf(&sb, "%s: %s", up, c->name);
    else sb_printf(&sb, "%s: pl%s", up, low);
    return sb_take(&sb);
}

void app_set_status_quiet(App *app, const char *text)
{
    tkc_var_set(app->tk, app->var_status, text);
    app_refresh_statusbar(app);
}

void app_set_status(App *app, const char *text)
{
    const char *last = app_output_last(app);
    if (!last || strcmp(last, text ? text : "")) app_output_append(app, APP_OUT_STATUS, text ? text : "");
    app_set_status_quiet(app, text);
}

void app_set_title_unsaved(App *app, bool unsaved)
{
    if (!app || !app->tk || app->closing) return;
    if (!TKC_TRY(app->tk, "wm", "title", ".")) return;
    bool dotted = util_startswith(tkc_result(app->tk), APP_TITLE_DOT);
    if (dotted == unsaved) return;
    TKC_TRY(app->tk, "wm", "title", ".", unsaved ? APP_TITLE_DOT APP_TITLE_TEXT : APP_TITLE_TEXT);
}

static void statusbar_at_idle(void *ctx)
{
    app_refresh_statusbar(ctx);
}

/* An edit pushes its undo step (which refreshes the bar) before it sets its dirty flag: the bar is refreshed again
 * when Tk is next idle, after the edit's handler has returned. */
void app_refresh_statusbar_at_idle(App *app)
{
    if (!app || !app->tk) return;
    tkc_after_idle(app->tk, &priv(app)->sb_idle, statusbar_at_idle, app);
}

/* The part of load_char the shell has: the character box and the status bar, no data */
static void set_char(App *app, int char_id)
{
    app->char_id = char_id;
    char *label = app_char_label(char_id);
    tkc_var_set(app->tk, app->var_char, label);
    free(label);
    app_refresh_statusbar(app);
}

/* ---- theme ---- */

typedef struct ThemeRefresh {
    jmp_buf jump;
    void (*old_hook)(const char *);
    struct ThemeRefresh *previous;
} ThemeRefresh;

static _Thread_local ThemeRefresh *theme_refresh_scope;

static void theme_refresh_die(const char *msg)
{
    ThemeRefresh *scope = theme_refresh_scope;
    if (util_startswith(msg, "tk: ")) longjmp(scope->jump, 1);
    util_die_hook = scope->old_hook;
    theme_refresh_scope = scope->previous;
    util_die("%s", msg);
}

/* _on_theme (app.py:911-932) */
static void on_theme(void *ctx, Theme *th)
{
    App *app = ctx;
    Tkc *tk = app->tk;
    tips_set_colors(app->tips, theme_c(th, "tip_bg"), theme_c(th, "tip_fg"));
    free(app->live_default_bg);
    app->live_default_bg = util_xstrdup(theme_c(th, "field_bg"));
    app_output_apply_theme(app);
    if (!app->canvas) return;

    const char *canvas_bg = theme_c(th, "canvas_bg");
    const char *focus = theme_c(th, "focus");
    TKC(tk, app->canvas, "configure", "-background", canvas_bg, "-highlightbackground", canvas_bg,
        "-highlightcolor", focus);
    TKC(tk, app->timeline, "configure", "-background", theme_c(th, "tl_bg"),
        "-highlightbackground", theme_c(th, "tl_edge"), "-highlightcolor", focus);
    for (size_t i = 0; i < app->scrollers.n; i++)
        scrollable_frame_recolor(app->scrollers.v[i], theme_c(th, "bg"));
    theme_recolor(th, ".");
    if (app->move_tree) move_tree_view_apply_theme(app->move_tree, th);
    app_changes_apply_theme(app); /* the colour of the marked tree rows */
    tkc_var_set(tk, app->var_theme, theme_mode(th));
    if (!app->char_data) return;

    ThemeRefresh scope = {.old_hook = util_die_hook, .previous = theme_refresh_scope};
    theme_refresh_scope = &scope;
    util_die_hook = theme_refresh_die;
    if (!setjmp(scope.jump)) {
        app_refresh_live_readout(app);
        app_refresh_timeline(app);
        app_redraw_canvas(app);
    }
    util_die_hook = scope.old_hook;
    theme_refresh_scope = scope.previous;
}

void app_set_theme(App *app, const char *mode)
{
    theme_set_mode(app->theme, mode);
    StrBuf sb;
    sb_init(&sb);
    if (!strcmp(mode, "follow"))
        sb_printf(&sb, "Theme: follow Windows (%s).", theme_is_dark(app->theme) ? "dark" : "light");
    else sb_printf(&sb, "Theme: %s.", mode);
    app_set_status(app, sb.s);
    sb_free(&sb);
}

static void on_theme_entry(void *ctx)
{
    Act *a = ctx;
    app_set_theme(a->app, a->text);
}

static bool on_root_focus_in(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    if (!strcmp(ev->widget, ".")) theme_refresh(app->theme);
    return false;
}

/* ---- menus ---- */

static void on_menu_cmd(void *ctx)
{
    MenuCmd *m = ctx;
    app_cannot_clear(m->app); /* a new command: the way offered for the last one goes */
    m->fn(m->ctx);
}

/* _mcmd: key_id ("" for none) names the keymap entry that gives the accelerator; accel (not NULL) replaces it. */
static void mcmd(App *app, const char *menu, const char *name, const char *label, TkcFn fn, void *ctx,
                 const char *key_id, const char *accel)
{
    Tkc *tk = app->tk;
    const char *text = accel ? accel : (*key_id ? keymap_accel(key_id) : "");
    MenuCmd *m = util_xcalloc(1, sizeof *m);
    m->app = app;
    m->fn = fn;
    m->ctx = ctx;
    VEC_PUSH(&priv(app)->menu_cmds, m);
    const char *cmd = tkc_command(tk, menu, on_menu_cmd, m);
    TKC(tk, menu, "add", "command", "-label", label, "-command", cmd, "-accelerator", text);
    TKC(tk, menu, "index", "end");
    int64_t index = 0;
    if (!tkc_result_int(tk, &index)) util_die("tk: menu index end of %s is %s", menu, tkc_result(tk));
    MenuItem *item = util_xmalloc(sizeof *item);
    item->menu = menu;
    item->index = (int)index;
    SmapVal old;
    if (smap_get(&priv(app)->menu_items, name, &old)) free(old.p);
    smap_set(&priv(app)->menu_items, name, smap_val_p(item));
    if (*key_id) smap_set(&priv(app)->menu_keys, key_id, smap_val_i(1));
}

/* A checkbutton entry on var, recorded under name as mcmd records a command. */
static void mcheck(App *app, const char *menu, const char *name, const char *label, const char *var)
{
    Tkc *tk = app->tk;
    TKC(tk, menu, "add", "checkbutton", "-label", label, "-variable", var);
    TKC(tk, menu, "index", "end");
    int64_t index = 0;
    if (!tkc_result_int(tk, &index)) util_die("tk: menu index end of %s is %s", menu, tkc_result(tk));
    MenuItem *item = util_xmalloc(sizeof *item);
    item->menu = menu;
    item->index = (int)index;
    SmapVal old;
    if (smap_get(&priv(app)->menu_items, name, &old)) free(old.p);
    smap_set(&priv(app)->menu_items, name, smap_val_p(item));
}

bool app_menu_entry(const App *app, const char *name, const char **menu, int *index)
{
    SmapVal v;
    if (!smap_get(&priv(app)->menu_items, name, &v)) return false;
    const MenuItem *item = v.p;
    if (menu) *menu = item->menu;
    if (index) *index = item->index;
    return true;
}

bool app_menu_has_key(const App *app, const char *key_id)
{
    return smap_get(&priv(app)->menu_keys, key_id, NULL);
}

void app_menu_state(App *app, const char *name, bool enabled)
{
    const char *menu;
    int index;
    if (!app_menu_entry(app, name, &menu, &index)) return;
    char idx[16];
    snprintf(idx, sizeof idx, "%d", index);
    TKC(app->tk, menu, "entryconfigure", idx, "-state", enabled ? "normal" : "disabled");
}

static const char *sub_menu(App *app, const char *parent)
{
    return TKW(app->tk, "menu", parent, "menu", "-tearoff", "0");
}

static void on_quit(void *ctx)
{
    app_on_close(ctx);
}

/* key_workspace (key_actions.py:51-57) */
static void on_workspace_entry(void *ctx)
{
    Act *a = ctx;
    key_workspace(a->app, a->n);
}

static void on_help_entry(void *ctx)
{
    key_help(ctx);
}

/* the stage 6 commands (app.py:962-995, 1200-1204): TkcFn adapters of the sections' functions */
static void on_save(void *ctx)
{
    app_save_all(ctx);
}

static void on_reload(void *ctx)
{
    app_reload_character(ctx);
}

static void on_discard_draft(void *ctx)
{
    app_drafts_discard(ctx);
}

static void on_backups(void *ctx)
{
    app_open_backup_dialog(ctx);
}

static void on_git(void *ctx)
{
    app_open_git_dialog(ctx);
}

static void on_test_game(void *ctx)
{
    app_test_in_game(ctx);
}

static void on_push_edits(void *ctx)
{
    app_push_edits(ctx);
}

static void on_job_cancel(void *ctx)
{
    app_jobs_cancel(ctx);
}

/* One global setting, saved independently of the current character. */
static void on_button_timing(void *ctx)
{
    App *app = ctx;
    Tkc *tk = app->tk;
    const char *root = app->game_root ? app->game_root : app->repo_root;
    char *dir = util_path_join(root, "include");
    char *path = util_path_join(dir, "button_timing.h");
    char *text = util_read_text(path);
    const char prefix[] = "#define BUTTON_GAP_FRAMES ";
    size_t pos = sizeof prefix - 1;
    if (!text || strncmp(text, prefix, pos) || text[pos] < '0' || text[pos] > '3' ||
        strcmp(text + pos + 1, "\n")) {
        tkc_msg_error(tk, ".", "Button Timing", "Missing or invalid include/button_timing.h. No changes made.");
        goto done;
    }
    char msg[384];
    snprintf(msg, sizeof msg, "Maximum gap between presses for PP dash, KK super jump and both normal tags.\n"
             "Current setting: %c frames. Hold the first button until the second lands.\n\n"
             "0 requires the same frame. 3 allows about 50 ms at 60 fps.\n"
             "Choosing a value saves it for all characters. Rebuild EXE to apply.", text[pos]);
    int64_t value;
    TKC(tk, "tk_dialog", ".buttonTiming", "Button Timing", msg, "", "4",
        "0", "1", "2", "3 (default)", "Cancel");
    if (!tkc_result_int(tk, &value) || value < 0 || value > 3 || value == text[pos] - '0') goto done;
    if (!app_mutation_begin(app, "Button Timing")) goto done;
    char *current = util_read_text(path);
    char tmp[MAX_PATH];
    bool ok = current && !strcmp(current, text) && GetTempFileNameA(dir, "gap", 0, tmp);
    free(current);
    if (ok) {
        text[pos] = (char)('0' + value);
        ok = util_write_text_like(path, tmp, text) && app_mark_rebuild_needed(app) &&
             MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        if (!ok) DeleteFileA(tmp);
    }
    if (ok) {
        app_note_sources_saved(app);
        app_set_status(app, "Button timing saved for all characters. Rebuild EXE to apply.");
    }
    app_mutation_end(app);
    if (!ok) tkc_msg_error(tk, ".", "Button Timing", "Could not save button timing. Check for external edits or a read-only file.");
done:
    free(text);
    free(path);
    free(dir);
}

static void on_rebuild(void *ctx)
{
    app_on_rebuild_exe(ctx);
}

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

/* the stage 3 commands (app.py:962-1062) */

static void on_undo(void *ctx)
{
    app_undo(ctx);
}

static void on_redo(void *ctx)
{
    app_redo(ctx);
}

static void on_discard(void *ctx)
{
    app_cmd_discard(ctx);
}

static void on_find(void *ctx)
{
    key_find(ctx);
}

static void on_goto(void *ctx)
{
    key_goto(ctx);
}

static void on_attack_goto(void *ctx)
{
    app_cmd_attack_goto(ctx);
}

static void on_attack_scale(void *ctx)
{
    app_cmd_attack_scale(ctx);
}

static void on_attack_copy(void *ctx)
{
    app_cmd_attack_copy(ctx);
}

static void on_attack_paste(void *ctx)
{
    app_cmd_attack_paste(ctx);
}

static void on_attack_select_all(void *ctx)
{
    app_cmd_attack_select_all(ctx);
}

static void on_pane_next(void *ctx)
{
    app_cycle_pane(ctx, 1);
}

static void on_pane_prev(void *ctx)
{
    app_cycle_pane(ctx, -1);
}

static void on_tree_pick(void *ctx)
{
    app_cmd_tree_pick(ctx);
}

static void on_tree_fold(void *ctx)
{
    app_cmd_tree_fold(ctx);
}

static void on_tree_unfold(void *ctx)
{
    app_cmd_tree_unfold(ctx);
}

static void on_state_prev(void *ctx)
{
    app_cmd_state_prev(ctx);
}

static void on_state_next(void *ctx)
{
    app_cmd_state_next(ctx);
}

static void on_dup_frame(void *ctx)
{
    app_cmd_dup_frame(ctx);
}

static void on_del_frame(void *ctx)
{
    app_cmd_del_frame(ctx);
}

static void on_copy_boxes(void *ctx)
{
    app_cmd_copy_boxes(ctx);
}

static void on_paste_boxes(void *ctx)
{
    app_cmd_paste_boxes(ctx);
}

/* Edit > Extend Selection Left / Right: n is -1 or 1 */
static void on_strip_extend(void *ctx)
{
    Act *a = ctx;
    app_cmd_strip_extend(a->app, a->n);
}

static void on_insp_next(void *ctx)
{
    app_key_inspector_next(ctx);
}

static void on_insp_prev(void *ctx)
{
    app_key_inspector_prev(ctx);
}

static void on_play(void *ctx)
{
    app_cmd_play(ctx);
}

static void on_frame_back(void *ctx)
{
    app_cmd_frame_back(ctx);
}

static void on_frame_fwd(void *ctx)
{
    app_cmd_frame_fwd(ctx);
}

static void on_frame_first(void *ctx)
{
    app_cmd_frame_first(ctx);
}

static void on_frame_last(void *ctx)
{
    app_cmd_frame_last(ctx);
}

static void on_zoom_in(void *ctx)
{
    app_cmd_zoom_in(ctx);
}

static void on_zoom_out(void *ctx)
{
    app_cmd_zoom_out(ctx);
}

static void on_center(void *ctx)
{
    app_cmd_center(ctx);
}

static void on_box_next(void *ctx)
{
    app_cmd_box_next(ctx);
}

static void on_box_prev(void *ctx)
{
    app_cmd_box_prev(ctx);
}

static void on_box_add(void *ctx)
{
    app_cmd_box_add(ctx);
}

static void on_box_delete(void *ctx)
{
    app_cmd_box_delete(ctx);
}

typedef struct {
    const char *sym;
    const char *move;
    const char *resize;
    int x, y;
} BoxDirection;

static const BoxDirection BOX_DIRECTIONS[] = {
    {"Left", "Move left", "Narrow", -1, 0},
    {"Right", "Move right", "Widen", 1, 0},
    {"Up", "Move up", "Shorten", 0, -1},
    {"Down", "Move down", "Heighten", 0, 1},
};

static void on_box_move(void *ctx)
{
    Act *a = ctx;
    const BoxDirection *dir = &BOX_DIRECTIONS[a->n];
    app_cmd_nudge(a->app, dir->x, dir->y, 0, 0, "move");
}

static void on_box_resize(void *ctx)
{
    Act *a = ctx;
    const BoxDirection *dir = &BOX_DIRECTIONS[a->n];
    app_cmd_nudge(a->app, 0, 0, dir->x, dir->y, "resize");
}

static void on_layer(void *ctx)
{
    Act *a = ctx;
    app_cmd_layer(a->app, a->n);
}

/* _build_menus (app.py:947-1062) */
static void build_menus(App *app)
{
    Tkc *tk = app->tk;
    const char *mb = TKW(tk, "menu", ".", "menu", "-tearoff", "0"); /* tk.Menu(root): see app.h */
    app->menubar = mb;
    const char *m_file = sub_menu(app, mb);
    mcmd(app, m_file, "save", "Save (C + BIN + backup)", on_save, app, "save", NULL);
    mcmd(app, m_file, "reload", "Reload character", on_reload, app, "reload", NULL);
    mcmd(app, m_file, "discard_draft", "Discard Draft...", on_discard_draft, app, "", NULL); /* app_drafts.c */
    TKC(tk, m_file, "add", "separator");
    mcmd(app, m_file, "backups", "Backups / Restore...", on_backups, app, "", NULL);
    mcmd(app, m_file, "git", "Git Commit...", on_git, app, "", NULL);
    TKC(tk, m_file, "add", "separator");
    mcmd(app, m_file, "quit", "Quit", on_quit, app, "", NULL);
    TKC(tk, mb, "add", "cascade", "-label", "File", "-menu", m_file, "-underline", "0");

    const char *m_edit = sub_menu(app, mb);
    mcmd(app, m_edit, "undo", "Undo", on_undo, app, "undo", NULL);
    mcmd(app, m_edit, "redo", "Redo", on_redo, app, "redo", NULL);
    mcmd(app, m_edit, "redo_alt", "Redo (second key)", on_redo, app, "redo_alt", NULL);
    TKC(tk, m_edit, "add", "separator");
    mcmd(app, m_edit, "dup_frame", "Duplicate Frame", on_dup_frame, app, "dup_frame", NULL);
    mcmd(app, m_edit, "del_frame", "Delete Frame", on_del_frame, app, "del_frame", NULL);
    {
        char *seq = keymap_seq_for("strip_extend", "Left");
        mcmd(app, m_edit, "strip_extend_left", "Extend Selection Left", on_strip_extend, act_new(app, NULL, -1),
             "strip_extend", seq);
        free(seq);
        seq = keymap_seq_for("strip_extend", "Right");
        mcmd(app, m_edit, "strip_extend_right", "Extend Selection Right", on_strip_extend, act_new(app, NULL, 1),
             "strip_extend", seq);
        free(seq);
    }
    mcmd(app, m_edit, "copy_boxes", "Copy Boxes", on_copy_boxes, app, "copy_boxes", NULL);
    mcmd(app, m_edit, "paste_boxes", "Paste Boxes", on_paste_boxes, app, "paste_boxes", NULL);
    mcheck(app, m_edit, "group_edit", APP_GROUP_EDIT_LABEL, app->var_group_edit);
    TKC(tk, m_edit, "add", "separator");
    mcmd(app, m_edit, "find", "Find Move", on_find, app, "find", NULL);
    mcmd(app, m_edit, "goto", "Go to...", on_goto, app, "goto", NULL);
    mcmd(app, m_edit, "attack_goto", "Go to Move of Attack Row", on_attack_goto, app, "attack_goto", NULL);
    mcmd(app, m_edit, "attack_select_all", "Select All Attack Rows", on_attack_select_all, app, "attack_select_all",
         NULL);
    mcmd(app, m_edit, "attack_scale", "Scale Attack Column...", on_attack_scale, app, "", NULL);
    mcmd(app, m_edit, "attack_copy", "Copy Attack Row Values", on_attack_copy, app, "attack_copy", NULL);
    mcmd(app, m_edit, "attack_paste", "Paste Attack Row Values...", on_attack_paste, app, "attack_paste", NULL);
    TKC(tk, m_edit, "add", "separator");
    mcmd(app, m_edit, "discard", "Discard Action", on_discard, app, "", NULL);
    TKC(tk, mb, "add", "cascade", "-label", "Edit", "-menu", m_edit, "-underline", "0");

    const char *m_build = sub_menu(app, mb);
    mcmd(app, m_build, "test_game", "Test in Game", on_test_game, app, "test_game", NULL);
    mcmd(app, m_build, "test_game_alt", "Test in Game (second key)", on_test_game, app, "test_game_alt", NULL);
    mcmd(app, m_build, "push_edits", "Push Edits to Game", on_push_edits, app, "push_edits", NULL);
    mcmd(app, m_build, "rebuild", "Rebuild EXE", on_rebuild, app, "rebuild", NULL);
    TKC(tk, m_build, "add", "separator");
    mcmd(app, m_build, "measure", "Measure & Update Movelist", on_measure, app, "measure", NULL);
    mcmd(app, m_build, "measure_whole", "Measure Whole Character", on_measure_whole, app, "measure_whole", NULL);
    mcmd(app, m_build, "measure_chain", "Save, Rebuild & Measure", on_measure_chain, app, "", NULL);
    TKC(tk, m_build, "add", "checkbutton", "-label", "Update movelist (.ml) on Save", "-variable", app->var_update_ml);
    TKC(tk, m_build, "add", "checkbutton", "-label", "Write changes to the balance document", "-variable",
        app->var_balance_doc);
    mcmd(app, m_build, "button_timing", "Button Timing...", on_button_timing, app, "", NULL);
    TKC(tk, mb, "add", "cascade", "-label", "Build", "-menu", m_build, "-underline", "0");

    const char *m_view = sub_menu(app, mb);
    const char *m_ws = sub_menu(app, m_view);
    for (int n = 1; n <= APP_N_WORKSPACES; n++) {
        char name[8];
        snprintf(name, sizeof name, "ws_%d", n);
        mcmd(app, m_ws, name, APP_WORKSPACE_TITLES[n - 1], on_workspace_entry, act_new(app, NULL, n), name, NULL);
    }
    TKC(tk, m_view, "add", "cascade", "-label", "Workspace", "-menu", m_ws);
    const char *m_insp = sub_menu(app, m_view);
    mcmd(app, m_insp, "insp_next", "Next tab", on_insp_next, app, "insp_next", NULL);
    mcmd(app, m_insp, "insp_prev", "Previous tab", on_insp_prev, app, "insp_prev", NULL);
    TKC(tk, m_view, "add", "cascade", "-label", "Inspector", "-menu", m_insp);
    const char *m_pane = sub_menu(app, m_view);
    mcmd(app, m_pane, "pane_next", "Next pane", on_pane_next, app, "pane_next", NULL);
    mcmd(app, m_pane, "pane_prev", "Previous pane", on_pane_prev, app, "pane_prev", NULL);
    TKC(tk, m_view, "add", "cascade", "-label", "Focus pane", "-menu", m_pane);
    const char *m_tree = sub_menu(app, m_view);
    mcmd(app, m_tree, "tree_pick", "Select Move", on_tree_pick, app, "tree_pick", NULL);
    mcmd(app, m_tree, "tree_fold", "Fold Row", on_tree_fold, app, "tree_fold", NULL);
    mcmd(app, m_tree, "tree_unfold", "Unfold Row", on_tree_unfold, app, "tree_unfold", NULL);
    TKC(tk, m_view, "add", "cascade", "-label", "Move tree", "-menu", m_tree);
    const char *m_play = sub_menu(app, m_view);
    static const struct {
        const char *id, *label;
        TkcFn fn;
    } play[] = {
        {"play", "Play / Pause", on_play},
        {"frame_back", "Frame back", on_frame_back},
        {"frame_fwd", "Frame forward", on_frame_fwd},
        {"frame_first", "First frame", on_frame_first},
        {"frame_last", "Last frame", on_frame_last},
        {"state_prev", "Previous state", on_state_prev},
        {"state_next", "Next state", on_state_next},
    };
    for (size_t i = 0; i < sizeof play / sizeof play[0]; i++)
        mcmd(app, m_play, play[i].id, play[i].label, play[i].fn, app, play[i].id, NULL);
    TKC(tk, m_view, "add", "cascade", "-label", "Playback", "-menu", m_play);
    TKC(tk, m_view, "add", "separator");
    mcmd(app, m_view, "zoom_in", "Zoom In", on_zoom_in, app, "zoom_in", NULL);
    mcmd(app, m_view, "zoom_out", "Zoom Out", on_zoom_out, app, "zoom_out", NULL);
    mcmd(app, m_view, "center", "Center View", on_center, app, "center", NULL);
    const char *m_theme = sub_menu(app, m_view);
    static const char *const modes[][2] = {{"follow", "Follow Windows"}, {"light", "Light"}, {"dark", "Dark"}};
    for (size_t i = 0; i < 3; i++) {
        const char *cmd = tkc_command(tk, m_theme, on_theme_entry, act_new(app, modes[i][0], 0));
        TKC(tk, m_theme, "add", "radiobutton", "-label", modes[i][1], "-value", modes[i][0], "-variable",
            app->var_theme, "-command", cmd);
    }
    TKC(tk, m_view, "add", "cascade", "-label", "Theme", "-menu", m_theme);
    TKC(tk, mb, "add", "cascade", "-label", "View", "-menu", m_view, "-underline", "0");

    const char *m_box = sub_menu(app, mb);
    mcmd(app, m_box, "box_next", "Next Box", on_box_next, app, "box_next", NULL);
    mcmd(app, m_box, "box_prev", "Previous Box", on_box_prev, app, "box_prev", NULL);
    mcmd(app, m_box, "box_add", "Add Box", on_box_add, app, "box_add", NULL);
    mcmd(app, m_box, "box_delete", "Remove Box", on_box_delete, app, "box_delete", NULL);
    TKC(tk, m_box, "add", "separator");
    const char *m_mv = sub_menu(app, m_box);
    const char *m_rs = sub_menu(app, m_box);
    for (int i = 0; i < (int)(sizeof BOX_DIRECTIONS / sizeof BOX_DIRECTIONS[0]); i++) {
        const BoxDirection *dir = &BOX_DIRECTIONS[i];
        char name[32];
        Act *act = act_new(app, NULL, i);
        snprintf(name, sizeof name, "box_move_%s", dir->sym);
        char *seq = keymap_seq_for("box_move", dir->sym);
        mcmd(app, m_mv, name, dir->move, on_box_move, act, "box_move", seq);
        free(seq);
        snprintf(name, sizeof name, "box_resize_%s", dir->sym);
        seq = keymap_seq_for("box_resize", dir->sym);
        mcmd(app, m_rs, name, dir->resize, on_box_resize, act, "box_resize", seq);
        free(seq);
    }
    TKC(tk, m_box, "add", "cascade", "-label", "Move Box", "-menu", m_mv);
    TKC(tk, m_box, "add", "cascade", "-label", "Resize Box", "-menu", m_rs);
    const char *m_lay = sub_menu(app, m_box);
    for (int n = 1; n <= 8; n++) {
        char name[16], accel[8];
        snprintf(name, sizeof name, "layer_%d", n);
        snprintf(accel, sizeof accel, "%d", n);
        mcmd(app, m_lay, name, APP_BOX_SLOT_ORDER[n - 1], on_layer, act_new(app, NULL, n), "layer_toggle", accel);
    }
    TKC(tk, m_box, "add", "cascade", "-label", "Toggle Layer", "-menu", m_lay);
    TKC(tk, mb, "add", "cascade", "-label", "Box", "-menu", m_box, "-underline", "0");

    const char *m_help = sub_menu(app, mb);
    mcmd(app, m_help, "help", "Keyboard Shortcuts", on_help_entry, app, "help", NULL);
    TKC(tk, mb, "add", "cascade", "-label", "Help", "-menu", m_help, "-underline", "0");
    TKC(tk, ".", "configure", "-menu", mb);
}

/* ---- toolbar, status bar, workspaces ---- */

/* the character, palette and form boxes (_on_char_selected, _on_palette_selected, _on_form_selected) */
static bool on_char_selected(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_on_char_selected(ctx);
    return false;
}

/* Type-ahead in the character box: a key that types a character extends the prefix when it comes within
 * CHAR_AHEAD_MS of the one before, else starts a new prefix, and the box shows the first character (in the box's
 * order) whose name starts with the prefix, ASCII case ignored; a prefix no name starts with starts again from the key
 * alone. Nothing loads until Enter, which picks the shown character as the list does (<<ComboboxSelected>>); Escape
 * or the box losing the focus puts back the loaded character. */
#define CHAR_AHEAD_MS 1000

static void char_ahead_revert(App *app)
{
    AppPriv *p = priv(app);
    p->ahead[0] = '\0';
    if (!p->ahead_shown) return;
    p->ahead_shown = false;
    char *label = app_char_label(app->char_id);
    tkc_var_set(app->tk, app->var_char, label);
    free(label);
}

static int char_ahead_find(const char *prefix)
{
    size_t n = strlen(prefix);
    for (size_t i = 0; i < CONSTANTS_N_CHARACTERS; i++) {
        const char *name = constants_characters[i].name;
        size_t k = 0;
        while (k < n && name[k] && tolower((unsigned char)name[k]) == tolower((unsigned char)prefix[k])) k++;
        if (k == n) return constants_characters[i].id;
    }
    return -1;
}

static bool on_char_key(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    AppPriv *p = priv(app);
    const char *ks = ev->keysym ? ev->keysym : "";
    if (!strcmp(ks, "Return") || !strcmp(ks, "KP_Enter")) {
        if (!p->ahead_shown) return false;
        p->ahead_shown = false;
        p->ahead[0] = '\0';
        TKC(app->tk, "event", "generate", app->cb_char, "<<ComboboxSelected>>");
        return true;
    }
    if (!strcmp(ks, "Escape")) {
        bool shown = p->ahead_shown;
        char_ahead_revert(app);
        return shown;
    }
    if (ev->state & 0x20004u) return false; /* Control, Alt (Windows Tk's ALT_MASK; its Mod1 is Num Lock) */
    char c = 0;
    const char *text = ev->text ? ev->text : "";
    if (text[0] && !text[1]) c = text[0];
    else if (ks[0] && !ks[1]) c = ks[0];
    else if (!strcmp(ks, "space")) c = ' ';
    if (c < ' ' || c > '~') return false;
    ULONGLONG now = GetTickCount64();
    size_t len = now - p->ahead_ms <= CHAR_AHEAD_MS ? strlen(p->ahead) : 0;
    p->ahead_ms = now;
    if (c == ' ' && !len) return false;
    if (len + 1 < sizeof p->ahead) {
        p->ahead[len] = c;
        p->ahead[len + 1] = '\0';
    }
    int id = char_ahead_find(p->ahead);
    if (id < 0 && len) {
        p->ahead[0] = c;
        p->ahead[1] = '\0';
        id = char_ahead_find(p->ahead);
    }
    if (id >= 0) {
        char *label = app_char_label(id);
        tkc_var_set(app->tk, app->var_char, label);
        free(label);
        p->ahead_shown = id != app->char_id;
    }
    return true;
}

static bool on_char_focus_out(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    char_ahead_revert(ctx);
    return false;
}

static bool on_palette_selected(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_on_palette_selected(ctx);
    return false;
}

static bool on_form_selected(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_on_form_selected(ctx);
    return false;
}

/* ttk.Button(parent, text=label, command=fn, **options) */
static const char *button(App *app, const char *parent, const char *label, const char *state, TkcFn fn, void *ctx)
{
    Tkc *tk = app->tk;
    const char *path = tkc_path(tk, parent, "button");
    const char *cmd = tkc_command(tk, path, fn, ctx);
    if (state) TKC(tk, "ttk::button", path, "-text", label, "-command", cmd, "-state", state);
    else TKC(tk, "ttk::button", path, "-text", label, "-command", cmd);
    return path;
}

/* _build_toolbar (app.py:1162-1204) */
static void build_toolbar(App *app)
{
    Tkc *tk = app->tk;
    const char *top = TKW(tk, "ttk::frame", ".", "frame", "-padding", "6 4");
    TKC(tk, "pack", top, "-fill", "x");

    TKC(tk, "pack", TKW(tk, "ttk::label", top, "label", "-text", "Character:"), "-side", "left");
    const char *vals[CONSTANTS_N_CHARACTERS];
    char *owned[CONSTANTS_N_CHARACTERS];
    for (size_t i = 0; i < CONSTANTS_N_CHARACTERS; i++) owned[i] = app_char_label(constants_characters[i].id);
    for (size_t i = 0; i < CONSTANTS_N_CHARACTERS; i++) vals[i] = owned[i];
    char *char_vals = tkc_list(vals, CONSTANTS_N_CHARACTERS);
    app->cb_char = TKW(tk, "ttk::combobox", top, "combobox", "-textvariable", app->var_char, "-values", char_vals,
                       "-state", "readonly", "-width", "20");
    free(char_vals);
    for (size_t i = 0; i < CONSTANTS_N_CHARACTERS; i++) free(owned[i]);
    TKC(tk, "pack", app->cb_char, "-side", "left", "-padx", "2 8");
    tkc_bind(tk, app->cb_char, "<<ComboboxSelected>>", false, on_char_selected, app);
    tkc_bind(tk, app->cb_char, "<KeyPress>", false, on_char_key, app);
    tkc_bind(tk, app->cb_char, "<FocusOut>", false, on_char_focus_out, app);
    tooltip_attach(app->tips, app->cb_char, tooltip_field("char"));

    TKC(tk, "pack", TKW(tk, "ttk::label", top, "label", "-text", "Palette:"), "-side", "left");
    static const char *const colors[6] = {"Color 1", "Color 2", "Color 3", "Color 4", "Color 5", "Color 6"};
    char *pal_vals = tkc_list(colors, 6);
    app->cb_pal = TKW(tk, "ttk::combobox", top, "combobox", "-textvariable", app->var_palette, "-values", pal_vals,
                      "-state", "readonly", "-width", "9");
    free(pal_vals);
    TKC(tk, app->cb_pal, "current", "0");
    TKC(tk, "pack", app->cb_pal, "-side", "left", "-padx", "2 8");
    tkc_bind(tk, app->cb_pal, "<<ComboboxSelected>>", false, on_palette_selected, app);
    tooltip_attach(app->tips, app->cb_pal, tooltip_field("palette"));

    app->frm_form = tkc_widget(tk, "ttk::frame", top, "frame", (const char *)NULL);
    TKC(tk, "pack", TKW(tk, "ttk::label", app->frm_form, "label", "-text", "Form:"), "-side", "left");
    app->cb_form = TKW(tk, "ttk::combobox", app->frm_form, "combobox", "-textvariable", app->var_form, "-values", "",
                       "-state", "readonly", "-width", "12");
    TKC(tk, "pack", app->cb_form, "-side", "left", "-padx", "2 8");
    tkc_bind(tk, app->cb_form, "<<ComboboxSelected>>", false, on_form_selected, app);
    tooltip_attach(app->tips, app->cb_form, tooltip_field("form"));

    app->btn_undo = button(app, top, "Undo", "disabled", on_undo, app);
    TKC(tk, "pack", app->btn_undo, "-side", "left", "-padx", "8 2");
    tooltip_attach(app->tips, app->btn_undo, tooltip_field("undo"));
    app->btn_redo = button(app, top, "Redo", "disabled", on_redo, app);
    TKC(tk, "pack", app->btn_redo, "-side", "left", "-padx", "2");
    tooltip_attach(app->tips, app->btn_redo, tooltip_field("redo"));
    app->btn_save = button(app, top, "Save", NULL, on_save, app);
    TKC(tk, "pack", app->btn_save, "-side", "left", "-padx", "8 2");
    app->btn_test_game = button(app, top, "Test in Game", NULL, on_test_game, app);
    TKC(tk, "pack", app->btn_test_game, "-side", "left", "-padx", "2");
    tooltip_attach(app->tips, app->btn_test_game, tooltip_field("test_in_game"));
    app->btn_push_edits = button(app, top, "Push Edits to Game", NULL, on_push_edits, app);
    TKC(tk, "pack", app->btn_push_edits, "-side", "left", "-padx", "2");
    tooltip_attach(app->tips, app->btn_push_edits, tooltip_field("push_edits_to_game"));
}

/* _mod_version: the text of <repo>/VERSION stripped, "" when it cannot be read; malloc'ed */
static char *mod_version(const App *app)
{
    char *path = util_path_join(app->repo_root, "VERSION");
    char *text = util_read_text(path);
    free(path);
    if (!text) return util_xstrdup("");
    char *v = util_py_strip(text);
    free(text);
    return v;
}

static const char *new_var(Tkc *tk, const char *name, const char *value)
{
    const char *var = tkc_var(tk, name);
    tkc_var_set(tk, var, value);
    return var;
}

/* _build_statusbar (app.py:1206-1221) */
static void build_statusbar(App *app)
{
    Tkc *tk = app->tk;
    const char *bar = TKW(tk, "ttk::frame", ".", "frame", "-padding", "6 2");
    TKC(tk, "pack", bar, "-fill", "x", "-side", "bottom");
    app->var_sb_char = new_var(tk, "sb_char", "");
    app->var_sb_dirty = new_var(tk, "sb_dirty", "No unsaved changes");
    char *version = mod_version(app);
    app->var_sb_version = new_var(tk, "sb_version", version);
    free(version);
    const char *vars[3] = {app->var_sb_char, app->var_sb_dirty, app->var_sb_version};
    static const char *const sb_tips[3] = {"sb_char", "sb_dirty", "sb_version"};
    for (int i = 0; i < 3; i++) {
        const char *lbl = TKW(tk, "ttk::label", bar, "label", "-textvariable", vars[i], "-style", "Status.TLabel");
        TKC(tk, "pack", lbl, "-side", "left", "-padx", "0 4");
        tooltip_attach(app->tips, lbl, tooltip_field(sb_tips[i]));
    }
    app->status_lbl = TKW(tk, "ttk::label", bar, "label", "-textvariable", app->var_status, "-style", "Status.TLabel",
                          "-anchor", "w");
    TKC(tk, "pack", app->status_lbl, "-side", "left", "-fill", "x", "-expand", "1");
    tooltip_attach(app->tips, app->status_lbl, tooltip_field("status"));
    app->progress_bar = TKW(tk, "ttk::progressbar", bar, "progressbar", "-mode", "indeterminate", "-length", "120");
    tooltip_attach(app->tips, app->progress_bar,
                   "A long command (Rebuild EXE, Measure & Update Movelist, Test in Game's temporary build) is running "
                   "in the background; the editor stays usable.");
    /* packed beside the bar while a job runs (app_jobs.c, progress) */
    app->btn_job_cancel = button(app, bar, "Cancel", NULL, on_job_cancel, app);
    tooltip_attach(app->tips, app->btn_job_cancel, tooltip_field("btn_job_cancel"));
    app_build_cannot_button(app, bar); /* app_cannot.c: packed only while a command offers its way */
}

/* _build_ui (app.py:1127-1160) */
static void build_ui(App *app)
{
    Tkc *tk = app->tk;
    build_menus(app);
    build_toolbar(app);
    build_statusbar(app); /* packed at the bottom before the workspaces, so it keeps its room */
    app_build_output_pane(app); /* above the status bar, below the workspaces */

    app->workspaces = tkc_widget(tk, "ttk::notebook", ".", "notebook", (const char *)NULL);
    TKC(tk, "pack", app->workspaces, "-fill", "both", "-expand", "1", "-padx", "6", "-pady", "2 2");
    app->ws_move = tkc_widget(tk, "ttk::frame", app->workspaces, "frame", (const char *)NULL);
    app->ws_char = TKW(tk, "ttk::frame", app->workspaces, "frame", "-padding", "10");
    app->ws_assist = tkc_widget(tk, "ttk::frame", app->workspaces, "frame", (const char *)NULL);
    app->ws_movelist = TKW(tk, "ttk::frame", app->workspaces, "frame", "-padding", "6");
    app->ws_gauge = TKW(tk, "ttk::frame", app->workspaces, "frame", "-padding", "10");
    app->ws_sprites = TKW(tk, "ttk::frame", app->workspaces, "frame", "-padding", "6");
    const char *pages[APP_N_WORKSPACES] = {app->ws_move,     app->ws_char,  app->ws_assist,
                                           app->ws_movelist, app->ws_gauge, app->ws_sprites};
    for (int i = 0; i < APP_N_WORKSPACES; i++) {
        TKC(tk, app->workspaces, "add", pages[i], "-text", APP_WORKSPACE_TITLES[i]);
        app->workspace_pages[i] = pages[i];
    }
    app_build_move_workspace(app, app->ws_move);
    app_build_character_workspace(app, app->ws_char);
    app_build_assist_workspace(app, app->ws_assist);
    app_build_movelist_workspace(app, app->ws_movelist);
    app_build_gauge_workspace(app, app->ws_gauge);
    app_build_sprites_workspace(app, app->ws_sprites);
    app_cannot_wire(app);
    tooltips_apply(app->tips, ".");
    key_add_hints(app);
}

static void on_close_cmd(void *ctx)
{
    app_on_close(ctx);
}

/* <Map> of the root (a child's <Map> reaches the root's binding too, with %W the child): from now on the snapshot
 * reads the window from Tk; a remembered zoomed waits for a map in the normal state. */
static bool on_root_map(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    AppPriv *p = priv(app);
    if (strcmp(ev->widget, ".")) return false;
    p->mapped = true;
    if (p->zoom_pending && TKC_TRY(app->tk, "wm", "state", ".") && !strcmp(tkc_result(app->tk), "normal")) {
        p->zoom_pending = false;
        TKC_TRY(app->tk, "wm", "state", ".", "zoomed");
    }
    return false;
}

/* The icon of every Tk window: the program's own (move_editor.rc). The tests and the bench carry none and keep Tk's. */
static void app_set_window_icon(Tkc *tk)
{
    if (!FindResourceW(NULL, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(14) /* RT_GROUP_ICON */)) return;
    wchar_t wpath[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(NULL, wpath, (DWORD)(sizeof wpath / sizeof wpath[0]));
    if (!n || n >= sizeof wpath / sizeof wpath[0]) return;
    char path[MAX_PATH * 12];
    if (!WideCharToMultiByte(CP_UTF8, 0, wpath, -1, path, (int)sizeof path, NULL, NULL)) return;
    TKC_TRY(tk, "wm", "iconbitmap", ".", "-default", path);
}

static App *app_new_impl(Tkc *tk, const char *repo_root, bool exclusive, int char_id, int fallback_id)
{
    AppPriv *p = util_xcalloc(1, sizeof *p);
    smap_init(&p->menu_items);
    smap_init(&p->menu_keys);
    App *app = &p->pub;
    app->tk = tk;
    app->repo_root = util_xstrdup(repo_root);
    if (exclusive && !app_repository_lock(app)) {
        app_attach_console(stderr);
        fprintf(stderr, "move_editor: repository already in use or lock unavailable.\n");
        free(app->repo_root);
        free(p);
        return NULL;
    }

    /* Recovery must precede app_vars_init, which parses the live source tables. */
    if (exclusive && (!app_save_recover(app) || !app_test_recover(app))) {
        app_repository_unlock(app);
        free(app->repo_root);
        free(p);
        return NULL;
    }

    TKC(tk, "wm", "title", ".", APP_TITLE_TEXT);
    app_set_window_icon(tk);
    TKC(tk, "wm", "geometry", ".", "1580x940");
    TKC(tk, "wm", "minsize", ".", "1200", "740");

    app->theme = theme_new(tk, "follow", app_theme_uses_dark);
    app->state_path = NULL;
    app->state_kept = pyjson_new_object();
    app->tips = tips_new(tk);
    key_actions_init(app);

    app_vars_init(app); /* the rest of __init__ and _init_vars */

    span_begin("editor.build_ui");
    build_ui(app);
    span_end();
    app_bind_shortcuts(app);
    theme_listen(app->theme, on_theme, app);
    on_theme(app, app->theme);
    tkc_bind(tk, ".", "<FocusIn>", true, on_root_focus_in, app);
    tkc_bind(tk, ".", "<Map>", true, on_root_map, app);
    set_char(app, char_id); /* see the top of this file */
    calc_root_set(app->repo_root);
    /* The start-up loads one character. One that cannot be read leaves fallback_id (the remembered character when --char
     * failed) or else 00 shown, as when 00 was loaded first and the others after it, with the message of the first
     * failed load as the status. */
    if (!app_load_char(app, char_id, false)) {
        char *why = util_xstrdup(tkc_var_get(tk, app->var_status));
        const int next[2] = {fallback_id, 0};
        for (int i = 0; i < 2; i++) {
            if (next[i] == char_id || (i == 1 && next[1] == next[0])) continue; /* already tried */
            set_char(app, next[i]);
            if (app_load_char(app, next[i], false)) break;
        }
        app_set_status(app, why);
        free(why);
    }
    TKC(tk, "wm", "protocol", ".", "WM_DELETE_WINDOW", tkc_command(tk, ".", on_close_cmd, app));
    return app;
}

App *app_new_with_fallback(Tkc *tk, const char *repo_root, int char_id, int fallback_id)
{
    return app_new_impl(tk, repo_root, false, char_id, fallback_id);
}

App *app_new_with_char(Tkc *tk, const char *repo_root, int char_id)
{
    return app_new_with_fallback(tk, repo_root, char_id, 0);
}

App *app_new(Tkc *tk, const char *repo_root)
{
    return app_new_with_char(tk, repo_root, 0);
}

int app_initial_char(const PyJson *state, bool char_given, int char_id)
{
    if (char_given) return char_id;
    const PyJson *cid = state ? pyjson_obj_get(state, "char") : NULL;
    if (cid && pyjson_type(cid) == PYJSON_INT && pyjson_get_int(cid) >= 0 && pyjson_get_int(cid) < GEN_ALL_CHARS)
        return (int)pyjson_get_int(cid);
    return 0;
}

void app_free(App *app)
{
    if (!app) return;
    AppPriv *p = priv(app);
    tkc_after_cancel(app->tk, &p->sb_idle);
    /* the sections' free hooks, the last stage first, then the state of app_vars */
    app_tables_batch_free(app);
    app_sprites_free(app);
    app_dialogs_free(app);
    app_cannot_free(app);
    app_output_free(app);
    app_changes_free(app);
    app_test_game_free(app);
    app_jobs_free(app);
    app_drafts_free(app);
    app_save_free(app);
    app_gauge_free(app);
    app_movelist_free(app);
    app_assists_free(app);
    app_char_panel_free(app);
    app_cancel_free(app);
    app_hit_data_free(app);
    app_inspector_free(app);
    app_projectiles_free(app);
    app_shots_free(app);
    app_dock_free(app);
    app_sound_free(app);
    app_group_edit_free(app);
    app_boxes_free(app);
    app_canvas_free(app);
    app_keys_free(app);
    app_tree_free(app);
    app_undo_free(app);
    app_nav_free(app);
    app_vars_free(app);
    size_t it = 0;
    const char *key;
    SmapVal v;
    while (smap_next(&p->menu_items, &it, &key, &v)) free(v.p);
    smap_free(&p->menu_items);
    smap_free(&p->menu_keys);
    for (size_t i = 0; i < p->acts.n; i++) {
        free(p->acts.v[i]->text);
        free(p->acts.v[i]);
    }
    VEC_FREE(&p->acts);
    for (size_t i = 0; i < p->menu_cmds.n; i++) free(p->menu_cmds.v[i]);
    VEC_FREE(&p->menu_cmds);
    mtv_matches_free(&app->goto_rows);
    tips_free(app->tips);
    pyjson_free(p->window_restored);
    theme_free(app->theme);
    pyjson_free(app->state_kept);
    app_repository_unlock(app);
    free(app->repo_root);
    free(app->state_path);
    free(p);
}

/* ---- remembered state ---- */

static bool parse_int(const char **s, bool allow_minus, int *out)
{
    const char *p = *s;
    bool neg = false;
    if (allow_minus && *p == '-') {
        neg = true;
        p++;
    }
    if (*p < '0' || *p > '9') return false;
    long long v = 0; /* up to 2147483648, the magnitude of INT_MIN */
    bool fits = true;
    for (; *p >= '0' && *p <= '9'; p++) {
        int d = *p - '0';
        if (!fits || v > 214748364LL || (v == 214748364LL && d > 8)) fits = false;
        else v = v * 10 + d;
    }
    if (!fits || (!neg && v > INT_MAX)) return false;
    *out = (int)(neg ? -v : v);
    *s = p;
    return true;
}

bool app_parse_geometry(const char *geometry, int *w, int *h, int *x, int *y)
{
    const char *p = geometry;
    int v[4];
    if (!parse_int(&p, false, &v[0]) || *p++ != 'x') return false;
    if (!parse_int(&p, false, &v[1]) || *p++ != '+') return false;
    if (!parse_int(&p, true, &v[2]) || *p++ != '+') return false;
    if (!parse_int(&p, true, &v[3])) return false;
    *w = v[0];
    *h = v[1];
    *x = v[2];
    *y = v[3];
    return true;
}

static bool snapshot_tab(Tkc *tk, PyJson *state, const char *key, const char *notebook)
{
    if (!TKC_TRY(tk, notebook, "select")) return false;
    char *selection = util_xstrdup(tkc_result(tk));
    bool ok = TKC_TRY(tk, notebook, "tab", selection, "-text");
    free(selection);
    if (ok) pyjson_obj_set(state, key, pyjson_new_cstr(tkc_result(tk)));
    return ok;
}

static int compare_names(const void *lhs, const void *rhs)
{
    return strcmp(*(const char *const *)lhs, *(const char *const *)rhs);
}

PyJson *app_state_snapshot(App *app)
{
    Tkc *tk = app->tk;
    PyJson *st = pyjson_new_object();
    pyjson_obj_set(st, "char", pyjson_new_int(app->char_id));
    pyjson_obj_set(st, "theme", pyjson_new_cstr(theme_mode(app->theme)));
    const char *search = app->move_tree ? tkc_var_get(tk, move_tree_view_var_search(app->move_tree)) : "";
    pyjson_obj_set(st, "tree_search", pyjson_new_cstr(search));
    int w, h, x, y;
    const AppPriv *p = priv(app);
    if (!p->mapped || p->zoom_pending) { /* never shown as it was remembered: the remembered window, unchanged */
        if (p->window_restored) pyjson_obj_set(st, "window", pyjson_copy(p->window_restored));
    } else if (TKC_TRY(tk, "wm", "geometry", ".") && app_parse_geometry(tkc_result(tk), &w, &h, &x, &y)) {
        PyJson *win = pyjson_new_object();
        pyjson_obj_set(win, "w", pyjson_new_int(w));
        pyjson_obj_set(win, "h", pyjson_new_int(h));
        pyjson_obj_set(win, "x", pyjson_new_int(x));
        pyjson_obj_set(win, "y", pyjson_new_int(y));
        if (TKC_TRY(tk, "wm", "state", ".") && !strcmp(tkc_result(tk), "zoomed"))
            pyjson_obj_set(win, "zoomed", pyjson_new_bool(true));
        pyjson_obj_set(st, "window", win);
    }
    if (snapshot_tab(tk, st, "workspace", app->workspaces)) {
        const char *title = pyjson_get_str(pyjson_obj_get(st, "workspace"));
        pyjson_obj_set(st, "workspace", pyjson_new_cstr(workspace_state_name(title)));
        snapshot_tab(tk, st, "inspector", app->insp);
    }
    size_t n = smap_len(&app->folded_groups);
    if (n) {
        const char **names = util_xmalloc(n * sizeof *names);
        size_t cursor = 0, i = 0;
        const char *name;
        while (smap_next(&app->folded_groups, &cursor, &name, NULL)) names[i++] = name;
        qsort(names, n, sizeof *names, compare_names);
        PyJson *folded = pyjson_new_array();
        for (i = 0; i < n; i++) pyjson_arr_append(folded, pyjson_new_cstr(names[i]));
        free(names);
        pyjson_obj_set(st, "folded", folded);
    }
    pyjson_obj_set(st, "group_edit", pyjson_new_bool(app_group_edit_on(app)));
    PyJson *sashes = pyjson_new_object();
    app_read_sashes(app, sashes);
    if (pyjson_obj_len(sashes)) pyjson_obj_set(st, "sashes", sashes);
    else pyjson_free(sashes);
    if (app->var_balance_doc) /* the balance document switch (app_balance_doc.c) */
        pyjson_obj_set(st, "balance_doc", pyjson_new_bool(tkc_var_get_bool(tk, app->var_balance_doc)));
    return st;
}

static jmp_buf *save_jump; /* the recovery point of the innermost app_save_state */
static void save_die(const char *msg)
{
    (void)msg;
    longjmp(*save_jump, 1);
}

bool app_save_state(App *app)
{
    if (!app->state_path) return false;
    /* app.py: "except Exception: return False", remembering must never stop the editor closing */
    void (*old_hook)(const char *) = util_die_hook;
    jmp_buf *old_jump = save_jump;
    jmp_buf here;
    volatile bool ok = false;
    save_jump = &here;
    util_die_hook = save_die;
    if (!setjmp(here)) {
        PyJson *st = app_state_snapshot(app);
        ok = session_save_state(app->state_path, st);
        pyjson_free(st);
    }
    util_die_hook = old_hook;
    save_jump = old_jump;
    return ok;
}

/* restore_state's window: the fitted geometry, then zoomed. A root that is withdrawn or iconic (the tests, a hidden
 * or minimised start) is not zoomed, since "wm state . zoomed" would show it: the zoom waits for on_root_map. */
static void restore_window(App *app, const PyJson *win)
{
    Tkc *tk = app->tk;
    AppPriv *p = priv(app);
    pyjson_free(p->window_restored);
    p->window_restored = pyjson_copy(win);
    p->zoom_pending = false;
    int64_t sw, sh;
    if (!TKC_TRY(tk, "winfo", "screenwidth", ".") || !tkc_result_int(tk, &sw)) return;
    if (!TKC_TRY(tk, "winfo", "screenheight", ".") || !tkc_result_int(tk, &sh)) return;
    char *geometry = session_fit_geometry(win, (int)sw, (int)sh);
    bool ok = TKC_TRY(tk, "wm", "geometry", ".", geometry);
    free(geometry);
    if (!ok) return;
    const PyJson *z = pyjson_obj_get(win, "zoomed");
    if (!(z && pyjson_type(z) == PYJSON_BOOL && pyjson_get_bool(z))) return;
    if (TKC_TRY(tk, "wm", "state", ".") && !strcmp(tkc_result(tk), "normal")) TKC_TRY(tk, "wm", "state", ".", "zoomed");
    else p->zoom_pending = true;
}

static void restore_tab(Tkc *tk, const char *notebook, const char *title)
{
    if (!title) return;
    TKC(tk, notebook, "tabs");
    StrList tabs = tkc_result_list(tk);
    for (size_t i = 0; i < tabs.n; i++) {
        TKC(tk, notebook, "tab", tabs.v[i], "-text");
        if (strcmp(tkc_result(tk), title)) continue;
        TKC(tk, notebook, "select", tabs.v[i]);
        break;
    }
    strlist_free(&tabs);
}

PyJson *app_restore_state(App *app, const PyJson *state)
{
    Tkc *tk = app->tk;
    PyJson *st = state ? session_clean_state(state) : session_load_state(app->state_path);
    if (!pyjson_obj_len(st)) return st;
    const PyJson *win = pyjson_obj_get(st, "window");
    if (win && pyjson_type(win) == PYJSON_OBJECT) restore_window(app, win);
    const PyJson *theme = pyjson_obj_get(st, "theme");
    if (theme && pyjson_type(theme) == PYJSON_STRING && pyjson_get_strlen(theme) &&
        strcmp(pyjson_get_str(theme), theme_mode(app->theme)))
        app_set_theme(app, pyjson_get_str(theme));
    const PyJson *search = pyjson_obj_get(st, "tree_search");
    if (search && pyjson_type(search) == PYJSON_STRING && app->move_tree)
        move_tree_view_set_search(app->move_tree, pyjson_get_str(search));
    const PyJson *folded = pyjson_obj_get(st, "folded");
    if (folded && pyjson_type(folded) == PYJSON_ARRAY) {
        StrList names = {0};
        for (size_t i = 0; i < pyjson_arr_len(folded); i++)
            strlist_push(&names, pyjson_get_str(pyjson_arr_get(folded, i)));
        app_set_folded_groups(app, &names);
        strlist_free(&names);
    }
    const PyJson *group = pyjson_obj_get(st, "group_edit");
    if (group && pyjson_type(group) == PYJSON_BOOL)
        tkc_var_set(tk, app->var_group_edit, pyjson_get_bool(group) ? "1" : "0");
    const PyJson *ws = pyjson_obj_get(st, "workspace");
    if (ws && pyjson_type(ws) == PYJSON_STRING) restore_tab(tk, app->workspaces, workspace_title(pyjson_get_str(ws)));
    const PyJson *insp = pyjson_obj_get(st, "inspector");
    if (insp && pyjson_type(insp) == PYJSON_STRING)
        restore_tab(tk, app->insp, session_inspector_tab_name(pyjson_get_str(insp)));
    const PyJson *sashes = pyjson_obj_get(st, "sashes");
    if (sashes && pyjson_type(sashes) == PYJSON_OBJECT) {
        smap_free(&app->saved_sashes);
        smap_init(&app->saved_sashes);
        for (size_t i = 0; i < pyjson_obj_len(sashes); i++) {
            const PyJson *v = pyjson_obj_val(sashes, i);
            if (pyjson_type(v) == PYJSON_INT)
                smap_set(&app->saved_sashes, pyjson_obj_key(sashes, i), smap_val_i(pyjson_get_int(v)));
        }
        app_apply_saved_sashes(app);
    }
    const PyJson *balance = pyjson_obj_get(st, "balance_doc");
    if (balance && pyjson_type(balance) == PYJSON_BOOL && app->var_balance_doc)
        tkc_var_set(tk, app->var_balance_doc, pyjson_get_bool(balance) ? "1" : "0");
    return st;
}

/* ---- the program ---- */

static bool is_dir(const char *path)
{
    DWORD a = GetFileAttributesA(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static bool is_repo(const char *dir)
{
    char *data = util_path_join(dir, "data");
    char *inc = util_path_join(dir, "include");
    char *fighter = util_path_join(inc, "fighter.h");
    bool ok = is_dir(data) && util_file_exists(fighter);
    free(data);
    free(inc);
    free(fighter);
    return ok;
}

/* GetFullPathNameA of path, malloc'ed; NULL when Windows refuses it */
static char *full_path(const char *path)
{
    DWORD n = GetFullPathNameA(path, 0, NULL, NULL);
    if (!n) return NULL;
    char *out = util_xmalloc(n);
    if (!GetFullPathNameA(path, n, out, NULL)) {
        free(out);
        return NULL;
    }
    return out;
}

char *app_find_repo_root(const char *start)
{
    if (start) return *start && is_repo(start) ? util_xstrdup(start) : NULL;
    char *cands[3] = {NULL, NULL, NULL};
    char exe[MAX_PATH * 2];
    DWORD n = GetModuleFileNameA(NULL, exe, sizeof exe);
    if (n && n < sizeof exe) {
        char *up = util_path_join(exe, "../../../..");
        cands[0] = full_path(up); /* the folder three above the program's folder */
        free(up);
    }
    cands[1] = full_path(".");
    if (cands[1]) cands[2] = util_path_join(cands[1], "mvc2-naomi-dc");
    char *found = NULL;
    for (int i = 0; i < 3; i++) {
        if (!found && cands[i] && is_repo(cands[i])) found = util_xstrdup(cands[i]);
        free(cands[i]);
    }
    return found;
}

void app_attach_console(FILE *stream)
{
    DWORD which = stream == stdout ? STD_OUTPUT_HANDLE : STD_ERROR_HANDLE;
    HANDLE h = GetStdHandle(which);
    if (h != NULL && h != INVALID_HANDLE_VALUE) return;
    if (!AttachConsole(ATTACH_PARENT_PROCESS) && GetLastError() != ERROR_ACCESS_DENIED) return; /* denied: attached */
    if (!freopen("CONOUT$", "w", stream)) return;
}

/* util_die prints its line after the hook returns: the line reaches the console the program was started from */
static void die_attach(const char *msg)
{
    (void)msg;
    app_attach_console(stderr);
}

/* How the parent asked the window to be shown: wShowWindow when STARTF_USESHOWWINDOW, else SW_SHOWDEFAULT */
static int startup_show(void)
{
    STARTUPINFOW si;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    GetStartupInfoW(&si);
    return (si.dwFlags & STARTF_USESHOWWINDOW) ? si.wShowWindow : SW_SHOWDEFAULT;
}

/* editor.start runs from the first line of the start-up to the first idle of the main loop: the window is ready */
static bool start_span_open;
static TkcTimer *start_idle;

/* ctx is the Tkc of a start-up-only run (app_run_gui_startup), whose window is destroyed here to end the main loop */
static void start_at_idle(void *ctx)
{
    if (start_span_open) {
        start_span_open = false;
        span_end();
    }
    if (ctx) tkc_destroy(ctx, ".");
}

/* The start-up-only run (the bench) has nobody to answer a dialog: a message box is answered with No, Cancel or OK and a
 * callback's die goes to stderr, so no modal window can hang it */
static void startup_on_error(void *ctx, const char *msg)
{
    (void)ctx;
    fprintf(stderr, "move_editor: callback died: %s\n", msg);
}

static TkcMsgResult startup_answer(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *msg)
{
    (void)ctx;
    (void)parent;
    (void)title;
    fprintf(stderr, "move_editor: message box not shown: %s\n", msg ? msg : "");
    return kind == TKC_MSG_YESNOCANCEL ? TKC_MSG_CANCEL : kind == TKC_MSG_YESNO ? TKC_MSG_NO : TKC_MSG_OK;
}

/* The start-up after app_new_impl made the window on its one character (see app.h) */
void app_start_finish(App *app, double scaling, char *state_path, const PyJson *state, bool char_given, bool remember)
{
    Tkc *tk = app->tk;
    /* the line the load left: a theme restore below overwrites it, and the start-up showed it last until now */
    char *loaded_status = util_xstrdup(tkc_var_get(tk, app->var_status));
    double f = session_dpi_factor(scaling); /* the pixel sizes were written for 96 dpi: a scaled display gets more */
    if (f > 1.0) {
        char mw[24], mh[24];
        snprintf(mw, sizeof mw, "%d", (int)(1200 * f));
        snprintf(mh, sizeof mh, "%d", (int)(740 * f));
        TKC(tk, "wm", "minsize", ".", mw, mh);
        PyJson *win = pyjson_new_object();
        pyjson_obj_set(win, "w", pyjson_new_int((int64_t)(1580 * f)));
        pyjson_obj_set(win, "h", pyjson_new_int((int64_t)(940 * f)));
        int64_t sw = 0, sh = 0;
        TKC(tk, "winfo", "screenwidth", ".");
        tkc_result_int(tk, &sw);
        TKC(tk, "winfo", "screenheight", ".");
        tkc_result_int(tk, &sh);
        char *geometry = session_fit_geometry(win, (int)sw, (int)sh);
        TKC(tk, "wm", "geometry", ".", geometry);
        free(geometry);
        pyjson_free(win);
    }
    app->state_path = state_path;
    pyjson_free(app_restore_state(app, state)); /* the character is loaded already */
    /* Loading 00 first and the remembered or --char character after it left that load's line as the last one; a
     * remembered 00 left the restore's (a theme change names itself). */
    if (char_given || app_initial_char(state, false, 0) != 0) app_set_status(app, loaded_status);
    free(loaded_status);
    if (!remember) { /* a window never shown has nothing to remember: the user's file stays as it is */
        free(app->state_path);
        app->state_path = NULL;
    } else { /* the Output pane's lines go to the day's log file under the rule of the state file */
        char *logs = util_path_join(app->repo_root, "backups\\move_editor\\logs");
        app_output_set_log_dir(app, logs);
        char *changes = util_path_join(app->repo_root, "backups\\move_editor\\changes");
        app_changes_set_dir(app, changes); /* the saved changes the Git Commit dialog proposes (app_changes.c) */
        free(changes);
        char *drafts = util_path_join(app->repo_root, "backups\\move_editor\\drafts");
        app_drafts_set_dir(app, drafts); /* the unsaved edits kept per character (app_drafts.c) */
        free(drafts);
        app_drafts_after_load(app, true); /* the shown character's draft, when one was left (a crash, a kill) */
        free(logs);
    }
}

static int gui_run(const char *repo_root, int char_id, bool char_given, bool startup_only)
{
    void (*old_hook)(const char *) = util_die_hook;
    util_die_hook = die_attach; /* a callback's die goes to the Tkc's error handler instead (tkc.h) */
    char *root_path = app_find_repo_root(repo_root);
    if (!root_path) {
        app_attach_console(stderr);
        util_die_hook = old_hook;
        if (repo_root)
            fprintf(stderr, "move_editor: Invalid explicit repository root: %s\n", repo_root);
        else
            fprintf(stderr, "move_editor: Could not locate mvc2-naomi-dc repository root.\n");
        return 1;
    }
    span_begin("editor.start");
    start_span_open = span_enabled();
    session_enable_dpi_awareness(NULL); /* before the first Tk window exists, or Windows has already scaled us */
    /* The show command is read before Tk starts: theme_new's "update idletasks" inside app_new maps the window. */
    int show = startup_only ? SW_HIDE : startup_show();
    char *err = NULL;
    span_begin("editor.tk_init");
    Tkc *tk = tkc_new(show == SW_HIDE, &err);
    span_end();
    if (!tk) {
        app_attach_console(stderr);
        fprintf(stderr, "move_editor: %s\n", err ? err : "Tk could not start");
        free(err);
        free(root_path);
        util_die_hook = old_hook;
        start_span_open = false;
        span_end();
        return 1;
    }
    if (startup_only) {
        tkc_set_error_handler(tk, startup_on_error, NULL);
        tkc_set_msg_hook(tk, startup_answer, NULL);
    }
    if (show == SW_SHOWMINIMIZED || show == SW_MINIMIZE || show == SW_SHOWMINNOACTIVE) TKC(tk, "wm", "iconify", ".");
    TKC(tk, "tk", "scaling");
    double scaling = session_sane_scaling(tkc_result(tk));
    char num[40];
    snprintf(num, sizeof num, "%.17g", scaling);
    TKC(tk, "tk", "scaling", num);
    /* the state is read first: the character it remembers (or --char) is the one the window loads */
    char *state_path = session_default_path(root_path);
    PyJson *state = session_load_state(state_path);
    App *app = app_new_impl(tk, root_path, true, app_initial_char(state, char_given, char_id),
                           app_initial_char(state, false, 0));
    if (!app) {
        pyjson_free(state);
        free(state_path);
        tkc_free(tk);
        free(root_path);
        util_die_hook = old_hook;
        start_span_open = false;
        span_end();
        return 1;
    }
    app_start_finish(app, scaling, state_path, state, char_given, show != SW_HIDE);
    pyjson_free(state);
    if (start_span_open || startup_only) tkc_after_idle(tk, &start_idle, start_at_idle, startup_only ? tk : NULL);
    tkc_mainloop(tk);
    if (start_span_open) {
        start_span_open = false; /* a window closed before it was ever idle */
        span_end();
    }
    app_free(app);
    tkc_free(tk);
    free(root_path);
    util_die_hook = old_hook;
    return 0;
}

int app_run_gui(const char *repo_root, int char_id, bool char_given)
{
    return gui_run(repo_root, char_id, char_given, false);
}

int app_run_gui_startup(const char *repo_root, int char_id, bool char_given)
{
    return gui_run(repo_root, char_id, char_given, true);
}
