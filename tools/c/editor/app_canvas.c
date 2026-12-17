/* app_canvas: the sprite and hitbox canvas, mouse dragging/panning, layers and zoom keys
 * (tools/move_editor/app.py:1324-1385, 3388-3769; key_actions.py:359-387).
 *
 * The view differs from app.py on the user's ruling of 2026-11-28 (the sprite loaded out of sight, above the top-left
 * corner: Python centres on a canvas that is still 1x1). Center View and a character load put the middle of the
 * current frame's sprite, not the axis, in the middle of the canvas (without a sprite: Python's 45% and 78%), and wait
 * for a real size when there is none. The view is then automatic until a pan by hand moves the origin: a change of
 * zoom or of 4:3 aspect (also a typed zoom, on Return or on leaving the box) centres the current sprite again, and a
 * <Configure> that changes the canvas size keeps what was centred in the middle (the axis shifts by half the change,
 * whatever frame is up). A redraw never moves the origin, so the axis stands still while frames and moves change.
 *
 * Beyond app.py: a click on the box already selected, released within 3 pixels (a drag starts past them), takes the
 * next of the fighter's boxes under the pointer in slot order, and the status line names a pick among several; a
 * text item tagged "readout" in the top-left corner shows the pointer's place in dots and the box under it, drawn
 * last by every redraw and cleared on <Leave>; the wheel zooms as the zoom keys do (zoom), a step per 120 of %D. While
 * the "Saved" switch (beside "Shots") is on, each redraw first draws the saved place of every box the frame shows elsewhere
 * now as a dashed, disabled rectangle tagged "ghost" (app_changes_draw_ghosts), under the boxes and outside
 * box_screen_rects, so no click, cycle or hover readout takes it. With a
 * range of blocks selected on the frame strip and "Edit selected frames together" on, a drag moves or resizes the
 * slot's box on every selected frame (app_group_edit.c): at its first motion the rows frames outside the range share
 * are cloned, each motion gives every selected box the change of the box on show (refused, keeping the last values,
 * when a box would leave the form's range), and the release makes it one step named for the frames.
 *
 * Without such a range a drag changes the frame on show alone (the user's ruling of 2026-12-14): with Clone Shared on
 * Edit on, its first motion clones a FrameBox that any other frame names, in another animation or in the same one (the
 * Python clones it only when another animation does), then a HitBox that another FrameBox names; the release says what
 * was cloned in the status line, and one undo removes the clones with the drag.
 *
 * Where else it differs from app.py, and why:
 * - app_get_frame_box gives a zero FrameBox of this file that the next call clears where Python makes a new one (the
 *   caller does not own it);
 * - app_set_slot_raw ignores unknown slots, which Python would set as extra FrameBox attributes;
 * - a Tk variable read that would raise TclError in Python (non-integer var_zoom, non-boolean BooleanVar) or an
 *   out-of-range table index is reported (app_report_error: status line, Output pane, stderr) and returns early along
 *   the call chain, leaving earlier work done and the window open (stopping at declared void boundaries);
 * - scaling a sprite beyond 16,777,216 pixels aborts the redraw to keep the 32-bit allocation bounded;
 * - app_redraw_canvas drops the unused rslot loop variable in the AI range loop and uses libm cos/sin for the
 *   trajectory (which may differ from CPython's in the last bit);
 * - sprite_cache maps the Python repr of (fr.spr, palette_idx, form_idx, face_right, fr.zoom, round(sx, 3),
 *   round(sy, 3)) to a malloc'ed SpriteCacheEntry (the image, its scaled origin and its size);
 *   app_clear_sprite_cache and app_canvas_free delete every Tk image through tkc_image_delete and free the entries;
 * - app_on_canvas_lpress frees any stale drag_pre_snapshot before replacing it, and app_on_canvas_lrelease frees
 *   drag_pre_snapshot if the drag did not move, frees evicted/redo snapshots and clears box_burst if it pointed to one;
 * - app_redraw_canvas, app_center_canvas and app_on_canvas_hover return early if app->canvas is NULL. */
#include "app.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "pyfloat.h"
#include "src_regions.h"

static const double CANVAS_PI = 3.14159265358979323846;

/* THROW_PROX_CANVAS_LABEL (app.py:174) */
static const char THROW_PROX_CANVAS_LABEL[] = "THROW/PROX 0x8000 (not a hitbox)";
/* ZOOM_MIN, ZOOM_MAX (key_actions.py:22) */
enum { ZOOM_MIN = 1, ZOOM_MAX = 8, CANVAS_UNDO_LIMIT = 60, SPRITE_CACHE_LIMIT = 250, SPRITE_PIXEL_LIMIT = 16777216 };

typedef struct {
    TkcImage *img;
    double rox_s;
    double roy_s;
    int width; /* of img, in canvas pixels */
    int height;
} SpriteCacheEntry;

/* ---- variable and math helpers ---- */

static bool is_tcl_bool(const char *s)
{
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r' || *s == '\v' || *s == '\f') s++;
    const char *end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\n' || end[-1] == '\r' || end[-1] == '\v' ||
                       end[-1] == '\f'))
        end--;
    size_t len = (size_t)(end - s);
    if (!len || len > 5) return false;
    char low[6];
    for (size_t i = 0; i < len; i++) low[i] = (char)((s[i] >= 'A' && s[i] <= 'Z') ? s[i] + 32 : s[i]);
    low[len] = '\0';
    return !strcmp(low, "0") || !strcmp(low, "1") || !strcmp(low, "true") || !strcmp(low, "false") ||
           !strcmp(low, "yes") || !strcmp(low, "no") || !strcmp(low, "on") || !strcmp(low, "off");
}

static bool boolvar_get(Tkc *tk, const char *var, bool *out)
{
    const char *s = tkc_var_get(tk, var);
    if (!is_tcl_bool(s)) {
        app_report_error_tk(tk, "Expected a yes/no value but got \"%s\"", s);
        return false;
    }
    *out = tkc_var_get_bool(tk, var);
    return true;
}

static bool intvar_get(Tkc *tk, const char *var, int64_t *out)
{
    if (!app_intvar_get(tk, var, out)) {
        app_report_error_tk(tk, "Expected a number but got \"%s\"", tkc_var_get(tk, var));
        return false;
    }
    return true;
}

/* Python's a % b for b > 0: always in [0, b). */
static double py_fmod_pos(double a, double b)
{
    double r = fmod(a, b);
    if (r < 0.0) r += b;
    if (r >= b) r = 0.0;
    return r;
}

static void attach_field_tip(App *app, const char *widget, const char *key)
{
    const char *text = tooltip_field(key);
    if (text && *text) tooltip_attach(app->tips, widget, text);
}

static int slot_order_index(const char *slot)
{
    if (!slot) return -1;
    for (int i = 0; i < 8; i++) {
        if (!strcmp(slot, APP_BOX_SLOT_ORDER[i])) return i;
    }
    return -1;
}

static const AppBoxRect *get_screen_rect(const App *app, const char *slot)
{
    if (!slot) return NULL;
    for (size_t i = 0; i < app->box_screen_rects.n; i++) {
        if (!strcmp(app->box_screen_rects.v[i].slot, slot)) return &app->box_screen_rects.v[i];
    }
    return NULL;
}

static void forget_burst_snap(App *app, const EditorSnapshot *snap)
{
    if (app->box_burst.active && app->box_burst.snap == snap) {
        app->box_burst.active = false;
        app->box_burst.snap = NULL;
    }
}

/* ---- sprite cache ---- */

static char *sprite_cache_key(int64_t spr, int pal, int form, bool face_right, int64_t zoom, double sx, double sy)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "(%lld, %d, %d, %s, %lld, ", (long long)spr, pal, form, face_right ? "True" : "False",
              (long long)zoom);
    pyfloat_repr_sb(&sb, pyfloat_round(sx, 3));
    sb_puts(&sb, ", ");
    pyfloat_repr_sb(&sb, pyfloat_round(sy, 3));
    sb_putc(&sb, ')');
    return sb_take(&sb);
}

void app_clear_sprite_cache(App *app)
{
    if (!app) return;
    size_t it = 0;
    const char *key;
    SmapVal val;
    while (smap_next(&app->sprite_cache, &it, &key, &val)) {
        SpriteCacheEntry *ent = val.p;
        if (ent) {
            tkc_image_delete(app->tk, &ent->img);
            free(ent);
        }
    }
    smap_free(&app->sprite_cache);
    smap_init(&app->sprite_cache);
}

void app_canvas_free(App *app)
{
    app_clear_sprite_cache(app);
}

/* ---- canvas command wrappers using pyfloat_repr ---- */

static void canvas_line4(Tkc *tk, const char *c, double x0, double y0, double x1, double y1, const char *fill,
                         const char *width, const char *dash, const char *arrow)
{
    char *sx0 = pyfloat_repr(x0), *sy0 = pyfloat_repr(y0);
    char *sx1 = pyfloat_repr(x1), *sy1 = pyfloat_repr(y1);
    const char *argv[16];
    size_t n = 0;
    argv[n++] = c;
    argv[n++] = "create";
    argv[n++] = "line";
    argv[n++] = sx0;
    argv[n++] = sy0;
    argv[n++] = sx1;
    argv[n++] = sy1;
    if (fill) {
        argv[n++] = "-fill";
        argv[n++] = fill;
    }
    if (width) {
        argv[n++] = "-width";
        argv[n++] = width;
    }
    if (dash) {
        argv[n++] = "-dash";
        argv[n++] = dash;
    }
    if (arrow) {
        argv[n++] = "-arrow";
        argv[n++] = arrow;
    }
    bool ok = tkc_try_v(tk, argv, n);
    free(sx0);
    free(sy0);
    free(sx1);
    free(sy1);
    if (!ok) util_die("tk: %s", tkc_error(tk));
}

static void canvas_rect(Tkc *tk, const char *c, double x0, double y0, double x1, double y1, const char *fill,
                        const char *outline, const char *width, const char *dash)
{
    char *sx0 = pyfloat_repr(x0), *sy0 = pyfloat_repr(y0);
    char *sx1 = pyfloat_repr(x1), *sy1 = pyfloat_repr(y1);
    const char *argv[16];
    size_t n = 0;
    argv[n++] = c;
    argv[n++] = "create";
    argv[n++] = "rectangle";
    argv[n++] = sx0;
    argv[n++] = sy0;
    argv[n++] = sx1;
    argv[n++] = sy1;
    if (fill) {
        argv[n++] = "-fill";
        argv[n++] = fill;
    }
    if (outline) {
        argv[n++] = "-outline";
        argv[n++] = outline;
    }
    if (width) {
        argv[n++] = "-width";
        argv[n++] = width;
    }
    if (dash) {
        argv[n++] = "-dash";
        argv[n++] = dash;
    }
    bool ok = tkc_try_v(tk, argv, n);
    free(sx0);
    free(sy0);
    free(sx1);
    free(sy1);
    if (!ok) util_die("tk: %s", tkc_error(tk));
}

