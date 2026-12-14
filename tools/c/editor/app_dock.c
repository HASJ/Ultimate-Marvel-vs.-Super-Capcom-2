/* app_dock: the animation player, the timeline strip, the frame fields, the folded groups, the move timeline,
 * state duration scaling and the live [C]/[M] readout (tools/move_editor/app.py:177-190, 1751-1883, 2716-2853,
 * 2927-3383, 5672-5686). The readout's [M] row shows Try This Move's row on the unsaved data when app_try.c
 * has one for the move (app_try_row), labelled "[M] unsaved data" in the accent colour (app_try_mark).
 *
 * The button "..." beside the Look group's Sprite field opens the Sprites workspace (app_sprites.c) on the frame's sprite;
 * a sprite picked there is set through that same field.
 *
 * Where it differs from app.py, and why:
 * - app_current_frames returns a malloc'ed CGFrame ** array the caller frees (Python returns a new list);
 *   app_current_invuln_spans returns a malloc'ed flat (start, end) pair array (2 * n ints, NULL for empty);
 * - the numeric frame spinboxes get no -command at creation: app_wire installs it (same runtime behaviour, since
 *   Python's _wire_field overwrites -command right after creation);
 * - where Python would raise on an unreadable Tk variable (IntVar/BooleanVar/DoubleVar), an out-of-range frame index
 *   or an editor_data error, C reports it (app_report_error: the status line, the Output pane and stderr) and returns
 *   without running later statements;
 *   where such a chain crosses a declared void function of another file, C stops at that boundary;
 * - app_flush_live_readout catches "tk: ..." dies from app_refresh_live_readout with a local util_die_hook (Python's
 *   except tk.TclError: pass); app_sync_frame_to_ui resets suppress_callbacks under a local util_die_hook before
 *   re-raising (Python's try/finally);
 * - app_refresh_move_timeline destroys old state buttons with tkc_destroy so their Tk commands are removed at once
 *   instead of accumulating until tkc_free, and cuts labels past 22 UTF-8 code points to 21 plus U+2026;
 * - the frame strip is drawn again when a <Configure> changes its width (the user's ruling of 2026-11-28 on start-up
 *   drawing): Python draws it while it is still 1x1, so 200 px wide, and a click misses the frame drawn there;
 * - the frame strip gives every step block at least 14 px (app_timeline_layout: blocks keep their share of the width, a
 *   narrow one takes 14 px and the others share the rest, and the strip is wider than the canvas only when the blocks
 *   do not fit even so), scrolls sideways (scrollbar shown only then, wheel and Shift+wheel, the cursor's block is kept
 *   in view by app_refresh_timeline) and takes Left / Right (previous / next frame, as the buttons) and Ctrl+Left /
 *   Ctrl+Right (first step of the previous / next state) while it has the focus; the click maps canvasx through the
 *   same layout;
 * - the Move Timeline & Chained States panel is built here into the "Move Timeline" tab that app_build_inspector made
 *   in the Move Property Summary notebook (app->move_timeline_parent); the player has the whole dock;
 * - app_dock_free cancels play_after_id and live_after_id (both no-ops once tkc_free has cleared the slots);
 * - app_advance_ticks treats a negative current_frame_idx as out of range, where Python's frs[idx] would wrap; no
 *   code path sets a negative index while frames exist;
 * - the frame strip is a selection (stage 1 of Strip Selection; none of it is in app.py): a band of brackets above the
 *   blocks (startup, each active run, recovery of each attack state, from state_timing, the timing line's own
 *   computation: app_strip_brackets), a range of blocks beside the cursor (plain click, Shift+click, a bracket click,
 *   Shift+Left / Shift+Right; reset by a character load, a move pick and a change of the strip's blocks) marked under
 *   the blocks, a dot on the blocks that share the cursor frame's FrameBox, a right-click menu (Duplicate Frame, Delete
 *   Frame, Copy Boxes, Paste Boxes and the switch Edit Selected Frames Together of app_group_edit.c:
 *   app_strip_context), Copy Boxes / Paste Boxes (the range made to name the copied
 *   FrameBox, one undo step) and scrubbing with the left button held. The shot row's strip has none of it. */
#include "app.h"

#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "editor_data.h"
#include "field_bits.h"
#include "fold_group.h"
#include "frame_data.h"
#include "keymap.h"
#include "pyfloat.h"
#include "util.h"

static const int64_t FRAME_TYPE_SPAWN = 0x80; /* app.py:181 */

/* The frame strip: its height, and the narrowest a step block is drawn (the duration number fits from 16 px, the
 * scroll unit is one such block). A frame strip has the band of brackets above its blocks (STRIP_BAND_H px) and the
 * selection mark under them (STRIP_SEL_H px); a shot row's strip uses the whole height for its blocks. */
#define TIMELINE_H 50
#define TIMELINE_H_S "50"
enum { STRIP_BAND_H = 13, STRIP_SEL_H = 4 };
static const double TIMELINE_MIN_PX = 14.0;

/* ---- small helpers ---- */

static int64_t signed_byte_view(int64_t v)
{
    return v < 128 ? v : v - 256;
}

static bool read_intvar(App *app, const char *var, int64_t *out)
{
    if (app_intvar_get(app->tk, var, out)) return true;
    app_report_error(app, "Expected a number but got \"%s\"", tkc_var_get(app->tk, var));
    return false;
}

static bool read_boolvar(App *app, const char *var, bool *out)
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

static bool read_doublevar(App *app, const char *var, double *out)
{
    if (tkc_var_get_double(app->tk, var, out)) return true;
    app_report_error(app, "Expected a number but got \"%s\"", tkc_var_get(app->tk, var));
    return false;
}

