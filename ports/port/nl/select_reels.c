/* The Reels: Marvel's 28 on a reel along the top, Capcom's along the bottom, whose cards open under a cursor; between them
   each side's three strips, slanted like the seam, with the paintings, and the sprites over it all.
   Drawn as tools/select_bake/pages/d-reels.bake.js does it, moved as d-reels.html does; its numbers are select_geom.h's
   (sel_reels_geom), its layers those of reels-<theme>.SEL. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#define SEL_GEOM_REELS
#include "select_engine.h"

#define CARDS 28
#define FADE 300.f      /* ms: the page's own fading of a class that comes or goes */

static const SEL_REELS_GEOM* g;
static int row[2][CARDS];       /* who is on each card, -1 nobody */
static int fresh;               /* the scene comes in, or its numbers are others now: what glides stands at its place */
static int falls;               /* the words come with the lines; in the versus after the stage, with the clock */
static int lines_in, rails_in;  /* they have arrived, and then stay: on the way out they still cover the strips' edges */

static void parts(int theme, int aspect, SEL_PARTS* out) {
    const SEL_REELS_GEOM* old = g;
    g = &sel_reels_geom[theme][aspect];
    fresh = g != old;
    *out = (SEL_PARTS){ &g->name, &g->assist, &g->clock, g->plate_w, g->assist_w, { (unsigned)g->player[0], (unsigned)g->player[1] },
                        (unsigned)g->ink };
    if (!fresh) return;
    memset(row, -1, sizeof row);
    for (int id = 0; id < SELECT_CHARS; id++) {     /* those of no screen have the place 0, 0, which is another's */
        int* at = &row[g->cells[id].reel][g->cells[id].at];
        if (*at < 0) *at = id;
    }
}

static int has_card(int id) {
    return id >= 0 && id < SELECT_CHARS && row[g->cells[id].reel][g->cells[id].at] == id;
}

static float mix(float a, float b, float t) {
    return a + (b - a) * t;
}

static float faded(int at) {
    return sel_ease(sel_ms(at) / FADE, .25f, .1f, .25f, 1);
}

/* what only changes its place: from where it was to where it is told to be */
typedef struct {
    float from[3], to[3], now[3];
    int at, drawn;
} GLIDE;

static void glide(GLIDE* a, float x, float y, float z, float ms, const float ease[4]) {
    const float to[3] = { x, y, z };
    float t;
    if (fresh || sel.now - a->drawn > 1) {
        memcpy(a->from, to, sizeof to), memcpy(a->to, to, sizeof to);
    } else if (memcmp(a->to, to, sizeof to)) {
        memcpy(a->from, a->now, sizeof to), memcpy(a->to, to, sizeof to), a->at = sel.now;
    }
    t = sel_ease(sel_ms(a->at) / ms, ease[0], ease[1], ease[2], ease[3]);
    for (int i = 0; i < 3; i++) a->now[i] = mix(a->from[i], a->to[i], t);
    a->drawn = sel.now;
}

static int browses(const SELECT_VIEW* view, int side) {
    return sel_chooses(&view->side[side]) && !sel.side[side].solid;
}

/* ---- the strips */
static void strips(const SELECT_VIEW* view) {
    sel_layerf(0, 0, "strips");
    for (int side = 0; side < 2; side++) {
        const SEL_SIDE* e = &sel.side[side];
        for (int i = 0; i < 3; i++) {
            const Float (*r)[3] = g->strip[side][i].rows;
            int now = browses(view, side) && i == view->side[side].member;
            if (!sel.have) {
                float p[4][2] = { { r[0][1] + 2, r[0][0] }, { r[0][2] - 2, r[0][0] }, { r[1][2] - 2, r[1][0] }, { r[1][1] + 2, r[1][0] } };
                sel_poly((const float(*)[2])p, 4, now ? (side ? 0xff5a2850 : 0xff204a80) : side ? 0xff281430 : 0xff141c40);
            }
            if (!now) continue;
            sel_clip_rows(r, 2);
            sel_layerf(0, 0, "strips_now");
            sel_clip_none();
        }
        if (!e->solid) continue;
        for (int i = 0; i < 3; i++) sel_clip_rows(g->strip[side][i].rows, 2);
        sel_push();
        sel_alpha(faded(e->full));
        sel_layerf(0, 0, "strips_done");
        sel_pop();
        sel_clip_none();
    }
}

