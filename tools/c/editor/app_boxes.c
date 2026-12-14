/* app_boxes: the hitbox editor and its slot controls (tools/move_editor/app.py:1386-1453, 3774-3963;
 * key_actions.py:244-357).
 *
 * Where it differs from app.py, and why:
 * - wired spinboxes (HitBox ID, X, Half-W, Y, Half-H, Lift) get no -command at creation; app_wire installs it so
 *   each arrow click runs commit("spin") -> apply once;
 * - a Tk variable read or int parse that would raise TclError / ValueError in Python, or an out-of-range FrameBox /
 *   HitBox index (including pushbox edits past hit_boxes.n), rejects the edit before modifying the model;
 * - app->selected_box_slot is always kept as a canonical static APP_BOX_SLOT_ORDER string pointer so tkc_var_get's
 *   transient buffer can never dangle;
 * - app_sync_hitbox_fields_to_ui resets suppress_callbacks on every exit path and skips cb_hb_slot configuration if
 *   cb_hb_slot is NULL;
 * - the share label counts the frames that name the frame's FrameBox outside the frame strip's range
 *   (app_strip_box_uses: "FrameBox#87 shared with 7 frames outside the selection"), where the Python counts sequences;
 *   cloning a shared FrameBox redraws the strip, whose blocks mark the frames that share it;
 * - an edit of the frame on show changes only that frame (the user's ruling of 2026-12-14): with Clone Shared on Edit on,
 *   a FrameBox that any other frame names, in another animation or in the same one, is cloned first (the Python clones it
 *   only when another animation names it), and the status line says so (app_box_clone_note). An apply that would change
 *   nothing, and Remove Box on an empty slot, make no undo step and no clone;
 * - with a range of blocks on the strip (app_group_edit.c, none of it in the Python), the arrow keys and Alt+arrows give
 *   the slot's box on every selected frame the same change (nudge_group; refused, nothing changed, when a box would
 *   leave the form's range, where a single box's half size stops at 1), and X, Y, Half-W, Half-H and HitBox ID typed
 *   into the form are set in each (coords_group, id_group), each as one undo step named for the frames; a burst of keys
 *   joins one step only within one range. The flags, the lift, Add, Remove and Clone stay on the frame on show. */
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "field_bits.h"

/* THROW_PROX_LABEL (app.py:173) */
static const char THROW_PROX_LABEL[] = "atck_box2 (THROW/PROX 0x8000, not a hitbox)";
/* _refresh_hb_slot_selector note (app.py:3789) */
static const char THROW_PROX_NOTE[] =
    "Throw/proximity box: bit 0x8000 makes the engine ignore it as an attack hitbox.";

/* key_actions.py:19-21 */
static const double BURST_SECONDS = 1.0;
enum { BOX_STEP = 1, BOX_STEP_BIG = 8 };

static const char *const B3_LABELS[4] = {
    "0x0000 (Type 4)",
    "0x2000 (Type 5)",
    "0x4000 (Type 6)",
    "0x6000 (Type 7)",
};

static const char *const PUSH_STANCE_LABELS[4] = {
    "0: Stand (252)",
    "1: Crouch (253)",
    "2: Air (254)",
    "3: Down (255)",
};

/* ---- helpers ---- */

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

static void attach_field_tip(App *app, const char *widget, const char *key)
{
    const char *text = tooltip_field(key);
    if (text && *text) tooltip_attach(app->tips, widget, text);
}

static const char *canonical_slot(const char *slot)
{
    if (!slot) return APP_BOX_SLOT_ORDER[0];
    for (size_t i = 0; i < 8; i++) {
        if (!strcmp(slot, APP_BOX_SLOT_ORDER[i])) return APP_BOX_SLOT_ORDER[i];
    }
    return APP_BOX_SLOT_ORDER[0];
}

size_t app_box_other_frames(App *app, int64_t fb_idx)
{
    size_t n = app_strip_box_uses(app, fb_idx, NULL);
    return n > 1 ? n - 1 : 0;
}

void app_box_clone_note(StrBuf *sb, AppBoxClone c)
{
    if (c.fb_others)
        sb_printf(sb, " FrameBox cloned because %zu other frame%s it.", c.fb_others,
                  c.fb_others == 1 ? " uses" : "s use");
    if (c.hb) sb_puts(sb, " HitBox cloned because other FrameBoxes use it.");
}

/* The status line of an edit that says nothing else: only when it cloned a row, so the clone is not hidden. */
static void clone_status(App *app, const char *done, AppBoxClone c)
{
    if (!c.fb_others && !c.hb) return;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s on this frame.", done);
    app_box_clone_note(&sb, c);
    sb_puts(&sb, " Ctrl+Z to undo.");
    app_set_status(app, sb.s);
    sb_free(&sb);
}

static size_t count_hb_users(const CharSourceData *cd, int64_t hb_idx)
{
    IntVec u = c_data_count_hit_box_users(cd, hb_idx);
    size_t n = u.n;
    VEC_FREE(&u);
    return n;
}

/* With Clone Shared on Edit on, a FrameBox that any other frame names (of this animation or another) is cloned for the
 * frame on show; *cloned says what was done. False: the switch cannot be read (reported). */
static bool maybe_clone_fb(App *app, CGFrame *fr, AppBoxClone *cloned)
{
    *cloned = (AppBoxClone){0};
    bool clone_shared = false;
    if (!boolvar_get(app->tk, app->var_clone_shared, &clone_shared)) return false;
    cloned->fb_others = clone_shared ? app_box_other_frames(app, fr->box) : 0;
    if (cloned->fb_others) fr->box = c_data_clone_frame_box(app->char_data, fr->box);
    return true;
}

/* Check clone prerequisites before a form edit creates its undo snapshot: *others is how many other frames name the
 * FrameBox that the edit must clone (0: no clone). */
