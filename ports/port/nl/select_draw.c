/* The engine of the new select screens (select_engine.h), and the calls by which the game has them drawn
   (include/sel_look.h). */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#define SEL_GEOM_ENGINE
#include "select_engine.h"
#include "../sdl/osc.h"
#include "../training/training_movelist.h"
#include "fight_hud.h"
#include "naomi_host.h"
#include "nl_sprite_dye.h"
#include "rd.h"
#include "select_choice.h"

/* the screens */
static const SEL_SCREEN* const screens[SELECT_SCREENS] = { NULL, &select_ribbon, &select_globe, &select_spread, &select_reels };

#define LONG_AGO (-1 << 20)
#define WAIT 40             /* the frames the scene waits for its layers before it opens without them */
#define WIPE 500.f          /* ms */

SEL_STATE sel;

static const SEL_SCREEN* screen;
static const SHEET* sheet;
static SELECT_VIEW was;     /* the view of the frame drawn before */
static int known;           /* there is one, of this scene */
static int opened;          /* the frame the scene was first drawn in, */
static int in_back, in_roster, out;     /* its frames and its roster came in, and the way out began: 0 not yet */
static struct { int member, fighter, colour, at; } wipe[2];
static float clock_at[3];   /* x, y, size: where the screen has its clock, while a side chooses the speed */
static struct {
    int on, shadows;
    float x, y, scale, w, alpha, light;
    const SEL_SHADOW* shadow;
} stands[2][3];

/* ---- transforms */
typedef struct {
    float a, b, c, d, x, y;     /* x' = a x + c y + x0, y' = b x + d y + y0 */
    float alpha, light;
} PEN;

static PEN pens[24], *pen = pens;
static float depth_z;

void sel_push(void) {
    if (pen < pens + sizeof pens / sizeof *pens - 1) pen[1] = pen[0], pen++;
}

void sel_pop(void) {
    if (pen > pens) pen--;
}

void sel_move(float x, float y) {
    pen->x += pen->a * x + pen->c * y, pen->y += pen->b * x + pen->d * y;
}

void sel_scale(float x, float y) {
    pen->a *= x, pen->b *= x, pen->c *= y, pen->d *= y;
}

void sel_turn(float degrees) {
    float r = degrees * .01745329f, c = cosf(r), s = sinf(r);
    PEN p = *pen;
    pen->a = p.a * c + p.c * s, pen->b = p.b * c + p.d * s;
    pen->c = p.c * c - p.a * s, pen->d = p.d * c - p.b * s;
}

void sel_alpha(float a) {
    pen->alpha *= a < 0 ? 0 : a > 1 ? 1 : a;
}

void sel_light(float l) {
    pen->light *= l;
}

void sel_depth(int depth) {
    static const float z[] = { .004f, 1 / 150.f, .02f };
    depth_z = z[depth];
}

float sel_ms(int at) {
    return (sel.now - at) * (1000 / 60.f);
}

float sel_across(float x) {
    return (x - SEL_LEFT[sel.aspect]) / SEL_UNIT[sel.aspect];
}

float sel_down(float y) {
    return y / SEL_UNIT[sel.aspect];
}

/* ---- polygons */
typedef struct {
    float x, y, u, v;
} PT;

#define CORNERS 16
static struct {
    int n;
    PT p[12];
} clips[48];
static int clip_count;
static PT cuts[2][2];       /* only what is to the right of each line, seen along it (y runs down), is drawn */
static int cut_count;

static void place(PT* p) {
    float x = p->x, y = p->y;
    p->x = pen->a * x + pen->c * y + pen->x, p->y = pen->b * x + pen->d * y + pen->y;
}

static int cut(const PT* p, int n, const PT* a, const PT* b, PT* out) {
    int m = 0;
    float dx = b->x - a->x, dy = b->y - a->y;
    for (int i = 0; i < n; i++) {
        const PT *q = &p[i], *r = &p[(i + 1) % n];
        float s = dx * (q->y - a->y) - dy * (q->x - a->x), t = dx * (r->y - a->y) - dy * (r->x - a->x);
        if (s >= 0 && m < CORNERS) out[m++] = *q;
        if ((s >= 0) != (t >= 0) && m < CORNERS) {
            float k = s / (s - t);
            out[m++] = (PT){ q->x + (r->x - q->x) * k, q->y + (r->y - q->y) * k, q->u + (r->u - q->u) * k, q->v + (r->v - q->v) * k };
        }
    }
    return m;
}

static unsigned shade(unsigned c, float light) {
    float a = (c >> 24) * pen->alpha;
    unsigned r = (unsigned)((c >> 16 & 255) * light + .5f), g = (unsigned)((c >> 8 & 255) * light + .5f), b = (unsigned)((c & 255) * light + .5f);
    return (unsigned)(a + .5f) << 24 | r << 16 | g << 8 | b;
}

/* Not hud_strip: with mvc2.cfg's hud = arcade that one puts its shapes on the game's pixels, which are more than two of
   the screen's; hires 2 keeps the art's own */
static void strip(const RD_TEXTURE* tex, const PT* p, int n, unsigned base, unsigned ink, int add) {
    RD_STATE state = { .list = RD_TRANS, .depth = RD_GREATER, .src = RD_SRC_ALPHA, .dst = add ? RD_ONE : RD_INV_SRC_ALPHA,
                       .shading = RD_MODULATE_ALPHA, .use_alpha = 1, .tex_alpha = 1, .fog = RD_FOG_NONE, .uv_mode = 3,
                       .origin = RD_FRONT, .tex = tex, .bilinear = tex != NULL, .offset = ink != 0, .hires = 2 };
    RD_VTX v[CORNERS + 1];
    float unit = SEL_UNIT[sel.aspect], left = SEL_LEFT[sel.aspect];
    for (int i = 0; i < n; i++) {       /* round a convex shape from both sides */
        const PT* q = &p[i & 1 ? (i + 1) / 2 : (n - i / 2) % n];
        v[i] = (RD_VTX){ left + q->x * unit, q->y * unit, depth_z, q->u, q->v, base, ink & 0xffffff };
    }
    rd_strip(&state, v, n);
}

