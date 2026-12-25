/* The Spread: three slanted panels a side that open and close with the member being chosen, one roster in two halves at the
   foot of the V between the sides, and the sprites beside it on two levels.
   Drawn as tools/select_bake/pages/c-panels.bake.js does it, moved as c-panels.html does; its numbers are
   select_geom.h's (sel_spread_geom), its layers those of spread-<theme>.SEL. */
#include <math.h>
#include <string.h>
#define SEL_GEOM_SPREAD
#include "select_engine.h"

static const SEL_SPREAD_GEOM* g;

static void parts(int theme, int aspect, SEL_PARTS* out) {
    g = &sel_spread_geom[theme][aspect];
    *out = (SEL_PARTS){ &g->name, &g->assist, &g->clock, g->plate_w, g->assist_w, { (unsigned)g->player[0], (unsigned)g->player[1] },
                        (unsigned)g->ink };
}

static float mix(float a, float b, float t) {
    return a + (b - a) * t;
}

/* what CSS's `ease` makes of the time since, over ms */
static float fade(int since, float ms) {
    return sel_ease(sel_ms(since) / ms, .25f, .1f, .25f, 1);
}

/* ---- what slides to its new place when that changes */
typedef struct {
    float from[3], to[3], now[3];
    int at;
} SLIDE;

enum { WAITS, OPEN, TAKEN, WHOLE };     /* a panel */

static struct {
    SLIDE bar[3];               /* the dividers: x at y 0 */
    SLIDE number[3];            /* x, y, scale */
    SLIDE foot[3];              /* the sprites: x, y, scale */
    SLIDE name, cursor;         /* x, y, width; x, y */
    struct {
        int is, was, at;
    } panel[3];
    int stands[3], shown[3];    /* the sprite was drawn in the frame before, and is since then */
    int chose;                  /* there was a cursor in the frame before */
    int assist_at, fighter, assist;     /* the assists' plate as it was last drawn */
} now[2];

static int drawn, aspect;
static int came_in;             /* the panels are in their places: they stay there when the rest goes */

static void slide(SLIDE* s, int jump, float ms, float x1, float x2, float x, float y, float k) {
    const float to[3] = { x, y, k };
    float t;
    if (jump) {
        memcpy(s->from, to, sizeof to);
        memcpy(s->to, to, sizeof to);
        s->at = sel.now;
    } else if (memcmp(s->to, to, sizeof to)) {
        memcpy(s->from, s->now, sizeof to);
        memcpy(s->to, to, sizeof to);
        s->at = sel.now;
    }
    t = sel_ease(sel_ms(s->at) / ms, x1, .9f, x2, 1);
    for (int i = 0; i < 3; i++) s->now[i] = mix(s->from[i], to[i], t);
}

static float mirror(int side, float x) {
    return side ? 1280 - x : x;
}

/* the dividers lean, but for the first, which is the screen's edge */
static float lean(float x, float y) {
    return x == g->outside ? x : x + g->slant * y;
}

static float middle(float l, float r, float y) {
    return (fmaxf(0, lean(l, y)) + lean(r, y)) / 2;
}

static float divider(int side, int i) {
    return i ? now[side].bar[i - 1].now[0] : g->outside;
}

static void clip_panel(int side, int i, float grow) {
    float l = divider(side, i), r = divider(side, i + 1), h = g->floor;
    const float p[4][2] = { { mirror(side, lean(l, 0) - grow), 0 }, { mirror(side, lean(r, 0) + grow), 0 },
                            { mirror(side, lean(r, h) + grow), h }, { mirror(side, lean(l, h) - grow), h } };
    sel_clip_poly(p, 4);
}

static int has_cursor(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    int id = s->of[s->member].fighter;
    return sel_chooses(s) && !sel.side[side].solid && id >= 0 && id < SELECT_CHARS && g->cells[id].y > 0;
}

