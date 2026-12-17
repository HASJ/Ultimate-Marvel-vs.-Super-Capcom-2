/* app_dock: the animation player, the timeline strip, the frame fields, the folded groups, the move timeline,
 * state duration scaling and the live [C]/[M] readout (tools/move_editor/app.py:177-190, 1751-1883, 2716-2853,
 * 2927-3383, 5672-5686).
 *
 * The button "..." beside the Look group's Sprite field opens the Sprites workspace (app_sprites.c) on the frame's sprite;
 * a sprite picked there is set through that same field.
 *
 * The frame strip (its model, drawing and input, Copy and Paste Boxes) is in app_dock_strip.c, the frame fields, their
 * sync and the flag1 jump in app_dock_frame.c, the live readout and the playback in app_dock_play.c; app_dock_priv.h
 * lists what the four files share and app_dock.h declares the functions the rest of the editor calls.
 *
 * Where it differs from app.py, and why:
 * - the numeric frame spinboxes get no -command at creation: app_wire installs it (same runtime behaviour, since
 *   Python's _wire_field overwrites -command right after creation);
 * - where Python would raise on an unreadable Tk variable (IntVar/BooleanVar/DoubleVar), an out-of-range frame index
 *   or an editor_data error, C reports it (app_report_error: the status line, the Output pane and stderr) and returns
 *   without running later statements;
 *   where such a chain crosses a declared void function of another file, C stops at that boundary;
 * - app_refresh_move_timeline destroys old state buttons with tkc_destroy so their Tk commands are removed at once
 *   instead of accumulating until tkc_free, and cuts labels past 22 UTF-8 code points to 21 plus U+2026;
 * - the Move Timeline & Chained States panel is built here into the "Move Timeline" tab that app_build_inspector made
 *   in the Move Property Summary notebook (app->move_timeline_parent); the player has the whole dock;
 * - app_dock_free cancels play_after_id and live_after_id (both no-ops once tkc_free has cleared the slots). */
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "editor_data.h"
#include "fold_group.h"
#include "keymap.h"
#include "pyfloat.h"
#include "util.h"

#include "app_dock_priv.h"

/* ---- small helpers ---- */

bool dock_read_boolvar(App *app, const char *var, bool *out)
{
    Tkc *tk = app->tk;
    char *raw = util_xstrdup(tkc_var_get(tk, var));
    bool ok = (TKC_TRY(tk, "string", "is", "boolean", "-strict", raw) && !strcmp(tkc_result(tk), "1")) ||
              (TKC_TRY(tk, "string", "is", "integer", "-strict", raw) && !strcmp(tkc_result(tk), "1"));
    if (!ok) {
        app_report_error(app, "Expected a yes/no value but got \"%s\"", raw);
        free(raw);
        return false;
    }
    free(raw);
    *out = tkc_var_get_bool(tk, var);
    return true;
}

static size_t utf8_codepoints(const char *s)
{
    size_t n = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++)
        if ((*p & 0xC0) != 0x80) n++;
    return n;
}

static size_t utf8_prefix_bytes(const char *s, size_t max_cp)
{
    size_t i = 0, cp = 0;
    for (; s[i]; i++) {
        if (((unsigned char)s[i] & 0xC0) == 0x80) continue;
        if (cp == max_cp) break;
        cp++;
    }
    return i;
}

/* ---- forward declarations for static callbacks ---- */

static void scale_current_state_duration(App *app, double mult, int delta);
static void on_frame_group_folded(void *ctx, FoldGroup *g);

/* ---- Tk callback wrappers ---- */

static void cb_first_frame(void *ctx)
{
    app_first_frame(ctx);
}

static void cb_prev_frame(void *ctx)
{
    app_prev_frame(ctx);
}

static void cb_prev_tick(void *ctx)
{
    dock_prev_tick(ctx);
}

static void cb_toggle_play(void *ctx)
{
    app_toggle_play(ctx);
}

static void cb_next_tick(void *ctx)
{
    app_next_tick(ctx);
}

static void cb_next_frame(void *ctx)
{
    app_next_frame(ctx);
}

static void cb_last_frame(void *ctx)
{
    app_last_frame(ctx);
}

static void cb_set_speed(void *ctx)
{
    struct AppDockSpeedCb *c = ctx;
    tkc_var_set(c->app->tk, c->app->var_speed, c->val);
}

static bool cb_timeline_focus(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    App *app = ctx;
    if (app->timeline) TKC(app->tk, "focus", app->timeline);
    return false;
}

/* The click x is a window x: canvasx adds the scroll offset (and takes off the border); canvasy takes off the border. */
static void timeline_event_xy(App *app, const TkcEvent *ev, double *cx, double *cy)
{
    char s[32];
    snprintf(s, sizeof s, "%d", ev->x);
    *cx = (double)ev->x;
    if (TKC_TRY(app->tk, app->timeline, "canvasx", s)) *cx = atof(tkc_result(app->tk));
    snprintf(s, sizeof s, "%d", ev->y);
    *cy = (double)ev->y;
    if (TKC_TRY(app->tk, app->timeline, "canvasy", s)) *cy = atof(tkc_result(app->tk));
}

