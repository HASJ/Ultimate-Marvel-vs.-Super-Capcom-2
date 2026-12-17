/* app_cannot: a command that cannot act says why and offers the way to make it work.
 *
 * app_cannot shows the reason as the status line (app_set_status: a status line of the Output pane, not an error) and,
 * when there is a way the editor can take for the modder, one button at the status bar's right end, beside the
 * sentence, labelled with the way ("Go to the Move workspace"). Pressing the button, or Enter while it has the focus
 * (bound on the button alone; no global key), takes the way and then, for a command where that makes sense, runs the
 * command again (the then function). The button goes away at the next status text (a trace on var_status), at the next
 * command of a key or a menu entry (app_keys.c and the menus of app_shell.c call app_cannot_clear before the command),
 * and when another workspace is selected (<<NotebookTabChanged>> of the workspaces). A reason with no way the editor
 * can take has no button.
 *
 * The rule for later commands: a command that cannot act does not stay silent and is not disabled; it calls
 * app_cannot with one sentence of why and, where the editor can make it work (switch the workspace, make the
 * selection), the way.
 *
 * The attack rows' batch commands (app_cmd_attack_scale, _copy, _paste, _select_all; app_tables_batch.c) offer the
 * Tables workspace from another one, "Select every row" when no row is selected, the selected row alone when Copy has
 * several, and say so when nothing is copied or the copy is another character's. */
#include "app.h"

#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "key_actions.h"

void app_cannot_clear(App *app)
{
    if (!app || !app->cannot_way) return; /* nothing offered: the button is not packed */
    app->cannot_way = NULL;
    app->cannot_then = NULL;
    if (app->cannot_btn) TKC_TRY(app->tk, "pack", "forget", app->cannot_btn);
}

bool app_cannot_offered(const App *app)
{
    return app && app->cannot_way != NULL;
}

void app_cannot(App *app, const char *why, const char *way_label, AppWayFn way, AppWayFn then)
{
    app_set_status(app, why); /* the trace on var_status takes away a button offered before */
    app_cannot_clear(app);
    if (!way || !way_label || !*way_label || !app->cannot_btn) return;
    Tkc *tk = app->tk;
    TKC(tk, app->cannot_btn, "configure", "-text", way_label);
    TKC(tk, "pack", app->cannot_btn, "-side", "right", "-padx", "6 0", "-before", app->status_lbl);
    app->cannot_way = way;
    app->cannot_then = then;
}

void app_cannot_press(App *app)
{
    if (!app_cannot_offered(app)) return; /* nothing offered (a stale press): nothing to do */
    AppWayFn way = app->cannot_way;
    AppWayFn then = app->cannot_then;
    app_cannot_clear(app);
    way(app);
    if (then) then(app);
}

static void on_press(void *ctx)
{
    app_cannot_press(ctx);
}

static bool on_enter(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_cannot_press(ctx);
    return true;
}

static void on_status_write(void *ctx)
{
    App *app = ctx;
    if (app_cannot_offered(app)) app_cannot_clear(app);
}

static bool on_workspace_changed(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    App *app = ctx;
    if (app_cannot_offered(app)) app_cannot_clear(app);
    return false;
}

void app_build_cannot_button(App *app, const char *bar)
{
    Tkc *tk = app->tk;
    const char *path = tkc_path(tk, bar, "button");
    TKC(tk, "ttk::button", path, "-text", "", "-command", tkc_command(tk, path, on_press, app));
    tkc_bind(tk, path, "<Return>", false, on_enter, app);
    tkc_bind(tk, path, "<KP_Enter>", false, on_enter, app);
    tooltip_attach(app->tips, path, tooltip_field("status_way"));
    app->cannot_btn = path;
    tkc_var_trace(tk, app->var_status, on_status_write, app);
}

void app_cannot_wire(App *app)
{
    if (app->workspaces) tkc_bind(app->tk, app->workspaces, "<<NotebookTabChanged>>", true, on_workspace_changed, app);
}

/* ---- the commands of the keys and the menus, with what they need ---- */

bool app_move_ws_shown(App *app)
{
    return !app->workspaces || !app->ws_move ||
           (TKC_TRY(app->tk, app->workspaces, "select") && !strcmp(tkc_result(app->tk), app->ws_move));
}

static void go_move(App *app)
{
    key_workspace(app, 1);
}

/* True when the Move workspace is on show; else "<what> works on <object> of the Move workspace." and the way there,
 * then then (NULL for a command that edits: the modder sees what it would change and runs it again). */
static bool need_move(App *app, const char *what, const char *object, AppWayFn then)
{
    if (app_move_ws_shown(app)) return true;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s works on %s of the Move workspace.", what, object);
    app_cannot(app, sb.s, "Go to the Move workspace", go_move, then);
    sb_free(&sb);
    return false;
}