/* where everything of a side is to be, and how far it is on its way */
static void settle(const SELECT_VIEW* view, int side, int jump) {
    const SELECT_SIDE* s = &view->side[side];
    int solid = sel.side[side].solid, open = s->in && !s->cpu && !solid && s->step >= SELECT_BROWSE ? s->member : 3;
    const Float* b = g->dividers[open];
    for (int i = 0; i < 3; i++) {
        const SELECT_MEMBER* m = &s->of[i];
        int is = solid && (!s->cpu || m->shown) ? WHOLE : open < 3 && m->done ? TAKEN : i == open ? OPEN : WAITS;
        slide(&now[side].bar[i], jump, 420, .3f, .25f, b[i + 1], 0, 0);
        if (is == OPEN)
            slide(&now[side].number[i], jump, 420, .3f, .25f, mirror(side, fmaxf(0, b[i]) + g->number.open[i][0]), g->number.open[i][1], g->number.open_k);
        else
            slide(&now[side].number[i], jump, 420, .3f, .25f, mirror(side, middle(b[i], b[i + 1], g->floor / 2.f)), g->floor / 2.f, g->number.wait_k);
        if (jump) now[side].panel[i].was = is, now[side].panel[i].at = sel.now - 600;
        else if (now[side].panel[i].is != is) now[side].panel[i].was = now[side].panel[i].is, now[side].panel[i].at = sel.now;
        now[side].panel[i].is = is;
        if (m->shown) {
            int back = open < 3 && m->done && i < 2;
            const Sint16* f = open == 3 ? g->foot[i] : back ? g->foot_back[open][i] : g->foot_now[open];
            if (jump || !now[side].stands[i]) now[side].shown[i] = sel.now;
            slide(&now[side].foot[i], jump || !now[side].stands[i], 420, .3f, .25f, mirror(side, f[0]), f[1], g->spr_scale[!back]);
        }
        now[side].stands[i] = m->shown;
    }
    if (has_cursor(view, side)) {
        const Sint16* n = (s->step == SELECT_ASSIST ? g->name_up : g->name_at)[side];
        const SEL_SPREAD_GEOM_CELLS* c = &g->cells[s->of[s->member].fighter];
        slide(&now[side].name, jump || !now[side].chose, 300, .3f, .25f, n[0], n[1], n[2]);
        slide(&now[side].cursor, jump || !now[side].chose, 110, .2f, .3f, c->x, c->y, 0);
    }
    now[side].chose = has_cursor(view, side);
}

/* ---- the panels */
static void ground(int side, int i, int is) {
    static const unsigned plain[2][4] = { { 0xff182448, 0xff304a80, 0xff182448, 0xff2f6fd0 }, { 0xff301c38, 0xff5a3050, 0xff301c38, 0xffc22d50 } };
    if (!sel.have) sel_fill(plain[side][is]);
    sel_layerf(0, 0, is == WHOLE ? i == 1 && sel.theme == SEL_PANEL ? "lit_mid" : "lit" : is == OPEN ? "ground" : "ground_dim");
}

/* a confirmed member's painting, see-through until the team is whole; it goes with its panel */
static void banner(const SELECT_VIEW* view, int side, int i) {
    const SEL_SIDE* e = &sel.side[side];
    const SEL_SPREAD_GEOM_BANNER* b = &g->banner;
    float full = e->solid ? sel_ease(sel_ms(e->full) / 420, .3f, .9f, .25f, 1) : 0, k = mix(b->k[0], b->k[1], full);
    float x = mirror(side, middle(divider(side, i), divider(side, i + 1), b->at)), y = b->y + b->off;
    SEL_KEY key;
    if (e->solid) key = sel_enter(SEL_ON_FULL, SEL_MV_BANNER, side, i, e->full, x - b->w / 2.f, y, b->w, b->pivot * 2);
    else key = sel_enter(SEL_ON_JOIN, SEL_MV_BANNER, side, i, e->join[i], x, y, 0, 0);
    sel_light(key.bright);
    sel_alpha(e->solid ? mix(b->alpha[0], b->alpha[1], fade(e->full, 300)) : b->alpha[0] * fade(e->join[i], 300));
    sel_banner(view, side, i, x - b->w / 2.f * k, y + b->pivot * (1 - k), b->w * k, b->h * k, g->banner_face, b->zoom);
    sel_pop();
}

/* the light as a banner comes down on its panel. It has no part in the wait for it, in which it would stand at its first key */
static void flash(int side, int i) {
    static const unsigned light[SEL_THEMES] = { 0xffdff6ff, 0xffffffff, 0xffffe9b8 };
    int full = sel.side[side].full;
    float first;
    if (!sel.side[side].solid || !sel_moving(SEL_ON_FULL, SEL_MV_FLASH, i, full)) return;
    first = sel_enter(SEL_ON_FULL, SEL_MV_FLASH, side, i, sel.now, 0, 0, 0, 0).alpha;
    sel_pop();
    if (sel_enter(SEL_ON_FULL, SEL_MV_FLASH, side, i, full, 0, 0, 0, 0).alpha < first) sel_fill(light[sel.theme]);
    sel_pop();
}