/* a convex shape, already placed */
static void put(const RD_TEXTURE* tex, const PT* p, int n, unsigned colour, unsigned ink) {
    PT a[CORNERS + 1], b[CORNERS + 1];
    float light = pen->light, x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    if (pen->alpha * (colour >> 24) < .5f) return;
    for (int k = 0; k < cut_count; k++) {
        n = cut(p, n, &cuts[k][0], &cuts[k][1], a);
        memcpy(b, a, sizeof b);
        p = b;
    }
    for (int i = 0; i < n; i++) {
        x0 = fminf(x0, p[i].x), x1 = fmaxf(x1, p[i].x), y0 = fminf(y0, p[i].y), y1 = fmaxf(y1, p[i].y);
    }
    if (n < 3 || x1 <= 0 || x0 >= 1280 || y1 <= 0 || y0 >= sel.height) return;
    for (int k = 0; k < (clip_count ? clip_count : 1); k++) {
        PT q[2][CORNERS + 1];
        const PT* now = p;
        int m = n;
        for (int i = 0; clip_count && i < clips[k].n && m >= 3; i++) {
            m = cut(now, m, &clips[k].p[i], &clips[k].p[(i + 1) % clips[k].n], q[i & 1]);
            now = q[i & 1];
        }
        if (m < 3) continue;
        strip(tex, now, m, ink ? shade(colour, 0) : shade(colour, light < 1 ? light : 1), ink, 0);
        for (float more = light - 1; more > .01f && !ink; more -= 1) strip(tex, now, m, shade(colour, more < 1 ? more : 1), 0, 1);
    }
}

static struct {
    int on;
    float size, g, h, m[6];
    float curve;        /* how far, about, a square drawn in one part lies off the bent one */
} bend;

void sel_bend(const float (*q)[2], float size) {
    float a, b, c, d, e, f, k;
    bend.on = q != NULL;
    if (q == NULL) return;
    a = q[1][0] - q[2][0], b = q[3][0] - q[2][0], c = q[0][0] - q[1][0] + q[2][0] - q[3][0];
    d = q[1][1] - q[2][1], e = q[3][1] - q[2][1], f = q[0][1] - q[1][1] + q[2][1] - q[3][1];
    k = a * e - b * d;
    if (fabsf(k) < 1e-6f) k = 1e-6f;
    bend.g = (c * e - b * f) / k, bend.h = (a * f - c * d) / k, bend.size = size;
    bend.curve = fmaxf(fabsf(bend.g), fabsf(bend.h)) * fmaxf(hypotf(q[2][0] - q[0][0], q[2][1] - q[0][1]), hypotf(q[3][0] - q[1][0], q[3][1] - q[1][1])) / 4;
    for (int i = 0; i < 2; i++) {
        bend.m[i] = q[1][i] - q[0][i] + bend.g * q[1][i];
        bend.m[2 + i] = q[3][i] - q[0][i] + bend.h * q[3][i];
        bend.m[4 + i] = q[0][i];
    }
}

static void bent(PT* p) {
    float u = p->x / bend.size, v = p->y / bend.size, w = bend.g * u + bend.h * v + 1;
    p->x = (bend.m[0] * u + bend.m[2] * v + bend.m[4]) / w, p->y = (bend.m[1] * u + bend.m[3] * v + bend.m[5]) / w;
}

static void rect(const RD_TEXTURE* tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1, unsigned colour, unsigned ink) {
    int n = 1;
    if (bend.on) {      /* in as many parts as leave it less than half a unit off */
        float part = fmaxf(w, h) / bend.size * sqrtf(bend.curve * 1.5f);
        n = part < 1 ? 1 : part > 4 ? 5 : (int)ceilf(part);
    }
    for (int k = 0; k < n * n; k++) {
        float l = (float)(k % n) / n, r = l + 1.f / n, t = (float)(k / n) / n, b = t + 1.f / n;
        PT p[4] = { { l, t }, { r, t }, { r, b }, { l, b } };
        for (int i = 0; i < 4; i++) {
            float a = p[i].x, c = p[i].y;
            p[i] = (PT){ x + w * a, y + h * c, u0 + (u1 - u0) * a, v0 + (v1 - v0) * c };
            if (bend.on) bent(&p[i]);
            place(&p[i]);
        }
        put(tex, p, 4, colour, ink);
    }
}

/* ---- clips */
void sel_clip_none(void) {
    clip_count = cut_count = 0;
}

void sel_clip_poly(const float (*p)[2], int n) {
    float area = 0;
    if (clip_count >= (int)(sizeof clips / sizeof *clips) || n < 3 || n > 12) return;
    clips[clip_count].n = n;
    for (int i = 0; i < n; i++) {
        PT q = { p[i][0], p[i][1], 0, 0 };
        if (bend.on) bent(&q);
        place(&q);
        clips[clip_count].p[i] = q;
    }
    for (int i = 0; i < n; i++) {
        const PT *a = &clips[clip_count].p[i], *b = &clips[clip_count].p[(i + 1) % n];
        area += a->x * b->y - b->x * a->y;
    }
    for (int i = 0; i < n / 2 && area < 0; i++) {
        PT t = clips[clip_count].p[i];
        clips[clip_count].p[i] = clips[clip_count].p[n - 1 - i], clips[clip_count].p[n - 1 - i] = t;
    }
    clip_count++;
}

void sel_clip_rows(const Float (*r)[3], int n) {
    for (int i = 0; i + 1 < n; i++) {
        float p[4][2] = { { r[i][1], r[i][0] }, { r[i][2], r[i][0] }, { r[i + 1][2], r[i + 1][0] }, { r[i + 1][1], r[i + 1][0] } };
        if (r[i + 1][0] > r[i][0]) sel_clip_poly((const float(*)[2])p, 4);
    }
}

