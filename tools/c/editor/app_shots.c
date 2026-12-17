/* app_shots: a move's shots on the Move workspace's canvas, part 5 of
 * docs/superpowers/specs/2026-12-03-move-projectiles-view-design.md.
 *
 * The move's preview (move_preview.h) holds one track per shot work: per preview tick its animation row, frame box,
 * position (each coordinate with a known flag) and facing; and the fighter's position per tick. This file keeps the
 * one cache of that preview the canvas and the Projectiles tab share (app_shots_model), maps a row to the states that
 * show it (app_shots_row_owners), and draws the works alive on a tick:
 *   - while a frame of the move's strip is selected, on the first tick of the preview span that shows that frame (the
 *     n-th time the strip plays the state takes the n-th such span), plus the ticks the player has stepped into it;
 *   - while a "shot" row of the move tree is selected (app_tree.c gives a move entry one per shot file its move spawns),
 *     on the tick of that row's strip, which app_dock_strip.c draws one block per tick from the file's first work's first
 *     tick to its last work's last; only that file's works, against the fighter's place on the shot's first tick, with
 *     the fighter's sprite (the frame the preview shows) while the move lasts. Nothing of it is editable.
 * Each work is drawn with its sprite and its attack boxes, read-only, at its position minus the fighter's on that
 * tick, from the game's world units to the canvas's dots: DOT_X and DOT_Y (include/player.h:53-54; src/hit.c:241-254
 * places a box at pos.x + DOT_X(box.x), negated when disp_dir is set, and pos.y - DOT_Y(box.y)). A work whose place or
 * facing is not known on the tick, or a tick without the fighter's position, is not drawn: a line of text counts it.
 *
 * The track holds the fighter's disp_dir per tick (the preview starts it at 1: move_preview.c gives every editor build
 * opts.facing 1 when the recipe gives none, and routine_run_machine.c:121 sets disp_dir from it; a move can turn him).
 * The canvas's "Face Right (P1)" switch is the fighter's facing: on a strip frame the picture is the run's when the
 * switch agrees with his disp_dir on the tick (on for 1) and mirrored when it does not; on a shot row the same, with his
 * disp_dir on the shot's first tick, and his sprite on a later tick is mirrored against that when he has turned. A work
 * facing as the fighter is drawn as he is. A facing the track does not hold is taken as 1, and a note says so.
 * Each part is drawn as the game draws it on its tick: sized by its scale.x and scale.y and turned by rot[2] about
 * rot_ofs (or the frame's SPR_PRM record: size, turn, centre, flip), src/disp.c:540-562 and src/sprite.c:590-678, the
 * sprite resampled by app_canvas_sprite_xform_at; its boxes sized by the scale and never turned (src/hit.c:236-258). A
 * part at scale 0 is not drawn; a part whose scale or turn the track does not hold is drawn at scale 1, unturned, and a
 * note counts it. */
#include "app.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "constants.h"
#include "pyfloat.h"

enum { RUN_FIGHTER_DIR = 1 }; /* the fighter's disp_dir in every editor preview (see the top) */

typedef struct {
    double x0, y0, x1, y1;
    int32_t row;
    const char *stem; /* the shot file of the work (interned by the preview), NULL when not known */
} ShotPart;

typedef struct AppShots {
    /* the preview, built once per move (model_tried), kept until the move, the character or the data change */
    MovePreview model;
    bool model_tried, model_ok;
    char *model_why;
    char *model_sig;
    int builds;
    double build_secs;
    FdPlDatCharData model_data; /* the row table the preview ran on */
    /* the parts the last redraw drew, for the click */
    VEC(ShotPart) parts;
    size_t unplaced; /* parts alive on the tick the last redraw could not place */
    int32_t tick;    /* the preview tick the last redraw drew, -1 for none */
    /* the shot row opened last (app_shots_open_row): its entry key and the file's stem, and the tick its cursor is on
     * (-1: the first) */
    char *row_entry, *row_stem;
    int32_t row_tick;
} AppShots;

static AppShots *state(App *app)
{
    if (!app->shots) app->shots = util_xcalloc(1, sizeof *app->shots);
    return app->shots;
}

/* ---- the preview ---- */

static double wall_secs(void)
{
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)f.QuadPart;
}

static void model_drop(AppShots *p)
{
    if (p->model_tried) {
        move_preview_free(&p->model);
        frame_data_free(&p->model_data);
    }
    memset(&p->model, 0, sizeof p->model);
    memset(&p->model_data, 0, sizeof p->model_data);
    p->model_tried = p->model_ok = false;
    free(p->model_why);
    p->model_why = NULL;
    free(p->model_sig);
    p->model_sig = NULL;
}

/* What the preview depends on: the character, its loaded data (a load makes a new tree), the move and the staged source
 * edits. */
static char *model_signature(const App *app)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%d|%p|%p|%p|%zu|%s", app->char_id, (const void *)app->char_data, (const void *)app->sg_tree,
              (const void *)app->current_editor_move, app->src_stage ? app->src_stage->ops.n : (size_t)0,
              app->src_stage && app->src_stage->mirror ? app->src_stage->mirror : ""); /* an undo makes a new mirror */
    return sb_take(&sb);
}

void app_shots_model_check(App *app)
{
    if (!app->shots || !app->shots->model_sig) return;
    char *sig = model_signature(app);
    if (strcmp(sig, app->shots->model_sig)) model_drop(app->shots);
    free(sig);
}