static void panels(const SELECT_VIEW* view, int side) {
    /* each banner that comes down shakes the side */
    for (int i = 0; i < 3; i++) sel_enter(sel.side[side].solid ? SEL_ON_FULL : SEL_ON_IN, SEL_MV_SHAKE, side, i, sel.side[side].full, 0, 0, 0, 0);
    for (int i = 0; i < 3; i++) {
        int is = now[side].panel[i].is, was = now[side].panel[i].was, at = now[side].panel[i].at;
        int numbered = is <= OPEN, had = was <= OPEN;
        /* Panel Break's grounds change at once, as they are printed; all light up slowly */
        float t = sel.theme == SEL_PANEL && is != WHOLE ? 1 : fade(at, 300), n = fade(at, 250);
        clip_panel(side, i, 0);
        if (t < 1) ground(side, i, was);
        sel_push();
        sel_alpha(t);
        ground(side, i, is);
        sel_pop();
        n = numbered ? had ? 1 : n : had ? 1 - n : 0;
        if (n > 0 && sel.roster) {
            const float* p = now[side].number[i].now;
            char name[] = { 'n', 'u', 'm', (char)('0' + i), 0 };
            sel_layer(name, p[0] - g->big_num * p[2], p[1] - g->big_num * p[2], p[2], p[2], (unsigned)(255 * n) << 24 | 0xffffff);
        }
        if (is >= TAKEN) banner(view, side, i);
        flash(side, i);
        sel_clip_none();
    }
    for (int i = 0; i < 3; i++) {
        float x = now[side].bar[i].now[0], h = i == 2 ? g->cells[0].y + 4 * g->cell_h : g->floor;
        const float p[4][2] = { { mirror(side, x - 5), 0 }, { mirror(side, x + 5), 0 }, { mirror(side, lean(x, h) + 5), h }, { mirror(side, lean(x, h) - 5), h } };
        if (sel.have) sel_layerf(mirror(side, x), 0, "bar%d%d", side, i);
        else sel_poly(p, 4, 0xffa8b8d8);
    }
    for (int i = 0; i < 3; i++) sel_pop();
}

/* a confirmed member's large painting on its way out. sel_painting has one wipe a side, and that is the next member's by now */
static void leaving(const SELECT_VIEW* view, int side, int i) {
    const SELECT_MEMBER* m = &view->side[side].of[i];
    const SEL_SPREAD_GEOM_ART* a = &g->art[side][i];
    const ART_FIGURE* f = select_art_figure(m->fighter);
    ART_PIECE p;
    float k;
    if (view->side[side].cpu || !m->done || !sel_moving(SEL_ON_JOIN, SEL_MV_ART_LEAVE, 0, sel.side[side].join[i])) return;
    if (f == NULL || select_art_painting(m->fighter, m->colour, m->normal, &p) == ART_NONE) return;
    k = fminf((float)a->w / f->w, (float)a->h / f->h);
    clip_panel(side, i, g->art_grow * (1 - sel_ease(sel_ms(now[side].panel[i].at) / 420, .3f, .9f, .25f, 1)));
    sel_enter(SEL_ON_JOIN, SEL_MV_ART_LEAVE, side, 0, sel.side[side].join[i], a->x, a->y, a->w, a->h);
    sel_picture(&p, a->x + (a->w - f->w * k) / 2, a->y + a->h - f->h * k, f->w * k, f->h * k, f->right != (side == 0), SEL_WHITE, 0);
    sel_pop();
    sel_clip_none();
}

/* the fighter under the cursor: whole, over the dividers beside him */
static void painting(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    const SEL_SPREAD_GEOM_ART* a = &g->art[side][s->member];
    for (int i = 0; i < 3; i++) leaving(view, side, i);
    if (!has_cursor(view, side)) return;
    clip_panel(side, s->member, g->art_grow * sel_ease(sel_ms(now[side].panel[s->member].at) / 420, .3f, .9f, .25f, 1));
    sel_enter(SEL_ON_CURSOR, SEL_MV_ART, side, 0, sel.side[side].cursor, a->x, a->y, a->w, a->h);
    sel_painting(view, side, s->member, a->x, a->y, a->w, a->h, .5f, NULL, 0);
    sel_pop();
    sel_clip_none();
}

