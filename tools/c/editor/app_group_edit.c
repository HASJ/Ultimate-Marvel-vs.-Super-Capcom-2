/* app_group_edit: an edit of a box on every selected frame of the frame strip (Strip Selection, stage 2; no Python
 * behind it).
 *
 * With a range of more than one block on the strip, the cursor's block in it and the switch "Edit selected frames
 * together" on (app_group_edit_on), an edit of the selected slot's box acts on that slot's box in every selected frame,
 * as one undo step. app_group_targets finds what such an edit changes: the distinct FrameBoxes the selected frames name
 * (a frame whose FrameBox has nothing in the slot is skipped, frames that name one FrameBox count it once) and the
 * distinct HitBoxes their slot names. With Clone Shared on Edit on, it first clones a FrameBox that a frame outside the
 * selection also names (c_data_frame_box_uses), once, and points every selected frame that named it at the clone; then
 * it clones a HitBox that a FrameBox the edit leaves alone also names (c_data_count_hit_box_users), once, and points the
 * slot of every FrameBox of the edit at it; so the edit changes no frame outside the selection. The callers (the nudge
 * and resize keys and the box form in app_boxes.c, the drag in app_canvas.c) take the undo snapshot before the clones,
 * so one undo removes the clones with the edit and a redo makes them again with the same numbers. The push box is one
 * table row for every frame and is never a group edit.
 *
 * Also here: the step's name ("move atk box on 8 frames"), the status line that says what the edit did, the check of a
 * change against the box form's limits for every box, and the switch's menu entries' handler. */
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"

/* the box form's ranges (app_boxes.c: X, Y -2048..2048, Half-W, Half-H to 2048); a nudge or drag keeps a half size >= 1 */
enum { GROUP_COORD_MIN = -2048, GROUP_COORD_MAX = 2048, GROUP_HALF_MIN = 1 };

bool app_group_edit_on(App *app)
{
    return app->var_group_edit && tkc_var_get_bool(app->tk, app->var_group_edit);
}

void app_group_targets_free(AppGroupTargets *t)
{
    VEC_FREE(&t->boxes);
    VEC_FREE(&t->frame_boxes);
    memset(t, 0, sizeof *t);
}

void app_group_edit_free(App *app)
{
    app_group_targets_free(&app->group_drag_targets);
    app->group_drag = false;
}

static bool frame_in(CGFrame *const *frs, int64_t f, int64_t l, const CGFrame *fr)
{
    for (int64_t i = f; i <= l; i++)
        if (frs[i] == fr) return true;
    return false;
}

static size_t index_of(const IntVec *v, int64_t x)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == x) return i;
    return v->n;
}

static int64_t slot_hb(App *app, int64_t fb, const char *slot)
{
    return app_get_slot_raw(app, &app->char_data->frame_boxes.v[fb], slot) & CONST_BOX_MASK;
}

/* The range a group edit acts on, false when there is none (see app_group_targets). */
static bool group_range(App *app, const char *slot, int64_t *f, int64_t *l)
{
    if (!app->char_data || !slot || !strcmp(slot, "push_box") || app_shots_row_active(app)) return false;
    if (!app_group_edit_on(app)) return false;
    if (app_strip_sel_count(app) < 2 || !app_strip_sel_has(app, app->current_frame_idx)) return false;
    *f = app_strip_sel_first(app);
    *l = app_strip_sel_last(app);
    return *f >= 0;
}