static bool box_form_prepare(App *app, const CGFrame *fr, size_t *others)
{
    if (fr->box < 0 || (uint64_t)fr->box >= app->char_data->frame_boxes.n) {
        app_set_status(app, "Invalid FrameBox index");
        return false;
    }
    bool shared;
    if (!boolvar_get(app->tk, app->var_clone_shared, &shared)) return false;
    *others = shared ? app_box_other_frames(app, fr->box) : 0;
    if (*others && app->char_data->frame_boxes.n > UINT16_MAX) {
        app_set_status(app, "FrameBox table is full");
        return false;
    }
    return true;
}

static bool key_shift(const App *app)
{
    return (app->key_ctx_state & 0x1u) != 0;
}

static bool arrow_delta(const char *keysym, int *dx, int *dy)
{
    if (!keysym) return false;
    if (!strcmp(keysym, "Left")) {
        *dx = -1;
        *dy = 0;
        return true;
    }
    if (!strcmp(keysym, "Right")) {
        *dx = 1;
        *dy = 0;
        return true;
    }
    if (!strcmp(keysym, "Up")) {
        *dx = 0;
        *dy = -1;
        return true;
    }
    if (!strcmp(keysym, "Down")) {
        *dx = 0;
        *dy = 1;
        return true;
    }
    return false;
}

/* ---- static forward declarations for widget callbacks ---- */

static void on_hb_slot_selected(App *app);
static void on_push_stance_changed(App *app);
static void clone_current_frame_box(App *app);
static void remove_box_from_slot(App *app);
static void on_hb_id_changed(App *app);
static void on_hb_coords_changed(App *app);
static bool id_group(App *app, int64_t new_id);

static bool ev_hb_slot_selected(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    on_hb_slot_selected(ctx);
    return false;
}

static bool ev_hb_flags(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_on_hb_flags_changed(ctx);
    return false;
}

static bool ev_push_stance(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    on_push_stance_changed(ctx);
    return false;
}

static void cmd_add_box(void *ctx)
{
    app_add_box_to_slot(ctx);
}

static void cmd_remove_box(void *ctx)
{
    remove_box_from_slot(ctx);
}

static void cmd_clone_fb(void *ctx)
{
    clone_current_frame_box(ctx);
}

static void cmd_hb_id(void *ctx)
{
    on_hb_id_changed(ctx);
}

static void cmd_hb_flags(void *ctx)
{
    app_on_hb_flags_changed(ctx);
}

static void cmd_hb_lift(void *ctx)
{
    app_on_hb_lift_changed(ctx);
}

static void cmd_hb_coords(void *ctx)
{
    on_hb_coords_changed(ctx);
}

/* ---- app_build_hitbox_editor (app.py:1386-1452) ---- */