const MovePreview *app_shots_model(App *app, bool build, const FdPlDatCharData **data, FdPlDatCharData **tmp,
                                   const char **why)
{
    AppShots *p = state(app);
    const EdMove *em = app->current_editor_move;
    *data = NULL;
    *tmp = NULL;
    *why = NULL;
    app_shots_model_check(app);
    const MovePreview *win = app_move_preview_model_of(app, em);
    if (win && app->char_data) {
        *tmp = util_xcalloc(1, sizeof **tmp);
        frame_data_from_char_data(app->char_id, app->char_data, *tmp);
        *data = *tmp;
        return win;
    }
    if (p->model_tried) {
        *why = p->model_why;
        if (!p->model_ok) return NULL;
        *data = &p->model_data;
        return &p->model;
    }
    if (!build || !app->char_data || !em || (!em->row && !em->assist)) return NULL;
    p->model_sig = model_signature(app);
    p->model_tried = true;
    p->builds++;
    frame_data_from_char_data(app->char_id, app->char_data, &p->model_data);
    char *reason = NULL;
    const char *source = app->src_stage && app->src_stage->ops.n ? app->src_stage->mirror : app->repo_root;
    double t0 = wall_secs();
    MovePreviewStatus st =
        move_preview_build_editor_status(app->repo_root, source, &p->model_data, em, &p->model, &reason);
    p->build_secs = wall_secs() - t0;
    p->model_ok = st == MOVE_PREVIEW_MODELED;
    if (!p->model_ok) {
        p->model_why = reason ? reason : util_xstrdup(st == MOVE_PREVIEW_MISSING_RECIPE    ? "no animation recipe"
                                                      : st == MOVE_PREVIEW_CONTEXT_REQUIRED ? "move context required"
                                                                                            : "runtime path unavailable");
        *why = p->model_why;
        return NULL;
    }
    free(reason);
    *data = &p->model_data;
    return &p->model;
}

int app_projectiles_preview_builds(const App *app) { return app->shots ? app->shots->builds : 0; }
double app_projectiles_preview_secs(const App *app) { return app->shots ? app->shots->build_secs : 0.0; }

/* ---- rows as states and steps ---- */

static bool frame_same(const CGFrame *a, const CGFrame *b)
{
    return a->spr == b->spr && a->box == b->box && a->ctr == b->ctr && a->end == b->end && a->ftype == b->ftype;
}

void app_shots_row_owners(App *app, const FdPlDatCharData *d, int32_t row, AppShotSeenVec *out)
{
    AppShotSeenVec direct = {0}, jumped = {0};
    IntVec walked = {0};
    for (size_t i = 0; i < d->start.n; i++) {
        int64_t key = d->start.ent[i].key, r = d->start.ent[i].val;
        int64_t g = (int64_t)((uint64_t)key >> 32), a = (int64_t)((uint64_t)key & 0xffffffffu);
        bool jump = false;
        walked.n = 0;
        for (size_t step = 1; r >= 0 && (uint64_t)r < d->rows.n && step <= d->rows.n; step++) {
            if (r == row) {
                AppShotSeen sn = {row, -1, g, a, (int)step, 0};
                VEC_PUSH(jump ? &jumped : &direct, sn);
                break;
            }
            VEC_PUSH(&walked, r);
            if (!(d->rows.v[r].end & 0x80)) {
                r++;
                continue;
            }
            int64_t j = -1;
            if (!frame_data_map_get(&d->loop, r, &j) || j < 0) break;
            bool back = false;
            for (size_t k = 0; k < walked.n && !back; k++) back = walked.v[k] == j;
            if (back) break;
            r = j;
            jump = true;
        }
    }
    AppShotSeenVec *pick = direct.n ? &direct : &jumped;
    for (size_t i = 0; i < pick->n; i++) {
        AppShotSeen *sn = &pick->v[i];
        size_t nf = 0;
        CGFrame **frs = app_anim_frames(app, sn->group, sn->anim, &nf);
        bool same = (size_t)sn->step <= nf && frame_same(frs[sn->step - 1], &d->rows.v[row]);
        free(frs);
        if (same) VEC_PUSH(out, *sn);
    }
    VEC_FREE(&direct);
    VEC_FREE(&jumped);
    VEC_FREE(&walked);
}

/* The 1-based step of `row` in the frames of the state (group, anim) of d, walked as app_shots_row_owners walks one
 * state; 0 when the state does not reach it. */
static int state_row_step(const FdPlDatCharData *d, int64_t group, int64_t anim, int32_t row)
{
    int64_t key = (int64_t)(((uint64_t)group << 32) | ((uint64_t)anim & 0xffffffffu)), r = -1;
    if (!frame_data_map_get(&d->start, key, &r)) return 0;
    IntVec walked = {0};
    int found = 0;
    for (size_t step = 1; r >= 0 && (uint64_t)r < d->rows.n && step <= d->rows.n && !found; step++) {
        if (r == row) {
            found = (int)step;
            break;
        }
        VEC_PUSH(&walked, r);
        if (!(d->rows.v[r].end & 0x80)) {
            r++;
            continue;
        }
        int64_t j = -1;
        if (!frame_data_map_get(&d->loop, r, &j) || j < 0) break;
        bool back = false;
        for (size_t k = 0; k < walked.n && !back; k++) back = walked.v[k] == j;
        if (back) break;
        r = j;
    }
    VEC_FREE(&walked);
    return found;
}

/* The preview tick of strip frame idx: the first tick of the nth span that shows its state on its step, plus the ticks
 * the player has stepped into the frame (current_tick_in_frame), kept inside the span; -1 when the run shows it fewer
 * times. */