static void fmt_pyfloat(char buf[64], double v)
{
    char *s = pyfloat_repr(v);
    snprintf(buf, 64, "%s", s);
    free(s);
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

static char *join_props(const StrList *list)
{
    char *joined = list->n ? strlist_join(list, ", ") : util_xstrdup("");
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Props: %s", joined[0] ? joined : "-");
    free(joined);
    return sb_take(&sb);
}

/* ---- forward declarations for static callbacks ---- */

static void prev_tick(App *app);
static void play_step(void *ctx);
static void scale_current_state_duration(App *app, double mult, int delta);
static void jump_to_flag1_atck(App *app);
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
    prev_tick(ctx);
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
    jump_to_flag1_atck(ctx);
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

static void cb_flush_live(void *ctx)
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
    if (!read_boolvar(c->app, c->app->var_sync_action_hit, &sync)) return;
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
        if (r == 1) app->live_m_label = row_lbl; /* app_try_mark: "[M] unsaved data" for a tried row */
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
    app_build_try_bar(app, live, "5"); /* Try This Move and its "Against" (app_try.c) */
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

/* ---- Live [C]omputed vs [M]easured readout (app.py:2716-2780) ---- */

void app_schedule_live_readout(App *app)
{
    tkc_after_cancel(app->tk, &app->live_after_id);
    tkc_after(app->tk, &app->live_after_id, APP_LIVE_DEBOUNCE_MS, cb_flush_live, app);
    app_close_move_preview(app);
    app_move_preview_summary(app, NULL);
}

static _Thread_local jmp_buf *flush_jump;
static _Thread_local void (*flush_old_hook)(const char *);

/* The Python catches only tk.TclError (a Tk call that fails, "tk: ..." here); any other error goes on to the caller's
 * hook as the Python's exception would. */
static void flush_die(const char *msg)
{
    if (!util_startswith(msg, "tk: ")) {
        util_die_hook = flush_old_hook;
        util_die("%s", msg);
    }
    longjmp(*flush_jump, 1);
}

void app_flush_live_readout(App *app)
{
    tkc_after_cancel(app->tk, &app->live_after_id);
    void (*old_hook)(const char *) = util_die_hook;
    void (*old_old_hook)(const char *) = flush_old_hook;
    jmp_buf *old_jump = flush_jump;
    jmp_buf here;
    flush_jump = &here;
    flush_old_hook = old_hook;
    util_die_hook = flush_die;
    if (setjmp(here) == 0) app_refresh_live_readout(app);
    util_die_hook = old_hook;
    flush_jump = old_jump;
    flush_old_hook = old_old_hook;
}

void app_refresh_live_readout(App *app)
{
    if (app->live_c) {
        gen_row_free(app->live_c);
        free(app->live_c);
        app->live_c = NULL;
    }
    app->live_m = NULL;
    app->live_outcome_diff = false;
    memset(app->live_diff, 0, sizeof app->live_diff);

    const char *c_vals[5] = {"-", "-", "-", "-", "-"};
    char m_bufs[5][64];
    bool has_m_vals = false;
    for (int i = 0; i < 5; i++) snprintf(m_bufs[i], sizeof m_bufs[i], "-");

    char *props_txt = util_xstrdup("");
    char *measured_txt = util_xstrdup("");
    char *recipe_txt = util_xstrdup("");
    const GenMeasured *tried = NULL;

    const EdMove *em = app->current_editor_move;
    if (!em || !app->char_data) {
        free(props_txt);
        props_txt = util_xstrdup("No move selected");
    } else if (!em->row) {
        free(props_txt);
        props_txt = join_props(&em->props);
        free(measured_txt);
        measured_txt = util_xstrdup("Assist entry: no frame data row of its own");
    } else {
        FdPlDatCharData pl;
        editor_data_pl_data_from_char(app->char_data, &pl);
        char *err = NULL;
        const FdI64Map *ref = editor_data_ref_damage(app->repo_root, &err);
        if (!ref) {
            app_report_error(app, "Live readout not updated: %s", err ? err : "the reference damage could not be read");
            free(err);
            frame_data_free(&pl);
            free(props_txt);
            free(measured_txt);
            free(recipe_txt);
            return;
        }
        GenRow *row = util_xcalloc(1, sizeof *row);
        if (!editor_data_live_row(app->repo_root, &pl, em, ref, &app->bounce_rules, row, &err)) {
            app_report_error(app, "Live readout not updated: %s", err ? err : "the move's row could not be computed");
            free(err);
            free(row);
            frame_data_free(&pl);
            free(props_txt);
            free(measured_txt);
            free(recipe_txt);
            return;
        }
        app->live_c = row;
        c_vals[0] = row->st ? row->st : "-";
        c_vals[1] = row->act ? row->act : "-";
        c_vals[2] = row->rec ? row->rec : "-";
        c_vals[3] = row->hit ? row->hit : "-";
        c_vals[4] = row->blk ? row->blk : "-";

        free(props_txt);
        props_txt = join_props(&row->props);

        const char *setup = (row->setup && *row->setup) ? row->setup : "-";
        const char *inp = (row->measure_input && *row->measure_input)
                              ? row->measure_input
                              : ((row->input && *row->input) ? row->input : "-");
        const char *guard = row->guard ? row->guard : "";
        StrBuf rsb;
        sb_init(&rsb);
        sb_printf(&rsb, "Measure: setup=%s  input=%s  guard=%s", setup, inp, guard);
        free(recipe_txt);
        recipe_txt = sb_take(&rsb);

        const EdMeasuredTable *mt = editor_data_load_measured(app->repo_root);
        const GenMeasured *meas = editor_data_measured_get(mt, app->char_id, em->move_id ? em->move_id : "");
        tried = app_try_row(app, em); /* Try This Move's row on the unsaved data, shown in place of the stored one */
        if (tried) meas = tried;
        app->live_m = meas;
        const char *mtag = tried ? "[M] unsaved data:" : "[M]";

        StrBuf msb;
        sb_init(&msb);
        if (!meas) {
            sb_puts(&msb, "[M] not measured");
        } else if (strcmp(meas->status, "OK") != 0) {
            sb_printf(&msb, "%s %s", mtag, meas->status);
            if (meas->note && *meas->note) sb_printf(&msb, " (%s)", meas->note);
        } else {
            PyJson *fallback = NULL;
            const PyJson *comp = row->computed;
            if (!comp || pyjson_type(comp) != PYJSON_OBJECT || !pyjson_obj_len(comp)) {
                fallback = pyjson_new_object();
                for (int i = 0; i < 5; i++) pyjson_obj_set(fallback, APP_LIVE_COLS[i], pyjson_new_cstr(c_vals[i]));
                comp = fallback;
            }
            PyJson *mv = editor_data_measured_page_values(meas, comp);
            pyjson_free(fallback);
            has_m_vals = true;
            bool any_diff = false;
            for (int i = 0; i < 5; i++) {
                const PyJson *jv = pyjson_obj_get(mv, APP_LIVE_COLS[i]);
                const char *s = (jv && pyjson_type(jv) == PYJSON_STRING) ? pyjson_get_str(jv) : "-";
                snprintf(m_bufs[i], sizeof m_bufs[i], "%s", s);
                if (strcmp(m_bufs[i], c_vals[i]) != 0) {
                    app->live_diff[i] = true;
                    any_diff = true;
                }
            }
            pyjson_free(mv);
            sb_printf(&msb, "%s OK", mtag);
            if (meas->note && *meas->note) sb_printf(&msb, " (%s)", meas->note);
            if (any_diff) {
                sb_puts(&msb, "  differs: ");
                bool first_d = true;
                for (int i = 0; i < 5; i++) {
                    if (!app->live_diff[i]) continue;
                    if (!first_d) sb_puts(&msb, ", ");
                    sb_puts(&msb, APP_LIVE_COLS[i]);
                    first_d = false;
                }
            } else {
                sb_puts(&msb, "  matches [C]");
            }
            /* the measured outcome against an opponent in the air and against one lying down, beside what the data
               on show gives for the same: a difference marks the line (the warning colour) */
            const char *const got[2] = {meas->air, meas->down};
            static const char *const versus[2] = {"vs air", "vs downed"};
            for (int k = 0; k < 2; k++) {
                if (!got[k] || !*got[k] || !strcmp(got[k], "-")) continue;
                const char *want = editor_data_live_outcome(app->repo_root, &pl, em, ref, &app->bounce_rules, k == 1);
                sb_printf(&msb, "  %s: %s", versus[k], got[k]);
                if (want && strcmp(want, got[k])) {
                    sb_printf(&msb, " (the data gives %s)", want);
                    app->live_outcome_diff = true;
                }
            }
        }
        frame_data_free(&pl);
        free(measured_txt);
        measured_txt = sb_take(&msb);
    }

    const char *def_bg = app->live_default_bg ? app->live_default_bg : theme_c(app->theme, "field_bg");
    const char *diff_fg = theme_c(app->theme, "diff_fg");
    const char *field_fg = theme_c(app->theme, "field_fg");
    for (int i = 0; i < 5; i++) {
        bool bad = app->live_diff[i];
        const char *bg = bad ? APP_LIVE_DIFF_BG : def_bg;
        const char *fg = bad ? diff_fg : field_fg;
        if (app->live_cells[0][i])
            TKC(app->tk, app->live_cells[0][i], "configure", "-text", c_vals[i], "-bg", bg, "-fg", fg);
        if (app->live_cells[1][i])
            TKC(app->tk, app->live_cells[1][i], "configure", "-text", has_m_vals ? m_bufs[i] : "-", "-bg", bg, "-fg",
                fg);
    }
    if (app->live_measured_label)
        TKC(app->tk, app->live_measured_label, "configure", "-foreground",
            app->live_outcome_diff ? theme_c(app->theme, "warn") : "");
    app_try_mark(app, tried != NULL);

    tkc_var_set(app->tk, app->var_live_props, props_txt);
    tkc_var_set(app->tk, app->var_live_measured, measured_txt);
    tkc_var_set(app->tk, app->var_live_recipe, recipe_txt);
    app_move_preview_summary(app, app->live_c);
    free(props_txt);
    free(measured_txt);
    free(recipe_txt);
}

/* ---- Move timeline & state duration scaling (app.py:2781-2852) ---- */

/* ---- Current frame, durations, timing summary, invuln (app.py:2927-2980) ---- */

/* A group table of the character names this sequence. */
static bool seq_in_a_table(const CharSourceData *cd, const char *name)
{
    for (size_t g = 0; g < cd->char_tbl.n; g++) {
        SmapVal tv;
        if (!smap_get(&cd->group_tables, cd->char_tbl.v[g], &tv) || !tv.p) continue;
        const StrList *t = tv.p;
        for (size_t k = 0; k < t->n; k++)
            if (!strcmp(t->v[k], name)) return true;
    }
    return false;
}

/* The declarations one animation plays, first one first. The game reads a sequence's frames on through the memory
 * after it until an END_OF_DATA frame, so an animation split over adjacent declarations (Strider's pl05_super_00, whose
 * last frame has no END_OF_DATA, then pl05_super_00_loop) walks into the next one, as frame_data_from_char_data does.
 * The walk goes on while the declarations so far have no END_OF_DATA frame and no CG_NEXT, and the next declaration is
 * a sequence (not a table) that no group table names and that starts with a frame of the same kind (an EF_FRAME and a
 * CG_FRAME have records of different sizes, so one never runs on into the other). A regular sequence is itself. */
static void anim_seqs(const CharSourceData *cd, CharSequence *first, CharSequence ***out, size_t *n)
{
    VEC(CharSequence *) chain = {0};
    VEC_PUSH(&chain, first);
    size_t at = SIZE_MAX;
    for (CharSequence *s = first; s;) {
        bool open = s->items.n > 0, is_ef = false;
        for (size_t k = 0; k < s->items.n && open; k++) {
            const SeqItem *it = &s->items.v[k];
            open = it->kind == SEQ_ITEM_FRAME && !(it->frame.end & CONST_END_OF_DATA);
            is_ef = it->frame.is_ef;
        }
        CharSequence *next = NULL;
        if (open && cd) {
            if (at == SIZE_MAX) { /* where the first declaration is */
                for (size_t i = 0; i < cd->decl_order.n && at == SIZE_MAX; i++) {
                    SmapVal v;
                    if (!cd->decl_order.v[i].is_tbl && smap_get(&cd->sequences, cd->decl_order.v[i].name, &v) &&
                        v.p == first)
                        at = i;
                }
            }
            if (at != SIZE_MAX && at + 1 < cd->decl_order.n && !cd->decl_order.v[at + 1].is_tbl) {
                const char *name = cd->decl_order.v[at + 1].name;
                SmapVal v;
                if (smap_get(&cd->sequences, name, &v) && v.p && !seq_in_a_table(cd, name)) {
                    CharSequence *c = v.p;
                    if (c->items.n && c->items.v[0].kind == SEQ_ITEM_FRAME && c->items.v[0].frame.is_ef == is_ef)
                        next = c;
                }
            }
            if (next) at++;
        }
        if (next) VEC_PUSH(&chain, next);
        s = next;
    }
    *out = chain.v;
    *n = chain.n;
}

/* ---- The animation strip ----
 * A move made of several animation states shows them as one strip, in play order. app->strip_states holds the states
 * (group, anim); empty means the one state current_seq names. current_frame_idx counts over the whole strip and
 * current_action / current_seq follow the cursor (strip_sync_cursor). */

typedef struct {
    const ActionEntry *act;
    CharSequence *seq;
    size_t first, nframes; /* the flat index of the state's first frame and its frame count, split declarations included */
} StripPart;

static const ActionEntry *dock_find_action(const App *app, int64_t group, int64_t anim)
{
    if (!app->char_data) return NULL;
    for (size_t i = 0; i < app->char_data->actions.n; i++) {
        const ActionEntry *a = &app->char_data->actions.v[i];
        if (a->group == group && a->anim_idx == anim) return a;
    }
    return NULL;
}

static CharSequence *dock_find_seq(const App *app, const char *name)
{
    SmapVal v;
    if (!app->char_data || !name || !smap_get(&app->char_data->sequences, name, &v)) return NULL;
    return v.p;
}

typedef VEC(CharSequence *) SeqPtrs;
typedef VEC(StripPart) StripParts;

CGFrame **app_anim_frames(const App *app, int64_t group, int64_t anim, size_t *n)
{
    *n = 0;
    const ActionEntry *act = dock_find_action(app, group, anim);
    CharSequence *seq = act ? dock_find_seq(app, act->seq_name) : NULL;
    if (!seq) return NULL;
    CharSequence **chain;
    size_t nc;
    anim_seqs(app->char_data, seq, &chain, &nc);
    VEC(CGFrame *) out = {0};
    for (size_t i = 0; i < nc; i++) {
        size_t nf = 0;
        CGFrame **frs = c_data_seq_frames(chain[i], &nf);
        for (size_t f = 0; f < nf; f++) VEC_PUSH(&out, frs[f]);
        free(frs);
    }
    free(chain);
    *n = out.n;
    return out.v;
}

/* Appends one state: its anim_seqs chain to `all` and its part to `parts`. */
static void strip_add_part(const App *app, SeqPtrs *all, StripParts *parts, size_t *first, const ActionEntry *act,
                           CharSequence *seq)
{
    CharSequence **chain;
    size_t nc;
    anim_seqs(app->char_data, seq, &chain, &nc);
    size_t nf = 0;
    for (size_t i = 0; i < nc; i++) {
        VEC_PUSH(all, chain[i]);
        for (size_t j = 0; j < chain[i]->items.n; j++)
            if (chain[i]->items.v[j].kind == SEQ_ITEM_FRAME) nf++;
    }
    free(chain);
    StripPart p = {act, seq, *first, nf};
    VEC_PUSH(parts, p);
    *first += nf;
}

/* The declarations of the strip in order, flat, and each state's part of the frames. With no strip that is the chain of
 * current_seq. A strip that no longer holds current_seq (a caller set it by hand) is not used. `parts` may be NULL;
 * free what comes back. */
static void strip_seqs(const App *app, CharSequence ***seqs, size_t *ns, StripPart **parts, size_t *np)
{
    SeqPtrs all = {0};
    StripParts ps = {0};
    size_t first = 0;
    if (app->current_seq) {
        bool use = false;
        for (size_t i = 0; i < app->strip_states.n && !use; i++) {
            const ActionEntry *a = dock_find_action(app, app->strip_states.v[i].group, app->strip_states.v[i].anim);
            use = a && dock_find_seq(app, a->seq_name) == app->current_seq;
        }
        if (use) {
            for (size_t i = 0; i < app->strip_states.n; i++) {
                const ActionEntry *a = dock_find_action(app, app->strip_states.v[i].group, app->strip_states.v[i].anim);
                CharSequence *s = a ? dock_find_seq(app, a->seq_name) : NULL;
                if (s) strip_add_part(app, &all, &ps, &first, a, s);
            }
        } else {
            strip_add_part(app, &all, &ps, &first, app->current_action, app->current_seq);
        }
    }
    *seqs = all.v;
    *ns = all.n;
    if (parts) {
        *parts = ps.v;
        *np = ps.n;
    } else {
        VEC_FREE(&ps);
    }
}

/* The part that holds frame idx (clamped into the strip); np when there is none. */
static size_t strip_part_at(const StripPart *parts, size_t np, int64_t idx)
{
    size_t total = 0;
    for (size_t i = 0; i < np; i++) total += parts[i].nframes;
    if (!total) return np;
    if (idx < 0) idx = 0;
    if (idx >= (int64_t)total) idx = (int64_t)total - 1;
    for (size_t i = 0; i < np; i++)
        if (parts[i].nframes && (size_t)idx >= parts[i].first && (size_t)idx < parts[i].first + parts[i].nframes) return i;
    return np;
}

CGFrame **app_current_frames(const App *app, size_t *n)
{
    *n = 0;
    if (!app->current_seq) return NULL;
    CharSequence **seqs;
    size_t ns;
    strip_seqs(app, &seqs, &ns, NULL, NULL);
    size_t cap = 0;
    for (size_t i = 0; i < ns; i++) cap += seqs[i]->items.n;
    CGFrame **out = util_xmalloc((cap + 1) * sizeof *out);
    size_t k = 0;
    for (size_t i = 0; i < ns; i++)
        for (size_t j = 0; j < seqs[i]->items.n; j++)
            if (seqs[i]->items.v[j].kind == SEQ_ITEM_FRAME) out[k++] = &seqs[i]->items.v[j].frame;
    free(seqs);
    *n = k;
    return out;
}

CGFrame **app_state_frames(const App *app, size_t *n)
{
    *n = 0;
    if (!app->current_seq) return NULL;
    size_t nf = 0;
    CGFrame **all = app_current_frames(app, &nf);
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    size_t at = strip_part_at(parts, np, app->current_frame_idx);
    CGFrame **out = util_xmalloc((nf + 1) * sizeof *out);
    size_t k = 0;
    if (at < np)
        for (size_t i = 0; i < parts[at].nframes && parts[at].first + i < nf; i++) out[k++] = all[parts[at].first + i];
    free(parts);
    free(all);
    *n = k;
    return out;
}

int64_t app_current_state_first_frame(const App *app)
{
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    size_t at = strip_part_at(parts, np, app->current_frame_idx);
    int64_t first = at < np ? (int64_t)parts[at].first : 0;
    free(parts);
    return first;
}

bool app_strip_frame_step(const App *app, int64_t idx, int64_t *group, int64_t *anim, int *step, int *nth)
{
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    size_t total = 0;
    for (size_t i = 0; i < np; i++) total += parts[i].nframes;
    size_t at = idx >= 0 && (size_t)idx < total ? strip_part_at(parts, np, idx) : np;
    bool ok = at < np && parts[at].act;
    if (ok) {
        *group = parts[at].act->group;
        *anim = parts[at].act->anim_idx;
        *step = (int)((size_t)idx - parts[at].first) + 1;
        *nth = 0;
        for (size_t i = 0; i < at; i++)
            if (parts[i].act && parts[i].act->group == *group && parts[i].act->anim_idx == *anim &&
                parts[i].nframes >= (size_t)*step)
                (*nth)++;
    }
    free(parts);
    return ok;
}

int64_t app_action_first_frame(const App *app)
{
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    int64_t first = 0;
    for (size_t i = 0; i < np; i++)
        if (parts[i].act == app->current_action) {
            first = (int64_t)parts[i].first;
            break;
        }
    free(parts);
    return first;
}

/* ---- Strip Selection: a range of the strip's blocks beside the cursor (app.h) ---- */

/* What a range is made on: the character's data, the strip's first declaration and the strip's frame count. */
static void sel_sig(const App *app, const void **data, const void **seq, size_t *n)
{
    CharSequence **seqs;
    size_t ns, nf = 0;
    strip_seqs(app, &seqs, &ns, NULL, NULL);
    for (size_t i = 0; i < ns; i++)
        for (size_t j = 0; j < seqs[i]->items.n; j++)
            if (seqs[i]->items.v[j].kind == SEQ_ITEM_FRAME) nf++;
    *data = app->char_data;
    *seq = ns ? seqs[0] : NULL;
    *n = nf;
    free(seqs);
}

static int64_t clamp_idx(int64_t i, size_t n)
{
    if (!n || i < 0) return 0;
    return i >= (int64_t)n ? (int64_t)n - 1 : i;
}

/* The range as it stands: first and last, -1 with no frames; the cursor's block alone on another strip. *valid: the
 * range is the one made on this strip. */
static void sel_bounds(const App *app, int64_t *first, int64_t *last, bool *valid, size_t *n_out)
{
    const void *data, *seq;
    size_t n;
    sel_sig(app, &data, &seq, &n);
    bool ok = n && data == app->strip_sel_sig_data && seq == app->strip_sel_sig_seq && n == app->strip_sel_sig_n &&
              app->char_id == app->strip_sel_sig_char;
    if (valid) *valid = ok;
    if (n_out) *n_out = n;
    if (!n) {
        *first = *last = -1;
        return;
    }
    int64_t a = ok ? clamp_idx(app->strip_sel_anchor, n) : clamp_idx(app->current_frame_idx, n);
    int64_t e = ok ? clamp_idx(app->strip_sel_end, n) : a;
    *first = a < e ? a : e;
    *last = a < e ? e : a;
}

int64_t app_strip_sel_first(const App *app)
{
    int64_t f, l;
    sel_bounds(app, &f, &l, NULL, NULL);
    return f;
}

int64_t app_strip_sel_last(const App *app)
{
    int64_t f, l;
    sel_bounds(app, &f, &l, NULL, NULL);
    return l;
}

size_t app_strip_sel_count(const App *app)
{
    int64_t f, l;
    sel_bounds(app, &f, &l, NULL, NULL);
    return f < 0 ? 0 : (size_t)(l - f + 1);
}

bool app_strip_sel_has(const App *app, int64_t idx)
{
    int64_t f, l;
    sel_bounds(app, &f, &l, NULL, NULL);
    return f >= 0 && idx >= f && idx <= l;
}

void app_strip_select(App *app, int64_t anchor, int64_t end)
{
    const void *data, *seq;
    size_t n;
    sel_sig(app, &data, &seq, &n);
    app->strip_sel_sig_data = data;
    app->strip_sel_sig_seq = seq;
    app->strip_sel_sig_n = n;
    app->strip_sel_sig_char = app->char_id;
    app->strip_sel_anchor = clamp_idx(anchor, n);
    app->strip_sel_end = clamp_idx(end, n);
}

void app_strip_sel_reset(App *app)
{
    app_strip_select(app, app->current_frame_idx, app->current_frame_idx);
}

/* The anchor the next Shift gesture extends from: the range's own on this strip, else the cursor's block. */
static int64_t sel_anchor(const App *app)
{
    int64_t f, l;
    bool valid = false;
    size_t n = 0;
    sel_bounds(app, &f, &l, &valid, &n);
    return valid ? clamp_idx(app->strip_sel_anchor, n) : clamp_idx(app->current_frame_idx, n);
}

size_t app_strip_box_uses(App *app, int64_t fb_idx, size_t *outside)
{
    if (outside) *outside = 0;
    if (!app->char_data) return 0;
    CDataBoxUses uses = c_data_frame_box_uses(app->char_data, fb_idx);
    if (outside) {
        size_t n = 0;
        CGFrame **frs = app_current_frames(app, &n);
        int64_t f, l;
        sel_bounds(app, &f, &l, NULL, NULL);
        for (size_t u = 0; u < uses.n; u++) {
            const CGFrame *fr = &uses.v[u].seq->items.v[uses.v[u].item].frame;
            bool inside = false;
            for (int64_t i = f; i >= 0 && i <= l && (size_t)i < n && !inside; i++) inside = frs[i] == fr;
            if (!inside) (*outside)++;
        }
        free(frs);
    }
    size_t total = uses.n;
    VEC_FREE(&uses);
    return total;
}

/* current_action and current_seq become the state `act` (the one under the cursor, or the strip's first one when a move is
 * picked); what shows the state is refreshed (chips, the action box, the cancel panel, the canvas, the tree highlight): not the hit row, the
 * cursor, the move or the version. */
static void strip_follow(App *app, const ActionEntry *act, CharSequence *seq)
{
    if (!act || !seq || act == app->current_action) return;
    app->current_action = act;
    app->current_seq = seq;
    app_refresh_move_timeline(app);
    app_sync_action_choice(app);
    app_sync_cancel_to_ui(app);
    app_redraw_canvas(app);
    app_follow_tree_highlight(app);
}

/* current_action and current_seq follow the cursor: when it crosses into another state of the strip, that state is the
 * current one. */
static void strip_sync_cursor(App *app)
{
    if (!app->strip_states.n || !app->char_data) return;
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    size_t at = strip_part_at(parts, np, app->current_frame_idx);
    const ActionEntry *act = at < np ? parts[at].act : NULL;
    CharSequence *seq = at < np ? parts[at].seq : NULL;
    free(parts);
    strip_follow(app, act, seq);
}

static bool seq_in(const SeqPtrs *v, const CharSequence *s)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == s) return true;
    return false;
}

