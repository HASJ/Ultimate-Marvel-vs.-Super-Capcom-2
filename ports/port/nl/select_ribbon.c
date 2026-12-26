/* The Ribbon: both rosters on one ribbon across the screen, a portrait section above it for each side, the sprites below.
   Drawn as tools/select_bake/pages/a-ribbon.bake.js does it, moved as a-ribbon.html does; its numbers are
   select_geom.h's (sel_ribbon_geom), its layers those of ribbon-<theme>.SEL. */
#include <math.h>
#include <stdio.h>
#define SEL_GEOM_RIBBON
#include "select_engine.h"

static const SEL_RIBBON_GEOM* g;
static int frames_in;       /* they have arrived, and then stay: on the way out they still cover the banners' lower edges */

static void parts(int theme, int aspect, SEL_PARTS* out) {
    g = &sel_ribbon_geom[theme][aspect];
    *out = (SEL_PARTS){ &g->name, &g->assist, &g->clock, g->plate_w, g->assist_w, { (unsigned)g->player[0], (unsigned)g->player[1] },
                        (unsigned)g->ink };
}

static float mix(float a, float b, float t) {
    return a + (b - a) * t;
}

static const Float* corner(int fighter, int i) {
    return &g->cells[fighter].quad[i * 2];
}

/* behind the frames: a confirmed member's painting on his third of the section, see-through until the team is whole */
static void banners(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    const SEL_SIDE* e = &sel.side[side];
    for (int i = 0; i < 3; i++) {
        const SEL_RIBBON_GEOM_BANNER* b = &g->banner[side][i];
        SEL_KEY k;
        if (!s->in || (s->cpu ? !s->of[i].shown : !s->of[i].done)) continue;
        sel_clip_rows(b->rows, b->rows_n);
        k = sel_enter(e->solid ? SEL_ON_FULL : SEL_ON_JOIN, SEL_MV_BANNER, side, i, e->solid ? e->full : e->join[i], b->x, b->y, b->w, b->h);
        sel_clip_foot(b->y + b->h);
        sel_alpha(g->banner_alpha[e->solid]);
        sel_light(k.bright);
        sel_banner(view, side, i, b->x, b->y, b->w, b->h, g->banner_face, g->banner_zoom);
        sel_pop();
        sel_clip_none();
    }
    if (e->solid && sel_moving(SEL_ON_FULL, SEL_MV_FLASH, 0, e->full)) {
        for (int i = 0; i < 3; i++) sel_clip_rows(g->banner[side][i].rows, g->banner[side][i].rows_n);
        sel_enter(SEL_ON_FULL, SEL_MV_FLASH, side, 0, e->full, 0, 0, 0, 0);
        sel_fill(SEL_WHITE);
        sel_pop();
        sel_clip_none();
    }
}

/* the fighter under the cursor, or the third one on his way out */
static void painting(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    const SEL_SIDE* e = &sel.side[side];
    const SEL_RIBBON_GEOM_ART* a = &g->art[side];
    if (!s->in || s->cpu) return;
    if (e->solid) {
        if (!sel_moving(SEL_ON_FULL, SEL_MV_ART_LEAVE, 0, e->full)) return;
        sel_enter(SEL_ON_FULL, SEL_MV_ART_LEAVE, side, 0, e->full, a->x, a->y, a->w, a->h);
    } else {
        if (!sel_chooses(s)) return;
        sel_enter(SEL_ON_CURSOR, SEL_MV_ART, side, 0, e->cursor, a->x, a->y, a->w, a->h);
    }
    sel_painting(view, side, e->solid ? e->last : s->member, a->x, a->y, a->w, a->h, a->align, g->art_shadow, g->art_shadow_n);
    sel_pop();
}

static void roster(const SELECT_VIEW* view) {
    sel_layer("cells", 0, 0, 1, 1, SEL_WHITE);
    for (int id = 0; id < SELECT_CHARS; id++) {
        const SEL_RIBBON_GEOM_CELLS* c = &g->cells[id];
        const float(*q)[2] = (const float(*)[2])c->quad;
        int taken = sel_taken(&view->side[0], id) || sel_taken(&view->side[1], id);
        if (c->face[2] <= 0) continue;
        if (!sel.have) sel_poly(q, 4, 0xff283468);
        if (!sel_has(view->side[c->side].open, id)) {
            sel_poly(q, 4, 0xb0000000);
            continue;
        }
        sel_clip_poly(q, 4);
        sel_face(id, c->side, c->face, taken ? g->taken_dark : 1);
        sel_clip_none();
    }
}