static void canvas_oval(Tkc *tk, const char *c, double x0, double y0, double x1, double y1, const char *fill,
                        const char *outline)
{
    char *sx0 = pyfloat_repr(x0), *sy0 = pyfloat_repr(y0);
    char *sx1 = pyfloat_repr(x1), *sy1 = pyfloat_repr(y1);
    bool ok = TKC_TRY(tk, c, "create", "oval", sx0, sy0, sx1, sy1, "-fill", fill, "-outline", outline);
    free(sx0);
    free(sy0);
    free(sx1);
    free(sy1);
    if (!ok) util_die("tk: %s", tkc_error(tk));
}

static void canvas_text(Tkc *tk, const char *c, double x, double y, const char *text, const char *fill,
                        const char *font)
{
    char *sx = pyfloat_repr(x), *sy = pyfloat_repr(y);
    bool ok = TKC_TRY(tk, c, "create", "text", sx, sy, "-text", text, "-anchor", "nw", "-fill", fill, "-font", font);
    free(sx);
    free(sy);
    if (!ok) util_die("tk: %s", tkc_error(tk));
}

static void canvas_image(Tkc *tk, const char *c, double x, double y, const char *img_name)
{
    char *sx = pyfloat_repr(x), *sy = pyfloat_repr(y);
    bool ok = TKC_TRY(tk, c, "create", "image", sx, sy, "-image", img_name, "-anchor", "nw");
    free(sx);
    free(sy);
    if (!ok) util_die("tk: %s", tkc_error(tk));
}

static bool view_follow(App *app);

/* ---- event forwarders for _build_centre ---- */

static void cmd_redraw(void *ctx)
{
    app_redraw_canvas(ctx);
}

static void cmd_center(void *ctx)
{
    app_center_canvas(ctx);
}

/* The zoom arrows and the 4:3 box */
static void cmd_scale_changed(void *ctx)
{
    view_follow(ctx);
    app_redraw_canvas(ctx);
}

/* A typed zoom: Return, or the box is left. As the arrows: always drawn, centred only while the view is automatic. */
static bool ev_zoom_typed(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    cmd_scale_changed(ctx);
    return false;
}

static bool ev_canvas_focus(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    (void)ev;
    if (app->canvas) TKC(app->tk, "focus", app->canvas);
    return false;
}

/* The canvas's own <ButtonPress-1> and <ButtonPress-3> take a click before the help tip's <ButtonPress> sees it, so
   these close the tip themselves */
static void hide_canvas_tip(App *app)
{
    ToolTip *t = tooltip_of(app->tips, app->canvas);
    if (t) tooltip_hide(t);
}

static bool ev_canvas_lpress(void *ctx, const TkcEvent *ev)
{
    hide_canvas_tip(ctx);
    app_on_canvas_lpress(ctx, (double)ev->x, (double)ev->y);
    return false;
}

/* the readout follows the pointer through a drag or a pan, which redraw the canvas */
static void readout_at(App *app, const TkcEvent *ev)
{
    app->readout_px[0] = (double)ev->x;
    app->readout_px[1] = (double)ev->y;
}

static bool ev_canvas_ldrag(void *ctx, const TkcEvent *ev)
{
    readout_at(ctx, ev);
    app_on_canvas_ldrag(ctx, (double)ev->x, (double)ev->y);
    return false;
}

static bool ev_canvas_leave(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_on_canvas_leave(ctx);
    return false;
}

static void zoom(App *app, int delta);

/* The wheel over the canvas zooms as the zoom keys do: a step a notch (120 of %D, finer wheels add up to one), up is
 * in, the automatic view keeps the sprite centred; break, so that no other wheel binding scrolls too. */
static bool ev_canvas_wheel(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    hide_canvas_tip(app);
    app->wheel_rest += ev->delta;
    int steps = app->wheel_rest / 120;
    app->wheel_rest -= steps * 120;
    if (steps > ZOOM_MAX - ZOOM_MIN) steps = ZOOM_MAX - ZOOM_MIN;
    if (steps < ZOOM_MIN - ZOOM_MAX) steps = ZOOM_MIN - ZOOM_MAX;
    for (; steps > 0; steps--) zoom(app, 1);
    for (; steps < 0; steps++) zoom(app, -1);
    return true;
}

static bool ev_canvas_lrelease(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_on_canvas_lrelease(ctx);
    return false;
}

static bool ev_canvas_hover(void *ctx, const TkcEvent *ev)
{
    app_on_canvas_hover(ctx, (double)ev->x, (double)ev->y);
    return false;
}

static bool ev_canvas_pan_start(void *ctx, const TkcEvent *ev)
{
    hide_canvas_tip(ctx);
    app_on_canvas_pan_start(ctx, (double)ev->x, (double)ev->y);
    return false;
}

static bool ev_canvas_pan_move(void *ctx, const TkcEvent *ev)
{
    readout_at(ctx, ev);
    app_on_canvas_pan_move(ctx, (double)ev->x, (double)ev->y);
    return false;
}

static bool ev_canvas_configure(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    view_follow(ctx);
    app_redraw_canvas(ctx);
    return false;
}

/* ---- _build_centre (app.py:1324-1385) ---- */

void app_build_centre(App *app, const char *parent)
{
    Tkc *tk = app->tk;
    /* Canvas display options bar */
    const char *opts = tkc_widget(tk, "ttk::frame", parent, "frame", (const char *)NULL);
    TKC(tk, "pack", opts, "-fill", "x", "-pady", "0 2");

    const char *lbl_z = TKW(tk, "ttk::label", opts, "label", "-text", "Zoom:");
    TKC(tk, "pack", lbl_z, "-side", "left");

    const char *sp_z = tkc_path(tk, opts, "spinbox");
    TKC(tk, "ttk::spinbox", sp_z, "-from", "1", "-to", "8", "-textvariable", app->var_zoom, "-width", "3", "-command",
        tkc_command(tk, sp_z, cmd_scale_changed, app));
    TKC(tk, "pack", sp_z, "-side", "left", "-padx", "2 6");
    attach_field_tip(app, sp_z, "zoom");
    tkc_bind(tk, sp_z, "<Return>", true, ev_zoom_typed, app);
    tkc_bind(tk, sp_z, "<FocusOut>", true, ev_zoom_typed, app);

    const struct {
        const char *txt;
        const char *var;
        const char *tip_key;
    } view_opts[] = {
        {"4:3 Aspect", app->var_aspect_43, "aspect_43"},
        {"Face Right (P1)", app->var_face_right, "face_right"},
        {"Trajectory Arc", app->var_show_traj, "traj"},
        {"AI Range", app->var_show_range, "ai_range"},
    };
    for (size_t i = 0; i < sizeof view_opts / sizeof view_opts[0]; i++) {
        const char *cb = tkc_path(tk, opts, "checkbutton");
        bool scales = view_opts[i].var == app->var_aspect_43;
        TKC(tk, "ttk::checkbutton", cb, "-text", view_opts[i].txt, "-variable", view_opts[i].var, "-command",
            tkc_command(tk, cb, scales ? cmd_scale_changed : cmd_redraw, app));
        TKC(tk, "pack", cb, "-side", "left", "-padx", "2");
        attach_field_tip(app, cb, view_opts[i].tip_key);
    }

    const char *cb_cs = TKW(tk, "ttk::checkbutton", opts, "checkbutton", "-text", "Clone Shared on Edit", "-variable",
                            app->var_clone_shared);
    TKC(tk, "pack", cb_cs, "-side", "left", "-padx", "6");
    attach_field_tip(app, cb_cs, "clone_shared");

    const char *btn_ctr = tkc_path(tk, opts, "button");
    TKC(tk, "ttk::button", btn_ctr, "-text", "Center View", "-command", tkc_command(tk, btn_ctr, cmd_center, app));
    TKC(tk, "pack", btn_ctr, "-side", "right");

    /* Box layer toggles */
    const char *layers = tkc_widget(tk, "ttk::frame", parent, "frame", (const char *)NULL);
    TKC(tk, "pack", layers, "-fill", "x", "-pady", "0 2");

    static const char *const LAYER_NAMES[8] = {
        "atk", "atk2", "body0", "body1", "body2", "body3", "catch_box", "push_box",
    };
    for (size_t i = 0; i < 8; i++) {
        const char *f = tkc_widget(tk, "ttk::frame", layers, "frame", (const char *)NULL);
        TKC(tk, "pack", f, "-side", "left", "-padx", "3");
        const char *swatch = TKW(tk, "label", f, "label", "-text", "  ", "-bg", APP_BOX_COLORS[i].color, "-relief",
                                 "solid", "-borderwidth", "1");
        TKC(tk, "pack", swatch, "-side", "left", "-padx", "0 2");
        const char *cb_layer = tkc_path(tk, f, "checkbutton");
        TKC(tk, "ttk::checkbutton", cb_layer, "-text", LAYER_NAMES[i], "-variable", app->var_show_layer[i], "-command",
            tkc_command(tk, cb_layer, cmd_redraw, app));
        TKC(tk, "pack", cb_layer, "-side", "left");
        char tip_key[32];
        snprintf(tip_key, sizeof tip_key, "layer_%s", LAYER_NAMES[i]);
        attach_field_tip(app, swatch, tip_key);
        attach_field_tip(app, cb_layer, tip_key);
    }
    /* the Shots switch: the move's shots drawn with the frame (app_shots.c) */
    const char *cb_shots = tkc_path(tk, layers, "checkbutton");
    TKC(tk, "ttk::checkbutton", cb_shots, "-text", "Shots", "-variable", app->var_show_shots, "-command",
        tkc_command(tk, cb_shots, cmd_redraw, app));
    TKC(tk, "pack", cb_shots, "-side", "left", "-padx", "8 3");
    attach_field_tip(app, cb_shots, "show_shots");
    /* the Saved switch: the saved places of moved boxes as dashed ghosts (app_changes.c) */
    const char *cb_saved = tkc_path(tk, layers, "checkbutton");
    TKC(tk, "ttk::checkbutton", cb_saved, "-text", "Saved", "-variable", app->var_show_saved, "-command",
        tkc_command(tk, cb_saved, cmd_redraw, app));
    TKC(tk, "pack", cb_saved, "-side", "left", "-padx", "3");
    attach_field_tip(app, cb_saved, "show_saved");

    /* Interactive Canvas */
    const char *cwrap = TKW(tk, "ttk::frame", parent, "frame", "-relief", "sunken", "-borderwidth", "1");
    TKC(tk, "pack", cwrap, "-fill", "both", "-expand", "1");

    const char *cbg = theme_c(app->theme, "canvas_bg");
    const char *cfoc = theme_c(app->theme, "focus");
    const char *c = TKW(tk, "canvas", cwrap, "canvas", "-bg", cbg, "-highlightthickness", "2", "-highlightbackground",
                        cbg, "-highlightcolor", cfoc, "-takefocus", "1");
    app->canvas = c;
    TKC(tk, "pack", c, "-fill", "both", "-expand", "1");
    attach_field_tip(app, c, "canvas");

    tkc_bind(tk, c, "<ButtonPress-1>", false, ev_canvas_focus, app);
    tkc_bind(tk, c, "<ButtonPress-1>", true, ev_canvas_lpress, app);
    tkc_bind(tk, c, "<B1-Motion>", false, ev_canvas_ldrag, app);
    tkc_bind(tk, c, "<ButtonRelease-1>", false, ev_canvas_lrelease, app);
    tkc_bind(tk, c, "<Motion>", false, ev_canvas_hover, app);
    tkc_bind(tk, c, "<Leave>", true, ev_canvas_leave, app);	/* added: the help tip's <Leave> closes it */
    tkc_bind(tk, c, "<MouseWheel>", false, ev_canvas_wheel, app);
    tkc_bind(tk, c, "<ButtonPress-3>", false, ev_canvas_pan_start, app);
    tkc_bind(tk, c, "<B3-Motion>", false, ev_canvas_pan_move, app);
    tkc_bind(tk, c, "<ButtonPress-2>", false, ev_canvas_pan_start, app);
    tkc_bind(tk, c, "<B2-Motion>", false, ev_canvas_pan_move, app);
    tkc_bind(tk, c, "<Configure>", false, ev_canvas_configure, app);

    app_build_hitbox_editor(app, parent);
}