void app_build_hitbox_editor(App *app, const char *parent)
{
    Tkc *tk = app->tk;
    const char *hb_frame = TKW(tk, "ttk::labelframe", parent, "labelframe", "-text",
                               "Hitbox Editor (drag edges/corners on the canvas or edit the numbers)", "-padding", "4");
    TKC(tk, "pack", hb_frame, "-fill", "x", "-pady", "3");

    /* Row 0: Slot combobox + throw/prox note */
    const char *hb_r0 = tkc_widget(tk, "ttk::frame", hb_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", hb_r0, "-fill", "x", "-pady", "0 3");
    const char *lbl_slot = TKW(tk, "ttk::label", hb_r0, "label", "-text", "Slot:");
    TKC(tk, "pack", lbl_slot, "-side", "left");

    char *slot_vals = tkc_list(APP_BOX_SLOT_ORDER, 8);
    app->cb_hb_slot = TKW(tk, "ttk::combobox", hb_r0, "combobox", "-textvariable", app->var_hb_slot_disp, "-values",
                          slot_vals, "-state", "readonly", "-width", "34");
    free(slot_vals);
    TKC(tk, "pack", app->cb_hb_slot, "-side", "left", "-padx", "2 6");
    tkc_bind(tk, app->cb_hb_slot, "<<ComboboxSelected>>", false, ev_hb_slot_selected, app);
    attach_field_tip(app, app->cb_hb_slot, "hb_slot");

    const char *note_font_parts[3] = {"Segoe UI", "8", "bold"};
    char *note_font = tkc_list(note_font_parts, 3);
    const char *lbl_note = TKW(tk, "ttk::label", hb_r0, "label", "-textvariable", app->var_hb_slot_note, "-style",
                               "Accent.TLabel", "-font", note_font);
    free(note_font);
    TKC(tk, "pack", lbl_note, "-side", "left");
    attach_field_tip(app, lbl_note, "hb_throw_prox");

    /* Row 1: Add / Remove / Clone, HitBox ID, Throw Box, Body3 Type */
    const char *hb_r1 = tkc_widget(tk, "ttk::frame", hb_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", hb_r1, "-fill", "x");

    const char *b_add = tkc_path(tk, hb_r1, "button");
    TKC(tk, "ttk::button", b_add, "-text", "Add Box", "-command", tkc_command(tk, b_add, cmd_add_box, app));
    TKC(tk, "pack", b_add, "-side", "left", "-padx", "2");

    const char *b_rem = tkc_path(tk, hb_r1, "button");
    TKC(tk, "ttk::button", b_rem, "-text", "Remove Box", "-command", tkc_command(tk, b_rem, cmd_remove_box, app));
    TKC(tk, "pack", b_rem, "-side", "left", "-padx", "2");

    const char *b_cln = tkc_path(tk, hb_r1, "button");
    TKC(tk, "ttk::button", b_cln, "-text", "Clone FrameBox", "-command", tkc_command(tk, b_cln, cmd_clone_fb, app));
    TKC(tk, "pack", b_cln, "-side", "left", "-padx", "2 8");

    const char *lbl_hbid = TKW(tk, "ttk::label", hb_r1, "label", "-text", "HitBox ID:");
    TKC(tk, "pack", lbl_hbid, "-side", "left");
    const char *sp_hbid = TKW(tk, "ttk::spinbox", hb_r1, "spinbox", "-from", "0", "-to", "8191", "-textvariable",
                              app->var_hb_id, "-width", "5");
    TKC(tk, "pack", sp_hbid, "-side", "left", "-padx", "2 6");
    app_wire(app, sp_hbid, app->var_hb_id, cmd_hb_id, app, true, 0, 8191, "HitBox ID", false, true);

    const char *chk_throw = tkc_path(tk, hb_r1, "checkbutton");
    TKC(tk, "ttk::checkbutton", chk_throw, "-text", "Throw Box (0x8000)", "-variable", app->var_hb_throw_bit,
        "-command", tkc_command(tk, chk_throw, cmd_hb_flags, app));
    TKC(tk, "pack", chk_throw, "-side", "left", "-padx", "4");

    const char *lbl_b3 = TKW(tk, "ttk::label", hb_r1, "label", "-text", "Body3 Type:");
    TKC(tk, "pack", lbl_b3, "-side", "left");
    char *b3_vals = tkc_list(B3_LABELS, 4);
    const char *cb_b3 = TKW(tk, "ttk::combobox", hb_r1, "combobox", "-textvariable", app->var_hb_body3_type, "-values",
                            b3_vals, "-state", "readonly", "-width", "15");
    free(b3_vals);
    TKC(tk, "pack", cb_b3, "-side", "left", "-padx", "2");
    tkc_bind(tk, cb_b3, "<<ComboboxSelected>>", false, ev_hb_flags, app);

    /* Row 2: X / Half-W / Y / Half-H, Push Stance, Share Info */
    const char *hb_r2 = tkc_widget(tk, "ttk::frame", hb_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", hb_r2, "-fill", "x", "-pady", "3 0");

    const struct {
        const char *lbl;
        const char *name;
        const char *var;
    } coord_fields[4] = {
        {"X:", "X", app->var_hb_x},
        {"Half-W:", "Half-W", app->var_hb_w},
        {"Y:", "Y", app->var_hb_y},
        {"Half-H:", "Half-H", app->var_hb_h},
    };
    for (size_t i = 0; i < 4; i++) {
        const char *lbl = TKW(tk, "ttk::label", hb_r2, "label", "-text", coord_fields[i].lbl);
        TKC(tk, "pack", lbl, "-side", "left");
        const char *sp = TKW(tk, "ttk::spinbox", hb_r2, "spinbox", "-from", "-2048", "-to", "2048", "-textvariable",
                             coord_fields[i].var, "-width", "6");
        TKC(tk, "pack", sp, "-side", "left", "-padx", "2 6");
        app_wire(app, sp, coord_fields[i].var, cmd_hb_coords, app, true, -2048, 2048, coord_fields[i].name, false,
                 true);
    }

    const char *lbl_ps = TKW(tk, "ttk::label", hb_r2, "label", "-text", "Push Stance:");
    TKC(tk, "pack", lbl_ps, "-side", "left");
    char *ps_vals = tkc_list(PUSH_STANCE_LABELS, 4);
    const char *cb_ps = TKW(tk, "ttk::combobox", hb_r2, "combobox", "-textvariable", app->var_hb_push_stance, "-values",
                            ps_vals, "-state", "readonly", "-width", "16");
    free(ps_vals);
    TKC(tk, "pack", cb_ps, "-side", "left", "-padx", "2 6");
    tkc_bind(tk, cb_ps, "<<ComboboxSelected>>", false, ev_push_stance, app);

    const char *lbl_share = TKW(tk, "ttk::label", hb_r2, "label", "-textvariable", app->var_hb_share_info, "-style",
                                "Muted.TLabel");
    TKC(tk, "pack", lbl_share, "-side", "left", "-padx", "4");

    /* Row 3: Turned lift, Lift spinbox, Lift note */
    const char *hb_r3 = tkc_widget(tk, "ttk::frame", hb_frame, "frame", (const char *)NULL);
    TKC(tk, "pack", hb_r3, "-fill", "x", "-pady", "3 0");

    const char *chk_lift = tkc_path(tk, hb_r3, "checkbutton");
    TKC(tk, "ttk::checkbutton", chk_lift, "-text", "Turned lift", "-variable", app->var_hb_lift_on, "-command",
        tkc_command(tk, chk_lift, cmd_hb_flags, app));
    TKC(tk, "pack", chk_lift, "-side", "left", "-padx", "4");

    const char *lbl_lift = TKW(tk, "ttk::label", hb_r3, "label", "-text", "Lift:");
    TKC(tk, "pack", lbl_lift, "-side", "left");
    const char *sp_lift = TKW(tk, "ttk::spinbox", hb_r3, "spinbox", "-from", "0", "-to", "255", "-textvariable",
                              app->var_hb_lift, "-width", "4");
    TKC(tk, "pack", sp_lift, "-side", "left", "-padx", "2 6");
    app_wire(app, sp_lift, app->var_hb_lift, cmd_hb_lift, app, true, 0, 255, "Lift", false, true);

    const char *lbl_lnote = TKW(tk, "ttk::label", hb_r3, "label", "-textvariable", app->var_hb_lift_note, "-style",
                                "Muted.TLabel");
    TKC(tk, "pack", lbl_lnote, "-side", "left", "-padx", "4");
}

/* ---- Hitbox Slot Controls (app.py:3774-3962) ---- */

static void on_hb_slot_selected(App *app)
{
    Tkc *tk = app->tk;
    if (app->cb_hb_slot) {
        int64_t idx = -1;
        TKC(tk, app->cb_hb_slot, "current");
        if (tkc_result_int(tk, &idx) && idx >= 0 && idx < 8)
            tkc_var_set(tk, app->var_hb_slot, APP_BOX_SLOT_ORDER[idx]);
    }
    app->selected_box_slot = canonical_slot(tkc_var_get(tk, app->var_hb_slot));
    app_sync_hitbox_fields_to_ui(app);
    app_redraw_canvas(app);
}

static void refresh_hb_slot_selector(App *app, const FrameBox *fb)
{
    Tkc *tk = app->tk;
    bool is_throw2 = (fb->atck_box2 & 0x8000) != 0;
    const char *labels[8];
    for (size_t i = 0; i < 8; i++) {
        labels[i] = (i == 1 && is_throw2) ? THROW_PROX_LABEL : APP_BOX_SLOT_ORDER[i];
    }
    if (app->cb_hb_slot) {
        char *vals = tkc_list(labels, 8);
        bool ok = TKC_TRY(tk, app->cb_hb_slot, "configure", "-values", vals);
        free(vals);
        if (!ok) util_die("tk: %s", tkc_error(tk));
    }
    char *slot = util_xstrdup(tkc_var_get(tk, app->var_hb_slot));
    const char *disp = slot;
    for (size_t i = 0; i < 8; i++) {
        if (!strcmp(slot, APP_BOX_SLOT_ORDER[i])) {
            disp = labels[i];
            break;
        }
    }
    tkc_var_set(tk, app->var_hb_slot_disp, disp);
    free(slot);
    tkc_var_set(tk, app->var_hb_slot_note, is_throw2 ? THROW_PROX_NOTE : "");
}

static void on_push_stance_changed(App *app)
{
    Tkc *tk = app->tk;
    char *text = util_xstrdup(tkc_var_get(tk, app->var_hb_push_stance));
    char *colon = strchr(text, ':');
    if (colon) *colon = '\0';
    int64_t st = 0;
    bool ok = util_py_int(text, 10, &st);
    if (!ok) {
        app_report_error(app, "Push stance not changed: \"%s\" does not start with a number", text);
        free(text);
        return;
    }
    free(text);
    if (st < 0) st = 0;
    if (st > 3) st = 3;
    app->selected_push_stance = (int)st;
    app->selected_box_slot = APP_BOX_SLOT_ORDER[7]; /* "push_box" */
    tkc_var_set(tk, app->var_hb_slot, "push_box");
    app_sync_hitbox_fields_to_ui(app);
    app_redraw_canvas(app);
}

void app_sync_hitbox_fields_to_ui(App *app)
{
    CGFrame *fr = app_current_frame(app);
    if (!fr || !app->char_data) return;
    FrameBox *fb = app_get_frame_box(app, fr->box);
    HitBox *hb = NULL;
    int64_t hb_idx = app_resolve_box_for_slot(app, fb, app->selected_box_slot, &hb);
    refresh_hb_slot_selector(app, fb);

    Tkc *tk = app->tk;
    app->suppress_callbacks = true;
    tkc_var_set_int(tk, app->var_hb_id, hb_idx);
    if (hb) {
        tkc_var_set_int(tk, app->var_hb_x, hb->x);
        tkc_var_set_int(tk, app->var_hb_w, hb->w);
        tkc_var_set_int(tk, app->var_hb_y, hb->y);
        tkc_var_set_int(tk, app->var_hb_h, hb->h);
    } else {
        tkc_var_set_int(tk, app->var_hb_x, 0);
        tkc_var_set_int(tk, app->var_hb_w, 0);
        tkc_var_set_int(tk, app->var_hb_y, 0);
        tkc_var_set_int(tk, app->var_hb_h, 0);
    }
    tkc_var_set(tk, app->var_hb_throw_bit, (fb->atck_box2 & 0x8000) ? "1" : "0");

    int64_t b3_hi = fb->body_box3 & 0x6000;
    const char *b3_label = B3_LABELS[0];
    if (b3_hi == 0x2000) b3_label = B3_LABELS[1];
    else if (b3_hi == 0x4000) b3_label = B3_LABELS[2];
    else if (b3_hi == 0x6000) b3_label = B3_LABELS[3];
    tkc_var_set(tk, app->var_hb_body3_type, b3_label);

    int64_t lift = 0;
    bool has_lift = field_bits_catch2_lift(fb->catch_box2, &lift);
    tkc_var_set(tk, app->var_hb_lift_on, has_lift ? "1" : "0");
    tkc_var_set_int(tk, app->var_hb_lift, has_lift ? lift : 0);

    int64_t group = app->current_action ? app->current_action->group : -1;
    char *lnote = field_bits_lift_note(group, app->current_frame_idx - app_current_state_first_frame(app), fr->box);
    tkc_var_set(tk, app->var_hb_lift_note, lnote);
    free(lnote);

    size_t outside = 0;
    app_strip_box_uses(app, fr->box, &outside); /* every frame that names the row, less those of the strip's range */
    size_t hb_users = count_hb_users(app->char_data, hb_idx);
    char info[160];
    if (outside)
        snprintf(info, sizeof info,
                 "FrameBox#%lld shared with %zu frame%s outside the selection | HitBox#%lld by %zu fboxes",
                 (long long)fr->box, outside, outside == 1 ? "" : "s", (long long)hb_idx, hb_users);
    else
        snprintf(info, sizeof info, "FrameBox#%lld not used outside the selection | HitBox#%lld by %zu fboxes",
                 (long long)fr->box, (long long)hb_idx, hb_users);
    tkc_var_set(tk, app->var_hb_share_info, info);
    app->suppress_callbacks = false;
}

static void clone_current_frame_box(App *app)
{
    CGFrame *fr = app_current_frame(app);
    if (!fr || !app->char_data) return;
    app_push_undo(app, "clone frame box");
    int64_t new_fb = c_data_clone_frame_box(app->char_data, fr->box);
    fr->box = new_fb;
    app->dirty_data = true;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app); /* the shared-box marks */
    if (!app_try_redraw_canvas(app)) return;
    char msg[128];
    snprintf(msg, sizeof msg, "Cloned FrameBox into new row #%lld for current frame.", (long long)new_fb);
    app_set_status(app, msg);
}

void app_add_box_to_slot(App *app)
{
    CGFrame *fr = app_current_frame(app);
    if (!fr || !app->char_data) return;
    if (!strcmp(app->selected_box_slot, "push_box")) {
        tkc_msg_info(app->tk, NULL, "Pushbox",
                     "Pushbox slots (252..255) always exist; edit its coordinates directly.");
        return;
    }
    app_push_undo(app, app_undo_box_name("add", app->selected_box_slot));
    AppBoxClone cloned;
    if (!maybe_clone_fb(app, fr, &cloned)) return;
    if (fr->box < 0 || (uint64_t)fr->box >= app->char_data->frame_boxes.n) {
        app_report_error(app, "Box not added: the frame's FrameBox #%lld is not in the table", (long long)fr->box);
        return;
    }
    FrameBox *fb = &app->char_data->frame_boxes.v[fr->box];
    HitBox default_hb = strstr(app->selected_box_slot, "atck") ? (HitBox){-40, 28, -55, 22} : (HitBox){0, 26, -50, 30};
    int64_t new_id = c_data_allocate_hit_box(app->char_data, &default_hb);
    int64_t flags = app_get_slot_raw(app, fb, app->selected_box_slot) & ~CONST_BOX_MASK;
    app_set_slot_raw(app, fb, app->selected_box_slot, flags | new_id);
    app->dirty_data = true;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    if (!app_try_redraw_canvas(app)) return;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Added HitBox #%lld to %s (FrameBox #%lld).", (long long)new_id, app->selected_box_slot,
              (long long)fr->box);
    app_box_clone_note(&sb, cloned);
    app_set_status(app, sb.s);
    sb_free(&sb);
}

static void remove_box_from_slot(App *app)
{
    CGFrame *fr = app_current_frame(app);
    if (!fr || !app->char_data) return;
    if (!strcmp(app->selected_box_slot, "push_box")) {
        tkc_msg_info(app->tk, NULL, "Pushbox", "Pushbox cannot be removed; set w=0, h=0 if needed.");
        return;
    }
    if (!app_get_slot_raw(app, app_get_frame_box(app, fr->box), app->selected_box_slot)) {
        char none[128]; /* nothing to remove: no undo step and no clone of a shared row */
        snprintf(none, sizeof none, "%s has no box on this frame.", app->selected_box_slot);
        app_set_status(app, none);
        return;
    }
    app_push_undo(app, app_undo_box_name("delete", app->selected_box_slot));
    AppBoxClone cloned;
    if (!maybe_clone_fb(app, fr, &cloned)) return;
    if (fr->box < 0 || (uint64_t)fr->box >= app->char_data->frame_boxes.n) {
        app_report_error(app, "Box not removed: the frame's FrameBox #%lld is not in the table", (long long)fr->box);
        return;
    }
    FrameBox *fb = &app->char_data->frame_boxes.v[fr->box];
    app_set_slot_raw(app, fb, app->selected_box_slot, 0);
    app->dirty_data = true;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    if (!app_try_redraw_canvas(app)) return;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Cleared %s on FrameBox #%lld.", app->selected_box_slot, (long long)fr->box);
    app_box_clone_note(&sb, cloned);
    app_set_status(app, sb.s);
    sb_free(&sb);
}

static void on_hb_id_changed(App *app)
{
    if (app->suppress_callbacks || !app->char_data) return;
    CGFrame *fr = app_current_frame(app);
    if (!fr || !strcmp(app->selected_box_slot, "push_box")) return;
    int64_t new_id = 0;
    AppBoxClone cloned = {0};
    if (!intvar_get(app->tk, app->var_hb_id, &new_id) || new_id < 0 || new_id > CONST_BOX_MASK ||
        !box_form_prepare(app, fr, &cloned.fb_others)) return;
    if (id_group(app, new_id)) return;
    if ((app_get_slot_raw(app, &app->char_data->frame_boxes.v[fr->box], app->selected_box_slot) & CONST_BOX_MASK) ==
        new_id)
        return; /* the slot already names it: no edit, so no clone */
    app_push_undo(app, app_undo_box_name("id of", app->selected_box_slot));
    while ((uint64_t)new_id >= app->char_data->hit_boxes.n) {
        HitBox zero = {0, 0, 0, 0};
        VEC_PUSH(&app->char_data->hit_boxes, zero);
    }
    if (cloned.fb_others) fr->box = c_data_clone_frame_box(app->char_data, fr->box);
    FrameBox *fb = &app->char_data->frame_boxes.v[fr->box];
    int64_t flags = app_get_slot_raw(app, fb, app->selected_box_slot) & ~CONST_BOX_MASK;
    app_set_slot_raw(app, fb, app->selected_box_slot, flags | new_id);
    app->dirty_data = true;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
    char done[64];
    snprintf(done, sizeof done, "Set HitBox ID %lld of %s", (long long)new_id,
             app_undo_box_name("", app->selected_box_slot));
    clone_status(app, done, cloned);
}

void app_on_hb_flags_changed(App *app)
{
    if (app->suppress_callbacks || !app->char_data) return;
    CGFrame *fr = app_current_frame(app);
    if (!fr) return;
    AppBoxClone cloned = {0};
    if (!box_form_prepare(app, fr, &cloned.fb_others)) return;
    FrameBox candidate = app->char_data->frame_boxes.v[fr->box];
    FrameBox *fb = &candidate;
    bool throw_bit = false;
    if (!boolvar_get(app->tk, app->var_hb_throw_bit, &throw_bit)) return;
    fb->atck_box2 = field_bits_merge_bits(fb->atck_box2, throw_bit ? 0x8000 : 0, 0x8000);

    StrList parts = util_py_split_ws(tkc_var_get(app->tk, app->var_hb_body3_type));
    int64_t b3_hi = 0;
    bool b3_ok = parts.n > 0 && app_parse_int(parts.v[0], &b3_hi) &&
                 b3_hi >= 0 && !(b3_hi & ~0x6000);
    if (!b3_ok) {
        app_report_error(app, "Hitbox flags not applied: \"%s\" is not a body box type", parts.n ? parts.v[0] : "");
        strlist_free(&parts);
        return;
    }
    strlist_free(&parts);
    fb->body_box3 = field_bits_merge_bits(fb->body_box3, b3_hi, 0x6000);

    bool lift_on = false;
    if (!boolvar_get(app->tk, app->var_hb_lift_on, &lift_on)) return;
    if (lift_on) {
        int64_t lv = 0;
        if (!intvar_get(app->tk, app->var_hb_lift, &lv) || lv < 0 || lv > 255) return;
        fb->catch_box2 = field_bits_with_catch2_lift(fb->catch_box2, true, lv);
    } else {
        fb->catch_box2 = field_bits_with_catch2_lift(fb->catch_box2, false, 0);
    }

    if (!memcmp(&candidate, &app->char_data->frame_boxes.v[fr->box], sizeof candidate)) { /* no edit, so no clone */
        app_sync_frame_to_ui(app);
        app_redraw_canvas(app);
        return;
    }
    app_push_undo(app, app_undo_box_name("flags of", app->selected_box_slot));
    if (cloned.fb_others) fr->box = c_data_clone_frame_box(app->char_data, fr->box);
    app->char_data->frame_boxes.v[fr->box] = candidate;
    app->dirty_data = true;
    app_sync_frame_to_ui(app);
    if (cloned.fb_others) app_refresh_timeline(app); /* the shared-box marks */
    app_redraw_canvas(app);
    clone_status(app, "Changed the box flags", cloned);
}

void app_on_hb_lift_changed(App *app)
{
    bool lift_on = false;
    if (!boolvar_get(app->tk, app->var_hb_lift_on, &lift_on)) return;
    if (lift_on) app_on_hb_flags_changed(app);
}

/* A group form edit refused by app_group_targets: the reason, and the form back to the frame on show. */
static void group_refused(App *app, const char *why)
{
    char msg[224];
    snprintf(msg, sizeof msg, "Box not changed on the selected frames: %s. Nothing changed.", why);
    app_sync_hitbox_fields_to_ui(app);
    app_set_status(app, msg);
}

/* The coordinates typed into the form with a range selected (app_group_targets): the fields that differ from the box on
 * show are set, to the typed value, in the slot's box of every selected frame, as one step. False: no group edit. */
static bool coords_group(App *app, const HitBox *cand)
{
    const char *slot = app->selected_box_slot;
    AppGroupTargets t;
    char why[160];
    int g = app_group_targets(app, slot, 0, &t, why, sizeof why);
    if (g <= 0) {
        if (g < 0) group_refused(app, why);
        return g < 0;
    }
    HitBox *cur = NULL;
    CGFrame *fr = app_current_frame(app);
    app_resolve_box_for_slot(app, app_get_frame_box(app, fr->box), slot, &cur);
    bool cx = cur && cand->x != cur->x, cy = cur && cand->y != cur->y, cw = cur && cand->w != cur->w,
         ch = cur && cand->h != cur->h;
    size_t frames = t.frames;
    app_group_targets_free(&t);
    if (!cx && !cy && !cw && !ch) return true; /* nothing typed differs from the box on show */
    app_push_undo(app, app_group_undo_name("coords of", slot, frames));
    if (app_group_targets(app, slot, APP_GROUP_UNSHARE, &t, why, sizeof why) <= 0) return true;
    for (size_t i = 0; i < t.boxes.n; i++) {
        HitBox *hb = &app->char_data->hit_boxes.v[t.boxes.v[i].hb];
        if (cx) hb->x = cand->x;
        if (cy) hb->y = cand->y;
        if (cw) hb->w = cand->w;
        if (ch) hb->h = cand->h;
    }
    app->dirty_data = true;
    app_group_refresh(app, &t);
    app_redraw_canvas(app);
    const char *names[4] = {cx ? "X" : NULL, cy ? "Y" : NULL, cw ? "Half-W" : NULL, ch ? "Half-H" : NULL};
    StrBuf past;
    sb_init(&past);
    sb_puts(&past, "Set");
    const char *sep = " ";
    for (size_t i = 0; i < 4; i++) {
        if (!names[i]) continue;
        sb_printf(&past, "%s%s", sep, names[i]);
        sep = ", ";
    }
    sb_puts(&past, " of");
    app_group_status(app, past.s, slot, &t);
    sb_free(&past);
    app_group_targets_free(&t);
    return true;
}

/* The HitBox ID typed into the form with a range selected: the slot of every selected frame's FrameBox that holds a box
 * names new_id, as one step (the FrameBoxes a frame outside the selection names are cloned first). False: no group
 * edit, which is also the case when the frame on show has nothing in the slot (the ID then adds a box to it alone). */
static bool id_group(App *app, int64_t new_id)
{
    const char *slot = app->selected_box_slot;
    CGFrame *fr = app_current_frame(app);
    if (!fr || (app_get_slot_raw(app, app_get_frame_box(app, fr->box), slot) & CONST_BOX_MASK) == 0) return false;
    AppGroupTargets t;
    char why[160];
    int g = app_group_targets(app, slot, APP_GROUP_FRAME_BOXES, &t, why, sizeof why);
    if (g <= 0) {
        if (g < 0) group_refused(app, why);
        return g < 0;
    }
    size_t frames = t.frames, differ = 0;
    for (size_t k = 0; k < t.frame_boxes.n; k++)
        differ += (app_get_slot_raw(app, &app->char_data->frame_boxes.v[t.frame_boxes.v[k]], slot) & CONST_BOX_MASK) !=
                  new_id;
    app_group_targets_free(&t);
    if (!differ) return true;
    app_push_undo(app, app_group_undo_name("id of", slot, frames));
    while ((uint64_t)new_id >= app->char_data->hit_boxes.n) {
        HitBox zero = {0, 0, 0, 0};
        VEC_PUSH(&app->char_data->hit_boxes, zero);
    }
    if (app_group_targets(app, slot, APP_GROUP_FRAME_BOXES | APP_GROUP_UNSHARE, &t, why, sizeof why) <= 0) return true;
    for (size_t k = 0; k < t.frame_boxes.n; k++) {
        FrameBox *fb = &app->char_data->frame_boxes.v[t.frame_boxes.v[k]];
        app_set_slot_raw(app, fb, slot, (app_get_slot_raw(app, fb, slot) & ~CONST_BOX_MASK) | new_id);
    }
    app->dirty_data = true;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
    char past[48];
    snprintf(past, sizeof past, "Set HitBox ID %lld of", (long long)new_id);
    app_group_status(app, past, slot, &t);
    app_group_targets_free(&t);
    return true;
}

static void on_hb_coords_changed(App *app)
{
    if (app->suppress_callbacks || !app->char_data) return;
    CGFrame *fr = app_current_frame(app);
    if (!fr) return;
    HitBox candidate;
    if (!intvar_get(app->tk, app->var_hb_x, &candidate.x) ||
        !intvar_get(app->tk, app->var_hb_w, &candidate.w) ||
        !intvar_get(app->tk, app->var_hb_y, &candidate.y) ||
        !intvar_get(app->tk, app->var_hb_h, &candidate.h) ||
        candidate.x < INT16_MIN || candidate.x > INT16_MAX ||
        candidate.y < INT16_MIN || candidate.y > INT16_MAX ||
        candidate.w < 0 || candidate.w > INT16_MAX ||
        candidate.h < 0 || candidate.h > INT16_MAX) return;
    int64_t hb_idx = 0;
    AppBoxClone cloned = {0};
    bool clone_hb = false;
    int64_t raw = 0;
    if (strcmp(app->selected_box_slot, "push_box") != 0) {
        if (!box_form_prepare(app, fr, &cloned.fb_others)) return;
        FrameBox *fb = &app->char_data->frame_boxes.v[fr->box];
        raw = app_get_slot_raw(app, fb, app->selected_box_slot);
        hb_idx = raw & CONST_BOX_MASK;
        if (hb_idx <= 0) return;
        if (coords_group(app, &candidate)) return;
        bool clone_shared = false;
        if (!boolvar_get(app->tk, app->var_clone_shared, &clone_shared)) return;
        clone_hb = clone_shared && (cloned.fb_others || count_hb_users(app->char_data, hb_idx) > 1);
        const HitBox *cur = (uint64_t)hb_idx < app->char_data->hit_boxes.n ? &app->char_data->hit_boxes.v[hb_idx] : NULL;
        if (cur && cur->x == candidate.x && cur->y == candidate.y && cur->w == candidate.w && cur->h == candidate.h)
            return; /* the form holds the box as it is: no edit, so no clone */
    } else {
        hb_idx = (int64_t)CONST_PUSH_BOX_BASE + app->selected_push_stance;
    }

    if (hb_idx < 0 || (uint64_t)hb_idx >= app->char_data->hit_boxes.n) {
        app_report_error(app, "Hitbox not changed: HitBox #%lld is not in the table", (long long)hb_idx);
        return;
    }
    if (clone_hb && app->char_data->hit_boxes.n > CONST_BOX_MASK) {
        app_set_status(app, "HitBox table is full");
        return;
    }
    app_push_undo(app, app_undo_box_name("coords of", app->selected_box_slot));
    if (cloned.fb_others) fr->box = c_data_clone_frame_box(app->char_data, fr->box);
    if (clone_hb) {
        int64_t new_id = c_data_allocate_hit_box(app->char_data, &candidate);
        FrameBox *fb = &app->char_data->frame_boxes.v[fr->box];
        app_set_slot_raw(app, fb, app->selected_box_slot, (raw & ~CONST_BOX_MASK) | new_id);
        hb_idx = new_id;
        cloned.hb = true;
    }
    app->char_data->hit_boxes.v[hb_idx] = candidate;
    app->dirty_data = true;
    if (cloned.fb_others) { /* the frame names another row: its Box field and the strip's marks */
        app_sync_frame_to_ui(app);
        app_refresh_timeline(app);
    } else {
        app_sync_hitbox_fields_to_ui(app);
    }
    app_redraw_canvas(app);
    char done[64];
    snprintf(done, sizeof done, "Changed %s", app_undo_box_name("", app->selected_box_slot));
    clone_status(app, done, cloned);
}

/* ---- Box keyboard commands (key_actions.py:245-357) ---- */

size_t app_frame_slots(App *app, const char *out[8])
{
    CGFrame *fr = app_current_frame(app);
    if (!fr || !app->char_data) return 0;
    FrameBox *fb = app_get_frame_box(app, fr->box);
    size_t n = 0;
    for (size_t i = 0; i < 8; i++) {
        const char *s = APP_BOX_SLOT_ORDER[i];
        if (!strcmp(s, "push_box") || (app_get_slot_raw(app, fb, s) & CONST_BOX_MASK) > 0) out[n++] = s;
    }
    return n;
}

static void key_box_cycle(App *app, int delta)
{
    const char *slots[8];
    size_t n = app_frame_slots(app, slots);
    if (!n) return;
    int cur = delta > 0 ? -1 : 0;
    for (size_t i = 0; i < n; i++) {
        if (app->selected_box_slot && !strcmp(slots[i], app->selected_box_slot)) {
            cur = (int)i;
            break;
        }
    }
    int nxt = ((cur + delta) % (int)n + (int)n) % (int)n;
    const char *slot = slots[nxt];
    app->selected_box_slot = slot;
    tkc_var_set(app->tk, app->var_hb_slot, slot);
    app_sync_hitbox_fields_to_ui(app);
    if (!app_try_redraw_canvas(app)) return;
    CGFrame *fr = app_current_frame(app);
    int64_t idx = 0;
    if (fr) {
        HitBox *hb = NULL;
        idx = app_resolve_box_for_slot(app, app_get_frame_box(app, fr->box), slot, &hb);
    }
    char msg[128];
    snprintf(msg, sizeof msg, "Selected %s (HitBox #%lld); box %d of %zu.", slot, (long long)idx, nxt + 1, n);
    app_set_status(app, msg);
}

void app_key_box_next(App *app)
{
    key_box_cycle(app, 1);
}

void app_key_box_prev(App *app)
{
    key_box_cycle(app, -1);
}

/* One undo step per burst of keys: a key within a second of the last, on the same frame, slot, verb and strip range,
 * joins the step. name is the step's name when a new one is pushed. */
static void box_undo(App *app, const char *what, const char *name)
{
    double now = app_clock();
    const EditorSnapshot *top = app->undo_stack.n ? app->undo_stack.v[app->undo_stack.n - 1] : NULL;
    int64_t sel_first = app_strip_sel_first(app), sel_last = app_strip_sel_last(app);
    if (app->box_burst.active && top && top == app->box_burst.snap &&
        app->box_burst.frame_idx == app->current_frame_idx && app->box_burst.slot &&
        !strcmp(app->box_burst.slot, app->selected_box_slot) && app->box_burst.what &&
        !strcmp(app->box_burst.what, what) && app->box_burst.sel_first == sel_first &&
        app->box_burst.sel_last == sel_last && (now - app->box_burst.time) < BURST_SECONDS) {
        app->box_burst.time = now;
        return;
    }
    app_push_undo(app, name);
    top = app->undo_stack.n ? app->undo_stack.v[app->undo_stack.n - 1] : NULL;
    app->box_burst.active = true;
    app->box_burst.snap = top;
    app->box_burst.time = now;
    app->box_burst.frame_idx = app->current_frame_idx;
    app->box_burst.slot = app->selected_box_slot;
    app->box_burst.what = what;
    app->box_burst.sel_first = sel_first;
    app->box_burst.sel_last = sel_last;
}

/* The nudge of a range (app_group_targets): the same change of each selected frame's box, one step; 0 when the range is
 * no group edit, -1 refused (status set), 1 done. */
static int nudge_group(App *app, const char *slot, int dx, int dy, int dw, int dh, const char *what)
{
    AppGroupTargets t;
    char why[160];
    int g = app_group_targets(app, slot, 0, &t, why, sizeof why);
    if (g <= 0) {
        if (g < 0) {
            char msg[224];
            snprintf(msg, sizeof msg, "%s refused on the selected frames: %s. Nothing changed.",
                     !strcmp(what, "move") ? "Move" : "Resize", why);
            app_set_status(app, msg);
        }
        return g;
    }
    bool face_right = false;
    bool fits = boolvar_get(app->tk, app->var_face_right, &face_right) &&
                app_group_delta_fits(app, &t, slot, what, face_right ? -dx : dx, dy, dw, dh);
    size_t frames = t.frames;
    app_group_targets_free(&t);
    if (!fits) return -1;
    box_undo(app, what, app_group_undo_name(what, slot, frames));
    if (app_group_targets(app, slot, APP_GROUP_UNSHARE, &t, why, sizeof why) <= 0) return -1;
    app_group_apply_delta(app, &t, face_right ? -dx : dx, dy, dw, dh);
    app->dirty_data = true;
    app_group_refresh(app, &t);
    if (app_try_redraw_canvas(app)) app_group_status(app, !strcmp(what, "move") ? "Moved" : "Resized", slot, &t);
    app_group_targets_free(&t);
    return 1;
}

bool app_nudge_box(App *app, int dx, int dy, int dw, int dh, const char *what)
{
    CGFrame *fr = app_current_frame(app);
    if (!fr || !app->char_data) return false;
    const char *slot = app->selected_box_slot;
    FrameBox *fb = app_get_frame_box(app, fr->box);
    HitBox *hb = NULL;
    int64_t idx = app_resolve_box_for_slot(app, fb, slot, &hb);
    if (!hb || idx <= 0) {
        char msg[128];
        snprintf(msg, sizeof msg, "%s has no box on this frame: Insert adds one.", slot);
        app_set_status(app, msg);
        return false;
    }
    int g = nudge_group(app, slot, dx, dy, dw, dh, what);
    if (g) return g > 0;
    box_undo(app, what, app_undo_box_name(what, slot));
    app->drag_cloned_done = false;
    AppBoxClone cloned = app_ensure_unshared_for_drag(app);
    app->drag_cloned_done = false;
    fr = app_current_frame(app);
    if (!fr) return false;
    fb = app_get_frame_box(app, fr->box);
    idx = app_resolve_box_for_slot(app, fb, slot, &hb);
    if (!hb) return false;
    bool face_right = false;
    if (!boolvar_get(app->tk, app->var_face_right, &face_right)) return false;
    if (dx) hb->x += face_right ? -dx : dx;
    if (dy) hb->y += !strcmp(slot, "push_box") ? -dy : dy;
    if (dw) {
        hb->w += dw;
        if (hb->w < 1) hb->w = 1;
    }
    if (dh) {
        hb->h += dh;
        if (hb->h < 1) hb->h = 1;
    }
    app->dirty_data = true;
    app_sync_hitbox_fields_to_ui(app);
    if (!app_try_redraw_canvas(app)) return false;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s (HitBox #%lld): x %lld, y %lld, half-width %lld, half-height %lld.", slot, (long long)idx,
              (long long)hb->x, (long long)hb->y, (long long)hb->w, (long long)hb->h);
    app_box_clone_note(&sb, cloned);
    app_set_status(app, sb.s);
    sb_free(&sb);
    return true;
}

void app_key_box_move(App *app)
{
    int dx = 0, dy = 0;
    if (!arrow_delta(app->key_ctx_keysym, &dx, &dy)) return;
    int n = key_shift(app) ? BOX_STEP_BIG : BOX_STEP;
    app_nudge_box(app, dx * n, dy * n, 0, 0, "move");
}

void app_key_box_resize(App *app)
{
    int dx = 0, dy = 0;
    if (!arrow_delta(app->key_ctx_keysym, &dx, &dy)) return;
    int n = key_shift(app) ? BOX_STEP_BIG : BOX_STEP;
    app_nudge_box(app, 0, 0, dx * n, dy * n, "resize");
}

void app_key_box_delete(App *app)
{
    if (!strcmp(app->selected_box_slot, "push_box")) {
        app_set_status(app, "The pushbox cannot be removed; set its width and height to 0 if needed.");
        return;
    }
    CGFrame *fr = app_current_frame(app);
    if (!fr || !app->char_data) return;
    FrameBox *fb = app_get_frame_box(app, fr->box);
    if ((app_get_slot_raw(app, fb, app->selected_box_slot) & CONST_BOX_MASK) == 0) {
        char msg[128];
        snprintf(msg, sizeof msg, "%s has no box on this frame.", app->selected_box_slot);
        app_set_status(app, msg);
        return;
    }
    remove_box_from_slot(app);
}

void app_key_box_add(App *app)
{
    if (!strcmp(app->selected_box_slot, "push_box")) {
        app_set_status(app, "The pushbox always exists; edit its numbers or move it with the arrows.");
        return;
    }
    app_add_box_to_slot(app);
}

void app_boxes_free(App *app)
{
    (void)app; /* cb_hb_slot belongs to Tkc */
}