/* on the strips: a member's number, or his painting once he is confirmed, see-through until the team is whole */
static void banners(const SELECT_VIEW* view, int side) {
    static const float quiet[SEL_THEMES] = { .85f, 1, .92f };
    const SELECT_SIDE* s = &view->side[side];
    const SEL_SIDE* e = &sel.side[side];
    for (int i = 0; i < 3; i++) {
        const SEL_REELS_GEOM_STRIP* b = &g->strip[side][i];
        float h = g->floor - g->top;
        if (!s->in || (s->cpu ? !s->of[i].shown : !s->of[i].done)) {
            if (!e->solid) sel_layerf(b->number - 100, g->top, "num%d_%d", i, browses(view, side) && i == s->member);
            continue;
        }
        sel_clip_rows(b->rows, 2);
        sel_enter(e->solid ? SEL_ON_FULL : SEL_ON_JOIN, SEL_MV_BANNER, side, i, e->solid ? e->full : e->join[i], b->x, g->top, b->w, h);
        sel_clip_foot(g->floor);
        sel_alpha(g->banner_alpha[e->solid]);
        if (!e->solid) sel_light(quiet[sel.theme]);
        if (has_card(s->of[i].fighter)) sel_banner(view, side, i, b->x, g->top, b->w, h, b->face, g->banner_zoom[s->of[i].fighter].z[side][i]);
        sel_pop();
        sel_clip_none();
    }
    if (!e->solid) return;
    sel_push();
    sel_alpha(faded(e->full));
    sel_layerf(0, 0, "foot%d", side);
    sel_pop();
}

/* ---- the paintings: that of the fighter under the cursor, and the one before him on his way out */
static struct {
    int on, fighter, member;    /* the one there now, */
    int gone, gone_member, when, at;    /* and the one that leaves: on which event, and since when */
} art[2];

/* without its outline, which would shine through as he fades */
static void leaving(const SELECT_VIEW* view, int side) {
    const SELECT_MEMBER* m = &view->side[side].of[art[side].gone_member];
    int id = art[side].gone, own = m->fighter != id || !m->picked;
    const ART_FIGURE* f = select_art_figure(id);
    const Sint16* a;
    ART_PIECE p;
    if (art[side].when < 0 || !sel_moving(art[side].when, SEL_MV_ART_LEAVE, 0, art[side].at)) return;
    if (f == NULL || select_art_painting(id, own ? ART_ORIGINAL : m->colour, own ? NULL : m->normal, &p) == ART_NONE) return;
    a = g->art[id].at[side][art[side].gone_member];
    sel_enter(art[side].when, SEL_MV_ART_LEAVE, side, 0, art[side].at, a[0], a[1], a[2], a[3]);
    sel_picture(&p, a[0], a[1], a[2], a[3], f->right != (side == 0), SEL_WHITE, 0);
    sel_pop();
}

static void painting(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    int id = s->of[s->member].fighter, on = browses(view, side) && has_card(id);
    if (fresh) art[side].when = -1, art[side].on = 0;
    if (art[side].on && (!on || id != art[side].fighter || s->member != art[side].member)) {
        art[side].gone = art[side].fighter, art[side].gone_member = art[side].member, art[side].at = sel.now;
        art[side].when = sel.side[side].solid ? SEL_ON_FULL : s->member > art[side].member ? SEL_ON_JOIN : SEL_ON_CURSOR;
    }
    art[side].on = on, art[side].fighter = id, art[side].member = s->member;
    leaving(view, side);
    if (on) {
        const Sint16* a = g->art[id].at[side][s->member];
        SEL_KEY k = sel_enter(SEL_ON_CURSOR, SEL_MV_ART, side, 0, sel.side[side].cursor, a[0], a[1], a[2], a[3]);
        if (k.reveal < 1) {
            float x0 = a[0] - 20, x1 = a[0] + a[2] + 20, y0 = a[1] - 20, y1 = a[1] + a[3] * k.reveal;
            float p[4][2] = { { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 } };
            sel_clip_poly((const float(*)[2])p, 4);
        }
        sel_painting(view, side, s->member, a[0], a[1], a[2], a[3], .5f, g->art_shadow, g->art_shadow_n);
        sel_clip_none();
        sel_pop();
    }
}