int app_group_targets(App *app, const char *slot, unsigned flags, AppGroupTargets *out, char *why, size_t why_n)
{
    memset(out, 0, sizeof *out);
    if (why_n) why[0] = '\0';
    int64_t f, l;
    if (!group_range(app, slot, &f, &l)) return 0;
    CharSourceData *cd = app->char_data;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if ((size_t)l >= n) {
        free(frs);
        return 0;
    }
    const bool unshare = (flags & APP_GROUP_UNSHARE) != 0, hit = !(flags & APP_GROUP_FRAME_BOXES);
    const bool clone = app->var_clone_shared && tkc_var_get_bool(app->tk, app->var_clone_shared);

    IntVec fbs = {0}, fb_first = {0}; /* the distinct FrameBoxes and the first selected frame that names each */
    for (int64_t i = f; i <= l; i++) {
        int64_t fb = frs[i]->box;
        if (fb < 0 || (uint64_t)fb >= cd->frame_boxes.n || slot_hb(app, fb, slot) <= 0) {
            out->skipped++;
            continue;
        }
        out->frames++;
        if (index_of(&fbs, fb) < fbs.n) continue;
        VEC_PUSH(&fbs, fb);
        VEC_PUSH(&fb_first, i);
    }

    /* the FrameBoxes a frame outside the selection names */
    bool *fb_out = util_xmalloc((fbs.n + 1) * sizeof *fb_out);
    for (size_t k = 0; k < fbs.n; k++) {
        fb_out[k] = false;
        if (!clone) continue;
        CDataBoxUses uses = c_data_frame_box_uses(cd, fbs.v[k]);
        for (size_t u = 0; u < uses.n && !fb_out[k]; u++)
            fb_out[k] = !frame_in(frs, f, l, &uses.v[u].seq->items.v[uses.v[u].item].frame);
        VEC_FREE(&uses);
        if (fb_out[k]) out->fb_cloned++;
    }

    /* the HitBoxes of the slot, and those another FrameBox (or another slot of these) also names */
    VEC(bool) hb_shared = {0};
    int rc = 1;
    if (hit) {
        for (size_t k = 0; k < fbs.n && rc > 0; k++) {
            int64_t hb = slot_hb(app, fbs.v[k], slot);
            bool seen = false;
            for (size_t b = 0; b < out->boxes.n && !seen; b++) seen = out->boxes.v[b].hb == hb;
            if (seen) continue;
            if ((uint64_t)hb >= cd->hit_boxes.n) {
                snprintf(why, why_n, "frame %lld names HitBox #%lld, which is not in the table",
                         (long long)(fb_first.v[k] + 1), (long long)hb);
                rc = -1;
                break;
            }
            AppGroupBox box = {hb, fb_first.v[k], cd->hit_boxes.v[hb]};
            VEC_PUSH(&out->boxes, box);
            bool shared = false;
            if (clone) {
                IntVec users = c_data_count_hit_box_users(cd, hb);
                for (size_t u = 0; u < users.n && !shared; u++) {
                    size_t pos = index_of(&fbs, users.v[u]);
                    shared = pos == fbs.n || fb_out[pos] || slot_hb(app, fbs.v[pos], slot) != hb;
                    /* a FrameBox of the edit that names hb in another slot too: that slot would change with it */
                    if (!shared) {
                        for (size_t s = 0; s < 7 && !shared; s++) /* the FrameBox slots: APP_BOX_SLOT_ORDER less push_box */
                            shared = strcmp(APP_BOX_SLOT_ORDER[s], slot) &&
                                     slot_hb(app, fbs.v[pos], APP_BOX_SLOT_ORDER[s]) == hb;
                        const FrameBox *fbp = &cd->frame_boxes.v[fbs.v[pos]];
                        if (!shared && 0 < fbp->catch_box2 && fbp->catch_box2 < 0x8000)
                            shared = (fbp->catch_box2 & CONST_BOX_MASK) == hb;
                    }
                }
                VEC_FREE(&users);
            }
            VEC_PUSH(&hb_shared, shared);
            if (shared) out->hb_cloned++;
        }
    }
    if (rc > 0 && out->fb_cloned && cd->frame_boxes.n + out->fb_cloned - 1 > UINT16_MAX) {
        snprintf(why, why_n, "the FrameBox table is full");
        rc = -1;
    }
    if (rc > 0 && out->hb_cloned && cd->hit_boxes.n + out->hb_cloned - 1 > CONST_BOX_MASK) {
        snprintf(why, why_n, "the HitBox table is full");
        rc = -1;
    }

    if (rc > 0 && unshare) {
        for (size_t k = 0; k < fbs.n; k++) {
            if (!fb_out[k]) continue;
            int64_t nf = c_data_clone_frame_box(cd, fbs.v[k]);
            for (int64_t i = f; i <= l; i++)
                if (frs[i]->box == fbs.v[k]) frs[i]->box = nf;
            fbs.v[k] = nf;
        }
        for (size_t b = 0; b < out->boxes.n; b++) {
            if (!hb_shared.v[b]) continue;
            int64_t old = out->boxes.v[b].hb;
            HitBox copy = cd->hit_boxes.v[old];
            int64_t nh = c_data_allocate_hit_box(cd, &copy);
            for (size_t k = 0; k < fbs.n; k++) {
                FrameBox *fbp = &cd->frame_boxes.v[fbs.v[k]];
                int64_t raw = app_get_slot_raw(app, fbp, slot);
                if ((raw & CONST_BOX_MASK) == old) app_set_slot_raw(app, fbp, slot, (raw & ~CONST_BOX_MASK) | nh);
            }
            out->boxes.v[b].hb = nh;
        }
    }
    out->frame_boxes = fbs;
    VEC_FREE(&fb_first);
    VEC_FREE(&hb_shared);
    free(fb_out);
    free(frs);
    if (rc < 0) app_group_targets_free(out);
    return rc;
}

