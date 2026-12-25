/* The Globe: both rosters on a ball between the two sides, each side's three flags behind its painting, a sloping band for
   the sprites at the foot. Drawn as tools/select_bake/pages/b-globe.bake.js does it, moved as b-globe.html does; its numbers
   are select_geom.h's (sel_globe_geom), its layers those of globe-<theme>.SEL. */
#include <math.h>
#include <stdio.h>
#define SEL_GEOM_GLOBE
#include "select_engine.h"

#define RAD .01745329f
#define FLAG_W 412                  /* a side's flags together, from the screen's edge */

static const SEL_GLOBE_GEOM* g;

/* the ball's lean and the cursors' places on it, which ease towards where they go */
static struct {
    int at;                         /* the frame they were moved in last */
    float yaw, pitch;
    struct { int on; float lon, lat; } cursor[2];
} ball;

static void parts(int theme, int aspect, SEL_PARTS* out) {
    g = &sel_globe_geom[theme][aspect];
    *out = (SEL_PARTS){ &g->name, &g->assist, &g->clock, g->plate_w, g->assist_w, { (unsigned)g->player[0], (unsigned)g->player[1] },
                        (unsigned)g->ink };
}

static float mix(float a, float b, float t) {
    return a + (b - a) * t;
}

static unsigned faded(unsigned colour, float alpha) {
    return (unsigned)((colour >> 24) * alpha + .5f) << 24 | (colour & 0xffffff);
}

static int on_ball(int fighter) {
    return fighter >= 0 && fighter < SELECT_CHARS && g->cells[fighter].zoom[0] > 0;
}

static int live(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    return sel_chooses(s) && !sel.side[side].solid && on_ball(s->of[s->member].fighter);
}

static int there(const SELECT_SIDE* s, int member) {
    return s->in && (s->cpu ? s->of[member].shown : s->of[member].done);
}

/* the 2 by 2 matrix a c, b d, as a turn, a scale and a turn */
static void slant(float a, float b, float c, float d) {
    float q = hypotf((a + d) / 2, (b - c) / 2), r = hypotf((a - d) / 2, (b + c) / 2);
    float plus = atan2f(b - c, a + d), minus = atan2f(b + c, a - d);
    sel_turn((plus + minus) / 2 / RAD);
    sel_scale(q + r, q - r);
    sel_turn((plus - minus) / 2 / RAD);
}

/* ---- the ball */
/* the lens is half way between a plain view and an evenly spaced one: the cells near the edge stay readable. Answers how far
   a place is to the front, below 0 on the back */
static float project(float lon, float lat, float out[2]) {
    float l = lon * RAD + ball.yaw, f = lat * RAD, c = cosf(ball.pitch), s = sinf(ball.pitch);
    float x = cosf(f) * sinf(l), up = sinf(f), z = cosf(f) * cosf(l), y = up * c - z * s, front = up * s + z * c;
    float d = fmaxf(hypotf(x, y), 1e-6f), a = acosf(fmaxf(-1, fminf(1, front))), r = (.5f * sinf(a) + a / 3.14159265f) * g->ball.r;
    out[0] = g->ball.x + x / d * r, out[1] = g->ball.y - y / d * r;
    return front;
}

static void quad(float lon, float lat, float q[4][2]) {
    static const float at[4][2] = { { -.5f, .5f }, { .5f, .5f }, { .5f, -.5f }, { -.5f, -.5f } };
    for (int i = 0; i < 4; i++) project(lon + at[i][0] * g->ball.col, lat + at[i][1] * g->ball.row, q[i]);
}

static void grow(float q[4][2], float k) {
    for (int i = 0; i < 2; i++) {
        float m = (q[0][i] + q[1][i] + q[2][i] + q[3][i]) / 4;
        for (int j = 0; j < 4; j++) q[j][i] = m + (q[j][i] - m) * k;
    }
}