static bool cb_timeline_click(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    double cx, cy;
    timeline_event_xy(app, ev, &cx, &cy);
    app_on_timeline_press(app, cx, cy, false);
    return false;
}

/* Shift+click: the range runs from the anchor to the block under the pointer. */
static bool cb_timeline_shift_click(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    if (app->timeline) TKC(app->tk, "focus", app->timeline);
    double cx, cy;
    timeline_event_xy(app, ev, &cx, &cy);
    app_on_timeline_press(app, cx, cy, true);
    return true;
}

/* The wheel over the strip scrolls it sideways, with or without Shift; one notch is 3 units (a unit is
 * 14 px, -xscrollincrement). The strip is not scrolled when it fits: xview scroll does nothing then. */
static bool cb_timeline_wheel(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    if (!ev->delta) return true;
    char amount[16];
    snprintf(amount, sizeof amount, "%d", ev->delta > 0 ? -3 : 3);
    TKC(app->tk, app->timeline, "xview", "scroll", amount, "units");
    return true;
}

/* The left button held across the blocks: the cursor follows the pointer (scrubbing). */
static bool cb_timeline_drag(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    double cx, cy;
    timeline_event_xy(app, ev, &cx, &cy);
    app_on_timeline_scrub(app, cx);
    return false;
}

static bool cb_timeline_release(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_on_timeline_release(ctx);
    return false;
}

/* A right click on a block: the cursor goes there and the strip's menu opens under the pointer. */
static bool cb_timeline_context(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    if (app->timeline) TKC(app->tk, "focus", app->timeline);
    double cx, cy;
    timeline_event_xy(app, ev, &cx, &cy);
    app_strip_context(app, cx, ev->x_root, ev->y_root, true);
    return true;
}

static bool cb_timeline_key_left(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_timeline_key(ctx, 0);
    return true;
}

static bool cb_timeline_key_right(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_timeline_key(ctx, 1);
    return true;
}

static bool cb_timeline_key_state_prev(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_timeline_key(ctx, 2);
    return true;
}

static bool cb_timeline_key_state_next(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_timeline_key(ctx, 3);
    return true;
}

/* A new width alone: playback and frame edits already redraw the strip, and a <Configure> can come without one. */
static bool cb_timeline_configure(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    App *app = ctx;
    int64_t w = 0;
    TKC(app->tk, "winfo", "width", app->timeline);
    if (tkc_result_int(app->tk, &w) && w > 1 && w != app->timeline_drawn_w) app_refresh_timeline(app);
    return false;
}

static void cb_frame_fields_changed(void *ctx)
{
    app_on_frame_fields_changed(ctx);
}

/* the "..." button beside the Sprite field: the Sprites workspace on the frame's sprite (app_sprites.c) */
static void cb_pick_sprite(void *ctx)
{
    app_sprites_open_for_frame(ctx);
}

static void cb_spawn_toggled(void *ctx)
{
    app_on_spawn_toggled(ctx);
}

static void cb_jump_flag1(void *ctx)
{
    dock_jump_to_flag1_atck(ctx);
}

static void cb_dup_frame(void *ctx)
{
    app_duplicate_current_frame(ctx);
}

static void cb_del_frame(void *ctx)
{
    app_delete_current_frame(ctx);
}

static void cb_copy_boxes(void *ctx)
{
    app_copy_boxes(ctx);
}

static void cb_paste_boxes(void *ctx)
{
    app_paste_boxes(ctx);
}

static void cb_scale_state(void *ctx)
{
    struct AppDockScaleCb *c = ctx;
    scale_current_state_duration(c->app, c->mult, c->delta);
}

void dock_cb_flush_live(void *ctx)
{
    app_flush_live_readout(ctx);
}

static void cb_preview_move(void *ctx)
{
    app_open_move_preview(ctx);
}

static void cb_jump_state(void *ctx)
{
    struct AppDockStateCb *c = ctx;
    bool sync = false;
    if (!dock_read_boolvar(c->app, c->app->var_sync_action_hit, &sync)) return;
    app_jump_to_state(c->app, c->group, c->anim, sync);
}

/* ---- _build_dock (app.py:1751-1881) ---- */

static const char *add_frame_group(App *app, const char *title)
{
    FoldGroup *lf = fold_group_new(app->tk, wrap_flow_path(app->frame_flow), title, on_frame_group_folded, app);
    wrap_flow_add(app->frame_flow, fold_group_path(lf));
    smap_set(&app->frame_groups, title, smap_val_p(lf));
    tooltip_attach(app->tips, fold_group_header(lf), tooltip_field("frame_group"));
    if (smap_get(&app->folded_groups, title, NULL)) fold_group_set_folded(lf, true, false);
    return fold_group_body(lf);
}