/* ---- _aspect_scales (app.py:3388-3393) ---- */

static bool aspect_scales(const App *app, double *sx, double *sy)
{
    int64_t zv = 0;
    if (!intvar_get(app->tk, app->var_zoom, &zv)) return false;
    int64_t z = zv ? zv : 3;
    if (z < 1) z = 1;
    bool aspect = false;
    if (!boolvar_get(app->tk, app->var_aspect_43, &aspect)) return false;
    if (aspect) {
        *sx = (double)z * 1.0;
        *sy = (double)z * (CONST_DOT_Y_SCALE / CONST_DOT_X_SCALE);
    } else {
        *sx = (double)z;
        *sy = (double)z;
    }
    return true;
}

/* ---- the frame's sprite, scaled for the canvas ---- */

/* *out: the cache entry of the frame's sprite (made on a miss), NULL when it cannot be rendered. false, with the error
 * reported, when its image would be too large. */
static bool sprite_entry(App *app, const CGFrame *fr, bool face_right, double sx, double sy, SpriteCacheEntry **out)
{
    const int64_t *prm = (fr->zoom >= 0 && (uint64_t)fr->zoom < app->char_data->spr_prm.n)
                             ? app->char_data->spr_prm.v[fr->zoom].row
                             : NULL;
    char *key = sprite_cache_key(fr->spr, app->palette_idx, app->form_idx, face_right, fr->zoom, sx, sy);
    SmapVal sv;
    SpriteCacheEntry *ent = smap_get(&app->sprite_cache, key, &sv) ? sv.p : NULL;
    if (!ent) {
        PlImage rendered = {0};
        if (app_render_sprite(app->pl_archive, fr->spr, app->palette_idx, face_right, prm, app->form_idx, &rendered)) {
            double scaled_w = rint((double)rendered.width * sx);
            double scaled_h = rint((double)rendered.height * sy);
            if (isfinite(scaled_w) && scaled_w < 1.0) scaled_w = 1.0;
            if (isfinite(scaled_h) && scaled_h < 1.0) scaled_h = 1.0;
            double pixels = scaled_w * scaled_h;
            if (!isfinite(pixels) || pixels > SPRITE_PIXEL_LIMIT) {
                app_report_error(app, "Sprite not drawn: too large at this zoom (%.0fx%.0f)", scaled_w, scaled_h);
                pl_image_free(&rendered);
                free(key);
                *out = NULL;
                return false;
            }

            PlImage scaled = {0};
            pl_dat_scale_rgba_nearest(rendered.width, rendered.height, rendered.rgba, rendered.origin_x,
                                      rendered.origin_y, sx, sy, &scaled);
            double rox_s = rendered.origin_x * sx;
            double roy_s = rendered.origin_y * sy;
            pl_image_free(&rendered);

            int width = scaled.width, height = scaled.height;
            size_t png_len = 0;
            uint8_t *png = pl_dat_rgba_to_png_bytes(scaled.width, scaled.height, scaled.rgba, &png_len);
            pl_image_free(&scaled);

            ent = util_xcalloc(1, sizeof *ent);
            ent->rox_s = rox_s;
            ent->roy_s = roy_s;
            ent->width = width;
            ent->height = height;
            tkc_photo_png(app->tk, &ent->img, png, png_len);
            free(png);

            if (smap_len(&app->sprite_cache) > SPRITE_CACHE_LIMIT) app_clear_sprite_cache(app);
            smap_set(&app->sprite_cache, key, smap_val_p(ent));
        }
    }
    free(key);
    *out = ent;
    return true;
}

static void place_entry(App *app, const SpriteCacheEntry *ent, double x, double y, const char *tags, double bbox[4]);

bool app_canvas_sprite_at(App *app, const CGFrame *fr, bool face_right, double sx, double sy, double x, double y,
                          const char *tags, double bbox[4])
{
    bbox[0] = bbox[1] = 1.0;
    bbox[2] = bbox[3] = 0.0;
    if (!app->canvas || !app->char_data || !app->pl_archive || fr->spr < 0) return true;
    SpriteCacheEntry *ent = NULL;
    if (!sprite_entry(app, fr, face_right, sx, sy, &ent)) return false;
    if (!ent || !ent->img) return true;
    place_entry(app, ent, x, y, tags, bbox);
    return true;
}

/* ---- a work's sprite turned and sized as the game draws it (app_shots.c) ---- */

bool app_canvas_frame_prm(const App *app, const CGFrame *fr, int64_t prm[6])
{
    if (!app->char_data || fr->zoom <= 0 || (uint64_t)fr->zoom >= app->char_data->spr_prm.n) return false;
    memcpy(prm, app->char_data->spr_prm.v[fr->zoom].row, 6 * sizeof *prm);
    return true;
}

/* The sprite of fr resampled (nearest neighbour) from its plain picture by the map of src/disp.c:540-562 and
 * src/sprite.c:590-678: a dot (u, v) from the position goes, in the screen's pixels, to
 *   Z O + R (Z ((u, v) - O)),  Z = diag(DOT_X(a), DOT_Y(b)),  R (fx, fy) = (fx c + fy s, -fx s + fy c),
 * O the turn centre in dots, a and b the scale times the frame's SPR_PRM size; mirrored about the position when flipped
 * (sprite.c:594-597, 647: the flipped picture is the mirror of the unflipped one), then to the canvas by sx / DOT_X(1)
 * and sy / DOT_Y(1). *out stays NULL when nothing is drawn (a size of 0); false, reported, when too large. */
static size_t xform_builds; /* images sprite_xform_entry made, for the tests of its cache */

static bool sprite_xform_entry(App *app, const CGFrame *fr, bool flip, const AppSpriteXform *xf, double sx, double sy,
                               SpriteCacheEntry **out)
{
    int64_t prm[6];
    double a = xf->kx, b = xf->ky, ox = xf->ofs_x, oy = xf->ofs_y;
    uint32_t ang = (uint32_t)xf->ang;
    *out = NULL;
    if (app_canvas_frame_prm(app, fr, prm)) { /* disp.c:555-562 */
        a *= (double)prm[0] / 1000.0;
        b *= (double)prm[1] / 1000.0;
        ang = (uint16_t)(ang + (uint32_t)prm[2]);
        ox = (double)(int16_t)prm[3];
        oy = (double)(int16_t)prm[4];
        if (prm[5] & 1) flip = !flip;
    }
    ang &= 0xffff;
    if (!isfinite(a) || !isfinite(b) || a == 0.0 || b == 0.0) return true;
    StrBuf kb;
    sb_init(&kb);
    sb_printf(&kb, "xf(%lld, %d, %d, %d, %lld, %.9g, %.9g, %.9g, %.9g, %u, %.9g, %.9g)", (long long)fr->spr,
              app->palette_idx, app->form_idx, flip ? 1 : 0, (long long)fr->zoom, sx, sy, a, b, (unsigned)ang, ox, oy);
    char *key = sb_take(&kb);
    SmapVal sv;
    SpriteCacheEntry *ent = smap_get(&app->sprite_cache, key, &sv) ? sv.p : NULL;
    if (ent) {
        free(key);
        *out = ent;
        return true;
    }
    PlImage r = {0};
    if (!app_render_sprite(app->pl_archive, fr->spr, app->palette_idx, false, NULL, app->form_idx, &r)) {
        free(key);
        return true;
    }
    const double dx = CONST_DOT_X_SCALE, dy = CONST_DOT_Y_SCALE, m = flip ? -1.0 : 1.0;
    const double th = (double)ang * (6.283185307179586 / 65536.0);
    const double c = ang ? cos(th) : 1.0, s = ang ? sin(th) : 0.0;
    const double za = dx * a, zb = dy * b;
    double cx[4], cy[4], lo_x = INFINITY, lo_y = INFINITY, hi_x = -INFINITY, hi_y = -INFINITY;
    for (int k = 0; k < 4; k++) {
        double u = (k & 1 ? (double)r.width : 0.0) - r.origin_x, v = (k & 2 ? (double)r.height : 0.0) - r.origin_y;
        double fx = za * (u - ox), fy = zb * (v - oy);
        double su = za * ox + fx * c + fy * s, sv2 = zb * oy - fx * s + fy * c;
        cx[k] = m * su * sx / dx;
        cy[k] = sv2 * sy / dy;
        lo_x = fmin(lo_x, cx[k]), hi_x = fmax(hi_x, cx[k]);
        lo_y = fmin(lo_y, cy[k]), hi_y = fmax(hi_y, cy[k]);
    }
    double x0 = floor(lo_x + 1e-9), y0 = floor(lo_y + 1e-9);
    double w = ceil(hi_x - 1e-9) - x0, h = ceil(hi_y - 1e-9) - y0;
    if (w < 1.0) w = 1.0;
    if (h < 1.0) h = 1.0;
    if (!isfinite(w * h) || w * h > SPRITE_PIXEL_LIMIT) {
        app_report_error(app, "Sprite not drawn: too large at this zoom (%.0fx%.0f)", w, h);
        pl_image_free(&r);
        free(key);
        return false;
    }
    int iw = (int)w, ih = (int)h;
    uint8_t *px = util_xcalloc((size_t)iw * (size_t)ih * 4, 1);
    for (int j = 0; j < ih; j++) {
        for (int i = 0; i < iw; i++) {
            /* the output pixel's centre back to a dot of the plain picture */
            double su = m * (x0 + i + 0.5) * dx / sx, sv2 = (y0 + j + 0.5) * dy / sy;
            double d0 = su - za * ox, d1 = sv2 - zb * oy;
            double fx = c * d0 - s * d1, fy = s * d0 + c * d1;
            double u = ox + fx / za + r.origin_x, v = oy + fy / zb + r.origin_y;
            if (!(u >= 0.0 && v >= 0.0 && u < (double)r.width && v < (double)r.height)) continue;
            size_t si = ((size_t)(int64_t)v * (size_t)r.width + (size_t)(int64_t)u) * 4;
            memcpy(px + ((size_t)j * (size_t)iw + (size_t)i) * 4, r.rgba + si, 4);
        }
    }
    pl_image_free(&r);
    xform_builds++;
    size_t png_len = 0;
    uint8_t *png = pl_dat_rgba_to_png_bytes(iw, ih, px, &png_len);
    free(px);
    ent = util_xcalloc(1, sizeof *ent);
    ent->rox_s = -x0;
    ent->roy_s = -y0;
    ent->width = iw;
    ent->height = ih;
    tkc_photo_png(app->tk, &ent->img, png, png_len);
    free(png);
    if (smap_len(&app->sprite_cache) > SPRITE_CACHE_LIMIT) app_clear_sprite_cache(app);
    smap_set(&app->sprite_cache, key, smap_val_p(ent));
    free(key);
    *out = ent;
    return true;
}