/* True when the branch of a split entry plays the state `a`. */
static bool branch_plays(App *app, const SgEntry *e, unsigned branch, const ActionEntry *a)
{
    const SgItem *b = state_groups_entry_branch(e, branch);
    for (size_t i = 0; b && i < b->n_members; i++)
        if (dock_find_action(app, b->members[i]->ref[0], b->members[i]->ref[1]) == a) return true;
    return false;
}

/* The branch of a split entry the strip shows: the chosen one (app->strip_branch) when it plays the current state, else
 * the branch that plays it (Ground first), else the chosen one or Ground. 0 for an entry that is not split. */
static unsigned strip_branch_for(App *app, const SgEntry *e)
{
    if (!state_groups_entry_split(e)) return 0;
    unsigned pref = app->strip_branch == SG_BRANCH_AIR ? SG_BRANCH_AIR : app->strip_branch == SG_BRANCH_GROUND ? SG_BRANCH_GROUND : 0;
    if (pref && branch_plays(app, e, pref, app->current_action)) return pref;
    if (branch_plays(app, e, SG_BRANCH_GROUND, app->current_action)) return SG_BRANCH_GROUND;
    if (branch_plays(app, e, SG_BRANCH_AIR, app->current_action)) return SG_BRANCH_AIR;
    return pref ? pref : SG_BRANCH_GROUND;
}

static void build_strip(App *app, bool need_current)
{
    VEC_FREE(&app->strip_states);
    const ActionEntry *cur = app->current_action;
    const SgEntry *e = app_current_tree_entry(app);
    if (!cur || !e || !app->char_data) {
        app->strip_branch = 0;
        return;
    }
    app->strip_branch = strip_branch_for(app, e);
    SgItemPtrs items = state_groups_strip_items(e, app->strip_branch);

    const McMove *mv = app->current_move;
    McStatePtrs filtered = {0};
    if (mv) {
        const char *vkey = app->current_version_key ? app->current_version_key : "*";
        filtered = move_catalog_move_states_for(mv, vkey, editor_data_move_air(mv, app->current_editor_move, NULL), false);
    }
    SeqPtrs used = {0};
    bool has_cur = false;
    for (size_t i = 0; i < items.n; i++) {
        const SgItem *it = items.v[i];
        if (mv && filtered.n) { /* a state of other versions only is left out; what is no state of the move is in every version */
            bool is_state = false, in_version = false;
            for (size_t k = 0; k < mv->states.n; k++)
                is_state = is_state || (mv->states.v[k]->group == it->ref[0] && mv->states.v[k]->anim == it->ref[1]);
            for (size_t k = 0; k < filtered.n; k++)
                in_version = in_version || (filtered.v[k]->group == it->ref[0] && filtered.v[k]->anim == it->ref[1]);
            if (is_state && !in_version) continue;
        }
        const ActionEntry *a = dock_find_action(app, it->ref[0], it->ref[1]);
        CharSequence *s = a ? dock_find_seq(app, a->seq_name) : NULL;
        if (!s) continue;
        CharSequence **chain;
        size_t nc;
        anim_seqs(app->char_data, s, &chain, &nc);
        bool seen = false;
        for (size_t k = 0; k < nc; k++) seen = seen || seq_in(&used, chain[k]);
        if (!seen) {
            for (size_t k = 0; k < nc; k++) VEC_PUSH(&used, chain[k]);
            SgRef r = {it->ref[0], it->ref[1]};
            VEC_PUSH(&app->strip_states, r);
            has_cur = has_cur || a == cur;
        }
        free(chain);
    }
    VEC_FREE(&used);
    VEC_FREE(&filtered);
    VEC_FREE(&items);
    if (need_current && !has_cur) VEC_FREE(&app->strip_states); /* the current state is not part of this entry's strip: it stands alone */
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    if (n && app->current_frame_idx >= (int64_t)n) app->current_frame_idx = (int64_t)n - 1;
    if (app->current_frame_idx < 0) app->current_frame_idx = 0;
}

/* A rebuild that changes the strip's blocks makes the range the cursor's block. */
void app_rebuild_strip(App *app)
{
    const void *d0, *s0, *d1, *s1;
    size_t n0, n1;
    sel_sig(app, &d0, &s0, &n0);
    build_strip(app, true);
    sel_sig(app, &d1, &s1, &n1);
    if (d0 != d1 || s0 != s1 || n0 != n1) app_strip_sel_reset(app);
}