static const char *add_frame_spin(App *app, const char *parent_w, const char *lbl, const char *var, int64_t lo,
                                  int64_t hi, int width)
{
    Tkc *tk = app->tk;
    TKC(tk, "pack", TKW(tk, "ttk::label", parent_w, "label", "-text", lbl), "-side", "left");
    char lo_s[32], hi_s[32], w_s[16];
    snprintf(lo_s, sizeof lo_s, "%lld", (long long)lo);
    snprintf(hi_s, sizeof hi_s, "%lld", (long long)hi);
    snprintf(w_s, sizeof w_s, "%d", width);
    /* No -command at creation: app_wire installs it so one arrow click is one apply and one undo step. */
    const char *sp = TKW(tk, "ttk::spinbox", parent_w, "spinbox", "-from", lo_s, "-to", hi_s, "-textvariable", var,
                         "-width", w_s);
    TKC(tk, "pack", sp, "-side", "left", "-padx", "2 5");
    char *name = util_py_rstrip_chars(lbl, ":");
    app_wire(app, sp, var, cb_frame_fields_changed, app, true, lo, hi, name, false, true);
    free(name);
    return sp;
}

static void add_transport_btn(App *app, const char *ctrl, const char *text, const char *width, TkcFn fn,
                              const char *padx)
{
    Tkc *tk = app->tk;
    const char *b = tkc_path(tk, ctrl, "button");
    TKC(tk, "ttk::button", b, "-text", text, "-width", width, "-command", tkc_command(tk, b, fn, app));
    TKC(tk, "pack", b, "-side", "left", "-padx", padx);
}

static void add_phase_chk(App *app, const char *parent_w, const char *text, const char *var)
{
    Tkc *tk = app->tk;
    const char *chk = tkc_path(tk, parent_w, "checkbutton");
    TKC(tk, "ttk::checkbutton", chk, "-text", text, "-variable", var, "-command",
        tkc_command(tk, chk, cb_frame_fields_changed, app));
    TKC(tk, "pack", chk, "-side", "left", "-padx", "2");
}