static int32_t strip_frame_tick(App *app, const MovePreview *m, const FdPlDatCharData *d, int64_t idx, int64_t in)
{
    int64_t group = 0, anim = 0;
    int step = 0, nth = 0;
    if (!app_strip_frame_step(app, idx, &group, &anim, &step, &nth)) return -1;
    for (size_t i = 0; i < m->spans.n; i++) {
        const MovePreviewSpan *sp = &m->spans.v[i];
        if (sp->group != group || sp->anim != anim || state_row_step(d, group, anim, sp->row) != step) continue;
        if (nth-- > 0) continue;
        if (in > sp->duration - 1) in = sp->duration - 1;
        return sp->first_tick + (int32_t)(in > 0 ? in : 0);
    }
    return -1;
}

/* ---- drawing ---- */

/* Where the drawing of a set of works goes. The Move workspace's canvas is the default; the preview window's stage
 * (app_shots_draw_stage) sets `target` for the length of one call. app_canvas_sprite_at and app_canvas_sprite_xform_at
 * draw on app->canvas, so sprite_on and sprite_xform_on put the stage's canvas there for the length of one call. */
typedef struct {
    const char *canvas; /* NULL: app->canvas */
    bool stage;         /* the preview window's stage: the attack boxes follow `boxes`, not the layer switches, and a part
                         * with no sprite is an outline of its boxes with its name */
    bool boxes;
} DrawTarget;
static const DrawTarget DEFAULT_TARGET = {NULL, false, false};
static const DrawTarget *target = &DEFAULT_TARGET;

static const char *target_canvas(const App *app) { return target->canvas ? target->canvas : app->canvas; }

static bool sprite_on(App *app, const CGFrame *fr, bool flip, double sx, double sy, double x, double y, const char *tags,
                      double bbox[4])
{
    const char *keep = app->canvas;
    if (target->canvas) app->canvas = target->canvas;
    bool ok = app_canvas_sprite_at(app, fr, flip, sx, sy, x, y, tags, bbox);
    app->canvas = keep;
    return ok;
}

static bool sprite_xform_on(App *app, const CGFrame *fr, bool flip, const AppSpriteXform *xf, double sx, double sy,
                            double x, double y, const char *tags, double bbox[4])
{
    const char *keep = app->canvas;
    if (target->canvas) app->canvas = target->canvas;
    bool ok = app_canvas_sprite_xform_at(app, fr, flip, xf, sx, sy, x, y, tags, bbox);
    app->canvas = keep;
    return ok;
}

/* What the stage's marks ask for during one app_shots_draw_stage_marked call (NULL otherwise). */
static const AppShotsMarks *marks_cur;
static const MovePreview *marks_model;
static int32_t marks_tick;
static size_t cur_shot; /* the index in marks_model->shots of the work draw_part is drawing */

/* True when the work being drawn touched the dummy on the stage's tick with attack slot `slot` (1 or 2). */
static bool contact_slot(int slot)
{
    if (!marks_cur || !marks_cur->contacts || !marks_model) return false;
    for (size_t k = 0; k < marks_model->contacts.n; k++) {
        const MovePreviewContact *c = &marks_model->contacts.v[k];
        if (c->tick == marks_tick && (size_t)c->shot == cur_shot && c->attack_slot == slot) return true;
    }
    return false;
}

/* fill: NULL for the outline alone, else the colour the box is filled with (half stippled, so the sprite shows) */
static void put_rect(App *app, double x0, double y0, double x1, double y1, const char *color, const char *dash,
                     const char *fill)
{
    char *a = pyfloat_repr(x0), *b = pyfloat_repr(y0), *c = pyfloat_repr(x1), *e = pyfloat_repr(y1);
    if (fill)
        TKC(app->tk, target_canvas(app), "create", "rectangle", a, b, c, e, "-outline", color, "-width", "2", "-dash", dash,
            "-fill", fill, "-stipple", "gray50", "-tags", "shot shot_box shot_contact");
    else
        TKC(app->tk, target_canvas(app), "create", "rectangle", a, b, c, e, "-outline", color, "-width", "2", "-dash", dash,
            "-tags", "shot shot_box");
    free(a);
    free(b);
    free(c);
    free(e);
}

static void put_note(App *app, int line, const char *text)
{
    char y[32];
    snprintf(y, sizeof y, "%d", 6 + 16 * line);
    TKC(app->tk, target_canvas(app), "create", "text", "6", y, "-text", text, "-anchor", "nw", "-fill",
        theme_c(app->theme, "warn"), "-font", "Consolas 9 normal", "-tags", "shot shot_note");
}

/* The last entry of a track at or before tick t (a work keeps its place while the world is frozen between two of the
 * move's calls); NULL when the work is not alive on t. */
static const MovePreviewShotTick *track_at(const MovePreviewShot *s, int32_t t)
{
    if (t < s->first_tick || t > s->last_tick) return NULL;
    const MovePreviewShotTick *q = NULL;
    for (size_t k = 0; k < s->ticks.n && s->ticks.v[k].tick <= t; k++) q = &s->ticks.v[k];
    return q;
}

static const MovePreviewPos *fighter_at(const MovePreview *m, int32_t t)
{
    const MovePreviewPos *q = NULL;
    for (size_t k = 0; k < m->fighter_pos.n && m->fighter_pos.v[k].tick <= t; k++) q = &m->fighter_pos.v[k];
    return q;
}