/* Nothing on show to act on: the way is the move tree's search (Find Move), where the modder picks one. */
static bool no_move(App *app, const char *what)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s needs a move on show: pick one in the move tree.", what);
    app_cannot(app, sb.s, app->move_tree ? "Find a move" : NULL, app->move_tree ? key_find : NULL, NULL);
    sb_free(&sb);
    return false;
}

/* The strip has frames (or a shot's ticks, app_shots.c) */
static bool need_frames(App *app, const char *what)
{
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    return n || app_shots_row_active(app) || no_move(app, what);
}

/* A frame is selected (the one the frame and box commands act on) */
static bool need_frame(App *app, const char *what)
{
    return (app->char_data && app->current_seq && app_current_frame(app)) || no_move(app, what);
}

/* An animation is on show (the state steps, Discard Action) */
static bool need_action(App *app, const char *what)
{
    return (app->char_data && app->current_action) || no_move(app, what);
}

/* The selected slot has a box on the frame (the nudges); else the words of app_nudge_box and, but for the pushbox, the
 * way that adds one. */
static bool need_box(App *app, const char *what)
{
    if (!need_frame(app, what)) return false;
    const char *slot = app->selected_box_slot;
    CGFrame *fr = app_current_frame(app);
    HitBox *hb = NULL;
    if (app_resolve_box_for_slot(app, app_get_frame_box(app, fr->box), slot, &hb) > 0 && hb) return true;
    StrBuf why, way;
    sb_init(&why);
    sb_init(&way);
    sb_printf(&why, "%s has no box on this frame: Insert adds one.", slot);
    sb_printf(&way, "Add %s", slot);
    bool push = !strcmp(slot, "push_box");
    app_cannot(app, why.s, push ? NULL : way.s, push ? NULL : app_key_box_add, NULL);
    sb_free(&why);
    sb_free(&way);
    return false;
}

void app_cmd_dup_frame(App *app)
{
    if (need_move(app, "Duplicate Frame", "a frame", NULL) && need_frame(app, "Duplicate Frame"))
        app_duplicate_current_frame(app);
}

void app_cmd_del_frame(App *app)
{
    if (need_move(app, "Delete Frame", "a frame", NULL) && need_frame(app, "Delete Frame"))
        app_delete_current_frame(app);
}

/* The frame strip's commands (app_dock_strip.c): the range, and the boxes copied and pasted on it. */
void app_cmd_strip_extend(App *app, int dir)
{
    if (need_move(app, "Extend Selection", "the frame strip", NULL) && need_frames(app, "Extend Selection"))
        app_strip_sel_extend(app, dir);
}

void app_cmd_copy_boxes(App *app)
{
    if (need_move(app, "Copy Boxes", "a frame", NULL) && need_frame(app, "Copy Boxes")) app_copy_boxes(app);
}

void app_cmd_paste_boxes(App *app)
{
    if (need_move(app, "Paste Boxes", "the selected frames", NULL) && need_frame(app, "Paste Boxes"))
        app_paste_boxes(app);
}

void app_cmd_discard(App *app)
{
    if (need_move(app, "Discard Action", "the animation on show", NULL) && need_action(app, "Discard Action"))
        app_discard_selected_action(app);
}

void app_cmd_box_add(App *app)
{
    if (need_move(app, "Add Box", "a frame", NULL) && need_frame(app, "Add Box")) app_key_box_add(app);
}

void app_cmd_box_delete(App *app)
{
    if (!need_move(app, "Remove Box", "a frame", NULL)) return;
    const char *slot = app->selected_box_slot;
    if (strcmp(slot, "push_box")) { /* the pushbox: app_key_box_delete says why it stays */
        if (!need_frame(app, "Remove Box")) return;
        FrameBox *fb = app_get_frame_box(app, app_current_frame(app)->box);
        if ((app_get_slot_raw(app, fb, slot) & CONST_BOX_MASK) == 0) {
            /* the words of app_key_box_delete, and the way: the frame's first box, the one Tab selects from here */
            const char *slots[8];
            size_t n = app_frame_slots(app, slots);
            StrBuf why, way;
            sb_init(&why);
            sb_init(&way);
            sb_printf(&why, "%s has no box on this frame.", slot);
            bool other = n && strcmp(slots[0], "push_box");
            if (other) sb_printf(&way, "Select %s", slots[0]);
            app_cannot(app, why.s, other ? way.s : NULL, other ? app_key_box_next : NULL, NULL);
            sb_free(&why);
            sb_free(&way);
            return;
        }
    }
    app_key_box_delete(app);
}