void app_build_dock(App *app, const char *parent)
{
    Tkc *tk = app->tk;
    const char *left = TKW(tk, "ttk::labelframe", parent, "labelframe", "-text", "Animation Player & Frame Data",
                           "-padding", "4");
    TKC(tk, "pack", left, "-side", "left", "-fill", "both", "-expand", "1");
    /* The Move Timeline & Chained States panel is the "Move Timeline" tab of the Move Property Summary box
     * (app_build_inspector made it); with no such tab it stays beside the player as before. */
    const char *mv_frame = app->move_timeline_parent;
    if (!mv_frame) {
        mv_frame = TKW(tk, "ttk::labelframe", parent, "labelframe", "-text", "Move Timeline & Chained States",
                       "-padding", "4");
        TKC(tk, "pack", mv_frame, "-side", "left", "-fill", "y", "-padx", "6 0");
    }
    const char *anim_frame = left;

    /* Transport row */
    const char *ctrl = tkc_widget(tk, "ttk::frame", anim_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", ctrl, "-fill", "x");
    add_transport_btn(app, ctrl, "|<", "3", cb_first_frame, "1");
    add_transport_btn(app, ctrl, "< Frame", "7", cb_prev_frame, "1");
    add_transport_btn(app, ctrl, "< Tick", "6", cb_prev_tick, "1");
    app->btn_play = tkc_path(tk, ctrl, "button");
    TKC(tk, "ttk::button", app->btn_play, "-text", "Play", "-width", "7", "-command",
        tkc_command(tk, app->btn_play, cb_toggle_play, app));
    TKC(tk, "pack", app->btn_play, "-side", "left", "-padx", "2");
    add_transport_btn(app, ctrl, "Tick >", "6", cb_next_tick, "1");
    add_transport_btn(app, ctrl, "Frame >", "7", cb_next_frame, "1");
    add_transport_btn(app, ctrl, ">|", "3", cb_last_frame, "1");
    TKC(tk, "pack", TKW(tk, "ttk::checkbutton", ctrl, "checkbutton", "-text", "Loop", "-variable", app->var_loop),
        "-side", "left", "-padx", "4");

    TKC(tk, "pack", TKW(tk, "ttk::label", ctrl, "label", "-text", "Speed:"), "-side", "left", "-padx", "6 2");
    static const char *const speed_vals[5] = {"0.1", "0.25", "0.5", "1.0", "2.0"};
    static const char *const speed_lbls[5] = {"0.1x", "0.25x", "0.5x", "1.0x", "2.0x"};
    for (int i = 0; i < 5; i++) {
        app->dock_speed_cbs[i].app = app;
        app->dock_speed_cbs[i].val = speed_vals[i];
        const char *sb = tkc_path(tk, ctrl, "button");
        TKC(tk, "ttk::button", sb, "-text", speed_lbls[i], "-width", "4", "-command",
            tkc_command(tk, sb, cb_set_speed, &app->dock_speed_cbs[i]));
        TKC(tk, "pack", sb, "-side", "left", "-padx", "1");
    }
    TKC(tk, "pack",
        TKW(tk, "ttk::spinbox", ctrl, "spinbox", "-from", "0.02", "-to", "10.0", "-increment", "0.05",
            "-textvariable", app->var_speed, "-width", "5"),
        "-side", "left", "-padx", "2");
    TKC(tk, "pack",
        TKW(tk, "ttk::scale", ctrl, "scale", "-from", "0.05", "-to", "4.0", "-variable", app->var_speed, "-orient",
            "horizontal", "-length", "90"),
        "-side", "left", "-padx", "2");

    /* Frame counts & status */
    const char *stat_row = tkc_widget(tk, "ttk::frame", anim_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", stat_row, "-fill", "x", "-pady", "2 2");
    TKC(tk, "pack",
        TKW(tk, "ttk::label", stat_row, "label", "-textvariable", app->var_frame_status, "-font", "Consolas 9 bold"),
        "-side", "left");
    TKC(tk, "pack",
        TKW(tk, "ttk::label", stat_row, "label", "-textvariable", app->var_timing_summary, "-font", "Consolas 9"),
        "-side", "right");

    /* Visual Timeline Strip */
    Theme *th = app->theme;
    const char *strip_box = tkc_widget(tk, "ttk::frame", anim_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", strip_box, "-fill", "x", "-pady", "0 3");
    TKC(tk, "grid", "columnconfigure", strip_box, "0", "-weight", "1");
    app->timeline = TKW(tk, "canvas", strip_box, "canvas", "-height", TIMELINE_H_S, "-bg", theme_c(th, "tl_bg"),
                        "-highlightthickness", "1", "-highlightbackground", theme_c(th, "tl_edge"), "-highlightcolor",
                        theme_c(th, "focus"), "-takefocus", "1", "-xscrollincrement", "14");
    TKC(tk, "grid", app->timeline, "-row", "0", "-column", "0", "-sticky", "ew");
    const char *xview_items[] = {app->timeline, "xview"};
    char *xview_cmd = tkc_list(xview_items, 2);
    app->timeline_scroll = TKW(tk, "ttk::scrollbar", strip_box, "xscroll", "-orient", "horizontal", "-command", xview_cmd);
    free(xview_cmd);
    const char *xset_items[] = {app->timeline_scroll, "set"};
    char *xset_cmd = tkc_list(xset_items, 2);
    TKC(tk, app->timeline, "configure", "-xscrollcommand", xset_cmd);
    free(xset_cmd);
    TKC(tk, "grid", app->timeline_scroll, "-row", "1", "-column", "0", "-sticky", "ew");
    TKC(tk, "grid", "remove", app->timeline_scroll); /* app_refresh_timeline shows it while the strip is wider than the canvas */
    tkc_bind(tk, app->timeline, "<Button-1>", false, cb_timeline_focus, app);
    tkc_bind(tk, app->timeline, "<Button-1>", true, cb_timeline_click, app);
    tkc_bind(tk, app->timeline, "<Shift-Button-1>", false, cb_timeline_shift_click, app);
    tkc_bind(tk, app->timeline, "<B1-Motion>", false, cb_timeline_drag, app);
    tkc_bind(tk, app->timeline, "<ButtonRelease-1>", false, cb_timeline_release, app);
    tkc_bind(tk, app->timeline, "<Configure>", false, cb_timeline_configure, app);
    tkc_bind(tk, app->timeline, "<MouseWheel>", false, cb_timeline_wheel, app);
    tkc_bind(tk, app->timeline, "<Shift-MouseWheel>", false, cb_timeline_wheel, app);
    tkc_bind(tk, app->timeline, "<Left>", false, cb_timeline_key_left, app);
    tkc_bind(tk, app->timeline, "<Right>", false, cb_timeline_key_right, app);
    tkc_bind(tk, app->timeline, "<Control-Left>", false, cb_timeline_key_state_prev, app);
    tkc_bind(tk, app->timeline, "<Control-Right>", false, cb_timeline_key_state_next, app);
    tooltip_attach(app->tips, app->timeline, tooltip_field("timeline"));
    /* the strip's right-click menu (app_strip_context): the frame commands of the buttons below the strip */
    app->strip_menu = TKW(tk, "menu", app->timeline, "menu", "-tearoff", "0");
    TKC(tk, app->strip_menu, "add", "command", "-label", "Duplicate Frame", "-accelerator", keymap_accel("dup_frame"),
        "-command", tkc_command(tk, app->strip_menu, cb_dup_frame, app));
    TKC(tk, app->strip_menu, "add", "command", "-label", "Delete Frame", "-accelerator", keymap_accel("del_frame"),
        "-command", tkc_command(tk, app->strip_menu, cb_del_frame, app));
    TKC(tk, app->strip_menu, "add", "separator");
    TKC(tk, app->strip_menu, "add", "command", "-label", "Copy Boxes", "-accelerator", keymap_accel("copy_boxes"),
        "-command", tkc_command(tk, app->strip_menu, cb_copy_boxes, app));
    TKC(tk, app->strip_menu, "add", "command", "-label", "Paste Boxes", "-accelerator", keymap_accel("paste_boxes"),
        "-command", tkc_command(tk, app->strip_menu, cb_paste_boxes, app));
    TKC(tk, app->strip_menu, "add", "checkbutton", "-label", APP_GROUP_EDIT_LABEL, "-variable", app->var_group_edit);
    tkc_bind(tk, app->timeline, "<Button-3>", false, cb_timeline_context, app);

    /* CG_FRAME fields in folded groups */
    app->frame_flow = wrap_flow_new(tk, anim_frame);
    TKC(tk, "pack", wrap_flow_path(app->frame_flow), "-fill", "x");

    add_frame_spin(app, add_frame_group(app, "Timing"), "Duration (ctr):", app->var_fr_ctr, -1, 255, 4);

    const char *g_look = add_frame_group(app, "Look");
    app->spr_frame_spin = add_frame_spin(app, g_look, "Sprite:", app->var_fr_spr, -1, 65535, 6);
    app->spr_pick_btn = tkc_path(tk, g_look, "button");
    TKC(tk, "ttk::button", app->spr_pick_btn, "-text", "...", "-width", "3", "-command",
        tkc_command(tk, app->spr_pick_btn, cb_pick_sprite, app));
    TKC(tk, "pack", app->spr_pick_btn, "-side", "left", "-padx", "0 6");
    tooltip_attach(app->tips, app->spr_pick_btn, tooltip_field("spr_pick"));
    add_frame_spin(app, g_look, "zoom:", app->var_fr_zoom, 0, 31, 3);
    add_frame_spin(app, g_look, "prio:", app->var_fr_prio, -128, 127, 5);
    add_frame_spin(app, g_look, "shadow:", app->var_fr_shadow, 0, 255, 4);

    add_frame_spin(app, add_frame_group(app, "Boxes"), "FrameBox:", app->var_fr_box, 0, 8191, 5);
    const char *g_sound = add_frame_group(app, "Sound");
    add_frame_spin(app, g_sound, "se:", app->var_fr_se, 0, 255, 4);
    app_sound_build(app, g_sound);

    const char *g_atk = add_frame_group(app, "Attack phase");
    add_phase_chk(app, g_atk, "ATK", app->var_fr_atk);
    add_phase_chk(app, g_atk, "ATE", app->var_fr_ate);
    add_phase_chk(app, g_atk, "NG", app->var_fr_ng);
    add_frame_spin(app, g_atk, "flag1:", app->var_fr_flag1, 0, 255, 4);
    app->btn_flag1_jump = tkc_path(tk, g_atk, "button");
    TKC(tk, "ttk::button", app->btn_flag1_jump, "-textvariable", app->var_flag1_text, "-command",
        tkc_command(tk, app->btn_flag1_jump, cb_jump_flag1, app), "-state", "disabled");
    TKC(tk, "pack", app->btn_flag1_jump, "-side", "left", "-padx", "2 6");
    app->tip_flag1_jump = tooltip_attach(app->tips, app->btn_flag1_jump, tooltip_field("fr_flag1_jump"));

    const char *g_sig = add_frame_group(app, "Signals");
    add_frame_spin(app, g_sig, "prm:", app->var_fr_prm, -128, 127, 4);
    add_frame_spin(app, g_sig, "type:", app->var_fr_type, -128, 127, 4);
    app->chk_fr_spawn = tkc_path(tk, g_sig, "checkbutton");
    TKC(tk, "ttk::checkbutton", app->chk_fr_spawn, "-text", "spawn 0x80", "-variable", app->var_fr_spawn, "-command",
        tkc_command(tk, app->chk_fr_spawn, cb_spawn_toggled, app));
    TKC(tk, "pack", app->chk_fr_spawn, "-side", "left", "-padx", "0 6");
    tooltip_attach(app->tips, app->chk_fr_spawn, tooltip_field("fr_spawn"));
    add_frame_spin(app, g_sig, "flag2:", app->var_fr_flag2, 0, 255, 4);
    add_frame_spin(app, g_sig, "rival:", app->var_fr_rival, -32768, 65535, 6);
    wrap_flow_request_layout(app->frame_flow);

    const char *fr_btns = tkc_widget(tk, "ttk::frame", anim_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", fr_btns, "-fill", "x", "-pady", "2 0");
    const char *b_dup = tkc_path(tk, fr_btns, "button");
    TKC(tk, "ttk::button", b_dup, "-text", "Duplicate Frame", "-command", tkc_command(tk, b_dup, cb_dup_frame, app));
    TKC(tk, "pack", b_dup, "-side", "left", "-padx", "2");
    const char *b_del = tkc_path(tk, fr_btns, "button");
    TKC(tk, "ttk::button", b_del, "-text", "Delete Frame", "-command", tkc_command(tk, b_del, cb_del_frame, app));
    TKC(tk, "pack", b_del, "-side", "left", "-padx", "2");

    /* Move Timeline & Chained States panel */
    const char *mv_top = tkc_widget(tk, "ttk::frame", mv_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", mv_top, "-fill", "x");
    TKC(tk, "pack",
        TKW(tk, "ttk::label", mv_top, "label", "-textvariable", app->var_move_timing, "-font", "Consolas 8 bold",
            "-style", "InfoDark.TLabel", "-wraplength", "450", "-justify", "left"),
        "-side", "left");

    const char *preview_bar = tkc_widget(tk, "ttk::frame", mv_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", preview_bar, "-fill", "x", "-pady", "2 0");
    app->btn_preview_move = tkc_path(tk, preview_bar, "button");
    TKC(tk, "ttk::button", app->btn_preview_move, "-text", "Preview whole move", "-state", "disabled", "-command",
        tkc_command(tk, app->btn_preview_move, cb_preview_move, app));
    TKC(tk, "pack", app->btn_preview_move, "-side", "left", "-padx", "0 4");
    tooltip_attach(app->tips, app->btn_preview_move,
                   "Play a modeled move including code-controlled holds, loops and state transitions. "
                   "Raw state and frame fields remain editable separately.");
    app->preview_duration_label = TKW(tk, "ttk::label", preview_bar, "label", "-text", "", "-wraplength", "270",
                                      "-justify", "left", "-style", "Muted.TLabel");
    TKC(tk, "pack", app->preview_duration_label, "-side", "left", "-fill", "x", "-expand", "1");
    tooltip_attach(app->tips, app->preview_duration_label,
                   "Whole-move runtime playback duration, including modeled holds and loops. "
                   "A missing recipe or unmodeled path is reported instead of a guessed duration.");

    const char *dur_bar = tkc_widget(tk, "ttk::frame", mv_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", dur_bar, "-fill", "x", "-pady", "2 0");
    TKC(tk, "pack", TKW(tk, "ttk::label", dur_bar, "label", "-text", "State Speed:"), "-side", "left", "-padx", "0 2");
    static const struct {
        const char *txt;
        double mult;
        int delta;
    } scales[4] = {{"-25%", 0.75, 0}, {"-1F", 1.0, -1}, {"+1F", 1.0, 1}, {"+25%", 1.25, 0}};
    for (int i = 0; i < 4; i++) {
        app->dock_scale_cbs[i].app = app;
        app->dock_scale_cbs[i].mult = scales[i].mult;
        app->dock_scale_cbs[i].delta = scales[i].delta;
        const char *b = tkc_path(tk, dur_bar, "button");
        TKC(tk, "ttk::button", b, "-text", scales[i].txt, "-width", "5", "-command",
            tkc_command(tk, b, cb_scale_state, &app->dock_scale_cbs[i]));
        TKC(tk, "pack", b, "-side", "left", "-padx", "1");
        tooltip_attach(app->tips, b, "Adjust all non-hold frame durations in the currently selected Action/State.");
    }

    /* Live [C]omputed vs [M]easured frame data grid */
    const char *live = tkc_widget(tk, "ttk::frame", mv_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", live, "-fill", "x", "-pady", "3 0");
    for (int col_i = 0; col_i < 5; col_i++) {
        char col_s[16];
        snprintf(col_s, sizeof col_s, "%d", col_i + 1);
        TKC(tk, "grid",
            TKW(tk, "ttk::label", live, "label", "-text", APP_LIVE_COLS[col_i], "-font", "Consolas 8 bold", "-anchor",
                "center"),
            "-row", "0", "-column", col_s);
    }
    static const char *const row_tags[2] = {"[C]", "[M]"};
    static const char *const row_tip_keys[2] = {"live_row_c", "live_row_m"};
    const char *field_bg = theme_c(th, "field_bg");
    const char *field_fg = theme_c(th, "field_fg");
    for (int r = 0; r < 2; r++) {
        char row_s[16];
        snprintf(row_s, sizeof row_s, "%d", r + 1);
        const char *row_lbl = TKW(tk, "ttk::label", live, "label", "-text", row_tags[r], "-font", "Consolas 9 bold");
        TKC(tk, "grid", row_lbl, "-row", row_s, "-column", "0", "-padx", "0 4", "-sticky", "w");
        for (int col_i = 0; col_i < 5; col_i++) {
            char col_s[16];
            snprintf(col_s, sizeof col_s, "%d", col_i + 1);
            const char *lb = TKW(tk, "label", live, "label", "-text", "-", "-width", "6", "-font", "Consolas 9",
                                 "-relief", "groove", "-bd", "1", "-bg", field_bg, "-fg", field_fg);
            TKC(tk, "grid", lb, "-row", row_s, "-column", col_s, "-padx", "1", "-pady", "1");
            app->live_cells[r][col_i] = lb;
            char col_key[32];
            snprintf(col_key, sizeof col_key, "live_%s", APP_LIVE_COLS[col_i]);
            StrBuf tip_txt;
            sb_init(&tip_txt);
            const char *t1 = tooltip_field(col_key);
            const char *t2 = tooltip_field(row_tip_keys[r]);
            sb_printf(&tip_txt, "%s\n%s", t1 ? t1 : "", t2 ? t2 : "");
            tooltip_attach(app->tips, lb, tip_txt.s);
            sb_free(&tip_txt);
        }
    }
    free(app->live_default_bg);
    app->live_default_bg = util_xstrdup(field_bg);

    /* under the grid, not beside it: the panel is a tab of the 480 px summary box */
    TKC(tk, "grid",
        TKW(tk, "ttk::label", live, "label", "-textvariable", app->var_live_props, "-font", "Consolas 9",
            "-wraplength", "450", "-justify", "left"),
        "-row", "3", "-column", "0", "-columnspan", "6", "-sticky", "w", "-pady", "2 0");
    app->live_measured_label = TKW(tk, "ttk::label", live, "label", "-textvariable", app->var_live_measured, "-font",
                                   "Consolas 9", "-wraplength", "450", "-justify", "left");
    TKC(tk, "grid", app->live_measured_label, "-row", "4", "-column", "0", "-columnspan", "6", "-sticky", "w");
    TKC(tk, "pack",
        TKW(tk, "ttk::label", mv_frame, "label", "-textvariable", app->var_live_recipe, "-style", "Muted.TLabel",
            "-font", "Consolas 8", "-wraplength", "450", "-justify", "left"),
        "-anchor", "w");
    tooltip_attach(app->tips, live, tooltip_field("live_cm"));

    app->move_states_bar = tkc_widget(tk, "ttk::frame", mv_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", app->move_states_bar, "-fill", "x", "-pady", "2 0");
    TKC(tk, "pack",
        TKW(tk, "ttk::label", mv_frame, "label", "-textvariable", app->var_move_notes, "-style", "Muted.TLabel",
            "-font", "{Segoe UI} 8", "-wraplength", "450", "-justify", "left"),
        "-anchor", "w", "-pady", "1 0");
}

/* ---- Move timeline & state duration scaling (app.py:2781-2852) ---- */

void app_refresh_move_timeline(App *app)
{
    app_schedule_live_readout(app);
    app_refresh_projectiles(app, false);
    Tkc *tk = app->tk;
    if (app->move_states_bar && TKC_TRY(tk, "winfo", "children", app->move_states_bar)) {
        StrList children = tkc_result_list(tk);
        for (size_t i = 0; i < children.n; i++) tkc_destroy(tk, children.v[i]);
        strlist_free(&children);
    }

    const McMove *mv = app->current_move;
    if (!mv || !app->char_data) {
        tkc_var_set(tk, app->var_move_timing, "No Move selected (standalone state).");
        tkc_var_set(tk, app->var_move_notes, "");
        return;
    }

    const char *vkey = app->current_version_key ? app->current_version_key : "*";
    int air = editor_data_move_air(mv, app->current_editor_move, NULL);
    McStatePtrs filtered = move_catalog_move_states_for(mv, vkey, air, false);
    const McState *const *st_v =
        filtered.n ? (const McState *const *)filtered.v : (const McState *const *)mv->states.v;
    size_t st_n = filtered.n ? filtered.n : mv->states.n;

    int64_t total_f = 0;
    size_t main_count = 0;
    for (size_t i = 0; i < st_n; i++) {
        const McState *st = st_v[i];
        if (st->effect) continue;
        main_count++;
        const ActionEntry *act = NULL;
        for (size_t j = 0; j < app->char_data->actions.n; j++) {
            const ActionEntry *a = &app->char_data->actions.v[j];
            if (a->group == st->group && a->anim_idx == st->anim) {
                act = a;
                break;
            }
        }
        SmapVal seq_v;
        if (act && act->seq_name && smap_get(&app->char_data->sequences, act->seq_name, &seq_v)) {
            CharSequence **seqs;
            size_t ns;
            dock_anim_seqs(app->char_data, seq_v.p, &seqs, &ns); /* a split animation counts its later declarations too */
            for (size_t s = 0; s < ns; s++) {
                size_t nf = 0;
                CGFrame **frs = c_data_seq_frames(seqs[s], &nf);
                for (size_t f = 0; f < nf; f++) total_f += app_frame_dur(app, frs[f]);
                free(frs);
            }
            free(seqs);
        }
    }

    StrBuf tbuf;
    sb_init(&tbuf);
    for (size_t i = 0; i < mv->timers.n; i++) {
        const McTimer *t = mv->timers.v[i];
        int64_t val = 0;
        bool has_val = move_catalog_keyint_get(&t->values, vkey, &val);
        if (!has_val && t->values.n > 0) {
            val = t->values.v[0].val;
            has_val = true;
        }
        if (has_val) {
            sb_puts(&tbuf, tbuf.len ? ", " : " | Code timers: ");
            sb_printf(&tbuf, "%s:%lld %s=%lldF", t->func ? t->func : "", (long long)t->line,
                      t->field_name ? t->field_name : "", (long long)val);
        }
    }

    StrBuf timing;
    sb_init(&timing);
    sb_printf(&timing, "%s [%s]: %zu main states, %lldF anim total (stored rows only)%s", mv->name ? mv->name : "", vkey, main_count,
              (long long)total_f, tbuf.len ? tbuf.s : "");
    tkc_var_set(tk, app->var_move_timing, timing.s);
    sb_free(&timing);
    sb_free(&tbuf);

    StrBuf notes;
    sb_init(&notes);
    /* Source-editing hint, not a special case in the playback implementation. */
    if (app->char_id == 0x05 && mv->key && !strcmp(mv->key, "sp_legion"))
        sb_puts(&notes, "The summon pose loops at the end of 22:00. 22:33 is the recovery animation. "
                        "Preview whole move follows the runtime countdowns. Change the pose timers in Assists & Timers.");
    size_t n_notes = mv->notes.n < 3 ? mv->notes.n : 3;
    for (size_t i = 0; i < n_notes; i++) {
        if (notes.len > 0) sb_puts(&notes, " \xe2\x80\xa2 "); /* U+2022 */
        sb_puts(&notes, mv->notes.v[i]);
    }
    tkc_var_set(tk, app->var_move_notes, notes.s);
    sb_free(&notes);

    size_t n_chips = st_n < 14 ? st_n : 14;
    if (app->move_states_bar) {
        for (size_t i = 0; i < n_chips; i++) {
            const McState *st = st_v[i];
            const char *lbl = st->label ? st->label : "";
            const char *colon = strchr(lbl, ':');
            char *short_s;
            if (colon) {
                short_s = util_py_strip(colon + 1);
            } else {
                StrBuf fb;
                sb_init(&fb);
                sb_printf(&fb, "%lld:%02lld", (long long)st->group, (long long)st->anim);
                short_s = sb_take(&fb);
            }
            if (utf8_codepoints(short_s) > 22) {
                size_t cut = utf8_prefix_bytes(short_s, 21);
                StrBuf cs;
                sb_init(&cs);
                sb_putn(&cs, short_s, cut);
                sb_puts(&cs, "\xe2\x80\xa6"); /* U+2026 */
                free(short_s);
                short_s = sb_take(&cs);
            }
            bool is_cur = app->current_action && st->group == app->current_action->group &&
                          st->anim == app->current_action->anim_idx;
            StrBuf btxt;
            sb_init(&btxt);
            sb_printf(&btxt, "%s%lld:%02lld %s", is_cur ? "\xe2\x96\xb6 " : "", /* U+25B6 */
                      (long long)st->group, (long long)st->anim, short_s);
            free(short_s);

            app->dock_state_cbs[i].app = app;
            app->dock_state_cbs[i].group = st->group;
            app->dock_state_cbs[i].anim = st->anim;
            const char *btn = tkc_path(tk, app->move_states_bar, "button");
            TKC(tk, "ttk::button", btn, "-text", btxt.s, "-command",
                tkc_command(tk, btn, cb_jump_state, &app->dock_state_cbs[i]));
            TKC(tk, "pack", btn, "-side", "left", "-padx", "1", "-pady", "1");
            sb_free(&btxt);

            char *funcs = st->funcs.n ? strlist_join(&st->funcs, ", ") : util_xstrdup("");
            StrBuf ttxt;
            sb_init(&ttxt);
            sb_printf(&ttxt, "%s\nFuncs: %s", lbl, funcs);
            tooltip_attach(app->tips, btn, ttxt.s);
            sb_free(&ttxt);
            free(funcs);
        }
    }
    VEC_FREE(&filtered);
}

static void scale_current_state_duration(App *app, double mult, int delta)
{
    if (!app->current_seq) return;
    size_t n = 0;
    CGFrame **frs = app_state_frames(app, &n);
    if (!n) {
        free(frs);
        return;
    }
    app_push_undo(app, "state duration");
    bool changed = false;
    for (size_t i = 0; i < n; i++) {
        CGFrame *fr = frs[i];
        int64_t c = fr->ctr & 0xFF;
        if (fr->ctr < 0 || c == 255) continue; /* preserve hold sentinel */
        int64_t new_c = (int64_t)pyfloat_round((double)c * mult, 0) + (int64_t)delta;
        if (new_c < 1) new_c = 1;
        if (new_c > 254) new_c = 254;
        if (new_c != c) {
            fr->ctr = new_c;
            changed = true;
        }
    }
    free(frs);
    if (changed) {
        app->dirty_data = true;
        app_sync_frame_to_ui(app);
        app_refresh_timeline(app);
        app_refresh_move_timeline(app);
        app_set_status(app, "Adjusted frame durations for current state (Ctrl+Z to undo).");
    }
}

/* ---- Folded groups (app.py:5672-5685) ---- */

static void on_frame_group_folded(void *ctx, FoldGroup *g)
{
    App *app = ctx;
    if (fold_group_folded(g)) smap_set(&app->folded_groups, fold_group_title(g), smap_val_i(1));
    else smap_del(&app->folded_groups, fold_group_title(g));
    if (app->frame_flow) wrap_flow_request_layout(app->frame_flow);
}

void app_set_folded_groups(App *app, const StrList *names)
{
    smap_free(&app->folded_groups);
    smap_init(&app->folded_groups);
    if (names) {
        for (size_t i = 0; i < names->n; i++) smap_set(&app->folded_groups, names->v[i], smap_val_i(1));
    }
    size_t it = 0;
    const char *title;
    SmapVal v;
    while (smap_next(&app->frame_groups, &it, &title, &v))
        fold_group_set_folded(v.p, smap_get(&app->folded_groups, title, NULL), false);
    if (app->frame_flow) wrap_flow_request_layout(app->frame_flow);
    app_output_sync_fold(app); /* the Output pane's fold is in the same set (app_output.c) */
}

/* ---- Free hook ---- */

void app_dock_free(App *app)
{
    app_close_move_preview(app);
    tkc_after_cancel(app->tk, &app->play_after_id);
    tkc_after_cancel(app->tk, &app->live_after_id);
    app->is_playing = false;
    VEC_FREE(&app->strip_states);
}