/* One field of a changed box against its limits: false, with *why written, when the new value is out of them. */
static bool field_fits(const char *field, int64_t value, int64_t lo, int64_t hi, const AppGroupBox *b, const char *slot,
                       char *why, size_t why_n)
{
    if (value >= lo && value <= hi) return true;
    snprintf(why, why_n, "frame %lld's %s would get %s %lld, outside %lld to %lld", (long long)(b->frame + 1),
             app_undo_box_name("", slot), field, (long long)value, (long long)lo, (long long)hi);
    return false;
}

bool app_group_delta_fits(App *app, const AppGroupTargets *t, const char *slot, const char *what, int64_t dx,
                          int64_t dy, int64_t dw, int64_t dh)
{
    char why[192] = "";
    bool ok = true;
    for (size_t i = 0; i < t->boxes.n && ok; i++) {
        const AppGroupBox *b = &t->boxes.v[i];
        ok = (!dx || field_fits("X", b->orig.x + dx, GROUP_COORD_MIN, GROUP_COORD_MAX, b, slot, why, sizeof why)) &&
             (!dy || field_fits("Y", b->orig.y + dy, GROUP_COORD_MIN, GROUP_COORD_MAX, b, slot, why, sizeof why)) &&
             (!dw || field_fits("Half-W", b->orig.w + dw, GROUP_HALF_MIN, GROUP_COORD_MAX, b, slot, why, sizeof why)) &&
             (!dh || field_fits("Half-H", b->orig.h + dh, GROUP_HALF_MIN, GROUP_COORD_MAX, b, slot, why, sizeof why));
    }
    if (ok) return true;
    char verb[32], msg[256];
    snprintf(verb, sizeof verb, "%s", what && *what ? what : "edit");
    if (verb[0] >= 'a' && verb[0] <= 'z') verb[0] = (char)(verb[0] - 'a' + 'A');
    snprintf(msg, sizeof msg, "%s refused on the selected frames: %s. Nothing changed.", verb, why);
    app_set_status(app, msg);
    return false;
}

void app_group_apply_delta(App *app, const AppGroupTargets *t, int64_t dx, int64_t dy, int64_t dw, int64_t dh)
{
    for (size_t i = 0; i < t->boxes.n; i++) {
        const AppGroupBox *b = &t->boxes.v[i];
        if ((uint64_t)b->hb >= app->char_data->hit_boxes.n) continue;
        HitBox *hb = &app->char_data->hit_boxes.v[b->hb];
        hb->x = b->orig.x + dx;
        hb->y = b->orig.y + dy;
        hb->w = b->orig.w + dw;
        hb->h = b->orig.h + dh;
    }
}

void app_group_refresh(App *app, const AppGroupTargets *t)
{
    if (t->fb_cloned || t->hb_cloned) { /* a frame names another row: its fields, the strip's dots, the share label */
        app_sync_frame_to_ui(app);
        app_refresh_timeline(app);
    } else {
        app_sync_hitbox_fields_to_ui(app);
    }
}