void sel_clip_columns(const Float (*c)[3], int n) {
    for (int i = 0; i + 1 < n; i++) {
        float p[4][2] = { { c[i][0], c[i][1] }, { c[i + 1][0], c[i + 1][1] }, { c[i + 1][0], c[i + 1][2] }, { c[i][0], c[i][2] } };
        if (c[i + 1][0] > c[i][0]) sel_clip_poly((const float(*)[2])p, 4);
    }
}

/* ---- shapes */
void sel_poly(const float (*p)[2], int n, unsigned colour) {
    PT q[CORNERS];
    if (n > CORNERS - 4) return;
    for (int i = 0; i < n; i++) {
        q[i] = (PT){ p[i][0], p[i][1], 0, 0 };
        place(&q[i]);
    }
    put(NULL, q, n, colour, 0);
}

void sel_box(float x, float y, float w, float h, unsigned colour) {
    rect(NULL, x, y, w, h, 0, 0, 0, 0, colour, 0);
}

void sel_fill(unsigned colour) {
    PT p[4] = { { 0, 0, 0, 0 }, { 1280, 0, 0, 0 }, { 1280, sel.height, 0, 0 }, { 0, sel.height, 0, 0 } };
    put(NULL, p, 4, colour, 0);
}

void sel_line(const float (*p)[2], int n, float width, unsigned colour, int closed) {
    float side[32][2];
    if (n < 2 || n > 32) return;
    for (int i = 0; i < n; i++) {
        const float *a = p[i ? i - 1 : closed ? n - 1 : 0], *b = p[i], *c = p[i < n - 1 ? i + 1 : closed ? 0 : n - 1];
        float ax = b[0] - a[0], ay = b[1] - a[1], bx = c[0] - b[0], by = c[1] - b[1], al = hypotf(ax, ay), bl = hypotf(bx, by), nx, ny, k;
        if (al < 1e-3f) ax = bx, ay = by, al = bl;
        if (bl < 1e-3f) bx = ax, by = ay, bl = al;
        if (al < 1e-3f) return;
        nx = -ay / al - by / bl, ny = ax / al + bx / bl;
        k = nx * -ay / al + ny * ax / al;       /* the mitre: its part along the first line's normal is half the width */
        if (k < .1f) k = .1f;
        side[i][0] = nx / k * width / 2, side[i][1] = ny / k * width / 2;
    }
    for (int i = 0; i < n - !closed; i++) {
        int j = (i + 1) % n;
        float q[4][2] = { { p[i][0] - side[i][0], p[i][1] - side[i][1] }, { p[j][0] - side[j][0], p[j][1] - side[j][1] },
                          { p[j][0] + side[j][0], p[j][1] + side[j][1] }, { p[i][0] + side[i][0], p[i][1] + side[i][1] } };
        sel_poly((const float(*)[2])q, 4, colour);
    }
}

/* ---- the baked art */
static float texels(void) {
    return sel.aspect == SEL_WIDE ? 4 / 3.f : 1;
}

static void piece(const SHEET_PIECE* p, float x, float y, float sx, float sy, unsigned colour) {
    float k = 1 / texels();
    int o = bend.on ? 1 : 0;    /* a bent edge is a slanted one: with one of the clear texels round the piece it is soft */
    if (p == NULL || p->tex == NULL) return;
    rect(p->tex, x + (p->x - o) * k * sx, y + (p->y - o) * k * sy, (p->w + 2 * o) * k * sx, (p->h + 2 * o) * k * sy,
         (float)(p->u - o) / p->tex->width, (float)(p->v - o) / p->tex->height, (float)(p->u + p->w + o) / p->tex->width,
         (float)(p->v + p->h + o) / p->tex->height, colour, 0);
}

void sel_layer(const char* name, float x, float y, float sx, float sy, unsigned colour) {
    const SHEET_LAYER* l = sheet_layer(sheet, name);
    for (int i = 0; l != NULL && i < l->pieces; i++) piece(&l->piece[i], x, y, sx, sy, colour);
}

void sel_layerf(float x, float y, const char* format, ...) {
    char name[32];
    va_list args;
    va_start(args, format);
    vsnprintf(name, sizeof name, format, args);
    va_end(args);
    sel_layer(name, x, y, 1, 1, SEL_WHITE);
}

static int letter(const char** text) {
    const unsigned char* t = (const unsigned char*)*text;
    int c = *t++, more = c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
    c &= more == 2 ? 15 : more ? 31 : 127;
    for (; more && *t; more--) c = c << 6 | (*t++ & 63);
    *text = (const char*)t;
    return c;
}

float sel_text_width(const char* font, const char* text, float size) {
    const SHEET_FONT* f = sheet_font(sheet, font);
    float w = 0;
    while (f != NULL && *text) {
        const SHEET_GLYPH* g = sheet_glyph(f, letter(&text));
        if (g != NULL) w += g->advance;
    }
    return f != NULL ? w * size / f->size : 0;
}

void sel_text(const char* font, const char* text, float x, float y, float size, unsigned fill, unsigned edge, int align, float max) {
    const SHEET_FONT* f = sheet_font(sheet, font);
    float w = sel_text_width(font, text, size), q = max > 0 && w > max ? max / w : 1, k;
    if (f == NULL) return;
    if (f->coloured) edge = 0, fill = SEL_WHITE;
    k = size / f->size * texels();
    x -= align == SEL_MIDDLE ? w * q / 2 : align == SEL_RIGHT_END ? w * q : 0;
    for (int run = edge ? 0 : 1; run < 2; run++) {
        float at = x;
        for (const char* t = text; *t;) {
            const SHEET_GLYPH* g = sheet_glyph(f, letter(&t));
            if (g == NULL) continue;
            piece(run ? g->fill : g->edge, at, y, k * q, k, run ? fill : edge);
            at += g->advance / texels() * k * q;
        }
    }
}

/* ---- entrances */
float sel_ease(float t, float x1, float y1, float x2, float y2) {
    float lo = 0, hi = 1, s = t;
    if (t <= 0 || t >= 1) return t <= 0 ? 0 : 1;
    for (int i = 0; i < 20; i++) {
        float x = 3 * s * (1 - s) * (1 - s) * x1 + 3 * s * s * (1 - s) * x2 + s * s * s;
        if (x < t) lo = s;
        else hi = s;
        s = (lo + hi) / 2;
    }
    return 3 * s * (1 - s) * (1 - s) * y1 + 3 * s * s * (1 - s) * y2 + s * s * s;
}