bool app_canvas_sprite_xform_at(App *app, const CGFrame *fr, bool flip, const AppSpriteXform *xf, double sx, double sy,
                                double x, double y, const char *tags, double bbox[4])
{
    bbox[0] = bbox[1] = 1.0;
    bbox[2] = bbox[3] = 0.0;
    if (!app->canvas || !app->char_data || !app->pl_archive || fr->spr < 0) return true;
    SpriteCacheEntry *ent = NULL;
    if (!sprite_xform_entry(app, fr, flip, xf, sx, sy, &ent)) return false;
    if (!ent || !ent->img) return true;
    place_entry(app, ent, x, y, tags, bbox);
    return true;
}

size_t app_canvas_xform_builds(void)
{
    return xform_builds;
}

static void place_entry(App *app, const SpriteCacheEntry *ent, double x, double y, const char *tags, double bbox[4])
{
    bbox[0] = x - ent->rox_s;
    bbox[1] = y - ent->roy_s;
    bbox[2] = bbox[0] + ent->width;
    bbox[3] = bbox[1] + ent->height;
    char *px = pyfloat_repr(bbox[0]), *py = pyfloat_repr(bbox[1]);
    bool ok = TKC_TRY(app->tk, app->canvas, "create", "image", px, py, "-image", tkc_image_name(ent->img), "-anchor",
                      "nw", "-tags", tags);
    free(px);
    free(py);
    if (!ok) util_die("tk: %s", tkc_error(app->tk));
}

/* ---- the view: _center_canvas (app.py:3395-3399), then the user's ruling of 2026-11-28 (see the top) ---- */

/* The canvas's size; false while it has none (Tk answers 1 before the first geometry pass). */
static bool canvas_size(App *app, int64_t *w, int64_t *h)
{
    TKC(app->tk, "winfo", "width", app->canvas);
    if (!tkc_result_int(app->tk, w)) return false;
    TKC(app->tk, "winfo", "height", app->canvas);
    return tkc_result_int(app->tk, h) && *w > 1 && *h > 1;
}

/* Sets the origin so that the middle of the sprite's rectangle, as the redraw places it, is the middle of a w x h
 * canvas; with no sprite to measure, Python's 45% and 78%. */
static void place_view(App *app, int64_t w, int64_t h)
{
    app->view_w = w;
    app->view_h = h;
    app->view_measured = false;
    app->origin_px_x = (double)w * 0.45;
    app->origin_px_y = (double)h * 0.78;
    double sx = 0.0, sy = 0.0;
    if (!aspect_scales(app, &sx, &sy)) return;
    app->view_sx = sx;
    app->view_sy = sy;
    const CGFrame *fr = app_current_frame(app);
    if (!fr || !app->char_data || !app->pl_archive || fr->spr < 0) return;
    bool face_right = false;
    if (!boolvar_get(app->tk, app->var_face_right, &face_right)) return;
    SpriteCacheEntry *ent = NULL;
    if (!sprite_entry(app, fr, face_right, sx, sy, &ent) || !ent) return;
    app->origin_px_x = (double)w / 2.0 + ent->rox_s - (double)ent->width / 2.0;
    app->origin_px_y = (double)h / 2.0 + ent->roy_s - (double)ent->height / 2.0;
    app->view_measured = true;
}

/* Centres an automatic view again if the canvas's size or the dot scales are not those it was centred on; true if it
 * did. The caller redraws. A new size alone keeps the axis where it was from the middle, so that the sprite that was
 * centred stays so: the layout can resize the canvas when another move is picked, and measuring whatever frame is up
 * then would make the axis jump. */
static bool view_follow(App *app)
{
    if (!app->canvas || !app->view_auto) return false;
    int64_t w = 0, h = 0;
    if (!canvas_size(app, &w, &h)) return false;
    double sx = 0.0, sy = 0.0;
    if (!aspect_scales(app, &sx, &sy)) return false;
    bool same_scale = sx == app->view_sx && sy == app->view_sy;
    if (w == app->view_w && h == app->view_h && same_scale) return false;
    if (same_scale && app->view_measured && app->view_w) {
        app->origin_px_x += (double)(w - app->view_w) / 2.0;
        app->origin_px_y += (double)(h - app->view_h) / 2.0;
        app->view_w = w;
        app->view_h = h;
    } else {
        place_view(app, w, h);
    }
    return true;
}

void app_center_canvas(App *app)
{
    if (!app->canvas) return;
    app->view_auto = true;
    app->view_w = 0; /* until it has a size: the first <Configure> with one centres */
    app->view_h = 0;
    int64_t w = 0, h = 0;
    if (canvas_size(app, &w, &h)) place_view(app, w, h);
    app_redraw_canvas(app);
}

/* ---- slot helpers (app.py:3401-3429) ---- */

FrameBox *app_get_frame_box(App *app, int64_t fb_idx)
{
    static FrameBox zero_box;
    if (!app->char_data || fb_idx < 0 || (uint64_t)fb_idx >= app->char_data->frame_boxes.n) {
        memset(&zero_box, 0, sizeof zero_box);
        return &zero_box;
    }
    return &app->char_data->frame_boxes.v[fb_idx];
}

static const size_t frame_slot_offsets[] = {
    offsetof(FrameBox, atck_box),  offsetof(FrameBox, atck_box2), offsetof(FrameBox, body_box0),
    offsetof(FrameBox, body_box1), offsetof(FrameBox, body_box2), offsetof(FrameBox, body_box3),
    offsetof(FrameBox, catch_box),
};

/* The FrameBox-backed entries appear first in APP_BOX_SLOT_ORDER, followed by push_box. */
static size_t frame_slot_index(const char *slot)
{
    const size_t n = sizeof frame_slot_offsets / sizeof frame_slot_offsets[0];
    size_t i = 0;
    while (i < n && strcmp(slot, APP_BOX_SLOT_ORDER[i])) i++;
    return i;
}

int64_t app_get_slot_raw(const App *app, const FrameBox *fb, const char *slot)
{
    if (!strcmp(slot, "push_box")) return (int64_t)CONST_PUSH_BOX_BASE + app->selected_push_stance;
    size_t i = frame_slot_index(slot);
    if (i == sizeof frame_slot_offsets / sizeof frame_slot_offsets[0]) return 0;
    return *(const int64_t *)((const char *)fb + frame_slot_offsets[i]);
}

void app_set_slot_raw(App *app, FrameBox *fb, const char *slot, int64_t value)
{
    (void)app;
    size_t i = frame_slot_index(slot);
    if (i == sizeof frame_slot_offsets / sizeof frame_slot_offsets[0]) return;
    *(int64_t *)((char *)fb + frame_slot_offsets[i]) = value & 0xFFFF;
}

int64_t app_resolve_box_for_slot(App *app, const FrameBox *fb, const char *slot, HitBox **hb)
{
    *hb = NULL;
    if (!app->char_data) return 0;
    int64_t raw = app_get_slot_raw(app, fb, slot);
    int64_t hb_idx = !strcmp(slot, "push_box") ? raw : raw & CONST_BOX_MASK;
    if (hb_idx > 0 && (uint64_t)hb_idx < app->char_data->hit_boxes.n) *hb = &app->char_data->hit_boxes.v[hb_idx];
    return hb_idx;
}

static bool dots_rect_for_box(const App *app, const HitBox *hb, bool is_push, double out[4])
{
    bool face_right = false;
    if (!boolvar_get(app->tk, app->var_face_right, &face_right)) return false;
    int64_t ny = is_push ? -hb->y : hb->y;
    int64_t nx = face_right ? -hb->x : hb->x;
    out[0] = (double)(nx - hb->w);
    out[1] = (double)(ny - hb->h);
    out[2] = (double)(nx + hb->w);
    out[3] = (double)(ny + hb->h);
    return true;
}

/* ---- _redraw_canvas (app.py:3431-3593) ---- */