/* ---- the roster */
static void roster(const SELECT_VIEW* view) {
    static const unsigned plain[2] = { 0xff283468, 0xff3a2c58 };
    int full = sel.side[0].full > sel.side[1].full ? sel.side[0].full : sel.side[1].full;
    float over = sel.side[0].solid && sel.side[1].solid ? fade(full, 300) : 0;      /* no one chooses any more */
    sel_layerf(0, 0, "cells");
    for (int id = 0; id < SELECT_CHARS; id++) {
        const SEL_SPREAD_GEOM_CELLS* c = &g->cells[id];
        const Float face[4] = { g->cell_face[0] + c->x, g->cell_face[1] + c->y, g->cell_face[2], g->cell_face[3] };
        float q[4][2];
        int taken[2], half = c->side;
        if (c->y <= 0) continue;
        for (int i = 0; i < 4; i++) q[i][0] = g->cell_clip[half][i][0] + c->x, q[i][1] = g->cell_clip[half][i][1] + c->y;
        if (!sel.have) sel_poly((const float(*)[2])q, 4, plain[half]);
        for (int side = 0; side < 2; side++) {
            taken[side] = sel_taken(&view->side[side], id);
            if (has_cursor(view, side) && view->side[side].of[view->side[side].member].fighter == id) sel_layerf(c->x, c->y, "hot%d", half);
        }
        if (!sel_has(view->side[half].open, id)) {
            sel_poly((const float(*)[2])q, 4, 0xb0000000);
            continue;
        }
        sel_clip_poly((const float(*)[2])q, 4);
        sel_push();
        if (over > 0) sel_light(mix(1, g->over_dark, over));
        sel_face(id, half, face, (taken[0] || taken[1]) && over < 1 ? g->taken_dark : 1);
        sel_pop();
        for (int side = 0; side < 2; side++) {
            float x = taken[0] && taken[1] && side ? c->x + 25.6f : c->x, w = taken[0] && taken[1] ? 26 : 52;
            if (taken[side]) sel_box(x, c->y + g->cell_h - g->taken_bar, w, g->taken_bar, sel.parts.player[side]);
        }
        sel_clip_none();
    }
}

static void cursors(const SELECT_VIEW* view) {
    int same = has_cursor(view, 0) && has_cursor(view, 1) &&
               view->side[0].of[view->side[0].member].fighter == view->side[1].of[view->side[1].member].fighter;
    for (int side = 0; side < 2; side++) {
        const SELECT_SIDE* s = &view->side[side];
        float x = now[side].cursor.now[0], y = now[side].cursor.now[1], l = x - 5, t = y - 6, w = 62, h = g->cell_h + 12.f;
        /* two on one cell: player 1 has the upper left half of the outline, player 2 the lower right */
        const float half[2][3][2] = { { { l - .3f * w, t - .4f * h }, { l + 1.1f * w, t - .4f * h }, { l - .3f * w, t + 1.4f * h } },
                                      { { l + 1.1f * w, t - .4f * h }, { l + 1.3f * w, t + 1.4f * h }, { l - .3f * w, t + 1.4f * h } } };
        int cell;
        if (!has_cursor(view, side)) continue;
        cell = g->cells[s->of[s->member].fighter].side;
        if (same) sel_clip_poly(half[side], 3);
        sel_layerf(x, y, "cursor%d%d", side, cell);
        if (!sel.have) {
            float q[4][2];
            for (int i = 0; i < 4; i++) q[i][0] = g->cell_clip[cell][i][0] + x, q[i][1] = g->cell_clip[cell][i][1] + y;
            sel_line((const float(*)[2])q, 4, 5, sel.parts.player[side], 1);
        }
        sel_clip_none();
        sel_layerf(x + g->tag[side][0], y + g->tag[side][1], "tag%d", side);
    }
}

/* ---- the sprites, each on its shade: those of the taken members stand farther back, darker and smaller */
static void sprites(const SELECT_VIEW* view, int side, int front) {
    for (int i = 0; i < 3; i++) {
        const float* at = now[side].foot[i].now;
        float near, k;
        if (!view->side[side].of[i].shown || (now[side].foot[i].to[2] == g->spr_scale[1]) != front) continue;
        near = (at[2] - g->spr_scale[0]) / (g->spr_scale[1] - g->spr_scale[0]), k = mix(g->shade_k[0], g->shade_k[1], near);
        sel_push();
        sel_alpha(sel_ms(now[side].shown[i]) / 200);
        sel_layer("shade", at[0] + g->shade_at[0] * k, at[1] + .5f + (g->shade_at[1] - .5f) * k, k, k, SEL_WHITE);
        sel_enter(SEL_ON_FULL, SEL_MV_SPRITE, side, i, sel.side[side].full, 0, 0, 0, 0);
        sel_sprite(side, i, at[0], at[1], at[2], !front, sel.side[side].solid && i == 1, mix(g->back_dark, 1, near), NULL, 0);
        sel_pop();
        sel_pop();
    }
}