/* What a redraw could not draw as the game does, for the notes. */
typedef struct {
    size_t zero;     /* parts at scale 0 on the tick: not drawn */
    size_t no_scale; /* parts drawn as before (scale 1, unturned) because the run holds no scale */
    size_t no_turn;  /* ... because the run holds no turn (rot[2]) or, for a turn, no centre (rot_ofs_x, rot_ofs_y) */
} DrawCounts;

/* One work on the canvas: its sprite and attack boxes with its origin at (px, py), as src/disp.c:540-562 and
 * src/sprite.c:590-678 draw the sprite (sized by scale, turned by rot[2] about rot_ofs or the frame's SPR_PRM centre)
 * and src/hit.c:236-258 places the boxes (x and w times scale.x, y and h times scale.y, never turned). A part at scale 0
 * is not drawn (the game draws nothing and its boxes have no size); a part whose scale or turn the run does not hold is
 * drawn at scale 1, unturned, and counted. */
static bool draw_part(App *app, const FdPlDatCharData *d, const char *stem, const MovePreviewShotTick *q, bool mirror,
                      double px, double py, double sx, double sy, DrawCounts *dc)
{
    AppShots *p = state(app);
    const CGFrame *fr = &d->rows.v[q->row];
    bool scaled = q->scale_x_known && q->scale_y_known;
    if (scaled && (q->scale_x == 0.0f || q->scale_y == 0.0f)) {
        dc->zero++;
        return true;
    }
    int64_t prm[6];
    bool own_centre = app_canvas_frame_prm(app, fr, prm); /* the record's ofs replace rot_ofs (disp.c:560-561) */
    uint32_t turn = q->rot_known ? ((uint32_t)q->rot + (own_centre ? (uint32_t)prm[2] : 0u)) & 0xffffu : 0u;
    bool turned = q->rot_known && (turn == 0 || own_centre || q->rot_ofs_known);
    if (!scaled) dc->no_scale++;
    else if (!turned) dc->no_turn++;
    bool known = scaled && turned;
    double kx = known ? (double)q->scale_x : 1.0, ky = known ? (double)q->scale_y : 1.0;
    double bb[4];
    if (known && (kx != 1.0 || ky != 1.0 || turn != 0)) {
        AppSpriteXform xf = {kx, ky, q->rot, q->rot_ofs_known ? q->rot_ofs_x : 0, q->rot_ofs_known ? q->rot_ofs_y : 0};
        if (!sprite_xform_on(app, fr, mirror, &xf, sx, sy, px, py, "shot shot_sprite", bb)) return false;
    } else if (!sprite_on(app, fr, mirror, sx, sy, px, py, "shot shot_sprite", bb)) {
        return false;
    }
    ShotPart part = {bb[0], bb[1], bb[2], bb[3], q->row, stem};
    bool no_sprite = bb[0] > bb[2]; /* nothing was drawn: the frame has no sprite, or none that can be rendered */
    bool want_boxes = target->stage ? (target->boxes || no_sprite) : true;
    static const char *const slots[2] = {"atck_box", "atck_box2"};
    FrameBox *fb = app_get_frame_box(app, q->box_no);
    for (int i = 0; i < 2; i++) {
        /* the atk and atk2 layer switches on the canvas; on the stage the Boxes switch (a part with no sprite always, and
         * the box that met the dummy on this tick, filled) */
        bool met = target->stage && contact_slot(i + 1);
        if (target->stage ? !(want_boxes || met) : !tkc_var_get_bool(app->tk, app->var_show_layer[i])) continue;
        HitBox *hb = NULL;
        app_resolve_box_for_slot(app, fb, slots[i], &hb);
        if (!hb || (hb->w == 0 && hb->h == 0)) continue;
        bool throw2 = i == 1 && (fb->atck_box2 & 0x8000);
        double nx = (double)(mirror ? -hb->x : hb->x) * kx, w = (double)hb->w * kx;
        double ny = (double)hb->y * ky, h = (double)hb->h * ky;
        double x0 = px + fmin(nx - w, nx + w) * sx, y0 = py + fmin(ny - h, ny + h) * sy;
        double x1 = px + fmax(nx - w, nx + w) * sx, y1 = py + fmax(ny - h, ny + h) * sy;
        const char *color = throw2 ? "#e040fb" : APP_BOX_COLORS[i].color;
        put_rect(app, x0, y0, x1, y1, color, throw2 ? "7 3" : "", met ? color : NULL);
        if (part.x0 > part.x1) {
            part.x0 = x0, part.y0 = y0, part.x1 = x1, part.y1 = y1;
        } else {
            part.x0 = fmin(part.x0, x0), part.y0 = fmin(part.y0, y0);
            part.x1 = fmax(part.x1, x1), part.y1 = fmax(part.y1, y1);
        }
    }
    if (target->stage && marks_cur && marks_cur->highlight_stem && stem && !strcmp(stem, marks_cur->highlight_stem) &&
        part.x0 <= part.x1) {
        /* the shot the Projectiles tab picked: a heavy outline round the part */
        char *a = pyfloat_repr(part.x0 - 4.0), *b = pyfloat_repr(part.y0 - 4.0), *c = pyfloat_repr(part.x1 + 4.0),
             *e = pyfloat_repr(part.y1 + 4.0);
        TKC(app->tk, target_canvas(app), "create", "rectangle", a, b, c, e, "-outline", "#ffd167", "-width", "3", "-tags",
            "shot shot_highlight");
        free(a);
        free(b);
        free(c);
        free(e);
    }
    if (target->stage && no_sprite && stem) {
        /* a shot with no sprite: its boxes (above) and its name, at its position */
        char x[32], y[32];
        snprintf(x, sizeof x, "%.3f", px);
        snprintf(y, sizeof y, "%.3f", py - 4.0);
        TKC(app->tk, target_canvas(app), "create", "text", x, y, "-text", stem, "-anchor", "s", "-fill",
            theme_c(app->theme, "warn"), "-font", "Consolas 9 normal", "-tags", "shot shot_name");
    }
    if (part.x0 <= part.x1) VEC_PUSH(&p->parts, part);
    return true;
}