/* One launch: the arrow of its speed (dots a frame, on the screen: y down) and the arc it flies under the game's
   gravity, with a note at the arrow's tip. */
static void traj_draw(App *app, const char *c, double start_px, double start_py, double disp_vx, double disp_vy, double sx, double sy,
                      double oy, const char *col_arrow, const char *col_arc, const char *note)
{
    Tkc *tk = app->tk;
    double arrow_end_x = start_px + disp_vx * 5.0 * sx;
    double arrow_end_y = start_py + disp_vy * 5.0 * sy;
    char *pts[32];
    size_t n_pts = 0;
    canvas_line4(tk, c, start_px, start_py, arrow_end_x, arrow_end_y, col_arrow, "2", NULL, "last");
    if (note) canvas_text(tk, c, arrow_end_x + 4.0, arrow_end_y - 6.0, note, col_arrow, "Consolas 8 normal");
    for (int t = 0; t < 46; t += 3) {
        double px_arc = start_px + disp_vx * (double)t * sx;
        double py_arc = start_py + (disp_vy * (double)t + 0.5 * 0.375 * (double)t * (double)t) * sy;
        pts[n_pts++] = pyfloat_repr(px_arc);
        pts[n_pts++] = pyfloat_repr(py_arc);
        if (py_arc > oy + 20.0) break;
    }
    if (n_pts >= 4) {
        const char *argv[48];
        size_t na = 0;
        argv[na++] = c;
        argv[na++] = "create";
        argv[na++] = "line";
        for (size_t i = 0; i < n_pts; i++) argv[na++] = pts[i];
        argv[na++] = "-fill";
        argv[na++] = col_arc;
        argv[na++] = "-dash";
        argv[na++] = "3 3";
        argv[na++] = "-width";
        argv[na++] = "1";
        argv[na++] = "-smooth";
        argv[na++] = "1";
        bool ok = tkc_try_v(tk, argv, na);
        for (size_t i = 0; i < n_pts; i++) free(pts[i]);
        if (!ok) util_die("tk: %s", tkc_error(tk));
    } else {
        for (size_t i = 0; i < n_pts; i++) free(pts[i]);
    }
}

/* The launch an airborne opponent takes in place of the hit row's own, when the two differ: the hit has a bounce
   rule that needs an opponent in the air (need_air) and a row of launch_rules (src/rules/launch_rules.h: character, hit row,
   the speed away from the attacker and up, in dots a frame; each raises the hit's own when that is weaker). The
   table is not edited here, so it is read once a run. */
typedef struct AirLaunch {
    int pl_type, atck_no;
    double spd_x, spd_y;
} AirLaunch;

static bool air_launch_get(App *app, int64_t atck_no, double *spd_x, double *spd_y)
{
    static AirLaunch rules[64];
    static int n = -1;
    bool need_air = false;
    if (n < 0) {
        char *text = src_region_text(app->repo_root, SRC_REGION_LAUNCH_RULES); /* the rows between its markers */
        n = 0;
        for (const char *p = text; p && *p; ) {
            char line[1024], a[64], b[64];
            double x, y;
            int id;
            const char *eol = strchr(p, '\n');
            size_t len = eol ? (size_t)(eol - p) : strlen(p);
            if (len >= sizeof line) len = sizeof line - 1;
            memcpy(line, p, len);
            line[len] = '\0';
            p = eol ? eol + 1 : p + strlen(p);
            if (n >= 64 || sscanf(line, " { %63[^, ] , %63[^, ] , %lf%*[fF] , %lf", a, b, &x, &y) != 4) continue;
            rules[n].pl_type = constants_char_sym_to_id(a, &id) ? id : (int)strtol(a, NULL, 0);
            rules[n].atck_no = constants_atck_name_to_id(b, &id) ? id : (int)strtol(b, NULL, 0);
            rules[n].spd_x = x;
            rules[n].spd_y = y;
            n++;
        }
        free(text);
    }
    for (size_t i = 0; i < app->bounce_rules.n; i++) {
        const BounceRule *r = &app->bounce_rules.v[i];
        if (r->pl_type == app->char_id && r->atck_no == atck_no && r->need_air) need_air = true;
    }
    if (!need_air) return false;
    for (int i = 0; i < n; i++) {
        if (rules[i].pl_type != app->char_id || rules[i].atck_no != (int)atck_no) continue;
        *spd_x = rules[i].spd_x;
        *spd_y = rules[i].spd_y;
        return true;
    }
    return false;
}

/* Whether a hit row's reaction launches the opponent along its angle and power. ZU (0) and Sweep (4) do so only on an
   opponent in the air (src/pl_dmg.c's dm_tbl: dm_buttobi and dm_buttobi_ng in the air, a slide or a sweep on the
   ground); *air_only says so. */
static bool dm_no_has_arrow(int64_t dm_no, bool *air_only)
{
    *air_only = false;
    switch (dm_no) {
    case 0:
    case 4:
        *air_only = true;
        return true;
    case 1:
    case 2:
    case 3:
    case 7:
    case 8:
    case 10:
    case 11:
    case 12:
    case 14:
    case 17:
    case 18:
    case 21:
        return true;
    default:
        return false;
    }
}