static const SEL_MOVE* move_of(int when, int what) {
    for (int i = 0; i < SEL_MOVES; i++) {
        const SEL_MOVE* m = &sel_moves[i];
        if (m->layout == screen->layout - SELECT_RIBBON && m->theme == sel.theme && m->when == when && m->what == what) return m;
    }
    return NULL;
}

/* how far into the entrance of the scene a part is; the way out is the same backwards in half the time. The backdrop stays:
   the game's white fade takes it */
static float entrance(int what) {
    int at = what == SEL_MV_BACK || what == SEL_MV_FRAMES ? in_back : in_roster;
    float whole = 0;
    if (!at) return -1;
    if (!out || what == SEL_MV_BACK) return sel_ms(at);
    for (int i = 0; i < SEL_MOVES; i++) {
        const SEL_MOVE* m = &sel_moves[i];
        if (m->layout == screen->layout - SELECT_RIBBON && m->theme == sel.theme && m->when == SEL_ON_IN) whole = fmaxf(whole, m->start + m->len);
    }
    return fminf(sel_ms(at), fmaxf(whole - 2 * sel_ms(out), 0));
}

int sel_moving(int when, int what, int member, int at) {
    const SEL_MOVE* m = move_of(when, what);
    float ms = when == SEL_ON_IN ? entrance(what) : sel_ms(at);
    return m != NULL && ms < m->start + m->step * member + m->len;
}

SEL_KEY sel_enter(int when, int what, int side, int member, int at, float x, float y, float w, float h) {
    const SEL_MOVE* m = move_of(when, what);
    SEL_KEY k = { 1, 0, 0, 1, 1, 0, 1, 1, 1 };
    sel_push();
    if (m != NULL) {
        float t = ((when == SEL_ON_IN ? entrance(what) : sel_ms(at)) - m->start - m->step * member) / (m->len ? m->len : 1), f;
        int waits = t < 0;
        const SEL_KEY *a = &m->key[0], *b = a;
        float turn, flip = m->alt && (member & 1) ? -1 : 1;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        if (!m->per && m->steps > 1) t = fminf(floorf(t * m->steps), m->steps - 1) / (m->steps - 1);
        else if (!m->per && m->steps == 0) t = sel_ease(t, m->ease[0], m->ease[1], m->ease[2], m->ease[3]);
        for (int i = 1; i < m->keys; i++) {
            a = &m->key[i - 1], b = &m->key[i];
            if (t < b->t) break;
        }
        f = b->t > a->t ? (t - a->t) / (b->t - a->t) : 1;
        if (m->per) f = sel_ease(f, m->ease[0], m->ease[1], m->ease[2], m->ease[3]);
        if (m->steps == 1) f = f >= 1;
#define BETWEEN(what) k.what = a->what + (b->what - a->what) * f
        BETWEEN(x), BETWEEN(y), BETWEEN(sx), BETWEEN(sy), BETWEEN(rot), BETWEEN(alpha), BETWEEN(bright), BETWEEN(reveal);
#undef BETWEEN
        if (waits && what == SEL_MV_FLASH) k.alpha = 0;     /* a light is not there before it flashes */
        /* the parts that slide in begin on the screen: they fade in with the backdrop */
        if (when == SEL_ON_IN && what != SEL_MV_BACK) k.alpha *= fminf(fmaxf(entrance(what), 0) / 200, 1);
        turn = k.rot * flip + (k.rot != 0 ? m->turn * member : 0);
        x += w * (side ? 1 - m->pivot[0] : m->pivot[0]), y += h * m->pivot[1];
        k.x = side ? -k.x : k.x, k.y *= flip, k.rot = side ? -turn : turn;
        sel_move(x + k.x, y + k.y);
        sel_turn(k.rot);
        sel_scale(k.sx, k.sy);
        sel_move(-x, -y);
        sel_alpha(k.alpha);
    }
    return k;
}

/* ---- the fighters */
void sel_picture(const ART_PIECE* p, float x, float y, float w, float h, int mirrored, unsigned colour, int ink) {
    rect(p->tex, x, y, w, h, mirrored ? p->u1 : p->u0, p->v0, mirrored ? p->u0 : p->u1, p->v1, ink ? colour | 0xffffff : colour,
         ink ? (colour & 0xffffff) | 0x1000000 : 0);
}

void sel_face(int fighter, int side, const Float box[4], float dark) {
    ART_PIECE p;
    const ART_FIGURE* f = select_art_figure(fighter);
    unsigned c = (unsigned)(255 * (dark < 1 ? dark : 1));
    if (f != NULL && select_art_face(fighter, dark < 1, &p))
        sel_picture(&p, box[0], box[1], box[2], box[3], f->right != (side == 0), 0xff000000 | c * 0x10101, 0);
}

static void silhouette(const ART_PIECE* p, float x, float y, float w, float h, int mirrored, const SEL_SHADOW* s) {
    if (s->blur == 0) {
        sel_picture(p, x + s->x, y + s->y, w, h, mirrored, (unsigned)s->c, 1);
        return;
    }
    for (int i = 0; i < 8; i++) {
        static const float ring[8][2] = { { 1, 0 }, { .7f, .7f }, { 0, 1 }, { -.7f, .7f }, { -1, 0 }, { -.7f, -.7f }, { 0, -1 }, { .7f, -.7f } };
        float r = s->blur * .6f;
        sel_picture(p, x + s->x + ring[i][0] * r, y + s->y + ring[i][1] * r, w, h, mirrored,
                    (unsigned)(s->c >> 24) / 4 << 24 | (unsigned)(s->c & 0xffffff), 1);
    }
}