/* The fighter's disp_dir in ref, else RUN_FIGHTER_DIR (*known false). */
static int fighter_dir(const MovePreviewPos *ref, bool *known)
{
    *known = ref && ref->dir >= 0;
    return *known ? ref->dir : RUN_FIGHTER_DIR;
}

/* The works alive on tick t (only those of the file `stem` when it is not NULL), against the fighter's place `ref` drawn
 * at (ox, oy) facing as its disp_dir fdir says: the picture is the run's when the canvas's Face Right switch agrees with
 * fdir (on for 1) and mirrored when it does not, so that a work facing as the fighter is drawn as the fighter is. notes
 * counts the lines of text already on the canvas. */
static bool draw_tick(App *app, const MovePreview *m, const FdPlDatCharData *d, const char *stem, int32_t t,
                      const MovePreviewPos *ref, int fdir, double ox, double oy, double sx, double sy, bool face_right,
                      int *notes)
{
    AppShots *p = state(app);
    size_t alive = 0, no_place = 0, no_row = 0;
    char unplaced[160] = "";
    DrawCounts dc = {0};
    bool same = face_right == (fdir == 1);
    for (size_t i = 0; i < m->shots.n; i++) {
        if (stem && (!m->shots.v[i].stem || strcmp(m->shots.v[i].stem, stem))) continue;
        const MovePreviewShotTick *q = track_at(&m->shots.v[i], t);
        if (!q) continue;
        alive++;
        bool placed = ref && ref->x_known && ref->y_known && q->x_known && q->y_known && q->dir >= 0;
        /* on the stage a work with no place says so first: its lane is hatched over that tick whatever its animation */
        if ((q->row < 0 || (uint64_t)q->row >= d->rows.n) && (placed || !target->stage)) {
            no_row++;
            continue;
        }
        if (!placed) {
            no_place++;
            if (target->stage && m->shots.v[i].stem && !strstr(unplaced, m->shots.v[i].stem) &&
                strlen(unplaced) + 12 < sizeof unplaced) /* each shot file once */
                snprintf(unplaced + strlen(unplaced), sizeof unplaced - strlen(unplaced), "%s%s", unplaced[0] ? ", " : "",
                         m->shots.v[i].stem);
            continue;
        }
        double dx = (double)(q->x - ref->x) / CONST_DOT_X_SCALE * (same ? 1.0 : -1.0);
        double dy = -(double)(q->y - ref->y) / CONST_DOT_Y_SCALE;
        bool mirror = q->dir == fdir ? face_right : !face_right; /* as the fighter when it faces as he does */
        cur_shot = i;
        if (!draw_part(app, d, m->shots.v[i].stem, q, mirror, ox + dx * sx, oy + dy * sy, sx, sy, &dc)) return false;
    }
    p->unplaced = no_place;
    char line[200];
    if (dc.zero) {
        snprintf(line, sizeof line, "%zu shot part%s at scale 0, not drawn (the game draws nothing)", dc.zero,
                 dc.zero == 1 ? "" : "s");
        put_note(app, (*notes)++, line);
    }
    if (dc.no_scale || dc.no_turn) {
        size_t n = dc.no_scale + dc.no_turn;
        snprintf(line, sizeof line, "%zu shot part%s drawn at scale 1, unturned: %zu with no scale known, %zu with no turn known",
                 n, n == 1 ? "" : "s", dc.no_scale, dc.no_turn);
        put_note(app, (*notes)++, line);
    }
    if (no_place) {
        snprintf(line, sizeof line, "%zu shot part%s alive, position not known%s", no_place, no_place == 1 ? "" : "s",
                 ref && ref->x_known && ref->y_known ? "" : " (the fighter's position on this tick is not known)");
        if (unplaced[0]) {
            size_t used = strlen(line);
            snprintf(line + used, sizeof line - used, ": %s", unplaced);
        }
        put_note(app, (*notes)++, line);
    }
    if (no_row) {
        snprintf(line, sizeof line, "%zu shot part%s alive with no animation set", no_row, no_row == 1 ? "" : "s");
        put_note(app, (*notes)++, line);
    }
    (void)alive;
    return true;
}

bool app_shots_draw(App *app, double ox, double oy, double sx, double sy, bool face_right)
{
    AppShots *p = state(app);
    p->parts.n = 0;
    p->unplaced = 0;
    p->tick = -1;
    if (!app->canvas || !app->char_data || !tkc_var_get_bool(app->tk, app->var_show_shots)) return true;
    if (!app_projectiles_move_has_shots(app)) return true;
    const FdPlDatCharData *d = NULL;
    FdPlDatCharData *tmp = NULL;
    const char *why = NULL;
    const MovePreview *m = app_shots_model(app, true, &d, &tmp, &why);
    int notes = 0;
    bool ok = true;
    if (!m) {
        char line[512];
        snprintf(line, sizeof line, "Shots: not drawn, the move is not modeled (%s)", why ? why : "no preview");
        put_note(app, notes++, line);
    } else {
        int32_t t = strip_frame_tick(app, m, d, app->current_frame_idx, app->current_tick_in_frame);
        p->tick = t;
        if (t < 0) {
            put_note(app, notes++, "Shots: the run does not show this frame");
        } else {
            /* the canvas draws the fighter facing as the switch says: the shots are placed against him on this tick */
            const MovePreviewPos *ref = fighter_at(m, t);
            bool dir_known = false;
            int fdir = fighter_dir(ref, &dir_known);
            ok = draw_tick(app, m, d, NULL, t, ref, fdir, ox, oy, sx, sy, face_right, &notes);
            if (ok && !dir_known && p->parts.n)
                put_note(app, notes++, "The fighter's facing on this tick is not known: the shots are placed as if disp_dir were 1");
        }
    }
    if (tmp) {
        frame_data_free(tmp);
        free(tmp);
    }
    return ok;
}