static bool draw_canvas_items(App *app)
{
    if (!app->canvas) return true;
    Tkc *tk = app->tk;
    const char *c = app->canvas;
    TKC(tk, c, "delete", "all");
    app->box_screen_rects.n = 0;

    int64_t cw = 0, ch = 0;
    TKC(tk, "winfo", "width", c);
    tkc_result_int(tk, &cw);
    if (!cw) cw = 680;
    TKC(tk, "winfo", "height", c);
    tkc_result_int(tk, &ch);
    if (!ch) ch = 520;

    double sx = 0.0, sy = 0.0;
    if (!aspect_scales(app, &sx, &sy)) return false;
    double ox = app->origin_px_x, oy = app->origin_px_y;

    /* Background grid + ground line + origin crosshairs */
    const char *col_grid = theme_c(app->theme, "grid");
    const char *col_ground = theme_c(app->theme, "ground");
    const char *col_axis = theme_c(app->theme, "axis");
    double step_x = 32.0 * sx;
    double step_y = 32.0 * sy;
    if (step_x >= 16.0) {
        double gx = py_fmod_pos(ox, step_x);
        while (gx < (double)cw) {
            canvas_line4(tk, c, gx, 0.0, gx, (double)ch, col_grid, NULL, NULL, NULL);
            gx += step_x;
        }
    }
    if (step_y >= 16.0) {
        double gy = py_fmod_pos(oy, step_y);
        while (gy < (double)ch) {
            canvas_line4(tk, c, 0.0, gy, (double)cw, gy, col_grid, NULL, NULL, NULL);
            gy += step_y;
        }
    }

    canvas_line4(tk, c, 0.0, oy, (double)cw, oy, col_ground, "2", NULL, NULL);
    canvas_line4(tk, c, ox, 0.0, ox, (double)ch, col_axis, NULL, "4 4", NULL);

    CGFrame *fr = app_current_frame(app);
    if (app->shots) app_shots_forget_parts(app); /* the shot parts of the last redraw are gone with its items */
    bool face_right = false;
    if (app->char_data && app_shots_row_active(app)) {
        /* a shot row of the move tree: its tick, read-only, with no editable box (app_shots.c) */
        if (!boolvar_get(tk, app->var_face_right, &face_right)) return false;
        if (!app_shots_draw_row(app, ox, oy, sx, sy, face_right)) return false;
        canvas_oval(tk, c, ox - 4.0, oy - 4.0, ox + 4.0, oy + 4.0, theme_c(app->theme, "origin_fill"),
                    theme_c(app->theme, "origin_line"));
        return true;
    }
    if (!fr || !app->char_data) return true;

    /* Render sprite */
    if (!boolvar_get(tk, app->var_face_right, &face_right)) return false;
    if (app->pl_archive && fr->spr >= 0) {
        SpriteCacheEntry *ent = NULL;
        if (!sprite_entry(app, fr, face_right, sx, sy, &ent)) return false;
        if (ent && ent->img) canvas_image(tk, c, ox - ent->rox_s, oy - ent->roy_s, tkc_image_name(ent->img));
    }

    /* The move's shots alive on this frame's tick, read-only (app_shots.c) */
    if (!app_shots_draw(app, ox, oy, sx, sy, face_right)) return false;

    /* Origin marker on top of sprite base */
    canvas_oval(tk, c, ox - 4.0, oy - 4.0, ox + 4.0, oy + 4.0, theme_c(app->theme, "origin_fill"),
                theme_c(app->theme, "origin_line"));

    /* The saved places of the boxes this frame shows elsewhere now, dashed, under the boxes (app_changes.c) */
    if (!app_changes_draw_ghosts(app, ox, oy, sx, sy)) return false;

    /* Draw collision boxes */
    FrameBox *fb = app_get_frame_box(app, fr->box);
    const char *draw_order[8] = {
        "push_box", "catch_box", "body_box0", "body_box1", "body_box2", "body_box3", "atck_box2", "atck_box",
    };
    if (app->selected_box_slot) {
        for (size_t i = 0; i < 8; i++) {
            if (!strcmp(draw_order[i], app->selected_box_slot)) {
                const char *sel = draw_order[i];
                for (size_t j = i; j < 7; j++) draw_order[j] = draw_order[j + 1];
                draw_order[7] = sel;
                break;
            }
        }
    }

    bool has_atk_center = false;
    double atk_cx = 0.0, atk_cy = 0.0;
    const char *col_handle_fill = theme_c(app->theme, "handle_fill");

    for (size_t di = 0; di < 8; di++) {
        const char *slot = draw_order[di];
        int sidx = slot_order_index(slot);
        if (sidx < 0) continue;
        bool show = false;
        if (!boolvar_get(tk, app->var_show_layer[sidx], &show)) return false;
        if (!show) continue;

        HitBox *hb = NULL;
        int64_t hb_idx = app_resolve_box_for_slot(app, fb, slot, &hb);
        bool is_sel = app->selected_box_slot && !strcmp(slot, app->selected_box_slot);
        if (!hb || (hb->w == 0 && hb->h == 0 && !is_sel)) continue;

        double dots[4];
        if (!dots_rect_for_box(app, hb, !strcmp(slot, "push_box"), dots)) return false;
        double x0 = ox + dots[0] * sx;
        double y0 = oy + dots[1] * sy;
        double x1 = ox + dots[2] * sx;
        double y1 = oy + dots[3] * sy;

        AppBoxRect rect = {APP_BOX_SLOT_ORDER[sidx], x0, y0, x1, y1};
        VEC_PUSH(&app->box_screen_rects, rect);
        if (!strcmp(slot, "atck_box")) {
            has_atk_center = true;
            atk_cx = (x0 + x1) / 2.0;
            atk_cy = (y0 + y1) / 2.0;
        }

        const char *base_col = APP_BOX_COLORS[sidx].color;
        bool is_throw2 = !strcmp(slot, "atck_box2") && ((fb->atck_box2 & 0x8000) != 0);
        if (is_throw2) base_col = "#e040fb";
        const char *width = is_sel ? "3" : "2";
        const char *dash = is_throw2 ? "7 3" : (is_sel ? "" : (!strcmp(slot, "push_box") ? "4 3" : ""));
        canvas_rect(tk, c, x0, y0, x1, y1, NULL, base_col, width, dash);

        StrBuf lbl;
        sb_init(&lbl);
        if (is_throw2) sb_printf(&lbl, "%s#%lld %s", slot, (long long)hb_idx, THROW_PROX_CANVAS_LABEL);
        else sb_printf(&lbl, "%s#%lld", slot, (long long)hb_idx);
        canvas_text(tk, c, x0 + 3.0, y0 + 2.0, lbl.s, base_col, is_sel ? "Consolas 8 bold" : "Consolas 8 normal");
        sb_free(&lbl);

        if (is_sel) {
            double mx = (x0 + x1) / 2.0;
            double my = (y0 + y1) / 2.0;
            double hxs[3] = {x0, mx, x1};
            double hys[3] = {y0, my, y1};
            for (int xi = 0; xi < 3; xi++) {
                for (int yi = 0; yi < 3; yi++) {
                    if (hxs[xi] == mx && hys[yi] == my) continue;
                    canvas_rect(tk, c, hxs[xi] - 4.0, hys[yi] - 4.0, hxs[xi] + 4.0, hys[yi] + 4.0, col_handle_fill,
                                base_col, NULL, NULL);
                }
            }
        }
    }

    /* Optional AI range boxes */
    bool show_range = false;
    if (!boolvar_get(tk, app->var_show_range, &show_range)) return false;
    if (show_range && app->current_atck_no >= 0 && (uint64_t)app->current_atck_no < app->char_data->hit_data.n) {
        const HitData *hd = &app->char_data->hit_data.v[app->current_atck_no];
        int64_t ridxs[2] = {hd->range_box, hd->range_box2};
        const char *col_range = theme_c(app->theme, "range_box");
        for (int ri = 0; ri < 2; ri++) {
            int64_t ridx = ridxs[ri];
            if (ridx > 0 && (uint64_t)ridx < app->char_data->hit_boxes.n) {
                const HitBox *rhb = &app->char_data->hit_boxes.v[ridx];
                double dots[4];
                if (!dots_rect_for_box(app, rhb, false, dots)) return false;
                canvas_rect(tk, c, ox + dots[0] * sx, oy + dots[1] * sy, ox + dots[2] * sx, oy + dots[3] * sy, NULL,
                            col_range, "1", "3 4");
            }
        }
    }

    /* Optional Knockback / Launch Trajectory Vector Arrow & Parabolic Arc */
    bool show_traj = false;
    if (!boolvar_get(tk, app->var_show_traj, &show_traj)) return false;
    if (show_traj && app->current_atck_no >= 0 && (uint64_t)app->current_atck_no < app->char_data->hit_data.n) {
        const HitData *hd = &app->char_data->hit_data.v[app->current_atck_no];
        int64_t dm_no = hd->damage_type & CONST_DM_NO_MASK;
        double start_px = has_atk_center ? atk_cx : ox + (face_right ? 30.0 : -30.0) * sx;
        double start_py = has_atk_center ? atk_cy : oy - 50.0 * sy;
        int64_t ang_idx = (40 - (hd->vector & 31)) & 31;
        double ang_rad = (double)ang_idx * (2.0 * CANVAS_PI / 32.0);
        double pow_val = (double)constants_dm_pow_tbl[hd->power & 15];
        double vx_d = pow_val * cos(ang_rad) / 150.0;
        double vy_d = pow_val * sin(ang_rad) / 125.0;
        double dir_sign = face_right ? -1.0 : 1.0;
        double disp_vx = vx_d * dir_sign;
        double disp_vy = -vy_d;

        /* What the hit does to an opponent in the air by a rule of its own ("Against an Airborne Opponent",
           air_hit_rules in src/rules/air_hit_rules.h), for the version the form shows: its knockdown is named in the note, and
           a launch of its own takes the hit row's place for that opponent. */
        const BounceAir *air = app_air_shown(app);
        const char *air_col = theme_c(app->theme, "traj_air");
        char air_note[64];
        snprintf(air_note, sizeof air_note, "on an airborne opponent%s",
                 air && air->down == 2 ? ": hard knockdown" : air && air->down == 1 ? ": soft knockdown" : "");
        bool air_only = false;
        bool own = dm_no_has_arrow(dm_no, &air_only);
        /* The same for an opponent on the ground ("Against a Grounded Opponent", ground_hit_rules): a launch of its
           own is the arrow a grounded opponent flies along, where the reaction launches one at all, and the hit row's
           own arrow is then the airborne opponent's alone. */
        const BounceAir *ground = app_ground_shown(app);
        char ground_note[64];
        snprintf(ground_note, sizeof ground_note, "on a grounded opponent%s",
                 ground && ground->down == 2 ? ": hard knockdown" : ground && ground->down == 1 ? ": soft knockdown" : "");
        bool ground_arrow = own && !air_only && ground && ground->launch;
        bool row_in_air = air_only || ground_arrow; /* the hit row's own launch is taken in the air only */
        app->air_tip_on = false;
        if (own && !(row_in_air && air && air->launch)) {
            /* A launch that only an airborne opponent takes is drawn in the air colour. */
            traj_draw(app, c, start_px, start_py, disp_vx, disp_vy, sx, sy, oy, row_in_air ? air_col : theme_c(app->theme, "traj"),
                      row_in_air ? air_col : theme_c(app->theme, "traj_arc"), row_in_air ? air_note : NULL);
        }
        if (ground_arrow) {
            double g_rad = (double)((40 - (ground->vector & 31)) & 31) * (2.0 * CANVAS_PI / 32.0);
            double g_pow = (double)constants_dm_pow_tbl[ground->power & 15];
            traj_draw(app, c, start_px, start_py, g_pow * cos(g_rad) / 150.0 * dir_sign, -(g_pow * sin(g_rad) / 125.0), sx, sy,
                      oy, theme_c(app->theme, "traj"), theme_c(app->theme, "traj_arc"), ground_note);
        } else if (ground && (ground->down || ground->launch)) {
            /* no arrow of its own (only the knockdown differs, or the reaction launches no grounded opponent): a note
               where the hit row's arrow ends (or would start), under the airborne one */
            double tx = own ? start_px + disp_vx * 5.0 * sx : start_px;
            double ty = own ? start_py + disp_vy * 5.0 * sy : start_py;
            canvas_text(tk, c, tx + 4.0, ty + 18.0, ground_note, theme_c(app->theme, "traj"), "Consolas 8 normal");
        }
        if (air && air->launch) {
            double a_rad = (double)((40 - (air->vector & 31)) & 31) * (2.0 * CANVAS_PI / 32.0);
            double a_pow = (double)constants_dm_pow_tbl[air->power & 15];
            double avx = a_pow * cos(a_rad) / 150.0 * dir_sign;
            double avy = -(a_pow * sin(a_rad) / 125.0);
            traj_draw(app, c, start_px, start_py, avx, avy, sx, sy, oy, air_col, air_col, air_note);
            /* the tip, with a handle: a drag of it sets the angle and the power (app_on_canvas_ldrag) */
            app->air_tip_on = true;
            app->air_start_px[0] = start_px;
            app->air_start_px[1] = start_py;
            app->air_tip_px[0] = start_px + avx * 5.0 * sx;
            app->air_tip_px[1] = start_py + avy * 5.0 * sy;
            canvas_rect(tk, c, app->air_tip_px[0] - 4.0, app->air_tip_px[1] - 4.0, app->air_tip_px[0] + 4.0,
                        app->air_tip_px[1] + 4.0, col_handle_fill, air_col, NULL, NULL);
        } else if (air && air->down && !(own && row_in_air)) {
            /* only the knockdown differs: a note where the hit row's arrow ends (or would start) */
            double tx = own ? start_px + disp_vx * 5.0 * sx : start_px;
            double ty = own ? start_py + disp_vy * 5.0 * sy : start_py;
            canvas_text(tk, c, tx + 4.0, ty + 6.0, air_note, air_col, "Consolas 8 normal");
        }
        /* The launch differs against an airborne opponent: a bounce rule that needs one, with a launch of its own
           (launch_rules, src/rules/launch_rules.h). A second arrow, in the air colour. */
        {
            double lx, ly;
            if (air_launch_get(app, app->current_atck_no, &lx, &ly)) {
                double away = face_right ? 1.0 : -1.0;
                double own_x = own ? disp_vx * away : 0.0;
                double own_y = own ? -disp_vy : 0.0;
                double ax = (own_x < lx ? lx : own_x) * away;
                double ay = -(own_y < ly ? ly : own_y);
                if (!own || ax != disp_vx || ay != disp_vy)
                    traj_draw(app, c, start_px, start_py, ax, ay, sx, sy, oy, theme_c(app->theme, "traj_air"),
                              theme_c(app->theme, "traj_air"), "on an airborne opponent");
            }
        }
    }
    return true;
}

static void draw_readout(App *app);

/* The canvas drawn again: its items, then the hover readout on top of them. */
static bool redraw_canvas(App *app)
{
    if (!draw_canvas_items(app)) return false;
    draw_readout(app);
    return true;
}

bool app_try_redraw_canvas(App *app)
{
    return redraw_canvas(app);
}

void app_redraw_canvas(App *app)
{
    if (app->redraws_deferred) {
        app->canvas_owed = true;
        return;
    }
    (void)redraw_canvas(app);
}

void app_defer_redraws(App *app, bool defer)
{
    app->redraws_deferred = defer;
    if (defer) return;
    bool canvas = app->canvas_owed, proj = app->proj_owed, force = app->proj_owed_force;
    app->canvas_owed = app->proj_owed = app->proj_owed_force = false;
    if (proj) app_refresh_projectiles(app, force);
    if (canvas) app_redraw_canvas(app);
}