/* the cell under a cursor comes off the ball: larger, and turned half way to the player */
static void lift(float q[4][2]) {
    static const float square[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    float size = sqrtf(fabsf((q[2][0] - q[0][0]) * (q[3][1] - q[1][1]) - (q[3][0] - q[1][0]) * (q[2][1] - q[0][1])) / 2);
    grow(q, fminf(g->ball.lift[1], fmaxf(g->ball.lift[0], g->ball.lift[2] / size)));
    for (int i = 0; i < 2; i++) {
        float m = (q[0][i] + q[1][i] + q[2][i] + q[3][i]) / 4;
        for (int j = 0; j < 4; j++) q[j][i] = mix(q[j][i], m + square[j][i] * g->ball.face, .6f);
    }
}

static void move_ball(const SELECT_VIEW* view) {
    float yaw = 0, pitch = 0, ms = (sel.now - ball.at) * (1000 / 60.f), slow = 1, quick = 1;
    int n = 0, still = sel.now - ball.at > 8 || sel.now < ball.at;      /* the screen opens */
    if (!still) slow = 1 - expf(-ms / g->ball.ease), quick = 1 - expf(-ms / g->ball.cursor_ease);
    ball.at = sel.now;
    for (int side = 0; side < 2; side++) {
        const SELECT_SIDE* s = &view->side[side];
        const SEL_GLOBE_GEOM_CELLS* c;
        float k = ball.cursor[side].on ? quick : 1;
        ball.cursor[side].on = live(view, side);
        if (!ball.cursor[side].on) continue;
        c = &g->cells[s->of[s->member].fighter];
        yaw += c->lon, pitch += c->lat, n++;
        ball.cursor[side].lon = mix(ball.cursor[side].lon, c->lon, k), ball.cursor[side].lat = mix(ball.cursor[side].lat, c->lat, k);
    }
    if (n) yaw /= n, pitch /= n;
    ball.yaw = mix(ball.yaw, -yaw * g->ball.yaw * RAD, slow);
    ball.pitch = mix(ball.pitch, pitch * g->ball.pitch[pitch > 0 ? 0 : 1] * RAD, slow);
}

/* A wire's texture: in column m a line of m full texels between two clear ones, so that its edges come out soft. The
   engine's own lines are hard, and the ball is all thin slanted ones */
#define THREAD 16
static const RD_TEXTURE* thread(void) {
    static uint16_t texels[THREAD * THREAD];
    static RD_TEXTURE t;
    if (t.width == 0) {
        for (int i = 0; i < THREAD * THREAD; i++) {
            int m = i % THREAD, from = (THREAD - m) / 2, y = i / THREAD;
            texels[i] = y >= from && y < from + m ? 0xffff : 0x0fff;
        }
        t = (RD_TEXTURE){ .width = THREAD, .height = THREAD, .format = RD_ARGB4444, .texels = texels, .serial = 0x5e0f0001 };
    }
    return &t;
}

/* a meridian (lon is its place) or a parallel, where it is on the front */
static void wire(int parallel, float place, float width, unsigned colour) {
    float from[2] = { 0 }, to[2], was = -1;
    int rows = (int)fminf(fmaxf(width / .8f + .5f, 1), THREAD - 2), top = (THREAD - rows) / 2, steps = parallel ? 30 : 24;
    float texel = width / rows, high = (rows + 2) * texel, u = (rows + .5f) / THREAD, first = parallel ? -110 : -90, step = -2 * first / steps;
    ART_PIECE p = { thread(), u, (top - 1) / (float)THREAD, u, (top + rows + 1) / (float)THREAD };
    for (int k = 0; k <= steps; k++) {
        float at = first + k * step, front = parallel ? project(at, place, to) : project(place, at, to), now = front;
        if ((front > 0) != (was > 0) && k) {      /* it goes over the edge between the two: from there, or to there */
            float* end = front > 0 ? from : to;
            at -= step * front / (front - was);
            if (parallel) project(at, place, end);
            else project(place, at, end);
            front = was = 1;
        }
        if (front > 0 && was > 0) {
            float x = to[0] - from[0], y = to[1] - from[1], more = width * .05f;
            sel_push();
            sel_move(from[0], from[1]);
            sel_turn(atan2f(y, x) / RAD);
            sel_picture(&p, -more, -high / 2, hypotf(x, y) + 2 * more, high, 0, colour, 0);
            sel_pop();
        }
        was = now, from[0] = to[0], from[1] = to[1];
    }
}

static float meridian(int i) {
    return i * g->ball.col + (i > 0 ? g->ball.seam : i < 0 ? -g->ball.seam : 0);
}

static void wires(void) {
    for (int k = 0; k < g->wire_n; k++) {
        const SEL_GLOBE_GEOM_WIRE* w = &g->wire[k];
        for (int i = -6; i <= 6; i++) {
            if (i) wire(0, meridian(i), w->w + (i > 0 ? i : 0) * g->wire_grow, (unsigned)w->c);
        }
        wire(0, 0, w->mid, (unsigned)w->c);
        for (int j = -5; j <= 5; j++) {
            if (fabsf((j + .5f) * g->ball.row) <= 88) wire(1, (j + .5f) * g->ball.row, w->w + (j < 0 ? -j : 0) * g->wire_grow, (unsigned)w->c);
        }
    }
    for (int i = -5; i <= 5 && g->knot > 0; i++) {
        for (int j = -5; j <= 4; j++) {
            float p[2];
            if (project(meridian(i), (j + .5f) * g->ball.row, p) > .12f)
                sel_box(p[0] - g->knot / 2, p[1] - g->knot / 2, g->knot, g->knot, (unsigned)g->knot_c);
        }
    }
}

/* everything in it is drawn in a square of 80 by 80 that is bent on to the ball */
static void cell(const SELECT_VIEW* view, int id, int lifted) {
    const SEL_GLOBE_GEOM_CELLS* c = &g->cells[id];
    float q[4][2];
    int by[2] = { sel_taken(&view->side[0], id), sel_taken(&view->side[1], id) }, open = sel_has(view->side[c->side].open, id);
    quad(c->lon, c->lat, q);
    if (lifted) lift(q);
    else grow(q, g->ball.gap);
    for (int i = 0; i < 4; i++) q[i][0] += c->jitter[i * 2], q[i][1] += c->jitter[i * 2 + 1];
    sel_bend((const float(*)[2])q, 80);
    sel_layerf(0, 0, "cell%d", c->side);
    sel_clip_poly(g->face_clip, g->face_clip_n);
    if (!sel.have) sel_fill(c->side ? 0xff5a2438 : 0xff24406c);
    if (open) sel_face(id, c->side, (const Float[4]){ g->face[0], g->face[1], g->face[2], g->face[3] }, by[0] || by[1] ? g->taken_dark : 1);
    sel_clip_none();
    sel_layerf(0, 0, "cellover%d", c->side);
    if (!open) {
        sel_clip_poly(g->face_clip, g->face_clip_n);
        sel_fill(0xb0000000);
        sel_clip_none();
    }
    for (int side = 0; side < 2; side++) {
        if (by[side]) sel_layerf(0, 0, "taken%d", side);
    }
    sel_bend(NULL, 0);
}

static void cursors(const SELECT_VIEW* view) {
    static const float half[2][3][2] = { { { -24, -24 }, { 104, -24 }, { -24, 104 } }, { { 104, -24 }, { 104, 104 }, { -24, 104 } } };
    int on[2] = { live(view, 0), live(view, 1) };
    int same = on[0] && on[1] && view->side[0].of[view->side[0].member].fighter == view->side[1].of[view->side[1].member].fighter;
    for (int side = 0; side < 2; side++) {
        float q[4][2];
        if (!on[side]) continue;
        quad(ball.cursor[side].lon, ball.cursor[side].lat, q);
        lift(q);
        sel_push();
        /* it blinks while the assist is chosen */
        if (view->side[side].step == SELECT_ASSIST && sel_ms(sel.side[side].pick) >= 250 && fmodf(sel_ms(sel.side[side].pick) - 250, 1000) < 500)
            sel_alpha(.55f);
        sel_bend((const float(*)[2])q, 80);
        if (same) sel_clip_poly(half[side], 3);
        sel_layerf(0, 0, "cursor%d", side);
        sel_bend(NULL, 0);
        if (!sel.have) sel_line((const float(*)[2])q, 4, 5, sel.parts.player[side], 1);
        sel_clip_none();
        sel_pop();
    }
}

/* the letters go round for ever, and linger where the words face the player */
static void ring(int front) {
    const SEL_GLOBE_GEOM_RING* r = &g->ring;
    float spin = -fmodf(sel.now / 60.f * r->speed, 6.2831853f);
    spin -= r->linger * sinf(2 * spin);
    for (size_t i = 0; i < sizeof g->ring_text / sizeof *g->ring_text; i++) {
        float c = cosf(g->ring_text[i].a + spin), s = sinf(g->ring_text[i].a + spin), sign = c > 0 ? 1 : -1, z = c > 0 ? 1 : .9f;
        char text[2] = { (char)g->ring_text[i].ch, 0 };
        if (text[0] == 0 || (c > 0) != front) continue;
        sel_push();
        sel_move(g->ball.x + r->rx * s, r->y + r->ry * c);
        slant(c * .999f + sign * .001f, -s * r->ry / r->rx * sign, 0, 1);
        sel_scale(z, z);
        sel_text("ring", text, 0, r->drop, r->size, (unsigned)(front ? r->front : r->back), front ? (unsigned)r->edge : 0, SEL_MIDDLE, 0);
        sel_pop();
    }
}

static void plain_ball(void) {
    float x = g->ball.x, y = g->ball.y, r = g->ball.r + 6;
    for (int i = 0; i < 32; i++) {
        float a = i * 11.25f * RAD, b = (i + 1) * 11.25f * RAD;
        float p[3][2] = { { x, y }, { x + r * cosf(a), y + r * sinf(a) }, { x + r * cosf(b), y + r * sinf(b) } };
        sel_poly((const float(*)[2])p, 3, 0xff101a3a);
    }
}

static void globe(const SELECT_VIEW* view) {
    int under[2];
    for (int side = 0; side < 2; side++) under[side] = live(view, side) ? view->side[side].of[view->side[side].member].fighter : -1;
    ring(0);
    sel_layerf(0, 0, "globe_under");
    if (!sel.have) plain_ball();
    wires();
    sel_layerf(0, 0, "globe_rim");
    for (int id = 0; id < SELECT_CHARS; id++) {
        if (on_ball(id) && id != under[0] && id != under[1]) cell(view, id, 0);
    }
    for (int id = 0; id < SELECT_CHARS; id++) {
        if (on_ball(id) && (id == under[0] || id == under[1])) cell(view, id, 1);
    }
    cursors(view);
    sel_layerf(0, 0, "globe_front");
}

/* ---- the sides */
static void columns(int side, int i) {
    sel_push();
    sel_move(g->flag[side][i].x, 0);
    sel_clip_columns(g->flag_columns[i], g->flag_columns_n[i]);
    sel_pop();
}

/* a member's flag, with his painting once he is confirmed */
static void flag(const SELECT_VIEW* view, int side, int i) {
    const SEL_SIDE* e = &sel.side[side];
    const SEL_GLOBE_GEOM_FLAG* f = &g->flag[side][i];
    const SEL_GLOBE_GEOM_FLAG_ALPHA* a = &g->flag_alpha;
    int in = there(&view->side[side], i), k = in ? 1 + e->solid : 0, pale = g->wire_grow > 0 && k < 2;
    SEL_KEY key;
    if (in) key = sel_enter(e->solid ? SEL_ON_FULL : SEL_ON_JOIN, SEL_MV_BANNER, side, i, e->solid ? e->full : e->join[i], f->x, 0, f->w, f->h);
    else sel_push();
    if (in && f->h > 620) sel_move(0, key.y * (f->h / 620.f - 1));     /* 4:3's are longer than their way in is */
    columns(side, i);
    sel_push();
    sel_alpha(a->cloth[k]);
    sel_layerf(0, 0, pale ? "pale%d%d" : "cloth%d%d", side, i);
    if (!sel.have) sel_fill(side ? 0xff5a2438 : 0xff24406c);
    sel_pop();
    if (in) {
        sel_push();
        sel_alpha(a->art[k]);
        sel_banner(view, side, i, f->x, 0, f->w, f->h, g->banner_face, g->cells[view->side[side].of[i].fighter].zoom[i]);
        sel_pop();
    }
    sel_clip_none();
    sel_push();
    sel_alpha(a->frame[k]);
    sel_layerf(0, 0, "flag%d%d", side, i);
    sel_pop();
    sel_alpha(a->number[k]);
    sel_layerf(0, 0, "num%d%d", side, i);
    sel_pop();
}

/* the light over the flags as the team is whole. Chrome: a bar that runs across; Panel: the page's yellow with its dots;
   Jazz: a warm glow */
static void hit(int side) {
    const SEL_SIDE* e = &sel.side[side];
    float high = sel.height == 720 ? 640 : 820;
    if (!e->solid || !sel_moving(SEL_ON_FULL, SEL_MV_HIT, 0, e->full)) return;
    sel_enter(SEL_ON_FULL, SEL_MV_HIT, side, 0, e->full, 0, 0, 0, 0);
    sel_move(side ? 1280 : 0, 0);
    sel_scale(side ? -1 : 1, 1);
    sel_clip_poly((const float[4][2]){ { 0, 0 }, { FLAG_W, 0 }, { FLAG_W, high }, { 0, high } }, 4);
    if (sel.theme == SEL_CHROME) {
        float t = (sel_ms(e->full) - 300) / 750, mid = mix(-618, 618, t), lean = high / 2 * .176f;
        for (int i = -28; i < 28 && t > 0; i++) {       /* the stretch of a stop is 53 units, from clear to cyan, and 40 to white */
            float x0 = mid + i * 3.9f, d = fabsf(i + .5f) * 3.9f, a = d < 13.5f ? 1 : d < 53 ? mix(1, .6f, (d - 13.5f) / 39.5f) : mix(.6f, 0, fminf((d - 53) / 53, 1));
            float w = d < 13.5f ? 0 : fminf((d - 13.5f) / 39.5f, 1);
            unsigned c = (unsigned)mix(255, 78, w) << 16 | (unsigned)mix(255, 238, w) << 8 | 255;
            float p[4][2] = { { x0 + lean, 0 }, { x0 + 3.9f + lean, 0 }, { x0 + 3.9f - lean, high }, { x0 - lean, high } };
            sel_poly((const float(*)[2])p, 4, faded(0xff000000 | c, a));
        }
    } else if (sel.theme == SEL_PANEL) {
        sel_fill(0xffffed38);
        for (float y = 8, row = 0; y < high; y += 13, row++) {
            for (float x = fmodf(row, 2) * 6.5f + 4; x < FLAG_W; x += 13) {
                float p[4][2] = { { x - 4, y }, { x, y - 4 }, { x + 4, y }, { x, y + 4 } };
                sel_poly((const float(*)[2])p, 4, 0x500a0812);
            }
        }
    } else {
        for (int k = 1; k <= 12; k++) {
            float rx = FLAG_W * .6f * k / 12, ry = high * .75f * k / 12;
            for (int part = 0; part < 4; part++) {
                float p[12][2] = { { FLAG_W / 2, high * .45f } };
                for (int i = 0; i < 11; i++) {
                    float a = (part + i / 10.f) * 90 * RAD;
                    p[i + 1][0] = p[0][0] + rx * cosf(a), p[i + 1][1] = p[0][1] + ry * sinf(a);
                }
                sel_poly((const float(*)[2])p, 12, 0x0affd680);
            }
        }
    }
    sel_clip_none();
    sel_pop();
}

/* the band the sprites stand on, and the name of the fighter under the cursor on it */
static void band(const SELECT_VIEW* view, int side) {
    const Sint16* at = g->name_at[side];
    const char* name = sel_name(view, side);
    if (sel.side[side].solid) sel_enter(SEL_ON_FULL, SEL_MV_SHAKE, side, 0, sel.side[side].full, 0, 0, 0, 0);
    else sel_push();
    sel_layerf(0, 0, "band%d", side);
    if (!sel.have) {
        float x = side ? 1280 : 0, p[4][2] = { { x, at[1] - 21 }, { 640, at[1] + 92 }, { 640, sel.height }, { x, sel.height } };
        sel_poly((const float(*)[2])p, 4, 0xff0a1027);
    }
    sel_pop();
    if (name == NULL || sel.side[side].solid) return;
    sel_push();
    sel_move(at[0], at[1]);
    sel_turn(at[2]);
    sel_enter(SEL_ON_CURSOR, SEL_MV_NAME, side, 0, sel.side[side].cursor, 0, 0, 0, 0);
    sel_plate(name, side, side ? -g->name_in - g->plate_w : g->name_in, -g->name_h / 2.f, g->plate_w);
    sel_pop();
    sel_pop();
}

/* a member just confirmed: his painting shrinks into his flag */
static void into_flag(const SELECT_VIEW* view, int side, int i) {
    const SELECT_MEMBER* m = &view->side[side].of[i];
    const SEL_SIDE* e = &sel.side[side];
    const SEL_GLOBE_GEOM_ART* a = &g->art[side];
    const ART_FIGURE* f = select_art_figure(m->fighter);
    int when = e->solid ? SEL_ON_FULL : SEL_ON_JOIN, at = e->solid ? e->full : e->join[i];
    ART_PIECE p;
    float k, x, y;
    if (f == NULL || !m->done || !sel_moving(when, SEL_MV_ART_LEAVE, 0, at)) return;
    if (select_art_painting(m->fighter, m->colour, m->normal, &p) == ART_NONE) return;
    /* the one point that does not move while it shrinks to .38, its upper middle on the flag's middle line, 40 lower */
    x = a->x + (g->flag[side][i].x + g->flag[side][i].w / 2.f - a->x - a->w * .19f) / .62f, y = a->y + 40 / .62f;
    k = fminf(a->w / (float)f->w, a->h / (float)f->h);
    sel_enter(when, SEL_MV_ART_LEAVE, side, 0, at, x, y, 0, 0);
    sel_picture(&p, a->x + (a->w - f->w * k) * a->align, a->y + a->h - f->h * k, f->w * k, f->h * k, f->right != (side == 0), SEL_WHITE, 0);
    sel_pop();
}

static void painting(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    const SEL_SIDE* e = &sel.side[side];
    const SEL_GLOBE_GEOM_ART* a = &g->art[side];
    SEL_KEY k;
    if (!s->in || s->cpu) return;
    if (!e->solid && sel_chooses(s)) {
        k = sel_enter(SEL_ON_CURSOR, SEL_MV_ART, side, 0, e->cursor, a->x, a->y, a->w, a->h);
        if (k.reveal < 1) {
            float y = a->y - 10 + (a->h + 20) * k.reveal;
            sel_clip_poly((const float[4][2]){ { a->x - 10, a->y - 10 }, { a->x + a->w + 10, a->y - 10 }, { a->x + a->w + 10, y }, { a->x - 10, y } }, 4);
        }
        if (k.reveal > 0) sel_painting(view, side, s->member, a->x, a->y, a->w, a->h, a->align, g->art_shadow, g->art_shadow_n);
        sel_clip_none();
        sel_pop();
    }
    if (e->solid) into_flag(view, side, e->last);
    for (int i = 0; i < 3 && !e->solid; i++) into_flag(view, side, i);
}

/* the team so far, small: each one's face and the assist he was given */
static void chips(const SELECT_VIEW* view, int side) {
    static const char* const sign[3] = { "\xce\xb1", "\xce\xb2", "\xce\xb3" };
    for (int i = 0; i < 3; i++) {
        const SELECT_MEMBER* m = &view->side[side].of[i];
        float x = g->chip[side][i][0], y = g->chip[side][i][1], k = g->chip_k;
        int in = there(&view->side[side], i);
        sel_layerf(x, y, in ? "chip%d" : "chip_no%d", side);
        if (!sel.have) sel_box(x, y, 62 * k, 46 * k, in ? 0xff304a80 : 0xff182040);
        if (!in) continue;
        sel_push();
        sel_move(x, y);
        sel_scale(k, k);
        sel_move(-g->chip_skew * 23, 0);
        slant(1, 0, g->chip_skew, 1);
        sel_clip_poly(g->chip_clip, g->chip_clip_n);
        sel_face(m->fighter, side, g->chip_face[side], 1);
        sel_clip_none();
        sel_pop();
        {
            char layer[16];
            snprintf(layer, sizeof layer, "chip_type%d", side);
            sel_layer(layer, x, y, 1, 1, sel_assist_colour(m->fighter, m->assist, NULL));
        }
        sel_text("sign", sign[m->assist], x + g->chip_sign[side][0] * k, y + g->chip_sign[side][1] * k, g->chip_sign[side][2] * k, SEL_WHITE, 0,
                 SEL_MIDDLE, 0);
    }
}

/* one beside the painting's feet, at the end the three of them on the band */
static void sprites(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    const SEL_SIDE* e = &sel.side[side];
    for (int i = 0; i < 3; i++) {
        const Sint16* at = e->solid ? g->foot[side][i] : g->foot_now[side];
        if (!s->of[i].shown || (!e->solid && i != s->member)) continue;
        sel_enter(e->solid ? SEL_ON_FULL : SEL_ON_CURSOR, SEL_MV_SPRITE, side, e->solid ? i : 0, e->solid ? e->full : e->cursor, 0, 0, 0, 0);
        sel_sprite(side, i, at[0], at[1], g->spr_scale, 0, 0, 1, g->spr_shadow, g->spr_shadow_n);
        sel_pop();
    }
}

static void names(const SELECT_VIEW* view, int side) {
    for (int i = 0; i < 3 && sel.side[side].solid; i++) {
        const SEL_GLOBE_GEOM_BANNER_NAME* n = &g->banner_name[side][i];
        char name[48];
        if (!there(&view->side[side], i)) continue;
        sel_capitals(name, sizeof name, sel_fighter(view->side[side].of[i].fighter));
        sel_push();
        sel_move(n->x, n->y);
        sel_turn(n->turn);
        sel_enter(SEL_ON_FULL, SEL_MV_BANNER_NAME, side, i, sel.side[side].full, 0, 0, 0, 0);
        sel_text("bold", name, 0, n->drop, n->size, (unsigned)g->banner_name_fill, sel.parts.ink, SEL_MIDDLE, n->max);
        sel_pop();
        sel_pop();
    }
}

static void draw(const SELECT_VIEW* view) {
    float tall = sel.height;
    move_ball(view);
    sel_enter(SEL_ON_IN, SEL_MV_BACK, 0, 0, 0, 0, 0, 1280, tall);
    sel_layerf(0, 0, "back");
    sel_pop();
    for (int side = 0; side < 2; side++) {
        /* a whole team's flags stay on the way out, till the game's white covers them */
        sel_enter(SEL_ON_IN, sel.side[side].solid ? SEL_MV_BACK : SEL_MV_FRAMES, 0, 0, 0, 0, 0, 1280, tall);
        for (int i = 0; i < 3; i++) flag(view, side, i);
        hit(side);
        sel_pop();
    }
    if (!sel.roster) return;
    sel_enter(SEL_ON_IN, SEL_MV_ROSTER, 0, 0, 0, g->ball.x - g->ball.r, g->ball.y - g->ball.r, g->ball.r * 2, g->ball.r * 2);
    globe(view);
    sel_pop();
    for (int side = 0; side < 2; side++) {
        sel_enter(SEL_ON_IN, SEL_MV_PLATES, side, 0, 0, 0, 0, 1280, tall);
        band(view, side);
        sel_pop();
    }
    sel_enter(SEL_ON_IN, SEL_MV_ROSTER, 0, 0, 0, g->ball.x - g->ball.r, g->ball.y - g->ball.r, g->ball.r * 2, g->ball.r * 2);
    ring(1);
    sel_pop();
    sel_enter(SEL_ON_IN, SEL_MV_BACK, 0, 0, 0, 0, 0, 1280, tall);
    for (int side = 0; side < 2; side++) painting(view, side);
    sel_pop();
    for (int side = 0; side < 2; side++) {
        const SELECT_SIDE* s = &view->side[side];
        const Sint16* at = g->assist_at[side];
        sel_enter(SEL_ON_IN, SEL_MV_PLATES, side, 0, 0, 0, 0, 1280, tall);
        chips(view, side);
        if (s->in && s->step == SELECT_ASSIST && !sel.side[side].solid) {
            sel_enter(SEL_ON_PICK, SEL_MV_ASSIST, side, 0, sel.side[side].pick, at[0], at[1], at[2], at[2] * 66 / 480.f);
            sel_assists(s->of[s->member].fighter, s->of[s->member].assist, at[0], at[1], at[2]);
            sel_pop();
        }
        sel_pop();
    }
    sel_enter(SEL_ON_IN, SEL_MV_CLOCK, 0, 0, 0, g->clock_at[0], g->clock_at[1], g->clock_at[2], g->clock_at[2]);
    sel_clock(view, g->clock_at[0], g->clock_at[1], g->clock_at[2]);
    sel_pop();
    for (int side = 0; side < 2; side++) {
        sel_enter(SEL_ON_IN, SEL_MV_PLATES, side, 0, 0, 0, 0, 1280, tall);
        sprites(view, side);
        sel_depth(SEL_OVER);
        names(view, side);
        sel_depth(SEL_UNDER);
        sel_pop();
    }
}

const SEL_SCREEN select_globe = { SELECT_GLOBE, parts, draw };