static void cut_line(float x0, float y0, float x1, float y1) {
    PT a = { x0, y0, 0, 0 }, b = { x1, y1, 0, 0 };
    place(&a), place(&b);
    cuts[cut_count][0] = a, cuts[cut_count][1] = b;
    cut_count++;
}

void sel_clip_foot(float y) {
    if (cut_count == 0) cut_line(1280, y, 0, y);
}

void sel_painting(const SELECT_VIEW* view, int side, int member, float x, float y, float w, float h, float align,
                  const SEL_SHADOW* shadow, int shadows) {
    const SELECT_MEMBER* m = &view->side[side].of[member];
    const ART_FIGURE* f = select_art_figure(m->fighter);
    ART_PIECE own, dyed;
    float k, pw, ph, px, py, t = 0;
    int mirrored, coloured = 0;
    if (f == NULL || select_art_painting(m->fighter, ART_ORIGINAL, NULL, &own) == ART_NONE) return;
    if (m->picked && select_art_painting(m->fighter, m->colour, m->normal, &dyed) == ART_WHOLE) {
        if (wipe[side].member != member || wipe[side].fighter != m->fighter || wipe[side].colour != m->colour) {
            wipe[side].member = member, wipe[side].fighter = m->fighter, wipe[side].colour = m->colour, wipe[side].at = sel.now;
        }
        coloured = 1, t = sel_ms(wipe[side].at) / WIPE;
    } else if (!m->picked) {
        wipe[side].fighter = -1;
    }
    k = fminf(w / f->w, h / f->h), pw = f->w * k, ph = f->h * k, px = x + (w - pw) * align, py = y + h - ph;
    mirrored = f->right != (side == 0);
    for (int i = shadows - 1; i >= 0; i--) {
        silhouette(&own, px, py, pw, ph, mirrored, &shadow[i]);
        for (int j = 0; i == shadows - 1 && j < i; j++) {       /* the farthest one is the others' too */
            SEL_SHADOW both = shadow[i];
            both.x += shadow[j].x, both.y += shadow[j].y;
            if (shadow[j].blur == 0 && both.blur == 0 && both.c >> 24 == 255) silhouette(&own, px, py, pw, ph, mirrored, &both);
        }
    }
    if (!coloured || t >= 1) {
        sel_picture(coloured ? &dyed : &own, px, py, pw, ph, mirrored, SEL_WHITE, 0);
        return;
    }
    {
        float slant = h * .18f, at = y + h + slant - (h + 2 * slant) * (1 - (1 - t) * (1 - t)), l = at + slant / 2, r = at - slant / 2, half = h * .01f;
        cut_line(x + w, r, x, l);
        sel_picture(&own, px, py, pw, ph, mirrored, SEL_WHITE, 0);
        cut_count = 0;
        cut_line(x, l, x + w, r);
        sel_picture(&dyed, px, py, pw, ph, mirrored, SEL_WHITE, 0);
        cut_count = 0;
        cut_line(x, l - half, x + w, r - half);
        cut_line(x + w, r + half, x, l + half);
        sel_picture(&own, px, py, pw, ph, mirrored, SEL_WHITE, 1);
        cut_count = 0;
    }
}

void sel_banner(const SELECT_VIEW* view, int side, int member, float x, float y, float w, float h, const Float face[2], float zoom) {
    const SELECT_MEMBER* m = &view->side[side].of[member];
    const ART_FIGURE* f = select_art_figure(m->fighter);
    ART_PIECE p;
    float k;
    int mirrored;
    if (f == NULL || select_art_painting(m->fighter, m->colour, m->normal, &p) == ART_NONE) return;
    mirrored = f->right != (side == 0);
    k = fmaxf(w / f->face_w * zoom, w / f->w * .8f);
    sel_picture(&p, x + w * face[0] - (mirrored ? f->w - f->face_x : f->face_x) * k, y + h * face[1] - f->face_y * k, f->w * k, f->h * k,
                mirrored, SEL_WHITE, 0);
}

void sel_sprite(int side, int member, float x, float y, float scale, int behind, int near, float light, const SEL_SHADOW* shadow, int shadows) {
    PT p = { x, y, 0, 0 };
    float unit = SEL_UNIT[sel.aspect];
    place(&p);
    stands[side][member].on = pen->alpha > .01f;
    stands[side][member].x = SEL_LEFT[sel.aspect] + p.x * unit, stands[side][member].y = p.y * unit;
    stands[side][member].scale = scale * unit * hypotf(pen->a, pen->b);
    stands[side][member].w = (behind ? 200 : 100) - 2 * near;
    stands[side][member].alpha = pen->alpha, stands[side][member].light = light;
    stands[side][member].shadow = shadow, stands[side][member].shadows = shadows;
}

/* ---- the parts that every screen has */
const char* sel_fighter(int fighter) {
    return osc_fighter_name(fighter);
}

int sel_taken(const SELECT_SIDE* s, int fighter) {
    for (int i = 0; i < 3 && s->in; i++) {
        if (s->of[i].done && s->of[i].fighter == fighter) return 1;
    }
    return 0;
}

const char* sel_name(const SELECT_VIEW* view, int side) {
    const SELECT_SIDE* s = &view->side[side];
    if (sel.side[side].solid) return s->cpu ? "CPU" : side ? "Player 2" : "Player 1";
    return sel_chooses(s) ? sel_fighter(s->of[s->member].fighter) : NULL;
}

static void plate_only(int side, float x, float y, float w) {
    float z = w / sel.parts.plate_w;
    sel_layer("plate", side ? x + w : x, y, side ? -z : z, z, SEL_WHITE);
    if (!sel.have) sel_box(x, y, w, w * .11f, 0xe0101830);
}

void sel_capitals(char* out, size_t room, const char* text) {
    size_t i = 0;
    for (; text[i] && i + 1 < room; i++) out[i] = text[i] >= 'a' && text[i] <= 'z' ? (char)(text[i] - 32) : text[i];
    out[i] = 0;
}