/* ---- Mouse Hitbox Resizing & Moving (app.py:3599-3769) ---- */

static const char *hit_test_handles(const App *app, double px, double py)
{
    const AppBoxRect *rect = get_screen_rect(app, app->selected_box_slot);
    if (!rect) return NULL;
    double x0 = rect->x0, y0 = rect->y0, x1 = rect->x1, y1 = rect->y1;
    const double tol = 7.0;
    bool on_l = fabs(px - x0) <= tol && (y0 - tol <= py && py <= y1 + tol);
    bool on_r = fabs(px - x1) <= tol && (y0 - tol <= py && py <= y1 + tol);
    bool on_t = fabs(py - y0) <= tol && (x0 - tol <= px && px <= x1 + tol);
    bool on_b = fabs(py - y1) <= tol && (x0 - tol <= px && px <= x1 + tol);
    if (on_t && on_l) return "nw";
    if (on_t && on_r) return "ne";
    if (on_b && on_l) return "sw";
    if (on_b && on_r) return "se";
    if (on_t) return "n";
    if (on_b) return "s";
    if (on_l) return "w";
    if (on_r) return "e";
    if (x0 <= px && px <= x1 && y0 <= py && py <= y1) return "move";
    return NULL;
}

/* The fighter's boxes drawn under (px, py), 4 pixels of margin, in APP_BOX_SLOT_ORDER; their count. Only the editable
 * boxes of box_screen_rects take part: shots and the other overlay items are never picked. */
static size_t boxes_at_point(const App *app, double px, double py, const char *out[8])
{
    size_t n = 0;
    for (size_t i = 0; i < 8; i++) {
        const AppBoxRect *rect = get_screen_rect(app, APP_BOX_SLOT_ORDER[i]);
        if (!rect) continue;
        if (rect->x0 - 4.0 <= px && px <= rect->x1 + 4.0 && rect->y0 - 4.0 <= py && py <= rect->y1 + 4.0)
            out[n++] = APP_BOX_SLOT_ORDER[i];
    }
    return n;
}

/* The place of slot in a list of boxes_at_point; n when it is not there. */
static size_t pick_index(const char *const here[8], size_t n, const char *slot)
{
    size_t i = 0;
    while (i < n && !(slot && !strcmp(here[i], slot))) i++;
    return i;
}

/* Selects slot as a click on the canvas does: the box form follows, the canvas is drawn again, and with more than one
 * box under the pointer the status line names the pick. */
static void pick_box(App *app, const char *slot, const char *const here[8], size_t n)
{
    app->selected_box_slot = slot;
    tkc_var_set(app->tk, app->var_hb_slot, slot);
    app_sync_hitbox_fields_to_ui(app);
    app_redraw_canvas(app);
    if (n > 1) {
        char msg[128];
        snprintf(msg, sizeof msg, "%s selected (%zu of %zu boxes here; click again for the next).", slot,
                 pick_index(here, n, slot) + 1, n);
        app_set_status(app, msg);
    }
}

/* The hover readout: in the canvas's top-left corner, the pointer's place in dots as the box form's X and Y give it (X
 * mirrored with Face Right), and the box a click there would select, with the count of the other boxes under the
 * pointer. Its own tag "readout", not in box_screen_rects, disabled so that it takes no pointer event; nothing while
 * the pointer is off the canvas. */
static void draw_readout(App *app)
{
    if (!app->canvas) return;
    Tkc *tk = app->tk;
    TKC(tk, app->canvas, "delete", "readout");
    if (!app->readout_on) return;
    double sx = 0.0, sy = 0.0;
    bool face_right = false;
    if (!aspect_scales(app, &sx, &sy) || !boolvar_get(tk, app->var_face_right, &face_right)) return;
    double dx = (app->readout_px[0] - app->origin_px_x) / sx, dy = (app->readout_px[1] - app->origin_px_y) / sy;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "x %lld  y %lld", (long long)floor((face_right ? -dx : dx) + 0.5), (long long)floor(dy + 0.5));
    const char *here[8];
    size_t n = boxes_at_point(app, app->readout_px[0], app->readout_px[1], here);
    if (n) {
        size_t i = pick_index(here, n, app->selected_box_slot);
        sb_printf(&sb, "   %s", here[i < n ? i : 0]);
        if (n > 1) sb_printf(&sb, " (+%zu)", n - 1);
    }
    TKC(tk, app->canvas, "create", "text", "6", "4", "-text", sb.s, "-anchor", "nw", "-fill",
        theme_c(app->theme, "muted"), "-font", "Consolas 9", "-tags", "readout", "-state", "disabled");
    sb_free(&sb);
}

void app_on_canvas_leave(App *app)
{
    app->readout_on = false;
    draw_readout(app);
}

/* The pointer is on the handle at the tip of the hit's own airborne launch arrow (draw_canvas_items). */
static bool air_tip_at(const App *app, double x, double y)
{
    if (!app->air_tip_on) return false;
    double dx = x - app->air_tip_px[0], dy = y - app->air_tip_px[1];
    return dx * dx + dy * dy <= 49.0;
}

/* A drag of that handle: the angle (0..31) and power (0..15) whose arrow ends nearest the pointer. */
static void air_tip_drag(App *app, double x, double y)
{
    double sx = 0.0, sy = 0.0;
    bool face_right = false;
    if (!aspect_scales(app, &sx, &sy) || !boolvar_get(app->tk, app->var_face_right, &face_right)) return;
    double dir_sign = face_right ? -1.0 : 1.0;
    double best = 0.0;
    int best_v = -1, best_p = 0;
    for (int v = 0; v < 32; v++) {
        double rad = (double)((40 - v) & 31) * (2.0 * CANVAS_PI / 32.0);
        for (int pw = 0; pw < 16; pw++) {
            double pow_val = (double)constants_dm_pow_tbl[pw];
            double ex = app->air_start_px[0] + pow_val * cos(rad) / 150.0 * dir_sign * 5.0 * sx;
            double ey = app->air_start_px[1] - pow_val * sin(rad) / 125.0 * 5.0 * sy;
            double d = (ex - x) * (ex - x) + (ey - y) * (ey - y);
            if (best_v < 0 || d < best) {
                best = d;
                best_v = v;
                best_p = pw;
            }
        }
    }
    const BounceAir *a = app_air_shown(app);
    if (!a || (a->vector == best_v && a->power == best_p)) return;
    app_air_launch_set(app, best_v, best_p);
    app->drag_moved = true;
    app_update_physics_readouts(app);
    app_redraw_canvas(app);
}

void app_on_canvas_hover(App *app, double x, double y)
{
    if (!app->canvas) return;
    app->readout_on = true;
    app->readout_px[0] = x;
    app->readout_px[1] = y;
    draw_readout(app);
    const char *mode = air_tip_at(app, x, y) ? "air_launch" : hit_test_handles(app, x, y);
    const char *cursor = "";
    if (mode && !strcmp(mode, "air_launch")) cursor = "crosshair";
    else if (mode) {
        if (!strcmp(mode, "nw") || !strcmp(mode, "se")) cursor = "size_nw_se";
        else if (!strcmp(mode, "ne") || !strcmp(mode, "sw")) cursor = "size_ne_sw";
        else if (!strcmp(mode, "n") || !strcmp(mode, "s")) cursor = "sb_v_double_arrow";
        else if (!strcmp(mode, "e") || !strcmp(mode, "w")) cursor = "sb_h_double_arrow";
        else if (!strcmp(mode, "move")) cursor = "fleur";
    }
    TKC(app->tk, app->canvas, "configure", "-cursor", cursor);
}

void app_on_canvas_lpress(App *app, double x, double y)
{
    const char *here[8];
    size_t n_here = boxes_at_point(app, x, y, here);
    /* the box that was selected, under the pointer with others: a click without a drag takes the next */
    bool cycle = n_here > 1 && pick_index(here, n_here, app->selected_box_slot) < n_here;
    app->pick_cycle = false;
    app->drag_past_slop = false;
    app->pick_px[0] = x;
    app->pick_px[1] = y;
    if (air_tip_at(app, x, y) && app->char_data) { /* the airborne launch arrow's tip: a drag sets its angle and power */
        app->drag_mode = "air_launch";
        app->drag_cloned_done = true; /* no box of the frame is touched */
        app->drag_moved = false;
        app_group_edit_free(app);
        app_snapshot_free(app->drag_pre_snapshot);
        app->drag_pre_snapshot = app_capture_snapshot(app);
        app->drag_start_px[0] = x;
        app->drag_start_px[1] = y;
        return;
    }
    const char *mode = hit_test_handles(app, x, y);
    if (!mode) {
        if (n_here) {
            pick_box(app, here[0], here, n_here);
            mode = hit_test_handles(app, x, y);
        } else if (app_shots_click(app, x, y)) {
            return; /* a shot part: its state's row is selected; nothing of it is dragged */
        }
    }
    if (!mode) return;
    CGFrame *fr = app_current_frame(app);
    if (!fr || !app->char_data) return;
    FrameBox *fb = app_get_frame_box(app, fr->box);
    HitBox *hb = NULL;
    int64_t hb_idx = app_resolve_box_for_slot(app, fb, app->selected_box_slot, &hb);
    if (!hb || hb_idx <= 0) return;

    app->drag_mode = mode;
    app->drag_cloned_done = false;
    app->drag_clone = (AppBoxClone){0};
    app->drag_moved = false;
    app_group_edit_free(app); /* a group drag starts at the first motion */
    app_snapshot_free(app->drag_pre_snapshot);
    app->drag_pre_snapshot = app_capture_snapshot(app);
    app->drag_start_px[0] = x;
    app->drag_start_px[1] = y;
    app->pick_cycle = cycle;
    dots_rect_for_box(app, hb, !strcmp(app->selected_box_slot, "push_box"), app->drag_orig_dots);
}