static void plates(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    const SEL_SIDE* e = &sel.side[side];
    const char* name = sel_name(view, side);
    const Sint16* at;
    for (int i = 0; i < 3 && e->solid; i++) {
        if (s->cpu && !s->of[i].shown) continue;
        at = g->banner_name[side][i];
        sel_enter(SEL_ON_FULL, SEL_MV_BANNER_NAME, side, i, e->full, at[0], at[1], at[2], 0);
        sel_plate(sel_fighter(s->of[i].fighter), side, at[0], at[1], at[2]);
        sel_pop();
    }
    if (e->solid || name == NULL) return;
    at = s->step == SELECT_ASSIST ? g->name_up[side] : g->name_at[side];
    sel_plate(name, side, at[0], at[1], at[2]);
    if (s->step != SELECT_ASSIST) return;
    at = g->assist_at[side];
    sel_enter(SEL_ON_PICK, SEL_MV_ASSIST, side, 0, e->pick, at[0], at[1], at[2], at[2] * 66 / 480.f);
    sel_assists(s->of[s->member].fighter, s->of[s->member].assist, at[0], at[1], at[2]);
    sel_pop();
}

/* ---- the reels */
/* a convex outline of up to 16 corners: a clip takes 8, so a round one is cut in slices round a middle piece */
static void clip_outline(const float (*p)[2], int n) {
    float slice[8][2], hub[4][2];
    int hubs = 0;
    if (n <= 8) {
        sel_clip_poly(p, n);
        return;
    }
    for (int i = 0; i < n; i += 7, hubs++) {
        int m = n - i + 1 < 8 ? n - i + 1 : 8;
        for (int j = 0; j < m; j++) memcpy(slice[j], p[(i + j) % n], sizeof slice[j]);
        memcpy(hub[hubs], p[i], sizeof hub[hubs]);
        sel_clip_poly((const float(*)[2])slice, m);
    }
    sel_clip_poly((const float(*)[2])hub, hubs);
}

/* his face, as large as fills a box, in the outline. grey: from the grey sheet; half: only the box's left or right half */
static void face(int id, int cell, const float box[4], float hold, const float (*outline)[2], int n, unsigned colour, int grey, int half) {
    const ART_FIGURE* f = select_art_figure(id);
    float k = fmaxf(box[2] / 160, box[3] / 141), mid = box[0] + box[2] / 2, p[16][2];
    ART_PIECE pic;
    if (f == NULL || !select_art_face(id, grey, &pic)) return;
    for (int i = 0; i < n; i++) {
        p[i][0] = half == 0 ? outline[i][0] : half < 0 ? fminf(outline[i][0], mid) : fmaxf(outline[i][0], mid), p[i][1] = outline[i][1];
    }
    clip_outline((const float(*)[2])p, n);
    sel_picture(&pic, mid - 80 * k, box[1] + (box[3] - 141 * k) * hold, 160 * k, 141 * k, f->right != (cell < CARDS / 2), colour, 0);
    sel_clip_none();
}

static void inside(float x, float y, float w, float h, const Float inset[4], float out[4]) {
    out[0] = x + inset[0], out[1] = y + inset[1], out[2] = w - inset[0] - inset[2], out[3] = h - inset[1] - inset[3];
}