void sel_plate(const char* text, int side, float x, float y, float w) {
    const SEL_NAME_TEXT* n = sel.parts.name;
    float k = w / 320;
    char up[48];
    sel_capitals(up, sizeof up, text);
    plate_only(side, x, y, w);
    sel_text("name", up, side ? x + w - n->x * k : x + n->x * k, y + n->y * k, n->size * k, (unsigned)n->fill, (unsigned)n->edge,
             side ? SEL_RIGHT_END : SEL_LEFT_END, n->max * k);
}

/* a move's name in one line, or cut at the blank that leaves the shorter longest line */
static int lines(const char* move, char line[2][64]) {
    size_t n = strlen(move), best = 0, longest = n;
    snprintf(line[0], sizeof line[0], "%s", move);
    if (n < 14) return 1;
    for (size_t i = 1; i + 1 < n; i++) {
        size_t most = i > n - i - 1 ? i : n - i - 1;
        if (move[i] == ' ' && (best == 0 || most < longest)) best = i, longest = most;
    }
    if (best == 0) return 1;
    snprintf(line[0], sizeof line[0], "%.*s", (int)best, move);
    snprintf(line[1], sizeof line[1], "%s", move + best + 1);
    return 2;
}

unsigned sel_assist_colour(int fighter, int assist, const char** name) {
    const char *move = "", *kind = "";
    training_movelist_assist(fighter, assist, &move, &kind);
    if (name != NULL) *name = move;
    for (size_t c = 0; c < sizeof sel_assist_kinds / sizeof *sel_assist_kinds; c++) {
        if (!strcmp(sel_assist_kinds[c].name, kind)) return (unsigned)sel_assist_kinds[c].colour;
    }
    return 0xff828ca5;
}

void sel_assists(int fighter, int chosen, float x, float y, float w) {
    static const char* const sign[3] = { "\xce\xb1", "\xce\xb2", "\xce\xb3" };
    const SEL_ASSIST_TEXT* a = sel.parts.assist;
    float k = w / 480, z = w / sel.parts.assist_w;
    sel_layer("assist", x, y, z, z, SEL_WHITE);
    if (!sel.have) sel_box(x, y, w, w * .14f, 0xe0101830);
    for (int i = 0; i < 3; i++) {
        const char *name, *end;
        char move[64], line[2][64];
        float cx = x + (a->cell + i * a->step) * k;
        int on = i == chosen, n;
        unsigned dot = sel_assist_colour(fighter, i, &name);
        /* the movelists' names end in the button's strength, which an assist has no choice of */
        n = snprintf(move, sizeof move, "%s", name);
        end = n > 4 ? move + n - 4 : "";
        if (end[0] == ' ' && end[1] == '(' && end[3] == ')') move[n - 4] = 0;
        sel_layer(on ? "assist_on" : "assist_cell", x + i * a->step * k, y, z, z, SEL_WHITE);
        if (!sel.have) sel_box(cx, y + 4 * k, a->step * k - 6 * k, w * .14f - 8 * k, on ? 0xffffe040 : 0xff304070);
        sel_layer("assist_dot", cx + a->dot[0] * k, y + a->dot[1] * k, z, z, dot);
        sel_layer("assist_ring", cx + a->dot[0] * k, y + a->dot[1] * k, z, z, SEL_WHITE);
        sel_text("sign", sign[i], cx + a->sign[0] * k, y + a->sign[1] * k, a->sign[2] * k, SEL_WHITE, 0xff080815, SEL_MIDDLE, 0);
        n = lines(move, line);
        for (int j = 0; j < n; j++) {
            sel_text("assist", line[j], cx + a->text_x * k, y + a->text_y[n > 1 ? j + 1 : 0] * k, a->size[n > 1] * k, (unsigned)a->fill[on],
                     (unsigned)a->edge[on], SEL_LEFT_END, a->max * k);
        }
    }
}

void sel_clock(const SELECT_VIEW* view, float x, float y, float size) {
    const SEL_CLOCK_FACE* c = sel.parts.clock;
    char digits[16] = "\xe2\x88\x9e";
    for (int side = 0; side < 2; side++) {
        if (!view->side[side].in || view->side[side].step != SELECT_SPEED) continue;    /* the speeds have its place */
        clock_at[0] = x, clock_at[1] = y, clock_at[2] = size;
        return;
    }
    if (view->timer >= 0) snprintf(digits, sizeof digits, "%02d", view->timer > 99 ? 99 : view->timer);
    sel_layer("clock", x, y, 1, 1, SEL_WHITE);
    sel_push();
    sel_move(x + size / 2, y + size / 2);
    sel_scale(size / 72, size / 72);
    for (int i = 0; i < c->ticks && sel.have; i++) {
        if (view->timer >= 0 && (float)i / c->ticks >= view->timer / 99.f) break;
        sel_push();
        sel_turn(i * 360.f / c->ticks);
        sel_box(-c->tick_w / 2, -c->tick_r, c->tick_w, c->tick_len * (i % 5 ? 1 : 1.7f), (unsigned)c->tick);
        sel_pop();
    }
    sel_text("clock", digits, 0, c->y, c->size, SEL_WHITE, 0, SEL_MIDDLE, 0);
    sel_pop();
}

/* ---- the scenes' own questions, in one form for all screens */
/* the versus: a board behind the game's own record of wins, which has both handicaps and the stage's picture in it (x 109 to
   530, y 60 to 418 of the 640 x 480 screen); over the record what is chosen, and under it the stage's name */