/* A move pick: the range starts again on the cursor's block. */
void app_open_strip(App *app)
{
    build_strip(app, false);
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
    if (app->strip_states.n) {
        const ActionEntry *a = dock_find_action(app, app->strip_states.v[0].group, app->strip_states.v[0].anim);
        CharSequence *s = a ? dock_find_seq(app, a->seq_name) : NULL;
        if (s) strip_follow(app, a, s);
        else VEC_FREE(&app->strip_states);
    }
    app_strip_sel_reset(app);
}

/* The declaration that holds frame idx of the strip, its item index there and its frame count. */
static CharSequence *current_frame_owner(App *app, int64_t idx, size_t *item, size_t *owner_frames)
{
    if (!app->current_seq || idx < 0) return NULL;
    CharSequence **seqs;
    size_t ns;
    strip_seqs(app, &seqs, &ns, NULL, NULL);
    CharSequence *owner = NULL;
    int64_t seen = -1;
    for (size_t i = 0; i < ns && !owner; i++) {
        size_t nf = 0;
        for (size_t j = 0; j < seqs[i]->items.n; j++) {
            if (seqs[i]->items.v[j].kind != SEQ_ITEM_FRAME) continue;
            nf++;
            if (++seen == idx) {
                owner = seqs[i];
                *item = j;
            }
        }
        if (owner) *owner_frames = nf;
    }
    free(seqs);
    return owner;
}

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
            anim_seqs(app->char_data, seq_v.p, &seqs, &ns); /* a split animation counts its later declarations too */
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

/* ---- Current frame, durations, timing summary, invuln (app.py:2927-2980): app_current_frames is above ---- */

CGFrame *app_current_frame(App *app)
{
    size_t n;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n) {
        free(frs);
        return NULL;
    }
    if (app->current_frame_idx >= (int64_t)n) app->current_frame_idx = (int64_t)n - 1;
    if (app->current_frame_idx < 0) app->current_frame_idx = 0;
    CGFrame *fr = frs[app->current_frame_idx];
    free(frs);
    return fr;
}

int64_t app_frame_dur(const App *app, const CGFrame *fr)
{
    (void)app;
    return frame_data_frame_duration(fr, FRAME_DATA_HOLD_DUR, NULL);
}

static bool current_state_is_effect(const App *app)
{
    const ActionEntry *act = app->current_action;
    if (!act) return false;
    if (app->current_move) {
        for (size_t i = 0; i < app->current_move->states.n; i++) {
            const McState *st = app->current_move->states.v[i];
            if (st->group == act->group && st->anim == act->anim_idx) return st->effect;
        }
    }
    return act->group == FRAME_DATA_GROUP_EFFECT;
}

int64_t *app_current_invuln_spans(App *app, size_t *n)
{
    *n = 0;
    size_t n_frs = 0;
    CGFrame **frs = app_state_frames(app, &n_frs);
    free(frs);
    const ActionEntry *act = app->current_action;
    if (!n_frs || !act || !app->char_data || current_state_is_effect(app)) return NULL;

    FdPlDatCharData pl;
    editor_data_pl_data_from_char(app->char_data, &pl);
    FdState st = {act->group, act->anim_idx, false};
    FdSpanVec spans = {0};
    frame_data_invuln_spans(&pl, &st, 1, FRAME_DATA_HOLD_DUR, &spans);
    frame_data_free(&pl);
    if (!spans.n) {
        VEC_FREE(&spans);
        return NULL;
    }
    int64_t *out = util_xmalloc(spans.n * 2 * sizeof *out);
    for (size_t i = 0; i < spans.n; i++) {
        out[2 * i] = spans.v[i].first;
        out[2 * i + 1] = spans.v[i].last;
    }
    *n = spans.n;
    VEC_FREE(&spans);
    return out;
}

/* The timing of one state's frames as the timing line computes it (the hold sentinel at FRAME_DATA_HOLD_DUR, the ATK
 * flag alone not active); *arr gets the frames' copy the timing read (the caller frees it). */
static void state_timing(const App *app, CGFrame *const *frs, size_t n, CGFrame **arr, FdTiming *t)
{
    *arr = util_xmalloc((n ? n : 1) * sizeof **arr);
    for (size_t i = 0; i < n; i++) (*arr)[i] = *frs[i];
    const FrameBox *boxes = app->char_data ? app->char_data->frame_boxes.v : NULL;
    size_t n_boxes = app->char_data ? app->char_data->frame_boxes.n : 0;
    frame_data_compute_sequence_timing(*arr, n, boxes, n_boxes, FRAME_DATA_HOLD_DUR, false, t);
}

/* The brackets of one state of the strip, its frames at flat index `base`: the startup frames, each active run and the
 * recovery frames of the state's timing (state_timing). The rows are walked with the timing's own test for an active
 * frame; a state the timing calls no attack has none, and a walk that does not give the timing's startup, run count and
 * recovery adds none. */
static void part_brackets(const App *app, CGFrame *const *frs, size_t n, int64_t base, AppStripBrackets *out)
{
    CGFrame *arr;
    FdTiming t;
    state_timing(app, frs, n, &arr, &t);
    if (t.has_startup) {
        const FrameBox *boxes = app->char_data ? app->char_data->frame_boxes.v : NULL;
        size_t n_boxes = app->char_data ? app->char_data->frame_boxes.n : 0;
        AppStripBrackets mine = {0};
        int64_t first_act = -1, last_act = -1, startup_ticks = 0, recovery_ticks = 0;
        int runs = 0;
        bool in_run = false;
        for (size_t i = 0; i < n; i++) {
            int64_t ticks = t.rows.v[i].ticks;
            if (!ticks) continue; /* a row of no ticks is crossed: it neither starts nor ends a run */
            if (frame_data_frame_is_active(&arr[i], boxes, n_boxes, false)) {
                if (first_act < 0) first_act = (int64_t)i;
                last_act = (int64_t)i;
                if (!in_run) {
                    AppStripBracket b = {base + (int64_t)i, base + (int64_t)i, APP_BRACKET_ACTIVE, ++runs};
                    VEC_PUSH(&mine, b);
                }
                mine.v[mine.n - 1].last = base + (int64_t)i;
                in_run = true;
            } else {
                in_run = false;
            }
        }
        int64_t s_first = -1, s_last = -1, r_first = -1, r_last = -1;
        for (size_t i = 0; i < n; i++) {
            int64_t ticks = t.rows.v[i].ticks;
            if (!ticks) continue;
            if ((int64_t)i < first_act) {
                if (s_first < 0) s_first = (int64_t)i;
                s_last = (int64_t)i;
                startup_ticks += ticks;
            } else if ((int64_t)i > last_act) {
                if (r_first < 0) r_first = (int64_t)i;
                r_last = (int64_t)i;
                recovery_ticks += ticks;
            }
        }
        if (runs == t.run_count && startup_ticks == t.startup - 1 && recovery_ticks == t.recovery) {
            if (s_first >= 0) {
                AppStripBracket b = {base + s_first, base + s_last, APP_BRACKET_STARTUP, 0};
                VEC_PUSH(out, b);
            }
            for (size_t k = 0; k < mine.n; k++) VEC_PUSH(out, mine.v[k]);
            if (r_first >= 0) {
                AppStripBracket b = {base + r_first, base + r_last, APP_BRACKET_RECOVERY, 0};
                VEC_PUSH(out, b);
            }
        }
        VEC_FREE(&mine);
    }
    free(arr);
    frame_data_timing_free(&t);
}

AppStripBrackets app_strip_brackets(App *app)
{
    AppStripBrackets out = {0};
    if (!app->timeline || app_shots_row_active(app)) return out;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    for (size_t p = 0; p < np; p++)
        if (parts[p].nframes && parts[p].first + parts[p].nframes <= n)
            part_brackets(app, frs + parts[p].first, parts[p].nframes, (int64_t)parts[p].first, &out);
    free(parts);
    free(frs);
    return out;
}

static void compute_timing_summary(App *app)
{
    size_t n = 0;
    CGFrame **frs = app_state_frames(app, &n);
    if (!n) {
        free(frs);
        tkc_var_set(app->tk, app->var_timing_summary, "No frames");
        return;
    }
    CGFrame *arr;
    FdTiming t;
    state_timing(app, frs, n, &arr, &t);
    free(frs);
    free(arr);

    size_t n_spans = 0;
    int64_t *raw_spans = app_current_invuln_spans(app, &n_spans);
    FdSpan *spans = n_spans ? util_xmalloc(n_spans * sizeof *spans) : NULL;
    for (size_t i = 0; i < n_spans; i++) spans[i] = (FdSpan){raw_spans[2 * i], raw_spans[2 * i + 1]};
    free(raw_spans);
    char *inv = frame_data_invuln_label(spans, n_spans);
    free(spans);

    StrBuf sb;
    sb_init(&sb);
    if (t.has_startup) {
        if (t.active_gaps > 0) {
            sb_printf(&sb, "Startup: %lldF | Active: %lldF (%lldF hit) | Recovery: %lldF | Total: %lldF",
                      (long long)t.startup, (long long)t.active, (long long)t.active_hits, (long long)t.recovery,
                      (long long)t.total);
        } else {
            sb_printf(&sb, "Startup: %lldF | Active: %lldF | Recovery: %lldF | Total: %lldF", (long long)t.startup,
                      (long long)t.active, (long long)t.recovery, (long long)t.total);
        }
    } else {
        sb_printf(&sb, "Non-attack / Neutral | Frames: %zu | Total: %lldF", n, (long long)t.total);
    }
    if (inv && *inv) sb_printf(&sb, " | %s", inv);
    tkc_var_set(app->tk, app->var_timing_summary, sb.s);
    sb_free(&sb);
    free(inv);
    frame_data_timing_free(&t);
}

/* ---- flag1 jump button (app.py:3075-3117) ---- */

static int64_t flag1_target_atck(const App *app, const CGFrame *fr)
{
    if (!app->char_data || !fr->flag1) return -1;
    int64_t n = fr->flag1;
    if (n > 0 && (uint64_t)n < app->char_data->hit_data.n && !c_data_hit_data_is_empty(&app->char_data->hit_data.v[n]))
        return n;
    return -1;
}

static void update_flag1_button(App *app, const CGFrame *fr)
{
    if (!app->btn_flag1_jump) return;
    int64_t n = flag1_target_atck(app, fr);
    const char *base_tip = tooltip_field("fr_flag1_jump");
    if (n < 0) {
        tkc_var_set(app->tk, app->var_flag1_text, "flag1 \xe2\x86\x92 atck"); /* U+2192 */
        TKC(app->tk, app->btn_flag1_jump, "configure", "-state", "disabled");
        if (app->tip_flag1_jump) tooltip_set_text(app->tip_flag1_jump, base_tip ? base_tip : "");
        return;
    }
    bool has_known = app->current_move && app->current_move->hits.n > 0;
    bool in_known = false;
    if (has_known) {
        for (size_t i = 0; i < app->current_move->hits.n; i++) {
            if (app->current_move->hits.v[i]->atck_no == n) {
                in_known = true;
                break;
            }
        }
    }
    bool listed = !has_known || in_known;
    StrBuf txt;
    sb_init(&txt);
    sb_printf(&txt, "flag1 \xe2\x86\x92 atck 0x%02llX%s", (unsigned long long)n, listed ? "" : " (?)"); /* U+2192 */
    tkc_var_set(app->tk, app->var_flag1_text, txt.s);
    sb_free(&txt);
    TKC(app->tk, app->btn_flag1_jump, "configure", "-state", "normal");

    if (app->tip_flag1_jump) {
        if (listed) {
            tooltip_set_text(app->tip_flag1_jump, base_tip ? base_tip : "");
        } else {
            StrBuf tip;
            sb_init(&tip);
            sb_printf(&tip,
                      "%s This atck_no is not listed for the selected move: its code may add a base offset, "
                      "so check before editing.",
                      base_tip ? base_tip : "");
            tooltip_set_text(app->tip_flag1_jump, tip.s);
            sb_free(&tip);
        }
    }
}

static void jump_to_flag1_atck(App *app)
{
    CGFrame *fr = app_current_frame(app);
    if (!fr) return;
    int64_t n = flag1_target_atck(app, fr);
    if (n < 0) return;
    app_select_atck_no(app, n, true);
    StrBuf msg;
    sb_init(&msg);
    sb_printf(&msg, "Selected Hit Data 0x%02llX (%lld) named by this frame's flag1.", (unsigned long long)n,
              (long long)n);
    app_set_status(app, msg.s);
    sb_free(&msg);
}