/* a card at rest, or closing: x, and its size now. who: a bit for each side that has taken him */
static void card(const SELECT_VIEW* view, int reel, int cell, float x, float w, float h, int who) {
    int id = row[reel][cell], got = who == 3 ? 2 : who - 1, n = g->card_clip_n[cell & 1];
    int open = sel_has(view->side[0].open, id) || sel_has(view->side[1].open, id), shut = open && who == 0;
    /* the upper reel's cards keep their upper edge, the lower one's their lower */
    float edge = reel ? g->card.h : 0, y = g->reel_y[reel] + g->card.y[reel] + (reel ? g->card.h - h : 0), z = w * CARDS / 1280;
    float box[4], p[8][2];
    inside(x, y, w, h, g->card.inset, box);
    for (int i = 0; i < n; i++) {
        const SEL_REELS_GEOM_CARD_CLIP* c = &g->card_clip[cell & 1][i];
        p[i][0] = box[0] + c->fx * box[2] + c->ox, p[i][1] = box[1] + c->fy * box[3] + c->oy;
    }
    for (int side = 0; side < 2; side++) {      /* in Panel Break a taken one is in its side's colour, or a half in each */
        float l = side ? x + w / 2 : x - 20, half[4][2] = { { l, y - 20 }, { l + w / 2 + 20, y - 20 }, { l + w / 2 + 20, y + h + 20 }, { l, y + h + 20 } };
        int halves = g->taken_multiply && who == 3;
        char name[24];
        if (side && !halves) break;
        if (halves) sel_clip_poly((const float(*)[2])half, 4);
        snprintf(name, sizeof name, "card%d", cell % 4);
        sel_push();
        sel_move(x, y + (reel ? h : 0));
        sel_scale(z, h / g->card.h);
        sel_layer(name, 0, -g->card.y[0] - edge, 1, 1, g->taken_multiply && who ? sel.parts.player[halves ? side : who == 2] : SEL_WHITE);
        sel_pop();
        sel_clip_none();
    }
    if (!sel.have) sel_poly((const float(*)[2])p, n, 0xff283468);
    if (!open) {
        sel_poly((const float(*)[2])p, n, 0xb0000000);
        return;
    }
    if (shut) {
        face(id, cell, box, g->card.hold, (const float(*)[2])p, n, SEL_WHITE, 0, 0);
        return;
    }
    if (g->taken_multiply) {
        for (int side = 0; side < 2; side++) {
            if (!(who >> side & 1)) continue;
            sel_push();
            sel_light(1.35f);
            face(id, cell, box, g->card.hold, (const float(*)[2])p, n, sel.parts.player[side], 1, who < 3 ? 0 : side ? 1 : -1);
            sel_pop();
        }
    } else if (sel.theme == SEL_JAZZ) {
        sel_box(x + .75f, y, w - 1.5f, h, 0x9e6d6450);
        face(id, cell, box, g->card.hold, (const float(*)[2])p, n, 0xffac9978, 1, 0);       /* half of him in sepia */
        face(id, cell, box, g->card.hold, (const float(*)[2])p, n, 0x80808080, 0, 0);
    } else {
        face(id, cell, box, g->card.hold, (const float(*)[2])p, n, 0xff9e9e9e, 1, 0);       /* a quarter of his colours */
        face(id, cell, box, g->card.hold, (const float(*)[2])p, n, 0x409e9e9e, 0, 0);
    }
    if (!sel.have) sel_box(x + 2, y, w - 4, 5, sel.parts.player[got == 1]);
    if (!g->taken_multiply) {
        char name[32];
        snprintf(name, sizeof name, "got%d_%d", got, reel);
        sel_layer(name, x, g->reel_y[reel], z, 1, SEL_WHITE);
    }
}

/* the one under a cursor, or both: open, and still growing at first */
static void opened(int reel, int cell, float x, float w, float h, int who) {
    int id = row[reel][cell], n = g->open_clip_n;
    float top = g->open.y[reel] + (reel ? g->open.h - h : 0), y = g->reel_y[reel] + top, zx = w / g->open_w, zy = h / g->open.h;
    float wide = g->open.w * zx, edge = g->open.y[reel] + (reel ? g->open.h : 0), box[4], p[16][2];
    char name[32];
    snprintf(name, sizeof name, "open%d_%d", who == 3 ? 2 : who - 1, reel);
    sel_push();
    sel_move(x, g->reel_y[reel] + edge);
    sel_scale(zx, zy);
    sel_layerf(0, -edge, "%s", name);
    sel_pop();
    sel_push();
    sel_move(x + g->open.x * zx + wide / 2, y + h / 2);
    sel_turn(g->open.turn[reel]);
    if (!sel.have) {
        sel_box(-wide / 2 - 3, -h / 2 - 3, wide + 6, h + 6, sel.parts.player[who == 2]);
        if (who == 3) sel_box(0, -h / 2 - 3, wide / 2 + 3, h + 6, sel.parts.player[1]);
        sel_box(-wide / 2 + 1, -h / 2 + 1, wide - 2, h - 2, 0xff304a80);
    }
    inside(-wide / 2, -h / 2, wide, h, g->open.inset, box);
    for (int i = 0; i < n; i++) {
        const SEL_REELS_GEOM_OPEN_CLIP* c = &g->open_clip[i];
        p[i][0] = box[0] + c->fx * box[2] + c->ox, p[i][1] = box[1] + c->fy * box[3] + c->oy;
    }
    face(id, cell, box, g->open.hold, (const float(*)[2])p, n, SEL_WHITE, 0, 0);
    sel_pop();
    for (int side = 0; side < 2; side++) {      /* at its lower edge: 1P on the left, 2P on the right */
        if (who >> side & 1) sel_layerf(x + (side ? w - g->open_w : 0), g->reel_y[reel] + (reel ? 0 : h - g->open.h), "rtag%d_%d", side, reel);
    }
}