static void stage(const SELECT_VIEW* view) {
    static const unsigned title[SEL_THEMES] = { 0xfffcfcff, 0xffff3b30, 0xffffe9b8 };
    float l = sel_across(94), r = sel_across(546), t = sel_down(18), b = sel_down(472), w = sel_down(220), k = w / 320;
    char text[24] = "RANDOM";
    if (view->stage_cursor > 0) snprintf(text, sizeof text, "STAGE %d", view->stage_cursor);
    sel_enter(SEL_ON_IN, SEL_MV_FRAMES, 0, 0, 0, 0, 0, 1280, sel.height);
    if (sel.theme == SEL_PANEL) {
        const float ink[4][2] = { { l - 14, t + 2 }, { r + 10, t - 10 }, { r + 16, b + 6 }, { l - 8, b + 12 } };
        const float paper[4][2] = { { l - 6, t + 8 }, { r + 3, t - 2 }, { r + 8, b - 2 }, { l - 1, b + 4 } };
        const float yellow[4][2] = { { l + 3, t + 16 }, { r - 6, t + 7 }, { r - 1, b - 10 }, { l + 7, b - 5 } };
        sel_poly(ink, 4, 0xff0a0812);
        sel_poly(paper, 4, 0xffffffff);
        sel_poly(yellow, 4, 0xffffed38);
        sel_clip_poly(yellow, 4);
        for (float y = t + 10, row = 0; y < b; y += 13, row++) {
            for (float x = l + fmodf(row, 2) * 6.5f; x < r; x += 13) sel_box(x - 1.5f, y - 1.5f, 3, 3, 0x500a0812);
        }
        sel_clip_none();
    } else if (sel.theme == SEL_JAZZ) {
        const float edge[4][2] = { { l, t }, { r, t }, { r, b }, { l, b } }, in[4][2] = { { l + 9, t + 9 }, { r - 9, t + 9 }, { r - 9, b - 9 }, { l + 9, b - 9 } };
        sel_poly(edge, 4, 0xff07121f);
        sel_line(edge, 4, 3, 0xffd9b36c, 1);
        sel_line(in, 4, 1.5f, 0xb0d9b36c, 1);
        for (int i = 0; i < 4; i++) {
            float x = edge[i][0], y = edge[i][1], p[4][2] = { { x - 10, y }, { x, y - 10 }, { x + 10, y }, { x, y + 10 } };
            sel_poly((const float(*)[2])p, 4, 0xffffdf9c);
        }
    } else {
        float c = 26;
        const float edge[8][2] = { { l + c, t }, { r - c, t }, { r, t + c }, { r, b - c }, { r - c, b }, { l + c, b }, { l, b - c }, { l, t + c } };
        float in[8][2];
        for (int i = 0; i < 8; i++) in[i][0] = edge[i][0] + (edge[i][0] < 640 ? 6 : -6), in[i][1] = edge[i][1] + (edge[i][1] < sel.height / 2 ? 6 : -6);
        sel_poly(edge, 8, 0xff0b1330);
        sel_line(edge, 8, 11, 0xff080815, 1);
        sel_line(edge, 8, 6, 0xffa8c4e8, 1);
        sel_line((const float(*)[2])in, 8, 2, 0xff2f6fd0, 1);
    }
    sel_text("name", "STAGE SELECT", (l + r) / 2, sel_down(47), sel_down(26), title[sel.theme], 0xff080815, SEL_MIDDLE, 0);
    sel_plate(text, 0, (l + r - w) / 2, sel_down(444) - 20 * k, w);
    sel_pop();
}

/* one of the speeds: the assists' plate with its first cell only, the two others cut out of its middle */
static void speed_plate(const char* text, int on, int side, float x, float y, float k) {
    const SEL_ASSIST_TEXT* a = sel.parts.assist;
    char number[2] = { (char)('1' + side), 0 };
    float z = 480 * k / sel.parts.assist_w, cx = x + a->cell * k, out = 2 * a->step * k, middle = cx + a->step * k / 2;
    float end = x + 480 * k - out + 30, t = y - 30, b = y + 66 * k + 30;
    sel_clip_poly((const float[4][2]){ { x - 30, t }, { middle, t }, { middle, b }, { x - 30, b } }, 4);
    sel_layer("assist", x, y, z, z, SEL_WHITE);
    sel_clip_none();
    sel_clip_poly((const float[4][2]){ { middle, t }, { end, t }, { end, b }, { middle, b } }, 4);
    sel_layer("assist", x - out, y, z, z, SEL_WHITE);
    sel_clip_none();
    sel_layer(on ? "assist_on" : "assist_cell", x, y, z, z, SEL_WHITE);
    if (!sel.have) {
        sel_box(x, y, 480 * k - out, 66 * k, 0xe0101830);
        sel_box(cx, y + 4 * k, a->step * k - 6 * k, 58 * k, on ? sel.parts.player[side] : 0xff304070);
    }
    if (on) {       /* whose choice it is */
        sel_layer("assist_dot", cx + a->dot[0] * k, y + a->dot[1] * k, z, z, sel.parts.player[side]);
        sel_layer("assist_ring", cx + a->dot[0] * k, y + a->dot[1] * k, z, z, SEL_WHITE);
        sel_text("name", number, cx + a->sign[0] * k, y + a->sign[1] * k, a->sign[2] * k, SEL_WHITE, 0xff080815, SEL_MIDDLE, 0);
    }
    sel_text("assist", text, cx + a->text_x * k, y + (a->text_y[0] + 3) * k, a->size[0] * 1.6f * k, (unsigned)a->fill[on], (unsigned)a->edge[on],
             SEL_LEFT_END, a->max * k);
}

/* the speeds stand in the clock's place, in which no screen has a face or a word */
static void speed(const SELECT_VIEW* view) {
    float k = clock_at[2] / 145, w = (480 - 2 * sel.parts.assist->step) * k, x = clock_at[0] + (clock_at[2] - w) / 2, y = clock_at[1] + clock_at[2] * .45f;
    for (int side = 0; side < 2 && clock_at[2] > 0; side++) {
        if (view->side[side].step != SELECT_SPEED || !view->side[side].in) continue;
        sel_enter(SEL_ON_PICK, SEL_MV_ASSIST, 0, 0, sel.side[side].full, x, y - 68 * k, w, 136 * k);
        for (int i = 0; i < 2; i++) speed_plate(i ? "Turbo" : "Normal", view->speed == i, side, x, y + (i ? 2 : -68) * k, k);
        sel_pop();
        return;
    }
}

/* ---- what happened since the frame before */
static int whole(const SELECT_SIDE* s) {
    if (!s->in) return 0;
    if (s->cpu) return s->of[0].shown || s->of[1].shown || s->of[2].shown;
    return s->of[0].done && s->of[1].done && s->of[2].done;
}