/* the lower outer corner of a taken cell, in the player's colour */
static void taken(const SELECT_VIEW* view, int side) {
    for (int i = 0; i < 3; i++) {
        const SELECT_MEMBER* m = &view->side[side].of[i];
        const Float *a, *b, *u;
        char number[2] = { (char)('1' + side), 0 };
        float f, p[3][2];
        if (!view->side[side].in || !m->done || m->fighter < 0 || m->fighter >= SELECT_CHARS || g->cells[m->fighter].face[2] <= 0) continue;
        a = corner(m->fighter, side ? 2 : 3), b = corner(m->fighter, side ? 3 : 2), u = corner(m->fighter, side ? 1 : 0);
        f = 25 / hypotf(b[0] - a[0], b[1] - a[1]);
        p[0][0] = a[0], p[0][1] = a[1];
        p[1][0] = mix(a[0], b[0], f), p[1][1] = mix(a[1], b[1], f);
        p[2][0] = mix(a[0], u[0], .62f), p[2][1] = mix(a[1], u[1], .62f);
        sel_poly((const float(*)[2])p, 3, sel.parts.player[side]);
        sel_line((const float(*)[2])p, 3, 1.5f, 0xff080815, 1);
        sel_text("name", number, mix(a[0], b[0], f * .3f) + (u[0] - a[0]) * .13f, a[1] - 3, g->taken_text.size, (unsigned)g->taken_text.fill, 0,
                 SEL_MIDDLE, 0);
    }
}

/* while its side browses a cursor beats between its colour and white, or Panel Break's yellow */
static unsigned beat(unsigned colour) {
    float ms = fmodf(sel.now * (1000 / 60.f), 1800);
    unsigned to = sel.theme == SEL_PANEL ? 0xffffed38 : 0xffffffff, out = 0xff;
    if (sel.theme != SEL_JAZZ) return fmodf(ms + 250, 1000) < 500 ? colour : to;
    ms = ms < 900 ? ms / 900 : 2 - ms / 900;
    ms = sel_ease(ms, .42f, 0, .58f, 1);
    for (int shift = 16; shift >= 0; shift -= 8) out = out << 8 | (unsigned)mix((float)(colour >> shift & 255), (float)(to >> shift & 255), ms);
    return out;
}

static void cursors(const SELECT_VIEW* view) {
    int live[2], same;
    for (int side = 0; side < 2; side++) {
        const SELECT_SIDE* s = &view->side[side];
        int id = s->of[s->member].fighter;
        live[side] = sel_chooses(s) && !sel.side[side].solid && id >= 0 && id < SELECT_CHARS && g->cells[id].face[2] > 0;
    }
    same = live[0] && live[1] && view->side[0].of[view->side[0].member].fighter == view->side[1].of[view->side[1].member].fighter;
    for (int side = 0; side < 2; side++) {
        const SELECT_SIDE* s = &view->side[side];
        const Float *a, *b, *d, *e;
        float half[4][2];
        if (!live[side]) continue;
        a = corner(s->of[s->member].fighter, 0), b = a + 2, d = a + 4, e = a + 6;
        /* two on one cell: each its half, round the outside from the middle of the upper edge to that of the lower */
        half[0][0] = mix(a[0], b[0], .5f), half[0][1] = mix(a[1], b[1], .5f);
        half[1][0] = side ? b[0] : a[0], half[1][1] = side ? b[1] : a[1];
        half[2][0] = side ? d[0] : e[0], half[2][1] = side ? d[1] : e[1];
        half[3][0] = mix(e[0], d[0], .5f), half[3][1] = mix(e[1], d[1], .5f);
        for (int i = 0; i < g->cursor_n; i++) {
            unsigned c = (unsigned)g->cursor[i].c;
            if (c == 0) c = s->step == SELECT_BROWSE ? beat(sel.parts.player[side]) : sel.parts.player[side];
            sel_line(same ? (const float(*)[2])half : (const float(*)[2])a, 4, g->cursor[i].w, c, !same);
        }
        if (g->cursor_star && !same) sel_layerf(side ? a[0] : b[0], b[1], "star");
        sel_layerf(side ? b[0] - (same ? 2 : 12) : a[0] + (same ? 2 : 12), (side ? b[1] : a[1]) - 5, "tag%d", side);
    }
}

/* the foot of the screen: the boxes the sprites stand in, behind them */
static void boxes(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    int solid = sel.side[side].solid;
    for (int i = 0; i < 3; i++) {
        int now = solid || (sel_chooses(s) && i == s->member);
        sel_layerf(g->box[side][i][0], g->box[side][i][1], "box%d%d_%d", side, i, now ? 2 : s->in && s->of[i].done ? 1 : 0);
        if (!sel.have) sel_box(g->box[side][i][0], g->box[side][i][1], 124, 116, now ? 0xff304a80 : 0xff182040);
    }
    if (s->in || !sel.roster) sel_layerf(g->tag_at[side][0], g->tag_at[side][1], "bigtag%d", side);
}