static void rail(int reel) {
    if (!sel.have) sel_box(0, g->reel_y[reel], 1280, g->top, 0xff080815);
    sel_layerf(0, g->reel_y[reel], "rail%d", reel);
}

static void reels(const SELECT_VIEW* view, int reel) {
    static const float out[4] = { 0, 0, .58f, 1 };
    static GLIDE cards[2][CARDS];
    int over[CARDS] = { 0 }, opens = 0;
    float x = 0, w;
    SEL_KEY k;
    for (int side = 0; side < 2; side++) {
        int id = view->side[side].of[view->side[side].member].fighter;
        if (!browses(view, side) || !has_card(id) || g->cells[id].reel != reel) continue;
        opens += over[g->cells[id].at] == 0;
        over[g->cells[id].at] |= 1 << side;
    }
    w = (1280.f - opens * g->open_w) / (CARDS - opens);
    if (rails_in) rail(reel);
    /* the lower one comes from below, and they go without their rails */
    k = sel_enter(SEL_ON_IN, SEL_MV_ROSTER, 0, 0, 0, 0, 0, 1280, 0);
    if (reel) sel_move(0, -2 * k.y);
    if (!rails_in) rail(reel);
    for (int i = 0; i < CARDS; i++) {
        int id = row[reel][i];
        GLIDE* c = &cards[reel][i];
        glide(c, x, over[i] ? g->open_w : w, over[i] ? g->open.h : g->card.h, 130, out);
        x += over[i] ? g->open_w : w;
        if (id >= 0 && !over[i]) {
            card(view, reel, i, c->now[0], c->now[1], c->now[2], sel_taken(&view->side[0], id) | sel_taken(&view->side[1], id) << 1);
        }
    }
    for (int i = 0; i < CARDS && g->blacks; i++) {      /* a piano's, between the white keys */
        if (!over[i] && i % 7 != 0 && i % 7 != 3) sel_layerf(cards[reel][i].now[0], g->reel_y[reel] + g->card.y[reel], "black");
    }
    for (int i = 0; i < CARDS; i++) {
        if (over[i] && row[reel][i] >= 0) opened(reel, i, cards[reel][i].now[0], cards[reel][i].now[1], cards[reel][i].now[2], over[i]);
    }
    sel_pop();
}

/* the game's PRESS START BUTTON is written over the upper reel's cards: a dark plate under it. Its letters are 12 wide and 16
   high on the 640 x 480 screen, from x 16 or 400, and a line is 4 */
static void call(const SELECT_VIEW* view, int side) {
    float x = sel_across(side ? 400 : 16) - 14, w = sel_across(side ? 616 : 232) + 14 - x;
    float y = g->reel_y[0], h = fmaxf(g->top, sel_down(view->side[side].call * 4.f + 20)) - y;
    if (!view->side[side].call) return;
    sel_box(x, y, w, h, 0xf0060a18);
    sel_box(x, y, 3, h, sel.parts.player[side]);
    sel_box(x + w - 3, y, 3, h, sel.parts.player[side]);
}