/* ---- the plates at the foot */
static void names(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    const SEL_SIDE* e = &sel.side[side];
    const float* at = now[side].name.now;
    float gone = !e->solid ? 0 : s->cpu ? 1 : fade(e->full, 180);
    if (has_cursor(view, side) || (e->solid && gone < 1)) {
        sel_push();
        sel_alpha(1 - gone);
        sel_plate(sel_fighter(s->of[e->solid ? e->last : s->member].fighter), side, at[0], at[1] + 60 * gone, at[2]);
        sel_pop();
    }
    for (int i = 0; i < 3 && e->solid; i++) {
        const Sint16* n = g->banner_name[side][i];
        if (s->cpu && !s->of[i].shown) continue;
        sel_enter(SEL_ON_FULL, SEL_MV_BANNER_NAME, side, i, e->full, n[0], n[1], n[2], 0);
        sel_plate(sel_fighter(s->of[i].fighter), side, n[0], n[1], n[2]);
        sel_pop();
    }
}

static void assists(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    const Sint16* at = g->assist_at[side];
    if (has_cursor(view, side) && s->step == SELECT_ASSIST) {
        now[side].assist_at = sel.now, now[side].fighter = s->of[s->member].fighter, now[side].assist = s->of[s->member].assist;
        sel_enter(SEL_ON_PICK, SEL_MV_ASSIST, side, 0, sel.side[side].pick, at[0], at[1], at[2], at[2] * 66 / 480.f);
    } else {            /* it goes down again */
        float gone = fade(now[side].assist_at, 180);
        if (gone >= 1) return;
        sel_push();
        sel_move(0, 68 * gone);
        sel_alpha(1 - gone);
    }
    sel_assists(now[side].fighter, now[side].assist, at[0], at[1], at[2]);
    sel_pop();
}

static void draw(const SELECT_VIEW* view) {
    float tall = sel.height;
    int jump = sel.now != drawn + 1 || aspect != sel.aspect;
    if (sel.now != drawn + 1) came_in = 0, now[0].assist_at = now[1].assist_at = sel.now - 600;
    drawn = sel.now, aspect = sel.aspect;
    for (int side = 0; side < 2; side++) settle(view, side, jump);
    if (!sel_moving(SEL_ON_IN, SEL_MV_FRAMES, 0, 0)) came_in = 1;

    sel_enter(SEL_ON_IN, SEL_MV_BACK, 0, 0, 0, 0, 0, 1280, tall);
    sel_layerf(0, 0, "back");
    sel_pop();
    /* the panels stay to the end: the dividers and the bar below them have the banners' edges under them */
    sel_enter(SEL_ON_IN, came_in ? SEL_MV_BACK : SEL_MV_FRAMES, 0, 0, 0, 0, 0, 1280, tall);
    for (int side = 0; side < 2; side++) panels(view, side);
    sel_layerf(0, 0, "front");
    if (!sel.have) sel_box(0, g->floor, 1280, 12, 0xffa8b8d8);
    sel_depth(SEL_BETWEEN);
    for (int side = 0; side < 2 && sel.roster; side++) painting(view, side);
    sel_pop();
    if (!sel.roster) return;

    sel_depth(SEL_UNDER);
    sel_enter(SEL_ON_IN, SEL_MV_ROSTER, 0, 0, 0, 0, 0, 1280, tall);
    roster(view);
    sel_pop();
    sel_enter(SEL_ON_IN, SEL_MV_PLATES, 0, 0, 0, 0, 0, 1280, tall);
    for (int side = 0; side < 2; side++) sprites(view, side, 0);
    sel_pop();

    sel_depth(SEL_BETWEEN);
    sel_enter(SEL_ON_IN, SEL_MV_CLOCK, 0, 0, 0, g->clock_at[0], g->clock_at[1], g->clock_at[2], g->clock_at[2]);
    sel_layerf(0, 0, "title");
    sel_clock(view, g->clock_at[0], g->clock_at[1], g->clock_at[2]);
    sel_pop();
    sel_enter(SEL_ON_IN, SEL_MV_PLATES, 0, 0, 0, 0, 0, 1280, tall);
    for (int side = 0; side < 2; side++) names(view, side);
    for (int side = 0; side < 2; side++) assists(view, side);
    sel_pop();
    sel_enter(SEL_ON_IN, SEL_MV_ROSTER, 0, 0, 0, 0, 0, 1280, tall);
    cursors(view);
    sel_pop();
    sel_enter(SEL_ON_IN, SEL_MV_PLATES, 0, 0, 0, 0, 0, 1280, tall);
    for (int side = 0; side < 2; side++) sprites(view, side, 1);
    sel_pop();
}

const SEL_SCREEN select_spread = { SELECT_SPREAD, parts, draw };