/* ---- Frame UI sync & field apply (app.py:2982-3073) ---- */

static _Thread_local jmp_buf *sync_jump;
static _Thread_local char sync_die_msg[512];
static void sync_die(const char *msg)
{
    snprintf(sync_die_msg, sizeof sync_die_msg, "%s", msg ? msg : "");
    longjmp(*sync_jump, 1);
}

void app_sync_frame_to_ui(App *app)
{
    Tkc *tk = app->tk;
    strip_sync_cursor(app);
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    CGFrame *fr = app_current_frame(app);
    compute_timing_summary(app);
    if (!fr) {
        free(frs);
        tkc_var_set(tk, app->var_frame_status, "No animation frames");
        app_sound_refresh(app);
        return;
    }

    int64_t total_ticks = 0;
    for (size_t i = 0; i < n; i++) total_ticks += app_frame_dur(app, frs[i]);
    int64_t dur = app_frame_dur(app, fr);
    int64_t tick_pos = 0;
    for (int64_t i = 0; i < app->current_frame_idx && (size_t)i < n; i++) tick_pos += app_frame_dur(app, frs[i]);
    if (dur) tick_pos += app->current_tick_in_frame + 1;
    free(frs);

    const char *hold_note = (fr->ctr & 0xFF) == 255 ? " (HOLD)" : "";
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Step %lld/%zu (step tick %lld/%lld%s) | Total %lld/%lldF", (long long)(app->current_frame_idx + 1),
              n, (long long)(dur ? app->current_tick_in_frame + 1 : 0), (long long)dur, hold_note,
              (long long)tick_pos, (long long)total_ticks);
    tkc_var_set(tk, app->var_frame_status, sb.s);
    sb_free(&sb);

    /* Python try/finally: suppress_callbacks is always reset even if a variable write dies. */
    app->suppress_callbacks = true;
    void (*old_hook)(const char *) = util_die_hook;
    jmp_buf *old_jump = sync_jump;
    jmp_buf here;
    volatile bool died = false;
    sync_jump = &here;
    util_die_hook = sync_die;
    if (setjmp(here) == 0) {
        tkc_var_set_int(tk, app->var_fr_ctr, signed_byte_view(fr->ctr));
        tkc_var_set_int(tk, app->var_fr_spr, fr->spr);
        tkc_var_set_int(tk, app->var_fr_box, fr->box);
        tkc_var_set(tk, app->var_fr_atk, (fr->atck & CONST_ATK) ? "1" : "0");
        tkc_var_set(tk, app->var_fr_ate, (fr->atck & CONST_ATE) ? "1" : "0");
        tkc_var_set(tk, app->var_fr_ng, (fr->atck & CONST_CG_ATCK_NG) ? "1" : "0");
        tkc_var_set_int(tk, app->var_fr_flag1, fr->flag1);
        tkc_var_set_int(tk, app->var_fr_se, fr->se);
        tkc_var_set_int(tk, app->var_fr_zoom, fr->zoom);
        tkc_var_set_int(tk, app->var_fr_prio, signed_byte_view(fr->prio));
        tkc_var_set_int(tk, app->var_fr_shadow, fr->shadow);
        tkc_var_set_int(tk, app->var_fr_prm, signed_byte_view(fr->prm));
        tkc_var_set_int(tk, app->var_fr_type, signed_byte_view(fr->ftype));
        tkc_var_set(tk, app->var_fr_spawn, (fr->ftype & FRAME_TYPE_SPAWN) ? "1" : "0");
        tkc_var_set_int(tk, app->var_fr_flag2, fr->flag2);
        tkc_var_set_int(tk, app->var_fr_rival, fr->rival);
    } else {
        died = true;
    }
    util_die_hook = old_hook;
    sync_jump = old_jump;
    app->suppress_callbacks = false;
    if (died) util_die("%s", sync_die_msg);

    update_flag1_button(app, fr);
    app_sound_refresh(app);

    const FrameBox *fb = app_get_frame_box(app, fr->box);
    if (strcmp(app->selected_box_slot, "push_box") != 0 &&
        (app_get_slot_raw(app, fb, app->selected_box_slot) & CONST_BOX_MASK) == 0) {
        for (size_t i = 0; i < 7; i++) {
            if ((app_get_slot_raw(app, fb, APP_BOX_SLOT_ORDER[i]) & CONST_BOX_MASK) != 0) {
                app->selected_box_slot = APP_BOX_SLOT_ORDER[i];
                break;
            }
        }
    }
    tkc_var_set(tk, app->var_hb_slot, app->selected_box_slot);
    app_sync_hitbox_fields_to_ui(app);
}