static void sprites(const SELECT_VIEW* view, int side) {
    for (int i = 0; i < 3; i++) {
        if (!view->side[side].of[i].shown) continue;
        sel_enter(SEL_ON_FULL, SEL_MV_SPRITE, side, i, sel.side[side].full, 0, 0, 0, 0);
        sel_sprite(side, i, g->foot[side][i][0], g->foot[side][i][1], g->spr_scale, 0, 0, 1, g->spr_shadow, 2);
        sel_pop();
    }
}

static void plates(const SELECT_VIEW* view, int side) {
    const char* name = sel_name(view, side);
    if (name != NULL) sel_plate(name, side, g->name_at[side][0], g->name_at[side][1], g->name_at[side][2]);
}

static void badges(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    const SEL_SIDE* e = &sel.side[side];
    for (int i = 0; i < 3; i++) {
        if (s->in && s->of[i].done) sel_layerf(g->box[side][i][0] + g->badge[0], g->box[side][i][1] + g->badge[1], "badge%d", s->of[i].assist);
    }
    for (int i = 0; i < 3 && e->solid; i++) {
        const SEL_RIBBON_GEOM_BANNER_NAME* n = &g->banner_name[side][i];
        char name[48];
        if (s->cpu && !s->of[i].shown) continue;
        sel_capitals(name, sizeof name, sel_fighter(s->of[i].fighter));
        sel_enter(SEL_ON_FULL, SEL_MV_BANNER_NAME, side, i, e->full, n->x, n->y, 0, 0);
        sel_layerf(n->x, n->y, "foot%d%d", side, i);
        sel_text("name", name, n->x, n->text_y, n->size, (unsigned)g->banner_name_fill, 0, SEL_MIDDLE, n->max);
        sel_pop();
    }
}

static void draw(const SELECT_VIEW* view) {
    float tall = sel.height;
    if (sel_moving(SEL_ON_IN, SEL_MV_BACK, 0, 0)) frames_in = 0;
    else if (!sel_moving(SEL_ON_IN, SEL_MV_FRAMES, 0, 0)) frames_in = 1;
    /* the two sections come and go with the backdrop */
    sel_enter(SEL_ON_IN, SEL_MV_BACK, 0, 0, 0, 0, 0, 1280, tall);
    sel_layerf(0, 0, "back");
    for (int side = 0; side < 2; side++) banners(view, side);
    sel_pop();
    sel_enter(SEL_ON_IN, frames_in ? SEL_MV_BACK : SEL_MV_FRAMES, 0, 0, 0, 0, 0, 1280, tall);
    sel_layerf(0, 0, "frames");
    sel_pop();
    sel_enter(SEL_ON_IN, SEL_MV_BACK, 0, 0, 0, 0, 0, 1280, tall);
    for (int side = 0; side < 2; side++) painting(view, side);
    sel_pop();
    if (!sel.roster) return;
    sel_enter(SEL_ON_IN, SEL_MV_ROSTER, 0, 0, 0, 0, 0, 1280, tall);
    roster(view);
    sel_pop();
    sel_enter(SEL_ON_IN, SEL_MV_PLATES, 0, 0, 0, 0, 0, 1280, tall);
    for (int side = 0; side < 2; side++) boxes(view, side);
    sel_pop();
    sel_enter(SEL_ON_IN, SEL_MV_ROSTER, 0, 0, 0, 0, 0, 1280, tall);
    for (int side = 0; side < 2; side++) taken(view, side);
    cursors(view);
    sel_pop();
    sel_enter(SEL_ON_IN, SEL_MV_PLATES, 0, 0, 0, 0, 0, 1280, tall);
    for (int side = 0; side < 2; side++) sprites(view, side);
    sel_depth(SEL_OVER);
    for (int side = 0; side < 2; side++) plates(view, side);
    for (int side = 0; side < 2; side++) badges(view, side);
    sel_pop();
    for (int side = 0; side < 2; side++) {
        const SELECT_SIDE* s = &view->side[side];
        const Sint16* at = g->assist_at[side];
        if (!s->in || s->step != SELECT_ASSIST || sel.side[side].solid) continue;
        sel_enter(SEL_ON_PICK, SEL_MV_ASSIST, side, 0, sel.side[side].pick, at[0], at[1], at[2], at[2] * 66 / 480.f);
        sel_assists(s->of[s->member].fighter, s->of[s->member].assist, at[0], at[1], at[2]);
        sel_pop();
    }
    sel_enter(SEL_ON_IN, SEL_MV_CLOCK, 0, 0, 0, g->clock_at[0], g->clock_at[1], g->clock_at[2], g->clock_at[2]);
    sel_clock(view, g->clock_at[0], g->clock_at[1], g->clock_at[2]);
    sel_pop();
}

const SEL_SCREEN select_ribbon = { SELECT_RIBBON, parts, draw };