AppBoxClone app_ensure_unshared_for_drag(App *app)
{
    AppBoxClone cloned = {0};
    if (app->drag_cloned_done) return cloned;
    bool clone_shared = false;
    if (!boolvar_get(app->tk, app->var_clone_shared, &clone_shared)) return cloned;
    if (!clone_shared || !app->char_data) return cloned;
    app->drag_cloned_done = true;
    if (!strcmp(app->selected_box_slot, "push_box")) return cloned;
    CGFrame *fr = app_current_frame(app);
    if (!fr) return cloned;

    cloned.fb_others = app_box_other_frames(app, fr->box);
    if (cloned.fb_others) {
        int64_t new_fb = c_data_clone_frame_box(app->char_data, fr->box);
        fr->box = new_fb;
        app->suppress_callbacks = true;
        tkc_var_set_int(app->tk, app->var_fr_box, new_fb);
        app->suppress_callbacks = false;
        app_refresh_timeline(app); /* the strip's shared-box marks follow the frame's own row */
    }
    if (fr->box < 0 || (uint64_t)fr->box >= app->char_data->frame_boxes.n) {
        app_report_error(app, "Drag not started: the frame's FrameBox #%lld is not in the table", (long long)fr->box);
        return cloned;
    }
    FrameBox *fb = &app->char_data->frame_boxes.v[fr->box];
    int64_t raw = app_get_slot_raw(app, fb, app->selected_box_slot);
    int64_t hb_idx = raw & CONST_BOX_MASK;
    int64_t flags = raw & ~CONST_BOX_MASK;
    if (hb_idx > 0) {
        IntVec hb_users = c_data_count_hit_box_users(app->char_data, hb_idx);
        size_t n_hb_users = hb_users.n;
        VEC_FREE(&hb_users);
        if (n_hb_users > 1) {
            if ((uint64_t)hb_idx >= app->char_data->hit_boxes.n) {
                app_report_error(app, "Drag not started: HitBox #%lld is not in the table", (long long)hb_idx);
                return cloned;
            }
            HitBox copy = app->char_data->hit_boxes.v[hb_idx];
            int64_t new_hb_idx = c_data_allocate_hit_box(app->char_data, &copy);
            app_set_slot_raw(app, fb, app->selected_box_slot, flags | new_hb_idx);
            cloned.hb = true;
        }
    }
    return cloned;
}

void app_on_canvas_ldrag(App *app, double x, double y)
{
    if (!app->drag_mode || !app->char_data) return;
    if (!app->drag_past_slop) { /* a click, until the pointer goes more than 3 pixels from the press */
        double mx = x - app->drag_start_px[0], my = y - app->drag_start_px[1];
        if (mx * mx + my * my <= 9.0) return;
        app->drag_past_slop = true;
    }
    if (!strcmp(app->drag_mode, "air_launch")) {
        air_tip_drag(app, x, y);
        return;
    }
    if (!app->drag_cloned_done && !app->group_drag) { /* a range on the strip: the same change on every selected frame */
        int g = app_group_drag_begin(app);
        if (g < 0) {
            app->drag_mode = NULL; /* refused: the drag ends here */
            return;
        }
        if (g > 0) app->drag_cloned_done = true;
    }
    AppBoxClone cloned = app_ensure_unshared_for_drag(app);
    if (cloned.fb_others || cloned.hb) app->drag_clone = cloned; /* later motions of the drag clone nothing */
    CGFrame *fr = app_current_frame(app);
    if (!fr) return;
    FrameBox *fb = app_get_frame_box(app, fr->box);
    HitBox *hb = NULL;
    int64_t hb_idx = app_resolve_box_for_slot(app, fb, app->selected_box_slot, &hb);
    if (!hb || hb_idx <= 0) return;

    double sx = 0.0, sy = 0.0;
    if (!aspect_scales(app, &sx, &sy)) return;
    double dx = (x - app->drag_start_px[0]) / sx;
    double dy = (y - app->drag_start_px[1]) / sy;
    double l = app->drag_orig_dots[0];
    double t = app->drag_orig_dots[1];
    double r = app->drag_orig_dots[2];
    double b = app->drag_orig_dots[3];
    const char *m = app->drag_mode;
    if (!strcmp(m, "move")) {
        l += dx;
        r += dx;
        t += dy;
        b += dy;
    } else {
        if (strchr(m, 'w')) {
            double nl = l + dx;
            l = nl < r - 1.0 ? nl : r - 1.0;
        }
        if (strchr(m, 'e')) {
            double nr = r + dx;
            r = nr > l + 1.0 ? nr : l + 1.0;
        }
        if (strchr(m, 'n')) {
            double nt = t + dy;
            t = nt < b - 1.0 ? nt : b - 1.0;
        }
        if (strchr(m, 's')) {
            double nb = b + dy;
            b = nb > t + 1.0 ? nb : t + 1.0;
        }
    }

    int64_t new_nx = (int64_t)pyfloat_round((l + r) / 2.0, 0);
    int64_t new_w = (int64_t)pyfloat_round((r - l) / 2.0, 0);
    if (new_w < 1) new_w = 1;
    int64_t new_ny = (int64_t)pyfloat_round((t + b) / 2.0, 0);
    int64_t new_h = (int64_t)pyfloat_round((b - t) / 2.0, 0);
    if (new_h < 1) new_h = 1;

    bool face_right = false;
    if (!boolvar_get(app->tk, app->var_face_right, &face_right)) return;
    HitBox nb = {face_right ? -new_nx : new_nx, new_w, !strcmp(app->selected_box_slot, "push_box") ? -new_ny : new_ny,
                 new_h};
    if (app->group_drag) {
        if (!app_group_drag_motion(app, hb_idx, &nb)) return; /* out of range on a selected frame: this motion is not taken */
    } else {
        *hb = nb;
    }

    app->drag_moved = true;
    app->dirty_data = true;
    app_sync_hitbox_fields_to_ui(app);
    app_redraw_canvas(app);
}

void app_on_canvas_lrelease(App *app)
{
    const char *group_name = app_group_drag_end(app, app->drag_moved && app->drag_pre_snapshot);
    if (app->drag_moved && app->drag_pre_snapshot) {
        const char *verb = app->drag_mode && !strcmp(app->drag_mode, "move") ? "move" : "resize";
        bool air_drag = app->drag_mode && !strcmp(app->drag_mode, "air_launch");
        app_snapshot_set_name(app->drag_pre_snapshot, air_drag ? "airborne launch" : group_name ? group_name
                                                               : app_undo_box_name(verb, app->selected_box_slot));
        VEC_PUSH(&app->undo_stack, app->drag_pre_snapshot);
        app->drag_pre_snapshot = NULL;
        while (app->undo_stack.n > CANVAS_UNDO_LIMIT) {
            EditorSnapshot *oldest = app->undo_stack.v[0];
            forget_burst_snap(app, oldest);
            app_snapshot_free(oldest);
            memmove(app->undo_stack.v, app->undo_stack.v + 1, (app->undo_stack.n - 1) * sizeof *app->undo_stack.v);
            app->undo_stack.n--;
        }
        for (size_t i = 0; i < app->redo_stack.n; i++) {
            forget_burst_snap(app, app->redo_stack.v[i]);
            app_snapshot_free(app->redo_stack.v[i]);
        }
        app->redo_stack.n = 0;
        app_update_undo_buttons(app);
        if (!air_drag && (app->drag_clone.fb_others || app->drag_clone.hb)) { /* a group drag has its own status */
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "%s %s on this frame.", !strcmp(verb, "move") ? "Moved" : "Resized",
                      app_undo_box_name("", app->selected_box_slot));
            app_box_clone_note(&sb, app->drag_clone);
            sb_puts(&sb, " Ctrl+Z to undo.");
            app_set_status(app, sb.s);
            sb_free(&sb);
        }
    } else if (app->drag_pre_snapshot) {
        app_snapshot_free(app->drag_pre_snapshot);
        app->drag_pre_snapshot = NULL;
    }
    bool cycle = app->pick_cycle && app->drag_mode && !app->drag_past_slop;
    app->drag_mode = NULL;
    app->drag_cloned_done = false;
    app->drag_clone = (AppBoxClone){0};
    app->drag_moved = false;
    app->pick_cycle = false;
    app->drag_past_slop = false;
    if (cycle) { /* a click on the selected box: the next box under the pointer, after the last the first */
        const char *here[8];
        size_t n = boxes_at_point(app, app->pick_px[0], app->pick_px[1], here);
        size_t i = pick_index(here, n, app->selected_box_slot);
        if (n > 1 && i < n) pick_box(app, here[(i + 1) % n], here, n);
    }
}

void app_on_canvas_pan_start(App *app, double x, double y)
{
    app->drag_pan_origin[0] = x - app->origin_px_x;
    app->drag_pan_origin[1] = y - app->origin_px_y;
}

void app_on_canvas_pan_move(App *app, double x, double y)
{
    double ox = x - app->drag_pan_origin[0];
    double oy = y - app->drag_pan_origin[1];
    /* a motion that moves the origin is a pan by hand: from here on it stays where the user puts it */
    if (ox != app->origin_px_x || oy != app->origin_px_y) app->view_auto = false;
    app->origin_px_x = ox;
    app->origin_px_y = oy;
    app_redraw_canvas(app);
}

/* ---- Layers and zoom keys (key_actions.py:359-387) ---- */

void app_toggle_layer(App *app, int n)
{
    if (n < 1 || n > 8) return;
    const char *slot = APP_BOX_SLOT_ORDER[n - 1];
    const char *var = app->var_show_layer[n - 1];
    bool cur = false;
    if (!boolvar_get(app->tk, var, &cur)) return;
    tkc_var_set(app->tk, var, cur ? "0" : "1");
    if (!redraw_canvas(app)) return;
    bool now = false;
    if (!boolvar_get(app->tk, var, &now)) return;
    char msg[64];
    snprintf(msg, sizeof msg, "Layer %d (%s): %s.", n, slot, now ? "shown" : "hidden");
    app_set_status(app, msg);
}

void app_key_layer(App *app)
{
    const char *k = app->key_ctx_keysym;
    if (!k || !*k) return;
    for (const char *p = k; *p; p++) {
        if (!isdigit((unsigned char)*p)) return;
    }
    int64_t n = 0;
    if (util_py_int(k, 10, &n) && n >= 1 && n <= 8) app_toggle_layer(app, (int)n);
}

static void zoom(App *app, int delta)
{
    int64_t zv = 0;
    if (!intvar_get(app->tk, app->var_zoom, &zv)) return;
    int64_t z = zv ? zv : 3;
    if (z <= ZOOM_MIN - delta) z = ZOOM_MIN;
    else if (z >= ZOOM_MAX - delta) z = ZOOM_MAX;
    else z += delta;
    tkc_var_set_int(app->tk, app->var_zoom, z);
    view_follow(app);
    if (!redraw_canvas(app)) return;
    char msg[32];
    snprintf(msg, sizeof msg, "Zoom %lld.", (long long)z);
    app_set_status(app, msg);
}

void app_key_zoom_in(App *app)
{
    zoom(app, 1);
}

void app_key_zoom_out(App *app)
{
    zoom(app, -1);
}