void app_on_frame_fields_changed(App *app)
{
    if (app->suppress_callbacks) return;
    CGFrame *fr = app_current_frame(app);
    if (!fr) return;
    CGFrame next = *fr;
    int64_t v = 0;
    bool b = false;
#define FRAME_READ(field, var, lo, hi, mask) \
    do { \
        if (!read_intvar(app, app->var_fr_##var, &v)) return; \
        if (v < (lo) || v > (hi)) { \
            app_set_status(app, "Frame field out of range: " #var); \
            return; \
        } \
        next.field = v & (mask); \
    } while (0)
    FRAME_READ(ctr, ctr, -128, 255, 0xFF);
    FRAME_READ(spr, spr, INT32_MIN, INT32_MAX, -1);
    FRAME_READ(box, box, 0, 65535, 0xFFFF);
    int64_t atck = 0;
    if (!read_boolvar(app, app->var_fr_atk, &b)) return;
    if (b) atck |= CONST_ATK;
    if (!read_boolvar(app, app->var_fr_ate, &b)) return;
    if (b) atck |= CONST_ATE;
    if (!read_boolvar(app, app->var_fr_ng, &b)) return;
    if (b) atck |= CONST_CG_ATCK_NG;
    next.atck = field_bits_merge_bits(next.atck, atck, 0xE0);
    FRAME_READ(flag1, flag1, 0, 255, 0xFF);
    FRAME_READ(se, se, 0, 255, 0xFF);
    FRAME_READ(zoom, zoom, 0, 255, 0xFF);
    FRAME_READ(prio, prio, -128, 255, 0xFF);
    FRAME_READ(shadow, shadow, 0, 255, 0xFF);
    FRAME_READ(prm, prm, -128, 255, 0xFF);
    FRAME_READ(ftype, type, -128, 255, 0xFF);
    FRAME_READ(flag2, flag2, 0, 255, 0xFF);
    FRAME_READ(rival, rival, -32768, 65535, 0xFFFF);
#undef FRAME_READ

    app_push_undo(app, app_undo_frame_name(fr, &next));
    if (app->char_data) {
        while ((uint64_t)next.box >= app->char_data->frame_boxes.n) {
            FrameBox zero = {0};
            VEC_PUSH(&app->char_data->frame_boxes, zero);
        }
    }
    *fr = next;

    app->dirty_data = true;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_on_spawn_toggled(App *app)
{
    if (app->suppress_callbacks) return;
    int64_t cur_v = 0;
    if (!read_intvar(app, app->var_fr_type, &cur_v) || cur_v < -128 || cur_v > 255) return;
    bool spawn = false;
    if (!read_boolvar(app, app->var_fr_spawn, &spawn)) return;
    int64_t cur = cur_v & 0xFF;
    int64_t nw = spawn ? (cur | FRAME_TYPE_SPAWN) : (cur & ~FRAME_TYPE_SPAWN & 0xFF);
    tkc_var_set_int(app->tk, app->var_fr_type, nw < 128 ? nw : nw - 256);
    app_on_frame_fields_changed(app);
}

/* ---- Duplicate & Delete frame (app.py:3119-3168) ---- */

void app_duplicate_current_frame(App *app)
{
    if (!app->current_seq) return;
    CGFrame *fr = app_current_frame(app);
    if (!fr) return;
    size_t i = 0, owner_n = 0;
    CharSequence *owner = current_frame_owner(app, app->current_frame_idx, &i, &owner_n);
    if (!owner) return;
    app_push_undo(app, "duplicate frame");

    SeqItemVec *items = &owner->items; /* the declaration that holds the frame */
    SeqItem dup = {0};
    dup.kind = SEQ_ITEM_FRAME;
    dup.frame = items->v[i].frame;
    if (dup.frame.end & CONST_END_OF_DATA) dup.frame.end &= ~CONST_END_OF_DATA;
    VEC_PUSH(items, dup);
    memmove(&items->v[i + 1], &items->v[i], (items->n - 1 - i) * sizeof *items->v);
    items->v[i] = dup;
    app->dirty_data = true;
    app->current_frame_idx++;
    app_strip_sel_reset(app); /* the strip has another block: the range is the cursor's */
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_delete_current_frame(App *app)
{
    if (!app->current_seq) return;
    size_t i = 0, owner_n = 0;
    CharSequence *owner = current_frame_owner(app, app->current_frame_idx, &i, &owner_n);
    if (!owner) return;
    if (owner_n <= 1) { /* the frame's own declaration keeps a frame (a split animation's later part too) */
        tkc_msg_info(app->tk, NULL, "Delete Frame", "Cannot delete the only frame in a sequence.");
        return;
    }
    size_t state_n = 0;
    CGFrame **state_frs = app_state_frames(app, &state_n);
    free(state_frs);
    bool was_last = app->current_frame_idx - app_current_state_first_frame(app) == (int64_t)state_n - 1;
    app_push_undo(app, "delete frame");

    SeqItemVec *items = &owner->items;
    bool was_end = (items->v[i].frame.end & CONST_END_OF_DATA) != 0;
    memmove(&items->v[i], &items->v[i + 1], (items->n - 1 - i) * sizeof *items->v);
    items->n--;
    if (was_end) { /* the declaration's last frame ends it now */
        for (size_t j = items->n; j-- > 0;)
            if (items->v[j].kind == SEQ_ITEM_FRAME) {
                items->v[j].frame.end |= CONST_END_OF_DATA;
                break;
            }
    }
    if (was_last && app->current_frame_idx > 0) app->current_frame_idx--; /* the state's last frame went: stay in the state */
    size_t n_rem = 0;
    CGFrame **rem = app_current_frames(app, &n_rem);
    if (n_rem > 0 && app->current_frame_idx > (int64_t)n_rem - 1) app->current_frame_idx = (int64_t)n_rem - 1;
    free(rem);
    app->current_tick_in_frame = 0;
    app->dirty_data = true;
    app_strip_sel_reset(app); /* the strip has a block less: the range is the cursor's */
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

/* ---- Timeline strip drawing & click (app.py:3170-3233) ---- */

/* The widths: a block keeps its share of view_w; one narrower than min_px gets min_px and the others share the rest of
 * the view (until none is narrower); all blocks are min_px when they do not fit in view_w at all. */
void app_timeline_layout(const int64_t *durs, size_t n, double view_w, double min_px, double *edges, double *total_w)
{
    size_t nz = 0;
    for (size_t i = 0; i < n; i++)
        if (durs[i] > 0) nz++;
    bool *fixed = util_xcalloc(n ? n : 1, sizeof *fixed);
    double *wd = util_xcalloc(n ? n : 1, sizeof *wd);
    if ((double)nz * min_px >= view_w) {
        for (size_t i = 0; i < n; i++) wd[i] = durs[i] > 0 ? min_px : 0.0;
    } else {
        for (;;) {
            double free_dur = 0.0, free_w = view_w;
            for (size_t i = 0; i < n; i++) {
                if (durs[i] <= 0) continue;
                if (fixed[i]) free_w -= min_px;
                else free_dur += (double)durs[i];
            }
            bool changed = false;
            for (size_t i = 0; i < n; i++) {
                if (durs[i] <= 0) continue;
                wd[i] = fixed[i] ? min_px : (free_dur > 0.0 ? (double)durs[i] / free_dur * free_w : 0.0);
                if (!fixed[i] && wd[i] < min_px) {
                    fixed[i] = true;
                    changed = true;
                }
            }
            if (!changed) break;
        }
    }
    double x = 0.0;
    for (size_t i = 0; i < n; i++) {
        edges[i] = x;
        x += wd[i];
    }
    edges[n] = x;
    if (total_w) *total_w = x;
    free(fixed);
    free(wd);
}

size_t app_timeline_block_at(const double *edges, const int64_t *durs, size_t n, double x)
{
    for (size_t idx = 0; idx < n; idx++) {
        if (durs[idx] <= 0) continue;
        bool any_after = false;
        for (size_t j = idx + 1; j < n && !any_after; j++)
            if (durs[j] > 0) any_after = true;
        if (x < edges[idx + 1] || !any_after) return idx;
    }
    return n;
}

/* The width the blocks are laid out for: the canvas's, 200 at least (Tk reports 1 before it has sized the canvas). */
static double strip_view_w(App *app)
{
    int64_t rw = 0;
    if (app->timeline && TKC_TRY(app->tk, "winfo", "width", app->timeline)) tkc_result_int(app->tk, &rw);
    return (double)(rw > 200 ? rw : 200);
}

/* Scrolls the strip so the span [left, right] shows, with a few px around it. scroll_w is the scroll range's width. */
static void strip_reveal(App *app, double left, double right, double scroll_w)
{
    Tkc *tk = app->tk;
    if (scroll_w <= 0.0 || !TKC_TRY(tk, app->timeline, "xview")) return;
    StrList f = tkc_result_list(tk);
    double f0 = f.n == 2 ? atof(f.v[0]) : 0.0, f1 = f.n == 2 ? atof(f.v[1]) : 1.0;
    strlist_free(&f);
    double vl = f0 * scroll_w, vw = (f1 - f0) * scroll_w, vr = vl + vw;
    double want;
    if (left - 4.0 < vl) want = left - 4.0;
    else if (right + 4.0 > vr) want = right + 4.0 - vw;
    else return;
    if (want < 0.0) want = 0.0;
    char frac[64];
    fmt_pyfloat(frac, want / scroll_w);
    TKC(tk, app->timeline, "xview", "moveto", frac);
}

/* ---- the strip of a shot row (app_shots.c): one block per preview tick ---- */

/* The blocks of the selected shot row's strip, one per tick from r->first: edges (n + 1) and durs (n, all 1), malloc'ed.
 * False when no shot row is shown or it has no ticks; *kinds as app_shots_row_ticks gives it (NULL: not wanted). */
static bool shot_strip_layout(App *app, AppShotRow *r, unsigned char **kinds, int64_t **durs, double **edges, size_t *n,
                              double *total_w)
{
    if (!app_shots_row_active(app) || !app_shots_row_ticks(app, r, kinds)) return false;
    *n = (size_t)(r->last - r->first + 1);
    *durs = util_xmalloc(*n * sizeof **durs);
    *edges = util_xmalloc((*n + 1) * sizeof **edges);
    for (size_t i = 0; i < *n; i++) (*durs)[i] = 1;
    app_timeline_layout(*durs, *n, strip_view_w(app), TIMELINE_MIN_PX, *edges, total_w);
    return true;
}

/* Draws the shot row's strip: a block per tick (red when a work has an attack box on it, grey when one is alive), its
 * tick number counted from 1 as the Projectiles tab counts (on the first block, every tenth and the cursor's), the
 * cursor's block outlined and a line where the move ends. False when no shot row is
 * shown: the strip is the frames'. */
static bool refresh_shot_strip(App *app)
{
    if (!app_shots_row_active(app)) return false;
    Tkc *tk = app->tk;
    TKC(tk, app->timeline, "delete", "all");
    AppShotRow r;
    unsigned char *kinds = NULL;
    int64_t *durs = NULL;
    double *edges = NULL, total_w = 0.0;
    size_t n = 0;
    int64_t rw = 0, rh = 0;
    TKC(tk, "winfo", "width", app->timeline);
    tkc_result_int(tk, &rw);
    TKC(tk, "winfo", "height", app->timeline);
    tkc_result_int(tk, &rh);
    app->timeline_drawn_w = rw;
    if (!shot_strip_layout(app, &r, &kinds, &durs, &edges, &n, &total_w)) {
        TKC(tk, app->timeline, "configure", "-scrollregion", "0 0 0 0");
        if (app->timeline_scroll) TKC(tk, "grid", "remove", app->timeline_scroll);
        return true;
    }
    int64_t h_i = rh ? rh : TIMELINE_H;
    if (h_i < 18) h_i = 18;
    Theme *th = app->theme;
    char x0[64], y0[64], x1[64], y1[64];
    snprintf(y1, sizeof y1, "%lld", (long long)(h_i - 1));
    for (size_t i = 0; i < n; i++) {
        int32_t t = r.first + (int32_t)i;
        bool cur = t == r.cur;
        const char *col = kinds[i] == 2 ? theme_c(th, "tl_hit") : kinds[i] == 1 ? theme_c(th, "tl_idle") : theme_c(th, "tl_edge");
        fmt_pyfloat(x0, edges[i]);
        fmt_pyfloat(x1, edges[i + 1]);
        TKC(tk, app->timeline, "create", "rectangle", x0, "1", x1, y1, "-fill", col, "-outline",
            cur ? theme_c(th, "tl_cur") : theme_c(th, "tl_marker_edge"), "-width", cur ? "2" : "1", "-tags", "shot_tick");
        if ((t + 1) % 10 == 0 || cur || i == 0) {
            char lbl[16];
            snprintf(lbl, sizeof lbl, "%d", (int)t + 1); /* 1-based, as the Projectiles tab counts ticks */
            fmt_pyfloat(x0, (edges[i] + edges[i + 1]) / 2.0);
            fmt_pyfloat(y0, (double)h_i / 2.0 + 2.0);
            TKC(tk, app->timeline, "create", "text", x0, y0, "-text", lbl, "-fill", theme_c(th, "tl_text"), "-font",
                "Consolas 8", "-tags", "shot_tick_label");
        }
        if (t == r.total && i > 0) {
            snprintf(y0, sizeof y0, "%lld", (long long)h_i);
            fmt_pyfloat(x0, edges[i]);
            TKC(tk, app->timeline, "create", "line", x0, "0", x0, y0, "-fill", theme_c(th, "tl_cur"),
                "-width", "2", "-tags", "shot_move_end");
        }
    }
    bool fits = total_w <= (double)rw + 0.5;
    char region[128], sw[64];
    fmt_pyfloat(sw, fits ? (double)(rw > 2 ? rw - 2 : rw) : total_w);
    snprintf(region, sizeof region, "0 0 %s %lld", sw, (long long)h_i);
    TKC(tk, app->timeline, "configure", "-scrollregion", region);
    if (app->timeline_scroll) {
        if (fits) TKC(tk, "grid", "remove", app->timeline_scroll);
        else TKC(tk, "grid", app->timeline_scroll);
    }
    size_t ci = (size_t)(r.cur - r.first);
    if (fits) TKC(tk, app->timeline, "xview", "moveto", "0");
    else if (ci < n) strip_reveal(app, edges[ci], edges[ci + 1], total_w);
    free(kinds);
    free(durs);
    free(edges);
    return true;
}

void app_refresh_timeline(App *app)
{
    if (!app->timeline) return;
    if (refresh_shot_strip(app)) return;
    Tkc *tk = app->tk;
    TKC(tk, app->timeline, "delete", "all");
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n) {
        free(frs);
        TKC(tk, app->timeline, "configure", "-scrollregion", "0 0 0 0");
        if (app->timeline_scroll) TKC(tk, "grid", "remove", app->timeline_scroll);
        return;
    }

    int64_t rw = 0, rh = 0;
    TKC(tk, "winfo", "width", app->timeline);
    tkc_result_int(tk, &rw);
    TKC(tk, "winfo", "height", app->timeline);
    tkc_result_int(tk, &rh);
    app->timeline_drawn_w = rw;
    int64_t h_i = rh ? rh : TIMELINE_H;
    double w = strip_view_w(app);
    if (h_i < STRIP_BAND_H + STRIP_SEL_H + 18) h_i = STRIP_BAND_H + STRIP_SEL_H + 18;
    /* the blocks run from bt to bb: the band of brackets is above them, the selection mark under them */
    int64_t bt = STRIP_BAND_H + 1, bb = h_i - 1 - STRIP_SEL_H;

    int64_t *durs = util_xmalloc(n * sizeof *durs);
    double *edges = util_xmalloc((n + 1) * sizeof *edges);
    for (size_t i = 0; i < n; i++) durs[i] = app_frame_dur(app, frs[i]);
    double total_w = 0.0;
    app_timeline_layout(durs, n, w, TIMELINE_MIN_PX, edges, &total_w);

    bool show_invuln = !current_state_is_effect(app);
    Theme *th = app->theme;
    char x0[64], y0[64], x1[64], y1[64];
    char p0[64], p1[64], p2[64], p3[64], p4[64], p5[64], p6[64], p7[64];
    int64_t sel_f, sel_l;
    sel_bounds(app, &sel_f, &sel_l, NULL, NULL);
    /* the blocks whose frame names the cursor frame's FrameBox, when that row holds a box and another frame uses it */
    int64_t share_box = -1;
    {
        const CGFrame *cf = frs[clamp_idx(app->current_frame_idx, n)];
        const FrameBox *cfb = app_get_frame_box(app, cf->box);
        bool has_box = false;
        for (size_t s = 0; s < 7 && !has_box; s++)
            has_box = (app_get_slot_raw(app, cfb, APP_BOX_SLOT_ORDER[s]) & CONST_BOX_MASK) != 0;
        if (has_box && app_strip_box_uses(app, cf->box, NULL) > 1) share_box = cf->box;
    }

    for (size_t idx = 0; idx < n; idx++) {
        int64_t dur = durs[idx];
        if (!dur) continue;
        CGFrame *fr = frs[idx];
        double x = edges[idx];
        double bw = edges[idx + 1] - edges[idx];
        const FrameBox *fb = app_get_frame_box(app, fr->box);

        const char *col;
        if (app_has_attack_hitbox(fb) && !(fr->atck & CONST_ATE)) col = theme_c(th, "tl_hit");
        else if (fr->atck & CONST_ATE) col = theme_c(th, "tl_ate");
        else if (fr->atck & CONST_CG_ATCK_NG) col = theme_c(th, "tl_ng");
        else if (fr->atck & CONST_ATK) col = theme_c(th, "tl_atk");
        else col = theme_c(th, "tl_idle");

        const char *outline =
            ((int64_t)idx == app->current_frame_idx) ? theme_c(th, "tl_cur") : theme_c(th, "tl_marker_edge");
        const char *lw = ((int64_t)idx == app->current_frame_idx) ? "2" : "1";

        fmt_pyfloat(x0, x);
        fmt_pyfloat(x1, x + bw);
        snprintf(y0, sizeof y0, "%lld", (long long)bt);
        snprintf(y1, sizeof y1, "%lld", (long long)bb);
        TKC(tk, app->timeline, "create", "rectangle", x0, y0, x1, y1, "-fill", col, "-outline", outline, "-width", lw);
        if ((int64_t)idx >= sel_f && (int64_t)idx <= sel_l) { /* the selection's mark, under the block */
            fmt_pyfloat(x0, x + 1.0);
            fmt_pyfloat(x1, x + bw - 1.0);
            snprintf(y0, sizeof y0, "%lld", (long long)(bb + 1));
            snprintf(y1, sizeof y1, "%lld", (long long)(h_i - 1));
            TKC(tk, app->timeline, "create", "rectangle", x0, y0, x1, y1, "-fill", theme_c(th, "select"), "-outline",
                "", "-tags", "sel_mark");
        }

        if (fr->box == share_box) { /* this frame shares the selected box's FrameBox: a dot at its top right */
            fmt_pyfloat(x0, x + bw - 7.0);
            fmt_pyfloat(x1, x + bw - 2.0);
            snprintf(y0, sizeof y0, "%lld", (long long)(bt + 7));
            snprintf(y1, sizeof y1, "%lld", (long long)(bt + 12));
            TKC(tk, app->timeline, "create", "oval", x0, y0, x1, y1, "-fill", theme_c(th, "tl_text"), "-outline",
                theme_c(th, "tl_marker_edge"), "-tags", "share_mark");
        }

        if (bw >= 16.0) {
            char dur_s[32];
            snprintf(dur_s, sizeof dur_s, "%lld", (long long)dur);
            fmt_pyfloat(x0, x + bw / 2.0);
            fmt_pyfloat(y0, (double)(bt + bb) / 2.0 + 2.0);
            TKC(tk, app->timeline, "create", "text", x0, y0, "-text", dur_s, "-fill", theme_c(th, "tl_text"), "-font",
                "Consolas 8");
        }
        if (show_invuln && frame_data_body_free(fb)) {
            fmt_pyfloat(x0, x + 1.0);
            fmt_pyfloat(x1, x + bw - 1.0);
            snprintf(y0, sizeof y0, "%lld", (long long)(bt + 1));
            snprintf(y1, sizeof y1, "%lld", (long long)(bt + 5));
            TKC(tk, app->timeline, "create", "rectangle", x0, y0, x1, y1, "-fill", theme_c(th, "tl_invuln"),
                "-outline", "", "-tags", "invuln_bar");
        }
        if ((fb->atck_box2 & 0x8000) && (fb->atck_box2 & CONST_BOX_MASK)) {
            fmt_pyfloat(x0, x + 1.0);
            snprintf(y0, sizeof y0, "%lld", (long long)(bb - 5));
            fmt_pyfloat(x1, x + bw - 1.0);
            snprintf(y1, sizeof y1, "%lld", (long long)(bb - 1));
            TKC(tk, app->timeline, "create", "rectangle", x0, y0, x1, y1, "-fill", theme_c(th, "tl_throw"), "-outline",
                "", "-tags", "throw_bar");
        }
        if (fr->ftype & FRAME_TYPE_SPAWN) {
            double cx = x + (bw / 2.0 < 6.0 ? bw / 2.0 : 6.0);
            double cy = (double)bt + 9.0;
            fmt_pyfloat(p0, cx);
            fmt_pyfloat(p1, cy - 4.0);
            fmt_pyfloat(p2, cx + 4.0);
            fmt_pyfloat(p3, cy);
            fmt_pyfloat(p4, cx);
            fmt_pyfloat(p5, cy + 4.0);
            fmt_pyfloat(p6, cx - 4.0);
            fmt_pyfloat(p7, cy);
            TKC(tk, app->timeline, "create", "polygon", p0, p1, p2, p3, p4, p5, p6, p7, "-fill",
                theme_c(th, "tl_spawn"), "-outline", theme_c(th, "tl_marker_edge"), "-tags", "spawn_marker");
        }
    }
    /* the band: a bracket over the startup frames, each active run and the recovery, labelled when it has room */
    {
        AppStripBrackets br = app_strip_brackets(app);
        int runs_in_state = 0;
        for (size_t b = 0; b < br.n; b++) {
            const AppStripBracket *k = &br.v[b];
            if (k->first < 0 || (size_t)k->last >= n) continue;
            if (k->kind == APP_BRACKET_ACTIVE && k->run == 1) { /* how many runs this state has: "Active" or "Active 1" */
                runs_in_state = 0;
                for (size_t c = b; c < br.n && br.v[c].kind == APP_BRACKET_ACTIVE; c++) runs_in_state++;
            }
            double bx0 = edges[k->first] + 1.0, bx1 = edges[k->last + 1] - 1.0;
            if (bx1 - bx0 < 3.0) continue;
            const char *col = k->kind == APP_BRACKET_ACTIVE ? theme_c(th, "tl_hit")
                              : k->kind == APP_BRACKET_STARTUP ? theme_c(th, "tl_idle")
                                                               : theme_c(th, "tl_ate");
            char tag[48];
            snprintf(tag, sizeof tag, "band bracket bracket_%zu", b);
            fmt_pyfloat(x0, bx0);
            fmt_pyfloat(x1, bx1);
            snprintf(y0, sizeof y0, "%d", STRIP_BAND_H - 3);
            snprintf(y1, sizeof y1, "%d", STRIP_BAND_H);
            TKC(tk, app->timeline, "create", "line", x0, y1, x0, y0, x1, y0, x1, y1, "-fill", col, "-width", "2", "-tags",
                tag);
            char longer[32], shorter[16];
            if (k->kind == APP_BRACKET_ACTIVE && runs_in_state > 1) {
                snprintf(longer, sizeof longer, "Active %d", k->run);
                snprintf(shorter, sizeof shorter, "A%d", k->run);
            } else {
                snprintf(longer, sizeof longer, "%s", k->kind == APP_BRACKET_ACTIVE ? "Active"
                                                      : k->kind == APP_BRACKET_STARTUP ? "Startup"
                                                                                       : "Recovery");
                snprintf(shorter, sizeof shorter, "%c", longer[0]);
            }
            double room = bx1 - bx0; /* Consolas 7 is about 5 px a letter */
            const char *label = room >= 5.0 * (double)strlen(longer) + 4.0  ? longer
                                : room >= 5.0 * (double)strlen(shorter) + 2.0 ? shorter
                                                                              : NULL;
            if (label) {
                snprintf(tag, sizeof tag, "band bracket_label bracket_%zu", b);
                fmt_pyfloat(x0, (bx0 + bx1) / 2.0);
                snprintf(y0, sizeof y0, "%d", (STRIP_BAND_H - 3) / 2);
                TKC(tk, app->timeline, "create", "text", x0, y0, "-text", label, "-fill", theme_c(th, "fg"), "-font",
                    "Consolas 7", "-tags", tag);
            }
        }
        VEC_FREE(&br);
    }
    /* a line where one state of the strip ends and the next one starts */
    {
        CharSequence **sq;
        size_t nsq, np;
        StripPart *parts;
        strip_seqs(app, &sq, &nsq, &parts, &np);
        free(sq);
        for (size_t p = 1; p < np; p++) {
            if (!parts[p].nframes || !parts[p - 1].nframes || parts[p].first >= n) continue;
            fmt_pyfloat(x0, edges[parts[p].first]);
            snprintf(y0, sizeof y0, "%lld", (long long)(bt - 1));
            snprintf(y1, sizeof y1, "%lld", (long long)(bb + 1));
            TKC(tk, app->timeline, "create", "line", x0, y0, x0, y1, "-fill", theme_c(th, "tl_marker_edge"), "-width", "2",
                "-tags", "strip_divider");
        }
        free(parts);
    }

    /* the scroll range: the strip when it is wider than the canvas, else the canvas, so that nothing scrolls */
    bool fits = total_w <= (double)rw + 0.5;
    char region[128], sw[64];
    fmt_pyfloat(sw, fits ? (double)(rw > 2 ? rw - 2 : rw) : total_w);
    snprintf(region, sizeof region, "0 0 %s %lld", sw, (long long)h_i);
    TKC(tk, app->timeline, "configure", "-scrollregion", region);
    if (app->timeline_scroll) {
        if (fits) TKC(tk, "grid", "remove", app->timeline_scroll);
        else TKC(tk, "grid", app->timeline_scroll);
    }
    int64_t cur = app->current_frame_idx;
    if (fits) TKC(tk, app->timeline, "xview", "moveto", "0");
    else if (cur >= 0 && (size_t)cur < n) strip_reveal(app, edges[cur], edges[cur + 1], total_w);
    free(edges);
    free(durs);
    free(frs);
}

void app_on_timeline_click(App *app, double x)
{
    app_on_timeline_press(app, x, (double)STRIP_BAND_H + 2.0, false);
}

/* A press in the band on a bracket: its blocks become the range and the cursor goes to its first. False when no bracket is
 * under x (the press then goes to the block under it). */
static bool band_press(App *app, double x)
{
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    AppStripBrackets br = app_strip_brackets(app);
    if (!n || !br.n) {
        free(frs);
        VEC_FREE(&br);
        return false;
    }
    int64_t *durs = util_xmalloc(n * sizeof *durs);
    double *edges = util_xmalloc((n + 1) * sizeof *edges);
    for (size_t i = 0; i < n; i++) durs[i] = app_frame_dur(app, frs[i]);
    app_timeline_layout(durs, n, strip_view_w(app), TIMELINE_MIN_PX, edges, NULL);
    const AppStripBracket *hit = NULL;
    for (size_t b = 0; b < br.n && !hit; b++)
        if (br.v[b].first >= 0 && (size_t)br.v[b].last < n && x >= edges[br.v[b].first] &&
            x < edges[br.v[b].last + 1])
            hit = &br.v[b];
    int64_t first = hit ? hit->first : -1, last = hit ? hit->last : -1;
    free(edges);
    free(durs);
    free(frs);
    VEC_FREE(&br);
    if (!hit) return false;
    app_stop_play(app);
    app->current_frame_idx = first;
    app->current_tick_in_frame = 0;
    app_strip_select(app, first, last);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
    return true;
}

enum { PICK_PLAIN, PICK_EXTEND, PICK_SCRUB };

/* The block under x becomes the cursor's (and the tick under x); PICK_PLAIN makes the range that block, PICK_EXTEND runs
 * it from the anchor, PICK_SCRUB leaves it and redraws only when the cursor moved. A shot row's strip moves its cursor. */
static void timeline_pick(App *app, double x, int how)
{
    {
        AppShotRow r;
        int64_t *sd = NULL;
        double *se = NULL;
        size_t sn = 0;
        if (shot_strip_layout(app, &r, NULL, &sd, &se, &sn, NULL)) {
            size_t i = app_timeline_block_at(se, sd, sn, x);
            free(sd);
            free(se);
            if (i < sn && (how != PICK_SCRUB || r.first + (int32_t)i != r.cur))
                app_shots_row_move(app, SHOT_ROW_SET, r.first + (int64_t)i);
            return;
        }
    }
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n) {
        free(frs);
        return;
    }
    int64_t *durs = util_xmalloc(n * sizeof *durs);
    double *edges = util_xmalloc((n + 1) * sizeof *edges);
    for (size_t i = 0; i < n; i++) durs[i] = app_frame_dur(app, frs[i]);
    app_timeline_layout(durs, n, strip_view_w(app), TIMELINE_MIN_PX, edges, NULL);
    size_t idx = app_timeline_block_at(edges, durs, n, x);
    int64_t anchor = sel_anchor(app); /* before the cursor moves: a Shift+click extends from it */
    bool moved = false;
    if (idx < n) {
        int64_t dur = durs[idx];
        double bw = edges[idx + 1] - edges[idx];
        double diff = bw > 0.0 ? (x - edges[idx]) / bw * (double)dur : 0.0;
        int64_t tick = diff < 0.0 ? 0 : diff >= (double)dur ? dur - 1 : (int64_t)(diff + 1e-6);
        moved = app->current_frame_idx != (int64_t)idx || app->current_tick_in_frame != tick;
        app->current_frame_idx = (int64_t)idx;
        app->current_tick_in_frame = tick;
    }
    free(edges);
    free(durs);
    free(frs);
    if (idx >= n || (how == PICK_SCRUB && !moved)) return;
    if (how == PICK_SCRUB) app_stop_play(app);
    else if (how == PICK_EXTEND) app_strip_select(app, anchor, (int64_t)idx);
    else app_strip_sel_reset(app);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_on_timeline_press(App *app, double x, double y, bool extend)
{
    app->strip_scrubbing = false;
    if (y < (double)STRIP_BAND_H && !app_shots_row_active(app) && band_press(app, x)) return;
    app->strip_scrubbing = true; /* until the button is released, the cursor follows the pointer */
    timeline_pick(app, x, extend ? PICK_EXTEND : PICK_PLAIN);
}

void app_on_timeline_scrub(App *app, double x)
{
    if (app->strip_scrubbing) timeline_pick(app, x, PICK_SCRUB);
}

void app_on_timeline_release(App *app)
{
    app->strip_scrubbing = false;
}

void app_strip_sel_extend(App *app, int delta)
{
    if (app_shots_row_active(app)) return; /* the shot view is not editable: no selection */
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n) {
        free(frs);
        return;
    }
    int64_t anchor = sel_anchor(app);
    int64_t cur = clamp_idx(app->current_frame_idx, n), to = cur;
    for (int64_t i = cur + delta; i >= 0 && i < (int64_t)n; i += delta) /* the next block drawn: one with ticks */
        if (app_frame_dur(app, frs[i])) {
            to = i;
            break;
        }
    free(frs);
    app_stop_play(app);
    app->current_frame_idx = to;
    if (to != cur) app->current_tick_in_frame = 0;
    app_strip_select(app, anchor, to);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

/* ---- Copy Boxes and Paste Boxes: a frame's box reference, shared the way the game's own data shares boxes ---- */

void app_copy_boxes(App *app)
{
    if (app_shots_row_active(app)) {
        app_set_status(app, "Copy Boxes: the shot view has no frame boxes to copy.");
        return;
    }
    CGFrame *fr = app_current_frame(app);
    if (!fr || !app->char_data) return;
    app->boxes_copied = true;
    app->boxes_copy_char = app->char_id;
    app->boxes_copy_box = fr->box;
    char msg[160];
    snprintf(msg, sizeof msg,
             "Copied the boxes of frame %lld: FrameBox #%lld (Paste Boxes puts it on the selected frames).",
             (long long)(app->current_frame_idx + 1), (long long)fr->box);
    app_set_status(app, msg);
}

void app_paste_boxes(App *app)
{
    if (app_shots_row_active(app)) {
        app_set_status(app, "Paste Boxes refused: the shot view cannot be edited.");
        return;
    }
    if (!app->boxes_copied) {
        app_set_status(app, "Paste Boxes refused: nothing copied (Copy Boxes on a frame first).");
        return;
    }
    if (app->boxes_copy_char != app->char_id) {
        char msg[160];
        snprintf(msg, sizeof msg, "Paste Boxes refused: the boxes were copied from character %02X, not this one.",
                 (unsigned)app->boxes_copy_char);
        app_set_status(app, msg);
        return;
    }
    if (!app->char_data || app->boxes_copy_box < 0 || (uint64_t)app->boxes_copy_box >= app->char_data->frame_boxes.n) {
        app_set_status(app, "Paste Boxes refused: the copied FrameBox row no longer exists.");
        return;
    }
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    int64_t f, l;
    sel_bounds(app, &f, &l, NULL, NULL);
    if (f < 0 || (size_t)l >= n) {
        free(frs);
        return;
    }
    app_stop_play(app);
    app_push_undo(app, "paste boxes");
    size_t changed = 0;
    for (int64_t i = f; i <= l; i++) {
        if (frs[i]->box != app->boxes_copy_box) changed++;
        frs[i]->box = app->boxes_copy_box;
    }
    free(frs);
    app->dirty_data = true;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
    char msg[192];
    snprintf(msg, sizeof msg, "Pasted FrameBox #%lld on %lld frame%s (%zu changed; Ctrl+Z to undo).",
             (long long)app->boxes_copy_box, (long long)(l - f + 1), l > f ? "s" : "", changed);
    app_set_status(app, msg);
}

bool app_strip_context(App *app, double x, int x_root, int y_root, bool post)
{
    if (!app->strip_menu || app_shots_row_active(app)) return false; /* the shot view is not editable */
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n) {
        free(frs);
        return false;
    }
    int64_t *durs = util_xmalloc(n * sizeof *durs);
    double *edges = util_xmalloc((n + 1) * sizeof *edges);
    for (size_t i = 0; i < n; i++) durs[i] = app_frame_dur(app, frs[i]);
    app_timeline_layout(durs, n, strip_view_w(app), TIMELINE_MIN_PX, edges, NULL);
    size_t idx = app_timeline_block_at(edges, durs, n, x);
    free(edges);
    free(durs);
    free(frs);
    if (idx >= n) return false;
    bool inside = app_strip_sel_has(app, (int64_t)idx); /* the range as it stood: kept when the block is in it */
    app_stop_play(app);
    if (app->current_frame_idx != (int64_t)idx) app->current_tick_in_frame = 0;
    app->current_frame_idx = (int64_t)idx;
    if (!inside) app_strip_sel_reset(app);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
    if (post) {
        char xs[32], ys[32];
        snprintf(xs, sizeof xs, "%d", x_root);
        snprintf(ys, sizeof ys, "%d", y_root);
        TKC(app->tk, "tk_popup", app->strip_menu, xs, ys);
    }
    return true;
}

/* The keys of the focused strip: Left / Right are the Frame < / Frame > buttons (the cursor wraps); Ctrl+Left / Ctrl+Right
 * go to the first step of the previous / next state of the strip (none past the ends). The fields, the preview and the
 * status follow as for the buttons, and app_refresh_timeline scrolls the strip to the cursor. Each makes the range the
 * cursor's block (Shift+Left / Shift+Right extend it: app_strip_sel_extend). */
void app_timeline_key(App *app, int kind)
{
    if (kind >= 2 && app_shots_row_active(app)) { /* a shot row: its first or last tick */
        app_stop_play(app);
        app_shots_row_move(app, SHOT_ROW_SET, kind == 2 ? INT32_MIN : INT32_MAX);
        return;
    }
    if (kind == 0 || kind == 1) {
        if (kind == 0) app_prev_frame(app);
        else app_next_frame(app);
        if (!app_shots_row_active(app)) {
            app_strip_sel_reset(app);
            app_refresh_timeline(app);
        }
        return;
    }
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    size_t at = strip_part_at(parts, np, app->current_frame_idx);
    int64_t target = -1;
    if (at < np) {
        if (kind == 2) {
            for (size_t i = at; i-- > 0;)
                if (parts[i].nframes) {
                    target = (int64_t)parts[i].first;
                    break;
                }
        } else {
            for (size_t i = at + 1; i < np; i++)
                if (parts[i].nframes) {
                    target = (int64_t)parts[i].first;
                    break;
                }
        }
    }
    free(parts);
    if (target < 0) return;
    app_stop_play(app);
    app->current_frame_idx = target;
    app->current_tick_in_frame = 0;
    app_strip_sel_reset(app);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

/* ---- Frame stepping & playback (app.py:3235-3382) ---- */

void app_first_frame(App *app)
{
    app_stop_play(app);
    if (app_shots_row_move(app, SHOT_ROW_SET, INT32_MIN)) return;
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_last_frame(App *app)
{
    app_stop_play(app);
    if (app_shots_row_move(app, SHOT_ROW_SET, INT32_MAX)) return;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    if (!n) return;
    app->current_frame_idx = (int64_t)n - 1;
    app->current_tick_in_frame = 0;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_prev_frame(App *app)
{
    app_stop_play(app);
    if (app_shots_row_move(app, SHOT_ROW_STEP, -1)) return;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    if (!n) return;
    app->current_frame_idx = util_py_mod(app->current_frame_idx - 1, (int64_t)n);
    app->current_tick_in_frame = 0;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_next_frame(App *app)
{
    app_stop_play(app);
    if (app_shots_row_move(app, SHOT_ROW_STEP, 1)) return;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    if (!n) return;
    app->current_frame_idx = util_py_mod(app->current_frame_idx + 1, (int64_t)n);
    app->current_tick_in_frame = 0;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

static void prev_tick(App *app)
{
    app_stop_play(app);
    if (app_shots_row_move(app, SHOT_ROW_STEP, -1)) return;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n) {
        free(frs);
        return;
    }
    if (app->current_tick_in_frame > 0) {
        app->current_tick_in_frame--;
    } else {
        for (size_t k = 0; k < n; k++) {
            app->current_frame_idx = util_py_mod(app->current_frame_idx - 1, (int64_t)n);
            if (app_frame_dur(app, frs[app->current_frame_idx])) break;
        }
        int64_t d = app_frame_dur(app, frs[app->current_frame_idx]);
        app->current_tick_in_frame = d > 1 ? d - 1 : 0;
    }
    free(frs);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_next_tick(App *app)
{
    app_stop_play(app);
    app_advance_ticks(app, 1);
}

void app_advance_ticks(App *app, int64_t ticks)
{
    if (ticks > 0 && app_shots_row_move(app, SHOT_ROW_PLAY, ticks)) return;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n || ticks <= 0) {
        free(frs);
        return;
    }
    bool changed_frame = false;
    for (int64_t step = 0; step < ticks; step++) {
        bool any_dur = false;
        for (size_t i = 0; i < n && !any_dur; i++)
            if (app_frame_dur(app, frs[i])) any_dur = true;
        if (!any_dur) {
            app_stop_play(app);
            break;
        }
        if (app->current_frame_idx < 0 || (uint64_t)app->current_frame_idx >= n) {
            app_report_error(app, "Playback step skipped: frame %lld is outside the strip", (long long)app->current_frame_idx);
            free(frs);
            return;
        }
        while (!app_frame_dur(app, frs[app->current_frame_idx])) {
            if (app->current_frame_idx + 1 < (int64_t)n) {
                app->current_frame_idx++;
            } else {
                bool loop = false;
                if (!read_boolvar(app, app->var_loop, &loop)) {
                    free(frs);
                    return;
                }
                if (loop) {
                    app->current_frame_idx = 0;
                } else {
                    app_stop_play(app);
                    break;
                }
            }
            changed_frame = true;
        }
        if (!app_frame_dur(app, frs[app->current_frame_idx])) break;

        int64_t dur = app_frame_dur(app, frs[app->current_frame_idx]);
        app->current_tick_in_frame++;
        if (app->current_tick_in_frame >= dur) {
            app->current_tick_in_frame = 0;
            if (app->current_frame_idx + 1 < (int64_t)n) {
                app->current_frame_idx++;
                changed_frame = true;
            } else {
                bool loop = false;
                if (!read_boolvar(app, app->var_loop, &loop)) {
                    free(frs);
                    return;
                }
                if (loop) {
                    app->current_frame_idx = 0;
                    changed_frame = true;
                } else {
                    app->current_tick_in_frame = dur > 1 ? dur - 1 : 0;
                    app_stop_play(app);
                    break;
                }
            }
            /* Zero-duration rows are crossed in this same tick. */
            while (!app_frame_dur(app, frs[app->current_frame_idx])) {
                if (app->current_frame_idx + 1 < (int64_t)n) {
                    app->current_frame_idx++;
                } else {
                    bool loop = false;
                    if (!read_boolvar(app, app->var_loop, &loop)) {
                        free(frs);
                        return;
                    }
                    if (loop) {
                        app->current_frame_idx = 0;
                    } else {
                        app_stop_play(app);
                        break;
                    }
                }
            }
        }
    }
    free(frs);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    /* the shots drawn with the frame follow the ticks inside it (app_shots.c) */
    if (changed_frame || !app->is_playing || app_shots_follow_ticks(app)) app_redraw_canvas(app);
}

void app_toggle_play(App *app)
{
    if (app->is_playing) {
        app_stop_play(app);
        return;
    }
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    if (!n && !app_shots_row_active(app)) return;
    app->is_playing = true;
    if (app->btn_play) TKC(app->tk, app->btn_play, "configure", "-text", "Pause");
    app->tick_accum = 0.0;
    app->last_play_time = app_clock();
    play_step(app);
}

void app_stop_play(App *app)
{
    app->is_playing = false;
    tkc_after_cancel(app->tk, &app->play_after_id);
    if (app->btn_play) TKC_TRY(app->tk, app->btn_play, "configure", "-text", "Play");
}

static void play_step(void *ctx)
{
    App *app = ctx;
    if (!app->is_playing) return;
    double now = app_clock();
    double dt = now - app->last_play_time;
    if (dt < 0.001) dt = 0.001;
    if (dt > 0.1) dt = 0.1;
    app->last_play_time = now;

    double raw_speed = 0.0;
    if (!read_doublevar(app, app->var_speed, &raw_speed)) return;
    if (raw_speed == 0.0) raw_speed = 1.0;
    double speed = raw_speed > 0.01 ? raw_speed : 0.01;

    app->tick_accum += dt * 60.0 * speed;
    int64_t step = (int64_t)app->tick_accum;
    if (step >= 1) {
        app->tick_accum -= (double)step;
        app_advance_ticks(app, step);
    }
    if (app->is_playing) tkc_after(app->tk, &app->play_after_id, 16, play_step, app);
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