static void watch(const SELECT_VIEW* view) {
    static uint32_t drawn;
    uint32_t frame = select_sheet_now();
    int leaving = (view->scene == SELECT_LEAVE && view->step >= 3) || (view->scene == SELECT_CPU && view->step >= 8) ||
                  view->scene == SELECT_OVER || (view->scene == SELECT_NEXT && view->step >= 6);
    sel.now++;
    /* another scene: this one was not drawn for a while, or it starts again */
    if (frame - drawn > 8 || (view->scene == SELECT_ENTER && was.scene >= SELECT_LEAVE)) known = 0;
    drawn = frame;
    if (!known) {
        opened = sel.now, in_back = in_roster = out = 0;
        memset(wipe, -1, sizeof wipe);
    }
    sel.roster = !view->versus || view->scene >= SELECT_PICK;
    if (!in_back && sel.now - opened > 1 && (sel.have || sel.now - opened > WAIT)) in_back = sel.now;
    if (!in_roster && in_back && sel.roster) in_roster = sel.now;
    if (!leaving) out = 0;
    else if (!out) out = sel.now;
    for (int side = 0; side < 2; side++) {
        const SELECT_SIDE *s = &view->side[side], *o = &was.side[side];
        SEL_SIDE* e = &sel.side[side];
        int solid = whole(s), m = s->member;
        if (!known) {
            *e = (SEL_SIDE){ .cursor = LONG_AGO, .pick = LONG_AGO, .undo = LONG_AGO, .assist = LONG_AGO, .full = LONG_AGO, .away = LONG_AGO,
                             .join = { LONG_AGO, LONG_AGO, LONG_AGO }, .last = 2, .solid = solid && !s->cpu };
        } else {
            if (s->in && !o->in) e->away = sel.now;
            if (sel_chooses(s) && (!sel_chooses(o) || o->member != m || o->of[m].fighter != s->of[m].fighter)) e->cursor = sel.now;
            for (int i = 0; i < 3; i++) {
                if (s->of[i].done && !o->of[i].done) e->join[i] = sel.now;
            }
            if (s->of[m].picked && !o->of[m].picked) e->pick = sel.now;
            if (o->member == m && !s->of[m].picked && o->of[m].picked) e->undo = sel.now;
            if (o->of[m].assist != s->of[m].assist) e->assist = sel.now;
        }
        if (solid && !e->solid) e->full = sel.now, e->last = m;
        e->solid = solid;
    }
    was = *view, known = 1;
}

/* ---- the game's calls */
void host_select_open(void) {
    select_choice_open();
    if (select_choice_screen() == SELECT_CLASSIC) return;
    select_art_open();
    select_sheet_ready(screens[select_choice_screen()]->layout, select_choice_theme(), !rd_wide_cull);
}

int host_select_layout(int side) {
    return select_choice_layout(side);
}

int host_select_on(void) {
    return select_choice_screen() != SELECT_CLASSIC && !rd_discard;
}

/* host_select_on said yes, so the frame is drawn, and is again from hide(0) on */
void host_select_hide(int on) {
    nl_sprite_dyed = 0;
    rd_discard = on;
}

void host_select(const SELECT_VIEW* view) {
    static const unsigned ground[SEL_THEMES] = { 0xff0c1430, 0xff8d8570, 0xff050e1c };
    int theme = select_choice_theme(), aspect = !rd_wide_cull, broken;
    const SEL_SCREEN* old = screen;
    screen = screens[select_choice_screen()];
    if (screen != old) known = 0;
    select_art_open();
    sheet = select_sheet(screen->layout, theme, aspect, &broken);
    /* the numbers go with the layers: those of the old theme until the new one's are here */
    sel.theme = (sheet != NULL ? sheet->theme : theme) - HUD_CHROME;
    sel.aspect = sheet != NULL ? sheet->aspect : aspect;
    sel.height = sel.aspect == SEL_WIDE ? 720 : 960;
    sel.have = sheet != NULL;
    screen->parts(sel.theme, sel.aspect, &sel.parts);
    watch(view);
    pen = pens;
    *pen = (PEN){ 1, 0, 0, 1, 0, 0, 1, 1 };
    clip_count = cut_count = 0, bend.on = 0, clock_at[2] = 0;
    memset(stands, 0, sizeof stands);
    sel_depth(SEL_UNDER);
    sel_fill(0xff000000);
    if (!sel.have) {
        sel_enter(SEL_ON_IN, SEL_MV_BACK, 0, 0, 0, 0, 0, 1280, sel.height);
        sel_fill(ground[sel.theme]);
        sel_pop();
    }
    if (!in_back) return;
    screen->draw(view);
    sel_clip_none();
    sel_depth(SEL_OVER);
    if (view->scene == SELECT_STAGE) stage(view);
    speed(view);
}

int host_select_foot(int side, int member, int pass, float* x, float* y, float* scale, float* w) {
    int shadows = stands[side][member].shadows, a;
    if (!stands[side][member].on || pass > shadows) return 0;
    a = (int)(stands[side][member].alpha * 255 + .5f);
    *x = stands[side][member].x, *y = stands[side][member].y, *scale = stands[side][member].scale, *w = stands[side][member].w;
    if (pass < shadows) {
        const SEL_SHADOW* s = &stands[side][member].shadow[shadows - 1 - pass];
        float unit = SEL_UNIT[sel.aspect];
        nl_sprite_dye_base = (uint32_t)(a * (int)(s->c >> 24) / 255) << 24, nl_sprite_dye_offset = (uint32_t)(s->c & 0xffffff);
        *x += s->x * unit, *y += s->y * unit, *w += 1 - (float)pass / (shadows + 1);
    } else {
        int c = (int)(stands[side][member].light * 255);
        nl_sprite_dye_base = (uint32_t)a << 24 | (uint32_t)(c > 255 ? 255 : c) * 0x10101, nl_sprite_dye_offset = 0;
    }
    nl_sprite_dyed = 1;
    return 1;
}