void app_cmd_box_move_key(App *app)
{
    if (need_move(app, "Move Box", "a frame", NULL) && need_box(app, "Move Box")) app_key_box_move(app);
}

void app_cmd_box_resize_key(App *app)
{
    if (need_move(app, "Resize Box", "a frame", NULL) && need_box(app, "Resize Box")) app_key_box_resize(app);
}

void app_cmd_nudge(App *app, int dx, int dy, int dw, int dh, const char *what)
{
    const char *name = !strcmp(what, "resize") ? "Resize Box" : "Move Box";
    if (need_move(app, name, "a frame", NULL) && need_box(app, name)) app_nudge_box(app, dx, dy, dw, dh, what);
}

/* The commands that do not edit: from another workspace, the way goes to the Move workspace and runs them. */

void app_cmd_play(App *app)
{
    if (app->is_playing) { /* Pause stops what plays, wherever it is shown */
        app_toggle_play(app);
        return;
    }
    if (need_move(app, "Play / Pause", "the move on show", app_cmd_play) && need_frames(app, "Play / Pause"))
        app_toggle_play(app);
}

void app_cmd_frame_back(App *app)
{
    if (need_move(app, "Frame back", "the frame strip", app_cmd_frame_back) && need_frames(app, "Frame back"))
        app_prev_frame(app);
}

void app_cmd_frame_fwd(App *app)
{
    if (need_move(app, "Frame forward", "the frame strip", app_cmd_frame_fwd) && need_frames(app, "Frame forward"))
        app_next_frame(app);
}

void app_cmd_frame_first(App *app)
{
    if (need_move(app, "First frame", "the frame strip", app_cmd_frame_first) && need_frames(app, "First frame"))
        app_first_frame(app);
}

void app_cmd_frame_last(App *app)
{
    if (need_move(app, "Last frame", "the frame strip", app_cmd_frame_last) && need_frames(app, "Last frame"))
        app_last_frame(app);
}

void app_cmd_state_prev(App *app)
{
    if (need_move(app, "Previous state", "the move on show", app_cmd_state_prev) && need_action(app, "Previous state"))
        app_step_state(app, -1);
}

void app_cmd_state_next(App *app)
{
    if (need_move(app, "Next state", "the move on show", app_cmd_state_next) && need_action(app, "Next state"))
        app_step_state(app, 1);
}

void app_cmd_tree_pick(App *app)
{
    if (need_move(app, "Select Move", "the move tree", app_cmd_tree_pick)) key_tree_pick(app);
}

void app_cmd_tree_fold(App *app)
{
    if (need_move(app, "Fold Row", "the move tree", app_cmd_tree_fold)) key_tree_fold(app);
}

void app_cmd_tree_unfold(App *app)
{
    if (need_move(app, "Unfold Row", "the move tree", app_cmd_tree_unfold)) key_tree_unfold(app);
}

void app_cmd_zoom_in(App *app)
{
    if (need_move(app, "Zoom In", "the drawing", app_cmd_zoom_in)) app_key_zoom_in(app);
}

void app_cmd_zoom_out(App *app)
{
    if (need_move(app, "Zoom Out", "the drawing", app_cmd_zoom_out)) app_key_zoom_out(app);
}

void app_cmd_center(App *app)
{
    if (need_move(app, "Center View", "the drawing", app_cmd_center)) app_center_canvas(app);
}

void app_cmd_layer(App *app, int n)
{
    if (need_move(app, "Toggle Layer", "the drawing", NULL)) app_toggle_layer(app, n);
}

void app_cmd_layer_key(App *app)
{
    if (need_move(app, "Toggle Layer", "the drawing", NULL)) app_key_layer(app);
}

void app_cmd_box_next(App *app)
{
    if (need_move(app, "Next Box", "a frame", app_cmd_box_next) && need_frame(app, "Next Box")) app_key_box_next(app);
}

void app_cmd_box_prev(App *app)
{
    if (need_move(app, "Previous Box", "a frame", app_cmd_box_prev) && need_frame(app, "Previous Box"))
        app_key_box_prev(app);
}

/* ---- Go to Move of Attack Row (the Tables workspace) ---- */

static void go_tables(App *app)
{
    key_workspace(app, 5);
}

/* The attack rows table's first row, selected (the table's pick runs as for a click) */
static void select_first_attack_row(App *app)
{
    if (!app->attack_table) return;
    Tkc *tk = app->tk;
    if (!TKC_TRY(tk, movelist_table_view(app->attack_table), "children", "")) return;
    StrList rows = tkc_result_list(tk);
    const MlRow *row = rows.n ? movelist_table_row(app->attack_table, rows.v[0]) : NULL;
    if (row && row->key) movelist_table_select_key(app->attack_table, row->key, true);
    strlist_free(&rows);
}