size_t app_shots_drawn(const App *app)
{
    return app->shots ? app->shots->parts.n : 0;
}

/* ---- the click ---- */

/* The first "anim" row of the entry e, else of the whole tree, with this state; NULL when there is none. */
static const SgItem *state_row(const App *app, const SgEntry *e, int64_t group, int64_t anim, const SgEntry **entry)
{
    for (size_t k = 0; e && k < e->items.n; k++) {
        const SgItem *it = e->items.v[k];
        if (strcmp(it->kind, "anim") || it->ref[0] != group || it->ref[1] != anim) continue;
        *entry = e;
        return it;
    }
    const SgTree *t = app->sg_tree;
    for (size_t f = 0; t && f < t->folders.n; f++) {
        const SgFolder *fo = t->folders.v[f];
        for (size_t i = 0; i < fo->entries.n; i++) {
            const SgEntry *x = fo->entries.v[i];
            for (size_t k = 0; k < x->items.n; k++) {
                const SgItem *it = x->items.v[k];
                if (strcmp(it->kind, "anim") || it->ref[0] != group || it->ref[1] != anim) continue;
                *entry = x;
                return it;
            }
        }
    }
    return NULL;
}

bool app_shots_click(App *app, double x, double y)
{
    AppShots *p = app->shots;
    if (!p || !app->move_tree) return false;
    int32_t row = -1;
    const char *stem = NULL;
    for (size_t i = p->parts.n; i-- > 0 && row < 0;) {
        const ShotPart *s = &p->parts.v[i];
        if (s->x0 <= x && x <= s->x1 && s->y0 <= y && y <= s->y1) row = s->row, stem = s->stem;
    }
    if (row < 0) return false;
    const FdPlDatCharData *d = NULL;
    FdPlDatCharData *tmp = NULL;
    const char *why = NULL;
    if (!app_shots_model(app, false, &d, &tmp, &why) || !d) return false;
    AppShotSeenVec own = {0};
    app_shots_row_owners(app, d, row, &own);
    if (tmp) {
        frame_data_free(tmp);
        free(tmp);
    }
    const SgEntry *cur = app_current_tree_entry(app), *e = NULL;
    const SgItem *it = NULL;
    /* a row several states hold: first a state whose tree row names a routine of the part's own shot file, else the
     * first that has a row */
    for (size_t i = 0; i < own.n && !it && stem; i++) {
        const SgEntry *oe = NULL;
        const SgItem *oi = state_row(app, cur, own.v[i].group, own.v[i].anim, &oe);
        for (size_t k = 0; oi && k < oi->funcs.n && !it; k++) {
            char fs[9];
            if (state_groups_shot_stem(oi->funcs.v[k], fs) && !strcmp(fs, stem)) it = oi, e = oe;
        }
    }
    for (size_t i = 0; i < own.n && !it; i++) it = state_row(app, cur, own.v[i].group, own.v[i].anim, &e);
    VEC_FREE(&own);
    if (!it) {
        app_set_status(app, "Shot part: the move tree has no row of the state it shows.");
        return true;
    }
    move_tree_view_goto(app->move_tree, e, it);
    return true;
}

void app_shots_free(App *app)
{
    AppShots *p = app->shots;
    if (!p) return;
    model_drop(p);
    VEC_FREE(&p->parts);
    free(p->row_entry);
    free(p->row_stem);
    free(p);
    app->shots = NULL;
}

void app_shots_forget_parts(App *app)
{
    if (!app->shots) return;
    app->shots->parts.n = 0;
    app->shots->unplaced = 0;
    app->shots->tick = -1;
}

bool app_shots_follow_ticks(App *app)
{
    return app->canvas && app->char_data && tkc_var_get_bool(app->tk, app->var_show_shots) &&
           app_projectiles_move_has_shots(app);
}

int32_t app_shots_tick(const App *app)
{
    return app->shots ? app->shots->tick : -1;
}

/* ---- the shot row ---- */

/* The ticks the works of the file `stem` are alive on: the first tick of the first to the last tick of the last; false
 * when the run made no work of it. */
static bool row_span(const MovePreview *m, const char *stem, int32_t *first, int32_t *last)
{
    *first = INT32_MAX;
    *last = -1;
    for (size_t i = 0; i < m->shots.n; i++) {
        const MovePreviewShot *s = &m->shots.v[i];
        if (!s->stem || strcmp(s->stem, stem)) continue;
        if (s->first_tick < *first) *first = s->first_tick;
        if (s->last_tick > *last) *last = s->last_tick;
    }
    return *last >= 0 && *first <= *last;
}

static int32_t row_cursor(const AppShots *p, int32_t first, int32_t last)
{
    return p->row_tick < first ? first : p->row_tick > last ? last : p->row_tick;
}