/* ---- the sprites: large beside the painting, small and dark at the edge once confirmed, large again when all are */
static void sprites(const SELECT_VIEW* view, int side) {
    static const float ease[4] = { .3f, .9f, .4f, 1 };
    static GLIDE feet[2][3];
    const SELECT_SIDE* s = &view->side[side];
    const SEL_SIDE* e = &sel.side[side];
    for (int i = 0; i < 3; i++) {
        const SELECT_MEMBER* m = &s->of[i];
        int back = m->done && !e->solid;
        float x, y = g->foot_y[e->solid];
        SEL_KEY k;
        if (!m->shown || !has_card(m->fighter)) continue;
        x = e->solid ? g->foot[side][i] : back ? g->foot_back[i < 2 ? i : 1] : g->art[m->fighter].foot[i];
        if (side && !e->solid) x = 1280 - x;
        glide(&feet[side][i], x, y, 0, 320, ease);
        x = feet[side][i].now[0], y = feet[side][i].now[1];
        sel_layerf(x - 55, y + g->shade_y[back], "shade%d", back);
        k = sel_enter(e->solid ? SEL_ON_FULL : SEL_ON_JOIN, SEL_MV_SPRITE, side, e->solid ? i : 0, e->solid ? e->full : e->join[i], x, y, 0, 0);
        if (e->solid) sel_move(0, k.y * (sel.height / 720 - 1));       /* from above the higher screen too */
        sel_sprite(side, i, x, y, g->spr_scale[!back], back, back ? i : 0, back ? mix(1, g->back_dark, faded(e->join[i])) : 1, NULL, 0);
        sel_pop();
    }
}

static void draw(const SELECT_VIEW* view) {
    float tall = sel.height;
    int both = sel.side[0].solid && sel.side[1].solid;
    if (sel_moving(SEL_ON_IN, SEL_MV_BACK, 0, 0)) fresh = 1, falls = sel.roster, lines_in = rails_in = 0;
    else if (!sel_moving(SEL_ON_IN, SEL_MV_FRAMES, 0, 0)) lines_in = 1;
    if (sel.roster && !fresh && !sel_moving(SEL_ON_IN, SEL_MV_ROSTER, 0, 0)) rails_in = 1;
    sel_enter(SEL_ON_IN, SEL_MV_BACK, 0, 0, 0, 0, 0, 1280, tall);
    strips(view);
    for (int side = 0; side < 2; side++) banners(view, side);
    sel_pop();
    if (lines_in) sel_push();
    else sel_enter(SEL_ON_IN, SEL_MV_FRAMES, 0, 0, 0, 0, 0, 1280, tall);
    sel_layerf(0, 0, "lines");
    sel_pop();
    if (!sel.roster) {      /* the versus' stage, between empty rails */
        sel_enter(SEL_ON_IN, SEL_MV_BACK, 0, 0, 0, 0, 0, 1280, tall);
        for (int reel = 0; reel < 2; reel++) rail(reel);
        sel_pop();
        rails_in = 1;
        return;
    }
    sel_enter(SEL_ON_IN, falls ? SEL_MV_FRAMES : SEL_MV_CLOCK, 0, 0, 0, 0, 0, 1280, tall);
    if (both) sel_alpha(1 - faded(sel.side[0].full > sel.side[1].full ? sel.side[0].full : sel.side[1].full));
    sel_layerf(0, 0, "words");
    sel_pop();
    sel_enter(SEL_ON_IN, SEL_MV_CLOCK, 0, 0, 0, g->clock_at[0], g->clock_at[1], g->clock_at[2], g->clock_at[2]);
    sel_clock(view, g->clock_at[0], g->clock_at[1], g->clock_at[2]);
    sel_pop();
    sel_enter(SEL_ON_IN, SEL_MV_BACK, 0, 0, 0, 0, 0, 1280, tall);
    for (int side = 0; side < 2; side++) painting(view, side);
    sel_pop();
    for (int side = 0; side < 2; side++) {
        sel_enter(SEL_ON_IN, SEL_MV_PLATES, side, 0, 0, 0, 0, 1280, tall);
        plates(view, side);
        sel_pop();
    }
    for (int reel = 0; reel < 2; reel++) reels(view, reel);
    sel_enter(SEL_ON_IN, SEL_MV_ROSTER, 0, 0, 0, 0, 0, 1280, 0);
    for (int side = 0; side < 2; side++) call(view, side);
    sel_pop();
    for (int side = 0; side < 2; side++) {
        sel_enter(SEL_ON_IN, SEL_MV_PLATES, side, 0, 0, 0, 0, 1280, tall);
        sprites(view, side);
        sel_pop();
    }
}

const SEL_SCREEN select_reels = { SELECT_REELS, parts, draw };