/* The words of app_attack_goto_move, with the way: to the Tables workspace, or the first row selected. The way does not
 * run Go to Move: the modder first sees the row it would follow. */
void app_cmd_attack_goto(App *app)
{
    if (!app->attack_table) return;
    Tkc *tk = app->tk;
    TKC(tk, app->workspaces, "select");
    if (strcmp(tkc_result(tk), app->ws_gauge)) {
        app_cannot(app, "Go to Move: select an attack row in the Tables workspace first.", "Go to the Tables workspace",
                   go_tables, NULL);
        return;
    }
    if (!movelist_table_selected_key(app->attack_table)) {
        app_cannot(app, "Go to Move: select an attack row first.", "Select the first row", select_first_attack_row,
                   NULL);
        return;
    }
    app_attack_goto_move(app);
}

/* ---- the batch commands of the attack rows (app_tables_batch.c) ---- */

static void select_every_attack_row(App *app)
{
    if (app->attack_table) movelist_table_select_all(app->attack_table);
}

/* The selected row alone stays selected (Copy Row Values copies one) */
static void keep_selected_attack_row(App *app)
{
    const char *key = app->attack_table ? movelist_table_selected_key(app->attack_table) : NULL;
    if (!key) return;
    char *copy = util_xstrdup(key);
    movelist_table_select_key(app->attack_table, copy, true);
    free(copy);
}

/* The Tables workspace is on show with a character's attack rows; else "<what> works on the attack rows of the Tables
 * workspace." and the way there. */
static bool need_tables(App *app, const char *what)
{
    if (!app->attack_table) return false;
    Tkc *tk = app->tk;
    if (!app->workspaces || !app->ws_gauge || !TKC_TRY(tk, app->workspaces, "select") ||
        strcmp(tkc_result(tk), app->ws_gauge)) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s works on the attack rows of the Tables workspace.", what);
        app_cannot(app, sb.s, "Go to the Tables workspace", go_tables, NULL);
        sb_free(&sb);
        return false;
    }
    if (!app->char_data || !app->char_data->hit_data.n) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s: this character has no attack rows.", what);
        app_cannot(app, sb.s, NULL, NULL, NULL);
        sb_free(&sb);
        return false;
    }
    return true;
}

static bool need_rows(App *app, const char *what)
{
    if (movelist_table_selected_count(app->attack_table)) return true;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s: select the attack rows first (Ctrl+click, Shift+click, Ctrl+A for every row).", what);
    app_cannot(app, sb.s, "Select every row", select_every_attack_row, NULL);
    sb_free(&sb);
    return false;
}

void app_cmd_attack_scale(App *app)
{
    if (need_tables(app, "Scale Column") && need_rows(app, "Scale Column")) app_attack_scale_open(app);
}

void app_cmd_attack_copy(App *app)
{
    if (!need_tables(app, "Copy Row Values")) return;
    size_t n = movelist_table_selected_count(app->attack_table);
    if (!n) {
        app_cannot(app, "Copy Row Values: select the row to copy first.", "Select the first row",
                   select_first_attack_row, NULL);
        return;
    }
    if (n > 1) {
        StrBuf way;
        sb_init(&way);
        sb_printf(&way, "Select row 0x%02llX alone",
                  strtoll(movelist_table_selected_key(app->attack_table), NULL, 10));
        app_cannot(app, "Copy Row Values copies one row: select only the row to copy.", way.s,
                   keep_selected_attack_row, NULL);
        sb_free(&way);
        return;
    }
    app_attack_copy_row(app);
}

void app_cmd_attack_paste(App *app)
{
    if (!need_tables(app, "Paste Row Values")) return;
    if (!app->batch_copied) {
        app_cannot(app, "Paste Row Values: nothing is copied yet; Copy Row Values on a row first.", NULL, NULL, NULL);
        return;
    }
    if (app->batch_copy_char != app->char_id) {
        const ConstChar *from = constants_char_by_id(app->batch_copy_char), *now = constants_char_by_id(app->char_id);
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "Paste Row Values: the copied values are %s's (row 0x%02llX) and %s is loaded; copy a row of %s "
                  "first.", from ? from->name : "another character", (long long)app->batch_copy_row,
                  now ? now->name : "another character", now ? now->name : "it");
        app_cannot(app, sb.s, NULL, NULL, NULL);
        sb_free(&sb);
        return;
    }
    if (need_rows(app, "Paste Row Values")) app_attack_paste_open(app);
}

void app_cmd_attack_select_all(App *app)
{
    if (need_tables(app, "Select All Rows")) select_every_attack_row(app);
}

void app_cannot_free(App *app)
{
    app->cannot_btn = NULL;
    app->cannot_way = NULL;
    app->cannot_then = NULL;
}