static void drop_tmp(FdPlDatCharData *tmp)
{
    if (!tmp) return;
    frame_data_free(tmp);
    free(tmp);
}

void app_shots_open_row(App *app, const SgEntry *e, const SgItem *item)
{
    AppShots *p = state(app);
    app_stop_play(app);
    free(p->row_entry);
    free(p->row_stem);
    p->row_entry = util_xstrdup(e && e->key ? e->key : "");
    p->row_stem = util_xstrdup(item && item->key ? item->key : "");
    p->row_tick = -1;
    /* opening the move's strip may have highlighted one of its states: the shot row stays the selected one */
    if (app->move_tree) move_tree_view_highlight(app->move_tree, move_tree_view_find_item(app->move_tree, item));
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

bool app_shots_row_active(App *app)
{
    AppShots *p = app->shots;
    const SgEntry *e = NULL;
    const SgItem *it = NULL;
    if (!p || !p->row_stem || !app->move_tree || !move_tree_view_selected(app->move_tree, &e, &it)) return false;
    return e && it && !strcmp(it->kind, "shot") && it->key && !strcmp(it->key, p->row_stem) && e->key &&
           !strcmp(e->key, p->row_entry);
}

/* 2 when a work of `stem` alive on tick t has an attack box, 1 when one is alive, else 0. */
static unsigned char tick_kind(App *app, const MovePreview *m, const char *stem, int32_t t)
{
    unsigned char k = 0;
    for (size_t i = 0; i < m->shots.n && k < 2; i++) {
        if (!m->shots.v[i].stem || strcmp(m->shots.v[i].stem, stem)) continue;
        const MovePreviewShotTick *q = track_at(&m->shots.v[i], t);
        if (!q) continue;
        k = 1;
        if (q->box_no < 0) continue;
        HitBox *hb = NULL;
        app_resolve_box_for_slot(app, app_get_frame_box(app, q->box_no), "atck_box", &hb);
        if (hb && (hb->w || hb->h)) k = 2;
    }
    return k;
}

bool app_shots_row_ticks(App *app, AppShotRow *out, unsigned char **kinds)
{
    AppShots *p = app->shots;
    if (kinds) *kinds = NULL;
    if (!p || !p->row_stem) return false;
    const FdPlDatCharData *d = NULL;
    FdPlDatCharData *tmp = NULL;
    const char *why = NULL;
    const MovePreview *m = app_shots_model(app, true, &d, &tmp, &why);
    bool ok = m && row_span(m, p->row_stem, &out->first, &out->last);
    if (ok) {
        out->total = m->total;
        out->cur = row_cursor(p, out->first, out->last);
        if (kinds) {
            size_t n = (size_t)(out->last - out->first + 1);
            *kinds = util_xmalloc(n);
            for (size_t i = 0; i < n; i++) (*kinds)[i] = tick_kind(app, m, p->row_stem, out->first + (int32_t)i);
        }
    }
    drop_tmp(tmp);
    return ok;
}

bool app_shots_row_move(App *app, int how, int64_t n)
{
    if (!app_shots_row_active(app)) return false;
    AppShots *p = app->shots;
    AppShotRow r;
    if (!app_shots_row_ticks(app, &r, NULL)) {
        app_stop_play(app);
        return true;
    }
    int64_t span = (int64_t)r.last - r.first + 1, t = r.cur;
    if (how == SHOT_ROW_SET) {
        t = n;
    } else if (how == SHOT_ROW_STEP) {
        t = r.first + util_py_mod((int64_t)r.cur - r.first + n, span);
    } else {
        t = (int64_t)r.cur + n;
        if (t > r.last) {
            if (tkc_var_get_bool(app->tk, app->var_loop)) {
                t = r.first + (t - r.first) % span;
            } else {
                t = r.last;
                app_stop_play(app);
            }
        }
    }
    if (t < r.first) t = r.first;
    if (t > r.last) t = r.last;
    p->row_tick = (int32_t)t;
    app_refresh_timeline(app);
    app_redraw_canvas(app);
    return true;
}

bool app_shots_draw_row(App *app, double ox, double oy, double sx, double sy, bool face_right)
{
    AppShots *p = state(app);
    p->parts.n = 0;
    p->unplaced = 0;
    p->tick = -1;
    const FdPlDatCharData *d = NULL;
    FdPlDatCharData *tmp = NULL;
    const char *why = NULL;
    const MovePreview *m = app_shots_model(app, true, &d, &tmp, &why);
    const char *stem = p->row_stem;
    int notes = 0;
    bool ok = true;
    char line[512];
    int32_t first = 0, last = 0;
    if (!m) {
        snprintf(line, sizeof line, "Shot %s: not drawn, the move is not modeled (%s)", stem,
                 why ? why : "no preview of this move");
        put_note(app, notes++, line);
    } else if (!row_span(m, stem, &first, &last)) {
        snprintf(line, sizeof line, "Shot %s: not drawn, the move's preview made no work of it", stem);
        put_note(app, notes++, line);
    } else {
        int32_t t = row_cursor(p, first, last);
        p->tick = t;
        /* the row's picture is placed against the fighter on the shot's first tick, facing as he does then */
        const MovePreviewPos *ref = fighter_at(m, first);
        bool ref_known = ref && ref->x_known && ref->y_known, ref_dir_known = false;
        int fdir = fighter_dir(ref, &ref_dir_known);
        bool same = face_right == (fdir == 1);
        if (!ref_dir_known) {
            put_note(app, notes++, "The fighter's facing on the shot's first tick is not known: the picture is placed as if disp_dir were 1");
        }
        if (t < m->total) {
            /* the fighter, while the move lasts, with the frame the preview shows on the tick, facing as he does on it */
            const MovePreviewSpan *sp = move_preview_at(m, t);
            const MovePreviewPos *at = fighter_at(m, t);
            if (sp && ref_known && at && at->x_known && at->y_known) {
                double dx = (double)(at->x - ref->x) / CONST_DOT_X_SCALE * (same ? 1.0 : -1.0);
                double dy = -(double)(at->y - ref->y) / CONST_DOT_Y_SCALE;
                double bb[4];
                bool at_known = false;
                int at_dir = fighter_dir(at, &at_known);
                if (!at_known) {
                    at_dir = fdir;
                    put_note(app, notes++, "The fighter's facing on this tick is not known: he is drawn facing as on the shot's first tick");
                }
                ok = app_canvas_sprite_at(app, &sp->frame, at_dir == fdir ? face_right : !face_right, sx, sy,
                                          ox + dx * sx, oy + dy * sy, "shot shot_fighter", bb);
            } else if (sp) {
                put_note(app, notes++, "The fighter is not drawn: his position on this tick is not known");
            }
        } else {
            snprintf(line, sizeof line, "The move ended after tick %d: the shot plays on alone", (int)m->total);
            put_note(app, notes++, line);
        }
        if (ok) ok = draw_tick(app, m, d, stem, t, ref, fdir, ox, oy, sx, sy, face_right, &notes);
        /* the works the run lost: how long it followed each, and why */
        size_t lost = 0;
        for (size_t i = 0; i < m->shots.n; i++) {
            const MovePreviewShot *s = &m->shots.v[i];
            if (!s->stem || strcmp(s->stem, stem) || s->end != RR_SHOT_LOST) continue;
            if (lost++ >= 4) continue;
            snprintf(line, sizeof line, "The run lost a work of this shot after following it %d tick%s (to tick %d): %s",
                     (int)(s->last_tick - s->first_tick + 1), s->last_tick == s->first_tick ? "" : "s",
                     (int)s->last_tick + 1, s->why ? s->why : "no reason recorded");
            put_note(app, notes++, line);
        }
        if (lost > 4) {
            snprintf(line, sizeof line, "... and %zu more lost works", lost - 4);
            put_note(app, notes++, line);
        }
    }
    drop_tmp(tmp);
    return ok;
}

/* ---- the preview window's stage (app_move_preview.c, part 3 of the design) ---- */

bool app_shots_sprite_at(App *app, const char *canvas, const CGFrame *fr, bool flip, double sx, double sy, double x,
                         double y, const char *tags, double bbox[4])
{
    const char *keep = app->canvas;
    app->canvas = canvas;
    bool ok = app_canvas_sprite_at(app, fr, flip, sx, sy, x, y, tags, bbox);
    app->canvas = keep;
    return ok;
}

bool app_shots_draw_stage(App *app, const char *canvas, double ox, double oy, double sx, double sy, bool boxes,
                          const MovePreview *m, const FdPlDatCharData *d, int32_t tick)
{
    return app_shots_draw_stage_marked(app, canvas, ox, oy, sx, sy, boxes, m, d, tick, NULL);
}

bool app_shots_draw_stage_marked(App *app, const char *canvas, double ox, double oy, double sx, double sy, bool boxes,
                                 const MovePreview *m, const FdPlDatCharData *d, int32_t tick, const AppShotsMarks *marks)
{
    AppShots *p = state(app);
    /* the Move workspace's canvas keeps the parts it drew (its clicks read them) and its count of unplaced ones */
    size_t kept_parts = p->parts.n, kept_unplaced = p->unplaced;
    /* World coordinates: x 0 is the middle of the screen at the start of a round and y 0 the ground (the run starts the
     * fighter at +-128 dots, routine_run_run.c:1181), so the reference is a fighter at (0, 0) facing as disp_dir 1
     * drawn at (ox, oy) with the switch "on". */
    MovePreviewPos ref = {tick, true, true, 0.0f, 0.0f, RUN_FIGHTER_DIR};
    DrawTarget stage = {canvas, true, boxes};
    const DrawTarget *keep = target;
    target = &stage;
    marks_cur = marks, marks_model = m, marks_tick = tick;
    int notes = 0;
    bool ok = draw_tick(app, m, d, NULL, tick, &ref, RUN_FIGHTER_DIR, ox, oy, sx, sy, true, &notes);
    marks_cur = NULL, marks_model = NULL;
    target = keep;
    p->parts.n = kept_parts;
    p->unplaced = kept_unplaced;
    return ok;
}

int app_shots_track_state(const MovePreviewShot *s, int32_t tick)
{
    const MovePreviewShotTick *q = track_at(s, tick);
    if (!q) return 0;
    return q->x_known && q->y_known && q->dir >= 0 ? 2 : 1;
}

void app_shots_end_label(const MovePreviewShot *s, char *out, size_t n)
{
    switch (s->end) {
    case RR_SHOT_FREED: snprintf(out, n, "freed"); break;
    case RR_SHOT_LEFT_SCREEN: snprintf(out, n, "left screen"); break;
    case RR_SHOT_LOST: snprintf(out, n, "lost: %s", s->why ? s->why : "no reason recorded"); break;
    case RR_SHOT_CUT: snprintf(out, n, "cut"); break;
    default: snprintf(out, n, "run ended"); break; /* RR_SHOT_OPEN: the run stopped with the shot alive */
    }
}