/* ---- the canvas drag (app_canvas.c) ---- */

int app_group_drag_begin(App *app)
{
    app_group_targets_free(&app->group_drag_targets);
    app->group_drag = false;
    char why[160];
    int g = app_group_targets(app, app->selected_box_slot, APP_GROUP_UNSHARE, &app->group_drag_targets, why, sizeof why);
    if (g <= 0) {
        if (g < 0) {
            char msg[224];
            snprintf(msg, sizeof msg, "Drag refused on the selected frames: %s. Nothing changed.", why);
            app_set_status(app, msg);
        }
        return g;
    }
    app->group_drag = true;
    const AppGroupTargets *t = &app->group_drag_targets;
    if (t->fb_cloned || t->hb_cloned) {
        app->drag_moved = true; /* the clones are a change: the release keeps the press's snapshot as the step */
        app->dirty_data = true;
        CGFrame *fr = app_current_frame(app);
        app->suppress_callbacks = true;
        if (fr) tkc_var_set_int(app->tk, app->var_fr_box, fr->box);
        app->suppress_callbacks = false;
        app_refresh_timeline(app); /* the strip's shared-box marks follow the frames' new rows */
    }
    return 1;
}

bool app_group_drag_motion(App *app, int64_t shown_hb, const HitBox *shown)
{
    const AppGroupTargets *t = &app->group_drag_targets;
    const AppGroupBox *b = NULL;
    for (size_t i = 0; i < t->boxes.n && !b; i++)
        if (t->boxes.v[i].hb == shown_hb) b = &t->boxes.v[i];
    if (!b) return false;
    int64_t dx = shown->x - b->orig.x, dy = shown->y - b->orig.y, dw = shown->w - b->orig.w, dh = shown->h - b->orig.h;
    const char *verb = app->drag_mode && !strcmp(app->drag_mode, "move") ? "move" : "resize";
    if (!app_group_delta_fits(app, t, app->selected_box_slot, verb, dx, dy, dw, dh)) return false;
    app_group_apply_delta(app, t, dx, dy, dw, dh);
    return true;
}

const char *app_group_drag_end(App *app, bool moved)
{
    const char *name = NULL;
    if (app->group_drag && moved) {
        bool move = app->drag_mode && !strcmp(app->drag_mode, "move");
        const AppGroupTargets *t = &app->group_drag_targets;
        name = app_group_undo_name(move ? "move" : "resize", app->selected_box_slot, t->frames);
        app_group_refresh(app, t);
        app_group_status(app, move ? "Moved" : "Resized", app->selected_box_slot, t);
    }
    app_group_targets_free(&app->group_drag_targets);
    app->group_drag = false;
    return name;
}

const char *app_group_undo_name(const char *verb, const char *slot, size_t frames)
{
    static char name[128]; /* the Tk thread only */
    snprintf(name, sizeof name, "%s on %zu frame%s", app_undo_box_name(verb, slot), frames, frames == 1 ? "" : "s");
    return name;
}

void app_group_status(App *app, const char *past, const char *slot, const AppGroupTargets *t)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s %s on %zu frame%s (%zu FrameBox%s", past, app_undo_box_name("", slot), t->frames,
              t->frames == 1 ? "" : "s", t->frame_boxes.n, t->frame_boxes.n == 1 ? "" : "es");
    if (t->fb_cloned)
        sb_printf(&sb, "; %zu cloned because frames outside the selection use %s", t->fb_cloned,
                  t->fb_cloned == 1 ? "it" : "them");
    if (t->hb_cloned)
        sb_printf(&sb, "; %zu HitBox%s cloned because other FrameBoxes use %s", t->hb_cloned,
                  t->hb_cloned == 1 ? "" : "es", t->hb_cloned == 1 ? "it" : "them");
    if (t->skipped)
        sb_printf(&sb, "; %zu frame%s no box in this slot", t->skipped, t->skipped == 1 ? " has" : "s have");
    sb_printf(&sb, "). Ctrl+Z to undo.");
    app_set_status(app, sb.s);
    sb_free(&sb);
}
